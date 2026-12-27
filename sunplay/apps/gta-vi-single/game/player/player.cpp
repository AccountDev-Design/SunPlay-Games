#include "game/player/player.h"
namespace gp4 {
static float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
void Player::place(V3 q, float y) {
  state = PState::Foot;
  p = q, yaw = y, v = {}, vy_ = 0, car_ = -1, ground = true;
  GroundHit g;
  if (c_->ground(p.x, p.z, p.y + 2, g)) p.y = g.y;
  body = Body{};
  gestT_ = 0;
  jack_ = door_ = guard = false;
}
V3 Player::pos() const {
  const int c = car();
  return c >= 0 ? (*v_)[c].p : p;
}
float Player::heading() const {
  const int c = car();
  return c >= 0 ? (*v_)[c].yaw : yaw;
}
float Player::speed() const {
  const int c = car();
  return c >= 0 ? (*v_)[c].speed() : sqrtf(v.x * v.x + v.z * v.z);
}
bool Player::tryEnter() {
  stuck = 0;
  if (state != PState::Foot || !ground) return false;
  int i = v_->nearest(p, 2.4f);
  if (i >= 0 && ((*v_)[i].mode == CarMode::Rail || (*v_)[i].driver || (*v_)[i].speed() > 2)) return false;
  if (i < 0) i = v_->takeParked(p, 3.2f);
  if (i < 0) return false;
  car_ = i;
  jack_ = door_ = false;
  Vehicle& c = (*v_)[i];
  if (c.mode == CarMode::Parked || c.mode == CarMode::Loose) c.mode = CarMode::Loose;
  c.v = {}, c.brake = 1;
  state = PState::Enter;
  t_ = 0;
  a_ = p, ya_ = yaw;
  b_ = v_->door(i);
  body.set(Anim::Move);
  return true;
}
void Player::tryJack(int i) {
  stuck = 0;
  car_ = i;
  state = PState::Enter;
  jack_ = true, door_ = false;
  t_ = 0;
  a_ = p, ya_ = yaw;
  b_ = v_->door(i);
  body.set(Anim::Move);
}
void Player::strike(Anim a, float time, float to, float lunge) {
  yaw = to;
  v = V3{sinF(to), 0, cosF(to)} * lunge;
  gest_ = a, gestT_ = time;
  body.restart(a);
}
void Player::hurt(float dmg, V3 push) {
  health = fmaxf(5, health - dmg);
  if (state != PState::Foot) return;
  v = push;
  gest_ = Anim::Hurt, gestT_ = .24f;
  body.restart(Anim::Hurt);
}
void Player::hold(Anim a, float to) {
  if (state != PState::Held) t_ = 0;
  state = PState::Held;
  gestT_ = 0, guard = false, v = {};
  holdYaw_ = to;
  body.set(a);
}
void Player::release() {
  if (state == PState::Held) state = PState::Foot;
}
bool Player::tryExit() {
  if (state != PState::Drive) return false;
  Vehicle& c = (*v_)[car_];
  if (fabsf(c.speed()) > 3) return false;  // primero frenar
  // Por su puerta; si esta tapada, por el otro lado, por detras o por delante.
  const CarDims& d = Vehicles::dims(c.kind);
  V3 q[4] = {v_->door(car_), v_->door(car_) - c.side() * (d.width + 1.f), c.p - c.fwd() * (d.length / 2 + .6f), c.p + c.fwd() * (d.length / 2 + .6f)};
  int k = 0;
  for (; k < 4; ++k) {
    V3 t = q[k];
    t.y = c.p.y;
    if (!c_->push(t, .28f, 1.7f) && !c_->water(t.x, t.z, t.y) && v_->clearSpot(t, -1.2f, car_)) break;
  }
  if (k == 4) return false;
  state = PState::Exit;
  t_ = 0;
  b_ = q[k];
  GroundHit g;
  if (c_->ground(b_.x, b_.z, c.p.y + 1.2f, g)) b_.y = g.y;
  yb_ = c.yaw;
  c.throttle = c.steer = 0, c.brake = 1, c.horn = false;
  return true;
}
void Player::ejectAt(V3 q, float y) {
  if (car_ >= 0 && (*v_)[car_].mode == CarMode::Player) (*v_)[car_].mode = CarMode::Loose, (*v_)[car_].brake = 1, (*v_)[car_].throttle = 0;
  place(q, y);
}
void Player::sit(V3 q, float y) {
  state = PState::Seat;
  a_ = p;
  p = q, yaw = y, v = {};
  body.set(Anim::Sit);
}
void Player::stand() {
  if (state != PState::Seat) return;
  state = PState::Foot;
  p = a_;
}
void Player::knock(V3 q) {
  if (state != PState::Foot) return;
  state = PState::Down;
  t_ = 0;
  v = q;
  vy_ = 2.2f;
  yaw = atan2f(-q.x, -q.z);
  body.set(Anim::Fall);
}

void Player::foot(float dt, const Input& in, float camYaw, bool control) {
  float mx = 0, mz = 0;
  if (control && gestT_ <= 0) {
    mz = (in.on(A_FORWARD) ? 1.f : 0.f) - (in.on(A_BACK) ? 1.f : 0.f);
    mx = (in.on(A_LEFT) ? 1.f : 0.f) - (in.on(A_RIGHT) ? 1.f : 0.f);
  }
  const float ml = sqrtf(mx * mx + mz * mz);
  const float top = guard ? 1.5f : in.on(A_RUN) ? 5.4f : 1.75f;
  V3 want;
  if (ml > .01f) {
    const float a = camYaw + atan2f(mx, mz);
    want = V3{sinF(a), 0, cosF(a)} * top;
    if (!guard) yaw = wrap(yaw + wrap(a - yaw) * fminf(1, dt * (ground ? 12 : 3)));
  }
  if (guard) yaw = wrap(yaw + wrap(camYaw - yaw) * fminf(1, dt * 12));  // en guardia mira al frente de la camara
  const float acc = ground ? (ml > .01f ? 14.f : 18.f) : 3.f;
  V3 d = want - v;
  d.y = 0;
  const float l = len(d);
  if (l > 1e-4f) v = v + d * fminf(1, acc * dt / l);
  if (control && ground && in.hit(A_JUMP) && gestT_ <= 0) {
    vy_ = 4.5f;
    ground = false;
    air_ = 0;
    body.set(Anim::Jump);
  }
  const V3 old = p;
  p.x += v.x * dt, p.z += v.z * dt;
  V3 n;
  if (c_->push(p, .28f, 1.75f, &n)) {
    const float k = v.x * n.x + v.z * n.z;
    if (k < 0) v = v - n * k;
  }
  // Los vehiculos tambien estorban
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = (*v_)[i];
    if (c.mode == CarMode::None || fabsf(c.p.y - p.y) > 2.2f) continue;
    const CarDims& D = Vehicles::dims(c.kind);
    V3 at;
    float dep;
    const float dx = c.p.x - p.x, dz = c.p.z - p.z;
    if (dx * dx + dz * dz > 60 || !obbHit(p, 0, .5f, .5f, c.p, c.yaw, D.length, D.width, n, dep, at)) continue;
    const float rel = (c.v.x - v.x) * n.x + (c.v.z - v.z) * n.z;
    if (rel > 4) {
      health = fmaxf(5, health - rel * 2.4f);
      knock(V3{c.v.x, 0, c.v.z} * .75f + n * 1.5f);
      return;
    }
    p = p + n * dep;
  }
  v_->pushParked(p, .25f, &v);
  GroundHit g;
  const bool has = c_->ground(p.x, p.z, p.y + .55f, g);
  if (!has || (ground && g.n.y < .62f && g.y > old.y + .02f) || (g.mat == GM_WATER && !c_->room.d) || c_->water(p.x, p.z, p.y - .4f)) {
    p.x = old.x, p.z = old.z;  // sin suelo, demasiado empinado o agua profunda
    v = {};
    if (!c_->ground(p.x, p.z, p.y + .6f, g)) return;
  }
  if (ground) {
    if (p.y - g.y > .55f) ground = false, vy_ = 0, air_ = 0;
    else p.y += clampf(g.y - p.y, -dt * 7, dt * 7), mat = g.mat;
  }
  if (!ground) {
    air_ += dt;
    vy_ -= 11 * dt;
    p.y += vy_ * dt;
    if (p.y <= g.y) {
      p.y = g.y;
      ground = true;
      if (vy_ < -9) health = fmaxf(5, health + (vy_ + 9) * 6);
      stepped = true;
    }
  }
  const float sp = sqrtf(v.x * v.x + v.z * v.z);
  if (gestT_ > 0) {
    gestT_ -= dt;
    body.set(gest_);
  } else if (!ground && (air_ > .12f || body.anim == Anim::Jump))
    body.set(Anim::Jump);
  else
    body.set(sp > .15f ? Anim::Move : guard ? (gear >= G_PULSE ? Anim::Aim : Anim::Guard) : Anim::Idle);
  const float ph = body.phase;
  body.update(dt, sp);
  if (body.anim == Anim::Move && sinF(ph) * sinF(body.phase) < 0) stepped = true;
}

void Player::drive(float dt, const Input& in, bool control) {
  Vehicle& c = (*v_)[car_];
  float th = 0, st = 0;
  if (control) {
    th = (in.on(A_FORWARD) ? 1.f : 0.f) - (in.on(A_BACK) ? 1.f : 0.f);
    st = (in.on(A_LEFT) ? 1.f : 0.f) - (in.on(A_RIGHT) ? 1.f : 0.f);
  }
  // El teclado es todo o nada: mandos progresivos para que el coche no de tirones.
  c.throttle += clampf(th - c.throttle, -dt * 5, dt * (th * c.throttle < 0 ? 9 : 3.2f));
  const float rate = st == 0 ? 5.5f : st * c.steer < 0 ? 7.f : 2.9f;
  c.steer += clampf(st - c.steer, -dt * rate, dt * rate);
  c.handbrake = control && in.on(A_BRAKE);
  c.brake = control ? 0 : 1;
  c.horn = control && in.on(A_HORN);
  const float sp = c.speed();
  if (th * sp < -.5f) c.brake = fmaxf(c.brake, .6f);
  c.lights = (uint8_t)((c.lights & ~(CL_BRAKE | CL_REVERSE)) | (c.brake > .1f || c.handbrake ? CL_BRAKE : 0) | (sp < -.5f ? CL_REVERSE : 0));
  if (control && in.hit(A_LIGHTS)) c.lights ^= CL_HEAD;
  if (control && in.on(A_LIGHTS) && (c.kind == CarKind::Police || c.kind == CarKind::Ambulance) && in.hit(A_HORN)) c.lights ^= CL_SIREN;
  // Atascado: acelera y no consigue alejarse unos metros, aunque vaya y venga
  if (const V3 m = c.p - stuckAt_; m.x * m.x + m.z * m.z > 16) stuck = 0, stuckAt_ = c.p;
  else if (th != 0 && c.health >= 1 && c.fuel > 0) stuck += dt;
  if (c.fuel > 0 && !c.dead()) c.fuel = fmaxf(0, c.fuel - dt * (.00016f + fabsf(sp) * .000032f * (1 + fabsf(c.throttle))));
  if (c.impact > 3) {
    const float k = c.impact - 3;
    c.health = fmaxf(0, c.health - k * 2.6f * v_->harm * v_->ease);
    if (c.impact > 9) health = fmaxf(5, health - (c.impact - 9) * 1.6f);
    carImpact = c.impact;
  }
  c.impact = 0;
  body.set(c.kind == CarKind::Moto ? Anim::Ride : Anim::Drive);
  body.update(dt, 0, c.kind == CarKind::Moto ? c.lean : c.steer);
  p = c.p;
  yaw = c.yaw;
}

void Player::update(float dt, const Input& in, float camYaw, bool control) {
  stepped = false;
  carImpact = 0;
  t_ += dt;
  if (health < 100 && state != PState::Down) health = fminf(100, health + dt * .8f);
  switch (state) {
    case PState::Foot: foot(dt, in, camYaw, control); break;
    case PState::Drive: drive(dt, in, control); break;
    case PState::Seat:
      body.set(Anim::Sit);
      body.update(dt, 0);
      if (control && (in.on(A_FORWARD) || in.on(A_BACK) || in.on(A_LEFT) || in.on(A_RIGHT) || in.hit(A_USE))) stand();
      break;
    case PState::Held: {
      yaw = wrap(yaw + wrap(holdYaw_ - yaw) * fminf(1, dt * 6));
      GroundHit g;
      if (c_->ground(p.x, p.z, p.y + .8f, g)) p.y += clampf(g.y - p.y, -dt * 7, dt * 7);
      body.update(dt, 0);
      break;
    }
    case PState::Ride:
      p = (*v_)[car_].p;
      body.set(Anim::Sit);
      body.update(dt, 0);
      break;
    case PState::Down: {
      v = v * (1 - fminf(1, dt * 2.2f));
      const V3 old = p;
      p.x += v.x * dt, p.z += v.z * dt;
      c_->push(p, .3f, .8f);
      GroundHit g;
      if (c_->ground(p.x, p.z, p.y + .8f, g)) {
        vy_ -= 11 * dt;
        p.y = fmaxf(g.y, p.y + vy_ * dt);
        if (p.y <= g.y) vy_ = 0;
      } else
        p = old;
      if (t_ > 2.1f && body.anim == Anim::Fall) body.set(Anim::Rise);
      if (t_ > 3.1f) state = PState::Foot, ground = true, vy_ = 0, v = {};
      body.update(dt, 0);
      break;
    }
    case PState::Enter: {
      Vehicle& c = (*v_)[car_];
      b_ = v_->door(car_);
      b_.y = c.p.y;
      const float walk = clampf(len(V3{b_.x - a_.x, 0, b_.z - a_.z}) / 2.6f, .15f, 1.2f);
      if (t_ < walk) {  // camina hasta la puerta
        const float k = t_ / walk;
        p = lerp(a_, b_, k);
        const float to = atan2f(b_.x - a_.x, b_.z - a_.z);
        yaw = wrap(yaw + wrap(to - yaw) * fminf(1, dt * 12));
        body.set(Anim::Move);
        body.update(dt, 2.4f);
      } else if (t_ < walk + .35f) {  // abre
        p = b_;
        const V3 in2 = c.p - b_;
        const float to = atan2f(in2.x, in2.z);
        yaw = wrap(yaw + wrap(to - yaw) * fminf(1, dt * 14));
        if (jack_) {  // tira de la puerta y del conductor hasta que se resuelva
          t_ = walk + .001f;
          if (!door_ || body.t > .85f) body.restart(Anim::Pull);
          door_ = true;
        } else if (!door_)
          body.set(Anim::Use);
        else
          t_ = fmaxf(t_, walk + .30f);
        body.update(dt, 0);
      } else if (t_ < walk + .8f) {  // se sienta
        const float k = smooth(0, 1, (t_ - walk - .35f) / .45f);
        p = lerp(b_, v_->seat(car_), k);
        yaw = wrap(yaw + wrap(c.yaw - yaw) * fminf(1, dt * 10));
        body.set(c.kind == CarKind::Moto ? Anim::Ride : Anim::Drive);
        body.update(dt, 0);
      } else {
        state = PState::Drive;
        c.mode = CarMode::Player;
        c.brake = 0;
        c.still = 0;
        door_ = false;
      }
      break;
    }
    case PState::Exit: {
      Vehicle& c = (*v_)[car_];
      const float k = smooth(0, 1, t_ / .55f);
      p = lerp(v_->seat(car_), b_, k);
      yaw = yb_;
      body.set(k > .6f ? Anim::Idle : c.kind == CarKind::Moto ? Anim::Ride : Anim::Drive);
      body.update(dt, 0);
      if (t_ > .55f) {
        c.mode = CarMode::Loose;
        c.brake = 1;
        c.lights &= (uint8_t)~(CL_BRAKE | CL_REVERSE);
        const V3 q = b_;
        const float y = yb_;
        const Body keep = body;
        place(q, y);
        body = keep;
      }
      break;
    }
  }
}
CameraRig::Target Player::target() const {
  CameraRig::Target t;
  const int c = car();
  if (c >= 0) {
    const Vehicle& k = (*v_)[c];
    const CarDims& d = Vehicles::dims(k.kind);
    t.p = k.p;
    t.yaw = k.yaw;
    t.speed = k.speed();
    t.vehicle = true;
    t.height = fminf(d.height, 2.2f) * .86f + .12f;
    t.dist = 2.3f + d.length * .86f;
    return t;
  }
  t.p = p, t.yaw = yaw, t.speed = 0;
  if (state == PState::Seat) t.height = 1.15f;
  if (state == PState::Down) t.height = .8f;
  if (c_->room.d) t.dist = 2.7f;
  return t;
}
void Player::draw(Gfx& g, WorldView& w, People& q) const {
  if (state == PState::Ride) return;
  const int c = car();
  M4 m;
  if (c >= 0 || (state == PState::Enter && body.anim != Anim::Move && body.anim != Anim::Use)) {
    M4 s;
    v_->seat(car_, &s);
    if (state == PState::Drive) m = s;
    else m = translate(p) * rotY(yaw);
  } else
    m = translate(p) * rotY(yaw);
  const uint8_t hand = body.anim == Anim::Cuffed ? (uint8_t)G_CUFFS : state == PState::Foot || state == PState::Down ? gear : (uint8_t)0;
  q.draw(g, w, look, body.cur, m, w.lampBoost(p), state != PState::Drive, hand, &face);
}
}  // namespace gp4
