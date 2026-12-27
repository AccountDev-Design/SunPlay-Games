// Recorre los 127 km de calles con todos los sectores cargados: que el suelo este donde dice la red, seco y sin nada en medio.
//   prueba_calles RAIZ
#include <algorithm>
#include <vector>
#include "host.h"
int main(int, char** v) {
  static Partida P(v[1]);
  vi::Mundo& M = *vi::mundo;
  const int f = P.fs.open("gp4/mundo.bin", false);
  static vi::Sector sec[64];
  for (int i = 0; i < 64; ++i) {
    const WChunk& c = P.w.chunk[i];
    uint8_t* b = (uint8_t*)malloc(c.size);
    for (uint32_t o = 0; o < c.size; o += 65536) P.fs.read(f, c.ofs + o, b + o, std::min<uint32_t>(65536, c.size - o));
    if (!sec[i].attach(b, c.size)) return puts("sector"), 1;
    M.put(i, sec[i]);
  }
  const Lanes& L = P.s.traffic.lanes;
  int bad = 0, n = 0;
  for (int e = 0; e < P.w.nedge; ++e) {
    const WEdge& E = P.w.edge[e];
    int wet = 0, off = 0, hit = 0, m = 0, solid = 0, step = 0;
    int who = -1;
    float worst = 0;
    V3 at;
    for (int dir = 0; dir < (E.oneway ? 1 : 2); ++dir)
      for (int k = 0; k < std::max<int>(1, E.lanes); ++k) {
        const Lane l = Lanes::make(e, dir, k);
        float last = -1e9f;
        for (float s = 1; s < L.length(l); s += 3) {
          const V3 p = L.at(l, s, L.offset(l));
          GroundHit g;
          ++m;
          if (!P.s.col.ground(p.x, p.z, p.y + 1.3f, g)) { ++off; continue; }
          const float d = fabsf(g.y - p.y);
          if (d > worst) worst = d, at = p;
          if (d > .85f) ++off, at = p;
          if (last > -1e8f && fabsf(g.y - last) > .9f) ++step, at = p;  // escalon o pendiente de mas del 30 %
          last = g.y;
          if (P.s.col.water(p.x, p.z, g.y)) ++wet, at = p;
          V3 q{p.x, g.y, p.z};
          if (P.s.col.push(q, .95f, 1.5f)) {
            ++hit, at = p, q = {p.x, g.y, p.z};
            if (P.s.col.push(q, .95f, 1.5f, nullptr, false)) ++solid;  // edificio o peto; si no, mobiliario
            for (int b = 0; b < P.w.nbld; ++b) if ((P.w.bld[b].x - p.x) * (P.w.bld[b].x - p.x) + (P.w.bld[b].z - p.z) * (P.w.bld[b].z - p.z) < P.w.bld[b].radius() * P.w.bld[b].radius()) who = b;
          }
        }
      }
    n += m;
    if (!wet && !off && !hit && !step) continue;
    ++bad;
    printf("tramo %4d clase %d %-24s %.0f m: agua %d, suelo %d (%.1f m), escalon %d, choque %d (%d macizos, edificio %d estilo %d) de %d; en (%.0f %.1f %.0f)\n", e, E.cls, P.w.str(E.name), E.len, wet, off, worst, step, hit, solid, who, who >= 0 ? (int)P.w.bld[who].style : -1, m, at.x, at.y, at.z);
  }
  // Plazas, puertas de locales y lugares
  int spots = 0, doors = 0;
  for (int i = 0; i < P.w.nspot; ++i) {
    const WSpot& q = P.w.spot[i];
    GroundHit g;
    V3 a{q.x, q.y, q.z};
    const bool ok = P.s.col.ground(q.x, q.z, q.y + 1, g) && fabsf(g.y - q.y) < .6f && !P.s.col.push(a, .8f, 1.4f);
    spots += !ok;
  }
  for (int i = 0; i < P.w.npoi; ++i) {
    const V3 o = P.s.outside(P.w.poi[i]);
    V3 a = o;
    GroundHit g;
    if (!P.s.col.ground(o.x, o.z, o.y + 1, g) || P.s.col.push(a, .28f, 1.7f) || g.mat == GM_WATER) ++doors, printf("puerta de %s sin salida\n", P.w.str(P.w.poi[i].name));
  }
  printf("%d puntos; %d tramos con problemas, %d plazas y %d puertas\n%s\n", n, bad, spots, doors, bad || doors ? "MAL" : "OK");
  return bad || doors;
}
