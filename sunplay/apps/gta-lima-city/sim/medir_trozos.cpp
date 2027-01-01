// Cuanto ocupan las mallas cercanas, las de detalle y las lejanas de cada trozo del distrito: para dimensionar la obra.   medir_trozos RAIZ [CADA]
#include <algorithm>
#include "host.h"
#include "src/obra.h"
int main(int c, char** v) {
  PosixFs fs(v[1]);
  static WorldData w;
  if (const char* e = w.load(fs, "gp4/mundo.bin")) return puts(e), 1;
  const int64_t n = fs.size("gp4/comun.gp4");
  uint8_t* blob = (uint8_t*)bigAlloc((size_t)n);
  const int f = fs.open("gp4/comun.gp4", false);
  for (int64_t o = 0; o < n; o += 1 << 16) fs.read(f, (uint32_t)o, blob + o, (uint32_t)std::min<int64_t>(1 << 16, n - o));
  static Assets A;
  if (const char* e = A.open(blob, (size_t)n)) return puts(e), 1;
  static Streamer s;
  static Gfx g;
  if (!s.begin(&fs, &w, &A)) return puts("carga"), 1;
  const vi::MatRef* mat = ((const vi::Extra*)A.extra())->mat;
  static vi::Mesher m;
  static uint8_t mem[1 << 20];
  std::vector<uint32_t> cerca, det;
  struct Peor { uint32_t n; int sub, land, pave, casas, tirados; };
  std::vector<Peor> peor;
  const int cada = c > 2 ? atoi(v[2]) : 7;
  int fallo = 0, tir = 0, tirDet = 0;
  std::vector<int> col;                            // sectores repartidos por todo el distrito
  for (int h = 0; h < kHojas; ++h) {               // hoja a hoja: solo entonces se sabe que paginas tiene
    const V3 eye{((float)(h % kHojasX) + .5f) * kHojaSize, 500, ((float)(h / kHojasX) + .5f) * kHojaSize};
    for (int i = 0; i < 400 && !w.hojaDe(h); ++i) { s.update(eye, {}, {0, 0, 1}, g, 0); for (int j = 0; j < 4 && s.step(); ++j) {} }
    const Hoja* H = w.hojaDe(h);
    for (int q = 0; H && q < 16; ++q) if (const int i = h % kHojasX * 4 + q % 4, j = h / kHojasX * 4 + q / 4; i < kBigX && j < kBigZ && H->page[q].near.size) col.push_back(j * kBigX + i);
  }
  m.create();
  for (size_t q = 0; q < col.size(); q += (size_t)cada) {
    const int k = col[q];
    const V3 eye{((float)(k % kBigX) + .5f) * kBigSize, 500, ((float)(k / kBigX) + .5f) * kBigSize};
    for (int i = 0; i < 900 && vi::mundo->pageOf(k) < 0; ++i) { s.update(eye, {}, {0, 0, 1}, g, 0); for (int j = 0; j < 10 && s.step(); ++j) {} }
    if (vi::mundo->pageOf(k) < 0) { ++fallo; continue; }
    for (int t = 0; t < 16; ++t) {
      const int sub = (k / kBigX * 4 + t / 4) * kSectorsX + k % kBigX * 4 + t % 4;
      const V3 o = vi::chunkOrigin(sub, vi::chunkY(sub));
      Mesh x;
      Peor p{0, sub, 0, 0, 0, 0};
      p.pave = (int)vi::pavingBytes(sub), p.n = (uint32_t)p.pave;
      m.begin(mat), vi::buildLand(m, sub, 1, o), p.tirados += m.dropped, p.land = (int)(m.count() ? m.finish(mem, sizeof mem, x) : 0), p.n += (uint32_t)p.land;
      for (int h = 0; h < 9; ++h) {
        m.begin(mat), vi::buildGroup(m, sub, h, o, 1), p.tirados += m.dropped, p.casas += (int)(m.count() ? m.finish(mem, sizeof mem, x) : 0);
        m.begin(mat), vi::buildGroup(m, sub, h, o, 0), tirDet += m.dropped;
        if (m.count()) det.push_back((uint32_t)m.finish(mem, sizeof mem, x));
      }
      p.n += (uint32_t)p.casas, tir += p.tirados;
      cerca.push_back(p.n), peor.push_back(p);
    }
  }
  auto linea = [](const char* t, std::vector<uint32_t>& l) { std::sort(l.begin(), l.end()); printf("%-9s %zu piezas; KB: mitad %u, 75%% %u, 90%% %u, 95%% %u, 99%% %u, mayor %u; media %.1f\n", t, l.size(), l[l.size() / 2] >> 10, l[l.size() * 3 / 4] >> 10, l[l.size() * 9 / 10] >> 10, l[l.size() * 19 / 20] >> 10, l[l.size() * 99 / 100] >> 10, l.back() >> 10, [&] { double q = 0; for (uint32_t z : l) q += z; return q / (double)l.size() / 1024; }()); };
  linea("cerca", cerca), linea("detalle", det);
  std::sort(peor.begin(), peor.end(), [](const Peor& a, const Peor& b) { return a.n > b.n; });
  for (int i = 0; i < 8; ++i) printf("  trozo %d (%.0f %.0f): %u KB = suelo %d + relieve %d + casas %d; tirados %d\n", peor[i].sub, (float)(peor[i].sub % kSectorsX) * 117, (float)(peor[i].sub / kSectorsX) * 117, peor[i].n >> 10, peor[i].pave >> 10, peor[i].land >> 10, peor[i].casas >> 10, peor[i].tirados);
  // La zona de 28 trozos alrededor de cada punto: cuanto suma lo que hace falta a la vez
  printf("sin cargar %d; triangulos tirados cerca %d, detalle %d\n", fallo, tir, tirDet);
}
