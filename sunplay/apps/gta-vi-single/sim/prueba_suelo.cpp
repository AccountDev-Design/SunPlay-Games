// El suelo de los 1.024 trozos del mapa, visto desde arriba: que no falte ninguno. En la 1.5.1, la pista del aeropuerto estaba rodeada de agujeros
// y por ellos se veia el mar. Y los cimientos: que ninguno se quede corto en una cuesta.
//   prueba_suelo RAIZ [-v]
#include "host.h"
int main(int n, char** v) {
  static Partida P(v[1]);
  Session& s = P.s;
  const bool ver = n > 2;
  static uint8_t cov[52][52];
  auto put = [&](const Mesh& m) {
    for (uint32_t k = 0; k < m.ncl; ++k) {
      const Cluster& c = m.cl[k];
      if (c.flags & (CF_BLEND | CF_SHADOW) || c.pal == s.view.extra().mat[vi::MT_WATER].pal) continue;
      for (int t = 0; t < c.nt; ++t) {
        float x[3], z[3];
        for (int i = 0; i < 3; ++i) { const PVtx& q = m.v[c.vofs + m.idx[c.iofs + (uint32_t)(t * 3 + i)]]; x[i] = (float)q.x * m.scale / 2.25f, z[i] = (float)q.z * m.scale / 2.25f; }
        const float a = (x[1] - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (z[1] - z[0]);
        if (fabsf(a) < 1e-4f) continue;
        const int i0 = std::max(0, (int)(std::min({x[0], x[1], x[2]}) - .6f)), i1 = std::min(51, (int)std::max({x[0], x[1], x[2]})), j0 = std::max(0, (int)(std::min({z[0], z[1], z[2]}) - .6f)), j1 = std::min(51, (int)std::max({z[0], z[1], z[2]}));
        for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
          const float X = (float)i + .5f, Z = (float)j + .5f, e = -1e-3f, w0 = ((x[1] - X) * (z[2] - Z) - (x[2] - X) * (z[1] - Z)) / a, w1 = ((x[2] - X) * (z[0] - Z) - (x[0] - X) * (z[2] - Z)) / a;
          if (w0 >= e && w1 >= e && 1 - w0 - w1 >= e) cov[j][i] = 1;
        }
      }
    }
  };
  int todo = 0, peor = 0, donde = 0, sin = 0, caras = 0, cortos = 0;
  float falta = 0;
  for (int t = 0; t < kSectorsX * kSectorsZ; ++t) {
    const float X = (float)(t % kSectorsX) * kSectorSize, Z = (float)(t / kSectorsX) * kSectorSize;
    s.start({X + 58, vi::mundo->terrain(X + 58, Z + 58) + 2, Z + 58}, 0, 12, 5);
    for (int k = 0; k < 400 && !s.stream.obra.near(t); ++k) P.frame({}, 1 / 30.f, false);
    const vi::NearSlot* q = s.stream.obra.near(t);
    if (!q) { ++sin; continue; }
    memset(cov, 0, sizeof cov), put(q->land), put(q->pave);
    int h = 0;
    for (int j = 0; j < 52; ++j) for (int i = 0; i < 52; ++i) {
      const float x = X + ((float)i + .5f) * 2.25f, z = Z + ((float)j + .5f) * 2.25f;
      const uint8_t g = vi::mundo->cell(x, z);
      const vi::Deck& d = vi::mundo->deck[vi::mundo->ndeck - 1];     // las bocas del tunel son huecos a proposito
      if (d.kind == 1 && fabsf(z - d.z0) < d.half + 14 && ((x > d.x0 - 12 && x < d.x0 + 30) || (x < d.x1 + 12 && x > d.x1 - 30))) continue;
      h += !cov[j][i] && g != vi::G_WATER && g != vi::G_BUILDING;
    }
    if (ver && h) printf("trozo %d,%d: %d casillas sin suelo\n", t % kSectorsX, t / kSectorsX, h);
    todo += h;
    if (h > peor) peor = h, donde = t;
    // Cimientos: lo mas bajo de cada edificio, contra el terreno que tiene al pie
    for (int k = 0; k < q->nbld; ++k) {
      const vi::Building& b = vi::mundo->bld[vi::mundo->bldOf[t] + (uint32_t)k];
      const Mesh& m = q->bld[k];
      if (!m.ncl || b.style == vi::Style::Stilt || b.style == vi::Style::Tanks) continue;
      float low = 1e9f;
      for (uint32_t i = 0; i < m.nv; ++i) low = fminf(low, (float)m.v[i].y * m.scale);
      int nb;
      const vi::Box& o = vi::mundo->boxes((int)vi::mundo->bldOf[t] + k, nb)[0];
      float pie = 1e9f;
      for (int i = 0; i <= 24; ++i) for (int c = 0; c < 4; ++c) {
        const float u = (float)i / 24, e = .3f;
        const V3 w = b.world(c == 0 ? V3{mix(o.x0, o.x1, u), 0, o.z1 + e} : c == 1 ? V3{mix(o.x0, o.x1, u), 0, o.z0 - e} : c == 2 ? V3{o.x1 + e, 0, mix(o.z0, o.z1, u)} : V3{o.x0 - e, 0, mix(o.z0, o.z1, u)});
        if (vi::mundo->loaded(w.x, w.z)) pie = fminf(pie, vi::mundo->terrain(w.x, w.z));
      }
      ++caras;
      const float hueco = low - pie, antes = b.y - 5 - pie;          // si ya faltaba con los cinco metros de antes, no cuenta
      if (hueco > 0 && antes <= 0) ++cortos, falta = fmaxf(falta, hueco);
    }
  }
  const bool ok = !sin && peor < 80 && !cortos;
  printf("  %s falta suelo en %d casillas de 2,25 m de 2.768.896; el trozo con mas, el %d,%d: %d\n", peor < 80 && !sin ? "ok  " : "MAL ", todo, donde % kSectorsX, donde / kSectorsX, peor);
  printf("  %s %d edificios; con los cimientos al aire, %d (hasta %.2f m)\n%s\n", cortos ? "MAL " : "ok  ", caras, cortos, (double)falta, ok ? "OK" : "MAL");
  return !ok;
}
