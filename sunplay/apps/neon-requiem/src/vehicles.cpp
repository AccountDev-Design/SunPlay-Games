// Vehiculos: conduccion, trafico por carriles, ocupantes, choques y destruccion progresiva.
#include <algorithm>
#include <cstdio>
#include "world.h"
#include "missions.h"
#include "sfx.h"
#include "mind.h"
namespace nr {
int World::propsNear(V3 p, float r, uint32_t* out, int most) const {  // indices del mobiliario que estorba a menos de r
  const int i0 = (int)clampf((p.x - r) / kSector, 0, 15), i1 = (int)clampf((p.x + r) / kSector, 0, 15), j0 = (int)clampf((p.z - r) / kSector, 0, 15), j1 = (int)clampf((p.z + r) / kSector, 0, 15);
  int m = 0;
  for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i)
      for (uint32_t k = city->propOf_[j * kSectors + i]; k < city->propOf_[j * kSectors + i + 1] && m < most; ++k) {
        const Prop& q = city->prop_[k];
        if (fabsf(p.x - q.x * (1 / 32.f)) < r && fabsf(p.z - q.z * (1 / 32.f)) < r && kProp[q.kind].radius > 0) out[m++] = k;
      }
  return m;
}
bool World::propHit(V3& p, float r, const uint32_t* list, int count, V3* n) const {
  bool hit = false;
  for (int e = 0; e < count; ++e) {
    const Prop& q = city->prop_[list[e]];
    const float dx = p.x - q.x * (1 / 32.f), dz = p.z - q.z * (1 / 32.f);
    if (fabsf(dx) > 5 || fabsf(dz) > 5) continue;
    const PropInfo& I = kProp[q.kind];
    if ((PropKind)q.kind == PropKind::Container || (PropKind)q.kind == PropKind::Pipes || (PropKind)q.kind == PropKind::Barrier) {  // alargados: caja girada
      const float hw = (PropKind)q.kind == PropKind::Container ? 1.22f : (PropKind)q.kind == PropKind::Pipes ? 1.6f : .95f, hd = (PropKind)q.kind == PropKind::Container ? 3.03f : .3f;
      const auto [s, c] = sinCos(q.yaw * (2 * PI / 256));
      const float x = c * dx - s * dz, z = s * dx + c * dz, cx = clampf(x, -hw, hw), cz = clampf(z, -hd, hd), ex = x - cx, ez = z - cz, d2 = ex * ex + ez * ez;
      if (d2 >= r * r) continue;
      float mx, mz, k2;
      if (d2 > 1e-6f) { const float d = sqrtf(d2); mx = ex / d, mz = ez / d, k2 = r - d; }
      else if (hw - fabsf(x) < hd - fabsf(z)) mx = x > 0 ? 1.f : -1.f, mz = 0, k2 = hw - fabsf(x) + r;   // dentro: sale por la cara mas cercana
      else mx = 0, mz = z > 0 ? 1.f : -1.f, k2 = hd - fabsf(z) + r;
      const V3 m{c * mx + s * mz, 0, c * mz - s * mx};
      p = p + m * k2, hit = true;
      if (n) *n = m;
      continue;
    }
    const float m = r + I.radius * q.scale * (1 / 64.f), d2 = dx * dx + dz * dz;
    if (d2 >= m * m || d2 < 1e-6f) continue;
    const float d = sqrtf(d2);
    const V3 w{dx / d, 0, dz / d};
    p = p + w * (m - d), hit = true;
    if (n) *n = w;
  }
  return hit;
}
bool World::propCollide(V3& p, float r, V3* n) const {
  uint32_t list[24];
  const int m = propsNear(p, r + 4, list, 24);
  return m && propHit(p, r, list, m, n);
}
bool World::greenFor(int node, float yaw) const {
  const Node& n = city->node_[node];
  if (!n.signal) return true;
  const bool ns = fabsf(cosF(yaw)) > .707f;
  const float t = now / 9 + n.x * .013f, f = t - floorf(t);
  return ((int)floorf(t) & 1) == (int)ns && f < .82f;  // el resto es ambar: nadie entra
}
static V3 lanePoint(const Edge& e, float s, int dir, float off, float* yaw) {
  float y;
  const Point q = city->at(e, s, &y);
  if (dir < 0) y = wrap(y + PI);
  const V3 r = fwd(y - PI / 2) * off;   // por la derecha
  if (yaw) *yaw = y;
  return {q.x + r.x, q.y, q.z + r.z};
}
int World::pickDriver() {  // el jefe de un escuadron lejano sin contacto: patrullaran en vehiculo
  const int from = rng.i(std::max(1, nActors));
  for (int k = 0; k < nActors; ++k) {
    const int i = 1 + (from + k) % std::max(1, nActors - 1);
    const Actor& a = a_[i];
    if (!a.alive || a.role != Role::Soldier || a.car >= 0 || a.tier == Tier::Near || a.squad < 0 || sq_[a.squad].lead != i || sq_[a.squad].team || sq_[a.squad].foe >= 0) continue;
    bool free = true;
    for (int m = 0; m < sq_[a.squad].n; ++m) { const Actor& q = a_[sq_[a.squad].m[m]]; free &= q.alive && q.car < 0 && q.tier != Tier::Near; }
    if (free) return i;
  }
  return -1;
}
void World::spawnCars() {
  nCars = 0;
  for (int i = 0; i < kMaxCars; ++i) car_[i] = Vehicle{}, car_[i].state = Traffic::Free, turn_[i] = Turn{};
  auto fresh = [&](Car k) -> Vehicle& {
    Vehicle& c = car_[nCars++];
    c = Vehicle{};
    c.kind = k, c.paint = (uint8_t)rng.i(12), c.hp = kCar[(int)k].hp, c.edge = c.node = c.dest = -1;
    for (int16_t& s : c.seat) s = -1;
    return c;
  };
  static const uint8_t MIX[20] = {0, 0, 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 9};
  // Aparcados: una muestra de las plazas, repartida
  int spots = 0;
  for (int i = 0; i < city->nSpot; ++i) spots += city->spot_[i].kind == SPOT_PARK;
  const int want = 96;
  int seen = 0;
  const int skip = rng.i(std::max(1, spots / want));
  for (int i = 0; i < city->nSpot && nCars < want; ++i) {
    const Spot& s = city->spot_[i];
    if (s.kind != SPOT_PARK || (seen++ + skip) % std::max(1, spots / want)) continue;
    const Car k = (Car)MIX[rng.i(18)];
    if (s.arg && (k == Car::Van)) continue;
    Vehicle& c = fresh(k);
    c.p = {s.x, city->ground(s.x, s.z, s.y + .5f), s.z}, c.yaw = s.yaw, c.state = Traffic::Parked;
  }
  // Patrullas motorizadas: un escuadron por vehiculo, con los colores de su faccion
  for (int k = 0; k < 46 && nCars < kMaxCars; ++k) { Vehicle& c = fresh((Car)MIX[rng.i(20)]); if (!patrol(nCars - 1, rng.i(city->nEdge), 0)) { c.state = Traffic::Free, --nCars; } }
}
// Sube un escuadron lejano a un vehiculo y lo pone a patrullar por una calle
bool World::patrol(int ci, int e, float keep) {
  const Edge& E = city->edge_[e];
  if (E.len < 40 || E.cls == R_TUNNEL) return false;
  Vehicle& c = car_[ci];
  for (int16_t m : c.seat) if (m >= 0) return false;   // lleva gente
  const int8_t dir = rng.f() < .5f ? 1 : -1;
  const float s = rng.r(12, E.len - 12);
  float yaw;
  const V3 p = lanePoint(E, s, dir, laneOffset(E, 0), &yaw);
  if (keep > 0 && dist2(p, a_[follow].p) < keep * keep) return false;
  for (int q = 0; q < nCars; ++q) if (q != ci && car_[q].state != Traffic::Free && dist2(car_[q].p, p) < 144) return false;
  const int who = pickDriver();
  if (who < 0) return false;
  const Squad& q = sq_[a_[who].squad];
  c.state = Traffic::Cruise, c.edge = (int16_t)e, c.dir = dir, c.node = dir > 0 ? E.b : E.a, c.dest = (int16_t)rng.i(city->nNode), c.s = s, c.lane = 0, c.lights = 1, c.p = p, c.yaw = yaw, c.speed = 8, c.v = {}, c.loose = c.back = c.wait = 0, c.tries = 0, turn_[ci] = Turn{};
  c.paint = kFaction[q.faction % kFactions].paint[rng.i(2)];
  for (int16_t& m : c.seat) m = -1;
  c.seat[0] = (int16_t)who;
  for (int m = 0, k = 1; m < q.n; ++m) if (q.m[m] != who && k < kCar[(int)c.kind].seats) c.seat[k++] = q.m[m];
  for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) { Actor& a = a_[c.seat[k]]; a.car = (int16_t)ci, a.seat = (uint8_t)k, a.act = Act::Ride, a.actT = now, a.p = c.p, a.path = -1, a.tactic = Tactic::None; }
  return true;
}
bool World::enterCar(int who, int ci, int seat) {
  Vehicle& c = car_[ci];
  Actor& a = a_[who];
  if (c.state == Traffic::Free || c.state == Traffic::Wreck) return false;
  const int seats = kCar[(int)c.kind].seats;
  if (seat < 0) { for (seat = 1; seat < seats && c.seat[seat] >= 0;) ++seat; if (seat >= seats) { if (c.seat[0] >= 0) return false; seat = 0; } }
  if (c.seat[seat] >= 0 && c.seat[seat] != who) {  // hay un enemigo al volante: lo saca
    const int o = c.seat[seat];
    if (friends(o, who)) return false;
    leaveCar(o);
    knock(o, norm(V3{a_[o].p.x - c.p.x, 0, a_[o].p.z - c.p.z}), 6);
    a_[o].target = (int16_t)who, a_[o].known = a.p, a_[o].seen = now;
    if (who == 0) reward(10, "Vehículo capturado");
  }
  c.seat[seat] = (int16_t)who, a.car = (int16_t)ci, a.seat = (uint8_t)seat, a.act = Act::Ride, a.actT = now, a.path = -1, a.talk = -1;
  if (seat == 0) {
    c.state = Traffic::Driven, c.lights = 1, c.used = 1, turn_[ci].on = 0;
    if (who) { c.edge = (int16_t)city->nearestEdge(c.p, &c.s); const Edge& e = city->edge_[c.edge]; float y; city->at(e, c.s, &y); c.dir = fabsf(wrap(y - c.yaw)) < PI / 2 ? 1 : -1, c.node = c.dir > 0 ? e.b : e.a, c.dest = a.squad >= 0 ? sq_[a.squad].dest : a.dest, c.lane = 0; if (c.dest < 0) c.dest = c.node; }
    else if (a.squad >= 0) for (int k = 0; k < sq_[a.squad].n; ++k) { const int m = sq_[a.squad].m[k]; if (m && a_[m].alive && a_[m].car < 0) sq_[a.squad].car = (int16_t)ci, a_[m].act = Act::ToCar, a_[m].actT = now; }  // los companeros suben tambien
  }
  if (snd && a.tier != Tier::Far) snd->at(SFX_DOOR_CAR, c.p, .8f);
  return true;
}
void World::leaveCar(int who) {
  Actor& a = a_[who];
  if (a.car < 0) return;
  Vehicle& c = car_[a.car];
  const CarInfo& I = kCar[(int)c.kind];
  const int seat = a.seat & 3;
  c.seat[seat] = -1;
  a.car = -1, a.act = Act::Idle, a.actT = now;
  // Sale por su puerta; si esta bloqueada, por la otra o por detras
  const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
  const float w = I.width / 2 + .55f, s = seat & 1 ? -1.f : 1.f;
  const V3 o[5] = {l * (w * s), l * (-w * s), f * (-I.length / 2 - .7f), f * (I.length / 2 + .7f), l * (w * 2)};
  V3 p = c.p;
  for (const V3& d : o) { V3 q = c.p + d; q.y = city->ground(q.x, q.z, c.p.y + .8f); V3 z = q; if (fabsf(q.y - c.p.y) < 1.5f && !city->blocked(q.x, q.z, q.y, .36f) && !carHit(z, .3f, (int)(&c - car_))) { p = q; break; } }
  a.p = a.was = p, a.v = c.v * .4f, a.v.y = 0, a.yaw = c.yaw;
  a.edge = (int16_t)city->nearestEdge(p, &a.s), a.side = 1, a.node = (int16_t)city->edge_[a.edge].b;
  if (seat == 0 && c.state != Traffic::Wreck) { c.state = Traffic::Parked, c.used = 0; if (who == 0) c.throttle = 0; }
  if (snd && a.tier != Tier::Far) snd->at(SFX_DOOR_CAR, c.p, .7f, .92f);
}
// ---- Dinamica: bicicleta con derrape, suspension de muelle y apoyo en cuatro ruedas -----------------------------------
void World::drive(Vehicle& c, float gas, float steer, bool hand, float dt) {
  const CarInfo& I = kCar[(int)c.kind];
  const uint8_t g = city->cell(c.p.x, c.p.z);
  const bool road = drivable(g) || c.p.y > city->terrain(c.p.x, c.p.z) + 2, wet = rules.sky == Sky::Rain;
  const float grip = I.grip * (road ? 1 : .62f) * (wet ? .78f : 1) * (hand ? .32f : 1), hurt_ = c.hp < I.hp * .35f ? .7f : 1;
  const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
  float vf = c.v.x * f.x + c.v.z * f.z, vl = c.v.x * l.x + c.v.z * l.z;
  // Motor y frenos
  if (gas * vf < -.5f) vf += (vf > 0 ? -1.f : 1.f) * I.brake * fabsf(gas) * dt;
  else vf += gas * I.accel * hurt_ * (gas < 0 ? .5f : 1) * maxF2(0, 1 - fabsf(vf) / (gas < 0 ? 9 : I.top * hurt_ * (road ? 1 : .55f))) * dt;
  if (hand) vf -= clampf(vf, -8 * dt, 8 * dt);
  vf -= vf * (.05f + .0014f * fabsf(vf) + (gas == 0 ? .28f : 0) + (road ? 0 : .3f)) * dt;
  if (gas == 0 && fabsf(vf) < .25f) vf = 0;
  c.brakes = gas * vf < -.5f || hand;
  // Direccion: menos angulo cuanto mas corre
  c.steer += (steer * I.steer / (1 + fabsf(vf) * .050f) - c.steer) * minF2(1, dt * 9);
  const float base = I.frontZ - I.rearZ, spin = vf / base * tanf(c.steer), most = grip * 1.15f / maxF2(fabsf(vf), 3);
  c.yaw = wrap(c.yaw + clampf(spin, -most, most) * dt * (hand ? 1.5f : 1));
  vl -= clampf(vl, -grip * dt * 1.6f, grip * dt * 1.6f);
  c.slip = fabsf(vl) + (hand && fabsf(vf) > 6 ? 3 : 0) + (fabsf(spin) > most * 1.1f ? 2 : 0);
  const V3 f2 = fwd(c.yaw), l2{f2.z, 0, -f2.x};
  // El giro arrastra la velocidad con el coche segun el agarre
  c.v.x = f2.x * vf + l2.x * vl, c.v.z = f2.z * vf + l2.z * vl;
  c.speed = vf, c.throttle = gas, c.spin += vf / I.wheel * dt;
  if (fabsf(c.spin) > 1000) c.spin = fmodf(c.spin, 2 * PI);
  c.p.x += c.v.x * dt, c.p.z += c.v.z * dt;
}
static void settle(Vehicle& c, float dt) {  // apoya las cuatro ruedas y mueve la suspension
  const CarInfo& I = kCar[(int)c.kind];
  const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
  const float w = maxF2(I.wheelX, .2f);
  auto h = [&](float a, float b) { const V3 q = c.p + f * a + l * b; return city->ground(q.x, q.z, c.p.y + .5f); };
  const float a = h(I.frontZ, w), b = h(I.frontZ, -w), d = h(I.rearZ, w), e = h(I.rearZ, -w), y = (a + b + d + e) / 4, base = I.frontZ - I.rearZ;
  const float pitch = -atan2f((a + b - d - e) / 2, base), roll = atan2f((a + d - b - e) / 2, 2 * w), k = minF2(1, dt * 11);
  if (c.p.y > y + .35f) c.bounceV -= 14 * dt, c.p.y = maxF2(y, c.p.y + c.bounceV * dt);   // en el aire
  else { if (c.bounceV < -4) c.bounce = -.12f; c.bounceV = 0, c.p.y += (y - c.p.y) * minF2(1, dt * 16); }
  c.tiltP += (pitch - c.tiltP) * k, c.tiltR += (roll - c.tiltR) * k;   // las ruedas siguen el suelo; la carroceria, ademas, cabecea
  c.pitch += (pitch - c.throttle * .022f + (c.brakes ? .03f : 0) - c.pitch) * k;
  c.roll += (roll + clampf(c.steer * c.speed * .010f, -.07f, .07f) * (I.engine == 3 ? -4.5f : 1) - c.roll) * k;
}
void World::hitCar(int i, float dmg, int by) {
  Vehicle& c = car_[i];
  if (c.state == Traffic::Free || c.state == Traffic::Wreck || dmg <= 0) return;
  c.hp -= dmg;
  if (c.hp <= 0 && c.fuse <= 0) {  // estado critico: entre 9 y 14 segundos hasta la explosion, nunca igual
    c.hp = 0, c.fuse = c.fuse0 = rng.r(9, 14), c.wreckT = (float)by;
    if (snd) snd->at(SFX_BREAKDOWN, c.p, 1);
    if (a_[0].car == i) tell(0xF800, "¡El vehículo va a explotar! Sal de ahí");
  }
}
void World::burn(int i, float dt) {
  Vehicle& c = car_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const V3 hood = c.p + fwd(c.yaw) * (I.length * .32f) + V3{0, I.height * .62f, 0};
  const float worn = 1 - c.hp / I.hp;
  if (c.fuse <= 0) {
    if (worn > .55f && rng.f() < dt * 7 * worn && dist2(c.p, a_[follow].p) < 6400) puff(FX_SMOKE, FP_SMOKE, hood, {rng.r(-.3f, .3f), 1.3f, rng.r(-.3f, .3f)}, 1.6f, .35f, .7f, .7f);
    return;
  }
  c.fuse -= dt;
  const float k = 1 - c.fuse / c.fuse0;  // 0..1: humo, chispas, fuego y explosion
  if (dist2(c.p, a_[follow].p) < 100 * 100) {
    if (rng.f() < dt * (10 + 14 * k)) puff(FX_SMOKE, k > .4f ? FP_DARK : FP_SMOKE, hood + V3{rng.r(-.4f, .4f), 0, rng.r(-.4f, .4f)}, {rng.r(-.5f, .5f), 1.7f + k, rng.r(-.5f, .5f)}, 2.0f, .35f, .55f, .7f);
    if (k > .28f && rng.f() < dt * 16) puff(FX_SPARK, FP_SPARK, hood, {rng.r(-3, 3), rng.r(2, 5), rng.r(-3, 3)}, .5f, .10f, 0, 1, 12);
    if (k > .52f) for (int n = 0; n < 2; ++n) if (rng.f() < dt * 22 * k) puff(FX_FIRE, n ? FP_FIRE : FP_AMBER, hood + V3{rng.r(-.6f, .6f), -.2f, rng.r(-.6f, .6f)}, {rng.r(-.3f, .3f), 1.6f, rng.r(-.3f, .3f)}, .55f, .42f, .5f, 1);
  }
  if (snd && k > .5f && (int)(c.fuse * 1.2f) != (int)((c.fuse + dt) * 1.2f)) snd->at(SFX_FIRE, c.p, .8f);
  if (c.fuse > 0) {
    // Los de dentro salen; los de fuera se apartan (lo hace steer())
    if (k > .15f) for (int s = 0; s < 4; ++s) if (c.seat[s] > 0 && fabsf(c.speed) < 7) { const int w = c.seat[s]; leaveCar(w); a_[w].act = Act::Flee, a_[w].actT = now, a_[w].fear = 200, a_[w].tacT = now + 5, a_[w].post = a_[w].way = a_[w].p + norm(V3{a_[w].p.x - c.p.x, 0, a_[w].p.z - c.p.z}) * 22; }
    return;
  }
  const int by = (int)c.wreckT;
  for (int s = 0; s < 4; ++s) if (c.seat[s] >= 0) { const int w = c.seat[s]; leaveCar(w); hurt(w, 90, 0, by, {0, 1, 0}, .5f); }
  c.fuse = 0, c.state = Traffic::Wreck, c.wreckT = 0, c.v = {}, c.speed = 0, c.lights = c.siren = 0, c.bounceV = 5, c.p.y += .05f, turn_[i].on = 0;
  c.pitch = rng.r(-.06f, .06f), c.roll = rng.r(-.12f, .12f);
  explode(c.p + V3{0, .8f, 0}, 9, 85, by);
  if (goal.active && goal.kind == OB_DESTROY && dist2(c.p, goal.p) < 40 * 40) ++goal.have;
}
// ---- Trafico --------------------------------------------------------------------------------------------------------------
void World::rejoin(Vehicle& c) {  // tras un golpe o un rodeo, vuelve al carril mas cercano
  const int i = (int)(&c - car_);
  float sAt, y;
  const int e = city->nearestEdge(c.p, &sAt);
  if (e < 0) return;
  const Edge& E = city->edge_[e];
  city->at(E, sAt, &y);
  c.edge = (int16_t)e, c.dir = fabsf(wrap(y - c.yaw)) < PI / 2 ? 1 : -1, c.node = c.dir > 0 ? E.b : E.a, c.lane = 0, c.s = clampf(sAt + 3 * (float)c.dir, 0, E.len), turn_[i] = Turn{};
  if (c.dest < 0) c.dest = c.node;
}
bool World::roomFor(int i, V3 p, float yaw) const {  // ¿cabe ahi este vehiculo?
  const CarInfo& I = kCar[(int)car_[i].kind];
  Vehicle g{};
  g.p = p, g.yaw = yaw, g.kind = car_[i].kind;
  for (int q = 0; q < nNearCar; ++q) { const int k = nearCar_[q]; V3 n; float m; if (k != i && car_[k].state != Traffic::Free && overlap(g, car_[k], .2f, n, m)) return false; }
  const V3 f = fwd(yaw);
  for (float z : {.42f, 0.f, -.42f}) { V3 q = p + f * (I.length * z); if (city->blocked(q.x, q.z, p.y + .2f, I.width * .5f) || propCollide(q, I.width * .5f)) return false; }
  return true;
}
bool World::followLane(Vehicle& c, float dt, bool near) {  // false: ha llegado
  const int i = (int)(&c - car_);
  Turn& t = turn_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const bool roams = c.state == Traffic::Cruise;                                  // patrulla sin destino fijo
  const float base = I.frontZ - I.rearZ;
  const Edge* e = city->edge_ + c.edge;
  static const float TOP[5] = {9, 14, 26, 12, 12};
  float top = TOP[e->cls] * (roams ? 1 : 1.35f) * (.88f + (float)(i % 7) * .04f) * (rules.sky == Sky::Rain ? .85f : 1);
  const float r = e->cls == R_HIGHWAY ? 4 : minF2(city->node_[c.node].r * .85f + 1, e->len * .42f), left = (c.dir > 0 ? e->len - c.s : c.s) - r;
  bool arrive = false;
  if (!t.on) {
    if (c.node == c.dest && roams) { if (left < 30) for (int k = 0; k < 4 && c.dest == c.node; ++k) c.dest = (int16_t)rng.i(city->nNode); }  // una patrulla siempre tiene otro punto que vigilar
    else if (c.node == c.dest) { if (left < 26) top = minF2(top, maxF2(2, left * .5f)); if (left < 5) arrive = true; }
    else if (left < 30) {
      top = minF2(top, 5.5f + left * .32f);
      if (e->cls != R_HIGHWAY && !greenFor(c.node, c.yaw) && roams) top = minF2(top, maxF2(0, (left - 2.5f) * .8f));
    }
  } else top = minF2(top, 7.5f);
  if (near) top = minF2(top, sqrtf(5.5f * base / maxF2(tanf(fabsf(c.steer)), .02f)));   // en curva, lo que aguantan las ruedas
  // Lo que tiene delante: coches, gente y restos
  float gap = 60, wide = 0, at = 0;
  bool dead = false;
  if (near) {
    const V3 f = fwd(c.yaw), s{f.z, 0, -f.x};
    for (int k = 0; k < nCars; ++k) {
      const Vehicle& o = car_[k];
      if (k == i || o.state == Traffic::Free) continue;
      const V3 d = o.p - c.p;
      const float al = d.x * f.x + d.z * f.z, sd = fabsf(d.x * s.x + d.z * s.z), w = (I.width + kCar[(int)o.kind].width) / 2 + .25f;
      if (al < 0 || al > 45 || fabsf(d.y) > 3) continue;
      const float align = fabsf(wrap(o.yaw - c.yaw));
      if (sd > w + (align > .8f && align < 2.4f ? 1.2f : 0)) continue;
      if (align > 2.4f && sd > w * .7f && o.speed > 1) continue;             // viene por su carril
      const float g = al - (I.length + kCar[(int)o.kind].length) / 2;
      if (g < gap) gap = g, wide = w, at = al, dead = fabsf(o.speed) < .3f && (o.state == Traffic::Wreck || o.state == Traffic::Parked || c.wait > 7);
    }
    for (int k = 0; k < nNear; ++k) {
      const Actor& p = a_[near_[k]];
      if (!p.alive || p.car >= 0) continue;
      const V3 d = p.p - c.p;
      const float al = d.x * f.x + d.z * f.z, sd = fabsf(d.x * s.x + d.z * s.z);
      if (al > 0 && al < 26 && sd < I.width / 2 + .7f && fabsf(d.y) < 2) gap = minF2(gap, al - I.length / 2 - .8f), dead = false;
    }
  }
  if (gap < 30) top = minF2(top, maxF2(0, (gap - 1.6f) * .75f));
  if (t.hold > 0 && (dead || gap > 4)) top = maxF2(top, 3);                          // rodeando: el obstaculo ya no manda
  if (c.fuse > 0) top = 0;
  const float acc = top < c.speed ? I.brake * .8f : I.accel * .55f, was = c.speed;
  c.speed = approach(c.speed, top, acc * dt), c.brakes = top < was - .4f, c.throttle = c.speed > was ? .6f : 0;
  c.wait = c.speed < .4f && !arrive ? c.wait + dt : maxF2(0, c.wait - dt * 2);
  if (near && c.wait > 5 && gap < 8 && now - c.horn > 4 + (float)(i % 5)) { c.horn = now; if (snd) snd->at(I.engine == 2 ? SFX_HORN_BIG : SFX_HORN, c.p, .6f, .92f + (float)(i % 6) * .04f); }
  // Un resto o un coche parado delante: busca por que lado cabe. Si no cabe por ninguno, da marcha atras; y a la tercera, no insiste
  if (near && dead && gap < 9 && c.wait > 1.6f && t.hold <= 0 && c.back <= 0) {
    const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
    float side = 0;
    for (float k : {wide + .5f, wide + 1.8f, -wide - .4f}) if (side == 0 && roomFor(i, c.p + f * at + l * k, c.yaw) && roomFor(i, c.p + f * (at * .5f) + l * (k * .7f), c.yaw)) side = k;
    if (side != 0 && gap > 2.2f) t.aim = side, t.hold = at + I.length + 3, c.wait = 0;
    else { ++c.tries, c.wait = 0; if (roomFor(i, c.p - f * 2.2f, c.yaw)) c.back = 1.3f; }
  }
  if (t.hold > 0) t.hold -= fabsf(c.speed) * dt;
  t.dodge = approach(t.dodge, t.hold > 0 ? t.aim : 0, dt * 3.2f);
  if (c.tries && c.speed > 6) c.tries = 0;
  if (c.wait > 14 && (!near || dist2(c.p, a_[follow].p) > 90 * 90)) c.wait = 0, c.s = clampf(c.s + 14 * (float)c.dir, 0, e->len), t.on = 0;  // nadie mira: pasa el atasco
  float move = c.speed * dt;
  V3 want;
  float yaw = c.yaw;
  if (near) {  // el punto que persigue va unos metros por delante, y espera si el coche se retrasa
    V3 g;
    if (t.on) { const float k = t.t, j = 1 - k; g = t.a * (j * j) + t.b * (2 * j * k) + t.c * (k * k); }
    else g = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane) - t.dodge, nullptr);
    const V3 f = fwd(c.yaw), d = g - c.p;
    const float ahead = 3.4f + I.length * .2f + c.speed * .30f, far = d.x * d.x + d.z * d.z;
    if (far > 18 * 18) { rejoin(c); return true; }
    move *= clampf(1 + (ahead - (d.x * f.x + d.z * f.z)) * .6f, 0, 2.4f);
  }
  if (t.on) {
    t.t += move / maxF2(t.len, 1);
    if (t.t >= 1) { t.on = 0, c.edge = t.edge, c.dir = t.dir, e = city->edge_ + c.edge; const float q = minF2(city->node_[c.node].r * .85f + 1, e->len * .42f); c.s = c.dir > 0 ? q : e->len - q, c.node = c.dir > 0 ? e->b : e->a, c.lane = (uint8_t)std::min<int>(c.lane, e->lanes - 1); want = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane), &yaw); }
    else { const float k = t.t, j = 1 - k; want = t.a * (j * j) + t.b * (2 * j * k) + t.c * (k * k); const V3 d = (t.b - t.a) * j + (t.c - t.b) * k; if (d.x * d.x + d.z * d.z > .01f) yaw = atan2f(d.x, d.z); }
  } else {
    c.s += move * (float)c.dir;
    if ((c.dir > 0 ? e->len - c.s : c.s) <= r) {
      if (c.node == c.dest) { if (roams) c.dest = (int16_t)rng.i(city->nNode); else return false; }
      int k = city->nextHop(c.node, c.dest);
      const Node& n = city->node_[c.node];
      if (k >= n.narms) { c.dest = (int16_t)rng.i(city->nNode); k = city->nextHop(c.node, c.dest); if (k >= n.narms) k = 0; }
      const City::Arm& m = city->arm(n, k);
      const Edge& q = city->edge_[m.edge];
      const int8_t dir = m.end ? -1 : 1;
      const int lane = std::min<int>(rng.f() < .3f ? rng.i(q.lanes) : c.lane, q.lanes - 1);
      const float rr = q.cls == R_HIGHWAY ? 4 : minF2(n.r * .85f + 1, q.len * .42f), s0 = dir > 0 ? rr : q.len - rr;
      float y1;
      float y0;
      t.a = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane) - t.dodge, &y0), t.c = lanePoint(q, s0, dir, laneOffset(q, lane), &y1), t.hold = 0;
      // Punto de control: donde se cortan las dos trayectorias
      const V3 f = fwd(y0), g = fwd(y1), d = t.c - t.a;
      const float den = f.x * g.z - f.z * g.x, u = fabsf(den) > .15f ? (d.x * g.z - d.z * g.x) / den : len(d) * .5f;
      t.b = t.a + f * clampf(u, 1, len(d) * 1.2f + 1), t.b.y = (t.a.y + t.c.y) / 2;
      t.len = maxF2(2, (len(t.b - t.a) + len(t.c - t.b) + len(d)) / 2), t.t = 0, t.edge = (int16_t)m.edge, t.dir = dir, t.on = 1, c.lane = (uint8_t)lane;
      if (m.edge == c.edge) c.dest = (int16_t)rng.i(city->nNode);
      want = t.a;
    } else want = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane) - t.dodge, &yaw);
  }
  if (!near) {  // lejos no hace falta girar el volante: va por el carril
    const V3 old = c.p;
    c.p = want, c.yaw = yaw, c.v = (c.p - old) * (1 / maxF2(dt, .001f)), c.v.y = 0, c.spin += c.speed / I.wheel * dt, c.slip = 0, c.tiltP = c.tiltR = 0;
    return !arrive;
  }
  const V3 d = want - c.p;
  const float far = sqrtf(d.x * d.x + d.z * d.z), off = far > .3f ? wrap(atan2f(d.x, d.z) - c.yaw) : 0;
  float turnTo = fabsf(off) > 1.5f ? (off > 0 ? I.steer : -I.steer) : clampf(atanf(2 * base * sinF(off) / maxF2(far, 1.5f)), -I.steer * 1.15f, I.steer * 1.15f);
  if (c.back > 0) c.back -= dt, c.speed = approach(c.speed, -2.8f, 7 * dt), turnTo = -turnTo;
  c.steer += (turnTo - c.steer) * minF2(1, dt * 8);
  c.yaw = wrap(c.yaw + c.speed / base * tanf(c.steer) * dt);
  c.v = fwd(c.yaw) * c.speed, c.p.x += c.v.x * dt, c.p.z += c.v.z * dt, c.spin += c.speed / I.wheel * dt, c.slip = 0;
  return !arrive;
}
// ---- Contacto ---------------------------------------------------------------------------------------------------------------
// Dos cajas giradas: ejes separadores. n va de a hacia b y m es cuanto se solapan
bool World::overlap(const Vehicle& a, const Vehicle& b, float grow, V3& n, float& m) {
  const CarInfo &I = kCar[(int)a.kind], &J = kCar[(int)b.kind];
  const V3 d = b.p - a.p;
  const float reach = (hypotf(I.length, I.width) + hypotf(J.length, J.width)) / 2 + grow;
  if (d.x * d.x + d.z * d.z > reach * reach || fabsf(d.y) > 1.9f) return false;
  const V3 fa = fwd(a.yaw), fb = fwd(b.yaw), ax[4] = {fa, {fa.z, 0, -fa.x}, fb, {fb.z, 0, -fb.x}};
  m = 1e9f;
  for (const V3& u : ax) {
    auto on = [&](const V3& f, const CarInfo& K) { return (fabsf(f.x * u.x + f.z * u.z) * K.length + fabsf(f.z * u.x - f.x * u.z) * K.width) / 2; };
    const float s = d.x * u.x + d.z * u.z, o = on(fa, I) + on(fb, J) + grow - fabsf(s);
    if (o <= 0) return false;
    if (o < m) m = o, n = s < 0 ? u * -1 : u;
  }
  return true;
}
bool World::carHit(V3& p, float r, int skip, V3* n) const {
  bool hit = false;
  for (int q = 0; q < nNearCar; ++q) {
    const int k = nearCar_[q];
    const Vehicle& c = car_[k];
    const float dx = p.x - c.p.x, dz = p.z - c.p.z;
    if (dx * dx + dz * dz > 20 || k == skip || c.state == Traffic::Free || p.y > c.p.y + 1.6f || p.y < c.p.y - 1.9f) continue;
    const CarInfo& I = kCar[(int)c.kind];
    const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
    const float x = dx * l.x + dz * l.z, z = dx * f.x + dz * f.z, hw = I.width / 2 + r, hl = I.length / 2 + r;
    if (fabsf(x) >= hw || fabsf(z) >= hl) continue;
    const float px = hw - fabsf(x), pz = hl - fabsf(z);
    const V3 u = px < pz ? l * (x > 0 ? 1.f : -1.f) : f * (z > 0 ? 1.f : -1.f);
    p = p + u * minF2(px, pz), hit = true;
    if (n) *n = u;
  }
  return hit;
}
float World::carWorld(int i, V3* nn) {  // paredes, roca, agua, barandillas y mobiliario: cuatro esquinas y la linea central
  Vehicle& c = car_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
  const float hw = I.width / 2, hl = I.length / 2, r = minF2(.30f, hw * .7f);
  uint32_t list[32];
  const int np = propsNear(c.p, hl + 3.5f, list, 32), mid = hl > hw * 2.6f ? 4 : 3;
  const float tall = maxF2(1.3f, I.height);
  float most = 0, twist = 0;
  for (int k = 0; k < 4 + mid; ++k) {
    const bool corner = k < 4;
    const float x = corner ? (k & 1 ? hw - r : r - hw) : 0, z = corner ? (k & 2 ? hl - r : r - hl) : (hl - hw) * (2 * (float)(k - 4) / (float)(mid - 1) - 1), R = corner ? r : hw;
    V3 q = c.p + l * x + f * z, n{0, 0, 0};
    const V3 o = q;
    bool h = city->collide(q, R, tall, &n);
    h |= propHit(q, R, list, np, &n);
    if (!h) continue;
    const V3 d{q.x - o.x, 0, q.z - o.z};
    const float m = sqrtf(d.x * d.x + d.z * d.z);
    if (m < 1e-4f) continue;
    c.p = c.p + d, twist += ((d.x * l.x + d.z * l.z) * z * .5f - (d.x * f.x + d.z * f.z) * (corner ? x : 0) * 1.6f) / (hl * hl);   // el golpe descentrado gira el coche y lo saca de la esquina
    if (m > most) { most = m; if (nn) *nn = d * (1 / m); }
  }
  if (most > 0) c.yaw = wrap(c.yaw + clampf(twist, -.05f, .05f));   // la esquina que toca hace girar el coche
  return most;
}
float World::freeCar_(int i, V3* n) {
  Vehicle& c = car_[i];
  const float first = carWorld(i, n);
  float m = first;
  for (int t = 0; t < 4 && m > .02f; ++t) m = carWorld(i, nullptr);
  if (m > .05f && dist2(c.p, c.okP) < 36) c.p.x = c.okP.x, c.p.z = c.okP.z, c.yaw = c.okYaw;
  else c.okP = c.p, c.okYaw = c.yaw;
  return first;
}
bool World::carPair(int i, int k) {
  Vehicle &c = car_[i], &o = car_[k];
  V3 n;
  float m;
  if (!overlap(c, o, 0, n, m)) return false;
  const CarInfo &I = kCar[(int)c.kind], &J = kCar[(int)o.kind];
  auto weight = [](const Vehicle& v, const CarInfo& K) { return K.mass * (v.state == Traffic::Parked || v.state == Traffic::Wreck ? 1.7f : 1); };
  const float wi = weight(c, I), wk = weight(o, J), a = wk / (wi + wk), rel = (c.v.x - o.v.x) * n.x + (c.v.z - o.v.z) * n.z;
  c.p = c.p - n * (m * a), o.p = o.p + n * (m * (1 - a));
  if (carWorld(k, nullptr) > 0 && overlap(c, o, 0, n, m)) c.p = c.p - n * m;       // el otro tiene una pared detras: cede este
  if (rel > 0) {
    c.v = c.v - n * (rel * a * 1.2f), o.v = o.v + n * (rel * (1 - a) * 1.2f);
    for (Vehicle* v : {&c, &o}) {
      const V3 f = fwd(v->yaw), l{f.z, 0, -f.x};
      const V3 e = (v == &c ? o.p - c.p : c.p - o.p);
      v->speed = v->v.x * f.x + v->v.z * f.z;
      if (rel > 2.5f) v->yaw = wrap(v->yaw - clampf((e.x * f.x + e.z * f.z) * (n.x * l.x + n.z * l.z) * (v == &c ? 1.f : -1.f) * rel * .004f, -.10f, .10f));   // golpe en una punta: gira
      if (v->seat[0] != 0 && (v->state == Traffic::Cruise || v->state == Traffic::Driven) && rel > 2.5f) v->loose = clampf(rel * .10f, .3f, 1.2f);
    }
    if (rel > 4 && now - minF2(c.crashT, o.crashT) > .3f) {
      const int by = c.speed * c.speed > o.speed * o.speed || o.seat[0] < 0 ? c.seat[0] : o.seat[0];
      c.crashT = o.crashT = now, hitCar(i, (rel - 3) * 2.6f * a, by), hitCar(k, (rel - 3) * 2.6f * (1 - a), by), o.bounceV = 1;
      puff(FX_SPARK, FP_SPARK, c.p + n * (I.width * .6f) + V3{0, .7f, 0}, {0, 2, 0}, .4f, .2f, .3f, 1, 6);
      if (snd) snd->at(rel > 10 ? SFX_CRASH : SFX_BUMP, c.p, clampf(rel / 13, .3f, 1.2f), rng.r(.88f, 1.1f));
      noise(c.p, 80, by, 5);
    }
  }
  return true;
}
// Atropello arcade: empuja y aturde un momento, sin dano. Quien se levanta es inmune unos segundos
void World::knock(int w, V3 push, float sp) {
  Actor& a = a_[w];
  if (!a.alive || a.stun > 0 || now < a.guardT) return;
  a.stun = a.role == Role::Boss ? .5f : w ? clampf(1.0f + sp * .06f, 1.2f, 2.3f) : .9f, a.guardT = now + a.stun + 3;
  a.v = push, a.v.y = 0, a.act = Act::Stun, a.actT = now, a.path = -1, a.heal = 0, a.aiming = a.crouch = 0, a.talk = -1, a.tactic = Tactic::None;
  ++stats.bumps;
  if (snd && a.tier != Tier::Far) snd->at(SFX_THUD, a.p, 1);
}
void World::carPeople(int i) {
  Vehicle& c = car_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const float hw = I.width / 2 + kBody, hl = I.length / 2 + kBody;
  auto one = [&](int w) {
    Actor& a = a_[w];
    if (!a.alive || a.car >= 0 || a.p.y > c.p.y + 1.6f || a.p.y < c.p.y - 1.9f) return;
    const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
    auto in = [&](V3 p, float& x, float& z) { const V3 d = p - c.p; x = d.x * l.x + d.z * l.z, z = d.x * f.x + d.z * f.z; return fabsf(x) < hw - .01f && fabsf(z) < hl - .01f; };
    float x, z;
    if (!in(a.p, x, z)) return;
    const float sp = fabsf(c.speed);
    const V3 side = l * (x > 0 ? 1.f : -1.f), out = hw - fabsf(x) < hl - fabsf(z) || sp > 6 ? side * (hw - fabsf(x)) : f * (z > 0 ? hl - z : -hl - z), was = a.p;
    a.p = a.p + out;
    city->collide(a.p, kBody, 1.7f);
    if (in(a.p, x, z)) {  // por ahi hay pared: prueba el otro lado y delante; si no hay sitio, es el coche el que para
      for (const V3& d : {side * -(hw + fabsf(x)), f * (hl - z), f * (-hl - z)}) { V3 q = was + d; city->collide(q, kBody, 1.7f); if (!in(q, x, z)) { a.p = q; break; } a.p = was; }
      if (in(a.p, x, z)) c.p = c.p - f * (z > 0 ? hl - z + .02f : -(hl + z) - .02f), c.v = {}, c.speed = 0;
    }
    if (sp > 3.5f && (c.seat[0] < 0 || enemies(c.seat[0], w)) && a.stun <= 0 && now >= a.guardT) knock(w, c.v * .55f + side * (2.5f + sp * .12f), sp), c.speed *= .85f, c.v = c.v * .85f;
  };
  one(0);
  for (int k = 0; k < nNear; ++k) if (near_[k]) one(near_[k]);
  for (int k = 0; k < nMid; ++k) if (a_[mid_[k]].tier == Tier::Mid) one(mid_[k]);
}
void World::playerCar(int i, float gas, float steer, bool hand, float dt) {
  Vehicle& c = car_[i];
  const int n = std::clamp((int)ceilf(sqrtf(c.v.x * c.v.x + c.v.z * c.v.z) * dt / .4f), 1, 4);   // a trozos: ni a toda velocidad se salta una pared
  for (int k = 0; k < n; ++k) {
    drive(c, gas, steer, hand, dt / (float)n);
    V3 nn{0, 0, 0};
    if (freeCar_(i, &nn) <= 0) continue;
    const float v = c.v.x * nn.x + c.v.z * nn.z;
    if (v >= 0) continue;
    const V3 f = fwd(c.yaw);
    c.v.x -= nn.x * v * 1.25f, c.v.z -= nn.z * v * 1.25f, c.speed = c.v.x * f.x + c.v.z * f.z;
    if (v < -5 && now - c.crashT > .3f) {
      c.crashT = now, hitCar(i, (-v - 4) * 2.6f, 0), puff(FX_SPARK, FP_SPARK, c.p - nn * (kCar[(int)c.kind].width * .5f) + V3{0, .7f, 0}, nn * 3, .4f, .2f, .3f, 1, 6);
      if (snd) snd->at(v < -11 ? SFX_CRASH : SFX_BUMP, c.p, clampf(-v / 14, .3f, 1.2f), rng.r(.9f, 1.1f));
      if (v < -13) hurt(0, (-v - 12) * 2, 0, -1, nn, .6f);
      noise(c.p, 80, 0, 5);
    }
  }
}
void World::traffic(int i, float dt, bool near) {
  Vehicle& c = car_[i];
  const int d = c.seat[0];
  if (d < 0) { c.state = Traffic::Parked; return; }
  if (c.state == Traffic::Driven && c.dest != (a_[d].squad >= 0 && sq_[a_[d].squad].dest >= 0 ? sq_[a_[d].squad].dest : c.dest)) c.dest = sq_[a_[d].squad].dest;
  // Un equipo no se marcha sin los suyos
  if (c.state == Traffic::Driven && a_[d].squad >= 0 && now - a_[d].actT < 12) {
    const Squad& q = sq_[a_[d].squad];
    for (int k = 0; k < q.n; ++k) if (a_[q.m[k]].alive && a_[q.m[k]].car < 0 && a_[q.m[k]].act == Act::ToCar && dist2(a_[q.m[k]].p, c.p) < 40 * 40) { c.speed = approach(c.speed, 0, dt * 9); return; }
  }
  const int s = a_[d].squad;
  auto everyoneOut = [&] {
    for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) { const int w = c.seat[k]; leaveCar(w); a_[w].act = a_[w].target >= 0 ? Act::Fight : Act::Regroup, a_[w].tacT = 0; }
    if (s >= 0) sq_[s].car = -1, sq_[s].planT = -1e3f;
    c.state = Traffic::Parked, c.speed = 0, c.v = {}, c.tries = 0;
  };
  if (near && c.loose > 0) {  // recien golpeado: rueda sin mando y luego se reincorpora
    drive(c, 0, 0, false, dt), c.loose -= dt;
    if (c.loose <= 0) c.loose = 0, rejoin(c);
    return;
  }
  // Una patrulla que se topa con el enemigo frena y se baja a combatir; las prudentes siguen de largo
  if (near && s >= 0 && s != a_[0].squad && sq_[s].foe >= 0 && now - sq_[s].spotT < 3 && dist2(sq_[s].spot, c.p) < 48 * 48 && hash01((uint32_t)i, (uint32_t)(now / 14)) < .3f + .55f * kMind[(int)a_[d].mind].aggro) {
    c.speed = approach(c.speed, 0, dt * 10), c.brakes = 1;
    const V3 f = fwd(c.yaw);
    c.v = f * c.speed, c.p.x += c.v.x * dt, c.p.z += c.v.z * dt;
    if (c.speed < .6f) everyoneOut();
    return;
  }
  if (near && c.tries >= 3) return everyoneOut();                                  // la calle esta cortada: siguen a pie
  if (!followLane(c, dt, near)) {  // ha llegado: aparca y bajan
    c.speed = 0;
    everyoneOut();
  } else if (c.state == Traffic::Driven && near && a_[d].hurtT > now - 1 && rng.f() < dt * 2) everyoneOut();  // les disparan: a veces paran y se bajan
}
// La ciudad tiene cuatro kilometros cuadrados y novecientos combatientes: para que siempre haya frente cerca, los
// escuadrones que andan muy lejos y sin contacto se redespliegan en metro y salen por una calle que no se ve.
void World::populate(V3 f) {
  if (rules.npcs < 100) return;
  const float share = clampf((float)rules.npcs / 800, .2f, 1.1f);
  auto street = [&](float r0, float r1, float& s, int& e) {
    for (int k = 0; k < 24; ++k) {
      e = rng.i(city->nEdge);
      const Edge& E = city->edge_[e];
      if (E.len < 24 || E.cls == R_TUNNEL || E.cls == R_HIGHWAY) continue;
      s = rng.r(8, E.len - 8);
      const Point p = city->at(E, s);
      const float d = dist2({p.x, 0, p.z}, f);
      if (d < r0 * r0 || d > r1 * r1 || (d < 200 * 200 && see(f + V3{0, 1.7f, 0}, {p.x, p.y + 1.6f, p.z}))) continue;
      return true;
    }
    return false;
  };
  float s;
  int e;
  if (stats.crowd < (int)(30 * share))
    for (int k = 0; k < 30; ++k) {
      const int i = 1 + rng.i(std::max(1, nActors - 1));
      const Actor& a = a_[i];
      if (!a.alive || a.role != Role::Soldier || a.car >= 0 || a.squad < 0 || sq_[a.squad].lead != i || sq_[a.squad].team || sq_[a.squad].foe >= 0 || sq_[a.squad].car >= 0 || dist2(a.p, f) < 420 * 420) continue;
      if (!street(75, 200, s, e)) break;
      const Edge& E = city->edge_[e];
      const int side = rng.f() < .5f ? 1 : -1;
      for (int m = 0; m < sq_[a.squad].n; ++m) if (Actor& q = a_[sq_[a.squad].m[m]]; q.alive && q.car < 0) emerge(q, e, clampf(s + (float)m * 1.3f, 0, E.len), side);
      break;
    }
  if (stats.traffic < (int)(17 * share))
    for (int k = 0; k < 20; ++k) {
      const int i = rng.i(std::max(1, nCars));
      Vehicle& c = car_[i];
      if (c.state == Traffic::Parked && !c.used && c.seat[0] < 0 && c.hp > kCar[(int)c.kind].hp * .5f && c.fuse <= 0 && dist2(c.p, f) > 220 * 220) { if (street(100, 240, s, e)) patrol(i, e, 95); break; }  // un vehiculo parado sale de patrulla
      if (c.state != Traffic::Cruise || dist2(c.p, f) < 420 * 420) continue;
      if (!street(100, 240, s, e)) break;
      const Edge& E = city->edge_[e];
      bool busy = false;
      const int8_t dir = rng.f() < .5f ? 1 : -1;
      float turn;
      const V3 p = lanePoint(E, s, dir, laneOffset(E, 0), &turn);
      for (int q = 0; q < nCars; ++q) busy |= q != i && car_[q].state != Traffic::Free && dist2(car_[q].p, p) < 144;
      if (busy) break;
      turn_[i] = Turn{}, c.edge = (int16_t)e, c.dir = dir, c.node = dir > 0 ? E.b : E.a, c.lane = 0, c.s = s, c.speed = 7, c.loose = c.back = c.wait = 0;
      c.p = lanePoint(E, s, dir, laneOffset(E, 0), &c.yaw), c.dest = (int16_t)city->nearestNode(f.x + rng.r(-120, 120), f.z + rng.r(-120, 120));
      if (c.dest < 0) c.dest = (int16_t)rng.i(city->nNode);
      for (short q : c.seat) if (q >= 0) a_[q].p = c.p;
      break;
    }
}
void World::cars(float dt, const Pad& pad, V3 focus) {
  stats.drivers = 0;
  int jam = 0;
  for (int i = 0; i < nCars; ++i) {
    Vehicle& c = car_[i];
    if (c.state == Traffic::Free) continue;
    const float d2 = dist2(c.p, focus);
    const bool near = d2 < 130 * 130;
    burn(i, dt);
    if (c.state == Traffic::Wreck) {  // los restos se retiran cuando nadie los mira: no cortan la calle para siempre
      c.wreckT += dt;
      settle(c, dt);
      if (rng.f() < dt * 2 && c.wreckT < 40 && near) puff(FX_SMOKE, FP_DARK, c.p + V3{0, 1, 0}, {0, 1.2f, 0}, 2.4f, .6f, .9f, .6f);
      if ((c.wreckT > 45 && d2 > 90 * 90) || c.wreckT > 300) {
        c.state = Traffic::Free;
        for (int k = 0; k < 30; ++k) { const Spot& s = city->spot_[rng.i(city->nSpot)]; if (s.kind != SPOT_PARK || s.arg || dist2({s.x, 0, s.z}, focus) < 220 * 220) continue; bool used = false; for (int q = 0; q < nCars; ++q) used |= car_[q].state != Traffic::Free && dist2(car_[q].p, {s.x, 0, s.z}) < 36; if (used) continue; const Car kd = c.kind; c = Vehicle{}; c.kind = kd, c.paint = (uint8_t)rng.i(12), c.hp = kCar[(int)kd].hp, c.p = {s.x, city->ground(s.x, s.z, s.y + .5f), s.z}, c.yaw = s.yaw, c.state = Traffic::Parked, c.edge = c.node = c.dest = -1; for (int16_t& t : c.seat) t = -1; break; }
      }
      continue;
    }
    if (c.seat[0] == 0) {  // el jugador al volante
      const float gas = c.fuse > 0 && c.fuse < c.fuse0 * .5f ? 0 : (float)pad.is(Action::Forward) - (float)pad.is(Action::Back), st = (float)pad.is(Action::Left) - (float)pad.is(Action::Right);
      playerCar(i, gas, st, pad.is(Action::Jump), dt);
      if (pad.hit(Action::Lights)) c.lights = !c.lights;
      if (pad.hit(Action::Horn)) { if (snd) snd->at(kCar[(int)c.kind].engine == 2 ? SFX_HORN_BIG : SFX_HORN, c.p, .9f); noise(c.p, 70, 0, 2); }
      if (c.kind == Car::Patrol && pad.hit(Action::Lights)) c.siren = !c.siren;
      if ((tick_ & 15) == 0 && fabsf(c.speed) > 3) noise(c.p, 45, 0, 2);
      if (c.slip > 3 && fabsf(c.speed) > 5 && rng.f() < dt * 24) { const V3 f = fwd(c.yaw); puff(FX_SMOKE, FP_SMOKE, c.p - f * 1.4f + V3{rng.r(-.8f, .8f), .1f, rng.r(-.8f, .8f)}, {0, .5f, 0}, .8f, .3f, 1.1f, .6f); }
    } else if (c.state == Traffic::Cruise || c.state == Traffic::Driven) {
      ++stats.drivers, jam += c.state == Traffic::Cruise && d2 < 300 * 300;
      if (near) traffic(i, dt, true);
      else if ((i + (int)tick_) % 6 == 0) traffic(i, dt * 6, false);
    } else {  // aparcado o abandonado: rueda hasta pararse
      if (fabsf(c.speed) > .1f || c.v.x * c.v.x + c.v.z * c.v.z > .05f) { drive(c, 0, 0, true, dt); if (near && freeCar_(i, nullptr) > .02f) c.v = {}, c.speed = 0; }
      else if (near && ((i + (int)tick_) & 15) == 0) settle(c, dt * 16);
    }
  }
  // Contactos: primero entre vehiculos, luego con el entorno y al final con las personas
  int16_t live[64];
  int n = 0;
  for (int q = 0; q < nNearCar && n < 64; ++q) if (const Vehicle& c = car_[nearCar_[q]]; c.state != Traffic::Free && dist2(c.p, focus) < 130 * 130) live[n++] = nearCar_[q];
  auto moving = [&](int k) { return car_[k].seat[0] == 0 || fabsf(car_[k].speed) > .2f || car_[k].v.x * car_[k].v.x + car_[k].v.z * car_[k].v.z > .05f; };
  uint64_t hit = 0;
  for (int t = 0; t < 2; ++t)
    for (int x = 0; x < n; ++x)
      for (int y = x + 1; y < n; ++y)
        if ((moving(live[x]) || moving(live[y]) || t) && carPair(live[x], live[y])) hit |= 1ull << x | 1ull << y;
  for (int x = 0; x < n; ++x) {
    const int i = live[x];
    Vehicle& c = car_[i];
    if (c.state == Traffic::Wreck && !(hit >> x & 1)) continue;
    const bool go = moving(i);
    // Por su carril no hay paredes: se comprueba de vez en cuando; tras un golpe o en un rodeo, siempre
    if ((hit >> x & 1) || (go && c.seat[0] && (c.loose > 0 || c.back > 0 || fabsf(turn_[i].dodge) > .3f || turn_[i].on || ((x + (int)tick_) & 3) == 0))) {
      V3 nn{0, 0, 0};
      freeCar_(i, &nn);
      if (nn.x != 0 || nn.z != 0) { const float v = c.v.x * nn.x + c.v.z * nn.z; if (v < 0) { const V3 f = fwd(c.yaw); c.v.x -= nn.x * v * 1.1f, c.v.z -= nn.z * v * 1.1f, c.speed = c.v.x * f.x + c.v.z * f.z; if (c.seat[0] > 0 && v < -2) ++c.tries, c.back = c.back > 0 ? 0 : 1.1f; } }
    }
    if (go) carPeople(i);
    if (go || (hit >> x & 1)) settle(c, dt);
  }
  // Los ocupantes van con su vehiculo
  for (int i = 0; i < nCars; ++i) {
    Vehicle& c = car_[i];
    if (c.state != Traffic::Free) for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) { Actor& a = a_[c.seat[k]]; if (a.car != i) c.seat[k] = -1; else a.p = c.p, a.yaw = c.yaw; }
  }
  stats.traffic = jam;
}
}  // namespace nr
