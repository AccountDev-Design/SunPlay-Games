// De lejos, mira hacia donde va? Vehiculos y personas se dibujan con su malla y con su figura desde el mismo sitio y se comparan punto a
// punto: la figura tiene que parecerse a la malla y no a su espejo, desde todos los lados y a cualquier distancia. Luego, en la ciudad de
// verdad, se sigue a quien se mueve y se comprueba que su cuerpo apunta hacia donde avanza, imagen a imagen y al cambiar de nivel.
//   prueba_orientacion RAIZ [parte] [CARPETA de imagenes]
#include <algorithm>
#include <map>
#include <vector>
#include "host.h"
#ifndef VISTO_G
#define VISTO_G(o, i) s.multitud.seen(i)
#define VISTO_C(o, i) s.caravana.seen(i)
#endif
static int gFail = 0;
static const char* gDir = nullptr;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0, double d = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c, d);
  printf("  %-4s %-70s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}

constexpr uint16_t kKey = 0xF81F;
struct Foto {                                    // un recorte alrededor del objeto
  int w = 0, h = 0;
  std::vector<uint16_t> px;
  static int lum(uint16_t q) { return ((q >> 11) * 8 * 3 + (q >> 5 & 63) * 4 * 6 + (q & 31) * 8) / 10; }
  int puntos() const { int n = 0; for (uint16_t q : px) n += q != kKey; return n; }
};
// Diferencia media por punto de la union de las dos siluetas; `flip`: la segunda, en espejo
static float distinto(const Foto& a, const Foto& b, bool flip) {
  double e = 0;
  int n = 0;
  for (int y = 0; y < a.h; ++y)
    for (int x = 0; x < a.w; ++x) {
      const uint16_t p = a.px[(size_t)(y * a.w + x)], q = b.px[(size_t)(y * b.w + (flip ? b.w - 1 - x : x))];
      if (p == kKey && q == kKey) continue;
      ++n, e += p == kKey || q == kKey ? 160 : abs(Foto::lum(p) - Foto::lum(q));
    }
  return n ? (float)(e / n) : 0;
}
struct Estudio {
  Partida& P;
  Session& s;
  Gfx& g;
  V3 at{2324, 900, 1560};                        // en el aire: nada mas en la imagen
  explicit Estudio(Partida& p) : P(p), s(p.s), g(*p.r.gfx) {}
  template <class F> Foto foto(float a, float d, float w, float h, F draw) {
    Camera cam;
    cam.at = at + V3{0, h / 2, 0}, cam.eye = cam.at + V3{sinF(a) * d, d * .07f, cosF(a) * d};
    const float need = fmaxf(h, w * 480 / 800) * 1.3f;
    cam.fovY = 2 * atanf(need / 2 / d) * 180 / PI, cam.zNear = 1, cam.zFar = 900;
    WorldView::Params p;
    p.lod = 1, p.interior = true;
    g.env_.fogStart = 800, g.env_.fogEnd = 900, g.env_.stars = 0, g.env_.discR = 0;
    g.beginFrame(cam), s.view.draw(g, cam, p), s.people.beginFrame();
    s.figurantes.clear(), s.siluetas.frame();
    draw(d);
    s.figurantes.flush(g), s.view.flush(g);
    for (uint16_t& q : g.skyLut_) q = kKey;
    g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
    Foto o;
    o.w = 480, o.h = 440, o.px.resize((size_t)(o.w * o.h));
    const uint16_t* px = g.pixels();
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) o.px[(size_t)(y * o.w + x)] = px[(20 + y) * 800 + 160 + x];
    return o;
  }
};
struct Hoja {                                    // hoja de contactos para mirarla
  int W = 24 * 60, H, y = 0;
  std::vector<uint16_t> px;
  explicit Hoja(int rows) : H(rows * 58), px((size_t)(W * H), 0x4208) {}
  void pon(int col, int row, const Foto& f) {
    for (int j = 0; j < 55; ++j) for (int i = 0; i < 58; ++i) {
      const uint16_t q = f.px[(size_t)((j * 8) * f.w + i * 8 + 8)];
      if (col * 60 + i < W && row * 58 + j < H) px[(size_t)((row * 58 + j) * W + col * 60 + i)] = q == kKey ? 0xBDF7 : q;
    }
  }
  void guarda(const char* n) { if (!gDir) return; char b[200]; snprintf(b, sizeof b, "%s/%s.ppm", gDir, n), ppm(b, px.data(), W, H); }
};
constexpr int kAng = 24;                         // cada 15 grados
static void vehiculos(Partida& P) {
  puts("Vehiculos: la figura lejana contra la malla, desde 24 lados");
  Estudio E(P);
  Session& s = P.s;
  P.r.setMode(kScreenFull);
  s.start({2324, 30, 1560}, 0, 12, 7), P.settle();
  int malos = 0, vistos = 0, clases = 0;
  double igual = 0, espejo = 0;
  Hoja hoja(2 * (int)CarKind::Count);
  static const char* const K[] = {"sedan", "compacto", "suv", "camioneta", "taxi", "deportivo", "policia", "furgoneta", "ambulancia", "autobus", "camion", "moto"};
  for (int k = 0; k < (int)CarKind::Count; ++k) {
    int m = -1;
    for (int i = 0; i < kModels && m < 0; ++i) if ((int)catalogue.kind(i).k == k && !catalogue.open(catalogue.kind(i))) m = i;
    if (m < 0) continue;
    const ModelKind kind = catalogue.kind(m);
    const CarDims& D = Vehicles::dims(kind);
    int mal = 0;
    double e1 = 0, e2 = 0;
    Siluetas* const sil = s.cars.siluetas;
    for (int a = 0; a < kAng; ++a) {
      const float ang = (float)a * 2 * PI / kAng, d = 60;
      auto uno = [&](bool figura) {
        return E.foto(ang, d, D.length, D.height, [&](float dd) {
          s.cars.clear();
          const int id = s.cars.spawn(kind, 0, E.at, 0, CarMode::Parked);
          Vehicle& c = s.cars[id];
          c.p = E.at, c.n = {0, 1, 0}, c.yaw = 0, c.driver = 1, c.lights = 0;
          s.cars.siluetas = figura ? sil : nullptr;
          s.cars.nhinge_ = s.cars.nsin_ = s.cars.ngente_ = 0;
          s.cars.drawOne(*P.r.gfx, s.view, c, dd, 0, false);
          if (!figura && kind == CarKind::Moto) s.drivers(*P.r.gfx);   // el retrato de la moto lleva a quien la conduce
          s.cars.siluetas = sil;
        });
      };
      Foto malla;
      for (int r = 0; r < 24; ++r) { s.stream.update({2324, 30, 1560}, {}, {0, 0, 1}, *P.r.gfx, 0); for (int z = 0; z < 8 && s.stream.step(); ++z) {} malla = uno(false); if (s.stream.loaded(m, 2)) break; }
      const Foto fig = uno(true);
      hoja.pon(a, k * 2, malla), hoja.pon(a, k * 2 + 1, fig);
      const float x = distinto(malla, fig, false), y = distinto(malla, fig, true);
      e1 += x, e2 += y;
      if (a % 12 == 0) continue;                 // de frente y de espaldas, el espejo es igual
      ++vistos, mal += x > y * 1.03f;            // casi iguales: una moto vista de espaldas es su propio espejo
    }
    s.cars.clear();
    ++clases, malos += mal, igual += e1, espejo += e2;
    printf("     %-12s diferencia con su malla %5.1f; con la malla en espejo %5.1f; al reves %d de %d\n", K[k], e1 / kAng, e2 / kAng, mal, kAng - 2);
  }
  hoja.guarda("orienta_vehiculos");
  check(malos == 0, "ninguna figura mira al lado contrario", "%.0f de %.0f al reves", malos, vistos);
  check(igual < espejo, "se parecen mas a su malla que al espejo", "%.1f frente a %.1f", igual / clases / kAng, espejo / clases / kAng);
}
static void personas(Partida& P) {
  puts("Personas: la figura contra la malla, andando y corriendo, desde 24 lados");
  Estudio E(P);
  Session& s = P.s;
  P.r.setMode(kScreenFull);
  s.start({2324, 30, 1560}, 0, 12, 7), P.settle();
  int malos = 0, vistos = 0;
  double igual = 0, espejo = 0;
  int casos = 0;
  Hoja hoja(12);
  for (int who = 0; who < 6; ++who) {
    Look l = folkLook((uint32_t)(who * 977 + 5), false);
    const float speed = who % 3 == 2 ? 3.9f : 1.35f;
    Ped p{};
    p.on = true, p.role = Role::Civil, p.look = l, p.p = E.at, p.v = V3{0, 0, speed}, p.yaw = 0, p.id = (uint32_t)(900 + who);
    p.body.style = styleOf(l, false), p.body.seed = 3;
    float z = 0;
    for (int f = 0; f < 500 + who * 23; ++f) z += speed / 120, p.body.track({0, 0, z}, 0, 1 / 120.f), p.body.set(Anim::Move), p.body.update(1 / 120.f, speed);
    int mal = 0;
    double e1 = 0, e2 = 0;
    for (int a = 0; a < kAng; ++a) {
      const float ang = (float)a * 2 * PI / kAng;
      const Foto malla = E.foto(ang, 30, 1.2f, 1.9f, [&](float) { s.people.draw(*P.r.gfx, s.view, l, p.body.cur, translate(p.p), 0, false, 0); });
      const Foto fig = E.foto(ang, 30, 1.2f, 1.9f, [&](float) { s.multitud.out = &s.figurantes, s.multitud.on = true, s.multitud.cerca = 14; s.multitud.sketch(*P.r.gfx, s.view, p, who); });
      hoja.pon(a, who * 2, malla), hoja.pon(a, who * 2 + 1, fig);
      const float x = distinto(malla, fig, false), y = distinto(malla, fig, true);
      e1 += x, e2 += y;
      if (a % 12 == 0) continue;
      ++vistos, mal += x > y * 1.03f;            // casi iguales: una moto vista de espaldas es su propio espejo
    }
    ++casos, malos += mal, igual += e1, espejo += e2;
    printf("     %s %-8s diferencia con su malla %5.1f; con la malla en espejo %5.1f; al reves %d de %d\n", speed > 3 ? "corre" : "anda ", femaleBody(l.body) ? "mujer" : "hombre", e1 / kAng, e2 / kAng, mal, kAng - 2);
  }
  hoja.guarda("orienta_personas");
  check(malos == 0, "ninguna figura mira al lado contrario", "%.0f de %.0f al reves", malos, vistos);
  check(igual < espejo, "se parecen mas a su malla que al espejo", "%.1f frente a %.1f", igual / casos / kAng, espejo / casos / kAng);
}
// ---- Los cuatro niveles --------------------------------------------------------------------------------------
struct Bulto { int x0 = 9999, x1 = -1, y0 = 9999, y1 = -1, n = 0; float ancho() const { return (float)(x1 - x0 + 1); } float alto() const { return (float)(y1 - y0 + 1); } };
static void niveles(Partida& P) {
  puts("Niveles de detalle: alejandose y acercandose, sin saltos de medida ni parpadeos");
  Session& s = P.s;
  Gfx& g = *P.r.gfx;
  P.r.setMode(kScreenFull);                      // a 800x480 es donde mas se notaria
  s.start({2324, 30, 1560}, 0, 12, 7), P.settle();
  const V3 at{2324, 900, 1560};
  auto draw = [&](float d, float a, auto pinta) {
    Camera cam;
    cam.at = at + V3{0, .8f, 0}, cam.eye = cam.at + V3{sinF(a) * d, d * .05f, cosF(a) * d}, cam.fovY = 56, cam.zNear = .4f, cam.zFar = 900;
    WorldView::Params p;
    p.lod = 1, p.interior = true;
    g.env_.fogStart = 800, g.env_.fogEnd = 900, g.env_.stars = 0, g.env_.discR = 0;
    g.beginFrame(cam), s.view.draw(g, cam, p), s.people.beginFrame(), s.figurantes.clear(), s.siluetas.frame();
    pinta(d);
    s.figurantes.flush(g), s.view.flush(g);
    for (uint16_t& q : g.skyLut_) q = kKey;
    g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
    Bulto c;
    for (int y = 0; y < 480; ++y) for (int x = 0; x < 800; ++x) if (g.pixels()[y * 800 + x] != kKey) c.x0 = std::min(c.x0, x), c.x1 = std::max(c.x1, x), c.y0 = std::min(c.y0, y), c.y1 = std::max(c.y1, y), ++c.n;
    return c;
  };
  // Un coche de cada tamano y una persona, de lado y en tres cuartos
  int cambios = 0, vaiven = 0, vistos[2][LOD_COUNT] = {};
  double peorAlto = 0, peorAncho = 0;
  int m = 0;
  while (catalogue.kind(m).k != CarKind::Sedan) ++m;
  const ModelKind kind = catalogue.kind(m);
  s.cars.clear();
  const int id = s.cars.spawn(kind, 0, at, 0, CarMode::Parked);
  Ped ped{};
  ped.on = true, ped.role = Role::Civil, ped.look = folkLook(977, false), ped.p = at, ped.v = V3{0, 0, 1.35f}, ped.id = 77;
  ped.body.style = styleOf(ped.look, false), ped.body.seed = 3;
  float z = 0;
  for (int f = 0; f < 700; ++f) z += 1.35f / 120, ped.body.track({0, 0, z}, 0, 1 / 120.f), ped.body.set(Anim::Move), ped.body.update(1 / 120.f, 1.35f);
  s.multitud.out = &s.figurantes, s.multitud.on = true, s.multitud.cerca = kManFigure;
  for (int que = 0; que < 2; ++que) {
    auto pinta = [&](float) {
      if (que) { if (!s.multitud.sketch(g, s.view, ped, 0)) s.people.draw(g, s.view, ped.look, ped.body.cur, translate(at), 0, false, 0); return; }
      Vehicle& c = s.cars[id];
      c.p = at, c.n = {0, 1, 0}, c.yaw = 0, c.driver = 0, c.lights = 0;
      s.cars.nhinge_ = s.cars.nsin_ = s.cars.ngente_ = 0;
      s.cars.drawOne(g, s.view, c, len(s.view.eye() - at), 0, false);
    };
    auto nivel = [&] { const uint16_t* q = que ? s.view.lods.people : s.view.lods.cars; for (int k = 0; k < LOD_COUNT; ++k) if (q[k]) return k; return -1; };
    for (float a : {PI / 2, .8f}) {
      if (!que) for (int r = 0; r < 40; ++r) { s.stream.update({2324, 30, 1560}, {}, {0, 0, 1}, g, 0); for (int k = 0; k < 8 && s.stream.step(); ++k) {} for (float d : {6.f, 20.f, 40.f}) draw(d, a, pinta); if (s.stream.loaded(m, 0) && s.stream.loaded(m, 1) && s.stream.loaded(m, 2)) break; }
      Bulto was;
      int before = -1;
      float dw = 0;
      const float far = que ? 90.f : 140.f;
      for (int ida = 0; ida < 2; ++ida)
        for (float t = 0; t <= 1; t += .004f) {
          const float d = ida ? far * powf(5 / far, t) : 5 * powf(far / 5, t);
          const Bulto c = draw(d, a, pinta);
          const int n = nivel();
          if (n >= 0) ++vistos[que][n];
          if (before >= 0 && n >= 0 && n != before) {       // justo al cambiar: la misma medida, descontando lo que se ha movido la camara
            ++cambios;
            const double k = dw / d, h = c.alto() / (was.alto() * k), w = c.ancho() / (was.ancho() * k), one = 1.5 / c.alto(), onw = 1.5 / c.ancho();
            peorAlto = std::max(peorAlto, fabs(h - 1) - one), peorAncho = std::max(peorAncho, fabs(w - 1) - onw);
            printf("     %s %s a %5.1f m, del nivel %d al %d: de alto %+.0f %%, de ancho %+.0f %%\n", que ? "persona" : "coche  ", ida ? "acercandose" : "alejandose ", d, before, n, (h - 1) * 100, (w - 1) * 100);
          }
          if (n >= 0) before = n, was = c, dw = d;
        }
      // En la frontera, temblando un 3 %: un cambio como mucho
      for (float edge : {que ? kManFigure : kCarFull, que ? 21.f : kCarFigure, que ? kManFar : kCarFar}) {
        int last = -1, k = 0;
        for (int f = 0; f < 60; ++f) { draw(edge * (1 + .03f * sinF((float)f * 1.7f)), a, pinta); const int n = nivel(); k += last >= 0 && n != last; last = n; }
        vaiven = std::max(vaiven, edge == kManFar || edge == kCarFar ? 0 : k);
      }
    }
  }
  s.cars.clear();
  check(cambios >= 16, "se pasa por los cuatro", "%.0f cambios de nivel", cambios);
  check(vistos[0][0] && vistos[0][1] && vistos[0][2] && vistos[0][3] && vistos[1][0] && vistos[1][1] && vistos[1][2] && vistos[1][3], "coches y personas, en los cuatro niveles");
  check(peorAlto < .10 && peorAncho < .14, "la medida no salta al cambiar", "%.0f %% de alto y %.0f %% de ancho, lo peor", peorAlto * 100, peorAncho * 100);
  check(vaiven <= 1, "en la frontera no se va y viene", "%.0f", vaiven);
}
// ---- En la ciudad: hacia donde avanza y hacia donde mira --------------------------------------------------------
struct Rastro { V3 p; float yaw = 0; bool on = false; };
struct Marcha {                                  // de un grupo de gente o de vehiculos
  const char* que;
  double t = 0, mal = 0, atras = 0;              // segundos andando; con el cuerpo a mas de 60 grados de su camino; a mas de 120
  double salto = 0;                              // lo mas que ha girado el cuerpo de una imagen a otra, en grados
  int seguidas = 0, peor = 0;
  void mira(Rastro& r, V3 p, float yaw, float dt, float least, float far) {
    if (r.on) {
      const float dx = p.x - r.p.x, dz = p.z - r.p.z, l = sqrtf(dx * dx + dz * dz), v = l / dt;
      if (l < far && v > least) {
        const float e = fabsf(vuelta(atan2f(dx, dz) - yaw));
        t += dt;
        if (e > PI / 3) mal += dt;
        if (e > PI * 2 / 3) atras += dt;
      }
      if (l < far) salto = fmax(salto, fabsf(vuelta(yaw - r.yaw)) * 180 / PI);
    }
    r = {p, yaw, true};
  }
  static float vuelta(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
};
static void ciudad(Partida& P) {
  puts("En la ciudad: el cuerpo apunta hacia donde avanza, imagen a imagen");
  Session& s = P.s;
  P.r.setMode(kScreenDefault);
  static Rastro g[Multitud::kMax], c[Caravana::kMax], v[Vehicles::kMax], p[Crowd::kMax];
  static int16_t gid[Multitud::kMax], cid[Caravana::kMax], vid[Vehicles::kMax];
  static uint32_t pid[Crowd::kMax];
  Marcha G{"gente ligera"}, C{"trafico ligero"}, V{"vehiculos completos"}, Q{"gente completa"};
  static const struct { V3 at; float hour; const char* name; } L[] = {{{3612, 5, 1900}, 12, "centro"}, {{3340, 20, 1500}, 16, "playa"}, {{2280, 30, 2030}, 17, "residencial"}, {{2700, 20, 3200}, 10, "industrial"}};
  s.traffic.limit = 29, s.crowd.limit = 26;
  const float dt = 1 / 30.f;
  for (const auto& q : L) {
    s.start(q.at, 0, q.hour, 11), P.settle();
    for (auto& r : g) r.on = false;
    for (auto& r : c) r.on = false;
    for (auto& r : v) r.on = false;
    for (auto& r : p) r.on = false;
    for (int f = 0; f < 30 * 40; ++f) {
      Input in;
      if (f % 300 < 200) in.held = 1u << A_FORWARD;
      if (f % 300 == 299) s.cam.yaw += 1.3f;
      P.frame(in, dt, f % 6 == 0);
      // Lo que se dibuja, que es lo que cuenta
      for (int i = 0; i < Multitud::kMax; ++i) {
        const auto& o = s.multitud.g[i];
        if (o.folk != gid[i]) g[i].on = false, gid[i] = o.folk;
        if (o.folk >= 0) G.mira(g[i], VISTO_G(o, i), o.yaw, dt, .5f, 1.2f); else g[i].on = false;
      }
      for (int i = 0; i < Caravana::kMax; ++i) {
        const auto& o = s.caravana.v[i];
        if (o.id != cid[i]) c[i].on = false, cid[i] = o.id;
        if (o.id >= 0) C.mira(c[i], VISTO_C(o, i), o.yaw, dt, 1, 4); else c[i].on = false;
      }
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Vehicle& o = s.cars[i];
        const int16_t id = o.mode == CarMode::Rail ? o.fleet : (int16_t)-2;
        if (id != vid[i]) v[i].on = false, vid[i] = id;
        if (id >= 0) V.mira(v[i], o.p, o.yaw, dt, 1, 4); else v[i].on = false;
      }
      for (int i = 0; i < Crowd::kMax; ++i) {
        const Ped& o = s.crowd.ped[i];
        if (!o.on || o.id != pid[i] || o.st == PedDo::Aboard || o.caido >= 0) p[i].on = false, pid[i] = o.on ? o.id : 0;
        if (o.on && o.role == Role::Civil && o.caido < 0 && o.st != PedDo::Aboard) Q.mira(p[i], o.p, o.yaw, dt, .5f, 1);
      }
    }
  }
  for (const Marcha* m : {&G, &C, &V, &Q}) printf("     %-20s %7.0f s en marcha; fuera de su camino %.2f %%, hacia atras %.2f %%; mayor giro en una imagen %.0f grados\n", m->que, m->t, 100 * m->mal / m->t, 100 * m->atras / m->t, m->salto);
  check(G.mal < G.t * .01 && G.atras < G.t * .003, "la gente ligera mira hacia donde anda", "%.2f %% fuera, %.2f %% hacia atras", 100 * G.mal / G.t, 100 * G.atras / G.t);
  check(C.mal < C.t * .001, "el trafico ligero avanza de frente", "%.2f %% fuera", 100 * C.mal / C.t);
  check(V.mal < V.t * .005, "los vehiculos completos, tambien", "%.2f %% fuera", 100 * V.mal / V.t);
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_orientacion RAIZ [parte] [CARPETA]"), 1;
  static Partida P(v[1]);
  const int part = n > 2 ? atoi(v[2]) : -1;
  gDir = n > 3 ? v[3] : nullptr;
  if (part < 0 || part == 0) vehiculos(P);
  if (part < 0 || part == 1) personas(P);
  if (part < 0 || part == 2) ciudad(P);
  if (part < 0 || part == 3) niveles(P);
  puts(gFail ? "MAL" : "Orientacion: bien");
  return gFail != 0;
}
