#include "anim.h"
namespace lb {
static float flat(float, float, float y) { return y; }
float (*floorAt)(float, float, float) = flat;
const char* const kGestName[kGests] = {"nada", "habla", "habla_manos", "habla_firme", "senala", "hombros", "asiente", "niega", "brazos_cruzados", "jarras", "piensa", "pena", "asustado", "mira_alrededor", "saluda", "lee", "radio", "limpia", "barre",
                                       "usa", "palanca", "manivela", "levanta_luz", "se_cubre", "se_apoya", "sentado", "sentado_habla", "arrodillado", "encogido", "cae", "tumbado", "se_levanta", "tropieza", "lava", "reza"};
float gestLength(Gest g) {
  switch (g) {
    case Gest::Point: return 1.8f; case Gest::Shrug: return 1.3f; case Gest::Nod: return 1.1f; case Gest::Shake: return 1.3f; case Gest::Wave: return 1.8f; case Gest::Use: return .8f; case Gest::Pull: return 1.3f;
    case Gest::Around: return 3.2f; case Gest::GetUp: return 1.6f; case Gest::Stumble: return .8f; case Gest::Shield: return 1.6f; case Gest::Lift: return 1.4f;
    default: return 0;
  }
}
// ---- Esqueleto ------------------------------------------------------------------------------------------
Pose solve(const Skeleton& s, const Joints& j) {
  Pose p;
  for (int i = 0; i < 16; ++i) {
    const auto [sx, cx] = sinCos(j.r[i].x);
    const auto [sy, cy] = sinCos(j.r[i].y);
    const auto [sz, cz] = sinCos(j.r[i].z);
    const V3 X{cy * cz + sy * sx * sz, cx * sz, cy * sx * sz - sy * cz}, Y{sy * sx * cz - cy * sz, cx * cz, sy * sz + cy * sx * cz}, Z{sy * cx, -sx, cy * cx}, q = s.j[i];
    V3 t = q - (X * q.x + Y * q.y + Z * q.z);
    if (i == 0) t = t + j.move;
    M4& o = p.bone[i];
    auto col = [&](int c, V3 v) { o.m[c * 4] = v.x, o.m[c * 4 + 1] = v.y, o.m[c * 4 + 2] = v.z; };
    if (s.parent[i] < 0) col(0, X), col(1, Y), col(2, Z), col(3, t);
    else { const M4& a = p.bone[s.parent[i]]; col(0, a.dir(X)), col(1, a.dir(Y)), col(2, a.dir(Z)), col(3, a.dir(t) + a.pos()); }
  }
  return p;
}
namespace {
struct Axes { V3 x, y, z; };
Axes frame(V3 axis, V3 front) {  // y a lo largo del hueso, z hacia el frente
  const V3 y = norm(axis);
  V3 z = front - y * dot(front, y);
  z = norm(dot(z, z) > 1e-6f ? z : cross(y, {1, 0, 0}));
  return {cross(y, z), y, z};
}
// Lleva el hueso de (reposo: a0 hacia a1) a salir de `at` en direccion `dir`, con el frente hacia `front`
M4 swing(V3 a0, V3 a1, V3 at, V3 dir, V3 front, V3 rest = {0, 0, 1}) {
  const Axes A = frame(a1 - a0, rest), B = frame(dir, front);
  M4 m;
  auto map = [&](V3 v) { return B.x * dot(A.x, v) + B.y * dot(A.y, v) + B.z * dot(A.z, v); };
  const V3 X = map({1, 0, 0}), Y = map({0, 1, 0}), Z = map({0, 0, 1}), t = at - map(a0);
  m.m[0] = X.x, m.m[1] = X.y, m.m[2] = X.z, m.m[4] = Y.x, m.m[5] = Y.y, m.m[6] = Y.z, m.m[8] = Z.x, m.m[9] = Z.y, m.m[10] = Z.z, m.m[12] = t.x, m.m[13] = t.y, m.m[14] = t.z;
  return m;
}
// Dos huesos: de `root` a `goal`, doblando la articulacion hacia `pole`. Devuelve la posicion de la articulacion
V3 bend(V3 root, V3& goal, float l1, float l2, V3 pole) {
  V3 d = goal - root;
  float k = len(d);
  const float most = (l1 + l2) * .998f, least = fabsf(l1 - l2) + .02f;
  if (k > most) goal = root + d * (most / k), d = goal - root, k = most;
  if (k < least) k = least;
  const V3 u = d * (1 / k);
  const float a = (l1 * l1 - l2 * l2 + k * k) / (2 * k), h = sqrtf(fmaxf(0, l1 * l1 - a * a));
  V3 q = pole - u * dot(pole, u);
  q = norm(dot(q, q) > 1e-6f ? q : V3{0, 0, 1});
  return root + u * a + q * h;
}
float wave(float t, float s) { return sinF(t) * .6f + sinF(t * 1.73f + s) * .4f; }

// ---- Gestos: posturas en funcion del tiempo ----------------------------------------------------------------
Joints gesture(Gest g, float t, float seed) {
  Joints j;
  auto& r = j.r;
  const float b = sinF(t * 1.6f + seed), n = wave(t * 1.1f, seed);
  r[B_ARM_L] = {.04f, 0, .09f}, r[B_ARM_R] = {.04f, 0, -.09f}, r[B_FORE_L].x = -.20f, r[B_FORE_R].x = -.20f;
  switch (g) {
    case Gest::Talk: {
      const float a = .5f + .5f * n, c = sinF(t * 2.7f + seed);
      r[B_ARM_R] = {-.30f - .20f * a, 0, -.16f - .08f * a}, r[B_FORE_R] = {-.75f - .55f * a, .30f * c * a, 0}, r[B_HAND_R] = {-.2f * c, 0, .25f * a};
      r[B_FORE_L].x = -.35f - .15f * a, r[B_CHEST].y = .06f * n, r[B_HEAD] = {.05f * c, .08f * n, .04f * n};
      break;
    }
    case Gest::TalkHands: {
      const float a = .5f + .5f * wave(t * 1.7f, seed), c = sinF(t * 3.3f + seed);
      for (int s = 0; s < 2; ++s) { const float x = s ? -1.f : 1.f, q = s ? a : .5f + .5f * wave(t * 1.7f + .7f, seed); r[s ? B_ARM_R : B_ARM_L] = {-.42f - .18f * q, 0, .20f * x + .14f * q * x}, r[s ? B_FORE_R : B_FORE_L] = {-1.05f - .30f * q, -.35f * x + .2f * c * x, 0}, r[s ? B_HAND_R : B_HAND_L] = {-.25f * q, 0, -.4f * x}; }
      r[B_SPINE].x = .05f, r[B_CHEST].y = .08f * n, r[B_HEAD] = {.07f * c, .10f * n, .05f * n};
      break;
    }
    case Gest::TalkFirm: {
      const float c = fmaxf(0, sinF(t * 4.2f + seed));
      r[B_ARM_R] = {-.70f - .12f * c, 0, -.10f}, r[B_FORE_R] = {-.85f + .30f * c, 0, 0}, r[B_ARM_L] = {.18f, 0, .32f}, r[B_FORE_L] = {-1.15f, .6f, 0};
      r[B_SPINE].x = .10f + .03f * c, r[B_HEAD] = {-.04f + .06f * c, 0, 0};
      break;
    }
    case Gest::Point: { const float k = ease(t * 3) * (1 - ease((t - 1.3f) * 2.4f)); r[B_ARM_R] = {-1.45f * k, 0, -.12f}, r[B_FORE_R].x = -.20f + .14f * k, r[B_CHEST].y = .15f * k, r[B_HEAD].y = -.05f * k; break; }
    case Gest::Shrug: { const float k = sinF(clampf(t / 1.3f, 0, 1) * PI); for (int s = 0; s < 2; ++s) { const float x = s ? -1.f : 1.f; r[s ? B_ARM_R : B_ARM_L] = {-.35f * k, 0, (.09f + .25f * k) * x}, r[s ? B_FORE_R : B_FORE_L] = {-.2f - .95f * k, .5f * k * x, 0}, r[s ? B_HAND_R : B_HAND_L] = {0, 0, .7f * k * x}; } r[B_HEAD] = {0, 0, .14f * k}, r[B_CHEST].x = -.05f * k; break; }
    case Gest::Nod: r[B_HEAD].x = .22f * sinF(t * 11) * (1 - ease(t / 1.1f)) + .05f; break;
    case Gest::Shake: r[B_HEAD].y = .30f * sinF(t * 9) * (1 - ease(t / 1.3f)); break;
    case Gest::Crossed: r[B_ARM_L] = {-.62f, 0, -.10f}, r[B_ARM_R] = {-.55f, 0, .10f}, r[B_FORE_L] = {-1.55f, -1.05f, 0}, r[B_FORE_R] = {-1.45f, 1.10f, 0}, r[B_CHEST].x = -.03f + .02f * b, r[B_HEAD].y = .10f * n; break;
    case Gest::Hips: for (int s = 0; s < 2; ++s) { const float x = s ? -1.f : 1.f; r[s ? B_ARM_R : B_ARM_L] = {.32f, 0, .72f * x}, r[s ? B_FORE_R : B_FORE_L] = {-1.05f, -.2f * x, -1.0f * x}; } r[B_CHEST].x = -.05f, r[B_HEAD].y = .16f * n; break;
    case Gest::Think: r[B_ARM_R] = {-.85f, 0, .12f}, r[B_FORE_R] = {-2.15f, .15f, 0}, r[B_ARM_L] = {-.35f, 0, -.05f}, r[B_FORE_L] = {-1.45f, -.95f, 0}, r[B_HEAD] = {.14f + .03f * n, .12f * n, -.06f}; break;
    case Gest::Grieve: r[B_ARM_R] = {-1.05f, 0, .22f}, r[B_FORE_R] = {-2.05f, .20f, 0}, r[B_HAND_R].x = -.4f, r[B_SPINE].x = .16f + .03f * sinF(t * 5), r[B_CHEST].x = .10f, r[B_HEAD] = {.42f, .05f * n, 0}, r[B_FORE_L].x = -.5f; break;
    case Gest::Scared: { const float q = .02f * sinF(t * 17); r[B_ARM_L] = {-1.0f, 0, .30f}, r[B_ARM_R] = {-.85f, 0, -.30f}, r[B_FORE_L] = {-1.55f + q, -.2f, 0}, r[B_FORE_R] = {-1.65f - q, .2f, 0}, r[B_HAND_L].x = r[B_HAND_R].x = -.7f, r[B_SPINE].x = -.16f + q, r[B_HEAD] = {-.05f, .12f * n, 0}; break; }
    case Gest::Around: r[B_HEAD] = {-.08f, .95f * sinF(t * 1.95f), 0}, r[B_CHEST].y = .28f * sinF(t * 1.95f - .3f), r[B_SPINE].y = .14f * sinF(t * 1.95f - .3f); break;
    case Gest::Wave: { const float k = ease(t * 3) * (1 - ease((t - 1.3f) * 2.5f)); r[B_ARM_R] = {-.35f * k, 0, -.09f - 2.2f * k}, r[B_FORE_R] = {-.2f, 0, (-.35f + .45f * sinF(t * 9)) * k}, r[B_HEAD].z = .06f * k; break; }
    case Gest::Read: r[B_ARM_L] = {-.62f, 0, -.05f}, r[B_ARM_R] = {-.62f, 0, .05f}, r[B_FORE_L] = {-1.35f, -.30f, 0}, r[B_FORE_R] = {-1.35f, .30f, 0}, r[B_HEAD] = {.42f, .07f * sinF(t * 1.2f), 0}, r[B_SPINE].x = .05f; break;
    case Gest::Radio: r[B_ARM_R] = {-.95f, 0, -.06f}, r[B_FORE_R] = {-2.05f, .25f, 0}, r[B_HEAD] = {.05f, -.12f, .05f}, r[B_ARM_L] = {-.05f, 0, .14f}, r[B_FORE_L].x = -.35f + .1f * n; break;
    case Gest::Wipe: { const float c = cosF(t * 3.4f), s = sinF(t * 3.4f); r[B_ARM_R] = {-.80f + .14f * s, 0, .05f + .18f * c}, r[B_FORE_R] = {-.75f - .16f * s, .1f, 0}, r[B_ARM_L] = {-.55f, 0, .10f}, r[B_FORE_L].x = -.80f, r[B_SPINE].x = .20f, r[B_CHEST].y = .06f * c, r[B_HEAD].x = .20f; break; }
    case Gest::Sweep: { const float s = sinF(t * 2.3f); r[B_ARM_R] = {-.75f, 0, .20f + .20f * s}, r[B_FORE_R] = {-.95f, .3f, 0}, r[B_ARM_L] = {-.45f, 0, -.05f + .24f * s}, r[B_FORE_L] = {-.70f, -.3f, 0}, r[B_SPINE] = {.24f, .20f * s, 0}, r[B_CHEST].y = .18f * s, r[B_HEAD].x = .28f; break; }
    case Gest::Use: { const float k = sinF(clampf(t / .8f, 0, 1) * PI); r[B_ARM_R] = {-1.15f * k, 0, -.09f + .1f * k}, r[B_FORE_R].x = -.25f - .20f * k, r[B_SPINE].x = .13f * k, r[B_HEAD].x = .15f * k; break; }
    case Gest::Pull: { const float a = ease(t * 3), k = ease((t - .4f) * 2.2f), e = 1 - ease((t - 1.0f) * 3.4f); for (int s = 0; s < 2; ++s) { const float x = s ? -1.f : 1.f; r[s ? B_ARM_R : B_ARM_L] = {(-1.75f * a + 1.05f * k) * e, 0, -.10f * x * e}, r[s ? B_FORE_R : B_FORE_L].x = -.2f - (.15f * a + .65f * k) * e; } r[B_SPINE].x = (-.10f * a + .42f * k) * e, j.move.y = -.10f * k * e; break; }
    case Gest::Crank: { const float c = cosF(t * 3.0f), s = sinF(t * 3.0f); r[B_ARM_R] = {-.85f + .24f * s, 0, .15f * c}, r[B_FORE_R] = {-.75f - .24f * s, .2f * c, 0}, r[B_ARM_L] = {-.85f - .24f * s, 0, .15f * c}, r[B_FORE_L] = {-.75f + .24f * s, .2f * c, 0}, r[B_SPINE] = {.24f + .05f * s, .10f * c, 0}, r[B_CHEST].y = .12f * c, r[B_HEAD].x = .2f; break; }
    case Gest::Lift: { const float k = ease(t * 2.4f); r[B_ARM_L] = {-1.9f * k, 0, .12f}, r[B_FORE_L].x = -.55f * k, r[B_HEAD].x = -.18f * k, r[B_CHEST].x = -.06f * k; break; }
    case Gest::Shield: { const float k = ease(t * 6) * (1 - ease((t - 1.1f) * 2.4f)); r[B_ARM_L] = {-1.65f * k, 0, -.45f * k}, r[B_FORE_L] = {-.2f - 1.35f * k, -.5f * k, 0}, r[B_SPINE] = {-.12f * k, .25f * k, 0}, r[B_HEAD] = {.22f * k, .45f * k, 0}; break; }
    case Gest::Lean: r[B_SPINE].x = .42f, r[B_CHEST].x = .10f, r[B_ARM_L] = {-1.15f, 0, .16f}, r[B_ARM_R] = {-1.15f, 0, -.16f}, r[B_FORE_L] = {-.55f, -.35f, 0}, r[B_FORE_R] = {-.55f, .35f, 0}, r[B_HEAD] = {-.30f, .22f * n, 0}, j.move = {0, -.03f, -.10f}; break;
    // De cuerpo entero
    case Gest::Sit: case Gest::SitTalk: {
      if (g == Gest::SitTalk) { const Joints q = gesture(Gest::Talk, t, seed); j = q; }
      else r[B_ARM_L] = {-.45f, 0, .10f}, r[B_ARM_R] = {-.45f, 0, -.10f}, r[B_FORE_L] = {-.95f, -.25f, 0}, r[B_FORE_R] = {-.95f, .25f, 0}, r[B_HEAD] = {.06f, .30f * n, 0};
      j.move = {0, -.47f, 0};
      for (int s = 0; s < 2; ++s) { const float x = s ? -1.f : 1.f; j.r[s ? B_THIGH_R : B_THIGH_L] = {-1.46f, .10f * x, 0}, j.r[s ? B_SHIN_R : B_SHIN_L].x = 1.44f; }
      j.r[B_SPINE].x += .06f, j.r[B_CHEST].x += .02f * b;
      break;
    }
    case Gest::Kneel: j.move = {0, -.42f, 0}, r[B_THIGH_L] = {-1.45f, .1f, 0}, r[B_SHIN_L].x = 1.55f, r[B_THIGH_R] = {.05f, 0, -.05f}, r[B_SHIN_R].x = 1.65f, r[B_FOOT_R].x = .9f, r[B_SPINE].x = .22f, r[B_ARM_R] = {-.75f, 0, .05f}, r[B_FORE_R].x = -.55f, r[B_ARM_L] = {-.55f, 0, .10f}, r[B_FORE_L].x = -.9f, r[B_HEAD].x = .28f; break;
    case Gest::Cower: j = jointsCower(t); break;
    case Gest::Fall: j = jointsFall(clampf(t * 1.5f, 0, 1)); break;
    case Gest::Lying: j = jointsFall(1), r[B_CHEST].x = .02f * b; break;
    case Gest::GetUp: j = blend(jointsFall(1), gesture(Gest::Kneel, t, seed), ease(t * 1.3f)); if (t > .8f) j = blend(j, Joints{}, ease((t - .8f) * 1.3f)); break;
    case Gest::Stumble: { const float k = sinF(clampf(t / .8f, 0, 1) * PI); j.move = {0, -.12f * k, .10f * k}, r[B_SPINE].x = .55f * k, r[B_ARM_L] = {-1.1f * k, 0, .5f * k}, r[B_ARM_R] = {-.6f * k, 0, -.7f * k}, r[B_THIGH_L].x = -.7f * k, r[B_SHIN_L].x = .7f * k, r[B_THIGH_R].x = .35f * k, r[B_SHIN_R].x = .5f * k, r[B_HEAD].x = -.3f * k; break; }
    case Gest::Wash: { const float s = sinF(t * 2.1f); j = gesture(Gest::Kneel, 0, seed); j.r[B_SPINE].x = .62f + .14f * s, j.r[B_CHEST].x = .18f, j.r[B_THIGH_L] = {-.1f, 0, .1f}, j.r[B_SHIN_L].x = 1.7f, j.r[B_FOOT_L].x = .9f; j.r[B_ARM_L] = {-1.0f + .30f * s, 0, .05f}, j.r[B_ARM_R] = {-1.0f + .30f * s, 0, -.05f}, j.r[B_FORE_L].x = j.r[B_FORE_R].x = -.55f - .35f * s, j.r[B_HEAD].x = .35f; break; }
    case Gest::Pray: j = gesture(Gest::Kneel, 0, seed); j.r[B_THIGH_L] = {-.05f, 0, .06f}, j.r[B_SHIN_L].x = 1.65f, j.r[B_FOOT_L].x = .9f; j.r[B_ARM_L] = {-.75f, 0, -.10f}, j.r[B_ARM_R] = {-.75f, 0, .10f}, j.r[B_FORE_L] = {-1.75f, -.35f, 0}, j.r[B_FORE_R] = {-1.75f, .35f, 0}, j.r[B_HEAD].x = .45f; break;
    default: break;
  }
  return j;
}
inline Joints mixJ(const Joints& a, const Joints& b, float upper, float lower) {
  Joints j;
  for (int i = 0; i < B_COUNT; ++i) j.r[i] = lerp(a.r[i], b.r[i], i >= B_THIGH_L || i == B_PELVIS ? lower : upper);
  j.move = lerp(a.move, b.move, fmaxf(lower, upper * .999f));
  return j;
}
// ---- Un pie: apoyado en su sitio, o volando hacia el siguiente --------------------------------------------------
struct Walk { float duty, freq, lift; };
bool stepFoot(Foot& f, float ph, const Walk& w, V3 hip, V3 vel, float yaw, float dt) {   // devuelve true al pisar
  bool hit = false;
  if (ph < w.duty) {
    if (!f.down) f.down = true, f.s = 1, hit = true;
    const float s = ph / w.duty;                       // apoyo: talon, planta, puntera
    f.roll = s < .16f ? .30f * (1 - s / .16f) : s > .62f ? -.75f * ease((s - .62f) / .38f) : 0;
  } else {
    if (f.down) f.down = false, f.from = f.at, f.fromYaw = f.yaw;
    f.s = (ph - w.duty) / (1 - w.duty);
    const float left = (1 - ph) / w.freq;
    V3 to = hip + vel * (left + w.duty / w.freq * .5f);
    to.y = floorAt(to.x, to.z, hip.y);
    const float e = f.s * f.s * (3 - 2 * f.s), k = clampf(dt / fmaxf(left + dt, dt), 0, 1);
    (void)k;
    f.at = {mix(f.from.x, to.x, e), mix(f.from.y, to.y, ease(f.s * 1.25f)) + w.lift * sinF(powf(f.s, .8f) * PI), mix(f.from.z, to.z, e)};
    f.yaw = f.fromYaw + wrap(yaw - f.fromYaw) * e;
    f.roll = mix(-.75f, .30f, ease(f.s * 1.15f));
  }
  return hit;
}
}  // namespace

M4 bodyMatrix(V3 p, float yaw, float s) {
  const auto [sn, c] = sinCos(yaw);
  M4 m;
  m.m[0] = c * s, m.m[2] = -sn * s, m.m[5] = s, m.m[8] = sn * s, m.m[10] = c * s, m.m[12] = p.x, m.m[13] = p.y, m.m[14] = p.z;
  return m;
}
// ---- Marcha --------------------------------------------------------------------------------------------------------
void rigReset(Rig& r, const RigIn& in) {
  const float seed = r.seed;
  r = Rig{}, r.seed = seed;
  const float w = .095f * in.scale * in.style->width;
  for (int i = 0; i < 2; ++i) { Foot& f = r.foot[i]; f.at = in.p + rgt(in.yaw) * (i ? w : -w), f.at.y = floorAt(f.at.x, f.at.z, in.p.y), f.from = f.at, f.yaw = in.yaw, f.down = true, f.s = 1; }
  r.lastYaw = in.yaw, r.t = seed * 10;
}
void rigStep(Rig& r, const RigIn& in, float dt) {
  const Style& st = *in.style;
  const float leg = in.sk->j[B_THIGH_L].y / .945f * in.scale;                 // largo de pierna respecto al normal
  r.t += dt, r.gt += dt, r.pt += dt;
  r.mixG = fminf(1, r.mixG + dt * (gestWhole(r.gest) || gestWhole(r.prev) ? 2.6f : 4.5f));
  if (const float l = gestLength(r.gest); l > 0 && r.gt >= l) rigGesture(r, Gest::None);
  const V3 v{in.vel.x, 0, in.vel.z};
  const float sp = len(v), dyaw = wrap(in.yaw - r.lastYaw);
  r.lastYaw = in.yaw;
  r.turnRate += (dyaw / fmaxf(dt, .001f) - r.turnRate) * clampf(dt * 9, 0, 1);
  const V3 acc = (v - r.lastVel) * (1 / fmaxf(dt, .001f));
  r.lastVel = v;
  const V3 F = fwd(in.yaw), R = rgt(in.yaw);
  const float push = clampf(dot(acc, F) * .035f, -.22f, .22f);
  r.speed += (sp - r.speed) * clampf(dt * 12, 0, 1);
  r.run += (smooth(2.3f, 3.4f, sp / leg) - r.run) * clampf(dt * 7, 0, 1);
  r.lean += (push + r.run * .15f + st.slouch * .4f - r.lean) * clampf(dt * 6, 0, 1);
  r.bank += (clampf(r.turnRate * r.speed * .022f, -.20f, .20f) - r.bank) * clampf(dt * 6, 0, 1);
  const float w = .095f * in.scale * st.width;
  if (len(in.p - r.foot[0].at) > 1.6f * leg + sp * .2f && len(in.p - r.foot[1].at) > 1.6f * leg + sp * .2f) { const Gest g = r.gest; const float gt = r.gt; rigReset(r, in); r.gest = g, r.gt = gt; return; }   // le han movido de golpe
  if (sp > .16f * leg) {
    const float u = sp / leg, stride = st.stride * leg * mix(.40f + .27f * u, .50f + .235f * u, r.run);
    Walk k{mix(.62f, .38f, r.run), sp / (2 * stride), leg * mix(.065f, .15f, r.run) * (1 - .4f * st.limp)};
    if (r.speed < .3f * leg && r.foot[0].down && r.foot[1].down) r.phase = dot(r.foot[0].at - r.foot[1].at, v) > 0 ? .5f + k.duty * .96f - 1 + .5f : k.duty * .96f, r.phase -= floorf(r.phase);   // arranca con el pie que queda atras
    r.phase += k.freq * dt, r.phase -= floorf(r.phase);
    for (int i = 0; i < 2; ++i) {
      float ph = r.phase + i * .5f + (i && st.limp > 0 ? st.limp * .10f : 0);
      ph -= floorf(ph);
      const V3 hip = in.p + R * (i ? w : -w) * mix(1, .45f, r.run);
      if (stepFoot(r.foot[i], ph, k, hip, v, in.yaw, dt)) ++r.steps, r.stepAt = r.foot[i].at;
    }
  } else {  // quieto: recoloca un pie cada vez si ha quedado lejos o girado
    r.run = approach(r.run, 0, dt * 4);
    int air = -1;
    for (int i = 0; i < 2; ++i) if (!r.foot[i].down) air = i;
    auto rest = [&](int i) { const float open = .06f; V3 q = in.p + R * (i ? w : -w) * 1.12f + F * (i ? -.03f : .03f) * leg; q.y = floorAt(q.x, q.z, in.p.y); (void)open; return q; };
    if (air < 0) {
      float worst = .13f * leg;
      for (int i = 0; i < 2; ++i) { const float e = sqrtf(dist2(r.foot[i].at, rest(i))) + fabsf(wrap(in.yaw - r.foot[i].yaw)) * .20f * leg; if (e > worst) worst = e, air = i; }
      if (air >= 0) { Foot& f = r.foot[air]; f.down = false, f.from = f.at, f.fromYaw = f.yaw, f.s = 0; }
    }
    for (int i = 0; i < 2; ++i) {
      Foot& f = r.foot[i];
      f.roll = approach(f.roll, 0, dt * 5);
      if (f.down) continue;
      f.s += dt / .30f;
      const V3 to = rest(i);
      const float e = ease(f.s);
      f.at = {mix(f.from.x, to.x, e), mix(f.from.y, to.y, e) + .05f * leg * sinF(clampf(f.s, 0, 1) * PI), mix(f.from.z, to.z, e)}, f.yaw = f.fromYaw + wrap(in.yaw - f.fromYaw) * e;
      if (f.s >= 1) f.down = true, f.s = 1, f.at = to, ++r.steps, r.stepAt = to;
    }
  }
  const float wantW = r.foot[0].down == r.foot[1].down ? .55f * sinF(r.t * .23f + r.seed * 7) * (r.speed < .2f) : r.foot[0].down ? 1 : -1;
  r.weight += (wantW - r.weight) * clampf(dt * (r.speed > .2f ? 7.f : 1.8f), 0, 1);
  // Cabeza: llega antes que el cuerpo, con limite natural
  const float hy = clampf(r.wantYaw, -1.25f, 1.25f) * r.lookK, hp = clampf(r.wantPitch, -.6f, .6f) * r.lookK;
  r.headYaw += (hy - r.headYaw) * clampf(dt * 5.5f, 0, 1), r.headPitch += (hp - r.headPitch) * clampf(dt * 5.5f, 0, 1);
  // Parpadeo y expresion
  r.blinkT -= dt;
  if (r.blinkT < 0) r.blinkT = 1.6f + 3.4f * hash01((uint32_t)(r.t * 60), (uint32_t)(r.seed * 999)) - (r.mood < -.5f ? 1.f : 0);
  r.face.blink = r.blinkT < .15f ? sinF(r.blinkT / .15f * PI) : 0;
  r.face.jaw += (clampf(r.talk * 1.5f, 0, 1) - r.face.jaw) * clampf(dt * 22, 0, 1);
  r.face.smile += (clampf(r.mood, -.6f, 1) - r.face.smile) * clampf(dt * 3, 0, 1);
  r.face.brow += ((r.mood < 0 ? -r.mood : 0) + .35f * r.talk - r.face.brow) * clampf(dt * 5, 0, 1);
  r.face.lookX = clampf(r.wantYaw * r.lookK - r.headYaw, -1, 1) + .10f * wave(r.t * .9f, r.seed), r.face.lookY = clampf(r.wantPitch * r.lookK - r.headPitch, -1, 1);
}
void rigGesture(Rig& r, Gest g) {
  if (g == r.gest) { if (gestLength(g) > 0) r.gt = 0; return; }
  r.prev = r.gest, r.pt = r.gt, r.gest = g, r.gt = 0, r.mixG = 0;
}
static void legs(const Rig& r, const RigIn& in, Pose& o, float stiff, const Joints& j, float whole) {
  const Skeleton& sk = *in.sk;
  const float is = 1 / in.scale;
  const V3 F = fwd(in.yaw), L = rgt(in.yaw) * -1;
  for (int i = 0; i < 2; ++i) {
    const int T = i ? B_THIGH_R : B_THIGH_L, S = i ? B_SHIN_R : B_SHIN_L, A = i ? B_FOOT_R : B_FOOT_L;
    const Foot& f = r.foot[i];
    const V3 d = (f.at - in.p) * is, m{dot(d, L), d.y, dot(d, F)};             // pie en espacio del modelo
    const float fy = wrap(f.yaw - in.yaw) + (i ? -.14f : .14f), roll = f.roll * (.5f + .5f * clampf(r.speed, 0, 1));
    const V3 ff{sinF(fy), 0, cosF(fy)};
    // El tobillo gira alrededor de la puntera al despegar y del talon al pisar
    const float ah = sk.j[A].y, toe = roll < 0 ? .13f : -.06f;
    V3 ankle = m + V3{0, ah, 0} + ff * (sk.j[A].z);
    ankle.y += fabsf(sinF(roll)) * (roll < 0 ? .16f : .045f), ankle = ankle + ff * (toe * (1 - cosF(roll)) + (roll < 0 ? .03f * -roll : 0));
    const V3 hip = o.bone[B_PELVIS].point(sk.j[T]);
    if (whole > .001f) {   // gesto de cuerpo entero: mezcla el pie apoyado con el de la postura
      const V3 g = o.bone[A].point(sk.j[A]);
      ankle = lerp(ankle, g, whole);
    }
    const float l1 = len(sk.j[S] - sk.j[T]), l2 = len(sk.j[A] - sk.j[S]);
    const V3 pole = norm(V3{ff.x + (i ? -.05f : .05f), .10f, ff.z + stiff});
    V3 knee;
    if (whole > .5f) knee = o.bone[S].point(sk.j[S]); else knee = bend(hip, ankle, l1, l2, pole);
    if (whole > .5f) continue;
    o.bone[T] = swing(sk.j[T], sk.j[S], hip, knee - hip, pole);
    o.bone[S] = swing(sk.j[S], sk.j[A], knee, ankle - knee, pole);
    const float up = roll + (whole > 0 ? 0 : 0);
    o.bone[A] = translate(ankle) * rotY(fy) * rotX(-up) * translate(sk.j[A] * -1);
  }
  (void)j;
}
static void arm(Pose& o, const Skeleton& sk, int side, V3 hand, V3 dir, V3 pole, float k) {  // brazo hacia un punto; `dir`: hacia donde apunta la mano
  const int A = side ? B_ARM_R : B_ARM_L, F = side ? B_FORE_R : B_FORE_L, H = side ? B_HAND_R : B_HAND_L;
  const V3 sh = o.bone[B_CHEST].point(sk.j[A]), now = o.bone[H].point(sk.j[H]);
  V3 goal = lerp(now, hand, k);
  const V3 e = bend(sh, goal, len(sk.j[F] - sk.j[A]), len(sk.j[H] - sk.j[F]), pole);
  const V3 front = side ? V3{.3f, 0, 1} : V3{-.3f, 0, 1};
  o.bone[A] = swing(sk.j[A], sk.j[F], sh, e - sh, norm(goal - sh) + front * .2f);
  o.bone[F] = swing(sk.j[F], sk.j[H], e, goal - e, norm(cross(cross(goal - e, {0, 1, 0}), goal - e)) + front * .1f);
  const V3 old = o.bone[H].dir({0, -1, 0});
  o.bone[H] = swing(sk.j[H], sk.j[H] + V3{0, -.1f, 0}, goal, lerp(old, dir, k), {0, 1, 0}, {0, 0, 1});
}
void rigPose(const Rig& r, const RigIn& in, Pose& o) {
  const Style& st = *in.style;
  const Skeleton& sk = *in.sk;
  const float ph = r.phase * 2 * PI, s = sinF(ph), go = clampf(r.speed / (.9f * in.scale), 0, 1), run = r.run, br = sinF(r.t * (1.5f + run * 2.5f) + r.seed * 5), idle = 1 - go;
  Joints j;
  auto& q = j.r;
  // El pie izquierdo pisa delante en fase 0: la cadera izquierda va adelantada, el hombro contrario tambien
  const float c = cosF(ph);
  q[B_PELVIS] = {r.lean * .35f, -.13f * c * go * st.sway, (.045f * s * go + .03f * r.weight * idle) * st.sway + r.bank * .5f};
  q[B_SPINE] = {r.lean * .40f + st.slouch * .5f + .02f * run, .08f * c * go, -.03f * s * go * st.sway - .035f * r.weight * idle};
  q[B_CHEST] = {r.lean * .20f + st.slouch * .5f + .016f * br, (.16f + .10f * run) * c * go * st.swing, -.02f * r.weight * idle + r.bank * .3f};
  q[B_HEAD] = {-r.lean * .75f - st.slouch * .85f + .012f * sinF(ph * 2) * go * st.head + .02f * sinF(r.t * .7f + r.seed) * idle, -.08f * c * go, .03f * sinF(r.t * .41f + r.seed * 3) * idle - r.bank * .6f};
  const float amp = mix(.40f, .85f, run) * go * st.swing, el = mix(.24f, 1.45f, run) + .06f * idle;
  q[B_ARM_L] = {.04f + amp * c * .95f, 0, .10f + .012f * br + .05f * run}, q[B_ARM_R] = {.04f - amp * c * .95f, 0, -.10f - .012f * br - .05f * run};
  q[B_FORE_L] = {-el - .22f * go * fmaxf(0, -c), -.10f, 0}, q[B_FORE_R] = {-el - .22f * go * fmaxf(0, c), .10f, 0};
  if (r.crouch > .01f) { const float k = r.crouch; q[B_SPINE].x += .30f * k, q[B_CHEST].x += .16f * k, q[B_HEAD].x -= .34f * k, q[B_FORE_L].x -= .5f * k, q[B_FORE_R].x -= .5f * k; }
  // Gestos encima, con mezcla entre el anterior y el nuevo
  const float e = ease(r.mixG);
  Joints a = j, b = j;
  float wa = 0, wb = 0;
  auto over = [&](Gest g, float t, float& whole) {
    if (g == Gest::None) return j;
    const Joints k = gesture(g, t, r.seed * 9);
    if (gestWhole(g)) return whole = 1, k;
    Joints m = mixJ(j, k, mix(1, .75f, go), 0);
    if (g == Gest::Nod || g == Gest::Shake || g == Gest::Around) { m = j; m.r[B_HEAD] = m.r[B_HEAD] + k.r[B_HEAD], m.r[B_CHEST] = m.r[B_CHEST] + k.r[B_CHEST], m.r[B_SPINE] = m.r[B_SPINE] + k.r[B_SPINE]; }
    else m.r[B_SPINE] = j.r[B_SPINE] + k.r[B_SPINE], m.r[B_CHEST] = j.r[B_CHEST] + k.r[B_CHEST], m.r[B_HEAD] = j.r[B_HEAD] + k.r[B_HEAD];
    return m.move = k.move, m;
  };
  b = over(r.gest, r.gt, wb);
  if (e < 1) a = over(r.prev, r.pt, wa), b = blend(a, b, e);
  const float whole = mix(wa, wb, e);
  if (r.quake > 0) for (int i : {B_SPINE, B_CHEST, B_HEAD}) b.r[i].x += r.quake * .05f * sinF(r.t * 31 + i), b.r[i].z += r.quake * .04f * sinF(r.t * 27 + i * 2);
  // Mirada: ojos, cabeza y, si hace falta, el pecho
  b.r[B_HEAD].y += r.headYaw * .72f, b.r[B_CHEST].y += r.headYaw * .20f, b.r[B_SPINE].y += r.headYaw * .08f, b.r[B_HEAD].x -= r.headPitch * .85f, b.r[B_CHEST].x -= r.headPitch * .15f;
  if (r.aim > .01f) b.r[B_CHEST].y += r.aim * .16f, b.r[B_HEAD].y -= r.aim * .12f;
  // Cadera: baja lo justo para que los dos pies alcancen el suelo
  const float is = 1 / in.scale;
  const V3 F = fwd(in.yaw), L = rgt(in.yaw) * -1;
  b.move.x += (.020f * r.weight * go * st.sway + .032f * r.weight * idle) * (1 - whole);
  if (whole < 1) {
    float y = 0;
    const float reach = (sk.j[B_THIGH_L].y - sk.j[B_FOOT_L].y) * .992f;
    for (int i = 0; i < 2; ++i) {
      const Foot& f = r.foot[i];
      const V3 d = (f.at - in.p) * is;
      const float mx = dot(d, L) - sk.j[i ? B_THIGH_R : B_THIGH_L].x - b.move.x, mz = dot(d, F) + sk.j[B_FOOT_L].z, h = sqrtf(fmaxf(.05f, reach * reach - mx * mx - mz * mz));
      const float heel = f.down && f.roll < 0 ? fabsf(sinF(f.roll)) * .15f : f.down ? 0 : .10f;
      const float need = d.y + sk.j[B_FOOT_L].y + heel + h - sk.j[B_THIGH_L].y;
      if (f.down || f.s > .6f) y = fminf(y, need);
    }
    b.move.y += (fmaxf(y, -.45f) - .012f - .016f * go - .26f * r.crouch + mix(.012f, .045f, run) * go * cosF(ph * 2 + .6f)) * (1 - whole);
  }
  o = solve(sk, b);
  legs(r, in, o, 0, b, whole);
  if (r.aim > .01f) {  // linterna: la mano derecha va a un punto delante del hombro y apunta con la mirada
    const V3 d{sinF(r.aimYaw) * cosF(r.aimPitch), sinF(r.aimPitch), cosF(r.aimYaw) * cosF(r.aimPitch)}, sh = o.bone[B_CHEST].point(sk.j[B_ARM_R]);
    const V3 at = sh + d * .36f + V3{.03f, -.17f - .05f * run, .02f} + V3{0, .012f * sinF(ph * 2) * go + .004f * br, 0};
    arm(o, sk, 1, at, d, norm(V3{-.75f, -1, -.25f}), r.aim);
  }
}
// ---- Cara ----------------------------------------------------------------------------------------------------------
void headPose(const M4& h, const Face& f, M4 o[16]) {
  constexpr float Y = 1.522f;
  for (int i = 0; i < 16; ++i) o[i] = h;
  auto about = [&](V3 p, const M4& m) { return h * (translate(p) * m * translate(p * -1)); };
  const float jaw = f.jaw * .30f;
  o[H_JAW] = about({0, Y + .075f, .0f}, rotX(jaw));
  o[H_LIPL] = h * (translate({0, -.001f * f.jaw, .002f * f.jaw}) * (translate({0, Y + .075f, 0}) * rotX(jaw) * translate({0, -Y - .075f, 0})));
  o[H_LIPU] = h * translate({0, .0022f * f.jaw + .001f * f.smile, 0});
  for (int s = 0; s < 2; ++s) {
    const float x = s ? -1.f : 1.f;
    o[H_CORNL + s] = h * translate({x * (.0045f * f.smile - .003f * f.jaw), .0045f * f.smile - .008f * f.jaw, -.002f * f.smile});
    o[H_BROWL + s] = about({x * .031f, Y + .145f, .09f}, translate({0, .006f * f.brow - .004f * f.frown, 0}) * rotZ(x * (-.16f * f.brow + .20f * f.frown)));
    const float shut = clampf(.13f + f.blink + .22f * clampf(f.smile, 0, 1) - .10f * f.brow - .12f * f.lookY, .04f, 1);
    o[H_LIDL + s] = about({x * .0305f, Y + .1255f + .0104f, .09f}, scale({1, shut, 1}));
    o[H_EYEL + s] = h * translate({clampf(f.lookX, -1, 1) * .0060f, clampf(f.lookY, -1, 1) * .0025f, 0});
  }
}
// ---- Entidades ---------------------------------------------------------------------------------------------------------
void foePose(const Rig& r, const RigIn& in, const FoeLook& l, Pose& o) {
  const Skeleton& sk = *in.sk;
  // Se mueve a tirones: el reloj de la parte de arriba avanza a saltos desiguales
  const float beat = l.kind == F_CAPATAZ ? 0 : l.kind == F_ZAHORI ? 7.f : 11.f, tk = beat > 0 ? floorf(r.t * beat) / beat : r.t;
  const uint32_t k = (uint32_t)(tk * 40);
  const float n0 = hash01(k, 1) - .5f, n1 = hash01(k, 2) - .5f, n2 = hash01(k, 3) - .5f, ph = r.phase * 2 * PI, c = cosF(ph), go = clampf(r.speed, 0, 1), al = l.alarm, bu = l.burn, at = l.attack;
  Joints j;
  auto& q = j.r;
  const float t = r.t + r.seed * 20;
  switch (l.kind) {
    case F_CALLADO:   // hombros caidos y brazos muertos; al perseguir, los adelanta
      q[B_PELVIS] = {.06f, -.08f * c * go, .08f * n0 * (.4f + al)}, q[B_SPINE] = {.20f + .12f * al + .04f * n1, .10f * n0, .10f * n1}, q[B_CHEST] = {.16f, .10f * c * go, .12f * sinF(tk * 1.3f)};
      q[B_HEAD] = {.30f - .35f * al + .12f * n2, .35f * n1 * (1 + al), .45f * sinF(tk * .9f + 1) * (1 - .5f * al)};
      q[B_ARM_L] = {mix(.10f + .15f * c * go, -1.15f + .2f * n0, al), 0, .10f + .15f * al}, q[B_ARM_R] = {mix(.10f - .15f * c * go, -1.05f + .2f * n2, al), 0, -.10f - .10f * al};
      q[B_FORE_L] = {mix(-.10f, -.45f, al) + .10f * n1, 0, 0}, q[B_FORE_R] = {mix(-.10f, -.55f, al) + .10f * n0, 0, 0}, q[B_HAND_L].x = q[B_HAND_R].x = -.35f * al;
      break;
    case F_LAVANDERA: {  // arrodillada, lavando; cuando algo la llama, se levanta sin apoyar las manos
      const Joints w = gesture(Gest::Wash, t * .8f, r.seed);
      Joints u;
      u.r[B_SPINE].x = .10f, u.r[B_HEAD] = {.34f - .3f * al, 0, .30f * sinF(tk * .7f)}, u.r[B_ARM_L] = {mix(-.15f, -1.45f, al), 0, .14f}, u.r[B_ARM_R] = {mix(-.15f, -1.45f, al), 0, -.14f}, u.r[B_FORE_L].x = u.r[B_FORE_R].x = -.2f + .1f * n0;
      j = blend(w, u, ease(l.rise));
      break;
    }
    case F_ZAHORI:    // la vara por delante, tanteando; la cabeza ladeada, escuchando
      q[B_PELVIS] = {.10f, -.10f * c * go, 0}, q[B_SPINE] = {.26f + .10f * al, .12f * sinF(t * .8f), 0}, q[B_CHEST] = {.22f, .16f * sinF(t * .8f + .4f) * (1 - al), 0};
      q[B_HEAD] = {-.30f + .10f * n0, .5f * sinF(tk * .6f) * (1 - al), .55f * sinF(tk * .45f + 2) * (1 - al) + .1f * n1};
      q[B_ARM_L] = {-.55f - .35f * al + .05f * n1, 0, .05f}, q[B_ARM_R] = {-.55f - .35f * al + .05f * n2, 0, -.05f}, q[B_FORE_L] = {-.55f, -.1f, 0}, q[B_FORE_R] = {-.55f, .1f, 0};
      break;
    default:          // el capataz: cada paso pesa
      q[B_PELVIS] = {.04f, -.14f * c * go, .10f * sinF(ph) * go}, q[B_SPINE] = {.12f, .08f * c * go, -.08f * sinF(ph) * go}, q[B_CHEST] = {.08f + .02f * sinF(t * 1.1f), .14f * c * go, 0}, q[B_HEAD] = {.04f, .30f * sinF(t * .5f) * (1 - al), 0};
      q[B_ARM_L] = {.06f + .32f * c * go, 0, .24f}, q[B_ARM_R] = {-.30f - .12f * c * go, 0, -.20f}, q[B_FORE_L].x = -.35f, q[B_FORE_R].x = -.75f;
      break;
  }
  if (at > 0) {       // golpe: carga y suelta
    const float up = ease(at * 2.6f) * (1 - ease((at - .42f) * 5)), dn = ease((at - .42f) * 5) * (1 - ease((at - .75f) * 4));
    q[B_ARM_R].x += -1.5f * up + .1f * dn, q[B_FORE_R].x += -.7f * up + .3f * dn, q[B_SPINE].x += -.22f * up + .42f * dn, q[B_CHEST].y += -.35f * up + .45f * dn, q[B_ARM_L].x += -.8f * dn;
  }
  if (bu > 0) {       // la luz: se cubre, se encoge y tiembla
    q[B_ARM_L] = lerp(q[B_ARM_L], {-1.75f, 0, -.50f}, bu), q[B_FORE_L] = lerp(q[B_FORE_L], {-1.5f, -.5f, 0}, bu), q[B_ARM_R] = lerp(q[B_ARM_R], {-1.35f, 0, .35f}, bu * .8f);
    q[B_SPINE] = q[B_SPINE] + V3{-.35f * bu + .10f * n0 * bu, .35f * bu, .14f * n1 * bu}, q[B_HEAD] = q[B_HEAD] + V3{.25f * bu, .55f * bu, .2f * n2 * bu};
  }
  const float is = 1 / in.scale;
  const V3 F = fwd(in.yaw), L = rgt(in.yaw) * -1;
  const float whole = l.kind == F_LAVANDERA ? 1 - ease(l.rise) : 0;
  float y = 0;
  const float reach = (sk.j[B_THIGH_L].y - sk.j[B_FOOT_L].y) * .985f;
  for (int i = 0; i < 2; ++i) { const Foot& f = r.foot[i]; const V3 d = (f.at - in.p) * is; const float mx = dot(d, L) - sk.j[i ? B_THIGH_R : B_THIGH_L].x, mz = dot(d, F); if (f.down) y = fminf(y, d.y + sk.j[B_FOOT_L].y + (f.roll < 0 ? .1f * -f.roll : 0) + sqrtf(fmaxf(.05f, reach * reach - mx * mx - mz * mz)) - sk.j[B_THIGH_L].y); }
  j.move.y += (fmaxf(y, -.5f) - .03f - (l.kind == F_CALLADO ? .06f + .05f * al : l.kind == F_ZAHORI ? .10f : .02f) - .12f * bu) * (1 - whole);
  o = solve(sk, j);
  legs(r, in, o, 0, j, whole);
}
// ---- Perro -----------------------------------------------------------------------------------------------------------------
static const float kPaw[4][2] = {{.12f, .32f}, {-.12f, .32f}, {.12f, -.44f}, {-.12f, -.44f}};
void dogReset(DogRig& d, const RigIn& in) {
  d = DogRig{}, d.lastYaw = in.yaw;
  for (int i = 0; i < 4; ++i) { Foot& f = d.foot[i]; f.at = in.p + (rgt(in.yaw) * -kPaw[i][0] + fwd(in.yaw) * kPaw[i][1]) * in.scale, f.at.y = floorAt(f.at.x, f.at.z, in.p.y), f.from = f.at, f.yaw = in.yaw; }
}
void dogStep(DogRig& d, const RigIn& in, float dt) {
  const V3 v{in.vel.x, 0, in.vel.z};
  const float sp = len(v);
  d.t += dt, d.speed += (sp - d.speed) * clampf(dt * 10, 0, 1);
  d.turn += (wrap(in.yaw - d.lastYaw) / fmaxf(dt, .001f) - d.turn) * clampf(dt * 8, 0, 1), d.lastYaw = in.yaw;
  if (dist2(in.p, d.foot[0].at) > 4 && dist2(in.p, d.foot[3].at) > 4) return dogReset(d, in);
  const float gal = smooth(3.2f, 5, sp), stride = (.30f + .22f * sp) * in.scale;
  const Walk k{mix(.55f, .32f, gal), fmaxf(sp, .1f) / (2 * stride), .10f * in.scale};
  if (sp > .15f) d.phase += k.freq * dt, d.phase -= floorf(d.phase);
  static const float TROT[4] = {0, .5f, .5f, 0}, GALLOP[4] = {.0f, .12f, .52f, .64f};
  for (int i = 0; i < 4; ++i) {
    const V3 hip = in.p + (rgt(in.yaw) * -kPaw[i][0] + fwd(in.yaw) * kPaw[i][1]) * in.scale;
    if (sp > .15f) { float ph = d.phase + mix(TROT[i], GALLOP[i], gal); ph -= floorf(ph); if (stepFoot(d.foot[i], ph, k, hip, v, in.yaw, dt)) ++d.steps; }
    else {
      Foot& f = d.foot[i];
      if (f.down) { if (dist2(f.at, hip) > .04f && (d.foot[i ^ 1].down)) f.down = false, f.from = f.at, f.s = 0; }
      else { f.s += dt / .25f; V3 to = hip; to.y = floorAt(to.x, to.z, in.p.y); const float e = ease(f.s); f.at = lerp(f.from, to, e), f.at.y += .06f * sinF(clampf(f.s, 0, 1) * PI); if (f.s >= 1) f.down = true, f.at = to; }
      f.roll = 0;
    }
  }
}
void dogPose(const DogRig& d, const RigIn& in, const FoeLook& l, Pose& o) {
  const Skeleton& sk = kDog;
  const float ph = d.phase * 2 * PI, gal = smooth(3.2f, 5, d.speed), go = clampf(d.speed, 0, 1), al = l.alarm, low = .10f * al * (1 - gal), bu = l.burn;
  Joints j;
  auto& q = j.r;
  const float flex = gal * .28f * sinF(ph + .6f);
  j.move = {0, -low - .04f + .05f * gal * sinF(ph * 1) + .015f * go * sinF(ph * 2) - .10f * bu, 0};
  q[D_HIP] = {-flex * .6f + .05f * al, 0, .03f * sinF(ph) * go}, q[D_SPINE] = {flex, clampf(-d.turn * .10f, -.3f, .3f), 0}, q[D_CHEST] = {flex * .4f + .06f * al, clampf(d.turn * .10f, -.3f, .3f), 0};
  q[D_NECK] = {.35f * al * (1 - gal) - .25f * flex - .35f * bu, .5f * d.head, 0}, q[D_HEAD] = {.12f - .4f * al * (1 - gal), .5f * d.head + .5f * bu, .10f * sinF(d.t * .9f)};
  q[D_JAW].x = .10f + .35f * d.jaw + (l.attack > 0 ? .6f * sinF(clampf(l.attack, 0, 1) * PI) : .04f * sinF(d.t * 9) * al);
  q[D_TAIL] = {.5f * al - .2f, .25f * sinF(d.t * 3), 0}, q[D_TAIL2].x = .25f;
  if (l.attack > 0) { const float k = sinF(clampf(l.attack, 0, 1) * PI); j.move.y += .25f * k, j.move.z += .25f * k, q[D_HIP].x -= .30f * k; }
  o = solve(sk, j);
  const float is = 1 / in.scale;
  const V3 F = fwd(in.yaw), L = rgt(in.yaw) * -1;
  for (int i = 0; i < 4; ++i) {
    static const uint8_t U[4] = {D_FLU, D_FRU, D_BLU, D_BRU};
    const int u = U[i], w = u + 1;
    const V3 e = (d.foot[i].at - in.p) * is;
    const float lift = d.foot[i].roll < 0 && d.foot[i].down ? .05f * -d.foot[i].roll : 0;
    V3 paw{dot(e, L), e.y + .05f + lift, dot(e, F)};
    const V3 root = o.bone[i < 2 ? D_CHEST : D_HIP].point(sk.j[u]), rest{sk.j[w].x, .05f, i < 2 ? .29f : -.47f}, pole = i < 2 ? V3{0, 0, -1} : V3{0, 0, 1};
    const V3 kn = bend(root, paw, len(sk.j[w] - sk.j[u]), len(rest - sk.j[w]), pole);
    o.bone[u] = swing(sk.j[u], sk.j[w], root, kn - root, {0, 0, 1}), o.bone[w] = swing(sk.j[w], rest, kn, paw - kn, {0, 0, 1});
  }
}
}  // namespace lb
