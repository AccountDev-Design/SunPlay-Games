// Interiores completos: sala, mobiliario segun el tipo de negocio, obstaculos y puestos.
// La puerta esta en el centro de la pared +Z; el personaje aparece mirando hacia -Z.
#include <cstring>
#include "build_util.h"
#include "gp4/city.h"
#include "gp4/mesh.h"
namespace gp4 {
namespace {
struct Room {
  Interior o;
  Builder b;
  Rng r;
  uint16_t wall, accent;
  explicit Room(uint32_t s) : r(s) {}
  void solid(float x, float z, float w, float d) { o.box.push_back({x, z, w / 2, d / 2}); }
  void spot(float x, float z, float yaw, int use, int arg = 0) { o.spot.push_back({x, z, yaw, (int16_t)use, (int16_t)arg}); }
  void box(const Mat& m, float x, float y, float z, float w, float h, float d, float uv = 1.6f) {
    b.mat = m;
    b.box({x, y + h / 2, z}, {w, h, d}, uv, y <= .001f ? (unsigned)Builder::SKIP_NY : 0u);
  }
  // Cartel o cuadro en una pared; f: 0 fondo (-Z), 1 izquierda (-X), 2 derecha (+X).
  void panel(const Mat& m, int f, float at, float y, float w, float h, V2 a, V2 c, float gap = .03f) {
    const float hw = o.w / 2, hd = o.d / 2;
    b.mat = m;
    V3 p = f == 0 ? V3{at - w / 2, y, -hd + gap} : f == 1 ? V3{-hw + gap, y, at + w / 2} : V3{hw - gap, y, at - w / 2};
    const V3 u = f == 0 ? V3{w, 0, 0} : f == 1 ? V3{0, 0, -w} : V3{0, 0, w}, v{0, h, 0};
    b.quad(p, p + u, p + u + v, p + v, {a.u, c.v}, {c.u, c.v}, {c.u, a.v}, {a.u, a.v});
  }
  void poster(int f, float at, int k) { panel(tex(T_POSTER), f, at, 1.35f, 1.1f, 1.1f, cell2(k, {0, 0}), cell2(k, {1, 1})); }
  static V2 cell2(int k, V2 q) { return {((k % 4) + q.u) / 4, ((k / 4 % 2) + q.v) / 2}; }
  void shell(float w, float d, float h, Tex floor, uint16_t fc, uint16_t wc, uint16_t ac) {
    o.w = w;
    o.d = d;
    o.h = h;
    wall = wc;
    accent = ac;
    const float x = w / 2, z = d / 2;
    b.mat = tex(floor, fc);
    for (int i = 0; i < 2; ++i)
      for (int j = 0; j < 2; ++j) {
        const float x0 = -x + i * x, x1 = x0 + x, z0 = -z + j * z, z1 = z0 + z;
        b.quad({x0, 0, z1}, {x1, 0, z1}, {x1, 0, z0}, {x0, 0, z0}, {x0 / 2, z1 / 2}, {x1 / 2, z1 / 2}, {x1 / 2, z0 / 2}, {x0 / 2, z0 / 2});
      }
    b.mat = tex(T_PLASTER, rgb(250, 248, 242));
    b.quad({-x, h, -z}, {x, h, -z}, {x, h, z}, {-x, h, z}, {0, 0}, {w / 3, 0}, {w / 3, d / 3}, {0, d / 3});
    const V3 c[4] = {{-x, 0, -z}, {x, 0, -z}, {x, 0, z}, {-x, 0, z}};
    for (int f = 0; f < 4; ++f) {
      const V3 a = c[f], e = c[(f + 1) % 4], u1{0, 1.f, 0}, u2{0, h, 0};
      const float l = len(e - a);
      b.mat = tex(T_PLASTER, ac);
      b.quad(a, e, e + u1, a + u1, {0, .4f}, {l / 2.4f, .4f}, {l / 2.4f, 0}, {0, 0});
      b.mat = tex(T_PLASTER, wc);
      b.quad(a + u1, e + u1, e + u2, a + u2, {0, 1.f}, {l / 2.4f, 1.f}, {l / 2.4f, 0}, {0, 0});
    }
    // Puerta y escaparate vistos desde dentro
    b.mat = tex(T_DOOR);
    b.quad({.6f, 0, z - .03f}, {-.6f, 0, z - .03f}, {-.6f, 2.4f, z - .03f}, {.6f, 2.4f, z - .03f}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
    Mat g;
    g.color = rgb(196, 224, 238);
    g.unlit = true;
    b.mat = g;
    for (float s : {-1.f, 1.f}) {
      const float a = s > 0 ? x - .8f : -1.2f, e = s > 0 ? 1.2f : -x + .8f;
      if (a - e > .8f) b.quad({a, .9f, z - .03f}, {e, .9f, z - .03f}, {e, 2.5f, z - .03f}, {a, 2.5f, z - .03f});
    }
    g.color = rgb(255, 250, 236);  // luminarias
    b.mat = g;
    for (float zz = -z + 1.8f; zz < z - 1; zz += 3)
      for (float xx : {-x * .45f, x * .45f}) b.quad({xx - .6f, h - .02f, zz - .15f}, {xx + .6f, h - .02f, zz - .15f}, {xx + .6f, h - .02f, zz + .15f}, {xx - .6f, h - .02f, zz + .15f});
    // Muros como obstaculos, dejando libre la puerta
    solid(0, -z - .5f, w + 2, 1);
    solid(-x - .5f, 0, 1, d + 2);
    solid(x + .5f, 0, 1, d + 2);
    solid(-x / 2 - .4f, z + .5f, x - .8f, 1);
    solid(x / 2 + .4f, z + .5f, x - .8f, 1);
  }
  void shelf(float x, float z, float w, bool alongZ, bool both = true) {
    const float h = 1.75f, t = both ? .8f : .42f, W = alongZ ? t : w, D = alongZ ? w : t;
    solid(x, z, W + .1f, D + .1f);
    box(flat(rgb(206, 204, 198)), x, 0, z, W * (alongZ ? .9f : 1), h + .05f, D * (alongZ ? 1 : .9f));
    b.mat = tex(T_SHELF);
    const float n = w / 3.f, o0 = r.f();
    for (int s = 0; s < (both ? 2 : 1); ++s) {
      const float k = s ? -1.f : 1.f;
      V3 a = alongZ ? V3{x + k * t / 2, .1f, z + k * w / 2} : V3{x - k * w / 2, .1f, z + k * t / 2};
      const V3 u = alongZ ? V3{0, 0, -k * w} : V3{k * w, 0, 0}, v{0, h - .1f, 0};
      b.quad(a, a + u, a + u + v, a + v, {o0, 1}, {o0 + n, 1}, {o0 + n, 0}, {o0, 0});
    }
  }
  void counter(float x, float z, float w, bool alongZ = false, float d = .7f) {
    const float W = alongZ ? d : w, D = alongZ ? w : d;
    solid(x, z, W, D);
    box(tex(T_WOOD), x, 0, z, W, .95f, D);
    box(flat(rgb(236, 232, 222)), x, .95f, z, W + .1f, .06f, D + .1f, 0);
  }
  void till(float x, float z) {
    box(flat(rgb(52, 56, 62)), x, 1.01f, z, .38f, .12f, .36f, 0);
    box(flat(rgb(70, 76, 84)), x, 1.13f, z + .08f, .32f, .26f, .05f, 0);
  }
  void table(float x, float z, float yaw = 0, int seats = 2) {
    solid(x, z, .9f, .9f);
    const float c = cosf(yaw), s = sinf(yaw);
    b.mat = flat(rgb(70, 66, 62));
    b.tube({x, 0, z}, {x, .72f, z}, .05f, .05f, 5, false, false);
    b.mat = tex(T_WOOD);
    b.tube({x, .7f, z}, {x, .76f, z}, .45f, .45f, 8, true, false);
    for (int i = 0; i < seats; ++i) {
      const float a = (i ? -1.f : 1.f) * .78f, px = x + c * a, pz = z + s * a;
      box(tex(T_CLOTH, accent), px, .42f, pz, .42f, .07f, .42f, 0);
      box(tex(T_CLOTH, accent), px + c * (i ? -.19f : .19f), .49f, pz + s * (i ? -.19f : .19f), .06f + .36f * fabsf(s), .45f, .06f + .36f * fabsf(c), 0);
      box(flat(rgb(60, 58, 56)), px, 0, pz, .08f, .42f, .08f, 0);
      spot(px, pz, atan2f(-c * a, -s * a), USE_SEAT);
    }
  }
  void sofa(float x, float z, float w, uint16_t c) {  // respaldo hacia -Z
    const Mat m = tex(T_CLOTH, c);
    solid(x, z, w, .9f);
    box(m, x, .1f, z, w, .32f, .85f);
    box(m, x, .42f, z - .32f, w, .45f, .22f);
    box(m, x - w / 2 + .1f, .42f, z, .2f, .2f, .85f);
    box(m, x + w / 2 - .1f, .42f, z, .2f, .2f, .85f);
    spot(x, z + .05f, 0, USE_SEAT);
  }
  void bed(float x, float z, uint16_t c, bool use) {  // cabecero hacia -Z
    solid(x, z, 1.6f, 2.1f);
    box(tex(T_WOOD), x, 0, z, 1.6f, .3f, 2.1f);
    box(tex(T_CLOTH, rgb(246, 244, 238)), x, .3f, z, 1.5f, .2f, 2.05f);
    box(tex(T_CLOTH, c), x, .5f, z + .3f, 1.54f, .06f, 1.45f);
    box(tex(T_CLOTH, rgb(250, 250, 246)), x, .5f, z - .75f, 1.1f, .12f, .4f);
    box(tex(T_WOOD), x, 0, z - 1.08f, 1.7f, 1.05f, .08f);
    if (use) spot(x + 1.2f, z + .2f, -PI / 2, USE_BED);
  }
  void plant(float x, float z) {
    solid(x, z, .4f, .4f);
    b.mat = tex(T_TILES);
    b.tube({x, 0, z}, {x, .4f, z}, .16f, .22f, 7, true, false, .4f);
    b.mat = tex(T_LEAF);
    for (int i = 0; i < 7; ++i) {
      const float a = i * .9f, h = .5f + .1f * (i % 3);
      const V3 p{x, .4f, z}, d{cosf(a), 0, sinf(a)}, s{-d.z * .1f, 0, d.x * .1f};
      b.quad(p - s, p + s, p + d * .3f + s + V3{0, h, 0}, p + d * .3f - s + V3{0, h, 0});
      b.quad(p + s, p - s, p + d * .3f - s + V3{0, h, 0}, p + d * .3f + s + V3{0, h, 0});
    }
  }
  void rack(float x, float z, float w) {  // perchero con ropa
    solid(x, z, w, .6f);
    b.mat = flat(rgb(150, 154, 158));
    for (float s : {-1.f, 1.f}) b.tube({x + s * w / 2, 0, z}, {x + s * w / 2, 1.5f, z}, .025f, .025f, 4, false, false);
    b.tube({x - w / 2, 1.5f, z}, {x + w / 2, 1.5f, z}, .02f, .02f, 4, false, false);
    static const uint16_t C[6] = {rgb(214, 80, 72), rgb(66, 126, 150), rgb(238, 196, 96), rgb(236, 234, 226), rgb(108, 92, 150), rgb(84, 140, 96)};
    for (int i = 0; i < (int)(w / .16f); ++i) box(tex(T_CLOTH, C[r.i(6)]), x - w / 2 + .1f + i * .16f, .65f, z, .06f, .82f, .46f, 0);
  }
  void desk(float x, float z, float yaw) {
    solid(x, z, 1.5f, .8f);
    box(tex(T_WOOD), x, .7f, z, 1.5f, .06f, .75f);
    for (float s : {-.65f, .65f}) box(flat(rgb(120, 122, 126)), x + s, 0, z, .1f, .7f, .7f, 0);
    box(flat(rgb(40, 44, 50)), x, .92f, z + (yaw == 0 ? .1f : -.1f), .55f, .34f, .04f, 0);
    box(flat(rgb(40, 44, 50)), x, .76f, z + (yaw == 0 ? .1f : -.1f), .1f, .16f, .08f, 0);
  }
};
}  // namespace

Interior buildInterior(const char* kind, uint32_t seed) {
  Room R(seed);
  auto is = [&](const char* k) { return !strcmp(kind, k); };
  const uint16_t cream = rgb(250, 240, 220), white = rgb(246, 246, 242), sky = rgb(206, 226, 238), mint = rgb(204, 232, 216);
  if (is("home")) {
    R.shell(9, 8, 2.8f, T_WOOD, 0xFFFF, cream, rgb(214, 196, 168));
    R.bed(-3.2f, -2.7f, rgb(70, 120, 150), true);
    R.sofa(2.4f, -.6f, 2.f, rgb(180, 92, 74));
    R.box(tex(T_WOOD), 2.4f, .0f, 1.1f, 1.1f, .4f, .6f);
    R.solid(2.4f, 1.1f, 1.1f, .6f);
    R.box(flat(rgb(36, 38, 44)), 2.4f, 1.0f, 2.75f, 1.6f, .9f, .06f, 0);
    R.box(tex(T_WOOD), 2.4f, 0, 2.75f, 1.8f, .55f, .45f);
    R.solid(2.4f, 2.75f, 1.8f, .5f);
    R.counter(1.f, -3.55f, 4.4f);
    R.box(flat(rgb(226, 228, 230)), 3.8f, 0, -3.5f, .75f, 1.9f, .75f, 0);
    R.solid(3.8f, -3.5f, .8f, .8f);
    R.shelf(-4.2f, .8f, 1.8f, true, false);
    R.plant(-4.f, 3.2f);
    R.table(-1.4f, 1.6f);
    R.poster(1, -1.5f, 1);
    R.poster(2, .2f, 4);
    R.poster(0, -1.6f, 6);
  } else if (is("market") || is("gas")) {
    const bool big = is("market");
    R.shell(big ? 14 : 9, big ? 11 : 8, 3.4f, T_FLOOR, 0xFFFF, white, mint);
    const float hw = R.o.w / 2, hd = R.o.d / 2;
    for (float x = -hw + 2.4f; x < hw - 3.6f; x += 2.6f) R.shelf(x, -.6f, hd * 1.05f, true);
    R.shelf(-1, -hd + .3f, R.o.w - 4, false, false);
    R.counter(hw - 2.f, 1.4f, 2.6f, true);
    R.till(hw - 2.f, .9f);
    R.spot(hw - 1.1f, 1.4f, -PI / 2, USE_CLERK);
    R.spot(hw - 2.9f, 1.4f, PI / 2, USE_COUNTER);
    for (int i = 0; i < 3; ++i) R.box(flat(rgb(214, 232, 240)), hw - .5f, 0, -hd + 1.f + i * 1.3f, .8f, 2.f, 1.2f, 0);
    R.solid(hw - .5f, -hd + 2.3f, .9f, 4);
    R.poster(1, 1.f, 2);
    R.spot(-hw + 1.1f, -1, PI / 2, USE_PATRON);
    R.spot(-hw + 3.7f, -1.6f, -PI / 2, USE_PATRON);
  } else if (is("clothes")) {
    R.shell(11, 9, 3.2f, T_WOOD, rgb(236, 220, 204), rgb(250, 236, 234), rgb(226, 178, 182));
    for (int i = 0; i < 4; ++i) R.rack(i & 1 ? 1.6f : -2.4f, -2.6f + (i / 2) * 2.4f, 2.4f);
    R.shelf(-1.5f, -4.2f, 6, false, false);
    R.counter(4.2f, -1, 2.4f, true);
    R.till(4.2f, -1.4f);
    R.spot(5.05f, -1, -PI / 2, USE_CLERK);
    R.spot(3.4f, -1, PI / 2, USE_COUNTER);
    R.sofa(-4.2f, 2.9f, 1.6f, rgb(206, 196, 186));
    Mat m;
    m.tex = T_PAINT;
    m.matcap = true;
    m.color = rgb(200, 214, 220);
    R.panel(m, 1, -.5f, .3f, 1.4f, 2.f, {0, 0}, {1, 1});
    R.poster(2, 2.4f, 5);
    R.spot(-.5f, -1.4f, PI, USE_PATRON);
    R.plant(4.9f, 3.9f);
  } else if (is("cafe") || is("food")) {
    const bool food = is("food");
    R.shell(food ? 13 : 10, food ? 10 : 8.5f, 3.2f, T_WOOD, rgb(226, 206, 186), food ? rgb(236, 226, 206) : rgb(244, 232, 214), food ? rgb(96, 132, 140) : rgb(150, 100, 74));
    const float hw = R.o.w / 2, hd = R.o.d / 2;
    R.counter(-.5f, -hd + 1.7f, R.o.w - 3.4f);
    R.till(1.4f, -hd + 1.7f);
    R.shelf(-.5f, -hd + .25f, R.o.w - 4, false, false);
    R.spot(1.4f, -hd + .95f, 0, USE_CLERK);
    R.spot(1.4f, -hd + 2.6f, PI, USE_COUNTER);
    int k = 0;
    for (float z = -hd + 4.2f; z < hd - 1.3f; z += 2.1f)
      for (float x = -hw + 1.6f; x < hw - 1; x += 2.7f, ++k)
        if (fabsf(x) > .9f || z < 1) R.table(x, z, k * 1.1f);
    R.poster(1, .5f, 0);
    R.poster(2, .5f, 7);
    R.plant(-hw + .5f, hd - .5f);
    R.plant(hw - .5f, hd - .5f);
  } else if (is("garage")) {
    R.shell(14, 11, 4.4f, T_ASPHALT, rgb(236, 232, 226), rgb(224, 226, 224), rgb(214, 142, 62));
    for (float x : {-3.6f, 1.6f}) {  // elevadores
      for (float s : {-1.5f, 1.5f}) R.box(flat(rgb(206, 60, 48)), x + s, 0, -1.6f, .3f, 2.8f, .4f, 0), R.solid(x + s, -1.6f, .4f, .5f);
      R.box(flat(rgb(70, 74, 80)), x, .02f, -1.6f, 2.8f, .08f, .5f, 0);
      R.spot(x, -1.6f, 0, USE_NONE, 1);  // sitio para un coche
    }
    R.shelf(-2, -5.2f, 7, false, false);
    R.counter(5.4f, 1.6f, 2.6f, true);
    R.till(5.4f, 1.2f);
    R.spot(6.2f, 1.6f, -PI / 2, USE_CLERK);
    R.spot(4.5f, 1.6f, PI / 2, USE_COUNTER);
    for (int i = 0; i < 5; ++i) {
      R.b.mat = flat(rgb(36, 36, 38));
      R.b.tube({6.3f, .22f * i, -4.2f}, {6.3f, .22f * i + .2f, -4.2f}, .36f, .36f, 9, true, false);
    }
    R.solid(6.3f, -4.2f, .8f, .8f);
    R.poster(1, 1, 3);
  } else if (is("dealer")) {
    R.shell(17, 12, 4.f, T_FLOOR, rgb(244, 244, 246), white, rgb(60, 72, 96));
    for (int i = 0; i < 3; ++i) {
      R.b.mat = flat(rgb(206, 210, 214));
      const float x = -5.4f + i * 5.f;
      R.b.tube({x, 0, -2.2f}, {x, .12f, -2.2f}, 2.7f, 2.6f, 16, true, false);
      R.solid(x, -2.2f, 2.4f, 4.8f);
      R.spot(x, -2.2f, .5f, USE_NONE, 1);
    }
    R.desk(6.8f, 2.6f, 0);
    R.spot(6.8f, 1.7f, 0, USE_CLERK);
    R.spot(6.8f, 3.5f, PI, USE_COUNTER);
    R.sofa(-6.4f, 4.6f, 2.2f, rgb(62, 70, 84));
    R.plant(-7.9f, 5.4f);
    R.plant(7.9f, 5.4f);
    for (int i = 0; i < 3; ++i) R.poster(0, -5 + i * 5.f, i * 2 + 1);
  } else if (is("hospital")) {
    R.shell(13, 10, 3.f, T_FLOOR, rgb(236, 246, 246), white, rgb(150, 206, 206));
    R.desk(0, -1.4f, 0);
    R.spot(0, -2.3f, 0, USE_CLERK);
    R.spot(0, -.5f, PI, USE_COUNTER);
    for (int i = 0; i < 3; ++i) R.bed(-5.2f + i * 2.6f, -3.8f, rgb(170, 214, 220), false);
    R.sofa(-4.6f, 1.6f, 2.4f, rgb(110, 170, 180));
    R.sofa(4.6f, 1.6f, 2.4f, rgb(110, 170, 180));
    R.shelf(5.4f, -4.6f, 2, false, false);
    R.plant(6, 4.4f);
    R.poster(1, 1, 1);
    R.poster(2, -1, 4);
    R.spot(-3.f, 3, 1, USE_PATRON);
  } else if (is("police")) {
    R.shell(13, 10, 3.2f, T_FLOOR, rgb(226, 226, 222), rgb(232, 234, 232), rgb(62, 88, 130));
    R.counter(-1, -.6f, 8);
    R.spot(-1, -1.5f, 0, USE_CLERK);
    R.spot(-1, .5f, PI, USE_COUNTER);
    R.desk(-4, -3.6f, 0);
    R.desk(0, -3.6f, 0);
    R.spot(0, -4.4f, 0, USE_PATRON);
    R.b.mat = flat(rgb(96, 102, 110));  // celda
    for (int i = 0; i < 12; ++i) R.b.tube({3.6f + i * .24f, 0, -2.4f}, {3.6f + i * .24f, 2.6f, -2.4f}, .025f, .025f, 4, false, false);
    R.solid(5, -2.4f, 3, .2f);
    R.sofa(4.6f, 2.4f, 2.2f, rgb(76, 86, 102));
    R.poster(1, 2, 6);
    R.plant(-6, 4.4f);
  } else if (is("bank")) {
    R.shell(14, 10, 4.f, T_FLOOR, rgb(246, 238, 224), cream, rgb(42, 96, 88));
    R.counter(0, -2.2f, 9);
    for (float x : {-3.f, 0.f, 3.f}) {
      R.till(x, -2.2f);
      R.spot(x, -3.1f, 0, x == 0 ? USE_CLERK : USE_PATRON);
    }
    R.spot(0, -1.2f, PI, USE_COUNTER);
    for (float x : {-3.4f, 3.4f}) {
      R.b.mat = tex(T_CONCRETE);
      R.b.tube({x, 0, 1}, {x, 4, 1}, .32f, .28f, 10, false, false);
      R.solid(x, 1, .7f, .7f);
    }
    R.sofa(-5.4f, 3.f, 2, rgb(56, 92, 86));
    R.box(flat(rgb(150, 156, 160)), 4.6f, .2f, -4.8f, 2, 2.4f, .3f, 0);
    R.plant(6.4f, 4.4f);
    R.plant(-6.4f, 4.4f);
    R.poster(0, -4, 7);
  } else if (is("gym")) {
    R.shell(14, 10, 3.6f, T_FLOOR, rgb(120, 126, 134), rgb(226, 228, 230), rgb(136, 196, 70));
    for (int i = 0; i < 4; ++i) {  // cintas
      const float x = -5.2f + i * 1.7f;
      R.box(flat(rgb(44, 46, 50)), x, 0, -3.6f, .8f, .2f, 1.8f, 0);
      R.box(flat(rgb(44, 46, 50)), x, .2f, -4.3f, .7f, 1.1f, .08f, 0);
      R.solid(x, -3.6f, .9f, 1.9f);
      R.spot(x, -3.5f, PI, i == 1 ? USE_COUNTER : USE_PATRON);
    }
    for (int i = 0; i < 3; ++i) {  // bancos con barra
      const float x = 2 + i * 2.f;
      R.box(tex(T_CLOTH, rgb(60, 62, 70)), x, .4f, -2.6f, .4f, .1f, 1.3f, 0);
      R.box(flat(rgb(90, 94, 100)), x, 0, -2.6f, .12f, .4f, 1.1f, 0);
      R.b.mat = flat(rgb(176, 180, 186));
      R.b.tube({x - .8f, 1.05f, -3.1f}, {x + .8f, 1.05f, -3.1f}, .02f, .02f, 4, false, false);
      R.b.mat = flat(rgb(36, 36, 40));
      for (float s : {-.7f, .7f}) R.b.tube({x + s - .06f, 1.05f, -3.1f}, {x + s + .06f, 1.05f, -3.1f}, .22f, .22f, 8, true, true);
      R.solid(x, -2.6f, 1.2f, 1.6f);
    }
    R.counter(5.6f, 2.6f, 2.2f, true);
    R.spot(6.4f, 2.6f, -PI / 2, USE_CLERK);
    R.poster(1, 1, 2);
    R.poster(2, -.5f, 5);
  } else {  // central de taxis y oficinas
    R.shell(11, 9, 3.1f, T_WOOD, rgb(214, 200, 186), sky, rgb(240, 196, 60));
    for (float x : {-3.2f, 0.f, 3.2f}) {
      R.desk(x, -2.2f, 0);
      R.spot(x, -3.1f, 0, x == 0 ? USE_CLERK : USE_PATRON);
    }
    R.spot(0, -1.3f, PI, USE_COUNTER);
    R.shelf(-2.5f, -4.2f, 4.5f, false, false);
    R.sofa(-3.8f, 2.6f, 2, rgb(74, 80, 92));
    R.sofa(3.8f, 2.6f, 2, rgb(74, 80, 92));
    R.poster(0, 3.6f, 0);
    R.plant(4.9f, 3.9f);
  }
  R.o.model = R.b.finish(30);
  return std::move(R.o);
}
}  // namespace gp4
