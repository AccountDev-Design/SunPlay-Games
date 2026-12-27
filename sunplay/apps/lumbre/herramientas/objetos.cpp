// Objetos de LUMBRE: vegetacion, calle, muebles, maquinaria y cosas que se recogen.
#include "gp4/mesh.h"
#include "modelos.h"
namespace lb {
namespace {
float jag(int i, int j, uint32_t s) { uint32_t h = (uint32_t)i * 374761393u + (uint32_t)j * 668265263u + s * 1274126177u; h = (h ^ h >> 13) * 1274126177u; return (float)(h >> 16 & 1023) / 1023.f; }
struct K {
  Builder b;
  int lod;
  static Mat m(LTex t, uint16_t c = 0xFFFF, bool two = false) { Mat q; q.tex = t, q.color = c, q.twoSided = two; return q; }
  static Mat lit(uint16_t c, LTex t = L_NONE) { Mat q; q.tex = t, q.color = c, q.unlit = true, q.em = EM_ALWAYS; return q; }
  void box(float x, float y, float z, float w, float h, float d, const Mat& q, float uv = 0, unsigned skip = Builder::SKIP_NY) { b.mat = q, b.box({x, y + h / 2, z}, {w, h, d}, uv, skip); }  // y: base
  void cyl(V3 a, V3 c, float ra, float rb, int n, const Mat& q, bool ca = false, bool cb = true, float uv = 1) { b.mat = q, b.tube(a, c, ra, rb, lod ? (n + 1) / 2 + 1 : n, ca, cb, uv); }
  void face(V3 a, V3 c, V3 d, V3 e, const Mat& q, V2 t0 = {0, 0}, V2 t1 = {1, 1}) { b.mat = q, b.quad(a, c, d, e, {t0.u, t1.v}, {t1.u, t1.v}, {t1.u, t0.v}, {t0.u, t0.v}); }   // en orden contrario al reloj, desde abajo a la izquierda
  void lathe(const V2* p, int n, int s, const Mat& q, V3 o = {0, 0, 0}) {   // perfil (radio, altura) de abajo a arriba
    if (lod) s = (s + 1) / 2 + 1;
    b.mat = q;
    for (int j = 0; j + 1 < n; ++j) for (int i = 0; i < s; ++i) {
      const float a = 2 * PI * i / s, c = 2 * PI * (i + 1) / s;
      auto P = [&](float t, V2 r) { return o + V3{cosf(t) * r.u, r.v, -sinf(t) * r.u}; };
      b.quad(P(a, p[j]), P(c, p[j]), P(c, p[j + 1]), P(a, p[j + 1]), {(float)i / s, 1 - (float)j / n}, {(i + 1.f) / s, 1 - (float)j / n}, {(i + 1.f) / s, 1 - (j + 1.f) / n}, {(float)i / s, 1 - (j + 1.f) / n});
    }
  }
};
void pine(K& k, int v) {
  static const float H[3] = {9, 7, 12.5f}, R[3] = {.20f, .16f, .28f};
  const float h = H[v], r = R[v];
  Rng q(77 + v);
  if (k.lod == 2) {
    k.b.mat = K::m(L_TREES, 0xFFFF, true);
    const float w = h * .27f, u0 = v * .25f + .004f, u1 = u0 + .242f;
    for (int i = 0; i < 2; ++i) { const V3 d = i ? V3{0, 0, w} : V3{w, 0, 0}; k.b.quad(d * -1, d, d + V3{0, h, 0}, d * -1 + V3{0, h, 0}, {u0, 1}, {u1, 1}, {u1, .01f}, {u0, .01f}); }
    return;
  }
  k.b.mat = K::m(L_BARK);
  const float lean = q.r(-.2f, .2f);
  k.b.tube({0, -.3f, 0}, {lean * .3f, h * .35f, 0}, r * 1.15f, r * .8f, k.lod ? 4 : 6, false, false, 1.6f);
  k.b.tube({lean * .3f, h * .35f, 0}, {lean, h * .9f, 0}, r * .8f, r * .2f, k.lod ? 3 : 5, false, false, 1.6f);
  const int tiers = k.lod ? 5 : 8 + v, arms = k.lod ? 3 : 5;
  const float base = v == 1 ? .22f : v == 0 ? .32f : .38f;
  for (int t = 0; t < tiers; ++t) {
    const float f = (float)t / (tiers - 1), y = h * mix(base, .93f, f), l = mix(h * .24f, h * .07f, f) * q.r(.85f, 1.15f), a0 = q.r(0, 6.28f);
    k.b.mat = K::m(L_PINE, f > .6f ? rgb(255, 255, 240) : f > .3f ? rgb(224, 232, 220) : rgb(188, 200, 190), true);
    for (int i = 0; i < arms; ++i) {
      const float a = a0 + 2 * PI * i / arms, c = cosf(a), s = sinf(a), w = l * .62f, x0 = lean * (.3f + .7f * f);
      const V3 o{x0, y, 0}, e{x0 + c * l, y - l * .34f, s * l}, side{-s * w * .5f, 0, c * w * .5f};
      k.b.quad(o - side * .7f, o + side * .7f, e + side + V3{0, -.05f, 0}, e - side + V3{0, -.05f, 0}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
    }
  }
}
}  // namespace

Model propModel(Prop p, int lod) {
  K k;
  k.lod = lod;
  const Mat wood = K::m(L_PLANKS), beam = K::m(L_BEAM), dark = K::m(L_BEAM, rgb(150, 130, 120)), iron = K::m(L_NONE, rgb(48, 48, 52)), steel = K::m(L_NONE, rgb(120, 124, 126)), brass = K::m(L_NONE, rgb(176, 140, 66)), stone = K::m(L_STONE), conc = K::m(L_CONCRETE), rust = K::m(L_RUST), white = K::m(L_NONE, rgb(214, 210, 200)), black = K::m(L_NONE, rgb(24, 22, 24)), panel = K::m(L_PANEL);
  const float P2 = PI / 2;
  (void)P2;
  switch (p) {
    case Prop::PINE0: pine(k, 0); break;
    case Prop::PINE1: pine(k, 1); break;
    case Prop::PINE2: pine(k, 2); break;
    case Prop::DEADTREE: {
      if (lod == 2) { k.b.mat = K::m(L_TREES, 0xFFFF, true); for (int i = 0; i < 2; ++i) { const V3 d = i ? V3{0, 0, 2.f} : V3{2.f, 0, 0}; k.b.quad(d * -1, d, d + V3{0, 6, 0}, d * -1 + V3{0, 6, 0}, {.754f, 1}, {.996f, 1}, {.996f, .1f}, {.754f, .1f}); } break; }
      Rng q(5);
      const Mat bk = K::m(L_BARK, rgb(200, 196, 190));
      k.cyl({0, -.3f, 0}, {.15f, 2.4f, .05f}, .19f, .13f, 6, bk, false, false), k.cyl({.15f, 2.4f, .05f}, {-.1f, 5.6f, .2f}, .13f, .03f, 5, bk, false, false);
      for (int i = 0; i < (lod ? 4 : 8); ++i) { const float a = q.r(0, 6.28f), y = q.r(1.7f, 4.6f), l = q.r(.7f, 1.7f); const V3 o{.05f, y, .08f}, e = o + V3{cosf(a) * l, l * q.r(.3f, .8f), sinf(a) * l}; k.cyl(o, e, .055f, .014f, 4, bk, false, false); if (!lod) k.cyl(lerp(o, e, .6f), lerp(o, e, .6f) + V3{cosf(a + .9f) * .5f, .35f, sinf(a + .9f) * .5f}, .022f, .006f, 3, bk, false, false); }
      break;
    }
    case Prop::OAK: {
      Rng q(9);
      const Mat bk = K::m(L_BARK), lf = K::m(L_LEAVES, 0xFFFF, true);
      if (lod < 2) k.cyl({0, -.3f, 0}, {.1f, 2.5f, 0}, .32f, .22f, 7, bk, false, false);
      const int n = lod == 0 ? 15 : lod == 1 ? 7 : 3;
      for (int i = 0; i < n; ++i) {
        const float a = i * 2.4f, r = lod == 2 ? .6f : 1.0f + .9f * q.f(), y = 3.0f + 2.7f * ((i * 7) % n) / n, w = lod == 0 ? 1.25f : lod == 1 ? 1.9f : 2.7f;
        const V3 c{cosf(a) * r, y + (lod == 2 ? 1.2f : 0), sinf(a) * r}, d{-sinf(a + .5f) * w, 0, cosf(a + .5f) * w}, u{cosf(a) * .3f, w * .9f, sinf(a) * .3f};
        k.face(c - d - u, c + d - u, c + d + u, c - d + u, lf);
        if (lod == 0 && i % 3 == 0) k.cyl({.1f, 2.3f, 0}, c, .09f, .03f, 4, bk, false, false);
      }
      if (lod == 2) k.cyl({0, 0, 0}, {0, 3, 0}, .28f, .2f, 4, bk, false, false);
      break;
    }
    case Prop::BUSH: case Prop::REED: {
      const Mat f = K::m(L_BUSH, p == Prop::REED ? rgb(255, 214, 150) : 0xFFFF, true);
      const float h = p == Prop::REED ? 1.25f : .85f, w = p == Prop::REED ? .45f : .75f;
      for (int i = 0; i < (lod ? 1 : 3); ++i) { const float a = i * PI / 3 + .3f; const V3 d{cosf(a) * w, 0, sinf(a) * w}; k.face(d * -1, d, d + V3{0, h, 0}, d * -1 + V3{0, h, 0}, f); }
      break;
    }
    case Prop::ROCK0: case Prop::ROCK1: {
      const bool big = p == Prop::ROCK1;
      Rng q(big ? 31 : 21);
      const int n = lod ? 6 : 9, m = lod ? 3 : 5;
      const V3 s = big ? V3{1.7f, 2.0f, 1.45f} : V3{.9f, 1.0f, .8f};
      std::vector<V3> g((size_t)((n + 1) * (m + 1)));
      for (int j = 0; j <= m; ++j) for (int i = 0; i <= n; ++i) { const float a = 2 * PI * (i % n) / n, e = (float)j / m * P2, w = 1 + .44f * (jag(i % n, j, 7u + big) - .5f); g[(size_t)(j * (n + 1) + i)] = {cosf(a) * cosf(e) * s.x * w, sinf(e) * s.y * (j == m ? 1 : w) - .15f, -sinf(a) * cosf(e) * s.z * w}; }
      k.b.mat = K::m(L_ROCK);
      for (int j = 0; j < m; ++j) for (int i = 0; i < n; ++i) k.b.quad(g[(size_t)(j * (n + 1) + i)], g[(size_t)(j * (n + 1) + i + 1)], g[(size_t)((j + 1) * (n + 1) + i + 1)], g[(size_t)((j + 1) * (n + 1) + i)], {i * 2.f / n, 1.f - (float)j / m}, {(i + 1) * 2.f / n, 1.f - (float)j / m}, {(i + 1) * 2.f / n, 1 - (j + 1.f) / m}, {i * 2.f / n, 1 - (j + 1.f) / m});
      return k.b.finish(28);
    }
    case Prop::LOG: k.cyl({-1.7f, .26f, 0}, {1.7f, .24f, .1f}, .29f, .23f, 8, K::m(L_BARK), true, true), k.cyl({.5f, .4f, 0}, {.8f, .9f, .2f}, .06f, .03f, 4, K::m(L_BARK)); break;
    case Prop::STUMP: k.cyl({0, -.1f, 0}, {0, .5f, 0}, .40f, .30f, 8, K::m(L_BARK), false, false), k.cyl({0, .48f, 0}, {0, .5f, 0}, .30f, .30f, 8, beam); break;
    case Prop::POLE: {
      k.cyl({0, -.4f, 0}, {0, 8.8f, 0}, .15f, .10f, 6, dark, false, true, 2), k.box(0, 8.0f, 0, 2.2f, .12f, .12f, dark, 0, 0);
      if (lod == 0) for (float x : {-.95f, -.35f, .35f, .95f}) k.cyl({x, 8.12f, 0}, {x, 8.32f, 0}, .035f, .05f, 5, white);
      break;
    }
    case Prop::LAMPPOST: {
      k.cyl({0, 0, 0}, {0, .5f, 0}, .11f, .07f, 7, iron, false, false), k.cyl({0, .5f, 0}, {0, 3.6f, 0}, .05f, .04f, 6, iron, false, false);
      const V2 L[4] = {{.09f, 3.62f}, {.19f, 4.02f}, {.21f, 4.04f}, {.02f, 4.30f}};
      k.lathe(L + 2, 2, 6, iron);
      Mat g = K::lit(rgb(255, 226, 160)); g.em = EM_NIGHT, g.unlit = false;
      k.lathe(L, 2, 6, g);
      break;
    }
    case Prop::BENCH: for (float x : {-.7f, .7f}) k.box(x, 0, 0, .10f, .42f, .42f, stone, .8f); k.box(0, .42f, .02f, 1.7f, .06f, .44f, wood, 1.7f, 0), k.box(0, .60f, -.20f, 1.7f, .22f, .04f, wood, 1.7f, 0); break;
    case Prop::WELL: {
      const V2 L[4] = {{1.0f, 0}, {.98f, .85f}, {.74f, .87f}, {.70f, .1f}};
      for (int i = 0; i < 12; ++i) { const float a = 2 * PI * i / 12, c = 2 * PI * (i + 1) / 12; auto Q = [&](float t, V2 r) { return V3{cosf(t) * r.u, r.v, -sinf(t) * r.u}; }; for (int j = 0; j < 3; ++j) k.face(Q(a, L[j]), Q(c, L[j]), Q(c, L[j + 1]), Q(a, L[j + 1]), stone, {i * .25f, j * .4f}, {(i + 1) * .25f, j * .4f + .5f}); }
      k.cyl({0, .1f, 0}, {0, .12f, 0}, .7f, .7f, 10, black);
      for (float x : {-.92f, .92f}) k.box(x, .8f, 0, .12f, 1.5f, .12f, beam);
      k.cyl({-.95f, 2.05f, 0}, {.95f, 2.05f, 0}, .08f, .08f, 6, dark), k.face({-1.2f, 2.15f, .8f}, {1.2f, 2.15f, .8f}, {1.2f, 2.75f, 0}, {-1.2f, 2.75f, 0}, K::m(L_SLATE, 0xFFFF, true)), k.face({1.2f, 2.15f, -.8f}, {-1.2f, 2.15f, -.8f}, {-1.2f, 2.75f, 0}, {1.2f, 2.75f, 0}, K::m(L_SLATE, 0xFFFF, true));
      break;
    }
    case Prop::CROSS: k.box(0, 0, 0, 1.2f, .3f, 1.2f, stone, 1.5f), k.box(0, .3f, 0, .8f, .3f, .8f, stone, 1.5f), k.box(0, .6f, 0, .24f, 2.6f, .22f, conc, 2), k.box(0, 2.35f, 0, 1.1f, .22f, .2f, conc, 2, 0); break;
    case Prop::FENCE: for (float x : {-1.45f, 0.f}) k.box(x, -.2f, 0, .10f, 1.35f, .10f, beam); for (float y : {.45f, .90f}) k.box(0, y, .06f, 3.0f, .11f, .04f, beam, 3, 0); break;
    case Prop::WALL3: k.box(0, -.4f, 0, 3.02f, 1.45f, .50f, stone, 2.2f), k.box(0, 1.05f, 0, 3.02f, .12f, .60f, K::m(L_CONCRETE, rgb(220, 214, 204)), 2.2f, 0); break;
    case Prop::SIGNPOST: k.cyl({0, -.2f, 0}, {0, 2.2f, 0}, .035f, .035f, 5, steel), k.box(0, 1.55f, .04f, 1.55f, .42f, .03f, steel, 0, 0); break;   // el texto lo pone el mundo
    case Prop::BARREL: { const V2 L[7] = {{.27f, 0}, {.30f, .10f}, {.32f, .30f}, {.32f, .62f}, {.30f, .82f}, {.28f, .92f}, {.001f, .92f}}; k.lathe(L, 7, 10, rust); break; }
    case Prop::CRATE: k.box(0, 0, 0, .8f, .78f, .8f, wood, .9f), k.box(0, .70f, 0, .84f, .07f, .84f, beam, 0, 0), k.box(0, .02f, 0, .84f, .07f, .84f, beam, 0, 0); break;
    case Prop::WOODPILE: { const Mat bk = K::m(L_BARK); if (lod) { k.box(0, 0, 0, 2.2f, 1.05f, .7f, bk, .6f); break; } for (int j = 0; j < 5; ++j) for (int i = 0; i < 10 - (j & 1); ++i) k.cyl({-.98f + i * .218f + (j & 1) * .11f, .11f + j * .195f, -.35f}, {-.98f + i * .218f + (j & 1) * .11f, .11f + j * .195f, .35f}, .11f, .11f, 5, bk, true, true); break; }
    case Prop::VAN: case Prop::JEEP: {
      const bool van = p == Prop::VAN;
      const Mat body = K::m(L_CARBODY, van ? rgb(196, 196, 186) : rgb(70, 92, 74)), gl = K::m(L_NONE, rgb(36, 46, 56)), ty = K::m(L_NONE, rgb(26, 26, 28));
      const float W = van ? .86f : .84f, z0 = -2.0f, z1 = 2.0f, hood = van ? 1.35f : .95f, top = van ? 1.95f : 1.78f;
      // Perfil lateral: puntos (z, y) en orden
      const V2 S[9] = {{z0, .45f}, {z1, .45f}, {z1 + .06f, .75f}, {z1 - .06f, van ? 1.02f : 1.02f}, {hood, van ? 1.12f : 1.08f}, {hood - .55f, top - .05f}, {hood - .75f, top}, {z0 + .1f, top}, {z0 - .03f, 1.1f}};
      k.b.mat = body;
      for (int i = 1; i + 1 < 9; ++i) for (float x : {-1.f, 1.f}) { const V3 a{x * W, S[0].v, S[0].u}, c{x * W, S[i].v, S[i].u}, d{x * W, S[i + 1].v, S[i + 1].u}; if (x > 0) k.b.tri(a, d, c, {0, 1}, {.5f, 0}, {1, 1}); else k.b.tri(a, c, d, {0, 1}, {1, 1}, {.5f, 0}); }
      for (int i = 1; i < 9; ++i) { const V2 a = S[i], c = S[(i + 1) % 9]; k.face({W, a.v, a.u}, {W, c.v, c.u}, {-W, c.v, c.u}, {-W, a.v, a.u}, i == 4 ? gl : body, {0, 0}, {1, .5f}); }
      for (float x : {-1.f, 1.f}) for (int i = 0; i < (van ? 1 : 2); ++i) { const float a = i ? -1.6f : -.10f, c = i ? -.35f : hood - .62f; V3 q[4] = {{x * (W + .008f), 1.14f, a}, {x * (W + .008f), 1.14f, c + .30f * !i}, {x * (W + .008f), top - .14f, c - .08f}, {x * (W + .008f), top - .14f, a}}; if (x > 0) std::swap(q[0], q[1]), std::swap(q[2], q[3]); k.face(q[0], q[1], q[2], q[3], gl); }
      k.face({-W * .8f, 1.2f, z0 - .045f}, {-W * .8f, top - .15f, z0 + .09f}, {W * .8f, top - .15f, z0 + .09f}, {W * .8f, 1.2f, z0 - .045f}, gl);
      for (float x : {-1.f, 1.f}) {
        for (float z : {-1.3f, 1.28f}) { k.cyl({x * (W - .16f), .33f, z}, {x * (W + .02f), .33f, z}, .33f, .33f, 10, ty, true, true); if (!lod) k.cyl({x * (W + .015f), .33f, z}, {x * (W + .03f), .33f, z}, .18f, .16f, 8, steel); }
        k.box(x * .62f, .72f, z1 + .035f, .24f, .17f, .05f, K::m(L_NONE, rgb(226, 224, 206)), 0, 0), k.box(x * .70f, .80f, z0 - .03f, .14f, .22f, .04f, K::m(L_NONE, rgb(150, 30, 26)), 0, 0);
      }
      k.box(0, .42f, z1 + .06f, 1.7f, .18f, .10f, iron, 0, 0), k.box(0, .42f, z0 - .05f, 1.7f, .18f, .10f, iron, 0, 0);
      if (!van) k.box(0, top, -.2f, .9f, .10f, .22f, K::m(L_NONE, rgb(50, 90, 190)), 0, 0), k.box(0, .74f, z1 + .05f, .7f, .2f, .04f, black, 0, 0);
      break;
    }
    case Prop::BOAT: {
      Mat w = K::m(L_PLANKS, rgb(150, 170, 176), true);
      const int n = lod ? 5 : 9;
      auto Q = [&](int i, int s) { const float t = (float)i / (n - 1) * 2 - 1, wd = .72f * sqrtf(fmaxf(0, 1 - powf(fabsf(t), 3.f))), y = .14f * t * t; return s == 0 ? V3{0, y, t * 2} : V3{s * wd, .55f + y * 1.4f, t * 2.1f}; };
      for (int i = 0; i + 1 < n; ++i) for (int s : {-1, 1}) { const V3 a = Q(i, 0), c = Q(i + 1, 0), d = Q(i + 1, s), e = Q(i, s); if (s > 0) k.face(c, a, e, d, w); else k.face(a, c, d, e, w); }
      for (float z : {-.7f, .5f}) k.box(0, .36f, z, 1.2f, .05f, .26f, wood, 1, 0);
      break;
    }
    case Prop::HAY: k.cyl({-.55f, .65f, 0}, {.55f, .65f, 0}, .65f, .65f, 12, K::m(L_FIELD), true, true); break;
    case Prop::CART: k.box(0, .7f, 0, 1.3f, .08f, 2.2f, wood, 1.5f, 0); for (float x : {-.66f, .66f}) k.box(x, .78f, 0, .05f, .4f, 2.2f, wood, 1.5f, 0), k.cyl({x * 1.12f, .55f, -.1f}, {x * 1.2f, .55f, -.1f}, .55f, .55f, 12, beam, true, true); for (float x : {-.4f, .4f}) k.cyl({x, .72f, 1.1f}, {x, .4f, 2.4f}, .04f, .035f, 5, beam); break;
    case Prop::TOWER: {   // torreta de celosia de la linea electrica
      const Mat st = K::m(L_NONE, rgb(96, 102, 106), true);
      for (int s = 0; s < 4; ++s) { const float a = P2 * s + PI / 4, c = a + P2; auto Q = [&](float t, float y) { const float r = mix(1.6f, .28f, clampf(y / 11, 0, 1)); return V3{cosf(t) * r, y, sinf(t) * r}; }; k.cyl(Q(a, 0), Q(a, 14), .06f, .04f, 4, st, false, false); if (lod < 2) for (int j = 0; j < 7; ++j) k.cyl(Q(a, j * 1.9f), Q(c, j * 1.9f + 1.9f), .03f, .03f, 3, st, false, false), k.cyl(Q(c, j * 1.9f), Q(a, j * 1.9f + 1.9f), .03f, .03f, 3, st, false, false); }
      for (float y : {10.4f, 12.6f}) k.box(0, y, 0, 5.0f, .10f, .12f, st, 0, 0), k.cyl({-2.5f, y, 0}, {0, y + .9f, 0}, .03f, .03f, 3, st, false, false), k.cyl({2.5f, y, 0}, {0, y + .9f, 0}, .03f, .03f, 3, st, false, false);
      break;
    }
    // ---- Muebles -------------------------------------------------------------------------------------
    case Prop::TABLE: k.box(0, .72f, 0, 1.24f, .05f, .84f, wood, 1.3f, 0); for (float x : {-.54f, .54f}) for (float z : {-.34f, .34f}) k.box(x, 0, z, .06f, .72f, .06f, beam); break;
    case Prop::RTABLE: k.cyl({0, .74f, 0}, {0, .77f, 0}, .40f, .40f, 12, K::m(L_NONE, rgb(196, 190, 180)), true, true), k.cyl({0, .04f, 0}, {0, .74f, 0}, .035f, .035f, 6, iron, false, false), k.cyl({0, 0, 0}, {0, .05f, 0}, .24f, .06f, 8, iron); break;
    case Prop::CHAIR: k.box(0, .43f, 0, .40f, .04f, .40f, wood, .6f, 0); for (float x : {-.17f, .17f}) { k.box(x, 0, .17f, .035f, .43f, .035f, beam), k.box(x, 0, -.18f, .035f, .92f, .035f, beam); } k.box(0, .62f, -.18f, .34f, .07f, .025f, beam, 0, 0), k.box(0, .80f, -.18f, .34f, .09f, .025f, beam, 0, 0); break;
    case Prop::STOOL: k.cyl({0, .68f, 0}, {0, .73f, 0}, .17f, .17f, 9, K::m(L_NONE, rgb(104, 40, 36)), true, true), k.cyl({0, 0, 0}, {0, .68f, 0}, .025f, .025f, 5, steel, false, false), k.cyl({0, 0, 0}, {0, .03f, 0}, .18f, .16f, 9, steel); break;
    case Prop::COUNTER: k.box(0, 0, 0, 1.0f, 1.02f, .52f, K::m(L_PLANKS, rgb(196, 170, 150)), 1), k.box(0, 1.02f, .02f, 1.0f, .06f, .68f, K::m(L_BEAM, rgb(230, 190, 160)), 0, 0); if (!lod) k.cyl({-.5f, .16f, .36f}, {.5f, .16f, .36f}, .02f, .02f, 5, brass); break;
    case Prop::BOTTLES: k.box(0, 0, 0, 1.0f, .9f, .32f, wood, 1), k.box(0, .9f, -.12f, 1.0f, 1.2f, .06f, K::m(L_BOTTLES), 0, 0), k.box(0, 2.08f, -.05f, 1.02f, .05f, .26f, beam, 0, 0); break;
    case Prop::STOVE: { k.cyl({0, .18f, 0}, {0, .85f, 0}, .30f, .30f, 10, iron, true, true), k.cyl({0, .85f, 0}, {0, 2.6f, 0}, .07f, .07f, 6, iron, false, false); for (int i = 0; i < 3; ++i) k.box(sinf(i * 2.1f) * .22f, 0, cosf(i * 2.1f) * .22f, .05f, .2f, .05f, iron); k.box(0, .34f, .285f, .22f, .20f, .04f, K::lit(rgb(255, 130, 40)), 0, 0); break; }
    case Prop::SINK: k.box(0, 0, 0, 1.2f, .84f, .56f, K::m(L_PLANKS, rgb(170, 190, 180)), 1), k.box(0, .84f, 0, 1.24f, .06f, .60f, K::m(L_NONE, rgb(180, 178, 170)), 0, 0), k.box(.22f, .892f, .02f, .5f, .012f, .36f, K::m(L_NONE, rgb(92, 94, 94)), 0, 0), k.cyl({.22f, .9f, -.22f}, {.22f, 1.12f, -.22f}, .015f, .015f, 5, steel), k.cyl({.22f, 1.12f, -.22f}, {.22f, 1.10f, -.06f}, .015f, .013f, 5, steel); break;
    case Prop::BED: k.box(0, .12f, 0, 1.05f, .22f, 1.95f, beam), k.box(0, .34f, .02f, 1.0f, .20f, 1.88f, K::m(L_LIME, rgb(230, 224, 214)), 1.4f), k.box(0, .40f, .34f, 1.08f, .17f, 1.26f, K::m(L_QUILT), 1), k.box(0, .52f, -.72f, .72f, .13f, .36f, white, 0, 0), k.box(0, 0, -.98f, 1.1f, 1.15f, .05f, wood, 1.2f), k.box(0, 0, .98f, 1.1f, .62f, .05f, wood, 1.2f); break;
    case Prop::WARDROBE: k.box(0, .08f, 0, 1.2f, 2.0f, .58f, K::m(L_PLANKS, rgb(170, 130, 110)), 1.6f), k.box(0, 2.08f, 0, 1.28f, .07f, .64f, beam, 0, 0), k.box(0, .12f, .292f, .02f, 1.9f, .01f, black, 0, 0); for (float x : {-.08f, .08f}) k.box(x, 1.0f, .30f, .03f, .10f, .03f, brass, 0, 0); break;
    case Prop::DRESSER: k.box(0, .06f, 0, 1.0f, .84f, .46f, K::m(L_PLANKS, rgb(190, 150, 120)), 1), k.box(0, .90f, 0, 1.06f, .04f, .50f, beam, 0, 0); for (int j = 0; j < 3; ++j) k.box(0, .30f + j * .27f, .232f, .94f, .012f, .01f, black, 0, 0), k.box(0, .18f + j * .27f, .24f, .10f, .025f, .03f, brass, 0, 0); break;
    case Prop::SOFA: case Prop::ARMCHAIR: { const float w = p == Prop::SOFA ? 1.9f : .84f; const Mat c = K::m(L_CLOTH, p == Prop::SOFA ? rgb(92, 104, 84) : rgb(128, 72, 58)); k.box(0, .10f, .02f, w, .32f, .80f, c, 1), k.box(0, .40f, -.32f, w, .50f, .18f, c, 1); for (float x : {-1.f, 1.f}) k.box(x * (w / 2 - .08f), .12f, .02f, .17f, .50f, .82f, c, 1); k.box(0, .42f, .06f, w - .34f, .10f, .60f, K::m(L_CLOTH, p == Prop::SOFA ? rgb(108, 120, 98) : rgb(146, 86, 68)), 1); break; }
    case Prop::BOOKCASE: k.box(0, 0, -.13f, 1.0f, 2.0f, .06f, wood), k.face({-.46f, .06f, .10f}, {.46f, .06f, .10f}, {.46f, .98f, .10f}, {-.46f, .98f, .10f}, K::m(L_BOOKS)), k.face({-.46f, 1.0f, .10f}, {.46f, 1.0f, .10f}, {.46f, 1.92f, .10f}, {-.46f, 1.92f, .10f}, K::m(L_BOOKS), {.3f, 0}, {1.3f, 1}); for (float x : {-.48f, .48f}) k.box(x, 0, 0, .05f, 2.0f, .32f, beam); for (float y : {0.f, .97f, 1.93f}) k.box(0, y, 0, .95f, .05f, .32f, beam, 0, 0); break;
    case Prop::DESK: k.box(0, .72f, 0, 1.4f, .05f, .72f, K::m(L_PLANKS, rgb(180, 140, 110)), 1.4f, 0); for (float x : {-1.f, 1.f}) k.box(x * .50f, 0, 0, .36f, .72f, .64f, K::m(L_PLANKS, rgb(160, 124, 100)), 1); if (!lod) for (int j = 0; j < 3; ++j) for (float x : {-1.f, 1.f}) k.box(x * .50f, .12f + j * .22f, .33f, .09f, .02f, .02f, brass, 0, 0); break;
    case Prop::PICTURE0: case Prop::PICTURE1: case Prop::PICTURE2: case Prop::PICTURE3: { const int i = (int)p - (int)Prop::PICTURE0; const float w = i == 3 ? .55f : .28f, h = i == 3 ? .42f : i == 2 ? .30f : .22f; k.face({-w, -h, .03f}, {w, -h, .03f}, {w, h, .03f}, {-w, h, .03f}, K::m(L_POSTER), {i * .25f, 0}, {i * .25f + .25f, 1}); k.box(0, -h, .012f, w * 2, h * 2, .03f, beam, 0, Builder::SKIP_PZ | Builder::SKIP_NZ); break; }
    case Prop::CLOCK: k.box(0, 0, 0, .46f, .35f, .32f, K::m(L_PLANKS, rgb(150, 110, 90)), 1), k.box(0, .35f, 0, .34f, 1.05f, .26f, K::m(L_PLANKS, rgb(150, 110, 90)), 1), k.box(0, 1.40f, 0, .48f, .52f, .32f, K::m(L_PLANKS, rgb(150, 110, 90)), 1), k.face({-.17f, 1.48f, .165f}, {.17f, 1.48f, .165f}, {.17f, 1.82f, .165f}, {-.17f, 1.82f, .165f}, K::m(L_DIALS), {0, .06f}, {.166f, .56f}), k.box(0, .55f, .135f, .10f, .62f, .01f, brass, 0, 0); break;
    case Prop::RADIO: k.box(0, 0, 0, .46f, .28f, .20f, K::m(L_PLANKS, rgb(170, 110, 80)), .5f, 0), k.face({-.20f, .05f, .102f}, {.02f, .05f, .102f}, {.02f, .23f, .102f}, {-.20f, .23f, .102f}, K::m(L_KNIT, rgb(150, 130, 100))), k.box(.12f, .16f, .10f, .17f, .06f, .008f, K::lit(rgb(255, 190, 90)), 0, 0); for (float x : {.07f, .17f}) k.cyl({x, .08f, .10f}, {x, .08f, .125f}, .022f, .02f, 7, brass); break;
    case Prop::PHONE: k.box(0, 0, 0, .20f, .08f, .19f, black, 0, 0), k.box(0, .09f, -.02f, .24f, .05f, .06f, black, 0, 0), k.cyl({0, .07f, .04f}, {0, .095f, .06f}, .055f, .05f, 8, white); break;
    case Prop::TLAMP: { const V2 L[2] = {{.13f, .28f}, {.08f, .46f}}; k.cyl({0, 0, 0}, {0, .03f, 0}, .08f, .07f, 7, brass), k.cyl({0, .03f, 0}, {0, .30f, 0}, .014f, .014f, 5, brass); Mat s = K::lit(rgb(255, 214, 140)); s.em = EM_NIGHT, s.unlit = false; k.lathe(L, 2, 9, s); break; }
    case Prop::CLAMP: { const V2 L[3] = {{.20f, -.30f}, {.12f, -.18f}, {.02f, -.14f}}; k.cyl({0, -.16f, 0}, {0, 0, 0}, .008f, .008f, 3, black, false, false); k.b.mat = K::m(L_NONE, rgb(70, 88, 80), true); k.lathe(L, 3, 9, K::m(L_NONE, rgb(70, 88, 80), true)); const V2 G[3] = {{.001f, -.33f}, {.055f, -.29f}, {.03f, -.22f}}; k.lathe(G, 3, 6, K::lit(rgb(255, 232, 176))); break; }
    case Prop::CANDIL: { const V2 L[4] = {{.075f, 0}, {.085f, .05f}, {.04f, .08f}, {.035f, .10f}}, G[4] = {{.045f, .10f}, {.062f, .15f}, {.045f, .23f}, {.035f, .24f}}, C[2] = {{.05f, .24f}, {.012f, .30f}}; k.lathe(L, 4, 8, brass); Mat g = K::lit(rgb(255, 190, 92)); g.em = EM_NIGHT, g.unlit = false; k.lathe(G, 4, 8, g), k.lathe(C, 2, 8, brass); if (!lod) for (int i = 0; i < 6; ++i) { const float a = PI * i / 6, c = PI * (i + 1) / 6; k.cyl({cosf(a) * .08f, .24f + sinf(a) * .15f, 0}, {cosf(c) * .08f, .24f + sinf(c) * .15f, 0}, .005f, .005f, 3, iron, false, false); } break; }
    case Prop::RUG: k.box(0, .004f, 0, 1.9f, .012f, 1.25f, K::m(L_QUILT, rgb(200, 150, 140)), 0); break;
    case Prop::MIRROR: k.box(0, -.45f, .015f, .62f, .92f, .04f, beam, 0, 0), k.face({-.26f, -.40f, .037f}, {.26f, -.40f, .037f}, {.26f, .42f, .037f}, {-.26f, .42f, .037f}, K::m(L_NONE, rgb(96, 110, 118))); break;
    case Prop::TV: k.box(0, 0, 0, .60f, .45f, .42f, wood, 1), k.box(0, .45f, 0, .62f, .50f, .44f, K::m(L_PLANKS, rgb(130, 90, 70)), 1, 0), k.box(-.06f, .50f, .222f, .42f, .38f, .02f, K::m(L_NONE, rgb(52, 60, 58)), 0, 0); break;
    case Prop::COFFEE: k.box(0, 0, 0, .56f, .42f, .40f, steel, 0, 0), k.box(0, .42f, 0, .60f, .08f, .44f, K::m(L_NONE, rgb(140, 44, 36)), 0, 0); for (float x : {-.14f, .14f}) k.cyl({x, .16f, .20f}, {x, .16f, .33f}, .018f, .015f, 5, black); break;
    case Prop::FIREPLACE: for (float x : {-.7f, .7f}) k.box(x, 0, 0, .30f, 1.15f, .66f, stone, 1.5f); k.box(0, 1.15f, .04f, 1.8f, .14f, .78f, beam, 0, 0), k.box(0, 1.29f, -.10f, 1.3f, 1.5f, .46f, stone, 1.5f), k.box(0, 0, -.28f, 1.1f, 1.15f, .06f, black), k.box(0, .02f, 0, .6f, .12f, .3f, K::m(L_BARK), .5f), k.box(0, .12f, .02f, .40f, .05f, .22f, K::lit(rgb(255, 110, 36)), 0, 0); break;
    case Prop::TUB: { const V2 L[4] = {{.34f, 0}, {.42f, .52f}, {.39f, .53f}, {.33f, .30f}}; Mat z = steel; z.twoSided = true; k.lathe(L, 4, 12, z), k.cyl({0, .38f, 0}, {0, .40f, 0}, .36f, .36f, 10, K::m(L_WATER)); break; }
    // ---- Central y servicio ----------------------------------------------------------------------------
    case Prop::TURBINE: { const V2 L[8] = {{1.9f, 0}, {1.9f, .55f}, {1.6f, .70f}, {1.55f, 1.35f}, {1.25f, 1.60f}, {.55f, 1.70f}, {.50f, 2.15f}, {.001f, 2.2f}}; k.lathe(L, 8, 16, panel); if (lod < 2) { for (int i = 0; i < 10; ++i) { const float a = 2 * PI * i / 10; k.box(cosf(a) * 1.72f, .55f, sinf(a) * 1.72f, .10f, .13f, .10f, steel); } k.box(0, .70f, 1.60f, .7f, .5f, .10f, K::m(L_DIALS), 0, 0); } break; }
    case Prop::GENSET: k.box(0, .10f, 0, 1.0f, .52f, .60f, K::m(L_PANEL, rgb(255, 160, 110)), 1), k.box(0, .62f, 0, .8f, .12f, .4f, iron), k.cyl({.35f, .74f, .1f}, {.35f, 1.0f, .1f}, .03f, .03f, 5, steel), k.box(-.28f, .22f, .305f, .30f, .24f, .02f, K::m(L_DIALS), 0, 0); for (float x : {-.4f, .4f}) k.box(x, 0, 0, .08f, .12f, .62f, black); break;
    case Prop::PANEL: k.box(0, 0, 0, 1.6f, .85f, .60f, panel, 1.4f), k.face({-.8f, .85f, .30f}, {.8f, .85f, .30f}, {.8f, 1.15f, -.05f}, {-.8f, 1.15f, -.05f}, K::m(L_DIALS)), k.box(0, .85f, -.18f, 1.6f, 1.05f, .24f, K::m(L_DIALS), 0, Builder::SKIP_PY | Builder::SKIP_NY), k.box(0, 1.90f, -.18f, 1.64f, .04f, .28f, iron, 0, 0); break;
    case Prop::VALVE: k.cyl({0, 0, 0}, {0, .95f, 0}, .09f, .07f, 7, rust, false, true), k.cyl({0, .95f, 0}, {0, 1.12f, 0}, .025f, .025f, 5, steel); { const Mat r = K::m(L_NONE, rgb(166, 44, 34)); for (int i = 0; i < 10; ++i) { const float a = 2 * PI * i / 10, c = 2 * PI * (i + 1) / 10; k.cyl({cosf(a) * .26f, 1.1f, sinf(a) * .26f}, {cosf(c) * .26f, 1.1f, sinf(c) * .26f}, .02f, .02f, 4, r, false, false); } for (int i = 0; i < 3; ++i) k.cyl({cosf(i * 2.09f) * .26f, 1.1f, sinf(i * 2.09f) * .26f}, {0, 1.1f, 0}, .014f, .014f, 3, r, false, false); } break;
    case Prop::CABINET: k.box(0, 0, 0, .9f, 1.9f, .48f, panel, 1.2f, 0), k.face({-.36f, 1.05f, .245f}, {.36f, 1.05f, .245f}, {.36f, 1.65f, .245f}, {-.36f, 1.65f, .245f}, K::m(L_DIALS), {0, 0}, {.5f, 1}), k.face({-.30f, .62f, .245f}, {.30f, .62f, .245f}, {.30f, .74f, .245f}, {-.30f, .74f, .245f}, K::m(L_SIGNS), {0, .5f}, {1, .625f}); break;
    case Prop::TRAFO: k.box(0, .2f, 0, 1.5f, 1.3f, 1.1f, panel, 1.4f); for (int i = -3; i <= 3; ++i) k.box(i * .2f, .35f, 0, .05f, 1.0f, 1.36f, iron); for (float x : {-.45f, 0.f, .45f}) k.cyl({x, 1.5f, 0}, {x, 1.95f, 0}, .08f, .04f, 6, white); k.box(0, 0, 0, 1.6f, .2f, 1.2f, conc, 1.5f); break;
    case Prop::FLOOD: k.cyl({0, 0, 0}, {0, 3.3f, 0}, .05f, .04f, 6, iron, false, false), k.cyl({0, 0, 0}, {0, .06f, 0}, .26f, .22f, 8, iron), k.box(0, 3.3f, .02f, .55f, .36f, .22f, iron, 0, 0); { Mat g = K::lit(rgb(255, 244, 214)); g.em = EM_NIGHT, g.unlit = false; k.face({-.24f, 3.34f, .135f}, {.24f, 3.34f, .135f}, {.24f, 3.62f, .135f}, {-.24f, 3.62f, .135f}, g); } break;
    case Prop::LEVER: k.box(0, 0, 0, .26f, .75f, .26f, panel, 1, 0), k.cyl({0, .72f, 0}, {0, 1.10f, .18f}, .018f, .018f, 5, steel), k.cyl({0, 1.08f, .17f}, {0, 1.16f, .21f}, .032f, .032f, 7, K::m(L_NONE, rgb(180, 40, 32)), true, true); break;
    case Prop::RAIL: for (float x : {-1.f, 0.f}) k.box(x, 0, 0, .05f, 1.0f, .05f, iron); for (float y : {.5f, 1.0f}) k.box(0, y, 0, 2.0f, .045f, .045f, iron, 0, 0); break;
    case Prop::PIPE: k.cyl({-1.5f, 0, 0}, {1.5f, 0, 0}, .22f, .22f, 8, rust, true, true, 1.5f), k.cyl({-.08f, 0, 0}, {.08f, 0, 0}, .28f, .28f, 8, steel, true, true); break;
    // ---- Iglesia y cementerio ---------------------------------------------------------------------------
    case Prop::PEW: k.box(0, .42f, 0, 2.2f, .05f, .36f, wood, 2, 0), k.box(0, .45f, -.18f, 2.2f, .48f, .05f, wood, 2, 0); for (float x : {-1.f, 0.f, 1.f}) k.box(x * 1.05f, 0, 0, .06f, .92f, .42f, beam); break;
    case Prop::ALTAR: k.box(0, 0, 0, 2.0f, .95f, .8f, stone, 1.6f), k.box(0, .95f, 0, 2.3f, .12f, 1.0f, conc, 1.6f, 0); break;
    case Prop::BELL: { const V2 L[6] = {{.62f, 0}, {.52f, .14f}, {.40f, .42f}, {.34f, .70f}, {.20f, .84f}, {.001f, .88f}}; Mat c = K::m(L_RUST, rgb(190, 220, 190), true); k.lathe(L, 6, 12, c), k.box(0, .86f, 0, 1.4f, .16f, .18f, beam, 0, 0), k.cyl({0, .5f, 0}, {0, -.04f, 0}, .03f, .06f, 5, iron); break; }
    case Prop::GRAVE: k.box(0, -.1f, 0, .6f, .85f, .14f, conc, 1), k.cyl({0, .75f, -.07f}, {0, .75f, .07f}, .30f, .30f, 10, conc, true, true); break;
    case Prop::CANDLES: k.box(0, 0, 0, .6f, .7f, .3f, iron); for (int i = 0; i < 6; ++i) { const float x = -.22f + (i % 3) * .22f, z = i < 3 ? .07f : -.07f, h = .10f + .05f * (i * 5 % 4); k.cyl({x, .7f, z}, {x, .7f + h, z}, .025f, .024f, 5, white); } break;
    // ---- Cosas que se recogen -----------------------------------------------------------------------------
    case Prop::BATTERY: for (int i = 0; i < 2; ++i) k.cyl({-.05f + i * .07f, 0, 0}, {-.05f + i * .07f, .10f, 0}, .026f, .026f, 7, K::m(L_NONE, rgb(196, 74, 40))), k.cyl({-.05f + i * .07f, .10f, 0}, {-.05f + i * .07f, .125f, 0}, .026f, .026f, 7, brass); break;
    case Prop::FLAREBOX: for (int i = 0; i < 3; ++i) k.cyl({-.14f, .03f + (i == 2) * .045f, -.03f + (i % 2) * .06f + (i == 2) * .03f}, {.14f, .03f + (i == 2) * .045f, -.03f + (i % 2) * .06f + (i == 2) * .03f}, .024f, .024f, 6, K::m(L_NONE, rgb(214, 50, 36)), true, true); break;
    case Prop::DOC: k.box(0, 0, 0, .22f, .015f, .30f, K::m(L_NONE, rgb(120, 84, 56)), 0, 0), k.face({-.10f, .017f, .14f}, {.10f, .017f, .14f}, {.10f, .017f, -.14f}, {-.10f, .017f, -.14f}, K::m(L_PAPER)); break;
    case Prop::PAGE: k.face({-.10f, .012f, .14f}, {.10f, .006f, .14f}, {.11f, .010f, -.14f}, {-.10f, .02f, -.14f}, K::m(L_PAPER, 0xFFFF, true)); break;
    case Prop::KEY: k.cyl({0, .02f, .05f}, {0, .02f, -.08f}, .008f, .008f, 5, brass, true, true), k.cyl({0, .012f, .08f}, {0, .028f, .08f}, .035f, .035f, 8, brass, true, true), k.box(.018f, .012f, -.06f, .035f, .012f, .02f, brass, 0, 0); break;
    case Prop::PLATE: k.box(0, 0, 0, .34f, .02f, .16f, K::m(L_NONE, rgb(196, 160, 84)), 0, 0), k.box(0, .02f, 0, .28f, .004f, .03f, K::m(L_NONE, rgb(90, 64, 34)), 0, 0); break;
    case Prop::FUSE: k.cyl({-.09f, .04f, 0}, {.09f, .04f, 0}, .035f, .035f, 7, white, true, true); for (float x : {-.09f, .09f}) k.cyl({x - .02f, .04f, 0}, {x + .02f, .04f, 0}, .04f, .04f, 7, brass, true, true); break;
    case Prop::PHOTO: k.face({-.11f, .01f, .08f}, {.11f, .01f, .08f}, {.11f, .014f, -.08f}, {-.11f, .014f, -.08f}, K::m(L_POSTER, rgb(230, 210, 180), true), {.27f, .1f}, {.48f, .9f}); break;
    case Prop::PACK: k.box(0, 0, 0, .34f, .42f, .20f, K::m(L_CLOTH, rgb(196, 176, 60)), .5f, 0), k.box(0, .10f, .11f, .24f, .18f, .06f, K::m(L_CLOTH, rgb(170, 60, 44)), .5f, 0); break;
    case Prop::DOOR0: case Prop::DOOR1: case Prop::DOOR2: {   // bisagra en el origen, hoja hacia +X
      const Mat d = K::m(p == Prop::DOOR0 ? L_DOOR : p == Prop::DOOR1 ? L_DOOR2 : L_METALDOOR);
      k.face({0, .01f, .03f}, {kDoorW, .01f, .03f}, {kDoorW, kDoorH, .03f}, {0, kDoorH, .03f}, d), k.face({kDoorW, .01f, -.03f}, {0, .01f, -.03f}, {0, kDoorH, -.03f}, {kDoorW, kDoorH, -.03f}, d, {1, 0}, {0, 1});
      k.box(kDoorW / 2, .01f, 0, kDoorW, kDoorH - .01f, .06f, beam, 0, Builder::SKIP_PZ | Builder::SKIP_NZ);
      for (float z : {-.06f, .06f}) k.box(kDoorW - .10f, 1.0f, z, .10f, .03f, .03f, brass, 0, 0);
      break;
    }
    case Prop::Count: break;
  }
  return k.b.finish(38);
}
}  // namespace lb
