// Recorre los 127 km de calles con todos los sectores cargados: que el suelo este donde dice la red, seco y sin nada en medio.
//   prueba_calles RAIZ
#include <algorithm>
#include <vector>
#include "host.h"
#include "bot.h"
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
  struct Bump { int e; float s; };
  std::vector<Bump> bumps;                       // solo un desnivel: lo decide un coche, al final
  for (int e = 0; e < P.w.nedge; ++e) {
    const WEdge& E = P.w.edge[e];
    int wet = 0, off = 0, hit = 0, m = 0, solid = 0, step = 0;
    int who = -1;
    float bs = 0;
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
          if (last > -1e8f && fabsf(g.y - last) > .9f) ++step, at = p, bs = dir ? E.len - s : s;  // escalon o pendiente de mas del 30 %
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
    if (step && !wet && !off && !hit) bumps.push_back({e, bs}); else ++bad;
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
  for (const Bump& b : bumps)                    // de 70 m antes a 70 m despues, en los dos sentidos
    for (int dir = 0; dir < 2; ++dir) {
      const Lane l = Lanes::make(b.e, dir, 0);
      const float c = dir ? L.length(l) - b.s : b.s, a0 = clampf(c - 70, 4, L.length(l) - 5), a1 = clampf(c + 70, 4, L.length(l) - 5);
      const V3 from = L.at(l, a0, L.offset(l)), to = L.at(l, a1, L.offset(l));
      P.s.start(from + V3{0, 1, 0}, 0, 12, 3), P.settle();
      Bot bot;
      Input in;
      bool ok = false;
      int f = 0;
      for (; f < 60 * 30 && !ok; ++f) {
        bot.taps = 0, bot.wait -= 1 / 30.f, in.lookX = in.lookY = 0;
        ok = bot.reach(P.s, in, 1 / 30.f, to, 9, true, false) && P.s.player.driving();
        Input q = in;
        q.held |= bot.taps, q.pressed = bot.taps;
        if (q.hit(A_VEHICLE) && P.s.player.state == PState::Foot) P.s.player.tryEnter();   // en el juego lo hace Game
        P.frame(q, 1 / 30.f, false);
      }
      const int car = P.s.player.car();
      printf("  desnivel del tramo %d, sentido %d: el coche %s en %d s, salud %.0f\n", b.e, dir, ok ? "pasa" : "NO PASA", f / 30, car >= 0 ? P.s.cars[car].health : 0);
      bad += !ok;
    }
  printf("%d puntos; %d tramos con problemas, %d plazas y %d puertas\n%s\n", n, bad, spots, doors, bad || doors ? "MAL" : "OK");
  return bad || doors;
}
