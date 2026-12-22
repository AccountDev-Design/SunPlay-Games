#include "game/npc/crowd.h"
#include <algorithm>
namespace gp4 {
namespace {
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
}  // namespace

bool Crowd::begin(const WorldData* w, const Collision* c, Vehicles* v, Traffic* t, uint32_t seed) {
  w_ = w, c_ = c, v_ = v, t_ = t;
  rng_ = Rng(seed);
  clear();
  return true;
}
void Crowd::clear() {
  for (auto& p : ped) p = Ped{};
  stats = Stats{};
  hitCount = 0;
}
float Crowd::walkLat(int e, float u) const {
  const WEdge& E = w_->edge[e];
  return E.hw + 1.25f + (fminf(E.sw, 4.f) - 1.85f) * u;  // libre de farolas y arboles
}
V3 Crowd::onPath(const Ped& p, float s) const {
  V3 q = w_->along(p.edge, s, p.side * walkLat(p.edge, p.u));
  q.y += .14f;
  return q;
}
int Crowd::alloc(uint32_t seed) {
  for (int i = 0; i < kMax; ++i)
    if (!ped[i].on) {
      ped[i] = Ped{};
      Ped& p = ped[i];
      p.on = true;
      p.id = ids_++;
      p.look = randomLook(seed);
      p.pace = rng_.r(1.15f, 1.75f);
      p.u = rng_.r(.1f, .9f);
      p.body.phase = rng_.r(0, 6);
      p.body.t = rng_.r(0, 5);
      p.body.cur = jointsIdle(p.body.t);
      return i;
    }
  return -1;
}
void Crowd::go(Ped& p, V3 to, float speed, float dt, bool near) {
  V3 d{to.x - p.p.x, 0, to.z - p.p.z};
  const float l = len(d);
  if (l > .02f) {
    const float a = atan2f(d.x, d.z), e = wrap(a - p.yaw);
    p.yaw = wrap(p.yaw + e * fminf(1, dt * 7));
    speed *= fabsf(e) > 1.4f ? .25f : 1;  // gira antes de andar
    const float k = fminf(speed * dt, l);
    p.p.x += d.x / l * k, p.p.z += d.z / l * k;
    p.v = d * (speed / l);
  } else
    p.v = {};
  if (near) {
    c_->push(p.p, .24f, 1.7f);
    GroundHit g;
    if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y += clampf(g.y - p.p.y, -dt * 6, dt * 6);
  } else
    p.p.y += (to.y - p.p.y) * fminf(1, dt * 3);
}
// Ha llegado al cruce: dobla la esquina, cruza por el paso o se da la vuelta.
void Crowd::atNode(Ped& p) {
  const WEdge& E = w_->edge[p.edge];
  const int end = p.dir > 0 ? 1 : 0, n = end ? E.b : E.a;
  const WNode& N = w_->node[n];
  const int arm = t_->lanes.armOf(n, p.edge, end);
  const int out = end ? -p.side : p.side;  // lado visto saliendo del cruce
  if (N.narms >= 3 && (N.type == WN_SIGNAL || N.type == WN_STOP) && E.sw > 0 && rng_.f() < .45f) {
    p.st = PedDo::WaitCross;  // cruza este mismo brazo
    p.next = (int16_t)n, p.nside = (int8_t)arm;
    p.t = 0;
    const float s = end ? E.len - E.trimB - 3 : E.trimA + 3;
    p.goal = w_->along(p.edge, s, p.side * (E.hw + .55f));
    p.goal.y += .14f;
    return;
  }
  const int m = N.narms > 1 ? (arm + out + N.narms) % N.narms : arm;
  const int ar = w_->arm[N.firstArm + m], e2 = ar >> 1, end2 = ar & 1;
  if (N.narms <= 1 || w_->edge[e2].sw <= 0) {  // la acera se acaba
    p.dir = (int8_t)-p.dir;
    p.st = PedDo::Walk;
    return;
  }
  p.st = PedDo::Corner;
  p.next = (int16_t)e2;
  p.ndir = end2 ? -1 : 1;
  p.nside = (int8_t)(end2 ? out : -out);  // la acera contigua es la del otro lado del brazo vecino
  const WEdge& F = w_->edge[e2];
  p.goal = w_->along(e2, end2 ? F.len - F.trimB - 1 : F.trimA + 1, p.nside * walkLat(e2, p.u));
  p.goal.y += .14f;
}
void Crowd::resume(Ped& p) {  // busca la acera mas cercana y sigue paseando
  float s, lat;
  const int e = w_->nearestEdge(p.p.x, p.p.z, 60, &s, &lat);
  if (e < 0 || w_->edge[e].sw <= 0) {
    p.st = PedDo::Idle, p.t = 6;
    return;
  }
  p.edge = (int16_t)e, p.s = s, p.side = lat >= 0 ? 1 : -1;
  p.st = PedDo::Walk;
}
void Crowd::danger(int i, float dt, const Context& c) {
  Ped& p = ped[i];
  if (p.st == PedDo::Down) return;
  for (int k = 0; k < Vehicles::kMax; ++k) {
    const Vehicle& q = (*v_)[k];
    if (q.mode == CarMode::None || q.mode == CarMode::Parked) continue;
    const CarDims& D = Vehicles::dims(q.kind);
    const V3 d{p.p.x - q.p.x, 0, p.p.z - q.p.z};
    const float r = sqrtf(d.x * d.x + d.z * d.z), sp = sqrtf(q.v.x * q.v.x + q.v.z * q.v.z);
    if (r > 26 || fabsf(q.p.y - p.p.y) > 3) continue;
    const V3 f = q.fwd(), s = q.side();
    const float along = d.x * f.x + d.z * f.z, lat = d.x * s.x + d.z * s.z;
    const float hx = D.width * .5f + .22f, hz = D.length * .5f + .22f;
    if (fabsf(lat) < hx && fabsf(along) < hz) {
      if (sp > 2.6f && q.mode != CarMode::Rail) {  // golpe: cae y luego se levanta
        p.st = PedDo::Down;
        p.t = 0;
        p.v = V3{q.v.x, 0, q.v.z} * .7f;
        p.yaw = atan2f(-q.v.x, -q.v.z);
        p.body.set(Anim::Fall);
        if (k == c.playerCar) ++hitCount;
        return;
      }
      // Contacto lento: el coche lo aparta
      const float px = hx - fabsf(lat), pz = hz - fabsf(along);
      if (px < pz) p.p = p.p + s * (lat > 0 ? px : -px);
      else p.p = p.p + f * (along > 0 ? pz : -pz);
      continue;
    }
    if (p.st == PedDo::Dodge || p.st == PedDo::Scripted || sp < 3) continue;
    const float dir = q.v.x * f.x + q.v.z * f.z > 0 ? 1.f : -1.f, ahead = along * dir - hz;
    const bool wild = q.mode == CarMode::Player || q.mode == CarMode::Loose;
    if (ahead > 0 && ahead < sp * (wild ? 1.15f : .7f) + 1 && fabsf(lat) < hx + (wild ? .9f : .1f)) {
      p.home = p.p;
      p.st = PedDo::Dodge;
      p.t = 1.1f;
      p.scare = 1;
      ++stats.dodges;
      p.goal = p.p + s * ((lat >= 0 ? 1.f : -1.f) * (hx + 2.2f - fabsf(lat)));
      return;
    }
  }
  if (c.horn && c.playerCar >= 0 && p.st != PedDo::Dodge && p.st != PedDo::Scripted && flat(p.p, c.player) < 9) p.scare = fminf(1, p.scare + dt * 2);
  p.scare = fmaxf(0, p.scare - dt * .12f);
}

void Crowd::step(int i, float dt, const Context& c, bool near) {
  Ped& p = ped[i];
  const V3 was = p.p;
  const float hurry = 1 + .45f * c.rain + .8f * p.scare;
  if (near) danger(i, dt, c);
  float moved = 0;
  Anim rest = Anim::Idle;
  switch (p.st) {
    case PedDo::Walk: {
      const WEdge& E = w_->edge[p.edge];
      const float lo = E.trimA + 3, hi = E.len - E.trimB - 3;
      if (p.dir > 0 ? p.s >= hi : p.s <= lo) {
        atNode(p);
        break;
      }
      const V3 q = onPath(p, clampf(p.s + p.dir * 1.3f, 0, E.len));
      go(p, q, p.pace * hurry, dt, near);
      const V3 a = onPath(p, p.s);
      V3 d = q - a;
      d.y = 0;
      const float l = len(d);
      if (l > .01f) p.s += p.dir * clampf(((p.p.x - a.x) * d.x + (p.p.z - a.z) * d.z) / l, 0, 2);  // avance real
      if (near && (frame_ + i) % 64 == 0) {
        const float r = rng_.f();
        if (r < .10f && c.rain < .3f) p.st = PedDo::Idle, p.t = rng_.r(3, 9);
        else if (r < .22f)
          for (int k = 0; k < w_->npoi; ++k) {  // entra en un local cercano
            const V3 q2{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
            if (flat(q2, p.p) < 16 && w_->poi[k].interior >= 0) {
              p.st = PedDo::ToDoor;
              p.goal = q2;
              p.t = 20;
              break;
            }
          }
        else if (r < .45f && c.rain < .5f)
          for (int k = 0; k < kMax; ++k) {  // se para a charlar con alguien
            Ped& o = ped[k];
            if (k == i || !o.on || o.st != PedDo::Walk || flat(o.p, p.p) > 3.2f) continue;
            p.st = o.st = PedDo::Talk;
            p.mate = (int16_t)k, o.mate = (int16_t)i;
            p.t = o.t = rng_.r(8, 22);
            break;
          }
        else if (r < .75f)
          for (int k = 0; k < t_->nstops(); ++k)  // espera el autobus
            if (flat(t_->stops()[k].p, p.p) < 9 && p.stop < 0) {
              p.st = PedDo::BusWait;
              p.stop = (int16_t)k;
              V3 d2;
              const BusStop& b = t_->stops()[k];
              const float ws = b.s + rng_.r(-2.6f, 2.6f);
              p.goal = t_->lanes.at(b.lane, ws, t_->lanes.E(b.lane).hw + 1.3f, &d2);
              p.home = p.goal + V3{d2.z, 0, -d2.x};  // mira a la calzada
              p.t = 90;
              break;
            }
      }
      break;
    }
    case PedDo::Corner:
      go(p, p.goal, p.pace * hurry, dt, near);
      p.t += dt;
      if (flat(p.p, p.goal) < .5f || p.t > 25) {
        p.edge = p.next, p.side = p.nside, p.dir = p.ndir, p.t = 0;
        const WEdge& E = w_->edge[p.edge];
        p.s = p.dir > 0 ? E.trimA + 3.01f : E.len - E.trimB - 3.01f;
        p.st = PedDo::Walk;
        if (flat(p.p, onPath(p, p.s)) > 12) resume(p);
      }
      break;
    case PedDo::WaitCross: {
      p.t += dt;
      const float d = flat(p.p, p.goal);
      if (d > .35f) {
        go(p, p.goal, p.pace * hurry, dt, near);
        if (p.t > 20) resume(p);
        break;
      }
      const WEdge& E = w_->edge[p.edge];
      const float s = p.dir > 0 ? E.len - E.trimB - 3 : E.trimA + 3;
      V3 to = w_->along(p.edge, s + rng_.r(-1.2f, 1.2f), -p.side * walkLat(p.edge, p.u));
      const float a = atan2f(to.x - p.p.x, to.z - p.p.z);
      p.yaw = wrap(p.yaw + wrap(a - p.yaw) * fminf(1, dt * 6));
      p.v = {};
      if (p.t > .8f && t_->walk(p.next, p.nside) && t_->crossingClear(p.next, p.nside, p.p, to)) {
        to.y += .14f;
        p.goal = to;
        p.st = PedDo::Cross;
        p.t = 0;
        ++stats.crossings;
      } else if (p.t > 45)
        p.dir = (int8_t)-p.dir, p.st = PedDo::Walk, p.t = 0;
      break;
    }
    case PedDo::Cross:
      p.t += dt;
      go(p, p.goal, fmaxf(1.45f, p.pace) * hurry, dt, near);
      if (flat(p.p, p.goal) < .4f || p.t > 25) {
        p.side = (int8_t)-p.side;
        const WEdge& E = w_->edge[p.edge];
        if (rng_.f() < .5f) p.dir = (int8_t)-p.dir;  // sigue hacia la esquina o se aleja
        p.s = p.dir > 0 ? fminf(p.s, E.len - E.trimB - 3.2f) : fmaxf(p.s, E.trimA + 3.2f);
        if (p.dir > 0 && p.s > E.len - E.trimB - 4) p.s = E.len - E.trimB - 3.2f;
        p.st = PedDo::Walk;
        p.t = 0;
      }
      break;
    case PedDo::Idle:
      p.v = {};
      if ((p.t -= dt) <= 0) resume(p);
      break;
    case PedDo::Talk: {
      p.v = {};
      Ped& o = ped[p.mate < 0 ? i : p.mate];
      const bool ok = p.mate >= 0 && o.on && o.st == PedDo::Talk;
      const V3 to = ok ? o.p : p.home;
      const float d = flat(to, p.p), a = atan2f(to.x - p.p.x, to.z - p.p.z);
      if (ok && d > 1.3f && d < 4) go(p, to, 1, dt, near);
      else if (d > .1f) p.yaw = wrap(p.yaw + wrap(a - p.yaw) * fminf(1, dt * 5));
      if (ok && d < .8f && d > .01f) p.p = p.p - norm(V3{to.x - p.p.x, 0, to.z - p.p.z}) * (dt * .5f);
      rest = fmodf(p.t + i * 1.7f, 7) < 3.8f ? Anim::Talk : Anim::Idle;
      if ((p.t -= dt) <= 0) {
        p.mate = -1;
        if (p.edge >= 0) p.st = PedDo::Walk; else resume(p);
      }
      break;
    }
    case PedDo::Sit:
      p.v = {};
      rest = Anim::Sit;
      if ((p.t -= dt) <= 0 || c.rain > .5f) {
        p.p = p.home;
        resume(p);
      }
      break;
    case PedDo::ToDoor:
      go(p, p.goal, p.pace * hurry, dt, near);
      if (flat(p.p, p.goal) < .5f) {  // entra: otro saldra mas tarde
        ++stats.indoors;
        p.on = false;
        return;
      }
      if ((p.t -= dt) <= 0) p.p.y = was.y, resume(p);
      break;
    case PedDo::BusWait: {
      p.t -= dt;
      if (flat(p.p, p.goal) > .3f && p.t > 60)
        go(p, p.goal, p.pace, dt, near);
      else {
        p.v = {};
        const float a = atan2f(p.home.x - p.goal.x, p.home.z - p.goal.z);
        p.yaw = wrap(p.yaw + wrap(a - p.yaw) * fminf(1, dt * 4));
      }
      const int b = t_->busAt(p.stop);
      if (b >= 0) {
        const Vehicle& q = (*v_)[b];
        const CarDims& D = Vehicles::dims(q.kind);
        p.goal = q.p + q.fwd() * (D.length * .32f) - q.side() * (D.width * .5f + .1f);
        p.st = PedDo::ToBus;
        p.t = 8;
        p.mate = (int16_t)b;
        ++stats.boarded;
      } else if (p.t <= 0)
        resume(p);
      break;
    }
    case PedDo::ToBus:
      go(p, p.goal, 2.2f, dt, near);
      if (flat(p.p, p.goal) < .55f) {
        p.on = false;  // ha subido
        return;
      }
      if ((p.t -= dt) <= 0 || t_->busAt(p.stop) < 0) resume(p);
      break;
    case PedDo::FromBus:
      go(p, p.goal, p.pace, dt, near);
      if (flat(p.p, p.goal) < .4f || (p.t -= dt) <= 0) resume(p);
      break;
    case PedDo::Dodge:
      go(p, p.goal, 5.2f, dt, near);
      if ((p.t -= dt) <= 0) {
        p.goal = p.home;
        p.st = PedDo::Flee;
        p.t = 2.5f;
      }
      break;
    case PedDo::Flee:
      if (p.t > 1.6f) p.v = {};
      else go(p, p.goal, 1.9f, dt, near);
      if ((p.t -= dt) <= 0 || (p.t < 1.6f && flat(p.p, p.goal) < .5f)) {
        if (p.edge >= 0 && flat(p.p, onPath(p, p.s)) < 7) p.st = PedDo::Walk; else resume(p);
      }
      break;
    case PedDo::Down: {
      p.t += dt;
      p.v = p.v * (1 - fminf(1, dt * 2.4f));
      p.p.x += p.v.x * dt, p.p.z += p.v.z * dt;
      c_->push(p.p, .28f, .8f);
      GroundHit g;
      if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y += clampf(g.y - p.p.y, -dt * 6, dt * 6);
      if (p.t > 2.6f && p.body.anim == Anim::Fall) p.body.set(Anim::Rise);
      if (p.t > 3.7f) p.v = {}, p.scare = 1, resume(p);
      p.body.update(dt, 0);
      return;
    }
    case PedDo::Aboard: return;
    case PedDo::Scripted:
      if (p.t > 0) {
        go(p, p.goal, p.pace, dt, near);
        p.t = flat(p.p, p.goal) < .35f ? 0 : p.t - dt;
      } else {
        p.v = {};
        rest = (Anim)p.nside;
        const V3 d = c.player - p.p;
        if (p.ndir && len(d) < 9 && len(d) > .1f) p.yaw = wrap(p.yaw + wrap(atan2f(d.x, d.z) - p.yaw) * fminf(1, dt * 4));
      }
      break;
  }
  if (!p.on) return;
  // Separacion entre personas
  if (near && p.st != PedDo::Sit && p.st != PedDo::Talk && p.st != PedDo::Scripted) {
    for (int k = 0; k < kMax; ++k) {
      if (k == i || !ped[k].on || ped[k].st == PedDo::Down || ped[k].st == PedDo::Aboard) continue;
      const V3 d{p.p.x - ped[k].p.x, 0, p.p.z - ped[k].p.z};
      const float r2 = d.x * d.x + d.z * d.z;
      if (r2 > .36f || r2 < 1e-5f) continue;
      const float r = sqrtf(r2);
      p.p = p.p + V3{d.x + d.z * .3f, 0, d.z - d.x * .3f} * ((.6f - r) / r * fminf(1, dt * 5));
    }
    const V3 d{p.p.x - c.player.x, 0, p.p.z - c.player.z};
    const float r = sqrtf(d.x * d.x + d.z * d.z);
    if (c.playerCar < 0 && r < .55f && r > .01f) p.p = p.p + d * ((.55f - r) / r);
  }
  moved = dt > 0 ? flat(p.p, was) / dt : 0;
  if (moved > .2f && p.st != PedDo::Sit) p.body.set(Anim::Move);
  else p.body.set(p.body.anim == Anim::Rise && p.body.t < .9f ? Anim::Rise : rest);
  p.body.update(dt, fminf(moved, 6.5f));
}

bool Crowd::hidden(const Context& c, V3 p) const {
  if (c.fill) return true;
  const float d = flat(c.camera, p);
  if (d < 22) return false;
  return d > 95 || !c.gfx->visible({p.x, p.y + 1, p.z}, 1.5f) || c_->ray(c.camera, {p.x, p.y + 1.2f, p.z}) < .97f;
}
void Crowd::populate(float dt, const Context& c) {
  int n = 0;
  const int want = std::min(limit, (int)(c.density * limit + .5f));
  for (int i = 0; i < kMax; ++i) {
    Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Scripted || p.st == PedDo::Aboard) continue;
    const float d = flat(p.p, c.focus);
    if (d > 118 || (n >= want + 3 && d > 45 && hidden(c, p.p))) p.on = false;
    else ++n;
  }
  spawnT_ -= dt;
  if (spawnT_ > 0 || n >= want) return;
  spawnT_ = .15f;
  const float r = rng_.f(), day = c.hour > 7 && c.hour < 22 ? 1.f : .3f;
  const uint32_t seed = ids_ * 7919u + 13;
  // Alguien sale de un local
  if (r < .15f * day) {
    const int k = rng_.i(w_->npoi);
    const V3 q{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
    const float d = flat(q, c.focus);
    if (w_->poi[k].interior < 0 || d > 90 || d < 8) return;
    const int i = alloc(seed);
    if (i < 0) return;
    ped[i].p = q, ped[i].yaw = wrap(w_->poi[k].yaw + PI);
    resume(ped[i]);
    return;
  }
  const float a = rng_.r(0, 2 * PI), rd = rng_.r(c.fill ? 5 : 24, 92);
  const V3 q{c.focus.x + cosF(a) * rd, c.focus.y, c.focus.z + sinF(a) * rd};
  // Sentado en un banco
  if (r < .34f && c.rain < .3f) {
    const int s = WorldData::sectorAt(q.x, q.z);
    if (s < 0) return;
    for (uint32_t j = w_->propOf[s]; j < w_->propOf[s + 1]; ++j) {
      const WProp& b = w_->prop[j];
      if (b.kind != (int)PropKind::Bench || rng_.f() < .5f) continue;
      const float ya = b.yaw * (2 * PI / 256);
      const V3 at{b.x / 32.f, b.y / 64.f, b.z / 32.f};
      bool busy = !hidden(c, at);
      for (const Ped& o : ped) busy |= o.on && flat(o.p, at) < 1.6f;
      if (busy) continue;
      const int pair = rng_.f() < .4f ? 2 : 1;
      for (int k = 0; k < pair; ++k) {
        const int i = alloc(seed + k * 31);
        if (i < 0) return;
        Ped& p = ped[i];
        p.st = PedDo::Sit;
        p.yaw = ya;
        const float side = pair == 2 ? (k ? .42f : -.42f) : 0;
        p.p = at + V3{sinF(ya) * .02f + cosF(ya) * side, .02f, cosF(ya) * .02f - sinF(ya) * side};
        p.home = at + V3{sinF(ya) * .8f, 0, cosF(ya) * .8f};
        p.t = rng_.r(30, 120);
        p.body.anim = Anim::Sit;
        p.body.cur = jointsSeat(p.body.t, 0, false);
      }
      return;
    }
    return;
  }
  // Grupo conversando en una plaza
  if (r < .42f && c.rain < .4f) {
    for (int k = 0; k < w_->nplace; ++k) {
      const V3 pl{w_->place[k].x, w_->place[k].y, w_->place[k].z};
      if (flat(pl, c.focus) > 100) continue;
      const float b = rng_.r(0, 2 * PI), br = rng_.r(4, 14);
      V3 at{pl.x + cosF(b) * br, pl.y, pl.z + sinF(b) * br};
      GroundHit g;
      if (!c_->ground(at.x, at.z, at.y + 3, g) || g.mat == GM_WATER) return;
      at.y = g.y;
      if (!hidden(c, at)) return;
      const int m = 2 + rng_.i(2);
      int first = -1;
      for (int j = 0; j < m; ++j) {
        const int i = alloc(seed + j * 77);
        if (i < 0) return;
        Ped& p = ped[i];
        const float t = j * 2 * PI / m;
        p.p = at + V3{sinF(t) * .7f, 0, cosF(t) * .7f};
        c_->push(p.p, .3f, 1.6f);
        p.yaw = wrap(t + PI);
        p.st = PedDo::Talk;
        p.t = rng_.r(25, 80);
        p.home = at;
        p.mate = -1;
        if (first < 0) first = i;
      }
      return;
    }
  }
  float s, lat;
  const int e = w_->nearestEdge(q.x, q.z, 40, &s, &lat);
  if (e < 0) return;
  const WEdge& E = w_->edge[e];
  if (E.sw <= 0 || s < E.trimA + 4 || s > E.len - E.trimB - 4) return;
  if (E.special && s > E.spA - 2 && s < E.spB + 2) return;
  const int i = alloc(seed);
  if (i < 0) return;
  Ped& p = ped[i];
  p.edge = (int16_t)e, p.s = s;
  p.side = rng_.f() < .5f ? 1 : -1, p.dir = rng_.f() < .5f ? 1 : -1;
  p.p = onPath(p, s);
  if (!hidden(c, p.p)) {
    p.on = false;
    return;
  }
  V3 d;
  w_->along(e, s, 0, &d);
  p.yaw = atan2f(d.x * p.dir, d.z * p.dir);
  if (rng_.f() < .3f) {  // en compania
    const int k = alloc(seed + 5);
    if (k >= 0) {
      Ped& o = ped[k];
      const uint32_t id = o.id;
      const Look l = o.look;
      o = p;
      o.id = id, o.look = l;
      o.u = p.u > .5f ? p.u - .5f : p.u + .5f;
      o.p = onPath(o, s);
    }
  }
}
void Crowd::update(float dt, const Context& c) {
  ++frame_;
  stats.active = stats.near = 0;
  for (int i = 0; i < kMax; ++i) {
    if (!ped[i].on || ped[i].st == PedDo::Aboard) continue;
    ++stats.active;
    const float d = flat(ped[i].p, c.focus);
    const bool near = d < 42;
    stats.near += near;
    if (!near && ((frame_ + i) & 1)) continue;  // lejos: un frame de cada dos y sin colisiones
    step(i, near ? dt : dt * 2, c, near);
  }
  // Pasajeros que bajan del autobus
  if (frame_ % 40 == 0)
    for (int k = 0; k < t_->nstops(); ++k) {
      const int b = t_->busAt(k);
      if (b < 0 || t_->driver(b).pause < 3 || flat((*v_)[b].p, c.focus) > 70 || rng_.f() < .5f) continue;
      const int i = alloc(ids_ * 7919u);
      if (i < 0) break;
      const Vehicle& q = (*v_)[b];
      const CarDims& D = Vehicles::dims(q.kind);
      Ped& p = ped[i];
      p.p = q.p - q.fwd() * (D.length * .1f) - q.side() * (D.width * .5f + .3f);
      p.goal = p.p - q.side() * 1.8f - q.fwd() * rng_.r(-2, 2);
      p.yaw = atan2f(-q.side().x, -q.side().z);
      p.st = PedDo::FromBus;
      p.t = 5;
    }
  populate(dt, c);
  for (int k = 0; c.fill && k < 10; ++k) spawnT_ = 0, populate(0, c);
}
void Crowd::draw(Gfx& g, WorldView& w, People& q) const {
  for (int i = 0; i < kMax; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Aboard) continue;
    q.draw(g, w, p.look, p.body.cur, translate(p.p) * rotY(p.yaw), w.lampBoost(p.p), p.st != PedDo::Sit);
  }
}
int Crowd::obstacles(Obstacle* o, int max) const {
  int n = 0;
  for (int i = 0; i < kMax && n < max; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Sit || p.st == PedDo::Aboard) continue;
    const bool road = p.st == PedDo::Cross || p.st == PedDo::Down || p.st == PedDo::Dodge || p.st == PedDo::Flee || p.st == PedDo::ToBus || p.st == PedDo::Scripted;
    if (road) o[n++] = {p.p, p.v, .3f, -1, true};
  }
  return n;
}
int Crowd::nearest(V3 q, float maxD) const {
  int b = -1;
  for (int i = 0; i < kMax; ++i) {
    const Ped& p = ped[i];
    if (!p.on || !p.talkable || p.st == PedDo::Down || p.st == PedDo::Dodge || p.st == PedDo::Cross || p.st == PedDo::ToBus || p.st == PedDo::Aboard) continue;
    const float d = len(p.p - q);
    if (d < maxD) maxD = d, b = i;
  }
  return b;
}
void Crowd::talkTo(int i, V3 from, float time) {
  Ped& p = ped[i];
  if (p.st == PedDo::Scripted || p.st == PedDo::Sit) return;
  p.st = PedDo::Talk;
  p.mate = -1;
  p.home = from;
  p.t = time;
}
int Crowd::script(const Look& l, V3 q, float yaw) {
  int i = alloc(ids_);
  if (i < 0) {  // sin hueco: cede el suyo el peaton mas lejano
    float far = 0;
    for (int k = 0; k < kMax; ++k)
      if (ped[k].st != PedDo::Scripted && ped[k].st != PedDo::Aboard && flat(ped[k].p, q) > far) far = flat(ped[k].p, q), i = k;
    if (i < 0) return -1;
    ped[i].on = false;
    i = alloc(ids_);
  }
  Ped& p = ped[i];
  p.look = l;
  p.p = q, p.yaw = yaw;
  p.st = PedDo::Scripted;
  p.t = 0;
  p.nside = (int8_t)Anim::Idle;  // gesto en reposo
  p.ndir = 1;                    // mira al jugador
  return i;
}
void Crowd::walkTo(int i, V3 q, float pace) {
  ped[i].goal = q, ped[i].pace = pace;
  ped[i].t = flat(ped[i].p, q) / fmaxf(pace, .5f) * 2.5f + 3;
}
void Crowd::dismiss(int i) {
  if (i < 0 || !ped[i].on) return;
  if (ped[i].st == PedDo::Aboard) ped[i].on = false;
  else resume(ped[i]);
}
}  // namespace gp4
