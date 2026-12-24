// NEON REQUIEM con el codigo maquina RISC-V del P4 dentro de QEMU: cuenta instrucciones por fase en catorce
// situaciones. El tiempo es una ESTIMACION (instrucciones x 1,7 / 360 MHz; dibujo entre dos nucleos,
// franja a franja, y un 14 % mas lentos cuando trabajan a la vez).
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include "game.h"
using namespace nr;
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
#ifdef PROFILE
void profStart();
void profStop(const char*);
#else
static void profStart() {}
static void profStop(const char*) {}
#endif
namespace nr { struct Probe { static void view(Game& g, float y, float p) { g.yaw_ = y, g.pitch_ = p; } static float yaw(Game& g) { return g.yaw_; } }; }
namespace {
struct Arg { uint32_t scene, frames, shots, npcs, hp, from; };   // hp: vida del jugador, 0 = entera; from: imagenes de mas antes de medir
const Arg& arg = *(const Arg*)0x9FF00000;
struct File { const char* name; uint32_t at; };
const File files[] = {{"ciudad.bin", 0x90000000}, {"comun.gp4", 0x91000000}, {"audio.bin", 0x92000000}};  // antes de cada uno, su tamano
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
  bool read(bool, const char* p, uint32_t o, void* d, uint32_t n) override { for (const File& f : files) if (!strcmp(f.name, p)) return memcpy(d, (const char*)(uintptr_t)f.at + 16 + o, n), true; return false; }
  bool write(const char*, const void*, uint32_t) override { return true; }
  bool rename(const char*, const char*) override { return true; }
  bool remove(const char*) override { return true; }
  uint64_t clock = 0;
} emu;
Game* g;
int strips = 0;
// Se planta en el combate mas cercano al barrio de la escena, mira hacia el enemigo y dispara; en la segunda, ademas, explota algo
void front(float x, float z, bool blasts, int f) {
  World& w = g->world;
  Actor& a = w.me();
  static int who = -1;
  if (f % 90 == 0) {
    who = -1;
    float bd = 1e18f;
    for (int i = 1; i < w.nActors; ++i) { const Actor& b = w.a_[i]; if (!b.alive || b.car >= 0 || b.target < 0 || w.sq_[b.squad].team == 1) continue; const float d = dist2(b.p, {x, 0, z}) + (w.now - b.shotT < 2 ? 0 : 1e4f); if (d < bd) bd = d, who = i; }
    if (who >= 0) { V3 p = w.a_[who].p; w.freeSpot(p, 9, 16), a.p = p, a.v = {}, w.tierT_ = 0; }
  }
  if (who >= 0) nr::Probe::view(*g, yawTo(a.p, w.a_[who].p) + .25f * sinF((float)f * .05f), -.05f);
  a.bag.mag[0] = 30, a.bag.cur = 0, a.stun = 0;
  g->input.button(0, f % 24 < 14, (uint64_t)f * 33333);
  if (blasts && f % 45 == 20) w.explode(a.p + fwd(Probe::yaw(*g)) * 11, 3, 1, -1);
  if (blasts && f % 90 == 1) { int k = -1; float bd = 1e18f; for (int i = 0; i < w.nCars; ++i) if (w.car_[i].state == Traffic::Parked) { const float d = dist2(w.car_[i].p, a.p); if (d < bd) bd = d, k = i; } if (k >= 0) { Vehicle& c = w.car_[k]; c.p = a.p + fwd(Probe::yaw(*g) + .35f) * 10, c.p.y = city->ground(c.p.x, c.p.z, c.p.y + 1), c.fuse = 5, c.fuse0 = 12; } }
}
void mark(int k) { ((volatile uint32_t*)0x9FF01000)[k] = 0; }
struct Scene_ { const char* name; float x, z, yaw, turn; uint8_t mode, sky, car; };
const Scene_ S[14] = {{"Neo Central, giro", 880, 1090, 200, 25, 0, 0, 0}, {"Neo Central, lluvia", 880, 1090, 20, 25, 0, 1, 0}, {"Red District, giro", 480, 1300, 40, 25, 0, 0, 0}, {"Industrial-09, giro", 1500, 1500, 0, 25, 0, 0, 0}, {"Crystal Heights, giro", 1560, 640, 200, 25, 0, 2, 0}, {"Black Mountains, mirador", 1100, 330, 180, 20, 0, 0, 0},
                      {"Corporate Zone, giro", 560, 720, 90, 25, 0, 0, 0}, {"en deportivo por el centro", 880, 1090, 0, 0, 0, 0, 2}, {"Endless Survival, tiroteo", 880, 1090, 0, 25, 1, 0, 0}, {"Arena, tiroteo", 880, 1090, 0, 25, 4, 1, 0}, {"menu principal", 0, 0, 0, 0, 9, 0, 0}, {"introduccion, vista aerea", 0, 0, 0, 0, 8, 0, 0}, {"frente en Neo Central", 880, 1090, 0, 0, 5, 0, 0}, {"frente en Red District, explosiones", 480, 1300, 0, 0, 6, 0, 0}};
}  // namespace
// Pila: se pinta antes de empezar y al final se mira hasta donde ha llegado
__attribute__((noinline)) void paint() { volatile char a[49152]; for (int i = 0; i < 49152; ++i) a[i] = (char)0xA5; }
__attribute__((noinline)) int depth() { volatile char a[49152]; int i = 0; while (i < 49152 && a[i] == (char)0xA5) ++i; return 49152 - i; }
int main() {
  paint();
  host = &emu;
  g = new Game;
  if (!g->begin()) return 1;
#ifdef STRIPS
  strips = STRIPS;
#endif
  const uint64_t t0 = instret();
  while (g->screen == Screen::Load) g->update(kFrame), g->overlay();
  if (g->screen == Screen::Error) return printf("error: %s\n", g->error), 2;
  const Scene_& s = S[arg.scene % 14];
  if (strips) g->scene3d.gfx().strips_ = strips, g->scene3d.gfx().cut();
  printf("%s: carga %.2f s estimados; PSRAM %u KB, interna %u KB\n", s.name, (double)(instret() - t0) * 1.7 / 360e6, (unsigned)(bigUsed >> 10), (unsigned)(fastUsed >> 10));
  if (s.mode < 8) {
    Rules r;
    r.mode = (Mode)s.mode, r.sky = (Sky)s.sky, r.level = Level::Veteran, r.squad = 3, r.district = 0;
    g->settings.npcs = (uint16_t)arg.npcs;
    if (s.mode > 4) r.mode = Mode::Endless;
    g->startMatch(r);
    Actor& a = g->world.me();
    if (s.x > 0 && (s.mode == 0 || s.mode > 4)) a.p = {s.x, g->map.terrain(s.x, s.z) + .3f, s.z};
    if (s.car) for (int i = 0; i < g->world.nCars; ++i) if (g->world.car_[i].state == Traffic::Parked && dist2(g->world.car_[i].p, a.p) < 250 * 250) { g->world.enterCar(0, i, 0); break; }
    Probe::view(*g, s.yaw * PI / 180, -.04f);
  } else g->open(s.mode == 8 ? Screen::Intro : Screen::Main);
  const int warm = (s.mode == 1 || s.mode == 4 ? 240 : s.mode == 5 || s.mode == 6 ? 450 : 60) + (int)arg.from, all = warm + (int)arg.frames;
  double sum[5] = {}, worst = 0, ai = 0, idle = 0;
  int n = 0, tri = 0, late = 0;
  for (int f = 0; f < all; ++f) {
    const bool on = f >= warm;
    if (s.mode < 8) {
      g->world.me().hp = arg.hp ? (float)arg.hp : 100;
      if (s.mode == 5 || s.mode == 6) front(s.x, s.z, s.mode == 6, f);
      else if (!s.car) Probe::view(*g, Probe::yaw(*g) + s.turn * PI / 180 / 30, -.04f);
      if (s.car && f == 1) g->input.key(0x1A, true, 1);
      if (s.mode && s.mode < 5 && f % 20 == 0) g->input.key(KEY_MOUSE, f % 40 == 0, 1);
    }
    while (g->background()) {}
    if (f == warm) profStart();
    if (on) mark(0);
    const uint64_t a = instret();
    g->update(kFrame);
    const uint64_t b = instret();
    if (on) mark(2);
    uint64_t c = b, d = b, rest = b;
    double fill = 0;
    if (g->scene()) {
      g->scene3d.gfx().geometry(0), g->scene3d.gfx().geometry(1), c = instret();
      if (on) mark(3);
      g->later(), rest = instret();   // en la consola, a la vez que el otro nucleo dibuja
      ai += on ? (double)(rest - c) * 1.7 / 360e3 : 0;
      // Cada franja por separado, para repartirlas como en la consola: el nucleo 0 llega tarde (viene de la IA) y toma desde
      // arriba; el 1, desde abajo; la que queda, para el que antes acabe
      Gfx& G = g->scene3d.gfx();
      double at[2] = {(double)(rest - c), 0};
      for (int t = 0, top = 0, low = G.strips_ - 1; t < G.strips_; ++t) {
        const int core = at[1] <= at[0] ? 1 : 0, k = core ? low-- : top++;
        G.taken_ = G.strips_ - 1, G.fromTop_ = k;
        const uint64_t u = instret();
        G.raster(0), at[core] += (double)(instret() - u);
      }
      d = instret(), fill = at[0] > at[1] ? at[0] : at[1];
      idle += on ? fabs(at[0] - at[1]) * 1.7 / 360e3 : 0;
      G.balance((float)((at[0] - at[1]) / fill));
    }
    if (on) mark(4);
    g->overlay();
    const uint64_t e = instret();
    mark(7);
    const double q = 1.7 / 360e3, p[5] = {(double)(b - a) * q, 0, (double)(c - b) * q / 1.75, fill * q * 2 / 1.75, (double)(e - d) * q};
    const double w = p[0] + p[2] + p[3] + p[4];
    if (on) printf("IMG;%d;%.1f;%.1f;%.1f;%.1f;%.1f;%d;%d\n", f, w, p[0], p[2], p[3], p[4], g->scene3d.gfx().stats().trisOut, 0);
    if (on) { for (int i = 0; i < 5; ++i) sum[i] += p[i]; worst = w > worst ? w : worst, ++n, tri = g->scene3d.gfx().stats().trisOut > tri ? g->scene3d.gfx().stats().trisOut : tri, late += w > 33.3; }
    g->perf.add(Phase::Logic, (uint32_t)(p[0] * 1000)), g->perf.add(Phase::Geometry, (uint32_t)(p[2] * 1000)), g->perf.add(Phase::Raster, (uint32_t)(p[3] * 1000)), g->perf.add(Phase::Overlay, (uint32_t)(p[4] * 1000));
    emu.clock += 33333;
  }
  profStop("prof.bin");
  if (arg.shots) hostWrite("foto.565", g->pixels(), kW * kH * 2);
  const auto& st = g->world.stats;
  printf("pila: %d bytes como mucho; IA %.1f ms en un nucleo; un nucleo espera al otro %.1f ms; jugador en %.1f %.1f; %ld disparos suyos y %ld de NPC\n", depth(), ai / n, idle / n, g->world.me().p.x, g->world.me().p.z, (long)g->world.stats.shots, (long)g->world.stats.npcShots);
  printf("FILA;%s;%d;%.1f;%.1f;%d;%.1f;%.1f;%.1f;%.1f;%d;%d/%d/%d;%.2f\n", s.name, (int)g->world.rules.npcs, (sum[0] + sum[2] + sum[3] + sum[4]) / n, worst, late, sum[0] / n, sum[2] / n, sum[3] / n, sum[4] / n, tri, st.near, st.mid, st.far, (double)g->scene3d.detail);
  return 0;
}
