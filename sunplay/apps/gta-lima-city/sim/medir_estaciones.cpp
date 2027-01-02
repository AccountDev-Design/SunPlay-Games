// Cuanto ocupa la malla de cada estacion de la Linea 1, de cerca y a media distancia: la mesa de trabajo (Obra::kTemp) tiene que darles sitio.   medir_estaciones CARPETA
#include "host.h"
#include "src/metro.h"
#include "src/obra.h"
int main(int c, char** v) {
  if (c < 2) return puts("medir_estaciones CARPETA"), 2;
  static Partida P(v[1]);
  const WorldData& w = *P.s.world;
  const vi::Extra* x = (const vi::Extra*)P.A.extra();
  static vi::Mesher m;
  static uint8_t buf[600 << 10];
  if (!m.create()) return 1;
  int mal = 0;
  P.s.start(vi::entradaDe(0, 0) + V3{0, .5f, 0}, 0, 11, 3), P.settle();
  for (int i = 0; i < w.nstation; ++i) {
    P.s.go(Session::Go::Place, -1, vi::entradaDe(i, 0) + V3{0, .5f, 0}, 0), P.settle();   // con sus piezas: llegan al acercarse
    if (!vi::tieneObra(i)) printf("  MAL  %s: sin obra\n", w.str(w.station[i].name)), ++mal;
    vi::Building b{};
    b.x = w.station[i].x, b.z = w.station[i].z, b.y = w.station[i].y - 9, b.c = 1, b.look = (uint8_t)i, b.style = vi::Style::Estacion, b.w_ = w.station[i].largo, b.d_ = 21;
    for (int l = 0; l < 2; ++l) {
      m.begin(x->mat);
      vi::estacion(m, b, l == 0);
      Mesh M;
      const int n = m.count();
      const uint32_t k = m.finish(buf, sizeof buf, M);
      const bool cabe = k && !m.dropped && k <= vi::Obra::kTemp;
      mal += !cabe;
      printf("  %-4s %-30s %-5s %4d caras, %d fuera, %3u KB de %u\n", cabe ? "ok" : "MAL", w.str(w.station[i].name), l ? "media" : "cerca", n, m.dropped, k >> 10, vi::Obra::kTemp >> 10);
    }
  }
  return puts(mal ? "MAL" : "Todo bien"), mal != 0;
}
