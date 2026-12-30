#pragma once
// La consola en el PC: el juego completo, sin hilos. Cada imagen lee mandos, avanza, dibuja y deja trabajar a la tarea de archivos.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "game/game.h"
#include "game/storage/posix_fs.h"
namespace gp4 {
size_t gUsed = 0, gFast = 0;
void* bigAlloc(size_t n) { gUsed += n; return calloc(1, n + 64); }
void* fastAlloc(size_t n) { gFast += n; return calloc(1, n + 64); }
}  // namespace gp4
using namespace gp4;
inline double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
class Unidad : public PosixFs {  // se puede desconectar
 public:
  using PosixFs::PosixFs;
  bool on = true;
  bool present() override { return on; }
  int32_t read(int h, uint32_t o, void* p, uint32_t n) override { return on ? PosixFs::read(h, o, p, n) : -1; }
  int open(const char* p, bool w) override { return on ? PosixFs::open(p, w) : -1; }
  bool write(int h, const void* p, uint32_t n) override { return on && PosixFs::write(h, p, n); }
};
struct Consola : Platform {
  Unidad fs;
  Game g;
  std::vector<uint8_t> cfg;
  bool left = false;
  uint64_t us = 0;
  uint32_t load = 0;                 // microsegundos que se finge que cuesta cada imagen, para probar el detalle automatico
  int frames = 0;
  bool amplia = false;
  explicit Consola(const char* root) : fs(root) {}
  FileSystem* usb() override { return &fs; }
  bool loadConfig(void* p, size_t n) override { return cfg.size() == n && (memcpy(p, cfg.data(), n), true); }
  bool saveConfig(const void* p, size_t n) override { cfg.assign((const uint8_t*)p, (const uint8_t*)p + n); return true; }
  const char* version() override { return "sim"; }
  uint64_t micros() override { return us; }
  bool hosted() override { return true; }
  void leave() override { left = true; }
  bool begin(bool instant = true) {
    g.instant = instant;
    if (!g.begin(this)) return false;
    for (int i = 0; i < 4000 && !(g.ready() && g.screen != Screen::Boot); ++i) frame({}, false);
    return g.ready();
  }
  void frame(const Input& in, bool draw = true) {
    const float dt = 1 / 30.f;
    us += 33333, ++frames;
    g.perf.add(Phase::Raster, load), g.perf.endFrame(load ? load : 20000, g.budget());
    g.update(dt, in);
    if (draw && g.scene()) { Gfx& x = *g.gfx(); x.endScene(), x.geometry(0), x.geometry(1), x.raster(0), x.raster(1); }
    g.overlay(dt);
    if (amplia) g.r.ampliaSolo();    // como la placa: lo ultimo, con la interfaz ya puesta. En modo nitido, la imagen de w() x h() se pierde al ampliar
    for (int k = 0; k < 10 && g.io(); ++k) {}
    int16_t pcm[735];
    g.audio.mix(pcm, 735);           // una imagen de sonido
    if (sink) sink->insert(sink->end(), pcm, pcm + 735);
  }
  std::vector<int16_t>* sink = nullptr;
  void wait(float sec, bool draw = false) { for (int i = 0; i < (int)(sec * 30); ++i) frame({}, draw || i % 10 == 0); }
  void tap(Action a) { Input in; in.held = in.pressed = 1u << a; frame(in); frame({}); }
  bool settle(float sec = 20) {      // hasta que acabe el fundido y este todo cargado
    for (int i = 0; i < (int)(sec * 30); ++i) { frame({}, i % 8 == 0); if (i > 8 && !g.s->moving() && g.s->ready()) return true; }
    return false;
  }
  void shot(const char* path) {
    FILE* o = fopen(path, "wb");
    if (!o) return;
    const int W = g.r.w(), H = g.r.h();
    fprintf(o, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; ++i) { const uint16_t q = g.pixels()[i]; const uint8_t d[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)}; fwrite(d, 1, 3, o); }
    fclose(o);
  }
};
