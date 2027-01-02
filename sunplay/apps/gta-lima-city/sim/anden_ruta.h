#pragma once
// De la calle al anden, buscando casilla a casilla con el mismo suelo y los mismos choques que tiene el jugador. Lo usan caminos.cpp, que escribe gp4/metro.bin, y prueba_metro.cpp
#include <algorithm>
#include <vector>
#include "src/metro.h"
struct Buscador {
  static constexpr float D = .3f;                // casilla
  static constexpr int NX = 1000, NZ = 400;      // 300 x 120 m
  struct Nudo { int16_t i, j; float y; int de; };
  std::vector<Nudo> cola;
  std::vector<uint8_t> visto;                    // por casilla y altura, de metro y medio en metro y medio
  vi::Anden a;
  int e = -1, meta[2] = {-1, -1};
  float y0 = 0;
  V3 sitio(int i, int j) const { return a.world({((float)i - NX / 2) * D + a.A, 0, ((float)j - NZ / 2) * D}); }
  static bool libre(V3 p, float r) { V3 q = p; return !vi::mundo->collide(q, r, 1.75f) || hypotf(q.x - p.x, q.z - p.z) <= .02f; }
  void mete(int i, int j, float y, int de) {
    if (i < 0 || j < 0 || i >= NX || j >= NZ) return;
    V3 p = sitio(i, j);
    const float h = vi::mundo->ground(p.x, p.z, y);
    if (fabsf(h - y) > .33f) return;         // por el pie de la escalera, no por un lado
    uint8_t& k = visto[((size_t)j * NX + (size_t)i) * 16 + (size_t)std::clamp((int)((h - y0) / 1.5f), 0, 15)];
    if (k) return;
    p.y = h;
    if (!libre(p, .3f)) return;
    k = 1, cola.push_back({(int16_t)i, (int16_t)j, h, de});
  }
  // Desde la entrada `k` de la estacion `est`. La ciudad de alrededor tiene que estar cargada
  void busca(int est, int k) {
    e = est, a = vi::andenDe(e), meta[0] = meta[1] = -1;
    visto.assign((size_t)NX * NZ * 16, 0), cola.clear();
    const V3 boca = vi::entradaDe(e, k), b = a.local(boca);
    y0 = fminf(boca.y, a.o.y) - 6;
    for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di) mete((int)((b.x - a.A) / D) + NX / 2 + di, (int)(b.z / D) + NZ / 2 + dj, vi::mundo->ground(boca.x, boca.z, boca.y + 1), -1);
    for (size_t n = 0; n < cola.size(); ++n) {
      const Nudo q = cola[n];
      const float z = ((float)q.j - NZ / 2) * D, x = ((float)q.i - NX / 2) * D;
      if (fabsf(q.y - a.R) < .03f && fabsf(z) > vi::kBorde + .7f && fabsf(z) < vi::kBorde + 1.3f && fabsf(x) < a.H - 2) if (int& m = meta[z > 0]; m < 0) m = (int)n;
      for (auto [di, dj] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) mete(q.i + di, q.j + dj, q.y, (int)n);
    }
  }
  std::vector<V3> ruta(int lado) const {         // de la calle al anden, casilla a casilla, en la ciudad
    std::vector<V3> r;
    for (int k = meta[lado]; k >= 0; k = cola[(size_t)k].de) { V3 p = sitio(cola[(size_t)k].i, cola[(size_t)k].j); p.y = cola[(size_t)k].y, r.push_back(p); }
    std::reverse(r.begin(), r.end());
    return r;
  }
  static bool recto(V3 p, V3 q, float r) {       // se anda en linea recta sin tocar nada
    const float l = hypotf(q.x - p.x, q.z - p.z);
    const int n = (int)(l / .15f) + 1;
    float y = p.y;
    for (int k = 1; k <= n; ++k) {
      const float t = (float)k / (float)n;
      V3 m{p.x + (q.x - p.x) * t, 0, p.z + (q.z - p.z) * t};
      m.y = vi::mundo->ground(m.x, m.z, y);
      if (fabsf(m.y - y) > .3f || !libre(m, r)) return false;
      y = m.y;
    }
    return fabsf(y - q.y) < .3f;
  }
  static std::vector<V3> estira(const std::vector<V3>& r) {   // las mismas vueltas con los menos puntos posibles
    std::vector<V3> s;
    if (r.empty()) return s;
    s.push_back(r[0]);
    for (size_t i = 0; i + 1 < r.size();) {
      size_t best = i + 1;
      for (size_t j = i + 2, mal = 0; j < r.size() && mal < 12; ++j) if (recto(r[i], r[j], .27f)) best = j, mal = 0; else ++mal;
      s.push_back(r[best]), i = best;
    }
    return s;
  }
};
