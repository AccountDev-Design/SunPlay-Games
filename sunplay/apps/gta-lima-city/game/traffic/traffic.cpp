#include <cstdio>
#include "game/traffic/traffic.h"
#include "game/traffic/caravana.h"
#include <algorithm>
#include <cstring>
#include "game/npc/folk.h"
namespace gp4 {
namespace {
struct Nature {
  float speed, gap, near, accel, patience, honk;  // factor de velocidad, segundos, metros, factor, s, s
};
constexpr Nature N[(int)Temper::Count] = {{1.f, 1.35f, 1.8f, 1.f, 9, 9}, {.84f, 2.0f, 2.6f, .8f, 14, 20}, {1.16f, .9f, 1.3f, 1.25f, 4, 2.6f}, {.98f, 1.5f, 2.f, .9f, 11, 14}, {.94f, 1.6f, 2.2f, .9f, 10, 12}};
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
float dist2(V3 a, V3 b) { return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z); }
}  // namespace

bool Traffic::begin(WorldData* w, const Collision* c, Vehicles* v, uint32_t seed) {
  w_ = w, c_ = c, v_ = v;
  rng_ = Rng(seed);
  w->use(this);
  if (!lanes.begin(w) || !planner.begin(&lanes) || !v->fleet.begin(w, &lanes)) return false;
  if (!light_) light_ = (Light*)bigAlloc((size_t)w->nnode * sizeof(Light)), color_ = (uint8_t*)bigAlloc((size_t)w->nnode * 8);
  if (!light_ || !color_) return false;
  for (int n = 0; n < w->nnode; ++n) light_[n] = Light{};
  nstop_ = kStops;
  for (BusStop& s : stop_) s = {{-1e6f, 0, -1e6f}, -1, 0, 0, 0};
  clear();
  return true;
}
void Traffic::pageIn(int slot) {
  lanes.refresh(), planner.refresh();
  for (int n = 0; n < w_->nnode; ++n) {           // tambien los cruces del borde que acaban de completarse
    const WNode& k = w_->node[n];
    Light& L = light_[n];
    if (k.type != WN_SIGNAL || !k.narms) { L = Light{}; memset(color_ + n * 8, 0, 8); continue; }
    if (L.nphase && L.arms == k.narms) continue;
    L = Light{}, L.arms = k.narms;
    // Cada fase da paso a dos brazos enfrentados; los sueltos tienen fase propia. Las calzadas que solo salen del cruce no gastan fase: van con la que entra a su lado
    float a[8];
    bool sale[8] = {};
    for (int i = 0; i < k.narms && i < 8; ++i) {
      const int ar = w_->arm[k.firstArm + i];
      const WEdge& E = w_->edge[ar >> 1];
      const V3 p = w_->along(ar >> 1, ar & 1 ? E.len - fminf(E.len, 15) : fminf(E.len, 15), 0);
      a[i] = atan2f(p.z - k.z, p.x - k.x), sale[i] = E.oneway && !(ar & 1);
      L.group[i] = 255;
    }
    for (int i = 0; i < k.narms && i < 8; ++i) {
      if (L.group[i] != 255 || sale[i]) continue;
      int best = -1;
      float bd = .75f;
      for (int j = i + 1; j < k.narms && j < 8; ++j) {
        const float d = fabsf(fabsf(wrap(a[i] - a[j])) - PI);
        if (L.group[j] == 255 && !sale[j] && d < bd) bd = d, best = j;
      }
      L.group[i] = L.nphase;
      if (best >= 0) L.group[best] = L.nphase;
      ++L.nphase;
    }
    for (int i = 0; i < k.narms && i < 8; ++i) if (sale[i]) {
      float bd = 9;
      for (int j = 0; j < k.narms && j < 8; ++j) if (!sale[j]) {
        const float d = fabsf(wrap(a[i] - a[j])), o = fminf(d, PI - d + .2f);   // la de al lado o, si no, la de enfrente
        if (o < bd) bd = o, L.group[i] = L.group[j];
      }
      if (L.group[i] == 255) L.group[i] = 0;
    }
    if (!L.nphase) L.nphase = 1;
    L.phase = (uint8_t)(n % L.nphase);
    L.t = (float)(n * 7 % 11);
  }
  // Paraderos: cada uno pertenece al carril exterior de su lado
  for (int i = slot * WorldData::kP; i < (slot + 1) * WorldData::kP; ++i) {
    if (w_->prop[i].kind != (int)PropKind::BusStop) continue;
    const V3 p = WorldData::propPos(w_->prop[i]);
    float s;
    Lane l = lanes.nearest(p, 20, &s);
    if (l < 0) continue;
    if (lanes.E(l).lanes > 1) l = (Lane)(l | 1);
    for (BusStop& q : stop_) if (q.lane < 0) { q = {p, l, clampf(s, fminf(14, lanes.length(l) * .4f), fmaxf(2, lanes.stopAt(l) - 2)), 0, 0}; break; }
  }
}
void Traffic::pageOut(int slot) {
  auto in = [&](int e) { return e >= 0 && e / WorldData::kE == slot; };
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Driver& d = d_[i];
    if (!d.on) continue;
    if ((d.lane >= 0 && in(Lanes::edge(d.lane))) || (d.next >= 0 && in(Lanes::edge(d.next)))) {   // a 300 m o mas: nadie lo ve
      if ((*v_)[i].mission) d = Driver{}; else letGo(i);
      continue;
    }
    for (int k = d.ipath; k < d.npath; ++k) if (in(d.path[k] >> 1)) { d.npath = (int16_t)k, d.goalS = -1; if (d.job == Job::Goto) d.job = Job::Wander; break; }
  }
  for (Pass& p : pass_) if (p.node >= 0 && p.node / WorldData::kN == slot) p = Pass{};
  for (Line& L : line_) for (int k = 0; k < L.n; ++k) if (in(L.path[k] >> 1)) { L.n = k; break; }
  for (BusStop& s : stop_) if (s.lane >= 0 && in(Lanes::edge(s.lane))) s = {{-1e6f, 0, -1e6f}, -1, 0, 0, 0};
  for (int n = slot * WorldData::kN; n < (slot + 1) * WorldData::kN; ++n) light_[n] = Light{};
  planner.refresh();
}
void Traffic::reseed(uint32_t seed) {
  rng_ = Rng(seed), frame_ = 0, spawnT_ = 0, ticket_ = 1, reach_ = 48;
  for (int n = 0; n < w_->nnode; ++n) if (Light& L = light_[n]; L.nphase) L.phase = (uint8_t)(n % L.nphase), L.t = (float)(n * 7 % 11);
}
void Traffic::clear() {
  if (caravana) caravana->clear();
  for (float& b : blame) b = 0;
  for (auto& d : d_) d = Driver{};
  for (auto& p : pass_) p = Pass{};
  for (int i = 0; i < kBuses; ++i) bus_[i] = {i, -1, 1.5f * (float)i}, line_[i].n = 0;
  for (auto& a : avoid_) a = Avoid{};
  guests = nsiren = 0;
  stats = Stats{};
}

void Traffic::lights(float dt) {
  // Prioridad al autobus: si espera en rojo, el semaforo adelanta el cambio.
  for (const Bus& b : bus_) {
    if (b.car < 0 || !d_[b.car].on || d_[b.car].inCurve || d_[b.car].granted) continue;
    const Driver& d = d_[b.car];
    const int n = lanes.endNode(d.lane);
    Light& L = light_[n];
    if (!L.nphase || lanes.stopAt(d.lane) - d.s > 45) continue;
    const int g = L.group[lanes.armOf(n, Lanes::edge(d.lane), Lanes::dir(d.lane) ? 0 : 1)];
    if (g != L.phase) L.t += dt * 2;
    else if (L.t > 4 && L.t < 7 && d.v > 3) L.t -= dt;  // llega en verde: se lo guarda un poco
  }
  for (int n = 0; n < w_->nnode; ++n) {
    Light& L = light_[n];
    if (!L.nphase) continue;
    const float G = L.nphase > 2 ? 8.f : 10.f, Y = 2.4f, R = 1.6f;
    L.t += dt;
    if (L.t > G + Y + R) L.t = 0, L.phase = (uint8_t)((L.phase + 1) % L.nphase);
    const uint8_t c = L.t < G ? 2 : L.t < G + Y ? 1 : 0;
    for (int i = 0; i < 8; ++i) color_[n * 8 + i] = L.group[i] == L.phase ? c : 0;
  }
}
bool Traffic::walk(int n, int arm) const {
  const Light& L = light_[n];
  if (!L.nphase) return true;
  return L.group[arm] != L.phase && L.t < 5.5f;  // recien abierto para los otros: da tiempo a cruzar
}
bool Traffic::crossingClear(int n, int arm, V3 a, V3 b) const {
  const int e = w_->arm[w_->node[n].firstArm + arm] >> 1;
  const V3 m = (a + b) * .5f;
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = (*v_)[i];
    if (c.mode == CarMode::None || c.mode == CarMode::Parked) continue;
    const V3 d = m - c.p;
    const float r = sqrtf(d.x * d.x + d.z * d.z), sp = sqrtf(c.v.x * c.v.x + c.v.z * c.v.z);
    if (r > 40) continue;
    const float to = r > .1f ? (c.v.x * d.x + c.v.z * d.z) / r : sp;
    if (r < 7 && (sp > .3f || r < 4)) return false;
    if (d_[i].on && Lanes::edge(d_[i].lane) != e && !d_[i].inCurve && !(d_[i].next >= 0 && Lanes::edge(d_[i].next) == e)) continue;
    if (to > 1.5f && r / to < 4.5f) return false;
  }
  return true;
}

bool Traffic::spotFree(Lane l, float s, float len) const {
  const V3 p = lanes.at(l, s, lanes.offset(l));
  if (!v_->clearSpot(p, len * .5f + 5) || (caravana && caravana->close(p, len * .5f + 5))) return false;
  for (int j = 0; j < Vehicles::kMax; ++j) {
    const Driver& d = d_[j];
    if (!d.on || d.inCurve || d.lane != l) continue;
    if (fabsf(d.s - s) < len + 9 + d.v) return false;
  }
  return true;
}
int Traffic::create(ModelKind k, int paint, Lane l, float s, Temper t, Job job) {
  V3 dir;
  const V3 f = lanes.at(l, s, lanes.offset(l), &dir);
  const int i = v_->spawn(k, paint, f, atan2f(dir.x, dir.z), CarMode::Rail);
  if (i < 0) return -1;
  const CarDims& D = Vehicles::dims(k);
  Driver& d = d_[i];
  d = Driver{};
  d.on = true;
  d.temper = t;
  d.job = job;
  d.rear = f - dir * (D.frontZ - D.rearZ);
  d.v = lanes.E(l).speed * .6f;
  release(i);
  (*v_)[i].driver = (uint8_t)(1 + rng_.i(200));
  if (lanes.E(l).cls == WC_HIGHWAY) d.v = lanes.E(l).speed * .85f;
  if (k == CarKind::Police) (*v_)[i].police = 1, (*v_)[i].mate = (uint8_t)(1 + rng_.i(200));  // patrullan de dos en dos
  (*v_)[i].p = f - dir * D.frontZ;
  enterLane(i, l, s);
  return i;
}
void Traffic::enterLane(int i, Lane l, float s) {
  Driver& d = d_[i];
  d.lane = l;
  d.s = s;
  d.inCurve = d.granted = false;
  d.ticket = 0;
  chooseNext(i);
}
void Traffic::chooseNext(int i) {
  Driver& d = d_[i];
  Lane o[8];
  const int n = lanes.outgoing(d.lane, o, 8);
  int pick = -1;
  const int cur = Lanes::edge(d.lane) * 2 + Lanes::dir(d.lane);
  int want = -1;
  if (d.job == Job::Bus) {
    const Line& L = line_[d.busLine];
    if (d.ipath + 1 < L.n && L.path[d.ipath] == cur) want = L.path[d.ipath + 1];
  } else if (d.npath && d.ipath < d.npath && d.path[d.ipath] == cur)
    want = d.ipath + 1 < d.npath ? d.path[d.ipath + 1] : -1;
  if (want >= 0)
    for (int k = 0; k < n; ++k)
      if (Lanes::edge(o[k]) * 2 + Lanes::dir(o[k]) == want) pick = k;
  if (pick < 0) {
    float w[8], sum = 0;
    for (int k = 0; k < n; ++k) {
      const float t = lanes.turn(d.lane, o[k]);
      w[k] = fabsf(t) < .6f ? 1.f : fabsf(t) > 2.6f ? .03f : .42f;       // dar la vuelta en un cruce, casi nadie
      if (lanes.E(d.lane).lanes > 1 && (Lanes::idx(d.lane) ? t > .6f : t < -.6f)) w[k] *= .02f;  // giro desde el carril equivocado
      if (lanes.E(o[k]).cls == WC_RURAL && lanes.E(d.lane).cls != WC_RURAL) w[k] *= .35f;
      if (w_->air(Lanes::edge(d.lane)) != w_->air(Lanes::edge(o[k])) && !(v_->fleet.car && (*v_)[i].fleet >= 0 && v_->fleet.car[(*v_)[i].fleet].zone == 4)) w[k] *= .3f;  // la autopista, para quien va lejos
      if (lanes.E(o[k]).hw < 2.9f && !menudo((*v_)[i].kind)) w[k] *= .12f;   // por los pasajes estrechos se meten las mototaxis y las motos, y pocos mas
      if (o[k] == d.next && d.blocked > 5) w[k] *= .05f;  // busca otra salida
      if (d.temper == Temper::Pro && lanes.E(o[k]).cls == WC_AVENUE) w[k] *= 2;
      if (const float v = avoided(o[k]); v < 1) w[k] *= v, ++stats.avoided;
      sum += w[k];
    }
    float r = rng_.f() * sum;
    for (pick = 0; pick < n - 1 && (r -= w[pick]) > 0; ++pick) {}
  }
  if (n <= 0) {  // no deberia ocurrir: la red no tiene salidas muertas
    d.next = -1;
    return;
  }
  d.next = o[pick];
  lanes.curve(d.lane, d.next, d.curve);
  d.turn = lanes.turn(d.lane, d.next);
}

void Traffic::detach(int i) {
  release(i);
  d_[i] = Driver{};
}
void Traffic::join(int i, Job j) {
  Vehicle& c = (*v_)[i];
  detach(i);
  Driver& d = d_[i];
  float s;
  const Lane l = lanes.nearest(c.p, 200, &s);
  if (l < 0) return;
  d.on = true, d.job = j, d.temper = Temper::Pro;
  d.lane = l, d.s = s;
  if (!c.driver) c.driver = (uint8_t)(1 + rng_.i(200));
  if (c.mode == CarMode::Parked) c.mode = CarMode::Loose;
  chooseNext(i);
}
float Traffic::avoided(Lane l) const {
  float k = 1;
  for (const Avoid& a : avoid_) {
    if (a.t <= 0) continue;
    const V3 m = lanes.at(l, lanes.length(l) * .5f, 0), e = lanes.at(l, 0, 0);
    if (fminf(dist2(m, a.p), dist2(e, a.p)) < a.r * a.r) k = .06f;
  }
  return k;
}
void Traffic::alarm(V3 at, float r, float sec) {
  Avoid* q = avoid_;  // la misma zona se renueva; si no, ocupa el hueco mas viejo
  for (Avoid& a : avoid_)
    if (a.t > 0 && dist2(a.p, at) < 900) {
      q = &a;
      break;
    } else if (a.t < q->t)
      q = &a;
  *q = {at, r * 1.6f, sec};
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Driver& d = d_[i];
    if (!d.on || d.job == Job::Emergency || d.job == Job::Police || d.job == Job::Goto || (*v_)[i].mode != CarMode::Rail || d.scare > 0 || d.pause > 0) continue;
    const Vehicle& c = (*v_)[i];
    const V3 t = at - c.p;
    const float l = sqrtf(t.x * t.x + t.z * t.z);
    if (l > r) continue;
    const bool ahead = t.x * sinF(c.yaw) + t.z * cosF(c.yaw) > 0;
    const float dice = rng_.f();
    if (d.job == Job::Bus || d.job == Job::Taxi || d.temper == Temper::Cautious || (ahead && dice < .35f)) {
      if (!ahead) continue;
      d.pause = 2 + 3 * dice, ++stats.braked;  // se detiene y espera
    } else if (d.temper != Temper::Distracted || l < r * .4f) {
      d.scare = 5 + 5 * dice, ++stats.rushed;  // sale de alli cuanto antes
      if (dice > .45f) d.honk = .6f;
      if (!d.inCurve && !d.granted && ahead) chooseNext(i);
    }
  }
}

// ---- Cruces ------------------------------------------------------------------------------
bool Traffic::exitRoom(int i) const {
  const Driver& d = d_[i];
  const float L = Vehicles::dims((*v_)[i].kind).length, room = lanes.length(d.next);
  float need = L + 1.5f, first = 1e9f;
  bool any = false;
  for (int j = 0; j < Vehicles::kMax; ++j) {
    const Driver& q = d_[j];
    if (j == i || !q.on) continue;
    const CarDims& D = Vehicles::dims((*v_)[j].kind);
    if (!q.inCurve && q.lane == d.next) {
      any = true;
      first = fminf(first, q.s - D.frontZ - D.length * .5f + (q.v > 3 ? q.v * 1.5f : 0));
    } else if (q.granted && q.next == d.next)
      any = true, need += D.length + 2;
  }
  if (caravana) {
    float sp = 0;
    if (const float g = d.job == Job::Emergency ? 1e9f : caravana->gap(d.next, -.5f, sp) - .5f; g < 1e8f) any = true, first = fminf(first, g + (sp > 3 ? sp * 1.5f : 0));
  }
  if (room < L + 4) return !any || (d.wait > 30 && first > L * .55f);   // tramo corto: vacio; y si no se deshace, con que quepa el morro
  return first > need;
}
bool Traffic::request(int i, float dist) {
  Driver& d = d_[i];
  const int n = lanes.endNode(d.lane);
  const WNode& k = w_->node[n];
  if (k.narms <= 2) return true;
  if (!d.ticket) d.ticket = ticket_++;
  const int arm = lanes.armOf(n, Lanes::edge(d.lane), Lanes::dir(d.lane) ? 0 : 1);
  const bool police = d.job == Job::Emergency || d.scare > 0;  // quien huye tampoco respeta el semaforo
  if (k.type == WN_SIGNAL && !police) {
    const int c = color_[n * 8 + arm];
    if (c == 0 || (c == 1 && dist > d.v * d.v / 5.5f)) return false;
  }
  // Con otro delante que aun no tiene paso, reservar el cruce solo sirve para cerrarselo a los demas
  for (int j = 0; j < Vehicles::kMax; ++j) if (const Driver& q = d_[j]; j != i && q.on && !q.inCurve && !q.granted && q.lane == d.lane && q.s > d.s && (*v_)[j].mode == CarMode::Rail) return false;
  if (!exitRoom(i)) {
    d.ticket = ticket_++;  // cede el turno: su salida esta llena
    return false;
  }
  Pass p;
  p.car = (int16_t)i, p.node = (int16_t)n, p.from = d.lane, p.to = d.next;
  const CarDims& D = Vehicles::dims((*v_)[i].kind);
  p.r = D.length > 7 ? 1.75f : 1.2f;
  for (int j = 0; j < 7; ++j) p.pt[j] = d.curve.at(d.curve.len * j / 6);
  auto cross = [&](const V3* a, float ra, const V3* b, float rb) {
    // Distancia minima entre los dos recorridos, por muestras y puntos medios
    const float R = (ra + rb) * (ra + rb);
    for (int x = 0; x < 7; ++x)
      for (int y = 0; y < 7; ++y) {
        if (dist2(a[x], b[y]) < R) return true;
        if (x < 6 && y < 6 && dist2((a[x] + a[x + 1]) * .5f, (b[y] + b[y + 1]) * .5f) < R) return true;
      }
    return false;
  };
  // Quien lleva un destino (el taxi, a quien hay que seguir en una mision) no puede quedarse atrapado para siempre: pasado un rato, los que se han quedado clavados a medio
  // cruce solo cuentan donde estan, no en todo lo que les falta por recorrer
  const bool harto = d.wait > (d.goalS >= 0 ? 10 : 24);   // y los demas, si se alarga: de un nudo asi se sale de uno en uno
  auto estorba = [&](int j) {
    const Vehicle& c = (*v_)[j];
    if (d_[j].wait < 6) return true;
    const CarDims& E = Vehicles::dims(c.kind);
    const V3 f = c.fwd() * (E.length * .34f), at[3] = {c.p, c.p + f, c.p - f};
    const float R = p.r + E.width * .5f + .3f;
    for (const V3& a : at) for (int x = 0; x < 7; ++x) if (dist2(a, p.pt[x]) < R * R || (x < 6 && dist2(a, (p.pt[x] + p.pt[x + 1]) * .5f) < R * R)) return true;
    return false;
  };
  // Entre dos calzadas hay tramos de tres o cuatro metros: la cola no llega a salir de un cruce cuando ya se pide el siguiente. Lo reservado en los de antes se suelta aqui, y a uno mismo no se le espera
  const int de = lanes.startNode(d.lane);
  for (Pass& q : pass_) if (q.car == i && q.node != de) q = Pass{};
  for (const Pass& q : pass_)
    if (q.car >= 0 && q.car != i && q.node == n && q.from != d.lane && cross(p.pt, p.r, q.pt, q.r) && !(harto && !estorba(q.car))) return false;
  if (caravana && !harto && caravana->busy(n, p.pt, 7, p.r, d.lane)) return false;
  const bool ring = k.type == WN_RING, fromRing = lanes.E(d.lane).cls == WC_RING;
  for (int j = 0; j < Vehicles::kMax; ++j) {
    const Driver& q = d_[j];
    if (j == i || !q.on || q.inCurve || q.granted || q.lane == d.lane || q.next < 0 || lanes.endNode(q.lane) != n) continue;
    const float left = lanes.stopAt(q.lane) - q.s;
    if (left > 34) continue;
    bool yield = false;
    if (ring)
      yield = !fromRing && lanes.E(q.lane).cls == WC_RING && left < 13;
    else if (k.type == WN_SIGNAL) {
      const int a2 = lanes.armOf(n, Lanes::edge(q.lane), Lanes::dir(q.lane) ? 0 : 1);
      yield = d.turn > .6f && color_[n * 8 + a2] == 2 && q.turn < .6f && q.v > 2 && left < 26 && d.wait < 9;
    } else {
      static const uint8_t Rank[6] = {2, 1, 1, 1, 3, 0};  // autopista, avenida, calle, rampa
      const int me = Rank[lanes.E(d.lane).cls], him = Rank[lanes.E(q.lane).cls];
      if (me != him)
        yield = him > me && q.v > 2 && left < (him == 3 ? 34 : 30);
      else
        yield = q.ticket && q.ticket < d.ticket && q.v < 3 && left < 5;
    }
    if (!yield) continue;
    V3 pt[7];
    for (int s = 0; s < 7; ++s) pt[s] = q.curve.at(q.curve.len * s / 6);
    if (cross(p.pt, p.r, pt, 1.2f)) return false;
  }
  for (Pass& q : pass_)
    if (q.car < 0) {
      q = p;
      ++stats.passes;
      return true;
    }
  return false;
}
bool Traffic::crossed(int node, const V3* pt, int n, Lane from) const {
  for (const Pass& q : pass_) {
    if (q.car < 0 || q.node != node || q.from == from) continue;
    for (int k = 0; k < 7; ++k) for (int j = 0; j < n; ++j) if (dist2(q.pt[k], pt[j]) < (q.r + 1.3f) * (q.r + 1.3f)) return true;
  }
  return false;
}
void Traffic::release(int i) {
  for (Pass& q : pass_)
    if (q.car == i) q = Pass{};
}

// ---- Conduccion ----------------------------------------------------------------------------
float Traffic::leaderGap(int i, float& lv, int& who) const {
  const Driver& d = d_[i];
  const CarDims& D = Vehicles::dims((*v_)[i].kind);
  const float front = d.s + D.length * .5f - D.frontZ, len = lanes.length(d.lane);
  float best = 1e9f;
  for (int j = 0; j < Vehicles::kMax; ++j) {
    const Driver& q = d_[j];
    if (j == i || !q.on || (*v_)[j].mode != CarMode::Rail || (d.job == Job::Emergency && q.yield > 0 && q.dlat > .5f)) continue;  // con sirena pasa entre los que se han arrimado
    if (q.lane != d.lane && q.lane != d.next && !(q.inCurve && q.next == d.next) && (d.inCurve || Lanes::edge(q.lane) != Lanes::edge(d.lane))) continue;   // va por otra calle: ni mirar cuanto mide
    const CarDims& E = Vehicles::dims((*v_)[j].kind);
    const float tail = q.s - E.frontZ - E.length * .5f;
    float g;
    if (!d.inCurve) {
      if (!q.inCurve && q.lane == d.lane && q.s > d.s) {
        if (fabsf(q.dlat - d.dlat) > 2.4f && fabsf(q.dlat - d.dlatTo) > 2.4f) continue;
        g = tail - front;
      } else if (q.inCurve && q.lane == d.lane && (q.next == d.next || q.s < 7)) g = len + tail - front;
      else if (!q.inCurve && q.lane == d.next && d.next >= 0) g = len + d.curve.len + tail - front;
      else if (q.inCurve && q.next == d.next && q.lane != d.lane && q.s > q.curve.len * .6f) g = len + d.curve.len - (q.curve.len - tail) - front;
      else if (!q.inCurve && q.lane != d.lane && Lanes::edge(q.lane) == Lanes::edge(d.lane) && Lanes::dir(q.lane) == Lanes::dir(d.lane) && q.s > d.s && fabsf(q.dlat) > 1.2f) g = tail - front;  // alguien se incorpora
      else continue;
    } else {
      if (q.inCurve && q.lane == d.lane && q.next == d.next && q.s > d.s) g = tail - front;
      else if (!q.inCurve && q.lane == d.next) g = d.curve.len + tail - front;
      else if (q.inCurve && q.lane == d.lane && q.s > d.s && q.s < 6) g = tail - front;
      else continue;
    }
    if (g < best) best = g, lv = q.v, who = j;
  }
  if (caravana && d.next >= 0) {                 // y los del trafico ligero
    const bool siren = d.job == Job::Emergency;
    float sp = 0, g = d.inCurve ? caravana->gap(d.next, d.s - d.curve.len, sp, siren) : caravana->gap(d.lane, d.s, sp, siren);
    if (!d.inCurve && g > 1e8f) g = len - d.s + caravana->gap(d.next, -d.curve.len, sp, siren);
    if ((g -= front - d.s) < best) best = g, lv = sp, who = -1;
  }
  return best;
}

void Traffic::think(int i, float dt, const Context& ctx, const Obstacle* obs, int nobs) {
  Driver& d = d_[i];
  Vehicle& c = (*v_)[i];
  const CarTune& T = carTune(c.kind);
  const CarDims& D = Vehicles::dims(c.kind);
  const Nature& K = N[(int)d.temper];
  const float over = D.length * .5f - D.frontZ;
  const float careful = 1 - .20f * ctx.wet - .10f * ctx.rain;
  const WEdge& E = d.inCurve ? lanes.E(d.next) : lanes.E(d.lane);
  float v0 = fminf(E.speed * K.speed * careful * d.pace, T.vmax * .8f);
  if (d.job == Job::Emergency) v0 *= 1.35f;
  if (d.job == Job::Emergency && d.dlatTo > -1) d.dlatTo = nsiren && !d.inCurve && Lanes::idx(d.lane) == 0 ? -.98f : 0;  // por el centro de la calzada
  if (d.scare > 0) d.scare -= dt, v0 *= 1.4f;
  if (d.yield > 0) {
    d.yield -= dt, v0 *= .4f;
    if (d.yield <= 0) d.dlatTo = 0;
  }
  const float amax = fminf(T.accel * .5f, d.job == Job::Emergency ? 3.6f : 2.4f) * K.accel * (ctx.wet > .5f ? .85f : 1), comf = 2.3f;
  // Velocidad en la curva que viene, segun el giro
  const float vt = fabsf(d.turn) > 1.1f ? (D.length > 7 ? 4.2f : 5.6f) : fabsf(d.turn) > .45f ? 8.f : fabsf(d.turn) < .16f ? 30.f : E.cls == WC_HIGHWAY || E.cls == WC_RAMP ? 19.f : 13.f;
  float a = 0, gap = 1e9f, lv = 0;
  int who = -1;
  enum { FREE, RED, CROSS, LEADER, OBST, STOP } why = FREE;
  const auto brakeFor = [&](float g, float vl, float s0) {
    const float dv = d.v - vl, want = s0 + fmaxf(0, d.v * K.gap * (careful < .9f ? 1.25f : 1) + d.v * dv / (2 * sqrtf(amax * comf)));
    return amax * (1 - (want / fmaxf(g, .2f)) * (want / fmaxf(g, .2f)));
  };
  a = amax * (1 - powf(d.v / fmaxf(v0, 1), 4));
  auto limit = [&](float x, int w) {
    if (x < a) a = x, why = (decltype(why))w;
  };
  if (d.inCurve) {
    if (d.v > vt) limit(-comf * clampf((d.v - vt) * .8f, 0, 2), FREE);
  } else {
    const float left = lanes.length(d.lane) - d.s;
    const float vmaxHere = sqrtf(vt * vt + 2 * 1.9f * fmaxf(left, 0));
    if (d.v > vmaxHere) limit(-comf * clampf((d.v - vmaxHere) * 1.2f, 0, 2.2f), FREE);
    if (!d.granted) {
      const float ds = lanes.stopAt(d.lane) - d.s - over;
      if (ds < d.v * d.v / 4 + 9) {
        if (request(i, ds)) {
          if (d.temper == Temper::Distracted && d.v < .3f && d.react <= 0) d.react = rng_.r(.5f, 1.3f);
          d.granted = true;
        } else {
          const int n = lanes.endNode(d.lane);
          const bool red = w_->node[n].type == WN_SIGNAL && color_[n * 8 + lanes.armOf(n, Lanes::edge(d.lane), Lanes::dir(d.lane) ? 0 : 1)] != 2;
          limit(ds < .3f ? -6.f : brakeFor(ds, 0, .4f), red ? RED : CROSS);
        }
      }
    }
  }
  gap = leaderGap(i, lv, who);
  if (gap < 60) limit(gap < .5f ? -7.f : brakeFor(gap, lv, K.near), LEADER);
  // Parada de autobus, destino o recogida
  float stopS = -1;
  if (d.job == Job::Bus && !d.inCurve) {
    for (int k = 0; k < nstop_; ++k)
      if (stop_[k].lane == d.lane && d.stop != k && d.s < stop_[k].s + 2) {
        stopS = stop_[k].s;
        d.dlatTo = stopS - d.s < 22 ? .85f : 0;
        if (stopS - d.s < .8f && d.v < .4f) {
          d.stop = (int8_t)k;
          d.pause = 7;
        }
      }
  } else if (d.goalS >= 0 && !d.inCurve && d.npath && d.ipath == d.npath - 1) {
    stopS = fmaxf(d.goalS, 1);
    if (lanes.E(d.lane).lanes < 2 || Lanes::idx(d.lane)) d.dlatTo = stopS - d.s < 24 ? .7f : 0;
    if (stopS - d.s < 1.f && d.v < .4f) d.arrived = true;
  }
  if (d.pause > 0) {
    d.pause -= dt;
    if (d.pause <= 0) d.pause = 0, d.dlatTo = 0;
    limit(-6, STOP);
  } else if (d.arrived)
    limit(-6, STOP);
  else if (stopS >= 0)
    limit(stopS - d.s < .3f ? -5.f : brakeFor(stopS - d.s, 0, .1f), STOP);
  // Lo que no va por carril: se busca a lo largo del recorrido previsto
  int hit = -1;
  if (nobs) {
    const float look = 5 + d.v * 1.7f + over, half = D.width * .5f + .25f;
    float s = d.s;
    bool cur = d.inCurve;
    Lane l = d.lane;
    float bestG = 1e9f, bv = 0;
    // Primero, quien puede llegar a estorbar en todo el recorrido: casi siempre nadie, y entonces no hace falta ni recorrerlo
    struct Estorbo { V3 p, f; float r; int16_t k; bool car; } cerca[24];
    int ncerca = 0;
    for (int k = 0; k < nobs; ++k) {
      const Obstacle& o = obs[k];
      const float far = look + D.length + half + o.r + (o.person ? 1.2f * (fabsf(o.v.x) + fabsf(o.v.z)) : 0) + (o.car >= 0 ? 6.5f : 0) + 1, x = o.p.x - c.p.x, z = o.p.z - c.p.z;
      if (o.car == i || x * x + z * z > far * far || fabsf(o.p.y - c.p.y) > 3 + look * .5f) continue;
      if (c.pasa > 0 && o.car >= 0 && (*v_)[o.car].mode == CarMode::Loose && !(*v_)[o.car].driver) continue;
      if (ncerca == 24) break;
      Estorbo& w = cerca[ncerca++];
      w = {o.p, {}, half + o.r, (int16_t)k, o.car >= 0};
      if (w.car) { const Vehicle& oc = (*v_)[o.car]; w.f = oc.fwd() * (Vehicles::dims(oc.kind).length * .34f); }
    }
    for (float t = over + .6f; t < look && hit < 0 && ncerca; t += 1.7f) {
      float q = s + t;
      V3 p, u;
      if (!cur && q > lanes.length(l)) {
        if (!d.granted) break;
        q -= lanes.length(l);
        if (q > d.curve.len) p = lanes.at(d.next, q - d.curve.len, lanes.offset(d.next), &u);
        else p = d.curve.at(q, &u);
      } else if (cur && q > d.curve.len)
        p = lanes.at(d.next, q - d.curve.len, lanes.offset(d.next), &u);
      else if (cur)
        p = d.curve.at(q, &u);
      else
        p = lanes.at(l, q, lanes.offset(l) + (t < 4 ? d.dlat : d.dlatTo), &u);
      for (const Estorbo *w = cerca, *const e = cerca + ncerca; w != e; ++w) {
        if (fabsf(w->p.y - p.y) > 3) continue;
        const Obstacle& o = obs[w->k];
        const int k = w->k;
        V3 op = w->p;
        if (o.person) op = op + o.v * fminf(1.2f, t / fmaxf(d.v, 2));  // donde estara el peaton
        float dd = dist2(op, p);
        if (w->car) dd = fminf(dd, fminf(dist2(op + w->f, p), dist2(op - w->f, p)));  // un coche es largo: tres circulos
        if (dd < w->r * w->r) {
          const float g = fmaxf(0, t - over - (o.person ? .9f : .6f)), along = o.v.x * u.x + o.v.z * u.z;
          if (g < bestG) bestG = g, bv = o.person ? 0 : fmaxf(0, along), hit = k;
        }
      }
    }
    if (hit >= 0) limit(bestG < .6f ? -8.f : brakeFor(bestG, bv, obs[hit].person ? 1.4f : 1.8f), OBST);
  }
  if (d.react > 0) d.react -= dt, a = fminf(a, 0);
  a = clampf(a, -8, amax);
  const float v1 = clampf(d.v + a * dt, 0, 40);
  c.brake = a < -.7f || (v1 < .15f && why != FREE) ? 1.f : 0.f;
  c.throttle = a > 0 ? a / fmaxf(T.accel, 1) : 0;
  d.v = v1;

  // ---- Paciencia, bocina y salida de atascos ----
  if (d.v < .35f) d.wait += dt; else if (d.v > 1.5f) d.wait = d.blocked = 0;
  if (d.v < .35f && why != RED && why != STOP && why != FREE) {
    bool chain = false;
    if (why == LEADER && who >= 0) chain = d_[who].blocked < d.blocked + .01f && d_[who].wait > .5f;  // el de delante espera un semaforo
    if (!chain || d.blocked > 0) d.blocked += dt;
  }
  stats.maxWait = std::max(stats.maxWait, (int)d.blocked);
  if (why == OBST && hit >= 0 && obs[hit].car >= 0 && d.blocked > 8 && !(*v_)[obs[hit].car].driver) {
    blame[obs[hit].car] = fmaxf(blame[obs[hit].car], d.blocked);
    if (d.blocked > 14 && (*v_)[obs[hit].car].mode == CarMode::Loose && !(mision && c.police)) c.pasa = 4.5f;   // no viene nadie a quitarlo: se cuela por el lado
  }
  if (d.v > 6) d.tries = 0;
  d.honk -= dt;
  if (d.blocked > K.honk && d.honk < -rng_.r(2.5f, 7)) d.honk = d.temper == Temper::Impatient ? .7f : .35f;
  c.horn = d.honk > 0;
  d.laneT -= dt;
  const bool two = !d.inCurve && lanes.E(d.lane).lanes > 1;
  auto swapLane = [&]() {
    const Lane l = (Lane)(d.lane ^ 1);
    for (int j = 0; j < Vehicles::kMax; ++j) {
      const Driver& q = d_[j];
      if (j == i || !q.on || q.inCurve || q.lane != l) continue;
      const float r = q.s - d.s, L = (D.length + Vehicles::dims((*v_)[j].kind).length) * .5f;
      if (r > 0 ? r < L + 3 + fmaxf(0, d.v - q.v) * 2 : -r < L + 4 + fmaxf(0, q.v - d.v) * 2.5f + q.v * .5f) return false;
    }
    const float side = lanes.offset(l) - lanes.offset(d.lane);
    V3 way;
    const V3 at = lanes.at(d.lane, d.s, lanes.offset(l), &way);
    for (int k = 0; k < nobs; ++k) {
      const V3 r = obs[k].p - at;
      // Lo que estorba en el carril que se deja no estorba en el otro: si no, quien tiene un coche abandonado justo delante no se cambia nunca
      if (obs[k].car != i && dist2(obs[k].p, at) < 60 && ((mision && c.police) || fabsf(r.x * way.z - r.z * way.x) < 2.4f)) return false;
    }
    d.lane = l;
    d.dlat -= side;
    d.dlatTo = 0;
    d.laneT = 5;
    if (d.granted) d.granted = false, release(i);
    chooseNext(i);
    return true;
  };
  // Un autobus por el carril interior con parada por delante se arrima antes de llegar.
  float halt = 1e9f;
  if (two && d.job == Job::Bus && !Lanes::idx(d.lane))
    for (int k = 0; k < nstop_; ++k)
      if (k != d.stop && stop_[k].lane >= 0 && stop_[k].lane == (d.lane | 1) && stop_[k].s > d.s - 2) halt = stop_[k].s - d.s;
  if (halt < 1e8f && !d.pause && (d.laneT <= 0 || halt < 30)) {
    if (!swapLane()) {
      d.laneT = .3f;
      if (halt < 30) d.v = fminf(d.v, fmaxf(0, halt * .25f));  // espera el hueco sin pasarse
    }
  } else if (two && d.laneT <= 0 && d.pause <= 0) {
    const float left = lanes.stopAt(d.lane) - d.s;
    const bool slow = why == LEADER && lv < v0 * .62f && gap < 22 && left > 28;
    const bool path = (d.npath || (d.job == Job::Bus && !busWaits(i))) && left > 10 && left < 90 && fabsf(d.turn) > .6f && (d.turn > 0) == (Lanes::idx(d.lane) == 1);
    const bool goal = d.goalS >= 0 && d.ipath == d.npath - 1 && !Lanes::idx(d.lane);
    if ((slow && d.job != Job::Bus && (d.temper == Temper::Impatient || d.temper == Temper::Normal)) || path || goal || (why == OBST && d.blocked > 1.5f && left > 6)) {
      if (!swapLane()) d.laneT = .8f;
    }
  }
  // Rodeo de un obstaculo parado cuando no hay otro carril
  if (hit >= 0 && obs[hit].car >= 0 && d.blocked > fminf(K.patience, 7) * .6f && !d.inCurve && d.dlatTo > -1 && len(obs[hit].v) < .5f && !lanes.E(d.lane).oneway && !two) {
    bool clear = lanes.stopAt(d.lane) - d.s > 11;
    const Lane opp = (Lane)(d.lane ^ 2);
    const float my = lanes.length(d.lane) - d.s;  // mi posicion vista desde el sentido contrario
    for (int j = 0; j < Vehicles::kMax && clear; ++j) {
      const Driver& q = d_[j];
      if (!q.on || j == i || q.inCurve || q.lane != opp) continue;
      if (q.s < my + 4 && q.s > my - 34 - q.v * 3) clear = false;
    }
    if (clear) d.dlatTo = -3.35f, d.obstacle = obs[hit].car;
  }
  if (d.dlatTo < -1) {
    const bool gone = d.obstacle < 0 || (*v_)[d.obstacle].mode == CarMode::None || [&] {
      const V3 r = (*v_)[d.obstacle].p - c.p;
      return r.x * sinF(c.yaw) + r.z * cosF(c.yaw) < -(D.length * .5f + 3.2f);
    }();
    if (gone || lanes.stopAt(d.lane) - d.s < 7) d.dlatTo = 0, d.obstacle = -1;
  }
  // Atascado de verdad: suelta su reserva y busca otro camino
  if (d.blocked > 13 && fmodf(d.blocked, 9) < dt && !d.inCurve) {
    if (d.granted) d.granted = false, release(i);
    planner.penalize(Lanes::edge(d.next), 40);
    if (d.job == Job::Wander) chooseNext(i);
    d.ticket = 0;
    ++stats.replans;
  }
}

void Traffic::move(int i, float dt, bool near) {
  Driver& d = d_[i];
  Vehicle& c = (*v_)[i];
  const CarDims& D = Vehicles::dims(c.kind);
  if (d.next < 0) {                              // al borde de lo cargado: vuelve a mirar, y si no hay por donde seguir, se va
    chooseNext(i);
    if (d.next < 0) {
      if (d.inCurve || d.s >= lanes.length(d.lane) - 1) { if (c.mission) d.v = 0, d.inCurve = false, d.s = fminf(d.s, lanes.length(d.lane) - .01f); else letGo(i); return; }
      d.granted = false;
    }
  }
  d.s += d.v * dt;
  d.dlat += clampf(d.dlatTo - d.dlat, -dt * fminf(1.7f, .15f + d.v * .38f), dt * fminf(1.7f, .15f + d.v * .38f));
  if (!d.inCurve && d.s >= lanes.length(d.lane)) {
    if (d.granted) {
      d.s -= lanes.length(d.lane);
      d.inCurve = true;
    } else
      d.s = lanes.length(d.lane) - .01f, d.v = 0;
  }
  if (d.inCurve && d.s >= d.curve.len) {
    const Lane l = d.next;
    const float s = d.s - d.curve.len;
    if (d.job == Job::Bus) d.ipath = (int16_t)(d.ipath + 1 < line_[d.busLine].n ? d.ipath + 1 : d.ipath), d.stop = d.stop >= 0 && stop_[d.stop].lane == l ? d.stop : (int8_t)-1;
    else if (d.npath && d.ipath + 1 < d.npath) ++d.ipath;
    enterLane(i, l, s);
  }
  V3 dir, f;
  if (d.inCurve) {
    f = d.curve.at(d.s, &dir);
    if (fabsf(d.dlat) > .01f) f = f + V3{-dir.z, 0, dir.x} * d.dlat * (1 - d.s / d.curve.len);
    if (d.s > d.curve.len * .98f) d.dlat = 0;
  } else
    f = lanes.at(d.lane, d.s, lanes.offset(d.lane) + d.dlat, &dir);
  const float base = D.frontZ - D.rearZ;
  V3 q{f.x - d.rear.x, 0, f.z - d.rear.z};
  const float l = sqrtf(q.x * q.x + q.z * q.z);
  q = l > .01f ? q * (1 / l) : V3{dir.x, 0, dir.z};
  const float yaw = atan2f(q.x, q.z), old = c.yaw;
  const V3 r = f - q * base;
  float yf = f.y, yr = d.rear.y + (f.y - d.rear.y) * fminf(1, d.v * dt / base + .02f);
  if (near) {
    GroundHit g;
    if (c_->ground(f.x, f.z, f.y + 1.3f, g)) yf = g.y, c.mat = g.mat;
    if (c_->ground(r.x, r.z, f.y + 1.8f, g) && fabsf(g.y - f.y) < 2) yr = g.y;
  }
  d.rear = {r.x, yr, r.z};
  c.yaw = yaw;
  const V3 up = norm({q.x * base, yf - yr, q.z * base});
  const float k = -D.rearZ / base;
  const V3 prev = c.p;
  c.p = {r.x + q.x * -D.rearZ, yr + (yf - yr) * k, r.z + q.z * -D.rearZ};
  c.p.y = prev.y + (c.p.y - prev.y) * (fabsf(c.p.y - prev.y) > .6f ? 1 : fminf(1, dt * 16));
  const V3 n = norm(cross(up, {q.z, 0, -q.x}));
  c.n = norm(lerp(c.n, n, fminf(1, dt * 10)));
  c.v = q * d.v;
  c.yawRate = dt > 0 ? wrap(yaw - old) / dt : 0;
  c.steer = clampf(wrap(atan2f(dir.x, dir.z) - yaw) / carTune(c.kind).steer, -1, 1);
  c.spin = fmodf(c.spin + d.v * dt / D.wheelR, 2 * PI);
  c.bodyPitch += ((c.brake > 0 ? fminf(d.v, 4) * .007f : -c.throttle * .02f) - c.bodyPitch) * fminf(1, dt * 5);
  c.bodyRoll += (clampf(c.yawRate * d.v * .006f, -.05f, .05f) - c.bodyRoll) * fminf(1, dt * 5);
  c.lean = c.kind == CarKind::Moto ? clampf(-c.yawRate * d.v / 9.8f, -.6f, .6f) : 0;
  uint8_t li = c.lights & (CL_HEAD | CL_SIREN);
  if (c.brake > 0) li |= CL_BRAKE;
  if (d.granted || d.inCurve || lanes.stopAt(d.lane) - d.s < 32) li |= d.turn > .5f ? CL_LEFT : d.turn < -.5f ? CL_RIGHT : 0;
  if (d.dlatTo < -1 || (d.laneT > 3 && d.dlat > .5f)) li |= CL_LEFT;
  if (d.pause > 0 || d.arrived || (d.laneT > 3 && d.dlat < -.5f)) li |= CL_RIGHT;
  c.lights = li;
  // La reserva del cruce termina cuando sale la cola
  if (!d.inCurve && !d.granted && d.s > D.length * .5f + D.frontZ + .5f) release(i);
}

void Traffic::recover(int i, float dt, const Context& ctx) {
  Driver& d = d_[i];
  Vehicle& c = (*v_)[i];
  release(i);
  d.v = 0;
  c.lights = (uint8_t)((c.lights & CL_HEAD) | CL_LEFT | CL_RIGHT);
  if (c.dead() || c.flooded || c.aturdido > 0 || c.libre) {   // averiado, sin conocimiento o dando vueltas
    c.throttle = 0, c.brake = 1;
    if (c.libre) d.recover += dt;
    return;
  }
  d.recover += dt;
  if (v_->suave ? c.still < .4f && d.recover < 1 : c.still < 1.2f && d.recover < 2) {
    c.throttle = 0, c.brake = 1, c.steer *= .9f;
    return;
  }
  const CarDims& D = Vehicles::dims(c.kind);
  const V3 f = c.p + c.fwd() * D.frontZ;
  float s;
  Lane l = lanes.nearest(f, 40, &s);
  if (l < 0) return;
  V3 dir;
  lanes.at(l, s, 0, &dir);
  float e = wrap(atan2f(dir.x, dir.z) - c.yaw);
  if (fabsf(e) > PI / 2 && !lanes.E(l).oneway) {  // mirando al otro lado: el carril contrario le sirve
    l = (Lane)(l ^ 2);
    s = lanes.length(l) - s;
    lanes.at(l, s, 0, &dir);
    e = wrap(atan2f(dir.x, dir.z) - c.yaw);
  }
  // Lleva un buen rato maniobrando, casi siempre porque los demas no le dejan sitio: si nadie lo ve, aparece ya colocado un poco mas alla;
  // si lo ven, se conforma con estar mas o menos encarado. Si no, la calle entera se queda parada detras de el
  const bool antes = mision && c.police, late = d.recover > (v_->suave ? 5 : 16) && !antes;   // en mision, las patrullas maniobran como siempre
  if (!antes && d.recover > (v_->suave ? 4 : 9) && (int)(d.recover * 2) != (int)((d.recover - dt) * 2) && hiddenFrom(ctx, c.p, 5))
    for (float k = 0; k < 60; k += 8) for (float q : {s + k, s - k}) {
      if (q < 6 || q > lanes.stopAt(l) - 9) continue;
      const V3 at = lanes.at(l, q, lanes.offset(l), &dir);
      bool free = v_->clearSpot(at, D.length * .5f + 3, i) && !(caravana && caravana->close(at, D.length * .5f + 3)) && hiddenFrom(ctx, at, 4);
      for (int j = 0; j < Vehicles::kMax && free; ++j) if (j != i && d_[j].on && !d_[j].inCurve && d_[j].lane == l && fabsf(d_[j].s - q) < D.length + 7) free = false;
      if (!free) continue;
      c.p = at - dir * D.frontZ, c.yaw = atan2f(dir.x, dir.z), c.v = {}, c.yawRate = 0;
      return;                                    // en la siguiente imagen se engancha por el camino normal
    }
  const V3 on = lanes.at(l, s, lanes.offset(l));
  const float lat = (f.x - on.x) * -dir.z + (f.z - on.z) * dir.x, along = (f.x - on.x) * dir.x + (f.z - on.z) * dir.z;
  // `along`: junto a un cruce el punto mas cercano es el principio del carril, que puede estar a varios
  // metros. Si se enganchara desde ahi, el coche saltaria hasta el.
  if (fabsf(e) < (late ? 1.25f : .75f) && fabsf(lat) < (late ? 6.f : 4.6f) && fabsf(along) < (late ? 2.4f : .7f) && s < (late ? lanes.length(l) - .3f : lanes.stopAt(l) - .5f) && (c.still > .4f || late)) {
    // Vuelve al carril desde donde esta: el desvio lateral se corrige andando
    d.rear = c.p + c.fwd() * D.rearZ;
    d.dlat = lat, d.dlatTo = 0;
    d.recover = d.blocked = d.wait = 0;
    c.mode = CarMode::Rail;
    c.slip = 0;
    if (d.tries < 200 && ++d.tries > 2 && !antes) c.pasa = 5;
    const bool ok = d.job == Job::Wander;
    enterLane(i, l, s);
    if (!ok) {  // recalcula su ruta desde aqui
      if (d.job == Job::Bus) d.job = Job::Wander, d.busLine = -1;
      else if (d.npath) {
        const uint16_t last = d.path[d.npath - 1];
        const WEdge& E = w_->edge[last >> 1];
        const float ts = d.goalS;
        const int n = planner.find(l, s, last >> 1, last & 1 ? E.len - E.trimB - ts : E.trimA + ts, false, d.path, RoutePlanner::kMaxPath);
        d.npath = (int16_t)n, d.ipath = 0;
        chooseNext(i);
      }
    }
    return;
  }
  // Maniobra: alterna marcha atras y adelante hasta encararse
  const bool back = fmodf(d.recover, 5) > 3.1f;
  c.brake = 0;
  c.throttle = back ? -.55f : .45f;
  const V3 aim = lanes.at(l, fminf(s + 7, lanes.length(l)), lanes.offset(l)) - c.p;
  const float to = wrap(atan2f(aim.x, aim.z) - c.yaw);
  c.steer = clampf(back ? -to * 1.4f : to * 1.4f, -1, 1);
  if (fabsf(c.speed()) > 4.5f) c.throttle = 0, c.brake = .5f;
}

bool Traffic::hiddenFrom(const Context& c, V3 p, float r) const {
  if (c.fill) return true;
  const float d = sqrtf(dist2(c.camera, p));
  if (d < 42) return false;
  if (!c.gfx->visible({p.x, p.y + 1, p.z}, r)) return true;
  return d > 235 || (c_->ray(c.camera, {p.x, p.y + 1.6f, p.z}) < .98f && d > 60);
}
void Traffic::letGo(int i) {
  const Driver& d = d_[i];
  Vehicle& c = (*v_)[i];
  release(i);
  if (c.fleet >= 0 && c.mode == CarMode::Rail && !c.dead() && c.driver && c.who == v_->fleet.driver(c.fleet)) {
    Fleet::Car& f = v_->fleet.car[c.fleet];
    const Lane l = d.inCurve ? d.next : d.lane;
    f.health = (uint8_t)c.health, f.paint = c.paint, f.golpes = guardarChapa(c);
    v_->fleet.toLight(c.fleet, l, clampf(d.inCurve ? 0 : d.s, 0, lanes.length(l) - .5f), fmaxf(d.v, lanes.E(l).speed * .7f));
  }
  d_[i] = Driver{};
  v_->remove(i);
}
void Traffic::embody(int i, int id) {
  Vehicle& c = (*v_)[i];
  const Fleet::Car& f = v_->fleet.car[id];
  const int who = v_->fleet.driver(id);
  c.health = f.health, c.fuel = (float)f.fuel / 255, c.fleet = (int16_t)id, c.who = (int16_t)who, c.driver = (uint8_t)(1 + who % 254);
  ponerChapa(c, f.golpes, id), c.saludVista = c.health;
  v_->fleet.activate(id, i);
  if (v_->fleet.vida) v_->fleet.vida[who].busy = (uint8_t)Busy::Wheel;
  if (!folk || c.police || c.kind == CarKind::Bus || c.kind == CarKind::Truck || c.kind == CarKind::Ambulance || c.kind == CarKind::Taxi) return;
  // No todos van solos: a veces les acompana alguien de casa o un amigo que tambien tenia el rato libre
  int con;
  const uint32_t dice = vi::hash((uint32_t)who, (uint32_t)ticket_);
  if (dice % 100 >= (folk->vida[who].cita != 0xFFFF ? 70u : c.kind == CarKind::Moto ? 14u : 34u) || !folk->company(who, &con, 1, dice >> 8)) return;
  c.con = (int16_t)con, c.mate = (uint8_t)(1 + con % 254), folk->vida[con].busy = (uint8_t)Busy::Passenger;
}
void Traffic::populate(float dt, const Context& c) {
  spawnT_ -= dt;
  int active = 0, parados = 0;
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (d_[i].on && d_[i].job == Job::Wander) ++active, parados += d_[i].wait > 22;
  int want = std::min(limit, (int)(c.density * limit * ease + .5f));
  want = std::max(std::min(want, 8), want - parados);   // si las avenidas ya no tragan, dejan de llegar carros hasta que se despejen
  if (guests) want = std::max(std::min(want, 5), want - guests * 2);  // las patrullas ocupan el sitio, no se suman
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Driver& d = d_[i];
    if (!d.on || d.job != Job::Wander) continue;
    Vehicle& k = (*v_)[i];
    const float q = sqrtf(dist2(k.p, c.focus));
    const bool stuck = d.blocked > 38 || (k.mode == CarMode::Loose && d.recover > 25);
    // Un nudo que no se deshace en minuto y medio se aclara en cuanto nadie lo ve
    if (d.blocked > 90 && q > 16 && !c.gfx->visible({k.p.x, k.p.y + 1, k.p.z}, 8)) { ++stats.recycled, letGo(i), --active; continue; }
    if (q > 290 || (((stuck && q > 45) || (active > want && q > 110) || q > 215) && hiddenFrom(c, k.p, 6))) {
      if (stuck) ++stats.recycled;
      letGo(i);
      --active;
    }
  }
  if (caravana && caravana->on && caravana->v) { swap(c, active); if (!caravana->calm) return; }
  if (spawnT_ > 0 || active >= want) return;
  spawnT_ = .1f;
  const float sp = sqrtf(c.vel.x * c.vel.x + c.vel.z * c.vel.z), lead = sp > 8 ? 2.2f : 0;
  const float a = rng_.r(0, 2 * PI), r = rng_.r(c.fill ? 10 : 62, sp > 18 ? 230 : 170);  // conduciendo, aparecen mas adelante
  const V3 p{c.focus.x + cosF(a) * r + c.vel.x * lead, c.focus.y, c.focus.z + sinF(a) * r + c.vel.z * lead};
  float s;
  Lane l = lanes.nearest(p, 45, &s);
  if (l < 0) return;
  // En la autopista la mayoria de los sitios son de ella, no de la calle que pasa debajo
  const float fy = c.focus.y;
  float hs, hl;
  if (const int h = w_->nearestEdge(p.x, p.z, 26, &hs, &hl, fy); h >= 0 && w_->edge[h].cls == WC_HIGHWAY && rng_.f() < .75f) {
    const WEdge& H = w_->edge[h];
    const int back = hl < 0 && !H.oneway;
    l = Lanes::make(h, back, 0), s = clampf(back ? H.len - H.trimB - hs : hs - H.trimA, 0, lanes.length(l));
  }
  const WEdge& E = lanes.E(l);
  if (!E.oneway && rng_.f() < .5f) l = (Lane)(l ^ 2), s = lanes.length(l) - s;
  if (E.lanes > 1) l = (Lane)((l & ~1) | rng_.i(2));
  if (s > lanes.stopAt(l) - 12 || s < 6 || E.cls == WC_RAMP) return;
  const V3 at = lanes.at(l, s, lanes.offset(l));
  if (!hiddenFrom(c, at, 4) || sqrtf(dist2(at, c.focus)) < (c.fill ? 9 : 58)) return;
  const int id = v_->fleet.pick(at, E.cls == WC_HIGHWAY ? -1 : E.zone, c.focus, 320, rng_.u());
  if (id < 0) return;
  const ModelKind k = v_->fleet.kind(id);
  if (!spotFree(l, s, Vehicles::dims(k).length)) return;
  if (E.hw < 2.9f && !menudo(k) && rng_.f() < .75f) return;
  // El caracter es de quien conduce: siempre el mismo
  const float y = vi::hash01((uint32_t)v_->fleet.driver(id), 0x7E);
  Temper t = y < .5f ? Temper::Normal : y < .68f ? Temper::Cautious : y < .84f ? Temper::Impatient : y < .92f ? Temper::Distracted : Temper::Pro;
  if (k == CarKind::Truck || k == CarKind::Van || k == CarKind::Taxi || k == CarKind::Police || k == CarKind::Ambulance || k == CarKind::Bus) t = Temper::Pro;
  const Fleet::Car& f = v_->fleet.car[id];
  const int made = create(k, f.paint, l, s, t, Job::Wander);
  if (made < 0) return;
  embody(made, id);
}
// Cambio de nivel, en el sitio: el coche ligero que se acerca pasa a tener cuerpo completo, y el completo que se aleja lo deja
void Traffic::swap(const Context& c, int active) {
  const float sl = c.vel.x * c.vel.x + c.vel.z * c.vel.z;
  const V3 sweep = c.playerCar >= 0 && sl > 25 ? c.vel * 1.6f : V3{};
  const float s2 = fmaxf(1e-3f, sweep.x * sweep.x + sweep.z * sweep.z);
  auto away = [&](V3 p) {                        // al volante cuenta lo que va a tener delante
    const V3 r = p - c.focus;
    const float k = clampf((r.x * sweep.x + r.z * sweep.z) / s2, 0, 1), x = r.x - sweep.x * k, z = r.z - sweep.z * k;
    return sqrtf(x * x + z * z);
  };
  int parados = 0;                               // si las avenidas ya no tragan, dejan de tomar cuerpo mas carros hasta que se despejen
  for (int i = 0; i < Vehicles::kMax; ++i) parados += d_[i].on && d_[i].job == Job::Wander && d_[i].wait > 22;
  const int tope = std::max(std::min(limit, 8), limit - parados), most = guests ? std::max(std::min(tope, 6), tope - guests * 2) : tope;
  reach_ = clampf(reach_ + (active > most ? -.4f : active < most - 3 ? .06f : 0), 26, 48);
  for (int i = 0, done = 0; i < Vehicles::kMax && done < 2; ++i) {
    const Driver& d = d_[i];
    const Vehicle& k = (*v_)[i];
    if (!d.on || d.job != Job::Wander || k.mode != CarMode::Rail || k.fleet < 0 || k.dead() || !k.driver || k.who != v_->fleet.driver(k.fleet) || d.scare > 0 || d.recover > 0 || d.pause > 0 || fabsf(d.dlat) > .3f || d.next < 0) continue;
    if (caravana->calm || away(k.p) < reach_ + 14 || !caravana->room()) continue;
    const int id = k.fleet;
    const Driver was = d;
    const ModelKind kind = k.kind;
    letGo(i);
    if (caravana->adopt(id, v_->fleet.kind(id), was.lane, was.next, was.s, was.v, was.inCurve ? &was.curve : nullptr, &was.rear)) --active;
    (void)kind, ++done;
  }
  for (int z = 0; z < 2 && active < most + 2; ++z) {
    int best = -1;
    float bd = reach_;
    for (int i = 0; i < Caravana::kMax; ++i) if (const auto& q = caravana->v[i]; q.id >= 0 && !q.curve && q.next >= 0 && q.d < bd) bd = q.d, best = i;
    if (best < 0) return;
    const Caravana::Coche q = caravana->v[best];
    const ModelKind k = v_->fleet.kind(q.id);
    const float y = vi::hash01((uint32_t)v_->fleet.driver(q.id), 0x7E);
    Temper t = y < .5f ? Temper::Normal : y < .68f ? Temper::Cautious : y < .84f ? Temper::Impatient : y < .92f ? Temper::Distracted : Temper::Pro;
    if (k == CarKind::Truck || k == CarKind::Van || k == CarKind::Taxi || k == CarKind::Police || k == CarKind::Ambulance || k == CarKind::Bus) t = Temper::Pro;
    const int i = create(k, v_->fleet.car[q.id].paint, q.lane, q.s, t, Job::Wander);
    if (i < 0) return;
    caravana->v[best].id = -1, ++caravana->stats.promoted;
    if (q.placed) d_[i].rear = q.rear, (*v_)[i].yaw = q.yaw, (*v_)[i].p = q.p;
    d_[i].v = q.v, d_[i].next = q.next, d_[i].turn = q.turn, d_[i].curve = q.c, d_[i].wait = q.wait;
    embody(i, q.id), ++active;
  }
}
bool Traffic::busWaits(int i) const {  // tiene parada mas adelante en este mismo carril
  const Driver& d = d_[i];
  for (int k = 0; k < nstop_; ++k)
    if (k != d.stop && stop_[k].lane == d.lane && stop_[k].s > d.s - 2) return true;
  return false;
}
float Traffic::lineAt(int line, int k) const {
  const Line& L = line_[line];
  float at = 0;
  for (int j = 0; j < L.n; ++j) {
    if (L.path[j] == Lanes::edge(stop_[k].lane) * 2 + Lanes::dir(stop_[k].lane)) return at + stop_[k].s;
    at += lanes.length(Lanes::make(L.path[j] >> 1, L.path[j] & 1, 0)) + 16;
  }
  return -1;
}
int Traffic::nextStop(int car, float* meters) const {
  const Driver& d = d_[car];
  if (d.job != Job::Bus || d.busLine < 0) return -1;
  const Line& L = line_[d.busLine];
  float here = d.s, best = 1e9f;
  for (int j = 0; j < d.ipath; ++j) here += lanes.length(Lanes::make(L.path[j] >> 1, L.path[j] & 1, 0)) + 16;
  int k = -1;
  for (int i = 0; i < nstop_; ++i) {
    if (stop_[i].lane < 0 || i == d.stop) continue;
    float q = lineAt(d.busLine, i);
    if (q < 0) continue;
    q -= here;
    if (q < 2) continue;
    if (q < best) best = q, k = i;
  }
  if (meters) *meters = best;
  return k;
}
void Traffic::dumpLines() const {  // diagnostico: que hace cada autobus
  for (const Bus& b : bus_) {
    printf("  autobus %d: coche %d, %d tramos por delante", b.line, b.car, line_[b.line].n);
    if (b.car >= 0) printf(" (%.0f, %.0f) v %.1f carril %d proxima %d espera %.0f", (*v_)[b.car].p.x, (*v_)[b.car].p.z, d_[b.car].v, d_[b.car].lane, nextStop(b.car, nullptr), d_[b.car].wait);
    puts("");
  }
}
int Traffic::seguir(Lane l, uint16_t* out, int n, int max) const {
  while (n < max) {
    Lane o[8];
    const int k = lanes.outgoing(l, o, 8);
    float best = -1e9f;
    int pick = -1;
    for (int i = 0; i < k; ++i) {
      const WEdge& E = lanes.E(o[i]);
      const int code = Lanes::edge(o[i]) * 2 + Lanes::dir(o[i]);
      bool again = false;
      for (int j = 0; j < n; ++j) again |= out[j] == code;
      const float q = (E.cls == WC_AVENUE ? 3.f : E.hw > 3.8f ? 1.f : -2.f) - fabsf(lanes.turn(l, o[i])) * 1.4f + (E.name == lanes.E(l).name ? 1.5f : 0) - (again ? 5.f : 0);
      if (q > best) best = q, pick = i;
    }
    if (pick < 0 || Lanes::edge(o[pick]) == Lanes::edge(l)) break;
    l = o[pick];
    out[n++] = (uint16_t)(Lanes::edge(l) * 2 + Lanes::dir(l));
  }
  return n;
}
void Traffic::buses(float dt, const Context& c) {
  // Quien espera en un paradero no espera mucho: el siguiente autobus sale de la vuelta de la esquina y pasa por alli
  int waited = -1;
  for (int k = 0; k < nstop_; ++k) if (stop_[k].lane >= 0 && dist2(stop_[k].p, c.focus) < 81) waited = k;
  if (waited >= 0) for (const Bus& b : bus_) if (b.car >= 0 && (d_[b.car].stop == waited || nextStop(b.car, nullptr) == waited)) { waited = -1; break; }
  for (Bus& b : bus_) {
    Line& L = line_[b.line];
    if (b.car >= 0) {
      Driver& d = d_[b.car];
      if (!d.on || d.job != Job::Bus) { b.car = -1; continue; }
      const Vehicle& k = (*v_)[b.car];
      if (sqrtf(dist2(k.p, c.focus)) > 235 && k.driver && !k.mission) { letGo(b.car), b.car = -1, b.t = 3; continue; }   // vuelve a ser solo un numero
      if (d.ipath > 8) { memmove(L.path, L.path + d.ipath - 1, (size_t)(L.n - d.ipath + 1) * 2), L.n -= d.ipath - 1, d.ipath = 1; }
      if (L.n - d.ipath < 12 && L.n) L.n = seguir(Lanes::make(L.path[L.n - 1] >> 1, L.path[L.n - 1] & 1, 0), L.path, L.n, 40);
      continue;
    }
    if ((b.t -= dt) > 0) continue;
    b.t = waited >= 0 ? .6f : 2.5f;
    // Una avenida de los alrededores, fuera de la vista
    int pick = -1, seen = 0;
    w_->edgesIn(c.focus.x - 215, c.focus.z - 215, c.focus.x + 215, c.focus.z + 215, [&](int e) {
      const WEdge& E = w_->edge[e];
      if ((E.cls == WC_AVENUE || E.hw > 4.2f) && lanes.length(Lanes::make(e, 0, 0)) > 34 && rng_.i(++seen) == 0) pick = e;
    });
    if (pick < 0) continue;
    Lane l = Lanes::make(pick, w_->edge[pick].oneway ? 0 : (int)(rng_.u() >> 7 & 1), w_->edge[pick].lanes > 1 ? 1 : 0);
    const float at = lanes.length(l) * .5f;
    const V3 p = lanes.at(l, at, lanes.offset(l));
    const float q = sqrtf(dist2(p, c.focus));
    if (q > 215 || q < (c.fill ? 14 : 62) || !hiddenFrom(c, p, 8) || !spotFree(l, at, 12)) continue;
    uint16_t* const out = L.path;
    int n = 0;
    if (waited >= 0) {                           // con parada en el paradero donde se espera
      const BusStop& w = stop_[waited];
      static uint16_t way[RoutePlanner::kMaxPath];
      n = planner.find(l, at, Lanes::edge(w.lane), lanes.E(w.lane).trimA + (Lanes::dir(w.lane) ? lanes.length(w.lane) - w.s : w.s), false, way, RoutePlanner::kMaxPath, nullptr, Lanes::dir(w.lane));
      if (!n || n > 30) continue;
      memcpy(out, way, (size_t)n * 2);
      l = Lanes::make(out[0] >> 1, out[0] & 1, Lanes::idx(l));
    } else out[n++] = (uint16_t)(Lanes::edge(l) * 2 + Lanes::dir(l));
    L.n = seguir(Lanes::make(out[n - 1] >> 1, out[n - 1] & 1, 0), out, n, 40);
    if (L.n < 3) continue;
    const int id = v_->fleet.find(CarKind::Bus, p, 0);   // un autobus del parque, con su conductor
    if (id < 0) continue;
    const int i = create(v_->fleet.kind(id), v_->fleet.car[id].paint, l, at, Temper::Pro, Job::Wander);
    if (i < 0) continue;
    embody(i, id);
    d_[i].job = Job::Bus, d_[i].busLine = (int8_t)b.line, d_[i].ipath = 0;
    chooseNext(i);
    b.car = i;
  }
}
int Traffic::busAt(int k) const {
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (d_[i].on && d_[i].job == Job::Bus && d_[i].stop == k && d_[i].pause > 0) return i;
  return -1;
}
bool Traffic::route(int i, V3 to) {
  Driver& d = d_[i];
  float ts;
  const Lane t = lanes.nearest(to, 80, &ts);
  if (t < 0 || d.lane < 0) return false;         // sin calle cerca, o el coche mismo aun no esta en ninguna
  const WEdge& E = lanes.E(t);
  const float along = Lanes::dir(t) ? E.len - E.trimB - ts : E.trimA + ts;
  float m;
  int n = planner.find(d.lane, d.s + 4, Lanes::edge(t), along, false, d.path, RoutePlanner::kMaxPath, &m, E.oneway || (d.job == Job::Emergency && !mision) ? -1 : Lanes::dir(t));   // con prisa, por el lado de la calle que sea
  if (!n) n = planner.find(d.lane, d.s + 4, Lanes::edge(t), along, false, d.path, RoutePlanner::kMaxPath, &m);
  if (!n || n > RoutePlanner::kMaxPath) return false;
  d.npath = (int16_t)n, d.ipath = 0;
  d.goalS = clampf(d.path[n - 1] & 1 ? E.len - E.trimB - along : along - E.trimA, 6, lanes.stopAt(t) - 1);
  d.arrived = false;
  if (!d.inCurve && !d.granted) chooseNext(i);
  return true;
}
int Traffic::spawnGoto(ModelKind k, int paint, V3 from, V3 to, Job job, Temper t) {
  float s;
  Lane l = lanes.nearest(from, 80, &s);
  if (l < 0) return -1;
  if (lanes.E(l).lanes > 1) l = (Lane)(l | 1);
  s = clampf(s, 6, fmaxf(6, lanes.stopAt(l) - 9));
  for (int tries = 0; tries < 6 && !v_->clearSpot(lanes.at(l, s, lanes.offset(l)), 4); ++tries) s = clampf(s + (tries & 1 ? -9.f : 9.f) * (tries / 2 + 1), 6, fmaxf(6, lanes.stopAt(l) - 9));
  const int i = create(k, paint, l, s, t, job);
  if (i < 0) return -1;
  d_[i].v = 0;
  if (!route(i, to)) {
    if (!vi::mundo->loaded(to.x, to.z)) {        // el destino aun no esta cargado: espera a que le marquen el primer trozo del camino
      d_[i].npath = d_[i].ipath = 0, d_[i].goalS = -1, d_[i].pause = 1.5f;
      return i;
    }
    d_[i] = Driver{};
    v_->remove(i);
    return -1;
  }
  return i;
}

void Traffic::update(float dt, const Context& c, const Obstacle* obs, int nobs) {
  ++frame_;
  lights(dt);
  if (frame_ % 30 == 0) planner.decay(dt * 30);
  for (Avoid& a : avoid_) a.t = fmaxf(0, a.t - dt);
  for (Pass& q : pass_) if (q.car >= 0) {        // reservas de quien ya no esta en ese cruce: encadenando tramos de pocos metros no le da tiempo a soltarlas
    Driver& d = d_[q.car];
    q.t = d.v < .3f && !d.inCurve && d.granted && d.lane == q.from ? q.t + dt : 0;
    if (q.t > 6) { d.granted = false, d.ticket = 0, q = Pass{}; continue; }   // tenia paso y no puede usarlo: que pase otro
    if (!d.on || (d.lane != q.from && d.lane != q.to && lanes.startNode(d.lane) != q.node)) q = Pass{};
  }
  stats.near = stats.mid = stats.active = stats.maxWait = 0;
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Driver& d = d_[i];
    if (!d.on) continue;
    Vehicle& v = (*v_)[i];
    if (v.mode == CarMode::Player || v.mode == CarMode::None) {
      release(i);
      d = Driver{};
      continue;
    }
    ++stats.active;
    if (c.night > .25f || c.rain > .4f) v.lights |= CL_HEAD; else v.lights &= (uint8_t)~CL_HEAD;
    if (v.mode == CarMode::Loose && d.job == Job::Police) {
      release(i);
      continue;
    }
    if (v.mode == CarMode::Loose) {
      recover(i, dt, c);
      continue;
    }
    v.pasa = fmaxf(0, v.pasa - dt), v.empuje = fmaxf(0, v.empuje - dt * .4f);
    const float q = sqrtf(dist2(v.p, c.focus));
    // Tres niveles: cerca se simula todo; a media distancia, sin obstaculos sueltos ni
    // apoyo exacto; lejos, un frame de cada dos.
    const bool near = q < 72, mid = q < 140;
    near ? ++stats.near : mid ? ++stats.mid : 0;
    if (!mid && ((frame_ + i) & 1)) continue;
    const float h = mid ? dt : dt * 2;
    if (nsiren && ((frame_ + i) & 7) == 0 && d.job != Job::Emergency && !d.inCurve)  // deja paso a quien viene detras con sirena
      for (int k = 0; k < nsiren; ++k) {
        const V3 r = v.p - siren[k].p;
        const float al = r.x * siren[k].f.x + r.z * siren[k].f.z;
        const float same = siren[k].f.x * sinF(v.yaw) + siren[k].f.z * cosF(v.yaw);  // -1: viene de frente
        if (al < 3 || al > 38 || fabsf(r.x * siren[k].f.z - r.z * siren[k].f.x) > (same > 0 ? 5 : 8) || fabsf(same) < .6f) continue;
        if (d.yield <= 0) ++stats.yielded;
        d.yield = 1.4f;
        if (d.dlatTo >= 0 && (lanes.E(d.lane).lanes < 2 || Lanes::idx(d.lane))) d.dlatTo = .95f;
        break;
      }
    think(i, h, c, obs, q < 95 ? nobs : 0);
    move(i, h, near);
  }
  if (!caravana) v_->fleet.update(dt, c.hour, c.day, c.focus);   // con caravana, en Session::fondo
  populate(dt, c);
  for (int k = 0; c.fill && k < 16; ++k) spawnT_ = 0, populate(0, c);
  buses(dt, c);
}
}  // namespace gp4
