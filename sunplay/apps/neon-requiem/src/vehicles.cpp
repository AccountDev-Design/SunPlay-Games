// Vehiculos: conduccion, trafico por carriles, ocupantes, choques y destruccion progresiva.
#include <algorithm>
#include <cstdio>
#include "world.h"
#include "missions.h"
#include "sfx.h"
namespace nr {
bool World::propCollide(V3& p, float r, V3* n) const {
  const int i0 = (int)clampf((p.x - r - 4) / kSector, 0, 15), i1 = (int)clampf((p.x + r + 4) / kSector, 0, 15), j0 = (int)clampf((p.z - r - 4) / kSector, 0, 15), j1 = (int)clampf((p.z + r + 4) / kSector, 0, 15);
  bool hit = false;
  for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i)
      for (uint32_t k = city->propOf_[j * kSectors + i]; k < city->propOf_[j * kSectors + i + 1]; ++k) {
        const Prop& q = city->prop_[k];
        const float dx = p.x - q.x * (1 / 32.f), dz = p.z - q.z * (1 / 32.f);
        if (fabsf(dx) > 5 || fabsf(dz) > 5) continue;
        const PropInfo& I = kProp[q.kind];
        if (I.radius <= 0) continue;
        if ((PropKind)q.kind == PropKind::Container || (PropKind)q.kind == PropKind::Pipes || (PropKind)q.kind == PropKind::Barrier) {  // alargados: caja girada
          const float hw = (PropKind)q.kind == PropKind::Container ? 1.22f : (PropKind)q.kind == PropKind::Pipes ? 1.6f : .95f, hd = (PropKind)q.kind == PropKind::Container ? 3.03f : .3f;
          const auto [s, c] = sinCos(q.yaw * (2 * PI / 256));
          const float x = c * dx - s * dz, z = s * dx + c * dz, cx = clampf(x, -hw, hw), cz = clampf(z, -hd, hd), ex = x - cx, ez = z - cz, d2 = ex * ex + ez * ez;
          if (d2 >= r * r) continue;
          float mx, mz, k2;
          if (d2 > 1e-6f) { const float d = sqrtf(d2); mx = ex / d, mz = ez / d, k2 = r - d; }
          else { mx = x > 0 ? 1.f : -1.f, mz = 0, k2 = hw - fabsf(x) + r; }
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
int World::pickDriver() {  // un vecino lejano que vaya solo o cuyo grupo quepa en el coche
  const int from = rng.i(std::max(1, nActors));
  for (int k = 0; k < nActors; ++k) {
    const int i = 1 + (from + k) % std::max(1, nActors - 1);
    const Actor& a = a_[i];
    if (!a.alive || a.role != Role::Civilian || a.car >= 0 || a.tier == Tier::Near || a.squad < 0 || sq_[a.squad].lead != i) continue;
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
  static const uint8_t MIX[20] = {0, 0, 0, 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 6, 6, 7, 7, 8, 9};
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
  // En circulacion, cada uno con su conductor: un vecino de la ciudad
  for (int k = 0; k < 46 && nCars < kMaxCars; ++k) {
    const int e = rng.i(city->nEdge);
    const Edge& E = city->edge_[e];
    if (E.len < 40 || E.cls == R_TUNNEL) continue;
    const int who = pickDriver();
    if (who < 0) break;
    Vehicle& c = fresh((Car)MIX[rng.i(20)]);
    c.state = Traffic::Cruise, c.edge = (int16_t)e, c.dir = (int8_t)(rng.f() < .5f ? 1 : -1), c.node = c.dir > 0 ? E.b : E.a, c.dest = (int16_t)rng.i(city->nNode), c.s = rng.r(12, E.len - 12), c.lane = (uint8_t)rng.i(E.lanes), c.lights = 1;
    c.p = lanePoint(E, c.s, c.dir, laneOffset(E, c.lane), &c.yaw), c.speed = 8;
    const Squad& q = sq_[a_[who].squad];
    c.seat[0] = (int16_t)who;
    for (int m = 0, s = 1; m < q.n; ++m) if (q.m[m] != who && s < kCar[(int)c.kind].seats) c.seat[s++] = q.m[m];  // y sus acompanantes
    for (int s = 0; s < 4; ++s) if (c.seat[s] >= 0) { Actor& a = a_[c.seat[s]]; a.car = (int16_t)(nCars - 1), a.seat = (uint8_t)s, a.act = Act::Ride, a.p = c.p; }
  }
}
bool World::enterCar(int who, int ci, int seat) {
  Vehicle& c = car_[ci];
  Actor& a = a_[who];
  if (c.state == Traffic::Free || c.state == Traffic::Wreck) return false;
  const int seats = kCar[(int)c.kind].seats;
  if (seat < 0) { for (seat = 1; seat < seats && c.seat[seat] >= 0;) ++seat; if (seat >= seats) { if (c.seat[0] >= 0) return false; seat = 0; } }
  if (c.seat[seat] >= 0 && c.seat[seat] != who) {  // hay alguien: si es un civil, lo saca
    const int o = c.seat[seat];
    if (friends(o, who)) return false;
    leaveCar(o);
    a_[o].fear = 255, a_[o].known = a.p, a_[o].act = Act::Flee, a_[o].actT = now, a_[o].way = a_[o].p + norm(a_[o].p - a.p) * 40;
    if (who == 0) reward(-10, "Vehículo robado");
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
  for (const V3& d : o) { V3 q = c.p + d; q.y = city->ground(q.x, q.z, c.p.y + .8f); if (fabsf(q.y - c.p.y) < 1.5f && !city->blocked(q.x, q.z, q.y, .36f)) { p = q; break; } }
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
    if (k > .15f) for (int s = 0; s < 4; ++s) if (c.seat[s] > 0 && fabsf(c.speed) < 7) { const int w = c.seat[s]; leaveCar(w); a_[w].act = Act::Flee, a_[w].actT = now, a_[w].fear = 200, a_[w].known = c.p, a_[w].way = a_[w].p + norm(V3{a_[w].p.x - c.p.x, 0, a_[w].p.z - c.p.z}) * 25; }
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
bool World::followLane(Vehicle& c, float dt, bool near) {  // false: ha llegado
  const int i = (int)(&c - car_);
  Turn& t = turn_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const bool civil = c.state == Traffic::Cruise;
  const Edge* e = city->edge_ + c.edge;
  static const float TOP[5] = {9, 14, 26, 12, 12};
  float top = TOP[e->cls] * (civil ? 1 : 1.35f) * (.88f + (float)(i % 7) * .04f) * (rules.sky == Sky::Rain ? .85f : 1);
  const float r = e->cls == R_HIGHWAY ? 4 : minF2(city->node_[c.node].r * .85f + 1, e->len * .42f), left = (c.dir > 0 ? e->len - c.s : c.s) - r;
  bool arrive = false;
  if (!t.on) {
    if (c.node == c.dest && civil) { if (left < 30) for (int k = 0; k < 4 && c.dest == c.node; ++k) c.dest = (int16_t)rng.i(city->nNode); }  // un vecino siempre tiene otro recado
    else if (c.node == c.dest) { if (left < 26) top = minF2(top, maxF2(2, left * .5f)); if (left < 5) arrive = true; }
    else if (left < 30) {
      top = minF2(top, 5.5f + left * .32f);
      if (e->cls != R_HIGHWAY && !greenFor(c.node, c.yaw) && civil) top = minF2(top, maxF2(0, (left - 2.5f) * .8f));
    }
  } else top = minF2(top, 7.5f);
  // Lo que tiene delante: coches, gente y restos
  float gap = 60;
  bool dead = false;
  if (near) {
    const V3 f = fwd(c.yaw), s{f.z, 0, -f.x};
    for (int k = 0; k < nCars; ++k) {
      const Vehicle& o = car_[k];
      if (k == i || o.state == Traffic::Free) continue;
      const V3 d = o.p - c.p;
      const float al = d.x * f.x + d.z * f.z, sd = fabsf(d.x * s.x + d.z * s.z - t.dodge * 0), w = (I.width + kCar[(int)o.kind].width) / 2 + .25f;
      if (al < 0 || al > 45 || fabsf(d.y) > 3) continue;
      const float align = fabsf(wrap(o.yaw - c.yaw));
      if (sd > w + (align > .8f && align < 2.4f ? 1.2f : 0)) continue;
      if (align > 2.4f && sd > w * .7f && o.speed > 1) continue;             // viene por su carril
      const float g = al - (I.length + kCar[(int)o.kind].length) / 2;
      if (g < gap) gap = g, dead = fabsf(o.speed) < .3f && (o.state == Traffic::Wreck || o.state == Traffic::Parked);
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
  if (c.fuse > 0) top = 0;
  const float acc = top < c.speed ? I.brake * .8f : I.accel * .55f, was = c.speed;
  c.speed = approach(c.speed, top, acc * dt), c.brakes = top < was - .4f, c.throttle = c.speed > was ? .6f : 0;
  c.wait = c.speed < .4f && !arrive ? c.wait + dt : maxF2(0, c.wait - dt * 2);
  if (near && c.wait > 5 && gap < 8 && now - c.horn > 4 + (float)(i % 5)) { c.horn = now; if (snd) snd->at(I.engine == 2 ? SFX_HORN_BIG : SFX_HORN, c.p, .6f, .92f + (float)(i % 6) * .04f); }
  // Un resto o un coche parado delante: lo rodea en vez de esperar siempre
  const float dodge = c.wait > 2.2f && dead ? 3.1f : t.dodge != 0 && gap < 14 ? t.dodge : 0;
  t.dodge = approach(t.dodge, dodge, dt * 2.6f);
  if (c.wait > 2.2f && dead) c.speed = maxF2(c.speed, 2);
  if (c.wait > 16 && (!near || dist2(c.p, a_[follow].p) > 70 * 70)) c.wait = 0, c.s = clampf(c.s + 14 * (float)c.dir, 0, e->len), t.on = 0;  // nadie mira: pasa el atasco
  float move = c.speed * dt;
  V3 want;
  float yaw = c.yaw;
  if (t.on) {
    t.t += move / maxF2(t.len, 1);
    if (t.t >= 1) { t.on = 0, c.edge = t.edge, c.dir = t.dir, e = city->edge_ + c.edge; const float q = minF2(city->node_[c.node].r * .85f + 1, e->len * .42f); c.s = c.dir > 0 ? q : e->len - q, c.node = c.dir > 0 ? e->b : e->a, c.lane = (uint8_t)std::min<int>(c.lane, e->lanes - 1); want = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane), &yaw); }
    else { const float k = t.t, j = 1 - k; want = t.a * (j * j) + t.b * (2 * j * k) + t.c * (k * k); const V3 d = (t.b - t.a) * j + (t.c - t.b) * k; if (d.x * d.x + d.z * d.z > .01f) yaw = atan2f(d.x, d.z); }
  } else {
    c.s += move * (float)c.dir;
    if ((c.dir > 0 ? e->len - c.s : c.s) <= r) {
      if (c.node == c.dest) { if (civil) c.dest = (int16_t)rng.i(city->nNode); else return false; }
      int k = city->nextHop(c.node, c.dest);
      const Node& n = city->node_[c.node];
      if (k >= n.narms) { c.dest = (int16_t)rng.i(city->nNode); k = city->nextHop(c.node, c.dest); if (k >= n.narms) k = 0; }
      const City::Arm& m = city->arm(n, k);
      const Edge& q = city->edge_[m.edge];
      const int8_t dir = m.end ? -1 : 1;
      const int lane = std::min<int>(rng.f() < .3f ? rng.i(q.lanes) : c.lane, q.lanes - 1);
      const float rr = q.cls == R_HIGHWAY ? 4 : minF2(n.r * .85f + 1, q.len * .42f), s0 = dir > 0 ? rr : q.len - rr;
      float y1;
      t.a = c.p, t.c = lanePoint(q, s0, dir, laneOffset(q, lane), &y1);
      // Punto de control: donde se cortan las dos trayectorias
      const V3 f = fwd(c.yaw), g = fwd(y1), d = t.c - t.a;
      const float den = f.x * g.z - f.z * g.x, u = fabsf(den) > .15f ? (d.x * g.z - d.z * g.x) / den : len(d) * .5f;
      t.b = t.a + f * clampf(u, 1, len(d) * 1.2f + 1), t.b.y = (t.a.y + t.c.y) / 2;
      t.len = maxF2(2, (len(t.b - t.a) + len(t.c - t.b) + len(d)) / 2), t.t = 0, t.edge = (int16_t)m.edge, t.dir = dir, t.on = 1, c.lane = (uint8_t)lane;
      if (m.edge == c.edge) c.dest = (int16_t)rng.i(city->nNode);
      want = c.p;
    } else want = lanePoint(*e, c.s, c.dir, laneOffset(*e, c.lane) - t.dodge, &yaw);
  }
  // Sigue la trayectoria con inercia de volante
  const float d = wrap(yaw - c.yaw);
  c.steer += (clampf(d * 1.6f, -.5f, .5f) - c.steer) * minF2(1, dt * 8);
  const V3 old = c.p;
  const float k = near ? minF2(1, dt * 7) : 1;
  c.p.x += (want.x - c.p.x) * k, c.p.z += (want.z - c.p.z) * k;
  if (!near) c.p.y = want.y;
  c.yaw = near ? turn(c.yaw, yaw, dt * (1.2f + c.speed * .22f)) : yaw;
  c.v = (c.p - old) * (1 / maxF2(dt, .001f)), c.v.y = 0, c.spin += c.speed / I.wheel * dt, c.slip = 0;
  return !arrive;
}
void World::carBump(int i) {
  Vehicle& c = car_[i];
  const CarInfo& I = kCar[(int)c.kind];
  const V3 f = fwd(c.yaw), l{f.z, 0, -f.x};
  const bool mine = c.seat[0] == 0;
  // Edificios y mobiliario: tres circulos a lo largo de la carroceria
  if (c.state == Traffic::Driven && mine) {
    for (float k : {.36f, 0.f, -.36f}) {
      V3 q = c.p + f * (I.length * k), n{0, 0, 0};
      const V3 o = q;
      bool h = city->collide(q, I.width * .52f, 1.3f, &n);
      h |= propCollide(q, I.width * .46f, &n);
      if (!h) continue;
      c.p = c.p + V3{q.x - o.x, 0, q.z - o.z};
      const float v = c.v.x * n.x + c.v.z * n.z;
      if (v < 0) {
        c.v.x -= n.x * v * 1.25f, c.v.z -= n.z * v * 1.25f, c.speed = c.v.x * f.x + c.v.z * f.z;
        c.yaw = wrap(c.yaw + clampf((l.x * n.x + l.z * n.z) * k * v * .03f, -.12f, .12f));
        if (v < -5 && now - c.crashT > .3f) { c.crashT = now, hitCar(i, (-v - 4) * 2.6f, 0), puff(FX_SPARK, FP_SPARK, q - n * (I.width * .5f) + V3{0, .7f, 0}, n * 3, .4f, .2f, .3f, 1, 6); if (snd) snd->at(v < -11 ? SFX_CRASH : SFX_BUMP, c.p, clampf(-v / 14, .3f, 1.2f), rng.r(.9f, 1.1f)); if (v < -13) hurt(0, (-v - 12) * 2, 0, -1, n, .6f); noise(c.p, 80, 0, 5); }
      }
    }
  }
  // Otros coches
  for (int k = 0; k < nCars; ++k) {
    Vehicle& o = car_[k];
    if (k == i || o.state == Traffic::Free || (k < i && o.state == Traffic::Driven)) continue;
    const V3 d = o.p - c.p;
    const CarInfo& J = kCar[(int)o.kind];
    const float reach = (I.length + J.length) / 2;
    if (d.x * d.x + d.z * d.z > reach * reach || fabsf(d.y) > 2) continue;
    const V3 g = fwd(o.yaw);
    float best = 0;
    V3 n{0, 0, 0};
    for (float u : {.34f, -.34f}) for (float w : {.34f, -.34f}) {
      const V3 e = o.p + g * (J.length * w) - c.p - f * (I.length * u);
      const float m = (I.width + J.width) * .52f, q = sqrtf(e.x * e.x + e.z * e.z);
      if (q < m && m - q > best) best = m - q, n = V3{e.x, 0, e.z} * (1 / maxF2(q, .05f));
    }
    if (best <= 0) continue;
    const float a = J.mass / (I.mass + J.mass), rel = (c.v.x - o.v.x) * n.x + (c.v.z - o.v.z) * n.z;
    c.p = c.p - n * (best * a);
    if (o.state != Traffic::Cruise) o.p = o.p + n * (best * (1 - a)), city->collide(o.p, J.width * .5f, 1.3f);
    else turn_[k].dodge = clampf(turn_[k].dodge + best, -2, 3);
    if (rel > 0) {
      c.v = c.v - n * (rel * a * 1.2f), c.speed = c.v.x * f.x + c.v.z * f.z;
      if (o.state == Traffic::Cruise) o.speed = maxF2(0, o.speed - rel * .5f);
      if (rel > 4 && now - c.crashT > .3f) { c.crashT = o.crashT = now, hitCar(i, (rel - 3) * 2.2f * a, c.seat[0]), hitCar(k, (rel - 3) * 3.0f * (1 - a), c.seat[0]), o.bounceV = 1; puff(FX_SPARK, FP_SPARK, c.p + n * (I.width * .6f) + V3{0, .7f, 0}, {0, 2, 0}, .4f, .2f, .3f, 1, 6); if (snd) snd->at(rel > 10 ? SFX_CRASH : SFX_BUMP, c.p, clampf(rel / 13, .3f, 1.2f), rng.r(.88f, 1.1f)); noise(c.p, 80, c.seat[0], 5); }
    }
  }
  // Personas
  for (int k = 0; k < nNear; ++k) {
    const int w = near_[k];
    Actor& a = a_[w];
    if (!a.alive || a.car >= 0 || fabsf(a.p.y - c.p.y) > 1.6f) continue;
    const V3 d = a.p - c.p;
    const float x = d.x * l.x + d.z * l.z, z = d.x * f.x + d.z * f.z, hw = I.width / 2 + .3f, hl = I.length / 2 + .3f;
    if (fabsf(x) > hw || fabsf(z) > hl) continue;
    const float px = hw - fabsf(x), pz = hl - fabsf(z), sp = fabsf(c.speed);
    const V3 out = px < pz ? l * (x > 0 ? px : -px) : f * (z > 0 ? pz : -pz);
    a.p = a.p + out;
    city->collide(a.p, kBody, 1.7f);
    if (sp > 4.5f && now - a.hurtT > .6f) { a.v = c.v * .8f + V3{0, 0, 0}, hurt(w, (sp - 3) * 4.2f, 0, c.seat[0], norm(c.v), .4f); if (snd) snd->at(SFX_THUD, a.p, 1); c.speed *= .85f, c.v = c.v * .85f; }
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
  if (!followLane(c, dt, near)) {  // ha llegado: aparca y bajan
    c.speed = 0;
    const int s = a_[d].squad;
    for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) { const int w = c.seat[k]; leaveCar(w); a_[w].act = Act::Regroup; }
    if (s >= 0) sq_[s].car = -1, sq_[s].planT = -1e3f;
    c.state = Traffic::Parked;
  } else if (c.state == Traffic::Driven && near && a_[d].hurtT > now - 1 && rng.f() < dt * 2) {  // les disparan: a veces paran y se bajan
    const int s = a_[d].squad;
    for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) leaveCar(c.seat[k]);
    if (s >= 0) sq_[s].car = -1;
  }
}
// La ciudad tiene cuatro kilometros cuadrados y novecientas personas: para que la calle este viva, los vecinos
// que andan muy lejos toman el metro y salen por una calle cercana que no se ve. Son los mismos, con su memoria.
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
  if (stats.crowd < (int)(64 * share))
    for (int k = 0; k < 30; ++k) {
      const int i = 1 + rng.i(std::max(1, nActors - 1));
      const Actor& a = a_[i];
      if (!a.alive || a.role != Role::Civilian || a.car >= 0 || a.squad < 0 || sq_[a.squad].lead != i || dist2(a.p, f) < 420 * 420) continue;
      if (!street(50, 160, s, e)) break;
      const Edge& E = city->edge_[e];
      const int side = rng.f() < .5f ? 1 : -1;
      for (int m = 0; m < sq_[a.squad].n; ++m) if (Actor& q = a_[sq_[a.squad].m[m]]; q.alive && q.car < 0) emerge(q, e, clampf(s + (float)m * 1.3f, 0, E.len), side);
      break;
    }
  if (stats.traffic < (int)(13 * share))
    for (int k = 0; k < 20; ++k) {
      const int i = rng.i(std::max(1, nCars));
      Vehicle& c = car_[i];
      if (c.state != Traffic::Cruise || dist2(c.p, f) < 420 * 420) continue;
      if (!street(120, 290, s, e)) break;
      const Edge& E = city->edge_[e];
      bool busy = false;
      const int8_t dir = rng.f() < .5f ? 1 : -1;
      float turn;
      const V3 p = lanePoint(E, s, dir, laneOffset(E, 0), &turn);
      for (int q = 0; q < nCars; ++q) busy |= q != i && car_[q].state != Traffic::Free && dist2(car_[q].p, p) < 144;
      if (busy) break;
      turn_[i].on = 0, c.edge = (int16_t)e, c.dir = dir, c.node = dir > 0 ? E.b : E.a, c.lane = 0, c.s = s, c.speed = 7;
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
      drive(c, gas, st, pad.is(Action::Jump), dt);
      if (pad.hit(Action::Lights)) c.lights = !c.lights;
      if (pad.hit(Action::Horn)) { if (snd) snd->at(kCar[(int)c.kind].engine == 2 ? SFX_HORN_BIG : SFX_HORN, c.p, .9f); noise(c.p, 70, 0, 2); }
      if (c.kind == Car::Patrol && pad.hit(Action::Lights)) c.siren = !c.siren;
      carBump(i), settle(c, dt);
      if ((tick_ & 15) == 0 && fabsf(c.speed) > 3) noise(c.p, 45, 0, 2);
      if (c.slip > 3 && fabsf(c.speed) > 5 && rng.f() < dt * 24) { const V3 f = fwd(c.yaw); puff(FX_SMOKE, FP_SMOKE, c.p - f * 1.4f + V3{rng.r(-.8f, .8f), .1f, rng.r(-.8f, .8f)}, {0, .5f, 0}, .8f, .3f, 1.1f, .6f); }
    } else if (c.state == Traffic::Cruise || c.state == Traffic::Driven) {
      ++stats.drivers, jam += c.state == Traffic::Cruise && d2 < 300 * 300;
      if (near) traffic(i, dt, true), settle(c, dt);
      else if ((i + (int)tick_) % 6 == 0) traffic(i, dt * 6, false);
      if (near && fabsf(c.speed) > 3) carBump(i);
    } else {  // aparcado o abandonado: rueda hasta pararse
      if (fabsf(c.speed) > .1f || c.v.x * c.v.x + c.v.z * c.v.z > .05f) { drive(c, 0, 0, true, dt); if (near) { V3 q = c.p; if (city->collide(q, kCar[(int)c.kind].width * .5f, 1.3f)) c.p.x = q.x, c.p.z = q.z, c.v = {}, c.speed = 0; settle(c, dt); } }
      else if (near && ((i + (int)tick_) & 15) == 0) settle(c, dt * 16);
    }
    // Los ocupantes van con el coche
    for (int k = 0; k < 4; ++k) if (c.seat[k] >= 0) { Actor& a = a_[c.seat[k]]; if (a.car != i) c.seat[k] = -1; else a.p = c.p, a.yaw = c.yaw; }
  }
  stats.traffic = jam;
}
}  // namespace nr
