// Personas: anillos elipticos a lo largo de los huesos con pesos suaves en las articulaciones.
#include "gp4/mesh.h"
#include "gp4/models.h"
namespace gp4 {
namespace {
struct Ring {
  V3 c;
  float rx, rz;
  uint8_t a, b;
  float w;
  float sq;
};  // sq: 0 elipse, 1 mas cuadrado
}  // namespace
HumanSpec randomHuman(uint32_t seed) {
  Rng r(seed + 77);
  static const uint16_t SK[] = {rgb(242, 204, 176), rgb(224, 176, 140), rgb(196, 144, 106),
                                rgb(150, 102, 72),  rgb(104, 70, 52),   rgb(84, 56, 44)};
  static const uint16_t HA[] = {rgb(36, 28, 24),   rgb(72, 48, 32),    rgb(116, 80, 48),
                                rgb(186, 150, 92), rgb(120, 116, 112), rgb(120, 52, 30)};
  static const uint16_t TO[] = {rgb(224, 226, 230), rgb(44, 62, 92),  rgb(182, 60, 58),   rgb(62, 118, 112),
                                rgb(226, 178, 82),  rgb(54, 56, 62),  rgb(214, 132, 142), rgb(118, 142, 176),
                                rgb(108, 124, 74),  rgb(242, 150, 90)};
  static const uint16_t BO[] = {rgb(62, 82, 120), rgb(42, 48, 66),    rgb(170, 150, 118),
                                rgb(52, 52, 56),  rgb(118, 122, 128), rgb(92, 74, 58)};
  static const uint16_t SH[] = {rgb(232, 232, 230), rgb(40, 38, 40), rgb(112, 74, 48), rgb(170, 52, 50)};
  return {SK[r.i(6)],      HA[r.i(6)],      TO[r.i(10)], BO[r.i(6)], SH[r.i(4)],
          r.r(.9f, 1.18f), (uint8_t)r.i(3), r.f() < .4f, r.f() < .2f};
}
// Gorra de plato o casco con visera, alrededor de la cabeza (hy = altura de la barbilla).
static void headgear(Builder& b, int kind, int lod, float hy) {
  const int n = lod == 0 ? 10 : lod == 1 ? 7 : 5;
  Mat m;
  auto ring = [&](float r0, float y0, float r1, float y1, float z0, float z1) {
    for (int i = 0; i < n; ++i) {
      const float a = 2 * PI * i / n, c = 2 * PI * (i + 1) / n;
      auto P = [&](float t, float r, float y, float z) { return V3{sinf(t) * r * .86f, hy + y, z + cosf(t) * r}; };
      b.quad(P(a, r0, y0, z0), P(c, r0, y0, z0), P(c, r1, y1, z1), P(a, r1, y1, z1));
    }
  };
  if (kind == 1) {
    m.color = rgb(30, 40, 76);
    b.mat = m;
    ring(.102f, .168f, .104f, .205f, 0, 0);
    m.color = rgb(238, 240, 244);
    b.mat = m;
    ring(.104f, .205f, .138f, .238f, 0, .006f);
    ring(.138f, .238f, .001f, .262f, .006f, .012f);
    m.color = rgb(22, 24, 30);
    b.mat = m;
    if (lod < 2) {
      const V3 a{-.075f, hy + .176f, .075f}, c{.075f, hy + .176f, .075f}, d{.052f, hy + .158f, .160f}, e{-.052f, hy + .158f, .160f};
      b.quad(e, d, c, a), b.quad(a, c, d, e);
      m.color = rgb(240, 200, 74);
      b.mat = m;
      b.box({0, hy + .205f, .112f}, {.034f, .032f, .012f});
    }
  } else {
    m.color = rgb(38, 42, 50);
    b.mat = m;
    ring(.114f, .045f, .124f, .15f, -.012f, -.004f);
    ring(.124f, .15f, .100f, .235f, -.004f, -.004f);
    ring(.100f, .235f, .001f, .272f, -.004f, -.004f);
    m.color = rgb(70, 214, 230);  // visera luminosa: es ficcion
    m.unlit = true, m.em = EM_ALWAYS;
    b.mat = m;
    b.box({0, hy + .130f, .108f}, {.150f, .042f, .030f});
  }
}
Model buildHuman(const HumanSpec& s, int lod) {
  Builder b;
  const int seg = lod == 0 ? 10 : lod == 1 ? 6 : 4, ls = lod == 0 ? 8 : lod == 1 ? 5 : 3;
  Mat skin;
  skin.color = s.skin;
  Mat face;
  face.tex = T_FACE;
  face.color = s.skin;
  Mat hair;
  hair.tex = T_CLOTH;
  hair.color = s.hair;
  Mat top;
  top.tex = T_CLOTH;
  top.color = s.top;
  Mat bot;
  bot.tex = T_CLOTH;
  bot.color = s.bottom;
  Mat shoe;
  shoe.color = s.shoes;
  Mat sole;
  sole.color = rgb(54, 52, 52);
  auto rings = [&](const std::vector<Ring>& R, int n, auto matOf, bool capTop, bool capBot) {
    auto P = [&](const Ring& r, int i) {
      float t = 2 * PI * i / n + PI / n;
      float c = cosf(t), q = sinf(t);
      auto sq = [&](float v) { return v * mix(1.f, .55f + .45f / fmaxf(fabsf(c), fabsf(q)), r.sq); };
      return r.c + V3{sq(c) * r.rx, 0, sq(q) * r.rz};
    };
    for (size_t k = 0; k + 1 < R.size(); ++k)
      for (int i = 0; i < n; ++i) {
        const Ring &r = R[k], &q = R[k + 1];
        b.mat = matOf((int)k, i);
        V3 p[4] = {P(r, i + 1), P(r, i), P(q, i), P(q, i + 1)};
        Skin w[4] = {{r.a, r.b, r.w}, {r.a, r.b, r.w}, {q.a, q.b, q.w}, {q.a, q.b, q.w}};
        float v0 = k * .35f, v1 = v0 + .35f;
        V2 t[4] = {{(i + 1.f) / n, v1}, {(float)i / n, v1}, {(float)i / n, v0}, {(i + 1.f) / n, v0}};
        b.skinnedQuad(p, w, t);
      }
    auto cap = [&](const Ring& r, bool up) {
      b.boneA = r.a;
      b.boneB = r.b;
      for (int i = 0; i < n; ++i) {
        if (up)
          b.tri(r.c, P(r, i + 1), P(r, i));
        else
          b.tri(r.c, P(r, i), P(r, i + 1));
      }
      b.boneA = b.boneB = 0;
    };
    if (capTop) {
      b.mat = matOf((int)R.size() - 2, 0);
      cap(R.back(), true);
    }
    if (capBot) {
      b.mat = matOf(0, 0);
      cap(R.front(), false);
    }
  };
  const float f = s.build;
  // Torso: cadera -> cuello.
  std::vector<Ring> T = {{{0, .90f, 0}, .150f * f, .098f * f, B_PELVIS, 0, 1, .4f},
                         {{0, .985f, 0}, .158f * f, .108f * f, B_PELVIS, 0, 1, .3f},
                         {{0, 1.07f, .004f}, .140f * f, .098f * f, B_PELVIS, B_SPINE, .5f, .3f},
                         {{0, 1.17f, .008f}, .142f * f, .100f * f, B_SPINE, B_CHEST, .6f, .3f},
                         {{0, 1.29f, .012f}, .162f * f, .114f * f, B_CHEST, 0, 1, .4f},
                         {{0, 1.39f, .004f}, .172f * f, .108f * f, B_CHEST, 0, 1, .5f},
                         {{0, 1.455f, -.008f}, .138f * f, .078f * f, B_CHEST, 0, 1, .2f},
                         {{0, 1.495f, -.006f}, .062f, .060f, B_CHEST, 0, 1, 0}};
  if (lod == 2) T = {T[0], T[2], T[5], T[7]};
  Mat band;  // uniforme: banda reflectante o chaleco, bien visible de lejos
  band.color = s.uniform == 2 ? rgb(70, 78, 88) : rgb(206, 232, 74);
  rings(T, seg, [&](int k, int) {
    if (s.uniform == 1 && (lod == 2 ? k == 1 : k == 3)) return band;
    if (s.uniform == 2 && (lod == 2 ? k == 1 : k >= 3 && k <= 5)) return band;
    return (lod == 2 ? k < 1 : k < 2) ? bot : top;
  }, true, true);
  if (lod < 2)
    rings(
        {{{0, 1.475f, -.004f}, .058f, .058f, B_CHEST, 0, 1, 0},
         {{0, 1.57f, .008f}, .054f, .056f, B_CHEST, B_HEAD, .4f, 0}},
        lod == 0 ? 8 : 5, [&](int, int) { return skin; }, false, false);
  // Cabeza: perfil con barbilla, pomulos, frente; la textura de la cara va en la parte frontal.
  {
    const float hy = 1.525f;
    struct H {
      float y, rx, rz, z;
    };
    std::vector<H> h = {{0, .034f, .036f, .040f},     {.028f, .054f, .064f, .026f}, {.075f, .069f, .083f, .012f},
                        {.125f, .076f, .093f, .006f}, {.175f, .077f, .096f, .000f}, {.215f, .067f, .083f, -.006f},
                        {.245f, .038f, .048f, -.010f}};
    if (lod == 1) h = {h[0], h[2], h[4], h[6]};
    if (lod == 2) h = {h[1], h[4], h[6]};
    int n = lod == 0 ? 12 : lod == 1 ? 8 : 5;
    auto P = [&](const H& q, float t, float k) { return V3{sinf(t) * q.rx * k, hy + q.y, q.z + cosf(t) * q.rz * k}; };
    b.boneA = B_HEAD;
    for (size_t k = 0; k + 1 < h.size(); ++k)
      for (int i = 0; i < n; ++i) {
        float t0 = 2 * PI * (i - .5f) / n, t1 = 2 * PI * (i + .5f) / n, tm = 2 * PI * i / n;
        if (tm > PI) tm -= 2 * PI;
        bool front = fabsf(tm) < 1.25f;
        float ym = h[k].y;
        auto U = [&](V3 p) { return V2{.5f + p.x / .162f, 1.f - (p.y - hy) / .235f}; };
        V3 a = P(h[k], t0, 1), c = P(h[k], t1, 1), d = P(h[k + 1], t1, 1), e = P(h[k + 1], t0, 1);
        b.mat = front && lod < 2 ? face : (front ? skin : hair);
        if (!front && ym < .07f) b.mat = skin;
        b.quad(a, c, d, e, U(a), U(c), U(d), U(e));
      }
    if (lod < 2) {
      b.mat = skin;
      V3 n0{0, hy + .125f, .096f};
      b.tri(n0 + V3{-.013f, -.036f, 0}, n0 + V3{.013f, -.036f, 0}, n0 + V3{0, -.032f, .024f});
      b.tri(n0 + V3{.013f, -.036f, 0}, n0, n0 + V3{0, -.032f, .024f});
      b.tri(n0, n0 + V3{-.013f, -.036f, 0}, n0 + V3{0, -.032f, .024f});
      if (lod == 0)
        for (float sx : {-1.f, 1.f}) b.box({sx * .078f, hy + .11f, -.002f}, {.014f, .05f, .03f});
    }
    if (s.uniform) headgear(b, s.uniform, lod, hy);
    // Pelo (o gorra): cascara algo mayor que el craneo, abierta por la cara.
    b.mat = s.cap ? top : hair;
    float grow = s.hairStyle == 2 ? 1.17f : 1.10f, lowY = s.cap ? .165f : s.hairStyle == 1 ? .02f : .085f;
    for (size_t k = 0; k + 1 < h.size() && s.uniform != 2; ++k) {
      if (h[k + 1].y <= lowY || (s.uniform && h[k + 1].y > .18f)) continue;
      for (int i = 0; i < n; ++i) {
        float tm = 2 * PI * i / n;
        if (tm > PI) tm -= 2 * PI;
        bool frontal = fabsf(tm) < 1.2f;
        if (frontal && h[k].y < .17f) continue;
        float t0 = 2 * PI * (i - .5f) / n, t1 = 2 * PI * (i + .5f) / n;
        V3 up{0, .012f, 0};
        b.quad(P(h[k], t0, grow), P(h[k], t1, grow), P(h[k + 1], t1, grow) + up, P(h[k + 1], t0, grow) + up);
      }
    }
    V3 tip{0, hy + .270f, -.012f};
    for (int i = 0; i < n && !s.uniform; ++i) {
      float t0 = 2 * PI * (i - .5f) / n, t1 = 2 * PI * (i + .5f) / n;
      V3 up{0, .012f, 0};
      b.tri(P(h.back(), t0, grow) + up, P(h.back(), t1, grow) + up, tip);
    }
    if (s.cap && lod < 2) {
      V3 a{-.07f, hy + .178f, .08f}, c{.07f, hy + .178f, .08f}, d{.055f, hy + .166f, .165f},
          e{-.055f, hy + .166f, .165f};
      b.quad(e, d, c, a);
      b.quad(a, c, d, e);
    }
    b.boneA = 0;
  }
  if (s.uniform && lod < 2) {  // cinturon, placa y hombreras
    Mat m;
    m.color = rgb(26, 26, 30);
    b.mat = m;
    b.boneA = B_PELVIS;
    for (int i = 0; i < 8; ++i) {
      const float a = 2 * PI * i / 8, c = 2 * PI * (i + 1) / 8, rx = .166f * f, rz = .116f * f;
      const V3 p{cosf(a) * rx, .965f, sinf(a) * rz}, q{cosf(c) * rx, .965f, sinf(c) * rz}, u{0, .05f, 0};
      b.quad(q, p, p + u, q + u);
    }
    if (lod == 0) b.box({.15f * f, .93f, .03f}, {.05f, .11f, .08f}), b.box({-.15f * f, .93f, -.02f}, {.05f, .09f, .10f});
    b.boneA = B_CHEST;
    m.color = s.uniform == 2 ? rgb(60, 196, 210) : rgb(240, 200, 74);
    b.mat = m;
    if (s.uniform == 1) b.box({.075f, 1.375f, .116f}, {.045f, .055f, .02f});
    else b.box({0, 1.34f, .128f}, {.20f, .035f, .02f});
    m.color = s.uniform == 2 ? rgb(60, 66, 74) : rgb(224, 228, 236);
    b.mat = m;
    for (float sx : {-1.f, 1.f}) b.box({sx * .155f, 1.478f, -.01f}, {.085f, .022f, .07f});
    b.boneA = 0;
  }
  for (int side = 0; side < 2; ++side) {
    float x = side ? -1.f : 1.f;
    uint8_t AR = side ? B_ARM_R : B_ARM_L, FO = side ? B_FORE_R : B_FORE_L, HA = side ? B_HAND_R : B_HAND_L,
            TH = side ? B_THIGH_R : B_THIGH_L, SH = side ? B_SHIN_R : B_SHIN_L, FT = side ? B_FOOT_R : B_FOOT_L;
    auto pt = [&](V3 p) { return V3{p.x * x, p.y, p.z}; };
    float g = sqrtf(f);
    // Los anillos van de abajo arriba para mantener el mismo sentido de giro.
    std::vector<Ring> A = {{pt({.226f, .905f, .012f}), .025f, .029f, HA, FO, .5f, 0},
                           {pt({.220f, 1.04f, -.004f}), .036f * g, .037f * g, FO, 0, 1, 0},
                           {pt({.214f, 1.155f, -.016f}), .038f * g, .040f * g, FO, AR, .5f, 0},
                           {pt({.206f, 1.20f, -.014f}), .045f * g, .047f * g, AR, 0, 1, 0},
                           {pt({.196f, 1.34f, -.010f}), .053f * g, .056f * g, AR, 0, 1, 0},
                           {pt({.178f, 1.43f, -.010f}), .054f * g, .060f * g, AR, B_CHEST, .7f, 0},
                           {pt({.142f, 1.476f, -.010f}), .034f, .044f, B_CHEST, 0, 1, 0}};
    if (lod == 2) A = {A[0], A[2], A[5], A[6]};
    int sleeve = lod == 2 ? 1 : 3;
    rings(A, ls, [&](int k, int) { return s.longSleeve || k >= sleeve ? top : skin; }, true, true);
    std::vector<Ring> L = {{pt({.102f, .075f, -.018f}), .040f, .048f, FT, SH, .5f, 0},
                           {pt({.102f, .22f, -.010f}), .048f * g, .054f * g, SH, 0, 1, 0},
                           {pt({.101f, .38f, -.012f}), .058f * g, .064f * g, SH, 0, 1, 0},
                           {pt({.100f, .505f, .004f}), .058f * g, .062f * g, SH, TH, .5f, 0},
                           {pt({.098f, .66f, .004f}), .070f * g, .076f * g, TH, 0, 1, 0},
                           {pt({.092f, .82f, 0}), .083f * g, .090f * g, TH, 0, 1, 0},
                           {pt({.080f, .935f, 0}), .080f * g, .092f * g, TH, B_PELVIS, .45f, 0}};
    if (lod == 2) L = {L[0], L[3], L[6]};
    rings(L, ls, [&](int, int) { return bot; }, false, false);
    // Mano con pulgar y zapato con suela.
    b.boneA = HA;
    b.mat = skin;
    if (lod < 2) {
      b.box(pt({.227f, .872f, .016f}), {.030f, .085f, .068f});
      b.box(pt({.226f, .812f, .022f}), {.024f, .06f, .058f});
      if (lod == 0) b.box(pt({.222f, .868f, .058f}), {.022f, .055f, .022f});
    } else
      b.box(pt({.226f, .85f, .02f}), {.03f, .13f, .06f});
    b.boneA = FT;
    b.mat = shoe;
    V3 c = pt({.103f, 0, 0});
    auto q = [&](float dx, float y, float z) { return c + V3{dx, y, z}; };
    if (lod < 2) {
      const float zz[4] = {-.095f, -.03f, .075f, .165f}, hh[4] = {.085f, .098f, .070f, .030f},
                  ww[4] = {.036f, .043f, .049f, .034f};
      for (int k = 0; k < 3; ++k) {
        b.mat = shoe;
        b.quad(q(-ww[k], hh[k], zz[k]), q(-ww[k + 1], hh[k + 1], zz[k + 1]), q(ww[k + 1], hh[k + 1], zz[k + 1]),
               q(ww[k], hh[k], zz[k]));
        b.quad(q(ww[k], .02f, zz[k]), q(ww[k], hh[k], zz[k]), q(ww[k + 1], hh[k + 1], zz[k + 1]),
               q(ww[k + 1], .02f, zz[k + 1]));
        b.quad(q(-ww[k], hh[k], zz[k]), q(-ww[k], .02f, zz[k]), q(-ww[k + 1], .02f, zz[k + 1]),
               q(-ww[k + 1], hh[k + 1], zz[k + 1]));
        b.mat = sole;
        b.quad(q(ww[k], 0, zz[k]), q(ww[k], .02f, zz[k]), q(ww[k + 1], .02f, zz[k + 1]), q(ww[k + 1], 0, zz[k + 1]));
        b.quad(q(-ww[k], .02f, zz[k]), q(-ww[k], 0, zz[k]), q(-ww[k + 1], 0, zz[k + 1]),
               q(-ww[k + 1], .02f, zz[k + 1]));
      }
      b.mat = shoe;
      b.quad(q(ww[3], 0, zz[3]), q(ww[3], hh[3], zz[3]), q(-ww[3], hh[3], zz[3]), q(-ww[3], 0, zz[3]));
      b.quad(q(-ww[0], 0, zz[0]), q(-ww[0], hh[0], zz[0]), q(ww[0], hh[0], zz[0]), q(ww[0], 0, zz[0]));
    } else
      b.box(q(0, .04f, .03f), {.08f, .08f, .25f});
    b.boneA = 0;
  }
  return b.finish(62);
}
void skinPart(const Part& src, const Pose& p, Vtx* d) {
  for (size_t i = 0; i < src.v.size(); ++i) {
    const Vtx& v = src.v[i];
    const Skin s = src.skin.empty() ? Skin{} : src.skin[i];
    const M4& A = p.bone[s.a];
    V3 q = A.point(v.p), n = A.dir(v.n);
    if (s.w < .999f) {
      const M4& B = p.bone[s.b];
      q = lerp(B.point(v.p), q, s.w);
      n = norm(lerp(B.dir(v.n), n, s.w));
    }
    d[i] = {q, n, v.uv};
  }
}
}  // namespace gp4
