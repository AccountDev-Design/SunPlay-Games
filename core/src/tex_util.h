#pragma once
// Utilidades para pintar texturas procedurales (solo PC).
#include "gp4/model.h"
#include <functional>
namespace gp4 {
namespace {
struct C {
  float r, g, b;
};
C operator*(C a, float s) { return {a.r * s, a.g * s, a.b * s}; }
C mixc(C a, C b, float t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)}; }
uint32_t hash2(int x, int y, uint32_t s) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 1274126177u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
float h01(int x, int y, uint32_t s) { return (hash2(x, y, s) & 0xFFFF) / 65535.f; }
// Ruido de valor periodico (la textura encaja consigo misma al repetirse).
float noise(float x, float y, int per, uint32_t s) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  auto g = [&](int a, int b) { return h01(((a % per) + per) % per, ((b % per) + per) % per, s); };
  return mix(mix(g(xi, yi), g(xi + 1, yi), fx), mix(g(xi, yi + 1), g(xi + 1, yi + 1), fx), fy);
}
float fbm(float u, float v, int base, uint32_t s) {
  float a = 0, w = .5f;
  for (int o = 0; o < 3; ++o) {
    a += w * noise(u * base, v * base, base, s + o);
    base *= 2;
    w *= .5f;
  }
  return a / .875f;
}
using Fn = std::function<C(float, float, int, int)>;
void make(Texture& t, int w, int h, const Fn& f) {
  t.w = w;
  t.h = h;
  std::vector<C> cur((size_t)w * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) cur[(size_t)y * w + x] = f((x + .5f) / w, (y + .5f) / h, x, y);
  t.levels = 0;
  while (true) {
    auto& L = t.level[t.levels];
    L.resize((size_t)w * h);
    for (size_t i = 0; i < L.size(); ++i)
      L[i] = rgb((int)clampf(cur[i].r, 0, 255), (int)clampf(cur[i].g, 0, 255), (int)clampf(cur[i].b, 0, 255));
    ++t.levels;
    if (t.levels == 6 || w <= 4 || h <= 4) break;
    int nw = w / 2, nh = h / 2;
    std::vector<C> n((size_t)nw * nh);
    for (int y = 0; y < nh; ++y)
      for (int x = 0; x < nw; ++x) {
        C a = cur[(size_t)2 * y * w + 2 * x], b = cur[(size_t)2 * y * w + 2 * x + 1],
          c = cur[(size_t)(2 * y + 1) * w + 2 * x], d = cur[(size_t)(2 * y + 1) * w + 2 * x + 1];
        n[(size_t)y * nw + x] = {(a.r + b.r + c.r + d.r) / 4, (a.g + b.g + c.g + d.g) / 4,
                                 (a.b + b.b + c.b + d.b) / 4};
      }
    cur.swap(n);
    w = nw;
    h = nh;
  }
}
// Pixel con mascara de luz nocturna y de hueco.
struct Px {
  C c;
  uint8_t glow = 0, hole = 0;
};
[[maybe_unused]] void makeG(Texture& t, int w, int h, const std::function<Px(float, float, int, int)>& f) {
  t.w = w;
  t.h = h;
  t.levels = 1;
  t.level[0].resize((size_t)w * h);
  t.glow.assign((size_t)w * h, 0);
  t.hole.assign((size_t)w * h, 0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const Px p = f((x + .5f) / w, (y + .5f) / h, x, y);
      const size_t i = (size_t)y * w + x;
      t.level[0][i] = rgb((int)clampf(p.c.r, 0, 255), (int)clampf(p.c.g, 0, 255), (int)clampf(p.c.b, 0, 255));
      t.glow[i] = p.glow;
      t.hole[i] = p.hole;
    }
}
}  // namespace
}  // namespace gp4
