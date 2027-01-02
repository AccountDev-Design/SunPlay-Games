// Escribe gp4/metro.bin: por donde andan los viajeros de la Linea 1, de cada entrada de la calle a cada anden.   caminos CARPETA
//   "MTR1", suma de lo que sigue, estaciones, puntos; por estacion, lado (al norte, al sur) y camino (2): primer punto y cuantos, uint16; puntos: x, z, y int16 en 1/64 m, en los ejes de la estacion
#include "host.h"
#include "anden_ruta.h"
int main(int c, char** v) {
  if (c < 2) return puts("caminos CARPETA"), 2;
  char f[512];
  snprintf(f, sizeof f, "%s/gp4/metro.bin", v[1]);
  constexpr int C = Pasaje::kCaminos;
  auto escribe = [&](uint32_t n, const std::vector<uint16_t>& t, const std::vector<int16_t>& p) {
    std::vector<uint8_t> o(16 + t.size() * 2 + p.size() * 2);
    uint32_t h[4] = {0x3152544D, 0, n, (uint32_t)(p.size() / 3)};
    memcpy(o.data(), h, 16), memcpy(o.data() + 16, t.data(), t.size() * 2);
    if (!p.empty()) memcpy(o.data() + 16 + t.size() * 2, p.data(), p.size() * 2);
    h[1] = crc32(o.data() + 8, o.size() - 8), memcpy(o.data(), h, 16);
    FILE* q = fopen(f, "wb");
    if (!q || fwrite(o.data(), 1, o.size(), q) != o.size()) puts("no se puede escribir"), exit(1);
    fclose(q);
    return o.size();
  };
  int n = 0;
  { PosixFs fs(v[1]); WorldData w; if (const char* e = w.load(fs, "gp4/mundo.bin")) return puts(e), 1; n = w.nstation; }
  std::vector<uint16_t> t((size_t)(n * 2 * C * 2), 0);
  std::vector<int16_t> p;
  if (c < 3) escribe((uint32_t)n, t, p);                    // vacio, para poder empezar la partida
  static Partida P(v[1]);
  Session& s = P.s;
  s.start(vi::entradaDe(0, 0) + V3{0, .5f, 0}, 0, 11, 3), s.crece(2), P.settle();
  static Buscador B;
  if (c > 2) {                                   // solo mirar una: hasta donde se llega desde cada entrada
    const int e = atoi(v[2]);
    s.go(Session::Go::Place, -1, vi::entradaDe(e, 0) + V3{0, .5f, 0}, 0), P.settle();
    for (int k = 0; k < vi::entradas(e); ++k) {
      B.busca(e, k);
      const V3 b = B.a.local(vi::entradaDe(e, k));
      float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
      for (auto& q : B.cola) { V3 w = B.sitio(q.i, q.j); w.y = q.y; w = B.a.local(w); const float o[3] = {w.x, w.y - B.a.o.y, w.z}; for (int i = 0; i < 3; ++i) lo[i] = fminf(lo[i], o[i]), hi[i] = fmaxf(hi[i], o[i]); }
      printf("entrada %d en %.1f %.1f %.1f: %zu casillas, x %.1f..%.1f  y %.1f..%.1f  z %.1f..%.1f  meta %d %d\n", k, b.x, b.z, b.y - B.a.o.y, B.cola.size(), lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], B.meta[0], B.meta[1]);
      // Planta de lo que se alcanza, de metro en metro: la cota, en metros desde el carril
      if (c > 3) for (int z = -30; z <= 30; ++z) { char l[200]; memset(l, '.', 199), l[199] = 0; for (auto& q : B.cola) { const V3 w = B.a.local(B.sitio(q.i, q.j)); if ((int)lroundf(w.z) == z && fabsf(w.x) < 98) { const int h = (int)lroundf(q.y - B.a.o.y); l[(int)lroundf(w.x) + 99] = h >= 0 ? (char)('0' + std::min(h, 9)) : (char)('a' + std::min(-h, 20)); } } puts(l); }
    }
    return 0;
  }
  int faltan = 0, mas = 0;
  for (int e = 0; e < n; ++e) {
    s.go(Session::Go::Place, -1, vi::entradaDe(e, 0) + V3{0, .5f, 0}, 0), P.settle();
    int hay[2] = {0, 0};
    std::vector<std::pair<float, std::vector<V3>>> todos[2];   // por lado, del mas corto al mas largo
    for (int k = 0; k < vi::entradas(e); ++k) {
      B.busca(e, k);
      for (int l = 0; l < 2; ++l) {
        if (B.meta[l] < 0) continue;
        const std::vector<V3> r = Buscador::estira(B.ruta(l));
        float m = 0;
        for (size_t i = 1; i < r.size(); ++i) m += hypotf(r[i].x - r[i - 1].x, r[i].z - r[i - 1].z);
        todos[l].push_back({m, r});
      }
    }
    for (int l = 0; l < 2; ++l) {
      std::sort(todos[l].begin(), todos[l].end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      for (const auto& [m, r] : todos[l]) {
        if (hay[l] == C || m > todos[l][0].first + 60) break;   // por la puerta de enfrente habria que cruzar la avenida
        mas = std::max(mas, (int)r.size());
        if (r.size() > Pasaje::kPuntos) { printf("  %s: camino de %zu puntos\n", s.tren.nombre(e), r.size()); continue; }
        uint16_t* q = t.data() + ((e * 2 + l) * C + hay[l]++) * 2;
        q[0] = (uint16_t)(p.size() / 3), q[1] = (uint16_t)r.size();
        for (V3 w : r) { const V3 a = B.a.local(w); p.push_back((int16_t)lroundf(a.x * 64)), p.push_back((int16_t)lroundf(a.z * 64)), p.push_back((int16_t)lroundf((a.y - B.a.o.y) * 64)); }
      }
    }
    printf("  %-32s %d entradas; al anden norte %d, al sur %d\n", s.tren.nombre(e), vi::entradas(e), hay[0], hay[1]);
    faltan += !hay[0] + !hay[1];
  }
  const size_t z = escribe((uint32_t)n, t, p);
  printf("metro.bin: %zu bytes, %zu puntos, el camino mas largo de %d; %d andenes sin camino\n", z, p.size() / 3, mas, faltan);
  return faltan != 0;
}
