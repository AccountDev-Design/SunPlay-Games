// Linea 1 a pie y de verdad: se suben las escaleras de las ocho estaciones por las dos puntas, se cruza por debajo de las vias, se toma el tren en el anden y se
// baja en otro. Con las teclas del jugador y sus choques.   prueba_metro CARPETA
#include "host.h"
#include <algorithm>
#include "src/metro.h"
static int bad = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0) { char s[160]; snprintf(s, sizeof s, f, a, b); printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s), bad += !ok; }
static float flat(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
// Anda en linea recta hasta un punto. Devuelve si ha llegado, y lo mas que ha caido de golpe
static bool anda(Partida& P, V3 meta, float seg, float& caida) {
  Session& s = P.s;
  float y = s.player.p.y;
  for (int k = 0; k < (int)(seg * 30); ++k) {
    const V3 d = meta - s.player.p;
    if (hypotf(d.x, d.z) < .55f) return true;
    Input in;
    in.held |= 1u << A_FORWARD;
    s.cam.yaw = atan2f(d.x, d.z);
    P.frame(in, 1 / 30.f, false);
    caida = std::max(caida, y - s.player.p.y), y = s.player.p.y;
  }
  return false;
}
int main(int c, char** v) {
  if (c < 2) return puts("prueba_metro CARPETA"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  s.start({4800, 500, 11800}, 0, 11, 3), s.crece(2), P.settle();
  const WorldData& w = *s.world;
  using namespace vi;
  int suben = 0, cruzan = 0, bajan = 0, pide = 0, dentro = 0;
  float caida = 0;
  for (int e = 0; e < w.nstation; ++e) {
    const Anden a = andenDe(e);
    s.eco.reset();
    for (int n = 0; n < 2; ++n) {
      const float q = n ? 1.f : -1.f, zm = (kE0 + kE1) / 2;
      auto pto = [&](float t, float z) { V3 p = a.world({a.A + q * (a.H + t), 0, z}); return p; };
      s.go(Session::Go::Place, -1, pieEscalera(e, n) + V3{0, .5f, 0}, 0), P.settle();
      s.crowd.clear(), s.crime.clear();
      s.player.p = pieEscalera(e, n);
      pide += s.tren.estacion(s.player.p) == e;
      const bool sube = anda(P, pto(kTramo1 + kDesc / 2, zm), 14, caida) && fabsf(s.player.p.y - a.M) < .4f && anda(P, pto(-4, zm), 14, caida) && fabsf(s.player.p.y - a.R) < .3f;
      suben += sube;
      if (!sube) printf("       %s, punta %s: se queda a %.1f m de la punta, z %.1f, altura %.1f (anden %.1f)\n", s.tren.nombre(e), n ? "norte" : "sur", (double)(q * (a.local(s.player.p).x - a.A) - a.H), (double)a.local(s.player.p).z, (double)s.player.p.y, (double)a.R);
      if (!sube) { const V3 q0 = s.player.p; V3 n; for (float d : {.3f, .6f, .9f}) { const V3 m = norm(pto(-4, zm) - V3{q0.x, pto(-4, zm).y, q0.z}); V3 t = q0 + V3{m.x, 0, m.z} * d; const V3 t0 = t; const bool casa = mundo->collide(t, .3f, 1.7f, &n); V3 u = t0; const bool todo = s.col.push(u, .3f, 1.7f, &n, true); int dk; printf("         a %.1f m: choca con el mundo %d (%.2f), con objetos %d (%.2f), suelo %.1f, tablero %d\n", (double)d, casa, (double)len(t - t0), todo, (double)len(u - t0), (double)mundo->ground(t0.x, t0.z, q0.y, &dk), dk); } }
      dentro += s.tren.enAnden(e, s.player.p) && s.tren.estacion(s.player.p) == e;
      const bool cruza = sube && anda(P, pto(kTramo1 + kDesc / 2, zm), 14, caida) && anda(P, pto(kTramo1 + kDesc / 2, -zm), 14, caida) && anda(P, pto(-5, -zm), 14, caida) && fabsf(s.player.p.y - a.R) < .3f && a.local(s.player.p).z < -kBorde;
      cruzan += cruza;
      if (sube && !cruza) printf("       %s, punta %s: no cruza; x %.1f z %.1f altura %.1f\n", s.tren.nombre(e), n ? "norte" : "sur", (double)(q * (a.local(s.player.p).x - a.A) - a.H), (double)a.local(s.player.p).z, (double)s.player.p.y);
      const bool baja = cruza && anda(P, pto(kTramo1 + kDesc / 2, -zm), 14, caida) && anda(P, pto(kTramo1 + kDesc / 2, zm), 14, caida) && anda(P, pieEscalera(e, n), 16, caida) && fabsf(s.player.p.y - pieEscalera(e, n).y) < .7f;
      bajan += baja;
    }
  }
  puts("Andar por las estaciones");
  check(suben == 16, "de la calle al anden, por las dos puntas de las ocho", "%.0f de 16", suben);
  check(cruzan == 16, "de un anden al otro, por debajo de las vias", "%.0f de 16", cruzan);
  check(bajan == 16, "y de vuelta a la calle", "%.0f de 16", bajan);
  check(pide == 16 && dentro == 16, "se puede tomar el tren al pie de la escalera y en el anden", "%.0f y %.0f", pide, dentro);
  check(caida < .5f, "sin caidas ni atravesar el piso", "%.2f m de golpe como mucho", caida);
  // Ni a la via ni por fuera: se empuja contra el borde y contra el cerramiento
  {
    const Anden a = andenDe(3);
    s.go(Session::Go::Place, -1, a.world({a.A, a.R + .5f, 5}), 0), P.settle(), s.crowd.clear();
    const bool arriba = fabsf(s.player.p.y - a.R) < .3f;
    if (!arriba) printf("       cae a %.1f, anden %.1f, z %.1f\n", (double)s.player.p.y, (double)a.R, (double)a.local(s.player.p).z);
    float x = 0;
    anda(P, a.world({a.A + 6, 0, 0}), 5, x);
    const bool via = a.local(s.player.p).z > kBorde && fabsf(s.player.p.y - a.R) < .3f;
    anda(P, a.world({a.A - 6, 0, 20}), 5, x);
    check(arriba && via && a.local(s.player.p).z < a.zi && fabsf(s.player.p.y - a.R) < .3f, "del anden no se cae ni a la via ni a la calle");
  }
  puts("Viajar");
  int viajes = 0;
  double seg = 0;
  for (int e = 0; e + 1 < w.nstation; e += 2) {
    const int to = w.nstation - 1 - e;
    s.go(Session::Go::Place, -1, s.tren.llegada(e, 1, nullptr) + V3{0, .5f, 0}, 0), P.settle();
    if (s.tren.estacion(s.player.p) != e) continue;
    s.tren.sube(e, to);
    int k = 0;
    for (; k < 30 * 900 && s.tren.viaja(); ++k) P.frame({}, 1 / 30.f, k % 30 == 0);
    P.settle();
    seg += k / 30.;
    viajes += !s.tren.viaja() && s.tren.enAnden(to, s.player.p);
  }
  check(viajes == 4, "se viaja mirando el distrito y se baja en el anden de destino", "%.0f de 4, %.0f s de media", viajes, seg / 4);
  // En una mision se sale ya en la calle, como siempre
  s.tren.pide("Santa Rosa"), s.tren.sube(0, 1);
  for (int k = 0; k < 30 * 400 && s.tren.viaja(); ++k) P.frame({}, 1 / 30.f, k % 30 == 0);
  P.settle();
  check(s.tren.llego() && flat(s.player.p, s.tren.entrada(1)) < 3, "si lo pide una mision, se sale a la calle");
  puts(bad ? "MAL" : "Todo bien");
  return bad != 0;
}
