#include "game/gameplay/missions.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace gp4 {
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

void Missions::reset() {
  Session* s = s_;
  *this = Missions{};
  s_ = s;
}
V3 Missions::anchor(const char* a, float* yaw) const {
  const WorldData& w = *s_->world;
  if (yaw) *yaw = 0;
  if (a[0] == '@') {
    char* e;
    V3 p;
    p.x = strtof(a + 1, &e);
    p.z = strtof(e + 1, nullptr);
    float s, lat;
    const int k = w.nearestEdge(p.x, p.z, 300, &s, &lat);
    if (k >= 0) p.y = w.along(k, s, 0).y;
    return p;
  }
  if (a[0] == '#') {
    for (int i = 0; i < w.nplace; ++i)
      if (!strcmp(w.str(w.place[i].name), a + 1)) return {w.place[i].x, w.place[i].y, w.place[i].z};
    return {};
  }
  const int i = w.poiNamed(a);
  if (i < 0) return {};
  if (yaw) *yaw = w.poi[i].yaw;
  return {w.poi[i].x, w.poi[i].y, w.poi[i].z};
}
V3 Missions::kerb(V3 p) const {
  const WorldData& w = *s_->world;
  float d, lat;
  const int e = w.nearestEdge(p.x, p.z, 300, &d, &lat);
  if (e < 0) return p;
  const float hw = w.edge[e].hw - 1.2f;
  return w.along(e, d, clampf(lat, -hw, hw));
}
// El coche al que habra que seguir espera aparcado delante del sitio, en el mismo sentido en
// que llega el jugador: asi arranca por delante y no hay que dar la vuelta para seguirlo.
// El coche al que se seguia vuelve al trafico: parado para siempre en su destino atascaria la calle
void Missions::freeTail(float pause) {
  if (tail_ >= 0 && s_->traffic.driver(tail_).on) {
    Driver& d = s_->traffic.driver(tail_);
    d.job = Job::Wander, d.npath = 0, d.pace = 1, d.arrived = false, d.goalS = -1, d.pause = pause;
  }
  tail_ = camCar = -1;
}
void Missions::stageTail(const Step& q) {
  const WorldData& w = *s_->world;
  const int dir = s_->gps.goalDir();
  float d, lat;
  const int e = w.nearestEdge(target.x, target.z, 60, &d, &lat);
  if (e < 0 || dir < 0) return;
  const WEdge& E = w.edge[e];
  const V3 a = w.along(e, clampf(d + (dir ? -15.f : 15.f), E.trimA + 3, E.len - E.trimB - 3), dir ? -E.hw * .5f : E.hw * .5f);
  if (s_->r->gfx->visible({a.x, a.y + 1, a.z}, 3) && flat(a, s_->player.pos()) < 125) return;
  tail_ = s_->traffic.spawnGoto(ModelKind{(CarKind)(q.k & 255), q.k >> 16 ? (uint16_t)((q.k >> 16) - 1) : kNoModel}, q.k >> 8 & 15, a, anchor(q.b, nullptr), Job::Goto, Temper::Normal);
  if (tail_ >= 0) s_->traffic.driver(tail_).pause = 1e6f;
}
V3 Missions::control(int c, int i) const {
  const WorldData& w = *s_->world;
  const float x = kCircuit[c].pt[i][0], z = kCircuit[c].pt[i][1];
  float d;
  const int e = w.nearestEdge(x, z, 300, &d);
  return e < 0 ? V3{x, 0, z} : w.along(e, d, 0);
}
int Missions::offeredTo(int hero) const {
  for (int i = 0; i < kMissions; ++i)
    if (available(i) && (kMission[i].hero == MH_ANY || kMission[i].hero == hero)) return i;
  return -1;
}
int Missions::offered() const { return offeredTo(s_->hero); }
int Missions::chapter() const {
  for (int i = 0; i < kMissions; ++i)
    if (!(done >> i & 1)) return kMission[i].chapter;
  return kChapters;
}
// Al principio cada uno vive lo suyo; desde que se conocen se puede cambiar de uno a otro cuando no hay nada entre manos.
bool Missions::canSwap() const { return !active() && !failed_ && (done & 3) == 3 && !s_->crime.wanted.stars() && !s_->crime.holds() && s_->player.state != PState::Down; }
V3 Missions::startOf(int i) const { return anchor(kMission[i].start); }
void Missions::setTarget(V3 p, float r, const char* n) {
  hasTarget = true, target = p, targetR = r;
  s_->gps.set(p, n);
}
void Missions::clearTarget() {
  if (hasTarget) s_->gps.clear();
  hasTarget = false;
}
void Missions::cleanup() {
  clearTarget();
  for (int k = 0; k < kCast; ++k) {
    if (cast_[k] >= 0) s_->crowd.dismiss(cast_[k]);
    cast_[k] = -1, castName_[k] = nullptr, aboard_[k] = join_[k] = alight_[k] = false;
  }
  for (int& f : foe_) {
    if (f >= 0 && s_->crowd.ped[f].on && s_->crowd.ped[f].role == Role::Crew) s_->crowd.ped[f].foe = kNobody, s_->crowd.ped[f].role = Role::Civil, s_->crowd.dismiss(f);
    f = -1;
  }
  freeTail(0);
  if (car_ >= 0) s_->cars[car_].mission = false;
  car_ = -1;
  timer = -1, fragile_ = 0, timeout_ = nullptr;
  objective = line = speaker = optA = optB = nullptr;
  lineT = 0, count = total = 0, scene = -1;
  if (cut_) s_->cam.forced = false;
  cut_ = skip_ = false;
  s_->nrider = 0;
  st_ = nullptr;
  job = JobKind::None;
}
void Missions::fail(const char* w) {
  lastJob_ = job, lastIndex_ = index;
  cleanup();
  failed_ = true, good = false, why = w;
}
void Missions::abort(const char* w) {
  if (active()) fail(w);
}
void Missions::retry() {
  failed_ = false;
  s_->crime.clear();
  if (lastJob_ == JobKind::Story) {
    // Vuelve al punto de partida, sin repetir la presentacion
    float y;
    const V3 p = anchor(kMission[lastIndex_].start, &y);
    s_->go(Session::Go::Place, -1, p + V3{0, .5f, 0} - V3{sinF(y), 0, cosF(y)} * 3.f, y);
    s_->player.health = 100;
    startStory(lastIndex_);
    skip_ = true;
  } else if (lastJob_ == JobKind::Race) {
    startRace(lastIndex_);
  } else if (lastJob_ == JobKind::Taxi)
    startTaxi();
  else if (lastJob_ == JobKind::Delivery)
    startDelivery();
}
bool Missions::startStory(int i) {
  if (active() || i < 0 || !available(i)) return false;
  cleanup();
  failed_ = false;
  job = JobKind::Story, index = i;
  reward_ = kMission[i].reward;
  st_ = kMission[i].step;
  enter();
  return true;
}
// Metros por carretera entre dos puntos (o en linea recta si no hay camino)
float Missions::roadTo(V3 a, V3 b) const {
  static uint16_t path[RoutePlanner::kMaxPath];
  const Lanes& L = s_->traffic.lanes;
  float s, ts, m = 0;
  const Lane u = L.nearest(a, 200, &s), v = L.nearest(b, 200, &ts);
  if (u >= 0 && v >= 0) {
    const WEdge& T = L.E(v);
    if (s_->traffic.planner.find(u, s, Lanes::edge(v), Lanes::dir(v) ? T.len - T.trimB - ts : T.trimA + ts, true, path, RoutePlanner::kMaxPath, &m)) return m;
  }
  return flat(a, b) * 1.4f;
}
// Tiempo justo para lo que queda de recorrido a `speed` m/s de media: vale para cualquier trayecto sin medirlo a mano
float Missions::limitFor(const Step* q, float speed) const {
  V3 p = s_->player.pos();
  float m = 0, t = 24;
  for (++q; q->op != Op::End && q->op != Op::NoTimer; ++q)
    if (q->op == Op::Go && q->a[0] != '$') {
      const V3 to = anchor(q->a);
      m += roadTo(p, to), p = to, t += 9;
    }
  return m / speed + t;
}
void Missions::circuitTimes(int c, float& gold, float& limit) const {
  float m = 0;
  for (int i = 1; i < kCircuit[c].n; ++i) m += roadTo(control(c, i - 1), control(c, i));
  gold = m / 21 + 4, limit = m / 11.5f + 15;
}
int Missions::pedOf(const char* w) const {
  for (int k = 0; k < kCast; ++k)
    if (castName_[k] && cast_[k] >= 0 && !strcmp(castName_[k], w)) return cast_[k];
  return -1;
}
int Missions::foes() const {
  int n = 0;
  for (int f : foe_) n += f >= 0;
  return n;
}
// Punto de acera a cierta distancia, para recoger y dejar gente.
bool Missions::curb(float a, float b, V3& p, V3 from) {
  const WorldData& w = *s_->world;
  for (int t = 0; t < 400; ++t) {
    const int e = rng_.i(w.nedge);
    const WEdge& E = w.edge[e];
    if (E.sw <= 0 || E.len - E.trimA - E.trimB < 30 || E.special) continue;
    const float s = rng_.r(E.trimA + 10, E.len - E.trimB - 10);
    p = w.along(e, s, (rng_.f() < .5f ? 1 : -1) * (E.hw + 1.1f));
    const float d = flat(p, from);
    if (d > a && d < b) return true;
  }
  return false;
}
bool Missions::startTaxi() {
  if (active()) return false;
  if (!s_->player.driving() || s_->cars[s_->player.car()].kind != CarKind::Taxi) return false;
  cleanup();
  failed_ = false;
  const V3 at = s_->player.pos();
  if (!curb(120, 420, dynP_[0], at)) return false;
  // Destino: un local o una plaza con nombre
  const WorldData& w = *s_->world;
  int k = 0;
  for (int t = 0; t < 40; ++t) {
    k = rng_.i(w.npoi);
    const float d = flat({w.poi[k].x, 0, w.poi[k].z}, dynP_[0]);
    if (d > 260 && d < 1700) break;
  }
  const char* dest = w.str(w.poi[k].name);
  const float d = roadTo(dynP_[0], {w.poi[k].x, w.poi[k].y, w.poi[k].z});
  car_ = s_->player.car();
  s_->cars[car_].mission = true;
  snprintf(text_[0], sizeof text_[0], "Llevar al cliente: %s", dest);
  snprintf(text_[1], sizeof text_[1], "%s, por favor. Tengo algo de prisa.", dest);
  int n = 0;
  dyn_[n++] = {Op::Cast, "$0", "Cliente"};
  dyn_[n++] = {Op::Go, "$0", "Recoge al cliente", 11, 0, GF_OWN | GF_STOP};
  dyn_[n++] = {Op::Pick, nullptr, "El cliente sube", 0, 0, 0};
  dyn_[n++] = {Op::Say, "Cliente", text_[1]};
  dyn_[n++] = {Op::Timer, nullptr, "El cliente se cansó de esperar.", 70 + d * .22f};
  dyn_[n++] = {Op::Go, dest, text_[0], 15, 0, GF_OWN | GF_STOP};
  dyn_[n++] = {Op::Drop, dest, nullptr, 0, 0, 0};
  dyn_[n++] = {Op::End};
  job = JobKind::Taxi, index = -1;
  reward_ = 25 + (int)(d * .14f);
  st_ = dyn_;
  enter();
  return true;
}
bool Missions::startDelivery() {
  if (active()) return false;
  cleanup();
  failed_ = false;
  const V3 at = s_->where();
  int n = 0;
  dyn_[n++] = {Op::Car, "$7", "la furgoneta de reparto", 0, 0, (int)CarKind::Van | 1 << 8 | 439 << 16};
  dynP_[7] = at;
  dyn_[n++] = {Op::Board, "Subir a la furgoneta de reparto", nullptr};
  V3 from = at;
  float sum = 0;
  for (int i = 0; i < 4; ++i) {
    if (!curb(130, 480, dynP_[i], from)) return false;
    sum += flat(from, dynP_[i]);
    from = dynP_[i];
  }
  dyn_[n++] = {Op::Timer, nullptr, "Los pedidos llegaron tarde.", 85 + sum * .19f};
  static const char* const A[4] = {"$0", "$1", "$2", "$3"};
  for (int i = 0; i < 4; ++i) {
    snprintf(text_[i], sizeof text_[i], "Entrega %d de 4", i + 1);
    dyn_[n++] = {Op::Go, A[i], text_[i], 11, 0, GF_OWN | GF_STOP};
  }
  dyn_[n++] = {Op::End};
  job = JobKind::Delivery, index = -1;
  reward_ = 90 + (int)(sum * .16f);
  st_ = dyn_;
  enter();
  return true;
}
bool Missions::startRace(int c) {
  if (active() || c < 0 || c >= kCircuits) return false;
  cleanup();
  failed_ = false;
  const Circuit& R = kCircuit[c];
  dynP_[0] = control(c, 0);
  circuitTimes(c, raceGold_, raceLimit_);
  int n = 0;
  dyn_[n++] = {Op::Go, "$0", "Ir a la salida con un vehículo", 15, 0, GF_CAR};
  dyn_[n++] = {Op::Checks, nullptr, R.name, raceLimit_, 0, c};
  dyn_[n++] = {Op::End};
  job = JobKind::Race, index = c;
  reward_ = 0;
  st_ = dyn_;
  enter();
  return true;
}
void Missions::next() {
  if (!st_) return;
  ++st_;
  enter();
}
void Missions::finish() {
  const JobKind j = job;
  const int i = index;
  if (j == JobKind::Race) {
    const Circuit& R = kCircuit[i];
    const bool first = !(races >> i & 1), gold = raceT_ < raceGold_;
    reward_ = (first ? R.prize : R.prize / 3) + (gold ? R.prize / 2 : 0);
    if (best[i] <= 0 || raceT_ < best[i]) best[i] = raceT_;
    races |= (uint16_t)(1u << i);
  } else if (j == JobKind::Taxi) {
    reward_ += timer > 0 ? (int)(timer * .8f) : 0;  // propina
    ++fares;
  } else if (j == JobKind::Delivery)
    ++parcels;
  s_->eco.earn(reward_);
  if (j == JobKind::Story) {
    done |= 1u << i;
    s_->crime.arsenal.reward(i);  // algunos contactos dan algo mas que dinero
    if (kMission[i].hero == MH_ANY) s_->other.eco.earn(reward_);  // en lo que hacen juntos cobran los dos
  }
  cleanup();
  reward = reward_, good = finished = true;
}
static V3 dynamic(const V3* p, const char* a) { return p[a[1] - '0']; }

void Missions::enter() {
  Session& s = *s_;
  t_ = 0;
  if (!st_) return;
  const Step& q = *st_;
  float yaw = 0;
  auto at = [&](const char* a) {
    if (a[0] != '$') return anchor(a, &yaw);
    V3 p = dynamic(dynP_, a);
    if (p.y == 0) {
      float d, lat;
      const int e = s.world->nearestEdge(p.x, p.z, 200, &d, &lat);
      if (e >= 0) p.y = s.world->along(e, d, 0).y;
    }
    return p;
  };
  switch (q.op) {
    case Op::Say: {
      if (skip_) { next(); return; }
      speaker = q.a, line = q.b, lineNew = true, speakerPed = pedOf(q.a);
      lineT = q.x > 0 ? q.x : 1.3f + .058f * (float)strlen(q.b);
      ++shot_, shotT_ = 0;
      break;
    }
    case Op::Cast: {
      V3 p = at(q.a);
      if (q.a[0] == '#' || q.a[0] == '@') p = p + V3{2.2f + (float)q.k * .9f, 0, 1.4f};
      else if (q.a[0] != '$') p = p + V3{cosF(yaw), 0, -sinF(yaw)} * (1.5f + (float)q.k * .95f) - V3{sinF(yaw), 0, cosF(yaw)} * .9f;
      GroundHit gh;
      if (s.col.ground(p.x, p.z, p.y + 3, gh)) p.y = gh.y;
      if (cast_[q.k] >= 0) {  // otro personaje ocupa el papel: el anterior vuelve a sus cosas
        s.crowd.dismiss(cast_[q.k]);
        cast_[q.k] = -1, aboard_[q.k] = join_[q.k] = alight_[q.k] = false;
      }
      {
        const Look l = !strcmp(q.b, "Cliente") ? randomLook((uint32_t)(rng_.f() * 1e6f)) : character(q.b).look;
        cast_[q.k] = s.crowd.script(l, p, yaw + PI), castName_[q.k] = q.b;
      }
      next();
      break;
    }
    case Op::Talk:
      objective = q.a;
      if (cast_[q.k] >= 0) setTarget(s.crowd.ped[cast_[q.k]].p, 2.2f, "contacto");
      break;
    case Op::Go: {
      objective = q.b;
      // En coche, el destino es la calle de delante, no la puerta ni el centro de la plaza
      setTarget(q.k & (GF_CAR | GF_OWN) ? kerb(at(q.a)) : at(q.a), q.x, q.b);
      break;
    }
    case Op::Car: {
      const V3 p = at(q.a);
      const ModelKind k{(CarKind)(q.k & 255), q.k >> 16 ? (uint16_t)((q.k >> 16) - 1) : kNoModel};
      // Junto a la acera mas cercana al punto; si no hay sitio, en la propia calle
      const WorldData& w = *s.world;
      float d, lat;
      const int e = w.nearestEdge(p.x, p.z, 120, &d, &lat);
      int c = -1;
      if (e >= 0) {
        const WEdge& E = w.edge[e];
        const float half = Vehicles::dims(k).length * .5f;
        for (int t = 0; t < 32 && c < 0; ++t) {
          if (t == 16) s.sitio(p, k, true);      // al saltarse la conversacion no ha dado tiempo a despejar, y justo pasaba alguien: ahora si
          const float x = clampf(d + (t & 1 ? 1 : -1) * (5 + t % 16 / 2 * 4.5f), E.trimA + 9, fmaxf(E.trimA + 9, E.len - E.trimB - 9)), side = lat >= 0 ? 1.f : -1.f;
          V3 dir;
          V3 g = w.along(e, x, side * (E.hw - 1.15f), &dir);
          if (!s.cars.clearSpot(g, half + .5f)) continue;
          if (s.cars.parkedNear(g, half + 3)) continue;
          if (side < 0) dir = dir * -1.f;
          c = s.cars.spawn(k, q.k >> 8 & 15, g, atan2f(dir.x, dir.z), CarMode::Loose);
        }
      }
      if (c < 0) {
        fail("No había sitio para el vehículo.");
        return;
      }
      car_ = c;
      s.cars[c].mission = true, s.cars[c].brake = 1;
      next();
      break;
    }
    case Op::Board:
      objective = q.a;
      if (car_ >= 0) setTarget(s.cars[car_].p, 3, "vehículo");
      break;
    case Op::Pick: objective = q.b; clearTarget(); break;
    case Op::Drop: {
      const int c = cast_[q.k];
      if (c >= 0 && aboard_[q.k]) {
        Ped& p = s.crowd.ped[c];
        const int pc = s.player.car();
        const V3 to = at(q.a) + V3{q.k * 1.2f, 0, 0};
        join_[q.k] = false;
        if (pc >= 0) alight_[q.k] = true, alightAt_[q.k] = to;  // baja por su puerta cuando pare, y luego va a lo suyo
        else aboard_[q.k] = false, p.st = PedDo::Scripted, s.crowd.walkTo(c, to, 1.6f);
      }
      next();
      break;
    }
    case Op::Timer: timer = q.x < 0 ? limitFor(st_, -q.x) : q.x, timeout_ = q.b; next(); break;
    case Op::NoTimer: timer = -1; next(); break;
    case Op::Fragile: fragile_ = q.x, timeout_ = q.b; next(); break;
    case Op::Tail: {
      const V3 a = at(q.a), b = at(q.b);
      if (tail_ >= 0 && s.traffic.driver(tail_).on) s.traffic.driver(tail_).pause = .1f;
      else tail_ = s.traffic.spawnGoto(ModelKind{(CarKind)(q.k & 255), q.k >> 16 ? (uint16_t)((q.k >> 16) - 1) : kNoModel}, q.k >> 8 & 15, a, b, Job::Goto, Temper::Normal);
      if (tail_ < 0) {
        fail("El coche se fue antes de tiempo.");
        return;
      }
      camCar = tail_;
      objective = q.y > 0 ? "Seguirlo de lejos, sin que lo note" : "";
      tailT_ = 0;
      clearTarget();
      break;
    }
    case Op::Checks:
      check_ = 0, raceT_ = 0;
      objective = q.b;
      if (q.x > 0) timer = q.x; else circuitTimes(q.k, raceGold_, timer), timer *= 1.35f;  // en la historia, con margen
      timeout_ = "No llegaste a tiempo.";
      total = kCircuit[q.k].n, count = 0;
      setTarget(control(q.k, 0), 13, "control");
      break;
    case Op::Photo:
      objective = q.b;
      setTarget(at(q.a), 0, "foto");
      break;
    case Op::Weather: s.weather.setSky((Sky)q.k, q.x); next(); break;
    case Op::Hour: {
      const float h = s.weather.hour();
      const bool in = q.x < q.y ? h >= q.x && h < q.y : h >= q.x || h < q.y;
      if (!in) s.go(Session::Go::Hours, -1, {}, 0, fmodf(q.x + .2f - h + 24, 24));
      break;
    }
    case Op::Pay: s.eco.earn(q.k); next(); break;
    case Op::Gift: s.eco.addCar((CarKind)(q.k & 255), q.k >> 8); next(); break;
    case Op::Leave: break;
    case Op::Scene:
      if (skip_) { next(); return; }
      scene = q.k;
      break;
    case Op::Cut:
      cut_ = q.k != 0, shot_ = 0, shotT_ = 0;
      if (!cut_) s.cam.forced = skip_ = false, s.cam.reset(s.player.target());
      next();
      break;
    case Op::Heat: s.crime.wanted.set(q.k, s.player.pos()), s.grace = 20; next(); break;
    case Op::Lose: objective = "Despistar a la policía"; break;
    case Op::Fight: {
      const V3 p = at(q.a);
      objective = q.b, total = q.k, count = 0;
      for (int k = 0; k < q.k && k < 8; ++k) {
        const float a = (float)k * 2 * PI / (float)q.k + .6f;
        V3 o = p + V3{sinF(a) * 2.4f, .3f, cosF(a) * 2.4f};
        s.col.push(o, .35f, 1.7f);
        GroundHit g;
        if (s.col.ground(o.x, o.z, o.y + 3, g)) o.y = g.y;
        Look l = folkLook(900u + (uint32_t)(index * 17 + k), false);
        l.body = (uint8_t)(l.body & ~1), l.top = (uint8_t)(k & 1 ? 22 : 6);
        foe_[k] = s.crowd.agent(Role::Crew, l, o, a + PI);
        if (foe_[k] >= 0) s.crowd.ped[foe_[k]].hp = q.x > 0 ? q.x : 60;
      }
      setTarget(p, 0, "pelea");
      break;
    }
    case Op::Choice: optA = q.a, optB = q.b; break;
    case Op::If: {
      const int jump = choice[q.k] == (int)q.x ? 0 : (int)q.y;
      st_ += jump;
      next();
      break;
    }
    case Op::Join: join_[q.k] = true; next(); break;
    case Op::Enter:
      objective = q.b;
      setTarget(at(q.a), 1.6f, q.b);
      break;
    case Op::Use: objective = q.b; break;
    case Op::Home: s.homeStage = q.k; next(); break;
    case Op::Hero:
      if (s.hero != q.k) s.swapHero(q.a ? at(q.a) + V3{0, .5f, 0} : V3{-1, 0, 0}, yaw + PI);
      next();
      break;
    case Op::Wait: break;
    case Op::End: finish(); break;
  }
}

bool Missions::prompt(Prompt& p) const {
  if (st_ && st_->op == Op::Talk && cast_[st_->k] >= 0 && s_->player.state == PState::Foot && s_->inside() < 0 && flat(s_->crowd.ped[cast_[st_->k]].p, s_->player.p) < 2.6f) {
    p.what = Do::Mission, p.id = 0;
    snprintf(p.text, sizeof p.text, "Hablar");
    return true;
  }
  if (st_ && st_->op == Op::Photo) {
    const V3 e = s_->cam.camera().eye, t = target + V3{0, st_->y, 0}, f = norm(s_->cam.camera().at - e);
    if (flat(e, t) < st_->x && dot(norm(t - e), f) > .955f) {
      p.what = Do::Mission, p.id = 1;
      snprintf(p.text, sizeof p.text, "Foto");
      return true;
    }
  }
  if (!active() && !failed_ && s_->player.state == PState::Foot && s_->inside() < 0) {
    const int i = offered();
    if (i >= 0 && flat(startOf(i), s_->player.p) < 5.5f) {
      p.what = Do::Mission, p.id = 100 + i;
      snprintf(p.text, sizeof p.text, "%s", kMission[i].title);
      return true;
    }
  }
  return false;
}
bool Missions::act(const Prompt& p) {
  if (p.what != Do::Mission) return false;
  if (p.id >= 100) return startStory(p.id - 100);
  if (p.id == 0 && st_ && st_->op == Op::Talk) {
    clearTarget();
    objective = nullptr;
    next();
    return true;
  }
  if (p.id == 1 && st_ && st_->op == Op::Photo) {
    clearTarget();
    s_->ev.door = true;
    next();
    return true;
  }
  return false;
}

// Conversacion filmada: plano y contraplano por encima del hombro, y uno abierto de vez en cuando. Si algo tapa, otro angulo.
void Missions::camera(float dt) {
  Session& s = *s_;
  shotT_ += dt;
  const V3 me = s.player.p + V3{0, 1.5f, 0};
  int other = speakerPed;
  if (other < 0) for (int k = 0; k < kCast && other < 0; ++k) if (cast_[k] >= 0 && !aboard_[k]) other = cast_[k];
  if (other < 0 || flat(s.crowd.ped[other].p, s.player.p) > 7) {  // habla por telefono, o no hay nadie delante: gira a su alrededor
    const float a = s.player.yaw + 2.5f + .25f * sinF(s.time * .25f);
    s.cam.forced = true;
    Camera& c = s.cam.manual;
    c.at = me, c.eye = me + V3{sinF(a) * 2.1f, .18f, cosF(a) * 2.1f};
    c.eye = me + (c.eye - me) * fmaxf(.4f, s.col.ray(me, c.eye, .15f) - .05f);
    c.fovY = 40, c.zNear = .15f, c.zFar = 1100;
    return;
  }
  const V3 him = s.crowd.ped[other].p + V3{0, 1.5f, 0};
  const bool his = speakerPed == other;
  const V3 a = his ? him : me, b = his ? me : him, d = norm(V3{a.x - b.x, 0, a.z - b.z} + V3{1e-4f, 0, 0}), r{-d.z, 0, d.x}, mid = (a + b) * .5f;
  V3 best = b, look = a;
  float free = -1, fov = 34;
  for (int k = 0; k < 6; ++k) {
    const float side = ((shot_ + k) & 1) ? 1.f : -1.f;
    const bool wide = (shot_ + k) % 4 == 3 || k == 5;
    const V3 e = wide ? mid + r * (side * 2.7f) + V3{0, .25f, 0} : b - d * .75f + r * (side * .62f) + V3{0, .16f, 0}, t = wide ? mid - V3{0, .15f, 0} : a - V3{0, .04f, 0};
    const float q = s.col.ray(t, e, .12f);
    if (q > free) free = q, best = t + (e - t) * fmaxf(.35f, q - .04f), look = t, fov = wide ? 40.f : 32.f;
    if (q > .97f) break;
  }
  s.cam.forced = true;
  Camera& c = s.cam.manual;
  c.eye = best + r * (.05f * sinF(s.time * .5f)), c.at = look, c.fovY = fov - fminf(shotT_, 6) * .35f, c.zNear = .12f, c.zFar = 1100;
  // Se miran mientras hablan
  Ped& p = s.crowd.ped[other];
  const float ya = atan2f(him.x - me.x, him.z - me.z);
  if (s.player.state == PState::Foot) s.player.yaw += remainderf(ya - s.player.yaw, 2 * PI) * fminf(1, dt * 6);
  p.yaw += remainderf(ya + PI - p.yaw, 2 * PI) * fminf(1, dt * 5);
  p.nside = (int8_t)(his ? Anim::Talk : Anim::Idle);
  if (!his && speaker && s.player.state == PState::Foot) s.player.gesture(Anim::Talk, .1f);
}
// Lo lleva hasta la puerta libre del coche del protagonista y sube. true cuando ya va dentro.
bool Missions::embark(int k, float pace, float dt) {
  Session& s = *s_;
  const int pc = s.player.car(), i = cast_[k];
  Ped& p = s.crowd.ped[i];
  alight_[k] = false;
  if (p.st == PedDo::Aboard) return aboard_[k] = true;
  if (p.st == PedDo::Down || p.actT > 0) return false;  // la han tirado: que se levante
  if (p.riding() || pc < 0 || fabsf(s.cars[pc].speed()) > 1.2f) return false;
  int seat = 1;
  for (int o = 0; o < kCast; ++o)
    if (o != k && cast_[o] >= 0 && (aboard_[o] || s.crowd.ped[cast_[o]].riding()) && seat_[o] == seat) ++seat;
  if (seat > 1 && !catalogue.doors(s.cars[pc].kind).rear()) seat = 1;  // de dos plazas: se aprietan
  seat_[k] = (uint8_t)seat;
  V3 at;
  const bool there = s.crowd.atDoor(i, pc, seat, &at);
  late_[k] = flat(p.p, at) < 2 ? late_[k] + dt : 0;  // junto a la puerta pero sin poder llegar: algo estorba
  if (there || late_[k] > 3) {
    p.stay = true;
    p.t = 0;
    if (s.crowd.board(i, pc, seat, false)) late_[k] = 0;
    return false;
  }
  const V3 to = s.cars.around(pc, p.p, at);
  p.goal = to, p.pace = flat(p.p, at) < 1.5f ? 1.6f : pace, p.t = 1;
  return false;
}
// Quien acompana al protagonista: camina a su lado, sube a su coche y baja con el.
void Missions::buddies(float dt) {
  Session& s = *s_;
  s.nrider = 0;
  const int pc = s.player.car();
  for (int k = 0; k < kCast; ++k) {
    if (cast_[k] < 0) continue;
    Ped& p = s.crowd.ped[cast_[k]];
    if (aboard_[k]) {
      if (pc >= 0) {
        carWas_ = pc;
        if (alight_[k] && (fabsf(s.cars[pc].speed()) < .6f || s.player.state == PState::Exit)) {
          alight_[k] = aboard_[k] = false;
          s.crowd.getOff(cast_[k], pc, seat_[k], false), p.stay = p.queued = true, p.home = alightAt_[k];
          continue;
        }
        if (s.player.state != PState::Exit || !join_[k]) {
          if (s.nrider < 3) s.riderCar = pc, s.rider[s.nrider++] = {p.look, p.face, seat_[k]};
          p.p = s.cars[pc].p;
          continue;
        }
      } else if (!join_[k] || s.player.state != PState::Foot) {   // el jugador ha salido despedido: ellos siguen en el coche hasta que se levante
        if (s.player.state == PState::Down && carWas_ >= 0 && s.cars[carWas_].mode != CarMode::None) {
          if (s.nrider < 3) s.riderCar = carWas_, s.rider[s.nrider++] = {p.look, p.face, seat_[k]};
          p.p = s.cars[carWas_].p;
        }
        continue;
      }
      aboard_[k] = false;  // el jugador se baja: el tambien, por su puerta
      if (carWas_ >= 0 && s.cars[carWas_].mode != CarMode::None && flat(s.cars[carWas_].p, s.player.p) < 60) {
        s.crowd.getOff(cast_[k], carWas_, seat_[k], false);
        continue;
      }
      p.p = s.player.p + V3{cosF(s.player.yaw), 0, -sinF(s.player.yaw)} * 1.6f;
      s.col.push(p.p, .3f, 1.6f);
      p.st = PedDo::Scripted, p.t = 0;
      continue;
    }
    if (!join_[k] || cut_ || p.riding()) continue;
    if (pc >= 0 && s.player.state == PState::Drive) {
      if (flat(p.p, s.cars[pc].p) < 16) embark(k, 3.4f, dt);
      continue;
    }
    const V3 to = s.player.p - V3{sinF(s.player.yaw), 0, cosF(s.player.yaw)} * 1.5f + V3{cosF(s.player.yaw), 0, -sinF(s.player.yaw)} * (1.1f - (float)k);
    const float d = flat(p.p, s.player.p);
    if (d > 45) {  // se ha quedado atras y no se le ve
      if (!s.r->gfx->visible(p.p + V3{0, 1, 0}, 1) && !s.r->gfx->visible(to + V3{0, 1, 0}, 1)) p.p = to;
    } else if (d > 3 && fmodf(t_ + (float)k * .1f, .35f) < dt * 1.01f)
      s.crowd.walkTo(cast_[k], to, clampf(d * .7f, 1.4f, 5.6f));
  }
}

void Missions::update(float dt, const Input& in) {
  Session& s = *s_;
  found = false;
  s.traffic.ease = job == JobKind::Race ? .4f : 1;
  s.brawl = st_ && st_->op == Op::Fight, s.onMission = active();
  // Lugares por descubrir
  if (s.inside() < 0 && !s.moving())
    for (int i = 0; i < kSpots; ++i)
      if (((int)(s.time * 60) + i) % 16 == 0 && !(spots >> i & 1) && flat(anchor(kSpot[i].place), s.player.pos()) < 30) {
        spots |= 1u << i;
        s.eco.earn(50);
        ++s.eco.visited, found = true;
      }
  if (!st_) return;
  if (s.moving() && st_->op != Op::Hour) return;
  if (skip_ && !cut_ && st_->op != Op::Say && st_->op != Op::Scene && st_->op != Op::Cast && t_ > .1f) skip_ = false;
  if (cut_) camera(dt);
  buddies(dt);
  t_ += dt;
  if (line && (lineT -= dt) <= 0) line = speaker = nullptr, speakerPed = -1;
  if (timer >= 0 && st_->op != Op::Say) {
    timer -= dt;
    if (timer <= 0) {
      fail(timeout_ ? timeout_ : "No llegaste a tiempo.");
      return;
    }
  }
  if (car_ >= 0) {
    const Vehicle& c = s.cars[car_];
    if (c.mode == CarMode::None || c.flooded || c.dead()) {
      fail("Se perdió el vehículo.");
      return;
    }
    if (fragile_ > 0 && c.health < fragile_) {
      fail(timeout_);
      return;
    }
  }
  const Step& q = *st_;
  const bool own = q.op == Op::Go && q.k & GF_OWN;
  if (own && !inOwnCar()) {  // se ha bajado: primero, volver al vehiculo
    objective = "Volver al vehículo";
    if (s.gps.on && flat(s.gps.to, s.cars[car_].p) > 3) s.gps.set(s.cars[car_].p, "vehículo");
    return;
  }
  if (own && objective != q.b) enter();
  switch (q.op) {
    case Op::Say:
      if (!line || skip_ || ((in.hit(A_OK) || in.hit(A_USE)) && t_ > .4f)) {
        line = speaker = nullptr, speakerPed = -1;
        next();
      }
      break;
    case Op::Scene:
      if (scene < 0) next();
      break;
    case Op::Wait:
      if (t_ > q.x || skip_) next();
      break;
    case Op::Lose:
      if (!s.crime.wanted.stars() && t_ > 1) objective = nullptr, next();
      break;
    case Op::Fight: {
      int n = 0;
      for (int& f : foe_) {
        if (f < 0) continue;
        Ped& p = s.crowd.ped[f];
        if (!p.on || p.role != Role::Crew || p.hp <= 0 || p.st == PedDo::Panic) {
          if (p.on) p.role = Role::Civil, p.foe = kNobody;  // al levantarse, se marcha
          f = -1;
          continue;
        }
        ++n;
        if (p.foe == kNobody && flat(p.p, s.player.pos()) < 26) s.crime.fight(f, kPlayer);
      }
      count = total - n;
      if (!n) count = total = 0, objective = nullptr, clearTarget(), next();
      break;
    }
    case Op::Choice:
      if (t_ < .7f) break;
      if (in.hit(A_USE) || in.hit(A_VEHICLE)) choice[q.k] = in.hit(A_USE) ? 1 : 2, optA = optB = nullptr, next();
      break;
    case Op::Enter:
      if (s.inside() >= 0 && !strcmp(s.poiName(s.inside()), q.a)) clearTarget(), objective = nullptr, next();
      break;
    case Op::Leave:
      if (s.inside() < 0) next();
      break;
    case Op::Use:
      if (s.ev.use == q.k) objective = nullptr, next();
      break;
    case Op::Talk:
      if (cast_[q.k] < 0) next();
      break;
    case Op::Go: {
      const V3 p = s.player.pos();
      const bool drv = s.player.driving();
      if (tail_ < 0 && (&q)[1].op == Op::Tail && flat(p, target) < 150 && flat(p, target) > 60) stageTail((&q)[1]);
      if (s.inside() >= 0 || flat(p, target) > q.x) break;
      if ((q.k & GF_CAR && !drv) || (q.k & GF_FOOT && s.player.state != PState::Foot)) break;
      if (q.k & GF_STOP && s.player.speed() > 1.2f) break;
      clearTarget();
      objective = nullptr;
      if (job == JobKind::Delivery) ++count, total = 4;
      next();
      break;
    }
    case Op::Board:
      if (inOwnCar()) clearTarget(), objective = nullptr, next();
      break;
    case Op::Pick: {
      const int c = cast_[q.k], pc = s.player.car();
      if (c < 0) {
        next();
        break;
      }
      if (pc < 0) break;
      Ped& p = s.crowd.ped[c];
      const bool in = embark(q.k, 2.4f, dt);
      if (!in && t_ > 25 && !p.riding() && flat(p.p, s.cars[pc].p) < 40 && !s.r->gfx->visible(p.p + V3{0, 1, 0}, 1)) p.st = PedDo::Aboard;  // atascado donde nadie lo ve
      if (in) next();
      break;
    }
    case Op::Tail: {
      if (!s.traffic.driver(tail_).on) {
        fail("El coche desapareció.");
        break;
      }
      const V3 p = s.cars[tail_].p;
      const float d = flat(p, s.player.pos());
      count = (int)d, total = (int)q.y;
      // Afloja cuando se le pierde de vista y aprieta si se le pisan los talones: seguirlo es posible, no regalado.
      s.traffic.driver(tail_).pace = clampf(1.18f - (d - q.x) / q.y * 1.05f, .45f, 1.18f);
      if (fmodf(t_, 1.f) < dt) s.gps.set(p, "coche");
      hasTarget = true, target = p, targetR = 0;
      if (s.traffic.driver(tail_).arrived) {
        freeTail(9);
        count = total = 0;
        clearTarget();
        next();
        break;
      }
      const bool close = d < q.x * .6f && fabsf(s.cars[tail_].speed()) > 3;  // en un semaforo es normal estar detras
      tailT_ = d > q.y || close ? tailT_ + dt : 0;
      if (d > q.y * 1.5f || (d > q.y && tailT_ > 7)) fail("Lo perdiste de vista.");
      else if (close && tailT_ > 5) fail("Se dio cuenta de que lo seguían.");
      else objective = d > q.y ? "Acercarse un poco" : d < q.x ? "Dejar distancia" : "Seguirlo de lejos, sin que lo note";
      break;
    }
    case Op::Checks: {
      raceT_ += dt;
      if (!s.player.driving() || flat(s.player.pos(), target) > targetR) break;
      s.ev.door = true;
      count = ++check_;
      if (check_ >= total) {
        timer = -1;
        clearTarget();
        objective = nullptr;
        count = total = 0;
        next();
      } else
        setTarget(control(q.k, check_), 13, "control");
      break;
    }
    case Op::Hour:
      if (!s.moving() && t_ > .1f) next();
      break;
    default: break;
  }
}
void Missions::drawWorld(Gfx& g, WorldView& w) const {
  if (s_->inside() >= 0) return;
  auto column = [&](V3 p, float r, HaloColor c) {
    GroundHit h;
    if (s_->col.ground(p.x, p.z, p.y + 30, h)) p.y = h.y;
    const float d = len(p - w.eye());
    if (d > 260) return;
    const float pulse = .75f + .25f * sinF(s_->time * 4);
    for (int i = 0; i < 6; ++i) w.halo(p + V3{0, .5f + i * .75f, 0}, fminf(r, 3) * (1.1f - i * .11f), (.85f - i * .12f) * pulse, c);
    if (d < 45) w.lightPool(g, p + V3{0, .04f, 0}, {0, 1, 0}, fminf(r, 6) * .6f);
  };
  if (hasTarget && targetR > 0) column(target, targetR, job == JobKind::Race || (st_ && st_->op == Op::Checks) ? HC_GREEN : HC_WARM);
  if (!active()) {
    const int i = offered();
    if (i >= 0) column(startOf(i), 2.4f, HC_BLUE);
  }
}
}  // namespace gp4
