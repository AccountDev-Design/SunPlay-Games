#include "game/crime/crime.h"
#include <algorithm>
#include <cstdio>
#include "game/session.h"
namespace gp4 {
namespace {
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
V3 dir(float yaw) { return {sinF(yaw), 0, cosF(yaw)}; }
// Radio en que se enteran los vecinos y espera antes de volver a contar la misma infraccion.
constexpr struct {
  float scare, again;
} kScene[(int)Crime::Count] = {{12, 6}, {16, 1.5f}, {16, 1.2f}, {9, 1}, {24, .4f}, {20, .7f}, {42, 2.6f}, {26, 1}, {22, .4f}, {14, .5f}, {20, 4}, {24, 1.4f}, {26, .8f}, {26, .5f}};
}  // namespace

const char* CrimeSystem::gearName(int g) {
  if (isArm(g)) return arm(g).name;
  static const char* const N[] = {"Puños", "Bastón de luz", "Pulsor", "Ráfaga"};
  return N[g < 0 || g > G_BURST ? 0 : g];
}
void CrimeSystem::begin(Session* s) {
  s_ = s;
  police.begin(s, this), arsenal.begin(s, this), armory.begin(s, this);
  nhome_ = 0;                                    // los rincones de las pandillas se buscan al llegar a cada zona (gangs)
  clear();
}
void CrimeSystem::clear() {
  wanted.clear(), amenaza.clear(), police.clear(), fx.clear();
  arrest = Arrest::None, busted = false, grab = provoke = flash = 0;
  for (Pending& p : pend_) p = Pending{};
  for (float& a : again_) a = 0;
  for (float& a : fresh_) a = 0;
  cool_ = hitT_ = comboT_ = safe_ = hornT_ = sceneT_ = 0;
  jackCar_ = cop_ = lastEnter_ = pulled_ = prey_ = crate_ = -1, wasJack_ = false, robo_ = Robo{}, chocaT_ = 0;
  heist_ = Heist{}, late_ = Late{}, tab_ = worst_ = 0;
  s_->player.bag = s_->player.menace = false;
  combo = spree = 0;
  at_ = -1, gangT_ = 2, stareT_ = 0, brawlT_ = 95;
  for (int16_t& g : gang_) g = -1;
  for (Box& b : box) b = Box{};
  static const uint8_t G[4] = {G_BATON, G_PULSE, G_BATON, G_PULSE};
  const WorldData& w = *s_->world;
  for (int i = 0; i < 4 && i * 2 < w.nplace; ++i) {  // equipo fijo en algunas plazas
    const auto& q = w.place[i * 2];
    box[i].p = {q.x + 5, q.y, q.z + 4}, box[i].gear = G[i], box[i].fixed = true;
  }
  arsenal.hide(), armory.reset();
  cue.n = 0;
  line = who = note = nullptr;
  if (s_->player.state == PState::Held) s_->player.release();
  s_->player.gear = gear;
}
bool CrimeSystem::los(V3 a, V3 b) const { return s_->col.ray(a + V3{0, 1.4f, 0}, b + V3{0, 1.2f, 0}) > .97f; }
bool CrimeSystem::facing(V3 p, float yaw, V3 to) const {
  const V3 d = to - p;
  return d.x * sinF(yaw) + d.z * cosF(yaw) > .2f * sqrtf(d.x * d.x + d.z * d.z);
}

// ---- Infracciones -----------------------------------------------------------------------------
void CrimeSystem::commit(Crime c, V3 at, int victim, float scale) {
  if (!on || holds() || s_->inside() >= 0 || again_[(int)c] > 0 || (s_->brawl && c < Crime::RamPolice)) return;
  again_[(int)c] = kScene[(int)c].again;
  if (fresh_[(int)c] > 0) scale *= .4f;
  fresh_[(int)c] = 9;
  ++stats.crimes, ++stats.count[(int)c], ++spree;
  const V3 P = s_->player.pos();
  const bool cop = c == Crime::RamPolice || c == Crime::AssaultCop || c == Crime::KnockOutCop || police.seen() || police.witness(P);
  Crowd& C = s_->crowd;
  if (!s_->onMission) s_->multitud.summon(C, at, 26, 2);   // los que estan ahi mismo: testigos de verdad, que huyen o llaman
  int who1 = -1, spare = -1;
  if (!cop) {  // testigos: gente que lo ve de verdad, sin paredes por medio
    float best = 34;
    int rays = 0;
    for (int i = 0; i < Crowd::kMax && rays < 6; ++i) {
      const Ped& p = C.ped[i];
      if (!p.up() || p.role != Role::Civil || p.st == PedDo::Scripted || p.foe != kNobody) continue;
      const float d = flat(p.p, at);
      if (d >= best) continue;
      ++rays;
      if (d > 3 && !los(p.p, at)) continue;
      if (i == victim) spare = i;  // la propia victima, si nadie mas lo ha visto
      else best = d, who1 = i;
    }
    const float grave = kCrime[(int)c].heat * scale;
    if (who1 >= 0 && C.ped[who1].st != PedDo::Call && rng_.f() > .45f + grave * .025f) who1 = -1;  // no todo el mundo llama
    if (who1 < 0 && spare >= 0 && rng_.f() < .55f) who1 = spare;
  }
  // Que se le ve: la ropa si va a pie, el coche si conduce; de cerca, hasta la matricula
  const Seen me = appearance();
  const float dw = who1 >= 0 ? flat(C.ped[who1].p, P) : 20;
  const uint8_t clues = me.inCar ? (uint8_t)(CLUE_CAR | (dw < 10 && rng_.f() < .45f ? CLUE_PLATE : 0)) : dw < 24 ? CLUE_CLOTHES : 0;
  const int due = (int)((float)kCrime[(int)c].fine * scale);
  if (cop) {
    ++stats.seen;
    tab_ += due, worst_ = std::max(worst_, (int)kCrime[(int)c].heat);
    if (c >= Crime::Theft) cases.report(c, at.x, at.z, -1, me, me.inCar ? CLUE_CAR | CLUE_PLATE : CLUE_CLOTHES, clock(), scale);
    wanted.commit(c, P, true, scale), sabe(c);
    if (c >= Crime::RamPolice) police.provoked(at);
  } else {
    int slot = -1;
    for (int i = 0; i < 6 && slot < 0; ++i)
      if (pend_[i].caller == kNobody) slot = i;
    int driver = -1;
    if (who1 < 0)
      for (int i = 0; i < Vehicles::kMax && driver < 0; ++i) {  // o un conductor que pasaba
        const Vehicle& q = s_->cars[i];
        if (q.mode == CarMode::Rail && q.driver && !q.police && i != victim && flat(q.p, at) < 26 && rng_.f() < .3f && los(q.p, at)) driver = i;
      }
    if (slot >= 0 && (who1 >= 0 || driver >= 0)) {
      pend_[slot] = {c, at, who1 >= 0 ? (int16_t)who1 : kPlayer, scale * .85f, who1 >= 0 ? 14.f : 5.f, me, clues};
      if (who1 >= 0 && C.ped[who1].st != PedDo::Call && !(C.ped[who1].st == PedDo::Startle && C.ped[who1].then == PedDo::Call)) {
        C.react(who1, PedDo::Call, at, .4f);
        if (!wanted.stars()) tell("Un testigo está llamando a la policía", true);
      }
    } else
      ++stats.unseen;
  }
  if (sceneT_ <= 0 || c >= Crime::Shots) {
    sceneT_ = .5f;
    s_->dialogo.golpe = c == Crime::RunOver || c == Crime::Crash;
    C.alarm(at, kScene[(int)c].scare, victim);
    s_->traffic.alarm(at, kScene[(int)c].scare * 1.2f, 25);
  }
}
void CrimeSystem::calls() {  // avisos que terminan o se cortan
  for (Pending& q : pend_) {
    if (q.caller == kNobody) continue;
    q.t -= s_->dt;
    bool done = false, lost = q.t <= 0;
    if (q.caller == kPlayer) done = lost, lost = false;
    else {
      const Ped& p = s_->crowd.ped[q.caller];
      for (int i = 0; i < s_->crowd.ncalled; ++i) done |= s_->crowd.called[i] == q.caller;
      if (!done) lost |= !p.up() || !(p.st == PedDo::Call || p.st == PedDo::Startle);  // le han interrumpido
    }
    if (done) {
      ++stats.reported;
      wanted.commit(q.c, q.at, false, q.scale), sabe(q.c);
      tab_ += (int)((float)kCrime[(int)q.c].fine * q.scale), worst_ = std::max(worst_, (int)kCrime[(int)q.c].heat);
      if (q.c >= Crime::Theft) cases.report(q.c, q.at.x, q.at.z, -1, q.look, q.clues, clock(), q.scale);
      police.red.emite(Parte::Aviso, -1, q.at), police.walkie(.5f, 1);
      if (q.c == Crime::Carjack || q.c == Crime::Theft) voz(caso("central.robo"), s_->dialogo.central(), "Central", .6f, Prio::Policia, Canal::Policial);
    }
    if (done || lost) q.caller = kNobody;
  }
}

// ---- Golpes -----------------------------------------------------------------------------------
void CrimeSystem::fight(int a, int16_t foe) {
  Ped& p = s_->crowd.ped[a];
  if (p.on && p.st == PedDo::Alight) p.queued = true, p.then = PedDo::Agent, p.foe = foe, p.pose = Anim::Guard, p.t = fminf(p.t, 13);  // en cuanto termine de bajar
  if (!p.up() || p.st == PedDo::Scripted) return;
  p.st = PedDo::Agent, p.foe = foe, p.mate = -1;
  p.goal = p.p, p.t = p.role == Role::Civil ? 13 : 60;
  p.pose = Anim::Guard;
  if (p.gear == G_PHONE) p.gear = G_NONE;
  p.cool = fmaxf(p.cool, rng_.r(.3f, .8f));
}
void CrimeSystem::hurtPed(int i, float dmg, V3 push, int16_t from) {
  Crowd& C = s_->crowd;
  Ped& p = C.ped[i];
  if (!p.up() || p.st == PedDo::Scripted) return;
  const V3 at = p.p + V3{0, 1.25f, 0};
  const bool cop = police.officer(i), mine = from == kPlayer;
  if (p.st == PedDo::Agent && p.foe != kNobody && p.actT <= 0 && rng_.f() < .20f) {  // se cubre
    C.act(i, Anim::Guard, .30f);
    p.kick = push * .3f;
    fx.burst(at, 2, 2, .20f), cue.add(Sfx::Block, at, .7f, rng_.r(.9f, 1.1f), 40);
    if (mine && cop) commit(Crime::AssaultCop, p.p, i);
    return;
  }
  p.hp -= dmg, p.kick = push;
  if (p.st == PedDo::Sit) p.p = p.p + V3{sinF(p.yaw), 0, cosF(p.yaw)} * kSeatBack;
  C.act(i, Anim::Hurt, .36f);
  p.hitT = 0;
  fx.burst(at, 6, 3.4f, .34f);
  cue.add(Sfx::Hit, at, .9f, rng_.r(.88f, 1.12f), 45);
  if (rng_.f() < .6f) cue.add(p.id & 1 ? Sfx::Gasp0 : Sfx::Gasp1, at, .55f, rng_.r(.9f, 1.15f), 35);
  const V3 src = mine ? s_->player.p : from >= 0 ? C.ped[from].p : at;
  if (mine) provoke = 2.5f, ++stats.hits;
  if (p.hp <= 0) {  // fuera de combate: se sienta en el suelo viendo las estrellas
    p.st = PedDo::Down, p.t = 0, p.actT = 0;
    p.v = push * .5f, p.kick = {};
    p.body.set(Anim::Fall);
    fx.burst(at, 9, 4.2f, .42f), fx.puff(p.p + V3{0, .3f, 0}, .9f);
    if (cop) {                                   // su pistola queda al lado, tres de cada cuatro veces y con lo que le quedaba
      const int cargas = p.gear == p.larga && p.larga ? packOf(p.larga) / 2 : p.cargas;
      if (rng_.f() < .75f) if (const int g = police.leave(p)) g == kPistola ? soltarPistola(p.p + V3{.5f, 0, .3f}, cargas) : drop((uint8_t)g, p.p + V3{.5f, 0, .3f}, cargas);
    } else if (carriable(p.gear) && rng_.f() < .75f) drop(p.gear, p.p + V3{.5f, 0, .3f}, packOf(p.gear) / 2);
    p.gear = 0, p.foe = kNobody;
    p.mine = mine;
    if (mine) ++stats.knocked, commit(cop ? Crime::KnockOutCop : Crime::KnockOut, p.p, i, p.role == Role::Crew ? .4f : 1);
    return;
  }
  if (cop) {
    if (mine) commit(Crime::AssaultCop, p.p, i), fight(i, kPlayer);
    else if (from >= 0) fight(i, from);
    return;
  }
  if (p.role == Role::Crew) {  // si se toca a uno, van todos
    if (from != kNobody)
      for (int16_t g : gang_)
        if (g >= 0 && C.ped[g].up() && C.ped[g].role == Role::Crew && C.ped[g].foe == kNobody) fight(g, from);
    if (mine) commit(Crime::Assault, p.p, i, .5f);
    return;
  }
  if (mine) commit(Crime::Assault, p.p, i);
  const uint32_t h = p.id * 2654435761u >> 24;
  const bool brave = h > 196 || (from >= 0 && !police.officer(from));
  if (p.foe != kNobody) {
    if (p.hp < 22 || (from >= 0 && police.officer(from))) p.foe = kNobody, C.react(i, PedDo::Panic, src, .05f);  // ha tenido bastante
  } else if (brave) {
    fight(i, from);
    if (mine) cue.add(Sfx::Angry, at, .7f, rng_.r(.9f, 1.2f), 35);
  } else if (p.st != PedDo::Startle || p.then != PedDo::Call)
    C.react(i, h < 60 ? PedDo::Cower : PedDo::Panic, src, .05f);
}
void CrimeSystem::hurtPlayer(float dmg, V3 push, V3 from) {
  Player& P = s_->player;
  if (safe_ > 0 || holds() || s_->moving()) return;
  if (P.car() >= 0) {
    Vehicle& c = s_->cars[P.car()];
    c.health = fmaxf(0, c.health - dmg * .5f), c.vRoll += rng_.r(-.5f, .5f);
    cue.add(Sfx::Bump, c.p, .5f, 1.2f, 40);
    return;
  }
  if (P.state != PState::Foot && P.state != PState::Stoop) {
    P.health = fmaxf(5, P.health - dmg);
    return;
  }
  const V3 at = P.p + V3{0, 1.25f, 0};
  safe_ = .34f;
  if (P.guard && facing(P.p, P.yaw, from)) {
    P.health = fmaxf(5, P.health - dmg * .2f), P.v = push * .3f;
    ++stats.blocked;
    fx.burst(at + dir(P.yaw) * .4f, 3, 2.4f, .22f), cue.add(Sfx::Block, at, .8f, rng_.r(.9f, 1.1f));
    return;
  }
  flash = 1;
  P.hurt(dmg, push);
  hitT_ = 0;
  fx.burst(at, 6, 3.2f, .34f), cue.add(Sfx::Hit, at, 1, rng_.r(.85f, 1.05f));
  if (P.health > 7) return;
  P.knock(push + V3{.01f, 0, 0});
  if (wanted.stars() && police.nearest(P.p, 18) >= 0) P.health = 14;  // rodeado: acaba detenido, no en el hospital
  else tell("Te han dejado fuera de combate", true);
}
void CrimeSystem::hitCar(int i, float dmg, V3 at, int16_t from) {
  Vehicle& c = s_->cars[i];
  c.health = fmaxf(0, c.health - dmg), c.vRoll += rng_.r(-.6f, .6f), c.vY -= .15f;
  fx.burst(at, 4, 2.6f, .28f), cue.add(Sfx::Bump, at, .7f, rng_.r(1.f, 1.3f), 45);
  if (from != kPlayer) return;
  provoke = fmaxf(provoke, 1);
  commit(c.police ? Crime::RamPolice : Crime::VehicleHit, c.p, i);
  if (!c.driver) {
    if (c.alarm <= 0 && c.kind != CarKind::Moto && !c.police) c.alarm = 11;
    return;
  }
  if (c.police || c.kind == CarKind::Bus) return;
  const Driver m = mood(i);
  Driver how = m;
  if (fabsf(c.speed()) < 1 && (how == Driver::Anger || how == Driver::Resist)) {  // sale a pedir cuentas
    const Emisor quien = s_->dialogo.conductor(i);
    const int k = s_->eject(i, true);
    if (k >= 0) fight(k, kPlayer), voz(caso("choque"), quien, "Conductor"), trato(caso("robo.resiste"), quien, "Conductor", 1.8f), cue.add(Sfx::Angry, c.p, .8f, 1, 45);
  } else
    s_->traffic.driver(i).scare = 8, s_->traffic.driver(i).pause = 0, s_->traffic.driver(i).honk = .7f;
}
int CrimeSystem::target(float reach, float cone, float yaw) const {
  const V3 p = s_->player.p;
  int b = -1;
  float best = 1e9f;
  for (int i = 0; i < Crowd::kMax; ++i) {
    const Ped& q = s_->crowd.ped[i];
    if (!q.up() || q.st == PedDo::Scripted || fabsf(q.p.y - p.y) > 3) continue;
    const float d = flat(q.p, p);
    if (d > reach) continue;
    const float e = d < .2f ? 0 : fabsf(wrap(atan2f(q.p.x - p.x, q.p.z - p.z) - yaw));
    if (e > cone) continue;
    float score = d + e * reach * .8f;
    if (q.foe == kPlayer) score *= .6f;  // primero, quien ataca
    if (reach > 6 && score < best && !los(p, q.p)) continue;
    if (score < best) best = score, b = i;
  }
  return b;
}
bool CrimeSystem::fire(V3 from, V3 at, float dmg, int16_t w, bool hot, float spread, float pitch) {
  V3 d = norm(at - from);
  d = norm(d + V3{rng_.r(-spread, spread), rng_.r(-spread, spread) * .4f, rng_.r(-spread, spread)});
  if (!fx.shoot(from, d * (w == kPlayer ? 34.f : 21.f), dmg, w, hot)) return false;  // los ajenos van despacio: se pueden esquivar
  if (pitch > 0) cue.add(Sfx::Pulse, from, .75f, (hot ? 1.25f : 1.f) * pitch * rng_.r(.95f, 1.06f), 80);
  return true;
}
void CrimeSystem::strikeNow() {
  Player& P = s_->player;
  const bool baton = hit_ == Anim::Swing;
  const V3 f = dir(P.yaw);
  const int t = target(baton ? 2.2f : 1.85f, 1.1f, P.yaw);
  if (t >= 0) {
    hurtPed(t, baton ? 30 : hit_ == Anim::Kick ? 25 : 15, f * (hit_ == Anim::Kick ? 6.f : baton ? 4.5f : 2.6f), kPlayer);
    comboT_ = 1.1f;
    return;
  }
  const V3 q = P.p + f * .9f;
  int c = s_->cars.nearest(q, .7f);
  if (c < 0) c = s_->cars.takeParked(q, .75f);
  if (c >= 0 && c != P.car()) hitCar(c, baton ? 9 : 5, q + V3{0, .9f, 0}, kPlayer);
}
void CrimeSystem::playerFight(float dt, const Input& in, bool control) {
  Player& P = s_->player;
  const bool can = control && P.state == PState::Foot && P.ground && !holds() && !s_->moving() && arsenal.ready() && !armory.busy();
  P.gear = gear;
  P.guard = can && in.on(A_BLOCK) && !P.busy();
  lock = P.guard && gear >= G_PULSE && ammo > 0 ? target(30, .30f, s_->cam.yaw) : -1;
  if (P.guard && gear >= G_PULSE && lock < 0 && (callT_ -= dt) <= 0) callT_ = .3f, s_->multitud.summon(s_->crowd, P.p, s_->cam.yaw, 30, .30f);   // a quien apunta tambien tiene cuerpo
  cool_ -= dt, comboT_ -= dt;
  if (comboT_ <= 0) combo = 0;
  if (!can) {
    hitT_ = 0;
    return;
  }
  if (hitT_ > 0 && (hitT_ -= dt) <= 0) strikeNow();
  const bool gun = gear >= G_PULSE && ammo > 0;
  if (cool_ > 0 || !(in.hit(A_ATTACK) || (gun && repeats(gear) && in.on(A_ATTACK)))) return;
  const float cam = s_->cam.yaw;
  if (police.nearest(P.p, 5) >= 0) provoke = fmaxf(provoke, 1.5f);
  if (gun) {
    const int t = target(30, .30f, cam);
    const Camera k = s_->cam.camera();
    const V3 look = norm(k.at - k.eye);
    const V3 from = P.p + V3{0, 1.36f, 0} + dir(cam) * .55f - V3{cosF(cam), 0, -sinF(cam)} * .18f;
    V3 to = from + V3{look.x, fmaxf(look.y + .06f, -.25f), look.z} * 25.f;
    if (t >= 0) to = s_->crowd.ped[t].p + V3{0, 1.15f, 0} + s_->crowd.ped[t].v * (flat(s_->crowd.ped[t].p, P.p) / 34);
    P.strike(Anim::Aim, .14f, cam, 0);
    if (isArm(gear)) {
      const ArmDef& a = arm(gear);
      for (int i = 0; i < a.shots; ++i) fire(from, to, a.dmg, kPlayer, a.hot, a.spread, i ? 0.f : clampf(1.5f - .010f * (float)(a.dmg * a.shots), .6f, 1.4f));
      P.gestT(fmaxf(.14f, fminf(a.gap, .22f))), P.body.hold.kick = 1, cool_ = a.gap;
    } else {
      fire(from, to, gear == G_BURST ? 13 : 22, kPlayer, gear == G_BURST, .012f);
      cool_ = gear == G_BURST ? .15f : .40f;
    }
    arsenal.fired();
    if (--ammo <= 0) tell("Sin energía: solo sirve para dar golpes", true);
    commit(Crime::Shots, P.p);
    return;
  }
  const int t = target(3.f, 1.5f, P.speed() > .5f ? P.yaw : cam);
  float to = P.speed() > .5f ? P.yaw : cam, lunge = 1.6f;
  if (t >= 0) {
    const V3 q = s_->crowd.ped[t].p;
    to = atan2f(q.x - P.p.x, q.z - P.p.z), lunge = clampf((flat(q, P.p) - .95f) * 6, 0, 6.5f);
  }
  const Anim a = gear >= G_BATON ? Anim::Swing : combo == 2 ? Anim::Kick : combo == 1 ? Anim::PunchL : Anim::PunchR;
  P.strike(a, a == Anim::Kick ? .42f : a == Anim::Swing ? .38f : .29f, to, lunge);
  hit_ = a, hitT_ = a == Anim::Kick ? .20f : .14f;
  cool_ = a == Anim::Kick ? .52f : a == Anim::Swing ? .46f : .30f;
  combo = (combo + 1) % 3, comboT_ = .9f;
  cue.add(Sfx::Punch, P.p, .6f, a == Anim::Kick ? .8f : rng_.r(.95f, 1.15f));
}
// Quien pelea: se acerca, espera su turno y pega; con pulsor guarda la distancia.
void CrimeSystem::fighters(float dt) {
  Crowd& C = s_->crowd;
  const Player& P = s_->player;
  int melee = 0, guns = 0;
  for (int i = 0; i < Crowd::kMax; ++i) {
    Ped& p = C.ped[i];
    if (!p.on || p.st != PedDo::Agent || p.foe == kNobody) continue;
    const bool me = p.foe == kPlayer, cop = police.officer(i);
    V3 q = P.pos();
    bool ok = me ? !holds() && s_->inside() < 0 && P.state != PState::Held : p.foe < Crowd::kMax && C.ped[p.foe].up();
    if (ok && !me) q = C.ped[p.foe].p;
    if (me && P.state == PState::Down) ok &= cop;
    const float d = flat(q, p.p);
    if (p.role == Role::Civil && (p.t -= dt) <= 0) ok = false;
    if (!ok || d > 48) {
      p.foe = kNobody, p.pose = Anim::Idle, p.hitT = 0, p.pace = 1.6f, p.goal = p.p;
      if (p.role == Role::Civil) C.react(i, d < 12 ? PedDo::Watch : PedDo::Panic, q, .3f);
      continue;
    }
    p.scene = q;
    p.cool -= dt;
    if (p.hitT > 0 && (p.hitT -= dt) <= 0 && d < 2 && facing(p.p, p.yaw, q)) {  // conecta el golpe
      const V3 u = norm(V3{q.x - p.p.x, 0, q.z - p.p.z} + V3{1e-4f, 0, 0});
      const float dmg = p.gear == G_BATON ? (cop ? 9 : 11) : p.role == Role::Civil ? 5 : 6;
      if (me) hurtPlayer(dmg, u * 2.4f, p.p);
      else hurtPed(p.foe, dmg * 1.5f, u * 2.4f, (int16_t)i);
      continue;
    }
    if (p.actT > 0) continue;
    if (isGun(p.gear)) {
      const bool hot = repeats(p.gear);
      ++guns;
      // Desde lejos y sin tener que moverse, algunos ponen la rodilla en tierra; los demas, de pie
      p.pose = p.role != Role::Crew && d > 11 && p.id % 3 == 0 && p.v.x * p.v.x + p.v.z * p.v.z < .1f ? Anim::AimLow : Anim::Aim;
      p.goal = q, p.halt = 9, p.pace = d > 13 ? 4.6f : 0;
      if (cop && p.funda && p.gear == p.funda && !p.cargas) {   // cambia el cargador: un respiro para quien se esconde
        p.cargas = 12, p.cool = rng_.r(1.9f, 2.6f), C.act(i, Anim::Draw, gestureTime(Anim::Draw)), cue.add(Sfx::Funda, p.p, .6f, 1.2f, 24);
        continue;
      }
      if (d > 28 || p.cool > 0 || (me && guns > 3) || !los(p.p, q)) continue;
      const V3 from = p.p + V3{0, 1.36f, 0} + dir(p.yaw) * .5f, v = me ? (P.car() >= 0 ? s_->cars[P.car()].v : P.v) : C.ped[p.foe].v;
      fire(from, q + V3{0, me && P.car() >= 0 ? .8f : 1.15f, 0} + v * (d / 21 * .7f), hot ? 5 : 7, (int16_t)i, hot, .05f);
      C.act(i, p.pose, .16f), p.body.hold.kick = 1;
      if (cop && p.gear == p.funda && p.cargas) --p.cargas;
      if (hot) p.burst = (uint8_t)((p.burst + 1) % 3), p.cool = p.burst ? .20f : rng_.r(1.5f, 2.3f);  // tandas de tres
      else p.cool = rng_.r(1.2f, 2.1f);
      continue;
    }
    p.pose = d < 4.5f ? Anim::Guard : Anim::Idle;
    if (me && ++melee > 2) {  // los demas esperan turno alrededor
      const float a = atan2f(p.p.x - q.x, p.p.z - q.z) + .5f;
      p.goal = q + dir(a) * 2.8f, p.halt = .4f, p.pace = d > 5 ? 4.8f : 1.5f;
      continue;
    }
    p.goal = q, p.halt = 1.05f, p.pace = d < 2.6f ? 2.3f : p.role == Role::Civil ? 3.8f : 4.9f;
    if (d > 1.55f || p.cool > 0 || (me && P.car() >= 0)) continue;
    const Anim a = p.gear == G_BATON ? Anim::Swing : rng_.f() < .2f ? Anim::Kick : rng_.f() < .5f ? Anim::PunchR : Anim::PunchL;
    C.act(i, a, .42f);
    p.hitT = .19f;
    p.cool = p.role == Role::Civil ? rng_.r(1.3f, 2.2f) : rng_.r(1.2f, 2.1f);
    cue.add(Sfx::Punch, p.p, .4f, rng_.r(.85f, 1.1f), 25);
  }
}
void CrimeSystem::shots(float dt) {
  const Crowd& C = s_->crowd;
  const Player& P = s_->player;
  for (Bolt& s : fx.shot) {
    if (s.t <= 0) continue;
    const bool fresh = s.t > 1.2f;
    s.t -= dt;
    const V3 a = s.p, b = a + s.v * dt, ab = b - a;
    const float L2 = fmaxf(ab.x * ab.x + ab.z * ab.z, 1e-6f);
    const float k = s_->col.ray(a, b);
    GroundHit g;
    if (k < 1 || (s_->col.ground(b.x, b.z, b.y + .6f, g) && b.y < g.y)) {
      fx.ring(a + ab * k, s.hot), cue.add(Sfx::PulseHit, a, .5f, 1.1f, 45);
      s.t = 0;
      continue;
    }
    auto crosses = [&](V3 q) {  // cuerpo: cilindro vertical
      const float t = clampf(((q.x - a.x) * ab.x + (q.z - a.z) * ab.z) / L2, 0, 1);
      const V3 m = a + ab * t;
      return flat(m, q) < .44f && m.y > q.y && m.y < q.y + 1.95f;
    };
    const V3 push = norm(V3{s.v.x, 0, s.v.z}) * 3.4f;
    const bool law = police.officer(s.from), crewed = s.from >= 0 && C.ped[s.from].role == Role::Crew;
    bool hit = false;
    for (int i = 0; i < Crowd::kMax && !hit; ++i) {
      const Ped& p = C.ped[i];
      if (i == s.from || !p.up() || p.st == PedDo::Scripted || fabsf(p.p.x - b.x) > 3 || fabsf(p.p.z - b.z) > 3) continue;
      if ((law && police.officer(i)) || (crewed && p.role == Role::Crew) || !crosses(p.p)) continue;
      hurtPed(i, s.dmg * (s.from == kPlayer ? 1 : 1.6f), push, s.from);
      hit = true;
    }
    if (!hit && s.from != kPlayer && P.car() < 0 && P.state != PState::Held && crosses(P.p)) hurtPlayer(s.dmg, push, a), hit = true;
    for (int i = 0; i < Vehicles::kMax && !hit && !fresh; ++i) {
      const Vehicle& c = s_->cars[i];
      if (c.mode == CarMode::None || fabsf(c.p.x - b.x) > 8 || fabsf(c.p.z - b.z) > 8 || b.y > c.p.y + Vehicles::dims(c.kind).height || (law && c.police)) continue;
      V3 n, at;
      float dep;
      const CarDims& D = Vehicles::dims(c.kind);
      if (!obbHit(b, 0, .3f, .3f, c.p, c.yaw, D.length, D.width, n, dep, at)) continue;
      hit = true;
      if (i == P.car()) hurtPlayer(s.dmg, {}, a);
      else hitCar(i, s.dmg * .45f, b, s.from);
    }
    if (hit) {
      fx.ring(b, s.hot), cue.add(Sfx::PulseHit, b, .7f, 1, 60);
      s.t = 0;
    } else
      s.p = b;
  }
}

// ---- Robo de un coche con conductor --------------------------------------------------------------
int CrimeSystem::jackable(V3 p) const {
  int b = -1;
  float bd = 2.7f;
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = s_->cars[i];
    if (c.mode == CarMode::None || !c.driver || c.mission || c.flooded || c.kind == CarKind::Bus || c.police || i == s_->taxiCar || fabsf(c.speed()) > 3.2f || fabsf(c.p.y - p.y) > 2) continue;
    const CarDims& D = Vehicles::dims(c.kind);
    const V3 o = p - c.p, f = c.fwd(), s = c.side();
    const float a = fmaxf(fabsf(o.x * f.x + o.z * f.z) - D.length / 2, 0), l = fmaxf(fabsf(o.x * s.x + o.z * s.z) - D.width / 2, 0), d = sqrtf(a * a + l * l);
    if (d < bd) bd = d, b = i;
  }
  return b;
}
CrimeSystem::Driver CrimeSystem::mood(int i) const {
  // Umbrales acumulados por caracter: resistirse, conservar el coche, abandonarlo, miedo, enfado, pedir ayuda.
  static const uint8_t M[(int)Temper::Count][5] = {{35, 75, 130, 185, 215}, {5, 25, 95, 190, 200}, {60, 135, 160, 175, 240}, {20, 35, 120, 180, 215}, {70, 110, 160, 190, 215}};
  const Vehicle& c = s_->cars[i];
  const uint32_t h = (c.driver * 2654435761u >> 13) & 255;
  const uint8_t* m = M[(int)s_->traffic.driver(i).temper];
  int k = 0;
  while (k < 5 && h >= m[k]) ++k;
  return (Driver)k;
}
bool CrimeSystem::startJack(int car) {
  Player& P = s_->player;
  if (car < 0 || holds() || P.state != PState::Foot || !P.ground) return false;
  jackCar_ = car, jackHow_ = mood(car);
  if (jackHow_ == Driver::Keep && s_->traffic.driver(car).scare > 0) jackHow_ = Driver::Resist;  // ya ha intentado irse y no ha podido
  jackT_ = 0, jackNeed_ = -1, pulled_ = -1;
  s_->traffic.driver(car).pause = 6;  // sorprendido: no arranca
  P.tryJack(car);
  return true;
}
void CrimeSystem::jack(float dt, const Input& in) {
  Player& P = s_->player;
  if (!P.jacking()) {
    jackCar_ = -1;
    return;
  }
  Vehicle& c = s_->cars[jackCar_];
  if (pulled_ >= 0) {  // ya sale: hay que esperar a que deje libre la puerta
    if (s_->crowd.ped[pulled_].st == PedDo::Alight && s_->crowd.ped[pulled_].ride == jackCar_) return;
    P.finishJack();
    pulled_ = -1, jackCar_ = -1, wasJack_ = true;
    return;
  }
  if (c.mode == CarMode::None || c.mode == CarMode::Player || !c.driver || fabsf(c.speed()) > 4.5f || flat(P.p, s_->cars.door(jackCar_)) > 7) {
    P.cancelEnter();
    return;
  }
  jackT_ += dt;
  if (!P.atDoor()) {
    if (jackHow_ != Driver::Keep || jackT_ < .3f || c.mode != CarMode::Rail) return;
    // Intenta marcharse con el coche. Si tiene a alguien delante no puede, y entonces se resiste.
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const V3 o = s_->cars[i].p - c.p;
      const float al = o.x * sinF(c.yaw) + o.z * cosF(c.yaw);
      if (i != jackCar_ && s_->cars[i].mode != CarMode::None && al > 1 && al < 9 && fabsf(o.x * cosF(c.yaw) - o.z * sinF(c.yaw)) < 2) jackHow_ = Driver::Resist;
    }
    if (jackHow_ != Driver::Keep) return;
    gp4::Driver& d = s_->traffic.driver(jackCar_);
    d.pause = 0, d.scare = 9, d.honk = 1, d.react = 0;
    P.cancelEnter();
    trato(caso("robo.resiste"), s_->dialogo.conductor(jackCar_), "Conductor"), tell("El conductor ha acelerado", true);
    commit(Crime::VehicleHit, c.p, jackCar_);
    return;
  }
  // Primero la sorpresa de que le abran la puerta; despues, cada uno segun su caracter
  static constexpr uint32_t L[(int)Driver::Count] = {caso("robo.protesta"), caso("robo.protesta"), caso("robo.nervios"), caso("robo.miedo"), caso("robo.duda"), caso("robo.grito")};
  static const float Need[(int)Driver::Count] = {2.6f, 2.1f, .55f, .8f, 1.2f, 1.f};
  if (jackNeed_ < 0) {
    s_->traffic.detach(jackCar_);
    c.mode = CarMode::Loose, c.brake = 1, c.throttle = c.steer = 0, c.horn = false;
    jackNeed_ = Need[(int)jackHow_], jackT_ = 0;
    const Emisor quien = s_->dialogo.conductor(jackCar_), otro = s_->dialogo.copiloto(jackCar_);
    trato(caso("robo.abre"), quien, "Conductor"), trato(L[(int)jackHow_], quien, "Conductor", 1.1f);
    if (otro.k != Emisor::Nadie) trato(jackHow_ == Driver::Fear || jackHow_ == Driver::Abandon ? caso("pasajero.miedo") : caso("pasajero.abre"), otro, "Pasajero", .9f, Prio::Trato);
    cue.add(jackHow_ == Driver::Anger || jackHow_ == Driver::Resist ? Sfx::Angry : c.driver & 1 ? Sfx::Gasp0 : Sfx::Gasp1, c.p, .9f, 1, 40);
    cue.add(Sfx::CarDoor, c.p, .8f);
  }
  const bool holdsOn = jackHow_ == Driver::Resist || jackHow_ == Driver::Keep;
  if (holdsOn) {  // forcejeo: el coche se mueve y el jugador se lleva algun golpe
    c.vRoll += sinF(jackT_ * 17) * dt * 6;
    if (fmodf(jackT_, .85f) < dt) {
      P.health = fmaxf(8, P.health - 3), flash = .5f;
      fx.burst(P.p + V3{0, 1.3f, 0}, 3, 2.4f, .26f), cue.add(Sfx::Hit, P.p, .6f, 1.2f);
    }
    if (in.hit(A_VEHICLE) || in.hit(A_ATTACK) || in.hit(A_USE)) jackNeed_ -= .22f;  // insistir ayuda
  }
  if (jackT_ < jackNeed_) return;
  const V3 at = c.p;
  const Driver how = jackHow_;
  const Emisor quien = s_->dialogo.conductor(jackCar_), otro = s_->dialogo.copiloto(jackCar_);
  robo_ = {(int16_t)jackCar_, quien, 0, 1, at};
  const int k = s_->eject(jackCar_, true);
  if (otro.k != Emisor::Nadie) trato(caso("pasajero.fuera"), otro, "Pasajero", 1.3f, Prio::Trato);
  voz(caso("testigo.robo"), s_->dialogo.cercano(at, 22, quien.folk), nullptr, 2.4f, Prio::Trato);
  if (const int cop = police.nearest(P.p, 32); cop >= 0) voz(caso("poli.robo"), s_->dialogo.peaton(cop), "Policía", .7f, Prio::Policia), voz(caso("radio.robo"), s_->dialogo.peaton(cop), "Policía", 3.6f, Prio::Policia, Canal::Policial), voz(caso("central.robo"), s_->dialogo.central(), "Central", 7.5f, Prio::Policia, Canal::Policial);
  ++stats.jacks;
  c.used = true, c.owned = false;
  pulled_ = k;
  if (k < 0) P.finishJack(), jackCar_ = -1, wasJack_ = true;
  if (k >= 0) {
    Ped& p = s_->crowd.ped[k];
    p.kick = c.side() * 3.6f + c.fwd() * 1.4f;  // sale trastabillando hacia la calle
    switch (how) {
      case Driver::Abandon: s_->crowd.react(k, PedDo::Panic, at, .1f); break;
      case Driver::Fear: s_->crowd.react(k, PedDo::Cower, at, .1f); break;
      case Driver::Help: s_->crowd.react(k, PedDo::Call, at, .2f); break;
      case Driver::Anger: fight(k, kPlayer); break;
      default:  // cae sentado y luego decide
        p.queued = true, p.then = PedDo::Down;
        break;
    }
  }
  commit(Crime::Carjack, at, k);
  if (how == Driver::Help && k >= 0)  // el propio conductor llama
    for (Pending& q : pend_)
      if (q.caller == kNobody && !police.seen()) {
        q = {Crime::Carjack, at, (int16_t)k, .8f, 14, appearance(), CLUE_CLOTHES};
        break;
      }
}

// El dueno ve al jugador sentarse en su coche, arrancar y marcharse
void CrimeSystem::stolen(float dt) {
  Robo& r = robo_;
  if (r.car < 0) return;
  r.t += dt;
  const Player& P = s_->player;
  const bool in = P.car() == r.car || P.entering() == r.car;
  if (r.stage == 1) {
    if (in && !P.jacking()) trato(caso("robo.sube"), r.dueno, "Conductor", .5f), r.stage = 2;
    else if (r.t > 20) r.car = -1;
  } else if (r.stage == 2 && P.car() == r.car && fabsf(P.speed()) > 2.2f) {
    r.stage = 3, r.t = 0;
    trato(caso("robo.arranca"), r.dueno, "Conductor", .3f);
  } else if (r.stage == 3 && r.t > 5.5f) {
    r.stage = 4;
    trato(caso("robo.despues"), r.dueno, "Conductor", 0, Prio::Trato);
  }
  if (r.stage >= 2 && !in) r.car = -1;           // lo ha dejado
}
Emisor CrimeSystem::clerk() const {
  for (int i = 0; i < s_->nroom; ++i) if (s_->room[i].clerk && !s_->room[i].gone) return s_->dialogo.sala(i);
  return {};
}
void CrimeSystem::voz(uint32_t c, const Emisor& e, const char* w, float delay, Prio p, Canal k) { s_->dialogo.dice(c, e, k, p, delay, w); }

// ---- Vehiculos: danos, alarmas y choques -----------------------------------------------------------
void CrimeSystem::cars(float dt) {
  Vehicles& V = s_->cars;
  const Player& P = s_->player;
  const int pc = P.car();
  for (int i = 0; i < V.nhits; ++i) {
    const Hit& h = V.hits[i];
    const int o = h.a == pc ? h.b : h.b == pc ? h.a : -1;
    if (h.speed > 3.5f) fx.burst(h.at + V3{0, .6f, 0}, h.speed > 8 ? 8 : 4, 4, .34f);
    if (pc >= 0 && o >= 0 && h.speed > 2.6f && chocaT_ <= 0 && V[o].driver && !V[o].police && V[o].kind != CarKind::Bus) {  // el golpe tiene respuesta
      chocaT_ = 5;
      voz(caso("choque"), s_->dialogo.conductor(o), "Conductor", .5f, Prio::Trato);
    }
    if (pc < 0 || o < 0 || h.speed < 4.5f) continue;
    const Vehicle &m = V[pc], &q = V[o];
    const float mine = fabsf(m.speed()), his = fabsf(q.speed());
    if (q.police) {
      if (q.driver && mine > his + 2.5f) commit(Crime::RamPolice, h.at, o);
    } else if (q.driver && mine > his)
      commit(Crime::Crash, h.at, o, clampf(h.speed / 8, .6f, 2.2f));
  }
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Vehicle& c = V[i];
    if (c.mode == CarMode::None) continue;
    if (i != pc && c.impact > 0) {  // los coches ajenos tambien se estropean
      if (c.impact > 3 && !c.mission) c.health = fmaxf(0, c.health - (c.impact - 3) * (c.police ? 2.2f : 2.6f));
      c.impact = 0;
      if (c.health <= 0 && c.driver) fx.puff(c.p + V3{0, 1, 0}, 1.6f);
    }
    if (c.health <= 0 && c.driver && !c.police && c.kind != CarKind::Bus && c.mode == CarMode::Loose && fabsf(c.speed()) < .6f && c.still > 1 && flat(c.p, P.pos()) < 80) {  // averiado: el conductor se baja
      const Driver m = mood(i);
      const int k = s_->eject(i, false);
      if (k >= 0) s_->crowd.react(k, m == Driver::Help ? PedDo::Call : m == Driver::Fear ? PedDo::Panic : PedDo::Watch, c.p, .3f);
    }
    if (c.alarm > 0) {
      c.alarm = c.mode == CarMode::Player ? fminf(c.alarm, 5) - dt : c.alarm - dt;
      c.lights = (uint8_t)(c.alarm > 0 ? c.lights | CL_LEFT | CL_RIGHT : c.lights & ~(CL_LEFT | CL_RIGHT));
    }
  }
  // Coger un coche aparcado que no es suyo
  const int e = P.entering();
  if (e >= 0 && e != lastEnter_ && !P.jacking()) {
    Vehicle& c = V[e];
    if (!wasJack_ && !c.used && !c.owned && !c.mission && c.garage < 0) {
      if (c.kind != CarKind::Moto && !c.police && rng_.f() < .35f) c.alarm = 9;
      commit(c.police ? Crime::RamPolice : Crime::Theft, c.p, kNobody, c.alarm > 0 ? 1.2f : 1);
    }
    c.used = true;
  }
  if (e < 0) wasJack_ = false;
  lastEnter_ = e;
  // Bocina sin parar entre la gente
  if (pc >= 0 && V[pc].horn) hornT_ += dt;
  else hornT_ = fmaxf(0, hornT_ - dt);
  if (hornT_ > 3.5f) hornT_ = 0, commit(Crime::Disorder, P.pos());
}

// ---- Pandilla y altercados -----------------------------------------------------------------------
int CrimeSystem::crewAlive() const {
  int n = 0;
  for (int16_t g : gang_) n += g >= 0 && s_->crowd.ped[g].on && s_->crowd.ped[g].role == Role::Crew;
  return n;
}
bool CrimeSystem::brawl() {
  Crowd& C = s_->crowd;
  const V3 P = s_->player.pos();
  for (int i = 0; i < Crowd::kMax; ++i) {
    const Ped& a = C.ped[i];
    const float d = flat(a.p, P);
    if (!a.up() || a.role != Role::Civil || a.st > PedDo::Talk || a.st == PedDo::Cross || d < 9 || d > 60) continue;
    for (int j = i + 1; j < Crowd::kMax; ++j) {
      const Ped& b = C.ped[j];
      if (!b.up() || b.role != Role::Civil || b.st > PedDo::Talk || b.st == PedDo::Cross || flat(a.p, b.p) > 10) continue;
      fight(i, (int16_t)j), fight(j, (int16_t)i);
      C.ped[i].t = C.ped[j].t = 24;
      cue.add(Sfx::Angry, a.p, .8f, 1, 50);
      C.alarm(a.p, 13);
      ++stats.brawls;
      return true;
    }
  }
  return false;
}
void CrimeSystem::crew(float dt) {
  Crowd& C = s_->crowd;
  const V3 P = s_->player.pos();
  if (!wanted.stars() && (brawlT_ -= dt) <= 0) brawlT_ = brawl() ? rng_.r(140, 260) : 12;
  if ((gangT_ -= dt) > 0) return;
  gangT_ = .5f;
  // Un agente que pasea pone paz si ve una pelea
  if (!wanted.stars())
    for (int i = 0; i < Crowd::kMax; ++i) {
      Ped& p = C.ped[i];
      if (!police.officer(i) || !p.up() || p.foe != kNobody || flat(p.p, P) > 90) continue;
      for (int j = 0; j < Crowd::kMax; ++j)
        if (const Ped& q = C.ped[j]; q.up() && q.foe != kNobody && !police.officer(j) && flat(q.p, p.p) < 32) {
          fight(i, (int16_t)j);
          cue.add(Sfx::Whistle, p.p, .8f, 1, 60);
          break;
        }
    }
  if (at_ < 0) {
    // Un rincon cercano, distinto cada vez: esquinas de ladera y de talleres. En las avenidas y las urbanizaciones no se ponen
    nhome_ = 0;
    int seen = 0;
    s_->world->edgesIn(P.x - 95, P.z - 95, P.x + 95, P.z + 95, [&](int e) {
      const WEdge& E = s_->world->edge[e];
      if (E.len < 26 || E.cls == WC_AVENUE || (E.zone != WZ_SUBURB && E.zone != WZ_INDUSTRIAL) || rng_.i(++seen)) return;
      home_[0] = s_->world->along(e, E.len * .5f, E.hw + .6f), nhome_ = 1;
    });
    if (rng_.f() > .12f) nhome_ = 0;              // no hay uno en cada cuadra
    for (int h = 0; h < nhome_; ++h) {
      const float d = flat(home_[h], P);
      if (d < 45 || d > 100 || !police.hidden(home_[h], 3) || !s_->col.loaded(home_[h].x, home_[h].z)) continue;
      for (int k = 0; k < 3; ++k) {
        Look l = randomLook((uint32_t)(h * 7 + k * 3 + 1));
        l.top = 6, l.bottom = 4;  // todos de oscuro
        const float a = k * (2 * PI / 3);
        V3 q = home_[h] + dir(a) * .8f;
        GroundHit g;
        if (s_->col.ground(q.x, q.z, q.y + 2, g)) q.y = g.y;
        gang_[k] = (int16_t)C.agent(Role::Crew, l, q, a + PI);
        if (gang_[k] >= 0) C.ped[gang_[k]].gear = k == 0 ? issued(G_PULSE, (uint32_t)h, true) : k == 1 ? (uint8_t)G_BATON : (uint8_t)G_NONE, C.ped[gang_[k]].pose = k ? Anim::Idle : Anim::Talk;
      }
      at_ = h, stareT_ = 0;
      break;
    }
    return;
  }
  bool any = false, war = false;
  float near = 1e9f;
  for (int k = 0; k < 3; ++k) {
    if (gang_[k] < 0) continue;
    Ped& p = C.ped[gang_[k]];
    if (!p.on || p.role != Role::Crew) {
      gang_[k] = -1;
      continue;
    }
    const float d = flat(p.p, P);
    if (d > 105 && police.hidden(p.p, 1)) {
      p.on = false, gang_[k] = -1;
      continue;
    }
    any = true;
    if (p.up()) near = fminf(near, d);
    war |= p.foe != kNobody;
    if (p.st == PedDo::Agent && p.foe == kNobody) {
      const float a = k * (2 * PI / 3);
      p.goal = home_[at_] + dir(a) * .8f, p.halt = .4f, p.pace = 1.5f;
      p.scene = home_[at_], p.pose = fmodf(s_->time * .2f + k, 3) < 1 ? Anim::Talk : Anim::Idle;
    }
  }
  if (!any) {
    at_ = -1, gangT_ = 45;
    return;
  }
  if (war || s_->player.state != PState::Foot || near > 5) {
    stareT_ = fmaxf(0, stareT_ - .25f);
    return;
  }
  const float was = stareT_;
  stareT_ += .5f;
  if (was < 1 && stareT_ >= 1) voz(caso("pandilla.mira"), s_->dialogo.peaton(gang_[0] >= 0 ? gang_[0] : gang_[1] >= 0 ? gang_[1] : gang_[2]), "Pandilla"), cue.add(Sfx::Angry, home_[at_], .7f, .9f, 40);
  if (stareT_ < 5) return;
  stareT_ = 0;
  voz(caso("pandilla.pelea"), s_->dialogo.peaton(gang_[0] >= 0 ? gang_[0] : gang_[1] >= 0 ? gang_[1] : gang_[2]), "Pandilla");
  for (int16_t g : gang_)
    if (g >= 0) fight(g, kPlayer);
}

// ---- Equipo en el suelo ----------------------------------------------------------------------------
void CrimeSystem::drop(uint8_t g, V3 p, int n, float time) {
  Box* q = nullptr;
  for (Box& b : box)
    if (!b.fixed && (!q || b.gear == 0 || b.t < q->t)) {
      q = &b;
      if (!b.gear) break;
    }
  GroundHit h;
  if (s_->col.ground(p.x, p.z, p.y + 1, h)) p.y = h.y;
  if (q) *q = {p, time, g, false, (int16_t)n};
}
void CrimeSystem::soltarPistola(V3 p, int n) {   // ni montones en el suelo ni cargas sin fin: como mucho unas pocas, y con lo que le quedaba a cada agente
  Box* vieja = nullptr;
  int hay = 0;
  for (Box& b : box) if (!b.fixed && b.gear == kPistola && (++hay, !vieja || b.t < vieja->t)) vieja = &b;
  if (hay >= kPistolas) *vieja = Box{};
  drop(kPistola, p, n);
}
int CrimeSystem::boxNear(V3 p) const {
  for (int i = 0; i < kBoxes; ++i)
    if (box[i].gear && box[i].t >= 0 && flat(box[i].p, p) < 1.7f && fabsf(box[i].p.y - p.y) < 2.5f) return i;
  return -1;
}
void CrimeSystem::collect(int k) {
  if (k >= 0 && k < kBoxes && box[k].gear && arsenal.ready() && s_->player.stoop(box[k].p)) crate_ = k, prey_ = -1;
}
void CrimeSystem::take(int k) {
  arsenal.take(k);
}
void CrimeSystem::boxes(float dt) {
  for (Box& b : box) {
    if (!b.gear) continue;
    if (GroundHit h; b.fixed && fabsf(b.p.x - s_->player.p.x) + fabsf(b.p.z - s_->player.p.z) < 90 && s_->col.ground(b.p.x, b.p.z, b.p.y + 3, h))
      b.p.y = h.y, s_->col.push(b.p, .5f, 1.5f);  // el centro del lugar puede estar a otra altura, o tener un banco encima
    if (b.fixed) {
      if (b.t < 0) b.t = fminf(0, b.t + dt);
    } else if ((b.t -= dt) <= 0)
      b = Box{};
  }
}

// ---- Detencion ---------------------------------------------------------------------------------------
void CrimeSystem::minutes(float dt) {
  if ((clueT_ -= dt) <= 0) {  // mientras lo persiguen, la descripcion se completa
    clueT_ = .6f;
    if (wanted.stars() && police.seen() && s_->inside() < 0) {
      const Seen me = appearance();
      const bool close = police.closest() < 16;
      cases.addClue(s_->hero, me, me.inCar ? (uint8_t)(CLUE_CAR | (close ? CLUE_PLATE : 0)) : close ? CLUE_CLOTHES : 0, clock());
    }
  }
  if ((ageT_ -= dt) > 0) return;
  ageT_ = 2;
  if (const int due = cases.age(clock())) s_->eco.fine(due), ++stats.tickets, cue.add(Sfx::Beep, s_->player.pos(), .5f, .8f);  // multa a su nombre, por el coche
}
bool CrimeSystem::minor() const { return wanted.stars() == 1 && worst_ < 13 && !cases.open(s_->hero) && s_->eco.debt < 1200 && provoke <= 0; }
void CrimeSystem::ticket(int officer) {
  if (busted || holds()) return;
  arrest = Arrest::Ticket, arrestT_ = 0, cop_ = officer, step_ = 0, grab = 0;
  Player& P = s_->player;
  const V3 q = s_->crowd.ped[officer].p;
  if (P.car() < 0) P.hold(Anim::Idle, atan2f(q.x - P.p.x, q.z - P.p.z));
  trato(caso("poli.papeles"), s_->dialogo.peaton(officer), "Policía");
}
void CrimeSystem::ticketing(float dt) {  // el agente se acerca, escribe, entrega la multa y se va
  Player& P = s_->player;
  Ped& p = s_->crowd.ped[cop_];
  (void)dt;
  const int pc = P.car();
  const V3 at = pc >= 0 ? s_->cars.door(pc) : P.p + dir(atan2f(p.p.x - P.p.x, p.p.z - P.p.z)) * 1.05f;
  p.scene = pc >= 0 ? s_->cars[pc].p : P.p;
  p.goal = at, p.halt = .3f, p.pace = 1.7f, p.gear = G_NONE;
  if (pc < 0) P.hold(step_ == 2 ? Anim::Use : Anim::Idle, atan2f(p.p.x - P.p.x, p.p.z - P.p.z));
  switch (step_) {
    case 0:
      p.pose = Anim::Idle;
      if (flat(p.p, at) < .5f || arrestT_ > 6) step_ = 1, arrestT_ = 0;
      break;
    case 1:
      p.pose = Anim::Write, p.pace = 0;
      if (arrestT_ > 3.2f) step_ = 2, arrestT_ = 0, s_->crowd.act(cop_, Anim::Give, gestureTime(Anim::Give));
      break;
    case 2:
      p.pose = Anim::Idle, p.pace = 0;
      if (arrestT_ < .75f) break;
      step_ = 3;
      s_->eco.fine(std::clamp(tab_, 40, 400));
      ++stats.tickets;
      trato(caso("poli.multa"), s_->dialogo.peaton(cop_), "Policía");
      break;
    default:
      p.pace = 0;
      if (arrestT_ < 1.6f) break;
      arrest = Arrest::None, tab_ = worst_ = 0, spree = 0, grab = 0;
      wanted.clear(), police.standDown();
      P.release();
  }
}
bool CrimeSystem::canSurrender() const { return wanted.stars() && !holds() && s_->player.state == PState::Foot && police.nearest(s_->player.p, 9) >= 0; }
void CrimeSystem::surrender() {
  if (!canSurrender()) return;
  arrest = Arrest::Surrender, arrestT_ = 0;
  cop_ = police.nearest(s_->player.p, 30);
  s_->player.hold(Anim::HandsUp, s_->player.yaw);
  say("Mateo", "Está bien. Me rindo.");
}
void CrimeSystem::beginArrest(int officer) {
  if (busted || (holds() && arrest != Arrest::Surrender)) return;
  arrest = Arrest::Approach, arrestT_ = 0, cop_ = officer, grab = 1, step_ = 0;
  // Quien se ha entregado ya no es una amenaza: los que lo rodean enfundan, y a esposar se va con las manos libres
  if (officer >= 0) for (Ped& p : s_->crowd.ped) if (p.on && p.role != Role::Civil && p.role != Role::Crew && isGun(p.gear) && flat(p.p, s_->player.p) < 40) p.gear = G_NONE;
  s_->player.hold(Anim::HandsUp, s_->player.yaw);
  for (Bolt& s : fx.shot) s.t = 0;
  trato(caso("poli.detiene"), s_->dialogo.peaton(officer), "Policía");
  cue.add(Sfx::Radio, s_->player.p, .6f);
}
void CrimeSystem::arresting(float dt) {
  if (!holds()) return;
  Crowd& C = s_->crowd;
  Player& P = s_->player;
  arrestT_ += dt;
  if (cop_ < 0 || !police.officer(cop_) || !C.ped[cop_].up()) {
    cop_ = police.nearest(P.p, 40);
    if (cop_ < 0) {
      if (arrestT_ > 5) arrest = Arrest::None, grab = 0, P.release();  // no queda nadie que lo detenga
      return;
    }
  }
  Ped& p = C.ped[cop_];
  if (p.riding()) return;
  if (p.st != PedDo::Agent) p.st = PedDo::Agent;
  p.foe = kNobody, p.hitT = 0;
  if (arrest == Arrest::Ticket) return ticketing(dt);
  if (arrest != Arrest::Surrender && s_->cam.idle() > .5f)  // la camara se pone de lado: se ven las esposas
    s_->cam.yaw = wrap(s_->cam.yaw + wrap(P.yaw + (step_ || arrest == Arrest::Cuff ? 1.15f : 2.3f) - s_->cam.yaw) * fminf(1, dt * 1.8f));
  const V3 f = dir(P.yaw), behind = P.p - f * .64f;
  switch (arrest) {
    case Arrest::Surrender:
      p.goal = P.p, p.halt = 1.4f, p.pace = 4, p.scene = P.p;
      if (flat(p.p, P.p) < 2) beginArrest(cop_);
      else if (arrestT_ > 14) arrest = Arrest::None, P.release();
      break;
    case Arrest::Approach: {  // rodea al jugador hasta quedar a su espalda
      const V3 o = p.p - P.p;
      const float fr = o.x * f.x + o.z * f.z, sd = o.x * f.z - o.z * f.x;
      p.goal = fr > -.1f ? P.p + V3{f.z, 0, -f.x} * (sd >= 0 ? 1.15f : -1.15f) - f * .3f : behind;
      p.halt = fr > -.1f ? .25f : .10f, p.pace = flat(p.p, P.p) > 3 ? 4 : 2.1f;
      p.pose = Anim::Idle, p.scene = P.p;
      if ((flat(p.p, behind) < .3f && arrestT_ > 1.3f) || (arrestT_ > 6 && flat(p.p, P.p) < 1.6f)) arrest = Arrest::Cuff, arrestT_ = 0, step_ = 0;
      break;
    }
    case Arrest::Cuff:
      p.goal = p.p, p.pace = 0, p.scene = P.p, p.pose = Anim::Cuffing, p.gear = G_NONE;
      if (step_ == 0 && arrestT_ > .55f) ++step_, P.hold(Anim::Cuffed, P.yaw), cue.add(Sfx::Cuffs, P.p, 1);
      if (arrestT_ > 2.4f) {
        arrest = Arrest::Taken, arrestT_ = 0;
        ++stats.arrests, police.red.emite(Parte::Detenido, cop_, P.p);
        voz(caso("radio.detenido"), s_->dialogo.peaton(cop_), "Policía", 0, Prio::Policia, Canal::Policial), voz(caso("central.calma"), s_->dialogo.central(), "Central", 2.6f, Prio::Policia, Canal::Policial);
        cue.add(Sfx::Radio, P.p, .7f, .95f);
      }
      break;
    case Arrest::Taken:
      p.pose = Anim::Idle, p.goal = p.p, p.pace = 0;
      if (arrestT_ > 2.8f) busted = true;
      break;
    default: break;
  }
}

// ---- Paso y dibujo --------------------------------------------------------------------------------------
void CrimeSystem::indoors(float dt, const Input& in, bool control) {  // la calle esta parada, pero el tiempo corre
  cue.n = 0, line = who = note = nullptr;
  hitT_ = 0, flash = fmaxf(0, flash - dt * 2);
  s_->player.guard = s_->player.menace = false, s_->player.gear = 0, s_->player.back = 0;
  s_->player.body.hold.reach = 0;
  if (!on) return;
  heist(dt, in, control);
  minutes(dt);
  armory.indoors(dt, in, control);
  s_->player.body.hold.kind = isArm(s_->player.gear) && !s_->player.bag ? 1 : 0;
  if (heist_.alarm == 0 && heist_.since > response(s_->inside()) + 13) stormIn();
  if (busted) return;
  wanted.update(dt, false, s_->where(), 0);
  if (wanted.dropped) cue.add(Sfx::StarDown, s_->player.pos(), .7f);
  if (wanted.escaped) ++stats.escapes, spree = 0, tell("Les has dado esquinazo");
}
void CrimeSystem::update(float dt, const Input& in, bool control) {
  cue.n = 0, line = who = note = nullptr;
  if (!on) return;
  flash = fmaxf(0, flash - dt * 2), provoke = fmaxf(0, provoke - dt), safe_ -= dt, sceneT_ -= dt;
  for (float& a : again_) a = fmaxf(0, a - dt);
  for (float& a : fresh_) a = fmaxf(0, a - dt);
  Player& P = s_->player;
  Crowd& C = s_->crowd;
  for (int i = 0; i < C.nrun; ++i) {  // atropellos
    const Crowd::RunOver& r = C.run[i];
    const Ped& p = C.ped[r.ped];
    fx.burst(p.p + V3{0, .9f, 0}, 7, 4, .38f);
    cue.add(Sfx::Hit, p.p, 1, .8f), cue.add(p.id & 1 ? Sfx::Gasp0 : Sfx::Gasp1, p.p, .7f);
    if (police.officer(r.ped)) commit(Crime::AssaultCop, p.p, r.ped);
    else commit(Crime::RunOver, p.p, r.ped, clampf(r.speed / 9, .7f, 1.6f));
  }
  calls();
  if (late_.on && (late_.t -= dt) <= 0) {  // la central manda patrullas al local
    late_.on = false;
    wanted.commit(Crime::Robbery, late_.at, false, late_.scale), sabe(Crime::Robbery);
    if (late_.scale > 1.5f) wanted.commit(Crime::Robbery, late_.at, false, late_.scale);
    tab_ += (int)((float)kCrime[(int)Crime::Robbery].fine * late_.scale), worst_ = 58;
    ++stats.reported, police.hurry();
    police.red.emite(Parte::Aviso, -1, late_.at), police.walkie(.5f, 1);
  }
  minutes(dt);
  if (P.bag && (P.car() >= 0 || s_->eco.haulT <= 0)) P.bag = false;  // la deja en el coche
  hands();
  for (int i = 0; i < Crowd::kMax; ++i) {  // quien vuelve en si
    const bool down = C.ped[i].on && C.ped[i].st == PedDo::Down && C.ped[i].hp <= 0;
    if (wasDown_[i] && !down && C.ped[i].up()) wakeUp(i);
    wasDown_[i] = down;
  }
  chocaT_ -= dt;
  jack(dt, in), stolen(dt);
  for (Ped& p : C.ped) {  // la policia lleva modelos del catalogo, siempre el mismo cada agente
    if (p.on && p.role != Role::Civil && p.role != Role::Crew && (p.gear == G_PULSE || p.gear == G_BURST)) p.gear = issued(p.gear, p.badge, false);
    p.body.hold.kind = !p.on || !isArm(p.gear) ? 0 : p.gear == kPistola ? 3 : 1;
  }
  playerFight(dt, in, control);
  arsenal.update(dt, in, control && !holds() && !armory.busy());
  armory.update(dt);
  fighters(dt);
  shots(dt);
  cars(dt);
  crew(dt);
  boxes(dt);
  arresting(dt);
  {  // cuanta fuerza toca: antes de que piense ningun agente, y la misma para todos
    const float v = fabsf(P.speed());
    // Huir es correr porque se quiere: el empujon de un golpe o de un disparo no cuenta, o quedarse quieto no serviria para entregarse
    const bool anda = in.held & (1u << A_FORWARD | 1u << A_BACK | 1u << A_LEFT | 1u << A_RIGHT);
    amenaza.tope = s_->edad < 2 ? Fuerza::Contener : Fuerza::Fuego;
    amenaza.update(dt, {wanted.stars(), police.seen(), isGun(gear) && ammo > 0 && P.car() < 0 && P.state == PState::Foot, provoke > 0, P.car() >= 0 ? v > 6 : anda && v > 2.6f});
  }
  police.update(dt);
  if (!holds()) {
    const int pc = P.car();
    const float v = fabsf(P.speed());
    const float defiance = provoke > 0 ? .8f : pc >= 0 && v > 17 ? .6f : pc < 0 && v > 3 && police.nearest(P.p, 12) >= 0 ? .25f : 0;
    const int was = wanted.stars();
    // Las marcas de commit() son de este mismo paso: no se pierden al avanzar el tiempo.
    const bool up = wanted.raised;
    wanted.update(dt, police.seen(), P.pos(), defiance);
    if (up || wanted.raised || wanted.stars() > was) {
      static const char* const N[6] = {"", "La policía quiere hablar contigo", "La policía te persigue", "Más patrullas van hacia ti", "Han llamado a las unidades especiales", "Búsqueda máxima: toda la ciudad te busca"};
      tell(N[wanted.stars()], true);
      stats.best = std::max(stats.best, wanted.stars());
      cue.add(Sfx::StarUp, P.pos(), .8f);
    }
    if (wanted.dropped) {
      cue.add(Sfx::StarDown, P.pos(), .7f);
      if (!wanted.stars()) {
        tab_ = worst_ = 0;
        police.standDown();
        tell(wanted.escaped ? "Les has dado esquinazo" : "La policía ha dejado de buscar");
        stats.escapes += wanted.escaped;
        spree = 0;
      }
    }
  }
  fx.update(dt);
}
void CrimeSystem::draw(WorldView& w, Gfx& g) const {
  if (lock >= 0 && s_->crowd.ped[lock].up()) w.halo(s_->crowd.ped[lock].p + V3{0, 2.15f + .06f * sinF(s_->time * 9), 0}, .5f, 1, HC_RED);  // a quien apunta
  fx.draw(w, s_->time, s_->crowd);
  for (const Helicoptero& h : police.aire) h.draw(w, g, s_->people);
  for (int i = 0; i < Crowd::kMax; ++i)  // cartera, telefono y billetes junto a quien esta aturdido
    if (helpless(i) && i != -1) {
      const V3 q = spilled(i);
      if (len(q - w.eye()) < 30 && g.visible(q, .4f)) g.draw(*w.set("dropped")->lod[0], translate(q) * rotY(s_->crowd.ped[i].yaw + .6f), nullptr, false, nullptr, 0, w.lampBoost(q));
    }
  armory.draw(w, g, false);
  const ObjSet* o = nullptr;
  for (const Box& b : box) {
    if (!b.gear || b.t < 0) continue;
    const float d = len(b.p - w.eye());
    if (d > 70 || !g.visible({b.p.x, b.p.y + .4f, b.p.z}, .8f)) continue;
    if (isArm(b.gear) && (b.fixed || b.t >= 6 || fmodf(b.t, .4f) >= .16f)) {  // el arma, tumbada en el suelo
      if (const Mesh* m = s_->people.weapon(b.gear, d)) g.draw(*m, translate(b.p + V3{0, .06f, 0}) * rotY(b.p.x * 1.7f + b.p.z) * rotX(PI / 2), nullptr, false, nullptr, 0, 40);
      w.halo(b.p + V3{0, .2f, 0}, b.stash >= 0 ? 1.1f : .8f, .28f + .12f * sinF(s_->time * 3), b.stash >= 0 ? HC_WARM : HC_BLUE);
    }
    if (isArm(b.gear)) continue;
    if (!o && !(o = w.set("gearbox"))) return;
    if (!b.fixed && b.t < 6 && fmodf(b.t, .4f) < .16f) continue;  // parpadea antes de irse
    g.draw(*o->lod[0], translate(b.p + V3{0, .12f + .07f * sinF(s_->time * 2.4f), 0}) * rotY(s_->time * 1.1f), nullptr, false, nullptr, 0, 40);
    w.halo(b.p + V3{0, .45f, 0}, 1.5f, .45f + .2f * sinF(s_->time * 3), HC_BLUE);
  }
}
}  // namespace gp4
