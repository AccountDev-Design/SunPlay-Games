#include "game/vehicles/boarding.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace gp4 {
const CarDims& Vehicles::dims(ModelKind k) {
  if (k.model < kModels) return catalogue.card[k.model].dims;
  static CarDims d[(int)CarKind::Count];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < (int)CarKind::Count; ++i) d[i] = carDims((CarKind)i);
    ready = true;
  }
  return d[(int)k.k];
}
float Vehicle::rpm() const {
  const CarTune& t = carTune(kind);
  const float s = fabsf(speed()), top = t.vmax / 5;  // cinco marchas
  const int g = std::min(4, (int)(s / top));
  const float lo = g ? g * top * .62f : 0, r = (s - lo) / ((g + 1) * top - lo);
  return clampf(.14f + .8f * r + .1f * fabsf(throttle), .12f, 1);
}
bool Vehicles::begin(const WorldData* w, const Collision* c, const Assets* common) {
  static const char* const N[(int)CarKind::Count] = {"sedan", "hatch", "suv", "pickup", "taxi", "sport", "police", "van", "ambulance", "bus", "truck", "moto"};
  w_ = w, c_ = c;
  for (int i = 0; i < (int)CarKind::Count; ++i) {
    char s[24];
    snprintf(s, sizeof s, "sh_%s", N[i]);
    set_[i] = common->find(N[i]), shadow_[i] = common->find(s);
    if (!set_[i] || !shadow_[i]) return false;
    const vi::Extra& x = *(const vi::Extra*)common->extra();
    for (int k = 0; k < vi::kPaints; ++k) paintRc_[i][k] = {set_[i]->info->paint[0], x.paint[k]};
  }
  wheel_ = common->find("wheel"), kit_ = common->find("motokit");
  clear();
  return wheel_ && kit_;
}
void Vehicles::clear() {
  for (int i = 0; i < kMax; ++i) remove(i);
}
int Vehicles::spawn(ModelKind k, int paint, V3 p, float yaw, CarMode m) {
  for (int i = 0; i < kMax; ++i)
    if (v_[i].mode == CarMode::None) {
      v_[i] = Vehicle{};
      v_[i].mode = m, v_[i].kind = k, v_[i].p = p, v_[i].yaw = yaw;
      v_[i].paint = (uint8_t)(paint & (vi::kPaints - 1));
      GroundHit h;
      if (c_->ground(p.x, p.z, p.y + 2, h)) v_[i].p.y = h.y, v_[i].n = h.n, v_[i].mat = h.mat;
      return i;
    }
  return -1;
}
void Vehicles::remove(int i) {
  Vehicle& c = v_[i];
  if (c.fleet >= 0 && fleet.car && fleet.car[c.fleet].st == Fleet::St::Active && fleet.car[c.fleet].slot == i) {
    if (c.health <= 0 || c.flooded) fleet.wreck(c.fleet);
    else {
      fleet.leave(c.fleet, c.p, c.yaw, c.health, c.fuel, c.paint);
      float lat;  // en mitad de la calzada estorbaria: la grua lo devuelve a su plaza
      const int e = w_->nearestEdge(c.p.x, c.p.z, 14, nullptr, &lat, c.p.y);
      if (e >= 0 && fabsf(lat) < w_->edge[e].hw - 1.9f) fleet.home(c.fleet);
    }
  }
  c = Vehicle{};
}
int Vehicles::bring(int id, V3 p, float yaw, CarMode m) {
  const Fleet::Car& f = fleet.car[id];
  const int i = spawn(fleet.kind(id), f.paint, p, yaw, m);
  if (i < 0) return -1;
  v_[i].fleet = (int16_t)id, v_[i].health = f.health, v_[i].fuel = (float)f.fuel / 255, v_[i].used = f.used;
  fleet.activate(id, i);
  return i;
}
bool Vehicles::parkedNear(V3 p, float r) const {
  for (int k = 0; k < fleet.nnear; ++k) {
    const Fleet::Car& f = fleet.car[fleet.near[k]];
    if ((f.st == Fleet::St::Parked || f.st == Fleet::St::Left) && (f.x - p.x) * (f.x - p.x) + (f.z - p.z) * (f.z - p.z) < r * r && fabsf(f.y - p.y) < 3) return true;
  }
  return false;
}
bool Vehicles::clearSpot(V3 p, float r, int except) const {
  for (int i = 0; i < kMax; ++i) {
    if (v_[i].mode == CarMode::None || i == except) continue;
    const V3 d = v_[i].p - p;
    const float R = r + dims(v_[i].kind).length * .5f;
    if (d.x * d.x + d.z * d.z < R * R && fabsf(d.y) < 4) return false;
  }
  return true;
}
V3 Vehicles::door(int i) const {  // donde se pone quien va a abrir la del conductor
  const Vehicle& c = v_[i];
  const Cabin s = cabin(c, 0);
  return c.frame().point({s.side * s.stand.x, 0, s.stand.z});
}
V3 Vehicles::around(int i, V3 from, V3 to) const {
  const Vehicle& c = v_[i];
  const CarDims& D = dims(c.kind);
  const V3 f = c.fwd(), s = c.side(), a = from - c.p, b = to - c.p;
  const float hx = D.width * .5f + .34f, hz = D.length * .5f + .36f;
  struct P { float x, z; } p{a.x * s.x + a.z * s.z, a.x * f.x + a.z * f.z}, q{b.x * s.x + b.z * s.z, b.x * f.x + b.z * f.z};
  const float wx = fminf(hx - .24f, fmaxf(fabsf(q.x) - .04f, .1f));  // margen: la carroceria; el destino queda siempre fuera
  auto cuts = [&](P m, P n) {  // el tramo atraviesa el coche?
    float t0 = 0, t1 = 1;
    for (int k = 0; k < 2; ++k) {
      const float o = k ? m.z : m.x, d = (k ? n.z : n.x) - o, h = k ? hz - .24f : wx;
      if (fabsf(d) < 1e-5f) { if (fabsf(o) > h) return false; continue; }
      const float u = (-h - o) / d, v = (h - o) / d;
      t0 = fmaxf(t0, fminf(u, v)), t1 = fminf(t1, fmaxf(u, v));
    }
    return t0 < t1 - .01f;
  };
  if (!cuts(p, q)) return to;
  float best = 1e9f;
  P w = q;
  for (int k = 0; k < 4; ++k) {
    const P e{(k & 1 ? 1.f : -1.f) * hx, (k & 2 ? 1.f : -1.f) * hz};
    const float d0 = sqrtf((e.x - p.x) * (e.x - p.x) + (e.z - p.z) * (e.z - p.z)), d1 = sqrtf((e.x - q.x) * (e.x - q.x) + (e.z - q.z) * (e.z - q.z));
    const float cost = d0 + d1 + (cuts(e, q) ? D.width + 1.f : 0) + (cuts(p, e) ? 40 : 0) + (d0 < .16f ? 90 : 0);
    if (cost < best) best = cost, w = e;
  }
  return {c.p.x + s.x * w.x + f.x * w.z, from.y, c.p.z + s.z * w.x + f.z * w.z};
}
V3 Vehicles::seatAt(ModelKind k) {
  const CarDims& d = dims(k);
  switch (k) {
    case CarKind::Moto: return {0, .06f, -.2f};
    case CarKind::Van: case CarKind::Ambulance: return {.48f, .45f, d.frontZ - .55f};
    case CarKind::Bus: return {.7f, .75f, d.frontZ + .9f};
    case CarKind::Truck: return {.55f, .85f, d.frontZ - .1f};
    case CarKind::Suv: case CarKind::Pickup: return {.42f, fminf(.32f, d.height - 1.35f), .15f};  // que la cabeza quepa bajo el techo
    case CarKind::Sport: return {.38f, fminf(-.02f, d.height - 1.35f), -.25f};
    default: return {.38f, fminf(.10f, d.height - 1.35f), -.1f};
  }
}
V3 Vehicles::seat(int i, M4* m, int which) const {
  const Vehicle& c = v_[i];
  V3 o = seatAt(c.kind);
  if (which && c.kind == CarKind::Moto) o.z = -.62f + .12f;
  else if (which) {
    if (which & 1) o.x = -o.x;
    if (which >= 2) o.z = fmaxf((float)catalogue.doors(c.kind).zd * .001f + .30f, -.95f);
  }
  const M4 f = c.frame() * translate({0, c.bodyY, 0}) * rotX(c.bodyPitch) * rotZ(c.bodyRoll + c.lean) * translate(o);
  if (m) *m = f;
  return f.pos();
}

// ---- Fisica ------------------------------------------------------------------------------
// Modelo de bicicleta con limite de adherencia: el coche gira segun el volante mientras
// las ruedas agarran; por encima, desliza. Freno de mano = cola suelta.
void Vehicles::physics(Vehicle& c, float dt, float gripK) {
  const CarTune& T = carTune(c.kind);
  const CarDims& D = dims(c.kind);
  const float base = D.frontZ - D.rearZ;
  V3 f = c.fwd(), s = c.side();
  // Contacto de las cuatro ruedas con el suelo
  float h[4], avg = 0;
  int found = 0;
  GroundHit g;
  for (int i = 0; i < 4; ++i) {
    const float lx = (i & 1 ? -1.f : 1.f) * D.wheelX, lz = i < 2 ? D.frontZ : D.rearZ;
    const V3 q = c.p + s * lx + f * lz;
    if (c_->ground(q.x, q.z, c.p.y + 1.1f, g)) h[i] = g.y, ++found, c.mat = g.mat;
    else h[i] = c.p.y;
    avg += h[i] * .25f;
  }
  if (!found) {  // sector aun sin cargar o fuera del mapa: se frena sobre su altura
    c.v = c.v * (1 - fminf(1, dt * 3));
    c.p = c.p + V3{c.v.x, 0, c.v.z} * dt;
    return;
  }
  const float vf = c.v.x * f.x + c.v.z * f.z, av = fabsf(vf);
  const bool soft = c.mat == GM_GRASS || c.mat == GM_SAND || c.mat == GM_FIELD || c.mat == GM_FOREST || c.mat == GM_DIRT || c.mat == GM_ROCK;
  const bool offroad = c.kind == CarKind::Suv || c.kind == CarKind::Pickup;
  const float mu = T.grip * gripK * (soft ? (offroad ? .82f : .62f) : 1);
  float ax = 0;
  if (!c.air) {
    const bool dead = c.dead() || c.fuel <= 0 || c.flooded;
    const float th = dead ? 0 : c.throttle;
    // Potencia: a baja velocidad manda el agarre, a alta la resistencia del aire.
    if (th > 0) ax += vf < -.5f ? T.brake * .8f * th : T.accel * th * clampf(1.18f - av / (T.vmax * (c.tuned ? 1.07f : 1)) * 1.1f, 0, 1) * (c.health < 40 ? .62f : c.tuned ? 1.2f : 1);
    if (th < 0) ax += vf > .5f ? T.brake * .85f * th : T.accel * .55f * th * clampf(1 - av / 9, 0, 1);
    ax = clampf(ax, -mu * 9.8f, mu * 9.8f);
    const float roll = (soft ? .9f : .18f) + (th == 0 ? .55f : 0) + vf * vf * .00045f * (T.accel / 4);
    const float stop = fminf(av / dt, roll + T.brake * c.brake * fminf(mu, 1.f) + (c.handbrake ? 4.5f * mu : 0));
    ax -= vf > 0 ? stop : -stop;
    // Pendiente: la gravedad empuja cuesta abajo, salvo parado con freno.
    const float slope = -(c.n.x * f.x + c.n.z * f.z) * 9.8f;
    if (av > .3f || (th != 0) || fabsf(slope) > 4.5f) ax -= slope;
  }
  // Direccion: menos angulo cuanto mas rapido
  const float lim = T.steer / (1 + av * av * .0052f / T.grip), ang = c.steer * lim + (c.health < 40 && av > 3 ? (c.driver & 1 ? .02f : -.02f) : 0);  // muy danado: tira hacia un lado
  float want = vf * tanf(ang) / base;
  const float maxYaw = av > 1 ? mu * 9.8f * 1.12f / av : 9;
  const float over = fabsf(want) / maxYaw;
  want = clampf(want, -maxYaw, maxYaw);
  if (c.air) want = c.yawRate;
  if (c.handbrake && av > 4) want *= 1.75f;
  const float loose = c.handbrake ? 3.2f : 9.f;
  c.yawRate += (want - c.yawRate) * fminf(1, dt * loose);
  if (av < .2f && fabsf(c.yawRate) < .3f && !c.air) c.yawRate *= 1 - fminf(1, dt * 10);
  c.yaw += c.yawRate * dt;
  if (c.yaw > PI) c.yaw -= 2 * PI;
  if (c.yaw < -PI) c.yaw += 2 * PI;
  // Agarre lateral: la velocidad sigue al coche solo hasta donde da el neumatico; el resto, derrapa
  V3 nv = c.v + f * (ax * dt);
  f = c.fwd(), s = c.side();
  float ns = nv.x * s.x + nv.z * s.z;
  if (!c.air) {
    const float lat = mu * 9.8f * (c.handbrake ? .42f : 1.2f) * dt;
    const float fix = clampf(-ns, -lat, lat);
    nv = nv + s * fix;
    ns += fix;
  }
  c.slip = c.air ? 0 : clampf((fabsf(ns) - .6f) * .25f + (over > 1 && av > 8 ? (over - 1) * .5f : 0) + (c.brake > .8f && av > 9 ? .25f : 0) + (c.handbrake && av > 3 ? .4f : 0), 0, 1);
  c.v = nv;
  if (av < .15f && c.throttle == 0 && fabsf(ns) < .15f && !c.air) c.v = {0, 0, 0};
  c.p.x += c.v.x * dt, c.p.z += c.v.z * dt;
  // Altura
  const float slopeV = -(c.n.x * c.v.x + c.n.z * c.v.z) / fmaxf(c.n.y, .3f);
  float vy = (c.air ? c.vy : slopeV) - 9.8f * dt;
  const float y = c.p.y + vy * dt;
  if (y <= avg + .03f) {
    if (c.air && vy < -4) {
      c.vY -= fminf(-vy, 12) * .16f;
      c.impact = fmaxf(c.impact, -vy - 5);
    }
    c.air = false;
    c.p.y += clampf(avg - c.p.y, -dt * 14, dt * 9);
    if (avg - c.p.y > .5f) c.p.y = avg - .5f;
  } else {
    c.air = y > avg + .12f;
    c.p.y = y;
  }
  c.vy = vy;
  const V3 a = V3{0, h[0] - h[2] + h[1] - h[3], 0} * .5f + f * base, b = s * (2 * D.wheelX) + V3{0, (h[0] - h[1] + h[2] - h[3]) * .5f, 0};
  V3 n = norm(cross(a, b));
  if (n.y < 0) n = n * -1.f;
  if (!c.air) c.n = norm(lerp(c.n, n, fminf(1, dt * 12)));
  // Suspension: muelle amortiguado que cabecea al frenar y balancea en curva
  const float k = 85 / T.soft, dmp = 11;
  const float tp = clampf(-ax * .0068f * T.soft, -.09f, .09f), tr = c.kind == CarKind::Moto ? 0 : clampf(c.yawRate * vf * .0075f * T.soft, -.13f, .13f);
  c.vPitch += ((tp - c.bodyPitch) * k - c.vPitch * dmp) * dt, c.bodyPitch += c.vPitch * dt;
  c.vRoll += ((tr - c.bodyRoll) * k - c.vRoll * dmp) * dt, c.bodyRoll += c.vRoll * dt;
  c.vY += (-c.bodyY * k - c.vY * dmp) * dt, c.bodyY = clampf(c.bodyY + c.vY * dt, -.12f, .12f);
  if (soft && av > 3) c.vY += sinF(c.spin * .9f) * .012f * fminf(av, 20);
  c.lean = c.kind == CarKind::Moto ? mix(c.lean, clampf(-c.yawRate * vf / 9.8f, -.75f, .75f), fminf(1, dt * 6)) : 0;
  for (int i = 0; i < 4; ++i) {
    const float lx = (i & 1 ? -1.f : 1.f) * D.wheelX, lz = i < 2 ? D.frontZ : D.rearZ;
    const float plane = c.p.y - (c.n.x * (s.x * lx + f.x * lz) + c.n.z * (s.z * lx + f.z * lz)) / c.n.y;
    c.wheelY[i] = mix(c.wheelY[i], c.air ? -.08f : clampf(h[i] - plane, -.10f, .10f), fminf(1, dt * 20));
  }
}
void Vehicles::walls(int i, float dt) {
  Vehicle& c = v_[i];
  const CarDims& D = dims(c.kind);
  const float r = D.width * .5f, reach = D.length * .5f - r;
  const int n = D.length > 7 ? 5 : 3;
  for (int k = 0; k < n; ++k) {
    const float o = n == 1 ? 0 : reach * (1 - 2.f * k / (n - 1));
    V3 q = c.p + c.fwd() * o;
    V3 nn;
    const V3 before = q;
    if (!c_->push(q, r * .96f, D.height, &nn)) continue;
    c.p.x += q.x - before.x, c.p.z += q.z - before.z;
    const float vn = c.v.x * nn.x + c.v.z * nn.z;
    if (vn < 0) {
      if (-vn > 1.2f && nhits < 8) hits[nhits++] = {i, -1, q, -vn};
      c.impact = fmaxf(c.impact, -vn);
      c.v = c.v - nn * (vn * 1.18f);  // rebote corto
      c.v = c.v * (1 - fminf(.5f, dt * 2.5f));
      // El choque en una esquina hace girar el coche
      const V3 f = c.fwd();
      c.yawRate += (f.z * nn.x - f.x * nn.z) * o * -vn * .09f / fmaxf(D.length * .25f, 1);
      c.yawRate = clampf(c.yawRate, -3, 3);
    }
  }
}
bool obbHit(V3 pa, float ya, float la, float wa, V3 pb, float yb, float lb, float wb, V3& n, float& depth, V3& at) {
  const V3 ax[4] = {{sinF(ya), 0, cosF(ya)}, {cosF(ya), 0, -sinF(ya)}, {sinF(yb), 0, cosF(yb)}, {cosF(yb), 0, -sinF(yb)}};
  const float dx = pa.x - pb.x, dz = pa.z - pb.z;
  depth = 1e9f;
  for (int i = 0; i < 4; ++i) {
    auto ext = [&](const V3& f, const V3& s, float l, float w) { return fabsf(f.x * ax[i].x + f.z * ax[i].z) * l * .5f + fabsf(s.x * ax[i].x + s.z * ax[i].z) * w * .5f; };
    const float d = dx * ax[i].x + dz * ax[i].z, o = ext(ax[0], ax[1], la, wa) + ext(ax[2], ax[3], lb, wb) - fabsf(d);
    if (o <= 0) return false;
    if (o < depth) depth = o, n = ax[i] * (d < 0 ? -1.f : 1.f);
  }
  // Punto de contacto: el de cada caja que mas penetra en la otra, promediado
  auto support = [](V3 p, const V3& f, const V3& s, float l, float w, V3 d) {
    return p + f * ((f.x * d.x + f.z * d.z) > .05f ? l * .5f : (f.x * d.x + f.z * d.z) < -.05f ? -l * .5f : 0) + s * ((s.x * d.x + s.z * d.z) > .05f ? w * .5f : (s.x * d.x + s.z * d.z) < -.05f ? -w * .5f : 0);
  };
  at = (support(pa, ax[0], ax[1], la, wa, n * -1.f) + support(pb, ax[2], ax[3], lb, wb, n)) * .5f;
  return true;
}
bool Vehicles::collide(int i, int j) {
  Vehicle &a = v_[i], &b = v_[j];
  const CarDims &da = dims(a.kind), &db = dims(b.kind);
  const float dx = a.p.x - b.p.x, dz = a.p.z - b.p.z, R = (da.length + db.length) * .5f + .5f;
  if (dx * dx + dz * dz > R * R || fabsf(a.p.y - b.p.y) > 2.6f) return false;
  V3 n, at;
  float dep;
  if (!obbHit(a.p, a.yaw, da.length, da.width, b.p, b.yaw, db.length, db.width, n, dep, at)) return false;
  const float ma = carTune(a.kind).mass, mb = carTune(b.kind).mass, ia = 1 / ma, ib = 1 / mb, sum = ia + ib;
  const V3 ra = at - a.p, rb = at - b.p;
  auto vel = [](const Vehicle& c, V3 r) { return V3{c.v.x + c.yawRate * r.z, 0, c.v.z - c.yawRate * r.x}; };
  const V3 rel = vel(a, ra) - vel(b, rb);
  const float vn = rel.x * n.x + rel.z * n.z;
  a.p = a.p + n * (dep * ia / sum), b.p = b.p - n * (dep * ib / sum);
  auto wake = [](Vehicle& c) {
    if (c.mode == CarMode::Rail || c.mode == CarMode::Parked) c.mode = CarMode::Loose, c.still = 0;
  };
  wake(a), wake(b);
  if (vn >= 0) return true;
  const float Ia = ma * (da.length * da.length + da.width * da.width) / 12, Ib = mb * (db.length * db.length + db.width * db.width) / 12;
  const float ca = ra.z * n.x - ra.x * n.z, cb = rb.z * n.x - rb.x * n.z;
  const float J = -1.22f * vn / (sum + ca * ca / Ia + cb * cb / Ib);
  a.v = a.v + n * (J * ia), b.v = b.v - n * (J * ib);
  a.yawRate = clampf(a.yawRate + ca * J / Ia, -4, 4), b.yawRate = clampf(b.yawRate - cb * J / Ib, -4, 4);
  a.impact = fmaxf(a.impact, J * ia), b.impact = fmaxf(b.impact, J * ib);
  if (-vn > 1 && nhits < 8) hits[nhits++] = {i, j, at, -vn};
  return true;
}
void Vehicles::step(float dt, V3 focus, float grip) {
  nhits = ncue = 0;
  fleet.look(focus);
  for (int i = 0; i < kMax; ++i) {  // una puerta que nadie sujeta se cierra sola, y antes si el coche arranca
    Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    uint8_t open = 0;
    for (int k = 0; k < 4; ++k) {
      if (!(c.held >> k & 1) && c.door[k] > 0) c.door[k] = fmaxf(0, c.door[k] - dt * (.55f + 2.4f * (1 - c.door[k])) * (fabsf(c.speed()) > 2 ? 1.7f : 1));  // arranca despacio y acaba de golpe
      open |= (uint8_t)((c.door[k] > .02f) << k);
    }
    if (open != c.ajar && ncue < 6) cue[ncue++] = {c.p, (open & c.ajar) == open};
    c.ajar = open, c.held = 0;
  }
  // Un aparcado del parque despierta cuando algo en movimiento lo toca.
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if ((c.mode != CarMode::Player && c.mode != CarMode::Loose) || c.v.x * c.v.x + c.v.z * c.v.z < .04f) continue;
    const CarDims& d = dims(c.kind);
    for (int k = 0; k < fleet.nnear; ++k) {
      const int id = fleet.near[k];
      const Fleet::Car& P = fleet.car[id];
      const float ex = P.x - c.p.x, ez = P.z - c.p.z;
      if (ex * ex + ez * ez > 110 || fabsf(P.y - c.p.y) > 3 || P.st == Fleet::St::Active) continue;
      const CarDims& e = dims(fleet.kind(id));
      V3 n, at;
      float dep;
      if (obbHit(c.p, c.yaw, d.length + .3f, d.width + .2f, {P.x, P.y, P.z}, P.yaw, e.length, e.width, n, dep, at)) bring(id, {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
    }
  }
  int nfull = 0;  // fisica completa: el del jugador y los ocho sueltos mas cercanos; los demas, un paso por imagen
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if (c.mode != CarMode::Loose && c.mode != CarMode::Player) continue;
    const V3 d = c.p - focus;
    if (d.x * d.x + d.z * d.z > 260 * 260) continue;
    const int n = dt > .02f && (c.mode == CarMode::Player || ++nfull <= full) ? fine : 1;
    for (int k = 0; k < n; ++k) {
      physics(c, dt / n, grip);
      walls(i, dt / n);
    }
    c.spin = fmodf(c.spin + c.speed() * dt / dims(c.kind).wheelR, 2 * PI);
    c.still = c.v.x * c.v.x + c.v.z * c.v.z < .05f ? c.still + dt : 0;
    if (c_->water(c.p.x, c.p.z, c.p.y)) c.flooded = true;
  }
  for (int i = 0; i < kMax; ++i) {
    if (v_[i].mode == CarMode::None) continue;
    for (int j = i + 1; j < kMax; ++j) {
      if (v_[j].mode == CarMode::None) continue;
      const bool fa = v_[i].mode == CarMode::Loose || v_[i].mode == CarMode::Player, fb = v_[j].mode == CarMode::Loose || v_[j].mode == CarMode::Player;
      if (fa || fb) collide(i, j);  // entre dos de carril manda el trafico, no la fisica
    }
  }
}
int Vehicles::nearest(V3 p, float maxD) const {
  int best = -1;
  float bd = maxD;
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if (c.mode == CarMode::None || c.flooded || fabsf(c.p.y - p.y) > 2) continue;
    const CarDims& d = dims(c.kind);
    const float dx = p.x - c.p.x, dz = p.z - c.p.z, a = fmaxf(fabsf(dx * sinF(c.yaw) + dz * cosF(c.yaw)) - d.length / 2, 0), b = fmaxf(fabsf(dx * cosF(c.yaw) - dz * sinF(c.yaw)) - d.width / 2, 0);
    float q = sqrtf(a * a + b * b);
    if (q < maxD && c.mission) q -= maxD;       // entre dos pegados, el de la mision
    if (q < bd) bd = q, best = i;
  }
  return best;
}
bool Vehicles::pushParked(V3& p, float half, V3* v) const {
  bool hit = false;
  for (int k = 0; k < fleet.nnear; ++k) {
    const int id = fleet.near[k];
    const Fleet::Car& P = fleet.car[id];
    const float dx = P.x - p.x, dz = P.z - p.z;
    if (dx * dx + dz * dz > 40 || fabsf(P.y - p.y) > 2.2f || P.st == Fleet::St::Active) continue;
    const CarDims& D = dims(fleet.kind(id));
    V3 n, at;
    float dep;
    if (!obbHit(p, P.yaw, half * 2, half * 2, {P.x, P.y, P.z}, P.yaw, D.length, D.width, n, dep, at)) continue;
    p = p + n * dep;
    hit = true;
    if (v) {
      const float r = v->x * n.x + v->z * n.z;
      if (r < 0) *v = *v - n * r;
    }
  }
  return hit;
}
int Vehicles::takeParked(V3 p, float maxD) {
  int best = -1;
  float bd = maxD + 1;
  for (int k = 0; k < fleet.nnear; ++k) {
    const int id = fleet.near[k];
    const Fleet::Car& P = fleet.car[id];
    if (P.st == Fleet::St::Active || fabsf(P.y - p.y) > 2.2f) continue;
    const CarDims& D = dims(fleet.kind(id));
    const float dx = p.x - P.x, dz = p.z - P.z, a = fmaxf(fabsf(dx * sinF(P.yaw) + dz * cosF(P.yaw)) - D.length / 2, 0), b = fmaxf(fabsf(dx * cosF(P.yaw) - dz * sinF(P.yaw)) - D.width / 2, 0), d = sqrtf(a * a + b * b) + 1;
    if (d < bd) bd = d, best = id;
  }
  if (best < 0) return -1;
  const Fleet::Car& P = fleet.car[best];
  return bring(best, {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
}
void Vehicles::updateParked(V3 focus) {
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if ((c.mode != CarMode::Loose && c.mode != CarMode::Parked) || c.owned || c.mission || c.driver) continue;
    const V3 d = c.p - focus;
    if (d.x * d.x + d.z * d.z > (c.still > 6 || c.mode == CarMode::Parked ? 120.f * 120 : 190.f * 190)) remove(i);
  }
}

// ---- Dibujo ------------------------------------------------------------------------------
const M4* Vehicles::doorBones(const Vehicle& c) {  // giro de cada puerta sobre su bisagra; nulo si estan todas cerradas
  if (c.door[0] + c.door[1] + c.door[2] + c.door[3] <= .001f || nhinge_ >= 6) return nullptr;
  M4* b = hinge_[nhinge_++];
  for (int i = 0; i < 16; ++i) b[i] = M4{};
  const DoorCard& d = catalogue.doors(c.kind);
  for (int k = 0; k < 4; ++k) {
    if (c.door[k] <= 0) continue;
    if (c.kind == CarKind::Bus) {  // corredera: se despega un poco y se desliza hacia atras por su carril
      const float o = c.door[k];
      b[1 + k] = translate({-.05f * smooth(0, .25f, o), 0, -1.14f * smooth(.08f, 1, o)});
      continue;
    }
    const V3 h{(k & 1 ? -1.f : 1.f) * (float)d.hx * .001f, 0, (float)(k < 2 ? d.za : d.zc) * .001f};
    b[1 + k] = translate(h) * rotY((k & 1 ? 1.f : -1.f) * 1.10f * c.door[k]) * translate(h * -1.f);
  }
  return b;
}
void Vehicles::drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player) {
  const CarDims& D = dims(c.kind);
  // Los de servicio tienen el generico siempre en memoria; de cerca, el suyo, con puertas
  const ObjSet* own = c.kind.model < kModels ? w.stream().car(c.kind.model) : d < 42 ? w.stream().car(kModels + (int)c.kind.k) : nullptr;
  const ObjSet& set = own ? *own : *set_[(int)c.kind];  // mientras llega su modelo de la unidad, el generico de su clase
  // Danos simplificados: la carroceria se vence hacia un lado, se funde un faro y sale humo.
  const float hurt = c.kind == CarKind::Moto ? 0 : clampf((62 - c.health) / 62, 0, 1);
  const M4 F = c.frame(), B = F * translate({0, c.bodyY - .05f * hurt, 0}) * rotX(c.bodyPitch + .022f * hurt) * rotZ(c.bodyRoll + c.lean + (c.driver & 1 ? .030f : -.030f) * hurt);
  const int boost = w.lampBoost(c.p);
  const bool burnt = c.health <= 0;
  const M4 K = own || c.kind.model >= kModels ? B : B * scale({D.width / dims(CarKind(c.kind)).width, D.height / dims(CarKind(c.kind)).height, D.length / dims(CarKind(c.kind)).length});
  const M4* hinge = d < 34 && set.levels > 2 ? doorBones(c) : nullptr;
  g.draw(hinge ? *set.lod[0] : set.pick(d / w.lod()), K, hinge, false, &paintRc_[(int)c.kind][burnt ? 4 : c.paint & 15], burnt || ownPaint(c.kind) ? 1 : 0, burnt ? 0 : boost);
  if (c.police && c.kind == CarKind::Moto) g.draw(kit_->pick(d / w.lod()), B, nullptr, false, nullptr, 0, boost);
  if (d < 60) w.shadow(g, *shadow_[(int)c.kind], c.p, c.n, c.yaw, D.length / dims(CarKind(c.kind)).length);
  if (d < 70) {
    const bool moto = c.kind == CarKind::Moto;
    const float steer = c.steer * carTune(c.kind).steer / (1 + c.speed() * c.speed() * .0052f);
    for (int i = 0; i < (moto ? 2 : 4); ++i) {
      const bool left = !(i & 1) || moto, front = moto ? i == 0 : i < 2;
      const float k = D.wheelR / .34f;
      M4 m = moto ? B * translate({0, D.wheelR, front ? D.frontZ : D.rearZ}) : F * translate({left ? D.wheelX : -D.wheelX, D.wheelR + c.wheelY[i], front ? D.frontZ : D.rearZ});
      if (front) m = m * rotY(steer);
      m = m * rotX(left ? c.spin : c.spin);
      if (!left) m = m * rotY(PI);
      if (moto) g.draw(wheel_->pick(d / w.lod()), m * rotY(PI) * scale({.5f, D.wheelR, D.wheelR}), nullptr, false, nullptr, 0, boost);  // se ve por los dos lados
      m = m * scale({moto ? .5f : k, D.wheelR, D.wheelR});  // la rueda esta modelada con radio 1
      g.draw(wheel_->pick(d / w.lod()), m, nullptr, false, nullptr, 0, boost);
    }
  }
  // Luces
  const float night = w.night(), h = D.wheelR + .32f, hl = D.length / 2, hw = c.kind == CarKind::Moto ? 0 : D.width * .36f;
  if (d < 220) {
    const float base = c.kind == CarKind::Truck || c.kind == CarKind::Bus ? .15f : 0;
    for (int s = 0; s < (hw > 0 ? 2 : 1); ++s) {
      const float x = s ? -hw : hw;
      if (hurt > .35f && s == (c.driver & 1) && hw > 0) continue;  // foco roto
      if (c.lights & CL_HEAD && night > .15f) {
        w.halo(B.point({x, h + base, hl + .06f}), 1.15f, .85f * night, HC_WHITE);
        w.halo(B.point({x, h + base + .1f, -hl - .06f}), .6f, .5f * night, HC_RED);
      }
      if (c.lights & CL_BRAKE) w.halo(B.point({x, h + base + .1f, -hl - .06f}), 1.f, night > .3f ? 1.f : .7f, HC_RED);
      if (c.lights & (s ? CL_RIGHT : CL_LEFT) && fmodf(time * 1.6f, 1) < .5f) {
        w.halo(B.point({x * 1.12f, h + base, hl}), .55f, .9f, HC_WARM);
        w.halo(B.point({x * 1.12f, h + base, -hl}), .55f, .9f, HC_WARM);
      }
    }
    if (c.lights & CL_SIREN) {
      const bool f = fmodf(time * 2.6f, 1) < .5f;
      const bool moto = c.kind == CarKind::Moto;
      const float z = c.kind == CarKind::Ambulance ? .95f : moto ? -.84f : -.15f, x = moto ? .05f : .4f;
      w.halo(B.point({f ? -x : x, moto ? 1.24f : D.height + .1f, z}), moto ? 1.6f : 2.4f, 1, f ? HC_RED : HC_BLUE);
    }
    if (c.lights & CL_HEAD && night > .3f && d < 60) {
      const V3 q = F.point({0, 0, hl + 5.2f});
      GroundHit gh;
      if (c_->ground(q.x, q.z, q.y + 1.5f, gh)) w.lightPool(g, {q.x, gh.y, q.z}, gh.n, player ? 5.2f : 4.2f);
    }
  }
  if (c.health < 40 && d < 90)
    for (int i = 0; i < 3; ++i) {
      const float t = fmodf(time * .9f + i * .33f, 1);
      w.smoke(B.point({.2f * sinF(i * 2.f + time), D.height * .62f + t * 1.7f, hl * .62f - t * .5f}), .7f + t * 1.5f, (1 - t) * (c.health < 14 ? .75f : c.health < 28 ? .45f : .22f));
    }
}
void Vehicles::drawParked(Gfx& g, WorldView& w) {
  const V3 e = w.eye();
  const float R = fminf(150, 118 * w.lod());
  Vehicle t;
  for (int k = 0; k < fleet.nnear; ++k) {
    const int id = fleet.near[k];
    const Fleet::Car& P = fleet.car[id];
    const float dx = P.x - e.x, dz = P.z - e.z, d2 = dx * dx + dz * dz;
    if (P.st == Fleet::St::Active || d2 > R * R) continue;
    t.kind = fleet.kind(id);
    if (!g.visible({P.x, P.y + 1, P.z}, dims(t.kind).length * .6f)) continue;
    t.paint = P.paint, t.health = P.health, t.driver = (uint8_t)id, t.yaw = P.yaw, t.p = {P.x, P.y, P.z}, t.n = {0, 1, 0};
    const float d = sqrtf(d2);
    GroundHit h;
    if (d < 60 && c_->ground(P.x, P.z, P.y + 1, h)) t.n = h.n, t.p.y = h.y;
    drawOne(g, w, t, d, 0, false);
  }
}
void Vehicles::draw(Gfx& g, WorldView& w, float time, int player) {
  const V3 e = w.eye();
  nhinge_ = 0;
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    const CarDims& D = dims(c.kind);
    const float d = len(c.p - e);
    if (d > 260 || !g.visible({c.p.x, c.p.y + D.height / 2, c.p.z}, D.length * .62f + (w.night() > .3f ? 5 : 0))) continue;
    drawOne(g, w, c, d, time, i == player);
  }
  drawParked(g, w);
}
int Vehicles::paints(ModelKind k) const { return ownPaint(k) ? vi::kPaints : 1; }
const char* Vehicles::paintName(ModelKind k, int p) const {
  static const char* const N[vi::kPaints] = {"rojo", "blanco", "azul", "verde botella", "negro", "gris plata", "naranja", "azul noche", "grafito", "arena", "granate", "turquesa", "amarillo", "bronce", "perla", "ciruela"};
  return k == CarKind::Taxi ? "amarillo taxi" : ownPaint(k) ? N[p & 15] : "blanco";
}
}  // namespace gp4
