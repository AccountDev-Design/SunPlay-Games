// Visor de escenas sueltas: dibuja el mundo desde una camara y guarda un PPM. Para revisar el arte sin jugar.
//   visor RAIZ SALIDA.ppm ANCHO ALTO  X Y Z  AX AY AZ [HORA] [LOD]      (Y negativa: altura sobre el suelo)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "game/storage/posix_fs.h"
#include "game/world/view.h"
#include "gp4/models.h"
using namespace gp4;
namespace gp4 {
size_t gUsed = 0;
void* bigAlloc(size_t n) { gUsed += n; return calloc(1, n + 64); }
void* fastAlloc(size_t n) { return calloc(1, n + 64); }
}  // namespace gp4
int main(int c, char** v) {
  if (c < 11) return puts("visor RAIZ SALIDA ANCHO ALTO X Y Z AX AY AZ [HORA] [LOD]"), 2;
  PosixFs fs(v[1]);
  static WorldData w;
  if (const char* e = w.load(fs, "gp4/mundo.bin")) return puts(e), 1;
  const int64_t n = fs.size("gp4/comun.gp4");
  uint8_t* blob = (uint8_t*)bigAlloc((size_t)n);
  const int f = fs.open("gp4/comun.gp4", false);
  for (int64_t o = 0; o < n; o += 1 << 16) fs.read(f, (uint32_t)o, blob + o, (uint32_t)std::min<int64_t>(1 << 16, n - o));
  static Assets A;
  if (const char* e = A.open(blob, (size_t)n)) return puts(e), 1;
  const int W = atoi(v[3]), H = atoi(v[4]);
  static Gfx g;
  GfxBuffers b;
  b.color = (uint16_t*)bigAlloc(480 * 320 * 2), b.work = (uint16_t*)fastAlloc((size_t)Gfx::workSize(320) * 2), b.lut = (uint16_t*)bigAlloc(A.bank().npal * kLevels * kColors * 2);
  b.maxTris = 26000, b.tris = (STri*)bigAlloc((size_t)b.maxTris * sizeof(STri));
  b.scratch = (uint8_t*)fastAlloc(Gfx::kScratch * 2), b.tables = bigAlloc(Gfx::tablesSize());
  if (!g.begin(W, H, A.bank(), b)) return puts("motor"), 1;
  static Streamer s;
  static WorldView view;
  if (!s.begin(&fs, &w, &A)) return puts("carga"), 1;
  const auto t0 = std::chrono::steady_clock::now();
  if (!s.obra.far(nullptr)) return puts("lejos"), 1;
  const auto t1 = std::chrono::steady_clock::now();
  if (!view.begin(&w, &s, &A)) return puts("vista"), 1;
  Weather wt;
  wt.begin(3, c > 11 ? (float)atof(v[11]) : 10.f), wt.frozen = true;
  const Environment e = wt.environment();
  g.setEnvironment(e);
  Camera cam;
  cam.eye = {(float)atof(v[5]), (float)atof(v[6]), (float)atof(v[7])}, cam.at = {(float)atof(v[8]), (float)atof(v[9]), (float)atof(v[10])};
  cam.zFar = 1100, cam.fovY = 52;
  WorldView::Params p;
  p.lod = c > 12 ? (float)atof(v[12]) : 1, p.night = wt.night(), p.time = 3, p.reach = e.fogEnd;
  for (int i = 0; i < 400; ++i) {
    s.update(cam.eye, {}, norm(cam.at - cam.eye), g, 0);
    if (i == 60) {
      if (cam.eye.y < 0) cam.eye.y = vi::mundo->ground(cam.eye.x, cam.eye.z, 900) - cam.eye.y;
      if (cam.at.y < 0) cam.at.y = vi::mundo->terrain(cam.at.x, cam.at.z) - cam.at.y;
    }
    for (int k = 0; k < 40 && s.step(); ++k) {}
    g.beginFrame(cam), view.draw(g, cam, p), view.flush(g);
    if (i > 90 && s.settled() && !s.obra.pending) break;
  }
  g.endScene(), g.geometry(0), g.geometry(1), g.raster(0);
  const GfxStats st = g.stats();
  printf("%dx%d edificios %d ocultos %d detalle %d objetos %d arboles %d sprites %d trozos %d | obj %d tapados %d tris %d perdidos %d verts %d | lejos %.0f ms %u KB, memoria %zu KB, tarde %d\n", W, H, view.stats.buildings, view.stats.hidden, view.stats.details,
         view.stats.props, view.stats.trees, view.stats.sprites, view.stats.sectors, st.objects, st.occluded, st.trisOut, st.trisDropped, st.verts, std::chrono::duration<double, std::milli>(t1 - t0).count(), s.obra.farBytes >> 10, gUsed >> 10, s.obra.late.load());
  FILE* o = fopen(v[2], "wb");
  if (!o) return 1;
  fprintf(o, "P6 %d %d 255\n", W, H);
  for (int i = 0; i < W * H; ++i) {
    const uint16_t q = b.color[i];
    const uint8_t d[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
    fwrite(d, 1, 3, o);
  }
  fclose(o);
}
