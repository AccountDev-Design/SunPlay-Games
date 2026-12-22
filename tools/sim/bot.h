#pragma once
// Juega las misiones solo, con las mismas teclas que una persona: camina, sube, conduce,
// habla, sigue coches y hace fotos. Si algo es imposible o se bloquea, la prueba falla.
#include "tools/sim/autopilot.h"
#include "game/game.h"
namespace gp4 {
struct Bot {
  Autopilot ap;
  float wait = 0, t = 0, fast = 19;
  int rescues = 0;
  int helper = -1;      // coche prestado para llegar a los sitios
  bool tapF = false, tapE = false;
  static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
  void release(Input& in) { ap.release(in); }
  bool getOut(Session& s, Input& in) {  // true cuando esta a pie
    if (s.player.state == PState::Foot) return true;
    if (s.player.driving()) {
      release(in);
      if (fabsf(s.player.speed()) > 1) Autopilot::key(in, A_BRAKE, true);
      else if (wait <= 0) tapF = true, wait = 1.2f;
    }
    return false;
  }
  bool getIn(Session& s, Input& in, float dt, int car) {
    if (s.player.driving() && s.player.car() == car) return true;
    if (!getOut(s, in) && s.player.driving()) return false;
    if (s.player.state != PState::Foot) return release(in), false;
    const V3 d = s.cars.door(car);
    if (flat(d, s.player.p) < 1.3f || flat(s.cars[car].p, s.player.p) < 2.1f) {
      release(in);
      if (wait <= 0) tapF = true, wait = 1.5f;
    } else
      ap.walk(s, in, dt, d, .8f, flat(d, s.player.p) > 6);
    return false;
  }
  bool anyCar(Session& s, Input& in, float dt) {
    if (s.player.driving() && s.cars[s.player.car()].health < 1) return helper = -1, getOut(s, in), false;  // averiado: pide otro
    if (s.player.driving()) return true;
    if (helper < 0 || s.cars[helper].health < 1 || s.cars[helper].mode == CarMode::None || flat(s.cars[helper].p, s.player.pos()) > 80) helper = s.deliver(CarKind::Sedan, 2, 100, 1);
    if (helper < 0)  // no cabe un coche nuevo aqui: vale el aparcado mas cercano
      for (int i = 0; i < Vehicles::kMax; ++i)
        if ((s.cars[i].mode == CarMode::Parked || s.cars[i].mode == CarMode::Loose) && flat(s.cars[i].p, s.player.pos()) < 60 && (helper < 0 || flat(s.cars[i].p, s.player.pos()) < flat(s.cars[helper].p, s.player.pos()))) helper = i;
    return helper >= 0 && getIn(s, in, dt, helper);
  }
  // Ir a un punto: en coche si esta lejos, y a pie el final.
  bool reach(Session& s, Input& in, float dt, V3 to, float r, bool needCar, bool needFoot) {
    const float d = flat(to, s.player.pos());
    if (s.player.driving() && s.cars[s.player.car()].health < 1) return anyCar(s, in, dt), false;
    if (s.player.driving()) {
      if (needFoot && d < 48) return getOut(s, in), false;
      if (!s.gps.on || flat(s.gps.to, to) > 4) s.gps.set(to, "bot");
      ap.drive(s, in, dt, fmaxf(3, r * .6f), fast);
      return d < r;
    }
    if (needCar || d > 130) return anyCar(s, in, dt), false;
    ap.walk(s, in, dt, to, fmaxf(.8f, r * .7f));
    return d < r;
  }
  // Un frame. `in` conserva las teclas mantenidas.
  void update(float dt, Game& G, Input& in) {
    Session& s = *G.s;
    Missions& m = *G.mis;
    tapF = tapE = false;
    if (s.player.stuck > 14 && s.player.driving() && wait <= 0) tapE = true, wait = 1, ++rescues;  // como una persona: acepta la grua
    wait -= dt, t += dt;
    in.lookX = in.lookY = 0;
    if (s.moving() || G.screen != Screen::Play) return release(in);
    const Step* q = m.step();
    if (!q) {
      const int o = m.offered();
      if (o < 0) return release(in);
      if (reach(s, in, dt, m.startOf(o), 4, false, true) && s.player.state == PState::Foot && wait <= 0) tapE = true, wait = 1;
      return;
    }
    const int own = m.vehicle();
    ap.chase = q->op == Op::Tail;
    switch (q->op) {
      case Op::Talk:
        if (reach(s, in, dt, s.crowd.ped[m.cast(q->k)].p, 2.1f, false, true) && wait <= 0) tapE = true, wait = 1;
        break;
      case Op::Board: getIn(s, in, dt, own); break;
      case Op::Go:
        if (q->k & GF_OWN && !(s.player.driving() && s.player.car() == own)) getIn(s, in, dt, own);
        else reach(s, in, dt, m.target, q->x, q->k & (GF_CAR | GF_OWN), q->k & GF_FOOT);
        break;
      case Op::Checks: {
        if (!anyCar(s, in, dt)) break;
        if (!s.gps.on || flat(s.gps.to, m.target) > 4) s.gps.set(m.target, "bot");
        ap.drive(s, in, dt, 1, 27);
        break;
      }
      case Op::Tail: {
        if (!anyCar(s, in, dt)) break;
        const float d = flat(s.cars[m.camCar].p, s.player.pos());
        ap.drive(s, in, dt, 1, d < 20 ? 0.f : d < 40 ? 9.f : d < 60 ? 15.f : 26.f);
        break;
      }
      case Op::Photo: {
        const float d = flat(m.target, s.player.pos());
        if (d > q->x * .8f) {
          reach(s, in, dt, m.target, q->x * .6f, true, false);
          break;
        }
        if (s.player.driving() && fabsf(s.player.speed()) > 1) {
          release(in), Autopilot::key(in, A_BRAKE, true);
          break;
        }
        release(in);
        const Camera c = s.cam.camera();
        const float want = atan2f(m.target.x - c.eye.x, m.target.z - c.eye.z), e = Autopilot::wrap(want - atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z));
        in.lookX = -clampf(e, -dt * 3, dt * 3);
        const V3 f = c.at - c.eye, g = m.target + V3{0, q->y, 0} - c.eye;
        in.lookY = -clampf(atan2f(g.y, sqrtf(g.x * g.x + g.z * g.z)) - atan2f(f.y, sqrtf(f.x * f.x + f.z * f.z)), -dt * 2, dt * 2);
        if (fabsf(e) < .05f && wait <= 0) tapE = true, wait = 1;
        break;
      }
      default: release(in); break;
    }
  }
};
}  // namespace gp4
