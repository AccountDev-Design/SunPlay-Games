// Personas de San Juan de Lurigancho (del personas.cpp de GTA VI TSE; cambian los uniformes, que son los de la PNP): anillos a lo largo de los huesos, como en core/src/human.cpp, con cuerpos de
// hombre y de mujer, ocho peinados, ropa con forma propia y complementos.
#include "personas.h"
#include "gp4/mesh.h"
namespace gp4 {
int16_t gPnpTex = -1;                      // franja con POLICIA, para la espalda
namespace {
struct Ring { V3 c; float rx, rz; uint8_t a, b; float w, sq; };
}
Model buildFaceQuad(int16_t tex, int cell, bool mouth) {
  Builder b;
  b.mat.tex = tex;
  const float hy = 1.525f, y = mouth ? hy + .043f : hy + .127f, h = mouth ? .017f : .021f, w = mouth ? .034f : .060f, z = mouth ? .096f : .1015f;
  const float u0 = (float)(cell % 4) / 4 + .004f, u1 = u0 + .242f, v0 = (float)(cell / 4) / 2 + .01f, v1 = v0 + .48f;
  // Tres paneles que siguen la curva de la cara
  const float X[4] = {-w, -w * .36f, w * .36f, w}, dz[4] = {mouth ? -.010f : -.026f, 0, 0, mouth ? -.010f : -.026f};
  for (int i = 0; i < 3; ++i) {
    const float a = mix(u0, u1, (X[i] + w) / (2 * w)), c = mix(u0, u1, (X[i + 1] + w) / (2 * w));
    b.quad({X[i], y - h, z + dz[i]}, {X[i + 1], y - h, z + dz[i + 1]}, {X[i + 1], y + h, z + dz[i + 1] + (mouth ? .002f : -.001f)}, {X[i], y + h, z + dz[i] + (mouth ? .002f : -.001f)}, {a, v1}, {c, v1}, {c, v0}, {a, v0});
  }
  return b.finish(60);
}
Model buildPerson(const PersonSpec& s, int lod) {
  Builder b;
  const int seg = lod == 0 ? 10 : lod == 1 ? 6 : 4, ls = lod == 0 ? 8 : lod == 1 ? 5 : 3;
  auto cloth = [](uint16_t c) { Mat m; m.tex = T_CLOTH, m.color = c; return m; };
  auto solid = [](uint16_t c) { Mat m; m.color = c; return m; };
  const Mat skin = solid(s.cSkin), hair = cloth(s.cHair), top = cloth(s.cTop), bot = cloth(s.bottom == 2 && s.top == 5 ? s.cTop : s.cBottom), shoe = solid(s.cShoe), sole = solid(rgb(54, 52, 52)), inner = cloth(s.cInner);
  Mat face;
  face.tex = T_FACE, face.color = s.cSkin;
  auto rings = [&](const std::vector<Ring>& R, int n, auto matOf, bool capTop, bool capBot) {
    auto P = [&](const Ring& r, int i) {
      const float t = 2 * PI * (float)i / (float)n + PI / (float)n, c = cosf(t), q = sinf(t);
      auto sq = [&](float v) { return v * mix(1.f, .55f + .45f / fmaxf(fabsf(c), fabsf(q)), r.sq); };
      return r.c + V3{sq(c) * r.rx, 0, sq(q) * r.rz};
    };
    for (size_t k = 0; k + 1 < R.size(); ++k)
      for (int i = 0; i < n; ++i) {
        const Ring &r = R[k], &q = R[k + 1];
        b.mat = matOf((int)k, i);
        const V3 p[4] = {P(r, i + 1), P(r, i), P(q, i), P(q, i + 1)};
        const Skin w[4] = {{r.a, r.b, r.w}, {r.a, r.b, r.w}, {q.a, q.b, q.w}, {q.a, q.b, q.w}};
        const float v0 = (float)k * .35f, v1 = v0 + .35f;
        const V2 t[4] = {{((float)i + 1.f) / (float)n, v1}, {(float)i / (float)n, v1}, {(float)i / (float)n, v0}, {((float)i + 1.f) / (float)n, v0}};
        b.skinnedQuad(p, w, t);
      }
    auto cap = [&](const Ring& r, bool up) {
      b.boneA = r.a, b.boneB = r.b;
      for (int i = 0; i < n; ++i) up ? b.tri(r.c, P(r, i + 1), P(r, i)) : b.tri(r.c, P(r, i), P(r, i + 1));
      b.boneA = b.boneB = 0;
    };
    if (capTop) b.mat = matOf((int)R.size() - 2, 0), cap(R.back(), true);
    if (capBot) b.mat = matOf(0, 0), cap(R.front(), false);
  };
  const float f = s.build, F = s.female ? 1.f : 0.f;
  const float hip = mix(1.f, 1.06f, F), waist = mix(1.f, .84f, F), chest = mix(1.f, .90f, F), shoulder = mix(1.f, .87f, F), loose = s.top == 3 ? 1.10f : s.top == 5 ? 1.0f : 1.03f;
  // ---- Torso ----
  std::vector<Ring> T = {{{0, .90f, 0}, .150f * f * hip, .100f * f, B_PELVIS, 0, 1, .4f},
                         {{0, .985f, 0}, .158f * f * hip, .108f * f, B_PELVIS, 0, 1, .3f},
                         {{0, 1.07f, .004f}, .142f * f * mix(1.f, waist, .7f) * loose, .099f * f * loose, B_PELVIS, B_SPINE, .5f, .3f},
                         {{0, 1.17f, .008f}, .142f * f * waist * loose, .100f * f * mix(1.f, .92f, F) * loose, B_SPINE, B_CHEST, .6f, .3f},
                         {{0, 1.29f, .012f + .012f * F}, .160f * f * chest * loose, (.114f + .010f * F) * f * loose, B_CHEST, 0, 1, .4f},
                         {{0, 1.39f, .004f}, .172f * f * shoulder * loose, .106f * f * loose, B_CHEST, 0, 1, .5f},
                         {{0, 1.455f, -.008f}, .136f * f * shoulder, .078f * f, B_CHEST, 0, 1, .2f},
                         {{0, 1.495f, -.006f}, .060f, .058f, B_CHEST, 0, 1, 0}};
  if (lod == 2) T = {T[0], T[2], T[5], T[7]};
  Mat band = solid(s.uniform == 2 ? rgb(38, 42, 36) : rgb(62, 72, 50));
  rings(T, seg, [&](int k, int i) {
    const float t = 2 * PI * ((float)i + 1.f) / (float)seg;    // direccion del panel: 90 grados = delante
    const bool front = sinf(t) > .80f && lod == 0;
    if (s.uniform && (lod == 2 ? k == 1 : s.uniform == 1 ? k == 3 : k >= 3 && k <= 5)) return band;
    if (s.top == 3 && front && k >= 2) return inner;
    if (s.top == 2 && k >= (lod == 2 ? 2 : 6)) return skin;
    return (lod == 2 ? k < 1 : k < (s.top == 5 ? 0 : 2)) ? bot : top;
  }, true, true);
  if (lod < 2) rings({{{0, 1.475f, -.004f}, mix(.058f, .047f, F), mix(.058f, .048f, F), B_CHEST, 0, 1, 0}, {{0, 1.57f, .008f}, mix(.054f, .044f, F), mix(.056f, .047f, F), B_CHEST, B_HEAD, .4f, 0}}, lod == 0 ? 8 : 5, [&](int, int) { return skin; }, false, false);
  if (s.bottom == 2) {  // falda o vestido: cae hasta la rodilla y acompana a los muslos
    std::vector<Ring> K = {{{0, .56f, .0f}, .205f * f, .165f * f, B_THIGH_L, B_THIGH_R, .5f, .2f}, {{0, .74f, 0}, .186f * f, .140f * f, B_THIGH_L, B_THIGH_R, .5f, .2f}, {{0, .92f, 0}, .163f * f * hip, .112f * f, B_PELVIS, 0, 1, .3f}};
    rings(K, seg, [&](int, int) { return bot; }, false, false);
  }
  // ---- Cabeza ----
  const float hy = 1.525f, hw = mix(1.f, .94f, F);
  struct HR { float y, rx, rz, z; };
  std::vector<HR> h = {{0, .034f * mix(1.f, .82f, F), .036f, .040f}, {.028f, .054f * mix(1.f, .88f, F), .064f, .026f}, {.075f, .069f, .083f, .012f}, {.125f, .076f, .093f, .006f}, {.175f, .077f, .096f, .000f}, {.215f, .067f, .083f, -.006f}, {.245f, .038f, .048f, -.010f}};
  if (lod == 1) h = {h[0], h[2], h[4], h[6]};
  if (lod == 2) h = {h[1], h[4], h[6]};
  const int n = lod == 0 ? 12 : lod == 1 ? 8 : 5;
  auto P = [&](const HR& q, float t, float k) { return V3{sinf(t) * q.rx * k * hw, hy + q.y, q.z + cosf(t) * q.rz * k}; };
  b.boneA = B_HEAD;
  for (size_t k = 0; k + 1 < h.size(); ++k)
    for (int i = 0; i < n; ++i) {
      const float t0 = 2 * PI * ((float)i - .5f) / (float)n, t1 = 2 * PI * ((float)i + .5f) / (float)n;
      float tm = 2 * PI * (float)i / (float)n;
      if (tm > PI) tm -= 2 * PI;
      const bool front = fabsf(tm) < 1.25f;
      auto U = [&](V3 p) { return V2{.5f + p.x / .162f, 1.f - (p.y - hy) / .235f}; };
      const V3 a = P(h[k], t0, 1), c = P(h[k], t1, 1), d = P(h[k + 1], t1, 1), e = P(h[k + 1], t0, 1);
      b.mat = front && lod < 2 ? face : (front || s.hair == 6 ? skin : hair);
      if (!front && h[k].y < .07f) b.mat = skin;
      b.quad(a, c, d, e, U(a), U(c), U(d), U(e));
    }
  if (lod < 2) {
    b.mat = skin;
    const float ns = mix(1.f, .82f, F);
    const V3 n0{0, hy + .125f, .096f};
    b.tri(n0 + V3{-.013f * ns, -.036f, 0}, n0 + V3{.013f * ns, -.036f, 0}, n0 + V3{0, -.032f, .024f * ns}), b.tri(n0 + V3{.013f * ns, -.036f, 0}, n0, n0 + V3{0, -.032f, .024f * ns}), b.tri(n0, n0 + V3{-.013f * ns, -.036f, 0}, n0 + V3{0, -.032f, .024f * ns});
    if (lod == 0) for (float sx : {-1.f, 1.f}) b.box({sx * .078f * hw, hy + .11f, -.002f}, {.014f, .05f, .03f});
  }
  // Pelo: cascara algo mayor que el craneo, abierta por la cara
  if (!s.uniform && s.hair != 6) {
    b.mat = s.hat == 1 || s.hat == 3 ? top : hair;
    const float grow = s.hair == 5 ? 1.42f : s.hair == 7 ? 1.26f : s.hair == 2 || s.hair == 1 ? 1.14f : 1.10f, low = s.hair == 0 ? .085f : s.hair == 4 || s.hair == 3 ? .06f : .02f, lift = s.hair == 5 ? .045f : s.hair == 7 ? .026f : .012f;
    for (size_t k = 0; k + 1 < h.size(); ++k) {
      if (h[k + 1].y <= low) continue;
      for (int i = 0; i < n; ++i) {
        float tm = 2 * PI * (float)i / (float)n;
        if (tm > PI) tm -= 2 * PI;
        if (fabsf(tm) < 1.2f && h[k].y < .17f) continue;
        const float t0 = 2 * PI * ((float)i - .5f) / (float)n, t1 = 2 * PI * ((float)i + .5f) / (float)n;
        const V3 u{0, lift, 0};
        b.quad(P(h[k], t0, grow), P(h[k], t1, grow), P(h[k + 1], t1, grow) + u, P(h[k + 1], t0, grow) + u);
      }
    }
    const V3 tip{0, hy + .262f + lift, -.012f};
    for (int i = 0; i < n; ++i) { const float t0 = 2 * PI * ((float)i - .5f) / (float)n, t1 = 2 * PI * ((float)i + .5f) / (float)n; const V3 u{0, lift, 0}; b.tri(P(h.back(), t0, grow) + u, P(h.back(), t1, grow) + u, tip); }
    b.mat = hair;
    if (s.hair == 2 || s.hair == 1) {  // melena por detras y a los lados
      const float bottom = s.hair == 2 ? -.17f : -.05f;
      const int m = lod == 0 ? 7 : lod == 1 ? 4 : 2;
      for (int i = 0; i < m; ++i) {
        const float a0 = mix(1.35f, 2 * PI - 1.35f, (float)i / (float)m), a1 = mix(1.35f, 2 * PI - 1.35f, (float)(i + 1) / (float)m);
        auto Q = [&](float t, float y, float k) { return V3{sinf(t) * .080f * k * hw, hy + y, -.004f + cosf(t) * .098f * k}; };
        b.quad(Q(a0, bottom, 1.10f), Q(a1, bottom, 1.10f), Q(a1, .07f, 1.13f), Q(a0, .07f, 1.13f));
        if (lod == 0) b.quad(Q(a1, bottom, 1.02f), Q(a0, bottom, 1.02f), Q(a0, .05f, 1.04f), Q(a1, .05f, 1.04f));
      }
    }
    if (s.hair == 3 && lod < 2) {
      const V3 q[4] = {{0, hy + .165f, -.108f}, {0, hy + .150f, -.150f}, {0, hy + .03f, -.168f}, {0, hy - .10f, -.140f}};
      const float r[4] = {.020f, .032f, .030f, .006f};
      for (int i = 0; i < 3; ++i) b.tube(q[i], q[i + 1], r[i], r[i + 1], lod ? 4 : 6, false, i == 2);
    }
    if (s.hair == 4 && lod < 2) b.box({0, hy + .205f, -.092f}, {.066f, .062f, .062f});
  }
  // Tocados
  auto band2 = [&](float r0, float y0, float r1, float y1) {
    for (int i = 0; i < n; ++i) { const float a = 2 * PI * (float)i / (float)n, c = 2 * PI * (float)(i + 1) / (float)n; auto Q = [&](float t, float r, float y) { return V3{sinf(t) * r * .86f, hy + y, -.004f + cosf(t) * r}; }; b.quad(Q(a, r0, y0), Q(c, r0, y0), Q(c, r1, y1), Q(a, r1, y1)); }
  };
  if (s.hat == 1 && lod < 2) {
    b.mat = top;
    const V3 a{-.07f, hy + .178f, .08f}, c{.07f, hy + .178f, .08f}, d{.055f, hy + .166f, .170f}, e{-.055f, hy + .166f, .170f};
    b.quad(e, d, c, a), b.quad(a, c, d, e);
  }
  if (s.hat == 2) { b.mat = solid(rgb(214, 190, 142)); band2(.185f, .168f, .104f, .182f), band2(.104f, .182f, .185f, .166f), band2(.104f, .18f, .098f, .27f), band2(.098f, .27f, .001f, .28f); b.mat = solid(rgb(60, 48, 40)); if (lod == 0) band2(.107f, .184f, .106f, .206f); }
  if (s.uniform == 1) { b.mat = solid(rgb(52, 60, 42)), band2(.102f, .168f, .104f, .205f); b.mat = solid(rgb(84, 96, 66)), band2(.104f, .205f, .138f, .238f), band2(.138f, .238f, .001f, .262f); b.mat = solid(rgb(22, 24, 30)); if (lod < 2) { const V3 a{-.075f, hy + .176f, .075f}, c{.075f, hy + .176f, .075f}, d{.052f, hy + .158f, .160f}, e{-.052f, hy + .158f, .160f}; b.quad(e, d, c, a), b.quad(a, c, d, e); b.mat = solid(rgb(240, 200, 74)), b.box({0, hy + .205f, .112f}, {.034f, .032f, .012f}); } }
  if (s.uniform == 2) { b.mat = solid(rgb(46, 52, 40)), band2(.114f, .045f, .124f, .15f), band2(.124f, .15f, .100f, .235f), band2(.100f, .235f, .001f, .272f); b.mat = solid(rgb(40, 42, 48)), b.box({0, hy + .130f, .108f}, {.150f, .042f, .030f}); }
  if (s.glasses && lod < 2) {
    b.mat = solid(s.glasses == 1 ? rgb(20, 22, 28) : rgb(86, 110, 128));
    for (float sx : {-1.f, 1.f}) b.box({sx * .030f, hy + .128f, .098f}, {.044f, .026f, .008f});
    if (lod == 0) { b.mat = solid(rgb(24, 24, 26)); b.box({0, hy + .135f, .100f}, {.10f, .006f, .006f}); for (float sx : {-1.f, 1.f}) b.box({sx * .070f * hw, hy + .133f, .05f}, {.005f, .006f, .10f}); }
  }
  if (s.beard && lod < 2) { b.mat = hair; const int m = lod ? 3 : 5; for (int i = 0; i < m; ++i) { const float t0 = mix(-1.05f, 1.05f, (float)i / (float)m), t1 = mix(-1.05f, 1.05f, (float)(i + 1) / (float)m); b.quad(P(h[0], t0, 1.10f), P(h[0], t1, 1.10f), P(h[1], t1, 1.07f) + V3{0, .004f, 0}, P(h[1], t0, 1.07f) + V3{0, .004f, 0}); } }
  b.boneA = 0;
  // ---- Complementos del tronco ----
  if (lod < 2) {
    b.boneA = B_CHEST;
    if (s.top == 4 || s.top == 3) { b.mat = top; for (float sx : {-1.f, 1.f}) b.quad({sx * .012f, 1.44f, .078f}, {sx * .012f + sx * .05f, 1.47f, .062f}, {sx * .052f, 1.515f, .030f}, {sx * .02f, 1.50f, .058f}), b.quad({sx * .02f, 1.50f, .058f}, {sx * .052f, 1.515f, .030f}, {sx * .012f + sx * .05f, 1.47f, .062f}, {sx * .012f, 1.44f, .078f}); }
    if (s.bag == 1) { b.mat = solid(rgb(52, 72, 96)); b.box({0, 1.26f, -.185f * f}, {.24f, .36f, .14f}); if (lod == 0) for (float sx : {-1.f, 1.f}) b.box({sx * .10f, 1.33f, .112f * f}, {.032f, .26f, .014f}); }
    if (s.uniform == 1) { b.mat = solid(rgb(240, 200, 74)), b.box({.075f, 1.375f, .116f}, {.045f, .055f, .02f}); }
    if (s.uniform && gPnpTex >= 0) {            // POLICIA en la espalda y, los de tropa, tambien delante
      Mat t;
      t.tex = gPnpTex, b.mat = t;
      const float z = .128f * f, w = .155f, y0 = 1.27f, y1 = 1.345f;
      b.quad({w, y0, -z}, {-w, y0, -z}, {-w, y1, -z}, {w, y1, -z});
      if (s.uniform == 2 && lod == 0) b.quad({-w * .8f, y0, z + .022f}, {w * .8f, y0, z + .022f}, {w * .8f, y1, z + .018f}, {-w * .8f, y1, z + .018f});
    }
    if (s.uniform) { b.mat = solid(s.uniform == 2 ? rgb(38, 42, 36) : rgb(52, 60, 42)); for (float sx : {-1.f, 1.f}) b.box({sx * .155f, 1.478f, -.01f}, {.085f, .022f, .07f}); }
    b.boneA = B_PELVIS;
    if (s.bag == 2) { b.mat = solid(rgb(128, 78, 48)); b.box({.205f * f, .93f, .0f}, {.08f, .20f, .22f}); }
    if (s.uniform || (s.bottom < 2 && s.top != 5 && lod == 0)) {
      b.mat = solid(s.uniform ? rgb(26, 26, 30) : rgb(66, 48, 36));
      const int m = lod == 0 ? 8 : 5;
      for (int i = 0; i < m; ++i) { const float a = 2 * PI * (float)i / (float)m, c = 2 * PI * (float)(i + 1) / (float)m, rx = .167f * f * hip, rz = .116f * f; const V3 p{cosf(a) * rx, .975f, sinf(a) * rz}, q{cosf(c) * rx, .975f, sinf(c) * rz}, u{0, .036f, 0}; b.quad(q, p, p + u, q + u); }
      if (s.uniform && lod == 0) b.box({.15f * f, .93f, .03f}, {.05f, .11f, .08f}), b.box({-.15f * f, .93f, -.02f}, {.05f, .09f, .10f});
    }
    b.boneA = 0;
  }
  // ---- Brazos y piernas ----
  for (int side = 0; side < 2; ++side) {
    const float x = side ? -1.f : 1.f;
    const uint8_t AR = side ? B_ARM_R : B_ARM_L, FO = side ? B_FORE_R : B_FORE_L, HA = side ? B_HAND_R : B_HAND_L, TH = side ? B_THIGH_R : B_THIGH_L, SH = side ? B_SHIN_R : B_SHIN_L, FT = side ? B_FOOT_R : B_FOOT_L;
    auto pt = [&](V3 p) { return V3{p.x * x, p.y, p.z}; };
    const float g = sqrtf(f) * mix(1.f, .86f, F), ax = mix(0.f, -.016f, F), slv = s.top == 3 ? 1.18f : s.top == 0 || s.top == 4 ? 1.10f : 1.04f;
    auto wide = [&](int k, float r) { return r * g * ((s.top == 1 || s.top == 3 || s.uniform) || (k >= 4 && s.top != 2) ? slv : 1); };
    std::vector<Ring> A = {{pt({.226f + ax, .905f, .012f}), .025f * mix(1.f, .88f, F), .029f * mix(1.f, .88f, F), HA, FO, .5f, 0},
                           {pt({.220f + ax, 1.04f, -.004f}), wide(1, .036f), wide(1, .037f), FO, 0, 1, 0},
                           {pt({.214f + ax, 1.155f, -.016f}), wide(2, .038f), wide(2, .040f), FO, AR, .5f, 0},
                           {pt({.206f + ax, 1.20f, -.014f}), wide(3, .045f), wide(3, .047f), AR, 0, 1, 0},
                           {pt({.196f + ax, 1.34f, -.010f}), wide(4, .053f), wide(4, .056f), AR, 0, 1, 0},
                           {pt({.178f + ax, 1.43f, -.010f}), wide(5, .054f), wide(5, .060f), AR, B_CHEST, .7f, 0},
                           {pt({.142f, 1.476f, -.010f}), .034f, .044f, B_CHEST, 0, 1, 0}};
    if (lod == 2) A = {A[0], A[2], A[5], A[6]};
    const int sleeve = s.top == 1 || s.top == 3 || s.uniform ? 0 : s.top == 2 || s.top == 5 ? 99 : lod == 2 ? 1 : 3;
    rings(A, ls, [&](int k, int) { return k >= sleeve ? top : skin; }, true, true);
    const float lg = s.bottom == 0 ? 1.06f : 1.f;
    std::vector<Ring> L = {{pt({.102f, .075f, -.018f}), .040f * lg, .048f * lg, FT, SH, .5f, 0},
                           {pt({.102f, .22f, -.010f}), .048f * g * lg, .054f * g * lg, SH, 0, 1, 0},
                           {pt({.101f, .38f, -.012f}), .058f * g * lg, .064f * g * lg, SH, 0, 1, 0},
                           {pt({.100f, .505f, .004f}), .058f * g * lg, .062f * g * lg, SH, TH, .5f, 0},
                           {pt({.098f, .66f, .004f}), .070f * g * (s.bottom == 1 ? 1.16f : 1), .076f * g * (s.bottom == 1 ? 1.14f : 1), TH, 0, 1, 0},
                           {pt({.092f, .82f, 0}), .083f * g * mix(1.f, 1.05f, F), .090f * g, TH, 0, 1, 0},
                           {pt({.080f, .935f, 0}), .080f * g * mix(1.f, 1.08f, F), .092f * g, TH, B_PELVIS, .45f, 0}};
    if (lod == 2) L = {L[0], L[3], L[6]};
    const int bare = s.bottom == 0 ? 0 : s.bottom == 1 ? (lod == 2 ? 1 : 4) : 99;
    rings(L, ls, [&](int k, int) { return k >= bare ? bot : skin; }, false, false);
    b.boneA = HA, b.mat = skin;
    const float hs = mix(1.f, .88f, F);
    if (lod < 2) {
      b.box(pt({.227f + ax, .872f, .016f}), {.030f * hs, .085f, .068f * hs}), b.box(pt({.226f + ax, .812f, .022f}), {.024f * hs, .06f, .058f * hs});
      if (lod == 0) b.box(pt({.222f + ax, .868f, .058f}), {.022f, .055f, .022f});
    } else b.box(pt({.226f + ax, .85f, .02f}), {.03f, .13f, .06f});
    b.boneA = FT;
    const V3 c = pt({.103f, 0, 0});
    auto q = [&](float dx, float y, float z) { return c + V3{dx, y, z}; };
    if (lod < 2) {
      const float zz[4] = {-.095f, -.03f, .075f, .165f}, up = s.shoe == 2 ? .06f : s.shoe == 1 ? -.05f : 0, hh[4] = {.085f + up, .098f + up, .070f, .030f}, ww[4] = {.036f, .043f, .049f, .034f};
      for (int k = 0; k < 3; ++k) {
        b.mat = s.shoe == 1 && k == 1 ? skin : shoe;
        b.quad(q(-ww[k], hh[k], zz[k]), q(-ww[k + 1], hh[k + 1], zz[k + 1]), q(ww[k + 1], hh[k + 1], zz[k + 1]), q(ww[k], hh[k], zz[k]));
        b.quad(q(ww[k], .02f, zz[k]), q(ww[k], hh[k], zz[k]), q(ww[k + 1], hh[k + 1], zz[k + 1]), q(ww[k + 1], .02f, zz[k + 1]));
        b.quad(q(-ww[k], hh[k], zz[k]), q(-ww[k], .02f, zz[k]), q(-ww[k + 1], .02f, zz[k + 1]), q(-ww[k + 1], hh[k + 1], zz[k + 1]));
        if (lod) continue;
        b.mat = s.shoe == 0 ? solid(rgb(228, 228, 224)) : sole;
        b.quad(q(ww[k], 0, zz[k]), q(ww[k], .02f, zz[k]), q(ww[k + 1], .02f, zz[k + 1]), q(ww[k + 1], 0, zz[k + 1])), b.quad(q(-ww[k], .02f, zz[k]), q(-ww[k], 0, zz[k]), q(-ww[k + 1], 0, zz[k + 1]), q(-ww[k + 1], .02f, zz[k + 1]));
      }
      b.mat = shoe;
      b.quad(q(ww[3], 0, zz[3]), q(ww[3], hh[3], zz[3]), q(-ww[3], hh[3], zz[3]), q(-ww[3], 0, zz[3])), b.quad(q(-ww[0], 0, zz[0]), q(-ww[0], hh[0], zz[0]), q(ww[0], hh[0], zz[0]), q(ww[0], 0, zz[0]));
    } else b.mat = shoe, b.box(q(0, .04f, .03f), {.08f, .08f, .25f});
    b.boneA = 0;
  }
  return b.finish(62);
}
}  // namespace gp4
