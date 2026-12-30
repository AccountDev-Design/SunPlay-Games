#include "game/crime/police.h"
#include <algorithm>
#include "game/opt/sonda.h"
#include "game/session.h"
namespace gp4 {
namespace {
constexpr int kWant[6] = {0, 1, 2, 3, 4, 5};       // patrullas a la vez por estrellas
constexpr int kOnFoot[6] = {0, 2, 3, 4, 6, 8};     // agentes a pie a la vez
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
}  // namespace

void Police::clear() {
  for (Unit& u : unit)
    if (u.st != Unit::St::Free) retire(u);  // apagan la sirena y vuelven al trafico
  if (s_) s_->traffic.guests = s_->traffic.nsiren = 0;
  Session* s = s_;
  CrimeSystem* c = c_;
  *this = Police{};
  s_ = s, c_ = c;
  for (int h = 0; h < kAire; ++h) aire[h].begin(s, c, h);
}
const char* Police::nombre(Deber d) {
  static const char* const N[(int)Deber::Count] = {"patrulla", "investiga", "advierte", "persigue", "arresta", "inmoviliza", "pide refuerzos", "flanquea", "registra", "combate", "vigila", "vuelve"};
  return N[(int)d % (int)Deber::Count];
}
// ---- Equipo -----------------------------------------------------------------------------------
void Police::outfit(Ped& p) {
  p.funda = kPistola, p.cargas = 12;
  p.larga = p.role == Role::Special ? issued(G_BURST, p.badge, false) : (uint8_t)0;
}
uint8_t Police::tool(const Ped& p) const {
  if (!c_->wanted.stars()) return p.foe != kNobody ? (uint8_t)G_BATON : (uint8_t)G_NONE;   // separa una pelea entre vecinos
  switch (c_->amenaza.fuerza()) {
    case Fuerza::Fuego: return p.larga ? p.larga : p.funda ? p.funda : (uint8_t)G_BATON;
    case Fuerza::Contener: return G_BATON;
    default: return G_NONE;
  }
}
int Police::leave(Ped& p) {
  const uint8_t g = p.larga && p.gear == p.larga ? p.larga : p.funda;
  if (!g) return 0;                                 // ya la dejo la otra vez: al levantarse no tiene otra
  if (g == p.larga) p.larga = 0; else p.funda = 0;
  ++stats.dropped;
  return g;
}
void Police::tools(float dt) {
  for (int i = 0; i < Crowd::kMax; ++i) {
    Ped& p = s_->crowd.ped[i];
    Mente& m = mente_[i];
    if (!officer(i)) { m = Mente{}, pie_[i] = 0; continue; }
    if (m.id != p.id) m = Mente{}, pie_[i] = 0,   // otro en su hueco: el jugador aun no lo ha visto
                      m.id = p.id, m.saca = rng_.r(.1f, .8f);
    m.t += dt, m.pausa -= dt, m.cansa -= dt;
    if (p.st == PedDo::Down && isGun(p.gear) && !isGun(tool(p))) p.gear = G_NONE;   // en el suelo y sin permiso para tenerla fuera: se queda en la funda
    if (p.st != PedDo::Agent || (c_->holds() && i == c_->cop_)) { m.saca = .3f; continue; }
    const uint8_t to = tool(p);
    if (p.gear == to) { m.saca = rng_.r(.10f, .75f); continue; }   // cada uno tarda lo suyo: no desenfundan todos a la vez
    if (p.gear == G_CUFFS || p.gear == G_PAD || p.gear == G_PHONE) continue;
    if ((m.saca -= dt) > 0 || p.actT > 0) continue;
    const bool saca = isGun(to), guarda = isGun(p.gear) && !saca;
    if (p.v.x * p.v.x + p.v.z * p.v.z < 1.2f) s_->crowd.act(i, to == G_NONE || guarda ? Anim::Holster : Anim::Draw, .46f);
    if (saca || guarda) c_->cue.add(Sfx::Funda, p.p, saca ? .7f : .4f, saca ? 1.f : .82f, 26);
    p.gear = to, p.cool = fmaxf(p.cool, .55f);
  }
}
void Police::pasa(int i, Deber d) {
  Mente& m = mente_[i];
  if (m.d == d) return;
  m.d = d, m.t = 0, ++stats.deber[(int)d];
}
bool Police::gesto(int i, std::initializer_list<Anim> de) {
  Mente& m = mente_[i];
  Ped& p = s_->crowd.ped[i];
  if (m.pausa > 0 || p.actT > 0 || p.v.x * p.v.x + p.v.z * p.v.z > .5f || c_->holds()) return false;
  Anim sirve[6];
  int n = 0;
  for (Anim a : de) {
    bool visto = a == m.ultimo;
    for (int k = 0; k < Crowd::kMax && !visto; ++k) visto = k != i && officer(k) && s_->crowd.ped[k].actT > 0 && s_->crowd.ped[k].act == a && flat(s_->crowd.ped[k].p, p.p) < 12;
    if (!visto && n < 6) sirve[n++] = a;
  }
  if (!n) return false;
  const Anim a = sirve[rng_.i(n)];
  s_->crowd.act(i, a, gestureTime(a) > 0 ? gestureTime(a) : 1.5f);
  m.ultimo = a, m.pausa = rng_.r(3.5f, 7);
  return true;
}
bool Police::officer(int i) const {
  if (i < 0 || i >= Crowd::kMax) return false;
  const Ped& p = s_->crowd.ped[i];
  return p.on && (p.role == Role::Police || p.role == Role::Special);
}
bool Police::isUnit(int car) const {
  for (const Unit& u : unit)
    if (u.st != Unit::St::Free && u.car == car) return true;
  return false;
}
int Police::nearest(V3 q, float maxD, bool standing) const {
  int b = -1;
  for (int i = 0; i < Crowd::kMax; ++i) {
    if (!officer(i) || (standing && !s_->crowd.ped[i].up())) continue;
    if (const float d = flat(s_->crowd.ped[i].p, q); d < maxD) maxD = d, b = i;
  }
  return b;
}
bool Police::hidden(V3 p, float r) const {
  const V3 e = s_->cam.camera().eye;
  const float d = flat(e, p);
  if (d < 28) return false;
  if (d > 190 || !s_->r->gfx->visible({p.x, p.y + 1, p.z}, r)) return true;
  return s_->col.ray(e, {p.x, p.y + 1.5f, p.z}) < .97f;
}

// ---- Vista ----------------------------------------------------------------------------------
bool Police::canSee(V3 e, float yaw, float range, V3 at, bool alert) const {
  const V3 d = at - e;
  const float r = sqrtf(d.x * d.x + d.z * d.z);
  if (s_->inside() >= 0 || r > range * (1 - .28f * s_->weather.night() - .18f * s_->weather.rain()) || fabsf(d.y) > 14) return false;
  if (!alert && r > 9 && d.x * sinF(yaw) + d.z * cosF(yaw) < r * .25f) return false;  // mira a otro lado
  return r < 2 || s_->col.ray(e, at) > .97f;
}
bool Police::witness(V3 at) {
  const V3 q = at + V3{0, 1.1f, 0};
  int rays = 0;
  for (int i = 0; i < Crowd::kMax && rays < 5; ++i) {
    if (!officer(i) || !s_->crowd.ped[i].up()) continue;
    const Ped& p = s_->crowd.ped[i];
    if (flat(p.p, at) > 45) continue;
    ++rays;
    if (canSee(p.p + V3{0, 1.6f, 0}, p.yaw, 45, q, false)) return true;
  }
  for (int i = 0; i < Vehicles::kMax && rays < 8; ++i) {
    const Vehicle& c = s_->cars[i];
    if (c.mode == CarMode::None || !c.police || !c.driver || i == s_->player.car() || flat(c.p, at) > 60) continue;
    ++rays;
    if (canSee(c.p + V3{0, 1.3f, 0}, c.yaw, 60, q, false)) return true;
  }
  return false;
}
void Police::eyes(float dt) {  // un agente por paso, por turno
  seenT_ = fmaxf(0, seenT_ - dt);
  if (!c_->wanted.stars()) return;
  const V3 at = s_->player.pos() + V3{0, 1.2f, 0};
  for (int k = 0; k < Crowd::kMax; ++k) {
    eye_ = (eye_ + 1) % Crowd::kMax;
    if (!officer(eye_) || !s_->crowd.ped[eye_].up()) continue;
    const Ped& p = s_->crowd.ped[eye_];
    ++stats.looks;
    if (canSee(p.p + V3{0, 1.6f, 0}, p.yaw, 46, at, c_->wanted.phase == Wanted::Phase::Pursuit)) {
      seenT_ = .8f, red.ve(eye_, s_->player.pos(), c_->wanted.knownV, s_->player.car() >= 0);
      if (p.st != PedDo::Agent) {  // un agente que paseaba por aqui se suma
        Ped& q = s_->crowd.ped[eye_];
        q.st = PedDo::Agent, q.goal = q.p, q.unit = -1, q.gear = G_NONE;
        if (!q.funda) outfit(q);
      }
    }
    break;
  }
}

// ---- Envio de patrullas -----------------------------------------------------------------------
Look Police::look(Unit::Kind k) { return officerLook((uint32_t)(1 + rng_.i(200)), k == Unit::Kind::Special); }
void Police::equip(Ped& q, int u) {
  q.unit = (int16_t)u;
  outfit(q), q.gear = tool(q) == G_BATON ? (uint8_t)G_BATON : (uint8_t)G_NONE;   // la pistola la sacan despues, si hace falta
  q.cool = rng_.r(.4f, 1.2f);
}
int Police::newOfficer(Role r, V3 p, float yaw, int u) {
  const uint8_t badge = (uint8_t)(1 + rng_.i(200));
  const int i = s_->crowd.agent(r, officerLook(badge, r == Role::Special), p, yaw);
  if (i < 0) return -1;
  s_->crowd.ped[i].badge = badge;
  equip(s_->crowd.ped[i], u), red.entra(i, c_->wanted.known);
  return i;
}
bool Police::adopt() {  // la patrulla que ya circula cerca acude la primera
  int b = -1;
  float bd = 150;
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = s_->cars[i];
    if (c.mode != CarMode::Rail || c.police != 1 || !c.driver || s_->traffic.driver(i).job != Job::Wander || isUnit(i)) continue;
    if (const float d = flat(c.p, c_->wanted.known); d < bd) bd = d, b = i;
  }
  if (b < 0) return false;
  for (Unit& u : unit)
    if (u.st == Unit::St::Free) {
      u = Unit{};
      u.st = Unit::St::Rail, u.car = (int16_t)b;
      u.kind = s_->cars[b].kind == CarKind::Moto ? Unit::Kind::Moto : Unit::Kind::Car;
      u.seats = u.kind == Unit::Kind::Moto ? 1 : 2;
      if (u.seats > 1 && !s_->cars[b].mate) s_->cars[b].mate = (uint8_t)(1 + rng_.i(200));
      s_->traffic.driver(b).job = Job::Emergency;
      ++stats.adopted;
      return true;
    }
  return false;
}
bool Police::route(Lane l, float s, V3 to, float* m) {
  Traffic& T = s_->traffic;
  float ts;
  const Lane t = T.lanes.nearest(to, 80, &ts);
  if (t < 0) return false;
  const WEdge& E = T.lanes.E(t);
  uint16_t path[RoutePlanner::kMaxPath];
  return T.planner.find(l, s, Lanes::edge(t), Lanes::dir(t) ? E.len - E.trimB - ts : E.trimA + ts, false, path, RoutePlanner::kMaxPath, m) > 0;
}
bool Police::send(Unit::Kind k) {
  int slot = -1;
  for (int i = 0; i < kUnits && slot < 0; ++i)
    if (unit[i].st == Unit::St::Free) slot = i;
  if (slot < 0) return false;
  // Salen de alrededor del ultimo sitio CONOCIDO: si el jugador se ha escabullido, no saben donde esta.
  const bool known = seen();
  const V3 real = s_->player.pos(), p = known ? real : c_->wanted.known, v = known && s_->player.car() >= 0 ? s_->cars[s_->player.car()].v : V3{};
  const float sp = sqrtf(v.x * v.x + v.z * v.z), ahead = sp > 9 ? atan2f(v.z, v.x) : rng_.r(0, 2 * PI);
  int plans = 0;
  for (int t = 0; t < 10; ++t) {  // en una calle fuera de la vista; si huye en coche, mejor por delante
    const float a = ahead + (t & 1 ? 1 : -1) * t * .42f, d = 80 + 13.f * (t % 4) + sp * 1.5f;
    const V3 q{p.x + cosF(a) * d, p.y, p.z + sinF(a) * d};
    float s;
    Lane l = s_->traffic.lanes.nearest(q, 34, &s);
    if (l < 0 || s_->traffic.lanes.E(l).cls >= WC_HIGHWAY) continue;
    V3 way;
    s_->traffic.lanes.at(l, s, 0, &way);
    if (way.x * (p.x - q.x) + way.z * (p.z - q.z) < 0) {  // en el carril que va hacia alli, no en el contrario
      if (s_->traffic.lanes.E(l).oneway) continue;
      l = (Lane)(l ^ 2), s = s_->traffic.lanes.length(l) - s;
    }
    const V3 at = s_->traffic.lanes.at(l, s, s_->traffic.lanes.offset(l));
    if (flat(at, real) < 62 || flat(at, p) < 45 || !hidden(at, 5)) continue;
    if (++plans > 2) return false;  // el camino por las calles es caro: dos por intento, y vuelve a probar enseguida
    float m = 0;
    if (!route(l, s, c_->wanted.known, &m) || m > flat(at, p) * 1.9f + 70) continue;  // tendria que dar un rodeo
    const CarKind ck = k == Unit::Kind::Moto ? CarKind::Moto : k == Unit::Kind::Special ? CarKind::Suv : CarKind::Police;
    const int i = s_->traffic.spawnGoto(ck, ck == CarKind::Moto ? 1 : ck == CarKind::Suv ? 4 : 0, at, c_->wanted.known, Job::Emergency, Temper::Pro);
    if (i < 0) continue;
    Unit& u = unit[slot];
    u = Unit{};
    u.st = Unit::St::Rail, u.kind = k, u.car = (int16_t)i;
    u.seats = k == Unit::Kind::Moto ? 1 : 2;
    u.plan = 1.5f;
    s_->cars[i].police = k == Unit::Kind::Special ? 2 : 1;
    s_->cars[i].mate = u.seats > 1 ? (uint8_t)(1 + rng_.i(200)) : (uint8_t)0;
    ++stats.dispatched;
    return true;
  }
  return false;
}
void Police::dispatch(int want) {
  int n = 0, sp = 0, mo = 0;
  for (const Unit& u : unit)
    if (u.st != Unit::St::Free && u.st != Unit::St::Block) ++n, sp += u.kind == Unit::Kind::Special, mo += u.kind == Unit::Kind::Moto;
  if (n >= want || sendT_ > 0) return;
  const int k = c_->wanted.stars();
  // El barrio cuenta: en el centro acuden antes que en el monte.
  static const float Zone[WZ_COUNT] = {1, 1, 1.3f, 1.6f, 1.1f, 1.4f, 2.4f, 2.8f, 1.8f, 2.1f};
  sendT_ = (k >= 4 ? 1.6f : k == 3 ? 2.4f : 3.4f) * Zone[s_->world->zoneAt(c_->wanted.known.x, c_->wanted.known.z)];
  if (n) red.emite(Parte::Apoyo, -1, c_->wanted.known);
  if (adopt()) return;
  if (!send(k >= 4 && sp < k - 3 ? Unit::Kind::Special : k >= 2 && n && mo < 1 + (k >= 5) ? Unit::Kind::Moto : Unit::Kind::Car)) sendT_ = .5f;
}
void Police::roadblock() {  // con cuatro estrellas: un control por delante, siempre fuera de la vista
  const int pc = s_->player.car();
  if (pc < 0 || s_->cars[pc].speed() < 8) return;
  int slot = -1;
  for (int i = 0; i < kUnits; ++i) {
    if (unit[i].st == Unit::St::Block) return;
    if (unit[i].st == Unit::St::Free) slot = i;
  }
  if (slot < 0) return;
  const Traffic& T = s_->traffic;
  const Vehicle& c = s_->cars[pc];
  float s;
  Lane l = T.lanes.nearest(c.p, 20, &s);
  if (l < 0) return;
  V3 u;
  T.lanes.at(l, s, 0, &u);
  if (u.x * c.v.x + u.z * c.v.z < 0) l = (Lane)(l ^ 2), s = T.lanes.length(l) - s;
  float left = 120 + c.speed() * 1.5f;
  for (int hop = 0; hop < 7; ++hop) {  // sigue la calle recto hasta la distancia pedida
    const float L = T.lanes.length(l);
    if (s + left < L - 14) {
      s = fmaxf(14, s + left);
      break;
    }
    left -= L - s, s = 0;
    Lane o[8];
    const int n = T.lanes.outgoing(l, o, 8);
    int b = -1;
    for (int k = 0; k < n; ++k)
      if (b < 0 || fabsf(T.lanes.turn(l, o[k])) < fabsf(T.lanes.turn(l, o[b]))) b = k;
    if (b < 0) return;
    l = o[b];
  }
  if (s > T.lanes.length(l) - 12 || T.lanes.E(l).cls >= WC_HIGHWAY) return;
  const V3 at = T.lanes.at(l, s, T.lanes.offset(l) * .6f, &u);
  if (!hidden(at, 6) || !s_->cars.clearSpot(at, 5) || flat(at, c.p) < 75) return;
  const float across = atan2f(u.x, u.z) + PI / 2;
  const int i = s_->cars.spawn(CarKind::Police, 0, at, across, CarMode::Loose);
  if (i < 0) return;
  s_->cars[i].police = 1, s_->cars[i].brake = 1, s_->cars[i].lights = CL_SIREN;
  Unit& q = unit[slot];
  q = Unit{};
  q.st = Unit::St::Block, q.car = (int16_t)i;
  for (int k = 0; k < 2; ++k) {
    const V3 w = at + u * 2.2f + V3{-u.z, 0, u.x} * (k ? 1.6f : -1.6f);
    q.crew[k] = (int16_t)newOfficer(Role::Police, w, atan2f(-u.x, -u.z), slot);
    if (q.crew[k] >= 0) pasa(q.crew[k], Deber::Vigila);
  }
  ++stats.blocks;
}

// ---- Patrullas --------------------------------------------------------------------------------
void Police::retire(Unit& u) {
  if (u.car >= 0) {
    Vehicle& c = s_->cars[u.car];
    c.lights &= (uint8_t)~CL_SIREN;
    if (u.seats && c.mode != CarMode::Player && c.mode != CarMode::None && c.health > 0) {
      if (s_->traffic.driver(u.car).on) s_->traffic.driver(u.car).job = Job::Wander, s_->traffic.driver(u.car).npath = 0, s_->traffic.driver(u.car).goalS = -1, s_->traffic.driver(u.car).arrived = false, s_->traffic.driver(u.car).pace = 1;
      else s_->traffic.join(u.car, Job::Wander);
    }
  }
  for (int16_t& k : u.crew)
    if (officer(k)) s_->crowd.ped[k].unit = -1;
  u = Unit{};
}
// Bajan por su puerta. Si la del copiloto da contra una pared, sale detras del conductor.
void Police::deploy(Unit& u) {
  Vehicle& c = s_->cars[u.car];
  const int id = (int)(&u - unit), cap = kOnFoot[std::max(1, c_->wanted.stars())];
  s_->traffic.detach(u.car);
  c.throttle = c.steer = 0, c.brake = 1, c.horn = false;
  for (int k = 0; k < 2 && nOut_ < cap; ++k) {
    uint8_t& badge = k ? c.mate : c.driver;
    if (!badge || !u.seats) continue;
    const Cabin side = cabin(c, k);
    V3 q = c.frame().point({side.side * side.stand.x, .1f, side.stand.z});
    const V3 o = q;
    const bool shut = k && s_->col.push(q, .26f, 1.6f) && len(q - o) > .15f;
    const int i = s_->crowd.alight(u.kind == Unit::Kind::Special ? Role::Special : Role::Police, officerLook(badge, u.kind == Unit::Kind::Special), u.car, shut ? 0 : k, true);
    if (i < 0) continue;
    Ped& p = s_->crowd.ped[i];
    p.badge = badge, p.t = shut ? -1.1f : k ? -.12f : 0;
    equip(p, id), red.entra(i, c_->wanted.known);
    u.crew[k] = (int16_t)i, ++nOut_, --u.seats, badge = 0;
  }
  u.st = Unit::St::Out, u.t = u.away = 0;
}
void Police::thrown(int car, int seat, int ped) {
  for (Unit& u : unit) {
    if (u.st == Unit::St::Free || u.car != car) continue;
    s_->crowd.ped[ped].unit = (int16_t)(&u - unit);
    u.crew[seat & 1] = (int16_t)ped, u.seats = (uint8_t)(u.seats ? u.seats - 1 : 0), ++nOut_;
    u.st = Unit::St::Out, u.t = u.away = 0;       // el que queda dentro baja como siempre
    return;
  }
}
bool Police::recall(Unit& u, float dt) {
  Vehicle& c = s_->cars[u.car];
  int out = 0, moving = 0;
  u.back += dt;
  for (int k = 0; k < 2; ++k) {
    if (!officer(u.crew[k])) continue;
    Ped& p = s_->crowd.ped[u.crew[k]];
    ++out;
    if (p.riding()) {
      ++moving;
      continue;
    }
    if (p.st != PedDo::Agent) continue;
    V3 at;
    const bool there = s_->crowd.atDoor(u.crew[k], u.car, k, &at);
    p.foe = kNobody, p.pose = Anim::Idle;
    p.goal = s_->cars.around(u.car, p.p, at), p.pace = c_->wanted.stars() ? 5 : flat(p.p, at) > 14 ? 3.4f : 2, p.halt = .12f, p.scene = c.p;
    if (flat(p.p, at) < 1.6f) p.pace = fminf(p.pace, 2);
    if (there || (u.back > 6 && flat(p.p, at) < 1.5f)) s_->crowd.board(u.crew[k], u.car, k, c_->wanted.stars() > 0);
  }
  return u.seats && (!out || (u.back > 11 && !moving));
}
void Police::think(Unit& u, int id) {
  Session& S = *s_;
  const Wanted& W = c_->wanted;
  Vehicle& c = S.cars[u.car];
  if (c.mode == CarMode::None || c.mode == CarMode::Player || S.player.entering() == u.car) {  // se la han llevado
    c.lights &= (uint8_t)~CL_SIREN;
    u.seats = 0, u.car = -1;
    return retire(u);
  }
  for (int16_t& k : u.crew)
    if (k >= 0 && (!officer(k) || S.crowd.ped[k].unit != id)) k = -1;
  const V3 P = S.player.pos();
  const int pc = S.player.car(), k = W.stars();
  const float D = flat(c.p, P), pv = fabsf(S.player.speed());
  const bool dead = c.health <= 0 || c.flooded, inCar = pc >= 0;
  if (k >= 2) c.lights |= CL_SIREN; else c.lights &= (uint8_t)~CL_SIREN;
  if (u.seats && k) {
    u.sees = canSee(c.p + V3{0, 1.35f, 0}, c.yaw, 68, P + V3{0, 1.2f, 0}, W.phase == Wanted::Phase::Pursuit);
    if (u.sees) seenT_ = .8f, red.ve(RedPolicial::kPatrulla + id, P, W.knownV, S.player.car() >= 0);
  }
  Driver& d = S.traffic.driver(u.car);
  switch (u.st) {
    case Unit::St::Rail: {
      if (!k) return retire(u);
      // Se ha quedado muy atras, o quien huye ha cambiado de calle y tendria que dar la vuelta a la manzana: sale otra mas cerca
      const float lejos = flat(c.p, W.phase == Wanted::Phase::Pursuit ? P : W.known);
      if ((lejos > 240 || d.blocked > 7 || (!S.onMission && W.phase == Wanted::Phase::Pursuit && u.t > 13 && lejos > 105)) && hidden(c.p, 5)) {
        S.traffic.detach(u.car), S.cars.remove(u.car);
        u = Unit{};
        return;
      }
      const float K = flat(c.p, W.known);
      u.stuck = fabsf(c.speed()) < 1 && (c.mode == CarMode::Loose || d.blocked > .5f) ? u.stuck + .2f : 0;
      if (!S.onMission && u.stuck > 3.2f && K < 130 && u.seats && nOut_ < kOnFoot[k] + 2) {   // la calle esta tomada, muchas veces por otra patrulla: siguen a pie
        c.mode = CarMode::Loose, d.job = Job::Police;
        u.st = Unit::St::Stop, u.look = 1, u.t = u.stuck = 0;
        break;
      }
      if (c.mode == CarMode::Loose && d.on && c.health > 0 && !(D < 45 && seen())) break;  // volviendo al carril
      if (S.col.loaded(c.p.x, c.p.z) && ((seen() && D < 58) || (u.sees && D < 72) || (D < 75 && d.blocked > 1.2f && W.phase == Wanted::Phase::Pursuit))) {
        c.mode = CarMode::Loose, d.job = Job::Police;
        u.st = Unit::St::Drive, u.crumb = -1, u.away = u.stuck = u.back = 0;
        u.flank = id & 1 ? 2.3f : -2.3f;
        ++stats.chases;
        break;
      }
      if (W.phase != Wanted::Phase::Pursuit && K < 26 && u.look < 1 && c.speed() < 9 && nOut_ < kOnFoot[k]) {  // llega al aviso: bajan a mirar
        c.mode = CarMode::Loose, d.job = Job::Police;
        u.st = Unit::St::Stop, u.look = 1, u.t = 0;
        break;
      }
      if (u.plan > 0 && !d.arrived) break;
      V3 to = W.phase == Wanted::Phase::Pursuit ? P + W.knownV * 2.5f : W.known;
      if (W.phase == Wanted::Phase::Search || u.look > 0) {  // registro: vueltas por la zona
        const float a = rng_.r(0, 2 * PI), r = W.radius() * rng_.r(.25f, .8f);
        to = to + V3{cosF(a) * r, 0, sinF(a) * r};
      }
      d.pace = k == 1 ? 1.05f : 1.4f;
      u.plan = S.traffic.route(u.car, to) ? 2.4f + id * .35f : .9f;
      if (W.phase == Wanted::Phase::Search) u.plan = 7;
      break;
    }
    case Unit::St::Drive: {
      if (!k) return retire(u);
      if (dead) {
        u.st = Unit::St::Stop, u.t = 0;
        break;
      }
      if (D > 160 && hidden(c.p, 5)) {
        S.traffic.detach(u.car), S.cars.remove(u.car);
        u = Unit{};
        return;
      }
      u.away = u.sees ? 0 : u.away + .2f;
      if (!u.sees) {  // sigue el rastro; si se acaba, el ultimo sitio conocido
        u.aim = W.known;
        const int lo = std::max(0, ntrail_ - kTrail + 1);
        if (u.crumb < lo) {
          u.crumb = -1;
          float b = 34;
          for (int i = ntrail_ - 1; i >= lo; --i)
            if (const float q = flat(trail_[i % kTrail], c.p); q < b) b = q, u.crumb = i;
        }
        while (u.crumb >= 0 && u.crumb < ntrail_ && flat(trail_[u.crumb % kTrail], c.p) < 8 + fabsf(c.speed()) * .35f) ++u.crumb;
        if (u.crumb >= 0 && u.crumb < ntrail_) u.aim = trail_[u.crumb % kTrail];
        else if (u.away > 2.5f && (flat(c.p, W.known) < 14 || u.away > 9)) {  // perdido: vuelve a las calles
          if (!d.on) S.traffic.join(u.car, Job::Emergency);
          d.job = Job::Emergency, d.recover = 0;
          u.st = Unit::St::Rail, u.plan = 1, u.look = 1;
          break;
        }
      } else
        u.crumb = -1;
      if (u.sees && ((!inCar && D < 15) || (inCar && pv < 2 && D < 14))) u.st = Unit::St::Stop, u.t = 0;
      // Que hay delante: se aparta de coches que no son el suyo
      u.dodge = 0;
      const V3 f = c.fwd(), sd = c.side();
      const float v = fabsf(c.speed());
      float near = 9 + v * .9f;
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Vehicle& q = S.cars[i];
        if (q.mode == CarMode::None || i == u.car || (i == pc && k >= 3)) continue;
        const V3 o = q.p - c.p;
        const float al = o.x * f.x + o.z * f.z, lt = o.x * sd.x + o.z * sd.z;
        if (al < 1 || al > near || fabsf(lt) > 2.3f || fabsf(o.y) > 3) continue;
        near = al, u.dodge = (lt >= 0 ? -1.f : 1.f) * (2.6f - fabsf(lt));
      }
      break;
    }
    case Unit::St::Stop:
      if (dead ? fabsf(c.speed()) < 1.5f || u.t > 3 : fabsf(c.speed()) < .8f) deploy(u);
      else if (u.t > 6) u.st = Unit::St::Drive;
      break;
    case Unit::St::Out: {
      if (u.post >= 0) {
        const Case& q = c_->cases.list[u.post];
        if (k) u.post = -1;  // hay algo mas urgente
        else if (q.state == 1 && q.heat >= 50 && D < 150) break;
        else {
          if (hidden(c.p, 6)) {
            for (int16_t j : u.crew) if (j >= 0) S.crowd.ped[j].on = false;
            S.cars.remove(u.car);
            u = Unit{};
            break;
          }
          u.post = -1;  // han terminado: recogen y se van en su coche
        }
      }
      const bool any = u.crew[0] >= 0 || u.crew[1] >= 0;
      bool riding = false;
      for (int16_t j : u.crew) riding |= j >= 0 && S.crowd.ped[j].riding();
      if (!any && !u.seats) return retire(u);  // no queda nadie: el coche se queda ahi
      const bool flee = !c_->holds() && (!k || (inCar && pv > 5 && D > 16) || (!seen() && W.phase == Wanted::Phase::Search && u.t > 9));
      u.away = flee ? u.away + .2f : 0;
      if (u.away < .5f || dead) {
        if (dead && !k) return retire(u);
        if (u.seats && !flee && !riding) deploy(u);
        break;
      }
      if (!recall(u, .2f)) {
        if (u.back > (S.onMission ? 20 : 45)) retire(u);
        break;
      }
      u.back = 0;
      if (!c.driver) c.driver = c.mate ? c.mate : (uint8_t)(1 + rng_.i(200)), c.mate = 0;  // el conductor no ha vuelto: se pone el otro
      c.brake = 0;
      if (!k) return retire(u);
      S.traffic.join(u.car, seen() ? Job::Police : Job::Emergency);
      u.st = seen() ? Unit::St::Drive : Unit::St::Rail, u.plan = .5f, u.look = 1, u.away = u.stuck = 0, u.crumb = -1;
      break;
    }
    case Unit::St::Block:
      if ((k < 4 || u.t > 45 || D > 170) && hidden(c.p, 6)) {
        for (int16_t j : u.crew)
          if (j >= 0) S.crowd.ped[j].on = false;
        S.cars.remove(u.car);
        u = Unit{};
      } else if (k < 4 || u.t > 70 || (D < 14 && pv < 3))
        u.st = Unit::St::Out, u.t = 0;
      break;
    case Unit::St::Free: break;
  }
}
// Mismos mandos que el jugador: acelerador, freno y volante sobre la fisica de siempre.
void Police::drive(Unit& u, int id, float dt) {
  Session& S = *s_;
  Vehicle& c = S.cars[u.car];
  if (c.mode != CarMode::Loose) return;
  const float v = c.speed();
  if (u.st == Unit::St::Stop) {
    c.throttle = 0, c.brake = 1, c.handbrake = false;
    c.lights |= CL_BRAKE;
    return;
  }
  const int k = c_->wanted.stars(), pc = S.player.car();
  V3 to = u.aim;
  float want = 13 + 3.6f * k;
  const V3 P = S.player.pos();
  const float D = flat(P, c.p);
  if (u.sees) {
    const V3 pv = pc >= 0 ? S.cars[pc].v : V3{};
    const float lead = clampf(D / 28, 0, 1.1f);
    to = P + pv * lead;
    if (pc >= 0) {
      const V3 s = S.cars[pc].side();
      const float room = k == 1 ? 7 : k == 2 ? 6 : 1.f;  // vigilar, seguir de cerca o cerrar el paso
      if (k >= 3) to = to + s * (D < 22 ? u.flank * .55f : u.flank);
      want = fminf(want, fmaxf(0, sqrtf(pv.x * pv.x + pv.z * pv.z) + (D - room - 4) * (k >= 3 ? .9f : .6f) + (k >= 3 ? 3 : 0)));
    } else
      want = fminf(want, fmaxf(2, (D - 7) * .75f));
  }
  V3 q{to.x - c.p.x, 0, to.z - c.p.z};
  const float far = sqrtf(q.x * q.x + q.z * q.z);
  if (u.dodge != 0) q = q * (1 / fmaxf(far, .1f)) * 10.f + c.side() * u.dodge * 1.4f;
  const float e = wrap(atan2f(q.x, q.z) - c.yaw), ae = fabsf(e);
  want *= clampf(1.25f - ae * .85f, .28f, 1);
  if (!u.sees) want = fminf(want, 6 + far * .8f);
  // Atascado o encarado al reves: marcha atras con el volante al contrario
  if (u.back <= 0) {
    u.stuck = fabsf(v) < .7f && want > 2.5f ? u.stuck + dt : fmaxf(0, u.stuck - dt * 2);
    if (u.stuck > .9f || (ae > 2.2f && v < 5)) u.back = u.stuck > .9f ? 1.3f : .9f, u.stuck = 0;
  }
  float th, st = clampf(e * 2.1f, -1, 1);
  c.brake = 0;
  if (u.back > 0) {
    u.back -= dt;
    th = v > 1 ? -1.f : -.75f, st = e > 0 ? -1.f : 1.f;
  } else if (v > want + 1.5f)
    th = 0, c.brake = clampf((v - want) * .16f, .2f, 1);
  else
    th = clampf((want - v) * .5f, 0, 1);
  c.handbrake = ae > 1.1f && v > 11;
  c.throttle += clampf(th - c.throttle, -dt * 6, dt * 5);
  c.steer += clampf(st - c.steer, -dt * 5, dt * 5);
  c.lights = (uint8_t)((c.lights & ~(CL_BRAKE | CL_REVERSE)) | (c.brake > .1f ? CL_BRAKE : 0) | (v < -.5f ? CL_REVERSE : 0));
  (void)id;
}

// ---- Agentes a pie ------------------------------------------------------------------------------
void Police::provoked(V3 at) {
  angry_ = 20, sendT_ = fminf(sendT_, .3f);
  for (int i = 0; i < Crowd::kMax; ++i) {
    Ped& p = s_->crowd.ped[i];
    if (officer(i) && p.up() && p.st != PedDo::Agent && flat(p.p, at) < 40) {
      p.st = PedDo::Agent, p.goal = at, p.unit = -1;
      if (!p.funda) outfit(p);
    }
  }
}
void Police::officerThink(int i, int slot) {
  Session& S = *s_;
  Ped& p = S.crowd.ped[i];
  const Wanted& W = c_->wanted;
  const int k = W.stars(), pc = S.player.car();
  if (p.unit >= 0 && p.unit < kUnits && unit[p.unit].st == Unit::St::Out && unit[p.unit].away >= .5f) return;  // corre a su coche
  // Donde esta el jugador, segun este agente: si lo ve o lo tiene encima, donde esta; si no, donde le han dicho por la emisora
  const V3 real = S.player.pos(), P = c_->holds() || red.loVe(i) || flat(p.p, real) < 9 ? real : red.cree(i, W.known);
  const float D = flat(p.p, P);
  p.scene = P;
  if (c_->holds()) {  // los demas rodean y vigilan
    if (i == c_->cop_) return pasa(i, Deber::Arresta);
    p.foe = kNobody, pasa(i, Deber::Vigila);
    p.pose = c_->arrest == CrimeSystem::Arrest::Ticket ? Anim::Idle : isGun(p.gear) ? Anim::Aim : Anim::Guard;
    const float a = i * 2.4f;
    p.goal = P + V3{cosF(a), 0, sinF(a)} * 3.4f, p.halt = .6f, p.pace = D > 8 ? 4 : 1.6f;
    return;
  }
  const Fuerza f = c_->amenaza.fuerza();
  Mente& m = mente_[i];
  if (!seen()) {  // lo han perdido: registran a pie alrededor del ultimo sitio
    pasa(i, W.phase == Wanted::Phase::Alert ? Deber::Investiga : Deber::Registra);
    p.foe = kNobody, p.pose = isGun(p.gear) && rng_.f() < .5f ? Anim::Guard : Anim::Idle;
    if (flat(p.p, p.goal) < 1.2f && rng_.f() < .45f && gesto(i, {Anim::Scan, Anim::Point, Anim::Radio, Anim::Check, Anim::Beckon})) return;   // mira antes de cambiar de sitio
    // Se reparten la zona: cada uno, el sector que lleva mas tiempo sin mirarse, y cuando acaba lo dice
    const bool llega = flat(p.p, p.goal) < 1.2f;
    if (llega || rng_.f() < .04f || flat(p.goal, W.known) > 26) {
      const V3 r = p.p - W.known;
      if (llega && r.x * r.x + r.z * r.z > 9) red.registrado(i, (int)((atan2f(r.x, r.z) + PI) * (RedPolicial::kSectores / (2 * PI))), p.p);
      const float a = ((float)red.reparte(i, W.known, p.p) + rng_.r(.1f, .9f)) * (2 * PI / RedPolicial::kSectores) - PI, d = rng_.r(4, 18);
      p.goal = W.known + V3{sinF(a) * d, 0, cosF(a) * d};
    }
    p.pace = 2.8f, p.halt = .8f, p.scene = p.goal;
    return;
  }
  // El primero que lo tiene delante sin companeros cerca pide refuerzos, quieto y a cierta distancia
  if (radioN_ <= 0 && k >= 2 && slot == 0 && nOut_ < 3 && D > 7 && D < 30 && red.loVe(i) && gesto(i, {Anim::Radio})) {
    radioN_ = rng_.r(16, 26), pasa(i, Deber::Refuerzos), sendT_ = fminf(sendT_, 1), red.emite(Parte::Apoyo, i, P);
    return;
  }
  if (pc >= 0) {  // va en coche: a su puerta si esta parado
    p.foe = f == Fuerza::Fuego && isGun(p.gear) && D < 24 ? kPlayer : kNobody;
    pasa(i, p.foe == kPlayer ? Deber::Combate : fabsf(S.cars[pc].speed()) < 3 && D < 20 ? Deber::Arresta : Deber::Vigila);
    if (p.foe == kPlayer) return;
    const bool slow = fabsf(S.cars[pc].speed()) < 3 && D < 20;
    p.pose = Anim::Guard;
    p.goal = slow ? (slot & 1 ? S.cars.door(pc) - S.cars[pc].side() * 2.6f : S.cars.door(pc)) : p.p;
    p.pace = slow ? 4.2f : 0, p.halt = .5f;
    return;
  }
  // Con la salud muy baja ya no le pegan: lo detienen
  const bool force = f == Fuerza::Fuego ? S.player.health > 35 : f == Fuerza::Contener && angry_ > 0 && S.player.health > 35;
  if (force && (slot < 3 || isGun(p.gear))) {
    pasa(i, Deber::Combate);
    if (p.foe != kPlayer) c_->fight(i, kPlayer);
    return;
  }
  p.foe = kNobody;
  if (f == Fuerza::Palabra && slot < 2 && S.player.speed() < 2.6f) {  // un aviso, a unos pasos y con la palma por delante
    if (m.d != Deber::Advierte) pasa(i, Deber::Advierte), ++stats.warnings;
    p.goal = P, p.halt = slot ? 5.2f : 3.4f, p.pace = D > 9 ? 3.4f : 1.7f;
    p.pose = D < 8 && !slot ? Anim::Halt : Anim::Idle;
    if (slot) gesto(i, {Anim::Radio, Anim::Beckon, Anim::Point});
    return;
  }
  // Placaje: a la carrera, sin armas de fuego por medio y solo si el que huye esta al alcance. Durante una mision, no: la historia no cambia
  if (slot == 0 && k >= 2 && f != Fuerza::Fuego && !S.onMission && D < 2.3f && D > 1.1f && S.player.speed() > 3 && m.cansa <= 0 && p.actT <= 0 && S.player.state == PState::Foot && red.loVe(i)) {
    m.cansa = rng_.r(7, 11), pasa(i, Deber::Inmoviliza), ++stats.tackles;
    S.crowd.act(i, Anim::Tackle, gestureTime(Anim::Tackle));
    const V3 u = norm(V3{P.x - p.p.x, 0, P.z - p.p.z} + V3{1e-4f, 0, 0});
    p.kick = u * 5.f;
    c_->cue.add(Sfx::Punch, p.p, .6f, .8f, 30);
    if (rng_.f() < .62f && !S.player.guard) S.player.knock(u * 2.2f), c_->grab = fmaxf(c_->grab, .35f);
    return;
  }
  const float run = k == 1 ? 3.6f : k == 2 ? 4.7f : 5.1f;  // el jugador corre a 5,4: se puede escapar
  if (slot == 0) p.goal = P, p.halt = .85f, pasa(i, D < 2.4f ? Deber::Inmoviliza : D < 6 && S.player.speed() < 1 ? Deber::Arresta : Deber::Persigue);
  else {  // los demas cierran el cerco por los lados
    const float a = atan2f(p.p.x - P.x, p.p.z - P.z) + (slot & 1 ? .7f : -.7f);
    pasa(i, D < 16 ? Deber::Flanquea : Deber::Persigue);
    p.goal = P + V3{sinF(a), 0, cosF(a)} * (k == 1 ? 3.f : 1.7f), p.halt = .5f;
  }
  p.pace = D < 2.4f ? 2.2f : run;
  p.pose = D < 6 && k >= 2 ? Anim::Guard : Anim::Idle;
  if (slot && D < 9) gesto(i, {Anim::Point, Anim::Halt, Anim::Beckon});
}
void Police::orders(float dt) {
  Session& S = *s_;
  const V3 P = S.player.pos();
  struct Near {
    float d;
    int i;
  } o[kOfficers * 2];
  int n = 0;
  for (int i = 0; i < Crowd::kMax; ++i) {
    if (!officer(i)) continue;
    Ped& p = S.crowd.ped[i];
    const float d = flat(p.p, P);
    if (p.unit >= 0 && (p.unit >= kUnits || unit[p.unit].st == Unit::St::Free)) p.unit = -1;
    if ((p.st == PedDo::Agent || p.st == PedDo::Down) && d > 95 && hidden(p.p, 1)) {  // muy lejos y sin nadie mirando
      p.on = false;
      continue;
    }
    if (p.st != PedDo::Agent) continue;
    if (!c_->wanted.stars() && p.foe == kPlayer) p.foe = kNobody, p.pose = Anim::Idle;   // ya nadie lo busca
    if (!c_->wanted.stars() && p.unit >= 0 && unit[p.unit].post >= 0) continue;  // esta investigando
    if (!c_->wanted.stars() && p.unit < 0 && p.foe == kNobody) {  // todo en calma: guarda lo que lleve, da el aviso y vuelve a pasear
      if (mente_[i].d != Deber::Vuelve) pasa(i, Deber::Vuelve), p.pace = 0, p.goal = p.p, p.pose = Anim::Idle;
      if (p.gear != G_NONE || p.actT > 0) continue;
      if (mente_[i].t < 2.5f && gesto(i, {Anim::Radio, Anim::Scan})) continue;
      S.crowd.dismiss(i), pasa(i, Deber::Patrulla);
      p.pose = Anim::Idle;
      continue;
    }
    if (n < kOfficers * 2) {
      int k = n++;
      while (k > 0 && o[k - 1].d > d) o[k] = o[k - 1], --k;
      o[k] = {d, i};
    }
  }
  nOut_ = stats.officers = n;
  for (const Ped& p : S.crowd.ped) nOut_ += p.st == PedDo::Alight && p.riding() && p.role != Role::Civil;
  if (!c_->wanted.stars()) {
    stillT_ = doorT_ = 0;
    return;
  }
  for (int k = 0; k < n; ++k)
    if ((o[k].i + turn_) % 5 == 0) officerThink(o[k].i, k);
  // Agarre: hay que tenerlo al lado un momento; moverse lo retrasa y golpear lo corta.
  const PState st = S.player.state;
  // Intenta llegar a su coche y tiene a un agente delante: a los dos segundos lo sujeta. Antes se quedaban los dos ahi, empujandose sin fin
  const bool tapado = S.player.walkingToCar() && n && o[0].d < 1.5f;
  tapa_ = tapado ? tapa_ + dt : fmaxf(0, tapa_ - dt * .3f);
  const bool foot = st == PState::Foot || st == PState::Down || st == PState::Stoop || (tapado && tapa_ > 2);
  bool close = false;
  if (n && !c_->holds() && S.grace <= 0) {
    const Ped& p = S.crowd.ped[o[0].i];
    close = foot && o[0].d < 1.6f && (p.actT <= 0 || p.act == Anim::Tackle) && fabsf(p.p.y - P.y) < 1.5f && (p.foe != kPlayer || S.player.health < 36 || st == PState::Down) && c_->provoke < 1.2f;
    if (close) {
      const float rate = st == PState::Down ? 1.2f : S.player.speed() < .8f ? 1.1f : S.player.speed() < 3 ? .75f : .45f;
      if (c_->grab <= 0 && !c_->minor()) c_->voz(caso("poli.manos"), S.dialogo.peaton(o[0].i), "Policía");
      c_->grab = fminf(1, c_->grab + rate * dt);
      if (c_->grab >= 1 && st == PState::Enter) S.player.cancelEnter();
      if (c_->grab >= 1) c_->minor() ? c_->ticket(o[0].i) : c_->beginArrest(o[0].i);
    }
    // En un coche parado: lo sacan
    const int pc = S.player.car();
    int puller = -1;
    if (st == PState::Drive && fabsf(S.cars[pc].speed()) < 1.6f)
      for (int k = 0; k < n && puller < 0; ++k)
        if (const Ped& q = S.crowd.ped[o[k].i]; q.foe == kNobody && fminf(flat(q.p, S.cars.door(pc)), flat(q.p, S.cars.door(pc) - S.cars[pc].side() * 2.6f)) < 2.1f) puller = o[k].i;
    if (puller >= 0 && c_->minor()) c_->ticket(puller);  // por la ventanilla
    else if (puller >= 0) {
      if ((doorT_ += dt) > 1.4f) {
        doorT_ = 0;
        S.crowd.act(puller, Anim::Pull, .6f);
        if (!S.player.tryExit()) S.player.ejectAt(S.cars.door(pc) + V3{0, .3f, 0}, S.cars[pc].yaw);
        c_->grab = .55f;
      }
    } else
      doorT_ = fmaxf(0, doorT_ - dt * 2);
  }
  if (!close) c_->grab = fmaxf(0, c_->grab - dt * 1.3f);
  if ((pitoT_ -= dt) <= 0 && n && o[0].d < 13 && foot && seen() && !c_->holds() && c_->wanted.stars() > 1) {  // el silbato; las voces, en npc/dialogo
    c_->cue.add(Sfx::Whistle, S.crowd.ped[o[0].i].p, .5f, 1, 45);
    pitoT_ = rng_.r(9, 16);
  }
}
// Parejas a pie por el centro. Aparecen fuera de la vista: un vecino que nadie mira pasa a ser agente.
void Police::beat(float dt) {
  if ((beatT_ -= dt) > 0) return;
  Session& S = *s_;
  beatT_ = S.onMission ? .5f : 4;
  const V3 P = S.player.pos();
  int n = 0, pick = -1;
  for (int i = 0; i < Crowd::kMax; ++i) {
    Ped& p = S.crowd.ped[i];
    if (!p.up()) continue;
    if (officer(i)) {
      // Ha seguido su ronda por otro barrio. Y durante una mision no hay ronda: la historia esta medida sin agentes que pasaban por ahi
      if (p.st != PedDo::Agent && p.unit < 0 && (S.onMission ? flat(p.p, P) > 20 : flat(p.p, P) > 90) && hidden(p.p, 1)) S.crowd.drop(p);
      else ++n;
    } else if (p.role == Role::Civil && p.st == PedDo::Walk && flat(p.p, P) > 32 && hidden(p.p, 1)) pick = i;
  }
  const int z = S.world->zoneAt(P.x, P.z), station = S.world->findPoi("police", P);
  const bool post = station >= 0 && flat({S.world->poi[station].x, 0, S.world->poi[station].z}, P) < 130;
  if (n >= (post ? 2 : z <= WZ_FINANCIAL || z == WZ_BEACH ? 1 : 0) || c_->wanted.stars()) return;
  if (S.onMission) return;
  if (pick < 0 && S.crowd.supplied()) {          // con multitud, los de lejos no tienen cuerpo completo: el agente ocupa el sitio de uno de ellos
    float bd = 80;
    for (int i = 0; i < Multitud::kMax; ++i)
      if (const auto& q = S.multitud.g[i]; q.folk >= 0 && q.st == Multitud::St::Walk && q.lead < 0 && q.n == 1 && !q.jog && q.edge >= 0)
        if (const float d = flat(q.p, P); d > 26 && d < bd && hidden(q.p, 1)) bd = d, pick = i;
    if (pick < 0) return;
    const V3 at = S.multitud.g[pick].p;
    const float yaw = S.multitud.g[pick].yaw;
    S.multitud.leave(pick, S.crowd);
    const int i = newOfficer(Role::Police, at, yaw, -1);
    if (i >= 0) S.crowd.ped[i].talkable = true;   // orders() lo pone a pasear
    return;
  }
  if (pick < 0) return;
  Ped& p = S.crowd.ped[pick];
  p.role = Role::Police, p.badge = (uint8_t)(1 + rng_.i(200)), p.look = officerLook(p.badge, false), p.hp = 90, p.talkable = true, outfit(p);
}

void Police::update(float dt) {
  Session& S = *s_;
  const Wanted& W = c_->wanted;
  const int k = W.stars();
  ++turn_;
  for (int i = 0; i < S.crowd.nboarded; ++i)  // un agente acaba de sentarse en su coche
    if (const Crowd::Seated& q = S.crowd.boarded[i]; q.role != Role::Civil && q.unit >= 0 && q.unit < kUnits && unit[q.unit].car == q.car) ++unit[q.unit].seats, ++stats.boarded, unit[q.unit].crew[q.seat & 1] = -1;
  sendT_ -= dt, blockT_ -= dt, radioN_ -= dt;
  angry_ = k ? fmaxf(0, angry_ - dt) : 0;
  eyes(dt);
  { Sonda::Tramo t(Tr::Aire); sky(dt); }
  red.update(dt), perceive(dt);
  if (const bool busca = k && W.phase == Wanted::Phase::Search; busca != buscan_) {   // lo acaban de perder: lo dice el que estaba mas cerca
    if ((buscan_ = busca)) red.emite(Parte::Perdido, nearest(W.known, 60), W.known, W.knownV);
  }
  if (k && seen() && S.player.car() >= 0) {
    const V3 p = S.player.pos();
    if (!ntrail_ || flat(trail_[(ntrail_ - 1) % kTrail], p) > 6) trail_[ntrail_++ % kTrail] = p;
  }
  if (!k) ntrail_ = 0;
  if (k && !c_->holds()) {
    dispatch(kWant[k]);
    if (k >= 4 && blockT_ <= 0 && seen()) blockT_ = 13, roadblock();
  }
  S.traffic.nsiren = 0;
  stats.units = 0;
  for (int i = 0; i < kUnits; ++i) {
    Unit& u = unit[i];
    if (u.st == Unit::St::Free || cual_[i] != u.car) patrulla_[i] = 0, cual_[i] = u.st == Unit::St::Free ? (int16_t)-1 : u.car;   // otra en su hueco: aun no la ha visto
    if (u.st == Unit::St::Free) continue;
    u.t += dt, u.plan -= dt;
    if ((turn_ + i) % kUnits == 0) think(u, i);  // cada patrulla decide unas cinco veces por segundo, de una en una
    if (u.st == Unit::St::Free) { patrulla_[i] = 0, cual_[i] = -1; continue; }
    ++stats.units;
    if (u.st == Unit::St::Drive || u.st == Unit::St::Stop) drive(u, i, dt);
    const Vehicle& c = S.cars[u.car];
    if (c.lights & CL_SIREN && (u.st == Unit::St::Rail || u.st == Unit::St::Drive) && S.traffic.nsiren < 6) S.traffic.siren[S.traffic.nsiren++] = {c.p, c.fwd()};
  }
  S.traffic.guests = stats.units;
  orders(dt), tools(dt);
  beat(dt);
  recognize(dt), scenes(dt);
  if ((radioT_ -= dt) <= 0 && k && stats.units) {  // la central va dando instrucciones
    radioT_ = rng_.r(9, 15);
    ++stats.radios, walkie(.55f, rng_.r(.92f, 1.1f));
  }
}
void Police::walkie(float vol, float pitch) {
  const V3 P = s_->player.pos();
  V3 at;
  float d = 32;
  for (int i = 0; i < Crowd::kMax; ++i) if (officer(i)) if (const float q = flat(s_->crowd.ped[i].p, P); q < d) d = q, at = s_->crowd.ped[i].p;
  for (const Unit& u : unit) if (u.st != Unit::St::Free && u.car >= 0) if (const float q = flat(s_->cars[u.car].p, P); q < d) d = q, at = s_->cars[u.car].p;
  if (d < 32) c_->cue.add(Sfx::Radio, at, vol, pitch, 34);
}
// Uno por paso, por turno: a la vista (en el encuadre, a menos de 110 m y sin nada delante) o con la sirena al alcance del oido
void Police::perceive(float dt) {
  for (float& t : pie_) t = fmaxf(0, t - dt);
  for (float& t : patrulla_) t = fmaxf(0, t - dt);
  if (s_->inside() >= 0 || !c_->wanted.stars()) return;   // en calma no se ensena nada
  const V3 e = s_->cam.camera().eye;
  auto sees = [&](V3 p, float r) { return flat(e, p) < 110 && s_->r->gfx->visible(p, r) && s_->col.ray(e, p) > .97f; };
  constexpr int all = Crowd::kMax + kUnits;
  static_assert(Crowd::kMax == 40);
  for (int n = 0, rays = 0; n < all && rays < 2; ++n) {
    mira_ = (mira_ + 1) % all;
    if (mira_ < Crowd::kMax) {
      if (!officer(mira_)) continue;
      ++rays;
      if (sees(s_->crowd.ped[mira_].p + V3{0, 1.5f, 0}, 1)) pie_[mira_] = 1.6f;
      continue;
    }
    const Unit& u = unit[mira_ - Crowd::kMax];
    if (u.st == Unit::St::Free || u.car < 0) continue;
    const Vehicle& c = s_->cars[u.car];
    ++rays;
    if ((c.lights & CL_SIREN && flat(e, c.p) < 95) || sees(c.p + V3{0, 1.4f, 0}, 2.5f)) patrulla_[mira_ - Crowd::kMax] = 1.6f;
  }
}
float Police::closest() const {
  float d = 1e9f;
  const V3 P = s_->player.pos();
  for (int i = 0; i < Crowd::kMax; ++i) if (officer(i)) d = fminf(d, flat(s_->crowd.ped[i].p, P));
  for (const Unit& u : unit) if (u.st != Unit::St::Free && u.car >= 0) d = fminf(d, flat(s_->cars[u.car].p, P));
  return d;
}
// Con un expediente abierto, cualquier agente que lo tenga delante el tiempo suficiente acaba atando cabos. Primero lo mira, luego
// consulta por radio y despues va a por el. Otra ropa u otro coche lo despistan.
void Police::recognize(float dt) {
  if (c_->wanted.stars() || c_->holds() || s_->inside() >= 0 || s_->onMission) {
    susp_ = 0, radioed_ = false;
    return;
  }
  if ((suspT_ -= dt) > 0) return;
  suspT_ = .25f;
  const Seen me = c_->appearance();
  float m = c_->cases.match(me);
  if (s_->eco.debt > 1500) m = fmaxf(m, .22f);  // demasiadas multas sin pagar
  int who = -1;
  float best = 0;
  const V3 at = s_->player.pos() + V3{0, 1.3f, 0};
  if (m > .02f) {
    for (int i = 0; i < Crowd::kMax; ++i) {
      if (!officer(i) || !s_->crowd.ped[i].up()) continue;
      const Ped& p = s_->crowd.ped[i];
      const float d = flat(p.p, at);
      if (d > 17 || !canSee(p.p + V3{0, 1.6f, 0}, p.yaw, 20, at, susp_ > .3f)) continue;
      if (const float v = 1.25f - d / 17; v > best) best = v, who = i;
    }
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& c = s_->cars[i];
      if (c.mode == CarMode::None || !c.police || !c.driver || i == s_->player.car() || flat(c.p, at) > 22) continue;
      if (canSee(c.p + V3{0, 1.3f, 0}, c.yaw, 24, at, false)) best = fmaxf(best, .9f - flat(c.p, at) / 30);
    }
  }
  susp_ = clampf(susp_ + (best > 0 ? .25f * best * m * .55f : -.04f), 0, 1);
  if (who >= 0 && susp_ > .25f) s_->crowd.ped[who].gaze = 1.2f;
  if (who >= 0 && susp_ > .55f && !radioed_) {
    radioed_ = true;
    Ped& p = s_->crowd.ped[who];
    p.yaw = atan2f(at.x - p.p.x, at.z - p.p.z);
    s_->crowd.act(who, Anim::Radio, gestureTime(Anim::Radio));
    red.emite(Parte::Sospecha, who, s_->player.pos());
    c_->voz(caso("radio.sospecha"), s_->dialogo.peaton(who), "Policía", 0, Prio::Policia, Canal::Policial);
    c_->cue.add(Sfx::Radio, p.p, .6f, 1, 40);
  }
  if (susp_ < .2f) radioed_ = false;
  if (susp_ < 1) return;
  int stars = 1;
  for (const Case& k : c_->cases.list) if (k.state && k.hero == s_->hero && k.crime >= (uint8_t)Crime::Robbery) stars = 2;
  susp_ = 0, radioed_ = false, ++c_->stats.known;
  c_->wanted.set(stars, s_->player.pos());
  c_->worst_ = 58, seenT_ = 1, sendT_ = 1;
  if (who >= 0) c_->voz(caso("poli.alto"), s_->dialogo.peaton(who), "Policía");
  if (who >= 0) {
    Ped& p = s_->crowd.ped[who];
    p.st = PedDo::Agent, p.goal = p.p;
    if (!p.funda) outfit(p);
  }
}
int Police::park(V3 at, float reach) {
  V3 q;
  float yaw;
  if (!s_->curb(at, 2.4f, false, &q, &yaw) || flat(q, at) > reach || !s_->cars.clearSpot(q, 3)) return -1;
  const int i = s_->cars.spawn(CarKind::Police, 0, q, yaw, CarMode::Loose);
  if (i >= 0) s_->cars[i].police = 1, s_->cars[i].brake = 1;
  return i;
}
void Police::await(int poi, int cars) {  // la pantalla esta en negro: han llegado mientras estaba dentro
  const WPoi& o = s_->poi(poi);
  const V3 door{o.x, o.y, o.z}, f{-sinF(o.yaw), 0, -cosF(o.yaw)}, r{f.z, 0, -f.x};
  for (int n = 0; n < cars; ++n) {
    int slot = -1;
    for (int i = 0; i < kUnits && slot < 0; ++i) if (unit[i].st == Unit::St::Free) slot = i;
    const int c = slot < 0 ? -1 : park(door + f * 7.f + r * (n ? 9.f : 0.f), 34);
    if (c < 0) return;
    s_->cars[c].lights |= CL_SIREN;
    Unit& u = unit[slot];
    u = Unit{};
    u.st = Unit::St::Out, u.car = (int16_t)c;
    for (int k = 0; k < 2; ++k) {
      V3 q = door + f * (8.5f + 1.5f * (float)n) + r * ((k ? 3.4f : -3.4f) + 2.f * (float)n);
      GroundHit g;
      if (s_->col.ground(q.x, q.z, q.y + 2, g)) q.y = g.y;
      s_->col.push(q, .3f, 1.7f);
      u.crew[k] = (int16_t)newOfficer(Role::Police, q, o.yaw, slot);
      if (u.crew[k] >= 0) s_->crowd.ped[u.crew[k]].pose = Anim::Guard, pasa(u.crew[k], Deber::Vigila);
    }
  }
}
// Mientras un expediente esta reciente hay una pareja en el lugar: uno toma notas, el otro pregunta. Llegan sin que se les vea.
void Police::scenes(float dt) {
  if ((sceneT_ -= dt) > 0 || c_->wanted.stars() || s_->inside() >= 0) return;
  sceneT_ = 1.5f;
  const V3 P = s_->player.pos();
  for (int n = 0; n < Cases::kMax; ++n) {
    const Case& q = c_->cases.list[n];
    if (q.state != 1 || q.heat < 55 || c_->clock() - q.opened > 9 || (Crime)q.crime < Crime::Carjack) continue;
    V3 at{q.x, P.y + 30, q.z};
    const float d = flat(at, P);
    if (d < 38 || d > 125) continue;
    bool busy = false;
    int slot = -1;
    for (int i = 0; i < kUnits; ++i) {
      busy |= unit[i].st != Unit::St::Free && unit[i].post >= 0;
      if (unit[i].st == Unit::St::Free) slot = i;
    }
    if (busy || slot < 0) return;
    GroundHit g;
    if (!s_->col.ground(at.x, at.z, at.y, g)) continue;
    at.y = g.y;
    if (!hidden(at, 4)) continue;
    const int c = park(at, 40);
    if (c < 0) continue;
    if (!hidden(s_->cars[c].p, 5)) {
      s_->cars.remove(c);
      continue;
    }
    Unit& u = unit[slot];
    u = Unit{};
    u.st = Unit::St::Out, u.car = (int16_t)c, u.post = (int8_t)n;
    const float a = vi::hash01((uint32_t)n, (uint32_t)q.opened) * 6.28f;
    for (int k = 0; k < 2; ++k) {
      V3 o = at + V3{sinF(a + k * 2.4f), 0, cosF(a + k * 2.4f)} * (1.2f + 1.4f * (float)k);
      s_->col.push(o, .3f, 1.7f);
      const int i = newOfficer(Role::Police, o, a, slot);
      u.crew[k] = (int16_t)i;
      if (i < 0) continue;
      Ped& p = s_->crowd.ped[i];
      p.gear = G_NONE, p.goal = o, p.pace = 0, pasa(i, Deber::Investiga);
      p.pose = k ? Anim::Talk : Anim::Write, p.scene = k ? o + V3{sinF(a), 0, cosF(a)} * 1.1f : at;
      if (!k) continue;
      const int w = s_->crowd.agent(Role::Civil, randomLook((uint32_t)q.opened * 77 + n), o + V3{sinF(a), 0, cosF(a)} * 1.15f, a + PI);  // un vecino que lo vio
      if (w >= 0) s_->crowd.ped[w].st = PedDo::Talk, s_->crowd.ped[w].mate = -1, s_->crowd.ped[w].home = o, s_->crowd.ped[w].t = 70;
    }
    return;
  }
}
// ---- Helicopteros -------------------------------------------------------------------------------
// Con cuatro estrellas sale uno, al rato de haberlas alcanzado; con cinco, otro. Nunca aparecen los dos a la vez ni a la vista
void Police::sky(float dt) {
  const int k = c_->wanted.stars();
  for (int h = 0; h < kAire; ++h) {
    Helicoptero& H = aire[h];
    const bool toca = k >= 4 + h && c_->wanted.phase != Wanted::Phase::Calm;
    if (!H.on()) {
      if (!toca) cielo_[h] = fmaxf(cielo_[h], h ? 14.f : 6.f);
      else if ((cielo_[h] -= dt) <= 0) {
        if (H.sale()) ++stats.flights, red.emite(Parte::Apoyo, -1, c_->wanted.known); else cielo_[h] = 1;
      }
      continue;
    }
    if (!toca && k < 4 && !c_->holds()) H.vuelve();
    H.update(dt);
    if (!H.on()) cielo_[h] = k >= 5 ? 22 : 38;       // el relevo tarda
  }
}
int Police::land(Role r, uint32_t badge, V3 p, float yaw, int) {
  if (!room()) return -1;
  const int i = s_->crowd.agent(r, officerLook(badge, r == Role::Special), p, yaw);
  if (i < 0) return -1;
  Ped& q = s_->crowd.ped[i];
  q.badge = (uint8_t)badge, equip(q, -1), red.entra(i, c_->wanted.known);
  q.st = PedDo::Rope, q.gear = G_NONE;
  ++nOut_, ++stats.roped;
  return i;
}
void Police::standDown() {
  for (Helicoptero& h : aire) h.vuelve();
  red.clear(), buscan_ = false;
  for (Unit& u : unit)
    if (u.st == Unit::St::Rail || u.st == Unit::St::Drive) retire(u);
  angry_ = 0;
}
}  // namespace gp4
