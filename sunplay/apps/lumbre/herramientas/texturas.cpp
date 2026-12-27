// Texturas de LUMBRE, pintadas por codigo (solo PC). Paleta: piedra fria, madera vieja, verdes apagados y cal.
#include "../../../../core/src/tex_util.h"
#include "gp4/hud.h"
#include "texturas.h"
namespace lb {
using namespace gp4;
namespace {
constexpr uint32_t K = 4100;
float line(float v, float at, float w) { return fabsf(v - at) < w ? 1.f : 0.f; }
float tri(float v) { v = v - floorf(v); return v < .5f ? v * 2 : 2 - v * 2; }
C speck(C c, int x, int y, uint32_t s, float a) { return c * (1 + a * (h01(x, y, s) - .5f) * 2); }
// Mamposteria irregular: celdas de Voronoi periodicas
struct Cell { float d1, d2; uint32_t id; float dx, dy; };
Cell voronoi(float u, float v, int nx, int ny, uint32_t s, float jitter = .8f) {
  const float x = u * nx, y = v * ny;
  Cell c{9, 9, 0, 0, 0};
  for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) {
    const int a = (int)floorf(x) + i, b = (int)floorf(y) + j, pa = ((a % nx) + nx) % nx, pb = ((b % ny) + ny) % ny;
    const float px = a + .5f + jitter * (h01(pa, pb, s) - .5f), py = b + .5f + jitter * (h01(pa, pb, s + 1) - .5f), d = hypotf(x - px, y - py);
    if (d < c.d1) c.d2 = c.d1, c.d1 = d, c.id = hash2(pa, pb, s + 2), c.dx = x - px, c.dy = y - py; else if (d < c.d2) c.d2 = d;
  }
  return c;
}
C stone(float u, float v, int x, int y, int nx, int ny, uint32_t s, C a, C b, C joint) {
  const Cell c = voronoi(u, v, nx, ny, s, .7f);
  const float e = c.d2 - c.d1, t = (c.id & 255) / 255.f;
  C q = mixc(a, b, t) * (.86f + .28f * fbm(u, v, 12, s + 5));
  q = q * (1 + .16f * clampf(-c.dy - c.dx * .4f, -1, 1));      // relieve: luz desde arriba
  q = speck(q, x, y, s + 7, .06f);
  return e < .13f ? mixc(joint, q, smooth(.03f, .13f, e)) : q;
}
C planks(float u, float v, int x, int y, int n, uint32_t s, C a, C b, bool vertical = true) {
  const float q = vertical ? u : v, l = vertical ? v : u;
  const int k = (int)(q * n);
  const float f = q * n - k, t = h01(k, 3, s);
  C c = mixc(a, b, t);
  c = c * (.80f + .30f * noise(q * 64, l * 4 + t * 8, 64, s + 1) + .14f * (noise(q * 128, l * 8 + t * 5, 128, s + 2) - .5f));
  if (fabsf(l - fmodf(t * 7.3f, 1.f)) < .008f) c = c * .5f;
  if (f < .06f || f > .95f) c = c * .42f;
  const float kx = h01(k, 5, s), kd = hypotf((f - .5f) * .5f, (l - kx) * n * .5f);
  if (kd < .16f) c = c * mix(.55f, 1.f, kd / .16f);
  return speck(c, x, y, s + 4, .05f);
}
bool ink(const char* s, float px, float py, float x0, float y0, float k) {
  int i = 0;
  while (const uint32_t cp = utf8Next(s)) {
    const float a = (px - x0) / k - i * 6, b = (py - y0) / k + 2;
    if (a >= 0 && a < 5 && b >= 0 && b < 10) { uint16_t g[5]; glyph(cp, g); return g[(int)a] >> (int)b & 1; }
    ++i;
  }
  return false;
}
// Ventana de madera con cuatro o seis cristales. La mitad encienden de noche
Px windowPx(float u, float v, int cols, int rows, uint32_t s, C frame, C glass, bool curtain) {
  const float b = .07f;
  if (u < b || u > 1 - b || v < b || v > 1 - b) return {frame * (u < b * .4f || v < b * .4f ? 1.12f : .9f)};
  const float x = (u - b) / (1 - 2 * b) * cols, y = (v - b) / (1 - 2 * b) * rows, fx = x - floorf(x), fy = y - floorf(y);
  if (fx < .08f || fx > .93f || fy < .06f || fy > .95f) return {frame * .8f};
  Px p;
  p.c = mixc(glass, glass * 1.7f, clampf(.5f + (fx - fy) * .8f, 0, 1));
  p.glow = 1;
  float g = 205 - 70 * v + 30 * noise(u * 5, v * 5, 5, s);
  if (curtain && (u < .30f + .04f * sinf(v * 9) || u > .70f + .04f * sinf(v * 11))) g *= .72f + .2f * tri(u * 14);
  if (hypotf(u - .5f, (v - .42f)) < .1f) g = 255;
  p.c = {g * .8f, g * .75f, g * .62f};
  return p;
}
void doorTex(Texture& t, C wood, uint32_t s, int kind) {
  make(t, 64, 128, [=](float u, float v, int x, int y) {
    C c = planks(u, v, x, y, kind == 1 ? 6 : 4, s, wood, wood * .82f);
    if (kind == 0) {  // cuarterones
      for (const V2 q : {V2{.27f, .22f}, V2{.73f, .22f}, V2{.27f, .7f}, V2{.73f, .7f}}) {
        const float dx = fabsf(u - q.u) / .19f, dy = fabsf(v - q.v) / .19f, d = fmaxf(dx, dy);
        if (d < 1) c = c * (d > .84f ? .6f : v < q.v - .14f ? .8f : 1.08f);
      }
    } else {
      if (fabsf(v - .2f) < .03f || fabsf(v - .8f) < .03f) c = c * .62f;                                    // travesanos
      if (hypotf((u - .15f) * .5f, v - .2f) < .012f || hypotf((u - .85f) * .5f, v - .2f) < .012f) c = {40, 38, 38};
    }
    if (u < .03f || u > .97f) c = c * .5f;
    if (hypotf((u - .87f) * .5f, v - .53f) < .022f) c = {164, 140, 78};
    return c;
  });
}
}  // namespace

void buildLumbreTextures(Texture t[T_COUNT]) {
  for (int i = 0; i < T_COUNT; ++i) make(t[i], 8, 8, [](float, float, int, int) { return C{128, 128, 128}; });
  // ---- Suelo (4 m por repeticion) ------------------------------------------------------------
  make(t[L_GRASS], 128, 128, [](float u, float v, int x, int y) {
    const float n = fbm(u, v, 5, K + 1), m = fbm(u, v, 22, K + 2);
    C c = mixc({70, 84, 44}, {104, 108, 58}, n);
    c = c * (.72f + .56f * m);
    if (h01(x, y / 2, K + 3) > .90f) c = c * 1.28f;
    if (fbm(u, v, 3, K + 4) > .64f) c = mixc(c, {104, 88, 60}, .5f);
    return speck(c, x, y, K + 5, .13f);
  });
  make(t[L_NEEDLES], 128, 128, [](float u, float v, int x, int y) {
    C c = mixc({74, 56, 38}, {112, 82, 50}, fbm(u, v, 9, K + 11));
    const float a = noise(u * 40 + v * 24, v * 64, 64, K + 12);
    c = c * (.7f + .6f * a);
    if (fbm(u, v, 4, K + 13) > .60f) c = mixc(c, {64, 78, 42}, .55f);
    if (h01(x / 3, y, K + 14) > .93f) c = c * 1.4f;
    return speck(c, x, y, K + 15, .12f);
  });
  make(t[L_DIRT], 128, 128, [](float u, float v, int x, int y) {
    C c = mixc({116, 94, 68}, {142, 118, 88}, fbm(u, v, 6, K + 21));
    const Cell q = voronoi(u, v, 22, 22, K + 22, .95f);
    if (q.d1 < .22f && (q.id & 7) < 3) c = mixc({150, 142, 128}, {104, 98, 90}, (q.id >> 4 & 15) / 15.f) * (1.1f - q.dy * 1.4f);
    return speck(c, x, y, K + 23, .1f);
  });
  make(t[L_ROCK], 128, 128, [](float u, float v, int x, int y) {
    const float s = fbm(u, v + .15f * fbm(u, v, 3, K + 31), 7, K + 32), e = fabsf(fbm(u, v, 5, K + 33) - .5f);
    C c = mixc({92, 92, 94}, {146, 142, 134}, s);
    if (e < .025f) c = c * .55f;
    if (fbm(u, v, 6, K + 34) > .62f) c = mixc(c, {98, 106, 70}, .5f);
    return speck(c, x, y, K + 35, .09f);
  });
  make(t[L_MUD], 128, 128, [](float u, float v, int x, int y) {   // fondo del embalse: barro cuarteado
    const Cell c = voronoi(u, v, 9, 9, K + 41, .9f);
    const float e = c.d2 - c.d1;
    C q = mixc({140, 124, 102}, {168, 152, 128}, (c.id & 255) / 255.f) * (.9f + .2f * fbm(u, v, 10, K + 42));
    q = q * (1 - .10f * (c.dy + c.dx));
    if (e < .09f) q = mixc({52, 44, 38}, q, e / .09f);
    return speck(q, x, y, K + 43, .06f);
  });
  make(t[L_GRAVEL], 128, 128, [](float u, float v, int x, int y) {
    const Cell c = voronoi(u, v, 30, 30, K + 51, .95f);
    C q = mixc({98, 94, 90}, {158, 152, 142}, (c.id & 255) / 255.f) * (1 - .5f * c.dy);
    return speck(q * (c.d2 - c.d1 < .12f ? .6f : 1), x, y, K + 52, .06f);
  });
  make(t[L_COBBLE], 128, 128, [](float u, float v, int x, int y) { return stone(u, v, x, y, 11, 11, K + 61, {112, 110, 108}, {150, 144, 134}, {62, 58, 52}); });
  make(t[L_FIELD], 128, 128, [](float u, float v, int x, int y) {   // prado seco
    C c = mixc({134, 122, 72}, {102, 104, 60}, fbm(u, v, 5, K + 71)) * (.72f + .5f * noise(u * 48, v * 24, 24, K + 72));
    return speck(c, x, y, K + 73, .12f);
  });
  make(t[L_ROAD], 128, 128, [](float u, float v, int x, int y) {    // 7 m de ancho; u cruza la calzada
    float g = 82 + 16 * (fbm(u, v, 5, K + 81) - .5f) + 12 * (h01(x, y, K + 82) - .5f);
    for (float w : {.26f, .40f, .62f, .76f}) g -= 8 * smooth(.06f, 0, fabsf(u - w));
    C c{g, g * .99f, g * .98f};
    if (fabsf(u - .5f) < .010f && fmodf(v * 2, 1.f) < .5f) c = {176, 172, 156};
    if (line(u, .07f, .008f) + line(u, .93f, .008f) > 0) c = mixc(c, {176, 174, 162}, .7f);
    const float k = fabsf(fbm(u, v, 4, K + 83) - .5f);
    if (k < .004f) c = c * .62f;
    if (u < .035f || u > .965f) c = mixc(c, {104, 96, 74}, .8f);
    return c;
  });
  make(t[L_CONCRETE], 128, 128, [](float u, float v, int x, int y) {   // hormigon encofrado, 4 m
    float g = 138 + 40 * (fbm(u, v, 4, K + 91) - .5f);
    if (fmodf(v * 4, 1.f) < .03f || fmodf(u * 2, 1.f) < .012f) g *= .78f;
    g -= 44 * smooth(.45f, .75f, fbm(u, v * .25f, 8, K + 92));          // chorretones
    if (hypotf(fmodf(u * 2, 1.f) - .5f, (fmodf(v * 4, 1.f) - .5f) * .5f) < .02f) g *= .6f;
    return speck({g, g * .99f, g * .95f}, x, y, K + 93, .05f);
  });
  // ---- Muros ----------------------------------------------------------------------------------
  make(t[L_STONE], 128, 128, [](float u, float v, int x, int y) { return stone(u, v, x, y, 7, 11, K + 101, {118, 112, 104}, {158, 148, 132}, {92, 86, 76}); });
  make(t[L_PLASTER], 128, 128, [](float u, float v, int x, int y) {    // revoco con desconchones
    C c = C{196, 186, 166} * (.86f + .22f * fbm(u, v, 4, K + 111));
    const float d = fbm(u, v, 5, K + 112);
    if (d > .74f) c = stone(u, v, x, y, 9, 13, K + 113, {112, 104, 94}, {146, 134, 118}, {86, 80, 70});
    else if (d > .715f) c = c * .72f;
    c = c * (1 - .22f * smooth(.6f, .95f, fbm(u, v * .2f, 9, K + 114)));
    return speck(c, x, y, K + 115, .04f);
  });
  make(t[L_LIME], 64, 64, [](float u, float v, int x, int y) { return speck(C{206, 200, 186} * (.88f + .18f * fbm(u, v, 4, K + 121)), x, y, K + 122, .03f); });
  make(t[L_SLATE], 128, 128, [](float u, float v, int x, int y) {      // pizarra
    const int r = (int)(v * 14);
    const float f = v * 14 - r, q = u * 12 + (r & 1) * .5f;
    const int k = ((int)q) % 12;
    const float g = q - floorf(q), t0 = h01(k, r, K + 131);
    C c = mixc({62, 68, 78}, {92, 98, 106}, t0) * (.82f + .3f * f);
    if (g < .06f || f > .93f) c = c * .5f;
    if (fbm(u, v, 5, K + 132) > .66f) c = mixc(c, {88, 96, 66}, .5f);
    return speck(c, x, y, K + 133, .06f);
  });
  make(t[L_TILES], 128, 128, [](float u, float v, int x, int y) {      // teja curva
    const int r = (int)(v * 9), k = (int)(u * 12);
    const float f = v * 9 - r, g = u * 12 - k, t0 = h01(k, r, K + 141);
    C c = mixc({134, 78, 54}, {170, 112, 78}, t0) * (.45f + .75f * sinf(g * PI));
    if (f > .86f) c = c * .55f;
    if (fbm(u, v, 6, K + 142) > .62f) c = mixc(c, {106, 104, 72}, .55f);
    return speck(c, x, y, K + 143, .06f);
  });
  make(t[L_PLANKS], 128, 128, [](float u, float v, int x, int y) { return planks(u, v, x, y, 8, K + 151, {118, 88, 58}, {88, 64, 44}); });
  make(t[L_BEAM], 32, 128, [](float u, float v, int x, int y) { return C{84, 60, 40} * (.7f + .6f * noise(u * 16, v * 6, 16, K + 161)) * (h01(x, y, K + 162) > .94f ? .6f : 1); });
  make(t[L_WALLPAPER], 64, 64, [](float u, float v, int x, int y) {
    C c = C{128, 116, 92} * (.88f + .2f * fbm(u, v, 3, K + 171));
    const float a = fmodf(u * 4, 1.f) - .5f, b = fmodf(v * 4 + ((int)(u * 4) & 1) * .5f, 1.f) - .5f, d = hypotf(a, b);
    if (d < .20f) c = mixc(c, {112, 62, 54}, .7f); else if (d < .27f) c = mixc(c, {72, 86, 60}, .7f);
    if (fabsf(a) > .47f) c = c * .86f;
    return speck(c, x, y, K + 172, .04f);
  });
  make(t[L_TILEWALL], 64, 64, [](float u, float v, int x, int y) {
    const float a = fmodf(u * 6, 1.f), b = fmodf(v * 6, 1.f);
    C c = C{184, 194, 188} * (.92f + .12f * h01((int)(u * 6), (int)(v * 6), K + 181));
    if (a < .07f || b < .07f) c = {118, 116, 106};
    if (v > .5f && v < .66f) c = mixc(c, {70, 104, 112}, .6f);
    return speck(c, x, y, K + 182, .03f);
  });
  make(t[L_BRICKOLD], 128, 128, [](float u, float v, int x, int y) {
    const int r = (int)(v * 16);
    const float q = u * 8 + (r & 1) * .5f, f = v * 16 - r, g = q - floorf(q);
    C c = mixc({128, 76, 58}, {158, 104, 78}, h01(((int)q) % 8, r, K + 191)) * (.86f + .24f * fbm(u, v, 9, K + 192));
    if (f < .14f || g < .06f) c = {126, 118, 106};
    return speck(c, x, y, K + 193, .07f);
  });
  make(t[L_RUST], 64, 64, [](float u, float v, int x, int y) {
    C c = mixc({88, 96, 98}, {122, 74, 46}, smooth(.42f, .62f, fbm(u, v, 5, K + 201))) * (.8f + .3f * fbm(u, v, 12, K + 202));
    return speck(c, x, y, K + 203, .07f);
  });
  make(t[L_PANEL], 64, 64, [](float u, float v, int x, int y) {        // chapa pintada con remaches
    C c = C{92, 112, 104} * (.88f + .2f * fbm(u, v, 4, K + 211));
    if (u < .03f || v < .03f) c = c * .5f;
    if (hypotf(fmodf(u * 4, 1.f) - .5f, fmodf(v, .5f) * 4 - .2f) < .14f) c = c * 1.3f;
    if (fbm(u, v, 7, K + 212) > .70f) c = {120, 78, 52};
    return speck(c, x, y, K + 213, .04f);
  });
  // ---- Interiores -----------------------------------------------------------------------------
  make(t[L_FLOORWOOD], 128, 128, [](float u, float v, int x, int y) { return planks(u, v, x, y, 10, K + 221, {128, 92, 60}, {102, 72, 48}, false); });
  make(t[L_FLOORTILE], 64, 64, [](float u, float v, int x, int y) {
    const int a = (int)(u * 4), b = (int)(v * 4);
    C c = ((a + b) & 1 ? C{150, 128, 104} : C{104, 66, 52}) * (.88f + .2f * fbm(u, v, 6, K + 231));
    if (fmodf(u * 4, 1.f) < .05f || fmodf(v * 4, 1.f) < .05f) c = c * .6f;
    return speck(c, x, y, K + 232, .04f);
  });
  make(t[L_CEMENT], 128, 128, [](float u, float v, int x, int y) {
    float g = 112 + 44 * (fbm(u, v, 4, K + 241) - .5f);
    if (fbm(u, v, 3, K + 242) > .64f) g *= .74f;
    return speck({g, g * .98f, g * .93f}, x, y, K + 243, .07f);
  });
  doorTex(t[L_DOOR], {112, 74, 46}, K + 251, 0), doorTex(t[L_DOOR2], {82, 92, 84}, K + 252, 1);
  make(t[L_METALDOOR], 64, 128, [](float u, float v, int x, int y) {
    C c = C{104, 112, 110} * (.86f + .22f * fbm(u, v, 4, K + 261));
    if (u < .05f || u > .95f || v < .025f || v > .98f) c = c * .5f;
    if (fbm(u, v, 6, K + 262) > .66f) c = {116, 78, 54};
    if (fabsf(v - .30f) < .055f && fabsf(u - .5f) < .3f) c = ((int)(u * 20 + v * 40) & 1) ? C{196, 164, 52} : C{40, 38, 36};
    if (fabsf(u - .84f) < .05f && fabsf(v - .55f) < .035f) c = {52, 52, 54};
    return speck(c, x, y, K + 263, .04f);
  });
  makeG(t[L_WINDOW], 64, 64, [](float u, float v, int, int) { return windowPx(u, v, 2, 3, K + 271, {120, 100, 76}, {34, 42, 52}, true); });
  makeG(t[L_WINDOW2], 64, 64, [](float u, float v, int, int) { return windowPx(u, v, 4, 4, K + 281, {76, 84, 84}, {40, 48, 54}, false); });
  make(t[L_SHUTTER], 32, 64, [](float u, float v, int x, int y) {
    C c = C{86, 96, 78} * (.8f + .25f * noise(u * 8, v * 30, 8, K + 291));
    if (u < .1f || u > .9f || v < .05f || v > .95f || fabsf(v - .5f) < .03f) return speck(c * 1.05f, x, y, K + 292, .05f);
    return speck(c * (.62f + .5f * fmodf(v * 16, 1.f)), x, y, K + 292, .05f);
  });
  makeG(t[L_BARS], 64, 64, [](float u, float v, int, int) {
    Px p; p.c = {64, 60, 58};
    p.hole = !(fmodf(u * 6 + .5f, 1.f) < .16f || fabsf(v - .12f) < .03f || fabsf(v - .88f) < .03f);
    return p;
  });
  // ---- Vegetacion -----------------------------------------------------------------------------
  make(t[L_BARK], 32, 128, [](float u, float v, int x, int y) {
    const Cell c = voronoi(u, v, 4, 9, K + 301, .95f);
    C q = mixc({84, 66, 52}, {120, 96, 74}, (c.id & 255) / 255.f) * (.8f + .3f * fbm(u, v, 8, K + 302));
    if (c.d2 - c.d1 < .16f) q = q * .5f;
    return speck(q, x, y, K + 303, .07f);
  });
  auto branch = [](Texture& t0, C dark, C lit, uint32_t s) {           // rama de pino en abanico: nace abajo al centro
    makeG(t0, 64, 64, [=](float u, float v, int x, int y) {
      const float px = (u - .5f) * 2, py = 1 - v, r = hypotf(px * .92f, py);
      Px p{{0, 0, 0}}; p.hole = 1;
      if (r > .99f) return p;
      const float a = atan2f(px, py), k = a * 7 + .5f, d = fabsf(k - roundf(k));
      const float stem = fabsf(px) / (.02f + .02f * (1 - py)), fan = .30f + .3f * h01((int)roundf(k) + 9, 1, s);
      const float needle = fabsf(sinf((r * 26 + d * 9))) * (1 - r * .35f);
      if (fabsf(a) < 1.35f && (d < fan * .5f + .10f * needle || needle > .72f) && r < .72f + .27f * h01((int)roundf(k * 2) + 40, 2, s)) {
        p.hole = 0, p.c = mixc(dark, lit, clampf(r * .7f + .5f * (needle - .4f), 0, 1));
        p.c = speck(p.c, x, y, s + 3, .16f);
      }
      if (stem < 1 && py < .8f) p.hole = 0, p.c = {74, 56, 40};
      return p;
    });
  };
  branch(t[L_PINE], {26, 38, 26}, {70, 88, 50}, K + 311);
  makeG(t[L_LEAVES], 64, 64, [](float u, float v, int x, int y) {      // follaje de roble en otono
    Px p{{0, 0, 0}}; p.hole = 1;
    const float px = (u - .5f) * 2, py = (v - .5f) * 2, r = hypotf(px, py);
    const Cell c = voronoi(u, v, 9, 9, K + 321, .95f);
    if (r < .74f + .24f * ((c.id >> 9 & 255) / 255.f) && c.d1 < .52f && (c.id & 15) > 1) p.hole = 0, p.c = mixc({78, 62, 30}, {158, 112, 44}, (c.id >> 3 & 255) / 255.f) * (1.15f - .5f * c.dy - .3f * v);
    return p.c = speck(p.c, x, y, K + 322, .08f), p;
  });
  makeG(t[L_BUSH], 64, 64, [](float u, float v, int x, int y) {        // helechos y zarzas, nacen abajo
    Px p{{0, 0, 0}}; p.hole = 1;
    const float py = 1 - v;
    for (int i = 0; i < 9; ++i) {
      const float a = (i - 4) * .30f + .1f * (h01(i, 1, K + 331) - .5f), l = .55f + .42f * h01(i, 2, K + 331), s = py / l;
      const float cx = .5f + a * s * s * .5f + a * .28f * s, w = .035f + .13f * (1 - s) * fabsf(sinf(py * 34 + i));
      if (s < 1 && fabsf(u - cx) < w * .6f) p.hole = 0, p.c = mixc({40, 52, 28}, {104, 112, 54}, s * .8f + .2f * h01(x, y, K + 332));
    }
    return p;
  });
  makeG(t[L_TREES], 256, 128, [](float u, float v, int x, int y) {     // cuatro arboles lejanos: tres pinos y uno seco
    const int k = (int)(u * 4);
    const float px = (u * 4 - k - .5f) * 2, py = 1 - v;
    Px p{{0, 0, 0}}; p.hole = 1;
    if (fabsf(px) < .045f + .02f * (1 - py) && py < .93f) p.hole = 0, p.c = C{70, 56, 44} * (.8f + .4f * (px > 0));
    if (k < 3) {
      const float base = .12f + .10f * k, f = (py - base) / (.99f - base);
      if (f > 0 && f < 1) {
        const float saw = fmodf(f * (7 + k), 1.f), w = (1 - f) * (.80f - .10f * k) * (.55f + .5f * (1 - saw)) + .02f;
        const float n = noise(px * 9 + 20, py * 26, 64, K + 341 + k);
        if (fabsf(px) < w * (.72f + .5f * n)) p.hole = 0, p.c = mixc({24, 34, 24}, {66, 82, 48}, clampf(.35f + .5f * (1 - saw) * n + .25f * px * -1, 0, 1));
      }
    } else for (int i = 0; i < 11; ++i) {
      const float at = .30f + i * .058f, side = i & 1 ? 1.f : -1.f, d = px * side, up = at + d * (.35f + .3f * h01(i, 5, K + 342));
      if (d > 0 && d < .75f * (1.05f - at) + .1f && fabsf(py - up) < .012f * (1.4f - d)) p.hole = 0, p.c = {82, 72, 62};
    }
    return p.c = speck(p.c, x, y, K + 343, .1f), p;
  });
  // ---- Objetos --------------------------------------------------------------------------------
  make(t[L_CLOTH], 64, 64, [](float u, float v, int x, int y) { const float g = 206 + 34 * (fbm(u, v, 5, K + 401) - .5f) + 20 * (fabsf(sinf((u * 3 + .2f * fbm(u, v, 3, K + 402)) * PI)) - .5f) + (((x ^ y) & 1) ? 5 : -5); return C{g, g, g}; });
  make(t[L_KNIT], 64, 64, [](float u, float v, int x, int) { const float a = fmodf(u * 16, 1.f) - .5f, b = fmodf(v * 20 + fabsf(a) * 1.2f, 1.f), g = 214 * (.72f + .36f * sinf(b * PI)) * (fabsf(a) > .42f ? .72f : 1) + (x & 1) * 3; return C{g, g, g}; });
  make(t[L_FACE], 128, 128, [](float u, float v, int x, int y) {        // piel: mejillas, ojeras, poros. La geometria pone el resto
    C c = C{232, 226, 222} * (.95f + .07f * fbm(u, v, 9, K + 411));
    auto blob = [&](float cx, float cy, float rx, float ry, C col, float a) { const float d = hypotf((u - cx) / rx, (v - cy) / ry); if (d < 1) c = mixc(c, col, a * (1 - d) * (1 - d) * (1 + d)); };
    blob(.31f, .60f, .13f, .10f, {236, 164, 146}, .8f), blob(.69f, .60f, .13f, .10f, {236, 164, 146}, .8f);   // mejillas
    blob(.34f, .47f, .12f, .065f, {150, 112, 110}, .85f), blob(.66f, .47f, .12f, .065f, {150, 112, 110}, .85f);  // cuencas
    blob(.5f, .60f, .05f, .05f, {214, 160, 142}, .6f);
    blob(.5f, .665f, .10f, .018f, {120, 84, 78}, .8f);                    // bajo la nariz
    blob(.5f, .83f, .13f, .03f, {164, 122, 112}, .7f);
    if (u < .12f || u > .88f) c = c * .92f;
    return speck(c, x, y, K + 412, .02f);
  });
  make(t[L_HAIR], 64, 64, [](float u, float v, int x, int y) { const float g = 150 + 105 * noise(u * 40, v * 3, 40, K + 421) * (.75f + .4f * noise(u * 8, v * 2, 8, K + 422)); return speck({g, g, g}, x, y, K + 423, .05f); });
  make(t[L_EYE], 32, 32, [](float u, float v, int, int) {               // iris en el centro
    const float d = hypotf(u - .5f, v - .5f);
    if (hypotf(u - .43f, v - .41f) < .05f) return C{255, 255, 255};
    if (d < .10f) return C{14, 12, 14};
    if (d < .235f) return mixc({116, 84, 46}, {54, 38, 26}, fabsf(d - .16f) / .075f);
    return mixc({226, 220, 212}, {170, 142, 138}, clampf((d - .3f) * 3.4f, 0, 1));
  });
  make(t[L_PAPER], 64, 64, [](float u, float v, int x, int) {
    C c = C{214, 200, 166} * (.92f + .1f * fbm(u, v, 4, K + 431));
    if (u > .12f && u < .88f && v > .14f && fmodf(v * 13, 1.f) < .42f && h01(x / 3, (int)(v * 13), K + 432) > .22f && u < .55f + .35f * h01((int)(v * 13), 4, K + 433)) c = {82, 66, 56};
    return c;
  });
  make(t[L_POSTER], 128, 64, [](float u, float v, int x, int y) {       // cuatro cuadros: paisaje, retrato, calendario y plano de la presa
    const int k = (int)(u * 4);
    const float a = u * 4 - k, b = v;
    if (a < .06f || a > .94f || b < .05f || b > .95f) return C{74, 52, 34} * (b < .05f ? 1.3f : 1);
    C c;
    if (k == 0) { const float h = .45f + .12f * sinf(a * 5) + .05f * sinf(a * 17); c = b < h ? mixc({150, 170, 178}, {206, 196, 168}, b / h) : b < .7f ? C{70, 88, 58} : C{84, 112, 124}; if (fabsf(a - .6f) < .03f && b > .34f && b < .7f) c = {120, 112, 100}; }
    else if (k == 1) { c = {92, 80, 66}; const float d = hypotf((a - .5f) * 1.2f, b - .40f); if (d < .2f) c = {196, 168, 140}; if (d < .22f && b < .30f) c = {50, 44, 42}; if (b > .62f && fabsf(a - .5f) < .1f + (b - .6f) * .9f) c = {44, 46, 52}; if (hypotf(a - .43f, b - .4f) < .025f || hypotf(a - .57f, b - .4f) < .025f) c = {40, 32, 30}; }
    else if (k == 2) { c = {216, 210, 194}; if (b < .42f) c = mixc({104, 128, 96}, {164, 176, 170}, b * 2); else if (fmodf(a * 8, 1.f) < .55f && fmodf(b * 16, 1.f) < .5f) c = (int)(a * 8) == 6 ? C{180, 60, 48} : C{90, 84, 80}; }
    else { c = {70, 96, 132}; if (fmodf(a * 10, 1.f) < .06f || fmodf(b * 10, 1.f) < .06f) c = c * 1.15f; if (fabsf(b - (.3f + .5f * fabsf(a - .3f))) < .015f || (fabsf(a - .3f) < .012f && b < .8f)) c = {210, 220, 230}; }
    return speck(c, x, y, K + 441, .04f);
  });
  make(t[L_BOTTLES], 128, 64, [](float u, float v, int x, int y) {      // estante con botellas y tarros
    if (fmodf(v * 2, 1.f) > .90f) return C{104, 76, 50} * (.9f + .2f * h01(x, y, K + 451));
    const int r = (int)(v * 2), k = (int)(u * 18);
    const float f = u * 18 - k - .5f, h = fmodf(v * 2, 1.f), q = h01(k, r, K + 452), top = .90f - (.45f + .35f * q);
    static const C B[6] = {{52, 84, 52}, {120, 76, 34}, {150, 148, 132}, {104, 38, 34}, {40, 52, 74}, {168, 138, 70}};
    if (h > top && (h > top + .18f ? fabsf(f) < .36f : fabsf(f) < .13f)) { C c = B[hash2(k, r, K + 453) % 6] * (f < -.12f && f > -.24f ? 1.7f : .9f); if (h > top + .34f && h < top + .5f) c = {202, 192, 164}; return c; }
    return C{58, 44, 34};
  });
  make(t[L_BOOKS], 128, 64, [](float u, float v, int x, int y) {
    const int r = (int)(v * 2);
    const float h = fmodf(v * 2, 1.f);
    if (h > .92f) return C{92, 66, 44};
    const int k = (int)(u * 30);
    const float q = h01(k, r, K + 461), f = u * 30 - k;
    if (h < .16f + .28f * q || q > .95f) return C{40, 30, 26};
    static const C B[7] = {{104, 44, 38}, {52, 64, 84}, {76, 84, 56}, {132, 108, 72}, {60, 46, 52}, {150, 138, 116}, {88, 66, 40}};
    return speck(B[hash2(k, r, K + 462) % 7] * (f < .15f || f > .85f ? .6f : 1), x, y, K + 463, .05f) * (h > .55f && h < .6f ? 1.4f : 1);
  });
  make(t[L_SIGNS], 256, 128, [](float u, float v, int px, int py) {     // rotulos: ocho franjas
    static const struct { const char* t; C bg, fg; float k; } S[8] = {{"VALDEHONDO", {214, 208, 194}, {40, 40, 44}, 3}, {"BAR AMPARO", {74, 34, 30}, {222, 196, 140}, 3}, {"AYUNTAMIENTO", {196, 188, 170}, {62, 52, 46}, 3}, {"HIDROELÉCTRICA DEL SORNA", {58, 76, 92}, {212, 214, 206}, 1.6f},
                                                                      {"PELIGRO: ALTA TENSIÓN", {208, 172, 48}, {34, 30, 28}, 1.8f}, {"MIRADOR DEL EMBALSE", {92, 66, 44}, {222, 210, 180}, 2}, {"PROHIBIDO EL PASO", {190, 186, 178}, {150, 34, 30}, 2.2f}, {"VALDEHONDO EL VIEJO", {118, 108, 92}, {58, 52, 46}, 1.7f}};
    const int r = (int)(v * 8);
    const float x = u * 256, y = (v * 8 - r) * 16;
    const auto& s = S[r];
    const float w = textLen(s.t) * 6 * s.k, k = w > 244 ? s.k * 244 / w : s.k, ky = fminf(k, 1.75f);
    // letra estirada a lo ancho: el rotulo mide 16 filas
    int i = 0;
    const char* q = s.t;
    bool on = false;
    const float x0 = 128 - textLen(s.t) * 6 * k / 2;
    while (const uint32_t cp = utf8Next(q)) { const float a = (x - x0) / k - i * 6, b = (y - 8 + 4.5f * ky) / ky; if (a >= 0 && a < 5 && b >= 0 && b < 10) { uint16_t g[5]; glyph(cp, g); on = g[(int)a] >> (int)b & 1; break; } ++i; }
    C c = on ? s.fg : s.bg;
    if (y < 1 || y > 15 || x < 2 || x > 254) c = c * .7f;
    return speck(c * (.9f + .14f * fbm(u, v, 7, K + 471)), px, py, K + 472, .05f);
  });
  make(t[L_DIALS], 128, 64, [](float u, float v, int x, int y) {        // panel de control: relojes, pilotos y palancas
    C c = C{82, 98, 92} * (.92f + .12f * fbm(u, v, 5, K + 481));
    const int k = (int)(u * 6);
    const float a = (u * 6 - k - .5f) * 2, b = (v - .3f) / .24f, d = hypotf(a, b);
    if (d < .82f) { c = d > .70f ? C{44, 44, 46} : C{208, 204, 188}; const float an = h01(k, 1, K + 482) * 3 - 1.5f, nx = sinf(an), ny = -cosf(an); if (d < .66f && a * nx + b * ny > 0 && fabsf(a * ny - b * nx) < .06f) c = {150, 30, 26}; if (d > .5f && d < .66f && fabsf(fmodf(atan2f(a, -b) * 3 + 20, 1.f) - .5f) < .1f) c = {40, 40, 40}; }
    if (v > .66f && v < .78f) { const float e = hypotf(fmodf(u * 14, 1.f) - .5f, (v - .72f) * 9); if (e < .34f) c = (hash2((int)(u * 14), 2, K + 483) & 3) == 0 ? C{214, 80, 50} : C{70, 90, 60}; }
    if (v > .84f && fabsf(fmodf(u * 10, 1.f) - .5f) < .12f) c = {30, 30, 32};
    if (fmodf(u * 2, 1.f) < .015f || v < .03f || v > .97f) c = c * .5f;
    return speck(c, x, y, K + 484, .03f);
  });
  make(t[L_WATER], 64, 64, [](float u, float v, int, int) { const float g = fbm(u + .1f * sinf(v * 2 * PI), v, 6, K + 491); return mixc({26, 38, 44}, {78, 98, 102}, smooth(.35f, .8f, g)); });
  makeG(t[L_SHADE], 64, 64, [](float u, float v, int x, int y) {         // jirones: el manto de las entidades
    Px p; const float n = fbm(u, v * .5f, 7, K + 501);
    p.c = mixc({20, 18, 26}, {58, 52, 66}, n * n * 1.6f), p.hole = v > .62f && noise(u * 16, v * 3, 16, K + 502) < (v - .62f) * 2.6f;
    return p.c = speck(p.c, x, y, K + 503, .1f), p;
  });
  make(t[L_CARBODY], 64, 64, [](float u, float v, int x, int y) { float g = 212 - 50 * smooth(.55f, .95f, v) + 14 * fbm(u, v, 4, K + 511); if (v > .8f && fbm(u, v, 6, K + 512) > .5f) g *= .7f; return speck({g, g, g}, x, y, K + 513, .02f); });
  makeG(t[L_FX], 256, 32, [](float u, float v, int x, int y) {           // ocho celdas: halo, humo, chispa, haz, gota, polilla, llama, niebla
    const int k = (int)(u * 8);
    const float a = (u * 8 - k - .5f) * 2, b = (v - .5f) * 2, d = hypotf(a, b);
    Px p; float g = 0;
    if (k == 0) g = powf(fmaxf(0, 1 - d), 2.2f);
    if (k == 1) g = fmaxf(0, 1 - d) * (.35f + 1.1f * fbm(a * .25f + .5f, b * .25f + .5f, 5, K + 521));
    if (k == 2) g = fmaxf(0, 1 - d * 2.2f) + fmaxf(0, 1 - fabsf(a) * 12) * fmaxf(0, 1 - fabsf(b)) * .7f + fmaxf(0, 1 - fabsf(b) * 12) * fmaxf(0, 1 - fabsf(a)) * .7f;
    if (k == 3) g = fmaxf(0, 1 - fabsf(a) * 1.05f) * .5f;
    if (k == 4) g = fabsf(a) < .10f && fabsf(b) < .95f ? .7f : 0;
    if (k == 5) { const float w = hypotf((fabsf(a) - .42f) * 1.5f, b + .1f * a); g = w < .5f || (fabsf(a) < .1f && fabsf(b) < .5f) ? .8f - w * .5f : 0; }
    if (k == 6) { const float w = .55f * (1 - (b * .5f + .5f) * .2f) * sqrtf(fmaxf(0, (b + 1) * .5f)) * (b > .7f ? (1 - b) / .3f : 1); g = fabsf(a) < w ? 1 - .5f * fabsf(a) / w : 0; }
    if (k == 7) g = powf(fmaxf(0, 1 - d), 1.2f) * (.3f + .7f * fbm(a * .25f + .5f, b * .12f + .5f, 4, K + 522));
    g = clampf(g, 0, 1);
    p.hole = g < .05f, p.c = C{255, 255, 255} * (g < .05f ? 0 : g);
    (void)x, (void)y;
    return p;
  });
  make(t[L_QUILT], 64, 64, [](float u, float v, int x, int y) {
    const int a = (int)(u * 4), b = (int)(v * 4);
    static const C Q[5] = {{140, 66, 56}, {160, 142, 108}, {78, 92, 104}, {112, 104, 66}, {182, 170, 148}};
    C c = Q[hash2(a, b, K + 531) % 5];
    if (((int)(u * 16) + (int)(v * 16)) & 1) c = c * .9f;
    if (fmodf(u * 4, 1.f) < .06f || fmodf(v * 4, 1.f) < .06f) c = c * .6f;
    return speck(c, x, y, K + 532, .05f);
  });
}
}  // namespace lb
