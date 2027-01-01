#include "game/traffic/caravana.h"
#include <algorithm>
#include <new>
#include "game/traffic/traffic.h"
namespace gp4 {
namespace {
float flat2(V3 a, V3 b) { return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z); }
// Vehiculos por metro de carril a la mejor hora
constexpr float kLaneD[WZ_COUNT] = {.046f, .052f, .013f, .007f, .034f, .020f, .006f, .005f, .010f, .014f};
float byClass(int cls) { return cls == WC_AVENUE ? 1.15f : cls == WC_HIGHWAY ? 1.f : cls == WC_STREET ? .75f : cls == WC_RAMP ? .3f : cls == WC_RING ? .5f : .5f; }
}  // namespace
void Caravana::pageOut(int slot) {
  auto in = [&](Lane l) { return l >= 0 && Lanes::edge(l) / WorldData::kE == slot; };
  for (int i = 0; v && i < kMax; ++i) if (v[i].id >= 0 && (in(v[i].lane) || in(v[i].next))) drop(i);
  memset(mark_, 0, (size_t)w_->nedge), ntr_ = 0, streetT_ = 0;
  for (int16_t& h : head_) h = -1;
  nslot_ = 0;
}
bool Caravana::begin(WorldData* w, Traffic* t, Vehicles* cars) {
  w_ = w, t_ = t, cars_ = cars, w->use(this);
  v = (Coche*)bigAlloc(sizeof(Coche) * kMax), slot_ = (Slot*)bigAlloc(sizeof(Slot) * kAll), tr_ = (Tramo*)bigAlloc(sizeof(Tramo) * kTramos), mark_ = (uint8_t*)bigAlloc((size_t)w->nedge);
  if (!v || !slot_ || !tr_ || !mark_) return false;
  for (int i = 0; i < kMax; ++i) new (v + i) Coche;
  memset(mark_, 0, (size_t)w->nedge);
  for (int16_t& h : head_) h = -1;
  return true;
}
void Caravana::clear() {
  if (!v) return;
  for (int i = 0; i < kMax; ++i) drop(i);
  for (int16_t& h : head_) h = -1;
  memset(mark_, 0, (size_t)w_->nedge);
  ntr_ = nslot_ = 0, streetT_ = owed_ = 0, stats = Stats{};
}
void Caravana::drop(int i) {                     // sigue su viaje como los demas del parque
  if (v[i].id >= 0) if (Fleet::Car& k = cars_->fleet.car[v[i].id]; k.st == Fleet::St::Light) k.guia = 0;
  v[i].id = -1;
}
bool Caravana::unseen(const Context& c, V3 p, float r) const {
  if (c.fill) return true;
  const float d = flat2(c.camera, p);
  if (d > 158 * 158) return true;
  if (d < 40 * 40) return false;
  const V3 m{p.x, p.y + 1, p.z};
  return !c.gfx->visible(m, r + 2) || c.gfx->covered(m, r, 1.2f, .6f);
}
void Caravana::place(Coche& q) {
  V3 d;
  const V3 f = q.curve ? q.c.at(q.s, &d) : t_->lanes.at(q.lane, q.s, t_->lanes.offset(q.lane) + q.side, &d);
  // La misma cuenta que el trafico completo (Traffic): el eje trasero sigue al delantero. Asi el morro apunta siempre hacia donde avanza, tambien
  // en las curvas, y al pasar de un nivel a otro no cambia de postura
  V3 a{f.x - q.rear.x, 0, f.z - q.rear.z};
  const float l = sqrtf(a.x * a.x + a.z * a.z);
  if (!q.placed || l < .3f || l > q.base * 2.5f) a = {d.x, 0, d.z}, q.rear = f - d * q.base, q.placed = true;
  else a = a * (1 / l), q.rear = {f.x - a.x * q.base, q.rear.y + (f.y - q.rear.y) * .5f, f.z - a.z * q.base};
  q.p = {f.x - a.x * q.front, f.y + (q.rear.y - f.y) * q.front / q.base, f.z - a.z * q.front}, q.yaw = rumbo(a.x, a.z);
  Fleet::Car& k = cars_->fleet.car[q.id];
  k.lane = q.curve ? q.next : q.lane, k.s = q.curve ? 0 : q.s, k.v = q.v > 3 ? q.v : 6, k.x = q.p.x, k.y = q.p.y, k.z = q.p.z;
}
// Quien va por cada carril, los de aqui y los completos. A quien cruza se le cuenta en el carril al que va, con metros negativos
void Caravana::index() {
  for (int16_t& h : head_) h = -1;
  nslot_ = 0;
  auto put = [&](Lane l, float s, float sp, float back, int who) {
    if (l < 0) return;
    Slot& q = slot_[nslot_];
    const int h = l & (kHash - 1);
    q = {s, sp, back, head_[h], l, (int16_t)who}, head_[h] = (int16_t)nslot_++;
  };
  nin_ = 0;
  for (int i = 0; i < kMax; ++i) if (v[i].id >= 0 && v[i].curve) in_[nin_++] = (int16_t)i;
  for (int i = 0; i < kMax; ++i) if (const Coche& q = v[i]; q.id >= 0) put(q.curve ? q.next : q.lane, q.curve ? q.s - q.c.len : q.s, q.v, q.front + q.len * .5f, i);
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (const Driver& d = t_->driver(i); d.on && (*cars_)[i].mode == CarMode::Rail) {
      const CarDims& D = Vehicles::dims((*cars_)[i].kind);
      put(d.inCurve ? d.next : d.lane, d.inCurve ? d.s - d.curve.len : d.s, d.v, D.frontZ + D.length * .5f, kMax + i);
    }
}
float Caravana::gap(Lane l, float from, float& sp, bool siren) const {
  float best = 1e9f;
  if (l < 0 || !v) return best;
  for (int k = head_[l & (kHash - 1)]; k >= 0; k = slot_[k].next) {
    const Slot& q = slot_[k];
    if (q.lane != l || q.s <= from + .05f || q.who >= kMax || (siren && v[q.who].side > .6f)) continue;
    if (const float g = q.s - q.len - from; g < best) best = g, sp = q.v;
  }
  return best;
}
bool Caravana::busy(int node, const V3* pt, int n, float r, Lane from) const {
  if (!v) return false;
  for (int z = 0; z < nin_; ++z) {
    const Coche& q = v[in_[z]];
    if (q.id < 0 || !q.curve || q.lane == from || t_->lanes.endNode(q.lane) != node) continue;
    for (int k = 0; k < 5; ++k) {
      const V3 a = q.c.at(fminf(q.c.len, q.s - q.len * .6f + (q.c.len - q.s + q.len * .6f) * (float)k * .25f));
      for (int j = 0; j < n; ++j) if (flat2(a, pt[j]) < (r + 1.2f) * (r + 1.2f)) return true;
    }
  }
  return false;
}
bool Caravana::close(V3 p, float r) const {
  if (v) for (int i = 0; i < kMax; ++i) if (v[i].id >= 0 && flat2(v[i].p, p) < (r + v[i].len * .5f) * (r + v[i].len * .5f) && fabsf(v[i].p.y - p.y) < 4) return true;
  return false;
}
void Caravana::choose(Coche& q) {
  const Lanes& L = t_->lanes;
  Lane o[8];
  const int n = L.outgoing(q.lane, o, 8);
  if (n <= 0) { q.next = -1; return; }
  const V3 home{cars_->fleet.car[q.id].x, 0, cars_->fleet.car[q.id].z};
  float w[8], sum = 0;
  for (int k = 0; k < n; ++k) {
    const float t = L.turn(q.lane, o[k]);
    w[k] = fabsf(t) < .6f ? 1.f : fabsf(t) > 2.6f ? .03f : .36f;
    if (L.E(q.lane).lanes > 1 && (Lanes::idx(q.lane) ? t > .6f : t < -.6f)) w[k] *= .02f;   // giro desde el carril equivocado
    if (L.E(o[k]).cls == WC_RURAL && L.E(q.lane).cls != WC_RURAL) w[k] *= .35f;
    if (L.E(o[k]).cls == WC_AVENUE) w[k] *= 1.3f;
    if (w_->air(Lanes::edge(q.lane)) != w_->air(Lanes::edge(o[k])) && cars_->fleet.car[q.id].zone != 4) w[k] *= .3f;
    if (L.E(o[k]).hw < 2.9f && !menudo(cars_->fleet.kind(q.id))) w[k] *= .12f;   // pasaje estrecho
    if (o[k] == q.next && q.wait > 6) w[k] *= .05f;   // esa salida no anda: otra
    sum += w[k];
  }
  float r = rng_.f() * sum;
  int k = 0;
  for (; k < n - 1 && (r -= w[k]) > 0; ++k) {}
  q.next = o[k], L.curve(q.lane, q.next, q.c), q.turn = L.turn(q.lane, q.next);
}
bool Caravana::enter(int i, float left) {
  const Lanes& L = t_->lanes;
  Coche& q = v[i];
  const int n = L.endNode(q.lane);
  const WNode& N = w_->node[n];
  if (N.narms <= 2) return true;
  if (N.type == WN_SIGNAL) {
    const int c = t_->signals()[n * 8 + L.armOf(n, Lanes::edge(q.lane), Lanes::dir(q.lane) ? 0 : 1)];
    if (c == 0 || (c == 1 && left > q.v * q.v / 5.5f)) return false;
  }
  // Sitio al otro lado: nadie se queda parado en medio del cruce
  float sp = 0, first = 1e9f;
  for (int k = head_[q.next & (kHash - 1)]; k >= 0; k = slot_[k].next)
    if (const Slot& o = slot_[k]; o.lane == q.next && o.s - o.len < first) first = o.s - o.len, sp = o.v;
  if (first < q.len + 2 && sp < 4 && L.length(q.next) > q.len + 4) return false;
  // Y nadie cruzandose
  V3 pt[5];
  for (int k = 0; k < 5; ++k) pt[k] = q.c.at(q.c.len * (float)k * .25f);
  if (busy(n, pt, 5, q.len > 7 ? 1.7f : 1.1f, q.lane)) return false;
  return !t_->crossed(n, pt, 5, q.lane);
}
void Caravana::step(int i, float dt, const Context& c) {
  const Lanes& L = t_->lanes;
  Coche& q = v[i];
  if (q.next < 0) { choose(q); if (q.next < 0) return; }
  const WEdge& E = L.E(q.curve ? q.next : q.lane);
  const float careful = 1 - .2f * c.rain, v0 = E.speed * q.brio * careful, amax = (q.len > 7 ? 1.5f : 2.2f) * careful;
  const float vt = fabsf(q.turn) > 1.1f ? (q.len > 7 ? 4.2f : 5.6f) : fabsf(q.turn) > .45f ? 8.f : fabsf(q.turn) < .16f ? 30.f : 13.f;
  const float over = q.len * .5f - q.front;      // del eje delantero al morro
  // Deja paso a la sirena que le viene detras: se arrima a la derecha y frena
  if (q.yield > 0) q.yield -= dt;
  else if (t_->nsiren && ((int)frame_ + i) % 5 == 0)
    for (int k = 0; k < t_->nsiren; ++k) {
      const V3 r = q.p - t_->siren[k].p, &f = t_->siren[k].f;
      const float al = r.x * f.x + r.z * f.z;
      if (al > 2 && al < 55 && fabsf(r.x * f.z - r.z * f.x) < 7) q.yield = 2.5f;
    }
  q.side += clampf((q.yield > 0 && !q.curve ? 1.15f : 0) - q.side, -dt * 1.4f, dt * 1.4f);
  float a = amax * (1 - (q.v / v0) * (q.v / v0));
  if (q.yield > 0 && q.v > 3.5f) a = -1.8f;
  auto brake = [&](float g, float vl, float s0) {
    const float want = s0 + fmaxf(0, q.v * 1.15f + q.v * (q.v - vl) / (2 * sqrtf(amax * 2.3f))), x = want / fmaxf(g, .25f);
    a = fminf(a, amax * (1 - x * x));
  };
  auto lead = [&](Lane l, float from, float& sp) {   // el siguiente en ese carril: de aqui o completo
    float best = 1e9f;
    for (int k = head_[l & (kHash - 1)]; k >= 0; k = slot_[k].next) {
      const Slot& o = slot_[k];
      if (o.lane != l || o.who == i || o.s <= from) continue;
      if (const float g = o.s - o.len - from; g < best) best = g, sp = o.v;
    }
    return best;
  };
  float sp = 0, g;
  if (q.curve) {
    if (q.v > vt) a = fminf(a, -2.f);
    g = lead(q.next, q.s - q.c.len, sp) - over;
  } else {
    const float left = L.length(q.lane) - q.s;
    if (const float m = sqrtf(vt * vt + 3.8f * fmaxf(left, 0)); q.v > m) a = fminf(a, -2.3f * clampf((q.v - m) * 1.2f, 0, 1.6f));
    g = lead(q.lane, q.s, sp) - over;
    if (g > 60 && left < 45) g = left + q.c.len + lead(q.next, -q.c.len, sp) - over;
    const float ds = L.stopAt(q.lane) - q.s - over;
    if (ds < q.v * q.v / 4 + 9 && ds > -3 && !enter(i, ds)) { if (ds < .3f) a = -7; else brake(ds, 0, .5f); }
  }
  if (g < 70) { if (g < .6f) a = -8; else brake(g, sp, 2.1f); }
  q.brake = a < -1.2f || q.v < .3f;
  q.v = clampf(q.v + clampf(a, -8, amax) * dt, 0, 40);
  if (q.v < .3f) q.wait += dt; else q.wait = fmaxf(0, q.wait - dt * 3);
  if (q.wait > 14 && !q.curve && fmodf(q.wait, 7) < dt) choose(q);
  if (q.wait > 45 && unseen(c, q.p, q.len * .5f)) { ++stats.recycled; drop(i); return; }
  q.s += q.v * dt;
  if (!q.curve) { if (const float l = L.length(q.lane); q.s >= l) { q.s -= l, q.curve = true; if (nin_ < kMax) in_[nin_++] = (int16_t)i; } }
  if (q.curve && q.s >= q.c.len) {
    q.s -= q.c.len, q.lane = q.next, q.curve = false;
    choose(q);
  }
  place(q);
}
void Caravana::streets(const Context& c) {
  for (int k = 0; k < ntr_; ++k) mark_[tr_[k].e] = 0;
  ntr_ = 0;
  const float R = kRadio, x = c.focus.x + clampf(c.vel.x, -35, 35) * 1.2f, z = c.focus.z + clampf(c.vel.z, -35, 35) * 1.2f;
  float all = 0;
  const int half = (int)(c.hour * 3);
  // Al volante, la calle por la que se va tiene que dejar conducir: en el sentido propio, poco trafico; de frente y en las que cruzan, mucho
  // mas, que se ve igual y no estorba. A pie, todas llenas
  constexpr float Own = .2f, Opp = .6f, Cro = .3f;
  if (const float v2 = c.vel.x * c.vel.x + c.vel.z * c.vel.z; v2 > 9) { const float n = 1 / sqrtf(v2); wayX_ = c.vel.x * n, wayZ_ = c.vel.z * n; }
  w_->edgesIn(x - R, z - R, x + R, z + R, [&](int e) {
    const WEdge& E = w_->edge[e];
    if (mark_[e] || ntr_ == kTramos) return;
    float in = 0, md = 1e9f;                     // metros dentro del circulo, a ojo de cada tramo recto
    for (int i = 0; i + 1 < E.npt; ++i) {
      const WPt &a = w_->pt[E.firstPt + (uint32_t)i], &b = w_->pt[E.firstPt + (uint32_t)i + 1];
      const float d = sqrtf(((a.x + b.x) * .5f - x) * ((a.x + b.x) * .5f - x) + ((a.z + b.z) * .5f - z) * ((a.z + b.z) * .5f - z)), l = b.s - a.s, k = clampf((R + l * .5f - d) / fmaxf(l, 1), 0, 1);
      in += l * k, md = fminf(md, d);
    }
    if (in < 12) return;
    Tramo& q = tr_[ntr_++];
    mark_[e] = (uint8_t)ntr_, q = {(int16_t)e, {}, {}, {}};
    const float far = md < 70 ? 1 : 1 - .45f * clampf((md - 70) / (R - 70), 0, 1);
    const float k = far * kLaneD[E.zone % WZ_COUNT] * (E.cls == WC_HIGHWAY ? .030f / kLaneD[E.zone % WZ_COUNT] : 1.f) * byClass(E.cls) * (float)E.lanes * in * c.density * (E.hw < 2.9f ? .35f : 1.f);
    const WPt &p0 = w_->pt[E.firstPt], &p1 = w_->pt[E.firstPt + E.npt - 1];
    const float ex = p1.x - p0.x, ez = p1.z - p0.z, el = sqrtf(ex * ex + ez * ez), same = el > 1 ? (ex * wayX_ + ez * wayZ_) / el : 0;
    for (int s = 0; s < (E.oneway ? 1 : 2); ++s) {
      const float al = !c.driving ? 1 : (s ? -same : same) > .6f ? Own : (s ? -same : same) < -.6f ? Opp : Cro;
      all += q.want[s] = k * al * (.55f + .9f * vi::hash01((uint32_t)(e * 2 + s), (uint32_t)half));
    }
  });
  const float k = all > (float)limit ? (float)limit / all : 1;
  for (int i = 0; i < ntr_; ++i) for (float& q : tr_[i].want) q *= k;
  stats.want = all * k;
}
void Caravana::populate(const Context& c, int tries) {
  const Lanes& L = t_->lanes;
  for (; tries > 0 && ntr_; --tries) {
    int k = rng_.i(ntr_), s = (int)(rng_.u() >> 9 & 1), bk = -1, bs = 0;
    float need = 0;
    for (int z = 0; z < 7; ++z) {
      const Tramo& q = tr_[k];
      if (const float f = q.want[s] - (float)q.have[s]; f > need) need = f, bk = k, bs = s;
      k = (k + 11) % ntr_, s ^= z & 1;
    }
    if (bk < 0 || need < rng_.f()) continue;
    const int i = free();
    if (i < 0) return;
    Tramo& T = tr_[bk];
    const WEdge& E = w_->edge[T.e];
    const Lane l = Lanes::make(T.e, E.oneway ? 0 : bs, E.lanes > 1 ? rng_.i(2) : 0);
    const float len = L.length(l), at = rng_.r(5, fmaxf(6, L.stopAt(l) - 6));
    if (len < 16) continue;
    const V3 p = L.at(l, at, L.offset(l));
    const float d = flat2(p, c.focus);
    if (d > (kRadio + 10) * (kRadio + 10) || d < (c.fill ? 9 * 9 : 48 * 48) || !unseen(c, p, 3)) continue;
    bool clear = cars_->clearSpot(p, 9);
    for (int h = head_[l & (kHash - 1)]; h >= 0 && clear; h = slot_[h].next) if (const Slot& o = slot_[h]; o.lane == l && fabsf(o.s - at) < 13) clear = false;
    for (int h = 0; h < kMax && clear; ++h) if (v[h].id >= 0 && !v[h].curve && v[h].lane == l && fabsf(v[h].s - at) < 13) clear = false;   // los de esta misma imagen
    if (!clear) continue;
    const int id = cars_->fleet.pick(p, E.cls == WC_HIGHWAY ? -1 : E.zone, c.focus, 320, rng_.u());
    if (id < 0 || (E.hw < 2.9f && !menudo(cars_->fleet.kind(id)) && rng_.f() < .75f)) continue;
    if (adopt(id, cars_->fleet.kind(id), l, -1, at, E.speed * .7f, nullptr)) --stats.demoted, ++T.have[bs];
  }
}
void Caravana::park(const Context& c, int tries) {
  if (!visits) return;
  Fleet& F = cars_->fleet;
  if ((frame_ & 31) == 0) F.leaveFar(c.focus, 215);
  const bool dark = c.hour > 20 || c.hour < 7;
  static constexpr float Full[WZ_COUNT] = {.86f, .84f, .74f, .50f, .84f, .55f, .10f, .10f, .3f, .55f};
  for (; tries > 0 && ntr_; --tries) {
    const uint32_t r = rng_.u();
    V3 p;
    float yaw;
    uint32_t key;
    int zone;
    if (r & 1) {                                 // junto a la acera, en las calles anchas para eso
      const int e = tr_[(r >> 1) % (uint32_t)ntr_].e;
      const WEdge& E = w_->edge[e];
      if (E.cls != WC_STREET || E.hw < 4.f || E.hw > 6 || E.sw <= 0) continue;
      const int n = (int)((E.len - E.trimA - E.trimB - 24) / 6.5f);
      if (n <= 0) continue;
      const int k = (int)((r >> 12) % (uint32_t)n), sd = r >> 11 & 1;
      const float s = E.trimA + 12 + (float)k * 6.5f + 1.5f * vi::hash01((uint32_t)(e * 64 + k), 3);
      if (E.special && s > E.spA - 6 && s < E.spB + 6) continue;
      V3 d;
      p = w_->along(e, s, (sd ? 1.f : -1.f) * (E.hw - 1.02f), &d), yaw = sd ? atan2f(d.x, d.z) : atan2f(-d.x, -d.z), key = 1u << 31 | (uint32_t)e << 8 | (uint32_t)(k * 2 + sd), zone = E.zone;
    } else {
      const int s = WorldData::sectorAt(c.focus.x + rng_.r(-150, 150), c.focus.z + rng_.r(-150, 150));
      const WorldData::Range R = w_->spots(s);
      if (R.a == R.b) continue;
      const uint32_t i = R.a + (r >> 8) % (R.b - R.a);
      const WSpot& q = w_->spot[i];
      p = {q.x, q.y, q.z}, yaw = q.yaw, key = i, zone = w_->zoneAt(q.x, q.z);
    }
    const float full = Full[zone % WZ_COUNT] * (dark ? zone == WZ_RESIDENTIAL || zone == WZ_SUBURB ? 1.15f : .7f : 1) * fminf(1, .3f + c.density);
    if (vi::hash01(key, (uint32_t)(c.hour / 4) + 11) > full) continue;
    const float d = flat2(p, c.focus);
    if (d > 165 * 165 || (!c.fill && d < 14 * 14) || (c.keepR > 0 && flat2(p, c.keep) < c.keepR * c.keepR) || !unseen(c, p, 2.4f) || !cars_->clearSpot(p, 2.9f)) continue;
    F.visit(key, p, yaw, zone, rng_.u());
  }
}
bool Caravana::adopt(int id, ModelKind k, Lane l, Lane next, float s, float sp, const Curve* c, const V3* rear) {
  if (!v || !on) return false;
  const int i = free();
  Fleet::Car& f = cars_->fleet.car[id];
  if (i < 0 || f.st != Fleet::St::Light || f.guia) return false;
  Coche& q = v[i];
  q = Coche{};
  const CarDims& D = Vehicles::dims(k);
  q.id = (int16_t)id, q.kind = k, q.lane = l, q.next = next, q.s = s, q.v = sp, q.len = D.length, q.front = D.frontZ, q.base = fmaxf(D.frontZ - D.rearZ, 1), f.guia = 1;
  if (rear) q.rear = *rear, q.placed = true;
  q.brio = .82f + .3f * vi::hash01((uint32_t)cars_->fleet.driver(id), 0x7E);
  if (next < 0) choose(q);
  else {
    q.turn = t_->lanes.turn(l, next);
    if (c) q.c = *c, q.curve = true; else t_->lanes.curve(l, next, q.c);
  }
  place(q), ++stats.demoted;
  return true;
}
void Caravana::think() {
  if (!v || !on || owed_ <= 0) return;
  const float dt = fminf(owed_, .12f);
  owed_ = 0;
  index();
  dt_ = dt;
  for (int i = 0; i < kMax; ++i)
    if (Coche& q = v[i]; q.id >= 0) { if (++q.due >= q.each) { const float n = (float)q.due; q.due = 0, step(i, dt * n, ctx_); } }
}
void Caravana::update(float dt, const Context& c) {
  if (!v) return;
  if (!on) { if (stats.all) clear(); return; }
  ++frame_;
  if ((streetT_ -= dt) <= 0 || c.fill || flat2(streetAt_, c.focus) > 80 * 80) streets(c), streetT_ = .7f, streetAt_ = c.focus;
  for (int i = 0; i < ntr_; ++i) tr_[i].have[0] = tr_[i].have[1] = 0;
  auto count = [&](Lane l) { if (const int m = l >= 0 ? mark_[Lanes::edge(l)] : 0) if (uint8_t& h = tr_[m - 1].have[Lanes::dir(l)]; h < 250) ++h; };
  stats.all = stats.stopped = 0;
  const float sl = c.vel.x * c.vel.x + c.vel.z * c.vel.z;
  const V3 sweep = c.driving && sl > 25 ? c.vel * 1.6f : V3{};
  const float s2 = fmaxf(1e-3f, sweep.x * sweep.x + sweep.z * sweep.z);
  float wait = 0;
  for (int i = 0; i < kMax; ++i) {
    Coche& q = v[i];
    if (q.id < 0) continue;
    if (const Fleet::Car& f = cars_->fleet.car[q.id]; f.st != Fleet::St::Light || !f.guia) { q.id = -1; continue; }   // se lo ha llevado otro
    const V3 r = q.p - c.focus;
    const float far = r.x * r.x + r.z * r.z, k = clampf((r.x * sweep.x + r.z * sweep.z) / s2, 0, 1), ex = r.x - sweep.x * k, ez = r.z - sweep.z * k;
    q.d = sqrtf(ex * ex + ez * ez);
    if (far > (kRadio + 45) * (kRadio + 45)) { drop(i); continue; }
    ++stats.all, stats.stopped += q.v < .4f, wait = fmaxf(wait, q.wait);
    count(q.curve ? q.next : q.lane);
    q.each = far < 90 * 90 ? 1 : 2;
  }
  owed_ += dt, ctx_ = c;
  stats.maxWait = (int)wait;
  for (int i = 0; i < Vehicles::kMax; ++i) if (const Driver& d = t_->driver(i); d.on) count(d.inCurve ? d.next : d.lane);
  if (calm) {
    for (int i = 0; i < kMax; ++i) if (v[i].id >= 0 && unseen(c, v[i].p, v[i].len * .5f)) drop(i);
    if ((frame_ & 31) == 0) cars_->fleet.leaveFar(c.focus, 150);
    return index();
  }
  if (stats.all > stats.want + 10) if (const int i = rng_.i(kMax); v[i].id >= 0 && unseen(c, v[i].p, v[i].len * .5f)) drop(i);
  index();                                       // con quien acaba de cambiar de nivel
  populate(c, c.fill ? 70 : 2), park(c, c.fill ? 160 : 6);
}
void Caravana::draw(Gfx& g, WorldView& w, Siluetas& s) {
  stats.drawn = 0;
  if (!v || !on || !s.ready()) return;
  const V3 e = w.eye();
  const float night = w.night();
  for (int i = 0; i < kMax; ++i) {
    const Coche& q = v[i];
    if (q.id < 0) continue;
    const V3 p = seen(i);
    const float d2 = flat2(p, e);
    if (d2 > 260 * 260 || d2 < 4) continue;
    const V3 m{p.x, p.y + 1, p.z};
    if (!g.visible(m, q.len * .55f) || g.covered(m, q.len * .5f, 1.4f, .9f)) continue;
    const float d = sqrtf(d2);
    s.draw(g, w, q.kind, cars_->fleet.car[q.id].paint, p, q.yaw, d), ++stats.drawn;
    if (night > .2f || (q.brake && d < kCarFar)) {
      const V3 f{sinF(q.yaw), 0, cosF(q.yaw)};
      const bool front = f.x * (e.x - p.x) + f.z * (e.z - p.z) > 0;
      if (front ? night > .2f : true) w.halo(p + f * (front ? q.len * .5f : -q.len * .5f) + V3{0, .7f, 0}, front ? 1.7f : q.brake ? 1.3f : .9f, front ? .8f * night : q.brake ? .8f : .5f * night, front ? HC_WHITE : HC_RED);
    }
  }
}
}  // namespace gp4
