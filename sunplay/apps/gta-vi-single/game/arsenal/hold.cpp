#include "game/arsenal/hold.h"
namespace gp4 {
void Hold::apply(Joints& j, Anim a, float t, float dt) {
  const bool aim = a == Anim::Aim || a == Anim::AimLow, on = kind && (aim || a == Anim::Idle || a == Anim::Count_ || a == Anim::Move || a == Anim::Guard);
  grip += clampf((on ? 1.f : 0.f) - grip, -dt * 9, dt * 6);
  kick = fmaxf(0, kick - dt * 7);
  const float back = smooth(0, 1, clampf(reach, 0, 1)), w = fmaxf(grip, back);
  if (w < .01f) return;
  const M4 c = rig::chest(j);
  const bool brief = kind == 2;
  V3 r, l;
  float rs, ls;
  if (kind == 3) {
    const float k = .055f * kick, b = .006f * sinF(t * 1.55f);
    if (aim) {
      r = {-.050f, 1.370f + k * .5f, .455f - k}, l = {.012f, 1.345f + k * .5f, .430f - k};
      j.r[B_HEAD].x += .03f * grip;
    } else r = {-.085f, 1.075f + b, .255f}, l = {-.010f, 1.055f + b, .250f};   // baja y lista, delante de la hebilla
    rs = .22f, ls = .22f;
  } else if (aim) {
    const float k = .045f * kick;
    r = {-.115f, 1.335f + k * .3f, (brief ? .30f : .20f) - k}, l = {-.045f, 1.345f + k * .5f, (brief ? .52f : .52f) - k};
    rs = .55f, ls = .35f;
    j.r[B_HEAD].z -= .10f * grip, j.r[B_HEAD].x += .04f * grip;
  } else {  // cruzada delante del cuerpo, con la punta abajo a la izquierda
    const float b = .006f * sinF(t * 1.55f);
    r = {-.175f, 1.125f + b, .165f}, l = {brief ? .055f : .095f, (brief ? 1.055f : 1.035f) + b, brief ? .315f : .330f};
    rs = .30f, ls = .15f;
  }
  // Hacia el hombro: primero sube y se abre, luego baja detras
  if (back > 0) {
    constexpr V3 over{-.36f, 1.42f, .12f}, behind{-.20f, 1.56f, -.10f};
    r = back < .5f ? lerp(r, over, back * 2) : lerp(over, behind, back * 2 - 1);
    rs = mix(rs, -.5f, back);
  }
  rig::arm(j, c, 1, c.point(r), rs, w);
  rig::arm(j, c, 0, c.point(l), ls, grip * (1 - back));
  if (back > .15f) grip = fminf(grip, 1 - back);  // mientras busca detras, el arma va en una mano
}
M4 armInHands(const M4& hand, V3 r, V3 l, float grip) {
  const V3 down{-hand.m[4], -hand.m[5], -hand.m[6]}, out{hand.m[8], hand.m[9], hand.m[10]};
  V3 f = down, u = out;
  if (grip > 0) {
    V3 d = l - r;
    const float n = len(d);
    if (n > .08f) {
      d = d * (1 / n), d.y += .06f;
      f = lerp(down, d, grip), u = lerp(out, V3{0, 1, 0}, grip);
    }
  }
  f = norm(f);
  V3 s = cross(f, u);
  s = len(s) > .05f ? norm(s) : norm(cross(f, V3{.3f, .2f, 1}));
  u = cross(s, f);
  M4 m;
  m.m[0] = f.x, m.m[1] = f.y, m.m[2] = f.z, m.m[4] = u.x, m.m[5] = u.y, m.m[6] = u.z, m.m[8] = s.x, m.m[9] = s.y, m.m[10] = s.z;
  m.m[12] = r.x, m.m[13] = r.y, m.m[14] = r.z;
  return m;
}
static M4 ejes(V3 f, V3 u, V3 at) {
  V3 s = cross(f, u);
  s = len(s) > .05f ? norm(s) : V3{-1, 0, 0};
  u = cross(s, f);
  M4 m;
  m.m[0] = f.x, m.m[1] = f.y, m.m[2] = f.z, m.m[4] = u.x, m.m[5] = u.y, m.m[6] = u.z, m.m[8] = s.x, m.m[9] = s.y, m.m[10] = s.z;
  m.m[12] = at.x, m.m[13] = at.y, m.m[14] = at.z;
  return m;
}
M4 pistolInHand(const M4& hand, V3 r, float grip) {   // apunta al frente; cuanto mas baja la mano, mas hacia el suelo
  const V3 down{-hand.m[4], -hand.m[5], -hand.m[6]}, out{hand.m[8], hand.m[9], hand.m[10]};
  const V3 front{0, clampf((r.y - 1.33f) * 1.9f, -.75f, .05f), 1};
  return ejes(norm(lerp(down, norm(front), grip) + V3{0, 0, 1e-3f}), lerp(out, V3{0, 1, 0}, grip), r);
}
M4 pistolOnHip(const M4& pelvis) { return pelvis * ejes({0, -1, .06f}, {0, 0, 1}, {-.195f, .945f, .02f}); }
M4 armOnBack(const M4& chest) {  // en diagonal, con la punta hacia el hombro izquierdo
  const V3 f = norm(V3{.50f, .86f, 0}), u{.86f, -.50f, 0}, s = cross(f, u);
  M4 m;
  m.m[0] = f.x, m.m[1] = f.y, m.m[2] = f.z, m.m[4] = u.x, m.m[5] = u.y, m.m[6] = u.z, m.m[8] = s.x, m.m[9] = s.y, m.m[10] = s.z;
  m.m[12] = -.05f, m.m[13] = 1.17f, m.m[14] = -.175f;
  return chest * m;
}
}  // namespace gp4
