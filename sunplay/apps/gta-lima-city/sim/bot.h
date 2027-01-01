#pragma once
// Juega la campana solo, con las mismas teclas que una persona: camina, sube, conduce, habla, sigue coches, se defiende, despista
// a la policia y toma decisiones. Si algo es imposible o se bloquea, la prueba falla.
#include "game/opt/autopilot.h"
#include "game/game.h"
namespace gp4 {
struct Bot {
  std::vector<V3> huella;                       // por donde ha ido el coche al que sigue
  size_t hi = 0;
  int hq = -1;
  Autopilot ap;
  float wait = 0, t = 0, fast = 19, hide = 0;
  int rescues = 0, helper = -1;      // helper: coche prestado para llegar a los sitios
  int choose = 1;
  float jam = 0, back = 0;           // atascado al volante: marcha atras girando y otra vez adelante, como haria una persona
  int side = 1;
  bool drive(Session& s, Input& in, float dt, float r, float v, float patience) {
    const bool there = ap.drive(s, in, dt, r, v);
    if (back > 0) {
      back -= dt, release(in);
      const bool rev = back > .9f;
      Autopilot::key(in, rev ? A_BACK : A_FORWARD, true), Autopilot::key(in, (side > 0) == rev ? A_LEFT : A_RIGHT, true);
      if (back <= 0) side = -side, jam = 0;
      return false;
    }
    jam = !there && fabsf(s.player.speed()) < 1.3f ? jam + dt : fmaxf(0, jam - dt * 2);
    if (jam > patience) back = 2.6f;
    return there;
  }
  uint32_t taps = 0;                 // acciones que se pulsan en esta imagen
  static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
  void tap(Action a, float pause = 1) { if (wait <= 0) taps |= 1u << a, wait = pause; }
  void release(Input& in) { ap.release(in); }
  // Lo que quedara pulsado del volante no debe seguir pulsado a pie
  void walk(Session& s, Input& in, float dt, V3 to, float r, bool run = true) { back = jam = 0, Autopilot::key(in, A_BACK, false), Autopilot::key(in, A_BRAKE, false), ap.walk(s, in, dt, to, r, run); }
  bool getOut(Session& s, Input& in) {  // true cuando esta a pie
    if (s.player.state == PState::Foot) { if (back > 0 || jam > 0) back = jam = 0, release(in); return true; }
    if (s.player.driving()) {
      release(in);
      if (fabsf(s.player.speed()) > 1) Autopilot::key(in, A_BRAKE, true); else tap(A_VEHICLE, 1.2f);
    }
    return false;
  }
  bool getIn(Session& s, Input& in, float dt, int car) {
    if (s.player.driving() && s.player.car() == car) return true;
    if (!getOut(s, in) && s.player.driving()) return false;
    if (s.player.state != PState::Foot) return release(in), false;
    if (back > 0 || jam > 0) back = jam = 0, release(in);  // no se lleva puesta la marcha atras
    V3 d = s.cars.door(car);
    if (flat(d, s.player.p) < 12 && !Autopilot::clear(s, d))    // tapada: por la del copiloto
      if (const V3 o = s.cars[car].p * 2 - d, q{o.x, d.y, o.z}; Autopilot::clear(s, q)) d = q;
    // Pegado a una pared se sube por el otro lado: basta con tenerlo a mano, como dice el icono
    if (flat(d, s.player.p) < 1.3f || flat(s.cars[car].p, s.player.p) < 2.1f || (s.cars.nearest(s.player.p, 1.2f) == car && fabsf(s.player.speed()) < .3f)) release(in), tap(A_VEHICLE, 1.5f);
    else walk(s, in, dt, d, .8f, flat(d, s.player.p) > 6);
    return false;
  }
  bool anyCar(Session& s, Input& in, float dt) {
    if (s.player.driving() && s.cars[s.player.car()].dead()) return helper = -1, getOut(s, in), false;  // averiado: pide otro
    if (s.player.driving()) return true;
    if (helper < 0 || s.cars[helper].dead() || s.cars[helper].mode == CarMode::None || flat(s.cars[helper].p, s.player.pos()) > 80) helper = s.deliver(CarKind::Sedan, 2, 100, 1);
    if (helper < 0)  // no cabe un coche nuevo aqui: vale el aparcado mas cercano
      for (int i = 0; i < Vehicles::kMax; ++i)
        if ((s.cars[i].mode == CarMode::Parked || s.cars[i].mode == CarMode::Loose) && !s.cars[i].dead() && flat(s.cars[i].p, s.player.pos()) < 60 && (helper < 0 || flat(s.cars[i].p, s.player.pos()) < flat(s.cars[helper].p, s.player.pos()))) helper = i;
    return helper >= 0 && getIn(s, in, dt, helper);
  }
  // Ir a un punto: en coche si esta lejos, y a pie el final.
  bool reach(Session& s, Input& in, float dt, V3 to, float r, bool needCar, bool needFoot) {
    const float d = flat(to, s.player.pos());
    if (s.edad < 2 || (needFoot && d < 420)) {   // andando, por la calle que dice el GPS y pegado a un lado
      if (!getOut(s, in)) return false;
      if (d < 30) { walk(s, in, dt, to, fmaxf(.8f, r * .7f)); return d < r; }
      if (!s.gps.on || flat(s.gps.to, to) > 4) s.gps.set(to, "bot");
      Autopilot::calles = s.world;
      float mas = 9;                             // en un cruce, nueve metros de ruta pueden quedar aqui al lado
      while (mas < 40 && flat(Autopilot::ahead(s.gps, s.player.p, mas), s.player.p) < 6) mas += 4;
      const V3 a = Autopilot::ahead(s.gps, s.player.p, mas), b = Autopilot::ahead(s.gps, s.player.p, mas + 3), u = norm(V3{b.x - a.x, 0, b.z - a.z} + V3{1e-4f, 0, 0});
      float at, lat;
      const int e = s.world->nearestEdge(a.x, a.z, 10, &at, &lat);
      const float lado = e >= 0 ? s.world->edge[e].hw * .8f : 1.5f;
      walk(s, in, dt, V3{a.x - u.z * lado, s.player.p.y, a.z + u.x * lado}, 1.2f);
      return false;
    }
    if (s.player.driving() && s.cars[s.player.car()].dead()) return anyCar(s, in, dt), false;
    if (s.player.driving()) {
      if (needFoot && d < 48) return getOut(s, in), false;
      if (!s.gps.on || flat(s.gps.to, to) > 4) s.gps.set(to, "bot");
      drive(s, in, dt, fmaxf(3, r * .6f), fast, 10);
      return d < r;
    }
    if (needCar || d > 130) return anyCar(s, in, dt), false;
    if (back > 0 || jam > 0) back = jam = 0, release(in);
    walk(s, in, dt, to, fmaxf(.8f, r * .7f));
    return d < r;
  }
  // Pega a quien tenga mas cerca; si va mal de salud, se cubre y se aparta
  void fight(Session& s, Missions& m, Input& in, float dt) {
    int best = -1;
    float bd = 1e9f;
    for (int k = 0; k < 8; ++k)
      if (const int f = m.foe(k); f >= 0 && s.crowd.ped[f].up() && flat(s.crowd.ped[f].p, s.player.p) < bd) bd = flat(s.crowd.ped[f].p, s.player.p), best = f;
    if (best < 0) return release(in);
    if (!getOut(s, in)) return;
    const V3 q = s.crowd.ped[best].p;
    if (bd > 1.7f) { walk(s, in, dt, q, 1.2f, bd > 5); return; }
    release(in);
    const float e = Autopilot::wrap(atan2f(q.x - s.player.p.x, q.z - s.player.p.z) - s.cam.yaw);
    in.lookX = -clampf(e, -dt * 9, dt * 9);
    if (fabsf(e) < .5f) tap(A_ATTACK, .42f);
  }
  // Despistar: alejarse a toda prisa y, cuando nadie mira, quedarse lejos de la zona
  void escape(Session& s, Input& in, float dt) {
    const Wanted& w = s.crime.wanted;
    const V3 p = s.player.pos();
    if (!anyCar(s, in, dt)) return;
    hide -= dt;
    if (hide <= 0 || !s.gps.on || flat(s.gps.to, p) < 40) {
      const V3 away = norm(V3{p.x - w.known.x, 0, p.z - w.known.z} + V3{.01f, 0, 0});
      const float a = atan2f(away.x, away.z) + .6f * sinF(t * 1.7f);
      V3 to{clampf(p.x + sinF(a) * 900, 200, kWorldW - 200), p.y, clampf(p.z + cosF(a) * 900, 200, kWorldD - 200)};
      s.gps.set(to, "huida"), hide = 25;
    }
    drive(s, in, dt, 5, 26, 1.6f);
  }
  // Una imagen. `in` conserva las teclas mantenidas.
  void update(float dt, Game& G, Input& in) {
    Session& s = *G.s;
    Missions& m = *G.mis;
    taps = 0;
    wait -= dt, t += dt;
    in.lookX = in.lookY = 0;
    if (G.screen == Screen::Scene) { release(in); if (wait <= 0) tap(A_PAUSE, 2); return; }
    if (G.screen == Screen::Phone || G.screen == Screen::Shop || G.screen == Screen::Store || G.screen == Screen::Map) { release(in); return tap(A_CANCEL, 1); }   // abrio sin querer una tienda, el taller o la lista de estaciones
    if (s.moving() || G.screen != Screen::Play) return release(in);
    if (m.talking() && !m.optA) { release(in); tap(A_USE, .7f); return; }
    if (s.player.stuck > 14 && s.player.driving()) tap(A_USE, 1), ++rescues;  // como una persona: acepta la grua
    const Step* q = m.step();
    if (!q) {
      const int o = m.offered();
      if (o < 0) return release(in);
      if (s.inside() >= 0) { if (!strcmp(s.poiType(s.inside()), "penal")) release(in), tap(A_USE, 1); else { walk(s, in, dt, {0, 0, s.col.room.d->d / 2 - .7f}, .3f, false); if (s.player.p.z > s.col.room.d->d / 2 - 1.2f) tap(A_USE, 2); } return; }
      if (s.crime.wanted.stars()) return escape(s, in, dt);
      if (reach(s, in, dt, m.startOf(o), 4, false, true) && s.player.state == PState::Foot) tap(A_USE, 1);
      return;
    }
    const int own = m.vehicle();
    ap.chase = q->op == Op::Tail;
    switch (q->op) {
      case Op::Talk:
        if (reach(s, in, dt, s.crowd.ped[m.cast(q->k)].p, 2.1f, false, true)) tap(A_USE, 1);
        break;
      case Op::Board:                              // si se ha quedado lejos, no va andando dos kilometros
        if (own >= 0 && s.player.car() != own && flat(s.cars[own].p, s.player.pos()) > 300) reach(s, in, dt, s.cars[own].p, 8, false, true); else getIn(s, in, dt, own);
        break;
      case Op::Go:
        if (q->k & GF_OWN && !(s.player.driving() && s.player.car() == own)) {  // si quedo lejos, vuelve a por el en otro coche
          if (const V3 c = s.cars[own].p; flat(c, s.player.pos()) > 60) reach(s, in, dt, c, 12, false, true); else getIn(s, in, dt, own);
        }
        else reach(s, in, dt, m.target, q->x, q->k & (GF_CAR | GF_OWN), q->k & GF_FOOT);
        break;
      case Op::Enter:
        if (reach(s, in, dt, m.target, 1.4f, false, true)) tap(A_USE, 1.5f);
        break;
      case Op::Leave:
        if (s.inside() >= 0) { walk(s, in, dt, {0, 0, s.col.room.d->d / 2 - .7f}, .3f, false); if (s.player.p.z > s.col.room.d->d / 2 - 1.2f) tap(A_USE, 2); }
        break;
      case Op::Checks:
        if (!anyCar(s, in, dt)) break;
        if (!s.gps.on || flat(s.gps.to, m.target) > 4) s.gps.set(m.target, "bot");
        ap.drive(s, in, dt, 1, 27);
        break;
      case Op::Tail: {
        if (!anyCar(s, in, dt)) break;
        const V3 z = s.cars[m.camCar].p;
        const float d = flat(z, s.player.pos());
        // Va por donde ha pasado el otro, como quien lo esta viendo
        if (hq != m.camCar || huella.empty() || flat(huella.back(), z) > 60) huella.clear(), hq = m.camCar, hi = 0;
        if (huella.empty() || flat(huella.back(), z) > 3) huella.push_back(z);
        for (size_t k = hi; k < huella.size() && k < hi + 12; ++k) if (flat(huella[k], s.player.pos()) < flat(huella[hi], s.player.pos())) hi = k;
        s.gps.first = 0, s.gps.n = 0, s.gps.to = z, s.gps.meters = d;
        for (size_t k = hi; k < huella.size() && s.gps.n < 200; ++k) s.gps.line[s.gps.n++] = {huella[k].x, huella[k].z};
        ap.drive(s, in, dt, 1, d < 20 ? 0.f : d < 40 ? 9.f : d < 60 ? 15.f : 26.f);
        break;
      }
      case Op::Lose: escape(s, in, dt); break;
      case Op::Fight: {
        if (flat(m.target, s.player.pos()) > 45) reach(s, in, dt, m.target, 30, false, false); else fight(s, m, in, dt);
        break;
      }
      case Op::Choice: release(in), tap(choose == 1 ? A_USE : A_VEHICLE, 2); break;
      case Op::Photo: {
        const float d = flat(m.target, s.player.pos());
        if (d > q->x * .8f) { reach(s, in, dt, m.target, q->x * .6f, d > 130, false); break; }
        if (s.player.driving() && fabsf(s.player.speed()) > 1) { release(in), Autopilot::key(in, A_BRAKE, true); break; }
        release(in);
        const Camera c = s.cam.camera();
        const float want = atan2f(m.target.x - c.eye.x, m.target.z - c.eye.z), e = Autopilot::wrap(want - atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z));
        in.lookX = -clampf(e, -dt * 3, dt * 3);
        const V3 f = c.at - c.eye, g = m.target + V3{0, q->y, 0} - c.eye;
        in.lookY = -clampf(atan2f(g.y, sqrtf(g.x * g.x + g.z * g.z)) - atan2f(f.y, sqrtf(f.x * f.x + f.z * f.z)), -dt * 2, dt * 2);
        if (fabsf(e) < .05f) tap(A_USE, 1);
        break;
      }
      case Op::Use: {                              // hasta el sitio de la sala que sirve para eso
        if (s.inside() < 0) { release(in); break; }
        for (uint32_t i = 0; i < s.col.room.d->nspot; ++i)
          if (const InteriorSpot& z = s.col.room.spot[i]; z.use == q->k) { if (flat({z.x, 0, z.z}, s.player.p) < 1.4f) release(in), tap(A_USE, 1.5f); else walk(s, in, dt, {z.x, 0, z.z}, .45f, false); break; }
        break;
      }
      case Op::Tren: {
        if (s.tren.viaja()) { release(in); tap(A_USE, 3); break; }
        int e = 0;
        for (int i = 1; i < s.world->nstation; ++i) if (i != s.tren.pedida() && (e == s.tren.pedida() || flat(s.tren.entrada(i), s.player.p) < flat(s.tren.entrada(e), s.player.p))) e = i;
        if (s.tren.estacion(s.player.p) >= 0 && s.player.state == PState::Foot) release(in), tap(A_USE, 1.5f); else reach(s, in, dt, s.tren.entrada(e), 2, false, true);
        break;
      }
      default: release(in); break;
    }
  }
};
}  // namespace gp4
