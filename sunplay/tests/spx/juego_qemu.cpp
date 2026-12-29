// Juega con el .spx de GTA Retro P4 dentro de QEMU: el modulo del paquete, con codigo maquina del P4,
// cargado y reubicado por el cargador del sistema y hablando con una SpApi minima. Las tareas son
// cooperativas (QEMU "virt" tiene un nucleo y aqui no hay FreeRTOS): cambian al esperar.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "os/games/spx.h"
#include "sunplay/api.h"
uint64_t instret();
void hostWrite(const char* path, const void* data, size_t n);
extern "C" void ctxSwitch(void** from, void* to);
asm(R"(
.globl ctxSwitch
.align 2
ctxSwitch:
  addi sp,sp,-112
  sw ra,0(sp); sw s0,4(sp); sw s1,8(sp); sw s2,12(sp); sw s3,16(sp); sw s4,20(sp); sw s5,24(sp); sw s6,28(sp)
  sw s7,32(sp); sw s8,36(sp); sw s9,40(sp); sw s10,44(sp); sw s11,48(sp)
  fsw fs0,52(sp); fsw fs1,56(sp); fsw fs2,60(sp); fsw fs3,64(sp); fsw fs4,68(sp); fsw fs5,72(sp); fsw fs6,76(sp)
  fsw fs7,80(sp); fsw fs8,84(sp); fsw fs9,88(sp); fsw fs10,92(sp); fsw fs11,96(sp)
  sw sp,0(a0)
  mv sp,a1
  lw ra,0(sp); lw s0,4(sp); lw s1,8(sp); lw s2,12(sp); lw s3,16(sp); lw s4,20(sp); lw s5,24(sp); lw s6,28(sp)
  lw s7,32(sp); lw s8,36(sp); lw s9,40(sp); lw s10,44(sp); lw s11,48(sp)
  flw fs0,52(sp); flw fs1,56(sp); flw fs2,60(sp); flw fs3,64(sp); flw fs4,68(sp); flw fs5,72(sp); flw fs6,76(sp)
  flw fs7,80(sp); flw fs8,84(sp); flw fs9,88(sp); flw fs10,92(sp); flw fs11,96(sp)
  addi sp,sp,112
  ret
)");
struct Task { void* sp; void (*fn)(void*); void* arg; void* local; bool done; };
static Task task[8];
static int nTasks = 1, cur = 0;
static void yield() {
  const int was = cur;
  do cur = (cur + 1) % nTasks; while (task[cur].done);
  if (cur != was) ctxSwitch(&task[was].sp, task[cur].sp);
}
static void trampoline() {
  task[cur].fn(task[cur].arg);
  task[cur].done = true;
  yield();
}
static uint64_t us() { return instret() / 360; }  // ~360 MHz a una instruccion por ciclo
// ---- Archivos: los deja QEMU en memoria ----
struct File { const char* name; const uint8_t* p; uint32_t n; };
#ifdef NEON  // apps/neon-requiem/sim/spx.sh
static File app[] = {{"ciudad.bin", (uint8_t*)0x90000000, NEON_A}, {"comun.gp4", (uint8_t*)0x91000000, NEON_B}, {"audio.bin", (uint8_t*)0x92000000, NEON_C}, {"-", nullptr, 0}};
constexpr uint32_t kRoom = 1 << 20;
#elif defined(VI)  // apps/gta-vi-single/sim/spx.sh
static File app[] = {{"gp4/mundo.bin", (uint8_t*)0x90000000, VI_1}, {"gp4/comun.gp4", (uint8_t*)0x91000000, VI_2}, {"gp4/coches.bin", (uint8_t*)0x92000000, VI_3}, {"gp4/interiores.bin", (uint8_t*)0x95000000, VI_4},
                     {"gp4/interfaz.bin", (uint8_t*)0x95800000, VI_5}, {"gp4/audio.gp4", (uint8_t*)0x96000000, VI_6}, {"gp4/voces.bin", (uint8_t*)0x97000000, VI_7},
                     {"gp4/figuras.bin", (uint8_t*)0x95C00000, VI_8}, {"gp4/voces_1.voz", (uint8_t*)0x98000000, VI_9}, {"gp4/voces_2.voz", (uint8_t*)0x99400000, VI_10}, {"gp4/voces_3.voz", (uint8_t*)0x9A200000, VI_11}, {"gp4/voces_4.voz", (uint8_t*)0x9AC00000, VI_12}};
constexpr uint32_t kRoom = 1 << 20;
#else
constexpr uint32_t kRoom = 65536;
static File app[] = {{"gp4/mundo.gp4", (uint8_t*)0x90000000, 69513216}, {"gp4/comun.gp4", (uint8_t*)0x96000000, 2328608}, {"gp4/audio.gp4", (uint8_t*)0x97000000, 5443628}, {"gp4/contenido.man", (uint8_t*)0x98000000, 592}};
#endif
struct Save { char name[64]; uint8_t* p; uint32_t n; bool used; };
constexpr int kFiles = sizeof app / sizeof *app;
static Save save[16];
struct Open { int kind, k; } fd[16];
static Save* find(const char* n) {
  for (Save& s : save) if (s.used && !strcmp(s.name, n)) return &s;
  return nullptr;
}
static uint32_t big = 0, fast = 0, peak = 0, frames = 0, sounds = 0;
struct Block { uint32_t n, kind; void* raw; uint32_t pad; };
static SpInput inq[64];
static int ni = 0;
static SpEvent evq[8];
static int ne = 0, saveAck = 99;
static void key(uint8_t c) { inq[ni++] = {SP_IN_KEY, c, 1, 0, 0, 0}, inq[ni++] = {SP_IN_KEY, c, 0, 0, 0, 0}; }
static int videoW = 320, videoH = 180;
static void shot(const uint16_t* p, const char* n) { hostWrite(n, p, (size_t)(videoW * videoH) * 2); }
static void present(const uint16_t* p) {
  ++frames;
  // Guion: launcher, introduccion, menu, partida, guardar, salir
  static int step = 0;
  static uint32_t at = 0;
  auto after = [&](uint32_t n) { return frames >= at + n; };
  auto next = [&](const char* t) { printf("imagen %u: %s\n", (unsigned)frames, t), ++step, at = frames; };
#ifdef NEON
  // Guion: carga, introduccion, menu, partida, guardar, salir
  if (step == 0 && after(90)) shot(p, "q0.565"), key(0x2C), next("introduccion; saltar");
  else if (step == 1 && after(60)) shot(p, "q1.565"), key(0x28), next("menu; PLAY");
  else if (step == 2 && after(20)) key(0x28), next("Last Squad Standing");
  else if (step == 3 && after(20)) key(0x52), next("EMPEZAR");
  else if (step == 4 && after(6)) key(0x28), next("a jugar");
  else if (step == 5 && after(150)) shot(p, "q2.565"), evq[ne++] = {SP_EV_PAUSE, 0}, evq[ne++] = {SP_EV_RESUME, 0}, evq[ne++] = {SP_EV_SAVE, 0}, next("en la calle; pide guardar");
  else if (step == 6 && saveAck != 99) next(saveAck == SP_OK ? "partida guardada" : "NO se ha guardado"), evq[ne++] = {SP_EV_QUIT, 0};
  return yield();
#elif defined(VI)
  // Guion: presentacion, menu, partida nueva, cinematica, calle, guardar, salir. De paso, cuanto cuesta una imagen
  static uint64_t t0 = 0, sum = 0, most = 0;
  static uint32_t nn = 0;
  const uint64_t t = instret(), one = t - t0;
  t0 = t;
  if ((step == 2 || step == 6) && after(30)) sum += one, ++nn, most = one > most ? one : most;
  auto cost = [&] { printf("  %u imagenes: %u mil instrucciones de media, %u la mayor\n", (unsigned)nn, (unsigned)(sum / (nn ? nn : 1) / 1000), (unsigned)(most / 1000)), sum = most = nn = 0; };
  if (step == 0 && after(420)) shot(p, "q0.565"), key(0x29), next("presentacion; saltar");
  else if (step == 1 && after(60)) next("menu");
  else if (step == 2 && after(150)) cost(), shot(p, "q1.565"), key(0x28), next("Nueva partida");
  else if (step == 3 && after(90)) shot(p, "q2.565"), key(0x29), next("cinematica; saltar");
  else if (step == 4 && after(60)) key(0x29), next("cinematica; saltar");
  else if (step == 5 && after(120)) next("a la calle");
  else if (step == 6 && after(200)) cost(), shot(p, "q3.565"), key(0x29), next("pausa");
  else if (step == 7 && after(20)) key(0x52), next("sube al final de la lista");
  else if (step == 8 && after(10)) key(0x52), next("Abandonar la mision");
  else if (step == 9 && after(10)) shot(p, "q4.565"), key(0x28), next("pregunta");
  else if (step == 10 && after(20)) shot(p, "q5.565"), key(0x51), next("baja a Dejarla");
  else if (step == 11 && after(10)) key(0x28), next("si");
  else if (step == 12 && after(60)) shot(p, "q6.565"), evq[ne++] = {SP_EV_PAUSE, 0}, evq[ne++] = {SP_EV_RESUME, 0}, evq[ne++] = {SP_EV_SAVE, 0}, next("pide guardar");
  else if (step == 13 && saveAck != 99) next(saveAck == SP_OK ? "partida guardada" : "NO se ha guardado"), evq[ne++] = {SP_EV_QUIT, 0};
  return yield();
#endif
  if (step == 0 && after(120)) shot(p, "q0.565"), key(0x28), next("launcher listo; Jugar");
  else if (step == 1 && after(200)) key(0x2C), next("saltar la introduccion");
  else if (step == 2 && after(150)) shot(p, "q1.565"), key(0x28), next("menu; Nueva partida");
  else if (step == 3 && after(300)) shot(p, "q2.565"), evq[ne++] = {SP_EV_PAUSE, 0}, evq[ne++] = {SP_EV_RESUME, 0}, evq[ne++] = {SP_EV_SAVE, 0}, next("en la calle; pide guardar");
  else if (step == 4 && saveAck != 99) next(saveAck == SP_OK ? "partida guardada" : "NO se ha guardado"), evq[ne++] = {SP_EV_QUIT, 0};
  yield();
}
extern "C" uint8_t spx_file[];
extern "C" uint32_t spx_file_size;
struct Mem : sp::SpxSource {
  bool read(uint32_t o, void* p, uint32_t n) override { return memcpy(p, spx_file + o, n), true; }
};
static void* aligned(size_t n, size_t al) { char* p = (char*)calloc(1, n + al); return (void*)(((uintptr_t)p + al - 1) & ~(uintptr_t)(al - 1)); }
int main() {
#ifdef NEON
  static const SpSystem sys = {"1.0.0", "neon-requiem", "1.0.0", "Jugador", "es", 800, 480, 0, {}};
#elif defined(VI)
  static const SpSystem sys = {"1.0.0", "gta-vi-single-edition", "1.0.0", "Jugador", "es", 800, 480, 0, {}};
#else
  static const SpSystem sys = {"1.0.0", "gta-retro-p4", "1.0.0", "Jugador", "es", 800, 480, 0, {}};
#endif
  static SpApi a{};
  a.size = sizeof a, a.major = SP_API_MAJOR, a.minor = SP_API_MINOR, a.sys = &sys;
  a.log = [](int32_t l, const char* t) { printf("[%d] %s\n", (int)l, t); };
  a.micros = us;
  a.sleep_ms = [](uint32_t ms) { const uint64_t e = us() + ms * 1000; do yield(); while (us() < e); };
  a.alloc = [](uint32_t n, uint32_t al, int32_t k) -> void* {
    if (al < 16) al = 16;
    char* raw = (char*)calloc(1, n + al + sizeof(Block));
    if (!raw) return nullptr;
    const uintptr_t u = ((uintptr_t)raw + sizeof(Block) + al - 1) & ~(uintptr_t)(al - 1);
    ((Block*)u)[-1] = {n, (uint32_t)k, raw, 0};
    (k ? fast : big) += n;
    if (big > peak) peak = big;
    return (void*)u;
  };
  a.release = [](void* p) { if (!p) return; Block* b = (Block*)p - 1; (b->kind ? fast : big) -= b->n; free(b->raw); };
  a.resize = [](void* p, uint32_t n) -> void* { static SpApi* q = &a; void* r = q->alloc(n, 16, 0); const uint32_t o = ((Block*)p - 1)->n; memcpy(r, p, o < n ? o : n); q->release(p); return r; };
  a.arena = [](uint32_t* n) -> void* { static void* p = aligned(230400, 128); *n = 230400; return memset(p, 0, 230400); };
  a.mem_info = [](SpMemInfo* m) { *m = {50000, 40000, 9000000, 8000000}; };
  a.task_start = [](void (*f)(void*), void* x, const char*, uint32_t, int32_t, int32_t, bool) -> void* {
    Task& t = task[nTasks];
    char* st = (char*)aligned(65536, 16) + 65536 - 112;
    memset(st, 0, 112), *(void**)st = (void*)trampoline;
    t = {st, f, x, nullptr, false};
    return &task[nTasks++];
  };
  a.sem_new = [](uint32_t, uint32_t i) -> void* { return new int((int)i); };
  a.sem_give = [](void* s) { *(int*)s = 1; };
  a.sem_take = [](void* s, uint32_t ms) { const uint64_t e = us() + (uint64_t)ms * 1000; while (!*(int*)s) { if (ms != UINT32_MAX && us() >= e) return false; yield(); } return *(int*)s = 0, true; };
  a.sem_free = [](void*) {};
  a.task_local = []() -> void** { return &task[cur].local; };
  a.dir_ready = [](int32_t) { return true; };
  a.file_open = [](int32_t d, const char* p, bool w) -> int32_t {
    for (int i = 0; i < 16; ++i) {
      if (fd[i].kind) continue;
      if (d == SP_DIR_APP) { for (int k = 0; k < kFiles; ++k) if (!w && !strcmp(app[k].name, p)) return fd[i] = {1, k}, i; return SP_ERR; }
      Save* s = find(p);
      if (!s && !w) return SP_ERR;
      if (!s) { for (Save& q : save) if (!q.used) { s = &q; break; } snprintf(s->name, 64, "%s", p), s->used = true, s->p = (uint8_t*)malloc(kRoom); }
      if (w) s->n = 0;
      return fd[i] = {2, (int)(s - save)}, i;
    }
    return SP_ERR;
  };
  a.file_read = [](int32_t h, uint32_t o, void* p, uint32_t n) -> int32_t { const uint8_t* s = fd[h].kind == 1 ? app[fd[h].k].p : save[fd[h].k].p; const uint32_t z = fd[h].kind == 1 ? app[fd[h].k].n : save[fd[h].k].n; if (o >= z) return 0; if (n > z - o) n = z - o; memcpy(p, s + o, n); return (int32_t)n; };
  a.file_write = [](int32_t h, const void* p, uint32_t n) { Save& s = save[fd[h].k]; memcpy(s.p + s.n, p, n), s.n += n; return true; };
  a.file_close = [](int32_t h) { return fd[h].kind = 0, true; };
  a.file_size = [](int32_t d, const char* p) -> int64_t { if (d == SP_DIR_APP) { for (File& f : app) if (!strcmp(f.name, p)) return f.n; return -1; } Save* s = find(p); return s ? (int64_t)s->n : -1; };
  a.file_rename = [](int32_t, const char* x, const char* y) { Save* s = find(x); if (!s || find(y)) return false; snprintf(s->name, 64, "%s", y); return true; };
  a.file_remove = [](int32_t, const char* p) { Save* s = find(p); if (s) s->used = false; return s != nullptr; };
  a.make_dir = [](int32_t, const char*) { return true; };
  a.list = [](int32_t, const char*, char (*)[64], int32_t) -> int32_t { return 0; };
  a.space = [](int32_t, uint64_t* t, uint64_t* f) { return *t = *f = 1000000000, true; };
  a.config_load = [](const char*, void*, uint32_t) -> int32_t { return SP_ERR_NOTHING; };
  a.config_save = [](const char*, const void*, uint32_t) { return true; };
  a.video_mode = [](const SpVideoMode* m) -> int32_t { videoW = m->w, videoH = m->h; return printf("imagen %ux%u\n", m->w, m->h), SP_OK; };
  a.present = present, a.video_wait = [] {};
  a.audio_open = [](uint32_t r) -> int32_t { return printf("sonido a %u Hz\n", (unsigned)r), SP_OK; };
  a.audio_write = [](const int16_t*, uint32_t n) { sounds += n; const uint64_t e = us() + n * 45; do yield(); while (us() < e); return true; };
  a.input = [](SpInput* o, int32_t max) -> int32_t { if (!ni) return 0; *o = inq[0], (void)max, --ni; memmove(inq, inq + 1, sizeof inq - sizeof *inq); static uint32_t last; if (o->type == SP_IN_KEY && !o->down && last == frames) { memmove(inq + 1, inq, sizeof inq - sizeof *inq), inq[0] = *o, ++ni; return 0; } last = frames; return 1; };
  a.poll = [](SpEvent* o) { if (!ne) return false; *o = evq[0], --ne; memmove(evq, evq + 1, sizeof evq - sizeof *evq); return true; };
  a.ack = [](int32_t e, int32_t r) { if (e == SP_EV_SAVE) saveAck = r; };
  SpxHeader h;
  memcpy(&h, spx_file, sizeof h);
  if (const char* e = sp::spxCheck(h, spx_file_size, SPX_RV32IMAFC)) return printf("%s\n", e), 1;
  Mem f;
  void *s0 = aligned(h.seg[0].mem, 4096), *s1 = aligned(h.seg[1].mem, 4096);
  if (const char* e = sp::spxLoad(f, h, s0, s1)) return printf("%s\n", e), 2;
  asm volatile("fence.i");
  printf("modulo: %u KB en %p, %u KB rapidos en %p, %u reubicaciones\n", (unsigned)(h.seg[0].mem >> 10), s0, (unsigned)(h.seg[1].mem >> 10), s1, (unsigned)h.relocs);
  const int r = ((int (*)(const SpApi*))sp::spxEntry(h, s0))(&a);
  int alive = 0, saves = 0;
  a.sleep_ms(100);
  for (int i = 1; i < nTasks; ++i) alive += !task[i].done;
  for (Save& s : save) saves += s.used;
  printf("sp_main devuelve %d tras %u imagenes; tareas sin terminar %d; archivos guardados %d; PSRAM pedida %u KB, interna %u KB; sonido %u muestras\n", r, (unsigned)frames, alive, saves, (unsigned)(peak >> 10), (unsigned)(fast >> 10), (unsigned)sounds);
  if (r || alive || !saves || saveAck != SP_OK) return 3;
  puts("OK");
  return 0;
}
