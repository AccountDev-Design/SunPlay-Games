#include "game/gameplay/gps.h"
#include <algorithm>
#include <cstring>
namespace gp4 {
static float gx(const WGNode& n) { return (float)n.x * .5f; }
static float gz(const WGNode& n) { return (float)n.z * .5f; }
bool Gps::begin(Traffic* t) {
  t_ = t, w_ = t->lanes.w;
  const int N = w_->ngnode, E = w_->ngedge;
  if (!line && !(line = (Pt*)bigAlloc(kMaxLine * sizeof(Pt)))) return false;
  if (first_) return clear(), true;              // otro ya las ha preparado
  {
    first_ = (uint16_t*)bigAlloc(2 * (size_t)(N + 1)), adj_ = (uint16_t*)bigAlloc(4 * (size_t)E), cost_ = (uint16_t*)bigAlloc(2 * (size_t)N), prev_ = (uint16_t*)bigAlloc(2 * (size_t)N);
    done_ = (uint8_t*)bigAlloc((size_t)N / 8 + 1), heap_ = (Item*)bigAlloc(kHeap * sizeof(Item));
  }
  if (!line || !first_ || !adj_ || !cost_ || !prev_ || !done_ || !heap_) return false;
  memset(first_, 0, 2 * (size_t)(N + 1));
  for (int e = 0; e < E; ++e) ++first_[w_->gedge[e].a + 1], ++first_[w_->gedge[e].b + 1];
  for (int i = 0; i < N; ++i) first_[i + 1] = (uint16_t)(first_[i + 1] + first_[i]);
  for (int e = 0; e < E; ++e) adj_[first_[w_->gedge[e].a]++] = (uint16_t)e, adj_[first_[w_->gedge[e].b]++] = (uint16_t)e;
  for (int i = N; i > 0; --i) first_[i] = first_[i - 1];
  first_[0] = 0;
  clear();
  return true;
}
void Gps::set(V3 q, const char* s) {
  to = q, name = s ? s : "", on = true;
  wait_ = 0, n = 0, off_ = 0, suelta();
}
void Gps::push(int node, uint32_t f) {
  if (nheap_ >= kHeap) return;
  heap_[nheap_++] = {(uint16_t)std::min<uint32_t>(f, 65535), (uint16_t)node};
  std::push_heap(heap_, heap_ + nheap_, [](const Item& a, const Item& b) { return a.f > b.f; });
}
void Gps::start(V3 p, float heading, bool driving) {
  if (turno_ && turno_ != this) { wait_ = .1f; return; }   // esta buscando otro
  ++plans, at_ = p, drove_ = driving, recta_ = false, expanded = 0;
  const float direct = sqrtf((p.x - to.x) * (p.x - to.x) + (p.z - to.z) * (p.z - to.z));
  if (direct < (driving ? 25.f : 90.f)) {        // cerca: en linea recta, sin rodear por la calzada
    recta_ = true, suelta(), n = 2, first = 0, line[0] = {p.x, p.z}, line[1] = {to.x, to.z}, name_[0] = name_[1] = 0;
    return;
  }
  // Se sale por el cruce que queda por delante, no por el que se acaba de dejar atras
  const V3 f{sinF(heading), 0, cosF(heading)};
  float best = 1e18f;
  from_ = -1;
  // En una calle de un solo sentido, siempre por el cruce hacia el que va, mire a donde mire el coche: si no, al maniobrar la ruta cambiaba de lado a cada rato
  V3 sale = p;
  bool unica = false, delante = false;           // delante: el destino esta mas alla en esta misma calle
  if (float s, st; driving) {
    if (const int e = w_->nearestEdge(p.x, p.z, 12, &s, nullptr, p.y); e >= 0 && w_->edge[e].oneway && s > 8 && w_->edge[e].len - s > 8) {
      const WPt& q = w_->pt[w_->edge[e].firstPt + w_->edge[e].npt - 1u];
      sale = {q.x, q.y, q.z}, unica = true, delante = w_->nearestEdge(to.x, to.z, 30, &st) == e && st > s;
    }
  }
  for (int i = 0; i < w_->ngnode; ++i) {
    const float dx = gx(w_->gnode[i]) - sale.x, dz = gz(w_->gnode[i]) - sale.z, d2 = dx * dx + dz * dz;
    if (d2 > 400 * 400) continue;
    const float d = sqrtf(d2), k = d * (driving && !unica && d > 6 ? 1.6f - .6f * (dx * f.x + dz * f.z) / d : 1);
    if (k < best) best = k, from_ = i;
  }
  if (to.x != meta_.x || to.z != meta_.z) {      // el mismo destino, el mismo cruce: no se busca otra vez
    meta_ = to;
    goal_ = w_->nearestNode(to.x, to.z);
    // Si el cruce mas cercano es el fondo de un callejon, puede haber un muro entre los dos: mejor la calle que pasa por delante
    if (goal_ >= 0 && first_[goal_ + 1] - first_[goal_] == 1) {
      const auto lejos = [&](float x, float z) { return (x - to.x) * (x - to.x) + (z - to.z) * (z - to.z); };
      float cerca = lejos(gx(w_->gnode[goal_]), gz(w_->gnode[goal_]));
      for (int e = 0, fondo = goal_; e < w_->ngedge; ++e) {
        const WGEdge& E = w_->gedge[e];
        if (E.a == fondo || E.b == fondo) continue;
        const float ax = gx(w_->gnode[E.a]), az = gz(w_->gnode[E.a]), ux = gx(w_->gnode[E.b]) - ax, uz = gz(w_->gnode[E.b]) - az;
        const float t = clampf(((to.x - ax) * ux + (to.z - az) * uz) / fmaxf(ux * ux + uz * uz, 1e-6f), 0, 1), d = lejos(ax + ux * t, az + uz * t);
        if (d < cerca) cerca = d, goal_ = t < .5f ? E.a : E.b;
      }
    }
  }
  if (delante) goal_ = from_, meta_ = {-1, 0, -1};
  busca_ = from_ >= 0 && goal_ >= 0;
  if (!busca_) return;
  turno_ = mia_ = this;
  memset(cost_, 255, 2 * (size_t)w_->ngnode), memset(done_, 0, (size_t)w_->ngnode / 8 + 1);
  nheap_ = 0, cost_[from_] = 0, prev_[from_] = 0xFFFF;
  push(from_, 0);
}
bool Gps::step(int budget) {
  const float tx = gx(w_->gnode[goal_]), tz = gz(w_->gnode[goal_]);
  while (budget-- > 0) {
    if (!nheap_) return true;
    std::pop_heap(heap_, heap_ + nheap_, [](const Item& a, const Item& b) { return a.f > b.f; });
    const int u = heap_[--nheap_].node;
    if (done_[u >> 3] >> (u & 7) & 1) continue;
    done_[u >> 3] |= (uint8_t)(1 << (u & 7)), ++expanded;
    if (u == goal_) return true;
    for (int k = first_[u]; k < first_[u + 1]; ++k) {
      const WGEdge& E = w_->gedge[adj_[k]];
      const bool back = E.b == u && E.a != u;
      if (back && (E.flags & 1) && drove_) continue;                    // a pie no hay direcciones prohibidas
      const int v = back ? E.a : E.b;
      if (done_[v >> 3] >> (v & 7) & 1) continue;
      const uint32_t c = cost_[u] + (uint32_t)((float)E.len * 1.25f / (drove_ ? fmaxf(4, (float)E.speed * .125f) : 3.f)) + 12;   // largo en octavos -> decimas; cada cruce, 1,2 s
      if (c >= cost_[v] || c > 65000) continue;
      cost_[v] = (uint16_t)c, prev_[v] = adj_[k];
      const float dx = gx(w_->gnode[v]) - tx, dz = gz(w_->gnode[v]) - tz;
      push(v, c + (uint32_t)(sqrtf(dx * dx + dz * dz) * 10 / (drove_ ? 17.f : 3.2f)));
    }
  }
  return false;
}
int Gps::codos(int e, bool vuelta, Pt out[2]) const {
  int lo = 0, hi = w_->ncurva;
  while (lo < hi) { const int m = (lo + hi) / 2; if (w_->curva[m].tramo < e) lo = m + 1; else hi = m; }
  if (lo >= w_->ncurva || w_->curva[lo].tramo != e) return 0;
  const WCurva& q = w_->curva[lo];
  const WGNode &a = w_->gnode[w_->gedge[e].a], &b = w_->gnode[w_->gedge[e].b];
  const float ax = gx(a), az = gz(a), ux = gx(b) - ax, uz = gz(b) - az;
  const Pt p{ax + ux / 3 + (float)q.ax * .75f, az + uz / 3 + (float)q.az * .75f}, r{ax + ux * 2 / 3 + (float)q.bx * .75f, az + uz * 2 / 3 + (float)q.bz * .75f};
  out[0] = vuelta ? r : p, out[1] = vuelta ? p : r;
  return 2;
}
void Gps::finish() {
  suelta(), n = 0, first = 0;
  if (goal_ != from_ && !(done_[goal_ >> 3] >> (goal_ & 7) & 1)) {    // sin camino: al menos, hacia donde queda
    recta_ = true, n = 2, line[0] = {at_.x, at_.z}, line[1] = {to.x, to.z}, name_[0] = name_[1] = 0;
    return;
  }
  int len = 1;
  Pt k[2];
  for (int u = goal_; u != from_; ++len) { const int e = prev_[u]; len += codos(e, false, k); const WGEdge& E = w_->gedge[e]; u = E.a == u && E.b != u ? E.b : E.a; }
  // Si no cabe entera, se guarda el principio: al avanzar se vuelve a calcular
  const int most = kMaxLine - 2, skip = len > most ? len - most : 0;
  n = len - skip + 1;
  int i = n - 1, u = goal_, s = 0;
  for (;;) {
    if (s++ >= skip) line[i] = {gx(w_->gnode[u]), gz(w_->gnode[u])}, name_[i] = u == from_ ? (uint16_t)0 : w_->gedge[prev_[u]].name, --i;
    if (u == from_ || i < 1) break;
    const int e = prev_[u];
    const WGEdge& E = w_->gedge[e];
    u = E.a == u && E.b != u ? E.b : E.a;
    for (int c = codos(e, E.a != u, k); c-- > 0 && i > 0;) if (s++ >= skip) line[i] = k[c], name_[i] = E.name, --i;
    if (i < 1) break;
  }
  line[0] = {at_.x, at_.z}, name_[0] = 0;
  if (!skip && n < kMaxLine) {                   // el ultimo cruce puede quedar pasado el destino: se corta delante de el
    if (n > 1) {
      const Pt a = line[n - 2], b = line[n - 1];
      const float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz, t = l2 > 1 ? ((to.x - a.x) * dx + (to.z - a.z) * dz) / l2 : 1;
      if (t < 1 && fabsf((to.x - a.x) * dz - (to.z - a.z) * dx) < 25 * sqrtf(l2)) { if (t > 0) line[n - 1] = {a.x + dx * t, a.z + dz * t}; else --n; }
    }
    line[n] = {to.x, to.z}, name_[n] = 0, ++n;
  }
}
int Gps::goalDir() const {
  if (n < 3 || recta_) return -1;
  const int e = w_->nearestEdge(to.x, to.z, 60);
  if (e < 0) return -1;
  const WEdge& E = w_->edge[e];
  const WPt &a = w_->pt[E.firstPt], &b = w_->pt[E.firstPt + E.npt - 1u];
  const Pt &p = line[n - 3], &q = line[n - 2];
  return (q.x - p.x) * (b.x - a.x) + (q.z - p.z) * (b.z - a.z) >= 0 ? 0 : 1;
}
void Gps::update(float dt, V3 p, float heading, bool driving) {
  if (!on) return;
  wait_ -= dt;
  if (busca_) { if (step(500)) finish(); if (busca_) return; }
  if (driving != drove_) n = 0, wait_ = 0;       // a pie y en coche no se va igual
  if (n < 2) {
    meters = sqrtf((p.x - to.x) * (p.x - to.x) + (p.z - to.z) * (p.z - to.z)), turn = 0, turnIn = 0, turnStreet = "";
    if (wait_ <= 0) start(p, heading, driving), wait_ = 1.5f;
    if (n < 2) return;
  }
  if (recta_) line[0] = {p.x, p.z}, first = 0;   // linea recta: sale siempre de quien camina
  // Avanza por la linea: el segmento mas cercano de los proximos
  float best = 1e9f, bt = 0;
  int bi = first;
  for (int i = first; i < n - 1 && i < first + 16; ++i) {
    const float dx = line[i + 1].x - line[i].x, dz = line[i + 1].z - line[i].z, l2 = dx * dx + dz * dz;
    const float t = l2 > 0 ? clampf(((p.x - line[i].x) * dx + (p.z - line[i].z) * dz) / l2, 0, 1) : 0;
    const float ex = line[i].x + dx * t - p.x, ez = line[i].z + dz * t - p.z, d = ex * ex + ez * ez;
    if (d < best) best = d, bi = i, bt = t;
  }
  first = bi;
  off_ = best > 34 * 34 ? off_ + dt : 0;
  const float away = sqrtf((to.x - p.x) * (to.x - p.x) + (to.z - p.z) * (to.z - p.z));
  if (((off_ > 1.2f || (first > 380 && n > 440)) && wait_ <= 0) || (recta_ && away > 140 && wait_ <= 0)) {   // se ha salido de la ruta, o se acaba el trozo que cabia
    off_ = 0, wait_ = 2;
    start(p, heading, driving);
    return;
  }
  // Lo que queda y el primer giro claro
  meters = 0, turn = 2, turnIn = 0, turnStreet = "";
  bool found = false;
  for (int i = first; i < n - 1; ++i) {
    const float dx = line[i + 1].x - line[i].x, dz = line[i + 1].z - line[i].z, l = sqrtf(dx * dx + dz * dz);
    meters += i == first ? l * (1 - bt) : l;
    if (found || i + 2 >= n || l < .5f) continue;
    // Giro acumulado en los 20 m siguientes: una esquina pueden ser varios cruces seguidos
    float a = 0, run = 0, px = dx / l, pz = dz / l;
    int k = i + 1;
    for (; k < n - 1 && run < 20; ++k) {
      const float qx = line[k + 1].x - line[k].x, qz = line[k + 1].z - line[k].z, ql = sqrtf(qx * qx + qz * qz);
      if (ql < .3f) continue;
      a += atan2f(pz * qx / ql - px * qz / ql, px * qx / ql + pz * qz / ql);
      px = qx / ql, pz = qz / ql, run += ql;
    }
    if (fabsf(a) > .7f) found = true, turn = a > 0 ? 1 : -1, turnIn = meters, turnStreet = w_->str(w_->street[name_[k < n ? k : n - 1]]);
  }
  if (meters < away) meters = away;              // a pocos pasos la ruta por la calzada puede ser nula
  if (!found) turnIn = meters;
  if (driving && first < n - 1) {
    const float lx = line[first + 1].x - line[first].x, lz = line[first + 1].z - line[first].z, l = sqrtf(lx * lx + lz * lz);
    if (l > .5f && meters > 40 && first > 0 && (lx * sinF(heading) + lz * cosF(heading)) / l < -.6f) turn = 3, turnIn = 0;
  }
}
}  // namespace gp4
