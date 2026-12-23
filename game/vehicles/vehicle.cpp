#include "game/vehicles/vehicle.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace gp4 {
const CarTune& carTune(CarKind k) {
  static const CarTune T[(int)CarKind::Count] = {
      {"Sedán", 1400, 4.2f, 50, 9.0f, .95f, .60f, 1.0f, 9500, 50, 4},     {"Compacto", 1150, 3.9f, 45, 9.0f, .95f, .64f, 1.0f, 6500, 42, 4},
      {"Todoterreno", 2000, 3.9f, 46, 8.5f, .90f, .58f, 1.35f, 16000, 70, 4}, {"Camioneta", 2100, 3.7f, 45, 8.0f, .87f, .56f, 1.4f, 14000, 75, 2},
      {"Taxi", 1500, 4.0f, 47, 9.0f, .93f, .60f, 1.1f, 0, 55, 4},          {"Deportivo", 1300, 7.2f, 70, 11.f, 1.15f, .56f, .6f, 48000, 60, 2},
      {"Patrulla", 1600, 5.6f, 60, 10.f, 1.05f, .60f, .8f, 0, 65, 4},      {"Furgoneta", 2300, 3.0f, 38, 7.5f, .82f, .56f, 1.3f, 12000, 70, 2},
      {"Ambulancia", 2700, 3.8f, 44, 8.0f, .85f, .56f, 1.3f, 0, 75, 2},    {"Autobús", 10500, 1.7f, 25, 5.5f, .72f, .66f, 1.2f, 0, 200, 20},
      {"Camión", 8200, 2.0f, 28, 5.5f, .72f, .60f, 1.2f, 22000, 180, 2},   {"Moto", 220, 6.6f, 58, 9.5f, 1.0f, .55f, .8f, 7000, 16, 1}};
  return T[(int)k];
}
const CarDims& Vehicles::dims(CarKind k) {
  static CarDims d[(int)CarKind::Count];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < (int)CarKind::Count; ++i) d[i] = carDims((CarKind)i);
    ready = true;
  }
  return d[(int)k];
}
float Vehicle::rpm() const {
  const CarTune& t = carTune(kind);
  const float s = fabsf(speed()), top = t.vmax / 5;  // cinco marchas
  const int g = std::min(4, (int)(s / top));
  const float lo = g ? g * top * .62f : 0, r = (s - lo) / ((g + 1) * top - lo);
  return clampf(.14f + .8f * r + .1f * fabsf(throttle), .12f, 1);
}
CarKind parkedKind(int kind, uint32_t id, int zone) {
  const uint32_t h = (id * 2654435761u) >> 20;
  static const CarKind A[16] = {CarKind::Sedan, CarKind::Hatch, CarKind::Suv, CarKind::Sedan, CarKind::Hatch, CarKind::Pickup, CarKind::Sedan, CarKind::Suv,
                                CarKind::Hatch, CarKind::Sedan, CarKind::Sport, CarKind::Van, CarKind::Suv, CarKind::Hatch, CarKind::Moto, CarKind::Sedan};
  static const CarKind I[8] = {CarKind::Van, CarKind::Truck, CarKind::Pickup, CarKind::Van, CarKind::Sedan, CarKind::Pickup, CarKind::Hatch, CarKind::Van};
  if (zone == 4 && kind == 1) return I[h & 7];
  const CarKind k = A[h & 15];
  return kind == 0 && zone == 4 && k == CarKind::Sport ? CarKind::Pickup : k;
}
int parkedPaint(uint32_t id) {
  static const uint8_t P[16] = {1, 4, 5, 1, 2, 4, 5, 3, 1, 7, 0, 5, 4, 1, 6, 3};  // discretos; uno de cada cinco, vivo
  return P[(id * 40503u >> 7) & 15];
}

bool Vehicles::begin(const WorldData* w, const Collision* c, const Assets* common) {
  static const char* const N[(int)CarKind::Count] = {"sedan", "hatch", "suv", "pickup", "taxi", "sport", "police", "van", "ambulance", "bus", "truck", "moto"};
  w_ = w, c_ = c;
  for (int i = 0; i < (int)CarKind::Count; ++i) {
    char s[24];
    snprintf(s, sizeof s, "sh_%s", N[i]);
    set_[i] = common->find(N[i]), shadow_[i] = common->find(s);
    if (!set_[i] || !shadow_[i]) return false;
    for (int k = 0; k < set_[i]->info->npaint && k < 8; ++k) paintRc_[i][k] = {set_[i]->info->paint[0], set_[i]->info->paint[k]};
  }
  wheel_ = common->find("wheel"), kit_ = common->find("motokit");
  nparked_ = w->count(WS_PARKED);
  if (!taken_) taken_ = (uint8_t*)bigAlloc((size_t)nparked_ / 8 + 1);
  clear();
  return wheel_ && kit_ && taken_;
}
void Vehicles::clear() {
  for (auto& v : v_) v = Vehicle{};
  memset(taken_, 0, (size_t)nparked_ / 8 + 1);
}
int Vehicles::spawn(CarKind k, int paint, V3 p, float yaw, CarMode m) {
  for (int i = 0; i < kMax; ++i)
    if (v_[i].mode == CarMode::None) {
      v_[i] = Vehicle{};
      v_[i].mode = m, v_[i].kind = k, v_[i].p = p, v_[i].yaw = yaw;
      const int np = set_[(int)k]->info->npaint;
      v_[i].paint = (uint8_t)(np ? paint % np : 0);
      GroundHit h;
      if (c_->ground(p.x, p.z, p.y + 2, h)) v_[i].p.y = h.y, v_[i].n = h.n, v_[i].mat = h.mat;
      return i;
    }
  return -1;
}
void Vehicles::remove(int i) {
  if (v_[i].parkedId >= 0) takeId(v_[i].parkedId, false);
  v_[i] = Vehicle{};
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
V3 Vehicles::door(int i) const {
  const Vehicle& c = v_[i];
  const CarDims& d = dims(c.kind);
  const float ahead = c.kind == CarKind::Bus || c.kind == CarKind::Truck || c.kind == CarKind::Van || c.kind == CarKind::Ambulance ? d.frontZ - .3f : c.kind == CarKind::Moto ? -.2f : .3f;
  return c.p + c.fwd() * ahead + c.side() * (d.width / 2 + (c.kind == CarKind::Moto ? .25f : .45f));
}
V3 Vehicles::seat(int i, M4* m) const {
  const Vehicle& c = v_[i];
  const CarDims& d = dims(c.kind);
  V3 o{.38f, .10f, -.1f};
  switch (c.kind) {
    case CarKind::Moto: o = {0, .06f, -.2f}; break;
    case CarKind::Van: case CarKind::Ambulance: o = {.48f, .45f, d.frontZ - .55f}; break;
    case CarKind::Bus: o = {.7f, .75f, d.frontZ + .9f}; break;
    case CarKind::Truck: o = {.55f, .85f, d.frontZ - .1f}; break;
    case CarKind::Suv: case CarKind::Pickup: o = {.42f, .32f, .15f}; break;
    case CarKind::Sport: o = {.38f, -.02f, -.25f}; break;
    default: break;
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
    const bool dead = c.health < 1 || c.fuel <= 0 || c.flooded;
    const float th = dead ? 0 : c.throttle;
    // Potencia: a baja velocidad manda el agarre, a alta la resistencia del aire.
    if (th > 0) ax += vf < -.5f ? T.brake * .8f * th : T.accel * th * clampf(1.18f - av / (T.vmax * (c.tuned ? 1.07f : 1)) * 1.1f, 0, 1) * (c.health < 30 ? .6f : c.tuned ? 1.2f : 1);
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
  const float lim = T.steer / (1 + av * av * .0052f / T.grip), ang = c.steer * lim;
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
  nhits = 0;
  // Un aparcado del mapa despierta cuando algo en movimiento lo toca.
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if ((c.mode != CarMode::Player && c.mode != CarMode::Loose) || c.v.x * c.v.x + c.v.z * c.v.z < .04f) continue;
    const int s = WorldData::sectorAt(c.p.x, c.p.z);
    if (s < 0) continue;
    const CarDims& d = dims(c.kind);
    for (int dj = -1; dj <= 1; ++dj)
      for (int di = -1; di <= 1; ++di) {
        const int x = s % kSectorsX + di, z = s / kSectorsX + dj;
        if (x < 0 || z < 0 || x >= kSectorsX || z >= kSectorsZ) continue;
        const int q = z * kSectorsX + x;
        for (uint32_t k = w_->parkedOf[q]; k < w_->parkedOf[q + 1]; ++k) {
          const WParked& P = w_->parked[k];
          const float ex = P.x - c.p.x, ez = P.z - c.p.z;
          if (ex * ex + ez * ez > 90 || parkedTaken((int)k)) continue;
          const CarKind pk = parkedKind(P.kind, k, w_->zoneAt(P.x, P.z));
          const CarDims& e = dims(pk);
          V3 n, at;
          float dep;
          if (!obbHit(c.p, c.yaw, d.length + .3f, d.width + .2f, {P.x, P.y, P.z}, P.yaw, e.length, e.width, n, dep, at)) continue;
          const int m = spawn(pk, parkedPaint(k), {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
          if (m >= 0) v_[m].parkedId = (int16_t)k, takeId((int)k, true);
        }
      }
  }
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if (c.mode != CarMode::Loose && c.mode != CarMode::Player) continue;
    const V3 d = c.p - focus;
    if (d.x * d.x + d.z * d.z > 260 * 260) continue;
    const int n = dt > .02f ? 2 : 1;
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
    const float q = sqrtf(a * a + b * b);
    if (q < bd) bd = q, best = i;
  }
  return best;
}
bool Vehicles::pushParked(V3& p, float half, V3* v) const {
  bool hit = false;
  const int x0 = (int)floorf((p.x - 4) / 100), x1 = (int)floorf((p.x + 4) / 100), z0 = (int)floorf((p.z - 4) / 100), z1 = (int)floorf((p.z + 4) / 100);
  for (int z = z0; z <= z1; ++z)
    for (int x = x0; x <= x1; ++x) {
      if (x < 0 || z < 0 || x >= kSectorsX || z >= kSectorsZ) continue;
      const int q = z * kSectorsX + x;
      for (uint32_t k = w_->parkedOf[q]; k < w_->parkedOf[q + 1]; ++k) {
        const WParked& P = w_->parked[k];
        const float dx = P.x - p.x, dz = P.z - p.z;
        if (dx * dx + dz * dz > 20 || fabsf(P.y - p.y) > 2.2f || parkedTaken((int)k)) continue;
        const CarDims& D = dims(parkedKind(P.kind, k, w_->zoneAt(P.x, P.z)));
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
    }
  return hit;
}
int Vehicles::takeParked(V3 p, float maxD) {
  const int s = WorldData::sectorAt(p.x, p.z);
  if (s < 0) return -1;
  int best = -1;
  float bd = maxD + 1;
  for (int dj = -1; dj <= 1; ++dj)
    for (int di = -1; di <= 1; ++di) {
      const int x = s % kSectorsX + di, z = s / kSectorsX + dj;
      if (x < 0 || z < 0 || x >= kSectorsX || z >= kSectorsZ) continue;
      const int q = z * kSectorsX + x;
      for (uint32_t k = w_->parkedOf[q]; k < w_->parkedOf[q + 1]; ++k) {
        const WParked& P = w_->parked[k];
        const float d = sqrtf((P.x - p.x) * (P.x - p.x) + (P.z - p.z) * (P.z - p.z)) - 1;
        if (d < bd && !parkedTaken((int)k) && fabsf(P.y - p.y) < 2) bd = d, best = (int)k;
      }
    }
  if (best < 0) return -1;
  const WParked& P = w_->parked[best];
  const int m = spawn(parkedKind(P.kind, (uint32_t)best, w_->zoneAt(P.x, P.z)), parkedPaint((uint32_t)best), {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
  if (m >= 0) v_[m].parkedId = (int16_t)best, takeId(best, true);
  return m;
}
void Vehicles::updateParked(V3 focus) {
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if ((c.mode != CarMode::Loose && c.mode != CarMode::Parked) || c.owned || c.mission || c.driver) continue;
    const V3 d = c.p - focus;
    if (d.x * d.x + d.z * d.z > 170 * 170) remove(i);
  }
}

// ---- Dibujo ------------------------------------------------------------------------------
void Vehicles::drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player) {
  const CarDims& D = dims(c.kind);
  const ObjSet& set = *set_[(int)c.kind];
  // Danos simplificados: la carroceria se vence hacia un lado, se funde un faro y sale humo.
  const float hurt = c.kind == CarKind::Moto ? 0 : clampf((62 - c.health) / 62, 0, 1);
  const M4 F = c.frame(), B = F * translate({0, c.bodyY - .05f * hurt, 0}) * rotX(c.bodyPitch + .022f * hurt) * rotZ(c.bodyRoll + c.lean + (c.driver & 1 ? .030f : -.030f) * hurt);
  const int boost = w.lampBoost(c.p);
  g.draw(set.pick(d / w.lod()), B, nullptr, false, &paintRc_[(int)c.kind][c.paint & 7], c.paint ? 1 : 0, boost);
  if (c.police && c.kind == CarKind::Moto) g.draw(kit_->pick(d / w.lod()), B, nullptr, false, nullptr, 0, boost);
  if (d < 55) w.shadow(g, *shadow_[(int)c.kind], c.p, c.n, c.yaw);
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
  if (c.health < 45 && d < 80)
    for (int i = 0; i < 3; ++i) {
      const float t = fmodf(time * .9f + i * .33f, 1);
      w.smoke(B.point({.2f * sinF(i * 2.f + time), D.height * .62f + t * 1.7f, hl * .62f - t * .5f}), .7f + t * 1.5f, (1 - t) * (c.health < 12 ? .75f : c.health < 30 ? .45f : .22f));
    }
}
void Vehicles::drawParked(Gfx& g, WorldView& w) {
  const V3 e = w.eye();
  const float R = 105 * w.lod();
  Vehicle t;
  for (int z = std::max(0, (int)((e.z - R) / kSectorSize)); z <= std::min(kSectorsZ - 1, (int)((e.z + R) / kSectorSize)); ++z)
    for (int x = std::max(0, (int)((e.x - R) / kSectorSize)); x <= std::min(kSectorsX - 1, (int)((e.x + R) / kSectorSize)); ++x)
      for (uint32_t k = w_->parkedOf[z * kSectorsX + x]; k < w_->parkedOf[z * kSectorsX + x + 1]; ++k) {
        const WParked& P = w_->parked[k];
        const float dx = P.x - e.x, dz = P.z - e.z, d2 = dx * dx + dz * dz;
        if (d2 > R * R || parkedTaken((int)k)) continue;
        t.kind = parkedKind(P.kind, k, w_->zoneAt(P.x, P.z));
        const V3 c{P.x, P.y, P.z};
        if (!g.visible({c.x, c.y + 1, c.z}, dims(t.kind).length * .6f)) continue;
        t.paint = (uint8_t)(parkedPaint(k) % std::max<int>(1, set_[(int)t.kind]->info->npaint));
        t.p = c;
        t.yaw = P.yaw;
        t.n = {0, 1, 0};
        const float d = sqrtf(d2);
        GroundHit h;
        if (d < 60 && c_->ground(P.x, P.z, P.y + 1, h)) t.n = h.n, t.p.y = h.y;
        drawOne(g, w, t, d, 0, false);
      }
}
void Vehicles::draw(Gfx& g, WorldView& w, float time, int player) {
  const V3 e = w.eye();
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
int Vehicles::paints(CarKind k) const { return k == CarKind::Taxi || set_[(int)k]->info->npaint < 2 ? 1 : k == CarKind::Bus ? 4 : 8; }
const char* Vehicles::paintName(CarKind k, int p) const {
  static const char* const N[8] = {"rojo", "blanco", "azul", "verde", "negro", "gris", "naranja", "azul noche"};
  static const char* const B[4] = {"turquesa", "naranja", "verde", "blanco"};
  return k == CarKind::Taxi ? "amarillo" : k == CarKind::Bus ? B[p & 3] : paints(k) < 2 ? "blanco" : N[p & 7];
}
}  // namespace gp4
