// Tamano de las mallas que construye la consola, para ajustar los depositos: medir_mallas RAIZ
#include <algorithm>
#include <vector>
#include "host.h"
int main(int, char** v) {
  static Partida P(v[1]);
  const vi::Extra& x = P.s.view.extra();
  vi::Mundo& M = *vi::mundo;
  static vi::Mesher m;
  m.create();
  static uint8_t buf[1 << 20];
  // Todos los sectores a la vez, directamente del archivo
  const int f = P.fs.open("gp4/mundo.bin", false);
  static vi::Sector sec[64];
  for (int i = 0; i < 64; ++i) {
    const WChunk& c = P.w.chunk[i];
    uint8_t* b = (uint8_t*)malloc(c.size);
    for (uint32_t o = 0; o < c.size; o += 65536) P.fs.read(f, c.ofs + o, b + o, std::min<uint32_t>(65536, c.size - o));
    if (!sec[i].attach(b, c.size)) return puts("sector"), 1;
    M.put(i, sec[i]);
  }
  std::vector<uint32_t> near_, det, pave, land, bl;
  for (int s = 0; s < kSectors; ++s) {
    Mesh q;
    uint32_t t = (M.bldOf[s + 1] - M.bldOf[s]) * sizeof(Mesh) + 200 * 8, a = buildPaving(x.mat, s, buf, sizeof buf, q);
    pave.push_back(a), t += a;
    m.begin(x.mat), buildLand(m, s, 1), a = m.finish(buf, sizeof buf, q), land.push_back(a), t += a;
    uint32_t bb = 0;
    for (uint32_t b = M.bldOf[s]; b < M.bldOf[s + 1]; ++b) m.begin(x.mat), buildBuilding(m, (int)b, 1), bb += m.finish(buf, sizeof buf, q);
    bl.push_back(bb), t += bb, near_.push_back(t);
  }
  for (int b = 0; b < M.nbld; ++b) { Mesh q; m.begin(x.mat), buildBuilding(m, b, 0), det.push_back(m.finish(buf, sizeof buf, q)); }
  std::vector<uint32_t> fl, fb;
  for (int s = 0; s < kSectors; ++s) { Mesh q; m.begin(x.mat), buildFar(m, s), fl.push_back(m.finish(buf, sizeof buf, q)); }
  int tall = 0, nv = 0, ncl = 0;
  for (int b = 0; b < M.nbld; ++b) if (P.s.stream.obra.farBuilding(b)) { Mesh q; m.begin(x.mat), buildSilhouette(m, b, {}, true), fb.push_back(m.finish(buf, sizeof buf, q)), ++tall, nv += (int)q.nv, ncl += (int)q.ncl; }
  auto show = [](const char* n, std::vector<uint32_t> a) { std::sort(a.begin(), a.end()); uint64_t s = 0; for (uint32_t k : a) s += k; printf("%-10s media %5.1f KB  mitad %5.1f  90%% %5.1f  99%% %5.1f  mayor %5.1f\n", n, s / 1024. / a.size(), a[a.size() / 2] / 1024., a[a.size() * 9 / 10] / 1024., a[a.size() * 99 / 100] / 1024., a.back() / 1024.); };
  show("trozo", near_), show("suelo", pave), show("relieve", land), show("edificios", bl), show("detalle", det), show("lejos/suelo", fl), show("lejos/casas", fb);
  printf("siluetas %d, %d vertices y %d grupos de media; vista %zu KB\n", tall, nv / tall, ncl / tall, sizeof(WorldView) >> 10);
  // Peor vecindad: los 32 trozos mas cercanos a cada punto
  uint32_t worst = 0;
  for (int j = 0; j < 32; ++j) for (int i = 0; i < 32; ++i) {
    std::vector<std::pair<float, uint32_t>> q;
    for (int b = 0; b < 32; ++b) for (int a = 0; a < 32; ++a) q.push_back({(float)((a - i) * (a - i) + (b - j) * (b - j)), near_[(size_t)(b * 32 + a)]});
    std::sort(q.begin(), q.end());
    uint32_t t = 0;
    for (int k = 0; k < 25; ++k) t += q[(size_t)k].second;
    worst = std::max(worst, t);
  }
  // Huecos grandes: cuantos trozos que no caben en uno pequeno coinciden a la vista desde un mismo punto (205 m), y cuantos en los 90 m que se esperan
  int grandes = 0, cerca = 0;
  for (float z = 30; z < 32 * kSectorSize; z += 40) for (float X = 30; X < 32 * kSectorSize; X += 40) {
    int g = 0, c = 0;
    for (int k = 0; k < kSectors; ++k) {
      if (near_[(size_t)k] <= vi::Obra::kNearSmall) continue;
      const float x0 = (float)(k % 32) * kSectorSize, z0 = (float)(k / 32) * kSectorSize, dx = X - clampf(X, x0, x0 + kSectorSize), dz = z - clampf(z, z0, z0 + kSectorSize), d = dx * dx + dz * dz;
      g += d < 205 * 205, c += d < 90 * 90;
    }
    grandes = std::max(grandes, g), cerca = std::max(cerca, c);
  }
  printf("trozos grandes a la vez: %d a 205 m y %d a 90 m, para %d huecos\n", grandes, cerca, vi::Obra::kNearBig);
  printf("los 25 trozos de alrededor suman como mucho %u KB; lejano %u KB; STri %zu, PVtx %zu, Session %zu KB\n", worst >> 10, P.s.stream.obra.farBytes >> 10, sizeof(STri), sizeof(PVtx), sizeof(Session) >> 10);
}
