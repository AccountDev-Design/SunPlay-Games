// La gente de la calle: cuanta se ve de verdad en cada barrio, quienes van juntos, que hacen, y que nadie aparece de la nada ni entra en
// un edificio.
//   prueba_multitud RAIZ [CARPETA de imagenes]
#include <set>
#include "cuenta.h"
#include "game/gameplay/missions.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0, double d = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c, d);
  printf("  %-4s %-62s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float plano(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
struct Sitio { const char* name; float x, z, hour; int least; };   // least: gente a la vista, de media
static const Sitio kSitio[] = {{"centro, mediodia", 3612, 1900, 12, 25}, {"centro, tarde", 3300, 1900, 18, 12}, {"financiero, mediodia", 2700, 1500, 13, 18}, {"paseo de la playa", 3560, 2250, 16, 15}, {"residencial", 3000, 2600, 17, 8},
                               {"industrial, manana", 1500, 2500, 10, 1}, {"suburbio", 1700, 3300, 11, 1}, {"centro, madrugada", 3612, 1900, 3.5f, 0}};
// Se admite una, la del nodo 379 en los dos sentidos: un cruce muy oblicuo. Esquinas en las que, al pasar de una acera a la de la calle siguiente, se pisa la calzada de cualquiera de las dos
static int invaden(const WorldData& w, const Lanes& L, int& all) {
  int bad = 0;
  auto lejos = [&](int e, V3 p) {                // distancia al eje de la calle
    float d = 1e9f;
    for (float s = 0; s <= w.edge[e].len; s += 1) d = fminf(d, plano(w.along(e, s, 0), p));
    return d;
  };
  for (int e = 0; e < w.nedge; ++e) for (int k = 0; k < 4; ++k) {
    const WEdge& E = w.edge[e];
    const int end = k & 1, side = k & 2 ? 1 : -1, n = end ? E.b : E.a, arm = L.armOf(n, e, end), out = end ? -side : side;
    const WNode& N = w.node[n];
    if (E.sw <= 0 || N.narms < 3) continue;
    const int ar = w.arm[N.firstArm + L.around(n, arm, out)], e2 = ar >> 1, end2 = ar & 1;
    const WEdge& F = w.edge[e2];
    if (F.sw <= 0) continue;
    const V3 a = w.along(e, end ? E.len - E.trimB - 3 : E.trimA + 3, side * (E.hw + 1.2f)), b = w.along(e2, end2 ? F.len - F.trimB - 3 : F.trimA + 3, (end2 ? out : -out) * (F.hw + 1.2f));
    float in = 0;
    for (int j = 0; j <= 12; ++j) {
      const V3 p = a + (b - a) * (j / 12.f);
      in = fmaxf(in, fmaxf(E.hw - lejos(e, p), F.hw - lejos(e2, p)));
    }
    ++all, bad += in > 1.2f;
  }
  return bad;
}
// Se llena de coches parados cada calle en la que una mision pone el suyo, y se mira si, tras hacerle sitio, cabe
static int sinSitio(Partida& P, int& all) {
  Session& s = P.s;
  int bad = 0;
  static Missions M;
  M.begin(&s);
  for (int m = 0; m < kMissions; ++m) for (const Step* q = kMission[m].step; q->op != Op::End; ++q) {
    if (q->op != Op::Car || !q->a || q->a[0] == '$') continue;
    const V3 p = M.anchor(q->a);
    const ModelKind k{(CarKind)(q->k & 255), q->k >> 16 ? (uint16_t)((q->k >> 16) - 1) : kNoModel};
    for (int i = 0; i < Vehicles::kMax; ++i) if (s.cars[i].mode != CarMode::None) { if (s.traffic.driver(i).on) s.traffic.detach(i); s.cars.remove(i); }
    float d, lat;
    const int e = P.w.nearestEdge(p.x, p.z, 120, &d, &lat);
    if (e < 0) { ++bad; continue; }
    const WEdge& E = P.w.edge[e];
    const float half = Vehicles::dims(k).length * .5f;
    auto en = [&](int t) { return P.w.along(e, clampf(d + (t & 1 ? 1 : -1) * (5 + t / 2 * 4.5f), E.trimA + 9, fmaxf(E.trimA + 9, E.len - E.trimB - 9)), (lat >= 0 ? 1.f : -1.f) * (E.hw - 1.15f)); };
    auto libre = [&] { for (int t = 0; t < 16; ++t) if (s.cars.clearSpot(en(t), half + .5f) && !s.cars.parkedNear(en(t), half + 3)) return true; return false; };
    for (int t = 0; t < 16; ++t) if (s.cars.clearSpot(en(t), 1.5f)) s.cars.spawn(CarKind::Sedan, t, en(t), 0, CarMode::Loose);
    const bool lleno = !libre();
    // El numero del coche en el que iban antes los acompanantes, que ahora es el de uno que estorba: con eso, La antena no podia empezar
    s.nrider = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) if (s.cars[i].mode != CarMode::None && len(s.cars[i].p - en(0)) < 3) s.riderCar = i;
    s.sitio(p, k, true);
    ++all;
    if (!lleno || !libre()) ++bad, printf("  %s, %s: %s\n", kMission[m].title, q->a, lleno ? "sigue sin sitio" : "no se ha podido llenar");
  }
  return bad;
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_multitud RAIZ [CARPETA]"), 1;
  static Partida P(v[1]);
  Session& s = P.s;
  const char* dir = n > 2 ? v[2] : nullptr;
  s.traffic.limit = 29, s.crowd.limit = 26;
  Multitud& M = s.multitud;
  const Folk& F = s.crowd.folk;
  int familias = 0, generaciones = 0, tres = 0, parejas = 0, amigos = 0, trabajo = 0, extranos = 0, filas = 0, artistas = 0, publico = 0, suelo = 0, dentro = 0, gemelos = 0;
  int perdidos = 0, triangulos = 0;
  float junta = 1;                               // el mismo recorte que hace Game::setQuality cuando se junta demasiado
  auto cuentaTri = [&] {
    const GfxStats g = P.r.gfx->stats();
    perdidos += g.trisDropped, triangulos = std::max(triangulos, (int)g.trisOut);
    if (const float n = (float)(g.trisOut + g.trisDropped); n > 5600) junta = fmaxf(.5f, junta * 5600 / n); else if (n < 5040) junta = fminf(1, junta + .01f);
    s.lod = junta;
  };
  puts("Gente a la vista: dentro del encuadre, a menos de 130 m y sin nada delante");
  for (const Sitio& q : kSitio) {
    float at = 0, lat = 0;
    const int e = P.w.nearestEdge(q.x, q.z, 250, &at, &lat);
    if (e < 0) { printf("  %s: ahi no hay calle\n", q.name); continue; }
    V3 d;
    const V3 p = P.w.along(e, at, P.w.edge[e].hw + 1.9f, &d);
    s.start(p + V3{0, .5f, 0}, atan2f(d.x, d.z), q.hour, 7), P.settle();
    Cuenta m;
    int k = 0, maxF = 0, maxA = 0, maxP = 0, maxS = 0, todos = 0;
    std::set<int> vistos;
    for (int f = 0; f < 30 * 60; ++f) {
      Input in;
      if (f % 360 > 200) in.held = 1u << A_FORWARD;
      if (f % 360 == 0) s.cam.yaw += PI / 2;
      P.frame(in, 1 / 30.f, true), cuentaTri();
      for (const Ped& o : s.crowd.ped) dentro += o.on && o.role == Role::Civil && o.st == PedDo::Through;
      maxF = std::max(maxF, M.stats.filas), maxA = std::max(maxA, M.stats.artistas), maxP = std::max(maxP, M.stats.publico), maxS = std::max(maxS, M.stats.suelo);
      if (f % 30 == 29) m.suma(cuenta(P)), ++k, todos += M.stats.all;
      if (f % 300 == 299) {                      // quienes van juntos, y si hay dos iguales uno al lado del otro
        for (int i = 0; i < Multitud::kMax; ++i) {
          const auto& a = M.g[i];
          if (a.folk < 0) continue;
          if (a.lead < 0 && a.n > 1 && vistos.insert(a.folk).second) {
            int lo = F.age(a.folk), hi = lo, mid = 0;
            Bond b = Bond::None;
            for (int j = 0; j < Multitud::kMax; ++j) if (M.g[j].folk >= 0 && M.g[j].lead == i) { const int y = F.age(M.g[j].folk); lo = std::min(lo, y), hi = std::max(hi, y); if (b == Bond::None) b = F.relation(a.folk, M.g[j].folk); }
            for (int j = 0; j < Multitud::kMax; ++j) if (M.g[j].folk >= 0 && M.g[j].lead == i) { const int y = F.age(M.g[j].folk); mid |= y > lo + 14 && y < hi - 14; }
            const bool fam = b == Bond::Parent || b == Bond::Child || b == Bond::Sibling || b == Bond::Grandparent || b == Bond::Grandchild || b == Bond::Relative;
            familias += fam, generaciones += (fam || b == Bond::Partner) && hi - lo >= 18, tres += (fam || b == Bond::Partner) && mid, parejas += b == Bond::Partner, trabajo += b == Bond::Coworker, extranos += b == Bond::None, amigos += b > Bond::Relative && b < Bond::Coworker;
          }
          for (int j = i + 1; j < Multitud::kMax; ++j) if (M.g[j].folk >= 0 && plano(M.g[j].p, a.p) < 3 && M.g[j].sub == a.sub && !memcmp(M.lut_[i], M.lut_[j], 128)) ++gemelos;
        }
      }
    }
    if (getenv("VER")) {
      printf("   comercios cerca %d:", M.nnear_);
      for (int z = 0; z < M.nnear_; ++z) {
        const int t = M.near_[z];
        float ya;
        const V3 p0 = M.turnoFila(t, 0, &ya);
        uint8_t mt = 99;
        const bool ab = s.crowd.open(p0, mt);
        printf(" [%s a %.0f m, abierto %d suelo %d y %.1f turno %d]", M.door_[t].poi < 0 ? "quiosco" : "local", plano(M.door_[t].at, s.player.p), ab, mt, p0.y - s.player.p.y, (int)(vi::hash((uint32_t)t * 7u + 3u, (uint32_t)(s.weather.hour() * 1.5f)) % 5));
      }
      puts("");
    }
    filas += maxF, artistas += maxA, publico += maxP, suelo += maxS;
    const float gente = (float)m.gente / (float)k, coches = (float)(m.coches + m.aparcados) / (float)k;
    printf("  %-22s media %3.0f personas y %2.0f vehiculos a la vista (minimo %d y %d); alrededor %d. Filas %d, artistas %d con %d mirando, sentados en el suelo %d\n", q.name, gente, coches, m.peorGente, m.peorCoches, todos / k, maxF, maxA, maxP, maxS);
    if (gente < (float)q.least) check(false, q.name, "se esperaban %.0f", q.least);
    if (dir)
      for (int w : {(int)Multitud::Artista, (int)Multitud::Fila, (int)Multitud::Suelo}) {   // a verlo de cerca
        int b = -1;
        float bd = 80;
        for (int i = 0; i < Multitud::kMax; ++i) if (M.g[i].folk >= 0 && M.g[i].why == w && M.g[i].lead < 0 && plano(M.g[i].p, s.player.p) < bd) bd = plano(M.g[i].p, s.player.p), b = i;
        if (b < 0) continue;
        const V3 at2 = M.g[b].p;
        const float ya = w == Multitud::Artista ? M.g[b].yaw : w == Multitud::Fila ? M.g[b].yaw + PI * .72f : M.g[b].yaw;
        s.player.p = at2 + V3{sinF(ya), .2f, cosF(ya)} * (w == Multitud::Artista ? 8.f : 6.f), s.player.yaw = s.cam.yaw = ya + PI, s.cam.reset(s.player.target());
        auto cerca = [&](const char* t) {
          if (!getenv("VER")) return;
          printf("    %s motivo %d:", t, w);
          for (int i = 0; i < Multitud::kMax; ++i) if (M.g[i].folk >= 0 && plano(M.g[i].p, at2) < 6) printf(" [g%d st%d m%d act%d t%.0f %.1f]", i, (int)M.g[i].st, M.g[i].why, M.g[i].act, M.g[i].t, plano(M.g[i].p, at2));
          for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& o = s.crowd.ped[i]; o.on && plano(o.p, at2) < 6) printf(" (p%d st%d m%d t%.0f %.1f)", i, (int)o.st, o.why, o.t, plano(o.p, at2));
          puts("");
        };
        cerca("antes");
        for (int f = 0; f < 45; ++f) P.frame({}, 1 / 30.f, true), cuentaTri();
        cerca("despues");
        {                                        // la foto, sin el protagonista delante
          const float yb = ya + .45f;
          s.cam.forced = true, s.cam.manual = Camera{at2 + V3{sinF(yb) * 6.2f, 2.1f, cosF(yb) * 6.2f}, at2 + V3{0, .8f, 0}, 52, .2f, 700};
          s.player.p = at2 + V3{sinF(yb), .02f, cosF(yb)} * 12.f;
          P.frame({}, 1 / 30.f, true), P.frame({}, 1 / 30.f, true), cuentaTri();
        }
        char path[200];
        snprintf(path, sizeof path, "%s/%s_%d.ppm", dir, w == Multitud::Artista ? "artista" : w == Multitud::Fila ? "fila" : "suelo", (int)(&q - kSitio)), P.shot(path), s.cam.forced = false;
      }
  }
  puts("Quienes van juntos");
  printf("  %d familias (%d de dos generaciones, %d de tres), %d parejas, %d grupos de amigos o vecinos, %d de companeros\n", familias, generaciones, tres, parejas, amigos, trabajo);
  check(!extranos, "todos los que van juntos se conocen", "%.0f grupos de desconocidos", extranos);
  check(generaciones >= 10 && tres >= 1, "hay familias de varias generaciones", "%.0f de dos y %.0f de tres", generaciones, tres);
  puts("Que hacen");
  check(filas >= 5 && artistas >= 1 && publico >= 4 && suelo >= 3, "filas, artistas, publico y gente sentada en el suelo", "%.0f, %.0f, %.0f y %.0f", filas, artistas, publico, suelo);
  check(!dentro, "nadie entra en un edificio", "%.0f", dentro);
  int esquinas = 0;
  const int mal = invaden(P.w, s.traffic.lanes, esquinas);
  check(esquinas > 4000 && mal <= 2, "nadie dobla la esquina por la calzada", "%.0f de %.0f esquinas", mal, esquinas);
  check(!M.stats.seen, "nadie aparece a la vista", "%.0f", M.stats.seen);
  check(perdidos < 60, "no se queda nada sin dibujar por falta de sitio", "%.0f triangulos perdidos; la imagen con mas, %.0f de %.0f", perdidos, triangulos, GP4_MAX_TRIS);
  int coches = 0;
  const int sin = sinSitio(P, coches);
  check(coches > 12 && !sin, "las misiones encuentran sitio para sus coches en calles llenas", "%.0f de %.0f sin sitio", sin, coches);
  check(gemelos <= 2, "no hay dos iguales uno al lado del otro", "%.0f", gemelos);
  puts(gFail ? "MAL" : "Multitud: bien");
  return gFail != 0;
}
