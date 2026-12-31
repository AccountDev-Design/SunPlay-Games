#include "game/vehicles/siluetas.h"
#include "game/vehicles/boarding.h"
#include "game/vehicles/goma.h"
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
  goma.begin();
  for (int i = 0; i < (int)CarKind::Count; ++i) {
    char s[24];
    snprintf(s, sizeof s, "sh_%s", N[i]);
    set_[i] = common->find(N[i]), shadow_[i] = common->find(s);
    if (!set_[i] || !shadow_[i]) return false;
    const vi::Extra& x = *(const vi::Extra*)common->extra();
    for (int k = 0; k < vi::kPaints; ++k) paintRc_[i][k] = {set_[i]->info->paint[0], x.paint[k]};
  }
  wheel_ = common->find("wheel"), kit_ = common->find("motokit");
  for (int i = 0; i < (int)CarKind::Count; ++i) for (int j = 0; j < set_[i]->levels; ++j) repartirZonas(*set_[i]->lod[j], (CarKind)i);
  if (!destrozos.begin(common, set_[0]->info->paint[0])) return false;
  destrozos.avisos = &impactos;
  clear();
  return wheel_ && kit_;
}
void Vehicles::clear() {
  for (int i = 0; i < kMax; ++i) remove(i);
  debe_ = 0, techo = 99, calma_ = 0, sucesos_ = 0, impactos.n = 0;
  destrozos.clear();
}
int Vehicles::spawn(ModelKind k, int paint, V3 p, float yaw, CarMode m) {
  for (int i = 0; i < kMax; ++i)
    if (v_[i].mode == CarMode::None) {
      v_[i] = Vehicle{}, terreno_[i] = Terreno{};
      v_[i].mode = m, v_[i].kind = k, v_[i].p = p, v_[i].yaw = yaw;
      v_[i].paint = (uint8_t)(paint & (vi::kPaints - 1));
      GroundHit h;
      if (c_->ground(p.x, p.z, p.y + 2, h)) v_[i].p.y = h.y, v_[i].n = h.n, v_[i].mat = h.mat;
      if (m == CarMode::Loose) fleet.makeRoom(p, dims(k).length * .5f + 3);
      return i;
    }
  return -1;
}
void Vehicles::remove(int i) {
  Vehicle& c = v_[i];
  if (Vida* const V = fleet.vida) {               // quien iba dentro queda libre, salvo que el coche siga circulando con el al volante
    if (c.con >= 0 && V[c.con].busy == (uint8_t)Busy::Passenger) V[c.con].busy = (uint8_t)Busy::Free;
    const bool sigue = c.fleet >= 0 && fleet.car[c.fleet].st == Fleet::St::Light && fleet.driver(c.fleet) == c.who;
    if (c.who >= 0 && !sigue && V[c.who].busy == (uint8_t)Busy::Wheel) V[c.who].busy = (uint8_t)Busy::Free;
  }
  if (c.fleet >= 0 && fleet.car && fleet.car[c.fleet].st == Fleet::St::Active && fleet.car[c.fleet].slot == i) {
    if (c.health <= 0 || c.flooded) fleet.wreck(c.fleet);
    else {
      fleet.leave(c.fleet, c.p, c.yaw, c.health, c.fuel, c.paint);
      fleet.car[c.fleet].golpes = guardarChapa(c);
      float lat;  // en mitad de la calzada estorbaria: la grua lo devuelve a su plaza
      const int e = w_->nearestEdge(c.p.x, c.p.z, 14, nullptr, &lat, c.p.y);
      if ((c.libre && c.postura != Postura::Ruedas) || (e >= 0 && fabsf(lat) < w_->edge[e].hw - 1.9f)) fleet.home(c.fleet);
    }
  }
  c = Vehicle{}, terreno_[i] = Terreno{};
}
int Vehicles::bring(int id, V3 p, float yaw, CarMode m) {
  const Fleet::Car& f = fleet.car[id];
  const int i = spawn(fleet.kind(id), f.paint, p, yaw, m);
  if (i < 0) return -1;
  v_[i].fleet = (int16_t)id, v_[i].health = f.health, v_[i].fuel = (float)f.fuel / 255, v_[i].used = f.used;
  ponerChapa(v_[i], f.golpes, id), v_[i].saludVista = v_[i].health;
  fleet.activate(id, i);
  return i;
}
bool Vehicles::parkedNear(V3 p, float r, bool todos) const {
  for (int k = 0; k < fleet.nnear; ++k) {
    const Fleet::Car& f = fleet.car[fleet.near[k]];
    if ((f.st == Fleet::St::Parked || f.st == Fleet::St::Left) && (f.x - p.x) * (f.x - p.x) + (f.z - p.z) * (f.z - p.z) < r * r && fabsf(f.y - p.y) < 3 && (todos || !fleet.visiting(fleet.near[k]))) return true;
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
// Camino a pie hasta la puerta de un vehiculo, sin atravesarlo ni tropezar con los que tenga pegados. Devuelve el siguiente punto.
// Se busca el recorrido entero mas corto por las esquinas de todos: ir paso a paso puede llevar a un hueco sin salida entre dos coches
V3 Vehicles::around(int i, V3 from, V3 to) const {
  constexpr int kBox = 4, kNode = kBox * 4 + 2;
  struct Box { V3 p, f, s; float w, l, in; } box[kBox];     // w y l: donde se apoya quien rodea; in: lo que no se pisa de ancho
  int nb = 0;
  auto add = [&](int k) {
    const Vehicle& c = v_[k];
    const CarDims& D = dims(c.kind);
    box[nb++] = {c.p, c.fwd(), c.side(), D.width * .5f + .34f, D.length * .5f + .36f, D.width * .5f + .22f};
  };
  auto cuts = [&](const Box& B, V3 a, V3 b, float slack = 0) {   // el tramo atraviesa el coche? slack: cuanto puede rozarlo
    a = a - B.p, b = b - B.p;
    float t0 = 0, t1 = 1;
    for (int k = 0; k < 2; ++k) {
      const V3& e = k ? B.f : B.s;
      const float o = a.x * e.x + a.z * e.z, d = b.x * e.x + b.z * e.z - o, h = (k ? B.l - .14f : B.in) - slack;
      if (fabsf(d) < 1e-5f) { if (fabsf(o) > h) return false; continue; }
      const float u = (-h - o) / d, v = (h - o) / d;
      t0 = fmaxf(t0, fminf(u, v)), t1 = fminf(t1, fmaxf(u, v));
    }
    return t0 < t1 - .01f;
  };
  add(i);
  const V3 q = to - box[0].p;
  box[0].in = fminf(box[0].in, fmaxf(fabsf(q.x * box[0].s.x + q.z * box[0].s.z) - .04f, .1f));   // el destino, junto a la chapa, queda siempre fuera
  const float reach = box[0].l + 7;
  for (int k = 0; k < kMax && nb < kBox; ++k) {
    if (k == i || v_[k].mode == CarMode::None || fabsf(v_[k].p.y - from.y) > 3) continue;
    const V3 d = v_[k].p - box[0].p;
    if (d.x * d.x + d.z * d.z > reach * reach || fabsf(v_[k].speed()) > 1.5f) continue;           // lejos, o de paso
    add(k);
    if (cuts(box[nb - 1], to, to)) --nb;                                                           // tapa la propia puerta: no cuenta
  }
  float rub[kBox];                                         // quien ya esta apretado contra uno puede salir rozandolo
  for (int k = 0; k < nb; ++k) rub[k] = cuts(box[k], from, from) ? fminf(.22f, box[k].in) : 0;
  auto clear = [&](V3 a, V3 b, bool first = false) { for (int k = 0; k < nb; ++k) if (cuts(box[k], a, b, first ? rub[k] : 0)) return false; return true; };
  if (clear(from, to, true)) return to;
  V3 at[kNode] = {to};                                     // 0 es el destino; despues, las esquinas libres
  int n = 1;
  for (int k = 0; k < nb; ++k)
    for (int e = 0; e < 4; ++e) {
      const V3 c = box[k].p + box[k].s * (e & 1 ? box[k].w : -box[k].w) + box[k].f * (e & 2 ? box[k].l : -box[k].l);
      bool open = true;
      for (int o = 0; o < nb && open; ++o) {
        const V3 u = c - box[o].p;
        open = o == k || fabsf(u.x * box[o].s.x + u.z * box[o].s.z) > box[o].w - .12f || fabsf(u.x * box[o].f.x + u.z * box[o].f.z) > box[o].l - .14f;
      }
      if (open) at[n++] = {c.x, from.y, c.z};
    }
  float cost[kNode], best = 1e9f;
  int8_t next[kNode] = {};
  bool done[kNode] = {};
  for (int k = 0; k < n; ++k) cost[k] = k ? 1e9f : 0;
  auto far = [](V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); };
  int step = 0;
  for (int turn = 0; turn < n; ++turn) {                   // desde el destino hacia atras: al llegar a quien anda, ya se sabe por donde seguir
    int k = -1;
    for (int m = 0; m < n; ++m) if (!done[m] && cost[m] < 1e8f && (k < 0 || cost[m] < cost[k])) k = m;
    if (k < 0 || cost[k] >= best) break;
    done[k] = true;
    if (const float d = far(from, at[k]); cost[k] + d < best && clear(from, at[k], true)) best = cost[k] + d, step = d < .16f && k ? next[k] : k;
    for (int m = 1; m < n; ++m) if (const float d = cost[k] + far(at[k], at[m]); !done[m] && d < cost[m] && clear(at[k], at[m])) cost[m] = d, next[m] = (int8_t)k;
  }
  return at[step];
}
V3 Vehicles::seatAt(ModelKind k) {
  if (k.model < kModels) { const int16_t* s = catalogue.card[k.model].seat; return {(float)s[0] * .001f, (float)s[1] * .001f, (float)s[2] * .001f}; }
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
  else if (which && catalogue.trimovil(c.kind)) o = {which & 1 ? -.27f : .27f, .12f, dims(c.kind).rearZ + .30f};   // mototaxi: los pasajeros van detras, en su banca
  else if (which) {
    if (which & 1) o.x = -o.x;
    if (which >= 2) o.z = catalogue.doors(c.kind).rear() ? fmaxf((float)catalogue.doors(c.kind).zd * .001f + .30f, -.95f) : fmaxf(o.z - .84f, dims(c.kind).rearZ + .28f);
  }
  const M4 f = c.frame() * translate({0, c.bodyY, 0}) * rotX(c.bodyPitch) * rotZ(c.bodyRoll + c.lean) * translate(o);
  if (m) *m = f;
  return f.pos();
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
int Vehicles::takeOwn(int id, V3 p, float maxD) {   // el suyo, si esta aparcado aqui cerca
  if (id < 0) return -1;
  const Fleet::Car& P = fleet.car[id];
  if ((P.st != Fleet::St::Parked && P.st != Fleet::St::Left) || (P.x - p.x) * (P.x - p.x) + (P.z - p.z) * (P.z - p.z) > maxD * maxD || fabsf(P.y - p.y) > 2.2f) return -1;
  return bring(id, {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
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
const M4* Vehicles::bones(const Vehicle& c, ModelKind mesh) {  // giro de cada puerta sobre su bisagra y chapa hundida; nulo si no hay nada de eso
  if (nhinge_ >= kBones) return nullptr;
  const bool open = c.door[0] + c.door[1] + c.door[2] + c.door[3] > .001f;
  if (!open && c.chapa[0] + c.chapa[1] + c.chapa[2] + c.chapa[3] < .08f && !(c.roto & ~R_CRISTAL)) return nullptr;
  M4* b = hinge_[nhinge_];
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
  if (!zonas(c, mesh, b) && !open && !(c.roto & (R_ESPEJO | R_ESPEJO << 1))) return nullptr;
  espejos(c, mesh, b);
  ++nhinge_;
  return b;
}
void Vehicles::drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player) {
  const CarDims& D = dims(c.kind);
  // Lejos y entero, su figura: ni malla, ni ruedas, ni sombra
  const float edge = fmaxf(kCarFigure * w.lod(), kCarNearest);
  c.lod = lodStep(d, &edge, 1, c.lod == LOD_NEW ? c.lod : c.lod >= LOD_FIGURE);
  if (siluetas && !player && c.lod && c.health > 0 && c.n.y > .93f && (c.mode == CarMode::Rail || c.mode == CarMode::Parked) && siluetas->draw(g, w, c.kind, c.paint, c.p, c.yaw, d)) {
    c.lod = LOD_FIGURE;
    if (c.lights || c.health < 40) { const M4 F = c.frame(); luces(g, w, c, F, F * translate({0, c.bodyY, 0}), d, time, false); }
    return;
  }
  // De cada modelo solo se pide el detalle que toca. Mientras llega vale otro suyo, y si no hay ninguno, el generico de su clase
  const bool abierto = d < 34 && (c.door[0] + c.door[1] + c.door[2] + c.door[3] > .001f || (c.roto & 15 && d < 14));
  int nivel = 3;
  const Mesh* own = malla(w, c.kind, d, abierto, nivel, c.mesh);
  c.lod = c.mesh ? LOD_SIMPLE : LOD_FULL, ++w.lods.cars[c.lod];
  const ObjSet& set = *set_[(int)c.kind];
  // Danos simplificados: la carroceria se vence hacia un lado, se funde un faro y sale humo.
  const float hurt = c.kind == CarKind::Moto ? 0 : clampf((62 - c.health) / 62, 0, 1);
  const M4 F = c.frame(), B = F * translate({0, c.bodyY - .05f * hurt, 0}) * rotX(c.bodyPitch + .022f * hurt) * rotZ(c.bodyRoll + c.lean + (c.driver & 1 ? .030f : -.030f) * hurt);
  const int boost = w.lampBoost(c.p);
  const bool burnt = c.health <= 0;
  const M4 K = own || c.kind.model >= kModels ? B : B * scale({D.width / dims(CarKind(c.kind)).width, D.height / dims(CarKind(c.kind)).height, D.length / dims(CarKind(c.kind)).length});
  // Solo la malla cercana tiene las puertas sueltas; la chapa hundida se ve en todas, y cada una cuesta lo que le toca por distancia
  const M4* hinge = d < 34 && own ? bones(c, c.kind) : nullptr;
  const Mesh& malla = own ? *own : set.pick(d / w.lod());
  const Recolor* rc = &paintRc_[(int)c.kind][burnt ? 4 : c.paint & 15];
  int nrc = burnt || ownPaint(c.kind) ? 1 : 0;
  if (c.cristales >= 2 && d < 60 && nsin_ < kBones) {   // sin lunas: el hueco se ve negro
    Recolor* q = sinCristal_[nsin_++];
    int k = 0;
    if (nrc) q[k++] = *rc;
    for (uint32_t i = 0; i < malla.ncl && k < 3; ++i) if (const uint16_t p = malla.cl[i].pal; destrozos.esCristal(p) && !(k && q[k - 1].from == p)) q[k++] = {p, paintRc_[0][4].to};
    rc = q, nrc = k;
  }
  g.draw(malla, K, hinge, false, rc, nrc, burnt ? 0 : boost);
  if (d < 26 && !burnt) heridas(g, c, own && nivel < 2 ? *own : *set.lod[0], K, hinge, d, boost);
  if (c.police && c.kind == CarKind::Moto) g.draw(kit_->pick(d / w.lod()), B, nullptr, false, nullptr, 0, boost);
  if (d < 60) {
    V3 p = c.visto(), n = c.n;
    if (GroundHit gh; c.libre && c_->ground(p.x, p.z, c.centro().y + .4f, gh)) {   // en el aire o volcado, la sombra se queda en el suelo, bajo el centro
      const V3 o = c.visto() + (c.centro() - c.p);
      p = {o.x, gh.y - ((o.x - p.x) * gh.n.x + (o.z - p.z) * gh.n.z) / fmaxf(gh.n.y, .3f), o.z}, n = gh.n;
    }
    w.shadow(g, *shadow_[(int)c.kind], p, n, c.yaw + c.yawAtras, D.length / dims(CarKind(c.kind)).length);
  }
  if (d < 70 && nivel != 2) {                    // la malla lejana ya lleva las suyas
    const bool moto = c.kind == CarKind::Moto;
    const float steer = c.steer * carTune(c.kind).steer / (1 + c.speed() * c.speed() * .0052f);
    const bool tres = catalogue.trimovil(c.kind);   // mototaxi: una rueda delante, en el centro
    for (int i = 0; i < (moto ? 2 : 4); ++i) {
      if (tres && i == 1) continue;
      const bool left = !(i & 1) || moto, front = moto ? i == 0 : i < 2;
      const float k = D.wheelR / .34f;
      M4 m = moto ? B * translate({0, D.wheelR, front ? D.frontZ : D.rearZ}) : F * translate({tres && front ? 0 : left ? D.wheelX : -D.wheelX, D.wheelR + c.wheelY[i], front ? D.frontZ : D.rearZ});
      if (hinge && !moto) { const V3 q = V3{left ? D.wheelX : -D.wheelX, 0, front ? D.frontZ : D.rearZ}, o = hinge[huesoRueda(i)].point(q) - q; m = translate(F.dir({o.x, 0, o.z})) * m; }
      if (front) m = m * rotY(steer);
      m = m * rotX(c.nivel == Nivel::Completa ? c.rueda[moto ? i * 2 : i].giro : c.spin);
      if (!left) m = m * rotY(PI);
      if (moto) g.draw(wheel_->pick(d / w.lod()), m * rotY(PI) * scale({.5f, D.wheelR, D.wheelR}), nullptr, false, nullptr, 0, boost);  // se ve por los dos lados
      m = m * scale({moto ? .5f : k, D.wheelR, D.wheelR});  // la rueda esta modelada con radio 1
      g.draw(wheel_->pick(d / w.lod()), m, nullptr, false, nullptr, 0, boost);
    }
  }
  luces(g, w, c, F, B, d, time, player);
}
void Vehicles::luces(Gfx& g, WorldView& w, const Vehicle& c, const M4& F, const M4& B, float d, float time, bool player) const {
  const CarDims& D = dims(c.kind);
  const float night = w.night(), h = D.wheelR + .32f, hl = D.length / 2, hw = c.kind == CarKind::Moto || catalogue.trimovil(c.kind) ? 0 : D.width * .36f;
  if (d < 220) {
    const float base = c.kind == CarKind::Truck || c.kind == CarKind::Bus ? .15f : 0;
    for (int s = 0; s < (hw > 0 ? 2 : 1); ++s) {
      const float x = s ? -hw : hw;
      const bool faro = !(c.luces >> s & 1), piloto = !(c.luces >> (2 + s) & 1);   // los rotos no dan luz
      if (c.lights & CL_HEAD && night > .15f) {
        if (faro) w.halo(B.point({x, h + base, hl + .06f}), 1.15f, .85f * night, HC_WHITE);
        if (piloto) w.halo(B.point({x, h + base + .1f, -hl - .06f}), .6f, .5f * night, HC_RED);
      }
      if (c.lights & CL_BRAKE && piloto) w.halo(B.point({x, h + base + .1f, -hl - .06f}), 1.f, night > .3f ? 1.f : .7f, HC_RED);
      if (c.lights & (s ? CL_RIGHT : CL_LEFT) && fmodf(time * 1.6f, 1) < .5f) {
        if (faro) w.halo(B.point({x * 1.12f, h + base, hl}), .55f, .9f, HC_WARM);
        if (piloto) w.halo(B.point({x * 1.12f, h + base, -hl}), .55f, .9f, HC_WARM);
      }
    }
    if (c.lights & CL_SIREN) {
      const bool f = fmodf(time * 2.6f, 1) < .5f;
      const bool moto = c.kind == CarKind::Moto;
      const float z = c.kind == CarKind::Ambulance ? .95f : moto ? -.84f : -.15f, x = moto ? .05f : .4f;
      w.halo(B.point({f ? -x : x, moto ? 1.24f : D.height + .1f, z}), moto ? 1.6f : 2.4f, 1, f ? HC_RED : HC_BLUE);
    }
    if (c.lights & CL_HEAD && night > .3f && d < 60 && (c.luces & 3) != 3 && !c.volcado()) {
      const V3 q = F.point({0, 0, hl + 5.2f});
      GroundHit gh;
      if (c_->ground(q.x, q.z, q.y + 1.5f, gh)) w.lightPool(g, {q.x, gh.y, q.z}, gh.n, player ? 5.2f : 4.2f);
    }
  }
  if (c.health < 40 && d < 90 && (d > 45 || c.mode == CarMode::None || !destrozos.motas))  // de cerca, el humo es de verdad (Destrozos)
    for (int i = 0; i < 3; ++i) {
      const float t = fmodf(time * .9f + i * .33f, 1);
      w.smoke(B.point({.2f * sinF(i * 2.f + time), D.height * .62f + t * 1.7f, hl * .62f - t * .5f}), .7f + t * 1.5f, (1 - t) * (c.health < 14 ? .75f : c.health < 28 ? .45f : .22f));
    }
}
const Mesh* Vehicles::malla(WorldView& w, ModelKind k, float d, bool open, int& nivel, uint8_t& was) {
  const int m = k.model < kModels ? k.model : kModels + (int)k.k;
  const float big = k == CarKind::Bus || k == CarKind::Truck ? 1.7f : 1.f, q = d / w.lod();
  const float to[2] = {kCarFull * big, kCarSimple * big};
  was = lodStep(q, to, 2, was);
  if (m >= kModels && d > 42) return nullptr;     // los de servicio tienen el generico siempre en memoria
  const int want = open ? 0 : was;
  static const int8_t Order[3][3] = {{0, 1, 2}, {1, 2, 0}, {2, 1, 0}};
  if (const vi::CarPiece* p = w.stream().piece(m, want)) return nivel = want, &p->mesh[0];
  for (int i = 1; i < 3; ++i) if (const vi::CarPiece* p = w.stream().loaded(m, Order[want][i])) return nivel = Order[want][i], &p->mesh[0];
  if (want != 2) w.stream().piece(m, 2);          // no hay ninguna: la lejana llega enseguida
  return nullptr;
}
// Quien va dentro, visto desde fuera: a media distancia los cristales son opacos y su silueta va pintada encima
bool Vehicles::gente(Gfx& g, WorldView& w, int i, uint16_t skin0, uint16_t skin, uint16_t top0, uint16_t top, int boost) {
  const Vehicle& c = v_[i];
  if (c.kind == CarKind::Moto || c.cristales >= 2 || ngente_ >= kGente) return false;
  const float d = len(c.p - w.eye());
  const vi::CarPiece* p = w.stream().loaded(c.kind.model < kModels ? c.kind.model : kModels + (int)c.kind.k, 1);
  if (!p || !p->mesh[1].ncl || !g.visible({c.p.x, c.p.y + 1, c.p.z}, 3)) return false;
  Recolor* r = gente_[ngente_++];
  r[0] = {skin0, skin}, r[1] = {top0, top};
  const float hurt = clampf((62 - c.health) / 62, 0, 1);
  const M4 B = c.frame() * translate({0, c.bodyY - .05f * hurt, 0}) * rotX(c.bodyPitch + .022f * hurt) * rotZ(c.bodyRoll + c.lean + (c.driver & 1 ? .030f : -.030f) * hurt);
  g.draw(p->mesh[1], B, nullptr, false, r, 2, boost);
  (void)d;
  return true;
}
void Vehicles::heridas(Gfx& g, const Vehicle& c, const Mesh& mesh, const M4& K, const M4* hinge, float d, int boost) {
  if (c.kind == CarKind::Moto) return;
  if (c.cristales == 1 && d < 20) destrozos.grieta(g, mesh, K, c.driver & 1 ? .4f : -.35f, boost);
  if (!c.nmarca) return;
  const CarDims& D = dims(c.kind);
  const float W = D.width * .5f, L = D.length * .5f;
  for (const Marca& m : c.marca) {
    const int que = m.forma & 3, cara = m.forma >> 2 & 7;
    if (!que) continue;
    V3 l{(float)m.x / 127 * W, (float)m.y / 127 * D.height, (float)m.z / 127 * L};
    const float t = que == 3 ? .5f : .22f + .055f * (float)(m.forma >> 5), giro = (float)(m.x * 3 + m.z) * .01f;
    M4 a;
    if (cara < 2) {                               // costado: la carroceria se estrecha hacia las puntas
      const float s = cara ? -1.f : 1.f;
      l.z = clampf(l.z, -L + .25f, L - .25f), l.x = s * (W * (.80f + .20f * smooth(0, .62f, L - fabsf(l.z))) + .016f);
      a = translate(l) * rotY(s * PI / 2) * rotZ(giro * .2f) * scale({t * 1.5f, t * .8f, 1});
    } else if (cara < 4) {                        // morro y cola: algo abombados
      const float s = cara == 3 ? -1.f : 1.f;
      const float ancho = W * (que == 3 ? 1.f : .72f);
      l.x = clampf(l.x, -ancho, ancho) * .8f, l.z = s * (L + (s > 0 ? .06f : .05f) * (1 - (l.x / W) * (l.x / W)) + .016f);
      a = translate(l) * rotY(s > 0 ? 0 : PI) * rotZ(que == 3 ? 0 : giro * .2f) * scale(que == 3 ? V3{W * .19f, .085f, 1} : V3{t, t * .7f, 1});
    } else {
      V3 k[12];
      casco(c.kind, k);
      l.x = clampf(l.x, -fabsf(k[8].x) * .8f, fabsf(k[8].x) * .8f), l.z = clampf(l.z, k[10].z + .2f, k[8].z - .15f), l.y = D.height + .045f;
      a = translate(l) * rotX(-PI / 2) * rotZ(giro) * scale({t * 1.4f, t, 1});
    }
    destrozos.marca(g, hinge ? K * hinge[cara == 4 ? 0 : huesoDe(c.kind, l)] * a : K * a, que, boost);
  }
}
bool Vehicles::dentro(const Vehicle& c, V3 p, float aire) const {
  const CarDims& D = dims(c.kind);
  const V3 l = alReves(c.frame(), p - c.visto());
  return fabsf(l.x) < D.width * .5f + aire && fabsf(l.z) < D.length * .5f + aire && l.y > -aire && l.y < D.height + aire;
}
void Vehicles::drawParked(Gfx& g, WorldView& w) {
  const V3 e = w.eye();
  const float R = siluetas ? 150 : fminf(150, 118 * w.lod());   // de lejos son figuras: no hay que ahorrar
  Vehicle t;
  for (int k = 0; k < fleet.nnear; ++k) {
    const int id = fleet.near[k];
    const Fleet::Car& P = fleet.car[id];
    const float dx = P.x - e.x, dz = P.z - e.z, d2 = dx * dx + dz * dz;
    if (P.st == Fleet::St::Active || d2 > R * R) continue;
    t.kind = fleet.kind(id);
    if (!g.visible({P.x, P.y + 1, P.z}, dims(t.kind).length * .6f) || (d2 > 400 && g.covered({P.x, P.y + 1, P.z}, dims(t.kind).length * .5f, 1.4f, .9f))) continue;
    t = Vehicle{}, t.kind = fleet.kind(id), t.paint = P.paint, t.health = P.health, t.driver = (uint8_t)id, t.yaw = P.yaw, t.p = {P.x, P.y, P.z}, t.n = {0, 1, 0};
    const float d = sqrtf(d2);
    GroundHit h;
    if (d < 60 && c_->ground(P.x, P.z, P.y + 1, h)) t.n = h.n, t.p.y = h.y;
    if (d < 34) ponerChapa(t, P.golpes, id);
    if (P.lod != LOD_NEW) t.lod = P.lod & 15, t.mesh = P.lod >> 4;
    drawOne(g, w, t, d, 0, false);
    fleet.car[id].lod = (uint8_t)((t.mesh & 3) << 4 | t.lod);
  }
}
void Vehicles::draw(Gfx& g, WorldView& w, float time, int player) {
  const V3 e = w.eye();
  nhinge_ = nsin_ = ngente_ = 0;
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    const CarDims& D = dims(c.kind);
    const float d = len(c.p - e);
    if (d > 260 || !g.visible({c.p.x, c.p.y + D.height / 2, c.p.z}, D.length * .62f + (w.night() > .3f ? 5 : 0))) continue;
    if (d > 24 && i != player && g.covered({c.p.x, c.p.y + 1, c.p.z}, D.length * .5f, D.height, .9f)) continue;   // detras de un edificio
    if (d < D.length && dentro(c, e, .22f)) continue;   // pasa por encima de la camara: por dentro no hay nada que ver
    drawOne(g, w, c, d, time, i == player);
  }
  drawParked(g, w);
  destrozos.draw(g, w);
}
int Vehicles::paints(ModelKind k) const { return ownPaint(k) ? vi::kPaints : 1; }
const char* Vehicles::paintName(ModelKind k, int p) const {
  static const char* const N[vi::kPaints] = {"rojo", "blanco", "azul", "verde botella", "negro", "gris plata", "naranja", "azul noche", "grafito", "arena", "granate", "turquesa", "amarillo", "bronce", "perla", "ciruela"};
  return k == CarKind::Taxi ? "amarillo taxi" : ownPaint(k) ? N[p & 15] : "blanco";
}
}  // namespace gp4
