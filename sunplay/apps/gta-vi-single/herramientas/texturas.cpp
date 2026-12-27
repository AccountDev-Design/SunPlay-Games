// Texturas propias de GTA VI The Single Edition, pintadas por codigo a 128 y 256 puntos. Parten de las del motor y
// cambian las que se ven a diario: calles, fachadas de estuco, vidrio, casas, naves, rotulos. Ninguna sale de otro juego.
#include "texturas.h"
#include <cstring>
#include "../../../../core/src/tex_util.h"
#include "gp4/hud.h"
namespace gp4 {
namespace {
constexpr uint32_t K = 4200;
C gray(float g, float w = 0) { return {g + w, g, g - w}; }
float edge(float a, float n) { const float f = fmodf(a * n, 1.f); return fminf(f, 1 - f); }
bool line(float a, float at, float w) { return fabsf(a - at) < w; }
C asphalt(float u, float v, int x, int y, uint32_t s) {
  float g = 84 + (h01(x, y, s) - .5f) * 15 + 26 * (fbm(u, v, 4, s + 1) - .5f);
  if (noise(u * 9 + .7f * noise(u * 9, v * 9, 9, s + 5), v * 9, 9, s + 6) > .93f) g *= .8f;
  if (fabsf(noise(u * 7, v * 7, 7, s + 8) - .5f) < .008f) g *= .72f;   // grietas
  return {g, g, g + 3};
}
// Ventana: cielo reflejado, cortinas, persianas; de noche, cuatro tonos de luz
Px pane(float a, float b, uint32_t s, float lit = .78f) {
  Px p;
  const float ref = noise(a * 2.5f + b * 1.5f, b * 2.5f, 8, s);
  C c = mixc(mixc({168, 200, 220}, {58, 88, 112}, clampf(b * 1.15f, 0, 1)), {30, 42, 54}, .12f + .5f * ref);
  const uint32_t h = hash2((int)s, 3, K);
  const int k = (int)(h % 6);
  if (k == 0 && (a < .24f || a > .76f)) c = C{216, 206, 186} * (.82f + .18f * sinf(a * 62));
  if (k == 1 && b < .55f) c = C{212, 210, 200} * (((int)(b * 34) & 1) ? .78f : .96f);
  if (k == 2) c = mixc(c, {230, 200, 140}, .25f * smooth(0, 1, b));
  if (k == 3 && a > .5f) c = C{196, 176, 148} * (.84f + .16f * sinf(a * 50));
  if (a + b * .6f > .62f && a + b * .6f < .74f) c = mixc(c, {232, 242, 248}, .28f);   // brillo en diagonal
  p.c = c;
  if ((h >> 8 & 1023) / 1023.f < lit) p.glow = (uint8_t)(1 + (h >> 18) % 4);
  return p;
}
Px framed(float a, float b, uint32_t s, float m, C frame, int bars) {   // a, b: 0..1 en el hueco
  if (a < m || a > 1 - m || b < m || b > 1 - m) return Px{frame, 0, 0};
  const float x = (a - m) / (1 - 2 * m), y = (b - m) / (1 - 2 * m);
  if (bars & 1 && fabsf(x - .5f) < .035f) return Px{frame, 0, 0};
  if (bars & 2 && fabsf(y - .42f) < .03f) return Px{frame, 0, 0};
  return pane(x, y, s);
}
C stucco(float u, float v, int x, int y, uint32_t s, float base = 226) {   // casi blanco: el tono lo pone la paleta
  float g = base + 9 * (h01(x, y, s) - .5f) + 16 * (fbm(u, v, 5, s + 1) - .5f);
  return {g, g, g - 1};
}
void signs(Texture& t, const std::vector<std::string>& names, int from, int seed) {
  static const uint16_t P[14][2] = {{rgb(26, 92, 140), rgb(244, 250, 255)}, {rgb(224, 66, 110), rgb(255, 240, 246)}, {rgb(24, 128, 112), rgb(246, 250, 236)}, {rgb(240, 160, 50), rgb(54, 34, 22)}, {rgb(44, 34, 78), rgb(255, 128, 206)}, {rgb(244, 244, 240), rgb(200, 44, 52)},
                                    {rgb(30, 34, 48), rgb(110, 236, 240)}, {rgb(250, 214, 86), rgb(40, 38, 40)}, {rgb(188, 44, 48), rgb(255, 246, 230)}, {rgb(240, 236, 224), rgb(28, 96, 120)}, {rgb(84, 52, 38), rgb(250, 222, 176)}, {rgb(60, 116, 66), rgb(252, 244, 214)}, {rgb(20, 58, 96), rgb(250, 210, 110)}, {rgb(250, 180, 196), rgb(120, 34, 74)}};
  std::vector<uint16_t> px(256 * 256);
  for (int i = 0; i < 16; ++i) {
    const std::string nm = (size_t)(from + i) < names.size() ? names[(size_t)(from + i)] : "";
    const int k = (int)(hash2(i + from, seed, K + 40) % 14);
    const Hud h{px.data() + i * 16 * 256, 256, 16};
    h.fill(0, 0, 256, 16, P[k][0]), h.fill(0, 0, 256, 1, P[k][1]), h.fill(0, 15, 256, 1, P[k][1]);
    const int len = textLen(nm.c_str()) * 6 - 1;
    const char* s = nm.c_str();
    uint16_t g[5];
    const float sx = fminf(3.f, 244.f / (float)(len > 0 ? len : 1));
    float x0 = 128 - (float)len * sx / 2;
    while (const uint32_t cp = utf8Next(s)) {
      if (cp != ' ') {
        glyph(cp, g);
        for (int a = 0; a < 5; ++a)
          for (int j = 0; j < 10; ++j)
            if (g[a] >> j & 1) {
              const int xa = (int)(x0 + (float)a * sx + .5f), xb = (int)(x0 + (float)(a + 1) * sx + .5f), y0 = 3 + (j - 2) * 14 / 10 + (j < 2 ? 1 : 0);
              h.fill(xa, j < 2 ? 1 + j : y0, xb - xa > 0 ? xb - xa : 1, j < 2 ? 1 : 2, P[k][1]);
            }
      }
      x0 += 6 * sx;
    }
  }
  makeG(t, 256, 256, [&](float, float, int x, int y) {
    const uint16_t c = px[(size_t)y * 256 + (size_t)x];
    return Px{{(float)((c >> 11) << 3), (float)((c >> 5 & 63) << 2), (float)((c & 31) << 3)}, 0, 0};
  });
}
}  // namespace

void buildViTextures(Texture t[T_COUNT], const std::vector<std::string>& poi) {
  buildTextures(t);
  // ---- Calzadas ----------------------------------------------------------------------------------------
  make(t[T_ROAD2], 128, 128, [](float u, float v, int x, int y) {   // calle: 10 m de ancho por 10 de largo
    C c = asphalt(u, v, x, y, K + 1);
    for (float w : {.24f, .43f, .57f, .76f}) c = c * (1 - .07f * smooth(.05f, 0, fabsf(u - w)));   // rodadas
    const float w = .76f + .24f * h01(x, y, K + 2);
    if (line(u, .5f, .010f) && fmodf(v * 2, 1.f) < .55f) c = C{226, 184, 66} * w;
    if (u < .02f || u > .98f) c = c * .82f;                                                       // junto al bordillo
    if (fbm(u + .3f, v, 3, K + 3) > .68f) c = c * .86f;
    return c;
  });
  make(t[T_ROAD], 256, 256, [](float u, float v, int x, int y) {    // avenida: 15 m, dos carriles por sentido, 16 m de largo
    C c = asphalt(u, v, x, y, K + 5);
    const float l = fmodf(u * 4, 1.f), w = .78f + .22f * h01(x, y, K + 6);
    c = c * (1 - .08f * smooth(.14f, 0, fminf(fabsf(l - .28f), fabsf(l - .72f))));
    if (line(u, .4885f, .0045f) || line(u, .5115f, .0045f)) c = C{230, 186, 62} * w;
    if ((line(u, .25f, .0055f) || line(u, .75f, .0055f)) && fmodf(v * 2, 1.f) < .38f) c = C{226, 226, 220} * w;
    if (line(u, .016f, .0045f) || line(u, .984f, .0045f)) c = C{214, 214, 206} * w;
    return c;
  });
  make(t[T_RING], 256, 256, [](float u, float v, int x, int y) {    // autopista: 17,2 m, mediana al centro y arcenes
    C c = asphalt(u, v, x, y, K + 9) * 1.1f;
    const float w = .8f + .2f * h01(x, y, K + 10), a = fabsf(u - .5f) * 17.2f;
    if (a < .42f) c = gray(182 + 14 * h01(x, y, K + 11) - (edge(v, 4) < .03f ? 40 : 0));
    else if (a > .74f && a < .90f) c = C{230, 186, 62} * w;
    else if (fabsf(a - 4.35f) < .075f && fmodf(v * 2, 1.f) < .32f) c = C{232, 232, 226} * w;
    else if (a > 7.75f && a < 7.92f) c = C{232, 232, 226} * w;
    else if (edge(v, 4) < .010f) c = c * .74f;                                                     // juntas de losa
    return c;
  });
  make(t[T_CROSS], 128, 32, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K + 13);
    const float w = .78f + .22f * h01(x, y, K + 14);
    if (v > .08f && v < .72f && fmodf(u * 12 + .25f, 1.f) < .54f) c = C{230, 230, 224} * w;
    if (v > .84f && v < .95f) c = C{230, 230, 224} * w;
    return c;
  });
  make(t[T_FIELD], 128, 128, [](float u, float v, int x, int y) {   // pista del aeropuerto: 46 m por 60
    C c = asphalt(u, v, x, y, K + 17) * .92f;
    const float w = .82f + .18f * h01(x, y, K + 18);
    if (line(u, .5f, .010f) && fmodf(v + .1f, 1.f) < .55f) c = C{236, 236, 232} * w;
    if (line(u, .04f, .009f) || line(u, .96f, .009f)) c = C{236, 236, 232} * w;
    if (fabsf(fabsf(u - .5f) - .10f) < .03f && v > .3f && v < .9f) c = c * .72f;                     // goma
    return c;
  });
  make(t[T_SIDEWALK], 128, 128, [](float u, float v, int x, int y) {
    float g = 188 + 12 * (h01((int)(u * 3), (int)(v * 3), K + 21) - .5f) + 9 * (h01(x, y, K + 22) - .5f) + 18 * (fbm(u, v, 4, K + 23) - .5f);
    if (edge(u, 3) < .025f || edge(v, 3) < .025f) g *= .76f;
    if (noise(u * 11, v * 11, 11, K + 24) > .9f) g *= .92f;                                         // chicles y manchas
    return gray(g, 5);
  });
  make(t[T_PAVING], 128, 128, [](float u, float v, int x, int y) {  // plazas: baldosa coral y crema
    const int i = (int)(u * 6), j = (int)(v * 6);
    C c = (i + j) & 1 ? C{208, 186, 164} : C{222, 206, 186};
    c = c * (.93f + .12f * h01(i, j, K + 27) + .05f * (h01(x, y, K + 28) - .5f));
    return edge(u, 6) < .03f || edge(v, 6) < .03f ? c * .8f : c;
  });
  make(t[T_GRASS], 128, 128, [](float u, float v, int x, int y) {
    const float f = fbm(u, v, 5, K + 31), n = h01(x, y, K + 32);
    C c = mixc({66, 104, 48}, {116, 146, 74}, .6f * f + .4f * n);
    if (h01(x, y, K + 33) > .994f) c = mixc(c, {204, 200, 132}, .7f);
    if (fbm(u + .3f, v + .6f, 3, K + 34) > .66f) c = mixc(c, {150, 148, 84}, .35f);
    return c * (.92f + .14f * n);
  });
  make(t[T_FOREST], 128, 128, [](float u, float v, int x, int y) {   // suelo del bosque
    const float f = fbm(u, v, 4, K + 35), n = h01(x / 2, y, K + 36);
    C c = mixc({52, 78, 36}, {104, 108, 58}, f);
    if (n > .8f) c = mixc(c, {128, 98, 58}, .55f);
    if (noise(u * 10, v * 10, 10, K + 37) > .74f) c = mixc(c, {74, 118, 48}, .7f);                   // helechos
    return c * (.78f + .4f * h01(x, y, K + 38));
  });
  make(t[T_DIRT], 128, 128, [](float u, float v, int x, int y) {     // patios: tierra clara, hierba rala
    C c = mixc({176, 154, 118}, {206, 186, 148}, fbm(u, v, 4, K + 41));
    if (fbm(u + .4f, v + .2f, 5, K + 42) > .58f) c = mixc(c, {122, 142, 76}, .75f);
    return c * (.9f + .2f * h01(x, y, K + 43));
  });
  make(t[T_WATER], 128, 128, [](float u, float v, int, int) {
    const float a = fbm(u + .08f * sinf(v * 4 * PI), v, 4, K + 45), b = fbm(u, v + .1f * a, 9, K + 46);
    C c = mixc({18, 96, 124}, {62, 164, 176}, a * .7f + b * .3f);
    if (noise(u * 10 + a * 2, v * 20 + a, 20, K + 47) > .82f) c = mixc(c, {190, 232, 234}, .6f);
    return c;
  });
  // ---- Fachadas: cuatro modulos por cuatro plantas ---------------------------------------------------------
  makeG(t[T_FACADE_A], 256, 256, [](float u, float v, int x, int y) {   // art deco: franjas, viseras y ventana redonda
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    Px p{stucco(u, v, x, y, K + 51), 0, 0};
    if (b > .90f && b < .965f) p.c = p.c * 1.10f;                                                     // imposta
    if (b >= .965f || (b > .115f && b < .14f && fabsf(a - .5f) < .44f)) p.c = p.c * .70f;
    if (b > .06f && b < .115f && fabsf(a - .5f) < .44f) p.c = {252, 252, 248};                         // visera
    if (b >= .14f && b < .24f && fabsf(a - .5f) < .44f) p.c = p.c * .82f;                               // su sombra
    if (cx == 1 && (cy & 1)) {
      const float r = sqrtf((a - .5f) * (a - .5f) + (b - .5f) * (b - .5f));
      if (r < .27f) p = r > .225f ? Px{{250, 250, 246}, 0, 0} : pane(.5f + (a - .5f) * 2.2f, .5f + (b - .5f) * 2.2f, (uint32_t)(61 + cy));
    } else if (fabsf(a - .5f) < .36f && b > .20f && b < .80f) p = framed((a - .14f) / .72f, (b - .20f) / .60f, (uint32_t)(70 + cx * 7 + cy * 31), .05f, {244, 244, 240}, cx & 1 ? 1 : 3);
    if (b > .80f && b < .835f && fabsf(a - .5f) < .40f) p = Px{{236, 236, 230}, 0, 0};                   // alfeizar
    return p;
  });
  makeG(t[T_WINA], 256, 256, [](float u, float v, int x, int y) {        // pisos de estuco: ventanas, contraventanas y aparatos de aire
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    Px p{stucco(u, v, x, y, K + 81), 0, 0};
    p.c = p.c * (1 - .10f * smooth(.5f, 1.f, noise(u * 14, v * 2, 14, K + 82)));                        // chorreones
    if (b > .94f) p.c = p.c * .84f;
    const uint32_t s = (uint32_t)(90 + cx * 5 + cy * 23);
    if (cx % 2 == 0 && fabsf(a - .5f) < .24f && b > .20f && b < .76f) p = framed((a - .26f) / .48f, (b - .20f) / .56f, s, .06f, {240, 238, 230}, 2);
    else if (cx % 2 == 0 && fabsf(a - .5f) < .38f && b > .20f && b < .76f) p.c = (edge(b, 18) < .2f ? C{66, 104, 108} : C{88, 134, 136});
    if (cx % 2 == 1 && fabsf(a - .5f) < .36f && b > .22f && b < .72f) p = framed((a - .14f) / .72f, (b - .22f) / .50f, s, .05f, {240, 238, 230}, 1);
    if (cx == 3 && cy != 2 && a > .28f && a < .62f && b > .74f && b < .90f) p = Px{edge(b, 34) < .24f ? C{150, 150, 146} : C{206, 206, 200}, 0, 0};
    if (b > .76f && b < .79f && fabsf(a - .5f) < .40f && !(cx == 3 && cy != 2)) p = Px{p.c * .72f, 0, 0};
    return p;
  });
  makeG(t[T_FACADE_B], 256, 256, [](float u, float v, int x, int y) {    // torres de apartamentos: terraza corrida con barandilla de cristal
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    Px p{stucco(u, v, x, y, K + 111, 234), 0, 0};
    if (b < .10f) return p;                                                                              // canto del forjado
    if (a < .055f) return Px{p.c * .92f, 0, 0};
    const uint32_t s = (uint32_t)(130 + cx * 3 + cy * 19);
    if (b < .84f) {
      p = pane((a - .055f) / .945f, (b - .1f) / .74f, s, .7f);
      p.c = p.c * (.52f + .5f * smooth(.1f, .5f, b));                                                    // sombra de la losa
      if (line(a, .36f, .015f) || line(a, .70f, .015f)) p = Px{{206, 208, 206}, 0, 0};
      if (h01(cx, cy, K + 113) > .55f && a > .74f && b < .84f) p = Px{C{222, 214, 198} * (.55f + .4f * b), 0, 0};
    }
    if (b > .56f && b < .92f) {                                                                          // cristal de la baranda
      p.c = mixc(p.c, {150, 196, 206}, .55f), p.glow = 0;
      if (b < .585f || edge(a, 4) < .02f) p.c = {226, 230, 230};
    }
    if (b >= .92f) p = Px{C{186, 186, 182}, 0, 0};
    return p;
  });
  makeG(t[T_WINB], 256, 256, [](float u, float v, int, int) {            // muro cortina
    const int cx = (int)(u * 8), cy = (int)(v * 4);
    const float a = u * 8 - (float)cx, b = v * 4 - (float)cy;
    C c = mixc({156, 200, 222}, {52, 92, 124}, b * .6f + .4f * h01(cx, cy, K + 141));
    c = c * (.80f + .40f * noise(u * 3 + v, v * 3, 3, K + 142));
    if (fmodf(u * 2 + v * 1.4f, 1.f) < .10f) c = mixc(c, {226, 240, 248}, .30f);
    Px p{c, 0, 0};
    const uint32_t h = hash2(cx / 2, cy, K + 143);
    p.glow = (uint8_t)(h % 7 < 4 ? 1 + h / 7 % 4 : 0);
    if (h % 5 == 0 && b < .4f) p.c = mixc(c, {212, 210, 202}, .5f);
    if (b > .86f) p = Px{mixc({74, 100, 120}, c, .3f), 0, 0};
    if (a < .05f || (b > .845f && b < .87f)) p = Px{{188, 198, 204}, 0, 0};
    return p;
  });
  makeG(t[T_WINC], 256, 256, [](float u, float v, int x, int y) {        // ventana corrida con antepecho claro
    const int cx = (int)(u * 8), cy = (int)(v * 4);
    const float a = u * 8 - (float)cx, b = v * 4 - (float)cy;
    if (b < .30f || b > .84f) return Px{stucco(u, v, x, y, K + 151, b > .84f && b < .88f ? 188.f : 230.f), 0, 0};
    Px p = pane(a, (b - .30f) / .54f, (uint32_t)(160 + cx / 2 * 5 + cy * 11), .62f);
    if (a < .05f || b < .33f) p = Px{{78, 88, 96}, 0, 0};
    return p;
  });
  makeG(t[T_WINDOWS], 256, 256, [](float u, float v, int x, int y) {     // torre de aletas verticales
    const float f = fmodf(u * 8, 1.f), b = fmodf(v * 4, 1.f);
    const int cx = (int)(u * 8), cy = (int)(v * 4);
    if (f < .26f) return Px{stucco(u, v, x, y, K + 171, 238.f - 90 * smooth(.12f, .26f, f)), 0, 0};
    Px p = pane((f - .26f) / .74f, b, (uint32_t)(180 + cx * 3 + cy * 17), .6f);
    p.c = p.c * (.62f + .42f * smooth(.26f, .6f, f));
    if (b > .80f) p = Px{{96, 104, 112}, 0, 0};
    return p;
  });
  makeG(t[T_CURTAIN], 256, 256, [](float u, float v, int x, int y) {     // casa: dos plantas de 3,2 m por 12,8 m de fachada
    const float X = u * 12.8f, Y = (1 - v) * 6.4f, fl = Y > 3.2f ? Y - 3.2f : Y;
    const float s = fmodf(v * 32, 1.f);
    float g = 228 - 26 * smooth(.3f, 0, s) + 7 * (h01(x, y, K + 191) - .5f);                             // tablas
    if (s < .10f) g *= .80f;
    Px p{gray(g), 0, 0};
    if (Y > 3.12f && Y < 3.32f) p.c = {250, 250, 246};
    for (int i = 0; i < 4; ++i) {
      const float c = 1.6f + 3.2f * (float)i, w = i == 1 ? .95f : .62f, a = (X - c + w) / (2 * w), b = 1 - (fl - .85f) / 1.45f;
      if (a > -.12f && a < 1.12f && b > -.09f && b < 1.09f) p = Px{{250, 250, 246}, 0, 0};
      if (a > 0 && a < 1 && b > 0 && b < 1) p = framed(a, b, (uint32_t)(200 + i * 7 + (Y > 3.2f ? 40 : 0)), .05f, {250, 250, 246}, i == 1 ? 1 : 2);
      if (w < .7f && (a > 1.14f || a < -.14f) && a > -.55f && a < 1.55f && b > -.02f && b < 1.02f) p = Px{edge(b, 14) < .2f ? C{58, 92, 98} : C{80, 122, 128}, 0, 0};
    }
    return p;
  });
  makeG(t[T_SHOP], 256, 256, [](float u, float v, int x, int y) {        // ladrillo pintado con ventana de taller
    const int r = (int)(v * 40);
    const float f = fmodf(v * 40, 1.f), q = fmodf(u * 14 + (float)(r & 1) * .5f, 1.f);
    C c = mixc({178, 96, 72}, {206, 124, 92}, h01((int)(u * 14 + (float)(r & 1) * .5f) % 14, r, K + 211)) * (.94f + .1f * h01(x, y, K + 212));
    if (f < .12f || q < .05f) c = {190, 176, 160};
    Px p{c, 0, 0};
    const int cx = (int)(u * 3), cy = (int)(v * 4);
    const float a = u * 3 - (float)cx, b = v * 4 - (float)cy;
    if (fabsf(a - .5f) < .30f && b > .16f && b < .80f) p = framed((a - .20f) / .60f, (b - .16f) / .64f, (uint32_t)(220 + cx * 3 + cy * 13), .05f, {52, 58, 62}, 3);
    if (b >= .80f && b < .845f && fabsf(a - .5f) < .34f) p = Px{{214, 206, 192}, 0, 0};
    return p;
  });
  makeG(t[T_SIDING], 128, 128, [](float u, float v, int x, int y) {      // nave: chapa grecada con lucernario
    float g = 212 + 30 * sinf(u * 24 * 2 * PI) + 7 * (h01(x, y, K + 231) - .5f) - 34 * smooth(.6f, .95f, noise(u * 16, v * 2, 16, K + 232));
    if (edge(v, 2) < .012f) g *= .8f;
    if (v > .16f && v < .27f && fmodf(u * 2, 1.f) > .12f && fmodf(u * 2, 1.f) < .88f) return Px{mixc({120, 156, 170}, {190, 214, 220}, h01((int)(u * 16), 0, K + 233)), (uint8_t)(1 + (int)(u * 4) % 2), 0};
    return Px{gray(g), 0, 0};
  });
  makeG(t[T_PATH], 128, 128, [](float u, float v, int x, int y) {        // aparcamiento en altura: peto, hueco oscuro, coches dentro
    const float b = fmodf(v * 4, 1.f);
    if (b < .10f) return Px{gray(170), 0, 0};
    if (b > .62f) return Px{stucco(u, v, x, y, K + 241, 214), 0, 0};
    if (edge(u, 4) < .06f) return Px{gray(150), 0, 0};
    C c = gray(46 + 16 * b, 2);
    const float q = fmodf(u * 6, 1.f);
    if (b > .40f && fabsf(q - .5f) < .36f) c = mixc(c, C{120.f + 90 * h01((int)(u * 6), (int)(v * 4), K + 242), 110, 116}, .55f);
    return Px{c, (uint8_t)(b < .16f && edge(u, 8) > .3f ? 2 : 0), 0};
  });
  make(t[T_TILES], 128, 128, [](float u, float v, int x, int y) {        // teja arabe
    const int r = (int)(v * 12);
    const float f = fmodf(v * 12, 1.f), a = fmodf(u * 14, 1.f);
    C c = mixc({208, 126, 88}, {172, 92, 64}, h01((int)(u * 14), r, K + 251));
    c = c * (.66f + .46f * sinf(a * PI)) * (.80f + .26f * f);
    return c * (.95f + .1f * h01(x, y, K + 252));
  });
  make(t[T_COURT], 128, 128, [](float u, float v, int x, int y) {        // teja asfaltica
    const int r = (int)(v * 16);
    const float f = fmodf(v * 16, 1.f), a = fmodf(u * 10 + (float)(r % 3) * .33f, 1.f);
    float g = 150 + 34 * (h01((int)(u * 10 + (float)(r % 3) * .33f), r, K + 261) - .5f) + 12 * (h01(x, y, K + 262) - .5f);
    if (f < .10f || a < .03f) g *= .7f;
    return gray(g, 3);
  });
  make(t[T_TUNNEL], 64, 64, [](float u, float v, int x, int y) {         // toldo a rayas
    const float s = fmodf(u * 4, 1.f) < .5f ? 246.f : 150.f;
    return C{s, s, s} * (.86f + .14f * v) * (.97f + .05f * h01(x, y, K + 271));
  });
  // ---- Rotulos: los locales del mundo, en el orden de sus numeros, y una hoja de comercios sin interior ---------
  std::vector<std::string> up = poi;
  signs(t[T_SIGN0], up, 0, 1), signs(t[T_SIGN1], up, 16, 2), signs(t[T_SIGN], up, 32, 3);
  static const char* const G[16] = {"FARMACIA SOL", "HOTEL ARRECIFE", "LAVANDERÍA", "PANADERÍA LUNA", "SURF Y TABLAS", "HELADOS POLAR", "PIZZA A LA PIEDRA", "ÓPTICA CLARA", "FLORES IRIS", "JOYERÍA ÁMBAR", "DISCOS MAREA", "SEGUROS ANCLA", "ELECTRÓNICA K", "TATUAJES RAYO", "BARBERÍA NILO", "SE RENTA"};
  signs(t[T_PARKING], std::vector<std::string>(G, G + 16), 0, 4);
}
// Rasgos de la cara para los personajes cercanos. Ojos: 4 x 2 celdas (abierto, izquierda, derecha, abajo; medio cerrado,
// cerrado, sorprendido, enfadado). Boca: 4 x 2 (cerrada, a, e, o; m, sonrisa, triste, f)
void eyeAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole) {
  px.assign(128 * 32, 0), hole.assign(128 * 32, 1);
  for (int k = 0; k < 8; ++k)
    for (int y = 0; y < 16; ++y)
      for (int x = 0; x < 32; ++x) {
        const float u = ((float)x + .5f) / 32, v = ((float)y + .5f) / 16;
        const size_t q = (size_t)((k / 4) * 16 + y) * 128 + (size_t)(k % 4 * 32 + x);
        for (float cx : {.24f, .76f}) {
          const float out = cx < .5f ? -1.f : 1.f, a = (u - cx) / .19f, open = k == 4 ? .45f : k == 5 ? .05f : k == 6 ? 1.25f : .9f, b = (v - .62f) / (.24f * open);
          const float brow = (v - .20f + (k == 7 ? -.10f * a * out : k == 6 ? .08f : .03f * a * a)) / .07f;
          if (fabsf(a) < 1.05f && fabsf(brow) < 1) px[q] = rgb(58, 42, 34), hole[q] = 0;
          if (a * a + b * b < 1) {
            const float px0 = k == 1 ? -.42f : k == 2 ? .42f : 0, py0 = k == 3 ? .3f : 0, r = sqrtf((a - px0) * (a - px0) * .9f + (v - .62f - py0 * .1f) * (v - .62f - py0 * .1f) / (.20f * .20f));
            px[q] = r < .30f ? rgb(16, 14, 16) : r < .66f ? rgb(82, 58, 38) : rgb(196, 188, 180), hole[q] = 0;
          } else if (a * a + b * b < 1.45f && b < 0) px[q] = rgb(40, 28, 24), hole[q] = 0;
          if (k == 5 && fabsf(a) < 1 && fabsf(v - .66f) < .05f) px[q] = rgb(48, 34, 30), hole[q] = 0;
        }
      }
}
void mouthAtlas(std::vector<uint16_t>& px, std::vector<uint8_t>& hole) {
  px.assign(128 * 32, 0), hole.assign(128 * 32, 1);
  static const float W[8] = {.62f, .60f, .74f, .36f, .56f, .82f, .62f, .56f}, H[8] = {.07f, .40f, .24f, .34f, .04f, .16f, .08f, .13f}, B[8] = {0, 0, 0, 0, 0, -.20f, .18f, 0};
  for (int k = 0; k < 8; ++k)
    for (int y = 0; y < 16; ++y)
      for (int x = 0; x < 32; ++x) {
        const float u = ((float)x + .5f) / 16 - 1, v = ((float)y + .5f) / 8 - 1, c = B[k] * (1 - 2 * u * u / (W[k] * W[k]) * .5f) * -1, a = u / W[k], b = (v - c - B[k] * .4f) / (H[k] + .16f), in = (v - c - B[k] * .4f) / (H[k] + .001f);
        const size_t q = (size_t)((k / 4) * 16 + y) * 128 + (size_t)(k % 4 * 32 + x);
        if (a * a + b * b < 1) px[q] = rgb(176, 84, 78), hole[q] = 0;
        if (H[k] > .10f && a * a * 1.3f + in * in < 1) px[q] = in < -.45f ? rgb(236, 234, 226) : in > .5f ? rgb(168, 74, 74) : rgb(58, 20, 24);
        else if (H[k] <= .10f && fabsf(a) < .95f && fabsf(v - c - B[k] * .4f) < .08f) px[q] = rgb(110, 48, 46), hole[q] = 0;
      }
}
// Panorama de nubes de 360 grados: 1024 x 128, densidad * 2. La fila 0 es el cenit y la ultima, el horizonte
void skyPanorama(std::vector<uint8_t>& o) {
  constexpr int W = 1024, H = 128;
  o.resize(W * H);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const float u = (float)x / W, t = (float)(H - 1 - y) / (H - 1), e = t * t;    // e: altura en el cielo, 0..1
      const float sx = 10 + 22 * (1 - t), sy = 5;
      auto cloud = [&](float ox, float oy, int bx, uint32_t s) {                    // ruido periodico en horizontal
        float a = 0, w = .55f, f = 1;
        for (int k = 0; k < 5; ++k) a += w * noise((u + ox) * (float)bx * f, (t * sy + oy) * f, (int)((float)bx * f), s + (uint32_t)k * 7), f *= 2, w *= .5f;
        return a;
      };
      (void)sx;
      const float big = cloud(0, 0, 9, K + 300), warp = noise(u * 18, t * 6, 18, K + 320);
      const float cum = smooth(.50f, .78f, big + .10f * (warp - .5f)) * smooth(.02f, .12f, e) * (1 - .55f * smooth(.35f, .9f, e));
      const float cir = smooth(.52f, .86f, cloud(.3f, 3.f, 5, K + 340)) * .42f * smooth(.25f, .6f, e);
      const float lit = .80f + .20f * noise(u * 40, t * 22, 40, K + 360);
      o[(size_t)y * W + (size_t)x] = (uint8_t)((int)(clampf(fmaxf(cum * lit, cir), 0, 1) * 63) * 2);
    }
}
}  // namespace gp4
