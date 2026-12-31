#pragma once
// Lo que comparten el simulador y las pruebas: memoria contada, partida sin menus y capturas.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "game/session.h"
#include "game/storage/posix_fs.h"
namespace gp4 {
size_t gUsed = 0, gFast = 0;
void* bigAlloc(size_t n) { gUsed += n; return calloc(1, n + 64); }
void* fastAlloc(size_t n) { gFast += n; return calloc(1, n + 64); }
}  // namespace gp4
using namespace gp4;
inline double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline void ppm(const char* path, const uint16_t* px, int W, int H) {
  FILE* o = fopen(path, "wb");
  if (!o) return;
  fprintf(o, "P6 %d %d 255\n", W, H);
  for (int i = 0; i < W * H; ++i) {
    const uint16_t q = px[i];
    const uint8_t d[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
    fwrite(d, 1, 3, o);
  }
  fclose(o);
}
struct Partida {
  PosixFs fs;
  WorldData w;
  Assets A;
  Renderer r;
  Session s;
  explicit Partida(const char* root) : fs(root) {
    auto die = [](const char* e) { puts(e), exit(1); };
    auto lap = [this](const char* n) { printf("  %-22s %6zu KB\n", n, (gUsed - last) >> 10), last = gUsed; };
    if (!r.create(kMaxPal)) die("motor");
    lap("motor");
    if (const char* e = w.load(fs, "gp4/mundo.bin")) die(e);
    if (const char* e = w.loadFolk(fs, "gp4/poblacion.bin")) die(e);
    lap("mundo");
    const int64_t n = fs.size("gp4/comun.gp4");
    uint8_t* blob = (uint8_t*)bigAlloc((size_t)n);
    const int f = fs.open("gp4/comun.gp4", false);
    for (int64_t o = 0; o < n; o += 1 << 16) fs.read(f, (uint32_t)o, blob + o, (uint32_t)(n - o < 1 << 16 ? n - o : 1 << 16));
    fs.close(f);
    if (const char* e = A.open(blob, (size_t)n)) die(e);
    if (!r.attach(A.bank())) die("paletas");
    lap("recursos comunes");
    if (const char* e = s.begin(&fs, &A, &w, &r)) die(e);
    lap("partida");
    printf("  total %zu KB, rapida %zu KB\n", gUsed >> 10, gFast >> 10);
  }
  void frame(const Input& in, float dt = 1 / 30.f, bool draw = true) {
    s.step(dt, in, true);
    for (int k = 0; k < 12 && s.stream.step(); ++k) {}
    if (!draw) return;
    s.drawPlay();
    Gfx& g = *r.gfx;
    g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
  }
  bool settle() {
    for (int i = 0; i < 900; ++i) {
      frame({}, 1 / 30.f, i > 5);
      if (i > 60 && !s.moving() && s.ready()) return true;
    }
    return false;
  }
  void shot(const char* p) { ppm(p, r.gfx->pixels(), r.w(), r.h()); }
  size_t last = 0;
};
