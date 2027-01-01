// Extension de QEMU: delata las operaciones atomicas compuestas (lr, sc y amo) sobre memoria que en la placa es PSRAM. En el ESP32-P4
// ahi no funcionan, y en el PC no se nota. Argumentos: fast=INICIO-FIN (hexadecimal), los tramos que son memoria interna.
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// Lo que usa de qemu-plugin.h, que no viene con el paquete de Ubuntu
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
#define EXPORT __attribute__((visibility("default")))
static uint64_t lo[8], hi[8], total;
static int n, seen;
static struct { uint64_t pc, at, times; } bad[64];
static void touch(unsigned int cpu, qemu_plugin_meminfo_t info, uint64_t at, void* pc) {
  (void)cpu, (void)info;
  ++total;
  for (int i = 0; i < n; ++i) if (at >= lo[i] && at < hi[i]) return;
  for (int i = 0; i < seen; ++i) if (bad[i].pc == (uint64_t)(uintptr_t)pc) { ++bad[i].times; return; }
  if (seen < 64) bad[seen].pc = (uint64_t)(uintptr_t)pc, bad[seen].at = at, bad[seen++].times = 1;
}
static void block(qemu_plugin_id_t id, struct qemu_plugin_tb* tb) {
  (void)id;
  for (size_t i = 0; i < qemu_plugin_tb_n_insns(tb); ++i) {
    struct qemu_plugin_insn* q = qemu_plugin_tb_get_insn(tb, i);
    if (qemu_plugin_insn_size(q) != 4) continue;
    uint32_t w = 0;
    memcpy(&w, qemu_plugin_insn_data(q), 4);
    if ((w & 0x7F) == 0x2F) qemu_plugin_register_vcpu_mem_cb(q, touch, 0, 3, (void*)(uintptr_t)qemu_plugin_insn_vaddr(q));
  }
}
static void end(qemu_plugin_id_t id, void* p) {
  (void)id, (void)p;
  FILE* f = fopen("atomicas.txt", "w");
  fprintf(f, "%" PRIu64 " accesos atomicos; %d sitios fuera de la memoria interna\n", total, seen);
  for (int i = 0; i < seen; ++i) fprintf(f, "%08" PRIx64 " sobre %08" PRIx64 ", %" PRIu64 " veces\n", bad[i].pc, bad[i].at, bad[i].times);
  fclose(f);
}
EXPORT int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t* info, int argc, char** argv) {
  (void)info;
  for (int i = 0; i < argc && n < 8; ++i) if (!strncmp(argv[i], "fast=", 5)) { char* e; lo[n] = strtoull(argv[i] + 5, &e, 16), hi[n++] = strtoull(e + 1, NULL, 16); }
  qemu_plugin_register_vcpu_tb_trans_cb(id, block);
  qemu_plugin_register_atexit_cb(id, end, NULL);
  return 0;
}
