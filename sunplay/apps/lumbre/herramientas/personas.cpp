// Personas y entidades de LUMBRE: anillos con pesos sobre 16 huesos y una cabeza aparte con cara movil.
#include "modelos.h"
#include "gp4/mesh.h"
namespace lb {
const PersonSpec kPerson[W_COUNT] = {
    //  piel                pelo               prenda              debajo             abajo               calzado            ancho barriga hombro
    {rgb(236, 192, 160), rgb(58, 38, 30), rgb(204, 146, 40), rgb(70, 80, 92), rgb(56, 68, 92), rgb(70, 50, 38), .92f, 0, .94f, Coat::Parka, Hair::Bob, Hat::None, 0, 0, 0, .94f, .9f, .2f, true},
    {rgb(232, 180, 154), rgb(150, 146, 146), rgb(112, 58, 60), rgb(210, 204, 190), rgb(66, 58, 66), rgb(46, 40, 40), 1.18f, .5f, .98f, Coat::Apron, Hair::Bun, Hat::None, 0, 0, 0, 1.06f, 1.0f, .8f, true},
    {rgb(218, 172, 146), rgb(206, 204, 200), rgb(74, 70, 66), rgb(150, 140, 122), rgb(84, 74, 62), rgb(44, 38, 34), .94f, .1f, .92f, Coat::Jacket, Hair::Short, Hat::Beret, 0, 1, 0, .98f, 1.25f, 1.0f, false},
    {rgb(228, 178, 146), rgb(50, 40, 34), rgb(44, 62, 96), rgb(150, 170, 196), rgb(34, 42, 62), rgb(30, 28, 30), 1.12f, .6f, 1.06f, Coat::Uniform, Hair::Short, Hat::Peaked, 0, 1, 0, 1.10f, 1.1f, .5f, false},
    {rgb(222, 172, 138), rgb(110, 66, 36), rgb(62, 86, 54), rgb(156, 60, 48), rgb(92, 84, 66), rgb(66, 48, 34), 1.06f, 0, 1.12f, Coat::Vest, Hair::Messy, Hat::Brim, 2, 1, 0, 1.08f, 1.05f, .3f, false},
    {rgb(238, 196, 170), rgb(150, 98, 54), rgb(118, 52, 84), rgb(222, 214, 204), rgb(48, 44, 56), rgb(34, 30, 34), .95f, .1f, .96f, Coat::Jacket, Hair::Short, Hat::None, 0, 0, 1, .96f, .95f, .5f, true},
    {rgb(240, 200, 170), rgb(74, 50, 36), rgb(222, 184, 58), rgb(200, 200, 200), rgb(74, 84, 110), rgb(150, 60, 50), .82f, 0, .82f, Coat::Sweater, Hair::Messy, Hat::None, 0, 0, 0, .90f, .75f, 0, false},
    {rgb(226, 180, 156), rgb(226, 224, 220), rgb(50, 48, 54), rgb(90, 86, 92), rgb(44, 42, 48), rgb(34, 30, 30), 1.02f, .2f, .90f, Coat::Dress, Hair::Bun, Hat::None, 0, 0, 0, .98f, 1.1f, 1.0f, true},
    {rgb(230, 184, 156), rgb(96, 60, 40), rgb(86, 116, 116), rgb(200, 190, 176), rgb(92, 72, 78), rgb(60, 46, 42), 1.00f, .2f, .94f, Coat::Dress, Hair::Bob, Hat::None, 0, 0, 1, 1.0f, .95f, .6f, true},
    {rgb(208, 156, 124), rgb(130, 124, 118), rgb(108, 92, 66), rgb(120, 60, 48), rgb(66, 70, 76), rgb(70, 60, 46), 1.14f, .5f, 1.04f, Coat::Vest, Hair::Bald, Hat::Beret, 1, 0, 0, 1.12f, 1.2f, .8f, false},
    {rgb(214, 164, 132), rgb(84, 74, 66), rgb(56, 74, 92), rgb(170, 166, 156), rgb(70, 72, 60), rgb(48, 58, 50), .98f, .1f, 1.02f, Coat::Sweater, Hair::Short, Hat::Wool, 1, 1, 0, 1.04f, 1.1f, .6f, false},
    {rgb(238, 194, 166), rgb(30, 26, 28), rgb(150, 54, 52), rgb(60, 60, 66), rgb(40, 42, 56), rgb(70, 40, 36), .94f, 0, .94f, Coat::Jacket, Hair::Long, Hat::None, 0, 0, 0, .95f, .9f, .2f, true},
    {rgb(242, 202, 174), rgb(58, 38, 30), rgb(178, 70, 62), rgb(210, 206, 200), rgb(76, 84, 104), rgb(60, 44, 40), .78f, 0, .78f, Coat::Sweater, Hair::Bob, Hat::None, 0, 0, 0, .88f, .7f, 0, true}};
namespace {
struct Ring { V3 c; float rx, rz; uint8_t a, b; float w, sq = 0; };
struct Maker {
  Builder b;
  Mat mat(LTex t, uint16_t c, bool two = false) { Mat m; m.tex = t, m.color = c, m.twoSided = two; return m; }
  static V3 at(const Ring& r, float t) {
    const float c = cosf(t), q = sinf(t), k = mix(1.f, .55f + .45f / fmaxf(fabsf(c), fabsf(q)), r.sq);
    return r.c + V3{c * r.rx * k, 0, q * r.rz * k};
  }
  // `f(anillo, columna)` elige material; `arc`: parte del contorno (1 = cerrado), centrada atras
  template <class F> void rings(const std::vector<Ring>& R, int n, F f, bool top = false, bool bottom = false, float vk = .35f, float un = 1) {
    for (size_t k = 0; k + 1 < R.size(); ++k)
      for (int i = 0; i < n; ++i) {
        const Ring &r = R[k], &q = R[k + 1];
        const float t0 = 2 * PI * i / n + PI / n, t1 = 2 * PI * (i + 1) / n + PI / n;
        const bool up = q.c.y > r.c.y;
        b.mat = f((int)k, i);
        if (b.mat.alpha == 0) continue;
        V3 p[4] = {at(r, t1), at(r, t0), at(q, t0), at(q, t1)};
        Skin s[4] = {{r.a, r.b, r.w}, {r.a, r.b, r.w}, {q.a, q.b, q.w}, {q.a, q.b, q.w}};
        const float v0 = (float)k * vk, v1 = v0 + vk;
        V2 t[4] = {{(i + 1.f) / n * un, v1}, {(float)i / n * un, v1}, {(float)i / n * un, v0}, {(i + 1.f) / n * un, v0}};
        if (!up) std::swap(p[0], p[1]), std::swap(p[2], p[3]), std::swap(s[0], s[1]), std::swap(s[2], s[3]), std::swap(t[0], t[1]), std::swap(t[2], t[3]);
        b.skinnedQuad(p, s, t);
      }
    auto cap = [&](const Ring& r, bool upwards, int k) {
      b.mat = f(k, 0), b.boneA = r.a, b.boneB = r.b;
      if (b.mat.alpha) for (int i = 0; i < n; ++i) { const V3 p = at(r, 2 * PI * i / n + PI / n), q = at(r, 2 * PI * (i + 1) / n + PI / n); if (upwards) b.tri(r.c, q, p); else b.tri(r.c, p, q); }
      b.boneA = b.boneB = 0;
    };
    const bool up = R.back().c.y > R[0].c.y;
    if (top) cap(R.back(), up, (int)R.size() - 2);
    if (bottom) cap(R.front(), !up, 0);
  }
  void box(V3 c, V3 s, uint8_t bone, const Mat& m, unsigned skip = 0) { b.mat = m, b.boneA = bone, b.box(c, s, 0, skip), b.boneA = 0; }
};
// Perfil del craneo: altura desde la barbilla, semianchos y adelanto
struct Slice { float y, rx, rz, z; };
const Slice kSkull[8] = {{-.004f, .030f, .034f, .034f}, {.022f, .050f, .058f, .024f}, {.062f, .064f, .078f, .012f}, {.110f, .073f, .090f, .004f}, {.155f, .076f, .096f, -.002f}, {.195f, .070f, .090f, -.008f}, {.226f, .050f, .064f, -.012f}, {.242f, .018f, .022f, -.014f}};
constexpr float kChin = 1.522f;
Slice skull(float y) {
  for (int i = 0; i < 7; ++i) if (y <= kSkull[i + 1].y || i == 6) { const float t = clampf((y - kSkull[i].y) / (kSkull[i + 1].y - kSkull[i].y), 0, 1), k = smooth(0, 1, t) * .4f + t * .6f; const Slice &a = kSkull[i], &b = kSkull[i + 1]; return {y, mix(a.rx, b.rx, k), mix(a.rz, b.rz, k), mix(a.z, b.z, k)}; }
  return kSkull[7];
}
// Pelo: cascara sobre el craneo. `low(angulo)`: hasta donde baja en cada direccion (0 = cara, PI = nuca)
template <class L> void hairShell(Maker& k, const PersonSpec& s, uint8_t bone, float grow, int n, int rows, L low, LTex tex = L_HAIR) {
  k.b.mat = k.mat(tex, s.hair), k.b.boneA = bone;
  auto P = [&](float t, float y) {
    const Slice q = skull(y);
    const float top = smooth(.17f, .24f, y);
    return V3{sinf(t) * (q.rx + grow), kChin + y + grow * top * 1.1f, q.z + cosf(t) * (q.rz + grow)};
  };
  for (int i = 0; i < n; ++i) {
    const float t0 = 2 * PI * i / n - PI, t1 = 2 * PI * (i + 1) / n - PI, l0 = low(fabsf(t0)), l1 = low(fabsf(t1));
    for (int j = 0; j < rows; ++j) {
      const float a = (float)j / rows, c = (float)(j + 1) / rows;
      const float y00 = mix(l0, .242f, a), y01 = mix(l1, .242f, a), y10 = mix(l0, .242f, c), y11 = mix(l1, .242f, c);
      k.b.quad(P(t0, y00), P(t1, y01), P(t1, y11), P(t0, y10), {(float)i / n * 2, 1 - a}, {(float)(i + 1) / n * 2, 1 - a}, {(float)(i + 1) / n * 2, 1 - c}, {(float)i / n * 2, 1 - c});
      if (j == 0) k.b.quad(P(t1, y01), P(t0, y00), P(t0, y00) * 1.f + V3{-sinf(t0) * grow * 1.3f, .004f, -cosf(t0) * grow * 1.3f}, P(t1, y01) + V3{-sinf(t1) * grow * 1.3f, .004f, -cosf(t1) * grow * 1.3f}, {0, 0}, {.1f, 0}, {.1f, .05f}, {0, .05f});
    }
  }
  k.b.boneA = 0;
}
void hairAndHat(Maker& k, const PersonSpec& s, uint8_t bone, int lod) {
  const int n = lod == 0 ? 14 : lod == 1 ? 8 : 6, rows = lod == 0 ? 4 : 2;
  auto front = [](float a, float face, float side, float back) { return a < .95f ? face : a < 1.75f ? mix(face, side, smooth(.95f, 1.3f, a)) : mix(side, back, smooth(1.75f, 2.3f, a)); };
  switch (s.style) {
    case Hair::Short: hairShell(k, s, bone, .010f, n, rows, [&](float a) { return front(a, .188f, .115f, .050f); }); break;
    case Hair::Messy: hairShell(k, s, bone, .017f, n, rows, [&](float a) { return front(a, .176f + .014f * sinf(a * 9), .100f, .040f); }); break;
    case Hair::Bob: hairShell(k, s, bone, .018f, n, rows + 1, [&](float a) { return front(a, .184f - .012f * a, .030f, .006f); }); break;
    case Hair::Bun: hairShell(k, s, bone, .010f, n, rows, [&](float a) { return front(a, .196f, .120f, .060f); }); if (lod < 2) k.box({0, kChin + .19f, -.118f}, {.074f, .070f, .060f}, bone, k.mat(L_HAIR, s.hair)); break;
    case Hair::Bald: hairShell(k, s, bone, .006f, n, 2, [&](float a) { return a < 1.3f ? .238f : .075f; }); break;
    case Hair::Long: hairShell(k, s, bone, .017f, n, rows + 1, [&](float a) { return front(a, .186f, .0f, -.075f); }); break;
  }
  auto disc = [&](float r0, float y0, float r1, float y1, float z, const Mat& m, float tilt = 0) {
    k.b.mat = m, k.b.boneA = bone;
    for (int i = 0; i < n; ++i) {
      auto P = [&](float t, float r, float y) { return V3{sinf(t) * r * .86f, kChin + y + tilt * sinf(t) * r, z + cosf(t) * r}; };
      const float t0 = 2 * PI * i / n, t1 = 2 * PI * (i + 1) / n;
      k.b.quad(P(t0, r0, y0), P(t1, r0, y0), P(t1, r1, y1), P(t0, r1, y1), {(float)i / n, 1}, {(i + 1.f) / n, 1}, {(i + 1.f) / n, 0}, {(float)i / n, 0});
    }
    k.b.boneA = 0;
  };
  if (s.hat == Hat::Beret) { const Mat m = k.mat(L_CLOTH, rgb(34, 34, 40), true); disc(.108f, .186f, .150f, .214f, -.012f, m, .12f), disc(.150f, .214f, .100f, .250f, -.014f, m, .12f), disc(.100f, .250f, .003f, .258f, -.014f, m, .12f); }
  if (s.hat == Hat::Wool) { const Mat m = k.mat(L_KNIT, rgb(150, 60, 44), true); disc(.112f, .172f, .114f, .206f, -.006f, m), disc(.108f, .206f, .088f, .254f, -.008f, m), disc(.088f, .254f, .004f, .272f, -.008f, m); }
  if (s.hat == Hat::Peaked) {
    const Mat m = k.mat(L_CLOTH, rgb(38, 52, 84), true), v = k.mat(L_NONE, rgb(20, 20, 26), true);
    disc(.108f, .176f, .110f, .208f, -.004f, k.mat(L_NONE, rgb(26, 32, 50), true)), disc(.110f, .208f, .142f, .236f, 0, m), disc(.142f, .236f, .004f, .254f, .004f, m);
    if (lod < 2) { k.b.mat = v, k.b.boneA = bone; const V3 a{-.074f, kChin + .180f, .066f}, c{.074f, kChin + .180f, .066f}, d{.050f, kChin + .164f, .152f}, e{-.050f, kChin + .164f, .152f}; k.b.quad(e, d, c, a), k.b.boneA = 0; k.box({0, kChin + .212f, .114f}, {.026f, .026f, .010f}, bone, k.mat(L_NONE, rgb(214, 176, 70))); }
  }
  if (s.hat == Hat::Brim) { const Mat m = k.mat(L_CLOTH, rgb(96, 84, 58), true); disc(.196f, .176f, .108f, .186f, -.004f, m), disc(.108f, .186f, .100f, .250f, -.004f, m), disc(.100f, .250f, .004f, .262f, -.004f, m), disc(.1095f, .186f, .1085f, .204f, -.004f, k.mat(L_NONE, rgb(48, 40, 32), true)); }
}
void beardSimple(Maker& k, const PersonSpec& s, uint8_t bone) {
  if (s.beard) k.box({0, kChin + .030f, .072f}, {.082f, .072f, .058f}, bone, k.mat(L_HAIR, s.hair));
  if (s.moustache) k.box({0, kChin + .072f, .102f}, {.062f, .016f, .016f}, bone, k.mat(L_HAIR, s.hair));
}
}  // namespace

// ---- Cabeza de primer plano --------------------------------------------------------------------
Model personHead(const PersonSpec& s) {
  Maker k;
  const Mat face = k.mat(L_FACE, s.skin);
  static const float T[17] = {-180, -140, -108, -80, -58, -40, -25, -12, 0, 12, 25, 40, 58, 80, 108, 140, 180};
  static const float Y[15] = {-.004f, .016f, .034f, .0495f, .056f, .056f, .0635f, .080f, .098f, .116f, .132f, .150f, .176f, .212f, .242f};
  constexpr int NT = 17, NY = 15, MOUTH = 4;   // filas 4 y 5: la misma altura, labio de abajo y de arriba
  struct P { V3 p; Skin s; V2 uv; } g[NY][NT];
  for (int j = 0; j < NY; ++j)
    for (int i = 0; i < NT; ++i) {
      const float a = T[i] * PI / 180, y = Y[j], fa = fabsf(T[i]);
      const Slice q = skull(y);
      float r = 1, z = 0, x = 0, dy = 0;
      const float jaw = 1 + (s.jaw - 1) * smooth(.12f, .02f, y);
      if (fa < 90) {                                             // relieve de la cara
        const float n0 = expf(-(T[i] * T[i]) / 180.f);
        z += .004f * expf(-(y - .014f) * (y - .014f) / .0002f) * expf(-T[i] * T[i] / 500.f);                      // menton
        z += s.nose * n0 * (y > .076f && y < .150f ? .024f * smooth(.150f, .088f, y) * (y < .084f ? .55f : 1) : 0);  // nariz
        z += .0045f * expf(-(y - .058f) * (y - .058f) / .00012f) * expf(-T[i] * T[i] / 420.f);                    // labios
        z -= .0065f * expf(-(y - .124f) * (y - .124f) / .00016f) * expf(-(fa - 27) * (fa - 27) / 150.f);           // cuencas
        z += .0040f * expf(-(y - .148f) * (y - .148f) / .00012f) * smooth(60, 20, fa);                             // cejas
        z += .0045f * expf(-(y - .100f) * (y - .100f) / .0004f) * expf(-(fa - 46) * (fa - 46) / 260.f);            // pomulos
        z -= s.age * .004f * expf(-(y - .066f) * (y - .066f) / .0006f) * expf(-(fa - 42) * (fa - 42) / 160.f);     // mejilla hundida
        if (s.nose > 0 && fa > 8 && fa < 16 && y > .078f && y < .090f) x += (T[i] > 0 ? 1.f : -1.f) * .003f;
        if (j == 0) dy -= .002f;
      }
      P& o = g[j][i];
      o.p = {sinf(a) * q.rx * r * jaw + x, kChin + y + dy, q.z + cosf(a) * q.rz * r + z};
      o.uv = {.5f + T[i] / 180.f * .62f, 1 - y / .242f + (j == MOUTH && fa < 24 ? .004f : 0)};   // distinta de la fila de arriba: si no, se soldarian los labios
      // Pesos: la mandibula gobierna de los labios hacia abajo y se pierde hacia las orejas
      const float side = smooth(95, 45, fa);
      if (j <= MOUTH) { const float w = (j == 0 ? .75f : 1.f) * side; o.s = {(uint8_t)(j >= 3 && fa < 20 ? H_LIPL : H_JAW), H_SKULL, w}; }
      if ((j == MOUTH || j == MOUTH + 1) && fa > 24) { o.s = {(uint8_t)(T[i] > 0 ? H_CORNL : H_CORNR), H_SKULL, side}; continue; }
      if (j <= MOUTH) continue;
      if (j <= 6 && fa < 42) o.s = {(uint8_t)(fa < 20 ? H_LIPU : T[i] > 0 ? H_CORNL : H_CORNR), H_SKULL, j == 5 ? 1.f : .6f};
      else if (j >= 11 && j <= 12 && fa > 4 && fa < 60) o.s = {(uint8_t)(T[i] > 0 ? H_BROWL : H_BROWR), H_SKULL, j == 11 ? .5f : .25f};
      else o.s = {H_SKULL, H_SKULL, 1};
    }
  const Mat lip = k.mat(L_FACE, s.female ? rgb(206, 128, 116) : rgb(192, 144, 124));
  for (int j = 0; j + 1 < NY; ++j)
    for (int i = 0; i + 1 < NT; ++i) {
      const P &a = g[j][i], &b = g[j][i + 1], &c = g[j + 1][i + 1], &d = g[j + 1][i];
      const float fa = fabsf(T[i] + T[i + 1]) / 2;
      if (j == MOUTH) continue;                                                // la boca: hueco entre los labios
      k.b.mat = (j == MOUTH - 1 || j == MOUTH + 1) && fa < 20 ? lip : face;
      const V3 p[4] = {a.p, b.p, c.p, d.p};
      const Skin w[4] = {a.s, b.s, c.s, d.s};
      const V2 t[4] = {a.uv, b.uv, c.uv, d.uv};
      k.b.skinnedQuad(p, w, t);
    }
  k.b.boneA = H_JAW;
  k.b.mat = face;
  for (int i = 0; i + 1 < NT; ++i) k.b.tri({0, kChin - .008f, .02f}, g[0][i + 1].p, g[0][i].p, {.5f, .95f}, {.5f, .95f}, {.5f, .95f});
  // Dentro de la boca
  const float mz = g[MOUTH][8].p.z;
  k.b.mat = k.mat(L_NONE, rgb(44, 14, 16)), k.b.boneA = H_SKULL;
  k.b.quad({-.021f, kChin + .034f, mz - .019f}, {.021f, kChin + .034f, mz - .019f}, {.021f, kChin + .064f, mz - .013f}, {-.021f, kChin + .064f, mz - .013f});
  k.b.mat = k.mat(L_NONE, rgb(224, 216, 200));
  k.b.quad({-.017f, kChin + .0545f, mz - .009f}, {.017f, kChin + .0545f, mz - .009f}, {.017f, kChin + .062f, mz - .009f}, {-.017f, kChin + .062f, mz - .009f});
  // Ojos: almendra blanca, iris que se mueve y parpado que baja
  for (int e = 0; e < 2; ++e) {
    const float sx = e ? -1.f : 1.f, cx = sx * .0305f, cy = kChin + .1255f;
    auto front = [&](float x, float y, float off) {   // sobre la piel de verdad, con su relieve
      const float v = y - kChin;
      int j = 0;
      while (j + 2 < NY && Y[j + 1] < v) ++j;
      const float t = clampf((v - Y[j]) / fmaxf(Y[j + 1] - Y[j], 1e-5f), 0, 1);
      for (int i = 0; i + 1 < NT; ++i) {
        const V3 a = lerp(g[j][i].p, g[j + 1][i].p, t), b = lerp(g[j][i + 1].p, g[j + 1][i + 1].p, t);
        if (a.z > 0 && b.z > 0 && x >= a.x && x <= b.x) return V3{x, y, mix(a.z, b.z, (x - a.x) / fmaxf(b.x - a.x, 1e-5f)) + off};
      }
      return V3{x, y, .08f + off};
    };
    constexpr float W = .0172f, Hh = .0092f;
    auto fan = [&](const Mat& m, uint8_t bone, float w, float h, float off, float ox = 0, bool iris = false) {
      k.b.mat = m, k.b.boneA = bone;
      const int n = 8;
      for (int i = 0; i < n; ++i) {
        const float t0 = 2 * PI * i / n, t1 = 2 * PI * (i + 1) / n;
        auto Q = [&](float t) { const float c = cosf(t), q = sinf(t); return V2{c * w, (iris ? q : q * (1 - .35f * c * c)) * h}; };
        const V2 a = Q(t0), b = Q(t1);
        auto U = [&](V2 v) { return V2{.5f + v.u / w * .24f, .5f - v.v / h * .24f}; };
        k.b.tri(front(cx + ox, cy, off), front(cx + ox + a.u, cy + a.v, off), front(cx + ox + b.u, cy + b.v, off), {.5f, .5f}, U(a), U(b));
      }
    };
    fan(k.mat(L_NONE, rgb(214, 206, 198)), H_SKULL, W, Hh, .0010f);
    fan(k.mat(L_EYE, 0xFFFF), (uint8_t)(H_EYEL + e), .0076f, .0080f, .0018f, 0, true);
    // Parpado: en reposo cubre el ojo entero; el hueso lo recoge hacia arriba
    fan(k.mat(L_FACE, s.skin), (uint8_t)(H_LIDL + e), W * 1.10f, Hh * 1.16f, .0030f);
    k.b.mat = k.mat(L_NONE, s.female ? rgb(24, 18, 20) : rgb(70, 52, 46)), k.b.boneA = H_SKULL;   // pestanas
    k.b.quad(front(cx - W, cy + .0052f, .0036f), front(cx + W, cy + .0052f, .0036f), front(cx + W * .5f, cy + Hh + .0020f, .0036f), front(cx - W * .5f, cy + Hh + .0020f, .0036f));
    k.b.mat = k.mat(L_HAIR, s.hair), k.b.boneA = (uint8_t)(H_BROWL + e);                          // cejas
    const float bw = .018f, th = s.female ? .0040f : .0058f, by = cy + .0222f;
    const float in = -.0008f, out = -.0026f;                                                       // el arco cae hacia la sien
    k.b.quad(front(cx - bw, by - th + (sx > 0 ? in : out), .0042f), front(cx + bw, by - th + (sx > 0 ? out : in), .0042f), front(cx + bw, by + (sx > 0 ? out : in) - .001f, .0042f), front(cx - bw, by + (sx > 0 ? in : out) - .001f, .0042f));
  }
  k.b.boneA = 0;
  for (float sx : {-1.f, 1.f}) k.box({sx * .076f, kChin + .112f, -.006f}, {.012f, .052f, .030f}, H_SKULL, face);   // orejas
  if (s.beard) {                                                                  // barba: cascara sobre la mandibula
    k.b.mat = k.mat(L_HAIR, s.hair);
    for (int j = 0; j < 3; ++j) for (int i = 3; i < 13; ++i) {
      auto Q = [&](const P& q) { return q.p + V3{q.p.x * .06f, -.004f * s.beard, .003f + .004f * s.beard}; };
      if (j == 2 && fabsf(T[i] + T[i + 1]) / 2 < 20) continue;
      const P &a = g[j][i], &b = g[j][i + 1], &c = g[j + 1][i + 1], &d = g[j + 1][i];
      const V3 p[4] = {Q(a), Q(b), Q(c), Q(d)}; const Skin w[4] = {a.s, b.s, c.s, d.s}; const V2 t[4] = {{T[i] / 60, 1.f - j * .3f}, {T[i + 1] / 60, 1.f - j * .3f}, {T[i + 1] / 60, .7f - j * .3f}, {T[i] / 60, .7f - j * .3f}};
      k.b.skinnedQuad(p, w, t);
    }
  }
  if (s.moustache) k.box({0, kChin + .0735f, mz + .003f}, {.050f, .012f, .012f}, H_LIPU, k.mat(L_HAIR, s.hair));
  if (s.glasses) {
    const Mat m = k.mat(L_NONE, rgb(40, 34, 36));
    for (float sx : {-1.f, 1.f}) for (int i = 0; i < 4; ++i) { const V3 c{sx * .031f, kChin + .125f, .101f}; if (i < 2) k.box(c + V3{0, i ? .0135f : -.0135f, 0}, {.036f, .0028f, .003f}, H_SKULL, m); else k.box(c + V3{(i == 2 ? .018f : -.018f), 0, -.002f}, {.0028f, .027f, .003f}, H_SKULL, m); }
    k.box({0, kChin + .131f, .104f}, {.020f, .003f, .003f}, H_SKULL, m);
  }
  hairAndHat(k, s, H_SKULL, 0);
  return k.b.finish(50);
}

// ---- Cuerpo ----------------------------------------------------------------------------------------
Model personBody(const PersonSpec& s, int lod) {
  Maker k;
  const int seg = lod == 0 ? 12 : lod == 1 ? 7 : 5, ls = lod == 0 ? 8 : lod == 1 ? 5 : 4;
  const LTex cloth = s.coat == Coat::Sweater ? L_KNIT : L_CLOTH;
  const Mat skin = k.mat(L_FACE, s.skin), top = k.mat(cloth, s.top), under = k.mat(L_CLOTH, s.under), bot = k.mat(L_CLOTH, s.bottom), shoe = k.mat(L_NONE, s.shoe), dark = k.mat(L_NONE, rgb(34, 30, 30));
  const float f = s.girth, B = s.belly * .05f, sh = s.shoulder;
  const bool longCoat = s.coat == Coat::Parka || s.coat == Coat::LongCoat, dress = s.coat == Coat::Dress;
  // Tronco, de la cadera al cuello
  std::vector<Ring> T = {{{0, .885f, 0}, .138f * f, .100f * f, B_PELVIS, 0, 1, .4f},
                         {{0, .965f, .002f}, .160f * f, .112f * f, B_PELVIS, 0, 1, .3f},
                         {{0, 1.040f, .006f + B}, .150f * f, .108f * f + B, B_PELVIS, B_SPINE, .5f, .3f},
                         {{0, 1.120f, .008f + B}, .142f * f, .102f * f + B, B_SPINE, B_PELVIS, .8f, .3f},
                         {{0, 1.200f, .010f + B * .6f}, .146f * f, .104f * f + B * .6f, B_SPINE, B_CHEST, .6f, .3f},
                         {{0, 1.290f, .014f}, .163f * f, (s.female ? .124f : .114f) * f, B_CHEST, 0, 1, .4f},
                         {{0, 1.375f, .006f}, .172f * sh, .108f * f, B_CHEST, 0, 1, .5f},
                         {{0, 1.440f, -.004f}, .150f * sh, .088f * f, B_CHEST, 0, 1, .3f},
                         {{0, 1.478f, -.006f}, .088f, .070f, B_CHEST, 0, 1, .1f},
                         {{0, 1.500f, -.004f}, .060f, .058f, B_CHEST, 0, 1, 0}};
  if (lod == 1) T = {T[0], T[2], T[4], T[6], T[7], T[9]};
  if (lod == 2) T = {T[0], T[2], T[6], T[9]};
  k.rings(T, seg, [&](int r, int i) {
    const float y = T[(size_t)r].c.y, a = 2 * PI * (i + 1) / seg;       // a: 90 grados = delante
    const bool front = sinf(a) > .80f;
    if (y < .95f && !dress) return bot;
    if ((s.coat == Coat::Jacket || s.coat == Coat::Vest || s.coat == Coat::Uniform) && front && y > (s.coat == Coat::Vest ? 1.0f : 1.25f) && lod < 2) return under;
    if (s.coat == Coat::Vest && y < 1.42f) return top;
    return top;
  }, true, true, .22f, 3);
  // Faldon de abrigo, vestido o delantal: sigue a los muslos
  auto skirt = [&](std::vector<Ring> R, const Mat& m, bool half) {
    Mat two = m; two.twoSided = true;
    for (size_t r = 0; r + 1 < R.size(); ++r)
      for (int i = 0; i < seg; ++i) {
        const float t0 = 2 * PI * i / seg + PI / seg, t1 = 2 * PI * (i + 1) / seg + PI / seg;
        if (half && sinf((t0 + t1) / 2) < .1f) continue;
        auto W = [&](const Ring& q, float t) { const float l = cosf(t) * .5f + .5f; return l > .5f ? Skin{B_THIGH_L, B_PELVIS, q.w * smooth(.5f, .75f, l)} : Skin{B_THIGH_R, B_PELVIS, q.w * smooth(.5f, .25f, l)}; };
        const V3 p[4] = {k.at(R[r], t1), k.at(R[r], t0), k.at(R[r + 1], t0), k.at(R[r + 1], t1)};
        const Skin w[4] = {W(R[r], t1), W(R[r], t0), W(R[r + 1], t0), W(R[r + 1], t1)};
        const V2 t[4] = {{(i + 1.f) / seg * 3, (float)r * .3f}, {(float)i / seg * 3, (float)r * .3f}, {(float)i / seg * 3, (r + 1.f) * .3f}, {(i + 1.f) / seg * 3, (r + 1.f) * .3f}};
        k.b.mat = two;
        const V3 q[4] = {p[3], p[2], p[1], p[0]}; const Skin v[4] = {w[3], w[2], w[1], w[0]}; const V2 u[4] = {t[3], t[2], t[1], t[0]};
        k.b.skinnedQuad(q, v, u);
      }
  };
  if (longCoat) skirt({{{0, 1.00f, .004f}, .168f * f, .122f * f, 0, 0, 0, .3f}, {{0, .86f, .004f}, .182f * f, .136f * f, 0, 0, .35f, .3f}, {{0, s.coat == Coat::LongCoat ? .52f : .74f, .002f}, .196f * f, .150f * f, 0, 0, s.coat == Coat::LongCoat ? .8f : .6f, .3f}}, top, false);
  else if (dress) skirt({{{0, 1.02f, .006f}, .158f * f, .116f * f, 0, 0, 0, .3f}, {{0, .84f, .004f}, .186f * f, .146f * f, 0, 0, .35f, .2f}, {{0, .60f, 0}, .206f * f, .170f * f, 0, 0, .7f, .1f}, {{0, .34f, 0}, .222f * f, .188f * f, 0, 0, .85f, 0}}, k.mat(L_CLOTH, s.top), false);
  else if (s.coat != Coat::Vest || lod == 0) skirt({{{0, 1.00f, .004f}, .166f * f, .118f * f, 0, 0, 0, .3f}, {{0, .885f, .004f}, .172f * f, .126f * f, 0, 0, .3f, .3f}}, top, false);
  if (s.coat == Coat::Apron && lod < 2) {
    const Mat ap = k.mat(L_CLOTH, rgb(206, 200, 184));
    skirt({{{0, 1.10f, .014f + B}, .158f * f, .116f * f + B, 0, 0, 0, .3f}, {{0, .84f, .012f}, .188f * f, .146f * f, 0, 0, .35f, .2f}, {{0, .56f, .006f}, .196f * f, .160f * f, 0, 0, .75f, .1f}}, ap, true);
    k.b.mat = ap, k.b.boneA = B_CHEST, k.b.boneB = 0;
    k.b.quad({-.085f, 1.10f, .128f * f + B * 2}, {.085f, 1.10f, .128f * f + B * 2}, {.075f, 1.34f, .140f * f}, {-.075f, 1.34f, .140f * f}), k.b.boneA = 0;
  }
  if (lod < 2) {  // cuello, y cuello de la prenda
    k.rings({{{0, 1.478f, -.004f}, .056f, .056f, B_CHEST, 0, 1}, {{0, 1.570f, .008f}, .052f, .055f, B_CHEST, B_HEAD, .35f}}, ls, [&](int, int) { return skin; });
    const float cr = s.coat == Coat::Parka ? .100f : .076f, ch = s.coat == Coat::Parka ? 1.545f : 1.522f;
    Mat col = s.coat == Coat::Vest || s.coat == Coat::Uniform || s.coat == Coat::Apron ? under : top;
    col.twoSided = true;
    k.rings({{{0, 1.462f, -.006f}, .100f, .078f, B_CHEST, 0, 1}, {{0, ch, -.016f}, cr, cr * .92f, B_CHEST, 0, 1}}, ls, [&](int, int i) { Mat m = col; if (sinf(2 * PI * (i + 1) / ls) > .75f) m.alpha = 0; return m; });
    if (s.coat == Coat::Parka) k.rings({{{0, 1.40f, -.105f}, .090f, .040f, B_CHEST, 0, 1}, {{0, 1.50f, -.112f}, .104f, .052f, B_CHEST, 0, 1}, {{0, 1.560f, -.090f}, .080f, .030f, B_CHEST, 0, 1}}, ls, [&](int, int) { return top; }, true, true);   // capucha caida
  }
  if (lod == 0 && s.coat != Coat::Sweater && !dress) {  // cremallera o botones, bolsillos y cinturon
    k.box({0, 1.12f, .116f * f + B * 1.7f}, {.012f, .30f, .014f}, B_SPINE, dark);
    for (float sx : {-1.f, 1.f}) k.box({sx * .088f, .955f, .110f * f}, {.070f, .060f, .020f}, B_PELVIS, top);
    if (s.coat == Coat::Uniform) {
      k.box({0, 1.005f, .004f}, {.335f * f, .040f, .262f * f + B}, B_PELVIS, dark), k.box({0, 1.005f, .135f * f + B}, {.040f, .034f, .012f}, B_PELVIS, k.mat(L_NONE, rgb(200, 170, 84)));
      k.box({.090f, 1.330f, .112f * f}, {.044f, .044f, .010f}, B_CHEST, k.mat(L_NONE, rgb(214, 180, 80))), k.box({-.155f * f, .965f, .02f}, {.050f, .110f, .070f}, B_PELVIS, dark);
    }
    if (s.coat == Coat::Parka) k.box({.052f, 1.19f, .010f}, {.050f, .52f, .262f * f}, B_CHEST, k.mat(L_CLOTH, rgb(84, 64, 48))), k.box({.215f * f, .93f, -.02f}, {.085f, .200f, .185f}, B_PELVIS, k.mat(L_CLOTH, rgb(96, 72, 52)));   // bandolera
  }
  // Brazos
  for (int e = 0; e < 2; ++e) {
    const float x = e ? -1.f : 1.f, g = .55f + .45f * f;
    const uint8_t A = e ? B_ARM_R : B_ARM_L, F = e ? B_FORE_R : B_FORE_L, H = e ? B_HAND_R : B_HAND_L;
    const Mat slv = s.coat == Coat::Vest || s.coat == Coat::Apron ? under : top;
    std::vector<Ring> R = {{{x * .140f * sh, 1.462f, -.008f}, .036f, .048f, B_CHEST, A, .7f}, {{x * .190f * sh, 1.430f, -.010f}, .058f * g, .060f * g, A, B_CHEST, .75f}, {{x * .198f, 1.310f, -.012f}, .052f * g, .054f * g, A, 0, 1},
                           {{x * .208f, 1.200f, -.014f}, .046f * g, .048f * g, A, F, .75f}, {{x * .213f, 1.150f, -.014f}, .044f * g, .047f * g, F, A, .65f}, {{x * .219f, 1.040f, -.002f}, .041f * g, .043f * g, F, 0, 1}, {{x * .224f, .945f, .010f}, .038f * g, .039f * g, F, 0, 1}};
    if (lod == 1) R = {R[0], R[1], R[3], R[4], R[6]};
    if (lod == 2) R = {R[0], R[3], R[6]};
    k.rings(R, ls, [&](int, int) { return slv; }, false, true, .3f);
    if (lod < 2) k.rings({{{x * .224f, .950f, .010f}, .043f * g, .044f * g, F, 0, 1}, {{x * .225f, .925f, .012f}, .040f * g, .041f * g, F, 0, 1}}, ls, [&](int, int) { return k.mat(L_NONE, rgb(60, 52, 50)); }, false, true);
    // Mano: palma, dedos algo doblados y pulgar
    const V3 h{x * .226f, .905f, .016f};
    if (lod == 2) k.box(h + V3{0, -.045f, .005f}, {.040f, .110f, .060f}, H, skin);
    else {
      k.box(h + V3{x * -.002f, -.030f, .002f}, {.030f, .070f, .066f}, H, skin);
      k.rings({{h + V3{-x * .001f, -.062f, .004f}, .015f, .032f, H, 0, 1, .8f}, {h + V3{-x * .010f, -.100f, .010f}, .013f, .029f, H, 0, 1, .8f}, {h + V3{-x * .026f, -.128f, .014f}, .010f, .024f, H, 0, 1, .8f}}, lod == 0 ? 8 : 5, [&](int, int) { return skin; }, true, false);
      if (lod == 0) k.rings({{h + V3{-x * .006f, -.012f, .036f}, .011f, .012f, H, 0, 1}, {h + V3{-x * .016f, -.056f, .056f}, .010f, .010f, H, 0, 1}}, 5, [&](int, int) { return skin; }, true, true);
    }
  }
  // Piernas y botas
  for (int e = 0; e < 2; ++e) {
    const float x = e ? -1.f : 1.f, g = .5f + .5f * f;
    const uint8_t Th = e ? B_THIGH_R : B_THIGH_L, S = e ? B_SHIN_R : B_SHIN_L, Fo = e ? B_FOOT_R : B_FOOT_L;
    const Mat leg = dress ? k.mat(L_NONE, rgb(76, 62, 58)) : bot;
    std::vector<Ring> R = {{{x * .080f, .930f, -.002f}, .082f * g, .094f * g, B_PELVIS, Th, .6f}, {{x * .094f, .840f, .002f}, .084f * g, .092f * g, Th, B_PELVIS, .85f}, {{x * .098f, .690f, .006f}, .070f * g, .078f * g, Th, 0, 1}, {{x * .100f, .560f, .008f}, .058f * g, .062f * g, Th, S, .75f},
                           {{x * .100f, .500f, .006f}, .056f * g, .060f * g, S, Th, .7f}, {{x * .101f, .380f, -.008f}, .057f * g, .064f * g, S, 0, 1}, {{x * .102f, .220f, -.012f}, .046f * g, .050f * g, S, 0, 1}, {{x * .102f, .130f, -.014f}, .047f, .050f, S, 0, 1}};
    if (lod == 1) R = {R[0], R[2], R[3], R[4], R[5], R[7]};
    if (lod == 2) R = {R[0], R[3], R[7]};
    k.rings(R, ls, [&](int, int) { return leg; }, false, false, .25f);
    if (lod == 0) k.rings({{{x * .102f, .230f, -.013f}, .053f, .057f, S, 0, 1}, {{x * .102f, .120f, -.014f}, .051f, .056f, S, Fo, .5f}, {{x * .102f, .075f, -.012f}, .046f, .060f, Fo, 0, 1}}, ls, [&](int, int) { return shoe; }, false, false);
    // Pie: talon, empeine y punta
    const float z0 = -.075f, z1 = .175f;
    k.b.mat = shoe, k.b.boneA = Fo;
    if (lod < 2) {
      const V3 p[8] = {{x * .102f - .040f, 0, z0}, {x * .102f + .040f, 0, z0}, {x * .108f + .046f, 0, .09f}, {x * .108f - .046f, 0, .09f}, {x * .102f - .036f, .085f, z0 + .008f}, {x * .102f + .036f, .085f, z0 + .008f}, {x * .106f + .038f, .062f, .085f}, {x * .106f - .038f, .062f, .085f}};
      const V3 t0{x * .108f + .030f, 0, z1}, t1{x * .108f - .030f, 0, z1}, t2{x * .108f + .026f, .034f, z1 - .012f}, t3{x * .108f - .026f, .034f, z1 - .012f};
      k.b.quad(p[1], p[0], p[4], p[5]), k.b.quad(p[2], p[1], p[5], p[6]), k.b.quad(p[0], p[3], p[7], p[4]), k.b.quad(p[4], p[7], p[6], p[5]);
      k.b.quad(t0, p[2], p[6], t2), k.b.quad(p[3], t1, t3, p[7]), k.b.quad(t1, t0, t2, t3), k.b.quad(p[7], t3, t2, p[6]);
      k.b.mat = dark, k.b.quad(p[0], p[1], p[2], p[3]), k.b.quad(p[3], p[2], t0, t1);
    } else k.b.box({x * .104f, .045f, .045f}, {.080f, .090f, .240f});
    k.b.boneA = 0;
  }
  if (lod > 0) {  // cabeza sencilla para media distancia
    const int n = lod == 1 ? 9 : 5;
    std::vector<float> ys = lod == 1 ? std::vector<float>{0, .045f, .11f, .19f, .242f} : std::vector<float>{0, .10f, .242f};
    k.b.boneA = B_HEAD, k.b.mat = skin;
    for (size_t j = 0; j + 1 < ys.size(); ++j) for (int i = 0; i < n; ++i) {
      const float t0 = 2 * PI * (i - .5f) / n, t1 = 2 * PI * (i + .5f) / n;
      const Slice a = skull(ys[j]), c = skull(ys[j + 1]);
      auto P = [&](const Slice& q, float t) { return V3{sinf(t) * q.rx, kChin + q.y, q.z + cosf(t) * q.rz}; };
      auto U = [&](float t, float y) { return V2{.5f + (t > PI ? t - 2 * PI : t) / PI * .62f, 1 - y / .242f}; };
      k.b.quad(P(a, t0), P(a, t1), P(c, t1), P(c, t0), U(t0, a.y), U(t1, a.y), U(t1, c.y), U(t0, c.y));
    }
    k.b.boneA = 0;
    if (lod == 1) {
      k.b.boneA = B_HEAD;
      for (float sx : {-1.f, 1.f}) k.box({sx * .031f, kChin + .126f, .086f}, {.022f, .010f, .006f}, B_HEAD, k.mat(L_NONE, rgb(48, 36, 34)), Builder::SKIP_NZ);
      k.b.boneA = B_HEAD, k.b.mat = skin;
      const V3 n0{0, kChin + .138f, .092f};
      k.b.tri(n0 + V3{-.013f, -.052f, 0}, n0 + V3{0, -.050f, .022f}, n0), k.b.tri(n0 + V3{0, -.050f, .022f}, n0 + V3{.013f, -.052f, 0}, n0), k.b.tri(n0 + V3{.013f, -.052f, 0}, n0 + V3{0, -.050f, .022f}, n0 + V3{-.013f, -.052f, 0});
      k.b.boneA = 0;
    }
    beardSimple(k, s, B_HEAD), hairAndHat(k, s, B_HEAD, lod);
  }
  return k.b.finish(55);
}

// ---- Entidades -------------------------------------------------------------------------------------
Model foeModel(Foe id, int lod) {
  Maker k;
  const int seg = lod == 0 ? 10 : lod == 1 ? 7 : 5, ls = lod == 0 ? 7 : lod == 1 ? 5 : 4;
  const Mat veil = k.mat(L_SHADE, rgb(255, 255, 255), true), pale = k.mat(L_FACE, rgb(150, 150, 156)), dark = k.mat(L_SHADE, rgb(170, 160, 180));
  auto limb = [&](std::vector<Ring> R, const Mat& m, bool cap = true) { if (lod == 2 && R.size() > 3) R = {R[0], R[R.size() / 2], R.back()}; k.rings(R, ls, [&](int, int) { return m; }, cap, cap, .3f); };
  if (id == F_CALLADO || id == F_LAVANDERA) {
    const bool w = id == F_LAVANDERA;
    const Mat cl = w ? k.mat(L_CLOTH, rgb(118, 124, 132), true) : veil, body = w ? cl : dark;
    std::vector<Ring> T = {{{0, .90f, 0}, .130f, .096f, B_PELVIS, 0, 1, .3f}, {{0, 1.05f, .004f}, .124f, .092f, B_PELVIS, B_SPINE, .5f, .3f}, {{0, 1.20f, -.004f}, .134f, .098f, B_SPINE, B_CHEST, .6f, .3f}, {{0, 1.36f, -.012f}, .166f, .100f, B_CHEST, 0, 1, .5f}, {{0, 1.45f, -.016f}, .130f, .078f, B_CHEST, 0, 1, .2f}, {{0, 1.50f, -.004f}, .052f, .050f, B_CHEST, 0, 1}};
    if (lod == 2) T = {T[0], T[2], T[3], T[5]};
    k.rings(T, seg, [&](int, int) { return body; }, true, true, .2f, 2);
    // Falda o abrigo deshilachado hasta el suelo
    std::vector<Ring> S = {{{0, 1.06f, 0}, .150f, .112f, B_PELVIS, 0, 1, .3f}, {{0, .78f, 0}, .182f, .150f, B_PELVIS, 0, 1, .2f}, {{0, .46f, -.02f}, .206f, .182f, B_PELVIS, 0, 1}, {{0, w ? .04f : .20f, -.04f}, w ? .270f : .226f, w ? .260f : .206f, B_PELVIS, 0, 1}};
    for (size_t r = 0; r + 1 < S.size(); ++r) for (int i = 0; i < seg; ++i) {
      const float t0 = 2 * PI * i / seg, t1 = 2 * PI * (i + 1) / seg, v0 = (float)r / (S.size() - 1), v1 = (r + 1.f) / (S.size() - 1);
      auto W = [&](size_t q, float t) { const float l = cosf(t), a = (float)q / (S.size() - 1); return Skin{(uint8_t)(l > 0 ? B_THIGH_L : B_THIGH_R), B_PELVIS, a * .8f * smooth(0, .5f, fabsf(l))}; };
      const V3 p[4] = {k.at(S[r + 1], t1), k.at(S[r + 1], t0), k.at(S[r], t0), k.at(S[r], t1)};
      const Skin q[4] = {W(r + 1, t1), W(r + 1, t0), W(r, t0), W(r, t1)};
      const V2 t[4] = {{(i + 1.f) / seg * 3, v1}, {(float)i / seg * 3, v1}, {(float)i / seg * 3, v0}, {(i + 1.f) / seg * 3, v0}};
      k.b.mat = cl, k.b.skinnedQuad(p, q, t);
    }
    k.rings({{{0, 1.47f, -.004f}, .048f, .048f, B_CHEST, 0, 1}, {{0, 1.58f, .010f}, .042f, .046f, B_CHEST, B_HEAD, .3f}}, ls, [&](int, int) { return pale; });
    k.b.boneA = B_HEAD;                                          // cara lisa, sin rasgos
    const int n = lod == 0 ? 12 : lod == 1 ? 8 : 5, m = lod == 2 ? 3 : 6;
    for (int j = 0; j < m; ++j) for (int i = 0; i < n; ++i) {
      auto P = [&](int a, int b) { const float t = 2 * PI * a / n, q = PI * b / m, r = sinf(q); return V3{sinf(t) * r * .073f, kChin + .118f - cosf(q) * .128f, .002f + cosf(t) * r * .092f}; };
      k.b.mat = pale, k.b.quad(P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1), {.1f, .1f}, {.2f, .1f}, {.2f, .2f}, {.1f, .2f});
    }
    k.b.boneA = 0;
    PersonSpec h{};
    h.hair = w ? rgb(40, 44, 50) : rgb(26, 24, 30);
    if (w) {  // melena mojada por delante de la cara
      hairShell(k, h, B_HEAD, .020f, n, lod == 2 ? 2 : 5, [](float a) { return a < .22f ? .03f : a < 1.2f ? -.12f : -.22f; });
    } else hairShell(k, h, B_HEAD, .026f, n, 3, [](float a) { return a < .85f ? .185f : a < 1.6f ? .02f : -.05f; }, L_SHADE);
    for (int e = 0; e < 2; ++e) {
      const float x = e ? -1.f : 1.f;
      const uint8_t A = e ? B_ARM_R : B_ARM_L, F = e ? B_FORE_R : B_FORE_L, H = e ? B_HAND_R : B_HAND_L, Th = e ? B_THIGH_R : B_THIGH_L, Sh = e ? B_SHIN_R : B_SHIN_L, Fo = e ? B_FOOT_R : B_FOOT_L;
      limb({{{x * .150f, 1.44f, -.012f}, .044f, .050f, B_CHEST, A, .6f}, {{x * .190f, 1.40f, -.012f}, .046f, .048f, A, 0, 1}, {{x * .208f, 1.19f, -.014f}, .036f, .038f, A, F, .7f}, {{x * .214f, 1.14f, -.014f}, .036f, .038f, F, A, .7f}, {{x * .224f, .93f, .010f}, .046f, .048f, F, 0, 1}}, body);
      limb({{{x * .224f, .94f, .010f}, .022f, .022f, F, 0, 1}, {{x * .226f, .88f, .014f}, .018f, .032f, H, 0, 1, .6f}, {{x * .222f, .80f, .018f}, .014f, .032f, H, 0, 1, .6f}}, pale);
      if (lod < 2) for (int d = 0; d < 4; ++d) limb({{{x * .222f, .81f, -.010f + d * .018f}, .006f, .007f, H, 0, 1}, {{x * .205f, .68f - .01f * (d & 1), -.016f + d * .022f}, .003f, .003f, H, 0, 1}}, pale);   // dedos demasiado largos
      limb({{{x * .085f, .92f, 0}, .070f, .080f, B_PELVIS, Th, .5f}, {{x * .098f, .56f, .008f}, .048f, .052f, Th, Sh, .7f}, {{x * .100f, .49f, .006f}, .046f, .050f, Sh, Th, .7f}, {{x * .102f, .08f, -.014f}, .036f, .038f, Sh, 0, 1}}, body, false);
      k.box({x * .102f, .035f, .04f}, {.070f, .070f, .200f}, Fo, body);
    }
    return k.b.finish(60);
  }
  if (id == F_ZAHORI) {
    const Mat sack = k.mat(L_CLOTH, rgb(74, 66, 60)), wood = k.mat(L_BEAM, rgb(200, 190, 180));
    std::vector<Ring> T = {{{0, 1.34f, 0}, .110f, .080f, B_PELVIS, 0, 1, .3f}, {{0, 1.50f, 0}, .092f, .070f, B_PELVIS, B_SPINE, .5f, .3f}, {{0, 1.72f, -.01f}, .104f, .078f, B_SPINE, B_CHEST, .6f, .3f}, {{0, 1.92f, -.03f}, .150f, .100f, B_CHEST, 0, 1, .5f}, {{0, 2.03f, -.03f}, .120f, .080f, B_CHEST, 0, 1, .2f}, {{0, 2.10f, .01f}, .046f, .046f, B_CHEST, 0, 1}};
    k.rings(T, seg, [&](int, int) { return dark; }, true, true, .25f, 2);
    k.rings({{{0, 2.06f, 0}, .040f, .040f, B_CHEST, 0, 1}, {{0, 2.18f, .06f}, .036f, .036f, B_HEAD, B_CHEST, .6f}}, ls, [&](int, int) { return dark; });
    // Cabeza envuelta en arpillera, sin ojos; dos huecos a los lados por donde escucha
    k.rings({{{0, 2.13f, .10f}, .030f, .034f, B_HEAD, 0, 1}, {{0, 2.18f, .10f}, .066f, .078f, B_HEAD, 0, 1}, {{0, 2.27f, .08f}, .080f, .100f, B_HEAD, 0, 1}, {{0, 2.36f, .05f}, .070f, .092f, B_HEAD, 0, 1}, {{0, 2.43f, .02f}, .034f, .046f, B_HEAD, 0, 1}}, seg, [&](int, int) { return sack; }, true, true, .3f, 2);
    k.rings({{{0, 2.225f, .092f}, .086f, .104f, B_HEAD, 0, 1}, {{0, 2.240f, .090f}, .088f, .106f, B_HEAD, 0, 1}}, seg, [&](int, int) { Mat m = wood; m.twoSided = true; return m; });
    if (lod < 2) for (float x : {-1.f, 1.f}) k.box({x * .080f, 2.27f, .06f}, {.014f, .062f, .046f}, B_HEAD, k.mat(L_NONE, rgb(8, 6, 8)));
    std::vector<Ring> S = {{{0, 1.52f, 0}, .126f, .092f, B_PELVIS, 0, 1, .3f}, {{0, 1.05f, 0}, .170f, .140f, B_PELVIS, 0, 1}, {{0, .62f, -.02f}, .190f, .160f, B_PELVIS, 0, 1}};
    k.rings({S[2], S[1], S[0]}, seg, [&](int, int) { return veil; }, false, false, -.45f, 3);
    for (int e = 0; e < 2; ++e) {
      const float x = e ? -1.f : 1.f;
      const uint8_t A = e ? B_ARM_R : B_ARM_L, F = e ? B_FORE_R : B_FORE_L, H = e ? B_HAND_R : B_HAND_L, Th = e ? B_THIGH_R : B_THIGH_L, Sh = e ? B_SHIN_R : B_SHIN_L, Fo = e ? B_FOOT_R : B_FOOT_L;
      limb({{{x * .140f, 2.02f, -.02f}, .036f, .042f, B_CHEST, A, .6f}, {{x * .195f, 1.96f, -.01f}, .036f, .038f, A, 0, 1}, {{x * .238f, 1.54f, -.02f}, .026f, .028f, A, F, .7f}, {{x * .242f, 1.48f, -.02f}, .026f, .028f, F, A, .7f}, {{x * .250f, 1.04f, .02f}, .020f, .022f, F, 0, 1}}, dark);
      limb({{{x * .250f, 1.05f, .02f}, .018f, .026f, H, 0, 1, .5f}, {{x * .248f, .90f, .03f}, .014f, .028f, H, 0, 1, .5f}}, pale);
      limb({{{x * .250f, 1.04f, .04f}, .014f, .014f, H, 0, 1}, {{x * .170f, .72f, .16f}, .012f, .012f, H, 0, 1}, {{x * .02f, .46f, .30f}, .009f, .009f, H, 0, 1}}, wood);          // la vara, soldada a las manos
      limb({{{x * .080f, 1.36f, 0}, .056f, .062f, B_PELVIS, Th, .5f}, {{x * .094f, .80f, .01f}, .034f, .038f, Th, Sh, .7f}, {{x * .096f, .70f, .01f}, .034f, .038f, Sh, Th, .7f}, {{x * .10f, .08f, -.014f}, .026f, .028f, Sh, 0, 1}}, dark, false);
      k.box({x * .10f, .03f, .06f}, {.066f, .060f, .260f}, Fo, dark);
    }
    return k.b.finish(60);
  }
  if (id == F_CAN) {
    const Mat fur = k.mat(L_SHADE, rgb(200, 190, 200)), bone = k.mat(L_FACE, rgb(170, 164, 156)), eye = [] { Mat m; m.color = rgb(255, 176, 70), m.unlit = true, m.em = EM_ALWAYS; return m; }();
    // Tronco a lo largo de Z: anillos en vertical no sirven, se usan tubos
    auto tube = [&](V3 a, V3 b, float ra, float rb, uint8_t A, uint8_t B, const Mat& m, int n) {
      const V3 d = norm(b - a), u = norm(cross(fabsf(d.y) > .9f ? V3{0, 0, 1} : V3{0, 1, 0}, d)), w = cross(d, u);
      k.b.mat = m;
      for (int i = 0; i < n; ++i) {
        const float t0 = 2 * PI * i / n, t1 = 2 * PI * (i + 1) / n;
        const V3 r0 = u * cosf(t0) + w * sinf(t0), r1 = u * cosf(t1) + w * sinf(t1);
        const V3 p[4] = {a + r0 * ra, a + r1 * ra, b + r1 * rb, b + r0 * rb};
        const Skin s[4] = {{A, B, 1}, {A, B, 1}, {B, A, 1}, {B, A, 1}};
        const V2 t[4] = {{(float)i / n * 2, .5f}, {(i + 1.f) / n * 2, .5f}, {(i + 1.f) / n * 2, 0}, {(float)i / n * 2, 0}};
        k.b.skinnedQuad(p, s, t);
      }
    };
    const int n = lod == 0 ? 9 : lod == 1 ? 6 : 4;
    tube({0, .66f, -.52f}, {0, .69f, -.40f}, .03f, .115f, D_HIP, D_HIP, fur, n), tube({0, .69f, -.40f}, {0, .71f, -.12f}, .115f, .112f, D_HIP, D_SPINE, fur, n), tube({0, .71f, -.12f}, {0, .70f, .16f}, .112f, .150f, D_SPINE, D_CHEST, fur, n);
    tube({0, .70f, .16f}, {0, .72f, .36f}, .150f, .125f, D_CHEST, D_CHEST, fur, n), tube({0, .72f, .36f}, {0, .88f, .54f}, .125f, .085f, D_CHEST, D_NECK, fur, n), tube({0, .88f, .54f}, {0, .95f, .64f}, .085f, .080f, D_NECK, D_HEAD, fur, n);
    tube({0, .95f, .62f}, {0, .925f, .80f}, .084f, .050f, D_HEAD, D_HEAD, bone, n), tube({0, .925f, .80f}, {0, .915f, .94f}, .048f, .026f, D_HEAD, D_HEAD, bone, n);   // craneo de perro a la vista
    k.box({0, .872f, .80f}, {.060f, .022f, .24f}, D_JAW, bone);
    if (lod < 2) {
      for (int i = 0; i < 5; ++i) for (float x : {-1.f, 1.f}) k.box({x * (.034f - i * .003f), .888f, .79f + i * .032f}, {.008f, .026f, .008f}, D_JAW, k.mat(L_NONE, rgb(214, 206, 186)));
      for (float x : {-1.f, 1.f}) k.box({x * .042f, .965f, .765f}, {.014f, .014f, .010f}, D_HEAD, eye), k.b.boneA = D_HEAD, k.b.mat = veil, k.b.tri({x * .06f, 1.00f, .62f}, {x * .03f, 1.02f, .66f}, {x * .10f, 1.13f, .58f}), k.b.boneA = 0;
    }
    k.b.mat = veil;                                             // lomo de humo
    for (int i = 0; i < (lod == 2 ? 3 : 7); ++i) { const float z = -.45f + i * (lod == 2 ? .32f : .14f); k.b.boneA = z < -.2f ? D_HIP : z < .05f ? D_SPINE : D_CHEST; k.b.quad({0, .74f, z + .10f}, {0, .74f, z - .08f}, {.02f * (i % 3 - 1), .98f + .03f * (i & 1), z - .16f}, {.03f * (i % 2), .94f, z - .02f}, {0, .3f}, {.4f, .3f}, {.4f, 1}, {0, 1}); }
    k.b.boneA = 0;
    for (int e = 0; e < 2; ++e) {
      const float x = e ? -1.f : 1.f;
      const uint8_t FU = e ? D_FRU : D_FLU, FL = e ? D_FRL : D_FLL, BU = e ? D_BRU : D_BLU, BL = e ? D_BRL : D_BLL;
      tube({x * .10f, .68f, .28f}, {x * .12f, .34f, .30f}, .066f, .036f, FU, FL, fur, n), tube({x * .12f, .34f, .30f}, {x * .12f, .05f, .29f}, .036f, .024f, FL, FL, fur, n), k.box({x * .12f, .03f, .33f}, {.060f, .05f, .11f}, FL, fur);
      tube({x * .09f, .70f, -.38f}, {x * .12f, .38f, -.36f}, .088f, .044f, BU, BU, fur, n), tube({x * .12f, .38f, -.36f}, {x * .12f, .22f, -.52f}, .044f, .028f, BL, BL, fur, n), tube({x * .12f, .22f, -.52f}, {x * .12f, .05f, -.47f}, .028f, .022f, BL, BL, fur, n), k.box({x * .12f, .03f, -.43f}, {.056f, .05f, .11f}, BL, fur);
    }
    tube({0, .74f, -.50f}, {0, .66f, -.74f}, .034f, .028f, D_TAIL, D_TAIL2, fur, 5), tube({0, .66f, -.74f}, {0, .52f, -.96f}, .028f, .006f, D_TAIL2, D_TAIL2, fur, 5);
    return k.b.finish(60);
  }
  // El capataz: escafandra clasica, de cuando se hizo la presa
  const Mat suit = k.mat(L_CLOTH, rgb(108, 96, 74)), copper = k.mat(L_RUST, rgb(230, 190, 140)), lead = k.mat(L_NONE, rgb(62, 62, 66)), rope = k.mat(L_KNIT, rgb(150, 130, 96));
  Mat glass; glass.color = rgb(120, 200, 190), glass.unlit = true, glass.em = EM_ALWAYS;
  std::vector<Ring> T = {{{0, .86f, 0}, .180f, .140f, B_PELVIS, 0, 1, .4f}, {{0, .98f, 0}, .206f, .162f, B_PELVIS, 0, 1, .3f}, {{0, 1.10f, .01f}, .196f, .166f, B_PELVIS, B_SPINE, .5f, .3f}, {{0, 1.24f, .01f}, .204f, .164f, B_SPINE, B_CHEST, .6f, .3f}, {{0, 1.38f, 0}, .220f, .160f, B_CHEST, 0, 1, .4f}, {{0, 1.47f, 0}, .180f, .140f, B_CHEST, 0, 1, .2f}, {{0, 1.50f, 0}, .10f, .10f, B_CHEST, 0, 1}};
  k.rings(T, seg, [&](int, int) { return suit; }, true, true, .25f, 3);
  k.rings({{{0, 1.40f, 0}, .245f, .185f, B_CHEST, 0, 1}, {{0, 1.455f, 0}, .225f, .175f, B_CHEST, 0, 1}, {{0, 1.50f, 0}, .150f, .145f, B_CHEST, 0, 1}, {{0, 1.53f, 0}, .140f, .140f, B_CHEST, 0, 1}}, seg + 2, [&](int, int) { return copper; });   // peto
  k.b.boneA = B_HEAD;
  const int n = lod == 0 ? 14 : lod == 1 ? 9 : 6, m = lod == 2 ? 4 : 7;
  for (int j = 0; j < m; ++j) for (int i = 0; i < n; ++i) {
    auto P = [&](int a, int b) { const float t = 2 * PI * a / n, q = PI * b / m, r = sinf(q); return V3{sinf(t) * r * .172f, 1.665f - cosf(q) * .178f, cosf(t) * r * .176f}; };
    k.b.mat = copper, k.b.quad(P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1), {(float)i / n * 2, 1 - (float)j / m}, {(i + 1.f) / n * 2, 1 - (float)j / m}, {(i + 1.f) / n * 2, 1 - (j + 1.f) / m}, {(float)i / n * 2, 1 - (j + 1.f) / m});
  }
  auto port = [&](V3 d, float r) {  // mirilla con aro
    d = norm(d); const V3 c = V3{0, 1.665f, 0} + d * .170f, u = norm(cross({0, 1, 0}, d)), w = cross(d, u);
    k.b.tube(c, c + d * .030f, r, r, 10, false, false);
    k.b.mat = glass;
    for (int i = 0; i < 10; ++i) { const float a = 2 * PI * i / 10, b = 2 * PI * (i + 1) / 10; k.b.tri(c + d * .022f, c + d * .022f + (u * cosf(a) + w * sinf(a)) * r * .82f, c + d * .022f + (u * cosf(b) + w * sinf(b)) * r * .82f); }
    k.b.mat = copper;
  };
  k.b.boneA = B_HEAD, k.b.mat = copper, port({0, -.05f, 1}, .076f);
  if (lod < 2) port({1, 0, .35f}, .046f), port({-1, 0, .35f}, .046f), k.b.tube({0, 1.72f, -.15f}, {.02f, 1.74f, -.24f}, .024f, .024f, 6, false, true);
  k.b.boneA = B_CHEST, k.b.mat = lead;
  if (lod < 2) k.box({0, 1.27f, .175f}, {.20f, .16f, .05f}, B_CHEST, lead), k.box({0, 1.27f, -.185f}, {.20f, .16f, .05f}, B_CHEST, lead);
  k.rings({{{0, 1.00f, 0}, .216f, .172f, B_PELVIS, 0, 1}, {{0, 1.045f, 0}, .214f, .172f, B_PELVIS, 0, 1}}, seg, [&](int, int) { Mat q = rope; q.twoSided = true; return q; });
  k.b.boneA = 0;
  for (int e = 0; e < 2; ++e) {
    const float x = e ? -1.f : 1.f;
    const uint8_t A = e ? B_ARM_R : B_ARM_L, F = e ? B_FORE_R : B_FORE_L, H = e ? B_HAND_R : B_HAND_L, Th = e ? B_THIGH_R : B_THIGH_L, Sh = e ? B_SHIN_R : B_SHIN_L, Fo = e ? B_FOOT_R : B_FOOT_L;
    limb({{{x * .170f, 1.45f, 0}, .070f, .080f, B_CHEST, A, .6f}, {{x * .220f, 1.38f, -.01f}, .082f, .084f, A, 0, 1}, {{x * .226f, 1.20f, -.014f}, .072f, .076f, A, F, .7f}, {{x * .230f, 1.13f, -.014f}, .072f, .076f, F, A, .7f}, {{x * .234f, .95f, .010f}, .062f, .064f, F, 0, 1}}, suit);
    limb({{{x * .234f, .955f, .01f}, .064f, .066f, F, 0, 1}, {{x * .234f, .925f, .01f}, .064f, .066f, F, 0, 1}}, copper), limb({{{x * .234f, .93f, .01f}, .046f, .052f, H, 0, 1, .5f}, {{x * .234f, .80f, .02f}, .044f, .056f, H, 0, 1, .7f}}, lead);
    limb({{{x * .10f, .93f, 0}, .108f, .120f, B_PELVIS, Th, .5f}, {{x * .110f, .72f, .005f}, .102f, .108f, Th, 0, 1}, {{x * .108f, .56f, .008f}, .086f, .090f, Th, Sh, .7f}, {{x * .108f, .48f, .006f}, .086f, .090f, Sh, Th, .7f}, {{x * .108f, .14f, -.012f}, .076f, .080f, Sh, 0, 1}}, suit, false);
    k.box({x * .108f, .075f, .035f}, {.140f, .150f, .330f}, Fo, lead), k.box({x * .108f, .10f, .17f}, {.146f, .090f, .07f}, Fo, copper);
  }
  if (lod < 2) k.b.boneA = B_HAND_R, k.b.mat = lead, k.b.tube({-.234f, .84f, -.30f}, {-.234f, .84f, .95f}, .018f, .018f, 6, true, true), k.b.mat = copper, k.b.tube({-.234f, .84f, .92f}, {-.234f, .70f, 1.10f}, .026f, .012f, 6, true, true), k.b.boneA = 0;   // llave de compuerta
  return k.b.finish(55);
}
Model torchModel() {
  Maker k;
  const Mat body = k.mat(L_NONE, rgb(54, 58, 62)), ring = k.mat(L_NONE, rgb(150, 150, 146));
  Mat lens; lens.color = rgb(255, 246, 214), lens.unlit = true, lens.em = EM_ALWAYS;
  k.b.mat = body, k.b.tube({0, 0, -.09f}, {0, 0, .10f}, .017f, .018f, 7, true, false), k.b.tube({0, 0, .10f}, {0, 0, .145f}, .018f, .032f, 7, false, false);
  k.b.mat = ring, k.b.tube({0, 0, .145f}, {0, 0, .165f}, .033f, .033f, 7, false, false);
  k.b.mat = lens;
  for (int i = 0; i < 7; ++i) { const float a = 2 * PI * i / 7, b = 2 * PI * (i + 1) / 7; k.b.tri({0, 0, .160f}, {cosf(a) * .031f, sinf(a) * .031f, .160f}, {cosf(b) * .031f, sinf(b) * .031f, .160f}); }
  return k.b.finish(50);
}
Model caneModel() {
  Maker k;
  k.b.mat = k.mat(L_BEAM, rgb(190, 160, 130)), k.b.tube({0, -.86f, .02f}, {0, 0, 0}, .010f, .013f, 5, true, true), k.b.tube({0, 0, -.02f}, {0, .012f, .10f}, .013f, .011f, 5, true, true);
  return k.b.finish(50);
}
}  // namespace lb
