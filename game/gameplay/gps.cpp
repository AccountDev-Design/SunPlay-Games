#include "game/gameplay/gps.h"
#include <cstring>
namespace gp4 {
bool Gps::begin(Traffic* t) {
  t_ = t;
  if (!line) line = (Pt*)bigAlloc(kMaxLine * sizeof(Pt));
  clear();
  return line != nullptr;
}
void Gps::set(V3 q, const char* s) {
  to = q, name = s ? s : "", on = true;
  wait_ = 0, n = 0, off_ = 0;
}
void Gps::plan(V3 p, float heading, bool driving) {
  const Lanes& L = t_->lanes;
  const WorldData& w = *L.w;
  float s, ts;
  n = first = 0, npath_ = 0;
  ++plans;
  Lane a = L.nearest(p, 120, &s), b = L.nearest(to, 200, &ts);
  const float direct = sqrtf((p.x - to.x) * (p.x - to.x) + (p.z - to.z) * (p.z - to.z));
  meters = direct;
  if (!driving && direct < 60) {  // a pie y cerca: en linea recta, sin rodear por la calzada
    line[n++] = {p.x, p.z}, line[n++] = {to.x, to.z};
    return;
  }
  if (a < 0 || b < 0) return;
  if (driving && !L.E(a).oneway) {  // el sentido en el que va el coche, no el lado de la calle
    V3 d;
    L.at(a, s, 0, &d);
    if (d.x * sinf(heading) + d.z * cosf(heading) < 0) a = (Lane)(a ^ 2), s = L.length(a) - s;
  }
  const WEdge& T = L.E(b);
  const float along = Lanes::dir(b) ? T.len - T.trimB - ts : T.trimA + ts;
  float m;
  npath_ = t_->planner.find(a, s, Lanes::edge(b), along, !driving, path_, RoutePlanner::kMaxPath, &m);
  if (driving && (!npath_ || m > 350)) {  // si dar la vuelta ahorra mucho, se propone
    float m2;
    const int k = t_->planner.find(a, s, Lanes::edge(b), along, true, alt_, RoutePlanner::kMaxPath, &m2);
    if (k && (!npath_ || m2 + 250 < m)) memcpy(path_, alt_, sizeof path_[0] * (size_t)k), npath_ = k, m = m2;
  }
  // En pleno cruce la calle mas cercana puede ser una que no interesa: tambien se prueba
  // como si se acabara de llegar por ella, que permite salir por cualquier otra.
  if (driving && !L.E(a).oneway && s < 2) {
    float m2;
    const Lane c = (Lane)(a ^ 2);
    const int k = t_->planner.find(c, L.length(c) - .5f, Lanes::edge(b), along, false, alt_, RoutePlanner::kMaxPath, &m2);
    if (k && (!npath_ || m2 + 15 < m)) memcpy(path_, alt_, sizeof path_[0] * (size_t)k), npath_ = k, m = m2, a = c, s = L.length(c) - .5f;
  }
  if (!npath_) return;
  meters = m;
  auto add = [&](V3 q) {
    if (n < kMaxLine) line[n++] = {q.x, q.z};
  };
  const float sa = Lanes::dir(a) ? L.E(a).len - L.E(a).trimB - s : L.E(a).trimA + s;
  for (int i = 0; i < npath_; ++i) {
    const int e = path_[i] >> 1, d = path_[i] & 1;
    const WEdge& E = w.edge[e];
    float s0 = d ? E.len : 0, s1 = d ? 0 : E.len;
    if (!i) s0 = sa;
    if (i == npath_ - 1) s1 = along;
    add(w.along(e, s0, 0));
    for (int k = 0; k < E.npt; ++k) {
      const WPt& q = w.pt[E.firstPt + (uint32_t)(d ? E.npt - 1 - k : k)];
      if (d ? q.s < s0 - 1 && q.s > s1 + 1 : q.s > s0 + 1 && q.s < s1 - 1) add({q.x, q.y, q.z});
    }
    add(w.along(e, s1, 0));
  }
}
void Gps::update(float dt, V3 p, float heading, bool driving) {
  if (!on) return;
  wait_ -= dt;
  if (driving != drove_) drove_ = driving, n = 0, wait_ = 0;  // a pie y en coche no se va igual
  if (n < 2) {
    if (wait_ <= 0) plan(p, heading, driving), wait_ = 1.5f;
    turn = 0, turnIn = 0, turnStreet = "";
    if (n < 2) return;
  }
  if (!npath_) line[0] = {p.x, p.z}, first = 0;  // linea recta: sale siempre de quien camina
  // Avanza por la linea: el segmento mas cercano de los proximos
  float best = 1e9f, bt = 0;
  int bi = first;
  for (int i = first; i < n - 1 && i < first + 24; ++i) {
    const float dx = line[i + 1].x - line[i].x, dz = line[i + 1].z - line[i].z, l2 = dx * dx + dz * dz;
    const float t = l2 > 0 ? clampf(((p.x - line[i].x) * dx + (p.z - line[i].z) * dz) / l2, 0, 1) : 0;
    const float ex = line[i].x + dx * t - p.x, ez = line[i].z + dz * t - p.z, d = ex * ex + ez * ez;
    if (d < best) best = d, bi = i, bt = t;
  }
  first = bi;
  off_ = best > 24 * 24 ? off_ + dt : 0;
  if ((off_ > 1.2f || (!npath_ && driving)) && wait_ <= 0) {  // se ha salido de la ruta
    off_ = 0;
    wait_ = 2;
    plan(p, heading, driving);
    return;
  }
  // Lo que queda y el primer giro claro
  meters = 0, turn = 2, turnIn = 0, turnStreet = "";
  bool found = false;
  for (int i = first; i < n - 1; ++i) {
    const float dx = line[i + 1].x - line[i].x, dz = line[i + 1].z - line[i].z, l = sqrtf(dx * dx + dz * dz);
    meters += i == first ? l * (1 - bt) : l;
    if (found || i + 2 >= n || l < .5f) continue;
    // Giro acumulado en los 16 m siguientes: una esquina son varios segmentos cortos
    float a = 0, run = 0, px = dx / l, pz = dz / l;
    for (int k = i + 1; k < n - 1 && run < 16; ++k) {
      const float qx = line[k + 1].x - line[k].x, qz = line[k + 1].z - line[k].z, ql = sqrtf(qx * qx + qz * qz);
      if (ql < .3f) continue;
      a += atan2f(pz * qx / ql - px * qz / ql, px * qx / ql + pz * qz / ql);
      px = qx / ql, pz = qz / ql, run += ql;
    }
    if (fabsf(a) > .7f) found = true, turn = a > 0 ? 1 : -1, turnIn = meters;
  }
  const float away = sqrtf((to.x - p.x) * (to.x - p.x) + (to.z - p.z) * (to.z - p.z));
  if (meters < away) meters = away;  // a pocos pasos la ruta por la calzada puede ser nula
  if (!found) turnIn = meters;
  if (driving && first < n - 1) {
    const float lx = line[first + 1].x - line[first].x, lz = line[first + 1].z - line[first].z, l = sqrtf(lx * lx + lz * lz);
    if (l > .5f && meters > 40 && (lx * sinf(heading) + lz * cosf(heading)) / l < -.6f) {
      turn = 3, turnIn = 0;
      return;
    }
  }
  if (found) {  // calle a la que se gira
    float acc = 0;
    for (int i = 0; i < npath_; ++i) {
      const WEdge& E = t_->lanes.w->edge[path_[i] >> 1];
      acc += E.len;
      if (i && acc > 0) {
        const V3 q = t_->lanes.w->along(path_[i] >> 1, path_[i] & 1 ? E.len : 0, 0);
        const float dx = q.x - p.x, dz = q.z - p.z;
        if (fabsf(sqrtf(dx * dx + dz * dz) - turnIn) < 22) {
          turnStreet = t_->lanes.w->str(E.name);
          break;
        }
      }
    }
  }
}
}  // namespace gp4
