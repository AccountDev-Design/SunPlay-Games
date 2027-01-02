// Los trenes de la Linea 1, con las teclas del jugador.   prueba_tren CARPETA [horario|galibo|subir|sur|norte|gente|vias] [caso]      sin nada, todo
#include "host.h"
#include <algorithm>
#include <vector>
#include "src/metro.h"
static int bad = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) { char s[200]; snprintf(s, sizeof s, f, a, b, c); printf("  %-4s %-74s %s\n", ok ? "ok" : "MAL", what, s), bad += !ok; }
static float flat(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
static Partida* G;
static int solo = -1;
constexpr float DT = 1 / 30.f;
struct Mira {                                    // lo que tiene que cumplirse siempre, en cada imagen
  float salto = 0, abiertaEnMarcha = 0; int fundidos = 0, tumbos = 0, imagenes = 0;
  V3 antes; bool hay = false;
  void operator()() {
    Session& s = G->s;
    Tren& T = s.tren;
    ++imagenes;
    const bool silla = s.player.state == PState::Seat;
    for (const auto& v : T.vivo_) if (v.k >= 0 && v.abre > .02f) abiertaEnMarcha = fmaxf(abiertaEnMarcha, v.f.v);
    fundidos += s.black_ > .02f, tumbos += s.player.state == PState::Down;
    // En los ejes del tren si va dentro: lo que se mueve el, no el tren
    const V3 p = T.dentro() ? T.loc_ : s.player.p;
    const int cu = T.dentro() ? T.coche_ : -1;
    if (hay && cu == cu_ && !silla && !silla_) { const float d = len(p - antes); if (d > .35f && solo >= 0) { const int e = vi::estacionDe(s.player.p.x, s.player.p.z, 0); if (e >= 0) { const vi::Anden a = vi::andenDe(e); const V3 q = a.local(s.player.p); printf("       en %s: %.2f %.2f altura %.2f\n", T.corto(e), (double)q.x, (double)q.z, (double)(q.y - a.o.y)); } } if (d > .35f && (solo >= 0 || cu >= 0)) printf("       de golpe %.2f m: coche %d, %.2f %.2f %.2f -> %.2f %.2f %.2f, abre %.2f\n", (double)d, cu, (double)antes.x, (double)antes.y, (double)antes.z, (double)p.x, (double)p.y, (double)p.z, cu < 0 ? 0. : (double)T.vivo_[T.abordo_].abre); salto = fmaxf(salto, d); }
    if (cu < 0 && cu_ >= 0 && solo >= 0) printf("       sale del tren: %.2f %.2f %.2f, a pie %d\n", (double)antes.x, (double)antes.y, (double)antes.z, (int)s.player.state);
    antes = p, cu_ = cu, hay = true, silla_ = silla;
  }
  int cu_ = -1;
  bool silla_ = false;
};
static Mira* M;
static void paso(const Input& in = {}) { G->frame(in, DT, false); if (M) (*M)(); }
template <class F> static bool espera(F f, float seg) { for (int k = 0; k < (int)(seg * 30); ++k) { if (f()) return true; paso(); } return f(); }
static bool anda(V3 meta, float seg, float cerca = .3f, bool corre = false) {
  Session& s = G->s;
  for (int k = 0; k < (int)(seg * 30); ++k) {
    const V3 d = meta - s.player.p;
    if (hypotf(d.x, d.z) < cerca) return true;
    Input in;
    in.held |= 1u << A_FORWARD | (corre ? 1u << A_RUN : 0);
    s.cam.yaw = atan2f(d.x, d.z);
    paso(in);
  }
  return false;
}
// A un punto del coche en el que va, por el pasillo
static bool andaDentro(float x, float z, float seg, float cerca = .22f) {
  Tren& T = G->s.tren;
  const int c = T.coche_;
  for (int k = 0; k < (int)(seg * 30) && T.dentro() && T.coche_ == c; ++k) {
    const float dz = z - T.loc_.z;
    if (fabsf(dz) < cerca && fabsf(x - T.loc_.x) < cerca) return true;
    V3 a{x, vagon::kPiso, z};
    if (fabsf(dz) > .4f) a = fabsf(T.loc_.x) > .42f ? V3{0, vagon::kPiso, T.loc_.z + (dz > 0 ? .25f : -.25f)} : V3{.35f * sinf((float)k * .09f) * (T.pasaje.ocupado(T.abordo_, c, 0) ? 1.f : 1.f), vagon::kPiso, T.loc_.z + (dz > 0 ? fminf(dz, 1.2f) : fmaxf(dz, -1.2f))};
    const V3 w = T.vivo_[T.abordo_].m[c].point(a), d = w - G->s.player.p;
    Input in;
    in.held |= 1u << A_FORWARD;
    G->s.cam.yaw = atan2f(d.x, d.z);
    paso(in);
  }
  return false;
}
static const Tren::Vivo* parado(int e, int dir) { for (const auto& v : G->s.tren.vivo_) if (v.k >= 0 && v.f.servicio && v.f.dir == dir && v.f.est == e && v.f.en >= 0) return &v; return nullptr; }
static void alAnden(int e, int dir, float antes) {   // en el anden, tantos segundos antes de que llegue el proximo
  Session& s = G->s;
  Tren& T = s.tren;
  for (auto& d : T.demora_) d = {};
  float f, yaw;
  T.siguiente(e, dir, &f), T.pon(fmodf(T.reloj() + f - antes + T.ciclo_, T.ciclo_));
  const V3 q = T.llegada(e, dir, &yaw);
  Mira* m = M;
  M = nullptr, s.go(Session::Go::Place, -1, q + V3{0, .1f, 0}, yaw + PI), G->settle(), M = m;
  if (M) M->hay = false;
  T.siguiente(e, dir, &f);
  if (f < 3) T.pon(fmodf(T.reloj() - antes + f + T.ciclo_, T.ciclo_));
}
// Entra andando por la puerta mas cercana. true: esta dentro
static bool sube(int e, int dir) {
  Session& s = G->s;
  Tren& T = s.tren;
  if (!espera([&] { const auto* v = parado(e, dir); return v && v->abre > .95f && v->f.en > 2.5f; }, 90)) return false;
  const Tren::Vivo& v = *parado(e, dir);
  float bd = 1e9f, bz = 0;
  int bc = 0;
  for (int k = 0; k < 6; ++k) for (float z : vagon::kPuerta) if (const float d = flat(v.m[k].point({2.3f, 0, z}), s.player.p); d < bd) bd = d, bc = k, bz = z;
  const V3 a = v.m[bc].point({2.05f, .7f, bz}), b = v.m[bc].point({.2f, .7f, bz});
  return anda(a, 5, .25f) && anda(b, 4, .3f), T.dentro();
}
static bool baja() {                             // por la puerta mas cercana, cuando abra
  Session& s = G->s;
  Tren& T = s.tren;
  if (!T.dentro()) return true;
  if (s.player.state == PState::Seat) { Input in; in.held |= 1u << A_FORWARD; for (int k = 0; k < 90 && s.player.state == PState::Seat; ++k) paso(k < 4 ? in : Input{}); }
  const float z = vagon::kPuerta[vagon::vano(T.loc_.z)];
  andaDentro(.55f, z + (z > T.loc_.z ? -.2f : .2f), 8);
  if (!espera([&] { return !T.dentro() || (T.vivo_[T.abordo_].abre > .95f && T.vivo_[T.abordo_].f.en > 1.9f); }, 400) || !T.dentro()) return !T.dentro();
  const M4 m = T.vivo_[T.abordo_].m[T.coche_];
  anda(m.point({.8f, .7f, z}), 2, .3f);
  anda(m.point({2.7f, .7f, z}), 5, .3f);
  paso();
  return !T.dentro();
}

// Por donde pasa el tren no puede haber nada: ni casas, ni muros, ni columnas, en las dos vias de punta a punta
static void galibo() {
  Session& s = G->s;
  Tren& T = s.tren;
  puts("Galibo: el hueco por el que pasa el tren, en toda la linea");
  int mal = 0, tramos = 0;
  float piso = 0;
  vi::Movil* m = vi::movil;
  for (float q = 30; q < T.largo_ - 30; q += 200) {
    vi::movil = m;
    s.go(Session::Go::Place, -1, T.at(q + 100, 0).p + V3{0, .4f, 0}, 0);
    G->settle(), ++tramos;
    vi::movil = nullptr;
    int aqui = 0;
    for (float u = q; u < q + 200; u += .5f) for (float via : {-Tren::kVia, Tren::kVia}) for (float lat : {-1.0f, 0.f, 1.0f}) {
      const auto v = T.at(u, via + lat);
      V3 p = v.p + V3{0, 1.12f, 0}, o = p;
      const float g = vi::mundo->ground(p.x, p.z, p.y);
      if (g > v.p.y + .35f && g < v.p.y + 3.8f) { piso = fmaxf(piso, g - v.p.y); if (++aqui <= 2) { const int e = vi::estacionDe(p.x, p.z, 0); printf("       suelo a %.2f sobre el carril en el metro %.0f, a %.1f del eje (%.0f, %.0f) %s\n", (double)(g - v.p.y), (double)u, (double)(via + lat), (double)p.x, (double)p.z, e >= 0 ? T.corto(e) : ""); } continue; }
      if (vi::mundo->collide(p, .3f, 2.3f) && flat(p, o) > .02f) { if (++aqui <= 2) { const int e = vi::estacionDe(p.x, p.z, 0); printf("       choca en el metro %.0f, a %.1f del eje (%.0f, %.0f), %.2f m %s\n", (double)u, (double)(via + lat), (double)p.x, (double)p.z, (double)flat(p, o), e >= 0 ? T.corto(e) : ""); } }
    }
    mal += aqui;
  }
  vi::movil = m;
  check(!mal, "nada estorba en las dos vias, con 1,3 m a cada lado del centro del coche", "%.0f puntos en %.0f tramos", mal, tramos);
}
static void horario() {
  Tren& T = G->s.tren;
  puts("Horario: cada tren es una cuenta, igual para todos");
  const int n = T.estaciones();
  const float t0 = T.reloj();
  for (auto& d : T.demora_) d = {};
  printf("       colas %.0f y %.0f m, %.1f y %.1f s; espera %.1f s\n", (double)(T.para_[0] - T.cola_[0]), (double)(T.cola_[1] - T.para_[n - 1]), (double)T.tcola_[0], (double)T.tcola_[1], (double)T.giro_);
  printf("       %d estaciones, %d trenes, uno cada %.0f s; crucero %.1f km/h; vuelta entera %.1f min\n", n, T.trenes(), (double)T.cada, (double)T.vel_ * 3.6, (double)T.ciclo_ / 60);
  // Un tren, toda su vuelta
  float salto = 0, vmax = 0, antes = -1, peor = 99, mejor = 0, abierto = 0;
  std::vector<int> para[2] = {std::vector<int>((size_t)n), std::vector<int>((size_t)n)};
  int ult = -1, orden = 0, malOrden = 0;
  const float h = .05f;
  float enSur = 0, enNorte = 0, prim[2] = {-1, -1}, fin[2] = {0, 0};
  for (float t = 0; t < T.ciclo_; t += h) {
    T.pon(t);
    const auto f = T.ficha(0);
    if (antes >= 0) salto = fmaxf(salto, fabsf(f.s - antes) / h);
    antes = f.s, vmax = fmaxf(vmax, f.v);
    if (f.puertas != Puertas::Cerradas && f.v > 0) abierto = fmaxf(abierto, f.v);
    if (f.servicio && f.en >= 0) {
      const int id = f.est * 2 + (f.dir > 0);
      if (id != ult) { ++para[f.dir > 0][(size_t)f.est]; if (ult >= 0 && (ult & 1) == (id & 1) && (f.est - ult / 2) * f.dir != 1) ++malOrden; ult = id, ++orden; }
      const int d = f.dir > 0;
      if (prim[d] < 0) prim[d] = t;
      fin[d] = t;
    }
  }
  enSur = fin[1] - prim[1], enNorte = fin[0] - prim[0];
  int todas = 0;
  for (int d = 0; d < 2; ++d) for (int e = 0; e < n; ++e) todas += para[d][(size_t)e] == 1;
  check(n == 26 && todas == 52 && !malOrden, "para en las 26 estaciones en cada sentido, en su orden y sin saltarse ninguna", "%.0f de 52", todas);
  check(salto <= vmax + .1f && salto < 25, "sin saltos: nunca corre mas que su velocidad", "%.1f m/s", salto);
  check(abierto == 0, "nunca se mueve con las puertas abiertas");
  for (float t = 0; t < 400; t += .01f) { T.pon(t); const auto f = T.ficha(0); static float ini = -1; if (f.en >= 0 && f.v == 0) { if (ini < 0) ini = t; } else if (ini >= 0) { if (ini > 0) peor = fminf(peor, t - ini), mejor = fmaxf(mejor, t - ini); ini = -1; } }
  check(peor >= 10 && mejor <= 12, "cada parada dura entre 10 y 12 segundos", "%.1f a %.1f", peor, mejor);
  printf("       de punta a punta: %.1f min al sur y %.1f min al norte\n", (double)enSur / 60, (double)enNorte / 60);
  check(fabsf(enSur / 60 - 54) < 3 && fabsf(enNorte / 60 - 54) < 3, "el viaje dura lo publicado, unos 54 minutos", "%.1f", enSur / 60);
  // Todos a la vez: cada estacion, un tren por minuto en cada sentido
  float lo = 1e9f, hi = 0;
  for (int e = 0; e < n; ++e) for (int dir : {1, -1}) {
    if (dir > 0 ? e == n - 1 : e == 0) continue;
    float ult2 = -1;
    for (float t = 0; t < 400; t += .25f) {
      T.pon(t);
      static int kk;
      float f; const int k = T.siguiente(e, dir, &f);
      if (t > 0 && k != kk) { if (ult2 >= 0) lo = fminf(lo, t - ult2), hi = fmaxf(hi, t - ult2); ult2 = t; }
      kk = k;
    }
  }
  check(lo > 59 && hi < 61, "en cada estacion y sentido pasa un tren cada 60 segundos", "%.1f a %.1f s", lo, hi);
  // Ni se atraviesan ni comparten tramo: cajas de los seis coches de todos los trenes
  float hueco = 1e9f; int choques = 0, pares = 0;
  struct C { V3 p; float ux, uz; int k; float s; int via; };
  std::vector<C> q;
  for (float t = 0; t < T.cada; t += .5f) {
    T.pon(t), q.clear();
    for (int k = 0; k < T.trenes(); ++k) { const auto f = T.ficha(k); for (int c = 0; c < 6; ++c) { const M4 m = T.matriz(f, c, Tren::paso(k)); q.push_back({m.pos(), m.m[8], m.m[10], k, f.s, f.dir}); } }
    for (size_t i = 0; i < q.size(); ++i) for (size_t j = i + 1; j < q.size(); ++j) {
      if (q[i].k == q[j].k) continue;
      const float x = q[j].p.x - q[i].p.x, z = q[j].p.z - q[i].p.z, d = sqrtf(x * x + z * z);
      if (d > 40 || fabsf(q[i].p.y - q[j].p.y) > 3) continue;
      ++pares;
      auto sep = [&](float ax, float az) { auto r = [&](const C& c) { return 8.3f * fabsf(c.ux * ax + c.uz * az) + 1.42f * fabsf(-c.uz * ax + c.ux * az); }; return fabsf(x * ax + z * az) - r(q[i]) - r(q[j]); };
      const float g = fmaxf(fmaxf(sep(q[i].ux, q[i].uz), sep(-q[i].uz, q[i].ux)), fmaxf(sep(q[j].ux, q[j].uz), sep(-q[j].uz, q[j].ux)));
      if (g < .05f && solo >= 0 && choques < 12) { const auto a = T.ficha(q[i].k), b = T.ficha(q[j].k); printf("       t %.1f: %d (s %.0f, sentido %d, servicio %d, lat %.1f) y %d (s %.0f, sentido %d, servicio %d, lat %.1f)\n", (double)t, a.id, (double)a.s, a.dir, a.servicio, (double)T.lateral(a, a.s), b.id, (double)b.s, b.dir, b.servicio, (double)T.lateral(b, b.s)); }
      hueco = fminf(hueco, g), choques += g < .05f;
    }
  }
  check(!choques, "ningun tren toca a otro en todo el trazado, tampoco al dar la vuelta", "%.2f m de hueco minimo al cruzarse (%.0f cruces mirados)", hueco, pares);
  float cola = 1e9f;
  for (float t = 0; t < T.cada; t += .5f) {
    T.pon(t);
    for (int k = 0; k < T.trenes(); ++k) for (int j = k + 1; j < T.trenes(); ++j) { const auto a = T.ficha(k), b = T.ficha(j); if (a.dir == b.dir && a.servicio && b.servicio) cola = fminf(cola, fabsf(a.s - b.s) - 104); }
  }
  check(cola > 40, "y entre dos que van por la misma via queda distancia de frenado", "%.0f m libres como poco", cola);
  T.pon(t0);
}

static void subir() {
  Session& s = G->s;
  Tren& T = s.tren;
  puts("Subir, moverse y bajar andando");
  const int n = T.estaciones();
  static Mira m;
  M = &m;
  int suben = 0, bajan = 0, sienta = 0, levanta = 0, cambia = 0, mismo = 0, total = 0, cerradas = 0, pruebas = 0;
  float deriva = 0;
  for (int i = 0; i < 2 * n; ++i) {
    const int e = i / 2, dir = i & 1 ? 1 : -1;
    if ((dir > 0 ? e == n - 1 : e == 0) || (solo >= 0 && i != solo)) continue;
    ++total;
    s.eco.reset(), s.crime.clear();
    alAnden(e, dir, 14);
    if (!sube(e, dir)) { printf("       %s, %s: no sube (loc %.1f %.1f)\n", T.nombre(e), dir > 0 ? "al sur" : "al norte", (double)T.loc_.x, (double)T.loc_.z); continue; }
    ++suben;
    // Quieto, el tren se lo lleva: su sitio en el coche no cambia
    const V3 q0 = T.loc_; const int c0 = T.coche_;
    espera([&] { return T.suyo().v > 5; }, 40);
    mismo += T.dentro() && T.coche_ == c0 && len(T.loc_ - q0) < .35f, deriva = fmaxf(deriva, T.coche_ == c0 ? len(T.loc_ - q0) : 9);
    if (i % 3 == 0) {                            // pasa al coche de al lado en marcha
      ++pruebas;
      const int a = T.coche_ > 0 ? T.coche_ - 1 : 1; const float z = a < T.coche_ ? 9.2f : -9.2f;
      andaDentro(0, z, 25), cambia += T.dentro() && T.coche_ == a;
      if (!(T.dentro() && T.coche_ == a)) printf("       %s: no pasa de coche (coche %d, loc %.2f %.2f)\n", T.nombre(e), T.coche_, (double)T.loc_.x, (double)T.loc_.z);
      // Un asiento libre
      bool si = false;
      for (int k = 0; k < 38 && !si; ++k) {
        const int j = (k * 7 + i) % 38;
        const vagon::Sitio w = vagon::sitio(j);
        if (fabsf(w.z - T.loc_.z) > 5 || T.pasaje.ocupado(T.abordo_, T.coche_, j) || (T.coche_ == 0 && w.z > 6.5f) || (T.coche_ == 5 && w.z < -6.5f)) continue;
        andaDentro(w.x * .45f, w.z, 9, .25f);
        paso();
        if (s.prompt().what == Do::Asiento) si = s.act(s.prompt());
      }
      if (si && espera([&] { return s.player.seated(); }, 6)) {
        ++sienta;
        const V3 q1 = T.loc_;
        for (int k = 0; k < 60; ++k) paso();
        deriva = fmaxf(deriva, len(T.loc_ - q1));
        Input in; in.held |= 1u << A_FORWARD;
        for (int k = 0; k < 3; ++k) paso(in);
        levanta += espera([&] { return s.player.state == PState::Foot; }, 4) && T.dentro();
      } else printf("       %s: no se sienta (%s)\n", T.nombre(e), s.prompt().text);
    }
    const int meta = e + dir;
    if (T.suyo().en < 0 && T.suyo().prox != meta) espera([&] { return T.suyo().en >= 0; }, 300);
    const bool ok = baja() && T.estacion(s.player.p) >= 0;
    if (!ok) { const V3 p = vi::andenDe(meta).local(s.player.p); printf("       %s: no baja (dentro %d, loc %.2f %.2f; anden %.1f %.1f %.1f)\n", T.nombre(meta), T.dentro(), (double)T.loc_.x, (double)T.loc_.z, (double)p.x, (double)p.y, (double)p.z); }
    bajan += ok;
    // Con las puertas cerradas no se entra: se empuja contra la caja
    if (ok && i % 7 == 0) {
      const int e2 = T.estacion(s.player.p);
      if (const auto* v = parado(e2, dir); v && espera([&] { return v->abre < .02f || v->f.en < 0; }, 20) && v->f.en >= 0) { const M4 w = v->m[2]; anda(w.point({0, .7f, 2.05f}), 1.0f); cerradas += T.dentro(); }
    }
  }
  M = nullptr;
  check(suben == total, "sube andando por una puerta abierta en cada anden", "%.0f de %.0f", suben, total);
  check(bajan == total, "y baja andando en la estacion siguiente", "%.0f de %.0f", bajan, total);
  check(m.salto < .35f && m.fundidos == 0, "sin teletransporte ni pantallas: de una imagen a otra, un paso", "%.2f m como mucho, %.0f fundidos, %.0f imagenes", m.salto, m.fundidos, m.imagenes);
  check(mismo == suben && deriva < .35f, "el tren se lo lleva y no se mueve de su sitio", "%.3f m de deriva", deriva);
  check(cambia == pruebas, "pasa de un coche a otro con el tren en marcha", "%.0f de %.0f", cambia, pruebas);
  check(sienta == pruebas && levanta == pruebas, "se sienta en un asiento libre y se levanta", "%.0f y %.0f de %.0f", sienta, levanta, pruebas);
  check(!cerradas, "con las puertas cerradas no se entra");
  check(m.abiertaEnMarcha == 0, "ningun tren arranca con una puerta abierta", "%.2f m/s", m.abiertaEnMarcha);
}

static void viaje(int dir) {
  Session& s = G->s;
  Tren& T = s.tren;
  printf("Linea entera %s, sin bajarse\n", dir > 0 ? "de Bayovar a Villa El Salvador" : "de Villa El Salvador a Bayovar");
  const int n = T.estaciones(), ini = dir > 0 ? 0 : n - 1;
  static Mira m;
  m = Mira{}, M = &m;
  T.pasaje.cuenta = {};
  alAnden(ini, dir, 12);
  const bool si = sube(ini, dir);
  check(si, "sube en la cabecera");
  if (!si) return;
  const int k = T.cual();
  int paradas = 1, orden = ini, cambios = 0, colgados = 0, conPuertas = 0, falta = 0;
  float seg = 0, corta = 99, larga = 0, en = 0;
  bool par = true, ab = true;
  const Player* P = &s.player;
  for (int i = 0; i < 30 * 60 * 62 && T.dentro(); ++i) {
    paso(), seg += DT;
    const auto f = T.suyo();
    cambios += f.id != k;
    if (f.en >= 0 && f.servicio) {
      if (!par) { if (f.est != orden + dir) ++falta; orden = f.est, ++paradas, par = true, en = 0, ab = false; }
      en += DT, ab |= T.vivo_[T.abordo_].abre > .95f;
    } else if (par) { par = false, conPuertas += ab; if (paradas > 1) corta = fminf(corta, en), larga = fmaxf(larga, en); }
    if (i % 30 == 0) for (int j = 0; j < Pasaje::kMax; ++j) { const Viajero& v = T.pasaje.v_[j]; colgados += (v.st == Viajero::Cruza || v.st == Viajero::Entra) && v.t > 14; }
    if (!f.servicio) break;
  }
  (void)P;
  M = nullptr;
  const auto& c = T.pasaje.cuenta;
  check(paradas == n && !falta && orden == (dir > 0 ? n - 1 : 0), "para en todas aunque vaya el jugador dentro", "%.0f paradas", paradas);
  check(conPuertas >= n - 1, "y en todas abre las puertas", "%.0f", conPuertas);
  check(corta >= 10 && larga <= 15, "las paradas duran de 10 a 12 s, y algo mas si alguien esta en una puerta", "%.1f a %.1f s", corta, larga);
  check(!cambios && m.fundidos == 0 && m.tumbos == 0 && m.salto < .35f, "sin cambios de tren, fundidos ni empujones", "%.3f m", m.salto);
  check(seg > 50 * 60 && seg < 60 * 60, "en lo que tarda el de verdad", "%.1f min", seg / 60);
  printf("       viajeros con cuerpo: suben %d, bajan %d, sentados %d, de pie %d, se pasan de parada %d\n", c.suben, c.bajan, c.sentados, c.depie, c.perdidos);
  check(c.suben > 40 && c.bajan > 40, "en cada parada sube y baja gente", "%.0f y %.0f", c.suben, c.bajan);
  check(c.mal == 0 && c.perdidos <= c.bajan / 50, "cada uno baja en su estacion", "%.0f mal, %.0f tarde", c.mal, c.perdidos);
  check(!colgados && m.abiertaEnMarcha == 0, "nadie se queda atascado en una puerta", "%.0f", colgados);
}

static void gente() {
  Session& s = G->s;
  Tren& T = s.tren;
  puts("Pasajeros en las estaciones, hora punta");
  static const int E[] = {11, 13, 15, 19, 22, 25, 0, 14};
  for (int e : E) {
    if (solo >= 0 && e != solo) continue;
    s.start(vi::entradaDe(e, 0) + V3{0, .5f, 0}, 0, 17.8f, 3), s.crece(2), G->settle();
    T.pasaje.cuenta = {};
    const int dir = e == 25 ? -1 : 1;
    alAnden(e, dir, 50);
    const V3 q = vi::andenDe(e).local(s.player.p);   // a un lado, donde no estorba
    (void)q;
    int fila = 0, atasco = 0, dobles = 0, hundidos = 0, maxEsp = 0;
    float peor = 0;
    const char* quien = "";
    for (int i = 0; i < 30 * 60 * 7; ++i) {
      paso();
      if (i % 15) continue;
      int esp = 0;
      for (int a = 0; a < Pasaje::kMax; ++a) {
        const Viajero& v = T.pasaje.v_[a];
        if (v.st == Viajero::Libre) continue;
        esp += v.st == Viajero::Espera;
        const float lim = v.st == Viajero::Llega || v.st == Viajero::SeVa ? 240 : v.st == Viajero::Espera ? 200 : v.st == Viajero::Busca ? 24 : v.st == Viajero::Sale ? 60 : v.st == Viajero::Sentado || v.st == Viajero::DePie ? 1e9f : 12;
        if (v.t > lim) { ++atasco; if (v.t > peor) peor = v.t, quien = (const char*[]){"", "llega", "espera", "entra", "busca", "sentado", "de pie", "sale", "cruza", "se va"}[v.st]; }
        if (v.st == Viajero::Sentado) for (int b = a + 1; b < Pasaje::kMax; ++b) { const Viajero& w = T.pasaje.v_[b]; dobles += w.st == Viajero::Sentado && w.vivo == v.vivo && w.coche == v.coche && w.sitio == v.sitio; }
        if (!v.dentro() && v.st != Viajero::Libre) { const V3 w = T.pasaje.marco(v).pos(); const float g = vi::mundo->ground(w.x, w.z, w.y); hundidos += fabsf(g - w.y) > .6f; if (fabsf(g - w.y) > .6f && solo >= 0) { const V3 o = vi::andenDe(v.est).local(w); printf("       en el aire: %s %d, paso %d, %.1f %.1f altura %.2f, suelo %.2f, tren %d\n", T.corto(v.est), (int)v.st, v.paso, (double)o.x, (double)o.z, (double)v.p.y, (double)(g - vi::andenDe(v.est).o.y), v.vivo); } }
      }
      maxEsp = std::max(maxEsp, esp), fila += esp;
    }
    const auto& c = T.pasaje.cuenta;
    char t[120];
    snprintf(t, sizeof t, "%s: llegan, esperan, suben, bajan y se van", T.corto(e));
    check(c.suben > 5 && c.bajan > 3 && c.salen > 2 && c.llegan > 4 && !c.mal && !atasco && !dobles && !hundidos, t, "suben %.0f, bajan %.0f, salen %.0f", c.suben, c.bajan, c.salen);
    if (atasco || dobles || hundidos || c.mal) printf("       atascos %d (%s, %.0f s), dos en un asiento %d, fuera del suelo %d, mal %d\n", atasco, quien, (double)peor, dobles, hundidos, c.mal);
    printf("       llegan al anden %d, esperan a la vez hasta %d, se sientan %d, de pie %d, tarde %d\n", c.llegan, maxEsp, c.sentados, c.depie, c.perdidos);
  }
}

static void vias() {
  Session& s = G->s;
  Tren& T = s.tren;
  puts("Las vias y las puertas");
  static Mira m;
  m = Mira{}, M = &m;
  int bajaVia = 0, vuelve = 0, total = 0, camina = 0, caido = 0;
  for (int e : {3, 7, 11, 13, 15, 17, 20, 22, 25}) {
    ++total;
    s.eco.reset(), s.crime.clear();
    alAnden(e, 1, 44);
    const vi::Anden a = vi::andenDe(e);
    V3 p = a.local(s.player.p);
    anda(a.world({p.x, 0, 2.3f}), 4);
    for (int k = 0; k < 20; ++k) paso();
    p = a.local(s.player.p);
    const bool ab = fabsf(p.z) < vi::kBorde && p.y - a.o.y < .5f && p.y - a.o.y > -.4f;
    bajaVia += ab;
    if (!ab) printf("       %s: no baja a la via (z %.2f, altura %.2f)\n", T.corto(e), (double)p.z, (double)(p.y - a.o.y));
    const V3 q0 = s.player.p;
    // Diez metros por la via y arriba otra vez, de un salto
    anda(a.world({p.x + 9, 0, 2.3f}), 6);
    camina += flat(s.player.p, q0) > 7;
    bool arriba = false;
    for (int k = 0; k < 30 * 8 && !arriba; ++k) {
      Input in;
      in.held |= 1u << A_FORWARD;
      if (k % 30 == 12) in.pressed |= 1u << A_JUMP, in.held |= 1u << A_JUMP;
      const V3 d = a.world({a.local(s.player.p).x, 0, 8}) - s.player.p;
      s.cam.yaw = atan2f(d.x, d.z);
      paso(in);
      arriba = s.player.ground && fabsf(s.player.p.y - a.R) < .1f;
    }
    vuelve += arriba;
    if (!arriba) { p = a.local(s.player.p); printf("       %s: no vuelve al anden (z %.2f, altura %.2f)\n", T.corto(e), (double)p.z, (double)(p.y - a.o.y)); }
    caido += m.tumbos, m.tumbos = 0;
  }
  check(bajaVia == total, "se baja del anden a la via", "%.0f de %.0f", bajaVia, total);
  check(camina == total, "se anda por ella", "%.0f de %.0f", camina, total);
  check(vuelve == total, "y se vuelve al anden de un salto", "%.0f de %.0f", vuelve, total);
  // Por el viaducto, de estacion a estacion, por fuera de los trenes
  {
    s.start(vi::entradaDe(15, 0) + V3{0, .5f, 0}, 0, 11, 3), s.crece(2), G->settle();
    const float s0 = T.para(15) + 70, s1 = s0 + 260;
    const auto v = T.at(s0, 0);
    s.go(Session::Go::Place, -1, v.p + V3{0, .4f, 0}, 0), G->settle(), s.player.place(v.p + V3{0, .4f, 0}, 0), m.hay = false;
    float y = 0;
    bool ok = true;
    for (float q = s0; q < s1 && ok; q += 4) { const auto w = T.at(q + 4, 0); ok = anda(w.p, 6, .5f); y = fmaxf(y, fabsf(s.player.p.y - w.p.y)); }
    float d;
    const float q = T.proyecta(s.player.p, &d);
    check(ok && q > s1 - 3 && y < .8f, "se recorre el viaducto a pie, entre las dos vias", "%.0f m, a %.2f m de la cota del carril", q - s0, y);
  }
  // Un tren que viene: bocina, golpe y a un lado; no lo atraviesa
  {
    alAnden(16, 1, 30);
    const auto v = T.at(T.para(16) - 90, Tren::kVia);
    s.go(Session::Go::Place, -1, v.p + V3{0, .4f, 0}, 0), G->settle(), s.player.place(v.p + V3{0, .4f, 0}, 0), m.hay = false;
    bool bocina = false, golpe = false;
    int dentro = 0, racha = 0; bool subido = false;
    float vida = 100;
    for (int k = 0; k < 30 * 90; ++k) {
      paso();
      for (int i = 0; i < T.nruido; ++i) bocina |= T.ruido[i].que == 4;
      golpe |= s.player.state == PState::Down, vida = fminf(vida, s.player.health);
      int j, c; V3 q;
      racha = T.local(s.player.p, j, c, q) && fabsf(q.x) < 1.2f && q.y < 3 && T.vivo_[j].f.v > 1 ? racha + 1 : 0, dentro = std::max(dentro, racha), subido |= T.dentro();
    }
    check(bocina && golpe && dentro < 9 && !subido, "un tren que viene toca la bocina y lo aparta de un golpe, sin atravesarlo", "vida %.0f, %.0f imagenes seguidas en su hueco", vida, dentro);
  }
  // Parado en la puerta: se abren otra vez, y no sale hasta que se aparta
  {
    M = &m, m = Mira{};
    alAnden(18, 1, 12);
    espera([&] { const auto* v = parado(18, 1); return v && v->abre > .95f; }, 60);
    const auto* v = parado(18, 1);
    int reb = 0, bloq = 0;
    if (v) {
      const int k = v->k;
      float bd = 1e9f, bz = 0; int bc = 0;
      for (int c = 0; c < 6; ++c) for (float z : vagon::kPuerta) if (const float d = flat(v->m[c].point({2.3f, 0, z}), s.player.p); d < bd) bd = d, bc = c, bz = z;
      anda(v->m[bc].point({2.05f, .7f, bz}), 5, .25f), anda(v->m[bc].point({1.42f, .7f, bz}), 2, .12f);
      for (int i = 0; i < 30 * 40; ++i) { paso(); for (const auto& q : T.vivo_) if (q.k == k) reb = std::max<int>(reb, q.rebotes), bloq += q.f.puertas == Puertas::Bloqueadas || q.bloqueo > 0; }
      const auto f = T.ficha(k);
      check(reb >= 1 && bloq > 20 && f.en < 0 && m.abiertaEnMarcha == 0, "con alguien en el vano se vuelven a abrir, y al final cierran y sale", "%.0f rebotes, sale: %.0f", reb, f.en < 0);
    } else check(false, "llega el tren para la prueba de la puerta");
  }
  // El resto sigue su horario: la demora no se contagia
  for (int k = 0; k < 30 * 60; ++k) paso();
  float lo = 1e9f;
  for (int k = 0; k < T.trenes(); ++k) for (int j = k + 1; j < T.trenes(); ++j) { const auto a = T.ficha(k), b = T.ficha(j); if (a.dir == b.dir && a.servicio && b.servicio) lo = fminf(lo, fabsf(a.s - b.s)); }
  check(lo > 110, "y el de detras no lo alcanza", "%.0f m entre centros", lo);
  M = nullptr;
}

int main(int c, char** v) {
  if (c < 2) return puts("prueba_tren CARPETA [horario|galibo|subir|sur|norte|gente|vias] [caso]"), 2;
  static Partida P(v[1]);
  G = &P;
  Session& s = P.s;
  s.start(vi::entradaDe(7, 0) + V3{0, .5f, 0}, 0, 11, 3), s.crece(2), P.settle();
  const std::string q = c > 2 ? v[2] : "";
  if (c > 3) solo = atoi(v[3]);
  const size_t m0 = gUsed;
  const double t = now();
  if (q.empty() || q == "horario") horario();
  if (q.empty() || q == "galibo") galibo();
  if (q.empty() || q == "subir") subir();
  if (q.empty() || q == "sur") viaje(1);
  if (q.empty() || q == "norte") viaje(-1);
  if (q.empty() || q == "gente") gente();
  if (q.empty() || q == "vias") vias();
  check(gUsed == m0, "sin pedir memoria durante la partida");
  printf("%.0f s\n", (now() - t) / 1000);
  puts(bad ? "MAL" : "Todo bien");
  return bad != 0;
}
