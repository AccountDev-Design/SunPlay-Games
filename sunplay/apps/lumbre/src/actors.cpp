// Protagonista, camara y personas del pueblo.
#include "actors.h"
#include <new>
namespace lb {
const char* const kNpcName[10] = {"quieto", "camina", "corre", "habla", "observa", "investiga", "espera", "sigue", "reacciona", "vuelve"};
void Cast::reset() {
  for (Person& q : who) q = Person{};
  for (FoeInst& f : foes) f = FoeInst{};
  for (Flare& f : flare) f = Flare{};
  calm = 100, stamina = 1, hitT = dodgeT = 9, focus = danger = shake = swarm = swarmWant = grace = 0, lit = dead = quiet = running = false, nameable = nullptr, dissolved = 0, shoulder = shoulderK = 1, camInit_ = false, swapT_ = 0, invincible = false;
  for (int& s : lastSteps_) s = 0;
  for (int& s : foeSteps_) s = 0;
}
static RigIn rigIn(const Person& q) { return {q.p, q.vel, q.yaw, kCast[q.who].height / kHumanHeight, &kCast[q.who].style, &kHuman}; }
// Si en el sitio ya hay alguien, se coloca a su lado
V3 Cast::beside(V3 p, float yaw, const Person* me) const {   // el sitio, o el hueco libre mas cercano a su lado
  auto taken = [&](V3 q) { for (const Person& o : who) if (o.on && !o.hidden && &o != me && dist2(o.p, q) < .6f && fabsf(o.p.y - q.y) < 1.5f) return true; return false; };
  if (!taken(p)) return p;
  for (float s : {1.25f, -1.25f, 2.3f, -2.3f}) { const V3 q = p + rgt(yaw) * s; if (world->walkable(q.x, q.z) && !taken(q)) return q; }
  return p + rgt(yaw);
}
Person& Cast::spawn(Who w, V3 p, float yaw) {
  Person* q = find(w);
  if (!q) { int i = w == W_INES || w == W_NINA ? 0 : 1; while (i < kPeople - 1 && who[i].on) ++i; q = &who[i], *q = Person{}, q->who = w, q->rig.seed = hash01(w, 77); }
  q->on = true, q->hidden = false;
  warp(*q, p, yaw);
  return *q;
}
void Cast::remove(Who w) { if (Person* q = find(w)) { q->on = false; for (Person& o : who) { const int k = (int)(q - who); if (o.follow == k) o.follow = -1; if (o.lookWho == k) o.lookWho = -1; if (o.chat == k) o.chat = -1; } } }
void Cast::warp(Person& q, V3 p, float yaw) {
  if (world->ready(p, 2)) p.y = world->floor(p.x, p.z, p.y + .3f);              // si no, vale la altura del sitio
  q.p = p, q.vel = {}, q.yaw = q.wantYaw = yaw, q.arrived = true, q.seated = false, q.path.n = 0, q.state = q.follow >= 0 ? Npc::Following : Npc::Idle;
  const float s = q.rig.seed;
  rigReset(q.rig, rigIn(q)), q.rig.seed = s;
  if (q.hold != Gest::None) rigGesture(q.rig, q.hold), q.rig.mixG = 1;
  if (&q == who) camYaw = yaw, camPitch = -.08f, camInit_ = false;
}
void Cast::walkTo(Person& q, V3 to, bool run, float face) { q.goal = to, q.run = run, q.arrived = false, q.wantYaw = face, q.path.n = 0, q.nextT = 0, q.stuckT = 0, q.lastD = 1e9f, q.seated = false, q.state = run ? Npc::Running : Npc::Walking; if (gestWhole(q.rig.gest)) rigGesture(q.rig, Gest::None); }
V3 Cast::headOf(const Person& q) const { return q.p + V3{0, kCast[q.who].height * (q.seated ? .70f : .91f), 0}; }

// Abre las puertas al empujarlas, hacia el otro lado. Devuelve la puerta si tiene echada la llave
int Cast::push(V3 p, V3 vel) {
  int locked = -1;
  for (int i = 0; i < world->ndoor; ++i) {
    Door& q = world->door[i];
    if (q.state == 1 || fabsf(q.c.x - p.x) > 1.15f || fabsf(q.c.z - p.z) > 1.15f || fabsf(q.def.y - p.y) > 1) continue;
    const V3 d = q.c - p;
    if (d.x * vel.x + d.z * vel.z < .15f) continue;
    if (q.state == 2) { locked = i; continue; }
    q.def.swing = (p.x - q.def.x) * sinF(q.def.yaw) + (p.z - q.def.z) * cosF(q.def.yaw) > 0 ? 0 : 1;
    world->setDoor(i, 1), noise(q.def.kind == (int)Prop::DOOR2 ? SFX_METAL_DOOR : SFX_DOOR_OPEN, q.c, .8f);
  }
  return locked;
}
// Sigue un camino hacia `goal`. Devuelve true al llegar
bool Cast::follow(V3& p, float& yaw, V3& vel, Path& path, V3 goal, float speed, float dt, float r, float& pathT, float turnK) {
  const float d = sqrtf(dist2(p, goal));
  if (d < .22f + speed * .04f) { vel = vel * maxF2(0, 1 - dt * 12); return true; }
  pathT -= dt;
  if (path.take() && dist2(path.to, goal) > 9) path.n = 0, pathT = 0;          // era para otro destino
  if (pathT <= 0) pathT = 1.4f + d * .03f, world->ask(path, p, goal);
  V3 to = goal;
  if (path.n) { while (path.at < path.n - 1 && dist2(p, path.p[path.at]) < .20f) ++path.at; to = path.p[path.at]; if (path.at == path.n - 1 && dist2(p, to) < .3f) to = goal; }
  V3 dir = to - p; dir.y = 0;
  dir = norm(dot(dir, dir) > 1e-5f ? dir : fwd(yaw));
  // Se aparta de otras personas: por su derecha
  for (const Person& o : who) if (o.on && !o.hidden && dist2(o.p, p) > .0004f) { const V3 e = o.p - p; const float q = sqrtf(e.x * e.x + e.z * e.z); if (q < 1.1f && fabsf(e.y) < 1.2f && dot(e, dir) > 0) dir = dir + rgt(yawTo(p, o.p)) * (.9f * (1.1f - q)) - e * (.5f * maxF2(0, .7f - q)); }
  dir = norm(dir);
  yaw = turn(yaw, atan2f(dir.x, dir.z), dt * turnK);
  const float slow = minF2(1, .25f + d * .9f), align = maxF2(.25f, cosF(wrap(atan2f(dir.x, dir.z) - yaw)));
  const V3 want = dir * (speed * slow * align);
  vel = vel + (want - vel) * clampf(dt * 7, 0, 1);
  p = p + vel * dt;
  push(p, vel);
  world->slide(p, r, 1.6f);
  p.y = approach(p.y, world->floor(p.x, p.z, p.y), dt * 6);
  return false;
}
void Cast::walkSound(int steps, int& last, V3 p, bool run, bool soft) {
  if (steps == last) return;
  last = steps;
  int k = SFX_STEP_GRASS0;
  if (world->buildingAt(p) >= 0 || p.y > 90) k = SFX_STEP_WOOD0;
  else switch (world->ground[(int)(p.z / 2) * kGrid + (int)(p.x / 2)]) { case G_COBBLE: case G_CONCRETE: case G_ROCK: case G_ROAD: k = SFX_STEP_STONE0; break; case G_GRAVEL: case G_DIRT: k = SFX_STEP_GRAVEL0; break; case G_MUD: k = SFX_STEP_MUD0; break; default: break; }
  if (p.y > 37 && p.z > 592 && p.z < 602) k = SFX_STEP_STONE0;
  noise(k + (steps & 1), p, (run ? .75f : soft ? .16f : .42f), .92f + .16f * hash01((uint32_t)steps, 5));
  if (run && (k == SFX_STEP_MUD0 || k == SFX_STEP_GRAVEL0)) sc->puff(Puff::Dust, p, 2);
}

void Cast::step(const StepIn& in) {
  now_ += in.dt;
  if (who[0].on) player(in);
  for (int i = 1; i < kPeople; ++i) if (who[i].on) npc(i, in.dt);
  nameable = nullptr, danger = approach(danger, 0, in.dt * .35f);
  for (FoeInst& f : foes) if (f.on) foeStep(f, in.dt);
  for (Flare& f : flare) if (f.on) { f.t -= in.dt; if (f.t <= 0) f.on = false; else if ((int)(now_ * 30) % 2 == 0) sc->puff(Puff::Flame, f.p + V3{0, .1f, 0}, 1), (int)(now_ * 30) % 6 == 0 ? sc->puff(Puff::Smoke, f.p + V3{0, .4f, 0}, 1) : void(); }
  shake = approach(shake, 0, in.dt * 1.6f);
  // Polillas: apagan la linterna; se van con la luz mas fuerte que haya cerca
  swarm = approach(swarm, swarmWant, in.dt * .5f);
  if (swarm > .02f) {
    V3 to = who[0].p + V3{0, 1.4f, 0} + (lit ? fwd(camYaw) * .7f : V3{});
    for (const Flare& f : flare) if (f.on && dist2(f.p, who[0].p) < 100) to = f.p + V3{0, .6f, 0}, swarmWant = approach(swarmWant, 0, in.dt * .22f);
    if (safe > .3f) swarmWant = approach(swarmWant, 0, in.dt * .5f), to = to + V3{0, 2.2f, 0};
    if (!lit) swarmWant = approach(swarmWant, 0, in.dt * .12f);
    swarmAt = swarmAt + (to - swarmAt) * clampf(in.dt * 3, 0, 1);
  }
}
// ---- Protagonista --------------------------------------------------------------------------------------------------------
void Cast::hurt(float a, V3 from) {
  if (invincible || dead || dodgeT < .40f || hitT < 1.1f) return;
  calm -= a * level, hitT = 0, shake = 1, stamina = maxF2(stamina, .4f);
  Person& q = me();
  V3 d = q.p - from; d.y = 0;
  q.vel = q.vel + norm(d) * 4.2f;
  rigGesture(q.rig, Gest::Stumble);
  if (snd) snd->ui(SFX_HURT, .9f);
  sc->puff(Puff::Shade, q.p + V3{0, 1.1f, 0}, 8);
  if (calm <= 0) calm = 0, dead = true, rigGesture(q.rig, Gest::Cower);
}
void Cast::player(const StepIn& in) {
  Person& q = me();
  const float dt = in.dt;
  static const Pad none;
  const Pad& pad = in.control && !dead ? *in.pad : none;
  hitT += dt, dodgeT += dt, q.talkT = maxF2(0, q.talkT - dt), grace = maxF2(0, grace - dt);
  safe = world->lightAt(q.p + V3{0, .2f, 0});
  for (const Flare& f : flare) if (f.on) safe = maxF2(safe, .95f * (1 - minF2(1, dist2(f.p, q.p) / 36)));
  if (!in.control) {   // lo mueve el guion
    if (!q.arrived) {
      if (follow(q.p, q.yaw, q.vel, q.path, q.goal, q.run ? 3.9f : 1.45f, dt, .26f, q.nextT, 7)) q.arrived = true;
      const float d = sqrtf(dist2(q.p, q.goal)); if (d < q.lastD - .02f) q.lastD = d, q.stuckT = 0; else if ((q.stuckT += dt) > 5) q.p.x = q.goal.x, q.p.z = q.goal.z, q.p.y = world->floor(q.p.x, q.p.z, q.goal.y + .4f), q.arrived = true;
    }
    else { if (!q.seated && q.lookWho != -1) { const V3 e = q.lookWho >= 0 ? who[q.lookWho].p : q.lookAt; if (fabsf(wrap(yawTo(q.p, e) - q.yaw)) > .75f && dist2(e, q.p) > .1f) q.wantYaw = yawTo(q.p, e); } q.vel = q.vel * maxF2(0, 1 - dt * 10); if (q.wantYaw < 90) q.yaw = turn(q.yaw, q.wantYaw, dt * 4); if (!q.seated) world->slide(q.p, .26f, 1.6f); }
    running = false, quiet = false;
  } else {
    float mx = (float)pad.is(Action::Right) - (float)pad.is(Action::Left), mz = (float)pad.is(Action::Forward) - (float)pad.is(Action::Back);
    if (hitT < .45f) mx = mz = 0;
    const bool move = mx != 0 || mz != 0;
    const V3 dir = move ? norm(fwd(camYaw) * mz + rgt(camYaw) * mx) : V3{0, 0, 0};
    quiet = pad.is(Action::Quiet) && !gestWhole(q.rig.gest);
    if (pad.hit(Action::Torch) && pack.torch) lit = !lit, snd->ui(lit ? SFX_TORCH_ON : SFX_TORCH_OFF, .8f), rigGesture(q.rig, Gest::None);
    if (pad.hit(Action::Shoulder)) shoulder = -shoulder;
    const bool aim = pad.is(Action::Focus) && lit && pack.battery > 1 && dodgeT > .4f;
    if (pad.hit(Action::Focus) && !lit && pack.torch) lit = true, snd->ui(SFX_TORCH_ON, .8f);
    focus = approach(focus, aim ? 1.f : 0.f, dt * 5);
    running = pad.is(Action::Run) && move && stamina > .02f && !quiet && focus < .5f && mz > -.5f;
    stamina = clampf(stamina + dt * (running ? -.115f : move ? .16f : .30f), 0, 1);
    if (pad.hit(Action::Dodge) && dodgeT > .75f && stamina > .12f && !quiet) dodgeT = 0, dodgeDir_ = move ? dir : fwd(camYaw) * -1, stamina -= .14f, snd->ui(SFX_DODGE, .7f);
    if (pad.hit(Action::Flare) && pack.flares > 0 && dodgeT > .4f) {
      Flare& f = flare[0].on && flare[0].t > 1 ? flare[1] : flare[0];
      f.on = true, f.t = 13, f.p = q.p + fwd(camYaw) * .8f, f.p.y = world->floor(f.p.x, f.p.z, q.p.y + .3f), --pack.flares, noise(SFX_FLARE, f.p, 1), rigGesture(q.rig, Gest::Use);
    }
    const float top = quiet ? .95f : running ? 4.5f : focus > .4f ? 1.35f : mz < 0 && mx == 0 ? 1.35f : 1.75f;
    V3 want = dir * top;
    if (dodgeT < .42f) want = dodgeDir_ * (6.4f * (1 - dodgeT * 1.2f));
    V3 dv = (want - q.vel) * clampf(dt * (dodgeT < .42f ? 18.f : move ? 6.5f : 9.f), 0, 1);
    if (dodgeT >= .42f) { const float most = dt * (move ? 21.f : 30.f), l = len(dv); if (l > most) dv = dv * (most / l); }   // el cuerpo pesa: dar la vuelta corriendo cuesta
    q.vel = q.vel + dv;
    // El cuerpo: hacia donde anda; con la linterna levantada, hacia donde alumbra (y anda de lado o de espaldas)
    float to = q.yaw;
    const float rel = move ? atan2f(-mx, mz) : 0;     // positivo, a la izquierda
    if (lit || focus > .1f) to = move ? camYaw + (mz >= 0 ? clampf(rel, -.85f, .85f) : clampf(wrap(rel + PI), -.6f, .6f)) : fabsf(wrap(camYaw - q.yaw)) > .55f ? camYaw : q.yaw;
    else if (move) to = atan2f(dir.x, dir.z);
    if (dodgeT < .42f) to = lit ? camYaw : atan2f(dodgeDir_.x, dodgeDir_.z);
    q.yaw = turn(q.yaw, to, dt * (running ? 7.f : 9.f));
    q.p = q.p + q.vel * dt;
    q.seated = false;
    if (move) { const int k = push(q.p, dir); lockT_ -= dt; if (k >= 0 && lockT_ <= 0) lockT_ = 2.4f, locked = true, noise(SFX_DOOR_LOCKED, world->door[k].c, .9f); }
    const V3 before = q.p;
    if (world->slide(q.p, .28f, 1.65f)) { const V3 e = (q.p - before) * (1 / dt); q.vel = q.vel + V3{e.x, 0, e.z} * .5f; if (len(q.vel) > top + 1) q.vel = norm(q.vel) * top; }
    // Las cuestas muy fuertes no se suben
    const float g = world->floor(q.p.x, q.p.z, q.p.y);
    if (g > q.p.y + .55f) q.p = before - q.vel * dt, q.vel = {};
    // A la gente se la aparta con suavidad: en un paso estrecho se puede pasar de lado
    for (Person& o : who) if (&o != &q && o.on && !o.hidden && !o.seated) { const float d2 = dist2(o.p, q.p); if (d2 < .27f && fabsf(o.p.y - q.p.y) < 1) { const float d = sqrtf(d2 + 1e-4f), k = (.52f - d) / d * minF2(1, dt * 7); const V3 e = q.p - o.p; q.p.x += e.x * k, q.p.z += e.z * k; if (!o.scripted && o.state != Npc::Talking) o.p.x -= e.x * k, o.p.z -= e.z * k; } }
  }
  if (!q.seated) q.p.y = approach(q.p.y, world->floor(q.p.x, q.p.z, q.p.y), dt * (dodgeT < .5f ? 9.f : 5.f)); else q.p.y = q.seatY;
  // Linterna y pilas
  if (lit && in.control) {
    pack.battery -= dt * (focus > .5f ? 4.2f : .62f) * (.8f + .2f * level);
    pack.battery = maxF2(0, pack.battery);
    if (pack.battery < 3) {
      if (pack.spares > 0) { swapT_ += dt; if (swapT_ > .7f) --pack.spares, pack.battery = 100, swapT_ = 0, snd->ui(SFX_BATTERY, .9f); }
    }
  }
  // Nunca se queda a oscuras del todo: sin concentrar vuelve hasta el 12 %, y junto a una luz fija, hasta el 50 %
  if (focus < .1f) { const float most = safe > .3f ? 50.f : 12.f; if (pack.battery < most) pack.battery = minF2(most, pack.battery + dt * (safe > .3f ? 3.6f : 1.5f)); }
  // Temple: vuelve con la luz
  if (!dead) { regenT_ = hitT; if (safe > .3f && hitT > 1.5f) calm = minF2(100, calm + dt * 9); else if (hitT > 7 && calm < 70 && threats() == 0) calm = minF2(70, calm + dt * 2.2f); }
  // Cuerpo
  Rig& r = q.rig;
  const bool up = lit && pack.torch && !gestWhole(r.gest) && r.gest != Gest::Use && r.gest != Gest::Stumble;
  r.aim = approach(r.aim, up ? 1.f : 0.f, dt * 5);
  float ay = wrap(camYaw - q.yaw), ap = camPitch * .95f;
  if (!in.control) { ay = 0, ap = -.10f; if (q.lookWho >= 0 && who[q.lookWho].on) { const V3 h = who[q.lookWho].p; ay = clampf(wrap(yawTo(q.p, h) - q.yaw), -1, 1) * .7f, ap = -.45f; } else if (q.lookWho == -2) { const V3 e = q.lookAt - headOf(q); ay = clampf(wrap(atan2f(e.x, e.z) - q.yaw), -1.2f, 1.2f), ap = clampf(atan2f(e.y, sqrtf(e.x * e.x + e.z * e.z)), -.6f, .6f); } }
  r.aimYaw = clampf(r.aimYaw + wrap(ay - r.aimYaw) * clampf(dt * 14, 0, 1), -1.35f, 1.35f), r.aimPitch += (ap - r.aimPitch) * clampf(dt * 14, 0, 1);
  if (in.control) r.wantYaw = wrap(camYaw - q.yaw), r.wantPitch = camPitch * .7f, r.lookK = fabsf(r.wantYaw) < 2.1f ? .85f : 0;
  else if (q.lookWho >= 0 && who[q.lookWho].on) { const V3 e = headOf(who[q.lookWho]) - headOf(q); r.wantYaw = wrap(atan2f(e.x, e.z) - q.yaw), r.wantPitch = atan2f(e.y, sqrtf(e.x * e.x + e.z * e.z)), r.lookK = 1; }
  else if (q.lookWho == -2) { const V3 e = q.lookAt - headOf(q); r.wantYaw = wrap(atan2f(e.x, e.z) - q.yaw), r.wantPitch = atan2f(e.y, sqrtf(e.x * e.x + e.z * e.z)), r.lookK = 1; }
  else r.lookK = 0;
  r.crouch = approach(r.crouch, quiet ? 1.f : 0.f, dt * 4), r.quake = maxF2(0, 1 - calm / 45) * .8f;
  if (in.control) r.mood = approach(r.mood, threats() || calm < 40 ? -.9f : -.1f, dt);
  rigStep(r, rigIn(q), dt);
  walkSound(r.steps, lastSteps_[0], r.stepAt, r.run > .5f, quiet);
  if (sc->night() > .5f && q.p.y < 90 && world->buildingAt(q.p) < 0 && fmodf(now_, 3.2f - r.run * 1.6f) < dt) sc->puff(Puff::Breath, headOf(q) + fwd(q.yaw) * .16f + V3{0, -.06f, 0}, 1, fwd(q.yaw) * .3f);
}
Shot Cast::camera(float dt) {
  const Person& q = me();
  const bool in = world->buildingAt(q.p) >= 0;
  swayT_ += dt;
  shoulderK += (shoulder - shoulderK) * clampf(dt * 6, 0, 1);
  const float run = q.rig.run, h = kCast[q.who].height;
  const V3 f{sinF(camYaw) * cosF(camPitch), sinF(camPitch), cosF(camYaw) * cosF(camPitch)}, r = rgt(camYaw);
  // Eje de la camara: el hombro, algo suavizado en vertical para no copiar cada escalon
  V3 pivot = q.p + V3{0, h * (.88f - .10f * q.rig.crouch), 0};
  if (!camInit_) eyeNow_ = pivot, camInit_ = true;
  eyeNow_.x = pivot.x, eyeNow_.z = pivot.z, eyeNow_.y += (pivot.y - eyeNow_.y) * clampf(dt * 12, 0, 1);
  pivot = eyeNow_;
  const float want = mix(mix(in ? 1.55f : 2.25f, in ? 1.7f : 2.75f, run), in ? 1.15f : 1.45f, focus), side = mix(in ? .36f : .46f, .52f, focus) * shoulderK;
  const V3 a = pivot + r * side * world->ray(pivot, pivot + r * side * 1.25f, .16f);
  const V3 b = a - f * want + V3{0, .10f + .08f * run, 0};
  const float k = world->ray(a, b, .20f), d = want * k;
  camDist_ = d < camDist_ ? d : camDist_ + (d - camDist_) * clampf(dt * 4, 0, 1);              // se acerca al instante, se aleja despacio
  Shot s;
  s.eye = a - f * camDist_ + V3{0, (.10f + .08f * run) * (camDist_ / want), 0};
  const float n = .006f + .010f * run + .05f * shake;
  s.eye = s.eye + r * (sinF(swayT_ * 1.3f) * n) + V3{0, sinF(swayT_ * 1.9f + 1) * n + shake * .03f * sinF(swayT_ * 47), 0};
  s.at = s.eye + f * 10 + r * (shake * .25f * sinF(swayT_ * 39)) + V3{0, .03f * sinF(q.rig.phase * 4 * PI) * run, 0};
  s.fov = mix(mix(58, 65, run), 44, focus) + (danger > .5f ? 2 * (danger - .5f) * 3 : 0);
  return s;
}

// ---- Personas del pueblo ----------------------------------------------------------------------------------------------------------
void Cast::scare(V3 p, float r, float secs) { for (int i = 1; i < kPeople; ++i) { Person& q = who[i]; if (q.on && !q.scripted && dist2(q.p, p) < r * r && q.state != Npc::Reacting) q.before = q.state, q.state = Npc::Reacting, q.reactT = secs * (.7f + .6f * hash01((uint32_t)i, (uint32_t)(now_ * 10))), q.scare = p; } }
void Cast::npc(int i, float dt) {
  Person& q = who[i];
  const Person& pl = who[0];
  const float d = pl.on ? sqrtf(dist2(q.p, pl.p)) : 0;
  q.lod = d;
  if (!world->loaded(q.p)) { if (q.scripted && !q.arrived) q.p = q.goal, q.arrived = true; return; }   // su trozo de mundo no esta en memoria
  q.talkT = maxF2(0, q.talkT - dt);
  // Lejos se simula a saltos: fuera de la vista, a 25 m, diez veces por segundo; a 60, dos (diez si se ve). Los del guion, enteros
  const bool seen = sc->visible(q.p + V3{0, 1, 0}, 1.2f);
  const float every = q.scripted || d < 25 ? 0 : d > 60 ? seen ? .1f : .5f : seen ? 0 : .1f;
  if (every > 0) { q.owed += dt; if (q.owed < every - .001f) return; dt = q.owed, q.owed = 0; } else q.owed = 0;
  auto face = [&](V3 to, float k) { q.yaw = turn(q.yaw, yawTo(q.p, to), dt * k); };
  auto done = [&] { q.state = q.follow >= 0 ? Npc::Following : q.nstop ? Npc::Waiting : Npc::Idle; };
  // --- Percepcion, en unas pocas vueltas por segundo ---
  if ((q.calmT -= dt) <= 0) {
    q.calmT = .25f + .1f * hash01((uint32_t)i, (uint32_t)(now_ * 7));
    if (!q.scripted) {
      const float glare = lit && d < 9 ? torchOn(headOf(q), .15f) : 0;
      if (glare > .35f && q.state != Npc::Reacting && q.state != Npc::Talking && fabsf(wrap(yawTo(q.p, pl.p) - q.yaw)) < 1.4f) rigGesture(q.rig, Gest::Shield), q.before = q.state, q.state = Npc::Reacting, q.reactT = 1.6f, q.scare = pl.p;
      const bool calmState = q.state == Npc::Idle || q.state == Npc::Waiting;
      if (calmState && d < 6 && d > .1f && world->sees(headOf(q), headOf(pl)) && len(pl.vel) > .5f && fabsf(wrap(yawTo(q.p, pl.p) - q.yaw)) < 1.9f) { if (q.lookWho != 0 && hash01((uint32_t)i, (uint32_t)now_) > .5f) rigGesture(q.rig, Gest::Nod); q.lookWho = 0, q.waitT = 2.5f; q.state = Npc::Observing; }
      if (running && d < 3.5f && calmState) q.before = q.state, q.state = Npc::Investigating, q.reactT = 2.2f;
      // Dos vecinos parados a un paso: charlan
      if (calmState && q.chat < 0) for (int k = 1; k < kPeople; ++k) if (k != i && who[k].on && !who[k].scripted && who[k].chat < 0 && (who[k].state == Npc::Idle || who[k].state == Npc::Waiting) && dist2(who[k].p, q.p) < 2.3f * 2.3f && !who[k].seated == !q.seated) { q.chat = (int8_t)k, who[k].chat = (int8_t)i, q.talkT = 0; break; }
    }
  }
  if (q.chat >= 0) {
    Person& o = who[q.chat];
    if (!o.on || o.chat != i || dist2(o.p, q.p) > 9 || q.state == Npc::Reacting || (q.state != Npc::Idle && q.state != Npc::Waiting && q.state != Npc::Talking)) { if (o.chat == i) o.chat = -1; q.chat = -1; if (q.state == Npc::Talking) done(), rigGesture(q.rig, q.hold); }
    else {
      q.state = Npc::Talking, q.lookWho = q.chat;
      const bool mine = ((int)(now_ / 3.7f) & 1) == (i < q.chat);
      if (mine) { if (q.rig.gest == Gest::None || q.rig.gest == q.hold || q.rig.gest == Gest::Nod) rigGesture(q.rig, q.seated ? Gest::SitTalk : hash01((uint32_t)(now_ / 3.7f), (uint32_t)i) > .5f ? Gest::TalkHands : Gest::Talk); q.rig.talk = .30f + .30f * sinF(now_ * 13 + i) * sinF(now_ * 4.7f); }
      else if (q.rig.gest == Gest::TalkHands || q.rig.gest == Gest::Talk || q.rig.gest == Gest::SitTalk) rigGesture(q.rig, q.hold), q.rig.talk = 0;
      if (!q.seated) face(o.p, 3);
      if ((q.nextT -= dt) < -14) o.chat = -1, q.chat = -1, q.nextT = 0, done(), q.waitT = 0;
    }
  }
  // --- Estado ---
  bool moving = false;
  switch (q.state) {
    case Npc::Reacting:
      q.reactT -= dt, q.rig.mood = -1;
      if (!q.seated) face(q.scare, 6);
      if (q.rig.gest == Gest::None || q.rig.gest == q.hold) rigGesture(q.rig, Gest::Scared);
      if (q.reactT <= 0) q.rig.mood = 0, rigGesture(q.rig, q.hold), q.state = q.before == Npc::Talking || q.before == Npc::Reacting ? Npc::Idle : q.before, q.state = q.state == Npc::Observing ? Npc::Idle : q.state, q.chat = -1;
      break;
    case Npc::Investigating:
      q.reactT -= dt, q.lookWho = 0;
      if (!q.seated) face(pl.p, 4);
      if (q.reactT <= 0) q.lookWho = -1, done(), q.state = Npc::Returning;
      break;
    case Npc::Observing:
      q.waitT -= dt;
      if (q.waitT <= 0 || d > 8) q.lookWho = -1, done();
      break;
    case Npc::Following: {
      const Person& o = who[q.follow < 0 ? 0 : q.follow];
      const float k = sqrtf(dist2(q.p, o.p));
      const V3 spot = o.p - fwd(o.yaw) * 1.5f + rgt(o.yaw) * (i & 1 ? .8f : -.8f);
      if (k > (q.arrived ? 3.0f : 1.7f)) { q.arrived = false, moving = true; const float sp = k > 6 ? 4.4f : k > 3.4f ? 2.6f : 1.5f; follow(q.p, q.yaw, q.vel, q.path, spot, sp, dt, .26f, q.nextT, 6); if (k > 26) warp(q, spot, o.yaw), q.state = Npc::Following; }
      else q.arrived = true, q.lookWho = 0;
      break;
    }
    case Npc::Walking: case Npc::Running: case Npc::Returning: {
      if (q.state == Npc::Returning && q.arrived) { if (!q.nstop) { q.state = Npc::Idle; break; } }
      if (q.arrived) { done(); break; }
      moving = true;
      const float sp = (q.run ? 3.8f : 1.30f * (.85f + .3f * hash01((uint32_t)i, 9))) * (.6f + .4f * kCast[q.who].style.stride);
      if (follow(q.p, q.yaw, q.vel, q.path, q.goal, sp, dt, .24f, q.nextT, 6)) { q.arrived = true; moving = false; done(); if (q.nstop && !q.scripted) { const Stop& s = q.stop[q.at]; q.hold = s.gest, q.waitT = s.secs * (.7f + .6f * hash01((uint32_t)i, (uint32_t)now_)); if (const Place* pp = world->place(s.place)) q.wantYaw = pp->yaw; if (gestWhole(s.gest)) q.seated = s.gest == Gest::Sit || s.gest == Gest::SitTalk; rigGesture(q.rig, q.hold); } else if (q.hold != Gest::None) rigGesture(q.rig, q.hold); }
      const float e = sqrtf(dist2(q.p, q.goal));
      if (e < q.lastD - .05f) q.lastD = e, q.stuckT = 0; else q.stuckT += dt;
      if (q.stuckT > 3) { q.nextT = 0; if (q.stuckT > 7 && (!sc->visible(q.p + V3{0, 1, 0}, 1) || q.scripted)) { const float y = q.wantYaw; const Npc st = q.state; q.p = q.goal, q.p.y = world->floor(q.p.x, q.p.z, q.goal.y + .4f), q.wantYaw = y, q.state = st, q.stuckT = 0; } }
      break;
    }
    case Npc::Waiting:
      if ((q.waitT -= dt) <= 0 && q.nstop && !q.scripted) {   // siguiente parada de su rutina
        q.at = (q.at + 1) % q.nstop;
        // Si hay otro vecino parado cerca, a veces se acerca a charlar antes de seguir
        int near = -1;
        for (int k = 1; k < kPeople && near < 0; ++k) { const Person& o = who[k]; if (k != i && o.on && !o.scripted && !o.seated && o.chat < 0 && o.state == Npc::Waiting && dist2(o.p, q.p) < 196 && dist2(o.p, q.p) > 6 && fabsf(o.p.y - q.p.y) < 1.5f && hash01((uint32_t)i, (uint32_t)(now_ * .2f)) < .6f) near = k; }
        if (near > 0) {
          Person& o = who[near];
          V3 at = o.p + norm(V3{q.p.x - o.p.x, 0, q.p.z - o.p.z}) * 1.25f;
          if (world->nearest(at, 1)) { at.y = world->floor(at.x, at.z, o.p.y + .4f), o.waitT = maxF2(o.waitT, 16), q.hold = Gest::None, walkTo(q, at, false, yawTo(at, o.p)); break; }
        }
        if (const Place* p = world->place(q.stop[q.at].place)) { q.hold = Gest::None; walkTo(q, {p->x, p->y, p->z}, false, p->yaw); }
      }
      break;
    case Npc::Talking: break;
    default: if (q.nstop && !q.scripted) q.state = Npc::Waiting; break;
  }
  // Dos personas no ocupan el mismo sitio
  if (!q.scripted && !q.seated) for (int k = 1; k < kPeople; ++k) {
    const Person& o = who[k];
    const float s2 = k == i || !o.on || o.hidden || fabsf(o.p.y - q.p.y) > 1 ? 9 : dist2(o.p, q.p);
    if (s2 >= .55f) continue;
    const float s = sqrtf(s2);
    const V3 e = s > .03f ? V3{(q.p.x - o.p.x) / s, 0, (q.p.z - o.p.z) / s} : fwd((float)i * 1.7f), to = q.p + e * (dt * .8f);
    if (world->walkable(to.x, to.z)) q.p.x = to.x, q.p.z = to.z;
  }
  if (q.scripted && !moving && !q.seated && q.lookWho != -1 && q.state == Npc::Idle) { const V3 e = q.lookWho >= 0 ? who[q.lookWho].p : q.lookAt; if (fabsf(wrap(yawTo(q.p, e) - q.yaw)) > .75f && dist2(e, q.p) > .1f) q.wantYaw = yawTo(q.p, e); }   // nadie habla de espaldas
  if (!moving) { q.vel = q.vel * maxF2(0, 1 - dt * 10); if (q.wantYaw < 90 && q.state != Npc::Reacting && q.state != Npc::Investigating && q.chat < 0) q.yaw = turn(q.yaw, q.wantYaw, dt * 3.5f); }
  if (q.seated) q.p.y = world->floor(q.p.x, q.p.z, q.p.y);
  // --- Cuerpo ---
  Rig& r = q.rig;
  int lw = q.lookWho;
  V3 target = q.lookAt;
  if (lw >= 0 && who[lw].on) target = headOf(who[lw]); else if (lw >= 0) lw = -1;
  if (lw == -1 && !q.scripted && d < 4.5f && pl.on) lw = 0, target = headOf(pl);
  if (lw != -1) { const V3 e = target - headOf(q); r.wantYaw = wrap(atan2f(e.x, e.z) - q.yaw), r.wantPitch = atan2f(e.y, sqrtf(e.x * e.x + e.z * e.z)), r.lookK = fabsf(r.wantYaw) < 2.2f ? 1 : 0; } else r.lookK = 0;
  if (q.talkT <= 0 && q.chat < 0) r.talk = 0;
  rigStep(r, rigIn(q), dt);
  if (d < 14) walkSound(r.steps, lastSteps_[i], r.stepAt, q.run, true); else lastSteps_[i] = r.steps;
}

// ---- Linterna y dibujo -----------------------------------------------------------------------------------------------------------------
float Cast::torchOn(V3 p, float r) const {
  if (!lit || !pack.torch) return 0;
  const V3 d = p - handAt_;
  const float z = dot(d, beamDir_);
  if (z < .3f || z > 16) return 0;
  const float side = sqrtf(maxF2(0, dot(d, d) - z * z)), t = maxF2(0, side - r) / (z * mix(.46f, .26f, focus));
  if (t >= 1) return 0;
  const float power = pack.battery > 2 ? 1 : .4f;
  if (!world->sees(handAt_, p)) return 0;
  return (1 - t * t) * power * (1 - .6f * swarm) * minF2(1, 1.25f - z / 18);
}
void Cast::draw() {
  Pose* const pose = &pose_;                                    // una basta: scene copia los huesos
  const V3 eye = camEye;
  for (int i = 0; i < kPeople; ++i) {
    Person& q = who[i];
    if (!q.on || q.hidden) continue;
    const float d = len(q.p + V3{0, 1, 0} - eye);
    if (d > sc->gfx().environment().fogEnd + 3) continue;
    const float s = kCast[q.who].height / kHumanHeight;
    const M4 m = bodyMatrix(q.p, q.yaw, s);
    if (i && !sc->visible(q.p + V3{0, 1, 0}, 1.4f)) continue;
    rigPose(q.rig, rigIn(q), *pose);
    const V3 hand = m.point(handAt(*pose, kHuman, 1));
    if (i == 0) {
      const V3 dw{sinF(q.yaw + q.rig.aimYaw) * cosF(q.rig.aimPitch), sinF(q.rig.aimPitch), cosF(q.yaw + q.rig.aimYaw) * cosF(q.rig.aimPitch)};
      handAt_ = hand + dw * .10f, beamDir_ = dw;
      if (camControl) { const V3 far = camEye + camDir * 11; beamDir_ = norm(lerp(dw, norm(far - handAt_), .85f)); }
    }
    if (i > 0 || d > .75f) sc->person(q.who, m, *pose, q.rig.face, i ? d : minF2(d, 5));
    if (kCast[q.who].cane && !gestWhole(q.rig.gest) && d < 30) { const V3 h = m.point(handAt(*pose, kHuman, 0)); M4 k = bodyMatrix(h, q.yaw, 1); const float g = h.y - world->floor(h.x, h.z, q.p.y); sc->cane(k * scale({1, clampf(g / .86f, .6f, 1.2f), 1})); }
    if (i == 0 && pack.torch && (q.rig.aim > .3f) && d > .75f) {
      const V3 z = beamDir_, x = norm(cross({0, 1, 0}, z)), y = cross(z, x);
      M4 t;
      t.m[0] = x.x, t.m[1] = x.y, t.m[2] = x.z, t.m[4] = y.x, t.m[5] = y.y, t.m[6] = y.z, t.m[8] = z.x, t.m[9] = z.y, t.m[10] = z.z, t.m[12] = hand.x, t.m[13] = hand.y, t.m[14] = hand.z;
      sc->handTorch(t);
    }
  }
  for (int i = 0; i < kFoes; ++i) {
    FoeInst& f = foes[i];
    if (!f.on || f.state == FoeState::Hidden) continue;
    const float d = len(f.p + V3{0, 1, 0} - eye);
    if (d > sc->gfx().environment().fogEnd + 4 || !sc->visible(f.p + V3{0, 1, 0}, 2)) continue;
    static const Style FS[F_COUNT] = {{.10f, 1, .6f, .75f, .8f, .5f, 1, 1}, {.10f, 1, .5f, 1.05f, .7f, 0, 1, 1}, {0, 1, 1, .5f, 1, 0, 1, 1}, {}, {0, 1.6f, .7f, .8f, 1.6f, 0, 1, 1}};
    const float s = f.kind == F_CAPATAZ ? 1.28f : f.kind == F_CAN ? 1.18f : f.kind == F_CALLADO ? 1.06f : 1;
    const RigIn in{f.p, f.vel, f.yaw, s, &FS[f.kind], f.kind == F_ZAHORI ? &kTall : f.kind == F_CAN ? &kDog : &kHuman};
    const FoeLook l{f.kind, f.alarm, clampf(f.burn * .8f + (f.state == FoeState::Kneel ? .4f : 0), 0, 1), f.attack, f.rise};
    if (f.kind == F_CAN) dogPose(f.dog, in, l, *pose); else foePose(f.rig, in, l, *pose);
    sc->foe(f.kind, bodyMatrix(f.p, f.yaw, s), *pose, d, clampf(f.burn, 0, 1), f.fade);
  }
  for (const Flare& f : flare) if (f.on) { const float k = minF2(1, f.t * .5f) * (.8f + .2f * hash01((uint32_t)(now_ * 25), 3)); sc->lamp(f.p + V3{0, .35f, 0}, 8.5f, 1.2f * k), sc->sprite(FX_GLOW, FP_RED, f.p + V3{0, -.7f, 0}, .9f * k, 1.8f * k, .9f), sc->sprite(FX_GLOW, FP_WHITE, f.p + V3{0, -.05f, 0}, .16f, .32f, 1); }
  if (swarm > .02f) for (int i = 0; i < (int)(46 * swarm); ++i) { const float a = now_ * (2.2f + hash01((uint32_t)i, 1) * 3) + i * 1.7f, r = .35f + .9f * hash01((uint32_t)i, 2), y = .7f * sinF(now_ * (1.3f + hash01((uint32_t)i, 3) * 2) + i); if ((int)(now_ * 14 + i) & 1) sc->sprite(FX_MOTH, FP_MOTH, swarmAt + V3{sinF(a) * r, y, cosF(a) * r}, .05f, .07f, .75f); else sc->sprite(FX_MOTH, FP_MOTH, swarmAt + V3{sinF(a) * r, y, cosF(a) * r}, .025f, .07f, .55f); }
  if (lit && pack.torch && who[0].on && !who[0].hidden && who[0].rig.aim > .2f) {
    Torch t;
    t.step = sc->detail < .75f ? 16 : 8;
    t.on = true, t.p = handAt_, t.dir = beamDir_;
    const float low = pack.battery > 18 ? 1 : pack.battery > 2 ? .78f + .22f * (hash01((uint32_t)(now_ * 11), 1) > .2f) : .34f + .10f * hash01((uint32_t)(now_ * 9), 1);
    t.tanOut = mix(.52f, .27f, focus), t.power = mix(1.45f, 2.5f, focus) * low * (1 - .62f * swarm) * who[0].rig.aim, t.range = mix(30, 38, focus);
    sc->torch(t, true);
  }
}
}  // namespace lb
