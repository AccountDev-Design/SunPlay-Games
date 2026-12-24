// Texturas de Neon Requiem, pintadas por codigo. Ocupan los huecos del motor (gp4::Tex): los constructores
// de personas y ruedas de core/ siguen encontrando las suyas y el resto cambia de contenido.
#include "../../../../core/src/tex_util.h"
#include "gp4/hud.h"
#include "texturas.h"
namespace gp4 {
namespace {
constexpr uint32_t K = 9000;
C gray(float g, float cool = 0) { return {g - cool, g, g + cool * 1.6f}; }
float edge(float u, float n) { const float f = fmodf(u * n, 1.f); return f < .5f ? f : 1 - f; }
float line(float u, float at, float w) { return fabsf(u - at) < w ? 1.f : 0.f; }
// Letra de la consola sobre una imagen
bool ink(const char* s, float px, float py, float x0, float y0, float k) {
  int i = 0;
  while (const uint32_t cp = utf8Next(s)) {
    const float a = (px - x0) / k - i * 6, b = (py - y0) / k + 2;
    if (a >= 0 && a < 5 && b >= 0 && b < 10) { uint16_t g[5]; glyph(cp, g); return g[(int)a] >> (int)b & 1; }
    ++i;
  }
  return false;
}
// Ventana: cristal oscuro con interior; `glow` decide si de noche se enciende y de que color
Px window(float a, float b, uint32_t s, float lit) {
  Px p;
  C c = mixc({28, 38, 58}, {12, 16, 30}, b);
  c = c * (.8f + .5f * noise(a * 2 + b, b * 2, 6, s));
  const uint32_t h = hash2((int)s, 7, K);
  if ((h & 1023) / 1023.f < lit) {
    static const uint8_t G[12] = {1, 1, 1, 1, 2, 2, 2, 4, 4, 3, 1, 2};  // sobre todo calidas y blancas; algunas, de neon
    p.glow = G[(h >> 10) % 12];
    const float blind = (h >> 16 & 3) == 0 ? .45f : 0;
    float g = 190 - 90 * b + 40 * noise(a * 3, b * 3, 5, s + 3);
    if (b < blind && ((int)(b * 26) & 1)) g *= .55f;                     // persiana
    if ((h >> 18 & 3) == 1 && fabsf(a - .3f) < .1f && b > .35f) g *= .35f;  // alguien dentro
    if ((h >> 18 & 3) == 2 && b > .68f) g *= .5f;                        // muebles
    c = gray(g);
  }
  return p.c = c, p;
}
struct Neon { const char* t; uint8_t r, g, b; };
void signs(Texture& t, const Neon* n, int rows) {  // rotulos: letra luminosa con halo sobre caja oscura
  makeG(t, 256, 256, [=](float u, float v, int, int) {
    const int r = (int)(v * rows);
    const float y = (v * rows - r) * 256 / rows, x = u * 256;
    const Neon& q = n[r];
    const float L = textLen(q.t) * 6 - 1, k = L > 62 ? 2 : L > 40 ? 3 : 4, kk = fminf(k, 256 / rows > 20 ? k : 1.5f), x0 = 128 - L * kk / 2, y0 = 256.f / rows / 2 - 3.5f * kk;
    const C ink_{(float)q.r, (float)q.g, (float)q.b};
    float near = 0;
    if (ink(q.t, x, y, x0, y0, kk)) return Px{mixc(ink_, {255, 255, 255}, .45f)};
    for (int d = 1; d <= 3; ++d) for (int i = 0; i < 8; ++i) if (ink(q.t, x + cosf(i * .785f) * d, y + sinf(i * .785f) * d, x0, y0, kk)) near = fmaxf(near, .75f - .2f * d);
    C c = mixc({12, 10, 22}, ink_, near);
    if (y < 1.2f || y > 256.f / rows - 1.4f || x < 2 || x > 254) c = ink_ * .8f;
    return Px{c};
  });
}
}  // namespace
void buildNeonTextures(Texture t[T_COUNT]) {
  buildTextures(t);
  // ---- Suelo ------------------------------------------------------------------------------------
  auto tar = [](float u, float v, int x, int y, uint32_t s) { return 50 + 13 * (h01(x, y, K + s) - .5f) * 2 + 20 * (fbm(u, v, 4, K + s + 1) - .5f); };
  make(t[T_ROAD2], 128, 128, [=](float u, float v, int x, int y) {  // calle: 10 m a lo ancho, 10 m a lo largo
    float g = tar(u, v, x, y, 1);
    for (float w : {.22f, .42f, .58f, .78f}) g -= 7 * smooth(.05f, 0, fabsf(u - w));  // rodadas
    C c = gray(g, 4);
    if (fabsf(u - .5f) < .011f && fmodf(v * 2, 1.f) < .55f) c = {188, 206, 214};
    if (line(u, .04f, .008f) || line(u, .96f, .008f)) c = mixc(c, {90, 190, 205}, .75f);
    if (fbm(u + .3f, v, 3, K + 3) > .66f) c = mixc(c, {34, 38, 54}, .5f);              // parches
    return c;
  });
  make(t[T_ROAD], 128, 128, [=](float u, float v, int x, int y) {   // avenida: 15 m, dos carriles por sentido
    float g = tar(u, v, x, y, 5);
    const float l = fmodf(u * 4, 1.f);
    g -= 7 * smooth(.16f, 0, fminf(fabsf(l - .28f), fabsf(l - .72f)));
    C c = gray(g, 4);
    if (line(u, .487f, .006f) || line(u, .513f, .006f)) c = {236, 176, 60};
    if ((line(u, .25f, .008f) || line(u, .75f, .008f)) && fmodf(v * 3, 1.f) < .5f) c = {196, 210, 220};
    if (line(u, .022f, .007f) || line(u, .978f, .007f)) c = {86, 200, 215};
    return c;
  });
  make(t[T_ASPHALT], 64, 64, [=](float u, float v, int x, int y) { return gray(tar(u, v, x, y, 9), 4); });
  make(t[T_CROSS], 64, 32, [=](float u, float v, int x, int y) { C c = gray(tar(u, v, x, y, 11), 4); const float f = fmodf(u * 4, 1.f); return f > .25f && f < .75f && v > .1f && v < .9f ? mixc(c, {206, 216, 226}, .82f - .25f * h01(x, y, K + 12)) : c; });
  make(t[T_ROADR], 64, 64, [=](float u, float v, int x, int y) { C c = gray(tar(u, v, x, y, 13) + 6, 1); if (line(u, .5f, .012f) && fmodf(v * 2, 1.f) < .5f) c = {214, 170, 70}; if (line(u, .06f, .014f) || line(u, .94f, .014f)) c = {180, 186, 190}; return c; });
  make(t[T_SIDEWALK], 64, 64, [](float u, float v, int x, int y) {
    float g = 92 + 9 * (h01((int)(u * 4), (int)(v * 4), K + 20) - .5f) + 7 * (h01(x, y, K + 21) - .5f) + 14 * (fbm(u, v, 4, K + 22) - .5f);
    if (edge(u, 4) < .035f || edge(v, 4) < .035f) g -= 30;
    return gray(g, 6);
  });
  make(t[T_PAVING], 128, 128, [](float u, float v, int x, int y) {  // plaza: losas grandes con junta luminosa
    const int i = (int)(u * 6), j = (int)(v * 6 + (i & 1) * .5f);
    float g = 78 + 16 * (h01(i, j, K + 25) - .5f) + 6 * (h01(x, y, K + 26) - .5f);
    const float e = fminf(edge(u, 6), edge(v + (i & 1) / 12.f, 6));
    C c = gray(g, 9);
    if (e < .04f) c = gray(46, 8);
    if ((line(u, .5f, .012f) || line(v, .5f, .012f))) c = {70, 170, 200};
    return c;
  });
  make(t[T_GRASS], 64, 64, [](float u, float v, int x, int y) { const float n = .55f * h01(x, y, K + 30) + .6f * fbm(u, v, 5, K + 31); return mixc({16, 34, 30}, {44, 84, 58}, n); });
  make(t[T_DIRT], 64, 64, [](float u, float v, int x, int y) { float g = 66 + 26 * (fbm(u, v, 4, K + 35) - .5f) + 9 * (h01(x, y, K + 36) - .5f); if (edge(u, 2) < .012f || edge(v, 2) < .012f) g -= 22; if (fbm(u, v + .4f, 3, K + 37) > .64f) g -= 16; return C{g + 5, g, g + 6}; });
  make(t[T_CONCRETE], 64, 64, [](float u, float v, int x, int y) { float g = 104 + 24 * (fbm(u, v, 4, K + 40) - .5f) + 7 * (h01(x, y, K + 41) - .5f); if (edge(u, 2) < .014f || edge(v, 2) < .014f) g -= 24; g -= 18 * smooth(.55f, .8f, noise(u * 7, v * 2, 7, K + 42)); return gray(g, 4); });
  make(t[T_WATER], 64, 64, [](float u, float v, int, int) {
    const float n = .6f * noise(u * 6, v * 10, 10, K + 45) + .4f * noise(u * 12, v * 20, 20, K + 46);
    C c = mixc({6, 14, 34}, {24, 52, 92}, n);
    if (n > .74f) c = mixc(c, {190, 80, 200}, .55f);
    else if (n > .66f) c = mixc(c, {60, 180, 210}, .5f);
    return c;
  });
  make(t[T_FIELD], 128, 128, [](float u, float v, int x, int y) { const float n = fbm(u, v, 5, K + 50), m = h01(x, y, K + 51); C c = mixc({24, 40, 38}, {58, 78, 60}, .6f * n + .3f * m); return n > .60f ? mixc(c, {92, 88, 98}, smooth(.60f, .7f, n)) : c; });
  // ---- Fachadas: 4 modulos x 4 plantas ----------------------------------------------------------
  makeG(t[T_WINA], 128, 128, [](float u, float v, int x, int y) {
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - cx, b = v * 4 - cy;
    Px w{gray(150 + 18 * (fbm(u, v, 5, K + 60) - .5f) + 6 * (h01(x, y, K + 61) - .5f) - 30 * smooth(.6f, .9f, noise(u * 9, v * 2, 9, K + 62)), 5)};
    const bool wide = hash2(cx, cy, K + 63) & 1;
    const float x0 = wide ? .14f : .26f, x1 = wide ? .86f : .74f;
    if (a > x0 && a < x1 && b > .20f && b < .74f) { w = window((a - x0) / (x1 - x0), (b - .2f) / .54f, (uint32_t)(cx + cy * 4 + 11), .42f); if (fabsf(a - .5f) < .025f) w = {gray(70, 5)}; }
    else if (b > .74f && b < .79f && a > x0 - .05f && a < x1 + .05f) w = {gray(196, 5)};                  // alfeizar
    else if (!wide && a > .78f && a < .97f && b > .55f && b < .76f) w = {gray(edge(b, 24) < .25f ? 90.f : 170.f, 3)};  // aire acondicionado
    if (b > .955f) w = {gray(98, 6)};
    return w;
  });
  makeG(t[T_WINB], 128, 128, [](float u, float v, int, int) {
    const int cx = (int)(u * 8), cy = (int)(v * 4);
    const float a = u * 8 - cx, b = v * 4 - cy;
    Px p = window(a, b, (uint32_t)(cx / 2 * 13 + cy * 5 + 301), .38f);
    if (!p.glow) p.c = mixc({44, 74, 112}, {16, 22, 46}, .25f + .7f * noise(u * 3 + v * 2, v * 3, 5, K + 70));
    if (b > .86f) p = {{26, 32, 48}};
    if (a < .08f) p = {{96, 116, 142}};
    return p;
  });
  makeG(t[T_WINC], 128, 128, [](float u, float v, int x, int y) {
    const int cx = (int)(u * 6), cy = (int)(v * 4);
    const float a = u * 6 - cx, b = v * 4 - cy;
    if (b < .30f || b > .84f) return Px{gray(128 + 10 * (h01(x, y, K + 80) - .5f) + 20 * (noise(u * 8, v * 8, 8, K + 81) - .5f) - (b > .84f && b < .88f ? 60 : 0), 7)};
    Px p = window(a, (b - .3f) / .54f, (uint32_t)(cx / 2 * 7 + cy * 17 + 611), .5f);
    if (a < .06f) p = {gray(60, 8)};
    return p;
  });
  makeG(t[T_FACADE_A], 128, 128, [](float u, float v, int x, int y) {  // bloque viejo: ladrillo, tuberias, balcones y cables
    const int cx = (int)(u * 4), cy = (int)(v * 4), row = (int)(v * 48);
    const float a = u * 4 - cx, b = v * 4 - cy;
    float g = .82f + .3f * (h01((int)(u * 24 + (row & 1) * .5f), row, K + 90) - .5f) - .35f * smooth(.5f, .85f, noise(u * 7, v * 3, 7, K + 91));
    Px p{C{136, 92, 88} * g};
    if (a > .2f && a < .8f && b > .16f && b < .7f) { p = window((a - .2f) / .6f, (b - .16f) / .54f, (uint32_t)(cx * 3 + cy * 29 + 907), .46f); if (fabsf(a - .5f) < .03f || fabsf(b - .4f) < .02f) p = {gray(56, 4)}; }
    if (hash2(cx, cy, K + 92) % 3 == 0 && b > .56f && b < .9f && a > .08f && a < .92f) p = {(fmodf(a * 14, 1.f) < .4f || b < .60f) ? gray(118, 8) : p.c * .5f};  // balcon
    if (a > .945f) p = {gray(84 + 40 * (h01(x, 1, 3) - .5f), 5)};  // bajante
    if (fabsf(b - .10f - .05f * sinf(u * 6.28f)) < .012f) p = {gray(24, 3)};
    return p;
  });
  makeG(t[T_FACADE_B], 128, 128, [](float u, float v, int, int) {  // barras de luz verticales entre paneles oscuros
    const float a = fmodf(u * 4, 1.f), b = fmodf(v * 4, 1.f);
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    Px p{gray(40 + 14 * noise(u * 6, v * 6, 6, K + 95), 10)};
    if (a > .1f && a < .8f && b > .12f && b < .86f) p = window(a, b, (uint32_t)(cx * 5 + cy * 23 + 1201), .26f);
    if (a > .88f && a < .97f) { p.c = {230, 240, 255}; p.glow = (uint8_t)(cx & 1 ? 4 : 3); }
    if (b > .95f) p = {gray(26, 8)};
    return p;
  });
  makeG(t[T_SIDING], 128, 128, [](float u, float v, int x, int y) {  // chapa industrial con pilotos
    float g = 104 + 26 * (fabsf(fmodf(u * 24, 1.f) - .5f) - .25f) + 6 * (h01(x, y, K + 100) - .5f) - 26 * smooth(.5f, .9f, noise(u * 9, v * 2, 9, K + 101));
    if (edge(v, 2) < .02f) g -= 40;
    Px p{C{g * .92f, g, g * 1.08f}};
    const int cx = (int)(u * 8), cy = (int)(v * 8);
    const float a = u * 8 - cx, b = v * 8 - cy;
    if (hash2(cx, cy, K + 102) % 9 == 0 && a > .3f && a < .7f && b > .38f && b < .6f) p = {{240, 240, 240}, (uint8_t)(1 + hash2(cx, cy, K + 103) % 4)};
    if (hash2(cx, cy, K + 104) % 13 == 0 && a > .1f && a < .9f && b > .1f && b < .9f) p = {gray(edge(b, 7) < .2f ? 40.f : 84.f, 4)};  // rejilla
    return p;
  });
  makeG(t[T_BRICK], 128, 128, [](float u, float v, int x, int y) {  // villa: piedra clara y ventanal de suelo a techo
    const int cx = (int)(u * 2), cy = (int)(v * 2);
    const float a = u * 2 - cx, b = v * 2 - cy;
    float g = 196 + 12 * (h01((int)(u * 8), (int)(v * 12), K + 110) - .5f) + 6 * (h01(x, y, K + 111) - .5f);
    if (edge(v, 12) < .04f) g -= 22;
    Px p{gray(g, 3)};
    if (a > .16f && a < .84f && b > .14f && b < .92f) { p = window((a - .16f) / .68f, b, (uint32_t)(cx + cy * 3 + 1507), .8f); if (p.glow > 2) p.glow = 1; if (fmodf((a - .16f) * 4.4f, 1.f) < .05f) p = {gray(50, 4)}; }
    return p;
  });
  // ---- Comercios, rotulos y pantallas -----------------------------------------------------------------
  makeG(t[T_SHOPS], 256, 128, [](float u, float v, int, int) {
    const int cx = (int)(u * 4), cy = (int)(v * 2), k = cy * 4 + cx;
    const float a = u * 4 - cx, b = v * 2 - cy;
    static const C A[8] = {{255, 70, 170}, {60, 220, 250}, {255, 190, 70}, {150, 90, 255}, {80, 250, 170}, {255, 90, 80}, {90, 140, 255}, {240, 240, 255}};
    if (b < .05f || b > .94f || a < .025f || a > .975f) return Px{gray(30, 6)};
    if (b < .22f) return Px{mixc(A[k], {255, 255, 255}, fmodf(a * 9 + (int)(b * 20), 2.f) < 1 ? .5f : .05f) * (b < .08f || b > .19f ? .5f : 1.f)};
    C c = mixc(A[(k + 3) % 8] * .55f, {20, 16, 34}, smooth(.2f, 1, b));
    const float f = fmodf(a * 6, 1.f);
    if (k % 4 == 0 && b > .42f && b < .9f && fabsf(f - .5f) < (b < .52f ? .13f : .28f)) c = A[(int)(a * 6) % 8] * .8f;                     // maniquies
    if (k % 4 == 1 && fmodf((b - .25f) * 7, 1.f) > .3f && h01((int)(a * 20), (int)((b - .25f) * 7), 5) > .35f) c = A[hash2((int)(a * 20), (int)((b - .25f) * 7), 9) % 8] * .75f;  // estantes
    if (k % 4 == 2 && b > .66f && b < .74f) c = {190, 120, 80};                                                                          // barra
    if (k % 4 == 2 && b > .3f && b < .42f && fabsf(f - .5f) < .16f) c = {255, 220, 150};
    if (k % 4 == 3) { const float r = hypotf(a - .5f, (b - .58f) * 1.1f); if (r < .26f && r > .19f) c = A[k % 8]; if (r < .1f) c = {255, 255, 255}; }
    if (fabsf(a - .5f) < .012f) c = gray(36, 6);
    return Px{c};
  });
  static const Neon N0[16] = {{"RAMEN KURO", 255, 90, 80}, {"NEON BAR", 255, 60, 190}, {"ARMERÍA 09", 255, 170, 50}, {"CLÍNICA VITA", 70, 255, 170}, {"HOTEL VANTA", 180, 90, 255}, {"24 H", 60, 220, 255}, {"SINAPSIS", 60, 220, 255}, {"KARAOKE", 255, 80, 200},
                             {"CASINO SOL", 255, 210, 70}, {"DRON XPRESS", 90, 150, 255}, {"CHROME", 230, 240, 255}, {"NOODLES", 255, 120, 60}, {"GARAJE", 255, 200, 60}, {"SUEÑOS", 200, 110, 255}, {"AXON", 80, 255, 230}, {"DATA CORE", 90, 170, 255}};
  static const Neon N1[16] = {{"ARCADE", 120, 255, 120}, {"VIDA+", 255, 90, 130}, {"TAXI AÉREO", 255, 210, 60}, {"BIO-LAB", 100, 255, 190}, {"KAIDO", 255, 70, 70}, {"CLUB UMBRA", 210, 80, 255}, {"ORO NEGRO", 255, 190, 60}, {"NEXO", 60, 200, 255},
                             {"MERCADO", 255, 140, 70}, {"IMPLANTES", 70, 240, 255}, {"TATUAJES", 255, 80, 160}, {"LUNA PARK", 180, 170, 255}, {"SEGURIDAD", 120, 180, 255}, {"ALMACÉN", 240, 200, 120}, {"REQUIEM", 255, 50, 160}, {"PELIGRO", 255, 60, 50}};
  signs(t[T_SIGN0], N0, 16);
  signs(t[T_SIGN1], N1, 16);
  makeG(t[T_POSTER], 256, 128, [](float u, float v, int, int y) {  // pantallas: 4 x 2 anuncios de marcas inventadas
    const int cx = (int)(u * 4), cy = (int)(v * 2), k = cy * 4 + cx;
    const float a = u * 4 - cx, b = v * 2 - cy, r = hypotf(a - .5f, (b - .42f));
    static const C A[8] = {{255, 60, 170}, {40, 210, 250}, {255, 170, 50}, {150, 80, 255}, {60, 240, 170}, {255, 80, 70}, {80, 130, 255}, {250, 230, 120}};
    static const char* const W[8] = {"KURO", "AXON", "SOL", "VANTA", "VIDA", "RUN", "NEXO", "ORO"};
    C c = mixc(A[k] * .35f, A[(k + 3) % 8] * .30f, b);
    if (k == 0 && r < .3f) c = r > .24f ? A[1] : mixc(A[0], {255, 230, 240}, 1 - r * 3);                                  // sol
    if (k == 1) for (int i = 0; i < 4; ++i) if (fabsf(b - .2f - i * .13f - .05f * sinf(a * 9 + i)) < .018f) c = A[(k + i) % 8];  // ondas
    if (k == 2 && fabsf(a - .5f) < .05f + .22f * (b - .12f) && b > .12f && b < .66f) c = mixc(A[2], {255, 255, 220}, b);
    if (k == 3 && r < .3f && fmodf(atan2f(b - .42f, a - .5f) * 1.6f + 6, 1.f) < .5f) c = A[3];
    if (k == 4 && ((fabsf(a - .5f) < .07f && fabsf(b - .4f) < .24f) || (fabsf(b - .4f) < .07f && fabsf(a - .5f) < .24f))) c = {220, 255, 240};
    if (k == 5 && fabsf((a - .5f) + (b - .4f) * .6f) < .05f && r < .3f) c = {255, 240, 90};
    if (k == 6) { const float q = fmaxf(fabsf(a - .5f), fabsf(b - .4f)); if (fmodf(q * 14, 1.f) < .45f && q < .3f) c = A[1]; }
    if (k == 7 && r < .28f) c = mixc(A[7], {255, 120, 40}, fmodf(r * 12, 1.f));
    if (ink(W[k], a * 64, b * 64, 32 - (float)textLen(W[k]) * 6 + 1, 47, 2)) c = {255, 255, 255};
    if (y & 1) c = c * .78f;
    return Px{c};
  });
  makeG(t[T_LEAF], 64, 64, [](float u, float v, int x, int y) {  // copa redonda y deshilachada
    const float a = u - .5f, b = (v - .48f) * 1.05f, r = hypotf(a, b) * 2, n = fbm(u, v, 6, K + 200), h = h01(x / 2, y / 2, K + 201);
    const bool in = r + (n - .5f) * .9f < .86f && !(h > .82f && r > .35f);
    return Px{mixc({26, 66, 58}, {120, 210, 160}, clampf(.25f + .7f * h - .5f * b + .2f * (n - .5f), 0, 1)), 0, (uint8_t)!in};
  });
  makeG(t[T_SAND], 32, 64, [](float u, float v, int x, int y) {  // hoja de palmera: nervio y foliolos
    const float a = fabsf(u - .5f), w = .46f * (1 - .35f * v);
    const bool in = a < .05f || (a < w && fmodf(v * 11 + a * 5, 1.f) < .62f);
    return Px{mixc({24, 70, 60}, {110, 200, 150}, clampf(.3f + .6f * h01(x, y, K + 205) - .4f * a, 0, 1)), 0, (uint8_t)!in};
  });
  // ---- Otros ------------------------------------------------------------------------------------------------
  make(t[T_ROOF], 64, 64, [](float u, float v, int x, int y) { float g = 60 + 12 * (h01(x, y, K + 130) - .5f) + 20 * (fbm(u, v, 4, K + 131) - .5f); if (edge(u, 3) < .02f || edge(v, 3) < .02f) g += 18; return gray(g, 5); });
  make(t[T_METAL], 64, 64, [](float u, float v, int x, int y) { float g = 190 + 60 * (fabsf(fmodf(u * 10, 1.f) - .5f) - .25f) + 8 * (h01(x, y, K + 140) - .5f) - 40 * smooth(.55f, .9f, noise(u * 8, v * 3, 8, K + 141)); if (v < .04f || v > .96f) g *= .7f; return gray(g, 2); });
  make(t[T_TILES], 64, 64, [](float u, float v, int x, int y) { float g = 150 + 10 * (h01(x, y, K + 145) - .5f); if (u < .08f || u > .92f || v < .08f || v > .92f) g = 96; if (fabsf(u - v) < .03f || fabsf(u + v - 1) < .03f) g = 112; if (hypotf(u - .5f, v - .5f) < .16f) g = 210; return gray(g, 4); });
  makeG(t[T_FENCE], 64, 64, [](float u, float v, int, int) { const bool bar = edge(u, 8) < .10f || edge(v, 8) < .10f; return Px{gray(120, 8), 0, (uint8_t)!bar}; });
  make(t[T_FLOOR], 64, 64, [](float u, float v, int x, int y) { const bool d = ((int)(u * 4) + (int)(v * 4)) & 1; float g = (d ? 92 : 122) + 6 * (h01(x, y, K + 150) - .5f); if (edge(u, 4) < .03f || edge(v, 4) < .03f) g *= .7f; return gray(g, 7); });
  make(t[T_DOOR], 32, 64, [](float u, float v, int, int) { if (u < .07f || u > .93f || v < .035f) return C{60, 210, 230}; float g = 58 + 10 * v; if (fabsf(u - .5f) < .02f) g = 20; if (v > .42f && v < .5f && fabsf(u - .5f) > .06f && fabsf(u - .5f) < .3f) return C{255, 90, 170}; return gray(g, 8); });
  // Atlas de efectos: 8 celdas de 32 x 32. Blanco y gris: el color lo pone la paleta
  makeG(t[T_PALM_FX], 256, 32, [](float u, float v, int x, int y) {
    const int k = (int)(u * 8);
    const float a = u * 8 - k - .5f, b = v - .5f, r = hypotf(a, b) * 2, n = fbm(u * 2, v * .5f + .1f * k, 8, K + 160 + (uint32_t)k), w = atan2f(b, a);
    float g = 0;
    bool in = false;
    switch (k) {
      case 0: in = h01(x, y, K + 171) > .34f + .72f * r * r - .35f * n, g = 190 - 90 * r + 60 * n; break;                                               // humo
      case 1: { const float q = fabsf(a) * 2.4f + n * .55f - (b + .5f) * .9f; in = q < .32f && b < .5f, g = 255 - 260 * fmaxf(q, 0); break; }  // llama
      case 2: in = fabsf(a * b) < .006f && r < .95f, g = 255 * (1 - r * .7f); break;                                     // chispa
      case 3: in = r < .35f + .6f * powf(fabsf(cosf(w * 2.5f)), 5), g = 255 - 90 * r; break;                             // fogonazo
      case 4: in = r + n * .35f < 1.0f, g = 255 - 150 * r + 50 * n; break;                                               // explosion
      case 5: in = r < 1, g = 255 * (1 - r) * (1 - r); break;                                                            // halo
      case 6: in = r + n * .7f < .95f && h01(x, y, K + 170) > .22f + r * .4f, g = 150 + 60 * n; break;                           // polvo
      default: in = r > .72f && r < .95f, g = 230; break;                                                                // anillo
    }
    return Px{gray(clampf(g, 0, 255)), 0, (uint8_t)!in};
  });
  // Lo que no se usa ocupa lo minimo
  for (int i : {T_WINDOWS, T_CURTAIN, T_SHOP, T_SIGN, T_PLASTER, T_RING, T_PARKING, T_COURT, T_PATH, T_FOREST, T_HEDGE}) make(t[i], 8, 8, [](float, float, int, int) { return C{200, 200, 200}; });
}
}  // namespace gp4
