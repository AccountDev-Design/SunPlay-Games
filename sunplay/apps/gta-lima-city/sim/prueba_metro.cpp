// Linea 1 a pie y de verdad: en cada estacion se entra desde la calle, se pasan los torniquetes, se sube a los dos andenes y se vuelve. Con
// las teclas del jugador y sus choques.   prueba_metro CARPETA [ESTACION]
#include "host.h"
#include <algorithm>
#include <vector>
#include "anden_ruta.h"
static int bad = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0) { char s[160]; snprintf(s, sizeof s, f, a, b); printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s), bad += !ok; }
// Anda en linea recta hasta un punto. Devuelve si ha llegado, y lo mas que ha caido de golpe
static bool anda(Partida& P, V3 meta, float seg, float& caida, float cerca = .55f) {
  Session& s = P.s;
  float y = s.player.p.y;
  for (int k = 0; k < (int)(seg * 30); ++k) {
    const V3 d = meta - s.player.p;
    if (hypotf(d.x, d.z) < cerca) return true;
    Input in;
    in.held |= 1u << A_FORWARD;
    s.cam.yaw = atan2f(d.x, d.z);
    P.frame(in, 1 / 30.f, false);
    caida = std::max(caida, y - s.player.p.y), y = s.player.p.y;
  }
  return false;
}
int main(int c, char** v) {
  if (c < 2) return puts("prueba_metro CARPETA [PRIMERA] [ULTIMA]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  const WorldData& w = *s.world;
  using namespace vi;
  const int de = c > 2 ? atoi(v[2]) : 0, a_ = c > 3 ? atoi(v[3]) : c > 2 ? de : w.nstation - 1;
  s.start(entradaDe(de, 0) + V3{0, .5f, 0}, 0, 3, 3), s.crece(2), P.settle();   // de madrugada: casi sin gente en medio
  // Cada estacion, entera: desde la calle, por la entrada y los torniquetes, hasta los dos andenes; y de vuelta. El camino se busca casilla a casilla con el mismo suelo y los mismos
  // choques que tiene el jugador (anden_ruta.h), y despues se anda de verdad con las teclas
  int alcanza = 0, anda_ = 0, vuelve = 0, pide = 0, dentro = 0, salidas = 0, sirven = 0, ascensores = 0, ascBien = 0, total = 0, cae = 0;
  float caida = 0;
  static Buscador B;
  for (int e = de; e <= a_; ++e) {
    s.eco.reset();
    s.go(Session::Go::Place, -1, entradaDe(e, 0) + V3{0, .5f, 0}, 0), P.settle();
    s.crowd.clear(), s.crime.clear(), s.traffic01 = 0, s.traffic.limit = 0, s.traffic.clear(), s.cars.clear();   // sin trafico: aqui se prueba la obra, y alguna entrada da a la calzada
    const Anden a = andenDe(e);
    ++total;
    bool visto[2] = {};
    for (int k = 0; k < entradas(e); ++k) {
      ++salidas;
      B.busca(e, k);
      pide += k == 0 && s.tren.estacion(entradaDe(e, k)) == e;
      const bool sirve = B.meta[0] >= 0 || B.meta[1] >= 0;
      sirven += sirve;
      if (!sirve) printf("       %s: por la entrada %d no se llega (%zu casillas)\n", s.tren.nombre(e), k, B.cola.size());
      for (int l = 0; l < 2; ++l) {
        if (B.meta[l] < 0 || visto[l]) continue;
        visto[l] = true, ++alcanza;
        const std::vector<V3> ruta = B.ruta(l);
        auto recorre = [&](bool ida) {
          const int n = (int)ruta.size();
          s.player.p = ida ? ruta[0] : ruta[(size_t)n - 1];
          for (int q = 1; q < n; ++q) if (!anda(P, ruta[(size_t)(ida ? q : n - 1 - q)], 3, caida, .2f)) { const V3 t = a.local(s.player.p); printf("       %s, anden %s, %s: se atasca en x %.1f z %.1f altura %.1f\n", s.tren.nombre(e), l ? "este" : "oeste", ida ? "al subir" : "al bajar", (double)t.x, (double)t.z, (double)(t.y - a.o.y)); if (c > 2 && de == a_) { const V3 m = ruta[(size_t)(ida ? q : n - 1 - q)], o = a.local(m); V3 z = s.player.p; GroundHit g; const bool h = s.col.ground(z.x, z.z, z.y + .55f, g); printf("         hacia %.2f %.2f %.2f; estado %d; choca %d; suelo %d %.2f normal %.2f; v %.2f %.2f; gesto %d\n", (double)o.x, (double)o.z, (double)(o.y - a.o.y), (int)s.player.state, s.col.push(z, .28f, 1.75f), h, (double)(g.y - a.o.y), (double)g.n.y, (double)s.player.v.x, (double)s.player.v.z, (int)s.player.body.anim); } return false; }
          return true;
        };
        s.crowd.clear();
        const bool llega = recorre(true), sube = llega && fabsf(s.player.p.y - a.R) < .45f;   // puede acabar en el ultimo peldano
        if (llega && !sube) { const V3 t = a.local(s.player.p); printf("       %s, anden %s: acaba a otra altura, x %.1f z %.1f altura %.1f\n", s.tren.nombre(e), l ? "este" : "oeste", (double)t.x, (double)t.z, (double)(t.y - a.o.y)); }
        anda_ += sube, dentro += sube && s.tren.enAnden(e, s.player.p) && s.tren.estacion(s.player.p) == e;
        if (sube) vuelve += recorre(false);
      }
      if (k) continue;
      // Ascensores: de la sala al anden y al reves
      V3 ult{};
      for (const auto& n : B.cola) {
        V3 p = B.sitio(n.i, n.j), q, r;
        p.y = n.y;
        if (fabsf(p.y - a.R) < .3f || !ascensor(p, q) || hypotf(p.x - ult.x, p.z - ult.z) < 6) continue;
        ult = p, ++ascensores;
        float h = 0;
        ascBien += fabsf(q.y - a.R) < .2f && suelaMetro(q.x, q.z, q.y, h) && ascensor(q, r) && hypotf(r.x - q.x, r.z - q.z) < 1;
      }
    }
    // Por fuera del anden no se cae a la calle: se empuja contra el cerramiento en varios sitios
    for (float x : {-.6f, -.1f, .35f}) for (float w_ : {1.f, -1.f}) {
      const V3 q = a.world({a.A + a.H * x, a.R + .1f, w_ * (kBorde + 1)});
      if (fabsf(mundo->ground(q.x, q.z, q.y) - a.R) > .1f) continue;
      s.player.place(q, 0);
      float y = 0;
      anda(P, a.world({a.A + a.H * x, 0, w_ * 26}), 2.5f, y);
      const V3 t = a.local(s.player.p);
      const bool mal = s.player.p.y < a.R - 1.5f && fabsf(t.z) > 9.5f;   // por una escalera si se puede bajar: es una salida
      if (mal) printf("       %s: se sale del anden en x %.1f z %.1f altura %.1f\n", s.tren.nombre(e), (double)t.x, (double)t.z, (double)(t.y - a.o.y));
      cae += mal;
    }
  }
  puts("Andar por las estaciones");
  check(alcanza == total * 2, "de la calle a los dos andenes hay camino", "%.0f de %.0f", alcanza, total * 2);
  check(anda_ == total * 2, "y el jugador lo anda: entrada, torniquetes, escalera y anden", "%.0f de %.0f", anda_, total * 2);
  check(vuelve == total * 2, "y vuelve a la calle", "%.0f de %.0f", vuelve, total * 2);
  check(sirven == salidas, "todas las entradas de la calle llevan a algun anden", "%.0f de %.0f", sirven, salidas);
  check(pide == total && dentro == total * 2, "el horario sale en la puerta y en el anden", "%.0f y %.0f", pide, dentro);
  check(caida < .5f, "sin caidas ni atravesar el piso", "%.2f m de golpe como mucho", caida);
  check(ascBien == ascensores, "los ascensores suben y bajan", "%.0f de %.0f", ascBien, ascensores);
  check(!cae, "por el lado de la calle no se cae nadie del anden");
  puts(bad ? "MAL" : "Todo bien");
  return bad != 0;
}
