// Complemento de QEMU: modelo de las caches del ESP32-P4 para estimar cuanto espera el juego a la memoria.
//
// Modelo (tamanos del manual del P4; las penalizaciones son SUPUESTOS y se ajustan por argumento):
//   L1 instrucciones 16 KB, 4 vias, 64 B   |  L1 datos 64 KB, 2 vias, 64 B
//   L2 256 KB, 8 vias, 128 B, solo para la PSRAM y la flash (la memoria interna no pasa por ella)
// Simplificacion: los dos nucleos se ejecutan uno detras del otro, asi que comparten la L1 de codigo.
// El juego marca las fases escribiendo en MARK + 4 * fase.
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// --- lo minimo de qemu-plugin.h (API 1, QEMU 8.x) ---
typedef uint64_t qemu_plugin_id_t;
typedef uint32_t qemu_plugin_meminfo_t;
struct qemu_plugin_tb;
struct qemu_plugin_insn;
typedef struct qemu_info_t qemu_info_t;
extern void qemu_plugin_register_vcpu_tb_trans_cb(qemu_plugin_id_t, void (*)(qemu_plugin_id_t, struct qemu_plugin_tb*));
extern size_t qemu_plugin_tb_n_insns(const struct qemu_plugin_tb*);
extern struct qemu_plugin_insn* qemu_plugin_tb_get_insn(const struct qemu_plugin_tb*, size_t);
extern uint64_t qemu_plugin_insn_vaddr(const struct qemu_plugin_insn*);
extern const void* qemu_plugin_insn_data(const struct qemu_plugin_insn*);
extern size_t qemu_plugin_insn_size(const struct qemu_plugin_insn*);
extern void qemu_plugin_register_vcpu_tb_exec_cb(struct qemu_plugin_tb*, void (*)(unsigned, void*), int, void*);
extern void qemu_plugin_register_vcpu_mem_cb(struct qemu_plugin_insn*, void (*)(unsigned, qemu_plugin_meminfo_t, uint64_t, void*), int, int, void*);
extern bool qemu_plugin_mem_is_store(qemu_plugin_meminfo_t);
extern void qemu_plugin_register_atexit_cb(qemu_plugin_id_t, void (*)(qemu_plugin_id_t, void*), void*);
__attribute__((visibility("default"))) int qemu_plugin_version = 1;

enum { MARK = 0x9FF01000, PHASES = 8, OFF = 7 };
typedef struct {
  uint32_t* tag;  // etiqueta << 2 | sucia << 1 | valida ; la via 0 es la mas reciente
  int sets, ways, shift;
} Cache;
static Cache l1i, l1d, l2;
static struct {
  uint64_t ins, slow, i1, i2, dram, d2, d3, wb;
} st[PHASES];
static int phase = OFF;
static uint64_t frames;
static struct {
  uint32_t a, b;
} fast[8];
static int nfast;
static uint32_t* hot;  // fallos hasta la PSRAM por instruccion (codigo desde 0x80000000)
static uint32_t* page;  // y por pagina de datos de 4 KB
#define HOT (1u << 20)

static void make(Cache* c, int size, int ways, int shift) {
  c->ways = ways, c->shift = shift, c->sets = (size >> shift) / ways;
  c->tag = calloc((size_t)c->sets * ways, 4);
}
// Devuelve true si estaba; `evicted` recibe la direccion de la linea sucia expulsada, o 0.
static inline bool look(Cache* c, uint32_t a, bool store, uint32_t* evicted) {
  const uint32_t line = a >> c->shift, set = line % (uint32_t)c->sets;
  uint32_t *w = c->tag + set * (uint32_t)c->ways, key = line << 2 | 1;
  for (int i = 0; i < c->ways; ++i)
    if ((w[i] & ~2u) == key) {
      const uint32_t v = w[i] | (store ? 2 : 0);
      for (; i > 0; --i) w[i] = w[i - 1];
      w[0] = v;
      return true;
    }
  const uint32_t old = w[c->ways - 1];
  if (evicted) *evicted = (old & 3) == 3 ? (old >> 2) << c->shift : 0;
  for (int i = c->ways - 1; i > 0; --i) w[i] = w[i - 1];
  w[0] = key | (store ? 2 : 0);
  return false;
}
static inline bool internal(uint32_t a) {
  for (int i = 0; i < nfast; ++i)
    if (a - fast[i].a < fast[i].b - fast[i].a) return true;
  return false;
}
static void mem(unsigned cpu, qemu_plugin_meminfo_t info, uint64_t va, void* pc) {
  (void)cpu;
  const uint32_t a = (uint32_t)va;
  if (a - MARK < 4 * PHASES) {
    phase = (int)((a - MARK) >> 2);
    if (phase == 0) ++frames;
    return;
  }
  if (a < 0x80000000u) return;
  uint32_t out = 0;
  if (look(&l1d, a, qemu_plugin_mem_is_store(info), &out)) return;
  if (out && !internal(out) && !look(&l2, out, true, NULL)) ++st[phase].wb;
  if (internal(a)) {
    ++st[phase].dram;
    return;
  }
  if (look(&l2, a, false, &out))
    ++st[phase].d2;
  else {
    ++st[phase].d3;
    if (out) ++st[phase].wb;
    if (phase != OFF) {
      const uint32_t k = ((uint32_t)(uintptr_t)pc - 0x80000000u) >> 1;
      if (k < HOT) ++hot[k];
      ++page[(a - 0x80000000u) >> 12];
    }
  }
}
typedef struct {
  uint32_t n, slow, first, last;
} Block;
static void exec(unsigned cpu, void* u) {
  (void)cpu;
  const Block* b = u;
  st[phase].ins += b->n, st[phase].slow += b->slow;
  for (uint32_t a = b->first; a <= b->last; a += 64)
    if (!look(&l1i, a, false, NULL)) {
      if (internal(a) || look(&l2, a, false, NULL))
        ++st[phase].i1;
      else
        ++st[phase].i2;
    }
}
static void trans(qemu_plugin_id_t id, struct qemu_plugin_tb* tb) {
  (void)id;
  const size_t n = qemu_plugin_tb_n_insns(tb);
  Block* b = calloc(1, sizeof *b);
  b->n = (uint32_t)n;
  for (size_t i = 0; i < n; ++i) {
    struct qemu_plugin_insn* q = qemu_plugin_tb_get_insn(tb, i);
    const uint32_t pc = (uint32_t)qemu_plugin_insn_vaddr(q);
    uint32_t op = 0;
    memcpy(&op, qemu_plugin_insn_data(q), qemu_plugin_insn_size(q) < 4 ? 2 : 4);
    // Divisiones y raices: unos 12 ciclos mas que el resto
    if ((op & 0x7F) == 0x53 && ((op >> 27) == 0x03 || (op >> 27) == 0x0B)) ++b->slow;
    if ((op & 0xFE00007F) == 0x02000033 && (op >> 14 & 1)) ++b->slow;
    if (!i) b->first = pc & ~63u;
    b->last = pc;
    const uint32_t c = op & 0x7F, q3 = (op & 3) << 3 | (op >> 13 & 7);
    const bool comp = (op & 3) != 3;
    if (comp ? (q3 & 7) == 2 || (q3 & 7) == 3 || (q3 & 7) == 6 || (q3 & 7) == 7 || (q3 & 7) == 1 || (q3 & 7) == 5 : c == 3 || c == 7 || c == 0x23 || c == 0x27 || c == 0x2F)
      qemu_plugin_register_vcpu_mem_cb(q, mem, 0, 3, (void*)(uintptr_t)pc);
  }
  qemu_plugin_register_vcpu_tb_exec_cb(tb, exec, 0, b);
}
static void bye(qemu_plugin_id_t id, void* p) {
  (void)id, (void)p;
  FILE* f = fopen("cache.txt", "w");
  if (!f) return;
  fprintf(f, "imagenes %" PRIu64 "\nfase instr lentas l1i_l2 l1i_flash l1d_interna l1d_l2 l1d_psram escrituras\n", frames);
  for (int i = 0; i < (int)PHASES; ++i)
    fprintf(f, "%d %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n", i, st[i].ins, st[i].slow, st[i].i1, st[i].i2, st[i].dram, st[i].d2, st[i].d3, st[i].wb);
  for (uint32_t i = 0; i < HOT; ++i)
    if (hot[i] > 200) fprintf(f, "pc %08x %u\n", 0x80000000u + i * 2, hot[i]);
  for (uint32_t i = 0; i < 1u << 17; ++i)
    if (page[i] > 50) fprintf(f, "pag %08x %u\n", 0x80000000u + i * 4096, page[i]);
  fclose(f);
}
__attribute__((visibility("default"))) int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t* info, int argc, char** argv) {
  (void)info;
  for (int i = 0; i < argc; ++i)  // fast=INICIO-FIN en hexadecimal: memoria interna
    if (!strncmp(argv[i], "fast=", 5) && nfast < 8) {
      char* e;
      fast[nfast].a = (uint32_t)strtoul(argv[i] + 5, &e, 16);
      fast[nfast++].b = (uint32_t)strtoul(e + 1, NULL, 16);
    }
  make(&l1i, 16 << 10, 4, 6);
  make(&l1d, 64 << 10, 2, 6);
  make(&l2, 256 << 10, 8, 7);
  hot = calloc(HOT, 4), page = calloc(1u << 17, 4);
  qemu_plugin_register_vcpu_tb_trans_cb(id, trans);
  qemu_plugin_register_atexit_cb(id, bye, NULL);
  return 0;
}
