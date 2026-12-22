// El juego COMPLETO (logica, trafico, gente, dibujo y menus) con el codigo maquina RISC-V del P4,
// ejecutando la misma medicion que la opcion "Medir rendimiento" de la placa.
//
// Cuenta instrucciones exactas. El tiempo es una ESTIMACION: instrucciones x CPI / 360 MHz, con el
// dibujo repartido entre dos nucleos. No modela caches, PSRAM ni USB: el margen real es de +-30 %.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "game/game.h"
using namespace gp4;
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
#ifdef PROFILE
void profStart();
void profStop(const char*);
#else
static void profStart() {}
static void profStop(const char*) {}
#endif
void* gp4::bigAlloc(size_t n) { return calloc(1, n); }
void* gp4::fastAlloc(size_t n) {  // en .bss: el modelo de caches lo trata como memoria interna
  alignas(64) static char pool[400 << 10];
  static size_t used;
  n = (n + 63) & ~(size_t)63;
  if (used + n > sizeof pool) return nullptr;
  used += n;
  return pool + used - n;
}
namespace gp4 {
struct GameTest {  // acceso a lo privado del juego solo para medir
  static void start(Game& g) { g.startBench(); }
  static Benchmark& bench(Game& g) { return g.bench_; }
  static bool loaded(Game& g) { return g.loaded_; }
};
}  // namespace gp4
namespace {
constexpr double kCpi = 1.7, kMHz = 360, kDual = 1.75;
struct Arg {  // lo deja el script en la ultima pagina de RAM
  uint32_t first, count, shots, profile;
};
const Arg& arg = *(const Arg*)0x9FF00000;
struct File {
  const char* name;
  uint32_t at, size;
};
// QEMU carga aqui los archivos de la unidad; los tamanos salen de la propia lista de contenido.
File files[] = {{"gp4/contenido.man", 0x98000000, 592}, {"gp4/mundo.gp4", 0x90000000, 0}, {"gp4/comun.gp4", 0x96000000, 0}, {"gp4/audio.gp4", 0x97000000, 0}};
class RamFs : public FileSystem {
 public:
  bool present() override { return true; }
  int open(const char* p, bool w) override {
    if (w) return 9;
    for (int i = 0; i < 4; ++i)
      if (!strcmp(p, files[i].name)) return i;
    return -1;
  }
  int32_t read(int h, uint32_t o, void* p, uint32_t n) override {
    const File& f = files[h];
    if (o >= f.size) return 0;
    if (n > f.size - o) n = f.size - o;
    memcpy(p, (const void*)(uintptr_t)(f.at + o), n);
    return (int32_t)n;
  }
  bool write(int, const void* p, uint32_t n) override { return n < 8192 && (text.assign((const char*)p, n), true); }
  bool close(int) override { return true; }
  int64_t size(const char* p) override {
    const int h = open(p, false);
    return h < 0 ? -1 : files[h].size;
  }
  bool rename(const char*, const char*) override { return false; }
  bool remove(const char*) override { return false; }
  bool mkdir(const char*) override { return true; }
  int list(const char*, char (*)[64], int) override { return 0; }
  bool space(uint64_t& t, uint64_t& f) override { return t = f = 1u << 30, true; }
  std::string text;
};
class Plat : public Platform {
 public:
  FileSystem* usb() override { return &fs; }
  bool loadConfig(void* p, size_t n) override {
    Settings s;
    s.defaults();
    s.introSeen = 1, s.introFor = kContentVersion;
    s.seal();
    return n == sizeof s && (memcpy(p, &s, n), true);
  }
  bool saveConfig(const void*, size_t) override { return true; }
  const char* version() override { return "emulador RISC-V (estimacion)"; }
  uint64_t micros() override { return clock; }
  uint64_t clock = 0;
  RamFs fs;
};
Game game;
Plat plat;
void mark(int k) { ((volatile uint32_t*)0x9FF01000)[k] = 0; }  // fase para tools/qemu/cache.c
uint32_t us(uint64_t n, double cores = 1) { return (uint32_t)((double)n * kCpi / kMHz / cores); }
}  // namespace
int main() {
  const Manifest& m = *(const Manifest*)(uintptr_t)files[0].at;
  for (uint32_t i = 0; i < m.files; ++i)
    for (File& f : files)
      if (!strcmp(f.name + 4, m.file[i].name)) f.size = m.file[i].size;
  if (!game.begin(&plat)) return puts("sin memoria"), 1;
  bool asked = false, begun = false, loaded = false;
  uint64_t io = 0, worstIo = 0;
  int frames = 0, seen = -1;
  float dt = 1 / 30.f;
  for (;;) {
    const bool on = asked && loaded && game.screen == Screen::Bench;
    mark(on ? 0 : 7);
    const uint64_t a = instret();
    game.update(dt, Input{});
    const uint64_t b = instret();
    uint64_t c = b, d = b, e = b;
    if (game.scene()) {
      if (on) mark(1);
      game.gfx()->endScene();
      c = instret();
      if (on) mark(2);
      game.gfx()->geometry(0), game.gfx()->geometry(1);
      d = instret();
      if (on) mark(3);
      game.gfx()->raster(0), game.gfx()->raster(1);
      e = instret();
    }
    if (on) mark(4);
    game.overlay(dt);
    mark(on ? 5 : 7);
    const uint64_t f = instret();
    if (GameTest::bench(game).done() && asked) break;
    PerfMonitor& p = game.perf;
    p.add(Phase::Logic, us(b - a)), p.add(Phase::Prepare, us(c - b)), p.add(Phase::Geometry, us(d - c, kDual)), p.add(Phase::Raster, us(e - d, kDual)), p.add(Phase::Overlay, us(f - e));
    const uint32_t work = us(b - a) + us(c - b) + us(d - c, kDual) + us(e - d, kDual) + us(f - e);
    // La imagen sale en multiplos de 1/60 s y nunca a mas de 30 por segundo
    uint32_t ticks = work / 16667 + 1;
    if (ticks < 2) ticks = 2;
    p.add(Phase::Present, ticks * 16667 - work);
    p.endFrame(ticks * 16667);
    plat.clock += ticks * 16667;
    dt = (float)(ticks > 6 ? 6 : ticks) / 60;
    const uint64_t g = instret();
    while (game.io()) {}
    const uint64_t q = instret() - g;
    io += q, worstIo = q > worstIo ? q : worstIo;
    if (!asked && game.screen == Screen::Launcher && frames > 20) GameTest::start(game), asked = true;
    if (asked && !begun && game.screen == Screen::Bench) begun = true, GameTest::bench(game).start((int)arg.first, (int)arg.count);
    if (asked && GameTest::loaded(game) && game.screen == Screen::Bench) {
      const int k = GameTest::bench(game).index();
      loaded |= GameTest::bench(game).row[k].frames > 5;
      if (k != seen && GameTest::bench(game).row[k].frames > 20) {
        seen = k;
        if (arg.profile) profStart();
        if (arg.shots) {
          char nm[40];
          snprintf(nm, sizeof nm, "qemu_%02d.565", k);
          hostWrite(nm, game.pixels(), 320 * 180 * 2);
        }
      }
    }
    if (++frames > 6000) return puts("no termina"), 1;
  }
  if (arg.profile) profStop("prof.bin");
  while (game.io()) {}
  fwrite(plat.fs.text.data(), 1, plat.fs.text.size(), stdout);
  printf("imagenes %d, carga en segundo plano %.1f M instr (pico %.1f M en una imagen)\n", frames, (double)io / 1e6, (double)worstIo / 1e6);
  return 0;
}
