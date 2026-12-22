// Mobiliario urbano, vegetacion, puerto e industria.
#include "build_util.h"
#include "gp4/city.h"
#include "gp4/mesh.h"
namespace gp4 {
const char* const kPropName[(int)PropKind::Count] = {
    "lamp",  "lamp2",  "palm0", "palm1", "tree",  "tree2",   "pine", "bush", "bench",   "bin",  "hydrant", "signal", "stop",       "busstop",   "pole", "fence", "container",
    "tank",  "crane",  "umbrella", "fountain", "rock", "table", "sign", "chimney", "boat", "kiosk", "barrier", "pool",  "swing", "hedge", "lighthouse", "billboard", "cone"};
namespace {
constexpr float INV = 1 / 7.f;
const uint16_t GRAY = rgb(150, 154, 156), STEEL = rgb(70, 78, 82), WHITE = rgb(240, 240, 234), RED = rgb(206, 52, 46);
void stretch(Model& m, V3 k) {
  for (auto& p : m.parts) {
    for (auto& v : p.v) {
      v.p = {v.p.x * k.x, v.p.y * k.y, v.p.z * k.z};
      v.n = norm({v.n.x / k.x, v.n.y / k.y, v.n.z / k.z});
    }
    p.bound = computeBound(p.v);
  }
  Sphere s;
  float lo = 1e9f, hi = -1e9f, r = 0;
  for (auto& p : m.parts)
    for (auto& v : p.v) lo = fminf(lo, v.p.y), hi = fmaxf(hi, v.p.y);
  s.c = {0, (lo + hi) / 2, 0};
  for (auto& p : m.parts)
    for (auto& v : p.v) r = fmaxf(r, len(v.p - s.c));
  s.r = r;
  m.bound = s;
}
Mat lit(uint16_t c, uint8_t em) {
  Mat m;
  m.color = c;
  m.unlit = true;
  m.em = em;
  return m;
}
// Masa de hojas irregular.
void blob(Builder& b, V3 o, V3 R, int la, int lo, Rng& r, float uv = 3) {
  std::vector<V3> g((size_t)(la + 1) * lo);
  for (int i = 0; i <= la; ++i)
    for (int j = 0; j < lo; ++j) {
      const float p = PI * i / la, t = 2 * PI * j / lo, k = i == 0 || i == la ? 1.f : r.r(.84f, 1.14f);
      g[i * lo + j] = o + V3{sinf(p) * cosf(t) * k * R.x, -cosf(p) * k * R.y, sinf(p) * sinf(t) * k * R.z};
    }
  for (int i = 0; i < la; ++i)
    for (int j = 0; j < lo; ++j) {
      const int k = (j + 1) % lo;
      const V2 a{(j + 1) * uv / lo, i + 1.f}, c{j * uv / lo, i + 1.f}, d{j * uv / lo, (float)i}, e{(j + 1) * uv / lo, (float)i};
      if (i == 0)
        b.tri(g[j], g[(i + 1) * lo + j], g[(i + 1) * lo + k], c, d, e);
      else if (i == la - 1)
        b.tri(g[i * lo + k], g[i * lo + j], g[la * lo], a, c, d);
      else
        b.quad(g[i * lo + k], g[i * lo + j], g[(i + 1) * lo + j], g[(i + 1) * lo + k], a, c, d, e);
    }
}
void tree2(Builder& b, int lod) {  // copa alta y ovalada
  Rng r(21);
  b.mat = tex(T_BARK, rgb(226, 220, 214));
  b.tube({0, 0, 0}, {0, 3.4f, 0}, .2f, .12f, lod ? 4 : 7, false, false, .8f);
  b.mat = tex(T_LEAF, rgb(230, 240, 190));
  if (lod >= 2) {
    blob(b, {0, 5.2f, 0}, {1.9f, 3.f, 1.9f}, 3, 6, r);
    return;
  }
  const int n = lod ? 3 : 6;
  for (int i = 0; i < n; ++i) {
    const float t = (float)i / (n - 1), a = i * 2.4f, q = .85f * sinf(PI * mix(.15f, .95f, t));
    blob(b, {cosf(a) * q, 3.1f + t * 4.2f, sinf(a) * q}, V3{1.5f - .6f * t, 1.35f, 1.5f - .6f * t} * (lod ? 1.32f : 1.f), lod ? 3 : 4, lod ? 6 : 7, r);
  }
}
void pine(Builder& b, int lod) {
  Rng r(33);
  b.mat = tex(T_BARK);
  b.tube({0, 0, 0}, {0, 2.2f, 0}, .2f, .15f, lod ? 4 : 6, false, false, .8f);
  b.mat = tex(T_LEAF, rgb(164, 206, 176));
  const int n = lod == 0 ? 5 : lod == 1 ? 3 : 2, seg = lod == 0 ? 8 : lod == 1 ? 6 : 5;
  for (int i = 0; i < n; ++i) {
    const float t = (float)i / n, y = 1.4f + t * 6.6f, h = 8.2f / n + 1.f, R = mix(2.1f, .8f, t);
    std::vector<V3> ring;
    for (int j = 0; j < seg; ++j) {
      const float a = 2 * PI * j / seg + i * .4f, k = R * r.r(.82f, 1.16f);
      ring.push_back({cosf(a) * k, y + r.r(-.25f, .15f), sinf(a) * k});
    }
    const V3 top{0, y + h, 0}, in{0, y + .5f, 0};
    for (int j = 0; j < seg; ++j) {
      const V3 a = ring[j], c = ring[(j + 1) % seg];
      b.tri(c, a, top, {j + 1.f, 2}, {(float)j, 2}, {j + .5f, 0});
      if (lod == 0) b.tri(a, c, in, {j + 1.f, 1}, {(float)j, 1}, {j + .5f, 0});
    }
  }
}
void light(Builder& b, V3 c, float r, float dark) {  // charco de luz en el suelo; UV.u = intensidad
  Mat m;
  m.color = rgb(255, 210, 140);
  m.em = EM_ADD;
  b.mat = m;
  const int n = 10;
  for (int i = 0; i < n; ++i) {
    const float a = 2 * PI * i / n, d = 2 * PI * (i + 1) / n;
    auto P = [&](float t, float k) { return c + V3{cosf(t) * r * k, 0, sinf(t) * r * k}; };
    b.tri(c, P(d, .5f), P(a, .5f), {dark, 0}, {dark * .6f, 0}, {dark * .6f, 0});
    b.quad(P(a, .5f), P(d, .5f), P(d, 1), P(a, 1), {dark * .6f, 0}, {dark * .6f, 0}, {0, 0}, {0, 0});
  }
}
}  // namespace
Model buildLightPool() {
  Builder b;
  light(b, {0, 0, 0}, 1, .55f);
  return b.finish(20);
}
Model buildProp(PropKind kind, int lod) {
  Builder b;
  const int g = lod == 0 ? 8 : lod == 1 ? 6 : 4;
  auto post = [&](float x, float z, float h, float r, uint16_t c) {
    b.mat = flat(c);
    b.tube({x, 0, z}, {x, h, z}, r, r, lod ? 4 : 6, true, false);
  };
  switch (kind) {
    case PropKind::Palm0:
    case PropKind::Palm1: {
      Model m = buildPalm(kind == PropKind::Palm0 ? 3 : 8, lod);
      stretch(m, kind == PropKind::Palm0 ? V3{1.15f, 1.55f, 1.15f} : V3{1.2f, 1.25f, 1.2f});
      return m;
    }
    case PropKind::Tree: {
      Model m = buildTree(4, lod);
      stretch(m, {1.45f, 1.4f, 1.45f});
      return m;
    }
    case PropKind::Tree2: tree2(b, lod); return b.finish(70);
    case PropKind::Pine: pine(b, lod); return b.finish(70);
    case PropKind::Bush: {
      Rng r(9);
      b.mat = tex(T_HEDGE);
      if (lod < 2)
        for (int i = 0; i < 3 - lod; ++i) blob(b, {(i - 1) * .45f, .38f, (i & 1) * .25f}, {.55f, .5f, .5f}, 3, lod ? 5 : 7, r, 1.5f);
      else
        blob(b, {0, .4f, 0}, {.9f, .5f, .6f}, 2, 5, r, 1.5f);
      return b.finish(70);
    }
    case PropKind::Lamp: {
      Model m = buildLamp(lod);
      for (auto& p : m.parts)
        if (p.mat.unlit) p.mat.em = EM_NIGHT;
      return m;
    }
    case PropKind::Lamp2:
      post(0, 0, 3.3f, .06f, STEEL);
      b.tube({0, 0, 0}, {0, .35f, 0}, .13f, .1f, g, true, false);
      b.box({0, 3.72f, 0}, {.42f, .06f, .42f});
      b.mat = lit(rgb(255, 232, 186), EM_NIGHT);
      b.box({0, 3.5f, 0}, {.26f, .4f, .26f}, 0, Builder::SKIP_PY | Builder::SKIP_NY);
      break;
    case PropKind::Bench: return buildBench();
    case PropKind::Bin:
      b.mat = flat(rgb(56, 92, 74));
      b.tube({0, .08f, 0}, {0, .85f, 0}, .26f, .30f, g, false, false);
      b.mat = flat(STEEL);
      b.tube({0, .85f, 0}, {0, .95f, 0}, .33f, .2f, g, true, false);
      break;
    case PropKind::Hydrant:
      b.mat = flat(rgb(214, 62, 44));
      b.tube({0, 0, 0}, {0, .55f, 0}, .13f, .12f, g, false, false);
      b.tube({0, .55f, 0}, {0, .74f, 0}, .15f, .05f, g, true, false);
      b.tube({-.24f, .42f, 0}, {.24f, .42f, 0}, .06f, .06f, 5, true, true);
      break;
    case PropKind::Signal: {  // las luces van aparte: cambian con el estado del cruce
      b.mat = flat(rgb(58, 62, 64));
      b.tube({0, 0, 0}, {0, 5.8f, 0}, .11f, .08f, lod ? 4 : 7, false, false);
      b.tube({0, 5.55f, 0}, {-3.6f, 5.75f, 0}, .06f, .05f, lod ? 3 : 5, false, true);
      b.mat = flat(rgb(214, 160, 40));
      b.box({-3.3f, 5.2f, 0}, {.4f, 1.1f, .26f});
      b.box({0, 3.f, .16f}, {.34f, .95f, .22f});
      break;
    }
    case PropKind::Stop: {
      post(0, 0, 2.3f, .035f, GRAY);
      b.mat = flat(RED);
      for (int i = 0; i < 8; ++i) {
        const float a = PI / 8 + i * PI / 4, d = a + PI / 4;
        b.tri({0, 2.25f, .05f}, {cosf(a) * .36f, 2.25f + sinf(a) * .36f, .05f}, {cosf(d) * .36f, 2.25f + sinf(d) * .36f, .05f});
        b.tri({0, 2.25f, .04f}, {cosf(d) * .36f, 2.25f + sinf(d) * .36f, .04f}, {cosf(a) * .36f, 2.25f + sinf(a) * .36f, .04f});
      }
      b.mat = flat(WHITE);
      b.quad({-.24f, 2.2f, .06f}, {.24f, 2.2f, .06f}, {.24f, 2.32f, .06f}, {-.24f, 2.32f, .06f});
      break;
    }
    case PropKind::BusStop: {  // marquesina abierta hacia +Z (la calzada)
      for (float x : {-1.8f, 1.8f}) post(x, -.6f, 2.5f, .05f, STEEL);
      b.mat = flat(rgb(60, 120, 150));
      b.box({0, 2.58f, -.1f}, {4.2f, .12f, 1.6f});
      Mat q;
      q.tex = T_PAINT;
      q.matcap = true;
      q.color = rgb(120, 150, 162);
      q.alpha = 110;
      q.twoSided = true;
      b.mat = q;
      b.quad({-1.8f, .3f, -.6f}, {1.8f, .3f, -.6f}, {1.8f, 2.4f, -.6f}, {-1.8f, 2.4f, -.6f});
      b.mat = tex(T_WOOD);
      b.box({0, .48f, -.35f}, {2.8f, .06f, .4f}, 1.5f);
      b.mat = tex(T_POSTER);
      b.quad({1.86f, .5f, .5f}, {1.86f, .5f, -.5f}, {1.86f, 2.1f, -.5f}, {1.86f, 2.1f, .5f}, {.25f, .5f}, {.5f, .5f}, {.5f, 0}, {.25f, 0});
      b.quad({1.84f, .5f, -.5f}, {1.84f, .5f, .5f}, {1.84f, 2.1f, .5f}, {1.84f, 2.1f, -.5f}, {.5f, .5f}, {.75f, .5f}, {.75f, 0}, {.5f, 0});
      b.mat = flat(rgb(240, 170, 40));
      b.box({-2.3f, 2.4f, .5f}, {.5f, .5f, .06f});
      post(-2.3f, .5f, 2.2f, .04f, STEEL);
      break;
    }
    case PropKind::Pole:
      b.mat = tex(T_BARK);
      b.tube({0, 0, 0}, {0, 8.5f, 0}, .15f, .1f, lod ? 4 : 6, true, false, 1.5f);
      b.mat = flat(STEEL);
      b.box({0, 7.9f, 0}, {1.9f, .1f, .1f});
      break;
    case PropKind::Fence: {
      Mat m = tex(T_FENCE);
      m.twoSided = true;
      b.mat = m;
      b.quad({-1.2f, 0, 0}, {1.2f, 0, 0}, {1.2f, .95f, 0}, {-1.2f, .95f, 0}, {0, 1}, {2, 1}, {2, 0}, {0, 0});
      break;
    }
    case PropKind::Hedge:
      b.mat = tex(T_HEDGE);
      b.box({0, .55f, 0}, {2.45f, 1.1f, .6f}, 1.2f, Builder::SKIP_NY);
      break;
    case PropKind::Container: {
      b.mat = tex(T_METAL, rgb(214, 96, 70));
      b.box({0, 1.3f, 0}, {6.05f, 2.6f, 2.44f}, 2.6f, Builder::SKIP_NY);
      if (lod == 0) {
        b.mat = flat(rgb(120, 60, 48));
        for (float x : {-3.f, 3.f})
          for (float z : {-1.2f, 1.2f}) b.box({x, 1.3f, z}, {.14f, 2.64f, .14f}, 0, Builder::SKIP_NY);
        b.box({3.04f, 1.3f, 0}, {.04f, 2.3f, .06f});
      }
      break;
    }
    case PropKind::Tank: {
      const int n = lod == 0 ? 16 : lod == 1 ? 10 : 7;
      b.mat = tex(T_METAL, rgb(236, 238, 240));
      b.tube({0, 0, 0}, {0, 6.2f, 0}, 3.2f, 3.2f, n, false, false, .4f);
      b.mat = flat(rgb(210, 212, 210));
      b.tube({0, 6.2f, 0}, {0, 7.1f, 0}, 3.25f, .4f, n, true, false);
      if (lod == 0) {
        b.mat = flat(STEEL);
        b.tube({0, 6.9f, 3.f}, {0, 0, 3.4f}, .05f, .05f, 4, false, false);
        for (int i = 0; i < 12; ++i) b.box({0, .5f + i * .5f, 3.36f - i * .03f}, {.5f, .04f, .04f});
      }
      break;
    }
    case PropKind::Crane: {  // grua portico del muelle, brazo hacia +Z (el agua)
      const Mat c = flat(rgb(226, 128, 44)), d = flat(rgb(196, 104, 40));
      b.mat = c;
      for (float x : {-5.f, 5.f})
        for (float z : {-6.f, 6.f}) b.box({x, 9, z}, {.9f, 18, .9f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
      for (float x : {-5.f, 5.f}) b.box({x, 9, 0}, {.6f, .8f, 12});
      for (float z : {-6.f, 6.f}) b.box({0, 17.6f, z}, {11, 1.1f, 1.1f});
      b.box({-1.6f, 18.8f, 7}, {.7f, 1.2f, 46});
      b.box({1.6f, 18.8f, 7}, {.7f, 1.2f, 46});
      b.mat = d;
      b.box({0, 20.6f, -9}, {4.5f, 3.2f, 6});
      b.box({0, 27, 5}, {.6f, 16, .6f});
      if (lod < 2) {
        b.mat = flat(STEEL);
        b.tube({0, 34.8f, 5}, {0, 19.4f, 28}, .1f, .1f, 3, false, false);
        b.tube({0, 34.8f, 5}, {0, 19.4f, -14}, .1f, .1f, 3, false, false);
        b.tube({0, 18, 20}, {0, 9, 20}, .05f, .05f, 3, false, false);
        for (int i = 0; i < 6; ++i) b.box({0, 18.4f, -12 + i * 7.f}, {3.2f, .25f, .25f});
      }
      b.mat = lit(rgb(255, 60, 50), EM_NIGHT);
      b.box({0, 35.1f, 5}, {.5f, .5f, .5f});
      break;
    }
    case PropKind::Umbrella: {
      post(0, 0, 2.3f, .03f, WHITE);
      const int n = 8;
      for (int i = 0; i < n; ++i) {
        const float a = 2 * PI * i / n, d = 2 * PI * (i + 1) / n;
        Mat m = flat(i & 1 ? rgb(248, 244, 232) : rgb(228, 92, 78));
        m.twoSided = true;
        b.mat = m;
        b.tri({0, 2.55f, 0}, {cosf(d) * 1.4f, 2.05f, sinf(d) * 1.4f}, {cosf(a) * 1.4f, 2.05f, sinf(a) * 1.4f});
      }
      break;
    }
    case PropKind::Fountain: {
      const int n = lod == 0 ? 16 : 10;
      b.mat = tex(T_CONCRETE);
      b.tube({0, 0, 0}, {0, .6f, 0}, 3.f, 3.f, n, false, false, 1.5f);
      b.tube({0, .6f, 0}, {0, .25f, 0}, 2.7f, 2.7f, n, false, false, 1.5f);  // cara interior
      for (int i = 0; i < n; ++i) {
        const float a = 2 * PI * i / n, d = 2 * PI * (i + 1) / n;
        auto P = [&](float t, float r) { return V3{cosf(t) * r, .6f, sinf(t) * r}; };
        b.quad(P(d, 3), P(a, 3), P(a, 2.7f), P(d, 2.7f));
      }
      Mat w = tex(T_WATER);
      w.scroll = true;
      b.mat = w;
      for (int i = 0; i < n; ++i) {
        const float a = 2 * PI * i / n, d = 2 * PI * (i + 1) / n;
        b.tri({0, .45f, 0}, {cosf(d) * 2.7f, .45f, sinf(d) * 2.7f}, {cosf(a) * 2.7f, .45f, sinf(a) * 2.7f}, {.5f, .5f}, {.5f + cosf(d) * .5f, .5f + sinf(d) * .5f},
              {.5f + cosf(a) * .5f, .5f + sinf(a) * .5f});
      }
      b.mat = tex(T_CONCRETE);
      b.tube({0, .3f, 0}, {0, 1.7f, 0}, .35f, .22f, g, false, false);
      b.tube({0, 1.6f, 0}, {0, 1.95f, 0}, .3f, 1.1f, n, false, false);
      b.tube({0, 1.95f, 0}, {0, 2.8f, 0}, .16f, .1f, g, true, false);
      break;
    }
    case PropKind::Rock: {
      Rng r(12);
      b.mat = tex(T_ROCK);
      blob(b, {0, .35f, 0}, {1.1f, .75f, .9f}, lod ? 3 : 4, lod ? 5 : 7, r, 2);
      return b.finish(35);
    }
    case PropKind::Table:
      post(0, 0, .72f, .04f, STEEL);
      b.mat = flat(WHITE);
      b.tube({0, .72f, 0}, {0, .76f, 0}, .48f, .48f, g, true, false);
      b.mat = tex(T_WOOD);
      for (float x : {-.75f, .75f}) {
        b.box({x, .45f, 0}, {.4f, .05f, .4f}, .8f);
        b.box({x * 1.25f, .72f, 0}, {.05f, .5f, .4f}, .8f);
        b.box({x, .22f, 0}, {.06f, .44f, .06f});
      }
      break;
    case PropKind::Sign:
      post(0, 0, 2.5f, .035f, GRAY);
      b.mat = flat(rgb(36, 96, 168));
      b.box({0, 2.3f, .04f}, {.5f, .5f, .03f});
      b.mat = flat(WHITE);
      b.quad({-.12f, 2.12f, .06f}, {.12f, 2.12f, .06f}, {.12f, 2.48f, .06f}, {-.12f, 2.48f, .06f});
      break;
    case PropKind::Chimney: {
      const int n = lod ? 8 : 14;
      b.mat = tex(T_BRICK);
      b.tube({0, 0, 0}, {0, 24, 0}, 1.7f, 1.1f, n, true, false, .4f);
      b.mat = flat(WHITE);
      b.tube({0, 20, 0}, {0, 21.6f, 0}, 1.24f, 1.2f, n, false, false);
      b.mat = lit(rgb(255, 60, 50), EM_NIGHT);
      b.box({1.2f, 24, 0}, {.35f, .35f, .35f});
      break;
    }
    case PropKind::Boat: {  // pesquero, proa hacia +Z
      const float z[5] = {-5, -2.5f, 1, 3.8f, 5.6f}, w[5] = {1.5f, 1.75f, 1.75f, 1.05f, .05f}, y[5] = {1.05f, 1.f, 1.1f, 1.45f, 1.8f};
      for (int i = 0; i < 4; ++i)
        for (float s : {1.f, -1.f}) {
          const V3 a{s * w[i], y[i], z[i]}, c{s * w[i + 1], y[i + 1], z[i + 1]}, d{s * w[i + 1] * .55f, -.5f, z[i + 1] * .92f}, e{s * w[i] * .6f, -.5f, z[i]};
          b.mat = flat(WHITE);
          const V3 m0 = lerp(a, e, .35f), m1 = lerp(c, d, .35f);
          if (s > 0) {
            b.quad(m1, m0, a, c);
          } else {
            b.quad(m0, m1, c, a);
          }
          b.mat = flat(rgb(40, 92, 140));
          if (s > 0)
            b.quad(d, e, m0, m1);
          else
            b.quad(e, d, m1, m0);
        }
      b.mat = flat(rgb(40, 92, 140));
      b.quad({w[0], -.5f, z[0]}, {-w[0], -.5f, z[0]}, {-w[0], y[0], z[0]}, {w[0], y[0], z[0]});
      b.mat = tex(T_WOOD);
      for (int i = 0; i < 4; ++i)
        b.quad({-w[i], y[i] - .3f, z[i]}, {-w[i + 1], y[i + 1] - .3f, z[i + 1]}, {w[i + 1], y[i + 1] - .3f, z[i + 1]}, {w[i], y[i] - .3f, z[i]}, {0, z[i] / 2}, {0, z[i + 1] / 2},
               {2, z[i + 1] / 2}, {2, z[i] / 2});
      b.mat = flat(WHITE);
      b.box({0, 1.9f, -1.2f}, {2.1f, 2.3f, 2.6f}, 0, Builder::SKIP_NY);
      b.mat = tex(T_WINC);
      b.quad({-.95f, 2.f, .12f}, {.95f, 2.f, .12f}, {.95f, 2.8f, .12f}, {-.95f, 2.8f, .12f}, {0, .43f}, {.4f, .43f}, {.4f, .14f}, {0, .14f});
      b.mat = flat(rgb(214, 92, 60));
      b.box({0, 3.1f, -1.2f}, {2.4f, .14f, 2.9f});
      b.tube({0, 3.1f, -2}, {0, 6.4f, -2}, .06f, .04f, 4, false, false);
      break;
    }
    case PropKind::Kiosk: {
      const int n = 8;
      b.mat = tex(T_WOOD, rgb(214, 236, 222));
      b.tube({0, 0, 0}, {0, 1.05f, 0}, 1.6f, 1.6f, n, false, false, 1);
      for (int i = 0; i < n; ++i) {
        const float a = 2 * PI * (i + .5f) / n;
        b.mat = flat(WHITE);
        b.box({cosf(a) * 1.5f, 1.75f, sinf(a) * 1.5f}, {.1f, 1.4f, .1f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
      }
      b.mat = tex(T_SHELF);
      b.tube({0, 1.05f, 0}, {0, 2.4f, 0}, 1.2f, 1.2f, n, false, false, .75f);
      for (int i = 0; i < n * 2; ++i) {
        const float a = PI * i / n, d = PI * (i + 1) / n;
        Mat m = flat(i & 1 ? rgb(248, 244, 232) : rgb(66, 140, 130));
        m.twoSided = true;
        b.mat = m;
        b.tri({0, 3.4f, 0}, {cosf(d) * 2.2f, 2.35f, sinf(d) * 2.2f}, {cosf(a) * 2.2f, 2.35f, sinf(a) * 2.2f});
      }
      b.mat = lit(rgb(255, 226, 170), EM_NIGHT);
      b.tube({0, 2.38f, 0}, {0, 2.3f, 0}, 1.1f, 1.1f, n, false, true);
      break;
    }
    case PropKind::Barrier: {
      const float w = 1.5f;
      b.mat = tex(T_CONCRETE);
      const V3 p[4] = {{0, 0, .3f}, {0, .3f, .14f}, {0, .85f, .08f}, {0, .85f, -.08f}};
      for (int s = 0; s < 2; ++s)
        for (int i = 0; i < 3; ++i) {
          if (s && i == 2) continue;
          const float k = s ? -1.f : 1.f;
          const V3 a{-w * k, p[i].y, p[i].z * k}, c{w * k, p[i].y, p[i].z * k}, d{w * k, p[i + 1].y, p[i + 1].z * k}, e{-w * k, p[i + 1].y, p[i + 1].z * k};
          b.quad(a, c, d, e, {0, p[i].y}, {1.5f, p[i].y}, {1.5f, p[i + 1].y}, {0, p[i + 1].y});
        }
      for (float s : {1.f, -1.f}) {
        const V3 a{s * w, 0, .3f * s}, c{s * w, 0, -.3f * s}, d{s * w, .85f, -.08f * s}, e{s * w, .85f, .08f * s};
        b.quad(a, c, d, e);
      }
      break;
    }
    case PropKind::Pool: {
      const float w = 3.6f, d = 1.9f, r = .5f;
      b.mat = tex(T_CONCRETE, rgb(255, 250, 240));
      auto top = [&](float x0, float z0, float x1, float z1) {
        b.quad({x0, .1f, z1}, {x1, .1f, z1}, {x1, .1f, z0}, {x0, .1f, z0}, {x0, z1}, {x1, z1}, {x1, z0}, {x0, z0});
      };
      top(-w - r, d, w + r, d + r);
      top(-w - r, -d - r, w + r, -d);
      top(-w - r, -d, -w, d);
      top(w, -d, w + r, d);
      for (int f = 0; f < 4; ++f) {
        const float x = f & 1 ? 0 : w + r, z = f & 1 ? d + r : 0, s = f < 2 ? 1.f : -1.f;
        if (f & 1)
          b.quad({-(w + r) * s, -.5f, z * s}, {(w + r) * s, -.5f, z * s}, {(w + r) * s, .1f, z * s}, {-(w + r) * s, .1f, z * s});
        else
          b.quad({x * s, -.5f, (d + r) * s}, {x * s, -.5f, -(d + r) * s}, {x * s, .1f, -(d + r) * s}, {x * s, .1f, (d + r) * s});
      }
      Mat m = tex(T_WATER, rgb(190, 255, 255));
      m.scroll = true;
      b.mat = m;
      b.quad({-w, .03f, d}, {w, .03f, d}, {w, .03f, -d}, {-w, .03f, -d}, {0, 1}, {2, 1}, {2, 0}, {0, 0});
      break;
    }
    case PropKind::Swing: {
      b.mat = flat(rgb(226, 92, 70));
      for (float x : {-1.7f, 1.7f})
        for (float z : {-.9f, .9f}) b.tube({x, 0, z}, {x, 2.3f, 0}, .04f, .04f, 4, false, false);
      b.tube({-1.8f, 2.3f, 0}, {1.8f, 2.3f, 0}, .045f, .045f, 4, true, true);
      for (float x : {-.75f, .75f}) {
        b.mat = flat(STEEL);
        for (float d : {-.2f, .2f}) b.tube({x + d, 2.3f, 0}, {x + d, .5f, .05f}, .012f, .012f, 3, false, false);
        b.mat = flat(rgb(60, 110, 170));
        b.box({x, .48f, .05f}, {.5f, .04f, .22f});
      }
      break;
    }
    case PropKind::Lighthouse: {
      const int n = lod == 0 ? 16 : lod == 1 ? 10 : 8;
      for (int i = 0; i < 5; ++i) {
        const float a = i * 4.2f, c = a + 4.2f;
        b.mat = tex(T_PLASTER, i & 1 ? rgb(214, 60, 54) : rgb(250, 248, 240));
        b.tube({0, a, 0}, {0, c, 0}, mix(3.1f, 2, a / 21), mix(3.1f, 2, c / 21), n, false, false, .5f);
      }
      b.mat = flat(STEEL);
      b.tube({0, 21, 0}, {0, 21.4f, 0}, 2.8f, 2.8f, n, true, false);
      b.tube({0, 20.4f, 0}, {0, 21, 0}, 2, 2.8f, n, false, false);
      b.mat = lit(rgb(255, 240, 190), EM_NIGHT);
      b.tube({0, 21.4f, 0}, {0, 23.4f, 0}, 1.3f, 1.3f, n, false, false);
      b.mat = flat(rgb(196, 52, 48));
      b.tube({0, 23.4f, 0}, {0, 25, 0}, 1.7f, .1f, n, false, false);
      b.mat = tex(T_DOOR);
      b.quad({-.6f, 0, -3.14f}, {-.6f, 0, -3.14f}, {-.6f, 2.3f, -3.1f}, {-.6f, 2.3f, -3.1f});
      b.quad({.6f, 0, -3.14f}, {-.6f, 0, -3.14f}, {-.6f, 2.3f, -3.05f}, {.6f, 2.3f, -3.05f});
      break;
    }
    case PropKind::Billboard: {
      for (float x : {-2.4f, 2.4f}) post(x, 0, 5.f, .14f, STEEL);
      b.mat = tex(T_POSTER);
      b.quad({-4, 4.2f, .16f}, {4, 4.2f, .16f}, {4, 8.2f, .16f}, {-4, 8.2f, .16f}, {.01f, .49f}, {.24f, .49f}, {.24f, .01f}, {.01f, .01f});
      b.mat = flat(rgb(120, 116, 110));
      b.box({0, 6.2f, 0}, {8.3f, 4.3f, .3f});
      break;
    }
    default:  // cono
      b.mat = flat(rgb(238, 106, 34));
      b.box({0, .03f, 0}, {.4f, .06f, .4f});
      b.tube({0, .06f, 0}, {0, .7f, 0}, .15f, .03f, g, true, false);
      b.mat = flat(WHITE);
      b.tube({0, .3f, 0}, {0, .45f, 0}, .115f, .085f, g, false, false);
  }
  return b.finish(kind == PropKind::Tank || kind == PropKind::Lighthouse || kind == PropKind::Fountain ? 40 : 34);
}
}  // namespace gp4
