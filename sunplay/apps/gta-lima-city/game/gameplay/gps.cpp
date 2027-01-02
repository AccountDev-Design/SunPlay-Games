#include "game/gameplay/gps.h"
#include <algorithm>
#include <cstring>
namespace gp4 {
static float flat(V3 a, V3 b) { const float x = a.x - b.x, z = a.z - b.z; return sqrtf(x * x + z * z); }
bool Gps::begin(Traffic* t) {
  t_ = t, w_ = t->lanes.w;
  const int N = w_->numCruces();
  if (!line && !(line = (Pt*)bigAlloc(kMaxLine * sizeof(Pt)))) return false;
  if (!cost_) cost_ = (uint16_t*)bigAlloc(2 * (size_t)N), prev_ = (uint32_t*)bigAlloc(4 * (size_t)N), done_ = (uint8_t*)bigAlloc((size_t)N / 8 + 1), heap_ = (Item*)bigAlloc(kHeap * sizeof(Item));
  if (!line || !cost_ || !prev_ || !done_ || !heap_) return false;
  clear();
  return true;
}
void Gps::clear() {
  on = false, n = 0, name = "", suelta(), lejana_ = false;
  if (w_) const_cast<WorldData*>(w_)->noPide(quien_);
}
void Gps::set(V3 q, const char* s) {
  to = q, name = s ? s : "", on = true;
  wait_ = 0, n = 0, off_ = 0, suelta(), lejana_ = false, espera_ = 0;
}
void Gps::pide(V3 p) {
  WorldData& w = const_cast<WorldData&>(*w_);
  if (flat(p, to) < kPasillo) w.pidePasillo(quien_, p.x, p.z, to.x, to.z, kMeta);
  else w.pidePasillo(quien_, to.x, to.z, to.x, to.z, kMeta);
}
const char* Gps::calle(uint32_t o) const {
  if (!(o & kMain)) return w_->str(o);
  const Hoja* h = w_->hojaDe((int)(o >> 16 & 0x7FFF));
  return h && (int)(o & 0xFFFF) < h->ncalle ? h->str + h->calle[o & 0xFFFF].texto : "";
}
void Gps::push(int node, uint32_t f) {
  if (nheap_ >= kHeap) return;
  heap_[nheap_++] = {(uint16_t)std::min<uint32_t>(f, 65535), (uint16_t)node};
  std::push_heap(heap_, heap_ + nheap_, [](const Item& a, const Item& b) { return a.f > b.f; });
}
void Gps::start(V3 p, float heading, bool driving, bool sigue) {
  if (turno_ && turno_ != this) { wait_ = .1f; return; }   // esta buscando otro
  at_ = p, drove_ = driving, recta_ = false;
  const float direct = sqrtf((p.x - to.x) * (p.x - to.x) + (p.z - to.z) * (p.z - to.z));
  if (direct < (driving ? 25.f : 90.f)) {        // cerca: en linea recta, sin rodear por la calzada
    ++plans, expanded = 0;
    recta_ = true, lejana_ = false, suelta(), n = 2, first = 0, line[0] = {p.x, p.z}, line[1] = {to.x, to.z}, name_[0] = name_[1] = 0;
    return;
  }
  // Las calles de donde se sale y las del destino tienen que haber llegado. Si tardan mas de un segundo y medio, se sale con lo que haya
  pide(p);
  if (!w_->tengo(p.x - 300, p.z - 300, p.x + 300, p.z + 300) || (!w_->cubierto(quien_) && (espera_ += .1f) < 2.f)) { wait_ = .1f; return; }
  espera_ = 0, ++plans, expanded = 0, ncabo_ = 0, salidas_ = 0;
  bool delante = false;                          // el destino esta mas alla en esta misma calle
  if (sigue && n > 2) {                          // un cruce de la propia ruta, entre 30 y 250 m por delante: lo que hay hasta el no cambia
    float l = 0;
    V3 u = p;
    for (int i = first + 1; i < n - 1 && ncabo_ < kCabo && l < 250; ++i) {
      const V3 q{line[i].x, p.y, line[i].z};
      l += flat(u, q), u = q;
      cabo_[ncabo_] = line[i], caboN_[ncabo_++] = name_[i];
      if (l < 30) continue;
      int mejor = -1;
      float bd = 9;                              // la red principal redondea al metro
      w_->hojasCerca(q.x - 4, q.z - 4, q.x + 4, q.z + 4, [&](const Hoja& h) { for (int k = 0; k < h.nnode; ++k) { const float dx = h.X(k) - q.x, dz = h.Z(k) - q.z, d = dx * dx + dz * dz; if (d < bd) bd = d, mejor = (int)h.base + k; } });
      if (mejor >= 0) { from_ = mejor; goto meta; }
    }
    ncabo_ = 0;
  }
  {
  // Se sale por el cruce que queda por delante, no por el que se acaba de dejar atras
  const V3 f{sinF(heading), 0, cosF(heading)};
  float best = 1e18f;
  from_ = -1;
  // En una calle de un solo sentido, siempre por el cruce hacia el que va, mire a donde mire el coche: si no, al maniobrar la ruta cambiaba de lado a cada rato
  V3 sale = p;
  bool unica = false;
  if (float s, st; driving) {
    if (const int e = w_->nearestEdge(p.x, p.z, 12, &s, nullptr, p.y); e >= 0 && w_->edge[e].oneway && s > 8 && w_->edge[e].len - s > 8) {
      const WPt& q = w_->pt[w_->edge[e].firstPt + w_->edge[e].npt - 1u];
      sale = {q.x, q.y, q.z}, unica = true, delante = w_->nearestEdge(to.x, to.z, 30, &st) == e && st > s;
    }
  }
  w_->hojasCerca(sale.x - 400, sale.z - 400, sale.x + 400, sale.z + 400, [&](const Hoja& h) {
    for (int i = 0; i < h.nnode; ++i) {
      const float dx = h.X(i) - sale.x, dz = h.Z(i) - sale.z, d2 = dx * dx + dz * dz;
      if (d2 > 400 * 400) continue;
      const float d = sqrtf(d2), k = d * (driving && !unica && d > 6 ? 1.6f - .6f * (dx * f.x + dz * f.z) / d : 1);
      if (k < best) best = k, from_ = (int)h.base + i;
    }
  });
  }
meta:
  if (to.x != meta_.x || to.z != meta_.z || vuelta_ != w_->vuelta) {      // el mismo destino con las mismas hojas, el mismo cruce: no se busca otra vez
    meta_ = to;
    goal_ = w_->nearestNode(to.x, to.z);
    // Si el cruce mas cercano es el fondo de un callejon, puede haber un muro entre los dos: mejor la calle que pasa por delante
    const Hoja* hg = goal_ < 0 ? nullptr : w_->hojaDeCruce(goal_);
    if (const int l = hg ? goal_ - (int)hg->base : 0; hg && hg->first[l + 1] - hg->first[l] == 1) {
      const auto lejos = [&](float x, float z) { return (x - to.x) * (x - to.x) + (z - to.z) * (z - to.z); };
      const int fondo = goal_;
      float cerca = lejos(hg->X(l), hg->Z(l));
      w_->hojasCerca(to.x - 300, to.z - 300, to.x + 300, to.z + 300, [&](const Hoja& h) {
        for (int e = 0; e < h.nedge; ++e) {
          const WGEdge& E = h.edge[e];
          const float ax = h.X(E.a), az = h.Z(E.a), ux = h.X(E.b) - ax, uz = h.Z(E.b) - az;
          const float t = clampf(((to.x - ax) * ux + (to.z - az) * uz) / fmaxf(ux * ux + uz * uz, 1e-6f), 0, 1), d = lejos(ax + ux * t, az + uz * t);
          if (d >= cerca) continue;
          const int A = w_->cruceReal(h, E.a), B = w_->cruceReal(h, E.b);
          if (A == fondo || B == fondo || A < 0 || B < 0) continue;
          cerca = d, goal_ = t < .5f ? A : B;
        }
      });
    }
  }
  if (delante) goal_ = from_, meta_ = {-1, 0, -1};
  vuelta_ = w_->vuelta;
  busca_ = from_ >= 0 && goal_ >= 0;
  if (!busca_) return;
  turno_ = mia_ = this;
  unidad_ = direct < (driving ? 14000.f : 5000.f) ? 1 : 4;   // en decimas de segundo caben 108 minutos; de un extremo a otro del mapa hacen falta mas
  memset(cost_, 255, 2 * (size_t)w_->numCruces()), memset(done_, 0, (size_t)w_->numCruces() / 8 + 1);
  nheap_ = 0, cost_[from_] = 0, prev_[from_] = kNada, cerca_ = from_, cercaD_ = 1e18f;
  push(from_, 0);
}
void Gps::mira(int u, int v, uint32_t e, uint32_t c, float tx, float tz) {
  if (v < 0 || v == u || done_[v >> 3] >> (v & 7) & 1) return;
  c = (c + unidad_ - 1) / unidad_ + cost_[u];
  if (c >= cost_[v] || c > 65000) return;
  cost_[v] = (uint16_t)c, prev_[v] = e;
  float x, z;
  w_->sitio(v, x, z);
  push(v, c + (uint32_t)(sqrtf((x - tx) * (x - tx) + (z - tz) * (z - tz)) * 10 / (float)unidad_ / (drove_ ? 17.f : 3.2f)));
}
bool Gps::step(int budget) {
  float tx, tz;
  w_->sitio(goal_, tx, tz);
  auto principal = [&](int u, int m) {           // las avenidas que salen de un cruce de la red principal. A pie no hay direcciones prohibidas
    for (int k = w_->mfirst[m]; k < w_->mfirst[m + 1]; ++k) {
      const WMEdge& E = w_->medge[w_->madj[k]];
      const bool back = E.b == m && E.a != m;
      if (back && (E.flags & 1) && drove_) continue;
      // Un segundo mas que calle a calle: si las dos valen, la que trae las curvas
      mira(u, w_->crucePrincipal(back ? E.a : E.b), kMain | w_->madj[k], drove_ ? E.coste() + 10u : (uint32_t)((float)E.len * (10 / 3.f)) + 12u * E.n + 10u, tx, tz);
    }
  };
  while (budget-- > 0) {
    if (!nheap_ && (done_[goal_ >> 3] >> (goal_ & 7) & 1 || !otraSalida())) return true;
    std::pop_heap(heap_, heap_ + nheap_, [](const Item& a, const Item& b) { return a.f > b.f; });
    const int u = heap_[--nheap_].node;
    if (done_[u >> 3] >> (u & 7) & 1) continue;
    done_[u >> 3] |= (uint8_t)(1 << (u & 7)), ++expanded;
    if (u == goal_) return true;
    float ux, uz;
    w_->sitio(u, ux, uz);
    if (const float d = (ux - tx) * (ux - tx) + (uz - tz) * (uz - tz); d < cercaD_) cercaD_ = d, cerca_ = u;
    if (u >= WorldData::kNodos) { principal(u, u - WorldData::kNodos); continue; }
    const Hoja* h = w_->hojaDeCruce(u);
    if (!h) continue;
    const int l = u - (int)h->base;
    for (int k = h->first[l]; k < h->first[l + 1]; ++k) {
      const WGEdge& E = h->edge[h->adj[k]];
      const bool back = E.b == l && E.a != l;
      if (back && (E.flags & 1) && drove_) continue;                    // a pie no hay direcciones prohibidas
      mira(u, w_->cruceReal(*h, back ? E.a : E.b), (uint32_t)(h - w_->hoja) << 24 | h->adj[k], (uint32_t)((float)E.len * 1.25f / (drove_ ? fmaxf(4, (float)E.speed * .125f) : 3.f)) + 12, tx, tz);   // largo en octavos -> decimas; cada cruce, 1,2 s
    }
    if (const int m = h->principal(l); m >= 0) principal(u, m);
  }
  return false;
}
// Se ha mirado todo lo que alcanza el cruce de salida y es un trozo suelto (una calle que en los datos no llega a tocar la de al lado): se sigue desde el cruce mas
// cercano que no sea de ese trozo. Cuatro intentos
bool Gps::otraSalida() {
  if (expanded > 400 || salidas_ >= 4) return false;
  int mejor = -1;
  float bd = 500 * 500;
  w_->hojasCerca(at_.x - 500, at_.z - 500, at_.x + 500, at_.z + 500, [&](const Hoja& h) {
    for (int i = 0; i < h.nnode; ++i) {
      const int u = (int)h.base + i;
      const float dx = h.X(i) - at_.x, dz = h.Z(i) - at_.z, d = dx * dx + dz * dz;
      if (d < bd && cost_[u] == 65535) bd = d, mejor = u;
    }
  });
  if (mejor < 0) return false;
  ++salidas_, ncabo_ = 0, from_ = mejor, cost_[mejor] = 0, prev_[mejor] = kNada, cerca_ = mejor, cercaD_ = 1e18f;
  push(mejor, 0);
  return true;
}
int Gps::otro(int u, uint32_t e) const {
  int a, b;
  if (e & kMain) { const WMEdge& E = w_->medge[e & ~kMain]; a = w_->crucePrincipal(E.a), b = w_->crucePrincipal(E.b); }
  else { const Hoja& h = w_->hoja[e >> 24]; const WGEdge& E = h.edge[e & 0xFFFFFF]; a = w_->cruceReal(h, E.a), b = w_->cruceReal(h, E.b); }
  return b == u && a != u ? a : a == u ? b : -1;
}
int Gps::puntos(int u, uint32_t e, Pt* out, int max, uint32_t& nombre) const {
  if (e & kMain) {
    const WMEdge& E = w_->medge[e & ~kMain];
    nombre = E.name;
    const WMPaso* p = w_->mpt + E.pts;
    const int n = (int)E.npt, k = std::min<int>(n, max);
    const bool alreves = w_->crucePrincipal(E.a) == u;   // guardados de a hacia b
    float x = w_->mnode[E.a].x, z = w_->mnode[E.a].z;
    for (int i = 0; i < n; ++i) { x += (float)p[i].x * kPasoRed, z += (float)p[i].z * kPasoRed; if (const int j = alreves ? n - 1 - i : i; j < k) out[j] = {x, z}; }
    return k;
  }
  const Hoja& h = w_->hoja[e >> 24];
  const WGEdge& E = h.edge[e & 0xFFFFFF];
  nombre = E.name ? kMain | (uint32_t)h.id << 16 | E.name : 0;
  const WCurva* q = h.codos((int)(e & 0xFFFFFF));
  if (!q || max < 2) return 0;
  const float ax = h.X(E.a), az = h.Z(E.a), ux = h.X(E.b) - ax, uz = h.Z(E.b) - az;
  const Pt p{ax + ux / 3 + (float)q->ax * .75f, az + uz / 3 + (float)q->az * .75f}, r{ax + ux * 2 / 3 + (float)q->bx * .75f, az + uz * 2 / 3 + (float)q->bz * .75f};
  const bool alreves = w_->cruceReal(h, E.a) == u;
  out[0] = alreves ? r : p, out[1] = alreves ? p : r;
  return 2;
}
void Gps::finish() {
  suelta(), n = 0, first = 0, lejana_ = false, corte_ = w_->vuelta;
  int meta = goal_;
  if (goal_ != from_ && !(done_[goal_ >> 3] >> (goal_ & 7) & 1)) {    // sin camino entero: hasta lo mas cerca que se llega, y desde alli se vuelve a mirar
    float ax, az;
    w_->sitio(from_, ax, az);
    if (cerca_ == from_ || cercaD_ > .8f * ((ax - to.x) * (ax - to.x) + (az - to.z) * (az - to.z))) {
      recta_ = true, n = 2, line[0] = {at_.x, at_.z}, line[1] = {to.x, to.z}, name_[0] = name_[1] = 0;
      return;
    }
    meta = cerca_, lejana_ = true;
  }
  // Del final al principio: primero cuantos puntos son, y despues, con el sitio sabido, cuales. Si no caben todos, se guarda el principio
  Pt k[256];
  uint32_t nom = 0;
  int len = 1;
  for (int u = meta; u != from_;) {
    const uint32_t e = prev_[u];
    len += 1 + puntos(u, e, k, 255, nom), lejana_ |= (e & kMain) != 0;
    if ((u = otro(u, e)) < 0) { n = 0; return; }   // no debe pasar
  }
  const int nc = std::max(0, ncabo_ - 1);        // el ultimo del cabo es el cruce de salida, que ya esta en el camino
  const int most = kMaxLine - 2 - nc, skip = len > most ? len - most : 0;
  n = len - skip + 1;
  int i = n - 1, u = meta, s = 0;
  auto pon = [&](float x, float z, uint32_t nm) { if (s++ >= skip && i > 0) line[i] = {x, z}, name_[i] = nm, --i; };
  while (i > 0) {
    float x, z;
    w_->sitio(u, x, z);
    if (u == from_) { pon(x, z, 0); break; }
    const uint32_t e = prev_[u];
    const int c = puntos(u, e, k, 255, nom);
    pon(x, z, nom);
    for (int q = c; q-- > 0;) pon(k[q].x, k[q].z, nom);
    u = otro(u, e);
  }
  line[0] = {at_.x, at_.z}, name_[0] = 0;
  if (nc) {
    memmove(line + 1 + nc, line + 1, sizeof(Pt) * (size_t)(n - 1)), memmove(name_ + 1 + nc, name_ + 1, sizeof name_[0] * (size_t)(n - 1));
    memcpy(line + 1, cabo_, sizeof(Pt) * (size_t)nc), memcpy(name_ + 1, caboN_, sizeof name_[0] * (size_t)nc), n += nc;
  }
  if (skip) lejana_ = true;
  if (!skip && meta == goal_ && n < kMaxLine) {  // el ultimo cruce puede quedar pasado el destino: se corta delante de el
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
  if (busca_) {
    if (vuelta_ != w_->vuelta) suelta(), wait_ = 0;   // han cambiado las hojas a media busqueda: los numeros ya no son los mismos
    else if (step(500)) finish();
    if (busca_) return;
  }
  if (driving != drove_) n = 0, wait_ = 0;       // a pie y en coche no se va igual
  if (n < 2) {
    meters = sqrtf((p.x - to.x) * (p.x - to.x) + (p.z - to.z) * (p.z - to.z)), turn = 0, turnIn = 0, turnStreet = "";
    if (wait_ <= 0) { wait_ = 1.5f; start(p, heading, driving); }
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
  // Lo que se hizo por la red principal se afina segun van llegando las calles de por delante. Mientras, sigue valiendo la linea que hay
  const bool afina = lejana_ && corte_ != w_->vuelta && w_->tengo(p.x - 1100, p.z - 1100, p.x + 1100, p.z + 1100);
  if (((off_ > 1.2f || (first > 380 && n > 440) || afina) && wait_ <= 0) || (recta_ && away > 140 && wait_ <= 0)) {   // se ha salido de la ruta, o se acaba el trozo que cabia
    const bool fuera = off_ > 1.2f || recta_;
    off_ = 0, wait_ = 2;
    start(p, heading, driving, !fuera);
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
    if (fabsf(a) > .7f) found = true, turn = a > 0 ? 1 : -1, turnIn = meters, turnStreet = calle(name_[k < n ? k : n - 1]);
  }
  if (meters < away) meters = away;              // a pocos pasos la ruta por la calzada puede ser nula
  if (!found) turnIn = meters;
  if (driving && first < n - 1) {
    const float lx = line[first + 1].x - line[first].x, lz = line[first + 1].z - line[first].z, l = sqrtf(lx * lx + lz * lz);
    if (l > .5f && meters > 40 && first > 0 && (lx * sinF(heading) + lz * cosF(heading)) / l < -.6f) turn = 3, turnIn = 0;
  }
}
}  // namespace gp4
