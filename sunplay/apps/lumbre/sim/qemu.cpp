// LUMBRE con el codigo maquina RISC-V del P4 dentro de QEMU: el jugador automatico juega desde distintos puntos de la
// campana y se cuentan las instrucciones de cada fase. El tiempo es una ESTIMACION (instrucciones x 1,7 / 360 MHz; dibujo
// entre dos nucleos, franja a franja, y un 14 % mas lentos cuando trabajan a la vez). No es una medida de la placa.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "robot.h"
using namespace lb;
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
#ifdef PROFILE
void profStart();
void profStop(const char*);
#else
static void profStart() {}
static void profStop(const char*) {}
#endif
namespace {
struct Arg { uint32_t scene, frames, shots, from, detail; };   // from: imagenes de mas antes de medir; detail: detalle fijo x 100, 0 = automatico
const Arg& arg = *(const Arg*)0x9FF00000;
struct File { const char* name; uint32_t at; };                // antes de cada uno, su tamano
const File files[] = {{"comun.gp4", 0x90000000}, {"mundo.bin", 0x91000000}, {"campana.bin", 0x92000000}, {"voces.bin", 0x93000000}, {"musica.bin", 0x94000000}, {"sonido.bin", 0x95000000}};
uint32_t fastUsed = 0, bigUsed = 0;
class Emu : public Host {
 public:
  void* big(size_t n) override { bigUsed += n; char* p = (char*)calloc(1, n + 128); return (void*)(((uintptr_t)p + 127) & ~(uintptr_t)127); }
  void* fast(size_t n) override {
    alignas(128) static char pool[96 << 10];
    n = (n + 127) & ~(size_t)127;
    if (fastUsed + n > sizeof pool) return nullptr;
    fastUsed += n;
    return pool + fastUsed - n;
  }
  void drop(void*) override {}
  bool lock(bool) override { return true; }
  void unlock() override {}
  uint16_t* work() override { alignas(128) static uint16_t w[115200]; return w; }
  uint64_t micros() override { return clock; }
  MemoryInfo memory() override { return {50000, 40000, 2000000, 1500000}; }
  void log(const char* t) override { puts(t); }
  void show(const uint16_t*) override {}
  int64_t size(bool s, const char* p) override { for (const File& f : files) if (!s && !strcmp(f.name, p)) return *(const uint32_t*)(uintptr_t)f.at; return -1; }
  bool read(bool s, const char* p, uint32_t o, void* d, uint32_t n) override { for (const File& f : files) if (!s && !strcmp(f.name, p)) return memcpy(d, (const char*)(uintptr_t)f.at + 16 + o, n), bytes += n, true; return false; }
  bool write(const char*, const void*, uint32_t) override { return true; }
  bool rename(const char*, const char*) override { return true; }
  bool remove(const char*) override { return true; }
  uint64_t clock = 0;
  uint32_t bytes = 0;
} emu;
Game* g;
void mark(int k) { ((volatile uint32_t*)0x9FF01000)[k] = 0; }
struct Sit { const char* name; int8_t ep, point; uint8_t foes; int16_t warm; bool watch; };   // watch: sin saltar escenas
const Sit S[] = {{"portada", 0, 0, 0, 60, false}, {"entrada del valle, cinematica", 1, 0, 0, 90, true}, {"plaza al atardecer", 1, 1, 0, 150, false}, {"bar, cinematica", 1, 2, 0, 200, true}, {"bosque de noche", 2, 1, 0, 200, false}, {"casa Vidal, interior", 2, 2, 0, 200, false},
                 {"la linea, con cuatro entidades", 3, 2, 4, 200, false}, {"aserradero, seis entidades", 3, 5, 6, 120, false}, {"la presa", 4, 1, 0, 200, false}, {"sala de turbinas", 4, 3, 2, 200, false}, {"el encargado", 4, 4, 0, 240, false}, {"pueblo de abajo", 5, 2, 0, 200, false},
                 {"pueblo de abajo, seis entidades", 5, 3, 6, 200, false}, {"la Velada", 6, 2, 0, 200, false}, {"carrera por el monte", 3, 2, 0, 330, false}, {"tormenta en la plaza", 1, 1, 0, 120, false}};
constexpr int kSit = sizeof S / sizeof S[0];
}  // namespace
// Pila: se pinta antes de empezar y al final se mira hasta donde ha llegado
__attribute__((noinline)) void paint() { volatile char a[49152]; for (int i = 0; i < 49152; ++i) a[i] = (char)0xA5; }
__attribute__((noinline)) int depth() { volatile char a[49152]; int i = 0; while (i < 49152 && a[i] == (char)0xA5) ++i; return 49152 - i; }
int main() {
  paint();
  host = &emu;
  g = new Game;
  if (!g->begin()) return 1;
  const uint64_t t0 = instret();
  while (g->screen == Screen::Load) { g->update(kFrame), g->overlay(); while (g->background()) {} }
  if (g->screen == Screen::Error) return printf("error: %s\n", g->error), 2;
  const Sit& s = S[arg.scene % kSit];
  printf("%s: carga %.2f s estimados sin contar la lectura; PSRAM %u KB, interna %u KB\n", s.name, (double)(instret() - t0) * 1.7 / 360e6, (unsigned)(bigUsed >> 10), (unsigned)(fastUsed >> 10));
  Robot& bot = *new Robot(*g);
  bot.skip = !s.watch;
  if (s.ep) g->prog = Progress{}, g->prog.unlocked = 6, g->prog.torch = s.ep > 1, g->prog.spares = 3, g->prog.flares = 3, g->prog.canName = s.ep > 1, g->loadPoint(s.ep - 1, s.point, s.point == 0);
  if (arg.detail) g->settings.detail = 0;
  const int warm = s.warm + (int)arg.from, all = warm + (int)arg.frames;
  double sum[5] = {}, worst = 0, idle = 0, snd = 0, bgWorst = 0, bg = 0;
  int n = 0, tri = 0, late = 0, foes = 0, people = 0;
  constexpr double Q = 1.7 / 360e3;
  static int16_t pcm[256];
  float owed = 0;
  for (int f = 0; f < all; ++f) {
    const bool on = f >= warm;
    if (s.ep) bot.step();
    g->cast.calm = maxF2(g->cast.calm, 60);
    if (s.ep == 1 && s.name[0] == 't' && f == 5) g->sc.mood(Mood::Storm, 0);
    if (s.foes && f >= 60 && g->screen == Screen::Play) {       // siempre el mismo numero de entidades alrededor
      int k = 0;
      for (const FoeInst& q : g->cast.foes) k += q.on && q.state != FoeState::Dissolve;
      if (k < s.foes) { static const Foe K[6] = {(Foe)0, (Foe)2, (Foe)0, (Foe)3, (Foe)1, (Foe)0}; static int id = 0; const float a = (float)id * 1.3f; V3 p = g->cast.me().p + fwd(g->cast.camYaw + sinF(a) * .8f) * (6 + (float)(id % 3) * 2); if (world->nearest(p, 4)) g->cast.spawnFoe(90 + id % 8, K[id % 6], p, a, FoeState::Hunt); ++id; }
      g->cast.pack.battery = 100, g->cast.lit = true;
    }
    const uint64_t b0 = instret();
    for (int k = 0; k < 6; ++k) { const uint64_t u = instret(); if (!g->background()) break; const double w = (double)(instret() - u) * Q; if (on && w > bgWorst) bgWorst = w; }
    if (on) bg += (double)(instret() - b0) * Q;
    if (f == warm) profStart(), emu.bytes = 0;
    if (on) mark(0);
    const uint64_t a = instret();
    g->update(kFrame);
    const uint64_t b = instret();
    if (on) mark(2);
    uint64_t c = b, d = b;
    double fill = 0;
    // El sonido va en el nucleo 1 con prioridad: lo que tarda se le quita al dibujo de ese nucleo
    const uint64_t m0 = instret();
    owed += kAudioRate / 30.f;
    while (owed >= 128) g->audio.mix(pcm, 128), owed -= 128;
    const double mixT = (double)(instret() - m0);
    if (g->scene()) {
      const uint64_t g0 = instret();
      g->sc.gfx().geometry(0), g->sc.gfx().geometry(1), c = b + (instret() - g0);
      if (on) mark(3);
      Gfx& G = g->sc.gfx();
      double at[2] = {0, mixT};
      for (int t = 0, top = 0, low = G.strips_ - 1; t < G.strips_; ++t) {
        const int core = at[1] <= at[0] ? 1 : 0, k = core ? low-- : top++;
        G.taken_ = G.strips_ - 1, G.fromTop_ = k;
        const uint64_t u = instret();
        G.raster(0), at[core] += (double)(instret() - u);
      }
      fill = at[0] > at[1] ? at[0] : at[1], idle += on ? fabs(at[0] - at[1]) * Q : 0;
      G.balance((float)((at[0] - at[1]) / fill));
    }
    if (on) mark(4);
    d = instret();
    g->overlay();
    const uint64_t e = instret();
    mark(7);
    const double p[5] = {(double)(b - a) * Q, 0, (double)(c - b) * Q / 1.75, fill * Q * 2 / 1.75, (double)(e - d) * Q}, w = p[0] + p[2] + p[3] + p[4];
    if (arg.detail) g->sc.detail = (float)arg.detail / 100; else if (g->scene()) g->tune((float)w);
    if (on) {
      const int tr = g->sc.gfx().stats().trisOut;
      printf("IMG;%d;%.1f;%.1f;%.1f;%.1f;%.1f;%d;%d\n", f, w, p[0], p[2], p[3], p[4], tr, (int)g->script.stage.cine);
      for (int i = 0; i < 5; ++i) sum[i] += p[i];
      worst = w > worst ? w : worst, ++n, tri = tr > tri ? tr : tri, late += w > 33.3, snd += mixT * Q;
      int k = 0; for (const FoeInst& q : g->cast.foes) k += q.on; foes = k > foes ? k : foes;
      k = 0; for (const Person& q : g->cast.who) k += q.on; people = k > people ? k : people;
    }
    g->perf.add(Phase::Logic, (uint32_t)(p[0] * 1000)), g->perf.add(Phase::Geometry, (uint32_t)(p[2] * 1000)), g->perf.add(Phase::Raster, (uint32_t)(p[3] * 1000)), g->perf.add(Phase::Overlay, (uint32_t)(p[4] * 1000));
    emu.clock += 33333;
  }
  profStop("prof.bin");
  if (arg.shots) hostWrite("foto.565", g->pixels(), kW * kH * 2);
  printf("pila: %d bytes como mucho; sonido %.1f ms y tarea de fondo %.1f ms por imagen (un paso, %.1f como mucho); un nucleo espera al otro %.1f ms; lee %u KB/s\n", depth(), snd / n, bg / n, bgWorst, idle / n, (unsigned)(emu.bytes / 1024 * 30 / n));
  printf("FILA;%s;%d+%d;%.1f;%.1f;%d;%.1f;%.1f;%.1f;%.1f;%d;%.2f;%d\n", s.name, people, foes, (sum[0] + sum[2] + sum[3] + sum[4]) / n, worst, late, sum[0] / n, sum[2] / n, sum[3] / n, sum[4] / n, tri, (double)g->sc.detail, (int)g->screen);
  return 0;
}
