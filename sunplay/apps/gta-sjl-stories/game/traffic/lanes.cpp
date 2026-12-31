#include "game/traffic/lanes.h"
#include <algorithm>
#include <cstdlib>
namespace gp4 {
V3 Curve::at(float s, V3* dir) const {
  const float t = len > 0 ? clampf(s / len, 0, 1) : 0, u = 1 - t;
  if (dir) *dir = norm((p[1] - p[0]) * (u * u) + (p[2] - p[1]) * (2 * u * t) + (p[3] - p[2]) * (t * t));
  return p[0] * (u * u * u) + p[1] * (3 * u * u * t) + p[2] * (3 * u * t * t) + p[3] * (t * t * t);
}
void Curve::set(V3 a, V3 da, V3 b, V3 db) {
  const V3 d = b - a;
  const float l = gp4::len(d), k = l * (dot(da, db) < -.5f ? .68f : .39f);
  p[0] = a, p[1] = a + da * k, p[2] = b - db * k, p[3] = b;
  len = 1;
  float s = 0;
  V3 q = a;
  for (int i = 1; i <= 10; ++i) {
    const V3 r = at(i * .1f);
    s += gp4::len(r - q);
    q = r;
  }
  len = fmaxf(s, .1f);
}
bool Lanes::begin(const WorldData* d) {
  w = d;
  if (!len_) len_ = (float*)bigAlloc((size_t)d->nedge * 4), stop_ = (float*)bigAlloc((size_t)d->nedge * 8);
  if (!len_ || !stop_) return false;
  return refresh(), true;
}
void Lanes::refresh() {
  for (int e = 0; e < w->nedge; ++e) {
    const WEdge& E = w->edge[e];
    if (!E.npt) { len_[e] = 1, stop_[e * 2] = stop_[e * 2 + 1] = 1; continue; }
    len_[e] = fmaxf(1, E.len - E.trimA - E.trimB);
    for (int k = 0; k < 2; ++k) {
      const WNode& n = w->node[k ? E.a : E.b];
      const bool zebra = E.kerb && n.narms >= 3 && (n.type == WN_SIGNAL || (n.type == WN_STOP && E.cls == WC_AVENUE));
      stop_[e * 2 + k] = fmaxf(len_[e] - (zebra ? 5.2f : .6f), len_[e] * .4f);
    }
  }
}
float Lanes::offset(const WEdge& e, int i) {
  // Los anchos son los medidos entre fachadas: el carril se ajusta a cada calle
  if (e.oneway) return e.lanes > 1 ? (i ? e.hw * .5f : -e.hw * .5f) : 0;
  if (e.lanes > 1) return i ? e.hw * .74f : e.hw * .26f;
  return fminf(1.62f, e.hw * .46f);
}
V3 Lanes::at(Lane l, float s, float lat, V3* dir) const {
  const WEdge& e = E(l);
  const bool back = Lanes::dir(l);
  V3 d;
  const V3 p = w->along(edge(l), back ? e.len - e.trimB - s : e.trimA + s, back ? -lat : lat, &d);
  if (dir) *dir = norm(back ? d * -1.f : d);
  return p;
}
void Lanes::curve(Lane a, Lane b, Curve& c) const {
  V3 da, db;
  const V3 p = at(a, length(a), offset(a), &da), q = at(b, 0, offset(b), &db);
  c.set(p, da, q, db);
}
int Lanes::around(int n, int arm, int out) const {
  const WNode& N = w->node[n];
  if (N.narms < 2) return arm;
  auto dir = [&](int m) {                        // hacia donde sale ese brazo, un poco mas alla del cruce
    const int ar = w->arm[N.firstArm + m], e = ar >> 1;
    const float s = fminf(9, w->edge[e].len * .5f);
    const V3 p = w->along(e, ar & 1 ? w->edge[e].len - s : s, 0);
    return atan2f(p.z - N.z, p.x - N.x);
  };
  const float a = dir(arm);
  int best = arm;
  float bd = 1e9f;
  for (int m = 0; m < N.narms; ++m) {
    if (m == arm) continue;
    float d = (dir(m) - a) * (float)out;
    while (d <= 0) d += 2 * PI;
    while (d > 2 * PI) d -= 2 * PI;
    if (d < bd) bd = d, best = m;
  }
  return best;
}
int Lanes::armOf(int n, int e, int end) const {
  const WNode& k = w->node[n];
  for (int i = 0; i < k.narms; ++i)
    if (w->arm[k.firstArm + i] == e * 2 + end) return i;
  return 0;
}
float Lanes::turn(Lane a, Lane b) const {
  V3 da, db;
  at(a, length(a), 0, &da), at(b, 0, 0, &db);
  return atan2f(da.z * db.x - da.x * db.z, da.x * db.x + da.z * db.z);
}
int Lanes::outgoing(Lane l, Lane* out, int max) const {
  const int n = endNode(l), from = edge(l);
  const WNode& k = w->node[n];
  int c = 0;
  const bool fast = w->air(from);
  for (int i = 0; i < k.narms; ++i) {
    const int ar = w->arm[k.firstArm + i], e = ar >> 1, end = ar & 1;
    const WEdge& E = w->edge[e];
    if (!E.npt) continue;
    if (E.oneway && end) continue;           // el tramo termina aqui: direccion prohibida
    if (e == from && k.narms > 1) continue;  // sin cambios de sentido, salvo fondo de saco
    const Lane base = make(e, end, 0);
    const float t = turn(l, base);
    if (fast && w->air(e) && fabsf(t) > 1.1f) continue;  // de la autopista se sale por la derecha y sin dar la vuelta
    // Izquierda al carril interior, derecha al exterior, recto conserva el carril.
    const int i2 = E.lanes < 2 ? 0 : E.cls == WC_HIGHWAY ? (this->E(l).cls == WC_HIGHWAY ? idx(l) : 1) : t > .6f ? 0 : t < -.6f ? 1 : this->E(l).lanes < 2 ? 1 : idx(l);
    if (c < max) out[c++] = (Lane)(base + i2);
  }
  // Ni una salida: calles que en los datos acaban en otra de direccion prohibida, o la siguiente no esta cargada. Se da la vuelta; si tampoco se puede, se
  // sigue por la que haya. Un coche nunca se queda sin camino
  for (int pasada = 0; pasada < 2 && !c; ++pasada)
    for (int i = 0; i < k.narms && !c; ++i) {
      const int ar = w->arm[k.firstArm + i], e = ar >> 1, end = ar & 1;
      if (w->edge[e].npt && (pasada || !w->edge[e].oneway)) out[c++] = make(e, end, 0);
    }
  return c;
}
Lane Lanes::nearest(V3 p, float maxD, float* s) const {
  float t, lat;
  int e = w->nearestEdge(p.x, p.z, fminf(maxD, 14), &t, &lat, p.y);  // encima de un tablero
  if (e < 0 || !w->air(e)) e = w->nearestEdge(p.x, p.z, maxD, &t, &lat);
  if (e < 0) return -1;
  const WEdge& E = w->edge[e];
  const int d = E.oneway || lat >= 0 ? 0 : 1;
  if (s) *s = clampf(d ? E.len - E.trimB - t : t - E.trimA, 0, len_[e]);
  return make(e, d, E.lanes > 1 && fabsf(lat) > 3.5f ? 1 : 0);
}

bool RoutePlanner::begin(const Lanes* l) {
  l_ = l;
  n_ = l->w->nedge * 2;
  if (!cost_) {
    cost_ = (float*)bigAlloc((size_t)n_ * 4), jam_ = (float*)bigAlloc((size_t)n_ * 2);
    prev_ = (int16_t*)bigAlloc((size_t)n_ * 2), done_ = (uint8_t*)bigAlloc((size_t)n_);
    end_ = (float(*)[2])bigAlloc((size_t)n_ * 8), link_ = (Link*)bigAlloc((size_t)n_ * sizeof(Link)), heap_ = (Item*)bigAlloc(kHeap * sizeof(Item));
  }
  if (!cost_ || !jam_ || !prev_ || !done_ || !link_ || !heap_ || !end_) return false;
  return refresh(), true;
}
void RoutePlanner::link(int u) {
  const WorldData& w = *l_->w;
  const WEdge& E = w.edge[u >> 1];
  for (int i = 0; i < kOut; ++i) link_[u].to[i] = -1, link_[u].turn[i] = 0;
  if (!E.npt) return;
  const WNode& f = w.node[u & 1 ? E.a : E.b];
  end_[u][0] = f.x, end_[u][1] = f.z;
  if (E.oneway && (u & 1)) return;
  Lane o[kOut];
  const Lane lu = Lanes::make(u >> 1, u & 1, 0);
  const int n = l_->outgoing(lu, o, kOut);
  for (int i = 0; i < n; ++i) link_[u].to[i] = (int16_t)(Lanes::edge(o[i]) * 2 + Lanes::dir(o[i])), link_[u].turn[i] = (int8_t)(l_->turn(lu, o[i]) * 40);
}
void RoutePlanner::penalize(int e, float s) { jam_[e] = fminf(jam_[e] + s, 120); }
void RoutePlanner::decay(float dt) {
  for (int e = 0; e < n_ / 2; ++e) jam_[e] = fmaxf(0, jam_[e] - dt);
}
// A* sobre "tramo + sentido" (2842 estados): cada giro prohibido ya queda fuera. La cota es la distancia recta a la velocidad
// de la autopista: nunca sobrestima, asi que el camino sigue siendo el mas corto.
int RoutePlanner::find(Lane from, float s, int toE, float toS, bool freeStart, uint16_t* out, int max, float* meters, int toDir) {
  const WorldData& w = *l_->w;
  for (int i = 0; i < n_; ++i) cost_[i] = 1e9f, prev_[i] = -1, done_[i] = 0;
  auto speed = [&](int e) { return fmaxf(5, w.edge[e].speed); };
  const int e0 = Lanes::edge(from), d0 = Lanes::dir(from);
  const float L0 = l_->length(from), T = clampf(toS - w.edge[toE].trimA, 0, l_->length(Lanes::make(toE, 0, 0)));
  auto left = [&](int st) { return st & 1 ? T : l_->length(Lanes::make(toE, 0, 0)) - T; };  // lo que sobra tras llegar
  cost_[e0 * 2 + d0] = (L0 - s) / speed(e0);
  if (freeStart && !w.edge[e0].oneway) cost_[e0 * 2 + (d0 ^ 1)] = s / speed(e0);
  // Destino en el mismo tramo y por delante
  if (e0 == toE) {
    const float my = d0 ? L0 - s : s;
    const bool ahead = d0 ? T <= my : T >= my;
    if ((ahead || freeStart) && (toDir < 0 || (ahead ? d0 : d0 ^ 1) == toDir)) {
      out[0] = (uint16_t)(e0 * 2 + (ahead ? d0 : d0 ^ 1));
      if (meters) *meters = fabsf(T - my);
      return 1;
    }
  }
  int goal = -1, nh = 0;
  const auto far = [](const Item& a, const Item& b) { return a.c > b.c; };
  const V3 T3 = w.along(toE, toS, 0);
  if (!w.edge[toE].npt || !w.edge[e0].npt) return 0;
  auto push = [&](int u) {
    if (nh >= kHeap) return;
    if (link_[u].to[0] == kStale) link(u);
    const float dx = end_[u][0] - T3.x, dz = end_[u][1] - T3.z, L = l_->length(Lanes::make(toE, 0, 0));
    heap_[nh++] = {cost_[u] + (u >> 1 == toE ? 0 : fmaxf(0, sqrtf(dx * dx + dz * dz) - L) / 31), (int16_t)u};
    std::push_heap(heap_, heap_ + nh, far);
  };
  push(e0 * 2 + d0);
  if (cost_[e0 * 2 + (d0 ^ 1)] < 1e8f) push(e0 * 2 + (d0 ^ 1));
  while (nh) {
    std::pop_heap(heap_, heap_ + nh, far);
    const int u = heap_[--nh].u;
    if (done_[u]) continue;
    done_[u] = 1;
    if (u >> 1 == toE && prev_[u] >= 0 && (toDir < 0 || (u & 1) == toDir)) {
      goal = u;
      break;
    }
    for (int i = 0; i < kOut; ++i) {
      const int v = link_[u].to[i];
      if (v < 0) break;
      if (done_[v]) continue;
      const float len = l_->length(Lanes::make(v >> 1, 0, 0));
      const float c = cost_[u] + (v >> 1 == toE ? len - left(v) : len) / speed(v >> 1) + (abs(link_[u].turn[i]) > 24 ? 3.5f : 1) + jam_[v >> 1];
      if (c < cost_[v]) {
        cost_[v] = c, prev_[v] = (int16_t)u;
        push(v);
      }
    }
  }
  if (goal < 0) return 0;
  int n = 0;
  for (int u = goal; u >= 0; u = prev_[u]) ++n;
  if (n > max || n > kMaxPath) return 0;
  int i = n;
  for (int u = goal; u >= 0; u = prev_[u]) out[--i] = (uint16_t)u;
  if (meters) {
    float m = n > 1 ? (out[0] == e0 * 2 + d0 ? L0 - s : s) : 0;
    for (int k = 1; k < n; ++k) m += (k == n - 1 ? l_->length(Lanes::make(out[k] >> 1, 0, 0)) - left(out[k]) : l_->length(Lanes::make(out[k] >> 1, 0, 0))) + 16;
    *meters = m;
  }
  return n;
}
}  // namespace gp4
