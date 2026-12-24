// Dibujo del mundo vivo: posturas con transiciones, coches, objetos, disparos, particulas y zona.
#include <algorithm>
#include "mind.h"
#include "missions.h"
#include "world.h"
namespace nr {
namespace {
// Agacharse: se suma a cualquier postura
void crouchBy(Joints& j, float k, bool moving) {
  j.move.y -= .40f * k;
  for (int s = 0; s < 2; ++s) {
    const float m = moving ? .55f : 1;
    j.r[s ? B_THIGH_R : B_THIGH_L].x = j.r[s ? B_THIGH_R : B_THIGH_L].x * (1 - .4f * k) - (s ? .75f : 1.25f) * k * (moving ? .9f : 1);
    j.r[s ? B_SHIN_R : B_SHIN_L].x = maxF2(j.r[s ? B_SHIN_R : B_SHIN_L].x * m, (s ? 1.75f : 1.55f) * k);
    j.r[s ? B_FOOT_R : B_FOOT_L].x -= (s ? .5f : .25f) * k;
  }
  j.r[B_SPINE].x += .26f * k, j.r[B_HEAD].x -= .16f * k;
}
// Arma larga: `up` 0 cruzada al pecho, 1 encarada. La suma de giros del brazo derecho deja el canon horizontal
void holdLong(Joints& j, float up, float pitch, float kick) {
  auto& r = j.r;
  r[B_ARM_R] = {mix(-.42f, -1.20f, up) - pitch * .6f * up - kick * .10f, 0, mix(-.22f, .06f, up)};
  r[B_FORE_R] = {mix(-1.15f, -.40f, up) - pitch * .4f * up, mix(.75f, .0f, up), 0};
  r[B_ARM_L] = {mix(-.62f, -1.26f, up) - pitch * .5f * up - kick * .06f, mix(-.25f, -.62f, up), mix(.12f, -.10f, up)};
  r[B_FORE_L] = {mix(-1.10f, -.42f, up) - pitch * .4f * up, mix(-.55f, -.62f, up), 0};
  if (up > .5f) r[B_HEAD].z = -.10f, r[B_HEAD].x -= pitch * .3f;
}
void holdPistol(Joints& j, float up, float pitch, float kick) {
  auto& r = j.r;
  r[B_ARM_R] = {mix(-.35f, -1.40f, up) - pitch * .6f * up - kick * .22f, 0, mix(-.12f, .10f, up)};
  r[B_FORE_R] = {mix(-.95f, -.16f, up) - pitch * .3f * up - kick * .2f, 0, 0};
  r[B_ARM_L] = up > .5f ? V3{-1.24f - pitch * .5f - kick * .2f, 0, -.20f} : r[B_ARM_L];
  if (up > .5f) r[B_FORE_L] = {-.46f, 0, -.36f};
}
}  // namespace
Joints gait(const Actor& a, bool aimed, const Joints& idle, float& rest) {
  const float run = runBlend(a.speed), go = clampf(a.speed / 1.1f, 0, 1);
  // De lado y hacia atras: las piernas giran respecto al torso
  float hip = aimed && a.speed > .1f ? wrap(atan2f(a.v.x, a.v.z) - a.yaw) : 0;
  const bool back = fabsf(hip) > 1.75f;
  if (back) hip = wrap(hip + PI);
  const float ph = back ? -a.phase : a.phase, s = sinF(ph), amp = mix(.46f, .92f, run), t = amp * asinf(.96f * s) * .777f;
  Joints walk = jointsWalk(ph, run);
  // El muslo va a velocidad constante mientras el pie apoya: asi avanza justo lo que avanza el cuerpo. La cadera baja con
  // las piernas abiertas para que los dos pies sigan en el suelo
  walk.r[B_THIGH_L].x = -t, walk.r[B_THIGH_R].x = t;
  walk.move.y = mix(-.60f * (1 - cosF(t)), walk.move.y, run);
  Joints j = go < .02f ? idle : blend(idle, walk, go);
  // La cadera gira hasta donde da; lo que falta lo pone el cuerpo entero y el pecho lo compensa: los pies siempre van
  // hacia donde se anda y el arma sigue en su sitio
  const float k = minF2(1, a.speed / .5f), bend = clampf(hip, -1.1f, 1.1f) * k;
  rest = hip * k - bend;
  j.r[B_PELVIS].y += bend, j.r[B_SPINE].y -= bend, j.r[B_CHEST].y -= rest;
  return j;
}
void World::draw(Scene& s, V3 eye, bool firstCar) {
  // Personas: vivas a la vista y cuerpos recientes
  struct P { float d; int16_t i; } list[56];
  int n = 0;
  auto add = [&](int i) {
    const float d = dist2(a_[i].p, eye);
    if (d > 125 * 125) return;
    if (n < 56) list[n++] = {d, (int16_t)i};
    else { int w = 0; for (int k = 1; k < 56; ++k) if (list[k].d > list[w].d) w = k; if (d < list[w].d) list[w] = {d, (int16_t)i}; }
  };
  around(eye, 125, [&](int i) { if (!(attract && i == 0)) add(i); });
  for (int k = 0; k < nFallen; ++k) if (const Actor& q = a_[fallen_[k]]; !q.alive && now - q.actT < 22) add(fallen_[k]);
  std::sort(list, list + n, [](const P& x, const P& y) { return x.d < y.d; });
  for (int k = 0; k < n && k < 42; ++k) {
    const int i = list[k].i;
    Actor& a = a_[i];
    const float d = sqrtf(list[k].d);
    bool rider = false;
    if (a.car >= 0) { if (car_[a.car].kind != Car::Moto || d > 60) continue; rider = true; }
    const Gun g = a.bag.held();
    const GunClass c = kGun[(int)g].cls;
    const bool armed = c != GunClass::Melee && a.alive, long_ = c == GunClass::Smg || c == GunClass::Rifle || c == GunClass::Sniper || c == GunClass::Shotgun || g == Gun::Plasma || g == Gun::Pulse;
    Joints j;
    float speed = 10;  // rapidez de la transicion
    M4 w = translate(a.p) * rotY(a.yaw);
    if (rider) {
      const Vehicle& m = car_[a.car];
      j = jointsMoto(m.steer * 2), w = translate(m.p) * rotY(m.yaw) * rotX(m.pitch) * rotZ(m.roll) * translate({0, -.04f, a.seat ? -.55f : -.18f});
    } else if (!a.alive) {
      const float t = (now - a.actT) / .55f;
      j = jointsFall(minF2(1, t)), speed = 14;
      if (now - a.actT > 18) w.m[13] -= (now - a.actT - 18) * .10f;           // se desvanece en el suelo
    } else {
      float rest = 0;
      j = gait(a, a.aiming || now - a.shotT < .6f, a.sayT > now - 2 && !a.aiming ? jointsTalk(now + (float)i) : jointsIdle(now + (float)i * .7f), rest);
      if (rest != 0) w = w * rotY(rest);
      if (a.stun > 0) {  // derribado: cae, queda un momento en el suelo y se levanta
        const float k = minF2(minF2(1, (now - a.actT) / .30f), minF2(1, a.stun / .65f));
        j = blend(jointsHurt(.5f), jointsFall(k), k), speed = 16;
      } else if (a.act == Act::Interact || (a.act == Act::Heal && now - a.actT > .2f)) { j.r[B_ARM_R] = {-1.0f + .15f * sinF(now * 6), 0, .2f}, j.r[B_FORE_R].x = -1.1f, j.r[B_ARM_L] = {-.8f, 0, -.2f}, j.r[B_FORE_L].x = -1.2f - .2f * sinF(now * 7), j.r[B_HEAD].x = .4f; }
      else if (armed) {
        const bool up = a.aiming || now - a.shotT < .5f;
        if (a.reload > 0) {  // baja el arma y trabaja con la izquierda
          long_ ? holdLong(j, .25f, 0, 0) : holdPistol(j, .55f, 0, 0);
          const float q = sinF(now * 9);
          j.r[B_ARM_L] = {-.75f - .2f * q, 0, -.25f}, j.r[B_FORE_L] = {-1.25f + .25f * q, -.4f, 0}, j.r[B_HEAD].x = .28f;
        } else long_ ? holdLong(j, up ? 1 : 0, a.aimPitch, a.kick) : holdPistol(j, up ? 1 : 0, a.aimPitch, a.kick);
        speed = up ? 20 : 11;
      } else if (now - a.animT < .45f && a.shotT > now - .5f) j = g == Gun::Baton ? jointsSwing((now - a.animT) / .45f) : jointsPunch((now - a.animT) / .42f, (int)(a.animT * 7) & 1), speed = 30;
      if (a.crouch && a.stun <= 0) crouchBy(j, 1, a.speed > .5f);
      if (now - a.hurtT < .28f && a.hurtT > 0) j = blend(j, jointsHurt((now - a.hurtT) / .28f), .45f), speed = 26;
      const float twist = a.aiming || now - a.shotT < .6f ? clampf(wrap(a.aimYaw - a.yaw), -.8f, .8f) : 0;
      j.r[B_CHEST].y += twist * .6f, j.r[B_HEAD].y += twist * .4f;
      if (a.stun <= 0 && a.p.y > groundY(a.p) + .25f) j = blend(j, jointsJump(.5f), .7f);
    }
    // Memoria de la ultima postura: cualquier cambio se funde en unas centesimas
    int slot = -1;
    for (int q = 0; q < 48; ++q) if (animOwner_[q] == i) { slot = q; break; }
    if (slot < 0) { slot = (int)((uint32_t)i * 7u % 48); for (int q = 0; q < 48; ++q) { const int z = (slot + q) % 48; bool used = false; for (int m = 0; m < n && m < 42; ++m) used |= list[m].i == animOwner_[z]; if (!used) { slot = z; break; } } animOwner_[slot] = (int16_t)i, anims_[slot].ready = 0; }
    AnimMem& m = anims_[slot];
    if (m.ready && d < 60) j = blend(m.j, j, minF2(1, kFrame * speed));
    m.j = j, m.ready = 1;
    if (d < (i ? 1.25f : 1.0f) && a.alive) continue;                               // la camara esta pegada: no se tapa la vista
    s.person(w, j, a.look, armed && a.act != Act::Heal ? (int)g : a.bag.cur == 2 ? (int)a.bag.melee : 0, a.hurtT > now - .1f && a.hurtT > 0);
    if (!rider) s.shadow({a.p.x, groundY(a.p), a.p.z}, 0, .42f, .42f);
    if (a.role == Role::Boss && a.alive) for (int q = 0; q < 3; ++q) { const float t = now * 2 + (float)q * 2.1f; s.sprite(FX_GLOW, FP_PINK, a.p + V3{sinF(t) * .9f, .6f + .3f * (float)q, cosF(t) * .9f}, .18f, .36f, .9f); }
  }
  // Vehiculos
  const float reach = 230 * s.detail;
  for (int i = 0; i < nCars; ++i) {
    const Vehicle& c = car_[i];
    if (c.state == Traffic::Free) continue;
    const float d2 = dist2(c.p, eye);
    if (d2 > reach * reach || (firstCar && a_[0].car == i)) continue;
    const CarInfo& I = kCar[(int)c.kind];
    s.car(translate(c.p + V3{0, c.bounce, 0}) * rotY(c.yaw), {c.kind, c.paint, (uint8_t)(c.state == Traffic::Wreck ? 3 : c.fuse > 0 ? 2 : c.hp < I.hp * .5f), c.lights != 0, c.brakes != 0, c.siren != 0, c.steer, c.spin, c.pitch, c.roll, c.tiltP, c.tiltR});
    s.shadow(c.p, c.yaw, I.width * .62f, I.length * .56f);
    if (c.fuse > 0 && 1 - c.fuse / c.fuse0 > .5f) s.light(c.p + V3{0, 1, 0}, 9, .7f + .2f * sinF(now * 23));
  }
  // Bolsas, cajas y terminales
  for (int i = 0; i < kMaxBags; ++i) {
    const Bag& b = bag_[i];
    if (!b.used || dist2(b.p, eye) > 48 * 48) continue;
    if (now > b.until - 6 && (int)(now * 5) & 1) continue;                      // parpadea antes de desaparecer
    s.item(b.kind ? 1 : 0, translate(b.p) * rotY((float)i * 1.3f));
    if (b.kind && b.l.gun[0]) s.gun((Gun)b.l.gun[0], translate(b.p + V3{.45f, .10f, 0}) * rotY((float)i) * rotZ(1.5f));
    s.sprite(FX_GLOW, b.kind ? FP_PINK : FP_CYAN, b.p + V3{0, .1f, 0}, .5f, 1.0f, i == nearBag ? .8f : .3f + .1f * sinF(now * 3 + (float)i));
  }
  for (int i = 0; i < city->nSpot; ++i) { const Spot& p = city->spot_[i]; if (p.kind == SPOT_TERMINAL && dist2({p.x, 0, p.z}, eye) < 45 * 45) s.item(3, translate({p.x, p.y, p.z}) * rotY(p.yaw)); }
  if (goal.active && goal.kind != OB_NONE && goal.kind != OB_HOLD) s.item(4, translate(goal.p));
  if (rules.mode == Mode::Tactical && goal.kind == OB_HACK && goal.active) s.item(3, translate(goal.p));
  // Disparos y particulas
  for (const Shot& k : shot_) if (k.life > 0) { s.beam(k.a, k.b, k.w, k.mt); if (k.w > .03f) s.light(k.a, 6, .6f); else if (dist2(k.a, eye) < 900) s.light(k.a, 5, .5f); }
  for (int i = 0; i < kMaxFx; ++i) {
    const Puff& p = fx_[i];
    if (p.life <= 0) continue;
    const float k = p.t / p.life;
    if (p.pal <= FP_DARK && dist2(p.p, eye) < 3.2f * 3.2f) continue;  // el humo no tapa la camara
    s.sprite(p.cell, p.pal, p.p - V3{0, p.size, 0}, p.size, p.size * 2, p.light * (p.pal <= FP_DARK ? .55f + .3f * (1 - k) : 1 - k * k));
    if (p.cell == FX_BLAST && k < .4f) s.light(p.p, 22, 1);
  }
  // Borde de la zona: cortina de haces por donde quede cerca
  if ((rules.mode == Mode::LastSquad || rules.mode == Mode::Arena) && !attract) {
    const float dx = eye.x - zone.x, dz = eye.z - zone.z, d = sqrtf(dx * dx + dz * dz);
    if (fabsf(d - zone.r) < 110 && zone.r > 5) {
      const float a0 = atan2f(dx, dz), st = 7 / zone.r;
      for (int k = -9; k <= 9; ++k) {
        const float a = (floorf(a0 / st) + (float)k) * st, x = zone.x + sinF(a) * zone.r, z = zone.z + cosF(a) * zone.r;
        if (!city->inside(x, z)) continue;
        const float y = city->terrain(x, z);
        s.beam({x, y - 1, z}, {x, y + 26, z}, .10f, k & 1 ? MT_MAGENTA : MT_VIOLET);
        const float b = a + st, u = zone.x + sinF(b) * zone.r, v = zone.z + cosF(b) * zone.r, h = fmodf(now * 3 + (float)(k + 9) * .7f, 8);
        s.beam({x, y + h, z}, {u, city->terrain(u, v) + h, v}, .05f, MT_MAGENTA);
      }
    }
  }
}
}  // namespace nr
