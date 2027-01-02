// Linea 1 a pie y de verdad: en cada estacion se entra desde la calle, se pasan los torniquetes, se sube a los dos andenes y se vuelve; se toma el tren y se baja en otra. Con
// las teclas del jugador y sus choques.   prueba_metro CARPETA [ESTACION]
#include "host.h"
#include <algorithm>
#include <vector>
#include "src/metro.h"
static int bad = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0) { char s[160]; snprintf(s, sizeof s, f, a, b); printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s), bad += !ok; }
static float flat(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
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
  if (c < 2) return puts("prueba_metro CARPETA"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  s.start(antes(4800, 500, 11800), 0, 11, 3), s.crece(2), P.settle();
  const WorldData& w = *s.world;
  using namespace vi;
  // Cada estacion, entera: desde la calle, por la entrada y los torniquetes, hasta los dos andenes; y de vuelta. El camino se busca casilla a casilla con el mismo suelo y los mismos
  // choques que tiene el jugador, y despues se anda de verdad con las teclas
  int alcanza = 0, anda_ = 0, vuelve = 0, pide = 0, dentro = 0, salidas = 0, ascensores = 0, ascBien = 0, total = 0;
  float caida = 0;
  const int solo = c > 2 ? atoi(v[2]) : -1;
  for (int e = 0; e < w.nstation; ++e) {
    if (solo >= 0 && e != solo) continue;
    const Anden a = andenDe(e);
    s.eco.reset();
    s.go(Session::Go::Place, -1, entradaDe(e, 0) + V3{0, .5f, 0}, 0), P.settle();
    s.crowd.clear(), s.crime.clear();
    constexpr float D = .3f;                     // casilla
    constexpr int NX = 640, NZ = 190;            // 192 x 57 m
    struct Nudo { int16_t i, j; float y; int de; };
    static std::vector<Nudo> cola;
    static std::vector<uint8_t> visto;           // por casilla y altura, de metro y medio en metro y medio
    visto.assign((size_t)NX * NZ * 16, 0), cola.clear();
    const float y0 = mundo->terrain(w.station[e].x, w.station[e].z) - 6;
    auto sitio = [&](int i, int j) { return a.world({((float)i - NX / 2) * D, 0, ((float)j - NZ / 2) * D}); };
    auto piso = [&](float y) { return std::clamp((int)((y - y0) / 1.5f), 0, 15); };
    auto mete = [&](int i, int j, float y, int de) {
      if (i < 0 || j < 0 || i >= NX || j >= NZ) return;
      V3 p = sitio(i, j);
      const float h = mundo->ground(p.x, p.z, y);
      if (fabsf(h - y) > .55f) return;
      uint8_t& k = visto[((size_t)j * NX + (size_t)i) * 16 + (size_t)piso(h)];
      if (k) return;
      p.y = h;
      V3 q = p;
      if (mundo->collide(q, .3f, 1.75f) && hypotf(q.x - p.x, q.z - p.z) > .02f) return;
      k = 1, cola.push_back({(int16_t)i, (int16_t)j, h, de});
    };
    const V3 boca = entradaDe(e, 0), b = a.local(boca);
    for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di) mete((int)(b.x / D) + NX / 2 + di, (int)(b.z / D) + NZ / 2 + dj, mundo->ground(boca.x, boca.z, boca.y + 1), -1);
    int meta[2] = {-1, -1};                      // un punto de cada anden
    for (size_t k = 0; k < cola.size(); ++k) {
      const Nudo n = cola[k];
      const float z = ((float)n.j - NZ / 2) * D;
      if (fabsf(n.y - a.R) < .03f && fabsf(z) > kBorde && fabsf(z) < kBorde + 1.2f) if (int& m = meta[z > 0]; m < 0) m = (int)k;
      for (auto [di, dj] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) mete(n.i + di, n.j + dj, n.y, (int)k);
    }
    pide += s.tren.estacion(boca) == e, ++total;
    for (int l = 0; l < 2; ++l) {
      alcanza += meta[l] >= 0;
      if (meta[l] < 0) { printf("       %s: no se llega al anden %s (%zu casillas)\n", s.tren.nombre(e), l ? "este" : "oeste", cola.size()); continue; }
      std::vector<V3> ruta;
      for (int k = meta[l]; k >= 0; k = cola[(size_t)k].de) { V3 p = sitio(cola[(size_t)k].i, cola[(size_t)k].j); p.y = cola[(size_t)k].y, ruta.push_back(p); }
      // Por el camino, de metro en metro
      auto recorre = [&](bool ida) {
        const int n = (int)ruta.size();
        s.player.p = ida ? ruta[(size_t)n - 1] : ruta[0];
        for (int k = 1; k < n; ++k) { const int q = k; if (!anda(P, ruta[(size_t)(ida ? n - 1 - q : q)], 3, caida, .2f)) { const V3 t = a.local(s.player.p); printf("       %s, anden %s, %s: se atasca en x %.1f z %.1f altura %.1f\n", s.tren.nombre(e), l ? "este" : "oeste", ida ? "al subir" : "al bajar", (double)t.x, (double)t.z, (double)(t.y - a.o.y)); return false; } }
        return true;
      };
      s.crowd.clear();
      const bool sube = recorre(true) && fabsf(s.player.p.y - a.R) < .3f;
      if (!sube) for (size_t k = ruta.size(); k-- > 0;) if (k % 12 == 0 && solo >= 0) { const V3 t = a.local(ruta[k]); printf("         %.1f %.1f %.1f\n", (double)t.x, (double)t.z, (double)(t.y - a.o.y)); }
      if (!sube && solo >= 0) { const V3 t = a.local(s.player.p); printf("       acaba en %.1f %.1f %.1f\n", (double)t.x, (double)t.z, (double)(t.y - a.o.y)); }
      anda_ += sube, dentro += sube && s.tren.enAnden(e, s.player.p) && s.tren.estacion(s.player.p) == e;
      if (sube) vuelve += recorre(false);
    }
    salidas += entradas(e);
    // Ascensores: de la sala al anden y al reves
    for (int k = 0; k < (int)cola.size(); ++k) {
      V3 p = sitio(cola[(size_t)k].i, cola[(size_t)k].j), q, r;
      p.y = cola[(size_t)k].y;
      if (fabsf(p.y - a.R) < .3f || !ascensor(p, q)) continue;
      static V3 ult{};
      if (hypotf(p.x - ult.x, p.z - ult.z) < 6) continue;
      ult = p, ++ascensores;
      float h = 0;
      ascBien += fabsf(q.y - a.R) < .2f && suelaMetro(q.x, q.z, q.y, h) && ascensor(q, r) && hypotf(r.x - q.x, r.z - q.z) < 1;
    }
  }
  puts("Andar por las estaciones");
  check(alcanza == total * 2, "de la calle a los dos andenes hay camino", "%.0f de %.0f", alcanza, total * 2);
  check(anda_ == total * 2, "y el jugador lo anda: entrada, torniquetes, escalera y anden", "%.0f de %.0f", anda_, total * 2);
  check(vuelve == total * 2, "y vuelve a la calle", "%.0f de %.0f", vuelve, total * 2);
  check(pide == total && dentro == total * 2, "se puede tomar el tren en la puerta y en el anden", "%.0f y %.0f", pide, dentro);
  check(caida < .5f, "sin caidas ni atravesar el piso", "%.2f m de golpe como mucho", caida);
  check(ascBien == ascensores && ascensores > 0, "los ascensores suben y bajan", "%.0f de %.0f", ascBien, ascensores);
  printf("       entradas desde la calle: %d\n", salidas);
  if (solo >= 0) return bad != 0;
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
    for (; k < 30 * 1500 && s.tren.viaja(); ++k) P.frame({}, 1 / 30.f, k % 30 == 0);
    P.settle();
    seg += k / 30.;
    viajes += !s.tren.viaja() && s.tren.enAnden(to, s.player.p);
  }
  check(viajes == w.nstation / 2, "se viaja mirando la ciudad y se baja en el anden de destino", "%.0f viajes, %.0f s de media", viajes, seg / (w.nstation / 2));
  // En una mision se sale ya en la calle, como siempre
  s.tren.pide("Santa Rosa"), s.tren.sube(0, 1);
  for (int k = 0; k < 30 * 400 && s.tren.viaja(); ++k) P.frame({}, 1 / 30.f, k % 30 == 0);
  P.settle();
  check(s.tren.llego() && flat(s.player.p, s.tren.entrada(1)) < 3, "si lo pide una mision, se sale a la calle");
  puts(bad ? "MAL" : "Todo bien");
  return bad != 0;
}
