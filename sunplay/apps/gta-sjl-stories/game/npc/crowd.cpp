#include "game/npc/crowd.h"
#include <algorithm>
#include "game/hvde/npc_bridge.h"
#include "game/npc/dialogo.h"
#include "game/npc/multitud.h"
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

void Crowd::pageOut(int slot) {
  for (Ped& p : ped) if (p.on && p.edge >= 0 && p.edge / WorldData::kE == slot && p.st != PedDo::Scripted) drop(p);   // a 300 m: nadie lo ve
}
bool Crowd::begin(WorldData* w, const Collision* c, Vehicles* v, Traffic* t, uint32_t seed) {
  w->use(this);
  w_ = w, c_ = c, v_ = v, t_ = t;
  rng_ = Rng(seed);
  if (!folk.begin(w)) return false;
  ninside = 0, clear();
  return true;
}
bool Crowd::supplied() const { return multitud && multitud->on && multitud->g; }
void Crowd::clear() {
  for (auto& p : ped) drop(p), p = Ped{};
  if (supplied()) multitud->clear(*this);
  leaveRoom();
  stats = Stats{};
  hitCount = nrun = ncalled = 0;
}
float Crowd::walkLat(int e, float u) const {
  const WEdge& E = w_->edge[e];
  return pasoLibre(E, u);  // libre de farolas y arboles
}
V3 Crowd::onPath(const Ped& p, float s) const {
  if (p.edge < 0) return p.p;                    // se ha quedado sin acera (lo que habia se ha descargado): su sitio es donde esta
  V3 q = w_->along(p.edge, s, p.side * walkLat(p.edge, p.u));
  q.y += .14f;
  return q;
}
void Crowd::drop(Ped& p) {
  if (p.on && p.folk >= 0 && folk.memo) folk.memo[p.folk].slot = -1, folk.vida[p.folk].cuerpo = 0;
  p.on = false, p.lead = -1, p.party = 0;
}
bool Crowd::incarnate(int i, int who) {
  Vida& v = folk.vida[who];
  if (v.cuerpo || v.busy == (uint8_t)Busy::Inside) return false;
  if (const int c = folk.car(who); c >= 0 && v_->fleet.car[c].st == Fleet::St::Light) return false;   // va conduciendo lejos de aqui
  ped[i].folk = (int16_t)who, folk.memo[who].slot = (int16_t)i;
  v.cuerpo = 1, v.busy = (uint8_t)Busy::Free;
  return true;
}
void Crowd::enter(int who) {
  if (who < 0 || ninside >= kInside || !folk.free(who)) return;
  folk.vida[who].busy = (uint8_t)Busy::Inside, inside[ninside++] = (int16_t)who;
}
void Crowd::leaveRoom() {
  for (int k = 0; k < ninside; ++k) if (Vida& v = folk.vida[inside[k]]; v.busy == (uint8_t)Busy::Inside) v.busy = (uint8_t)Busy::Free;
  ninside = 0;
}
void Crowd::verify() {
  for (int n = 0, i = folk.turn(); n < Folk::kSlice; ++n) {
    if (i >= Folk::kPeople) i = 0;
    Vida& v = folk.vida[i];
    bool ok = !v.busy;
    if (v.busy == (uint8_t)Busy::Inside) for (int k = 0; k < ninside; ++k) ok |= inside[k] == i;
    if (v.busy == (uint8_t)Busy::Wheel) if (const int c = folk.car(i); c >= 0 && v_->fleet.car[c].st == Fleet::St::Light) ok = true;
    if (!ok && v.busy != (uint8_t)Busy::Inside)
      for (int k = 0; k < Vehicles::kMax && !ok; ++k) if (const Vehicle& q = (*v_)[k]; q.mode != CarMode::None) ok = v.busy == (uint8_t)Busy::Wheel ? q.who == i && q.driver : q.con == i && q.mate;
    if (!ok) v.busy = (uint8_t)Busy::Free;
    ++i;
  }
}
void Crowd::say(int i, Say s, float delay) {
  Ped& p = ped[i];
  if (!boca || p.mute > 0 || flat(p.p, eye_) > 30) return;
  // Sale de el, no de una pregunta del jugador: se oye, pero no se escribe
  if (boca->dice(sayCase(s), boca->peaton(i), Canal::Calle, s == Say::Hello || s == Say::Answer || s == Say::Goodbye ? Prio::Calle : s == Say::Scared || s == Say::Hurt || s == Say::Help ? Prio::Suceso : Prio::Trato, delay)) p.mute = 2.5f;
}
int Crowd::alloc(int who) {
  for (int i = 0; i < kMax; ++i)
    if (!ped[i].on) {
      ped[i] = Ped{};
      Ped& p = ped[i];
      p.on = true;
      p.id = ids_++;
      p.folk = -1;
      if (who >= 0 && !incarnate(i, who)) return p.on = false, -1;
      if (who >= 0) {
        p.look = folk.look(who);
        p.empty = folk.memo[who].last == (uint8_t)Memory::Robbed && folk.memo[who].day == (uint8_t)day_;
        p.pace = 1.12f + .6f * folk.temper(who, 4) - (folk.elder(who) ? .28f : 0);
        p.id = (uint32_t)who * 64u + (p.id & 63);
        p.dest = folk.goal(who, hour_, day_);
        const Doing d = (Doing)folk.vida[who].doing;
        p.jog = folk.has(who, H_SPORTY) && folk.age(who) < 66 && folk.vida[who].cita == 0xFFFF && ((hour_ > 6.3f && hour_ < 9.6f) || (hour_ > 17.4f && hour_ < 20.6f)) && (d == Doing::Home || d == Doing::Stroll || d == Doing::Fun);
        if (p.jog) p.pace = 2.6f + .7f * folk.temper(who, 4), p.dest = {};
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
  if (r < .66f && pv > 1.7f && p.mute <= 0) {     // se lo ha llevado por delante
    p.gaze = 1.6f, say(i, Say::Bump);
    return;
  }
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
  if (to == 2 && p.id % 3) say(i, Say::Look);    // se ha dado cuenta de que lo miran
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
    V3 q = p.p;
    c_->push(q, .24f, 1.7f);
    const V3 o{q.x - p.p.x, 0, q.z - p.p.z};     // si se ha metido en un estorbo, sale en unas cuantas imagenes, no de un salto
    const float r2 = o.x * o.x + o.z * o.z;
    p.p = r2 > .09f ? p.p + o * (.3f / sqrtf(r2)) : q;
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
  const int m = t_->lanes.around(n, arm, out);   // la calle de al lado: se llega sin pisar la calzada
  bool cross = rng_.f() < .45f;
  if (p.dest.type >= 0 && N.narms > 1) {
    // Con un destino, elige la calle que mas lo acerca. Cada uno tiene sus manias: dos personas no van siempre por el mismo sitio
    int want = -1;
    float bd = 1e12f;
    for (int z = 0; z < N.narms; ++z) {
      const int ar = w_->arm[N.firstArm + z], e2 = ar >> 1;
      const WEdge& F = w_->edge[e2];
      if (F.sw <= 0) continue;
      const WNode& q = w_->node[ar & 1 ? F.a : F.b];
      const float dx = q.x - p.dest.p.x, dz = q.z - p.dest.p.z, d = (sqrtf(dx * dx + dz * dz) + .35f * F.len + 20) * (.86f + .28f * vi::hash01(p.id >> 6, (uint32_t)(n * 8 + z))) * (e2 == p.edge ? 1.4f : 1);
      if (d < bd) bd = d, want = z;
    }
    if (want == arm && p.hops < 2) {
      p.dir = (int8_t)-p.dir, p.st = PedDo::Walk, ++p.hops;
      return;
    }
    cross = want >= 0 && want != m && p.hops < 3;
  }
  if (N.narms >= 3 && (N.type == WN_SIGNAL || N.type == WN_STOP) && E.sw > 0 && cross && !(quiet_ && supplied() && (p.id + p.hops) % 5)) {   // en mision cruzan tantos como en la 1.4.0, no cinco veces mas: si no, los coches se paran a cada paso
    ++p.hops;
    p.st = PedDo::WaitCross;  // cruza este mismo brazo
    p.next = (int16_t)n, p.nside = (int8_t)arm;
    p.t = 0;
    const float s = end ? E.len - E.trimB - 3 : E.trimA + 3;
    p.goal = w_->along(p.edge, s, p.side * (E.hw + .55f));
    p.goal.y += .14f;
    return;
  }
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
  p.gear = 0, p.foe = kNobody, p.vit = -1, p.why = 0;
  if (p.lead >= 0 && ped[p.lead].on && ped[p.lead].party == p.party) {   // vuelve con los suyos
    p.st = PedDo::With, p.t = 0;
    return;
  }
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
  const bool todos = p.st == PedDo::Agent || p.st == PedDo::Panic;
  for (const Cerca *w = rueda_, *const e = rueda_ + nrueda_; w != e; ++w) {
    const V3 d{p.p.x - w->x, 0, p.p.z - w->z};
    if (d.x * d.x + d.z * d.z > 26 * 26 || (w->parked && !todos) || fabsf(w->y - p.p.y) > 3) continue;
    const int k = w->id;
    const Vehicle& q = (*v_)[k];
    if (q.libre && q.air && q.p.y > p.p.y + 1.8f) continue;   // le pasa por encima
    const CarDims& D = Vehicles::dims(q.kind);
    const float sp = sqrtf(q.v.x * q.v.x + q.v.z * q.v.z);
    const auto [sn, cs] = sinCos(q.yaw);
    const V3 f{sn, 0, cs}, s{cs, 0, -sn};
    const float along = d.x * f.x + d.z * f.z, lat = d.x * s.x + d.z * s.z;
    const float hx = D.width * .5f + .22f, hz = D.length * .5f + .22f;
    if (fabsf(lat) < hx && fabsf(along) < hz) {
      // En los pasajes la gente camina junto al carro: rozarla despacio la aparta (y salta), no es un atropello
      const bool roce = sp < 3.4f || (sp < 7.5f && hx - fabsf(lat) < .42f);
      if (!roce && q.mode != CarMode::Rail) {  // golpe: cae y luego se levanta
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
      const float px = hx - fabsf(lat), pz = hz - fabsf(along), most = fminf(.3f, .12f + sp * dt * 1.5f);  // poco a poco: nada de saltos
      if (sp > 2.6f && px < pz) p.kick = s * (lat > 0 ? 5.5f : -5.5f);   // pasaba deprisa: se quita de un salto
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
      if (p.id & 1) say(i, Say::Warn);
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
  if (p.st == PedDo::Rope) return;               // cuelga del helicoptero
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
      if (p.dest.type >= 0 && (frame_ + i) % 8 == 0 && flat(p.p, p.dest.p) < (p.dest.id < 0 ? 2.5f : p.dest.type == 1 ? 11.f : 28.f)) {
        arrive(i, c);
        if (p.st != PedDo::Walk) break;
      }
      if (near && !p.jog && (frame_ + i) % 64 == 0) {
        // Lo que se le ocurre por el camino depende de como es: el telefono, un banco, un escaparate, alguien con quien hablar
        const bool he = p.folk >= 0, group = p.party && party(i) > 1;
        auto h = [&](Habit k, float a, float b) { return he && folk.has(p.folk, k) ? a : b; };
        const float hurry2 = p.dest.type >= 0 && he && folk.vida[p.folk].cita != 0xFFFF ? .35f : 1;
        const float pIdle = .10f * h(H_PHONE, 1.5f, .9f) * hurry2, pSeat = pIdle + (group ? 0 : .06f * h(H_READER, 2.2f, 1) * (he && folk.age(p.folk) > 62 ? 1.7f : 1) * hurry2), pCar = pSeat + .10f, pShop = pCar + .015f * h(H_WINDOW, 3, 1), pChat = pShop + .23f * h(H_CHATTY, 1.4f, .7f) * hurry2, pBus = pChat + (group ? 0 : .30f);
        const float r = rng_.f();
        float ya;
        V3 b;
        if (r < pIdle && c.rain < .3f) {
          p.st = PedDo::Idle, p.t = rng_.r(3, 9);
          if (rng_.f() < h(H_PHONE, .75f, .25f)) p.gear = G_PHONE, p.pose = Anim::Phone; else p.pose = Anim::Idle;
        }
        else if (r < pSeat && c.rain < .3f && benchNear(p.p, 7, &b, &ya) >= 0) {  // se sienta un rato en un banco
          p.st = PedDo::ToSeat, p.s = ya, p.t = 14;
          p.goal = b + V3{sinF(ya), 0, cosF(ya)} * (kSeatBack + .02f);
          p.goal.y = p.p.y;
        }
        else if (r < pCar && r >= pSeat && he && flat(p.p, c.focus) < 40) {  // coge su coche, si lo tiene aparcado aqui mismo
          if (const int k = v_->takeOwn(folk.car(p.folk), p.p, 26); k >= 0) p.st = PedDo::ToCar, p.ride = (int16_t)k, p.place = 0, p.t = 24;
        }
        else if (r < pShop)
          for (int k = 0; k < w_->npoi; ++k) {  // se acerca a mirar un escaparate
            const V3 q2{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
            if (flat(q2, p.p) < 16 && w_->poi[k].interior >= 0) {
              window(p, k);
              break;
            }
          }
        else if (r < pChat && c.rain < .5f)
          for (int k = 0; k < kMax; ++k) {  // se para a charlar con alguien. Con un desconocido, pocas veces
            Ped& o = ped[k];
            if (k == i || !o.on || o.st != PedDo::Walk || o.jog || flat(o.p, p.p) > 3.2f) continue;
            if (he && o.folk >= 0 && folk.relation(p.folk, o.folk) == Bond::None && rng_.f() > .12f + .3f * folk.temper(p.folk, 2) * folk.temper(o.folk, 2)) continue;
            p.st = o.st = PedDo::Talk;
            p.mate = (int16_t)k, o.mate = (int16_t)i;
            p.t = o.t = rng_.r(8, 22);
            break;
          }
        else if (r < pBus)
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
        p.edge = p.next, p.side = p.nside, p.dir = p.ndir, p.t = 0, p.hops = 0;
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
        p.dir = (int8_t)-p.dir, p.st = PedDo::Walk, p.t = 0, p.hops = 0;
      break;
    }
    case PedDo::Cross:
      p.t += dt;
      go(p, p.goal, fmaxf(1.45f, p.pace) * hurry, dt, near);
      if (c.playerCar >= 0 && !p.told && p.t > .8f && flat(p.p, c.player) < 9 && fabsf((*v_)[c.playerCar].speed()) < .7f) p.told = true, say(i, Say::Thanks);   // le ha cedido el paso
      if (flat(p.p, p.goal) < .4f || p.t > 25) {
        p.side = (int8_t)-p.side;
        const WEdge& E = w_->edge[p.edge];
        if (p.dest.type < 0 && rng_.f() < .5f) p.dir = (int8_t)-p.dir;  // sigue hacia la esquina o se aleja
        p.s = p.dir > 0 ? fminf(p.s, E.len - E.trimB - 3.2f) : fmaxf(p.s, E.trimA + 3.2f);
        if (p.dir > 0 && p.s > E.len - E.trimB - 4) p.s = E.len - E.trimB - 3.2f;
        p.st = PedDo::Walk;
        p.t = 0;
      }
      break;
    case PedDo::Idle:
      p.v = {};
      rest = p.gear == G_PHONE ? Anim::Phone : p.party && turnToTalk(c, i) ? Anim::Talk : Anim::Idle;
      if (p.why == Multitud::Suelo) rest = Anim::Sit;
      else if (p.why == Multitud::Artista) rest = fmodf(p.t, 9) < 3.6f ? Anim::Wave : Anim::Talk, p.yaw = wrap(p.yaw + dt * .5f * sinF(p.t * .4f));
      else if (p.why == Multitud::Publico && p.gear != G_PHONE && fmodf(p.t + (float)(p.id % 11), 13) < 1.2f) rest = Anim::Wave;
      if (p.vit >= 0) p.yaw = wrap(p.yaw + wrap(w_->poi[p.vit].yaw - p.yaw) * fminf(1, dt * 4));   // mirando adentro
      if ((p.t -= dt) <= 0) p.vit = -1, p.why = 0, resume(p);
      break;
    case PedDo::With:
      follow(i, dt, c, near, rest);
      if (p.st != PedDo::With) return;
      break;
    case PedDo::Roam: {  // pasea a su aire por el parque, la playa o el monte
      if (p.t > 0) {     // un rato quieto: mira el paisaje, estira, telefonea
        p.v = {};
        rest = p.gear == G_PHONE ? Anim::Phone : p.party && party(i) > 1 ? turnToTalk(c, i) ? Anim::Talk : Anim::Idle : p.id % 5 == 0 && c.rain < .2f ? Anim::Sit : Anim::Idle;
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
      rest = p.voz > 0 || (!(ok && o.voz > 0) && fmodf(p.t + i * 1.7f, 7) < 3.8f) ? Anim::Talk : Anim::Idle;   // si uno habla de verdad, el otro escucha
      if ((p.t -= dt) <= 0) {
        if (i > p.mate) p.mute = 0, say(i, Say::Goodbye);   // uno de los dos, o quien hablaba con el jugador, se despide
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
      const bool con = p.place == 1;              // de acompanante: quien conduce puede haber subido ya
      if ((q.mode != CarMode::Parked && q.mode != CarMode::Loose && !(con && q.mode == CarMode::Rail)) || (con ? q.mate || fabsf(q.speed()) > 1 : q.driver || q.used) || (p.t -= dt) <= 0) {  // se lo han llevado
        p.ride = -1, p.place = 0, resume(p);
        break;
      }
      if (atDoor(i, p.ride, p.place, &at)) {
        p.v = {};
        if (board(i, p.ride, p.place, false)) { stats.drivenOff += !con; return; }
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
      if (flat(p.p, p.goal) < .4f) {  // no entra: se queda delante del escaparate
        ++stats.windows;
        p.st = PedDo::Idle, p.t = rng_.r(6, 20), p.v = {}, p.vit = p.ride;
        if (rng_.f() < .5f) say(i, Say::Window, .8f);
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
    case PedDo::Aboard: case PedDo::Board: case PedDo::Alight: case PedDo::Through: case PedDo::Emerge: case PedDo::Rope: return;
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
    case PedDo::Shelter:  // corre a ponerse a cubierto junto a una fachada
      go(p, p.goal, 4.4f + p.pace * .4f, dt, near);
      if (flat(p.p, p.goal) < .6f) {
        p.st = PedDo::Cower, p.t = rng_.r(5, 11), ++stats.cowered;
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
      if (r < 7.5f && p.st == PedDo::Watch && !p.party) {  // retrocede sin dejar de mirar. Los suyos no se apartan de quien ha caido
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
  if (c_->ground(p.p.x, p.p.z, p.p.y + .8f, g)) p.p.y = p.role != Role::Civil && !p.stay ? fmaxf(g.y, p.p.y - .5f) : g.y, p.n = g.n;   // si el coche estaba en alto, un agente baja lo que falte sin saltar de sitio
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
bool Crowd::boarding(int car) const {
  for (const Ped& p : ped) if (p.on && p.ride == car && p.place == 1 && (p.st == PedDo::ToCar || p.st == PedDo::Board)) return true;
  return false;
}
// ---- Ir juntos ---------------------------------------------------------------------------------------------------------------------
int Crowd::party(int i) const {
  int n = 0;
  for (const Ped& o : ped) n += o.on && o.party && o.party == ped[i].party;
  return n ? n : 1;
}
void Crowd::join(int a, int i) {
  Ped &L = ped[a], &p = ped[i];
  if (a == i || !L.on || !p.on) return;
  if (!L.party) L.party = ++parties_ ? parties_ : ++parties_;
  L.lead = -1;
  int n = 0;
  for (const Ped& o : ped) n += o.on && o.party == L.party && o.lead == a;
  p.party = L.party, p.lead = (int16_t)a, p.rank = (uint8_t)(n + 1), p.jog = false, p.mate = -1, p.edge = -1;
  p.st = PedDo::With, p.t = 0;
}
// Quien guiaba se ha ido (ha entrado en un sitio, se ha subido a un coche): sigue el que iba a su lado, y los demas con el
void Crowd::regroup(int i) {
  const uint32_t g = ped[i].party;
  int a = -1;
  for (int k = 0; k < kMax; ++k) if (const Ped& o = ped[k]; o.on && o.party == g && o.st == PedDo::With && (a < 0 || o.rank < ped[a].rank)) a = k;
  if (a < 0) a = i;
  ped[a].lead = -1, ped[a].rank = 0;
  int n = 0;
  for (int k = 0; k < kMax; ++k) if (Ped& o = ped[k]; k != a && o.on && o.party == g && o.st == PedDo::With) {
    if (o.folk >= 0 && ped[a].folk >= 0 && folk.relation(o.folk, ped[a].folk) == Bond::None) { o.lead = -1, o.rank = 0, o.party = 0, resume(o); continue; }   // solo conocia al que se ha ido
    o.lead = (int16_t)a, o.rank = (uint8_t)++n;
  }
  if (!n) ped[a].party = 0;
  resume(ped[a]);
}
int Crowd::bring(int first, const Context& c, int max) {
  Ped& p = ped[first];
  if (p.folk < 0 || p.jog) return 0;
  int who[3];
  const int n = folk.company(p.folk, who, std::min(max, 3), rng_.u());
  int got = 0;
  for (int k = 0; k < n; ++k) {
    const int i = alloc(who[k]);
    if (i < 0) break;
    join(first, i), ++got;
    ped[i].yaw = p.yaw, ped[i].pace = p.pace, ped[i].dest = p.dest;
  }
  if (got) ++stats.joined;
  (void)c;
  return got;
}
void Crowd::follow(int i, float dt, const Context& c, bool near, Anim& rest) {
  Ped& p = ped[i];
  if (p.lead < 0 || !ped[p.lead].on || ped[p.lead].party != p.party || ped[p.lead].lead >= 0) return regroup(i);
  Ped& o = ped[p.lead];
  // Lo que le pasa a uno les pasa a todos
  if (o.st == PedDo::Down) return react(i, PedDo::Watch, o.p, .25f + .15f * (float)p.rank);
  if (o.st >= PedDo::Startle && o.st <= PedDo::Shelter) return react(i, o.st == PedDo::Startle ? o.then == PedDo::Call ? PedDo::Watch : o.then : o.st == PedDo::Call ? PedDo::Watch : o.st, o.scene, .06f + .07f * (float)p.rank);
  if ((o.st == PedDo::ToCar || (o.st == PedDo::Board && !o.place)) && o.ride >= 0 && p.rank == 1 && !(*v_)[o.ride].mate && (*v_)[o.ride].kind != CarKind::Bus && carTune((*v_)[o.ride].kind).seats + ((*v_)[o.ride].kind == CarKind::Moto) > 1) {
    p.st = PedDo::ToCar, p.ride = o.ride, p.place = 1, p.t = 26;
    return;
  }
  const float ov = sqrtf(o.v.x * o.v.x + o.v.z * o.v.z), d0 = flat(p.p, o.p);
  if (d0 > 38 && !c.fill) {                        // se han perdido de vista
    p.lead = -1, p.party = 0, p.rank = 0;
    return resume(p);
  }
  const V3 f{sinF(o.yaw), 0, cosF(o.yaw)}, s{f.z, 0, -f.x};
  const float hand = (p.party & 1) ? 1.f : -1.f;   // en que lado va
  V3 to;
  bool face = false;
  if (ov < .25f && o.st != PedDo::Corner && o.st != PedDo::Walk) {   // parados: en corro, o en fila si esperan para cruzar o al autobus
    if (o.st == PedDo::WaitCross || o.st == PedDo::BusWait || o.st == PedDo::Cross) to = o.p + s * (hand * (p.rank == 2 ? -.8f : .8f) * (p.rank == 3 ? 2.f : 1.f)) - f * .15f;
    else {
      const float a = o.yaw + (p.rank == 1 ? .25f * hand : p.rank == 2 ? 1.75f * hand : -1.4f * hand);
      to = o.p + V3{sinF(a), 0, cosF(a)} * (p.rank == 1 ? 1.05f : 1.2f), face = true;
    }
  } else if (o.st == PedDo::Walk && o.edge >= 0) {   // por la acera: cada uno en su mitad, sin bajar a la calzada
    const WEdge& E = w_->edge[o.edge];
    const float room = fminf(E.sw, 4.f) - 1.85f, u = room > .5f ? o.u > .5f ? fmaxf(0, o.u - .8f / room) : fminf(1, o.u + .8f / room) : o.u;
    const bool file = room < .6f;                  // si no caben dos, en fila
    const float back = p.rank == 1 ? file ? 1.1f : 0 : p.rank == 2 ? file ? 2.2f : 1.15f : file ? 3.3f : 1.25f;
    to = w_->along(o.edge, clampf(o.s + (float)o.dir * (ov * .35f - back), 0, E.len), o.side * walkLat(o.edge, p.rank == 2 && !file ? o.u : u)), to.y += .14f;
  } else
    to = o.p + f * (ov * .3f - (p.rank == 1 ? 0 : 1.1f)) + s * (hand * (p.rank == 2 ? .1f : .8f));
  const float d = flat(p.p, to);
  if (d > (face ? .30f : .12f)) {
    go(p, to, clampf(ov + (d - .1f) * 1.7f, .35f, d > 4 ? 4.2f : fmaxf(2.4f, ov * 1.35f)), dt, near);
    if (!face && d < .8f && ov > .3f) p.yaw = wrap(p.yaw + wrap(o.yaw - p.yaw) * fminf(1, dt * 6));
    return;
  }
  p.v = {};
  if (face || ov < .25f) {
    const V3 at = face ? o.p : p.p + f;
    p.yaw = wrap(p.yaw + wrap(atan2f(at.x - p.p.x, at.z - p.p.z) - p.yaw) * fminf(1, dt * 5));
  }
  p.why = o.why == Multitud::Suelo && o.st == PedDo::Idle ? o.why : (uint8_t)0;
  if (p.why) rest = Anim::Sit;
  else if (face && turnToTalk(c, i)) rest = Anim::Talk;
  p.t += dt;
}
// En un corro habla uno cada vez
bool Crowd::turnToTalk(const Context& c, int i) const {
  const Ped& p = ped[i];
  const int n = party(i);
  (void)c;
  if (p.voz > 0) return true;                    // esta hablando de verdad
  if (p.party) for (const Ped& o : ped) if (o.on && o.party == p.party && o.voz > 0) return false;   // escucha a quien habla
  return n > 1 && (int)((float)frame_ * (1 / 130.f) + (float)(p.party % 7)) % n == p.rank % n;
}
// Se cruzan dos que se conocen: se saludan. Si habian quedado, o tienen el rato libre, siguen juntos
void Crowd::meet(int i, const Context& c) {
  Ped& p = ped[i];
  if (p.folk < 0 || p.seenT > 0 || p.jog || p.lead >= 0 || (p.st != PedDo::Walk && p.st != PedDo::Idle && p.st != PedDo::Roam)) return;
  const uint16_t cita = folk.vida[p.folk].cita;
  for (int k = 0; k < kMax; ++k) {
    Ped& o = ped[k];
    if (k == i || !o.on || o.folk < 0 || o.seenT > 0 || o.role != Role::Civil || o.foe != kNobody || (o.party && o.party == p.party)) continue;
    if (o.st != PedDo::Walk && o.st != PedDo::Idle && o.st != PedDo::Roam && o.st != PedDo::With) continue;
    const bool same = cita != 0xFFFF && folk.vida[o.folk].cita == cita;
    if (flat(o.p, p.p) > (same ? 15.f : 6.5f) || fabsf(o.p.y - p.p.y) > 2) continue;
    const Bond b = folk.relation(p.folk, o.folk);
    if (b == Bond::None) continue;
    ++stats.known;
    p.seenT = o.seenT = 70;
    act(i, Anim::Wave, 1.15f), act(k, Anim::Wave, 1.15f);
    p.yaw = atan2f(o.p.x - p.p.x, o.p.z - p.p.z);
    if (o.st != PedDo::With) o.yaw = p.yaw + PI;
    if (c.playerCar < 0 && flat(p.p, c.player) < 20) say(i, b <= Bond::Friend ? Say::HelloFriend : Say::Hello), say(k, Say::Answer, 1.7f);
    const Doing d = (Doing)folk.vida[p.folk].doing, e = (Doing)folk.vida[o.folk].doing;
    const bool libres = d != Doing::Work && d != Doing::Commute && e != Doing::Work && e != Doing::Commute;
    const int a = o.lead >= 0 ? o.lead : k, n = party(i) + party(a);
    bool fits = folk.relation(p.folk, ped[a].folk) != Bond::None;   // en un grupo, todos conocen a quien lo guia
    for (const Ped& q : ped) if (q.on && q.lead == i && q.party == p.party && p.party) fits &= folk.relation(q.folk, ped[a].folk) != Bond::None;
    if (fits && n <= 4 && (same || (b <= Bond::Friend && libres && rng_.f() < .3f + .5f * folk.temper(p.folk, 2)))) {
      for (int q = 0; q < kMax; ++q) if (q != i && ped[q].on && ped[q].party && ped[q].party == p.party) join(a, q);   // y los que venian con el
      join(a, i), ++stats.joined;
      if (Ped& L = ped[a]; L.st == PedDo::Walk) L.st = PedDo::Idle, L.t = rng_.r(6, 15);
    } else if (p.st == PedDo::Walk && o.st == PedDo::Walk)
      p.st = o.st = PedDo::Talk, p.mate = (int16_t)k, o.mate = (int16_t)i, p.t = o.t = b <= Bond::Coworker ? rng_.r(6, 16) : rng_.r(3, 7);
    return;
  }
}
// Un sitio en la acera delante de un local, a un lado de la puerta. Nadie entra: la vida de la ciudad esta en la calle
bool Crowd::window(Ped& p, int k) {
  const WPoi& o = w_->poi[k];
  const V3 out{-sinF(o.yaw), 0, -cosF(o.yaw)}, side{-out.z, 0, out.x}, at{o.x, p.p.y, o.z};
  const float hand = rng_.f() < .5f ? 1.f : -1.f;
  uint8_t m;
  for (int j = 0; j < 4; ++j) {
    const V3 q = at + out * (.9f + .5f * (float)(j >> 1)) + side * ((j & 1 ? -hand : hand) * rng_.r(1.6f, 3.4f));
    if (!open(q, m) || (keepR_ > 0 && flat(q, keep_) < keepR_)) continue;
    bool taken = false;                          // cada uno, en su hueco
    for (const Ped& z : ped) taken |= z.on && &z != &p && flat(z.p, q) < .7f;
    if (taken) continue;
    p.st = PedDo::ToDoor, p.ride = (int16_t)k, p.goal = q, p.t = 24;
    return true;
  }
  return false;
}
// Ha llegado a donde iba
void Crowd::arrive(int i, const Context& c) {
  Ped& p = ped[i];
  const Folk::Goal g = p.dest;
  const bool cita = p.folk >= 0 && folk.vida[p.folk].cita != 0xFFFF, inKeep = c.keepR > 0 && flat(p.p, c.keep) < c.keepR;
  if (cita && !p.waited && party(i) < 2 && !inKeep && c.rain < .5f) {   // aun no ha venido nadie: espera, mira el telefono
    p.waited = true, ++stats.waits;
    p.st = PedDo::Idle, p.t = rng_.r(14, 40), p.gear = rng_.f() < .5f ? G_PHONE : G_NONE;
    return;
  }
  ++stats.arrived, p.dest = {};
  if (g.id < 0) return;                          // iba a buscar a alguien
  if (g.type == 1 && w_->poi[g.id].interior >= 0) window(p, g.id);
  else if (uint8_t m; g.type == 0 && !inKeep && c.rain < .5f)
    for (int k = 0; k < 8; ++k) {                  // un sitio despejado de la plaza o del parque
      const float a = rng_.r(0, 2 * PI), r = rng_.r(2, 14);
      V3 q{g.p.x + sinF(a) * r, p.p.y, g.p.z + cosF(a) * r};
      if (!open(q, m)) continue;
      p.st = PedDo::Roam, p.home = q, p.goal = q, p.t = 0, p.jam = 0;
      break;
    }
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
  const WorldData::Range R_ = w_->props(s);
  for (uint32_t j = R_.a; j < R_.b; ++j) {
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
  p.gear = 0, p.mate = -1, p.vit = -1, p.why = 0;
  p.scene = at, p.then = how, p.t = delay;
  p.st = PedDo::Startle;
  if (how != PedDo::Shelter) return;
  float best = 34;  // el local abierto mas cercano, si no hay que pasar por el incidente
  int k = -1;
  for (int j = 0; j < w_->npoi; ++j) {
    const V3 q{w_->poi[j].x, w_->poi[j].y, w_->poi[j].z};
    if (const float d = flat(q, p.p); w_->poi[j].interior >= 0 && d < best && flat(q, at) > d * .8f) best = d, k = j;
  }
  if (k < 0 || !window(p, k)) p.then = PedDo::Panic;
  p.st = PedDo::Startle, p.t = delay;
}
void Crowd::alarm(V3 at, float radius, int except) {
  if (supplied()) multitud->alarm(at, radius);
  if (boca) boca->suceso(at, radius);
  for (int i = 0; i < kMax; ++i) {
    Ped& p = ped[i];
    if (i == except || !p.up() || p.role != Role::Civil || !p.calm() || p.st == PedDo::Scripted) continue;
    const float d = flat(p.p, at);
    if (d > radius || fabsf(p.p.y - at.y) > 5) continue;
    // Caracter fijo por persona; de cerca pesa mas el miedo.
    const float brave = (p.folk >= 0 ? folk.temper(p.folk, 1) : .5f) - (d < 7 ? .25f : 0) + rng_.r(-.12f, .12f);
    const PedDo how = brave > .76f ? PedDo::Watch : brave > .62f ? PedDo::Call : brave > .44f ? PedDo::Shelter : brave > .20f && d < 24 ? PedDo::Cower : PedDo::Panic;
    if (p.folk >= 0) folk.remember(p.folk, Memory::SawCrime, day_);
    react(i, how, at, .08f + d * .018f + rng_.r(0, .35f));
  }
}
int Crowd::evict(V3 from) {
  auto civil = [&](const Ped& p) { return p.on && p.role == Role::Civil && p.foe == kNobody && !p.riding() && !p.passing() && p.st != PedDo::Scripted && p.st != PedDo::Aboard; };
  // Con multitud nadie se esfuma: del mas lejano al mas cercano, el primero que pueda sigue su camino sin cuerpo completo, en el mismo sitio
  if (supplied())
    for (float top = 1e9f;;) {
      float far = -1;
      int i = -1;
      for (int k = 0; k < kMax; ++k) if (const float d = flat(ped[k].p, from); civil(ped[k]) && d < top && d > far) far = d, i = k;
      if (i < 0) break;
      if (multitud->demote(i, *this) && !ped[i].on) return i;
      top = far;
    }
  float far = 0;
  int i = -1;
  for (int k = 0; k < kMax; ++k) if (civil(ped[k]) && flat(ped[k].p, from) > far) far = flat(ped[k].p, from), i = k;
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
bool Crowd::fetch(int car, const Context& c) {
  const Vehicle& k = (*v_)[car];
  const int who = k.fleet >= 0 ? v_->fleet.driver(k.fleet) : -1;
  if (who < 0 || !folk.free(who) || k.dead()) return false;
  for (int t = 0; t < 8; ++t) {
    float s, lat;
    const float a = rng_.r(0, 2 * PI), rd = rng_.r(8, 30);
    const int e = w_->nearestEdge(k.p.x + cosF(a) * rd, k.p.z + sinF(a) * rd, 22, &s, &lat);
    if (e < 0 || w_->edge[e].sw <= 0) continue;
    const WEdge& E = w_->edge[e];
    V3 q = w_->along(e, clampf(s, E.trimA + 3, fmaxf(E.trimA + 3, E.len - E.trimB - 3)), (lat >= 0 ? 1.f : -1.f) * (E.hw + 1.6f));
    q.y += .14f;
    if (!hidden(c, q) || fabsf(q.y - k.p.y) > 2) continue;
    const int i = alloc(who);
    if (i < 0) return false;
    Ped& p = ped[i];
    p.p = q, p.edge = (int16_t)e, p.s = s, p.side = lat >= 0 ? 1 : -1, p.yaw = atan2f(k.p.x - q.x, k.p.z - q.z);
    p.st = PedDo::ToCar, p.ride = (int16_t)car, p.place = 0, p.t = 45, p.haste = true, p.pace = fmaxf(p.pace, 1.7f);
    return true;
  }
  return false;
}
void Crowd::populate(float dt, const Context& c) {
  int n = 0;
  const int want = std::min(limit, (int)(c.density * limit + .5f));
  for (int i = 0; i < kMax; ++i) {
    Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Scripted || p.st == PedDo::Aboard) continue;
    if (p.st == PedDo::Agent || p.st == PedDo::Rope || p.riding() || p.passing() || (p.st == PedDo::Down && p.role != Role::Civil)) {  // los dirige game/crime, pero ocupan sitio: el total no crece
      ++n;
      continue;
    }
    const float d = flat(p.p, c.focus);
    if (d > 128 || (n >= want + 3 && d > 45 && hidden(c, p.p))) drop(p);
    else ++n;
  }
  spawnT_ -= dt, leaveT_ -= dt, guestT_ -= dt;
  // Ademas de la gente que toca, aparece quien tiene un motivo: viene a por su coche, o a reunirse con alguien que ya esta aqui
  const bool leaving = !c.quiet && leaveT_ <= 0 && c.density > .1f && n < want + 2, coming = !c.quiet && guestT_ <= 0 && n < want + 3;
  if (!leaving && !coming && (spawnT_ > 0 || n >= want)) return;
  spawnT_ = .12f;
  const int room = c.quiet ? 0 : std::min(3, want - n);   // cuantos caben con quien aparezca
  auto reserved = [&](V3 q) { return c.keepR > 0 && flat(q, c.keep) < c.keepR; };
  // Alguien que necesita su coche, aparcado aqui cerca, viene a por el andando
  if (leaving && v_->fleet.nnear) {
    leaveT_ = .5f;                                 // si no puede ser ahora, se vuelve a mirar enseguida
    int id = -1;
    for (int z = 0, z0 = rng_.i(v_->fleet.nnear); z < v_->fleet.nnear && id < 0; ++z) {
      const int q = v_->fleet.near[(z0 + z) % v_->fleet.nnear], w = v_->fleet.driver(q);
      const Fleet::Car& k = v_->fleet.car[q];
      if (const float d = flat({k.x, 0, k.z}, c.focus); k.st != Fleet::St::Active && folk.vida[w].quiere && folk.free(w) && d > 9 && d < 95 && !reserved({k.x, k.y, k.z})) id = q;
    }
    if (id >= 0) {
      const int who = v_->fleet.driver(id);
      const V3 at{v_->fleet.car[id].x, v_->fleet.car[id].y, v_->fleet.car[id].z};
      for (int t = 0; t < 4; ++t) {
        float s2, lat;
        const float a = rng_.r(0, 2 * PI), rd = rng_.r(9, 24);
        const int e = w_->nearestEdge(at.x + cosF(a) * rd, at.z + sinF(a) * rd, 22, &s2, &lat);
        if (e < 0 || w_->edge[e].sw <= 0) continue;
        const WEdge& E = w_->edge[e];
        V3 q = w_->along(e, clampf(s2, E.trimA + 3, fmaxf(E.trimA + 3, E.len - E.trimB - 3)), (lat >= 0 ? 1.f : -1.f) * (E.hw + 1.6f));
        q.y += .14f;
        if (!hidden(c, q) || flat(q, at) > 25 || fabsf(q.y - at.y) > 2) continue;
        const int i = alloc(who);
        if (i < 0) return;
        const int car = v_->takeOwn(id, q, 27);
        if (car < 0) return drop(ped[i]);
        Ped& p = ped[i];
        p.p = q, p.edge = (int16_t)e, p.s = s2, p.side = lat >= 0 ? 1 : -1, p.yaw = atan2f(at.x - q.x, at.z - q.z);
        p.st = PedDo::ToCar, p.ride = (int16_t)car, p.place = 0, p.t = 40;
        leaveT_ = rng_.r(9, 24);
        for (int m = bring(i, c, std::min(room, 1)), z = 0; m && z < kMax; ++z) if (Ped& o = ped[z]; o.on && o.lead == i) o.p = q + V3{cosF(p.yaw), 0, -sinF(p.yaw)} * .8f;
        return;
      }
    }
  }
  if (coming) {                                  // alguien viene a reunirse con quien ya esta aqui, que lo espera
    guestT_ = .7f;
    const int k = rng_.i(kMax);
    if (Ped& o = ped[k]; o.on && o.folk >= 0 && o.role == Role::Civil && o.lead < 0 && !o.stay && !o.jog && o.seenT <= 0 && (o.st == PedDo::Walk || o.st == PedDo::Idle || o.st == PedDo::Roam) && party(k) < 4 && flat(o.p, c.focus) < 75 && !reserved(o.p)) {
      int who;
      if ((folk.vida[o.folk].cita != 0xFFFF || rng_.f() < .3f) && folk.company(o.folk, &who, 1, rng_.u()))
        for (int t = 0; t < 6; ++t) {
          const bool path = o.edge >= 0 && o.st != PedDo::Roam;
          const float r = rng_.r(18, 46), a = rng_.r(0, 2 * PI);
          float s2 = 0;
          V3 q;
          uint8_t m;
          if (path) {
            const WEdge& E = w_->edge[o.edge];
            s2 = o.s + (rng_.f() < .5f ? r : -r);
            if (s2 < E.trimA + 4 || s2 > E.len - E.trimB - 4 || (E.special && s2 > E.spA - 2 && s2 < E.spB + 2)) continue;
            q = onPath(o, s2);
          } else {
            q = o.p + V3{sinF(a) * r, 0, cosF(a) * r};
            if (!open(q, m) || m == GM_SIDEWALK) continue;
          }
          if (!hidden(c, q)) continue;
          const int i = alloc(who);
          if (i < 0) return;
          Ped& p = ped[i];
          p.p = q, p.yaw = atan2f(o.p.x - q.x, o.p.z - q.z), p.jog = false, p.dest = {o.p, 0, -1};
          if (path) p.edge = o.edge, p.s = s2, p.side = o.side, p.u = o.u, p.dir = s2 < o.s ? 1 : -1;
          else p.st = PedDo::Roam, p.home = o.p, p.goal = o.p;
          if (o.st == PedDo::Walk) o.st = PedDo::Idle, o.gear = rng_.f() < .5f ? G_PHONE : G_NONE;
          o.t = fmaxf(o.t, r / p.pace + 12), o.waited = true, ++stats.waits, guestT_ = rng_.r(6, 16);
          return;
        }
    }
  }
  if (n >= want || (supplied() && !c.huida)) return;   // los paseantes llegan de la multitud; en la huida de una mision, como en la 1.4.0
  const float r = rng_.f(), day = c.hour > 7 && c.hour < 22 ? 1.f : .3f;
  auto call = [&](V3 at) { const int who = folk.pick(at, rng_.u(), w_->zoneAt(at.x, at.z)); return who < 0 ? -1 : alloc(who); };
  // Alguien sale de un local
  if (r < .12f * day) {
    const int k = rng_.i(w_->npoi);
    const V3 q{w_->poi[k].x, w_->poi[k].y, w_->poi[k].z};
    const float d = flat(q, c.focus);
    if (w_->poi[k].interior < 0 || d > 90 || d < 8 || reserved(q)) return;
    const int i = call(q);
    if (i < 0) return;
    ped[i].p = q, ped[i].yaw = wrap(w_->poi[k].yaw + PI);
    if (ped[i].dest.type == 1 && ped[i].dest.id == k) ped[i].dest = {};   // de aqui viene
    if (V3 s; doors && doors->sill(k, &s)) {  // sale de verdad por la puerta, y los suyos detras
      const V3 in{sinF(w_->poi[k].yaw), 0, cosF(w_->poi[k].yaw)};
      bring(i, c, room);
      ped[i].p = s + in * .7f;
      ped[i].st = PedDo::Emerge, ped[i].ride = (int16_t)k, ped[i].t = 0;
      for (int z = 0; z < kMax; ++z)
        if (Ped& o = ped[z]; o.on && o.lead == i) o.p = s + in * (.7f + .55f * (float)o.rank), o.yaw = ped[i].yaw, o.st = PedDo::Emerge, o.ride = (int16_t)k, o.t = -.85f * (float)o.rank, o.dest = ped[i].dest;
      return;
    }
    if (!hidden(c, q)) return drop(ped[i]);
    resume(ped[i]);
    return;
  }
  const float a = rng_.r(0, 2 * PI), rd = rng_.r(c.fill ? 5 : 24, 96);
  const V3 q{c.focus.x + cosF(a) * rd, c.focus.y, c.focus.z + sinF(a) * rd};
  if (reserved(q)) return;
  // Sentado en un banco
  if (r < .30f && c.rain < .3f) {
    const int s = WorldData::sectorAt(q.x, q.z);
    if (s < 0) return;
    const WorldData::Range R_ = w_->props(s);
    for (uint32_t j = R_.a; j < R_.b; ++j) {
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
        const int i = mate >= 0 && folk.free(mate) ? alloc(mate) : call(at);  // se sienta con alguien de los suyos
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
    if (!c.quiet) {                              // solo, o en corro con quien ha quedado
      const int i = call(at);
      if (i < 0) return;
      Ped& p = ped[i];
      p.p = p.home = p.goal = at, p.yaw = rng_.r(0, 6), p.st = PedDo::Roam;
      if (p.dest.type == 0 && flat(at, p.dest.p) < 60) p.dest = {};   // ya esta donde queria
      const int k = bring(i, c, room);
      p.t = k ? rng_.r(20, 70) : rng_.f() < .5f ? rng_.r(4, 20) : 0;
      for (int z = 0; z < kMax; ++z)
        if (Ped& o = ped[z]; o.on && o.lead == i) {
          const float t = p.yaw + (float)o.rank * 1.7f;
          o.p = at + V3{sinF(t), 0, cosF(t)} * 1.15f, o.yaw = t + PI;
          c_->push(o.p, .3f, 1.6f);
        }
      return;
    }
    const int m = rng_.f() < .4f ? 2 + rng_.i(2) : 1;
    int first = -1;
    for (int j = 0; j < m; ++j) {
      const int mate = first >= 0 && ped[first].folk >= 0 ? folk.friendOf(ped[first].folk, j - 1) : -1;
      const int i = mate >= 0 && folk.free(mate) ? alloc(mate) : call(at);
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
  if (p.dest.type >= 0) {                        // mira hacia donde va
    const V3 e0 = w_->along(e, clampf(s + 20, 0, E.len), 0), e1 = w_->along(e, clampf(s - 20, 0, E.len), 0);
    p.dir = flat(e0, p.dest.p) < flat(e1, p.dest.p) ? 1 : -1, p.yaw = atan2f(d.x * p.dir, d.z * p.dir);
  }
  if (!c.quiet) {                                // y con quien va
    if (rng_.f() < (p.folk >= 0 && folk.vida[p.folk].cita != 0xFFFF ? .9f : .36f)) bring(i, c, room);
    for (int z = 0; z < kMax; ++z)
      if (Ped& o = ped[z]; o.on && o.lead == i) {
        Ped t = p;
        t.u = p.u > .5f ? fmaxf(0, p.u - .5f) : fminf(1, p.u + .5f);
        o.p = onPath(t, clampf(s - (float)p.dir * (o.rank > 1 ? 1.1f : 0), 0, E.len));
        if (o.rank == 3) o.p = onPath(p, clampf(s - (float)p.dir * 1.3f, 0, E.len));
      }
    return;
  }
  if (rng_.f() < .3f && p.folk >= 0) {  // en compania de los suyos
    const int mate = folk.friendOf(p.folk, rng_.i(3)), k = mate >= 0 && folk.free(mate) ? alloc(mate) : -1;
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
  nrun = ncalled = nboarded = 0;
  quiet_ = c.quiet, eye_ = c.camera, keep_ = c.keep, keepR_ = c.keepR;
  day_ = c.day, hour_ = c.hour;
  verify();
  if (!supplied()) folk.update(c.hour, c.day, c.focus);   // con multitud, en Session::fondo
  stats.active = stats.near = stats.together = 0;
  nrueda_ = 0;
  for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& q = (*v_)[i]; q.mode != CarMode::None) rueda_[nrueda_++] = {q.p.x, q.p.y, q.p.z, (int16_t)i, q.mode == CarMode::Parked};
  for (int i = 0; i < kMax; ++i) {
    if (!ped[i].on || ped[i].st == PedDo::Aboard) continue;
    ++stats.active;
    const float d = flat(ped[i].p, c.focus);
    const bool near = d < 46;
    stats.near += near;
    Ped& p = ped[i];
    stats.together += p.party != 0;
    p.seenT = fmaxf(0, p.seenT - dt), p.voz = fmaxf(0, p.voz - dt);
    if (near && !c.quiet && (frame_ + i * 7) % 24 == 0) meet(i, c);
    if (c.keepR > 0 && p.role == Role::Civil && p.foe == kNobody && !p.stay && (p.st == PedDo::Idle || p.st == PedDo::Talk || p.st == PedDo::Roam) && flat(p.p, c.keep) < c.keepR) p.t = fminf(p.t, .4f);   // ese sitio es de la mision
    // Mas lejos: una imagen de cada dos o tres, y sin colisiones. De cerca, todas; salvo que falte tiempo y sea alguien tranquilo a quien no se ve
    const bool aparte = c.ahorro && d > 8 && p.role == Role::Civil && p.foe == kNobody && p.calm() && p.gaze <= 0 && !c.gfx->visible(p.p + V3{0, 1, 0}, 2.5f);
    const int each = near ? aparte ? 2 : 1 : d < 80 ? 2 : 3;
    if ((frame_ + i) % each) continue;
    p.body.visto = d < 5 || c.gfx->visible(p.p + V3{0, 1, 0}, 3);
    step(i, dt * (float)each, c, near);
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
  if (supplied()) {                              // con malla, los nueve mas cercanos: en un corro o en una fila hay veinte a cuatro pasos
    constexpr int kMallas = 9;
    float d[kMax];
    int n = 0;
    for (const Ped& p : ped) if (p.on && p.st != PedDo::Aboard && g.visible(p.p + V3{0, 1, 0}, 1.1f)) d[n++] = len(p.p - w.eye());
    float to = 14;
    if (n > kMallas) std::nth_element(d, d + kMallas, d + n), to = clampf(d[kMallas], 4.2f, 14);
    float& c = multitud->cerca;
    c += clampf(to - c, -1.2f, .08f);            // se acorta enseguida y se alarga poco a poco, para que nadie cambie de aspecto a cada imagen
  }
  int juntos = 0;
  for (int i = 0; i < kMax; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Aboard || (sceneOnly && p.st == PedDo::Scripted && !p.extra)) continue;
    if (const Accidentado* a = acc && p.caido >= 0 ? acc->de(p.caido) : nullptr) {
      Face f = p.face;
      f.eye = a->enElAire() ? 6 : a->st < CharState::Recovery ? 5 : 0, f.mouth = a->enElAire() ? 3 : 0, f.turn = f.tilt = 0;
      q.draw(g, w, p.look, a->j, a->m, w.lampBoost(p.p), false, 0, &f), q.shade(g, w, a->p, c_);
      continue;
    }
    if (p.role == Role::Civil && p.st != PedDo::Scripted && p.foe == kNobody && len(p.p + V3{0, 1.5f, 0} - w.eye()) < 2.1f) continue;   // pasa pegado a la camara: no tapa la vista
    if (supplied() && multitud->sketch(g, w, p, i)) continue;
    if (p.body.pendiente) const_cast<Body&>(p.body).apoya(0);   // la camara ha girado de golpe: al final si se le ve
    if (w.escaso() && len(p.p - w.eye()) < 6 && ++juntos > 1) q.simple = true;   // con el detalle al minimo, un corro entero no lleva el modelo completo: el jugador y uno mas
    q.draw(g, w, p.look, p.body.cur, translate(p.why == Multitud::Suelo && p.body.anim == Anim::Sit ? p.p - V3{0, .40f, 0} : p.p) * rotY(p.yaw), w.lampBoost(p.p), p.st != PedDo::Sit && p.st != PedDo::Rope && p.why != Multitud::Suelo, inHand(p.body, p.gear), &p.face, p.body.hold.grip,
           p.gear != p.funda ? p.funda : p.larga);
  }
}
int Crowd::obstacles(Obstacle* o, int max) const {
  int n = 0;
  for (int i = 0; i < kMax && n < max; ++i) {
    const Ped& p = ped[i];
    if (!p.on || p.st == PedDo::Sit || p.st == PedDo::Aboard || p.st == PedDo::Rope) continue;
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
