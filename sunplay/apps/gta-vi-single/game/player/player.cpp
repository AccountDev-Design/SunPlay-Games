#include "game/player/player.h"
#include "game/hvde/npc_bridge.h"
namespace gp4 {
static float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
void Player::place(V3 q, float y) {
  state = PState::Foot;
  p = q, yaw = y, v = {}, vy_ = 0, car_ = -1, ground = true, caido = -1, pideCaer = false;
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
  Vehicle& c = (*v_)[i];
  if (c.libre && c.postura != Postura::Ruedas) {  // volcado: antes hay que ponerlo en pie, empujando
    if (c.ayuda > 0 || !v_->enderezar(i)) return true;
    const V3 o = c.centro();
    strike(Anim::Push, 1.5f, atan2f(o.x - p.x, o.z - p.z), 0);
    return true;
  }
  car_ = i;
  jack_ = door_ = guest_ = false;
  if (c.mode == CarMode::Parked || c.mode == CarMode::Loose) c.mode = CarMode::Loose;
  c.v = {}, c.brake = 1;
  approach(i);
  return true;
}
void Player::tryJack(int i) {
  stuck = 0;
  car_ = i;
  jack_ = true, door_ = guest_ = false;
  approach(i);
}
void Player::ride(int i, int seat) {
  if (state != PState::Foot) return;
  car_ = i, jack_ = door_ = false, guest_ = true;
  approach(i);
  side_ = (uint8_t)seat;
}
bool Player::getOut() {
  if (state != PState::Ride) return false;
  state = PState::Exit, t_ = 0, fast_ = hurry;
  return true;
}
bool Player::stoop(V3 at) {
  if (state != PState::Foot || !ground || gestT_ > 0) return false;
  state = PState::Stoop, step_ = 0, t_ = 0, b_ = at;
  guard = false, v = {};
  return true;
}
void Player::pass(V3 a, V3 b, float y, bool in) {
  a_ = a, b_ = b, yb_ = y, in_ = in;
  state = PState::Pass, step_ = in ? 0 : 2, t_ = 0;
  gestT_ = 0, guard = false, v = {};
  if (!in) p = a, yaw = y, body.settle();
}
bool Player::roomAt(int i, int seat, V3* at) const {
  const Vehicle& c = (*v_)[i];
  const Cabin s = cabin(c, seat);
  V3 q = c.frame().point({s.side * s.stand.x, 0, s.stand.z});
  *at = q;
  q.y = c.p.y + .1f;
  const V3 o = q;
  return !(c_->push(q, .24f, 1.6f) && len(q - o) > .12f) && !c_->water(q.x, q.z, q.y) && v_->clearSpot(q, -1.45f, i);
}
void Player::approach(int i) {
  state = PState::Enter, step_ = 0, t_ = 0;
  gestT_ = 0, guard = false;
  V3 at;
  side_ = 0;
  if (!jack_ && (*v_)[i].kind != CarKind::Moto && (*v_)[i].kind != CarKind::Bus && !roomAt(i, 0, &at) && roomAt(i, 1, &at)) side_ = 1;  // pegado a una pared: por el otro lado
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
  if (state == PState::Stoop) state = PState::Foot;  // lo interrumpen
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
  // Por su puerta; si esta tapada, por el otro lado; y si tampoco, por detras o por delante
  const CarDims& d = Vehicles::dims(c.kind);
  V3 at;
  const bool plain = c.kind != CarKind::Moto && c.kind != CarKind::Bus;
  if (c.libre) {                                  // volcado o a medio volcar: sale a gatas por donde quepa
    if (c.postura == Postura::Ruedas || !c.toca) return false;
    const V3 o = c.centro();
    const float lado = fmaxf(d.width, d.height) * .5f + 1.05f, largo = d.length * .5f + 1.05f;
    const bool hacia = c.side().x * sinF(vista_) + c.side().z * cosF(vista_) < 0;   // antes por el lado que se ve
    for (int k = 0; k < 4; ++k) {
      V3 t = V3{o.x, c.p.y, o.z} + (k < 2 ? c.side() * ((k == 0) == hacia ? lado : -lado) : c.fwd() * (k == 3 ? -largo : largo));
      GroundHit g;
      if (!c_->ground(t.x, t.z, o.y + 1, g)) continue;
      t.y = g.y;
      if (c_->push(t, .28f, 1.7f) || c_->water(t.x, t.z, t.y) || !v_->clearSpot(t, -1.2f, car_)) continue;
      a_ = v_->seat(car_), ya_ = c.yaw, b_ = t, yb_ = atan2f(t.x - o.x, t.z - o.z), side_ = 10;
      state = PState::Exit, t_ = 0;
      c.throttle = c.steer = 0, c.brake = 1, c.horn = false;
      return true;
    }
    return false;
  }
  side_ = roomAt(car_, 0, &at) ? 0 : plain && roomAt(car_, 1, &at) ? 1 : 9;
  if (side_ == 9) {
    const V3 q[2] = {c.p - c.fwd() * (d.length / 2 + .6f), c.p + c.fwd() * (d.length / 2 + .6f)};
    int k = 0;
    for (; k < 2; ++k) {
      V3 t = q[k];
      t.y = c.p.y;
      if (!c_->push(t, .28f, 1.7f) && !c_->water(t.x, t.z, t.y) && v_->clearSpot(t, -1.2f, car_)) break;
    }
    if (k == 2) return false;
    b_ = q[k];
    GroundHit g;
    if (c_->ground(b_.x, b_.z, c.p.y + 1.2f, g)) b_.y = g.y;
    yb_ = c.yaw;
  }
  state = PState::Exit;
  t_ = 0, fast_ = hurry;
  c.throttle = c.steer = 0, c.brake = 1, c.horn = false;
  return true;
}
// Subir. Llega andando a la puerta rodeando el coche si hace falta, abre, se sienta y cierra.
void Player::enter(float dt, const Input& in, bool control) {
  Vehicle& c = (*v_)[car_];
  const Cabin s = cabin(c, side_);
  const M4 F = c.frame();
  V3 stand = F.point({s.side * s.stand.x, 0, s.stand.z});
  GroundHit g;
  if (step_ == 0) {
    const V3 to = v_->around(car_, p, stand), d{to.x - p.x, 0, to.z - p.z}, rest{stand.x - p.x, 0, stand.z - p.z};
    const float l = len(d), far = len(rest), face = c.yaw - s.side * (s.moto ? 0 : PI / 2);
    if (control && t_ > .35f && !jack_ && (in.hit(A_FORWARD) || in.hit(A_BACK) || in.hit(A_LEFT) || in.hit(A_RIGHT) || in.hit(A_JUMP))) return cancelEnter();  // se lo ha pensado mejor
    const float pace = hurry ? 4.8f : far > 2.5f ? 3.6f : 2.0f;
    if (far > .06f && t_ < 5) {
      const V3 old = p;
      const float k = fminf(1, dt * fminf(pace, .7f + far * 4) / fmaxf(l, .01f));
      p.x += d.x * k, p.z += d.z * k;
      c_->push(p, .22f, 1.7f);
      if (c_->ground(p.x, p.z, p.y + .6f, g)) p.y += clampf(g.y - p.y, -dt * 7, dt * 7);
      const float want = far < .55f ? face : atan2f(d.x, d.z);
      yaw = wrap(yaw + wrap(want - yaw) * fminf(1, dt * (far < .55f ? 14 : 12)));
      v = (p - old) * (1 / fmaxf(dt, 1e-3f));
      body.set(Anim::Move);
      body.track(p, yaw, dt, g.n), body.update(dt, sqrtf(v.x * v.x + v.z * v.z));
      return;
    }
    v = {}, a_ = p, ya_ = yaw, fast_ = hurry;
    step_ = jack_ ? 1 : 2, t_ = 0;
  }
  if (step_ == 1) {  // coche ocupado: abre de un tiron y se aparta para sacar al conductor
    const V3 out = F.point({s.side * (s.stand.x + .10f), 0, s.stand.z - (s.moto ? .25f : .52f)});
    if (!door_) {
      Boarded b;
      board(c, s, false, fminf(t_, .50f), false, b);
      const float k = smooth(0, .2f, t_);
      p = lerp(a_, b.p, k), yaw = wrap(ya_ + wrap(b.yaw - ya_) * k);
      c.setDoor(s.door, b.door), body.pose(b.j, dt);
      if (t_ < .50f) return;
      door_ = true, a_ = p, ya_ = yaw, t_ = 0;
      body.restart(Anim::Pull);
    }
    c.setDoor(s.door, 1);
    const float k = smooth(0, .25f, t_), to = c.yaw - s.side * (PI / 2 - .45f);
    p.x = mix(a_.x, out.x, k), p.z = mix(a_.z, out.z, k);
    yaw = wrap(ya_ + wrap(to - ya_) * k);
    if (body.t > .85f) body.restart(Anim::Pull);
    body.track(p, yaw, dt), body.update(dt, 0);
    return;
  }
  if (step_ == 2) {
    Boarded b;
    board(c, s, false, t_, fast_, b);
    const float k = smooth(0, .24f, jackDone_ ? t_ - .42f : t_);  // los ultimos centimetros hasta el sitio exacto
    p = lerp(a_, b.p, k), yaw = wrap(ya_ + wrap(b.yaw - ya_) * k);
    c.setDoor(s.door, jackDone_ && t_ < .8f ? 1.f : b.door);
    body.pose(b.j, dt);
    if (t_ < boardTime(s, false, fast_)) return;
    if (side_ == 1 && !guest_) {
      step_ = 3, t_ = 0;
      return;
    }
  }
  if (step_ == 3) {  // ha entrado por el lado del copiloto: se corre hasta el volante
    const float k = smooth(0, .42f, t_), x = mix(-1.f, 1.f, k);
    const V3 o = Vehicles::seatAt(c.kind);
    p = F.point({o.x * x, c.bodyY, o.z}), yaw = c.yaw;
    Joints j = gp4::seated(t_, 0, k > .5f, cabinFloor(c.kind));
    j.move.y += o.y + .07f * sinF(PI * k), j.r[B_SPINE].z = -.22f * sinF(PI * k);
    body.pose(j, dt);
    if (t_ < .45f) return;
  }
  if (guest_) {  // de pasajero
    state = PState::Ride, step_ = 0;
    return;
  }
  state = PState::Drive, step_ = 0, jackDone_ = false;
  c.mode = CarMode::Player, c.brake = 0, c.still = 0;
  door_ = false;
}
void Player::leave(float dt, const Input& in, bool control) {
  Vehicle& c = (*v_)[car_];
  auto finish = [&](V3 q, float y) {
    if (!guest_) c.mode = CarMode::Loose, c.brake = 1, c.lights &= (uint8_t)~(CL_BRAKE | CL_REVERSE);
    guest_ = false;
    const Body keep = body;
    place(q, y);
    body = keep, body.settle();
  };
  if (side_ == 9) {  // encajonado: sale por delante o por detras
    const float k = smooth(0, 1, t_ / .55f);
    p = lerp(v_->seat(car_), b_, k), yaw = yb_;
    body.set(k > .6f ? Anim::Idle : Anim::Drive);
    body.update(dt, 0);
    if (t_ > .55f) finish(b_, yb_);
    return;
  }
  if (side_ == 10) {  // volcado: se arrastra fuera y se pone de pie
    const float k = smooth(0, .7f, t_), sube = clampf((t_ - .55f) / 1.7f, 0, 1);
    p = lerp(a_, b_ - V3{sinF(yb_), 0, cosF(yb_)} * (.35f * (1 - smooth(.5f, 1.2f, t_))), k), yaw = wrap(ya_ + wrap(yb_ - ya_) * k);
    body.pose(blend(gp4::seated(t_, 0, false, cabinFloor(c.kind)), alzaPose(Alza::DeBruces, sube), smooth(0, .45f, t_)), dt);
    if (sube >= 1) finish(b_, yb_);
    return;
  }
  const Cabin s = cabin(c, side_);
  const float slide = side_ == 1 && !guest_ ? .40f : 0, t = t_ - slide;
  if (t < 0) {
    const float k = smooth(0, .40f, t_), x = mix(1.f, -1.f, k);
    const V3 o = Vehicles::seatAt(c.kind);
    p = c.frame().point({o.x * x, c.bodyY, o.z}), yaw = c.yaw;
    Joints j = gp4::seated(t_, 0, k < .5f, cabinFloor(c.kind));
    j.move.y += o.y + .07f * sinF(PI * k), j.r[B_SPINE].z = .22f * sinF(PI * k);
    body.pose(j, dt);
    return;
  }
  Boarded b;
  board(c, s, true, t, fast_, b);
  c.setDoor(s.door, b.door);
  p = b.p, yaw = wrap(b.yaw);
  body.pose(b.j, dt);
  const bool go = control && (in.on(A_FORWARD) || in.on(A_BACK) || in.on(A_LEFT) || in.on(A_RIGHT));
  if (t >= boardTime(s, true, fast_) || (go && t > seatedAt(s, true, fast_))) finish(p, yaw);  // si tiene prisa, la puerta se cierra de un empujon
}
void Player::ejectAt(V3 q, float y) {
  if (car_ >= 0 && (*v_)[car_].mode == CarMode::Player) (*v_)[car_].mode = CarMode::Loose, (*v_)[car_].brake = 1, (*v_)[car_].throttle = 0;
  place(q, y);
}
void Player::sit(V3 q, float y) {
  if (state != PState::Foot) return;
  state = PState::Seat, seat_ = 0, t_ = 0;
  gestT_ = 0, guard = false, v = {};
  b_ = q, yb_ = y;
  // De pie delante del asiento; si hay una mesa pegada, donde quepa
  a_ = q + V3{sinF(y), 0, cosF(y)} * kSeatBack;
  a_.y = p.y;
  c_->push(a_, .22f, 1.7f);
}
void Player::stand() {
  if (state != PState::Seat || seat_ != 2) return;
  seat_ = 3, t_ = 0;
  p = b_ + V3{sinF(yaw), 0, cosF(yaw)} * kSeatBack;
  p.y = a_.y;
  body.shift({0, 0, -kSeatBack}), body.set(Anim::StandUp), body.fade = 1;
}
void Player::seat(float dt, bool leave) {
  const V3 front = b_ + V3{sinF(yb_), 0, cosF(yb_)} * kSeatBack;
  switch (seat_) {
    case 0: {
      const V3 d{a_.x - p.x, 0, a_.z - p.z};
      const float l = len(d), e = wrap(yb_ - yaw);
      if (l > .05f && t_ < 2.5f) {
        if (l > .35f) yaw = wrap(yaw + wrap(atan2f(d.x, d.z) - yaw) * fminf(1, dt * 10));
        else yaw = wrap(yaw + clampf(e, -dt * 5, dt * 5));
        const float k = fminf(1, dt * fminf(1.6f, .5f + l * 2.5f) / l);
        p.x += d.x * k, p.z += d.z * k;
        body.set(Anim::Move);
      } else if (fabsf(e) > .05f) {
        yaw = wrap(yaw + clampf(e, -dt * 4.5f, dt * 4.5f));
        body.set(Anim::Idle);
      } else
        yaw = yb_, seat_ = 1, t_ = 0, body.set(Anim::SitDown);
      break;
    }
    case 1: {
      const float k = smooth(0, .5f, t_);
      p.x = mix(a_.x, front.x, k), p.z = mix(a_.z, front.z, k);
      if (!body.over()) break;
      p = b_, seat_ = 2;
      body.shift({0, 0, kSeatBack}), body.set(Anim::Sit), body.fade = 1;
      break;
    }
    case 2:
      if (leave && t_ > 1.2f) stand();
      break;
    default: {
      const float k = smooth(.45f, .85f, t_);
      p.x = mix(front.x, a_.x, k), p.z = mix(front.z, a_.z, k);
      if (body.over()) state = PState::Foot, ground = true, vy_ = 0, v = {};
    }
  }
  body.track(p, yaw, dt);
  body.update(dt, body.anim == Anim::Move ? 1.5f : 0);
}
void Player::knock(V3 q) {
  if (state != PState::Foot && state != PState::Stoop) return;
  state = PState::Down;
  t_ = 0;
  v = q;
  vy_ = 2.2f;
  yawCaida = yaw, pideCaer = true, caido = -1;    // si hay sitio, desde aqui lo lleva la fisica; si no, la caida sencilla
  yaw = atan2f(-q.x, -q.z);
  body.set(Anim::Fall);
}
void Player::lanzado(int hueco) {
  Vehicle& c = (*v_)[car_];
  c.mode = CarMode::Loose, c.throttle = 0, c.brake = .1f, c.handbrake = c.horn = false, c.lights &= (uint8_t)~(CL_BRAKE | CL_REVERSE), c.still = 0;
  state = PState::Down, t_ = 0, car_ = -1, caido = (int8_t)hueco, pideCaer = false;
  gestT_ = 0, guard = jack_ = door_ = guest_ = false, ground = false, stuck = 0;
  body.set(Anim::Fall);
}
void Player::alzado(V3 q, float y, const Joints& j) {
  state = PState::Foot, caido = -1;
  p = q, yaw = y, v = {}, vy_ = 0, ground = true, air_ = 0;
  body.cur = j, body.restart(Anim::Idle), body.settle();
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
      if (air_ > .12f) body.land(-vy_);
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
    body.set(sp > .15f ? Anim::Move : guard ? (gear >= G_PULSE ? Anim::Aim : menace ? Anim::Threat : Anim::Guard) : Anim::Idle);
  body.track(p, yaw, dt, ground ? g.n : V3{0, 1, 0});
  body.update(dt, sp);
  if (body.anim == Anim::Move && body.stepped) stepped = true;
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
    carImpact = c.impact;
  }
  c.impact = 0;
  if (c.kind == CarKind::Moto) body.set(Anim::Ride), body.update(dt, 0, c.lean);
  else {
    body.set(Anim::Drive), body.update(dt, 0, c.steer);
    body.cur = body.fade < 1 ? blend(body.from, gp4::seated(body.t, c.steer, true, cabinFloor(c.kind)), smooth(0, 1, body.fade)) : gp4::seated(body.t, c.steer, true, cabinFloor(c.kind));
  }
  p = c.p;
  yaw = c.yaw;
}

void Player::update(float dt, const Input& in, float camYaw, bool control) {
  vista_ = camYaw;
  stepped = took = false;
  carImpact = 0;
  t_ += dt;
  if (health < 100 && state != PState::Down) health = fminf(100, health + dt * .8f);
  switch (state) {
    case PState::Foot: foot(dt, in, camYaw, control); break;
    case PState::Drive: drive(dt, in, control); break;
    case PState::Seat: seat(dt, control && (in.on(A_FORWARD) || in.on(A_BACK) || in.on(A_LEFT) || in.on(A_RIGHT) || in.hit(A_USE))); break;
    case PState::Held: {
      yaw = wrap(yaw + wrap(holdYaw_ - yaw) * fminf(1, dt * 6));
      GroundHit g;
      if (c_->ground(p.x, p.z, p.y + .8f, g)) p.y += clampf(g.y - p.y, -dt * 7, dt * 7);
      body.track(p, yaw, dt, g.n);
      body.update(dt, 0);
      break;
    }
    case PState::Ride:
      p = (*v_)[car_].p;
      body.set(Anim::Sit);
      body.update(dt, 0);
      break;
    case PState::Down: {
      if (caido >= 0) break;                      // lo lleva la fisica de personajes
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
      if (t_ > 2.1f + gestureTime(Anim::Rise)) state = PState::Foot, ground = true, vy_ = 0, v = {};
      body.settle();
      body.update(dt, 0);
      break;
    }
    case PState::Enter: enter(dt, in, control); break;
    case PState::Exit: leave(dt, in, control); break;
    case PState::Stoop: {
      GroundHit g;
      const V3 d{b_.x - p.x, 0, b_.z - p.z};
      const float l = len(d), want = l > .05f ? atan2f(d.x, d.z) : yaw, e = wrap(want - yaw);
      if (c_->ground(p.x, p.z, p.y + .6f, g)) p.y += clampf(g.y - p.y, -dt * 7, dt * 7);
      if (step_ == 0) {  // hasta tenerlo a la distancia de la mano
        const float gap = l - .47f;
        if (fabsf(gap) > .06f && t_ < 1.6f) {
          const float k = clampf(gap, -dt * 1.0f, dt * fminf(1.8f, .6f + fabsf(gap) * 3)) / fmaxf(l, .05f);
          p.x += d.x * k, p.z += d.z * k;
          c_->push(p, .22f, 1.7f);
          body.set(Anim::Move);
        } else if (fabsf(e) > .12f && t_ < 2.2f)
          body.set(Anim::Idle);
        else
          step_ = 1, t_ = 0, body.restart(Anim::PickUp);
        yaw = wrap(yaw + e * fminf(1, dt * 10));
      } else {
        if (t_ >= .66f && t_ - dt < .66f) took = true;
        if (body.over()) state = PState::Foot, ground = true, vy_ = 0;
        else if (t_ > 1.25f && control && (in.on(A_FORWARD) || in.on(A_BACK) || in.on(A_LEFT) || in.on(A_RIGHT))) state = PState::Foot, ground = true, vy_ = 0;  // ya de pie: puede echar a andar
      }
      body.track(p, yaw, dt, g.n);
      body.update(dt, body.anim == Anim::Move ? 1.2f : 0);
      break;
    }
    case PState::Pass: {
      GroundHit g;
      const V3 to = step_ == 0 ? a_ : b_, d{to.x - p.x, 0, to.z - p.z};
      const float l = len(d);
      if (step_ == 1) {  // tira de la puerta
        body.set(Anim::DoorPull);
        yaw = wrap(yaw + wrap(yb_ - yaw) * fminf(1, dt * 12));
        body.track(p, yaw, dt), body.update(dt, 0);
        if (t_ > .62f) step_ = 2, t_ = 0;
        break;
      }
      if (l < .08f || t_ > (step_ ? 4.f : 1.4f)) {
        if (step_ == 0) step_ = 1, t_ = 0;
        else if (!in_) state = PState::Foot, ground = true, vy_ = 0, v = {};
        else body.set(Anim::Idle), body.track(p, yaw, dt), body.update(dt, 0);
        break;
      }
      const float k = fminf(1, dt * fminf(1.75f, .6f + l * 3) / l);
      p.x += d.x * k, p.z += d.z * k;
      if (step_ == 0 || !in_) { if (c_->ground(p.x, p.z, p.y + .6f, g)) p.y += clampf(g.y - p.y, -dt * 7, dt * 7), mat = g.mat; }
      const float want = step_ == 0 && l < .3f ? yb_ : atan2f(d.x, d.z);
      yaw = wrap(yaw + wrap(want - yaw) * fminf(1, dt * 11));
      body.set(Anim::Move);
      body.track(p, yaw, dt), body.update(dt, 1.6f);
      stepped = body.stepped;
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
    t.p = k.libre ? k.visto() + (k.centro() - k.p) - V3{0, Vehicles::cdg(k.kind).y, 0} : k.visto();   // dando vueltas, el centro; si no, la camara gira con el
    t.yaw = k.yaw;
    t.speed = k.libre ? 0 : k.speed();   // y no intenta ponerse detras
    t.vehicle = true;
    t.height = fminf(d.height, 2.2f) * .86f + .12f;
    t.dist = 2.3f + d.length * .86f;
    if (state == PState::Exit) {  // la camara pasa poco a poco del coche a la persona
      const float q = smooth(.1f, 1.2f, t_);
      t.p = lerp(k.p, p, q), t.height = mix(t.height, 1.55f, q), t.dist = mix(t.dist, 3.4f, q);
    }
    return t;
  }
  t.p = p, t.yaw = yaw, t.speed = 0;
  if (state == PState::Enter && step_ >= 2) {
    const Vehicle& v = (*v_)[car_];
    const CarDims& d = Vehicles::dims(v.kind);
    const float q = step_ == 3 ? 1 : smooth(.2f, fast_ ? 1.f : 1.5f, t_);
    t.p = lerp(p, v.p, q), t.height = mix(1.55f, fminf(d.height, 2.2f) * .86f + .12f, q), t.dist = mix(3.4f, 2.3f + d.length * .86f, q);
    return t;
  }
  if (state == PState::Seat) t.height = 1.15f;
  if (state == PState::Pass) t.p = in_ ? (step_ == 2 ? a_ : p) : b_;  // la camara no cruza la fachada con el
  if (state == PState::Down) t.height = .8f;
  if (state == PState::Stoop && step_) t.height = 1.55f - .45f * sinF(PI * clampf(t_ / 1.72f, 0, 1));
  if (c_->room.d) t.dist = 2.7f;
  return t;
}
void Player::draw(Gfx& g, WorldView& w, People& q) const {
  if (state == PState::Ride) return;
  M4 m = translate(p) * rotY(yaw);
  if (const Accidentado* a = acc && caido >= 0 ? acc->de(caido) : nullptr) {   // por el aire, por el suelo o levantandose
    Face f = face;
    f.eye = a->enElAire() ? 6 : a->st < CharState::Recovery ? 5 : face.eye, f.mouth = a->enElAire() ? 3 : face.mouth, f.turn = f.tilt = 0;
    q.draw(g, w, look, a->j, a->m, w.lampBoost(p), false, 0, &f, 0, back);
    q.shade(g, w, a->p, c_);
    return;
  }
  Joints j = body.cur;
  if (state == PState::Drive) {
    v_->seat(car_, &m);
    j = sacudido(j, alReves(m, (*v_)[car_].inercia), false);
  }
  const uint8_t hand = body.anim == Anim::Cuffed ? (uint8_t)G_CUFFS : state == PState::Foot || state == PState::Down || state == PState::Stoop ? inHand(body, gear) : (uint8_t)0;
  q.simple = state == PState::Drive && !catalogue.open((*v_)[car_].kind) && (*v_)[car_].cristales < 2;   // tras los cristales no hace falta tanto
  q.draw(g, w, look, j, m, w.lampBoost(p), state != PState::Drive, hand, &face, body.hold.grip, state == PState::Foot || state == PState::Down || state == PState::Stoop ? back : (uint8_t)0);
  if (bag && hand != G_CUFFS && state != PState::Drive && state != PState::Ride) q.held(g, w, G_BAG, w.lampBoost(p));
}
}  // namespace gp4
