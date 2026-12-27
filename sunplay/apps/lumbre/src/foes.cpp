// Entidades. Cada una entiende la luz a su manera:
//   callado     avanza cuando no lo miras con luz; el haz lo frena, lo quema y lo pone de rodillas. No pisa la luz de una farola
//   zahori      no ve: oye. Corre hacia los pasos y hacia el calor de la linterna; solo una luz fuerte y fija lo deshace
//   lavandera   quieta junto al agua hasta que la molestas; de cerca apaga la linterna
//   can         ronda fuera del haz y ataca por la espalda; tres sustos de luz lo deshacen
//   capataz     la linterna no le hace nada: hay que llevarlo bajo los focos
#include "actors.h"
namespace lb {
FoeInst& Cast::spawnFoe(int id, Foe k, V3 p, float yaw, FoeState s) {
  FoeInst* f = foe(id);
  if (!f) for (FoeInst& q : foes) if (!q.on) { f = &q; break; }
  if (!f) { f = &foes[0]; for (FoeInst& q : foes) if (q.state == FoeState::Dissolve || q.state == FoeState::Hidden) f = &q; }
  *f = FoeInst{};
  if (world->ready(p, 2)) p.y = world->floor(p.x, p.z, p.y + .3f);
  f->on = true, f->id = (uint8_t)id, f->kind = k, f->p = f->home = f->goal = p, f->yaw = yaw, f->state = s, f->rig.seed = hash01((uint32_t)id, 31), f->side = id & 1 ? 1.f : -1.f, f->fade = s == FoeState::Rise ? 0 : 1, f->hp = k == F_CAPATAZ ? 3 : 1;
  static const Style st{.1f, 1, .6f, .8f, .8f, 0, 1, 1};
  const RigIn in{p, {}, yaw, 1, &st, k == F_ZAHORI ? &kTall : k == F_CAN ? &kDog : &kHuman};
  if (k == F_CAN) dogReset(f->dog, in); else { const float sd = f->rig.seed; rigReset(f->rig, in); f->rig.seed = sd; }
  if (s == FoeState::Rise) sc->puff(Puff::Shade, p + V3{0, .5f, 0}, 12), noise(SFX_DRONE_HIT, p, .7f, .8f + .3f * f->rig.seed);
  return *f;
}
void Cast::endFoe(FoeInst& f) {
  if (f.state == FoeState::Dissolve) return;
  f.state = FoeState::Dissolve, f.t = 0, ++dissolved;
  noise(SFX_DISSOLVE, f.p, 1), sc->puff(Puff::Embers, f.p + V3{0, 1, 0}, 16), sc->puff(Puff::Shade, f.p + V3{0, .8f, 0}, 8), sc->puff(Puff::Motes, f.p + V3{0, 1.2f, 0}, 6);
}
void Cast::foeStep(FoeInst& f, float dt) {
  if (f.state == FoeState::Hidden || !world->loaded(f.p)) return;
  Person& pl = me();
  f.t += dt, f.cool = maxF2(0, f.cool - dt), f.voiceT -= dt;
  const V3 v{pl.p.x - f.p.x, 0, pl.p.z - f.p.z};
  const float d = len(v), dy = fabsf(pl.p.y - f.p.y), tall = f.kind == F_ZAHORI ? 1.9f : f.kind == F_CAN ? .7f : 1.25f;
  const V3 chest = f.p + V3{0, tall, 0};
  const float beam = d < 17 ? torchOn(chest, f.kind == F_CAPATAZ ? .3f : .28f) : 0;
  f.lit += (beam - f.lit) * clampf(dt * 10, 0, 1);
  if ((f.lampT -= dt) < 0) { f.lampT = .12f; f.heard.y = world->lightAt(f.p); f.sight = d < 18 && world->sees(chest, pl.p + V3{0, 1.3f, 0}); }   // heard.y: luz fija que recibe
  const float lampL = f.heard.y;
  float flare0 = 0; V3 fp;
  for (const Flare& q : flare) if (q.on) { const float k = 1 - minF2(1, dist2(q.p, f.p) / 56); if (k > flare0) flare0 = k, fp = q.p; }
  const bool free = !dead && pl.on && !pl.scripted;
  if (free && f.state != FoeState::Dissolve && f.state != FoeState::Still && f.state != FoeState::Kneel && d < 16) danger = maxF2(danger, clampf(1.15f - d / 15, 0, 1));
  static const Style FS[F_COUNT] = {{.10f, 1, .6f, .75f, .8f, .5f, 1, 1}, {.10f, 1, .5f, 1.05f, .7f, 0, 1, 1}, {0, 1, 1, .5f, 1, 0, 1, 1}, {}, {0, 1.6f, .7f, .8f, 1.6f, 0, 1, 1}};
  float speed = 0;
  V3 to = f.p;
  bool turnOnly = false, path = true;
  auto burnBy = [&](float rate) { const float k = beam * mix(.30f, 1.0f, focus) * rate + maxF2(0, flare0 - .3f) * .9f * rate; f.burn = clampf(f.burn + (k > .04f ? k * dt / level : -.16f * dt), 0, 1.05f); if (k > .15f && fmodf(f.t, .32f) < dt) noise(SFX_BURN, f.p, .5f * k + .2f, 1 + f.burn * .4f); };
  auto strike = [&](float reach, float dmg, float len_) {   // ataque comun: carga, golpe, espera
    f.attack += dt / len_, speed = 0;
    if (f.attack > .5f && f.attack - dt / len_ <= .5f && d < reach && dy < 1.6f && free) hurt(dmg, f.p), noise(f.kind == F_CAPATAZ ? SFX_CAPATAZ_HIT : SFX_CALLADO_NEAR, f.p, 1);
    if (f.attack >= 1) f.attack = 0, f.cool = f.kind == F_CAPATAZ ? 1.6f : 2.1f, f.state = FoeState::Chase;
  };
  switch (f.state) {
    case FoeState::Rise: f.fade = minF2(1, f.t / 1.4f), f.rise = f.fade; turnOnly = true, to = pl.p; if (f.t > 1.5f) f.state = FoeState::Hunt, f.t = 0; break;
    case FoeState::Still: f.rise = f.kind == F_LAVANDERA ? 0 : 1; if (f.kind == F_LAVANDERA && f.voiceT < 0 && d < 16) f.voiceT = 2.1f, noise(SFX_WASH, f.p, .5f); break;   // adorno del guion
    case FoeState::Dissolve: f.fade = maxF2(0, 1 - f.t / .9f), f.burn = 1; if (f.t > .3f && fmodf(f.t, .1f) < dt) sc->puff(Puff::Embers, f.p + V3{0, 1.4f * f.fade, 0}, 3); if (f.t > .95f) f.on = false; return;
    default: break;
  }
  if (f.state > FoeState::Rise && f.state != FoeState::Still) switch (f.kind) {
    // ------------------------------------------------------------------------------------------------
    case F_CALLADO: {
      f.rise = 1, burnBy(1.05f);
      if (f.state == FoeState::Kneel) {                      // recuerda quien era: se le puede nombrar
        f.alarm = approach(f.alarm, 0, dt * 2), speed = 0;
        if (canName && d < 3.2f && free) nameable = &f;
        if (beam > .25f) f.burn = minF2(1.05f, f.burn + dt * .55f), f.hp -= dt * (focus > .5f ? .9f : .4f); else f.hp = minF2(1, f.hp + dt * .1f);
        if (f.hp <= 0) return endFoe(f);
        if (f.t > (canName ? 5.5f : 4.0f)) f.burn = .45f, f.state = FoeState::Chase, f.t = 0;
        break;
      }
      if (f.burn >= 1) { f.state = FoeState::Kneel, f.t = 0, f.hp = 1, f.attack = 0; noise(SFX_CALLADO, f.p, .9f, .8f); break; }
      if (f.attack > 0) { if (beam * focus > .4f || flare0 > .4f) f.attack = 0, f.cool = 1.5f; else strike(1.75f, 26, .95f); f.alarm = 1; break; }
      const bool block = lampL > .30f || flare0 > .35f;
      if (!free) { speed = 0; break; }
      f.alarm = approach(f.alarm, d < 9 ? 1.f : .25f, dt * 1.5f);
      to = pl.p, speed = (d > 9 ? 1.5f : 2.25f) * (.85f + .3f * f.rig.seed) * (.8f + .2f * level) * (1 - .78f * clampf(f.lit * (.6f + .6f * focus), 0, 1));
      if (block) { const V3 away = flare0 > .35f ? f.p - fp : f.p - pl.p; to = f.p + norm(V3{away.x, 0, away.z}) * 4, speed = 2.0f, path = false; if (f.voiceT < 0) f.voiceT = 3, noise(SFX_CALLADO, f.p, .6f, 1.1f); }
      else if (safe > .34f && d < 7.5f && f.sight) speed = 0, turnOnly = true;   // espera en el borde de la luz, pero a la vista
      else if (d < 1.45f && f.cool <= 0 && dy < 1.5f) f.attack = .01f;
      if (f.voiceT < 0) f.voiceT = 2.6f + 3 * f.rig.seed, noise(d < 6 ? SFX_CALLADO_NEAR : SFX_CALLADO, f.p, .8f, .9f + .3f * f.rig.seed);
      break;
    }
    // ------------------------------------------------------------------------------------------------
    case F_ZAHORI: {
      f.rise = 1;
      const float loud = !free ? 0 : running ? 15 : dodgeT < .4f ? 13 : quiet ? 1.3f : len(pl.vel) > .5f ? 6.2f : 1.0f, heat = lit && free ? (focus > .5f ? 11.f : 7.5f) : 0;
      const bool notices = d < loud || (d < heat && beam > .05f) || (d < 1.5f && free);
      if (lampL > .55f) { f.burn = minF2(1.05f, f.burn + dt * .42f / level); if (fmodf(f.t, .3f) < dt) noise(SFX_BURN, f.p, .7f); if (f.burn >= 1) return endFoe(f); } else f.burn = maxF2(0, f.burn - dt * .05f);
      if (flare0 > .05f) f.goal = fp, f.state = FoeState::Hunt, f.t = 0, f.alarm = maxF2(f.alarm, .6f);   // la bengala le llama mas que tu
      else if (notices) { if (f.state != FoeState::Chase) noise(SFX_ZAHORI_CRY, f.p, 1, .95f + .1f * f.rig.seed); f.state = FoeState::Chase, f.goal = pl.p, f.t = 0; }
      if (f.attack > 0) { strike(2.4f, 38, .85f), f.alarm = 1; break; }
      if (f.state == FoeState::Chase) {
        f.alarm = approach(f.alarm, 1, dt * 4), to = f.goal, speed = 4.0f * (.85f + .15f * level) * (1 - .3f * f.lit) * (lampL > .5f ? .35f : 1);
        if (d < 1.9f && f.cool <= 0 && notices) f.attack = .01f;
        if (f.t > .5f && dist2(f.p, f.goal) < 1.2f) f.state = FoeState::Hunt, f.t = 0;
        if (f.t > 7) f.state = FoeState::Hunt, f.t = 0;
      } else if (f.state == FoeState::Hunt) {               // tantea alrededor de lo ultimo que oyo
        f.alarm = approach(f.alarm, .35f, dt * .5f);
        to = f.goal + V3{sinF(f.t * .7f + f.rig.seed * 6) * 3, 0, cosF(f.t * .6f) * 3}, speed = 1.1f;
        if (f.t > 9) f.state = FoeState::Wander, f.t = 0;
      } else {                                              // ronda por su zona, golpeando con la vara
        f.alarm = approach(f.alarm, 0, dt * .4f);
        if (dist2(f.p, f.goal) < 1.5f || f.t > 14) { const float a = hash01((uint32_t)(now_ * 10), f.id) * 2 * PI, r = 3 + 6 * hash01((uint32_t)(now_ * 10), f.id + 9u); f.goal = f.home + V3{sinF(a) * r, 0, cosF(a) * r}, world->nearest(f.goal, 3), f.t = 0; }
        to = f.goal, speed = .95f;
      }
      if (f.voiceT < 0) f.voiceT = f.alarm > .6f ? .35f : 1.15f, noise(SFX_ZAHORI_CLICK, f.p, .75f, .9f + .3f * f.alarm);
      break;
    }
    // ------------------------------------------------------------------------------------------------
    case F_LAVANDERA: {
      const float out = sqrtf(dist2(f.p, f.home));
      const bool bother = free && ((d < 5.5f && !quiet) || d < 2.2f || beam * (.4f + focus) > .45f);
      if (f.state == FoeState::Hunt) f.state = FoeState::Wander;
      if (f.state == FoeState::Wander) {
        f.rise = approach(f.rise, 0, dt * .9f), f.alarm = approach(f.alarm, 0, dt), f.burn = maxF2(0, f.burn - dt * .1f);
        if (out > .8f) to = f.home, speed = f.rise > .5f ? 1.6f : 0, f.rise = maxF2(f.rise, .8f);
        if (f.voiceT < 0) f.voiceT = 2.2f, noise(SFX_WASH, f.p, .6f);
        if (bother) f.state = FoeState::Chase, f.t = 0, noise(SFX_WAIL, f.p, 1);
        break;
      }
      f.rise = approach(f.rise, 1, dt * 1.3f), f.alarm = approach(f.alarm, 1, dt), burnBy(.62f);
      if (f.burn >= 1) return endFoe(f);
      if (f.attack > 0) { strike(1.8f, 24, 1.1f); break; }
      if (f.rise < .9f) { turnOnly = true, to = pl.p; break; }
      to = pl.p, speed = 2.1f * (1 - .5f * f.lit);
      if (d < 4.5f && lit) pack.battery = maxF2(0, pack.battery - dt * 9);     // se bebe la luz
      if (lampL > .3f || safe > .4f || out > 15 || flare0 > .3f || !free) f.state = FoeState::Wander, f.t = 0;
      if (d < 1.5f && f.cool <= 0) f.attack = .01f;
      if (f.voiceT < 0) f.voiceT = 4, noise(SFX_WAIL, f.p, .8f, 1.1f);
      break;
    }
    // ------------------------------------------------------------------------------------------------
    case F_CAN: {
      f.rise = 1, f.alarm = 1, path = false;
      f.burn = maxF2(0, f.burn - dt * .02f), f.dog.jaw = approach(f.dog.jaw, f.state == FoeState::Attack ? 1.f : 0.f, dt * 5);
      const float look = wrap(yawTo(pl.p, f.p) - camYaw), hot = maxF2(beam * (.55f + .6f * focus), flare0);
      if (!free) { speed = 0; break; }
      if (f.state == FoeState::Flee) { to = f.p + norm(f.p - pl.p) * 6, speed = 5.6f; if (f.t > 2.1f) f.state = FoeState::Circle, f.t = 0; break; }
      if (f.state == FoeState::Attack) {
        to = pl.p, speed = 6.2f, f.attack = d < 2.6f ? minF2(1, f.attack + dt * 2.2f) : 0;
        if (hot > .5f && d < 9) { f.state = FoeState::Flee, f.t = 0, f.attack = 0, f.burn += .36f / level, ++f.tries, noise(SFX_YELP, f.p, 1), sc->puff(Puff::Embers, f.p + V3{0, .7f, 0}, 8); if (f.burn >= 1) return endFoe(f); break; }
        if (d < 1.35f) { hurt(22, f.p), f.state = FoeState::Flee, f.t = 0, f.attack = 0; break; }
        if (safe > .36f || f.t > 4) f.state = FoeState::Flee, f.t = .9f, f.attack = 0;
        break;
      }
      // Ronda en circulo, siempre fuera del haz
      const float r = safe > .3f ? 11.5f : 7.6f, a = yawTo(pl.p, f.p) + f.side * (.55f + (fabsf(look) < .5f && lit ? .5f : 0));
      to = pl.p + V3{sinF(a) * r, 0, cosF(a) * r}, speed = fabsf(d - r) > 4 ? 5.4f : 3.0f;
      if (hash01((uint32_t)(now_ * 2), f.id) > .93f && fmodf(f.t, .5f) < dt) f.side = -f.side;
      const bool behind = fabsf(look) > 1.15f;
      if (f.state != FoeState::Circle) f.state = FoeState::Circle, f.t = 0;
      if (safe < .3f && f.t > (behind ? 1.7f : 4.6f) / (.6f + .4f * level) && d < 12) { bool busy = false; for (const FoeInst& o : foes) busy |= o.on && &o != &f && o.kind == F_CAN && o.state == FoeState::Attack; if (!busy) f.state = FoeState::Attack, f.t = 0, noise(SFX_BARK, f.p, 1, .9f + .2f * f.rig.seed); }
      if (f.voiceT < 0) f.voiceT = 1.8f + 2 * f.rig.seed, noise(SFX_GROWL, f.p, .8f);
      break;
    }
    // ------------------------------------------------------------------------------------------------
    default: {
      f.rise = 1, f.alarm = approach(f.alarm, 1, dt);
      if (f.state == FoeState::Flinch) { f.burn = maxF2(0, 1 - f.t / 3.2f); if (f.t > 3.2f) f.state = FoeState::Chase, f.t = 0; break; }
      if (lampL > .52f && f.cool < 4 && f.state != FoeState::Attack) {        // bajo un foco: se le abre una junta
        f.hp -= 1, f.state = FoeState::Flinch, f.t = 0, f.attack = 0, f.cool = 9, noise(SFX_CRACK, f.p, 1), noise(SFX_CAPATAZ_BREATH, f.p, 1, 1.4f), sc->puff(Puff::Sparks, chest, 14), shake = maxF2(shake, .6f);
        if (f.hp <= 0) return endFoe(f);
        break;
      }
      if (f.attack > 0) { strike(2.7f, 42, 1.35f); break; }
      if (beam * focus > .5f && f.cool <= 0 && f.tries < 40) f.burn = minF2(.35f, f.burn + dt); else f.burn = maxF2(0, f.burn - dt * .4f);
      to = pl.p, speed = free ? 1.45f * (.85f + .15f * level) * (1 - .45f * f.lit * focus) : 0;
      if (d < 2.3f && f.cool <= 0 && dy < 1.6f && free) f.attack = .01f;
      if (f.voiceT < 0) f.voiceT = 3.4f, noise(SFX_CAPATAZ_BREATH, f.p, 1);
      break;
    }
  }
  // --- Movimiento ---
  if (speed > .05f) {
    const float r = f.kind == F_CAPATAZ ? .42f : f.kind == F_CAN ? .35f : .26f;
    if (path && d > 1.2f) follow(f.p, f.yaw, f.vel, f.path, to, speed, dt, r, f.pathT, 5.5f);
    else {
      V3 e = to - f.p; e.y = 0;
      const V3 dir = norm(e);
      f.vel = f.vel + (dir * speed - f.vel) * clampf(dt * (f.kind == F_CAN ? 5.f : 7.f), 0, 1);
      f.p = f.p + f.vel * dt;
      if (world->slide(f.p, r, 1.4f) && f.kind == F_CAN) f.side = (f.stuck += dt) > .5f ? (f.stuck = 0, -f.side) : f.side;
      if (len(f.vel) > .2f) f.yaw = turn(f.yaw, f.kind == F_CALLADO && !path ? yawTo(f.p, pl.p) : atan2f(f.vel.x, f.vel.z), dt * 7);
    }
    f.p.y = approach(f.p.y, world->floor(f.p.x, f.p.z, f.p.y), dt * 8);
  } else { f.vel = f.vel * maxF2(0, 1 - dt * 9); if (turnOnly || f.attack > 0) f.yaw = turn(f.yaw, yawTo(f.p, turnOnly ? to : pl.p), dt * 3.5f); }
  // Entre ellas no se amontonan
  for (FoeInst& o : foes) if (&o != &f && o.on && o.state != FoeState::Hidden && dist2(o.p, f.p) < .64f) { const V3 e = f.p - o.p; const float q = sqrtf(e.x * e.x + e.z * e.z) + 1e-3f; f.p.x += e.x / q * dt * 1.4f, f.p.z += e.z / q * dt * 1.4f; }
  // Ni se meten dentro de la protagonista
  if (pl.on && !pl.hidden && dy < 1.5f) {
    const float R = f.kind == F_CAPATAZ ? 1.0f : f.kind == F_CAN ? .58f : .72f, q = sqrtf(dist2(f.p, pl.p));
    if (q < R) { const V3 e = q > .05f ? V3{(f.p.x - pl.p.x) / q, 0, (f.p.z - pl.p.z) / q} : fwd(pl.yaw), was = f.p; f.p = f.p + e * minF2(R - q, dt * 4.5f); world->slide(f.p, .26f, 1.4f); if (world->ray(was + V3{0, .9f, 0}, f.p + V3{0, .9f, 0}, .02f, false) < .99f) f.p = was; }
  }
  const float s = f.kind == F_CAPATAZ ? 1.28f : f.kind == F_CAN ? 1.18f : f.kind == F_CALLADO ? 1.06f : 1;
  const RigIn in{f.p, f.vel, f.yaw, s, &FS[f.kind], f.kind == F_ZAHORI ? &kTall : f.kind == F_CAN ? &kDog : &kHuman};
  int steps;
  if (f.kind == F_CAN) dogStep(f.dog, in, dt), f.dog.head = clampf(wrap(yawTo(f.p, pl.p) - f.yaw), -1, 1), steps = f.dog.steps; else rigStep(f.rig, in, dt), steps = f.rig.steps;
  int& last = foeSteps_[&f - foes];
  if (steps != last) { last = steps; if (f.kind == F_CAPATAZ) { noise(SFX_CAPATAZ_STEP, f.p, 1); if (d < 12) shake = maxF2(shake, .22f * (1 - d / 12)); } else if (d < 12 && f.kind != F_LAVANDERA) noise(SFX_STEP_MUD0 + (steps & 1), f.p, f.kind == F_CAN ? .25f : .4f, .8f); }
}
}  // namespace lb
