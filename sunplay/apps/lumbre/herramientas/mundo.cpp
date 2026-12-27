// El valle de Valdehondo: relieve, embalse seco, presa, pueblo nuevo, pueblo viejo, bosque y los interiores.
// Ejes: +Z norte (la presa), +X oeste. El guion usa los nombres de sitios, puertas y luces que se declaran aqui.
#include "mundo.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <zlib.h>
#include "gp4/pack.h"
namespace lb {
namespace {
float hh(int x, int z, uint32_t s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + s * 1274126177u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65535.f; }
float vn(float x, float z, uint32_t s) { const int a = (int)floorf(x), b = (int)floorf(z); float u = x - a, v = z - b; u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v); return mix(mix(hh(a, b, s), hh(a + 1, b, s), u), mix(hh(a, b + 1, s), hh(a + 1, b + 1, s), u), v); }
float fb(float x, float z, uint32_t s) { return (vn(x, z, s) * .55f + vn(x * 2.1f, z * 2.1f, s + 1) * .28f + vn(x * 4.3f, z * 4.3f, s + 2) * .17f); }
constexpr float kShore = 35.5f, kPool = 10.6f;    // antigua orilla y agua que queda
constexpr float DX0 = 362, DX1 = 562, DZ = 597, kCrest = 38;
float basin(float x, float z) { const float a = (x - 462) / 152, b = (z - 436) / 178; return sqrtf(a * a + b * b); }
V2 spline(V2 a, V2 b, V2 c, V2 d, float t) {
  auto f = [&](float p, float q, float r, float s) { return .5f * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t * t * t); };
  return {f(a.u, b.u, c.u, d.u), f(a.v, b.v, c.v, d.v)};
}
std::vector<V2> smoothPath(const std::vector<V2>& p, float step) {
  std::vector<V2> o;
  for (size_t i = 0; i + 1 < p.size(); ++i) {
    const V2 a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[std::min(i + 2, p.size() - 1)];
    const int n = std::max(1, (int)(hypotf(c.u - b.u, c.v - b.v) / step));
    for (int k = 0; k < n; ++k) o.push_back(spline(a, b, c, d, (float)k / n));
  }
  o.push_back(p.back());
  return o;
}
struct Lane { std::vector<V2> p; std::vector<float> y; float w; Ground g; bool mesh; };
std::vector<Lane> lanes;
float laneDist(float x, float z, const Lane** who = nullptr, float* y = nullptr) {
  float best = 1e9f;
  for (const Lane& l : lanes) for (size_t i = 0; i + 1 < l.p.size(); ++i) {
    const V2 a = l.p[i], b = l.p[i + 1];
    const float dx = b.u - a.u, dz = b.v - a.v, t = clampf(((x - a.u) * dx + (z - a.v) * dz) / (dx * dx + dz * dz + 1e-6f), 0, 1), d = hypotf(x - a.u - dx * t, z - a.v - dz * t) - l.w / 2;
    if (d < best) { best = d; if (who) *who = &l; if (y) *y = mix(l.y[i], l.y[i + 1], t); }
  }
  return best;
}
struct Pad { float x, z, r, y; Ground g; bool paint; };
const Pad PADS[] = {{250, 250, 25, 40, G_COBBLE, true}, {140, 372, 13, 53, G_GRASS, false}, {306, 320, 9, 38.6f, G_GRASS, false}, {640, 345, 11, 52, G_DIRT, true}, {318, 196, 8, 42, G_GRAVEL, true}, {178, 196, 15, 45, G_GRASS, false}, {440, 400, 17, 14.2f, G_COBBLE, true},
                    {472, 440, 17, 14.2f, G_DIRT, false}, {470, 634, 24, 9, G_CONCRETE, true}, {700, 232, 11, 66, G_DIRT, true}, {382, 88, 12, 47, G_GRAVEL, true}, {545, 300, 8, 47, G_NEEDLES, false}, {408, 446, 9, 13.8f, G_MUD, false}};
float rawHeight(float x, float z) {
  const float e = basin(x, z), bot = mix(15.5f, 8.f, smooth(400, 590, z)) + 1.2f * (fb(x / 19, z / 19, 50) - .5f);
  float land = 41 + 9 * (fb(x / 95, z / 95, 11) - .5f) + 3 * (fb(x / 24, z / 24, 12) - .5f);
  land += .10f * fmaxf(0, 190 - x) + .16f * fmaxf(0, x - 585) + 9 * smooth(470, 600, x) * fb(x / 40, z / 40, 13);        // laderas a los lados
  float h = mix(bot, land, smooth(.50f, 1.12f, e + .10f * (fb(x / 30, z / 30, 14) - .5f)));
  if (z > 560) {                                                                                                         // garganta aguas abajo de la presa
    const float gap = fabsf(x - 470), g = mix(8.2f, land, smooth(28, 82, gap + 12 * (fb(x / 22, z / 22, 15) - .5f)));
    h = mix(h, g, smooth(572, 594, z));
  }
  const float b = fminf(fminf(x, 768 - x), fminf(z, 768 - z)) + 22 * (fb(x / 45, z / 45, 16) - .5f);
  float wall = smooth(118, 0, b);
  if (z < 130) wall *= smooth(14, 60, fabsf(x - 364));                                                                    // paso de la carretera
  if (z > 690) wall *= smooth(16, 60, fabsf(x - 470));
  return h + wall * wall * (74 + 46 * fb(x / 60, z / 60, 17));
}
}  // namespace

Map::Map(Baker& b) : k(b), h((size_t)(kGrid * kGrid)), ground((size_t)(kGrid * kGrid)) {}
float Map::height(float x, float z) const {
  x = clampf(x / kCellM, 0, kGrid - 1.001f), z = clampf(z / kCellM, 0, kGrid - 1.001f);
  const int i = (int)x, j = (int)z;
  const float u = x - i, v = z - j, a = h[(size_t)(j * kGrid + i)], b = h[(size_t)(j * kGrid + i + 1)], c = h[(size_t)((j + 1) * kGrid + i)], d = h[(size_t)((j + 1) * kGrid + i + 1)];
  return u + v <= 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v);    // igual que los triangulos del suelo
}
void Map::put(Prop p, float x, float z, float yaw, float y, float s) {
  Inst i{x, y > -900 ? y : height(x, z), z, (uint8_t)lroundf(yaw / 360 * 256), (uint8_t)clampf(roundf(s * 64), 1, 255), (uint8_t)p, 0};
  inst.push_back(i);
  const PropInfo& q = kProp[(int)p];
  if (q.hx <= 0) return;
  const float a = yaw * PI / 180;
  if (q.hz > 0) col.push_back({x, z, cosf(a), sinf(a), q.hx * s, q.hz * s, i.y - 1, i.y + q.h * s, CK_WALL}); else col.push_back({x, z, 1, 0, q.hx * s, q.hx * s, i.y - 1, i.y + q.h * s, CK_ROUND});
}
void Map::site(const char* n, float x, float z, float yaw, float y) { Place p{}; snprintf(p.name, sizeof p.name, "%s", n); p.x = x, p.z = z, p.y = y > -900 ? y : height(x, z), p.yaw = yaw * PI / 180; for (const Place& q : place) if (!strcmp(q.name, p.name)) fprintf(stderr, "sitio repetido: %s\n", n), abort(); place.push_back(p); }
void Map::light(const char* n, float x, float y, float z, float r, float power, LampKind kd, LampGroup g, bool on) { LampDef l{}; snprintf(l.name, sizeof l.name, "%s", n); l.x = x, l.y = y, l.z = z, l.r = r, l.power = power, l.kind = kd, l.group = g, l.on = on; lamp.push_back(l); }
void Map::road(const std::vector<V2>& pts, float w, Ground g, bool mesh) { lanes.push_back({smoothPath(pts, 3), {}, w, g, mesh}); }

// ---- Relieve ----------------------------------------------------------------------------------------------------
void Map::terrain() {
  road({{364, -6}, {362, 40}, {372, 78}, {352, 132}, {312, 168}, {280, 200}, {264, 226}}, 7, G_ROAD, true);                                        // de la entrada a la plaza
  road({{236, 272}, {226, 302}, {240, 345}, {262, 398}, {284, 458}, {304, 520}, {332, 572}, {360, 597}}, 6, G_ROAD, true);                          // de la plaza a la presa
  road({{564, 597}, {604, 584}, {640, 540}, {656, 470}, {650, 405}, {632, 360}, {618, 290}, {590, 222}, {524, 168}, {446, 122}, {380, 82}}, 4.5f, G_GRAVEL, true);   // pista forestal
  road({{222, 292}, {196, 322}, {170, 350}, {150, 362}}, 2.6f, G_DIRT, false), road({{228, 238}, {204, 218}, {184, 204}}, 2.4f, G_DIRT, false);      // a casa Vidal y al cementerio
  road({{252, 300}, {276, 312}, {298, 318}}, 2.4f, G_DIRT, false), road({{306, 330}, {326, 338}, {356, 344}, {388, 360}, {418, 382}, {436, 396}}, 3, G_DIRT, false);  // a la orilla y al fondo
  road({{344, 584}, {352, 552}, {372, 512}, {396, 468}, {420, 430}, {434, 410}}, 3, G_DIRT, false);                                                    // de la presa al fondo
  road({{346, 590}, {338, 622}, {356, 652}, {392, 664}, {430, 656}, {452, 648}}, 3.4f, G_GRAVEL, false);                                             // baja a la central
  road({{618, 300}, {590, 304}, {560, 300}, {546, 300}}, 2, G_DIRT, false), road({{632, 268}, {662, 246}, {690, 234}}, 2.4f, G_DIRT, false);           // al humilladero y al aserradero
  for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) h[(size_t)(j * kGrid + i)] = rawHeight(i * kCellM, j * kCellM);
  auto pad = [&](float amt) {
    for (const Pad& p : PADS) for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) { const float d = hypotf(i * kCellM - p.x, j * kCellM - p.z) - p.r; if (d < 26) { float& v = h[(size_t)(j * kGrid + i)]; v = mix(v, p.y, smooth(26, 0, d) * amt); } }
  };
  pad(1);
  for (Lane& l : lanes) {
    for (V2 q : l.p) l.y.push_back(height(clampf(q.u, 0, 767), clampf(q.v, 0, 767)));
    for (int it = 0; it < 60; ++it) { std::vector<float> o = l.y; for (size_t i = 1; i + 1 < o.size(); ++i) { bool in = false; for (const Pad& p : PADS) in |= hypotf(l.p[i].u - p.x, l.p[i].v - p.z) < p.r; if (!in) l.y[i] = o[i] * .5f + (o[i - 1] + o[i + 1]) * .25f; } }
  }
  lanes[1].y.back() = kCrest, lanes[2].y.front() = kCrest;
  for (int e = 0; e < 14; ++e) { lanes[1].y[lanes[1].y.size() - 1 - (size_t)e] = mix(kCrest, lanes[1].y[lanes[1].y.size() - 1 - (size_t)e], smooth(2, 14, (float)e)), lanes[2].y[(size_t)e] = mix(kCrest, lanes[2].y[(size_t)e], smooth(2, 14, (float)e)); }
  std::vector<float> n = h;
  for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) {
    const float x = i * kCellM, z = j * kCellM;
    const Lane* who = nullptr;
    float y = 0;
    const float d = laneDist(x, z, &who, &y);
    if (d < 13) n[(size_t)(j * kGrid + i)] = mix(h[(size_t)(j * kGrid + i)], y - (who->mesh ? .14f : 0), smooth(13, 1.6f, d));
  }
  h = n;
  pad(1);
  // Bajo la presa el terreno no asoma por la coronacion
  for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) { const float x = i * kCellM, z = j * kCellM; if (x > DX0 + 3 && x < DX1 - 3 && z > 588 && z < 606) { float& v = h[(size_t)(j * kGrid + i)]; v = fminf(v, fabsf(x - 470) < 44 ? 8.9f : kCrest - 1.2f); } }
  for (float& v : h) v = roundf(v / kHeightUnit) * kHeightUnit;
  // Materiales, uno por casilla
  for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) {
    const float x = i * kCellM + 1, z = j * kCellM + 1, y = height(x, z), sx = height(x + 1, z) - height(x - 1, z), sz = height(x, z + 1) - height(x, z - 1), slope = sqrtf(sx * sx + sz * sz) / 2, r = fb(x / 11, z / 11, 21), wood = smooth(500, 560, x + 60 * (r - .5f)) + smooth(130, 60, z) + smooth(150, 95, x) + smooth(620, 660, z) + smooth(260, 215, x) * smooth(420, 480, z);
    Ground g = r > .62f ? G_FIELD : G_GRASS;
    if (wood > .5f + .3f * (vn(x / 6, z / 6, 22) - .5f)) g = G_NEEDLES;
    if (y < kShore + 1.5f * (r - .5f) && basin(x, z) < 1.2f && z < 594) g = y > kShore - 3.5f ? G_GRAVEL : G_MUD;
    if (z > 594 && fabsf(x - 470) < 40 && y < 12) g = r > .5f ? G_GRAVEL : G_CONCRETE;
    const Lane* who = nullptr;
    const float d = laneDist(x, z, &who);
    if (who && d < (who->mesh ? .8f : .2f) + 1.4f * (vn(x / 2.5f, z / 2.5f, 23) - .3f)) g = who->mesh ? (who->g == G_GRAVEL ? G_GRAVEL : G_DIRT) : who->g;
    for (const Pad& p : PADS) if (p.paint && hypotf(x - p.x, z - p.z) < p.r + 2.5f * (vn(x / 3, z / 3, 24) - .5f)) g = p.g;
    if (slope > .85f && g != G_COBBLE) g = G_ROCK;
    ground[(size_t)(j * kGrid + i)] = g;
  }
  // Carreteras: cinta propia, partida por sectores
  for (const Lane& l : lanes) if (l.mesh) {
    Mat m; m.tex = l.g == G_ROAD ? L_ROAD : L_GRAVEL, m.wet = l.g == G_ROAD; if (l.g == G_GRAVEL) m.color = rgb(214, 200, 182);
    std::vector<Builder> bs(kSectors);
    float s = 0;
    V3 pa{}, pb{}; float ps = 0;
    for (size_t i = 0; i < l.p.size(); ++i) {
      const V2 a = l.p[i ? i - 1 : 0], c = l.p[std::min(i + 1, l.p.size() - 1)];
      const float dx = c.u - a.u, dz = c.v - a.v, q = l.w / 2 / hypotf(dx, dz);
      const V3 o{l.p[i].u, l.y[i] + .03f, l.p[i].v}, L{o.x + dz * q, o.y, o.z - dx * q}, R{o.x - dz * q, o.y, o.z + dx * q};
      if (i) s += len(o - (pa + pb) * .5f);
      if (i) {
        const V3 mid = (o + (pa + pb) * .5f) * .5f;
        if (mid.x > 0 && mid.z > 0 && mid.x < 768 && mid.z < 768) {
          Builder& b = bs[(size_t)((int)(mid.z / kSecM) * kSec + (int)(mid.x / kSecM))];
          b.mat = m;
          for (int e = 0; e < 2; ++e) { const V3 p0 = lerp(pa, pb, e * .5f), p1 = lerp(pa, pb, e * .5f + .5f), n0 = lerp(L, R, e * .5f), n1 = lerp(L, R, e * .5f + .5f); b.quad(p0, p1, n1, n0, {e * .5f, ps / 7}, {e * .5f + .5f, ps / 7}, {e * .5f + .5f, s / 7}, {e * .5f, s / 7}); }
        }
      }
      pa = L, pb = R, ps = s;
    }
    for (int q = 0; q < kSectors; ++q) if (bs[(size_t)q].count()) { const V3 org{(q % kSec) * kSecM, 0, (q / kSec) * kSecM}; Model md = bs[(size_t)q].finish(60); piece.push_back({md, {}, org, q, -1, MK_ROAD}); for (auto& p : piece.back().out.parts) for (auto& v : p.v) v.p = v.p - org; piece.back().out.bound.c = piece.back().out.bound.c - org; }
  }
  // Agua que queda al pie de la presa
  for (int q = 0; q < kSectors; ++q) {
    Builder b;
    Mat m; m.tex = L_WATER, m.scroll = true; b.mat = m;
    const float ox = (q % kSec) * kSecM, oz = (q / kSec) * kSecM;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) {
      const float x = ox + i * 8, z = oz + j * 8;
      if (z >= 592 || basin(x + 4, z + 4) > 1) continue;
      bool wet = false;
      for (int a = 0; a <= 4; ++a) for (int c = 0; c <= 4; ++c) wet |= height(x + a * 2.f, z + c * 2.f) < kPool;
      if (wet) b.quad({i * 8.f, kPool, j * 8.f + 8}, {i * 8.f + 8, kPool, j * 8.f + 8}, {i * 8.f + 8, kPool, j * 8.f}, {i * 8.f, kPool, j * 8.f}, {x / 6, z / 6 + 1.3f}, {x / 6 + 1.3f, z / 6 + 1.3f}, {x / 6 + 1.3f, z / 6}, {x / 6, z / 6});
    }
    if (b.count()) piece.push_back({b.finish(30), {}, {ox, 0, oz}, q, -1, MK_WATER});
  }
}
// ---- Presa ------------------------------------------------------------------------------------------------------------
void Map::dam() {
  Mat c; c.tex = L_CONCRETE;
  Mat r; r.tex = L_ROAD, r.wet = true;
  constexpr float zu = 593, zd = 601, foot = 611;                      // cara de aguas arriba, borde de aguas abajo y pie
  for (int i = 0; i < 10; ++i) {
    const float x0 = DX0 + i * 20, x1 = x0 + 20, xm = (x0 + x1) / 2;
    const int q = (int)(597 / kSecM) * kSec + (int)(xm / kSecM);
    const V3 org{floorf(xm / kSecM) * kSecM, 0, floorf(597 / kSecM) * kSecM};
    Builder b;
    b.xf = translate(org * -1);
    auto wall = [&](V3 a, V3 e, V3 f, V3 g, float w, float hgt) { const int nx = 5, ny = 6; b.mat = c; for (int v = 0; v < ny; ++v) for (int u = 0; u < nx; ++u) { auto P = [&](int s, int t) { return lerp(lerp(a, e, (float)s / nx), lerp(g, f, (float)s / nx), (float)t / ny); }; b.quad(P(u, v), P(u + 1, v), P(u + 1, v + 1), P(u, v + 1), {(float)u / nx * w / 5, -(float)v / ny * hgt / 5}, {(u + 1.f) / nx * w / 5, -(float)v / ny * hgt / 5}, {(u + 1.f) / nx * w / 5, -(v + 1.f) / ny * hgt / 5}, {(float)u / nx * w / 5, -(v + 1.f) / ny * hgt / 5}); } };
    wall({x1, 2, zu}, {x0, 2, zu}, {x0, kCrest, zu}, {x1, kCrest, zu}, 20, 36);                                            // aguas arriba
    wall({x0, 6, foot}, {x1, 6, foot}, {x1, kCrest - 4, zd}, {x0, kCrest - 4, zd}, 20, 34), wall({x0, kCrest - 4, zd}, {x1, kCrest - 4, zd}, {x1, kCrest, zd}, {x0, kCrest, zd}, 20, 4);
    b.mat = r; for (int e = 0; e < 5; ++e) { const float a = x0 + e * 4; b.quad({a, kCrest, zd}, {a + 4, kCrest, zd}, {a + 4, kCrest, zu}, {a, kCrest, zu}, {0, e * .57f}, {0, e * .57f + .57f}, {1, e * .57f + .57f}, {1, e * .57f}); }
    b.mat = c;
    for (float z : {zu + .2f, zd - .2f}) b.box({xm, kCrest + .5f, z}, {20, 1.0f, .4f}, 5, Builder::SKIP_NY | Builder::SKIP_PX | Builder::SKIP_NX);
    for (int e = 0; e < 2; ++e) b.box({x0 + 5 + e * 10.f, 20, zd + 2.6f}, {1.4f, 34, 6}, 5, Builder::SKIP_NY | Builder::SKIP_NZ);   // contrafuertes
    piece.push_back({b.finish(30), {}, org, q, -1, MK_ALWAYS});
    col.push_back({xm, 597, 1, 0, 10, 4, 0, kCrest, CK_FLOOR});
    for (float z : {zu + .2f, zd - .2f}) col.push_back({xm, z, 1, 0, 10, .25f, kCrest - .5f, kCrest + 1.05f, CK_WALL});
    col.push_back({xm, zu, 1, 0, 10, .5f, -5, kCrest - 1, CK_WALL});
    if (fabsf(xm - 470) > 22) col.push_back({xm, 606, 1, 0, 10, 5, -5, 33, CK_WALL});
    Builder f; f.xf = scale({.125f, .125f, .125f}); f.mat = c;
    f.quad({x1, 2, zu}, {x0, 2, zu}, {x0, kCrest + 1, zu}, {x1, kCrest + 1, zu}, {0, 6}, {4, 6}, {4, 0}, {0, 0}), f.quad({x0, 6, foot}, {x1, 6, foot}, {x1, kCrest + 1, zd}, {x0, kCrest + 1, zd}, {0, 6}, {4, 6}, {4, 0}, {0, 0}), f.quad({x0, kCrest + .9f, zd}, {x1, kCrest + .9f, zd}, {x1, kCrest + .9f, zu}, {x0, kCrest + .9f, zu});
    BuildingDef bd{}; snprintf(bd.name, sizeof bd.name, "presa%d", i); bd.x = xm, bd.z = 599, bd.c = 1, bd.hx = 10, bd.hz = 6, bd.y0 = 2, bd.y1 = kCrest, bd.far = (uint16_t)farModel.size(); farModel.push_back(f.finish(20)), building.push_back(bd);
    piece.back().building = (int)building.size() - 1;
    if (i % 2 == 0) put(Prop::LAMPPOST, x0 + 10, zd - .75f, 180, kCrest), light(("presa_f" + std::to_string(i / 2)).c_str(), x0 + 10, kCrest + 3.8f, zd - .75f, 13, .9f, LK_STREET, LG_DAM, false);
  }
  site("presa_oeste", 368, 597, 90, kCrest), site("presa_centro", 462, 597, 90, kCrest), site("presa_este", 556, 597, 90, kCrest), site("presa_mira", 462, 594.4f, 180, kCrest);
  // Central: sala de turbinas, control y galeria hacia el cuerpo de la presa
  Plan p(60, 32);
  p.room(1, 1, 38, 30).room(40, 1, 19, 12).room(40, 14, 19, 17).door(39, 6, 1, 2).door(39, 22, 1, 2).door(47, 13, 2, 1).door(18, 31, 2, 1).door(8, 0, 2, 1).win(4, 31, 6, 1).win(26, 31, 8, 1).win(45, 31, 6, 1).win(0, 8, 1, 5).win(0, 19, 1, 5).win(59, 18, 1, 6);
  Look l; l.wall = L_CONCRETE, l.base = L_CONCRETE, l.in = L_TILEWALL, l.floor = L_CEMENT, l.ceil = L_CONCRETE, l.room = 6.4f, l.height = 7.6f, l.gable = false, l.windows = false;
  house("central", 470, 629, 0, p, l, {{"central_galeria", Prop::DOOR2, 2}, {"central_control", Prop::DOOR2, 2}, {"central_oficina", Prop::DOOR2, 0}, {"central_almacen", Prop::DOOR2, 0}, {"central_puerta", Prop::DOOR2, 2}},
        {{Prop::TURBINE, -10, 1, 0}, {Prop::TURBINE, -2, 1, 0}, {Prop::PANEL, -4, -6.9f, 0}, {Prop::VALVE, -10, 4.6f, 0}, {Prop::VALVE, -2, 4.6f, 0}, {Prop::VALVE, -14, -5, 0}, {Prop::PIPE, -10, -4, 90, .5f}, {Prop::PIPE, -2, -4, 90, .5f}, {Prop::PIPE, -6, -7.2f, 0, 4.6f}, {Prop::PIPE, -9, -7.2f, 0, 4.6f}, {Prop::PIPE, -3, -7.2f, 0, 4.6f},
         {Prop::BARREL, 3.6f, 6.4f, 0}, {Prop::BARREL, 3.0f, 7.0f, 40}, {Prop::CRATE, -14.1f, 6.8f, 10}, {Prop::CRATE, -13.0f, 7.0f, 80}, {Prop::CABINET, 3.9f, -4, -90}, {Prop::LEVER, 1.8f, -6.9f, 0}, {Prop::RAIL, -10, 4.0f, 0}, {Prop::RAIL, -2, 4.0f, 0},
         {Prop::PANEL, 8, -6.9f, 0}, {Prop::PANEL, 10, -6.9f, 0}, {Prop::PANEL, 12, -6.9f, 0}, {Prop::DESK, 9, -4.0f, 180}, {Prop::CHAIR, 9, -3.0f, 180}, {Prop::CABINET, 14.1f, -4, -90}, {Prop::PICTURE3, 6, -1.68f, 180, 1.6f}, {Prop::PHONE, 9.4f, -4, 180, .77f}, {Prop::RADIO, 8.5f, -4, 170, .77f},
         {Prop::DESK, 12.6f, 3, 90}, {Prop::CHAIR, 11.6f, 3, 90}, {Prop::BOOKCASE, 14.3f, 6.2f, -90}, {Prop::BOOKCASE, 14.3f, 0.2f, -90}, {Prop::WARDROBE, 7, 7.0f, 180}, {Prop::PICTURE3, 10, -.72f, 0, 1.6f}, {Prop::TABLE, 7.6f, 2.6f, 0}, {Prop::STOVE, 5.4f, .4f, 0}},
        {{"central_t1", -10, 5.6f, 2, 11, .9f, LK_TUBE, LG_NONE, false}, {"central_t2", -2, 5.6f, 2, 11, .9f, LK_TUBE, LG_NONE, false}, {"central_t3", -6, 5.6f, -5, 11, .9f, LK_TUBE, LG_NONE, false}, {"control_luz", 9, 4.6f, -4, 9, .9f, LK_TUBE, LG_NONE, false}, {"oficina_luz", 9.5f, 4.6f, 3, 9, .8f, LK_BULB, LG_NONE, false}},
        {{Prop::Count, -5, 10.5f, 0}, {Prop::Count, -5, 6, 180}, {Prop::Count, -10, 5.6f, 180}, {Prop::Count, -2, 5.6f, 180}, {Prop::Count, -4, -5.9f, 180}, {Prop::Count, 1.8f, -6, 180}, {Prop::Count, 9, -5.7f, 180}, {Prop::Count, 12, 5, 90}, {Prop::Count, -10.5f, -6.4f, 180}, {Prop::Count, -13.9f, -4.2f, 180}, {Prop::Count, 6, 4.6f, 90}, {Prop::Count, -6, 1, 0}},
        {"central_fuera", "central_entrada", "turbina1", "turbina2", "central_panel", "central_palanca", "control_mesa", "oficina_mesa", "central_fondo", "valvula3", "oficina_centro", "central_medio"});
  Plan g(80, 5, '#');
  g.room(1, 1, 78, 3).door(79, 1, 1, 2).door(6, 4, 2, 1);
  Look lg; lg.wall = lg.base = lg.in = lg.ceil = L_CONCRETE, lg.floor = L_CEMENT, lg.room = 2.5f, lg.height = 2.6f, lg.flat = false, lg.gable = false, lg.windows = false;
  std::vector<LampSpec> gl;
  static char nm[6][16];
  for (int i = 0; i < 6; ++i) snprintf(nm[i], 16, "galeria_%d", i), gl.push_back({nm[i], -17.f + i * 6.8f, 2.25f, 0, 6, .75f, LK_TUBE, LG_NONE, false});
  house("galeria", 476.f, 604.75f, 0, g, lg, {{"galeria_fin", Prop::DOOR2, 2}, {"galeria_puerta", Prop::DOOR2, 0}}, {{Prop::PIPE, -14, -.62f, 0, 2.1f}, {Prop::PIPE, -8, -.62f, 0, 2.1f}, {Prop::PIPE, 2, -.62f, 0, 2.1f}, {Prop::PIPE, 9, -.62f, 0, 2.1f}, {Prop::VALVE, 17.6f, -.45f, 0}, {Prop::BARREL, -18.8f, -.4f, 0}}, gl,
        {{Prop::Count, -17.5f, 0, 90}, {Prop::Count, 0, 0, 90}, {Prop::Count, 17.6f, .3f, 90}, {Prop::Count, -16.5f, .4f, 0}}, {"galeria_a", "galeria_b", "galeria_c", "galeria_entrada"}, 9);
  Plan tn(6, 30, ' ');   // paso entre la galeria y la sala
  tn.set(0, 0, 1, 30, '#').set(5, 0, 1, 30, '#').room(1, 0, 4, 30);
  house("tunel", 459.5f, 613.5f, 0, tn, lg, {}, {{Prop::PIPE, -.85f, -4, 90, 2.0f}, {Prop::PIPE, -.85f, 2, 90, 2.0f}}, {{"tunel_luz", 0, 2.25f, 0, 8, .7f, LK_TUBE, LG_NONE, false}}, {{Prop::Count, 0, 0, 0}}, {"tunel_c"}, 9);
  put(Prop::TRAFO, 445, 628, 90), put(Prop::TRAFO, 445, 634, 90), put(Prop::FLOOD, 451, 651, 150), put(Prop::FLOOD, 489, 651, 210), put(Prop::JEEP, 456, 655, 80), put(Prop::BARREL, 487, 641, 0), put(Prop::CRATE, 488.4f, 642.4f, 20);
  light("foco_a", 451, 12.4f, 651, 15, 1.1f, LK_FLOOD, LG_NONE, false), light("foco_b", 489, 12.4f, 651, 15, 1.1f, LK_FLOOD, LG_NONE, false);
  site("central_patio", 465, 650, 180), site("central_camino", 432, 656, 90), site("foco_a", 452, 650, 0), site("foco_b", 488, 650, 0), site("trafo", 447.5f, 631, -90);
}
// ---- Pueblo nuevo --------------------------------------------------------------------------------------------------------
void Map::village() {
  Look s;
  auto look = [&](int i) { Look l; static const LTex W[3] = {L_PLASTER, L_STONE, L_PLASTER}; static const uint16_t T[4] = {0xFFFF, rgb(238, 220, 196), rgb(220, 226, 220), rgb(244, 232, 214)}; l.wall = W[i % 3], l.tint = T[i % 4], l.roof = i % 4 == 2 ? L_TILES : L_SLATE, l.height = i % 3 == 0 ? 5.6f : i % 3 == 1 ? 5.2f : 6.1f; return l; };
  // Bar de Amparo, en el lado este de la plaza
  Plan bar(28, 18);
  bar.room(1, 1, 8, 16).room(10, 1, 17, 16).door(3, 0, 2, 1).door(9, 4, 1, 2).door(17, 17, 2, 1).win(12, 17, 3, 1).win(21, 17, 4, 1).win(27, 5, 1, 3).win(27, 11, 1, 3).win(0, 6, 1, 3).win(13, 0, 3, 1);
  Look lb = look(0); lb.in = L_PLANKS, lb.inTint = rgb(226, 206, 180), lb.floor = L_FLOORTILE;
  house("bar", 281, 256, -90, bar, lb, {{"bar_trasera", Prop::DOOR1, 0}, {"bar_almacen", Prop::DOOR0, 0}, {"bar_puerta", Prop::DOOR0, 0}},
        {{Prop::COUNTER, -.6f, -1.9f, 90}, {Prop::COUNTER, -.6f, -.9f, 90}, {Prop::COUNTER, -.6f, .1f, 90}, {Prop::COUNTER, -.6f, 1.1f, 90}, {Prop::BOTTLES, -2.05f, -.9f, 90}, {Prop::BOTTLES, -2.05f, .1f, 90}, {Prop::BOTTLES, -2.05f, 1.1f, 90}, {Prop::COFFEE, -.62f, -1.8f, 90, 1.08f}, {Prop::PHONE, -.6f, 1.2f, 100, 1.08f},
         {Prop::STOOL, .35f, -1.7f, 0}, {Prop::STOOL, .35f, -.6f, 0}, {Prop::STOOL, .35f, .5f, 0}, {Prop::RTABLE, 3.6f, -2.4f, 0}, {Prop::CHAIR, 2.8f, -2.4f, 90}, {Prop::CHAIR, 4.4f, -2.4f, -90}, {Prop::RTABLE, 4.6f, .6f, 0}, {Prop::CHAIR, 4.6f, -.2f, 0}, {Prop::CHAIR, 4.6f, 1.4f, 180}, {Prop::RTABLE, 2.6f, 2.3f, 0}, {Prop::CHAIR, 3.4f, 2.4f, -90},
         {Prop::STOVE, 5.7f, -3.5f, 0}, {Prop::TV, 1.2f, -3.5f, 0}, {Prop::PICTURE0, 6.42f, -1.2f, -90, 1.7f}, {Prop::PICTURE2, 2.4f, -3.92f, 0, 1.7f}, {Prop::CLOCK, 3.6f, -3.7f, 0}, {Prop::CLAMP, 0, 0, 0, 2.7f}, {Prop::CLAMP, 4, -.6f, 0, 2.7f},
         {Prop::BARREL, -6, 2.8f, 0}, {Prop::BARREL, -5.2f, 3.1f, 0}, {Prop::CRATE, -3.6f, 3.0f, 5}, {Prop::CRATE, -3.6f, 3.0f, 30, .78f}, {Prop::CABINET, -6.1f, -2, 90}, {Prop::SINK, -3.2f, -3.3f, 0}, {Prop::CLAMP, -4.6f, 0, 0, 2.7f}},
        {{"bar_l1", 0, 2.35f, 0, 8, .85f, LK_BULB, LG_BAR, true}, {"bar_l2", 4, 2.35f, -.6f, 8, .85f, LK_BULB, LG_BAR, true}, {"bar_l3", -4.6f, 2.35f, 0, 7, .7f, LK_BULB, LG_BAR, true}},
        {{Prop::Count, 2, 6, 0}, {Prop::Count, 2, 3.2f, 180}, {Prop::Count, -1.35f, -.4f, 90}, {Prop::Count, .75f, -.2f, -90}, {Prop::Count, 3.6f, 1.6f, 45}, {Prop::Count, -5.3f, -2, -90}, {Prop::Count, -4.6f, .4f, 0}, {Prop::Count, -5, -5.6f, 180}, {Prop::Count, 2.8f, -2.4f, 90}, {Prop::Count, 4.4f, -2.4f, -90}, {Prop::Count, 4.6f, 1.4f, 180}, {Prop::Count, 3.4f, 8.0f, 200}},
        {"bar_fuera", "bar_entrada", "bar_barra", "bar_cliente", "bar_mesa", "bar_cuadro", "bar_almacen_c", "bar_detras", "bar_s1", "bar_s2", "bar_s3", "bar_calle"});
  // Ayuntamiento, al norte
  Plan ay(26, 18);
  ay.room(1, 8, 24, 9).room(1, 1, 11, 6).room(13, 1, 12, 6).door(12, 17, 2, 1).door(5, 7, 2, 1).door(18, 7, 2, 1).win(4, 17, 4, 1).win(18, 17, 4, 1).win(0, 2, 1, 4).win(25, 2, 1, 4);
  Look la = look(1); la.wall = L_STONE, la.height = 6.4f, la.in = L_LIME, la.inTint = rgb(226, 214, 190);
  house("ayuntamiento", 251, 281, 180, ay, la, {{"archivo_puerta", Prop::DOOR0, 2}, {"alcaldia_puerta", Prop::DOOR0, 0}, {"ayto_puerta", Prop::DOOR0, 0}},
        {{Prop::DESK, 3.4f, -2.2f, 0}, {Prop::ARMCHAIR, 3.4f, -3.3f, 0}, {Prop::CHAIR, 2.8f, -1.2f, 180}, {Prop::BOOKCASE, 5.6f, -3.5f, 0}, {Prop::PICTURE3, 1.6f, -3.92f, 0, 1.6f}, {Prop::PHONE, 3.9f, -2.2f, 0, .77f}, {Prop::TLAMP, 2.9f, -2.3f, 0, .77f}, {Prop::BOOKCASE, -5.6f, -3.7f, 0}, {Prop::BOOKCASE, -4.5f, -3.7f, 0}, {Prop::BOOKCASE, -3.4f, -3.7f, 0}, {Prop::BOOKCASE, -2.3f, -3.7f, 0}, {Prop::TABLE, -3.4f, -2.0f, 0}, {Prop::CHAIR, -3.4f, -1.2f, 180},
         {Prop::BENCH, -5.6f, 1.6f, 90}, {Prop::BENCH, 5.6f, 1.6f, -90}, {Prop::PICTURE1, -3, .42f, 0, 1.7f}, {Prop::PICTURE0, 1.5f, .42f, 0, 1.7f}, {Prop::CLOCK, 0, .62f, 0}, {Prop::CLAMP, 0, 2.4f, 0, 2.7f}, {Prop::CLAMP, 3.4f, -2, 0, 2.7f}, {Prop::CLAMP, -3.4f, -2, 0, 2.7f}},
        {{"ayto_l1", 0, 2.35f, 2.4f, 8, .85f, LK_BULB, LG_HALL, true}, {"ayto_l2", 3.4f, 2.35f, -2, 7, .85f, LK_BULB, LG_HALL, true}, {"ayto_l3", -3.4f, 2.35f, -2, 7, .8f, LK_BULB, LG_HALL, true}},
        {{Prop::Count, 0, 6, 0}, {Prop::Count, 0, 2.6f, 180}, {Prop::Count, 3.4f, -3.0f, 0}, {Prop::Count, 3.2f, -1.0f, 180}, {Prop::Count, -3.4f, -2.8f, 180}, {Prop::Count, -3.4f, -.9f, 180}}, {"ayto_fuera", "ayto_entrada", "alcaldia_silla", "alcaldia_mesa", "archivo_fondo", "archivo_mesa"});
  // Casas cerradas alrededor
  const float H[][5] = {{212, 262, 90, 9, 8}, {214, 236, 80, 10, 8}, {232, 217, 30, 9, 8}, {288, 232, -50, 9, 9}, {293, 276, -110, 10, 8}, {218, 284, 120, 8, 8}, {196, 248, 90, 9, 7}, {302, 246, -90, 9, 8}, {262, 200, 60, 9, 8}, {298, 206, -120, 9, 8}, {210, 312, 100, 9, 8}, {256, 330, -80, 10, 8}, {218, 338, 100, 9, 7}, {250, 306, -75, 8, 7}, {326, 150, -150, 9, 8}, {282, 302, 200, 9, 8}};
  static char nm[16][12];
  for (int i = 0; i < 16; ++i) snprintf(nm[i], 12, "casa%02d", i + 1), solid(nm[i], H[i][0], H[i][1], H[i][2], H[i][3], H[i][4], look(i + 2));
  // Casa Vidal: la casa de la abuela
  Plan cv(30, 24);
  cv.room(1, 1, 11, 10).room(13, 1, 4, 10).room(18, 1, 11, 10).room(1, 12, 10, 11).room(12, 12, 6, 11).room(19, 12, 10, 11);
  cv.door(12, 5, 1, 2).door(17, 5, 1, 2).arch(14, 11, 2, 1).door(11, 16, 1, 2).arch(18, 16, 1, 3).door(14, 23, 2, 1).door(14, 0, 2, 1).win(4, 0, 4, 1).win(21, 0, 4, 1).win(0, 15, 1, 4).win(29, 15, 1, 4).win(4, 23, 3, 1).win(22, 23, 4, 1).win(0, 4, 1, 3);
  Look lv; lv.wall = L_STONE, lv.in = L_WALLPAPER, lv.height = 5.8f, lv.roof = L_SLATE;
  house("casa_vidal", 140, 372, 110, cv, lv, {{"vidal_desvan", Prop::DOOR0, 2}, {"vidal_abuela", Prop::DOOR0, 0}, {"vidal_ninos", Prop::DOOR0, 0}, {"vidal_cocina", Prop::DOOR0, 0}, {"vidal_puerta", Prop::DOOR0, 0}},
        {{Prop::BED, -5.6f, -4.3f, 0}, {Prop::WARDROBE, -2.3f, -4.9f, 0}, {Prop::DRESSER, -6.8f, -1.6f, 90}, {Prop::CANDIL, -6.8f, -1.6f, 90, .94f}, {Prop::PICTURE1, -3.9f, -.55f, 180, 1.6f}, {Prop::CHAIR, -3.4f, -2, 200}, {Prop::RUG, -4.4f, -2.8f, 0},
         {Prop::BED, 2.4f, -4.4f, 0}, {Prop::BED, 6.4f, -4.4f, 0}, {Prop::DESK, 6.7f, -1.2f, -90}, {Prop::CHAIR, 6.0f, -1.2f, 90}, {Prop::RUG, 4.4f, -3, 0}, {Prop::PICTURE0, 4.4f, -5.42f, 0, 1.6f}, {Prop::BOOKCASE, 1.8f, -.75f, 180},
         {Prop::TABLE, -4.6f, 2.8f, 0}, {Prop::CHAIR, -4.6f, 2.0f, 0}, {Prop::CHAIR, -4.6f, 3.6f, 180}, {Prop::CHAIR, -5.6f, 2.8f, 90}, {Prop::SINK, -6.8f, 4.8f, 90}, {Prop::STOVE, -6.7f, .8f, 0}, {Prop::DRESSER, -2.7f, 5.1f, 180}, {Prop::CANDIL, -4.6f, 2.8f, 0, .78f}, {Prop::CLAMP, -4.6f, 2.8f, 0, 2.7f},
         {Prop::FIREPLACE, 6.8f, 1.2f, -90}, {Prop::SOFA, 4.4f, 4.9f, 180}, {Prop::ARMCHAIR, 5.6f, 3.3f, -120}, {Prop::RTABLE, 4.2f, 3.5f, 0}, {Prop::RUG, 4.6f, 3.0f, 0}, {Prop::CLOCK, 2.4f, .75f, 0}, {Prop::PICTURE1, 4.2f, .52f, 0, 1.7f}, {Prop::RADIO, 4.2f, 3.5f, 180, .78f}, {Prop::CLAMP, 4.6f, 2.8f, 0, 2.7f},
         {Prop::DRESSER, .9f, 2.2f, -90}, {Prop::PHONE, .9f, 2.2f, -90, .94f}, {Prop::MIRROR, -1.42f, 4.4f, 90, 1.5f}, {Prop::RUG, -.1f, 3.4f, 90}, {Prop::PICTURE2, -.95f, -2.6f, 90, 1.6f}, {Prop::PICTURE0, .95f, -4.2f, -90, 1.6f}, {Prop::CLAMP, 0, 3, 0, 2.7f}, {Prop::CLAMP, 0, -2.5f, 0, 2.7f}},
        {{"vidal_hall", 0, 2.35f, 3, 7, .8f, LK_BULB, LG_VIDAL, true}, {"vidal_pasillo", 0, 2.35f, -2.5f, 6, .7f, LK_BULB, LG_VIDAL, true}, {"vidal_salon", 4.6f, 2.35f, 2.8f, 8, .85f, LK_BULB, LG_VIDAL, true}, {"vidal_fuego", 6.3f, .5f, 1.2f, 6, .8f, LK_FIRE, LG_NONE, true}, {"vidal_cocina_l", -4.6f, 2.35f, 2.8f, 7, .8f, LK_BULB, LG_VIDAL, true},
         {"vidal_candil", -4.6f, 1.0f, 2.8f, 7, .8f, LK_CANDIL, LG_NONE, false}, {"vidal_candil_ab", -6.7f, 1.15f, -1.6f, 7, .8f, LK_CANDIL, LG_NONE, false}},
        {{Prop::Count, 0, 8, 0}, {Prop::Count, 0, 4, 180}, {Prop::Count, 0, 1, 180}, {Prop::Count, 0, -4.4f, 180}, {Prop::Count, -4.2f, -2.6f, 180}, {Prop::Count, 4.4f, -2.2f, 180}, {Prop::Count, -3.4f, 1.6f, -90}, {Prop::Count, 3.6f, 2.4f, 90}, {Prop::Count, 4.2f, 4.3f, 180}, {Prop::Count, 6.2f, 2.8f, 180}, {Prop::Count, 0, -8, 180}, {Prop::Count, -5.8f, -2.4f, 90}, {Prop::Count, -4.6f, 3.6f, 180}, {Prop::Count, 5.2f, 1.2f, 90}},
        {"vidal_fuera", "vidal_entrada", "vidal_centro", "vidal_fondo", "vidal_abuela_c", "vidal_ninos_c", "vidal_cocina_c", "vidal_salon_c", "vidal_sofa", "vidal_sillon", "vidal_detras", "vidal_comoda", "vidal_silla", "vidal_chimenea"});
  // Casa de Eladio, el velador, junto a la orilla
  Plan el(20, 16);
  el.room(1, 1, 18, 14).set(12, 1, 1, 6, '#').door(12, 4, 1, 2).door(9, 15, 2, 1).win(3, 15, 3, 1).win(14, 15, 3, 1).win(0, 6, 1, 3).win(19, 9, 1, 3).set(13, 7, 6, 1, '#');
  Look le = look(2); le.wall = L_STONE, le.height = 3.2f, le.room = 2.7f, le.roof = L_TILES, le.in = L_LIME, le.inTint = rgb(220, 200, 170);
  house("casa_eladio", 306, 320, 60, el, le, {{"eladio_cuarto", Prop::DOOR0, 0}, {"eladio_puerta", Prop::DOOR1, 0}},
        {{Prop::TABLE, -1.6f, .6f, 0}, {Prop::CHAIR, -1.6f, 1.4f, 180}, {Prop::CHAIR, -2.6f, .6f, 90}, {Prop::STOVE, -4.1f, -2.8f, 0}, {Prop::DESK, -1.6f, -3.0f, 0}, {Prop::BOOKCASE, 4.3f, 1.6f, -90}, {Prop::ARMCHAIR, 3.2f, 2.6f, -140}, {Prop::BED, 3.8f, -2.4f, 0}, {Prop::DRESSER, 1.9f, -3.2f, 0}, {Prop::SINK, -4.2f, .6f, 90},
         {Prop::CANDIL, -1.6f, .6f, 0, .78f}, {Prop::CANDIL, -2.1f, -3.1f, 30, .77f}, {Prop::CANDIL, -1.4f, -3.0f, 60, .77f}, {Prop::CANDIL, -.9f, -3.1f, 10, .77f}, {Prop::CANDIL, 4.3f, 1.4f, 0, 2.0f}, {Prop::PICTURE3, -3.2f, -3.42f, 0, 1.6f}, {Prop::PICTURE1, .6f, -3.42f, 0, 1.6f}},
        {{"eladio_candil", -1.6f, 1.0f, .6f, 8, .9f, LK_CANDIL, LG_ELADIO, true}, {"eladio_taller", -1.5f, 1.1f, -3, 6, .7f, LK_CANDIL, LG_ELADIO, true}, {"eladio_estante", 4.2f, 2.3f, 1.4f, 5, .5f, LK_CANDIL, LG_ELADIO, true}},
        {{Prop::Count, 0, 6, 0}, {Prop::Count, 0, 2.6f, 180}, {Prop::Count, -1.4f, -2.0f, 180}, {Prop::Count, -.4f, 1.2f, -90}, {Prop::Count, 3.0f, 2.3f, -140}, {Prop::Count, -1.6f, 1.5f, 180}}, {"eladio_fuera", "eladio_entrada", "eladio_taller", "eladio_mesa", "eladio_sillon", "eladio_silla"});
  // Caseta del transformador
  Plan ct(12, 10);
  ct.room(1, 1, 10, 8).door(5, 9, 2, 1).win(1, 0, 2, 1);
  Look lc; lc.wall = lc.base = L_CONCRETE, lc.in = L_CONCRETE, lc.floor = L_CEMENT, lc.ceil = L_CONCRETE, lc.height = 3.2f, lc.room = 2.8f, lc.gable = false, lc.windows = false;
  house("caseta", 318, 196, -60, ct, lc, {{"caseta_puerta", Prop::DOOR2, 2}}, {{Prop::TRAFO, -1.3f, -.9f, 0}, {Prop::CABINET, 1.4f, -1.6f, 0}, {Prop::LEVER, 2.1f, -.2f, -90}, {Prop::CRATE, -2.0f, 1.4f, 0}}, {{"caseta_luz", 0, 2.5f, 0, 7, .8f, LK_TUBE, LG_NONE, false}}, {{Prop::Count, 0, 4.4f, 0}, {Prop::Count, 0, .8f, 180}, {Prop::Count, 1.4f, -.8f, 180}, {Prop::Count, 1.4f, .1f, 90}}, {"caseta_fuera", "caseta_dentro", "caseta_cuadro", "caseta_palanca"});
  // Plaza, calles y cementerio
  put(Prop::WELL, 250, 250, 0), site("plaza", 250, 243, 0), site("plaza_sur", 259, 230, 0), site("plaza_norte", 238, 268, 180), site("pozo", 247.8f, 250, 90);
  for (const V3 q : {V3{243, 0, 262}, V3{262, 0, 262}, V3{264, 0, 240}, V3{238, 0, 238}}) put(Prop::BENCH, q.x, q.z, q.x > 250 ? -90 : 90);
  const float F[][2] = {{236, 252}, {264, 252}, {250, 232}, {250, 268}, {274, 214}, {298, 184}, {228, 292}, {236, 330}, {286, 316}, {206, 226}, {160, 354}};
  for (int i = 0; i < 11; ++i) put(Prop::LAMPPOST, F[i][0], F[i][1], 0), light(("farola" + std::to_string(i)).c_str(), F[i][0], height(F[i][0], F[i][1]) + 3.8f, F[i][1], 13, 1.0f, LK_STREET, LG_VILLAGE);
  site("farola_a", 237.2f, 252, -90), site("farola_b", 262.8f, 252, 90), site("farola_c", 250, 233.4f, 180), site("farola_d", 250, 266.6f, 0);
  put(Prop::VAN, 266, 222, 200), site("furgoneta", 263.6f, 222.8f, 60), put(Prop::JEEP, 231, 274, 100), put(Prop::BOAT, 332, 328, 70), put(Prop::CART, 208, 298, 40), put(Prop::HAY, 188, 262, 0), put(Prop::HAY, 186.4f, 263.4f, 40), put(Prop::WOODPILE, 150, 384, 20), put(Prop::WOODPILE, 300, 330, 60), put(Prop::BARREL, 289, 262, 0), put(Prop::CRATE, 290, 249, 20), put(Prop::CART, 128, 384, 100);
  for (int j = 0; j < 4; ++j) for (int i = 0; i < 5; ++i) { const float x = 168 + i * 3.4f + .6f * hh(i, j, 3), z = 186 + j * 4.2f; put(Prop::GRAVE, x, z, 180 + 10 * (hh(i, j, 4) - .5f)); }
  put(Prop::CROSS, 178, 206, 180), site("cementerio", 184, 202, 200), site("tumbas", 176, 194, 180), site("tumba_mateo", 175.4f, 187.4f, 180);
  for (int i = 0; i < 8; ++i) put(Prop::WALL3, 165.5f + i * 3.f, 181.5f, 0), put(Prop::WALL3, 162.5f, 184 + i * 3.f, 90), put(Prop::WALL3, 190.5f, 184 + i * 3.f - (i > 5 ? 0 : 0), 90);
  for (int i = 0; i < 5; ++i) put(Prop::FENCE, 152 + i * 3.f, 356 - i * 1.4f, 25), put(Prop::FENCE, 318 + i * 1.6f, 306 + i * 2.6f, -58);
  put(Prop::SIGNPOST, 357, 100, 150), site("cartel_pueblo", 357, 100, 150), put(Prop::SIGNPOST, 388, 95, 190), site("cartel_mirador", 388, 95, 190), put(Prop::BENCH, 391, 90, -40), site("mirador", 389, 94, -30), site("entrada", 362, 30, 0), site("carretera", 330, 154, 40), site("curva", 366, 70, 0);
  for (int i = 0; i < 5; ++i) put(Prop::RAIL, 397.4f - i * 1.35f, 87 + i * 1.5f, 48);
  for (const V3 q : {V3{300, 0, 178}, V3{284, 0, 190}, V3{270, 0, 206}, V3{242, 0, 224}, V3{226, 0, 256}, V3{222, 0, 300}, V3{246, 0, 356}, V3{270, 0, 408}, V3{292, 0, 470}, V3{312, 0, 528}}) put(Prop::POLE, q.x, q.z, 30);
  site("camino_vidal", 196, 322, 60), site("camino_presa", 262, 398, 10), site("orilla", 330, 339, -80), site("bajada", 356, 344, -70), site("camino_presa2", 304, 520, 10), site("tras_plaza", 222, 292, 30), site("camino_eladio", 276, 312, -80), site("callejon", 260, 301, -60);
}
// ---- Bosque ---------------------------------------------------------------------------------------------------------------
void Map::forest() {
  Plan cb(18, 14);
  cb.room(1, 1, 16, 12).door(8, 13, 2, 1).win(3, 13, 3, 1).win(12, 13, 3, 1).win(0, 5, 1, 3).win(17, 5, 1, 3);
  Look l; l.wall = l.base = L_PLANKS, l.tint = rgb(214, 190, 160), l.in = L_PLANKS, l.height = 3.0f, l.room = 2.6f, l.roof = L_SLATE;
  house("cabana", 640, 345, 90, cb, l, {{"cabana_puerta", Prop::DOOR1, 0}},
        {{Prop::BED, -3.2f, -1.9f, 0}, {Prop::DESK, 1.2f, -2.5f, 0}, {Prop::CHAIR, 1.2f, -1.6f, 180}, {Prop::RADIO, .8f, -2.6f, 0, .77f}, {Prop::STOVE, 3.4f, -2.3f, 0}, {Prop::TABLE, 2.6f, 1.6f, 0}, {Prop::CHAIR, 2.6f, .8f, 0}, {Prop::BOOKCASE, -3.8f, 1.2f, 90}, {Prop::PICTURE3, -1, -2.92f, 0, 1.6f}, {Prop::TLAMP, 1.6f, -2.6f, 0, .77f}, {Prop::RUG, -.4f, .4f, 0}, {Prop::CLAMP, 0, 0, 0, 2.5f}},
        {{"cabana_luz", 0, 2.15f, 0, 8, .85f, LK_BULB, LG_CABIN, false}, {"cabana_estufa", 3.4f, .5f, -1.8f, 5, .7f, LK_FIRE, LG_NONE, true}}, {{Prop::Count, 0, 5.4f, 0}, {Prop::Count, 0, 2.0f, 180}, {Prop::Count, .9f, -1.5f, 180}, {Prop::Count, -1.4f, .4f, 90}, {Prop::Count, 2.6f, .7f, 0}}, {"cabana_fuera", "cabana_dentro", "cabana_radio", "cabana_centro", "cabana_silla"});
  put(Prop::GENSET, 636, 352.5f, 0), site("generador", 636, 353.8f, 180), light("cabana_foco", 645.4f, height(645, 349) + 3.0f, 349.4f, 13, 1.0f, LK_FLOOD, LG_CABIN, false), put(Prop::FLOOD, 645.4f, 349.4f, -60), put(Prop::WOODPILE, 632, 337, 100), put(Prop::JEEP, 648, 354, 30);
  // Aserradero abandonado
  Plan as(26, 18);
  as.room(1, 1, 24, 16).door(11, 17, 2, 1).arch(0, 7, 1, 4).win(4, 17, 4, 1).win(17, 17, 4, 1).win(25, 6, 1, 4);
  Look la; la.wall = la.base = L_PLANKS, la.tint = rgb(170, 164, 156), la.in = L_PLANKS, la.inTint = rgb(170, 160, 150), la.floor = L_CEMENT, la.height = 4.2f, la.room = 3.8f, la.roof = L_RUST;
  house("aserradero", 700, 232, 90, as, la, {{"aserradero_puerta", Prop::DOOR1, 0}}, {{Prop::LOG, -1, -2.4f, 0, .5f}, {Prop::TABLE, -1, -1.6f, 0, 0, 1.6f}, {Prop::CRATE, 4.6f, -2.8f, 10}, {Prop::CRATE, 4.8f, -1.8f, 60}, {Prop::BARREL, 5.4f, 2.6f, 0}, {Prop::WOODPILE, -4.8f, 3, 90}, {Prop::CABINET, 5.7f, .6f, -90}, {Prop::LEVER, 5.6f, 1.6f, -90}},
        {{"aserradero_l", 0, 3.2f, 0, 10, .8f, LK_TUBE, LG_NONE, false}}, {{Prop::Count, 0, 6, 0}, {Prop::Count, 0, 2.6f, 180}, {Prop::Count, 4.6f, .8f, 90}, {Prop::Count, -4.2f, -2.8f, 45}}, {"aserradero_fuera", "aserradero_dentro", "aserradero_cuadro", "aserradero_rincon"});
  put(Prop::LOG, 690, 222, 30), put(Prop::LOG, 689, 224.4f, 26), put(Prop::CART, 706, 244, 70);
  // Humilladero: cruz, candil y bancos en un claro
  put(Prop::CROSS, 545, 300, 90), put(Prop::CANDIL, 546.0f, 300, 90, height(546, 300) + .62f), light("humilladero", 546, height(546, 300) + 1.2f, 300, 9, .9f, LK_CANDIL, LG_NONE, false), site("humilladero", 548.6f, 300, 90), put(Prop::BENCH, 545, 304.6f, 180), site("claro", 556, 300, 90);
  // Linea electrica
  const float T[][2] = {{334, 176}, {388, 150}, {452, 164}, {516, 200}, {566, 250}, {592, 318}, {600, 388}, {602, 458}, {584, 528}, {540, 566}};
  for (int i = 0; i < 10; ++i) put(Prop::TOWER, T[i][0], T[i][1], 40.f + i * 14, height(T[i][0], T[i][1]) - .5f), site(("torre" + std::to_string(i + 1)).c_str(), T[i][0] + 2.6f, T[i][1] + 1.5f, 0);
  put(Prop::CABINET, 568.4f, 252, 60), site("cuadro_bosque", 569.4f, 252.7f, 240), put(Prop::CABINET, 603, 460.5f, 200), site("cuadro_bosque2", 602.6f, 461.7f, 20);
  site("bosque_entrada", 446, 122, -60), site("bosque_a", 524, 168, -50), site("bosque_b", 590, 222, -30), site("bosque_c", 618, 290, -10), site("bosque_d", 650, 405, 0), site("bosque_e", 656, 470, 10), site("bosque_f", 640, 540, 40), site("bosque_g", 604, 584, 80), site("aserradero_camino", 662, 246, -100);
  light("farola_bosque_a", 526, height(526, 171) + 3.8f, 171, 12, .95f, LK_STREET, LG_NONE, false), put(Prop::LAMPPOST, 526, 171, 0), light("farola_bosque_b", 621, height(621, 287) + 3.8f, 287, 12, .95f, LK_STREET, LG_NONE, false), put(Prop::LAMPPOST, 621, 287, 0), light("farola_bosque_c", 653, height(653, 440) + 3.8f, 440, 12, .95f, LK_STREET, LG_NONE, false), put(Prop::LAMPPOST, 653, 440, 0);
}
// ---- Pueblo viejo -----------------------------------------------------------------------------------------------------------
void Map::oldTown() {
  auto ruin = [&](const char* n, float x, float z, float yaw, int w, int d, int split, float hgt) {
    Plan p(w, d);
    p.room(1, 1, w - 2, d - 2);
    if (split) p.set(split, 1, 1, d - 2, '#').arch(split, d / 2 - 1, 1, 3);
    p.arch(w / 2 - 1, d - 1, 3, 1).arch(2, 0, 2, 1).arch(w - 1, d / 2, 1, 2);
    Look l; l.ruin = true, l.height = hgt, l.wall = l.base = L_STONE;
    house(n, x, z, yaw, p, l, {}, {}, {});
  };
  ruin("ruina1", 418, 402, 90, 18, 14, 8, 4.4f), ruin("ruina2", 424, 380, 60, 16, 14, 0, 3.6f), ruin("ruina3", 446, 374, 10, 20, 14, 10, 5.0f), ruin("ruina4", 468, 384, -40, 16, 12, 0, 3.4f), ruin("ruina5", 426, 424, 110, 18, 14, 9, 4.8f), ruin("ruina6", 480, 404, -90, 18, 14, 0, 4.2f), ruin("ruina7", 398, 420, 80, 14, 12, 0, 3.0f), ruin("ruina8", 492, 430, -100, 18, 14, 9, 4.0f), ruin("ruina9", 444, 446, 180, 16, 14, 0, 4.0f), ruin("ruina10", 402, 392, 70, 14, 14, 0, 3.2f), ruin("ruina11", 498, 392, -70, 16, 14, 8, 3.8f);
  // Iglesia: nave sin tejado y torre entera
  Plan ig(20, 40);
  ig.room(1, 1, 18, 38).door(9, 39, 2, 1).win(0, 8, 1, 3).win(0, 18, 1, 3).win(0, 28, 1, 3).win(19, 8, 1, 3).win(19, 18, 1, 3).win(19, 28, 1, 3);
  Look l; l.wall = l.base = L_STONE, l.in = L_STONE, l.inTint = rgb(220, 214, 206), l.floor = L_COBBLE, l.height = 8.2f, l.room = 8.2f, l.flat = true, l.gable = false, l.windows = false;
  house("iglesia", 472, 440, 200, ig, l, {{"iglesia_puerta", Prop::DOOR1, 2}},
        {{Prop::ALTAR, 0, -7.6f, 0}, {Prop::PEW, -2.4f, 0, 180}, {Prop::PEW, 2.4f, 0, 180}, {Prop::PEW, -2.4f, 2, 180}, {Prop::PEW, 2.4f, 2, 180}, {Prop::PEW, -2.4f, 4, 184}, {Prop::PEW, 2.4f, 4, 175}, {Prop::CANDLES, -3.4f, -7.4f, 0}, {Prop::CANDLES, 3.4f, -7.4f, 0}, {Prop::CANDIL, 0, -7.6f, 0, 1.08f}, {Prop::PLATE, 0, -8.6f, 0, .02f}},
        {{"altar_candil", 0, 1.4f, -7.5f, 9, 1.0f, LK_CANDIL, LG_CHURCH, false}, {"velas_a", -3.4f, 1.1f, -7.4f, 6, .7f, LK_CANDIL, LG_CHURCH, false}, {"velas_b", 3.4f, 1.1f, -7.4f, 6, .7f, LK_CANDIL, LG_CHURCH, false}},
        {{Prop::Count, 0, 13, 0}, {Prop::Count, 0, 8.4f, 180}, {Prop::Count, 0, -5.6f, 180}, {Prop::Count, 0, 1, 180}, {Prop::Count, -3.4f, -6.4f, 180}, {Prop::Count, 3.4f, -6.4f, 180}}, {"iglesia_fuera", "iglesia_entrada", "altar", "iglesia_centro", "velas_a", "velas_b"});
  {   // torre de 24 m: su remate siempre sobresalio del agua
    const V3 c{479.6f, 14.2f, 429.4f};
    Plan t(12, 12);
    t.room(1, 1, 10, 10).arch(5, 11, 2, 1);
    Look q; q.wall = q.base = L_STONE, q.in = L_STONE, q.floor = L_COBBLE, q.height = 21, q.room = 4.2f, q.gable = false, q.flat = false, q.windows = false, q.always = true;
    house("torre", c.x, c.z, 200, t, q, {}, {{Prop::BELL, 0, 0, 0, 3.0f}}, {}, {{Prop::Count, 0, .4f, 180}, {Prop::Count, 0, 5, 0}}, {"campanario", "torre_fuera"}, c.y);
    Builder b;
    const V3 org{floorf(c.x / kSecM) * kSecM, 0, floorf(c.z / kSecM) * kSecM};
    Mat st; st.tex = L_STONE; Mat sl; sl.tex = L_SLATE;
    for (int pass = 0; pass < 2; ++pass) {
      Builder f;
      f.xf = (pass ? scale({.125f, .125f, .125f}) * translate({c.x, c.y, c.z}) : translate({c.x - org.x, c.y, c.z - org.z})) * rotY(200 * PI / 180);
      for (int e = 0; e < 4; ++e) f.mat = st, f.box({e < 2 ? -2.4f : 2.4f, 23.2f, e & 1 ? 2.4f : -2.4f}, {1.2f, 4, 1.2f}, 2.6f);
      f.box({0, 25.6f, 0}, {6.4f, .8f, 6.4f}, 2.6f);
      f.mat = sl;
      for (int e = 0; e < 4; ++e) { const float a = e * PI / 2 + PI / 4, d = a + PI / 2; f.tri({cosf(d) * 4.5f, 26, -sinf(d) * 4.5f * -1}, {cosf(a) * 4.5f, 26, sinf(a) * 4.5f}, {0, 33, 0}, {0, 2}, {2, 2}, {1, 0}), f.tri({cosf(a) * 4.5f, 26, sinf(a) * 4.5f}, {cosf(d) * 4.5f, 26, sinf(d) * 4.5f}, {0, 33, 0}, {0, 2}, {2, 2}, {1, 0}); }
      Mat ir; ir.color = rgb(50, 48, 50); f.mat = ir, f.box({0, 34, 0}, {.12f, 2.4f, .12f}), f.box({0, 34.3f, 0}, {1.1f, .12f, .12f});
      if (pass) { f.mat = st, f.box({0, 10.5f, 0}, {6, 21, 6}, 2.6f); const Model m = f.finish(20); farModel[building.back().far] = m; } else piece.push_back({f.finish(25), {}, org, (int)(c.z / kSecM) * kSec + (int)(c.x / kSecM), (int)building.size() - 1, MK_ALWAYS});
    }
  }
  put(Prop::WELL, 440, 401, 0), site("vieja_plaza", 441, 406, 200), site("vieja_entrada", 418, 383, -60), site("vieja_pozo", 440, 403.2f, 180), site("vieja_norte", 434, 412, 0), site("vieja_calle", 456, 398, -90), site("casa_ruina", 447, 377, 190);
  // Lavadero
  { Builder b; const V3 org{384, 0, 416}; b.xf = translate({408 - org.x, 13.8f, 446 - org.z}) * rotY(.3f); Mat s; s.tex = L_CONCRETE; Mat w; w.tex = L_WATER, w.scroll = true; b.mat = s; for (float x : {-3.f, 3.f}) b.box({x, .35f, 0}, {.4f, .9f, 2.6f}, 3); for (float z : {-1.2f, 1.2f}) b.box({0, .35f, z}, {6, .9f, .4f}, 3); b.mat = w, b.quad({-2.8f, .62f, 1}, {2.8f, .62f, 1}, {2.8f, .62f, -1}, {-2.8f, .62f, -1}, {0, 1}, {2, 1}, {2, 0}, {0, 0}); piece.push_back({b.finish(30), {}, org, 13 * kSec + 12, -1, MK_OUT}); col.push_back({408, 446, cosf(.3f), sinf(.3f), 3.2f, 1.4f, 12, 14.6f, CK_WALL}); site("lavadero", 404, 442.6f, 60); }
  static const float C[][3] = {{432, 398, 0}, {448, 405, 1}, {436, 412, 2}, {458, 412, 3}, {462, 426, 4}, {428, 390, 5}, {414, 412, 6}, {474, 396, 7}, {450, 388, 8}, {486, 418, 9}, {406, 434, 10}, {440, 432, 11}};
  for (auto& q : C) { put(Prop::CANDIL, q[0], q[1], 0, height(q[0], q[1]) + .02f, 1.6f); light(("vela" + std::to_string((int)q[2])).c_str(), q[0], height(q[0], q[1]) + .5f, q[1], 9, .85f, LK_CANDIL, LG_OLD, false); site(("vela" + std::to_string((int)q[2])).c_str(), q[0] + .7f, q[1], 90); }
  put(Prop::BOAT, 386, 372, 130), put(Prop::BOAT, 512, 500, 20), put(Prop::DEADTREE, 412, 372, 0), put(Prop::DEADTREE, 462, 368, 90), put(Prop::DEADTREE, 500, 446, 40), put(Prop::DEADTREE, 392, 440, 200), put(Prop::CROSS, 456, 420, 200), put(Prop::CART, 432, 388, 150);
  for (int j = 0; j < 3; ++j) for (int i = 0; i < 4; ++i) put(Prop::GRAVE, 484 + i * 2.6f, 446 + j * 3.4f, 200 + 14 * (hh(i, j, 9) - .5f));
  site("viejo_cementerio", 488, 444, 20), site("fondo_agua", 470, 508, 0), site("fondo_oeste", 396, 468, 20);
}
// ---- Interiores aparte: el desvan, el pasillo que no acaba y la casa de 1989 ---------------------------------------------------
void Map::pockets() {
  Look l; l.gable = false, l.windows = false, l.in = L_PLANKS, l.inTint = rgb(190, 180, 170), l.wall = l.base = L_PLANKS, l.ceil = L_PLANKS, l.room = 2.4f, l.height = 2.5f;
  Plan d(20, 14);
  d.room(1, 1, 18, 12).door(9, 13, 2, 1);
  house("desvan", 60, 60, 0, d, l, {{"desvan_puerta", Prop::DOOR0, 0}}, {{Prop::WARDROBE, -3.6f, -2.6f, 0}, {Prop::CRATE, -4, 1.8f, 12}, {Prop::CRATE, -3, 2.2f, 70}, {Prop::DRESSER, 3.8f, -2.6f, 0}, {Prop::CHAIR, 2.2f, -1.2f, 210}, {Prop::BED, -1, -1.9f, 90, 0, .8f}, {Prop::CANDIL, 3.8f, -2.6f, 0, .94f}, {Prop::BOOKCASE, 4.3f, .8f, -90}, {Prop::TUB, 3.6f, 2.2f, 0}, {Prop::MIRROR, .8f, -2.92f, 0, 1.3f}},
        {{"desvan_candil", 3.8f, 1.2f, -2.5f, 7, .85f, LK_CANDIL, LG_POCKET, false}}, {{Prop::Count, 0, 2.2f, 180}, {Prop::Count, 3.4f, -1.6f, 180}, {Prop::Count, -2.6f, -1.6f, 180}}, {"desvan_entrada", "desvan_comoda", "desvan_armario"}, 100);
  Plan c(8, 64);
  c.room(2, 1, 4, 62).door(3, 63, 2, 1).door(3, 0, 2, 1);
  Look lp = l; lp.in = L_WALLPAPER, lp.inTint = 0xFFFF, lp.room = 2.6f, lp.floor = L_FLOORWOOD;
  std::vector<Put> in; std::vector<LampSpec> la;
  static char nm[8][16];
  for (int i = 0; i < 8; ++i) { const float z = 14 - i * 4.f; in.push_back({Prop::PICTURE1, -.95f, z, 90, 1.6f}), in.push_back({(i & 1) ? Prop::PICTURE0 : Prop::CLOCK, (i & 1) ? .95f : .8f, z - 1.4f, -90, (i & 1) ? 1.6f : 0}), in.push_back({Prop::CLAMP, 0, z - 1, 0, 2.6f}), snprintf(nm[i], 16, "pasillo_%d", i), la.push_back({nm[i], 0, 2.25f, z - 1, 5.5f, .75f, LK_BULB, LG_POCKET, true}); }
  house("pasillo", 60, 110, 0, c, lp, {{"pasillo_fondo", Prop::DOOR0, 2}, {"pasillo_puerta", Prop::DOOR0, 0}}, in, la, {{Prop::Count, 0, 14.6f, 180}, {Prop::Count, 0, 0, 180}, {Prop::Count, 0, -14.4f, 180}}, {"pasillo_a", "pasillo_b", "pasillo_c"}, 100);
  Plan k9(26, 20);
  k9.room(1, 1, 11, 8).room(13, 1, 12, 8).room(1, 10, 24, 9).door(5, 9, 2, 1).door(18, 9, 2, 1).door(12, 19, 2, 1).win(4, 19, 3, 1).win(18, 19, 3, 1).win(25, 12, 1, 4);
  Look l9; l9.gable = false, l9.windows = false, l9.in = L_LIME, l9.inTint = rgb(236, 220, 190), l9.wall = L_STONE, l9.floor = L_FLOORWOOD, l9.height = 3, l9.room = 2.7f;
  house("casa89", 110, 60, 0, k9, l9, {{"c89_ninos", Prop::DOOR0, 0}, {"c89_abuela", Prop::DOOR0, 0}, {"c89_puerta", Prop::DOOR1, 0}},
        {{Prop::BED, -5.4f, -3.2f, 0}, {Prop::BED, -3.0f, -3.2f, 0}, {Prop::PACK, -4.2f, -4.0f, 20}, {Prop::DRESSER, -1.0f, -2, -90}, {Prop::BED, 3, -3.2f, 0}, {Prop::WARDROBE, 5.0f, -4.4f, 0}, {Prop::TABLE, -2.6f, 2.2f, 0}, {Prop::CHAIR, -2.6f, 1.4f, 0}, {Prop::CHAIR, -2.6f, 3.0f, 180}, {Prop::CHAIR, -3.6f, 2.2f, 90}, {Prop::FIREPLACE, 5.8f, 2, -90}, {Prop::ARMCHAIR, 4.2f, 2.8f, 200}, {Prop::SINK, -5.8f, 3.2f, 90}, {Prop::CANDIL, 3.0f, 4.5f, 180, .95f}, {Prop::DRESSER, 3.0f, 4.45f, 180}, {Prop::CLOCK, 1.0f, .45f, 0}, {Prop::PICTURE1, -1, .3f, 0, 1.6f}, {Prop::RUG, 4, 2.4f, 0}},
        {{"c89_candil", 3, 1.35f, 4.3f, 9, .95f, LK_CANDIL, LG_POCKET, true}, {"c89_fuego", 5.2f, .5f, 2, 7, .85f, LK_FIRE, LG_POCKET, true}, {"c89_cocina", -2.6f, 2.0f, 2.2f, 6, .5f, LK_BULB, LG_POCKET, true}}, {{Prop::Count, 0, 3.6f, 180}, {Prop::Count, -4.2f, -2, 180}, {Prop::Count, 3, 3.6f, 0}, {Prop::Count, 4.2f, 2.0f, 200}, {Prop::Count, 0, 6.4f, 0}, {Prop::Count, -2.6f, 3.2f, 180}, {Prop::Count, 1, 2, 90}}, {"c89_entrada", "c89_camas", "c89_candil", "c89_sillon", "c89_fuera", "c89_silla", "c89_centro"}, 100);
}
// ---- Vegetacion ---------------------------------------------------------------------------------------------------------------
void Map::nature() {
  auto free = [&](float x, float z, float r) {
    if (laneDist(x, z) < r + .9f) return false;
    for (const Pad& p : PADS) if (hypotf(x - p.x, z - p.z) < p.r + r - (p.g == G_GRASS && !p.paint ? 0 : 0)) return false;
    for (const BuildingDef& b : building) { const float dx = x - b.x, dz = z - b.z, a = fabsf(dx * b.c - dz * b.s), c = fabsf(dx * b.s + dz * b.c); if (a < b.hx + r && c < b.hz + r) return false; }
    if (x > DX0 - 8 && x < DX1 + 8 && z > 584 && z < 650) return false;
    return true;
  };
  for (float z = 4; z < 764; z += 5.2f) for (float x = 4; x < 764; x += 5.2f) {
    const int i = (int)(x * 10), j = (int)(z * 10);
    const float px = x + 4.2f * (hh(i, j, 31) - .5f), pz = z + 4.2f * (hh(i, j, 32) - .5f), g = height(px, pz), sl = hypotf(height(px + 1, pz) - height(px - 1, pz), height(px, pz + 1) - height(px, pz - 1)) / 2, r = hh(i, j, 33);
    if (px < 3 || pz < 3 || px > 765 || pz > 765 || sl > 1.15f || (g < kShore + .8f && basin(px, pz) < 1.15f && pz < 596)) continue;
    const Ground gr = (Ground)ground[(size_t)((int)(pz / 2) * kGrid + (int)(px / 2))];
    const float edge = fminf(fminf(px, 768 - px), fminf(pz, 768 - pz));
    if (gr == G_NEEDLES) {
      const float dens = edge < 70 ? .50f : .84f - .5f * smooth(.55f, .75f, fb(px / 28, pz / 28, 34));
      if (r < dens && free(px, pz, 1.7f)) put(r < dens * .4f ? Prop::PINE0 : r < dens * .72f ? Prop::PINE2 : r < dens * .94f ? Prop::PINE1 : Prop::DEADTREE, px, pz, r * 3600, g - .1f, .82f + .4f * hh(i, j, 35));
      else if (r > .90f && free(px, pz, .8f)) put(r > .975f ? Prop::ROCK0 : r > .955f ? Prop::STUMP : r > .945f ? Prop::LOG : Prop::BUSH, px, pz, r * 5000);
    } else if (gr == G_GRASS || gr == G_FIELD) {
      if (r < .045f && free(px, pz, 2.6f)) put(Prop::OAK, px, pz, r * 9000, g - .1f, .8f + .4f * hh(i, j, 36)); else if (r > .93f && free(px, pz, .8f)) put(Prop::BUSH, px, pz, r * 5000, -999, .8f + .5f * hh(i, j, 37)); else if (r > .92f && free(px, pz, 1.2f)) put(Prop::ROCK0, px, pz, r * 3000, -999, .7f);
    } else if (gr == G_ROCK && r > .93f && free(px, pz, 2)) put(Prop::ROCK1, px, pz, r * 4000, -999, .7f + .5f * hh(i, j, 38));
    else if (gr == G_GRAVEL && basin(px, pz) < 1.2f && r > .8f && free(px, pz, 1)) put(r > .93f ? Prop::ROCK0 : Prop::REED, px, pz, r * 5000);
  }
  for (float z = 330; z < 590; z += 9) for (float x = 320; x < 600; x += 9) { const int i = (int)x, j = (int)z; const float px = x + 7 * hh(i, j, 41), pz = z + 7 * hh(i, j, 42), g = height(px, pz); if (basin(px, pz) < .95f && g < kShore - 3 && hh(i, j, 43) > .86f && free(px, pz, 1.6f)) put(hh(i, j, 44) > .5f ? Prop::ROCK0 : Prop::STUMP, px, pz, hh(i, j, 45) * 360); }
}
// ---- Escritura --------------------------------------------------------------------------------------------------------------------
static std::vector<uint8_t> squeeze(const std::vector<uint8_t>& d) {
  z_stream z{};
  deflateInit2(&z, 9, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY);
  std::vector<uint8_t> o(deflateBound(&z, d.size()) + 16);
  z.next_in = (Bytef*)d.data(), z.avail_in = (uInt)d.size(), z.next_out = o.data(), z.avail_out = (uInt)o.size();
  deflate(&z, Z_FINISH), o.resize(z.total_out), deflateEnd(&z);
  return o;
}
bool Map::write(const char* path, const char* maps) {
  MapHead H{};
  H.magic = kMapMagic, H.version = kMapVersion;
  // Paso: casillas de medio metro
  std::vector<uint8_t> nav(kNav * kNav / 8);
  auto setNav = [&](int x, int z, bool on) { uint8_t& b = nav[(size_t)((z * kNav + x) >> 3)]; b = on ? b | 1 << (x & 7) : b & ~(1 << (x & 7)); };
  for (int z = 0; z < kNav; ++z) for (int x = 0; x < kNav; ++x) {
    const float px = x * .5f + .25f, pz = z * .5f + .25f, sx = height(px + .5f, pz) - height(px - .5f, pz), sz = height(px, pz + .5f) - height(px, pz - .5f);
    setNav(x, z, hypotf(sx, sz) < .95f && (height(px, pz) > kPool - .3f || pz > 594) && px > 3 && pz > 3 && px < 765 && pz < 765);
  }
  auto each = [&](const Collider& c, float grow, auto f) {
    const float r = hypotf(c.hx, c.hz) + grow;
    for (int z = std::max(0, (int)((c.z - r) * 2)); z <= std::min(kNav - 1, (int)((c.z + r) * 2)); ++z) for (int x = std::max(0, (int)((c.x - r) * 2)); x <= std::min(kNav - 1, (int)((c.x + r) * 2)); ++x) {
      const float dx = x * .5f + .25f - c.x, dz = z * .5f + .25f - c.z, a = fabsf(dx * c.c - dz * c.s), b = fabsf(dx * c.s + dz * c.c);
      if (c.kind == CK_ROUND ? hypotf(dx, dz) < c.hx + grow : a < c.hx + grow && b < c.hz + grow) f(x, z, x * .5f + .25f, z * .5f + .25f);
    }
  };
  for (const Collider& c : col) if (c.kind == CK_FLOOR) each(c, -.05f, [&](int x, int z, float, float) { setNav(x, z, true); });
  for (const Collider& c : col) if (c.kind == CK_WALL || c.kind == CK_ROUND) each(c, .30f, [&](int x, int z, float px, float pz) {
    float g = height(px, pz);
    for (const Collider& f : col) if (f.kind == CK_FLOOR && fabsf(f.x - px) < 24 && fabsf(f.z - pz) < 24) { const float dx = px - f.x, dz = pz - f.z; if (fabsf(dx * f.c - dz * f.s) < f.hx && fabsf(dx * f.s + dz * f.c) < f.hz && (f.y1 < 30 || g > 30 || f.y1 > 37)) g = fmaxf(g, f.y1); }
    if (c.y0 < g + 1.5f && c.y1 > g + .45f) setNav(x, z, false);
  });
  // Una puerta de un metro, girada, puede cerrarse al pasarla a casillas: se abre a proposito
  for (const Gap& g : gap) for (float t = -.95f; t <= .96f; t += .08f) for (float w : {-.10f, .10f}) { const V3 q = g.c + g.n * t + g.u * w; setNav((int)(q.x * 2), (int)(q.z * 2), true); }
  // Luz ambiental del relieve: huecos y bosque, mas oscuros
  std::vector<uint8_t> light((size_t)(kGrid * kGrid));
  std::vector<float> shade((size_t)(kGrid * kGrid));
  for (const Inst& i : inst) if (i.kind <= (int)Prop::OAK) { const int cx = (int)(i.x / 2), cz = (int)(i.z / 2); for (int z = cz - 2; z <= cz + 3; ++z) for (int x = cx - 2; x <= cx + 3; ++x) if (x >= 0 && z >= 0 && x < kGrid && z < kGrid) shade[(size_t)(z * kGrid + x)] += .11f * smooth(6, 0, hypotf(x * 2.f - i.x, z * 2.f - i.z)); }
  for (int j = 0; j < kGrid; ++j) for (int i = 0; i < kGrid; ++i) {
    float open = 0;
    const float y = h[(size_t)(j * kGrid + i)] + .5f;
    for (int d = 0; d < 8; ++d) { float m = 0; for (float r : {4.f, 9.f, 18.f}) m = fmaxf(m, (height(clampf(i * 2 + cosf(d * PI / 4) * r, 0, 768), clampf(j * 2 + sinf(d * PI / 4) * r, 0, 768)) - y) / r); open += 1 / (1 + m * m * 3); }
    float v = open / 8 * (1 - fminf(shade[(size_t)(j * kGrid + i)], .38f)) * (.93f + .14f * fb(i / 5.f, j / 5.f, 61));
    for (const BuildingDef& b : building) { if (fabsf(b.x - i * 2) > 24 || fabsf(b.z - j * 2) > 24 || b.y1 - b.y0 < 2 || !strncmp(b.name, "presa", 5)) continue; const float dx = i * 2 - b.x, dz = j * 2 - b.z, a = fabsf(dx * b.c - dz * b.s) - b.hx, c = fabsf(dx * b.s + dz * b.c) - b.hz, q = fmaxf(fmaxf(a, c), 0); v *= 1 - .42f * smooth(3.2f, 0, q); }
    light[(size_t)(j * kGrid + i)] = (uint8_t)clampf(v * 255, 40, 255);
  }
  // Mallas
  k.palette(Mat{});
  struct Out { BakedMesh m; Sphere bound; uint8_t kind, building; };
  std::vector<std::vector<Out>> sec(kSectors);
  size_t tris = 0;
  for (Piece& p : piece) for (int e = 0; e < 2; ++e) {
    const Model& m = e ? p.in : p.out;
    if (m.parts.empty()) continue;
    Out o{};
    k.bake(m, o.m, p.kind != MK_ROAD && p.kind != MK_WATER, kMeshUnit, e ? &p.out : p.in.parts.empty() ? nullptr : &p.in);
    if (p.kind == MK_ROAD) for (PVtx& v : o.m.v) v.ao = light[(size_t)(std::min(kGrid - 1, (int)((p.org.z + v.z * kMeshUnit) / 2 + .5f)) * kGrid + std::min(kGrid - 1, (int)((p.org.x + v.x * kMeshUnit) / 2 + .5f)))];
    if (e) for (PVtx& v : o.m.v) v.ao = (uint8_t)(v.ao * .62f);                                                             // dentro de casa entra poca luz del cielo
    o.bound = m.bound, o.kind = e ? (uint8_t)MK_IN : p.kind, o.building = (uint8_t)(p.building < 0 ? 255 : p.building), tris += m.tris();
    sec[(size_t)p.sector].push_back(std::move(o));
  }
  std::vector<uint8_t> file(sizeof H);
  auto put4 = [](std::vector<uint8_t>& v, const void* p, size_t n) { v.insert(v.end(), (const uint8_t*)p, (const uint8_t*)p + n); while (v.size() % 4) v.push_back(0); };
  size_t raw = 0, most = 0, mostTri = 0;
  std::vector<uint8_t> treeAt((size_t)kSectors + 1);
  std::vector<uint32_t> treeOfs((size_t)kSectors + 1);
  std::vector<FarTree> far;
  for (int q = 0; q < kSectors; ++q) {
    const float ox = (q % kSec) * kSecM, oz = (q / kSec) * kSecM;
    std::vector<uint8_t> b;
    SectorHead sh{};
    std::vector<SMesh> sm; std::vector<PVtx> v; std::vector<uint8_t> idx; std::vector<Cluster> cl;
    for (Out& o : sec[(size_t)q]) { sm.push_back({o.bound, (uint32_t)v.size(), (uint32_t)o.m.v.size(), (uint32_t)idx.size(), (uint32_t)o.m.idx.size(), (uint32_t)cl.size(), (uint32_t)o.m.cl.size(), o.kind, o.building, 0}); v.insert(v.end(), o.m.v.begin(), o.m.v.end()), idx.insert(idx.end(), o.m.idx.begin(), o.m.idx.end()), cl.insert(cl.end(), o.m.cl.begin(), o.m.cl.end()); }
    std::vector<Inst> in;
    for (int pass = 0; pass < 2; ++pass) { for (const Inst& i : inst) if (i.x >= ox && i.z >= oz && i.x < ox + kSecM && i.z < oz + kSecM && (i.kind <= (int)Prop::OAK) == (pass == 1)) in.push_back(i); if (!pass) sh.near = (uint32_t)in.size(); }
    std::vector<Collider> c2;
    for (const Collider& c : col) if (c.x >= ox && c.z >= oz && c.x < ox + kSecM && c.z < oz + kSecM) c2.push_back(c);
    sh.nmesh = (uint32_t)sm.size(), sh.ninst = (uint32_t)in.size(), sh.ncol = (uint32_t)c2.size(), sh.nv = (uint32_t)v.size(), sh.nidx = (uint32_t)idx.size(), sh.ncl = (uint32_t)cl.size();
    put4(b, &sh, sizeof sh), put4(b, sm.data(), sm.size() * sizeof(SMesh)), put4(b, in.data(), in.size() * sizeof(Inst)), put4(b, c2.data(), c2.size() * sizeof(Collider)), put4(b, v.data(), v.size() * sizeof(PVtx)), put4(b, cl.data(), cl.size() * sizeof(Cluster)), put4(b, idx.data(), idx.size());
    // Arboles vistos de muy lejos: uno de cada dos
    treeOfs[(size_t)q] = (uint32_t)far.size();
    int n = 0;
    for (const Inst& i : in) if (i.kind <= (int)Prop::OAK && (n++ & 1) == 0) { const float hg = kProp[i.kind].h * i.scale / 64.f; far.push_back({(uint8_t)((i.x - ox) * 7.9f), (uint8_t)((i.z - oz) * 7.9f), (uint8_t)(i.kind == (int)Prop::DEADTREE ? 3 : i.kind == (int)Prop::OAK ? 1 : i.kind), (uint8_t)std::min(255.f, hg * 16)}); }
    const std::vector<uint8_t> z = squeeze(b);
    H.sec[q] = {(uint32_t)file.size(), (uint32_t)z.size(), (uint32_t)b.size(), crc32(b.data(), b.size())};
    put4(file, z.data(), z.size());
    raw += b.size(), most = std::max(most, b.size()), mostTri = std::max(mostTri, idx.size() / 3);
  }
  treeOfs[kSectors] = (uint32_t)far.size();
  // Bloque residente
  std::vector<uint8_t> R;
  auto add = [&](uint32_t& at, const void* p, size_t n) { while (R.size() % 16) R.push_back(0); at = (uint32_t)R.size(), put4(R, p, n); };
  std::vector<int16_t> hq; for (float f : h) hq.push_back((int16_t)lroundf(f / kHeightUnit));
  add(H.oHeight, hq.data(), hq.size() * 2), add(H.oGround, ground.data(), ground.size()), add(H.oLight, light.data(), light.size()), add(H.oNav, nav.data(), nav.size());
  add(H.oPlace, place.data(), place.size() * sizeof(Place)), add(H.oDoor, door.data(), door.size() * sizeof(DoorDef)), add(H.oLamp, lamp.data(), lamp.size() * sizeof(LampDef)), add(H.oBuilding, building.data(), building.size() * sizeof(BuildingDef));
  std::vector<SMesh> fm; std::vector<PVtx> fv; std::vector<uint8_t> fi; std::vector<Cluster> fc;
  for (const Model& m : farModel) { BakedMesh b; k.bake(m, b, false, kMeshUnit); fm.push_back({m.bound, (uint32_t)fv.size(), (uint32_t)b.v.size(), (uint32_t)fi.size(), (uint32_t)b.idx.size(), (uint32_t)fc.size(), (uint32_t)b.cl.size(), MK_OUT, 0, 0}); fv.insert(fv.end(), b.v.begin(), b.v.end()), fi.insert(fi.end(), b.idx.begin(), b.idx.end()), fc.insert(fc.end(), b.cl.begin(), b.cl.end()); }
  add(H.oFar, fm.data(), fm.size() * sizeof(SMesh)), add(H.oV, fv.data(), fv.size() * sizeof(PVtx)), add(H.oCl, fc.data(), fc.size() * sizeof(Cluster)), add(H.oIdx, fi.data(), fi.size()), add(H.oTreeAt, treeOfs.data(), treeOfs.size() * 4), add(H.oTree, far.data(), far.size() * sizeof(FarTree));
  H.nplace = (uint32_t)place.size(), H.ndoor = (uint32_t)door.size(), H.nlamp = (uint32_t)lamp.size(), H.nbuilding = (uint32_t)building.size(), H.nfar = (uint32_t)fm.size(), H.fv = (uint32_t)fv.size(), H.fidx = (uint32_t)fi.size(), H.fcl = (uint32_t)fc.size();
  const std::vector<uint8_t> z = squeeze(R);
  H.resOfs = (uint32_t)file.size(), H.resPacked = (uint32_t)z.size(), H.resSize = (uint32_t)R.size(), H.crc = crc32(R.data(), R.size());
  put4(file, z.data(), z.size());
  memcpy(file.data(), &H, sizeof H);
  FILE* f = fopen(path, "wb");
  const bool ok = f && fwrite(file.data(), 1, file.size(), f) == file.size();
  if (f) fclose(f);
  printf("mundo.bin: %zu KB; residente %zu KB; sectores %zu KB en crudo, el mayor %zu KB y %zu triangulos; %zu triangulos, %zu objetos, %zu choques, %zu edificios, %zu puertas, %zu luces, %zu sitios\n", file.size() / 1024, R.size() / 1024, raw / 1024, most / 1024, mostTri, tris, inst.size(), col.size(), building.size(), door.size(), lamp.size(), place.size());
  if (maps) {   // nombres para el compilador de guiones, y plano para revisarlo a ojo
    if (FILE* t = fopen((std::string(maps) + "/nombres.txt").c_str(), "w")) { for (auto& p : place) fprintf(t, "sitio %s %.1f %.1f %.1f\n", p.name, p.x, p.y, p.z); for (auto& p : door) fprintf(t, "puerta %s\n", p.name); for (auto& p : lamp) fprintf(t, "luz %s\n", p.name); for (auto& p : building) fprintf(t, "edificio %s\n", p.name); fclose(t); }
    const int N = kNav / 2;
    std::vector<uint8_t> im((size_t)(N * N * 3));
    static const uint8_t G[G_COUNT][3] = {{92, 112, 58}, {70, 66, 44}, {136, 112, 82}, {120, 118, 116}, {168, 148, 120}, {140, 136, 128}, {130, 128, 126}, {130, 124, 70}, {60, 60, 62}, {150, 150, 146}};
    for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) { const float x = i + .5f, zz = j + .5f; uint8_t* d = &im[(size_t)(((N - 1 - j) * N + (N - 1 - i)) * 3)]; const uint8_t* g = G[ground[(size_t)((int)(zz / 2) * kGrid + (int)(x / 2))]]; const float s = clampf(.75f + .35f * (height(x + 1, zz) - height(x - 1, zz)) + .003f * height(x, zz), .3f, 1.4f); for (int c = 0; c < 3; ++c) d[c] = (uint8_t)clampf(g[c] * s, 0, 255); const int nx = i * 2, nz = j * 2; if (!(nav[(size_t)((nz * kNav + nx) >> 3)] >> (nx & 7) & 1)) d[0] = (uint8_t)(d[0] / 2 + 60), d[1] /= 2, d[2] /= 2; }
    for (auto& p : place) { const int x = N - 1 - (int)p.x, y = N - 1 - (int)p.z; for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) if (x + a >= 0 && y + b >= 0 && x + a < N && y + b < N) { uint8_t* d = &im[(size_t)(((y + b) * N + x + a) * 3)]; d[0] = 255, d[1] = 240, d[2] = 60; } }
    if (FILE* t = fopen((std::string(maps) + "/mapa.ppm").c_str(), "wb")) fprintf(t, "P6 %d %d 255\n", N, N), fwrite(im.data(), 1, im.size(), t), fclose(t);
  }
  return ok;
}
bool buildWorld(Baker& k, const char* path, const char* maps) {
  Map m(k);
  m.terrain(), m.village(), m.dam(), m.forest(), m.oldTown(), m.pockets(), m.nature();
  return m.write(path, maps);
}
}  // namespace lb
