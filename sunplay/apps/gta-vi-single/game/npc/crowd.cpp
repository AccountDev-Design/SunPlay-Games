#include "game/npc/crowd.h"
#include <algorithm>
#include "game/hvde/npc_bridge.h"
#include "game/vehicles/boarding.h"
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
  if (!folk.begin(w)) return false;
  clear();
  return true;
}
void Crowd::clear() {
  for (auto& p : ped) drop(p), p = Ped{};
  stats = Stats{};
  hitCount = nrun = ncalled = nutter = 0;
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
void Crowd::drop(Ped& p) {
  if (p.on && p.folk >= 0 && folk.memo) folk.memo[p.folk].slot = -1;
  p.on = false;
}
void Crowd::say(int i, Say s) {
  Ped& p = ped[i];
  if (nutter >= 8 || p.mute > 0) return;
  p.mute = 2.5f;
  utter[nutter++] = {(int16_t)i, sayLine(s, p.id * 7 + (uint32_t)frame_)};
}
int Crowd::alloc(int who) {
  for (int i = 0; i < kMax; ++i)
    if (!ped[i].on) {
      ped[i] = Ped{};
      Ped& p = ped[i];
      p.on = true;
      p.id = ids_++;
      p.folk = (int16_t)who;
      if (who >= 0) {
        folk.memo[who].slot = (int16_t)i;
        p.look = folk.look(who);
        p.empty = folk.memo[who].last == (uint8_t)Memory::Robbed && folk.memo[who].day == (uint8_t)day_;
        p.pace = 1.12f + .6f * folk.temper(who, 4) - (folk.elder(who) ? .28f : 0);
        p.id = (uint32_t)who * 64u + (p.id & 63);
      } else {
        p.look = randomLook(p.id * 7919u + 13);
        p.pace = rng_.r(1.15f, 1.75f);
      }
      p.u = rng_.r(.1f, .9f);
      p.body.t = rng_.r(0, 40), p.body.seed = p.id * 5 + 1;
      p.body.style = styleOf(p.look, who >= 0 && folk.elder(who));
      p.body.cur = idlePose(p.body.t, p.body.seed, false);
      return i;
    }
  return -1;
}
bool Crowd::open(V3 q, uint8_t& m) const {
  GroundHit g;
  if (!c_->ground(q.x, q.z, q.y + 2.5f, g) || g.n.y < .86f || fabsf(g.y - q.y) > 2.5f) return false;
  m = g.mat;
  return (g.mat == GM_GRASS || g.mat == GM_SAND || g.mat == GM_PAVING || g.mat == GM_PATH || g.mat == GM_FOREST || g.mat == GM_FIELD || g.mat == GM_DIRT || g.mat == GM_SIDEWALK) && !c_->water(q.x, q.z, g.y);
}
// Trato con el protagonista: reconoce a quien ya conoce, y si se le acerca demasiado, le corta el paso o lo sigue, primero mira,
// luego se aparta, protesta y al final se va o pide ayuda. La paciencia es de cada uno.
void Crowd::social(int i, float dt, const Context& c) {
  Ped& p = ped[i];
  p.mute = fmaxf(0, p.mute - dt), p.gaze = fmaxf(0, p.gaze - dt);
  if (p.folk < 0 || p.role != Role::Civil || !p.calm() || p.st == PedDo::Dodge || p.st == PedDo::ToBus || p.st == PedDo::Cross) return;
  const V3 d = c.player - p.p;
  const float r = sqrtf(d.x * d.x + d.z * d.z);
  if (c.playerCar >= 0 || r > 8 || fabsf(d.y) > 2) {
    p.close = fmaxf(0, p.close - dt * .7f), p.tail = fmaxf(0, p.tail - dt), p.block = fmaxf(0, p.block - dt);
    if (p.stage && p.close + p.tail + p.block <= 0) p.stage = 0;
    return;
  }
  Folk::Memo& m = folk.memo[p.folk];
  const float patience = 1.1f + 2.6f * folk.temper(p.folk, 0) - m.fear * .004f, social = folk.temper(p.folk, 2);
  const V3 f{sinF(p.yaw), 0, cosF(p.yaw)};
  const float front = r > .01f ? (d.x * f.x + d.z * f.z) / r : 1, pv = sqrtf(c.playerVel.x * c.playerVel.x + c.playerVel.z * c.playerVel.z);
  if (r < 4.2f && front > .1f) p.gaze = fmaxf(p.gaze, .4f);
  if (!p.told && r < 5 && front > .3f && c_->ray(p.p + V3{0, 1.5f, 0}, c.player + V3{0, 1.4f, 0}) > .97f) {
    if (m.mood < 70 || m.fear > 140) {  // se acuerda de lo que paso
      p.told = true, p.gaze = 2;
      say(i, Say::Grudge);
      p.scare = fmaxf(p.scare, .7f);
      if (p.st == PedDo::Walk && ((p.dir > 0) == (front > 0))) p.dir = (int8_t)-p.dir;
      else if (p.st == PedDo::Talk || p.st == PedDo::Idle || p.st == PedDo::Roam) resume(p);
      return;
    }
    if (r < 2.4f && social > .55f) {
      p.told = true, p.gaze = 1.6f;
      say(i, m.mood > 175 && m.talks ? Say::HelloFriend : Say::Hello);
      if (m.mood > 150) act(i, Anim::Wave, 1.15f);  // a los conocidos los saluda con la mano
      ++stats.greeted;
      folk.remember(p.folk, Memory::Met, c.day);
    }
  }
  if (r < .98f && p.st != PedDo::Talk) p.close += dt; else p.close = fmaxf(0, p.close - dt * .6f);
  const bool moving = p.v.x * p.v.x + p.v.z * p.v.z > .3f;
  if (p.st == PedDo::Walk && front > .8f && r < 1.25f && pv < .5f) p.block += dt; else p.block = fmaxf(0, p.block - dt * .5f);
  if (moving && pv > .6f && front < -.2f && r < 6 && (c.playerVel.x * f.x + c.playerVel.z * f.z) > pv * .7f) p.tail += dt; else p.tail = fmaxf(0, p.tail - dt * .4f);
  const float up = fmaxf(fmaxf(p.close / patience, p.block / (patience * 1.4f)), p.tail / (6 + 3 * patience));
  const uint8_t to = up > 2.3f ? 4 : up > 1 ? 3 : up > .55f ? 2 : up > .2f ? 1 : 0;
  if (p.stage >= 2 && r < 1.3f && r > .02f && p.st != PedDo::Sit) p.kick = p.kick - V3{d.x, 0, d.z} * (dt * 2.4f / r);  // se aparta sin dejar de mirar
  if (p.stage >= 2 && p.block > 0) p.u = clampf(p.u + (p.u < .5f ? dt : -dt) * .7f, 0, 1);
  if (to <= p.stage) return;
  p.stage = to, p.gaze = 2.2f;
  if (to == 3) {
    ++stats.bothered;
    say(i, p.tail > p.close && p.tail > p.block ? Say::Followed : p.block > p.close ? Say::Blocked : Say::Close);
    folk.remember(p.folk, Memory::Bothered, c.day);
  }
  if (to == 4) {
    p.close = p.block = p.tail = 0;
    folk.remember(p.folk, Memory::Bothered, c.day);
    const float brave = folk.temper(p.folk, 1);
    p.scare = 1;
    if (brave < .3f || m.fear > 120 || c.threat) {  // pide ayuda: quien esta cerca se gira a mirar
      ++stats.helped;
      p.mute = 0;
      say(i, Say::Help);
      for (int k = 0; k < kMax; ++k)
        if (Ped& o = ped[k]; k != i && o.on && o.folk >= 0 && o.calm() && flat(o.p, p.p) < 12) {
          o.gaze = 3;
          folk.memo[o.folk].mood = (uint8_t)clampf((float)folk.memo[o.folk].mood - 6, 0, 255);
          if (folk.temper(o.folk, 1) > .7f && o.st == PedDo::Walk) react(k, PedDo::Watch, c.player, .2f);
        }
      react(i, PedDo::Panic, c.player, .15f);
    } else {
      p.mute = 0;
      say(i, Say::Leave);
      if (p.st == PedDo::Sit) {
        offSeat(p);
        return;
      }
      resume(p);
      const V3 q = onPath(p, clampf(p.s + p.dir * 4.f, 0, w_->edge[p.edge < 0 ? 0 : p.edge].len));
      if (p.st == PedDo::Walk && flat(q, c.player) < flat(p.p, c.player)) p.dir = (int8_t)-p.dir;
    }
  }
}
// Cara: parpadeo, mirada y gesto. La boca la mueve la voz cuando habla.
void Crowd::faces(int i, float dt, const Context& c) {
  Ped& p = ped[i];
  (void)dt;
  const float t = p.body.t + (float)i * .73f, blink = fmodf(t + (float)(p.id % 7) * .4f, 3.4f + (float)(p.id % 5) * .5f);
  uint8_t e = 0;
  if (p.st >= PedDo::Startle && p.st <= PedDo::Shelter) e = 6;
  else if (p.role != Role::Civil && p.foe != kNobody) e = 7;
  else if (p.stage >= 3 || (p.folk >= 0 && folk.memo[p.folk].mood < 70)) e = 7;
  float turn = 0;
  if (p.gaze > 0 || p.st == PedDo::Watch) {
    const V3 at = p.gaze > 0 ? c.player : p.scene;
    turn = wrap(atan2f(at.x - p.p.x, at.z - p.p.z) - p.yaw);
    if (fabsf(turn) > 1.9f) turn = 0;
  } else if (p.st == PedDo::Walk || p.st == PedDo::Roam || p.st == PedDo::Idle)
    turn = .45f * sinF(t * .31f) * sinF(t * .13f + (float)i);
  p.face.turn += (turn - p.face.turn) * fminf(1, dt * 7);
  if (!e && p.gaze <= 0) e = p.face.turn > .22f ? 1 : p.face.turn < -.22f ? 2 : 0;
  if (blink < .12f) e = 5; else if (blink < .18f && !e) e = 4;
  p.face.eye = e;
  if (p.body.anim == Anim::Fall || p.hp <= 0) p.face.eye = 5;
  p.face.mouth = e == 6 ? 3 : e == 7 ? 6 : p.folk >= 0 && (folk.memo[p.folk].mood > 170 || folk.temper(p.folk, 3) > .78f) && p.gaze > 0 ? 5 : 0;
}
void Crowd::go(Ped& p, V3 to, float speed, float dt, bool near) {
  V3 d{to.x - p.p.x, 0, to.z - p.p.z};
  const float l = len(d);
  if (l > .02f) {
    const float a = atan2f(d.x, d.z), e = wrap(a - p.yaw);
    p.yaw = wrap(p.yaw + e * fminf(1, dt * 7));
    speed *= fabsf(e) > 1.4f ? .25f : 1;  // gira antes de andar
    if (near) speed = fminf(speed, sqrtf(p.v.x * p.v.x + p.v.z * p.v.z) + .5f + 9 * dt);  // y no arranca de golpe
    const float k = fminf(speed * dt, l);
    p.p.x += d.x / l * k, p.p.z += d.z / l * k;
    p.v = d * (speed / l);
  } else
    p.v = {};
  if (near) {
    c_->push(p.p, .24f, 1.7f);
    GroundHit g;
    if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y += clampf(g.y - p.p.y, -dt * 6, dt * 6), p.n = g.n;
  } else
    p.p.y += (to.y - p.p.y) * fminf(1, dt * 3), p.n = {0, 1, 0};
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
  p.gear = 0, p.foe = kNobody;
  uint8_t gm;
  if (p.st == PedDo::Roam || (open(p.p, gm) && gm != GM_SIDEWALK && gm != GM_PAVING)) {
    p.st = PedDo::Roam, p.home = p.goal = p.p, p.t = 0;
    return;
  }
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
    if (q.mode == CarMode::None || (q.mode == CarMode::Parked && p.st != PedDo::Agent && p.st != PedDo::Panic)) continue;
    const CarDims& D = Vehicles::dims(q.kind);
    const V3 d{p.p.x - q.p.x, 0, p.p.z - q.p.z};
    const float r = sqrtf(d.x * d.x + d.z * d.z), sp = sqrtf(q.v.x * q.v.x + q.v.z * q.v.z);
    if (r > 26 || fabsf(q.p.y - p.p.y) > 3 || (q.libre && q.air && q.p.y > p.p.y + 1.8f)) continue;   // le pasa por encima
    const V3 f = q.fwd(), s = q.side();
    const float along = d.x * f.x + d.z * f.z, lat = d.x * s.x + d.z * s.z;
    const float hx = D.width * .5f + .22f, hz = D.length * .5f + .22f;
    if (fabsf(lat) < hx && fabsf(along) < hz) {
      if (sp > 2.6f && q.mode != CarMode::Rail) {  // golpe: cae y luego se levanta
        p.st = PedDo::Down;
        p.t = 0;
        p.hp -= sp * 5.5f;
        if (!acc || !acc->atropella(i, k)) p.v = V3{q.v.x, 0, q.v.z} * .7f, p.yaw = atan2f(-q.v.x, -q.v.z);   // sin sitio o lejos, la caida sencilla
        p.body.set(Anim::Fall);
        if (k == c.playerCar && p.folk >= 0) folk.remember(p.folk, Memory::Hurt, c.day);
        p.mute = 0, say(i, Say::Hurt);
        if (k == c.playerCar) {
          ++hitCount;
          if (nrun < 4) run[nrun++] = {(int16_t)i, sp, q.v};
        }
        return;
      }
      // Contacto lento: el coche lo aparta
      const float px = hx - fabsf(lat), pz = hz - fabsf(along), most = .12f + sp * dt * 1.5f;  // poco a poco: nada de saltos
      if (px < pz) p.p = p.p + s * (lat > 0 ? fminf(px, most) : -fminf(px, most));
      else p.p = p.p + f * (along > 0 ? fminf(pz, most) : -fminf(pz, most));
      continue;
    }
    if (p.st == PedDo::Dodge || p.st == PedDo::Scripted || sp < 3 || p.actT > 0) continue;
    const float dir = q.v.x * f.x + q.v.z * f.z > 0 ? 1.f : -1.f, ahead = along * dir - hz;
    const bool wild = q.mode == CarMode::Player || q.mode == CarMode::Loose;
    if (ahead > 0 && ahead < sp * (wild ? 1.15f : .7f) + 1 && fabsf(lat) < hx + (wild ? .9f : .1f)) {
      if (p.st == PedDo::Agent || p.st == PedDo::Panic || p.st == PedDo::Shelter) {  // salta a un lado sin dejar lo que hacia
        p.kick = s * (lat >= 0 ? 5.5f : -5.5f);
        return;
      }
      p.home = p.p, p.gear = 0;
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
  if (near) social(i, dt, c), faces(i, dt, c);
  if (!p.on) return;
  if (p.st == PedDo::Board || p.st == PedDo::Alight) return ride(p, dt);
  if (p.st == PedDo::Through || p.st == PedDo::Emerge) return pass(p, dt);
  const float hurry = 1 + .45f * c.rain + .8f * p.scare;
  if (near) danger(i, dt, c);
  float moved = 0;
  Anim rest = Anim::Idle;
  if (const float k2 = p.kick.x * p.kick.x + p.kick.z * p.kick.z; k2 > .02f) {
    p.p.x += p.kick.x * dt, p.p.z += p.kick.z * dt;
    p.kick = p.kick * (1 - fminf(1, dt * 6));
    c_->push(p.p, .26f, 1.7f);
  }
  if (p.actT > 0 && p.st != PedDo::Down && p.st != PedDo::Aboard) {  // golpe, sobresalto...: el gesto manda
    p.actT -= dt;
    p.v = {};
    p.body.track(p.p, p.yaw, dt, p.n);
    p.body.update(dt, 0);
    return;
  }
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
        float ya;
        V3 b;
        if (r < .10f && c.rain < .3f) {
          p.st = PedDo::Idle, p.t = rng_.r(3, 9);
          if (rng_.f() < .4f) p.gear = G_PHONE, p.pose = Anim::Phone; else p.pose = Anim::Idle;
        }
        else if (r < .16f && c.rain < .3f && benchNear(p.p, 7, &b, &ya) >= 0) {  // se sienta un rato en un banco
          p.st = PedDo::ToSeat, p.s = ya, p.t = 14;
          p.goal = b + V3{sinF(ya), 0, cosF(ya)} * (kSeatBack + .02f);
          p.goal.y = p.p.y;
        }
        else if (r < .205f && flat(p.p, c.focus) < 36) {  // coge su coche, aparcado aqui mismo
          if (const int k = v_->takeParked(p.p, 13); k >= 0 && (*v_)[k].kind != CarKind::Bus) p.st = PedDo::ToCar, p.ride = (int16_t)k, p.t = 13;
        }
        else if (r < .22f)
          for (int k = 0; k < w_->npoi; ++k) {  // entra en un local cercano
            const V3 q2{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
            if (flat(q2, p.p) < 16 && w_->poi[k].interior >= 0) {
              p.st = PedDo::ToDoor, p.ride = (int16_t)k;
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
      rest = p.gear == G_PHONE ? Anim::Phone : Anim::Idle;
      if ((p.t -= dt) <= 0) resume(p);
      break;
    case PedDo::Roam: {  // pasea a su aire por el parque, la playa o el monte
      if (p.t > 0) {     // un rato quieto: mira el paisaje, estira, telefonea
        p.v = {};
        rest = p.gear == G_PHONE ? Anim::Phone : p.id % 5 == 0 && c.rain < .2f ? Anim::Sit : Anim::Idle;
        if ((p.t -= dt) <= 0) p.gear = 0, p.jam = 0, p.goal = p.p;
        break;
      }
      if (flat(p.p, p.goal) < .6f || p.jam > .6f) {
        p.jam = 0;
        if (rng_.f() < .35f) {
          p.t = rng_.r(6, 26);
          if (rng_.f() < .25f) p.gear = G_PHONE;
          break;
        }
        for (int k = 0; k < 6; ++k) {
          const float a = p.yaw + rng_.r(-1.3f, 1.3f) * (float)(k + 1) * .5f, l = rng_.r(5, 16);
          V3 q{p.p.x + sinF(a) * l, p.p.y, p.p.z + cosF(a) * l};
          uint8_t m;
          if (!open(q, m) || (k < 4 && m == GM_SIDEWALK) || flat(q, p.home) > 60) continue;
          p.goal = q;
          break;
        }
        if (flat(p.p, p.goal) < .6f) p.yaw = wrap(p.yaw + 2), p.t = 2;
        break;
      }
      const V3 w0 = p.p;
      go(p, p.goal, p.pace * .85f * hurry, dt, near);
      p.jam = flat(p.p, w0) < p.pace * dt * .3f ? p.jam + dt : 0;
      break;
    }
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
      if (ok && near && i < p.mate && c.playerCar < 0 && flat(p.p, c.player) < 13 && (int)(p.t * .2f) != (int)((p.t - dt) * .2f)) {  // charla que se oye al pasar
        const bool mine = (int)(p.t * .2f) & 1;
        say(mine ? i : p.mate, mine ? (c.rain > .4f ? Say::Rain : c.hour < 6 || c.hour > 21.5f ? Say::Night : rng_.f() < .25f ? Say::Job : Say::Chat) : Say::ChatAnswer);
      }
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
        offSeat(p);
        return;
      }
      break;
    case PedDo::ToCar: {
      const Vehicle& q = (*v_)[p.ride];
      V3 at;
      if ((q.mode != CarMode::Parked && q.mode != CarMode::Loose) || q.driver || q.used || (p.t -= dt) <= 0) {  // se lo han llevado
        p.ride = -1, resume(p);
        break;
      }
      if (atDoor(i, p.ride, 0, &at)) {
        p.v = {};
        if (board(i, p.ride, 0, false)) { ++stats.drivenOff; return; }
      } else
        go(p, v_->around(p.ride, p.p, at), fminf(p.pace, .7f + flat(p.p, at)), dt, near);
      break;
    }
    case PedDo::ToSeat: {  // hasta el banco, se da la vuelta y se sienta
      const float ya = p.s, d = flat(p.p, p.goal);
      if (d > .16f) {
        go(p, p.goal, fminf(p.pace, 1.f + d), dt, near);
        if ((p.t -= dt) <= 0) resume(p);
        break;
      }
      p.v = {};
      const float e = wrap(ya - p.yaw);
      p.yaw = wrap(p.yaw + clampf(e, -dt * 3.4f, dt * 3.4f));
      if (fabsf(e) > .06f) break;
      p.yaw = ya, p.st = PedDo::Perch, p.dir = 1;
      p.body.set(Anim::SitDown);
      break;
    }
    case PedDo::Perch:
      p.v = {};
      p.body.track(p.p, p.yaw, dt, p.n);
      p.body.update(dt, 0);
      if (!p.body.over()) return;
      if (p.body.anim == Anim::StandUp) {
        resume(p);
        return;
      }
      p.home = p.p + V3{sinF(p.yaw), 0, cosF(p.yaw)} * .4f;  // ya sentado: el cuerpo pasa a estar sobre el asiento
      p.p = p.p - V3{sinF(p.yaw), 0, cosF(p.yaw)} * kSeatBack;
      p.body.shift({0, 0, kSeatBack}), p.body.set(Anim::Sit), p.body.fade = 1;
      p.st = PedDo::Sit, p.t = rng_.r(25, 90);
      return;
    case PedDo::ToDoor:
      go(p, p.goal, p.pace * hurry, dt, near);
      if (flat(p.p, p.goal) < .4f) {  // entra: otro saldra mas tarde
        ++stats.indoors;
        p.st = PedDo::Through, p.t = 0;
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
        atDoor(i, b, 0, &p.goal);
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
      if (flat(p.p, p.goal) < .4f && board(i, p.mate, 0, false)) return;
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
      if (p.caido >= 0) return;                   // lo lleva la fisica de personajes
      p.v = p.v * (1 - fminf(1, dt * 2.4f));
      p.p.x += p.v.x * dt, p.p.z += p.v.z * dt;
      c_->push(p.p, .28f, .8f);
      GroundHit g;
      if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y += clampf(g.y - p.p.y, -dt * 6, dt * 6);
      const float lie = p.hp <= 0 ? 15 : 2.6f;  // aturdido: tarda en levantarse
      if (p.t > lie && p.body.anim == Anim::Fall) p.body.set(Anim::Rise);
      p.body.settle();
      if (p.t > lie + gestureTime(Anim::Rise)) {
        alzado(i);
      }
      p.body.update(dt, 0);
      return;
    }
    case PedDo::Aboard: case PedDo::Board: case PedDo::Alight: case PedDo::Through: case PedDo::Emerge: return;
    case PedDo::Startle: {  // un instante de sorpresa, mirando que pasa
      p.v = {};
      const float a = atan2f(p.scene.x - p.p.x, p.scene.z - p.p.z);
      p.yaw = wrap(p.yaw + wrap(a - p.yaw) * fminf(1, dt * 7));
      if ((p.t -= dt) > 0) break;
      p.st = p.then, p.jam = p.side2 = 0;
      const float r = rng_.f();
      switch (p.then) {
        case PedDo::Watch: p.t = 6 + 7 * r, ++stats.watched; break;
        case PedDo::Cower: p.t = 4 + 3 * r, ++stats.cowered; break;
        case PedDo::Call: p.t = 3.2f + 1.4f * r, p.gear = G_PHONE; break;
        case PedDo::Shelter: p.t = 14, ++stats.sheltered; break;
        default: p.st = PedDo::Panic, p.t = 5 + 5 * r, p.goal = p.p, ++stats.fled; break;
      }
      break;
    }
    case PedDo::Panic:
      runFrom(p, dt, near);
      if ((p.t -= dt) <= 0) p.scare = 1, resume(p);
      break;
    case PedDo::Shelter:  // corre a meterse en un local
      go(p, p.goal, 4.4f + p.pace * .4f, dt, near);
      if (flat(p.p, p.goal) < .6f) {
        p.st = PedDo::Through, p.haste = true, p.t = 0;
        return;
      }
      if ((p.t -= dt) <= 0) p.st = PedDo::Panic, p.t = 3;
      break;
    case PedDo::Cower:
      p.v = {};
      rest = Anim::Cower;
      if ((p.t -= dt) <= 0) p.st = PedDo::Panic, p.t = 4 + 3 * rng_.f(), ++stats.fled;
      break;
    case PedDo::Watch: case PedDo::Call: {
      const V3 d = p.p - p.scene;
      const float r = sqrtf(d.x * d.x + d.z * d.z);
      if (r < 7.5f && p.st == PedDo::Watch) {  // retrocede sin dejar de mirar
        if (r > .1f) p.p.x += d.x / r * dt * 1.3f, p.p.z += d.z / r * dt * 1.3f;
        if (near) c_->push(p.p, .24f, 1.7f);
      }
      p.v = {};
      p.yaw = wrap(p.yaw + wrap(atan2f(-d.x, -d.z) - p.yaw) * fminf(1, dt * 6));
      rest = p.st == PedDo::Call ? Anim::Phone : fmodf(p.t + i, 5) < 2 ? Anim::Talk : Anim::Idle;
      if ((p.t -= dt) > 0) break;
      if (p.st == PedDo::Call) {
        p.gear = 0, ++stats.calls;
        if (ncalled < 4) called[ncalled++] = (int16_t)i;
        p.st = PedDo::Panic, p.t = 4;
      } else
        resume(p);
      break;
    }
    case PedDo::Agent: {
      const float d = flat(p.p, p.goal);
      if (p.pace > .1f && d > p.halt) {
        V3 to = p.goal;
        if (p.side2 != 0) {  // rodea lo que tapa el paso
          const V3 u = norm(V3{to.x - p.p.x, 0, to.z - p.p.z} + V3{1e-4f, 0, 0});
          to = p.p + V3{u.z, 0, -u.x} * (p.side2 > 0 ? 2.5f : -2.5f) + u * .8f;
          p.side2 += p.side2 > 0 ? -dt : dt;
          if (fabsf(p.side2) < dt * 1.5f) p.side2 = 0;
        }
        go(p, to, p.pace, dt, near);
        if (near) v_->pushParked(p.p, .25f);
        const float want = p.pace * dt;
        p.jam = flat(p.p, was) < want * .35f ? p.jam + dt : fmaxf(0, p.jam - dt);
        if (p.jam > .35f && p.side2 == 0) p.side2 = (rng_.f() < .5f ? 1.f : -1.f) * rng_.r(.6f, 1.5f), p.jam = 0;
      } else {
        p.v = {};
        const V3 q = p.scene - p.p;
        if (q.x * q.x + q.z * q.z > .02f) p.yaw = wrap(p.yaw + wrap(atan2f(q.x, q.z) - p.yaw) * fminf(1, dt * 9));
        if (near) {
          GroundHit g;
          if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y += clampf(g.y - p.p.y, -dt * 6, dt * 6);
        }
      }
      rest = p.pose;
      break;
    }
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
  if (near && p.st != PedDo::Sit && p.st != PedDo::Talk && p.st != PedDo::Scripted && !(p.st == PedDo::Agent && p.pose == Anim::Cuffing)) {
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
  else p.body.set(p.body.anim == Anim::Rise && !p.body.over() ? Anim::Rise : rest);
  p.body.track(p.p, p.yaw, dt, p.n);
  p.body.update(dt, fminf(moved, 6.5f));
}

void Crowd::alzado(int i) {
  Ped& p = ped[i];
  p.v = {}, p.scare = 1, p.hp = fmaxf(p.hp, 40), p.cool = 1, p.caido = -1;
  if (p.stay) p.st = PedDo::Scripted, p.t = 0;    // uno de la historia sigue en su papel
  else if (p.role != Role::Civil || p.foe != kNobody) p.st = PedDo::Agent, p.goal = p.p;
  else resume(p);
}
// Huida: se aleja a tramos cortos, sin linea recta perfecta, y si topa con algo tuerce.
void Crowd::runFrom(Ped& p, float dt, bool near) {
  p.side2 -= dt;
  if (p.side2 <= 0 || flat(p.p, p.goal) < .8f || p.jam > .3f) {
    const V3 d = p.p - p.scene;
    float a = atan2f(d.x, d.z) + rng_.r(-.45f, .45f);
    if (p.jam > .3f) a += (p.id & 1 ? 1.3f : -1.3f), p.jam = 0;
    p.goal = p.p + V3{sinF(a), 0, cosF(a)} * 7.f;
    p.side2 = rng_.r(.9f, 1.8f);
  }
  const V3 was = p.p;
  const float sp = 3.6f + p.pace;
  go(p, p.goal, sp, dt, near);
  if (near && flat(p.p, was) < sp * dt * .3f) p.jam += dt;
}
// ---- Puertas de los locales ----
void Crowd::pass(Ped& p, float dt) {
  const WPoi& q = w_->poi[p.ride];
  const V3 f{sinF(q.yaw), 0, cosF(q.yaw)};
  const bool in = p.st == PedDo::Through;
  V3 sill;
  p.t += dt;
  if (!doors || !doors->sill(p.ride, &sill)) {  // un puesto sin puerta
    if (in) drop(p);
    else resume(p);
    return;
  }
  const V3 end = in ? sill + f * .8f : V3{q.x, q.y, q.z};
  const float wait = in ? (p.haste || doors->open(p.ride) > .6f ? .12f : .52f) : .45f;
  if (p.t < wait) {
    p.v = {};
    if (in) p.yaw = wrap(p.yaw + wrap(q.yaw - p.yaw) * fminf(1, dt * 12));
    if (in && !p.haste && wait > .3f) p.body.set(Anim::DoorPull);
    if (!in || p.haste || p.t > .20f) doors->use(p.ride, 1.1f);
    p.body.track(p.p, p.yaw, dt), p.body.update(dt, 0);
    return;
  }
  doors->use(p.ride, .35f);
  const V3 d{end.x - p.p.x, 0, end.z - p.p.z};
  const float l = len(d), sp = p.haste ? 3.8f : fmaxf(1.2f, p.pace);
  if (l < .12f || p.t > 5) {
    if (in) return drop(p);
    p.ride = -1;
    resume(p);
    return;
  }
  const float k = fminf(1, sp * dt / l);
  p.p.x += d.x * k, p.p.z += d.z * k;
  p.p.y += (end.y - p.p.y) * fminf(1, dt * 8);
  p.v = d * (sp / l);
  p.yaw = wrap(p.yaw + wrap(atan2f(d.x, d.z) - p.yaw) * fminf(1, dt * 10));
  p.body.set(Anim::Move), p.body.track(p.p, p.yaw, dt), p.body.update(dt, sp);
}
// ---- Subir y bajar de un vehiculo ----
int Crowd::alight(Role r, const Look& l, int car, int seat, bool haste) {
  const int i = agent(r, l, (*v_)[car].p, (*v_)[car].yaw);
  if (i < 0) return -1;
  ped[i].body.style = styleOf(l, false);
  getOff(i, car, seat, haste);
  return i;
}
int Crowd::dropOff(int car, int seat) {
  const V3 at = (*v_)[car].p;
  const int who = folk.pick(at, rng_.u(), w_->zoneAt(at.x, at.z)), i = who < 0 ? -1 : alloc(who);
  if (i >= 0) getOff(i, car, seat, false), ++stats.dropped;
  return i;
}
void Crowd::getOff(int i, int car, int seat, bool haste) {
  Ped& p = ped[i];
  p.st = PedDo::Alight, p.ride = (int16_t)car, p.place = (uint8_t)seat, p.haste = haste, p.t = .001f;
  Boarded b;
  gp4::board((*v_)[car], cabin((*v_)[car], seat), true, 0, haste, b);
  p.p = b.p, p.yaw = b.yaw;
  p.body.pose(b.j, 1), p.body.cur = p.body.from = b.j;  // aparece ya sentado, como iba
}
bool Crowd::atDoor(int i, int car, int seat, V3* at) const {
  const Vehicle& c = (*v_)[car];
  const Cabin s = cabin(c, seat);
  V3 q = c.frame().point({s.side * s.stand.x, 0, s.stand.z});
  if (at) *at = q;
  return flat(ped[i].p, q) < .34f && fabsf(ped[i].p.y - q.y) < 1.2f;
}
bool Crowd::board(int i, int car, int seat, bool haste) {
  Ped& p = ped[i];
  const Vehicle& c = (*v_)[car];
  const Cabin s = cabin(c, seat);
  // Se coloca de cara a la puerta sin saltos: lo que falte de giro lo funde la propia postura
  const float to = wrap(c.yaw - s.side * (s.moto ? 0 : PI / 2));
  if (fabsf(wrap(to - p.yaw)) > .5f) {
    p.yaw = wrap(p.yaw + clampf(wrap(to - p.yaw), -.22f, .22f));
    return false;
  }
  p.st = PedDo::Board, p.ride = (int16_t)car, p.place = (uint8_t)seat, p.haste = haste, p.t = 0;
  p.v = {}, p.kick = {}, p.actT = 0, p.scene = p.p;
  return true;
}
void Crowd::ride(Ped& p, float dt) {
  Vehicle& c = (*v_)[p.ride];
  const bool out = p.st == PedDo::Alight;
  const Cabin s = cabin(c, p.place);
  const float T = boardTime(s, out, p.haste);
  p.t += dt;
  if (c.mode == CarMode::None || (fabsf(c.speed()) > 2.5f && !(out && p.t < .2f))) {  // el coche se ha ido: se queda donde este
    p.st = PedDo::Agent, p.goal = p.p, p.ride = -1, p.body.settle();
    if (p.stay) p.st = PedDo::Scripted, p.t = 0;
    else if (p.role == Role::Civil) resume(p);
    return;
  }
  Boarded b;
  gp4::board(c, s, out, p.t, p.haste, b);
  if (s.door >= 0) c.setDoor(s.door, p.t < .5f ? fmaxf(b.door, c.door[s.door]) : b.door);  // quiza ya estaba abierta
  if (!out && p.t < .25f) {  // los ultimos centimetros hasta el sitio exacto
    const float k = p.t / .25f;
    b.p = lerp(p.scene, b.p, k);
  }
  p.p = b.p, p.yaw = wrap(b.yaw);
  p.body.pose(b.j, dt);
  if (p.t < T) return;
  if (!out && p.stay) {
    p.st = PedDo::Aboard;
    return;
  }
  if (!out) {
    if (nboarded < 6) boarded[nboarded++] = {p.ride, p.place, p.badge, p.role, p.folk, p.unit, p.look};
    drop(p);
    return;
  }
  GroundHit g;
  if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y = g.y, p.n = g.n;
  p.ride = -1, p.body.settle();
  p.goal = p.p, p.scene = c.p, p.t = 0;
  if (p.stay) {
    p.st = PedDo::Scripted;
    if (p.queued) p.queued = false, walkTo((int)(&p - ped), p.home, 1.6f);
  }
  else if (p.queued) {
    p.queued = false;
    if (p.then == PedDo::Down) p.st = PedDo::Down, p.v = p.kick * .6f, p.kick = {}, p.body.set(Anim::Fall);
    else if (p.then == PedDo::Agent) p.st = PedDo::Agent;
    else p.st = PedDo::Idle, react((int)(&p - ped), p.then, c.p, .1f);
  } else if (p.role == Role::Civil) resume(p);
  else p.st = PedDo::Agent;
}
void Crowd::offSeat(Ped& p) {
  p.p = p.p + V3{sinF(p.yaw), 0, cosF(p.yaw)} * kSeatBack;
  p.p.y -= .02f;
  p.body.shift({0, 0, -kSeatBack});
  p.st = PedDo::Perch, p.edge = -1;
  p.body.set(Anim::StandUp), p.body.fade = 1;
}
int Crowd::benchNear(V3 q, float maxD, V3* at, float* yaw) const {
  const int s = WorldData::sectorAt(q.x, q.z);
  if (s < 0) return -1;
  for (uint32_t j = w_->propOf[s]; j < w_->propOf[s + 1]; ++j) {
    const WProp& b = w_->prop[j];
    if (b.kind != (int)PropKind::Bench) continue;
    const V3 o = WorldData::propPos(b);
    if (flat(o, q) > maxD || fabsf(o.y - q.y) > 1.5f) continue;
    bool busy = false;
    for (const Ped& k : ped) busy |= k.on && (k.st == PedDo::Sit || k.st == PedDo::Perch || k.st == PedDo::ToSeat) && flat(k.p, o) < 3.2f && (k.st == PedDo::ToSeat || flat(k.p, o) < 1.4f);
    if (busy) continue;
    *at = o, *yaw = b.yaw * (2 * PI / 256);
    return (int)j;
  }
  return -1;
}
void Crowd::react(int i, PedDo how, V3 at, float delay) {
  Ped& p = ped[i];
  if (p.st == PedDo::Alight) {  // primero termina de bajar
    p.queued = true, p.then = how;
    return;
  }
  if (p.st == PedDo::Board) return;
  if (p.st == PedDo::Sit) offSeat(p);
  p.gear = 0, p.mate = -1;
  p.scene = at, p.then = how, p.t = delay;
  p.st = PedDo::Startle;
  if (how != PedDo::Shelter) return;
  float best = 34;  // el local abierto mas cercano, si no hay que pasar por el incidente
  int k = -1;
  for (int j = 0; j < w_->npoi; ++j) {
    const V3 q{w_->poi[j].x, w_->poi[j].y, w_->poi[j].z};
    if (const float d = flat(q, p.p); w_->poi[j].interior >= 0 && d < best && flat(q, at) > d * .8f) best = d, k = j;
  }
  if (k < 0) p.then = PedDo::Panic;
  else p.ride = (int16_t)k, p.goal = {w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
}
void Crowd::alarm(V3 at, float radius, int except) {
  for (int i = 0; i < kMax; ++i) {
    Ped& p = ped[i];
    if (i == except || !p.up() || p.role != Role::Civil || !p.calm() || p.st == PedDo::Scripted) continue;
    const float d = flat(p.p, at);
    if (d > radius || fabsf(p.p.y - at.y) > 5) continue;
    // Caracter fijo por persona; de cerca pesa mas el miedo.
    const float brave = (p.folk >= 0 ? folk.temper(p.folk, 1) : .5f) - (d < 7 ? .25f : 0) + rng_.r(-.12f, .12f);
    const PedDo how = brave > .76f ? PedDo::Watch : brave > .62f ? PedDo::Call : brave > .44f ? PedDo::Shelter : brave > .20f && d < 24 ? PedDo::Cower : PedDo::Panic;
    if (p.folk >= 0) folk.remember(p.folk, Memory::SawCrime, day_);
    if (d < 16 && rng_.f() < .45f) p.mute = 0, say(i, Say::Scared);
    react(i, how, at, .08f + d * .018f + rng_.r(0, .35f));
  }
}
int Crowd::evict(V3 from) {
  float far = 0;
  int i = -1;
  for (int k = 0; k < kMax; ++k)
    if (ped[k].on && ped[k].role == Role::Civil && ped[k].foe == kNobody && !ped[k].riding() && !ped[k].passing() && ped[k].st != PedDo::Scripted && ped[k].st != PedDo::Aboard && flat(ped[k].p, from) > far) far = flat(ped[k].p, from), i = k;
  if (i >= 0) drop(ped[i]);
  return i;
}
int Crowd::agent(Role r, const Look& l, V3 q, float yaw) {
  int i = alloc(-1);
  if (i < 0) {
    if (evict(q) < 0) return -1;
    i = alloc(-1);
  }
  Ped& p = ped[i];
  p.role = r, p.look = l;
  p.p = p.goal = q, p.yaw = yaw;
  p.scene = q + V3{sinF(yaw), 0, cosF(yaw)};
  p.st = PedDo::Agent;
  p.hp = r == Role::Special ? 120 : r == Role::Police ? 90 : r == Role::Crew ? 75 : 60;
  p.talkable = r == Role::Civil;
  return i;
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
    if (p.st == PedDo::Agent || p.riding() || p.passing() || (p.st == PedDo::Down && p.role != Role::Civil)) {  // los dirige game/crime, pero ocupan sitio: el total no crece
      ++n;
      continue;
    }
    const float d = flat(p.p, c.focus);
    if (d > 128 || (n >= want + 3 && d > 45 && hidden(c, p.p))) drop(p);
    else ++n;
  }
  spawnT_ -= dt;
  if (spawnT_ > 0 || n >= want) return;
  spawnT_ = .12f;
  const float r = rng_.f(), day = c.hour > 7 && c.hour < 22 ? 1.f : .3f;
  auto call = [&](V3 at) { const int who = folk.pick(at, rng_.u(), w_->zoneAt(at.x, at.z)); return who < 0 ? -1 : alloc(who); };
  // Alguien sale de un local
  if (r < .12f * day) {
    const int k = rng_.i(w_->npoi);
    const V3 q{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
    const float d = flat(q, c.focus);
    if (w_->poi[k].interior < 0 || d > 90 || d < 8) return;
    const int i = call(q);
    if (i < 0) return;
    ped[i].p = q, ped[i].yaw = wrap(w_->poi[k].yaw + PI);
    if (V3 s; doors && doors->sill(k, &s)) {  // sale de verdad por la puerta
      ped[i].p = s + V3{sinF(w_->poi[k].yaw), 0, cosF(w_->poi[k].yaw)} * .7f;
      ped[i].st = PedDo::Emerge, ped[i].ride = (int16_t)k, ped[i].t = 0;
      return;
    }
    if (!hidden(c, q)) return drop(ped[i]);
    resume(ped[i]);
    return;
  }
  const float a = rng_.r(0, 2 * PI), rd = rng_.r(c.fill ? 5 : 24, 96);
  const V3 q{c.focus.x + cosF(a) * rd, c.focus.y, c.focus.z + sinF(a) * rd};
  // Sentado en un banco
  if (r < .30f && c.rain < .3f) {
    const int s = WorldData::sectorAt(q.x, q.z);
    if (s < 0) return;
    for (uint32_t j = w_->propOf[s]; j < w_->propOf[s + 1]; ++j) {
      const WProp& b = w_->prop[j];
      if (b.kind != (int)PropKind::Bench || rng_.f() < .5f) continue;
      const float ya = b.yaw * (2 * PI / 256);
      const V3 at = WorldData::propPos(b);
      bool busy = !hidden(c, at) || flat(at, c.focus) > 110;
      for (const Ped& o : ped) busy |= o.on && flat(o.p, at) < 1.6f;
      if (busy) continue;
      const int pair = rng_.f() < .4f ? 2 : 1;
      int first = -1;
      for (int k = 0; k < pair; ++k) {
        const int mate = first >= 0 && ped[first].folk >= 0 ? folk.friendOf(ped[first].folk, (int)(rng_.u() & 1)) : -1;
        const int i = mate >= 0 && folk.memo[mate].slot < 0 ? alloc(mate) : call(at);  // se sienta con alguien de los suyos
        if (i < 0) return;
        if (first < 0) first = i;
        Ped& p = ped[i];
        p.st = PedDo::Sit;
        p.yaw = ya;
        const float side = pair == 2 ? (k ? .42f : -.42f) : 0;
        p.p = at + V3{sinF(ya) * .02f + cosF(ya) * side, .02f, cosF(ya) * .02f - sinF(ya) * side};
        p.home = at + V3{sinF(ya) * .8f, 0, cosF(ya) * .8f};
        p.t = rng_.r(30, 120);
        p.body.anim = Anim::Sit;
        p.body.update(.01f, 0);
      }
      return;
    }
    return;
  }
  // Parque, playa o monte: pasean a su aire, solos o en grupo
  uint8_t mat;
  const int zone = w_->zoneAt(q.x, q.z);
  if (const bool wild = zone == WZ_FOREST || zone == WZ_MOUNTAIN || zone == WZ_PARK; r < .62f && c.rain < .5f && open(q, mat) && mat != GM_SIDEWALK && (!wild || rng_.f() < .12f)) {
    GroundHit g;
    V3 at = q;
    if (c_->ground(q.x, q.z, q.y + 2.5f, g)) at.y = g.y;
    if (!hidden(c, at)) return;
    const int m = rng_.f() < .4f ? 2 + rng_.i(2) : 1;
    int first = -1;
    for (int j = 0; j < m; ++j) {
      const int mate = first >= 0 && ped[first].folk >= 0 ? folk.friendOf(ped[first].folk, j - 1) : -1;
      const int i = mate >= 0 && folk.memo[mate].slot < 0 ? alloc(mate) : call(at);
      if (i < 0) return;
      Ped& p = ped[i];
      const float t = (float)j * 2 * PI / (float)m + a;
      p.p = m > 1 ? at + V3{sinF(t) * .7f, 0, cosF(t) * .7f} : at;
      c_->push(p.p, .3f, 1.6f);
      p.yaw = wrap(m > 1 ? t + PI : rng_.r(0, 6));
      p.home = p.goal = at;
      if (m > 1) {
        p.st = PedDo::Talk, p.t = rng_.r(25, 80), p.mate = -1;
        if (first >= 0) p.mate = (int16_t)first, ped[first].mate = (int16_t)i;
      } else
        p.st = PedDo::Roam, p.t = rng_.f() < .5f ? rng_.r(4, 20) : 0;
      if (first < 0) first = i;
    }
    return;
  }
  float s, lat;
  const int e = w_->nearestEdge(q.x, q.z, 40, &s, &lat);
  if (e < 0) return;
  const WEdge& E = w_->edge[e];
  if (E.sw <= 0 || s < E.trimA + 4 || s > E.len - E.trimB - 4) return;
  if (E.special && s > E.spA - 2 && s < E.spB + 2) return;
  const V3 spot = w_->along(e, s, 0);
  if (fabsf(spot.y - c.focus.y) > 30 && !c.fill) return;
  const int i = call(spot);
  if (i < 0) return;
  Ped& p = ped[i];
  p.edge = (int16_t)e, p.s = s;
  p.side = rng_.f() < .5f ? 1 : -1, p.dir = rng_.f() < .5f ? 1 : -1;
  p.p = onPath(p, s);
  if (!hidden(c, p.p)) {
    drop(p);
    return;
  }
  V3 d;
  w_->along(e, s, 0, &d);
  p.yaw = atan2f(d.x * p.dir, d.z * p.dir);
  if (rng_.f() < .3f && p.folk >= 0) {  // en compania de los suyos
    const int mate = folk.friendOf(p.folk, rng_.i(3)), k = mate >= 0 && folk.memo[mate].slot < 0 ? alloc(mate) : -1;
    if (k >= 0) {
      Ped& o = ped[k];
      o.edge = p.edge, o.s = s, o.side = p.side, o.dir = p.dir, o.yaw = p.yaw, o.pace = p.pace;
      o.u = p.u > .5f ? p.u - .5f : p.u + .5f;
      o.p = onPath(o, s);
    }
  }
}
void Crowd::update(float dt, const Context& c) {
  ++frame_;
  nrun = ncalled = nutter = nboarded = 0;
  day_ = c.day;
  folk.update(c.hour, c.day, c.focus);
  stats.active = stats.near = 0;
  for (int i = 0; i < kMax; ++i) {
    if (!ped[i].on || ped[i].st == PedDo::Aboard) continue;
    ++stats.active;
    const float d = flat(ped[i].p, c.focus);
    const bool near = d < 46;
    stats.near += near;
    if (!near && ((frame_ + i) & 1)) continue;  // lejos: un frame de cada dos y sin colisiones
    step(i, near ? dt : dt * 2, c, near);
  }
  // Pasajeros que bajan del autobus
  if (frame_ % 40 == 0)
    for (int k = 0; k < t_->nstops(); ++k) {
      const int b = t_->busAt(k);
      if (b < 0 || t_->driver(b).pause < 3 || flat((*v_)[b].p, c.focus) > 70 || rng_.f() < .5f) continue;
      const int who = folk.pick((*v_)[b].p, rng_.u(), w_->zoneAt((*v_)[b].p.x, (*v_)[b].p.z)), i = who < 0 ? -1 : alloc(who);
      if (i < 0) break;
      getOff(i, b, 2, false);  // por la puerta de en medio
    }
  populate(dt, c);
  for (int k = 0; c.fill && k < 10; ++k) spawnT_ = 0, populate(0, c);
}
void Crowd::draw(Gfx& g, WorldView& w, People& q) const {
  for (int i = 0; i < kMax; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Aboard || (sceneOnly && p.st == PedDo::Scripted && !p.extra)) continue;
    if (const Accidentado* a = acc && p.caido >= 0 ? acc->de(p.caido) : nullptr) {
      Face f = p.face;
      f.eye = a->enElAire() ? 6 : a->st < CharState::Recovery ? 5 : 0, f.mouth = a->enElAire() ? 3 : 0, f.turn = f.tilt = 0;
      q.draw(g, w, p.look, a->j, a->m, w.lampBoost(p.p), false, 0, &f), q.shade(g, w, a->p, c_);
      continue;
    }
    q.draw(g, w, p.look, p.body.cur, translate(p.p) * rotY(p.yaw), w.lampBoost(p.p), p.st != PedDo::Sit, inHand(p.body, p.gear), &p.face, p.body.hold.grip);
  }
}
int Crowd::obstacles(Obstacle* o, int max) const {
  int n = 0;
  for (int i = 0; i < kMax && n < max; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Sit || p.st == PedDo::Aboard) continue;
    const bool road = p.st == PedDo::Cross || p.st == PedDo::Down || p.st == PedDo::Dodge || p.st == PedDo::Flee || p.st == PedDo::ToBus || p.st == PedDo::Scripted || (p.st >= PedDo::Startle && p.st != PedDo::Watch && p.st != PedDo::Call);
    if (road) o[n++] = {p.p, p.v, .3f, -1, true};
  }
  return n;
}
int Crowd::nearest(V3 q, float maxD) const {
  int b = -1;
  for (int i = 0; i < kMax; ++i) {
    const Ped& p = ped[i];
    if (!p.on || !p.talkable || p.st == PedDo::Down || p.st == PedDo::Dodge || p.st == PedDo::Cross || p.st == PedDo::ToBus || p.st >= PedDo::Aboard) continue;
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
  p.gaze = time, p.close = p.block = p.tail = 0, p.stage = 0;
}
int Crowd::script(const Look& l, V3 q, float yaw) {
  int i = alloc(-1);
  if (i < 0) {  // sin hueco: cede el suyo el peaton mas lejano
    if (evict(q) < 0) return -1;
    i = alloc(-1);
  }
  Ped& p = ped[i];
  p.look = l;
  p.p = q, p.yaw = yaw;
  p.st = PedDo::Scripted;
  p.stay = p.empty = true;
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
  ped[i].stay = false;
  if (ped[i].st == PedDo::Aboard) drop(ped[i]);
  else resume(ped[i]);
}
}  // namespace gp4
