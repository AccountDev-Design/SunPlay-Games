#include "game/player/rig.h"
namespace gp4 {
namespace rig {
namespace {
const V3 J[B_COUNT] = {{0, .98f, 0},           {0, 1.10f, 0},           {0, 1.28f, 0},          {0, 1.55f, .005f},      {.185f, 1.445f, -.01f},  {.215f, 1.165f, -.015f},
                       {.225f, .915f, .015f},  {-.185f, 1.445f, -.01f}, {-.215f, 1.165f, -.015f}, {-.225f, .915f, .015f}, {.095f, .945f, 0},       {.100f, .515f, .005f},
                       {.102f, .085f, -.02f},  {-.095f, .945f, 0},      {-.100f, .515f, .005f}, {-.102f, .085f, -.02f}};
constexpr float kAnkle = .085f, kLegMax = .852f;  // alto del tobillo y pierna casi estirada (estirada del todo, .8607)
struct Bones {                                    // dos huesos en su plano: longitudes y angulo entre ellos en reposo
  V3 a, c;
  float la, lc, off;
};
Bones bones(int k0, int k1, int k2) {
  Bones b;
  b.a = J[k1] - J[k0], b.c = J[k2] - J[k1];
  b.la = sqrtf(b.a.y * b.a.y + b.a.z * b.a.z), b.lc = sqrtf(b.c.y * b.c.y + b.c.z * b.c.z);
  b.off = atan2f(b.c.z, b.c.y) - atan2f(b.a.z, b.a.y);
  while (b.off > PI) b.off -= 2 * PI;
  while (b.off < -PI) b.off += 2 * PI;
  return b;
}
const Bones kLeg[2] = {bones(B_THIGH_L, B_SHIN_L, B_FOOT_L), bones(B_THIGH_R, B_SHIN_R, B_FOOT_R)};
const Bones kArm[2] = {bones(B_ARM_L, B_FORE_L, B_HAND_L), bones(B_ARM_R, B_FORE_R, B_HAND_R)};
// Angulos de dos huesos para que la punta llegue a `t` (en el espacio del padre). `bend` +1 rodilla, -1 codo.
void solve(const Bones& b, V3 t, float swivel, float bend, V3& up, float& low) {
  if (swivel != 0) {
    const auto [s, c] = sinCos(-swivel);
    t = {t.x * c + t.z * s, t.y, t.z * c - t.x * s};
  }
  const float top = (b.la + b.lc) * .9985f;
  float d2 = dot(t, t);
  if (d2 > top * top) t = t * (top / sqrtf(d2)), d2 = top * top;
  const float x0 = b.a.x + b.c.x;  // lo que se separa en reposo del plano de giro
  const float in = clampf((d2 - x0 * x0 - b.la * b.la - b.lc * b.lc) / (2 * b.la * b.lc), -1, 1);
  low = bend * acosQ(in) - b.off;
  const auto [s, c] = sinCos(low);
  const V3 e{x0, b.a.y + b.c.y * c - b.c.z * s, b.a.z + b.c.y * s + b.c.z * c};
  const float r = sqrtf(e.x * e.x + e.y * e.y), q = clampf(t.x / fmaxf(r, 1e-4f), -.999f, .999f);
  const float z = -acosQ(q) - atan2Q(e.y, e.x), y1 = -r * sqrtf(1 - q * q);
  float x = atan2Q(t.z, t.y) - atan2Q(e.z, y1);
  while (x > 1.9f) x -= 2 * PI;
  while (x < 1.9f - 2 * PI) x += 2 * PI;
  up = {x, swivel, z};
}
// Giro de un hueso y su traspuesta, con el mismo orden que solvePose (Y * X * Z)
struct Rot {
  V3 X, Y, Z;
  explicit Rot(V3 r) {
    const auto [sx, cx] = sinCos(r.x);
    const auto [sy, cy] = sinCos(r.y);
    const auto [sz, cz] = sinCos(r.z);
    X = {cy * cz + sy * sx * sz, cx * sz, cy * sx * sz - sy * cz}, Y = {sy * sx * cz - cy * sz, cx * cz, sy * sz + cy * sx * cz}, Z = {sy * cx, -sx, cy * cx};
  }
  V3 to(V3 p) const { return X * p.x + Y * p.y + Z * p.z; }
  V3 back(V3 p) const { return {dot(X, p), dot(Y, p), dot(Z, p)}; }
};
}  // namespace
V3 rest(int b) { return J[b]; }
float atan2Q(float y, float x) {
  const float ax = fabsf(x), ay = fabsf(y), hi = fmaxf(ax, ay);
  if (hi < 1e-9f) return 0;
  const float r = fminf(ax, ay) / hi, s = r * r;
  float a = r * (.99997726f + s * (-.33262347f + s * (.19354346f + s * (-.11643287f + s * (.05265332f - s * .01172120f)))));
  if (ay > ax) a = PI / 2 - a;
  if (x < 0) a = PI - a;
  return y < 0 ? -a : a;
}
float acosQ(float x) { return atan2Q(sqrtf(fmaxf(0, 1 - x * x)), x); }

V3 ankle(const Foot& f) {
  // El tobillo gira alrededor del talon (punta arriba) o de la bola (talon arriba)
  const float piv = f.pitch > 0 ? kHeel : kBall;
  const auto [s, c] = sinCos(f.pitch);
  const float z = piv - piv * c - kAnkle * s, y = -piv * s + kAnkle * c;
  if (f.yaw == 0) return f.at + V3{0, y, z};
  const auto [sy, cy] = sinCos(f.yaw);
  return f.at + V3{sy * z, y, cy * z};
}
void leg(Joints& j, int side, const Foot& f) {
  const int th = side ? B_THIGH_R : B_THIGH_L;
  const Rot P(j.r[B_PELVIS]);
  const V3 hip = J[0] + j.move + P.to(J[th] - J[0]);
  V3 up;
  float low;
  const V3 t = P.back(ankle(f) - hip);
  float turn = clampf(f.yaw - j.r[B_PELVIS].y, -.5f, .5f) * .6f;
  if (const float d2 = dot(t, t); d2 < .44f) {  // muy doblada, no se puede abrir de lado: gira el muslo hacia el pie
    const float k = 1 - smooth(.40f, .66f, sqrtf(d2));
    turn = mix(turn, clampf(atan2Q(t.x, fmaxf(t.z, .10f)), -.8f, .8f), k);
  }
  solve(kLeg[side], t, turn, 1, up, low);
  j.r[th] = up, j.r[th + 1] = {low, 0, 0};
  // La planta queda paralela al suelo (o con el cabeceo pedido) haga lo que haga la pierna: se deshacen los giros de los padres
  const Rot U(up);
  const auto [ls, lc] = sinCos(low);
  const auto [ys, yc] = sinCos(f.yaw);
  const auto [ps, pc] = sinCos(-f.pitch);
  auto into = [&](V3 d) { const V3 q = U.back(P.back(d)); return V3{q.x, q.y * lc + q.z * ls, q.z * lc - q.y * ls}; };
  const V3 X = into({yc, 0, -ys}), Y = into({ys * ps, pc, yc * ps}), Z = into({ys * pc, -ps, yc * pc});
  const float s = clampf(-Z.y, -.985f, .985f);
  j.r[th + 2] = {atan2Q(s, sqrtf(1 - s * s)), clampf(atan2Q(Z.x, Z.z), -.9f, .9f), clampf(atan2Q(X.y, Y.y), -.7f, .7f)};
}
float hipRoom(const Joints& j, int side, const Foot& f) {
  const int th = side ? B_THIGH_R : B_THIGH_L;
  const Rot P(j.r[B_PELVIS]);
  const V3 hip = J[0] + j.move + P.to(J[th] - J[0]), a = ankle(f), d = hip - a;
  const float h2 = d.x * d.x + d.z * d.z;
  return a.y + sqrtf(fmaxf(kLegMax * kLegMax - h2, .04f)) - hip.y;
}
M4 chest(const Joints& j) {
  M4 m = translate(j.move);
  for (int b = B_PELVIS; b <= B_CHEST; ++b) {
    const Rot R(j.r[b]);
    const V3 t = J[b] - R.to(J[b]);
    M4 l;
    l.m[0] = R.X.x, l.m[1] = R.X.y, l.m[2] = R.X.z, l.m[4] = R.Y.x, l.m[5] = R.Y.y, l.m[6] = R.Y.z, l.m[8] = R.Z.x, l.m[9] = R.Z.y, l.m[10] = R.Z.z;
    l.m[12] = t.x, l.m[13] = t.y, l.m[14] = t.z;
    m = m * l;
  }
  return m;
}
void arm(Joints& j, const M4& ch, int side, V3 wrist, float swivel, float weight) {
  if (weight <= 0) return;
  const int a = side ? B_ARM_R : B_ARM_L;
  const V3 d = wrist - ch.point(J[a]);
  const V3 t{ch.m[0] * d.x + ch.m[1] * d.y + ch.m[2] * d.z, ch.m[4] * d.x + ch.m[5] * d.y + ch.m[6] * d.z, ch.m[8] * d.x + ch.m[9] * d.y + ch.m[10] * d.z};
  V3 up;
  float low;
  solve(kArm[side], t, side ? -swivel : swivel, -1, up, low);
  j.r[a] = lerp(j.r[a], up, weight);
  j.r[a + 1] = lerp(j.r[a + 1], {low, 0, 0}, weight);
}
Joints mirror(const Joints& j) {
  Joints o;
  auto f = [](V3 v) { return V3{v.x, -v.y, -v.z}; };
  for (int b = 0; b <= B_HEAD; ++b) o.r[b] = f(j.r[b]);
  for (int k = 0; k < 3; ++k) {
    o.r[B_ARM_L + k] = f(j.r[B_ARM_R + k]), o.r[B_ARM_R + k] = f(j.r[B_ARM_L + k]);
    o.r[B_THIGH_L + k] = f(j.r[B_THIGH_R + k]), o.r[B_THIGH_R + k] = f(j.r[B_THIGH_L + k]);
  }
  o.move = {-j.move.x, j.move.y, j.move.z};
  return o;
}

// ---- Marcha ------------------------------------------------------------------------------------
Gait gait(float v, float lateral, float legs) {
  Gait g;
  g.run = smooth(2.05f, 3.3f, v);
  const float walk = fminf(.62f + .50f * v, .26f + 1.5f * v), run = 1.15f + .345f * v;
  g.stride = mix(walk, run, g.run) * legs * (1 - .42f * lateral);
  g.duty = mix(.60f - .012f * v, .27f, g.run);
  g.travel = g.stride * g.duty;
  return g;
}
bool grounded(const Gait& g, float c) { return c < g.duty; }
Foot step(const Gait& g, float c, V3 dir, float side) {
  const float fwd = dir.z;  // andar hacia atras o de lado no apoya talon ni punta igual
  Foot f;
  float s;                  // posicion a lo largo de la marcha
  const float heel = mix(.34f, .10f, g.run) * fminf(1, g.travel / .55f), toe = mix(.78f, .95f, g.run) * fminf(1, g.travel / .55f);
  const float bias = -.07f * g.run;
  if (c < g.duty) {
    const float u = c / g.duty;
    s = g.travel * (.5f - u);
    f.pitch = u < .16f ? heel * (1 - smooth(0, .16f, u)) : -toe * smooth(mix(.52f, .42f, g.run), 1.04f, u);
  } else {
    const float w = (c - g.duty) / (1 - g.duty), m = -.75f * (1 - g.duty) * g.stride, w2 = w * w, w3 = w2 * w;
    s = g.travel * (-.5f + 3 * w2 - 2 * w3) + m * (w3 - 2 * w2 + w) + m * (w3 - w2);
    const float up = w * (1 - w) * 4;
    // El pie sube con el talon por detras y baja con la punta levantada
    f.at.y = mix(.055f, .24f, g.run) * up * (1.35f - .7f * w) * fminf(1, .35f + g.travel);
    f.pitch = -toe * (1 + .5f * g.run * up) * (1 - smooth(.08f, .72f, w)) + heel * smooth(.55f, 1, w);
  }
  s += bias;
  if (fwd < .7f) f.pitch *= fmaxf(0, fwd) / .7f;
  const float narrow = side * (kFootX * mix(1.f, .72f, fminf(1, g.travel * 1.3f)));
  f.at.x = narrow + dir.x * s, f.at.z = J[B_FOOT_L].z + dir.z * s;
  f.yaw = side * .09f * (1 - g.run);
  return f;
}
Joints walkUpper(const Gait& g, float c, float fwd, const Style& k) {
  Joints j;
  auto& r = j.r;
  // Medio ciclo por paso: `s` +1 con la pierna izquierda delante, -1 con la derecha; `d` +1 sobre la izquierda
  const float a = 2 * PI * (c + .02f), amp = clampf(g.travel / .75f, 0, 1.1f), run = g.run;
  const auto [sn, s] = sinCos(a);
  const float d = sn, twice = cosF(2 * a), L = amp * s * fwd;
  r[B_PELVIS] = {0, -.105f * L, mix(.045f, .03f, run) * k.sway * d * amp};
  r[B_SPINE] = {mix(.035f, .15f, run) + k.stoop, .05f * L, -.6f * r[B_PELVIS].z};
  r[B_CHEST] = {k.stoop * .8f + .012f * twice, mix(.17f, .24f, run) * L * fminf(1.2f, k.arms), -.55f * r[B_PELVIS].z};
  r[B_HEAD] = {-mix(.03f, .12f, run) - k.stoop * 1.3f - .02f * twice, -(r[B_PELVIS].y + r[B_SPINE].y + r[B_CHEST].y), .1f * r[B_PELVIS].z};
  // Brazos: contrarios a las piernas; el codo se cierra al ir adelante. Con algo de retraso, como un pendulo
  const float l = cosF(a - .22f) * amp * fwd, sw = mix(.36f, .74f, run) * k.arms;
  const float el = mix(.26f, 1.42f, run), eg = mix(.20f, .30f, run);
  r[B_ARM_L] = {sw * l - .04f + .12f * run, 0, .10f + .05f * run}, r[B_ARM_R] = {-sw * l - .04f + .12f * run, 0, -.10f - .05f * run};
  r[B_FORE_L] = {-el + eg * l, 0, -.10f - .30f * run}, r[B_FORE_R] = {-el - eg * l, 0, .10f + .30f * run};
  r[B_HAND_L] = {-.08f * l, 0, 0}, r[B_HAND_R] = {.08f * l, 0, 0};
  // El peso pasa de un pie al otro; corriendo, el cuerpo cae sobre el pie y sale despedido
  const float mid = cosF(2 * PI * (2 * c - g.duty));  // +1 a mitad de cada apoyo
  j.move = {.022f * d * amp * (1 - .6f * run) * k.sway, mix(-.012f, -.058f - .034f * mid, run), 0};
  return j;
}
}  // namespace rig
}  // namespace gp4
