#include "game/session.h"
#include "game/opt/sonda.h"
#include "src/metro.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace gp4 {
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

const char* Session::begin(FileSystem* fs, const Assets* c, WorldData* w, Renderer* rr) {
  common = c, world = w, r = rr;
  if (!catalogue.begin(c)) return "El catálogo de vehículos no es de esta versión";
  if (!stream.begin(fs, w, c)) return "No hay memoria para los sectores";
  col.begin(w, &stream);
  if (!view.begin(w, &stream, c)) return "Faltan objetos en comun.gp4";
  view.recorta(*r->gfx);
  if (!cars.begin(w, &col, c)) return "Faltan vehículos en comun.gp4";
  stream.onCar = [](int m, const Mesh& k) { repartirZonas(k, m < kModels ? catalogue.kind(m) : ModelKind((CarKind)(m - kModels))); };
  if (!people.begin(c)) return "Faltan personas en comun.gp4";
  if (!traffic.begin(w, &col, &cars, 5)) return "No hay memoria para el tráfico";
  if (!crowd.begin(w, &col, &cars, &traffic, 9)) return "No hay memoria para el padrón";
  cars.fleet.vida = crowd.folk.vida, traffic.folk = &crowd.folk;
  if (!gps.begin(&traffic)) return "No hay memoria para el GPS";
  if (!doors.begin(w, &col, c)) return "Faltan puertas en comun.gp4";
  crowd.doors = &doors, crowd.acc = &accidentes;
  if (!tren.begin(w, c)) return "Falta el tren en comun.gp4";
  if (const char* e = tren.pasaje.carga(*fs, "gp4/metro.bin")) return e;
  if (!letreros.begin(c)) return "Faltan los letreros en comun.gp4";
  dialogo.begin(this), crowd.boca = &dialogo;
  accidentes.begin(this);
  player.begin(&col, &cars), player.acc = &accidentes;
  view.setSignals(traffic.signals());
  crime.begin(this);
  if (const int64_t n = fs->size("gp4/figuras.bin"); n > 0) {
    uint8_t* m = (uint8_t*)bigAlloc((size_t)n);
    const int f = fs->open("gp4/figuras.bin", false);
    bool ok = m && f >= 0;
    for (int64_t o = 0; ok && o < n; o += 1 << 16) { const uint32_t k = (uint32_t)std::min<int64_t>(n - o, 1 << 16); ok = fs->read(f, (uint32_t)o, m + o, k) == (int32_t)k; }
    if (f >= 0) fs->close(f);
    if (!ok) return "No se puede leer figuras.bin";
    if (const char* e = figuras.open(m, (size_t)n)) return e;
    if (!figurantes.begin() || !multitud.begin(w, &col, &traffic, &figuras, &people, &crowd)) return "No hay memoria para la multitud";
    if (!siluetas.begin(&figuras, &figurantes, &view.extra()) || !caravana.begin(w, &traffic, &cars)) return "No hay memoria para el tráfico lejano";
    multitud.out = &figurantes, crowd.multitud = &multitud, traffic.caravana = &caravana, cars.siluetas = &siluetas;
  }
  return nullptr;
}
void Session::start(V3 p, float yaw, float hour, uint32_t seed) {
  tren.corta(), cars.clear(), traffic.clear(), crowd.clear(), gps.clear(), view.clearHidden(), accidentes.clear();
  weather.begin(seed, hour);
  crowd.folk.plan(hour, weather.day(), p), cars.fleet.settle(p);   // a esta hora, cada uno en lo suyo
  r->gfx->setEnvironment(environment());
  stream.relightAll(*r->gfx);
  rng_ = Rng(seed + 17);
  col.setRoom(nullptr);
  stream.wantInterior(-1);
  drop_ = {};
  poi_ = -1, taxiCar = -1, nroom = nshow = 0, otherPed = -1, nrider = 0;
  player = Player{};
  player.look = heroLook(hero), cine.corta(), cam.cine = {};
  player.begin(&col, &cars), player.acc = &accidentes;
  crime.arsenal.clear();
  crime.clear();
  go_ = Go::None;
  black_ = 1, wantBlack_ = true, atBlack_ = false;
  go(Go::Place, -1, p, yaw);
}
void Session::crece(int e) {
  edad = e;
  player.look = heroLook(hero);
  if (e == 2) player.look.top = kOutfit[eco.wearing].top, player.look.bottom = kOutfit[eco.wearing].bottom;
}
int Session::roomOf(int i) const {
  const int k = poi(i).interior;
  return k == 0 && homeStage > 0 ? (homeStage == 1 ? 18 : 19) : k;  // casa, casa2, casa3 en interiores.bin
}
int Session::addRoom(const Look& l, V3 p, float yaw, bool sit, const char* name) {
  if (nroom >= 10) return -1;
  RoomPed& q = room[nroom];
  q = RoomPed{};
  q.look = l, q.p = p, q.yaw = yaw, q.sit = sit, q.name = name;
  return nroom++;
}
Environment Session::environment() const {
  Environment e = weather.environment();
  if (!reflect) e.wet *= .25f;                              // se nota que ha llovido, pero sin brillo del cielo
  if (!haze) e.fogStart = fmaxf(e.fogStart, reach * .55f), e.fogEnd = fmaxf(e.fogEnd, reach);
  e.fogEnd = fminf(e.fogEnd, reach), e.fogStart = fminf(e.fogStart, e.fogEnd * .6f);  // lo que no se dibuja, lo tapa la bruma
  return e;
}
void Session::go(Go g, int id, V3 p, float yaw, float hours) {
  if (g == Go::Hours && go_ != Go::None && !atBlack_) { goHours_ += hours; return; }   // ya iba a otro sitio (repetir una mision que empieza a cierta hora): las dos cosas a la vez
  go_ = g, goId_ = id, goP_ = p, goYaw_ = yaw, goHours_ = hours;
  wantBlack_ = true, atBlack_ = false, wait_ = 0;
}
const char* Session::street() const {
  if (poi_ >= 0) return poiName(poi_);
  const V3 p = player.pos();
  for (int i = 0; i < world->nplace; ++i)
    if (flat({world->place[i].x, 0, world->place[i].z}, p) < 32) return world->str(world->place[i].name);
  const int e = world->nearestEdge(p.x, p.z, 45);
  const char *s = e >= 0 ? world->str(world->edge[e].name) : "", *h = world->hoodAt(p.x, p.z);
  // Como en los letreros: Av., Jr., Ca. y Psje.
  static const struct { const char *largo, *corto; } V[] = {{"Avenida ", "Av. "}, {"Jirón ", "Jr. "}, {"Calle ", "Ca. "}, {"Pasaje ", "Psje. "}};
  static char corto[64];
  for (const auto& v : V) if (const size_t n = strlen(v.largo); !strncmp(s, v.largo, n)) return snprintf(corto, sizeof corto, "%s%s", v.corto, s + n), corto;
  return *s ? s : *h ? h : kZoneName[world->zoneAt(p.x, p.z)];   // muchas calles de ladera no tienen nombre: queda el barrio
}
float Session::trafficDensity() const {
  const V3 p = intro ? cam.camera().eye : where();
  static const float Z[WZ_COUNT] = {1.f, .95f, .8f, .62f, .85f, .6f, .3f, .26f, .8f, .42f};
  const float h = weather.hour();
  const float day = h < 5 ? .28f : h < 7 ? .6f : h < 9.5f ? 1.f : h < 16 ? .8f : h < 20 ? 1.f : h < 23 ? .66f : .42f;
  return Z[world->zoneAt(p.x, p.z)] * day * (1 - .2f * weather.rain()) * traffic01;
}
float Session::crowdDensity() const {
  const V3 p = intro ? cam.camera().eye : where();
  static const float Z[WZ_COUNT] = {1.f, .92f, .8f, .5f, .95f, .4f, .14f, .12f, .3f, .3f};
  const float h = weather.hour(), day = h < 6 ? .12f : h < 8 ? .5f : h < 21 ? 1.f : h < 24 ? .6f : .3f;
  return Z[world->zoneAt(p.x, p.z)] * day * (1 - .62f * weather.rain()) * people01;
}
void Session::fondo(int parte) {
  if (fondo_ <= 0) return;
  const bool on = crowd.supplied();
  if (parte == 0 && on) multitud.think(), crowd.folk.update(weather.hour(), weather.day(), fondoAt_);
  if (parte == 1 && on) caravana.think();
  if (parte == 2) {
    if (on) cars.fleet.update(fondo_, weather.hour(), weather.day(), fondoAt_);
    fondo_ = 0;
  }
}
void Session::luz() {
  if (luz_) luz_ = false, light(lod < .6f ? 1 : 3);   // si falta tiempo, de una en una: la vuelta entera sigue cabiendo antes de la siguiente
}
void Session::light(int budget) {
  Gfx& g = *r->gfx;
  if (g.relighting()) g.continueRelight(budget);
}
// Sitio libre para un coche: en la calle mas cercana o, si es un cruce o esta llena, en las de alrededor.
// `onLane`: si junto a la acera no cabe, vale el propio carril (para la grua).
bool Session::curb(V3 p, float half, bool onLane, V3* out, float* yaw) const {
  for (int pass = 0; pass < (onLane ? 2 : 1); ++pass) {
    Lane seen[9];
    int nseen = 0;
    for (int turn = 0; turn < 9; ++turn) {
      const float a = turn * .785f, r = turn ? 38.f : 0;
      float s;
      const Lane l = traffic.lanes.nearest({p.x + cosF(a) * r, p.y, p.z + sinF(a) * r}, turn ? 30 : onLane ? 400 : 90, &s);
      bool again = l < 0;
      for (int i = 0; i < nseen; ++i) again |= seen[i] == l;
      if (again) continue;
      seen[nseen++] = l;
      const float L = traffic.lanes.length(l);
      for (int t = 0; t < 16; ++t) {
        const float q = s + (t & 1 ? 1 : -1) * (6 + t / 2 * 5.f);
        if (q < half + 2 || q > L - half - 7) continue;
        V3 d;
        const V3 at = pass ? traffic.lanes.at(l, q, traffic.lanes.offset(l), &d) : traffic.lanes.at(l, q, traffic.lanes.E(l).hw - 1.15f, &d);
        bool taken = !pass && !cars.clearSpot(at, half);
        for (int i = 0; pass && i < Vehicles::kMax; ++i) {  // en el carril: basta con no pisar a nadie, aunque haya aparcados al lado
          const Vehicle& o = cars[i];
          const V3 e = o.p - at;
          if (o.mode != CarMode::None && fabsf(e.y) < 4 && fabsf(e.x * d.x + e.z * d.z) < half + Vehicles::dims(o.kind).length * .5f + 1 && fabsf(e.x * d.z - e.z * d.x) < 1.95f) taken = true;
        }
        taken |= cars.parkedNear(at, pass ? 2.2f : half + 3);
        if (taken) continue;
        *out = at, *yaw = atan2f(d.x, d.z);
        return true;
      }
    }
  }
  return false;
}
int Session::deliver(ModelKind k, int paint, float health, float fuel) {
  V3 at;
  float yaw;
  if (!curb(where(), Vehicles::dims(k).length * .5f, false, &at, &yaw)) return -1;
  const int c = cars.spawn(k, paint, at, yaw, CarMode::Loose);
  if (c >= 0) cars[c].owned = true, cars[c].brake = 1, cars[c].health = health, cars[c].fuel = fuel, ponerChapa(cars[c], 0, (int)k.model + paint), cars[c].saludVista = health;
  return c;
}
bool Session::rescue() {
  if (!player.driving()) return false;
  Vehicle& c = cars[player.car()];
  V3 at;
  float yaw;
  if (!curb(c.p, Vehicles::dims(c.kind).length * .5f, true, &at, &yaw)) return false;
  c.p = at, c.yaw = yaw;
  c.v = {}, c.n = {0, 1, 0}, c.vy = c.yawRate = c.steer = c.throttle = c.impact = 0, c.air = c.flooded = false;
  c.libre = c.conoce = false, c.postura = Postura::Ruedas, c.inercia = c.w = {}, c.tiron = c.roce = 0, c.toca = 0;   // la grua lo deja sobre sus ruedas
  player.stuck = 0;
  black_ = 1;  // un parpadeo a negro
  return true;
}
Look Session::driverLook(int i) const {
  if (i >= 0 && i == choferDe) return chofer;
  const Vehicle& c = cars[i];
  if (c.police) return officerLook(c.driver, c.police > 1);
  const int who = traffic.folkOf(i);
  Look l = who >= 0 ? crowd.folk.look(who) : randomLook(c.driver * 977u);
  if (c.kind == CarKind::Ambulance) l.top = 2, l.bottom = 1;
  return l;
}
int Session::eject(int i, bool haste) {
  Vehicle& c = cars[i];
  const int who = c.driver ? traffic.folkOf(i) : -1;
  const Look l = driverLook(i);
  traffic.detach(i);
  if (c.mode == CarMode::Rail) c.mode = CarMode::Loose;
  c.throttle = c.steer = 0, c.brake = 1, c.horn = false;
  const int k = c.driver ? crowd.alight(Role::Civil, l, i, 0, haste) : -1;
  if (k >= 0 && who >= 0 && crowd.incarnate(k, who)) crowd.folk.remember(who, Memory::Robbed, weather.day());
  c.driver = 0, c.who = -1;
  if (c.con >= 0 && c.mate && !c.police) {        // quien iba a su lado tampoco se queda
    const int con = c.con, z = crowd.alight(Role::Civil, mateLook(i), i, 1, haste);
    if (z >= 0) crowd.incarnate(z, con), crowd.react(z, PedDo::Panic, c.p, .1f);
    else crowd.folk.vida[con].busy = (uint8_t)Busy::Free;
    c.mate = 0, c.con = -1;
  }
  return k;
}
void Session::boarders() {
  for (int k = 0; k < crowd.nboarded; ++k) {
    const Crowd::Seated& q = crowd.boarded[k];
    Vehicle& c = cars[q.car];
    if (c.mode == CarMode::None || c.mode == CarMode::Player) continue;
    if (q.role != Role::Civil) {  // de una patrulla: game/crime/police decide cuando arrancan
      (q.seat ? c.mate : c.driver) = q.badge;
      continue;
    }
    if (q.seat) {                                // quien lo acompana: ya pueden irse
      if (q.seat == 1 && !c.mate && q.folk >= 0) c.mate = (uint8_t)(1 + q.folk % 254), c.con = q.folk, crowd.folk.vida[q.folk].busy = (uint8_t)Busy::Passenger;
      if (c.mode != CarMode::Parked) traffic.driver(q.car).pause = fminf(traffic.driver(q.car).pause, .4f);
      continue;
    }
    if (c.driver) continue;
    c.driver = (uint8_t)(1 + (q.folk >= 0 ? q.folk : q.car) % 254), c.who = q.folk;
    if (q.folk >= 0) crowd.folk.vida[q.folk].busy = (uint8_t)Busy::Wheel;
    traffic.join(q.car, Job::Wander);
    if (crowd.boarding(q.car)) traffic.driver(q.car).pause = 7;   // espera a quien viene con el
  }
}
void Session::clearRoad(const Crowd::Context& c) {
  // Con la pantalla en negro (al repetir una mision, por ejemplo) se recogen los coches que se quedaron tirados en el intento anterior:
  // varios en el mismo cruce lo dejaban cerrado. Los del jugador no se pierden: quedan junto a la acera
  for (int i = 0; c.fill && i < Vehicles::kMax; ++i) {
    Vehicle& k = cars[i];
    if (k.mode != CarMode::Loose || k.driver || k.mate || k.mission || k.police || k.garage >= 0 || k.fleet >= 0 || i == player.car() || i == player.entering() || i == conAcompanantes() || i == taxiCar) continue;
    if (flat(k.p, player.pos()) < 9) continue;
    if (V3 at; k.owned) {
      if (float yaw; curb(k.p, Vehicles::dims(k.kind).length * .5f, false, &at, &yaw) && flat(at, k.p) > 1.5f) k.p = at, k.yaw = yaw, k.v = {}, k.n = {0, 1, 0};
    } else cars.remove(i);
  }
  if (((int)(time * 30) & 15) != 0) return;      // un par de veces por segundo
  for (int i = 0; i < Vehicles::kMax; ++i) {
    float& b = traffic.blame[i];
    if (b <= 0) continue;
    Vehicle& k = cars[i];
    const float was = b;
    b = 0;                                       // si sigue estorbando, volvera a apuntarse
    if ((k.mode != CarMode::Loose && k.mode != CarMode::Parked) || k.driver || k.mission || i == player.car() || i == player.entering() || i == conAcompanantes()) continue;
    const float d = flat(k.p, player.pos());
    const bool seen = flat(k.p, c.camera) < 9 || (r->gfx->visible(k.p + V3{0, 1, 0}, 2.6f) && col.ray(c.camera, k.p + V3{0, 1.2f, 0}) > .95f);
    if (seen && was < 55 && !(was > 16 && crowd.fetch(i, c))) continue;
    if (seen && was < 55) return;                // ya viene su dueno
    if (d < 14 || (seen && d < 22)) continue;
    if (k.owned) {                               // el del jugador no se pierde: la grua lo deja junto a la acera
      V3 at;
      float yaw;
      if (curb(k.p, Vehicles::dims(k.kind).length * .5f, false, &at, &yaw)) k.p = at, k.yaw = yaw, k.v = {}, k.n = {0, 1, 0};
    } else cars.remove(i);
    return;
  }
}
// Una mision va a poner un coche junto a la acera y prueba dieciseis sitios de esa calle (en las cortas, todos son el mismo). Con tanto
// trafico alguna vez no quedaba ninguno: aqui se despeja uno, quitando a quien solo pasaba por alli. `ya`: aunque se vea
void Session::sitio(V3 p, ModelKind k, bool ya) {
  float d, lat;
  const int e = world->nearestEdge(p.x, p.z, 120, &d, &lat);
  if (e < 0) return;
  const WEdge& E = world->edge[e];
  const float half = Vehicles::dims(k).length * .5f, lo = E.trimA + 9, hi = fmaxf(lo, E.len - E.trimB - 9);
  V3 g[16];
  for (int t = 0; t < 16; ++t) {
    g[t] = world->along(e, clampf(d + (t & 1 ? 1 : -1) * (5 + t / 2 * 4.5f), lo, hi), (lat >= 0 ? 1.f : -1.f) * (E.hw - 1.15f));
    if (cars.clearSpot(g[t], half + .5f) && !cars.parkedNear(g[t], half + 3) && !caravana.close(g[t], half + .5f)) return;
  }
  const V3 eye = cam.camera().eye;
  auto fuera = [&](int i) {                      // se puede quitar
    const Vehicle& c = cars[i];
    if (c.police || c.mission || c.owned || c.mate || c.garage >= 0 || i == player.car() || i == player.entering() || i == conAcompanantes() || i == taxiCar) return false;
    if (c.mode == CarMode::Rail ? !traffic.driver(i).on || traffic.driver(i).job != Job::Wander : c.mode != CarMode::Loose || c.driver) return false;
    return ya || !(flat(c.p, eye) < 9 || (r->gfx->visible(c.p + V3{0, 1, 0}, 2.6f) && col.ray(eye, c.p + V3{0, 1.2f, 0}) > .95f));
  };
  for (const V3& q : g) {
    if (cars.parkedNear(q, half + 3)) continue;  // los de los vecinos no se mueven
    int who[8], n = 0;
    bool ok = true;
    for (int i = 0; i < Vehicles::kMax && ok; ++i)
      if (cars[i].mode != CarMode::None && flat(cars[i].p, q) < half + .5f + Vehicles::dims(cars[i].kind).length * .5f) ok = n < 8 && fuera(i), who[n < 8 ? n : 7] = i, ++n;
    if (!ok) continue;
    for (int i = 0; i < n; ++i) if (cars[who[i]].mode == CarMode::Rail) traffic.letGo(who[i]); else cars.remove(who[i]);
    caravana.sweep(q, half + .5f);
    return;
  }
}
void Session::curbside(float dt) {
  if (drop_.car < 0) {
    if ((drop_.next -= dt) > 0 || crime.wanted.stars()) return;
    drop_.next = 1.5f;
    for (int i = 0; i < Vehicles::kMax && drop_.car < 0; ++i) {
      const Vehicle& c = cars[i];
      const Driver& d = traffic.driver(i);
      const float r = flat(c.p, player.pos());
      if (c.mode != CarMode::Rail || !d.on || d.job != Job::Wander || d.inCurve || d.pause > 0 || d.npath || c.police || c.mission || c.kind == CarKind::Bus || c.kind == CarKind::Truck || c.kind == CarKind::Moto || c.kind == CarKind::Ambulance) continue;
      const WEdge& E = traffic.lanes.E(d.lane);
      if (r < 14 || r > 52 || c.speed() < 3 || c.speed() > 13 || E.cls >= WC_HIGHWAY || E.sw <= 0 || (E.lanes > 1 && !Lanes::idx(d.lane)) || d.s < 14 || d.s > traffic.lanes.length(d.lane) - 34) continue;
      drop_.car = i, drop_.ped = -1, drop_.t = 0;
    }
    return;
  }
  const Vehicle& c = cars[drop_.car];
  Driver& d = traffic.driver(drop_.car);
  drop_.t += dt;
  if (c.mode != CarMode::Rail || !d.on || !c.driver || drop_.t > 16) {
    drop_.car = -1, drop_.next = 12;
    return;
  }
  d.pause = fmaxf(d.pause, .7f), d.dlatTo = .75f;
  if (drop_.ped < 0) {
    if (c.speed() < .15f && drop_.t > .6f && (drop_.ped = crowd.dropOff(drop_.car, catalogue.doors(c.kind).rear() && (c.driver & 1) ? 3 : 1)) < 0) drop_.t = 99;
  } else if (!crowd.ped[drop_.ped].riding())
    drop_.car = -1, drop_.next = rng_.r(14, 32);
}
int Session::taxi() {
  if (taxiCar >= 0 && cars[taxiCar].mode != CarMode::None) return taxiCar;
  const V3 p = where();
  // Sale de una calle a unos 90 m y llega conduciendo
  const int id = traffic.hire(CarKind::Taxi, p, 0);   // el libre mas cercano del parque
  for (int t = 0; t < 24; ++t) {
    const float a = t * 2.4f, d = 75 + t * 2.f;
    const V3 q{p.x + cosF(a) * d, p.y, p.z + sinF(a) * d};
    float s;
    const Lane l = traffic.lanes.nearest(q, 30, &s);
    if (l < 0 || traffic.lanes.E(l).cls >= WC_HIGHWAY) continue;
    if (r->gfx->visible({q.x, q.y + 1, q.z}, 3)) continue;
    taxiCar = traffic.spawnGoto(id >= 0 ? cars.fleet.kind(id) : ModelKind(CarKind::Taxi), 0, q, p, Job::Taxi, Temper::Pro);
    if (taxiCar >= 0) {
      if (id >= 0) traffic.assume(taxiCar, id);
      if (player.state == PState::Foot && poi_ < 0) player.gesture(Anim::Wave, 1.5f);
      return taxiCar;
    }
  }
  return -1;
}

// Unos pasos por delante de la puerta: deja sitio a la camara. Si hay algo en medio, menos.
V3 Session::outside(const WPoi& q) const {
  // Se pregunta por la calle estando aun dentro (al salir, y al guardar en casa): la sala no pinta nada aqui
  auto& sala = const_cast<Collision&>(col).room;
  const auto dentro = sala;
  sala = {};
  const V3 at{q.x, q.y, q.z}, d{-sinF(q.yaw), 0, -cosF(q.yaw)};
  const float k = col.ray(at + V3{0, 1, 0}, at + V3{0, 1, 0} + d * 3.4f, .3f);
  V3 p = at + d * fmaxf(0, 3.4f * k - .6f);
  GroundHit g;
  p.y = (col.ground(p.x, p.z, q.y + 2, g) ? g.y : q.y) + .1f;
  col.push(p, .32f, 1.7f);  // un banco o una farola justo delante
  sala = dentro;
  return p;
}
void Session::arrive() {  // la pantalla esta en negro: se hace el cambio
  if (go_ != Go::Hours && goHours_ > 0) {
    const float h = weather.hour() + goHours_;
    if (h >= 24) weather.setDay(weather.day() + 1);
    weather.setHour(h);
  }
  switch (go_) {
    case Go::Enter:
      poi_ = goId_;
      stream.wantInterior(roomOf(poi_));
      break;
    case Go::Leave: {
      const WPoi& q = poi(poi_);
      const V3 to = outside(q);
      V3 sill;
      col.setRoom(nullptr);
      stream.wantInterior(-1);
      nroom = nshow = 0, crowd.leaveRoom();
      passId_ = poi_, passOut_ = true;
      poi_ = -1;
      player.place(to, q.yaw + PI);
      cam.reset(player.target());
      crime.leftShop(passId_);
      if (doors.sill(passId_, &sill)) player.pass(sill - V3{sinF(q.yaw), 0, cosF(q.yaw)} * .30f, to, q.yaw + PI, false), doors.use(passId_, 1.1f);  // sale andando
      r->gfx->setEnvironment(environment());
      stream.relightAll(*r->gfx);
      ev.door = true;
      break;
    }
    case Go::Place:
      if (poi_ >= 0) {
        col.setRoom(nullptr);
        stream.wantInterior(-1);
        nroom = nshow = 0, poi_ = -1, crowd.leaveRoom();
      }
      if (crime.busted) crime.clear();  // detenido: se limpia con la pantalla ya en negro
      tren.corta();
      player.ejectAt({goP_.x, fmaxf(goP_.y, 0), goP_.z}, goYaw_);
      cam.reset(player.target());
      r->gfx->setEnvironment(environment());
      stream.relightAll(*r->gfx);
      break;
    case Go::Hours: {
      const float h = weather.hour() + goHours_;
      if (h >= 24) weather.setDay(weather.day() + 1);
      if (goHours_ >= 3) crime.wanted.clear();  // al despertar ya nadie se acuerda
      weather.setHour(h);
      player.health = 100;
      if (poi_ < 0) r->gfx->setEnvironment(environment()), stream.relightAll(*r->gfx);
      break;
    }
    default: break;
  }
}
void Session::rescue(const char*) {
  ev.rescued = true;
  // Al asfalto mas cercano al que se pueda llegar
  const V3 p = player.pos();
  float s;
  const Lane l = traffic.lanes.nearest(p, 400, &s);
  V3 d{0, 0, 1};
  const V3 q = l >= 0 ? traffic.lanes.at(l, s, traffic.lanes.E(l).hw + (traffic.lanes.E(l).sw > 0 ? 1.5f : -.6f), &d) : V3{2000, 20, 2400};
  go(Go::Place, -1, q + V3{0, .5f, 0}, atan2f(d.x, d.z));
}

void Session::findPrompt() {
  prompt_ = Prompt{};
  Prompt& q = prompt_;
  if (moving() || intro || crime.armory.busy()) return;
  const V3 p = player.pos();
  if (player.driving()) {
    const Vehicle& c = cars[player.car()];
    if (fabsf(c.speed()) > 2.5f) return;
    for (int i = 0; i < world->npoi; ++i) {
      const V3 at{poi(i).x, poi(i).y, poi(i).z};
      const float d = flat(at, p);
      if (d < 21 && !strcmp(poiType(i), "gas")) {
        if (c.fuel > .97f) snprintf(q.text, sizeof q.text, "%s", poiName(i));
        else snprintf(q.text, sizeof q.text, "Repostar en %s", poiName(i)), q.what = Do::Fuel, q.id = i;
        return;
      }
      if (d < 13 && !strcmp(poiType(i), "garage")) {
        q.what = Do::Garage, q.id = i;
        snprintf(q.text, sizeof q.text, "Entrar al taller con el vehículo");
        return;
      }
    }
    return;
  }
  if (player.state == PState::Seat) {
    snprintf(q.text, sizeof q.text, tren.dentro() ? "Muévete: levantarte. Mantén Correr: avanzar" : "Muévete para levantarte");
    return;
  }
  if (player.state != PState::Foot) return;
  if (poi_ >= 0) {
    const WInteriorData& R = *col.room.d;
    if (p.z > R.d / 2 - 1.3f && fabsf(p.x) < 1.6f && strcmp(poiType(poi_), "penal")) {   // de ahi solo se sale cuando toca
      q.what = Do::Leave;
      snprintf(q.text, sizeof q.text, "Salir");
      return;
    }
    float best = 1.9f;
    for (uint32_t i = 0; i < R.nspot; ++i) {
      const InteriorSpot& s = col.room.spot[i];
      const float d = flat({s.x, 0, s.z}, p) * (s.use == USE_COUNTER ? .6f : 1);  // el mostrador manda sobre el taburete de al lado
      if (d > best) continue;
      Do w = s.use == USE_COUNTER ? Do::Counter : s.use == USE_SEAT ? Do::Seat : s.use == USE_BED ? Do::Bed : s.use > USE_PATRON ? Do::Use : Do::None;
      if (w == Do::None || (w == Do::Seat && d > 1.2f)) continue;
      best = d;
      q.what = w, q.id = (int)i;
      snprintf(q.text, sizeof q.text, "%s", w == Do::Counter ? (!strcmp(poiType(poi_), "gym") ? "Entrenar" : "Hablar en el mostrador") : w == Do::Seat ? "Sentarse" : "Dormir y guardar");
    }
    return;
  }
  if (tren.dentro()) {                           // en el vagon: los asientos libres, al alcance de la mano
    if (const int k = tren.asiento(p); k >= 0) q.what = Do::Asiento, q.id = k, snprintf(q.text, sizeof q.text, "Sentarse");
    return;
  }
  for (int i = 0; i < world->npoi; ++i) {
    const V3 at{poi(i).x, poi(i).y, poi(i).z};
    if (flat(at, p) < 1.9f && fabsf(at.y - p.y) < 2 && poi(i).interior >= 0) {
      if (crime.cases.closed(i, weather.day(), weather.hour())) return;  // precintado
      if (!crime.canHide()) {
        snprintf(q.text, sizeof q.text, "Aquí no te dejan entrar así");
        return;
      }
      if (crime.armory.here(i) && crime.armory.closed()) {
        q.what = Do::Closed;
        return;
      }
      q.what = Do::Door, q.id = i;
      snprintf(q.text, sizeof q.text, "Entrar en %s", poiName(i));
      return;
    }
  }
  if (const int k = crime.lootable(p); k >= 0 && !crime.holds()) {
    q.what = Do::Loot, q.id = k;
    snprintf(q.text, sizeof q.text, "Recoger sus cosas");
    return;
  }
  if (const int k = crime.boxNear(p); k >= 0) {
    q.what = Do::Gear, q.id = k;
    snprintf(q.text, sizeof q.text, "Recoger: %s", CrimeSystem::gearName(crime.box[k].gear));
    return;
  }
  if (V3 sale; player.state == PState::Foot && vi::ascensor(p, sale)) {
    q.what = Do::Ascensor;
    snprintf(q.text, sizeof q.text, "%s", sale.y > p.y ? "Ascensor: subir al andén" : "Ascensor: bajar");
    return;
  }
  if (const int e = tren.estacion(p); e >= 0 && !crime.wanted.stars() && player.state == PState::Foot) {
    q.what = Do::Tren, q.id = e;
    snprintf(q.text, sizeof q.text, "%.38s: horarios", world->str(world->station[e].name));
    return;
  }
  const int occupied = crime.jackable(p);
  if (crime.canSurrender() && occupied < 0) {
    q.what = Do::Surrender;
    snprintf(q.text, sizeof q.text, "Rendirse");
    return;
  }
  const bool calm = !crime.wanted.stars();  // con la policia detras nadie quiere llevarte
  for (int i = 0; i < traffic.nstops() && calm; ++i) {
    const int b = traffic.busAt(i);
    if (b >= 0 && flat(cars[b].p, p) < 8.5f) {
      q.what = Do::Bus, q.id = b;
      snprintf(q.text, sizeof q.text, "Subir al bus (S/ 2)");
      return;
    }
  }
  if (calm && taxiCar >= 0 && traffic.driver(taxiCar).on && flat(cars[taxiCar].p, p) < 5 && cars[taxiCar].speed() < .5f) {
    q.what = Do::Bus, q.id = taxiCar;
    snprintf(q.text, sizeof q.text, "Subir al taxi");
    return;
  }
  const int n = crowd.nearest(p, 2.f);
  if (n >= 0 && calm && crime.provoke <= 0 && !player.guard) {
    q.what = Do::Talk, q.id = n;
    snprintf(q.text, sizeof q.text, "Hablar");
    return;
  }
  const int c = cars.nearest(p, 2.4f);
  if (c >= 0 && cars[c].mode != CarMode::Rail && !cars[c].driver) {
    q.what = Do::EnterCar, q.id = c;
    snprintf(q.text, sizeof q.text, "%s", carTune(cars[c].kind).name);
    return;
  }
  if (occupied >= 0) {
    q.what = Do::Jack, q.id = occupied;
    snprintf(q.text, sizeof q.text, "%s", carTune(cars[occupied].kind).name);
    return;
  }
  const int s = WorldData::sectorAt(p.x, p.z);
  if (s < 0) return;
  for (int n2 = 0; n2 < cars.fleet.nnear; ++n2) {
    const int id = cars.fleet.near[n2];
    const Fleet::Car& k = cars.fleet.car[id];
    if (k.st == Fleet::St::Active || fabsf(k.y - p.y) > 2 || flat({k.x, 0, k.z}, p) > Vehicles::dims(cars.fleet.kind(id)).length * .5f + 1.3f) continue;
    q.what = Do::EnterCar;
    snprintf(q.text, sizeof q.text, "%s", catalogue.name(cars.fleet.kind(id)));
    return;
  }
  const WorldData::Range R_ = world->props(s);
  for (uint32_t i = R_.a; i < R_.b; ++i) {
    const WProp& b = world->prop[i];
    if (b.kind != (int)PropKind::Bench) continue;
    const V3 at = WorldData::propPos(b);
    if (flat(at, p) > 1.5f) continue;
    for (const Ped& o : crowd.ped)
      if (o.on && o.st == PedDo::Sit && flat(o.p, at) < 1) return;
    q.what = Do::Bench, q.id = (int)i;
    snprintf(q.text, sizeof q.text, "Sentarse");
    return;
  }
}
bool Session::act(const Prompt& q) {
  switch (q.what) {
    case Do::Door: {  // tira de la puerta y entra; el fundido empieza al cruzar el umbral
      const WPoi& o = poi(q.id);
      const V3 f{sinF(o.yaw), 0, cosF(o.yaw)};
      V3 sill;
      passId_ = q.id, passOut_ = false;
      if (doors.sill(q.id, &sill)) player.pass(sill - f * .80f - V3{f.z, 0, -f.x} * .18f, sill + f * .75f, o.yaw, true);
      else go(Go::Enter, q.id);
      ev.door = true;
      return true;
    }
    case Do::Leave: player.act(Anim::DoorPush), go(Go::Leave, -1); return true;
    case Do::Closed: crime.armory.rattle(); return true;
    case Do::Counter: return crime.armory.here(poi_) && crime.armory.refuses() && (crime.armory.refuse(), true);
    case Do::Bench: {
      const WProp& b = world->prop[q.id];
      const float y = b.yaw * (2 * PI / 256);
      player.sit(WorldData::propPos(b) + V3{0, .02f, 0} + V3{sinF(y), 0, cosF(y)} * .02f, y);
      return true;
    }
    case Do::Seat: {
      const InteriorSpot& s = col.room.spot[q.id];
      player.sit({s.x, 0, s.z}, s.yaw);
      return true;
    }
    case Do::Gear: crime.collect(q.id); return true;
    case Do::Loot: crime.loot(q.id); return true;
    case Do::Use: {
      const InteriorSpot& s = col.room.spot[q.id];
      player.yaw = s.yaw;
      player.gesture(Anim::Use, .7f);
      ev.use = s.use;
      return false;
    }
    case Do::Surrender: crime.surrender(); return true;
    case Do::Asiento: tren.sienta(*this, q.id); return true;
    case Do::Ascensor: if (V3 sale; vi::ascensor(player.p, sale)) go(Go::Place, -1, sale + V3{0, .1f, 0}, player.yaw); return true;
    default: return false;
  }
}

void Session::step(float dt, const Input& in0, bool control, bool live) {
  Gfx& g = *r->gfx;
  // En el prologo tiene nueve anos: ni peleas, ni policia. Desde el capitulo 1, con dieciseis, se pelea a mano limpia con cualquiera, tambien con un agente, y la
  // policia investiga, busca, persigue y detiene como a un adulto, sin armas de fuego (Amenaza::tope). Manejar y las armas llegan de adulto
  Input in = in0;
  if (edad < 2) {
    const uint32_t no = (edad == 0 ? 1u << A_ATTACK | 1u << A_BLOCK : 0u) | 1u << A_SWAP | (player.state == PState::Foot ? 1u << A_VEHICLE : 0);   // camina, y va en tren, en bus o en taxi
    in.held &= ~no, in.pressed &= ~no;
    if (edad == 0 && crime.wanted.stars()) crime.clear();
    if (crime.wanted.stars() > 3) crime.wanted.set(3, player.pos());   // sin helicopteros ni unidad especial
    crime.arsenal.bag.now = -1;
  }
  luz(), fondo();         // si nadie lo ha hecho ya
  time += dt, this->dt = dt;
  ev = Events{};
  eco.changeT = fmaxf(0, eco.changeT - dt), eco.gotT = fmaxf(0, eco.gotT - dt);
  if (eco.haulT > 0 && (eco.haulT -= dt) <= 0) eco.haul = 0, eco.haulT = 0;  // el botin ya no se puede rastrear
  // Fundidos y cambios de sitio
  if (wantBlack_) {
    black_ = fminf(1, black_ + dt / .28f);
    if (black_ >= 1) {
      if (!atBlack_) arrive(), atBlack_ = true, wait_ = 0;
      wait_ += dt;
      bool done = stream.settled() || stream.failed();
      if (done && go_ == Go::Enter && !stream.failed()) {
        const Assets* a = stream.interior(roomOf(poi_));
        col.setRoom(a);
        player.place({0, 0, col.room.d->d / 2 - 1.5f}, PI);
        cam.reset(player.target());
        // Clientes y dependiente
        nroom = nshow = 0, crowd.leaveRoom();
        for (uint32_t i = 0; i < col.room.d->nspot && nroom < 8; ++i) {
          const InteriorSpot& s = col.room.spot[i];
          if (s.use == USE_NONE && s.arg == 1 && nshow < 3) {
            static const CarKind K[3] = {CarKind::Sport, CarKind::Suv, CarKind::Hatch};
            Vehicle& c = showcase[nshow];
            c = Vehicle{};
            c.mode = CarMode::Parked;
            c.kind = !strcmp(poiType(poi_), "garage") ? CarKind::Sedan : K[nshow];
            c.paint = (uint8_t)(nshow * 2);
            c.p = {s.x, 0, s.z}, c.yaw = s.yaw;
            ++nshow;
            continue;
          }
          if (s.use != USE_CLERK && s.use != USE_PATRON) continue;
          if (s.use == USE_PATRON && (!strcmp(poiType(poi_), "casa") || !strcmp(poiType(poi_), "depto"))) continue;
          RoomPed& q = room[nroom];
          q = RoomPed{};
          // Quien atiende es siempre el mismo vecino; los clientes cambian de un dia a otro
          // El dependiente es el de toda la vida; los clientes, gente que para por aqui
          const uint32_t dice = vi::hash((uint32_t)(poi_ * 31 + (int)i), (uint32_t)(s.use == USE_PATRON ? weather.day() * 24 + (int)weather.hour() : 0));
          const int known = s.use == USE_PATRON ? crowd.folk.patron(poi_, dice) : -1;
          q.folk = (int16_t)(known >= 0 ? known : (int)(dice % Folk::kFirst));
          crowd.enter(q.folk);
          q.look = crowd.folk.look(q.folk);
          q.body = Body{};
          q.body.t = (float)i * 1.3f;
          q.clerk = s.use == USE_CLERK;
          q.p = {s.x, 0, s.z}, q.yaw = s.yaw, q.sit = s.use == USE_PATRON && s.arg == 1;
          ++nroom;
        }
        Environment e;  // luz propia: fluorescente calida, sin sol ni niebla
        e.sunDir = norm({.25f, 1, .35f});
        e.sun = {.50f, .47f, .42f}, e.ambient = {.60f, .60f, .60f};
        e.fogStart = 400, e.fogEnd = 900;
        e.fog = e.zenith = {.05f, .05f, .06f};
        e.night = 1;
        g.setEnvironment(e);
        stream.relightAll(g);
      }
      if (done && go_ == Go::Place && !g.relighting()) {  // apoya los pies cuando ya hay suelo
        V3 q = goP_;
        float h;
        const bool anden = vi::suelaMetro(q.x, q.z, q.y, h) && fabsf(h - q.y) < 1.5f;   // un anden de la Linea 1, a nueve metros de la calle
        if (const float y = vi::mundo->terrain(q.x, q.z); fabsf(q.y - y) > 5 && !anden) q.y = y + .5f;   // venia sin cota: el sitio no estaba cargado
        player.place(q, goYaw_);
        cam.reset(player.target());
      }
      if (done && wait_ > .15f) wantBlack_ = false, go_ = Go::None;
    }
  } else
    black_ = fmaxf(0, black_ - dt / .4f);

  if (live) weather.update(dt);
  ev.thunder = weather.thunder();
  // La luz se recalcula poco a poco: cada 3 s empieza una vuelta con la hora actual.
  if (poi_ < 0) {
    relightT_ -= dt, grace = fmaxf(0, grace - dt), cars.ease = grace > 0 ? .35f : 1;
    if (!g.relighting() && relightT_ <= 0) g.setEnvironment(environment(), 1), relightT_ = 4;
    if (!live || (black_ > .98f && atBlack_)) light(4);
  }
  const bool frozen = black_ > .98f && atBlack_;
  const V3 focus = intro ? cam.camera().eye : where();
  if (live && !frozen) {
    player.hurry = crime.wanted.stars() > 0 || crime.provoke > 0 || grace > 0;
    tren.update(*this, dt, in);                  // primero avanzan los trenes y llevan a quien va dentro; despues, cada uno da su paso
    player.update(dt, in, cam.yaw, control && !wantBlack_ && crime.arrest != CrimeSystem::Arrest::Ticket);
    tren.despues(*this, dt);
    if (player.state == PState::Pass && go_ == Go::None && !passOut_) {
      if (player.pulling()) doors.use(passId_, .9f);
      if (player.through()) go(Go::Enter, passId_);
    }
    if (poi_ < 0) doors.step(dt, player.pos());
    ev.stepped = player.stepped;
    fondo_ += dt, fondoAt_ = focus, luz_ = true;
    if (poi_ < 0) {
      int n = crowd.obstacles(obs_, Crowd::kMax);
      if (crowd.supplied()) n += multitud.crossing(obs_ + n, 12, focus);
      int pc = player.car();
      if (pc < 0 && !intro) obs_[n++] = {player.p, player.v, .32f, -1, true};
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Vehicle& c = cars[i];
        if (c.mode == CarMode::Loose || c.mode == CarMode::Player || c.mode == CarMode::Parked) obs_[n++] = {c.p, c.v, Vehicles::dims(c.kind).width * .5f, (int16_t)i, false};
      }
      // En plena mision, el trafico y la gente son los de siempre: la campana no nota que la ciudad ha crecido
      const int cochesMas = traffic.limit, genteMas = crowd.limit;
      if (onMission) traffic.limit = std::min(traffic.limit, missionCars), crowd.limit = std::min(crowd.limit, missionPeople);
      Traffic::Context tc{focus, cam.camera().eye, pc >= 0 ? cars[pc].v : V3{}, &g, weather.hour(), weather.wet(), weather.rain(), weather.night(), trafficDensity(), pc, fill || black_ > .75f, weather.day()};
      caravana.calm = traffic.mision = onMission;
      { Sonda::Tramo t(Tr::Trafico);
        traffic.update(dt, tc, obs_, n);
        if (caravana.v) caravana.update(dt, {focus, tc.camera, tc.vel, &g, tc.hour, tc.night, tc.rain, trafficDensity() * traffic.ease, tc.fill, pc >= 0, keep, keepR});
      }
      { Sonda::Tramo t(Tr::Coches); cars.step(dt, focus, weather.grip()); }
      if (((int)(time * 2) & 7) == 0) cars.updateParked(focus);
      for (int i = 0; i < cars.nhits; ++i)
        if (cars.hits[i].speed > ev.crash) ev.crash = cars.hits[i].speed, ev.crashAt = cars.hits[i].at;
      if (player.carImpact > ev.crash) ev.crash = player.carImpact, ev.crashAt = player.pos();
      accidentes.ocupantes(dt), pc = player.car();   // quien iba al volante puede haber salido despedido
      const bool horn = pc >= 0 && cars[pc].horn;
      ev.horn = horn;
      Crowd::Context cc{focus, cam.camera().eye, player.pos(), player.v, &g, weather.hour(), weather.rain(), crowdDensity(), pc, horn, fill || black_ > .75f, weather.day(), player.yaw, player.guard || crime.provoke > 0};
      cars.suave = !onMission;
      cc.ahorro = lod < .6f, cc.quiet = onMission, cc.huida = onMission && crime.wanted.stars() > 0, cc.keep = keep, cc.keepR = keepR;
      { Sonda::Tramo t(Tr::Vecinos); crowd.update(dt, cc); if (crowd.supplied()) multitud.density = people01, multitud.update(dt, cc, crowd); }
      traffic.limit = cochesMas, crowd.limit = genteMas;
      boarders();
      accidentes.update(dt);
      if (!intro) curbside(dt), clearRoad(cc);
      ev.hitPeds = crowd.hitCount;
      crowd.hitCount = 0;
          crime.on = !intro;
      crime.update(dt, in, control && !wantBlack_);
      if (taxiCar >= 0 && !traffic.driver(taxiCar).on) taxiCar = -1;
      // Agua profunda, caida fuera del mapa o coche volcado sin salida
      if (!intro && go_ == Go::None) {
        const V3 p = player.pos();
        const bool wet = pc >= 0 ? cars[pc].flooded : col.water(p.x, p.z, p.y - .6f);
        stuck_ = wet ? stuck_ + dt : 0;
        if (wet && stuck_ <= dt * 1.5f) ev.splash = true;
        if (stuck_ > 1.6f || p.y < -30) stuck_ = 0, rescue("agua");
      }
      if (pc >= 0) eco.km += fabsf(cars[pc].speed()) * dt * .001f;
      else eco.walked += player.speed() * dt * .001f;
      if (player.driving()) gps.update(dt, player.pos(), player.heading(), true);
      else gps.update(dt, player.pos(), player.yaw, false);
    } else {
      crime.indoors(dt, in, control && !wantBlack_);
      for (int i = 0; i < nroom; ++i) {
        RoomPed& q = room[i];
        if (q.gone) continue;
        if (q.runs) {  // sale por la puerta sin mirar atras
          const V3 to{clampf(q.p.x, -.4f, .4f), 0, col.room.d->d / 2 - .3f}, d{to.x - q.p.x, 0, to.z - q.p.z};
          const float l = len(d);
          if (l < .4f) { q.gone = true, ev.door = true, crime.outsideCall(); continue; }
          q.p = q.p + d * (fminf(1, dt * 4.2f / l)), q.yaw += clampf(remainderf(atan2f(d.x, d.z) - q.yaw, 2 * PI), -dt * 9, dt * 9);
          col.push(q.p, .24f, 1.7f);
          q.body.set(Anim::Move), q.body.track(q.p, q.yaw, dt), q.body.update(dt, 4.2f);
          continue;
        }
        q.body.seed = (uint32_t)(q.folk >= 0 ? q.folk : q.look.body * 13 + i) * 7u + 3;
        if (q.anim >= 0) {
          q.body.set((Anim)q.anim), q.body.track(q.p, q.yaw, dt), q.body.update(dt, q.anim == (int8_t)Anim::Move ? (q.pace > 0 ? q.pace : 3.3f) : 0);
          continue;
        }
        q.body.set(q.sit ? Anim::Sit : fmodf(time + i * 2.7f, 9) < 3.6f ? Anim::Talk : Anim::Idle);
        const V3 d = player.p - q.p;
        if (!q.sit && len(d) < 3) q.yaw += clampf(remainderf(atan2f(d.x, d.z) - q.yaw, 2 * PI), -dt * 3, dt * 3);
        if (!q.sit) q.body.track(q.p, q.yaw, dt);
        q.body.update(dt, 0);
      }
    }
  }
  if (!intro) cam.update(dt, control ? in : Input{}, player.target(), col);
  findPrompt();
  // Dentro de un local el mundo exterior sigue cargado alrededor de la puerta.
  const int pc = player.car();
  const V3 vel = pc >= 0 ? cars[pc].v : V3{};
  const V3 at = go_ == Go::Place && atBlack_ ? goP_ : focus;
  stream.update(at, vel, intro ? cam.forward() : cam.forward(), g, frozen ? 60 : 5);
}

void Session::drivers(Gfx& g) {
  // Nadie conduce solo. De cerca, y en todo lo que va sin techo, la persona entera al volante; a media distancia, donde los cristales ya son
  // opacos, su silueta sobre ellos. Mas alla no se distinguiria.
  struct Near {
    float d;
    int i;
  } best[7];
  int n = 0;
  const V3 e = view.eye();
  const float lodk = view.lod();
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = cars[i];
    if (c.mode == CarMode::None || !c.driver) continue;
    const float d = len(c.p - e), big = c.kind == CarKind::Bus || c.kind == CarKind::Truck ? 1.7f : 1.f;
    const bool abierto = catalogue.open(c.kind) || c.kind == CarKind::Moto || c.cristales >= 2 || c.door[0] > .1f;
    if (d > (abierto ? 62 : 26)) {
      if (d > 26 && d < 42 * big) goto silueta;
      continue;
    }
    if (!abierto && d / lodk >= 11 * big) {
    silueta:
      if (d / lodk < 30 * big) { const People::Tonos t = people.tonos(driverLook(i)); cars.gente(g, view, i, t.piel0, t.piel, t.camisa0, t.camisa, view.lampBoost(c.p)); }
      continue;
    }
    if (n == 7 && best[6].d <= d) continue;
    int k = n < 7 ? n++ : 6;
    while (k > 0 && best[k - 1].d > d) best[k] = best[k - 1], --k;
    best[k] = {d, i};
  }
  for (int k = 0; k < n; ++k) {
    const Vehicle& c = cars[best[k].i];
    M4 m;
    cars.seat(best[k].i, &m);
    const float floor = cabinFloor(c.kind);
    const V3 tira = alReves(m, c.inercia);        // se vence con los golpes, las frenadas y las curvas
    people.draw(g, view, driverLook(best[k].i), sacudido(c.kind == CarKind::Moto ? jointsMoto(c.lean) : seated(time + c.driver, c.steer, true, floor), tira, c.aturdido > 0), m, view.lampBoost(c.p), false);
    if (!c.mate || k > 2) continue;
    cars.seat(best[k].i, &m, 1);
    people.draw(g, view, mateLook(best[k].i), sacudido(c.kind == CarKind::Moto ? jointsMoto(c.lean) : seated(time + c.mate, 0, false, floor), tira, c.vidaCopiloto == 0), m, view.lampBoost(c.p), false);
  }
}
Look Session::mateLook(int i) const {
  const Vehicle& c = cars[i];
  return c.police ? officerLook(c.mate, c.police > 1) : c.con >= 0 ? crowd.folk.look(c.con) : randomLook(c.mate * 613u);
}
void Session::riders(Gfx& g) {  // acompanantes: al otro lado y detras
  const int pc = riderCar;
  if (!nrider || pc < 0 || cars[pc].mode == CarMode::None) return;
  const Vehicle& c = cars[pc];
  for (int j = 0; j < nrider; ++j) {
    M4 m;
    cars.seat(pc, &m, rider[j].seat);
    people.draw(g, view, rider[j].look, sacudido(c.kind == CarKind::Moto ? jointsMoto(c.lean) : seated(time + (float)j * 2, 0, false, cabinFloor(c.kind)), alReves(m, c.inercia), false), m, view.lampBoost(c.p), false, 0, &rider[j].face);
  }
}
void Session::draw(const Camera& c) {
  Gfx& g = *r->gfx;
  g.grueso(lod < .42f ? 1 : lod < .6f ? .5f : 0);   // si no se llega a 30: una lectura de textura para cada dos puntos, primero solo donde esta ampliada
  g.beginFrame(c);
  // Si el dibujo no llega a tiempo, la bruma se acerca despacio y con ella lo mas lejano que se dibuja
  const float want = clampf(.36f + .64f * lod, .57f, 1);
  far_ += clampf(want - far_, -.01f, .004f);
  if (poi_ < 0) {
    const Environment e = environment();
    const float end = fminf(e.fogEnd, reach * far_);
    g.fogRange(fminf(e.fogStart, end * .6f), end);
  }
  WorldView::Params p;
  p.reach = fminf(reach, r->gfx->environment().fogEnd), p.lod = lod, p.night = weather.night(), p.time = water ? time : 3, p.rain = weather.rain(), p.interior = poi_ >= 0 && col.room.d;
  view.draw(g, c, p);                           // aqui dentro se abre: hasta entonces la calle puede estar moviendose en el otro nucleo
  if (!p.interior) cars.fleet.look(c.eye);
  people.beginFrame();
  if (!p.interior && !intro) crime.alumbra(view, g);
  if (p.interior) {
    const Assets* a = stream.interior(roomOf(poi_));
    if (a)
      for (int i = 0; i < a->meshes(); ++i) g.draw(a->mesh(i), M4{});
    for (int i = 0; i < nroom; ++i) if (!room[i].gone) people.draw(g, view, room[i].look, room[i].body.cur, translate(room[i].p) * rotY(room[i].yaw), 0, true, inHand(room[i].body, room[i].hand), &room[i].face);
    for (int i = 0; i < nshow; ++i) cars.show(g, view, showcase[i]);
    crime.armory.draw(view, g, true);
    if (!heroHidden) player.draw(g, view, people);
  } else {
    if (!intro || heroShown) player.draw(g, view, people);
    figurantes.clear(), siluetas.frame();
    cars.draw(g, view, time, player.car());
    drivers(g), riders(g);
    crowd.draw(g, view, people);
    if (caravana.v) caravana.draw(g, view, siluetas);
    if (crowd.supplied()) multitud.draw(g, view, figurantes);
    if (figuras.ready()) figurantes.flush(g);
    if (!intro) crime.draw(view, g);
    doors.draw(g, view);
    tren.draw(g, view, people);
    letreros.draw(g, view);
  }
  view.flush(g);
}
void Session::overlay(const Hud& h, float dt) {
  const float rain = poi_ < 0 ? weather.rain() : 0;
  if (effects && rain > .03f) {
    // Gotas alrededor de la camara: caja de 16x10x16 m que se mueve con ella.
    const Camera c = cam.camera();
    if (!rainInit_) {
      for (V3& q : rain_) q = {rng_.r(-8, 8), rng_.r(-5, 5), rng_.r(-8, 8)};
      rainInit_ = true;
    }
    const V3 f = norm(c.at - c.eye), s = norm(cross(f, {0, 1, 0})), u = cross(s, f);
    const float k = h.h * .5f / tanf(c.fovY * PI / 360);
    const int n = (int)(110 * clampf(rain, 0, 1));
    const V3 v{1.5f, -11, .6f};
    static V3 last;
    const V3 move = c.eye - last;
    last = c.eye;
    for (int i = 0; i < n; ++i) {
      V3& q = rain_[i];
      q = q + v * dt - (len(move) < 5 ? move : V3{});
      q.x -= floorf((q.x + 8) / 16) * 16, q.y -= floorf((q.y + 5) / 10) * 10, q.z -= floorf((q.z + 8) / 16) * 16;
      const V3 a = q, b = q - v * .035f;
      const float za = dot(a, f), zb = dot(b, f);
      if (za < .8f || zb < .8f) continue;
      const int x0 = (int)(h.w * .5f + dot(a, s) / za * k), y0 = (int)(h.h * .5f - dot(a, u) / za * k);
      const int x1 = (int)(h.w * .5f + dot(b, s) / zb * k), y1 = (int)(h.h * .5f - dot(b, u) / zb * k);
      const int m = 1 + (y0 > y1 ? y0 - y1 : y1 - y0);
      if (m > 60) continue;
      const int al = za < 3 ? 11 : 7;
      for (int t = 0; t < m; ++t) h.blend(x1 + (x0 - x1) * t / m, y1 + (y0 - y1) * t / m, 1, 1, 0xC659, al);
    }
  }
  if (weather.flash() > .35f && poi_ < 0) h.blend(0, 0, h.w, h.h, 0xEF7D, (int)(weather.flash() * 13));
  if (black_ > .01f) h.blend(0, 0, h.w, h.h, 0, (int)(black_ * 32 + .5f));
}
}  // namespace gp4
