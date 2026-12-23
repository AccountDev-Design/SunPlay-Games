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
void Missions::stageTail(const Step& q) {
  const WorldData& w = *s_->world;
  const int dir = s_->gps.goalDir();
  float d, lat;
  const int e = w.nearestEdge(target.x, target.z, 60, &d, &lat);
  if (e < 0 || dir < 0) return;
  const WEdge& E = w.edge[e];
  const V3 a = w.along(e, clampf(d + (dir ? -15.f : 15.f), E.trimA + 3, E.len - E.trimB - 3), dir ? -E.hw * .5f : E.hw * .5f);
  if (s_->r->gfx->visible({a.x, a.y + 1, a.z}, 3) && flat(a, s_->player.pos()) < 125) return;
  tail_ = s_->traffic.spawnGoto((CarKind)(q.k & 255), q.k >> 8, a, anchor(q.b, nullptr), Job::Goto, Temper::Normal);
  if (tail_ >= 0) s_->traffic.driver(tail_).pause = 1e6f;
}
V3 Missions::control(int c, int i) const {
  const WorldData& w = *s_->world;
  const float x = kCircuit[c].pt[i][0], z = kCircuit[c].pt[i][1];
  float d;
  const int e = w.nearestEdge(x, z, 300, &d);
  return e < 0 ? V3{x, 0, z} : w.along(e, d, 0);
}
int Missions::offered() const {
  for (int i = 0; i < kMissions; ++i)
    if (available(i)) return i;
  return -1;
}
V3 Missions::startOf(int i) const { return anchor(kMission[i].start); }
void Missions::show(const char* t, const char* s, bool ok) {
  snprintf(banner, sizeof banner, "%s", t);
  snprintf(sub, sizeof sub, "%s", s);
  bannerT = 4.5f;
  good = ok;
}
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
  for (int& c : cast_) {
    if (c >= 0) s_->crowd.dismiss(c);
    c = -1;
  }
  for (bool& b : aboard_) b = false;
  if (tail_ >= 0 && s_->traffic.driver(tail_).on) s_->traffic.driver(tail_).job = Job::Wander, s_->traffic.driver(tail_).npath = 0, s_->traffic.driver(tail_).pace = 1;
  tail_ = camCar = -1;
  if (car_ >= 0) s_->cars[car_].mission = false;
  car_ = -1;
  timer = -1, fragile_ = 0, timeout_ = nullptr;
  objective = line = speaker = nullptr;
  lineT = 0, count = total = 0;
  st_ = nullptr;
  job = JobKind::None;
}
void Missions::fail(const char* why) {
  lastJob_ = job, lastIndex_ = index;
  cleanup();
  failed_ = true;
  show("MISIÓN FALLIDA", why, false);
}
void Missions::abort(const char* why) {
  if (!active()) return;
  fail(why);
}
void Missions::retry() {
  failed_ = false;
  bannerT = 0;
  s_->crime.clear();
  if (lastJob_ == JobKind::Story) {
    // Vuelve al punto de partida
    float y;
    const V3 p = anchor(kMission[lastIndex_].start, &y);
    s_->go(Session::Go::Place, -1, p + V3{0, .5f, 0} - V3{sinF(y), 0, cosF(y)} * 3.f, y);
    startStory(lastIndex_);
  } else if (lastJob_ == JobKind::Race) {
    const Circuit& c = kCircuit[lastIndex_];
    const V3 p = control(lastIndex_, 0);
    s_->gps.set(p, c.name);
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
  show(kMission[i].title, kMission[i].brief, true);
  enter();
  return true;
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
    if (d > 220 && d < 1100) break;
  }
  const char* dest = w.str(w.poi[k].name);
  const float d = flat({w.poi[k].x, 0, w.poi[k].z}, dynP_[0]);
  car_ = s_->player.car();
  s_->cars[car_].mission = true;
  snprintf(text_[0], sizeof text_[0], "Lleva al cliente: %s", dest);
  snprintf(text_[1], sizeof text_[1], "%s, por favor. Tengo algo de prisa.", dest);
  int n = 0;
  dyn_[n++] = {Op::Cast, "$0", "Cliente"};
  dyn_[n++] = {Op::Go, "$0", "Recoge al cliente", 11, 0, GF_OWN | GF_STOP};
  dyn_[n++] = {Op::Pick, nullptr, "El cliente está subiendo", 0, 0, 0};
  dyn_[n++] = {Op::Say, "Cliente", text_[1]};
  dyn_[n++] = {Op::Timer, nullptr, "El cliente se cansó de esperar.", 60 + d * .26f};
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
  dyn_[n++] = {Op::Car, "$7", "la furgoneta de reparto", 0, 0, (int)CarKind::Van | 1 << 8};
  dynP_[7] = at;
  dyn_[n++] = {Op::Board, "Sube a la furgoneta de reparto", nullptr};
  V3 from = at;
  float sum = 0;
  for (int i = 0; i < 4; ++i) {
    if (!curb(130, 480, dynP_[i], from)) return false;
    sum += flat(from, dynP_[i]);
    from = dynP_[i];
  }
  dyn_[n++] = {Op::Timer, nullptr, "Los pedidos llegaron tarde.", 75 + sum * .23f};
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
  int n = 0;
  dyn_[n++] = {Op::Go, "$0", "Ve a la salida con un vehículo", 15, 0, GF_CAR};
  dyn_[n++] = {Op::Checks, nullptr, R.name, R.seconds, 0, c};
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
  char b[72];
  const JobKind j = job;
  const int i = index;
  if (j == JobKind::Race) {
    const Circuit& R = kCircuit[i];
    const bool first = !(races >> i & 1), gold = raceT_ < R.gold;
    reward_ = (first ? R.prize : R.prize / 3) + (gold ? R.prize / 2 : 0);
    if (best[i] <= 0 || raceT_ < best[i]) best[i] = raceT_;
    races |= (uint16_t)(1u << i);
    snprintf(b, sizeof b, "%s: %d:%04.1f%s", R.name, (int)raceT_ / 60, fmodf(raceT_, 60), gold ? "  ¡ORO!" : "");
  } else if (j == JobKind::Taxi) {
    const int tip = timer > 0 ? (int)(timer * .8f) : 0;
    reward_ += tip;
    ++fares;
    snprintf(b, sizeof b, "Carrera %d $ (propina %d $)", reward_, tip);
  } else if (j == JobKind::Delivery) {
    ++parcels;
    snprintf(b, sizeof b, "Reparto completo: %d $", reward_);
  } else
    snprintf(b, sizeof b, "%s   +%d $", kMission[i].title, reward_);
  s_->eco.earn(reward_);
  if (j == JobKind::Story) done |= 1u << i;
  cleanup();
  show(j == JobKind::Story ? "MISIÓN SUPERADA" : "TRABAJO TERMINADO", b, true);
  finished = true;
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
      speaker = q.a, line = q.b;
      lineT = q.x > 0 ? q.x : 1.6f + .062f * (float)strlen(q.b);
      break;
    }
    case Op::Cast: {
      V3 p = at(q.a);
      if (q.a[0] == '#') p = p + V3{2.2f, 0, 1.4f};
      else if (q.a[0] != '$') p = p + V3{cosF(yaw), 0, -sinF(yaw)} * 1.5f - V3{sinF(yaw), 0, cosF(yaw)} * .5f;
      if (cast_[q.k] >= 0) {  // otro personaje ocupa el papel: el anterior vuelve a sus cosas
        s.crowd.dismiss(cast_[q.k]);
        cast_[q.k] = -1, aboard_[q.k] = false;
      }
      {
        const Look l = !strcmp(q.b, "Cliente") ? randomLook((uint32_t)(rng_.f() * 1e6f)) : character(q.b).look;
        cast_[q.k] = s.crowd.script(l, p, yaw + PI);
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
      const CarKind k = (CarKind)(q.k & 255);
      // Junto a la acera mas cercana al punto; si no hay sitio, en la propia calle
      const WorldData& w = *s.world;
      float d, lat;
      const int e = w.nearestEdge(p.x, p.z, 120, &d, &lat);
      int c = -1;
      if (e >= 0) {
        const WEdge& E = w.edge[e];
        const float half = Vehicles::dims(k).length * .5f;
        for (int t = 0; t < 16 && c < 0; ++t) {
          const float x = clampf(d + (t & 1 ? 1 : -1) * (5 + t / 2 * 4.5f), E.trimA + 9, fmaxf(E.trimA + 9, E.len - E.trimB - 9)), side = lat >= 0 ? 1.f : -1.f;
          V3 dir;
          V3 g = w.along(e, x, side * (E.hw - 1.15f), &dir);
          if (!s.cars.clearSpot(g, half + .5f)) continue;
          // Si estorba un aparcado del mapa, los huecos de alrededor quedan libres para poder salir
          const int sec = WorldData::sectorAt(g.x, g.z);
          if (sec >= 0)
            for (uint32_t i = w.parkedOf[sec]; i < w.parkedOf[sec + 1]; ++i)
              if (flat({w.parked[i].x, 0, w.parked[i].z}, g) < half + 7.5f) s.cars.takeId((int)i, true);
          if (side < 0) dir = dir * -1.f;
          c = s.cars.spawn(k, q.k >> 8, g, atan2f(dir.x, dir.z), CarMode::Loose);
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
        if (pc >= 0) {
          const Vehicle& v = s.cars[pc];
          p.p = v.p - v.side() * (Vehicles::dims(v.kind).width * .5f + .6f + q.k * .3f) - v.fwd() * (q.k * .7f - .4f);
        }
        p.st = PedDo::Scripted;
        aboard_[q.k] = false;
        s.crowd.walkTo(c, at(q.a) + V3{q.k * 1.2f, 0, 0}, 1.6f);
      }
      next();
      break;
    }
    case Op::Timer: timer = q.x, timeout_ = q.b; next(); break;
    case Op::NoTimer: timer = -1; next(); break;
    case Op::Fragile: fragile_ = q.x, timeout_ = q.b; next(); break;
    case Op::Tail: {
      const V3 a = at(q.a), b = at(q.b);
      if (tail_ >= 0 && s.traffic.driver(tail_).on) s.traffic.driver(tail_).pause = .1f;
      else tail_ = s.traffic.spawnGoto((CarKind)(q.k & 255), q.k >> 8, a, b, Job::Goto, Temper::Normal);
      if (tail_ < 0) {
        fail("El deportivo se marchó antes de tiempo.");
        return;
      }
      camCar = tail_;
      objective = "Sigue al deportivo sin pegarte";
      tailT_ = 0;
      clearTarget();
      break;
    }
    case Op::Checks:
      check_ = 0, raceT_ = 0;
      objective = q.b;
      timer = q.x, timeout_ = "Se acabó el tiempo.";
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
    case Op::Leave: case Op::Buy: next(); break;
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
      snprintf(p.text, sizeof p.text, "Hacer la foto");
      return true;
    }
  }
  if (!active() && !failed_ && s_->player.state == PState::Foot && s_->inside() < 0) {
    const int i = offered();
    if (i >= 0 && flat(startOf(i), s_->player.p) < 5.5f) {
      p.what = Do::Mission, p.id = 100 + i;
      snprintf(p.text, sizeof p.text, "Misión: %s", kMission[i].title);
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

void Missions::update(float dt, const Input& in) {
  Session& s = *s_;
  bannerT = fmaxf(0, bannerT - dt);
  s.traffic.ease = job == JobKind::Race ? .4f : 1;
  // Lugares por descubrir
  if (s.inside() < 0 && !s.moving())
    for (int i = 0; i < kSpots; ++i)
      if (!(spots >> i & 1) && flat({kSpot[i].x, 0, kSpot[i].z}, s.player.pos()) < 26) {
        spots |= 1u << i;
        s.eco.earn(50);
        ++s.eco.visited;
        if (bannerT <= 0) show(kSpot[i].name, kSpot[i].text, true);
      }
  if (!st_) return;
  if (s.moving() && st_->op != Op::Hour) return;
  t_ += dt;
  if (line && (lineT -= dt) <= 0) line = speaker = nullptr;
  if (timer >= 0 && st_->op != Op::Say) {
    timer -= dt;
    if (timer <= 0) {
      fail(timeout_ ? timeout_ : "Se acabó el tiempo.");
      return;
    }
  }
  if (car_ >= 0) {
    const Vehicle& c = s.cars[car_];
    if (c.mode == CarMode::None || c.flooded || c.health < 1) {
      fail("Has perdido el vehículo.");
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
    objective = "Vuelve al vehículo";
    if (s.gps.on && flat(s.gps.to, s.cars[car_].p) > 3) s.gps.set(s.cars[car_].p, "vehículo");
    return;
  }
  if (own && objective != q.b) enter();
  switch (q.op) {
    case Op::Say:
      if (!line || (in.hit(A_OK) && t_ > .4f) || (in.hit(A_USE) && t_ > .4f)) {
        line = speaker = nullptr;
        next();
      }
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
      const Vehicle& v = s.cars[pc];
      Ped& p = s.crowd.ped[c];
      const V3 d = v.p - v.side() * (Vehicles::dims(v.kind).width * .5f + .5f);
      if (fabsf(v.speed()) < 1 && fmodf(t_, .5f) < dt * 1.01f) s.crowd.walkTo(c, d, 2.4f);
      if (flat(p.p, d) < .9f || (t_ > 14 && flat(p.p, v.p) < 40)) {
        p.st = PedDo::Aboard;
        aboard_[q.k] = true;
        s.ev.door = true;
        next();
      }
      break;
    }
    case Op::Tail: {
      if (!s.traffic.driver(tail_).on) {
        fail("El deportivo ha desaparecido.");
        break;
      }
      const V3 p = s.cars[tail_].p;
      const float d = flat(p, s.player.pos());
      count = (int)d, total = (int)q.y;
      // Afloja cuando se le pierde de vista y aprieta si se le pisan los talones: seguirlo es posible, no regalado.
      s.traffic.driver(tail_).pace = clampf(1.18f - (d - q.x) / q.y * 1.05f, .45f, 1.18f);
      if (fmodf(t_, 1.f) < dt) s.gps.set(p, "deportivo");
      hasTarget = true, target = p, targetR = 0;
      if (s.traffic.driver(tail_).arrived) {
        tail_ = camCar = -1;
        count = total = 0;
        clearTarget();
        next();
        break;
      }
      const bool close = d < q.x * .6f && fabsf(s.cars[tail_].speed()) > 3;  // en un semaforo es normal estar detras
      tailT_ = d > q.y || close ? tailT_ + dt : 0;
      if (d > q.y * 1.5f || (d > q.y && tailT_ > 7)) fail("Has perdido el deportivo.");
      else if (close && tailT_ > 5) fail("Salina se ha dado cuenta.");
      else objective = d > q.y ? "¡Se escapa! Acércate" : d < q.x ? "Demasiado cerca: deja distancia" : "Sigue al deportivo sin pegarte";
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
