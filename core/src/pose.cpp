#include "gp4/pose.h"
namespace gp4 {
namespace {
// Posiciones de articulacion en reposo (altura total 1,78 m, brazos caidos, frente = +Z).
const V3 J[B_COUNT] = {{0, .98f, 0},           {0, 1.10f, 0},           {0, 1.28f, 0},
                       {0, 1.55f, .005f},      {.185f, 1.445f, -.01f},  {.215f, 1.165f, -.015f},
                       {.225f, .915f, .015f},  {-.185f, 1.445f, -.01f}, {-.215f, 1.165f, -.015f},
                       {-.225f, .915f, .015f}, {.095f, .945f, 0},       {.100f, .515f, .005f},
                       {.102f, .085f, -.02f},  {-.095f, .945f, 0},      {-.100f, .515f, .005f},
                       {-.102f, .085f, -.02f}};
const int8_t PARENT[B_COUNT] = {-1,      B_PELVIS, B_SPINE,  B_CHEST,   B_CHEST,  B_ARM_L,  B_FORE_L,  B_CHEST,
                                B_ARM_R, B_FORE_R, B_PELVIS, B_THIGH_L, B_SHIN_L, B_PELVIS, B_THIGH_R, B_SHIN_R};
}  // namespace
// Rotacion local por hueso alrededor de su articulacion, encadenada con el padre.
Pose solvePose(const Joints& j) {
  Pose p;
  for (int i = 0; i < B_COUNT; ++i) {
    // l = T(J + move) * Ry * Rx * Rz * T(-J), con el producto ya desarrollado
    const auto [sx, cx] = sinCos(j.r[i].x);
    const auto [sy, cy] = sinCos(j.r[i].y);
    const auto [sz, cz] = sinCos(j.r[i].z);
    const V3 X{cy * cz + sy * sx * sz, cx * sz, cy * sx * sz - sy * cz}, Y{sy * sx * cz - cy * sz, cx * cz, sy * sz + cy * sx * cz}, Z{sy * cx, -sx, cy * cx};
    V3 t = J[i] - (X * J[i].x + Y * J[i].y + Z * J[i].z);
    if (i == 0) t = t + j.move;
    M4& o = p.bone[i];
    auto col = [&](int c, V3 v) { o.m[c * 4] = v.x, o.m[c * 4 + 1] = v.y, o.m[c * 4 + 2] = v.z; };
    if (PARENT[i] < 0) {
      col(0, X), col(1, Y), col(2, Z), col(3, t);
    } else {
      const M4& q = p.bone[PARENT[i]];
      col(0, q.dir(X)), col(1, q.dir(Y)), col(2, q.dir(Z)), col(3, q.dir(t) + q.pos());
    }
  }
  return p;
}
Joints blend(const Joints& a, const Joints& b, float t) {
  Joints j;
  for (int i = 0; i < B_COUNT; ++i) j.r[i] = lerp(a.r[i], b.r[i], t);
  j.move = lerp(a.move, b.move, t);
  return j;
}
Joints jointsIdle(float t) {
  Joints j;
  auto& r = j.r;
  float br = sinF(t * 1.6f);
  r[B_CHEST].x = .02f * br;
  r[B_SPINE].z = .02f * sinF(t * .5f);
  r[B_HEAD].y = .28f * sinF(t * .37f);
  r[B_ARM_L] = {.04f, 0, .09f + .01f * br};
  r[B_ARM_R] = {.04f, 0, -.09f - .01f * br};
  r[B_FORE_L].x = -.18f;
  r[B_FORE_R].x = -.18f;
  r[B_THIGH_L].z = .03f;
  r[B_THIGH_R].z = -.03f;
  j.move = {.01f * sinF(t * .5f), 0, 0};
  return j;
}
Joints jointsWalk(float ph, float run) {
  Joints j;
  auto& r = j.r;
  float amp = mix(.46f, .92f, run), arm = mix(.42f, .95f, run), s = sinF(ph), c = cosF(ph);
  r[B_THIGH_L].x = -amp * s;
  r[B_THIGH_R].x = amp * s;  // -X = pierna hacia delante
  float kl = smooth(-.35f, 1.f, c), kr = smooth(-.35f, 1.f, -c);
  r[B_SHIN_L].x = .08f + mix(.95f, 1.65f, run) * kl;
  r[B_SHIN_R].x = .08f + mix(.95f, 1.65f, run) * kr;
  r[B_FOOT_L].x = -.20f * s + .12f * kl;
  r[B_FOOT_R].x = .20f * s + .12f * kr;
  r[B_ARM_L] = {arm * s, 0, .10f};
  r[B_ARM_R] = {-arm * s, 0, -.10f};
  float el = mix(.30f, 1.45f, run);
  r[B_FORE_L].x = -el - .18f * s;
  r[B_FORE_R].x = -el + .18f * s;
  r[B_PELVIS].y = -.09f * s;
  r[B_CHEST].y = .17f * s;
  r[B_SPINE].x = mix(.03f, .16f, run);
  r[B_HEAD].x = -mix(.02f, .12f, run);
  r[B_HEAD].y = -.07f * s;
  j.move = {0, mix(.016f, .05f, run) * cosF(2 * ph) - mix(.022f, .05f, run), 0};
  return j;
}
Joints jointsJump(float t) {
  Joints j;
  const float up = smooth(0, .25f, t) * (1 - .5f * smooth(.6f, 1, t));
  j.r[B_THIGH_L].x = -.9f * up;
  j.r[B_THIGH_R].x = -.25f * up;
  j.r[B_SHIN_L].x = 1.2f * up;
  j.r[B_SHIN_R].x = .7f * up;
  j.r[B_FOOT_L].x = j.r[B_FOOT_R].x = .4f * up;
  j.r[B_ARM_L] = {-.8f * up, 0, .25f + .3f * up};
  j.r[B_ARM_R] = {-.5f * up, 0, -.25f - .3f * up};
  j.r[B_FORE_L].x = j.r[B_FORE_R].x = -.8f * up;
  j.r[B_SPINE].x = .14f * up;
  return j;
}
Joints jointsSeat(float t, float steer, bool drive) {
  Joints j;
  j.move = {0, -.46f, 0};
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    j.r[s ? B_THIGH_R : B_THIGH_L] = {-1.42f, .10f * x, 0};
    j.r[s ? B_SHIN_R : B_SHIN_L].x = drive ? 1.05f : 1.45f;
    j.r[s ? B_ARM_R : B_ARM_L] = drive ? V3{-.95f - .25f * steer * x, 0, .05f * x} : V3{-.35f, 0, .08f * x};
    j.r[s ? B_FORE_R : B_FORE_L] = {drive ? -.75f : -.95f, 0, drive ? -.18f * x : -.25f * x};
  }
  j.r[B_SPINE].x = drive ? -.10f : .02f;
  j.r[B_HEAD].y = drive ? .25f * steer : .3f * sinF(t * .4f);
  j.r[B_CHEST].x = .015f * sinF(t * 1.6f);
  return j;
}
Joints jointsMoto(float lean) {
  Joints j;
  j.move = {0, -.20f, -.12f};
  j.r[B_PELVIS].x = .28f;
  j.r[B_SPINE].x = .16f;
  j.r[B_HEAD] = {-.42f, .3f * lean, 0};
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    j.r[s ? B_THIGH_R : B_THIGH_L] = {-1.35f, .30f * x, 0};
    j.r[s ? B_SHIN_R : B_SHIN_L].x = 1.45f;
    j.r[s ? B_ARM_R : B_ARM_L] = {-1.2f, 0, .22f * x};
    j.r[s ? B_FORE_R : B_FORE_L].x = -.35f;
  }
  return j;
}
Joints jointsTalk(float t) {
  Joints j = jointsIdle(t);
  const float a = .5f + .5f * sinF(t * 1.3f), b = sinF(t * 3.1f);
  j.r[B_ARM_R] = {-.35f * a, 0, -.12f - .1f * a};
  j.r[B_FORE_R] = {-.6f - .7f * a, .35f * b * a, 0};
  j.r[B_FORE_L].x = -.5f - .25f * sinF(t * 1.1f + 2);
  j.r[B_HEAD] = {.05f * b, .18f * sinF(t * .7f), 0};
  return j;
}
Joints jointsWave(float t) {
  Joints j = jointsIdle(t);
  j.r[B_ARM_R] = {-.3f, 0, -2.55f};
  j.r[B_FORE_R] = {0, 0, -.25f + .35f * sinF(t * 7)};
  return j;
}
Joints jointsUse(float t) {
  Joints j = jointsIdle(0);
  const float k = sinF(clampf(t, 0, 1) * PI);
  j.r[B_ARM_R] = {-1.25f * k, 0, -.09f};
  j.r[B_FORE_R].x = -.2f - .25f * k;
  j.r[B_SPINE].x = .10f * k;
  return j;
}
Joints jointsFall(float t) {
  Joints j;
  const float k = smooth(0, 1, t);
  j.r[B_PELVIS].x = -1.50f * k;
  j.move = {0, -.80f * k, -.15f * k};
  j.r[B_ARM_L] = {-.4f * k, 0, .1f + 1.1f * k};
  j.r[B_ARM_R] = {.2f * k, 0, -.1f - .8f * k};
  j.r[B_FORE_L].x = -.5f * k;
  j.r[B_THIGH_L].x = -.35f * k;
  j.r[B_SHIN_L].x = .7f * k;
  j.r[B_HEAD].x = .15f * k;
  return j;
}

// ---- Combate y detencion ------------------------------------------------------------------
Joints jointsGuard(float t) {
  Joints j;
  auto& r = j.r;
  const float b = sinF(t * 5);
  j.move = {0, -.05f + .012f * b, 0};
  r[B_PELVIS].y = -.35f;
  r[B_SPINE].x = .14f;
  r[B_CHEST].y = -.1f;
  r[B_HEAD] = {-.05f, .4f, 0};
  r[B_ARM_L] = {-.95f + .05f * b, 0, .12f}, r[B_ARM_R] = {-.75f - .05f * b, 0, -.12f};
  r[B_FORE_L] = {-1.75f, 0, -.25f}, r[B_FORE_R] = {-2.0f, 0, .25f};
  r[B_THIGH_L] = {-.42f, 0, .06f}, r[B_THIGH_R] = {.12f, 0, -.10f};
  r[B_SHIN_L].x = .42f, r[B_SHIN_R].x = .38f;
  r[B_FOOT_R].x = -.3f;
  return j;
}
Joints jointsPunch(float t, int side) {
  Joints j = jointsGuard(0);
  const float k = sinF(clampf(t * 1.25f, 0, 1) * PI), s = side ? 1.f : -1.f;
  j.r[side ? B_ARM_L : B_ARM_R] = {mix(-.85f, -1.5f, k), 0, .06f * s};
  j.r[side ? B_FORE_L : B_FORE_R] = {mix(-1.9f, -.10f, k), 0, 0};
  j.r[B_CHEST].y = -.1f - .55f * k * s;
  j.r[B_SPINE].x = .14f + .14f * k;
  return j;
}
Joints jointsKick(float t) {
  Joints j = jointsGuard(0);
  const float k = sinF(clampf(t * 1.1f, 0, 1) * PI), e = smooth(.25f, .55f, t) * k;
  j.r[B_PELVIS].y = -.2f;
  j.r[B_THIGH_R] = {-1.45f * k, 0, -.05f};
  j.r[B_SHIN_R].x = mix(1.5f * k, .1f, e);
  j.r[B_FOOT_R].x = .1f;
  j.r[B_SPINE].x = -.22f * k;
  return j;
}
Joints jointsSwing(float t) {
  Joints j = jointsGuard(0);
  const float up = 1 - smooth(.15f, .5f, t), dn = 1 - smooth(.6f, 1, t);
  j.r[B_ARM_R] = {mix(-.8f, mix(-.7f, -2.6f, up), dn), 0, -.2f};
  j.r[B_FORE_R] = {mix(-1.6f, mix(-.25f, -1.2f, up), dn), 0, 0};
  j.r[B_CHEST].y = mix(-.1f, mix(.45f, -.4f, up), dn);
  j.r[B_SPINE].x = .14f + .2f * (1 - up) * dn;
  return j;
}
Joints jointsHurt(float t) {
  Joints j;
  const float k = sinF(clampf(t, 0, 1) * PI);
  j.move = {0, -.04f * k, -.05f * k};
  j.r[B_SPINE].x = -.40f * k;
  j.r[B_HEAD] = {-.35f * k, .3f * k, 0};
  j.r[B_ARM_L] = {-.6f * k, 0, .12f + .7f * k}, j.r[B_ARM_R] = {-.4f * k, 0, -.12f - .6f * k};
  j.r[B_FORE_L].x = j.r[B_FORE_R].x = -.3f - .6f * k;
  j.r[B_THIGH_R].x = .35f * k, j.r[B_SHIN_R].x = .3f * k, j.r[B_THIGH_L].x = -.25f * k, j.r[B_SHIN_L].x = .3f * k;
  return j;
}
Joints jointsAim(float k) {
  Joints j = jointsGuard(0);
  j.r[B_PELVIS].y = -.15f;
  j.r[B_CHEST].y = .1f;
  j.r[B_HEAD] = {0, .05f, 0};
  j.r[B_ARM_R] = {-1.52f - .35f * k, 0, .10f}, j.r[B_FORE_R] = {-.05f - .3f * k, 0, 0};
  j.r[B_ARM_L] = {-1.30f - .25f * k, 0, -.18f}, j.r[B_FORE_L] = {-.42f, 0, -.35f};
  return j;
}
Joints jointsHandsUp(float t) {
  Joints j = jointsIdle(0);
  const float w = .05f * sinF(t * 6);
  j.r[B_ARM_L] = {-.2f, 0, 2.25f + w}, j.r[B_ARM_R] = {-.2f, 0, -2.25f + w};
  j.r[B_FORE_L] = {0, 0, .75f}, j.r[B_FORE_R] = {0, 0, -.75f};
  j.r[B_HEAD].x = .12f;
  return j;
}
Joints jointsCuffed(float t) {
  Joints j = jointsIdle(t * .6f);
  j.r[B_SPINE].x = .12f, j.r[B_HEAD] = {.28f, .1f * sinF(t * .8f), 0};
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    j.r[s ? B_ARM_R : B_ARM_L] = {.62f, 0, .06f * x};
    j.r[s ? B_FORE_R : B_FORE_L] = {-.18f, 0, -.78f * x};
  }
  return j;
}
Joints jointsCuffing(float t) {
  Joints j = jointsIdle(0);
  const float w = sinF(t * 7);
  j.r[B_SPINE].x = .22f, j.r[B_HEAD].x = .3f;
  j.r[B_ARM_L] = {-.62f + .07f * w, 0, -.10f}, j.r[B_ARM_R] = {-.62f - .07f * w, 0, .10f};
  j.r[B_FORE_L].x = -.55f, j.r[B_FORE_R].x = -.55f;
  j.r[B_THIGH_L].x = -.2f, j.r[B_SHIN_L].x = .3f, j.r[B_THIGH_R].x = .1f, j.r[B_SHIN_R].x = .15f;
  return j;
}
Joints jointsCower(float t) {
  Joints j;
  const float w = .03f * sinF(t * 13);
  j.move = {0, -.46f, -.08f};
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    j.r[s ? B_THIGH_R : B_THIGH_L] = {-1.75f, .12f * x, 0};
    j.r[s ? B_SHIN_R : B_SHIN_L].x = 2.15f;
    j.r[s ? B_FOOT_R : B_FOOT_L].x = -.40f;
    j.r[s ? B_ARM_R : B_ARM_L] = {-2.35f + w, 0, .15f * x};
    j.r[s ? B_FORE_R : B_FORE_L] = {-1.55f, 0, -.35f * x};
  }
  j.r[B_SPINE].x = .55f + w, j.r[B_CHEST].x = .25f, j.r[B_HEAD].x = .35f;
  return j;
}
Joints jointsPhone(float t) {
  Joints j = jointsIdle(t);
  j.r[B_ARM_R] = {-.75f, 0, -.38f};
  j.r[B_FORE_R] = {-2.2f, 0, .12f};
  j.r[B_HEAD] = {.05f, .25f * sinF(t * 2.1f), -.08f};
  j.r[B_ARM_L] = {-.3f - .3f * sinF(t * 3.3f), 0, .2f};
  j.r[B_FORE_L].x = -.9f;
  return j;
}
Joints jointsPull(float t) {
  Joints j = jointsIdle(0);
  const float k = smooth(.1f, .35f, t), b = smooth(.45f, .9f, t);
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    j.r[s ? B_ARM_R : B_ARM_L] = {mix(-.1f, -1.25f, k) + .55f * b, 0, .1f * x};
    j.r[s ? B_FORE_R : B_FORE_L].x = mix(-.3f, -.2f, k) - 1.2f * b;
  }
  j.r[B_SPINE].x = .30f * k - .50f * b;
  j.r[B_THIGH_R].x = .3f * k, j.r[B_SHIN_R].x = .2f * k, j.r[B_THIGH_L].x = -.35f * k, j.r[B_SHIN_L].x = .4f * k;
  return j;
}
}  // namespace gp4
