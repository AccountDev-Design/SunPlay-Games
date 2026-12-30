#include "game/arsenal/armory.h"
#include <algorithm>
#include <cstring>
#include "game/session.h"
namespace gp4 {
namespace {
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float wrap(float a) { return remainderf(a, 2 * PI); }
V3 dir(float y) { return {sinF(y), 0, cosF(y)}; }
constexpr float kReach = .72f;   // a un brazo de distancia
Look guardLook() {                // siempre el mismo vigilante, de oscuro
  Look l;
  l.body = 8, l.top = 6, l.bottom = 4, l.skin = 5, l.hair = 1, l.shoe = 2, l.height = 1.08f;
  return l;
}
}  // namespace
void Armory::begin(Session* s, CrimeSystem* c) {
  s_ = s, c_ = c, poi_ = -1;
  for (int i = 0; i < s->world->npoi && poi_ < 0; ++i) if (!strcmp(s->poiType(i), "armeria")) poi_ = i;
}
void Armory::reset() {
  if (busy()) s_->cam.forced = false;
  scene_ = Scene::Calm, staffed_ = false, clerk_ = guard_ = ped_ = -1;
  t_ = cool_ = hitT_ = aimT_ = clerkT_ = showT_ = 0, combo_ = 0;
}
float Armory::clock() const { return c_->clock(); }
bool Armory::refuses() const { return clock() < memo.grudge[s_->hero & 1]; }
V3 Armory::door(V3* out) const {
  const WPoi& q = s_->poi(poi_);
  *out = dir(q.yaw) * -1;
  return {q.x, q.y, q.z};
}

// ---- Trato normal ------------------------------------------------------------------------------------------
bool Armory::serve(int id) {
  Arsenal& A = c_->arsenal;
  if (busy() || closed() || refuses() || !isArm(id) || arm(id).from != From::Shop || A.bag.find(id) >= 0 || A.bag.count() == Bag::kSlots || !s_->eco.pay(arm(id).price)) return false;
  A.give(id, packOf(id));
  s_->player.act(Anim::Pay);
  if (clerk_ >= 0) s_->room[clerk_].body.restart(Anim::Give), s_->room[clerk_].anim = (int8_t)Anim::Give, clerkT_ = gestureTime(Anim::Give);
  ++stats.sold;
  return true;
}
void Armory::refuse() {
  static const char* const L[3] = {"Tú otra vez no.", "No tengo nada que hablar contigo.", "Me acuerdo de ti. Aléjate."};
  if (clerkT_ > 0) return;
  if (clerk_ >= 0) s_->room[clerk_].body.restart(Anim::Point), s_->room[clerk_].anim = (int8_t)Anim::Point, clerkT_ = gestureTime(Anim::Point) + .6f;
  c_->say("Armería", L[stats.refused++ % 3]);
}
void Armory::rattle() {
  if (s_->player.busy()) return;
  s_->player.act(Anim::Use);
  c_->cue.add(Sfx::CarDoor, s_->player.p, .35f, .7f, 15);
}
void Armory::display(int id) {
  show_ = id, showT_ = .1f;
  const Collision::Room& R = s_->col.room;
  if (!R.d || clerk_ < 0) return;
  V3 c = s_->room[clerk_].p;
  for (uint32_t i = 0; i < R.d->nspot; ++i) if (R.spot[i].use == USE_COUNTER) c = (c + V3{R.spot[i].x, 0, R.spot[i].z}) * .5f;
  eye_ = {c.x, 1.36f, c.z};
  s_->cam.forced = true;
  s_->cam.manual = Camera{eye_ + V3{-.02f, .20f, 1.62f}, eye_ + V3{-.60f, -.06f, 0}, 50, .1f, 60};
}

// ---- Incidente -----------------------------------------------------------------------------------------------
void Armory::report(Crime k, float scale) {  // la alarma del local: no hace falta que nadie llame
  if (!c_->on) return;
  V3 out;
  const V3 at = door(&out);
  const int was = c_->wanted.stars();
  c_->wanted.commit(k, at, false, scale), c_->sabe(k);
  // El local tiene camara: queda un expediente con la ropa que llevaba, como en cualquier otro
  if (k >= Crime::Theft) c_->cases.report(k, at.x, at.z, -1, c_->appearance(), CLUE_CLOTHES | CLUE_CAMERA, clock(), fminf(scale, 1));
  c_->tab_ += (int)((float)kCrime[(int)k].fine * scale), c_->worst_ = std::max(c_->worst_, (int)kCrime[(int)k].heat);
  ++c_->stats.crimes, ++c_->stats.count[(int)k], ++c_->stats.reported, ++c_->spree;
  if (c_->wanted.stars() > was) c_->cue.add(Sfx::StarUp, s_->player.p, .8f);
}
void Armory::alarm() {
  memo.grudge[s_->hero & 1] = fmaxf(memo.grudge[s_->hero & 1], clock() + kUpset);
  if (busy()) return;
  next(Scene::Alarm);
  c_->cue.add(Sfx::Whistle, s_->player.p, .8f), c_->cue.add(Sfx::Beep, s_->player.p, .7f, .7f);
  for (int i = 0; i < s_->nroom; ++i)
    if (i != clerk_ && i != guard_ && !s_->room[i].sit) s_->room[i].anim = (int8_t)Anim::Cower;
  s_->player.stand();
}
void Armory::hit(float dmg) {
  Session::RoomPed& q = s_->room[clerk_];
  const V3 at = q.p + V3{0, 1.25f, 0};
  c_->fx.burst(at, 6, 3.2f, .34f), c_->cue.add(Sfx::Hit, at, .9f, 1, 30), c_->cue.add(q.folk & 1 ? Sfx::Gasp0 : Sfx::Gasp1, at, .6f, 1, 30);
  if (hp_ <= 0) return;
  hp_ -= dmg;
  report(Crime::Assault, 1);
  if (q.folk >= 0) s_->crowd.folk.remember(q.folk, Memory::Hurt, s_->weather.day());
  if (hp_ > 0) q.body.restart(Anim::Hurt), q.anim = (int8_t)Anim::Hurt, clerkT_ = .4f;
  else {  // fuera de combate: se sienta detras del mostrador viendo las estrellas
    q.body.restart(Anim::Fall), q.anim = (int8_t)Anim::Fall, clerkT_ = 0;
    c_->fx.burst(at, 9, 4.2f, .42f);
    ++stats.knocked, ++memo.incidents, ++c_->stats.knocked;
    memo.closed = clock() + kClosed * fminf((float)memo.incidents, 3);
    memo.grudge[s_->hero & 1] = memo.closed + kGrudge;
    report(Crime::KnockOut, 2.6f);
  }
  alarm();
}
void Armory::attack(float dt, const Input& in, bool control) {
  Player& P = s_->player;
  cool_ -= dt;
  Session::RoomPed& q = s_->room[clerk_];
  const V3 d = q.p - P.p;
  const float to = atan2f(d.x, d.z), n = flat(q.p, P.p), cam = s_->cam.yaw;
  const bool can = control && P.state == PState::Foot && P.ground && scene_ <= Scene::Alarm && !s_->moving();
  const bool gun = isGun(c_->gear) && c_->ammo > 0;
  P.guard = can && in.on(A_BLOCK) && !P.busy();
  if (P.guard || (gun && P.acting() == Anim::Aim)) P.gear = c_->gear;
  // Apuntar tambien cuenta: levanta las manos y enseguida salta la alarma
  const bool threat = P.guard && gun && fabsf(wrap(to - cam)) < .4f && hp_ > 0;
  aimT_ = threat ? aimT_ + dt : 0;
  if (threat && clerkT_ <= .1f) q.anim = (int8_t)Anim::HandsUp, clerkT_ = .3f;
  if (aimT_ > 1.3f && !busy()) report(Crime::Disorder, 1), alarm();
  if (hitT_ > 0 && (hitT_ -= dt) <= 0 && flat(q.p, P.p) < 2.5f && fabsf(wrap(to - P.yaw)) < .9f) hit(dmg_);
  if (!can || cool_ > 0 || !in.hit(A_ATTACK)) return;
  if (gun) {
    P.gear = c_->gear;
    P.strike(Anim::Aim, .16f, cam, 0);
    P.body.hold.kick = 1;
    --c_->ammo, c_->arsenal.fired();
    cool_ = isArm(c_->gear) ? fmaxf(arm(c_->gear).gap, .3f) : .4f;
    c_->cue.add(Sfx::Pulse, P.p, .8f, 1, 40);
    report(Crime::Shots, 1);
    if (fabsf(wrap(to - cam)) < .35f) hit(isArm(c_->gear) ? (float)arm(c_->gear).dmg * fmaxf(1, (float)arm(c_->gear).shots * .7f) : 20);
    alarm();
    return;
  }
  const float yaw = n < 3 && fabsf(wrap(to - cam)) < 1.4f ? to : P.speed() > .5f ? P.yaw : cam;
  const Anim a = c_->gear ? Anim::Swing : combo_ & 1 ? Anim::PunchL : Anim::PunchR;
  P.strike(a, a == Anim::Swing ? .38f : .29f, yaw, .6f);
  hitT_ = .14f, dmg_ = c_->gear ? 26.f : 15.f, cool_ = .32f, ++combo_;
  c_->cue.add(Sfx::Punch, P.p, .6f);
}
bool Armory::go(int who, V3 to, float speed, float dt) {
  Session::RoomPed& q = s_->room[who];
  const V3 d = to - q.p;
  const float n = sqrtf(d.x * d.x + d.z * d.z);
  if (n < .08f) return true;
  q.anim = (int8_t)Anim::Move, q.pace = speed;
  q.p = q.p + V3{d.x, 0, d.z} * (fminf(n, speed * dt) / n);
  s_->col.push(q.p, .22f, 1.7f);
  q.yaw = wrap(q.yaw + clampf(wrap(atan2f(d.x, d.z) - q.yaw), -dt * 9, dt * 9));
  return false;
}
void Armory::staff() {
  const Collision::Room& R = s_->col.room;
  clerk_ = guard_ = -1;
  for (uint32_t i = 0; i < R.d->nspot; ++i) {
    const InteriorSpot& p = R.spot[i];
    if (p.use != USE_CLERK && !(p.use == USE_PATRON && p.arg == 2)) continue;
    for (int k = 0; k < s_->nroom; ++k)
      if (flat(s_->room[k].p, {p.x, 0, p.z}) < .05f) (p.use == USE_CLERK ? clerk_ : guard_) = k;
  }
  if (guard_ >= 0) s_->room[guard_].look = guardLook(), s_->room[guard_].folk = -1;
  hp_ = 40, staffed_ = clerk_ >= 0;
}
// Camara de la escena: desde el rincon con mas sitio
void Armory::film(V3 eye, V3 at) {
  s_->cam.forced = true;
  s_->cam.manual = Camera{eye, at, 56, .1f, 400};
}
bool Armory::indoors(float dt, const Input& in, bool control) {
  if (!here(s_->inside()) || !s_->col.room.d) {
    if (scene_ != Scene::Calm && scene_ < Scene::Leave) reset();
    return staffed_ = false;
  }
  if (!staffed_) staff();
  if (!staffed_) return false;
  showT_ -= dt, t_ += dt;
  Player& P = s_->player;
  if (clerkT_ > 0 && (clerkT_ -= dt) <= 0) s_->room[clerk_].anim = hp_ <= 0 ? (int8_t)Anim::Fall : busy() ? (int8_t)Anim::Cower : (int8_t)-1;
  if (guard_ >= 0) s_->room[guard_].pace = 0;
  attack(dt, in, control);
  c_->fx.update(dt);
  if (!busy() || guard_ < 0) return false;
  Session::RoomPed& g = s_->room[guard_];
  const float exit = s_->col.room.d->d / 2 - .95f;
  switch (scene_) {
    case Scene::Alarm: {  // viene; mientras tanto el jugador puede marcharse por su pie
      g.anim = (int8_t)Anim::Idle;
      if (t_ > .35f) go(guard_, P.p, 4.4f, dt);
      if ((flat(g.p, P.p) > 1.05f && t_ < 5) || P.state != PState::Foot || s_->moving()) break;
      angle_ = atan2f(g.p.x - P.p.x, g.p.z - P.p.z);
      P.hold(Anim::Stumble, PI);
      g.body.restart(Anim::Push), g.anim = (int8_t)Anim::Push;
      c_->cue.add(Sfx::Block, P.p, .7f);
      // Dos rincones junto a la puerta; el que vea mejor la escena
      const float x = s_->col.room.d->w / 2 - .5f;
      const V3 a{x, 1.95f, exit + .3f}, b{-x, 1.95f, exit + .3f}, h = P.p + V3{0, 1.1f, 0};
      eye_ = s_->col.ray(h, a, .1f) >= s_->col.ray(h, b, .1f) ? a : b;
      next(Scene::Grab);
      break;
    }
    case Scene::Grab: {  // lo agarra y se coloca del lado de dentro
      angle_ += clampf(wrap(PI - angle_), -dt * 7, dt * 7);
      g.p = P.p + dir(angle_) * kReach, g.yaw = wrap(angle_ + PI);
      if (fabsf(wrap(PI - angle_)) < .05f && t_ > .4f) next(Scene::Push);
      break;
    }
    case Scene::Push: {  // a empellones hacia la puerta, de espaldas
      const V3 to{0, 0, fabsf(P.p.x) > .5f ? fminf(P.p.z + .7f, exit) : exit};
      V3 d{to.x - P.p.x, 0, to.z - P.p.z};
      const float n = len(d), v = 1.5f + 1.1f * fmaxf(0, sinF(t_ * 7.5f));
      if (n > .02f) P.p = P.p + d * (fminf(n, v * dt) / n);
      s_->col.push(P.p, .26f, 1.7f);
      g.p = P.p + V3{0, 0, -kReach}, g.yaw = 0;
      if (exit - P.p.z < .12f || t_ > 5) {
        g.body.restart(Anim::Shove), g.anim = (int8_t)Anim::Shove;
        next(Scene::Shove);
      }
      break;
    }
    case Scene::Shove:
      if (t_ > .22f) P.p.z = fminf(P.p.z + 2.4f * dt, exit + .55f);
      if (t_ < .30f) break;
      c_->cue.add(Sfx::Punch, P.p, .7f, .8f);
      ++stats.thrown;
      s_->go(Session::Go::Leave, -1);
      next(Scene::Leave);
      break;
    default: break;
  }
  if (scene_ > Scene::Alarm) film(eye_, (P.p + g.p) * .5f + V3{0, 1.f, 0});
  return true;
}
void Armory::update(float dt) {
  staffed_ = false;
  if (scene_ == Scene::Calm) return;
  if (scene_ < Scene::Leave) return reset();  // se ha ido por su pie
  Player& P = s_->player;
  t_ += dt;
  V3 out;
  const V3 at = door(&out);
  switch (scene_) {
    case Scene::Leave: {  // aparece en el umbral, de espaldas a la calle, y el vigilante detras
      s_->doors.use(poi_, 2.6f);
      P.p = at + out * .55f, P.yaw = s_->poi(poi_).yaw;
      GroundHit g;
      if (s_->col.ground(P.p.x, P.p.z, at.y + 1.5f, g)) P.p.y = g.y;
      P.body.settle(), P.hold(Anim::Stumble, P.yaw);
      ped_ = s_->crowd.script(guardLook(), at - out * .25f, wrap(P.yaw + PI));
      if (ped_ >= 0) s_->crowd.act(ped_, Anim::Shove, 1);
      const V3 side{out.z, 0, -out.x}, h = at + out * 2.4f + V3{0, 1, 0};
      float best = -1;
      for (float s : {1.f, -1.f}) {
        const V3 e = at + out * 4.4f + side * (s * 3.1f) + V3{0, .95f, 0};
        if (const float k = s_->col.ray(h, e, .2f); k > best) best = k, eye_ = lerp(h, e, fminf(1, k * .95f));
      }
      if (s_->col.ground(eye_.x, eye_.z, eye_.y + 1, g)) eye_.y = fmaxf(eye_.y, g.y + .5f);
      next(Scene::Street);
      break;
    }
    case Scene::Street: {
      P.p = P.p + out * (fmaxf(.6f, 3.2f - t_ * 2.6f) * dt);
      s_->col.push(P.p, .28f, 1.7f);
      if (t_ < .85f) break;
      P.release(), P.knock(out * 1.7f);
      c_->cue.add(Sfx::Hit, P.p, .5f, .7f, 30);
      if (ped_ >= 0) s_->crowd.act(ped_, Anim::Point, gestureTime(Anim::Point));
      next(Scene::Lying);
      break;
    }
    default:
      if (t_ > 1.7f && ped_ >= 0) {  // vuelve adentro por la puerta
        Ped& q = s_->crowd.ped[ped_];
        s_->crowd.dismiss(ped_);
        q.st = PedDo::Through, q.ride = (int16_t)poi_, q.haste = false, q.t = 0, ped_ = -1;
      }
      if (t_ < 2.3f && P.state == PState::Down) break;
      s_->cam.reset(P.target());
      return reset();
  }
  film(eye_, P.p + V3{0, P.state == PState::Down ? .55f : .95f, 0});
}
void Armory::draw(WorldView& w, Gfx& g, bool in) const {
  if (poi_ < 0) return;
  if (in) {
    if (!staffed_) return;
    c_->fx.draw(w, s_->time, s_->crowd);
    if (showT_ <= 0 || !isArm(show_)) return;
    const float mid = armReach(arm(show_)) * .28f;
    if (const Mesh* m = s_->people.weapon(show_)) g.draw(*m, translate(eye_ + V3{0, .03f * sinF(s_->time * 1.6f), 0}) * rotY(.35f * sinF(s_->time * .7f)) * translate({-mid, -.06f, 0}), nullptr, false, nullptr, 0, 50);
    return;
  }
  V3 out;
  const V3 p = door(&out);
  if (!closed() || busy() || len(p - w.eye()) > 90 || !g.visible(p + V3{0, 1.3f, 0}, 1.6f)) return;
  if (const ObjSet* o = w.set("persiana")) g.draw(*o->lod[0], translate(p - out * 1.12f) * rotY(atan2f(out.x, out.z)), nullptr, false, nullptr, 0, w.lampBoost(p));
}
}  // namespace gp4
