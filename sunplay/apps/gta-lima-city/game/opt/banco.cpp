#include "game/opt/banco.h"
#include <cstdio>
namespace gp4 {
#include "game/crime/crime.h"
// Avenida, mercado, pasajes, conduccion a fondo (carga de sectores), subida al cerro, persecucion y, en la explanada junto a Las Maquinarias, los coches en corro
static const Escenario::Sitio kSitio[Escenario::kN] = {
    {"avenida densa", Escenario::Maneja, antes(5019, 304, 11384), 18, antes(3734, 247, 13123), 17, 1.6f}, {"mercado", Escenario::Maneja, antes(3159, 246, 12913), 11, antes(2796, 210, 17382), 9, 1},
    {"pasajes", Escenario::Maneja, antes(3359, 285, 11409), 17, antes(4461, 302, 11070), 10, 1},          {"a fondo", Escenario::Maneja, antes(3105, 215, 16650), 13, antes(2550, 193, 18974), 28, 1},
    {"cerro", Escenario::Maneja, antes(5643, 349, 10327), 9, antes(6028, 387, 9115), 14, 1},              {"persecucion", Escenario::Huye, antes(4423, 271, 12390), 20, antes(3105, 213, 16650), 24, 1},
    {"en corro", Escenario::Corro, antes(3470, 220, 16765), 12, {}, 0, 0},                           {"choques", Escenario::Vuela, antes(3470, 220, 16765), 12, {}, 0, 0}};
const Escenario::Sitio& Escenario::sitio(int k) { return kSitio[k]; }
void Escenario::anillo(Session& s, int n, float r, bool hurt) {
  static const CarKind K[8] = {CarKind::Sedan, CarKind::Hatch, CarKind::Suv, CarKind::Pickup, CarKind::Van, CarKind::Sport, CarKind::Truck, CarKind::Bus};
  const V3 c = s.player.p;
  for (int i = 0; i < n && nring_ < 24; ++i) {
    const float a = (float)i * 2 * PI / (float)n;
    const V3 p{c.x + 26 + cosF(a) * r * 1.6f, c.y, c.z + sinF(a) * r * .55f};
    const int v = s.cars.spawn(K[i & 7], i & 15, p, atan2f(c.x + 26 - p.x, c.z - p.z), CarMode::Loose);
    if (v < 0) return;
    if (hurt) s.cars[v].health = 8 + (float)(i * 11 % 40);
    ring_[nring_++] = v;
  }
}
void Escenario::begin(Session& s, int k) {
  const Sitio& q = kSitio[k];
  k_ = k, f_ = 0, car_ = -1, nring_ = 0, jam_ = back_ = 0, rng_ = Rng{(uint32_t)(9 + k)};
  // La densidad no depende de los ajustes de cada cual: si no, dos consolas no se podrian comparar
  const bool solo = llano();
  s.traffic01 = q.coches, s.traffic.limit = q.coches > 1.2f ? 40 : 22, s.people01 = solo ? 0 : 1, s.crowd.limit = 21;
  s.fondo(), s.multitud.reseed(23), s.caravana.reseed(41);
  s.cars.clear(), s.cars.fleet.reset(), s.crowd.clear(), s.crowd.folk.reset(), s.traffic.reseed(5), s.crowd.reseed(9), s.time = 0;
  s.edad = 2, s.crece(2), s.crime.clear();
  s.start({q.p.x, vi::mundo->farTerrain(q.p.x, q.p.z) + 2, q.p.z}, PI / 2, q.hour, 5);
  s.weather.setSky(Sky::Clear, 6000), s.weather.snap();
}
void Escenario::drive(Session& s, Input& in, float dt) {
  in.held = in.pressed = 0, in.lookX = in.lookY = 0;
  auto key = [&](Action a, bool on) { if (on) in.held |= 1u << a; };
  const int f = f_++;
  s.player.health = 100;
  if (!llano()) {
    if (!s.player.driving()) {
      if (car_ < 0) car_ = s.deliver(CarKind::Sedan, 2, 100, 1);
      if (car_ >= 0 && s.player.state == PState::Foot) s.player.p = s.cars.door(car_), in.pressed = f % 30 == 0 ? 1u << A_VEHICLE : 0;
      return;
    }
    if (kSitio[k_].que == Huye && f % 150 == 0) s.crime.wanted.set(4, s.player.pos());   // que no se acabe
    if (!s.gps.on) s.gps.set(kSitio[k_].to, "banco");
    // Conductor sencillo: sigue la linea del GPS por la derecha y frena en las curvas
    Vehicle& c = s.cars[s.player.car()];
    c.health = 100;
    const Gps& g = s.gps;
    const float v = c.speed();
    // Se parte de donde el coche queda respecto a la linea, y el punto se lleva al eje de la calle: la linea va de cruce en cruce
    auto ahead = [&](float d) {
      V3 q{c.p.x, 0, c.p.z}, r{g.to.x, 0, g.to.z};
      int i = g.first + 1;
      if (g.first >= 0 && i < g.n) {
        const V3 a{g.line[g.first].x, 0, g.line[g.first].z}, u = V3{g.line[i].x, 0, g.line[i].z} - a;
        q = a + u * clampf(dot(q - a, u) / fmaxf(dot(u, u), .01f), 0, 1);
      }
      for (; i < g.n; ++i) {
        const V3 t{g.line[i].x, 0, g.line[i].z};
        const float l = len(t - q);
        if (l >= d) { r = q + (t - q) * (d / l); break; }
        d -= l, q = t;
      }
      float at, lat;
      if (const int e = i < g.n ? s.world->nearestEdge(r.x, r.z, 12, &at, &lat) : -1; e >= 0 && fabsf(lat) > .4f) {
        V3 u;
        const V3 z = s.world->along(e, at, 0, &u), w = norm(r - q + V3{1e-4f, 0, 0});
        if (fabsf(u.x * w.x + u.z * w.z) > .8f) r.x = z.x, r.z = z.z;
      }
      return r;
    };
    float at, lat, hw = 3.6f, tope = 99;
    if (const int e = s.world->nearestEdge(c.p.x, c.p.z, 14, &at, &lat); e >= 0) hw = s.world->edge[e].oneway ? 2.2f : s.world->edge[e].hw, tope = kSitio[k_].vmax > 20 ? 99 : s.world->edge[e].speed * 1.15f + 1;
    const float lado = clampf(hw * .48f, .4f, 1.7f);
    const V3 a = ahead(5 + fabsf(v) * .75f), b = ahead(8 + fabsf(v) * .75f), z = ahead(24 + fabsf(v));
    const V3 d = norm(V3{b.x - a.x + 1e-5f, 0, b.z - a.z}), t{a.x - d.z * lado, 0, a.z + d.x * lado};
    const float e = remainderf(atan2f(t.x - c.p.x, t.z - c.p.z) - c.yaw, 2 * PI), bend = fabsf(remainderf(atan2f(z.x - b.x, z.z - b.z) - atan2f(d.x, d.z), 2 * PI));
    const float vmax = fminf(kSitio[k_].vmax, tope);
    float want = clampf(vmax - bend * 14, 5, vmax);
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& q = s.cars[i];
      if (q.mode == CarMode::None || i == s.player.car()) continue;
      const V3 o = q.p - c.p;
      const float al = dot(o, c.fwd()), lt = dot(o, c.side());
      if (al > 0 && al < 6 + v * 1.2f && fabsf(lt) < 1.9f) want = fminf(want, fmaxf(0, (al - 6) * .8f));
    }
    jam_ = fabsf(v) < .8f ? jam_ + dt : fmaxf(0, jam_ - dt * 2);
    if (jam_ > 4) back_ = 2.4f, jam_ = 0;
    if ((back_ -= dt) > 0) { key(A_BACK, true), key(e > 0 ? A_RIGHT : A_LEFT, true); return; }
    key(A_FORWARD, v < want), key(A_BACK, v > want + 2.5f), key(A_LEFT, e > .05f), key(A_RIGHT, e < -.05f);
    return;
  }
  // Quien mira no se mueve: si un coche lo tira, vuelve a su sitio. Asi la camara ve siempre lo mismo
  if (f == 0) sitio_ = s.player.p;
  else if (s.player.state != PState::Foot || len(s.player.p - sitio_) > 1) s.player.place(sitio_, PI / 2), s.cam.reset(s.player.target());
  if (kSitio[k_].que == Vuela) {                                  // cada segundo y medio, un choque de frente con gente dentro: vuelos, caidas y ragdoll sin parar
    s.cam.yaw = PI / 2;
    if (f == 0) anillo(s, 8, 24, false);
    if (f % 45 == 0) for (int k = 0; k < 2; ++k) {
      Vehicle& c = s.cars[ring_[(f / 45 * 2 + k) % nring_]];
      if (c.mode == CarMode::None) continue;
      const CarKind clase = c.kind;
      const uint8_t pintura = c.paint;
      const V3 p{s.player.p.x + 24, s.player.p.y, s.player.p.z + (k ? 9.f : -9.f)};
      s.cars.remove(ring_[(f / 45 * 2 + k) % nring_]);
      const int v = s.cars.spawn(clase, pintura, p, k ? PI : 0, CarMode::Loose);
      if (v < 0) continue;
      ring_[(f / 45 * 2 + k) % nring_] = v;
      s.cars[v].driver = (uint8_t)(20 + f / 45 * 2 + k), s.cars[v].v = s.cars[v].fwd() * rng_.r(17, 23);
    }
    return;
  }
  if (f == 0) anillo(s, 20, 34, false);
  s.cam.yaw = PI / 2;
  for (int i = 0; i < nring_; ++i) {
    Vehicle& c = s.cars[ring_[i]];
    if (c.mode == CarMode::None || c.libre) continue;
    c.fuel = 1, c.health = 100, c.brake = 0, c.throttle = .7f, c.steer = i & 1 ? .55f : -.55f;
  }
}
bool Pasada::step(Session& s, Input& in, float& dt, bool& medir) {
  medir = false;
  dt = 1 / 30.f;                                  // siempre el mismo paso: el reloj no cambia lo que pasa
  if (f_ < 0) {
    if (!hechas) on_ = sonda.on, serie_ = sonda.serie;
    if (hechas >= Escenario::kN) return stop(), false;
    sonda.on = true, sonda.serie = false;
    banco.begin(s, hechas), f_ = 0, espera_ = 0;
    in = Input{};
    return true;
  }
  if (f_ == 0 && ++espera_ < 900 && (espera_ < 30 || !s.ready() || s.moving())) return in = Input{}, true;
  banco.drive(s, in, dt);
  if (++f_ == Escenario::kCalienta) sonda.clear();
  medir = f_ > Escenario::kCalienta;
  if (f_ < Escenario::kCalienta + Escenario::kMide) return true;
  r[hechas++] = sonda.informe(), f_ = -1;
  return true;
}
int Pasada::texto(char* out, int n, const char* version, int k) const {
  if (k < 0) {
    int o = snprintf(out, (size_t)n, "GTA Lima City %s: banco de pruebas\nescena;IPS;media ms;p50;p95;p99;peor;tarde;logica;escena;geometria;relleno;interfaz", version);
    for (int i = 0; i < Sonda::kTramos && o < n; ++i) o += snprintf(out + o, (size_t)(n - o), ";%s us", Sonda::nombre(i));
    if (o < n) o += snprintf(out + o, (size_t)(n - o), ";nucleo 1 ms;maximo;espera ms;fisica completa;simple;dormidos;PSRAM usada KB;pico;libre;interna usada KB;pico;libre\n");
    return o < n ? o : n - 1;
  }
  const Sonda::Informe& q = r[k];
  int o = snprintf(out, (size_t)n, "%s;%.1f;%.2f;%.1f;%.1f;%.1f;%.2f;%u", kSitio[k].name, (double)q.fps, (double)q.media / 1000, (double)q.p50 / 1000, (double)q.p95 / 1000, (double)q.p99 / 1000, (double)q.peor / 1000, (unsigned)q.tarde);
  for (int i = 0; i < 5 && o < n; ++i) o += snprintf(out + o, (size_t)(n - o), ";%.2f", (double)q.fase[i] / 1000);
  for (int i = 0; i < Sonda::kTramos && o < n; ++i) o += snprintf(out + o, (size_t)(n - o), ";%.0f", (double)q.tramo[i]);
  if (o < n) o += snprintf(out + o, (size_t)(n - o), ";%.2f;%.2f;%.2f;%.1f;%.1f;%.1f;%u;%u;%u;%u;%u;%u\n", (double)q.nucleo1 / 1000, (double)q.nucleo1Max / 1000, (double)q.espera / 1000, (double)q.completa, (double)q.simple, (double)q.dormidos, (unsigned)(q.psramUsada >> 10), (unsigned)(q.psramPico >> 10), (unsigned)(q.psramLibre >> 10), (unsigned)(q.internaUsada >> 10), (unsigned)(q.internaPico >> 10), (unsigned)(q.internaLibre >> 10));
  return o < n ? o : n - 1;
}
}  // namespace gp4
