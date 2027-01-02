// Visor de escenas sueltas: dibuja el mundo desde una o varias camaras y guarda un PPM de cada una. Para revisar el arte sin jugar.
//   visor RAIZ CARPETA ANCHO ALTO < planos        plano: NOMBRE X Y Z  AX AY AZ HORA      (Y negativa: altura sobre el suelo)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "game/storage/posix_fs.h"
#include "game/world/view.h"
#include "gp4/models.h"
using namespace gp4;
namespace gp4 {
size_t gUsed = 0, gFast = 0;
void* bigAlloc(size_t n) { gUsed += n; return calloc(1, n + 64); }
void* fastAlloc(size_t n) { gFast += n; return calloc(1, n + 64); }
}  // namespace gp4
int main(int c, char** v) {
  if (c < 5) return puts("visor RAIZ CARPETA ANCHO ALTO < planos"), 2;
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
  b.color = (uint16_t*)bigAlloc(400 * 240 * 2), b.work = (uint16_t*)fastAlloc((size_t)Gfx::workSize(240) * 2), b.lut = (uint16_t*)bigAlloc(A.bank().npal * kLevels * kColors * 2);
  b.maxTris = 26000, b.tris = (STri*)bigAlloc((size_t)b.maxTris * sizeof(STri));
  b.scratch = (uint8_t*)fastAlloc(Gfx::kScratch * 2), b.tables = bigAlloc(Gfx::tablesSize());
  if (!g.begin(W, H, A.bank(), b)) return puts("motor"), 1;
  static Streamer s;
  static WorldView view;
  if (!s.begin(&fs, &w, &A)) return puts("carga"), 1;
  if (!view.begin(&w, &s, &A)) return puts("vista"), 1;
  printf("memoria %zu KB, rapida %zu KB\n", gUsed >> 10, gFast >> 10);
  char nm[64];
  Camera cam;
  float h;
  while (scanf("%63s %f %f %f %f %f %f %f", nm, &cam.eye.x, &cam.eye.y, &cam.eye.z, &cam.at.x, &cam.at.y, &cam.at.z, &h) == 8) {
    Weather wt;
    wt.begin(3, h), wt.frozen = true;
    const Environment e = wt.environment();
    g.setEnvironment(e);
    cam.zFar = 1100, cam.fovY = 52;
    WorldView::Params p;
    p.lod = 1, p.night = wt.night(), p.time = 3, p.reach = e.fogEnd;
    const float ey = cam.eye.y, ay = cam.at.y;
    int i = 0;
    for (; i < 900; ++i) {
      if (ey < 0 && !(nm[0] == 'c' && i >= 40)) cam.eye.y = vi::mundo->terrain(cam.eye.x, cam.eye.z) - ey;
      if (ay < 0 && !(nm[0] == 'c' && i >= 40)) cam.at.y = vi::mundo->terrain(cam.at.x, cam.at.z) - ay;
      if (i == 40 && nm[0] == 'c') {              // desde la calle mas cercana, mirando a lo largo
        float q, l;
        const int ed = w.nearestEdge(cam.eye.x, cam.eye.z, 200, &q, &l);
        if (ed >= 0) {
          const WEdge& E = w.edge[ed];
          V3 dir;
          const float at = clampf(q, 1, E.len - 1), sg = cam.at.x < 0 ? -1.f : 1.f;
          cam.eye = w.along(ed, at, E.hw * .5f, &dir) + V3{0, 1.7f, 0}, cam.at = cam.eye + dir * (sg * 10) + V3{0, .3f, 0};
          printf("%s: tramo clase %d hw %.1f vereda %.2f zona %d\n", nm, E.cls, E.hw, E.sw, E.zone);
        }
      }
      s.update(cam.eye, {}, norm(cam.at - cam.eye), g, 0);
      for (int k = 0; k < 40 && s.step(); ++k) {}
      g.beginFrame(cam), view.draw(g, cam, p), view.flush(g);
      if (i > 110 && s.settled() && !s.obra.pending) break;
    }
    if (nm[0] == 'a') for (int j = -6; j <= 6; ++j) { for (int k = -10; k <= 10; ++k) printf("%2d ", vi::mundo->cell(cam.at.x + (float)k * 2.25f, cam.at.z + (float)j * 2.25f)); puts(""); }   // clases del suelo alrededor
    if (nm[0] == 'a') for (int k = 0; k < vi::kPages; ++k) if (const vi::Page& P = vi::mundo->slot(k); P.sector >= 0) for (int q = 0; q < P.ncasa; ++q) { const vi::Building bb = vi::mundo->casa(vi::Mundo::casaId(k, q)); if (hypotf(bb.x - cam.at.x, bb.z - cam.at.z) < 22) printf("casa %d: %.1f %.1f %.1f de %.1f x %.1f, pisos %d, estilo %d, look %d\n", q, bb.x, bb.y, bb.z, bb.w_, bb.d_, bb.floors, (int)bb.style, bb.look); }
    g.endScene(), g.geometry(0), g.geometry(1), g.raster(0);
    const GfxStats st = g.stats();
    printf("%-14s %3d vueltas | edificios %d ocultos %d detalle %d objetos %d arboles %d sprites %d trozos %d | obj %d tapados %d tris %d perdidos %d verts %d | cerca %u KB detalle %u KB lejos %u KB tarde %d usado %u %u\n", nm, i, view.stats.buildings, view.stats.hidden, view.stats.details,
           view.stats.props, view.stats.trees, view.stats.sprites, view.stats.sectors, st.objects, st.occluded, st.trisOut, st.trisDropped, st.verts, s.obra.nearTop.load() >> 10, s.obra.detailTop.load() >> 10, s.obra.farUsed.load() >> 10, s.obra.late.load(), s.obra.nearUsed.load() >> 10, s.obra.detailUsed.load() >> 10);
    const std::string out = std::string(v[2]) + "/" + nm + ".ppm";
    FILE* o = fopen(out.c_str(), "wb");
    if (!o) return 1;
    fprintf(o, "P6 %d %d 255\n", W, H);
    for (int k = 0; k < W * H; ++k) {
      const uint16_t q = b.color[k];
      const uint8_t d[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
      fwrite(d, 1, 3, o);
    }
    fclose(o);
  }
}
