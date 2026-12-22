// Texturas del mundo abierto: suelos, fachadas con luz nocturna, rotulos.
// Todo es original y procedural.
#include "gp4/hud.h"
#include "tex_util.h"
namespace gp4 {
namespace {
constexpr uint32_t K0 = 700;  // semillas propias, distintas de textures.cpp
float edge(float a, float n) {  // distancia (0..0.5) a la junta mas cercana de una cuadricula de n celdas
  const float f = fmodf(a * n, 1.f);
  return fminf(f, 1 - f);
}
C gray(float g, float w = 0) { return {g + w, g, g - w}; }
// Asfalto comun a todas las calzadas: gris medio, no negro.
C asphalt(float u, float v, int x, int y, uint32_t s) {
  float g = 92 + h01(x, y, s) * 13 - 6 + fbm(u, v, 4, s + 1) * 24 - 12;
  if (noise(u * 8 + .7f * noise(u * 8, v * 8, 8, s + 5), v * 8, 8, s + 6) > .93f) g *= .78f;  // parches
  return {g, g, g + 3};
}
// Ventana con cortinas, persianas y reflejo del cielo. Devuelve tambien su grupo de luz.
Px window(float u, float v, uint32_t s) {
  Px p;
  C sky = mixc({176, 204, 220}, {74, 104, 124}, clampf(v * 1.2f, 0, 1));
  float ref = noise(u * 3 + v * 2, v * 3, 8, s);
  C c = mixc(sky, {40, 52, 62}, .15f + .45f * ref);
  const int k = s % 5;
  if (k == 0 && (u < .26f || u > .74f)) c = C{214, 202, 178} * (.84f + .16f * sinf(u * 60));
  if (k == 1 && v < .5f) c = C{206, 204, 194} * (((int)(v * 40) & 1) ? .78f : .95f);
  if (k == 2) c = mixc(c, {226, 192, 132}, .3f * smooth(0, 1, v));
  if (k == 3 && u > .5f) c = C{190, 168, 140} * (.86f + .14f * sinf(u * 50));
  p.c = c;
  p.glow = (uint8_t)((s * 7 % 5) ? 1 + (s * 13 + s / 3) % 4 : 0);  // una de cada cinco no se enciende
  return p;
}
void sign(Texture& t, const char* const* names, const uint16_t (*col)[2], int n) {
  std::vector<uint16_t> px(256 * 256);
  for (int i = 0; i < 16; ++i) {
    const int k = i % n;
    const Hud h{px.data() + i * 16 * 256, 256, 16};
    h.fill(0, 0, 256, 16, col[k][0]);
    h.fill(0, 0, 256, 1, col[k][1]);
    h.fill(0, 15, 256, 1, col[k][1]);
    // El texto se estira para llenar el rotulo: asi se lee desde mas lejos.
    const int len = textLen(names[k]) * 6 - 1;
    const char* s = names[k];
    uint16_t g[5];
    const float sx = fminf(3.f, 244.f / len);
    float x0 = 128 - len * sx / 2;
    while (const uint32_t cp = utf8Next(s)) {
      if (cp != ' ') {
        glyph(cp, g);
        for (int a = 0; a < 5; ++a)
          for (int j = 0; j < 10; ++j)
            if (g[a] >> j & 1) {
              const int xa = (int)(x0 + a * sx + .5f), xb = (int)(x0 + (a + 1) * sx + .5f), y0 = 3 + (j - 2) * 14 / 10 + (j < 2 ? 1 : 0);
              h.fill(xa, j < 2 ? 1 + j : y0, xb - xa, j < 2 ? 1 : 2, col[k][1]);
            }
      }
      x0 += 6 * sx;
    }
  }
  makeG(t, 256, 256, [&](float, float, int x, int y) {
    const uint16_t c = px[(size_t)y * 256 + x];
    return Px{{(c >> 11) * 255 / 31.f, (c >> 5 & 63) * 255 / 63.f, (c & 31) * 255 / 31.f}, 0, 0};
  });
}
}  // namespace
void buildWorldTextures(Texture t[T_COUNT]) {
  // ---- Calzadas: u = ancho completo, v = a lo largo -------------------------------
  make(t[T_ROAD2], 128, 128, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K0);
    c = c * (1 - .07f * smooth(.10f, .03f, fabsf(fabsf(u - .5f) - .24f)));
    const float w = .74f + .26f * h01(x, y, K0 + 2);
    if (fabsf(u - .5f) < .008f && fmodf(v * 3, 1.f) < .55f) c = C{222, 176, 58} * w;
    if (fabsf(fabsf(u - .5f) - .485f) < .006f) c = c * .8f;  // canaleta
    return c;
  });
  make(t[T_ROADR], 128, 128, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K0 + 10);
    const float w = .72f + .28f * h01(x, y, K0 + 12);
    if (fabsf(u - .489f) < .005f || (fabsf(u - .511f) < .005f && fmodf(v * 2, 1.f) < .5f)) c = C{222, 178, 60} * w;
    if (fabsf(fabsf(u - .5f) - .445f) < .007f) c = C{220, 220, 212} * w;
    const float e = .5f - fabsf(u - .5f);
    if (e < .035f + .02f * noise(v * 12, u * 2, 12, K0 + 13)) c = C{150, 132, 98} * (.85f + .3f * h01(x, y, K0 + 14));
    return c;
  });
  make(t[T_RING], 64, 64, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K0 + 20);
    if (fabsf(u - .5f) < .012f && fmodf(v * 4, 1.f) < .5f) c = {220, 220, 212};
    if (fabsf(fabsf(u - .5f) - .46f) < .012f) c = {218, 176, 62};
    return c;
  });
  make(t[T_CROSS], 128, 32, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K0 + 30);
    const float w = .76f + .24f * h01(x, y, K0 + 32);
    if (v > .10f && v < .70f && fmodf(u * 12 + .25f, 1.f) < .52f) c = C{226, 226, 218} * w;
    if (v > .84f && v < .94f && u > .02f && u < .485f) c = C{226, 226, 218} * w;
    return c;
  });
  make(t[T_PARKING], 64, 128, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, K0 + 40) * 1.04f;
    const float w = .74f + .26f * h01(x, y, K0 + 42);
    if (v < .46f && (u < .035f || u > .965f)) c = C{224, 222, 210} * w;
    if (v < .012f || v > .988f) c = C{224, 222, 210} * w;
    if (v < .3f && fabsf(u - .5f) < .16f && noise(u * 6, v * 10, 6, K0 + 43) > .62f) c = c * .78f;  // aceite
    return c;
  });
  // ---- Terreno ------------------------------------------------------------------
  make(t[T_DIRT], 64, 64, [](float u, float v, int x, int y) {
    C c = mixc({150, 116, 78}, {186, 152, 108}, fbm(u, v, 4, K0 + 50));
    return c * (.86f + .28f * h01(x, y, K0 + 51));
  });
  make(t[T_ROCK], 128, 128, [](float u, float v, int x, int y) {
    // Estratos inclinados con grietas: taludes rojizos.
    const float w = fbm(u, v, 4, K0 + 60), st = fmodf(v * 7 + w * 1.6f + u, 1.f), cr = noise(u * 12 + w * 3, v * 5, 12, K0 + 62);
    C c = mixc({128, 98, 78}, {190, 156, 124}, st * .55f + w * .45f);
    c = mixc(c, {150, 148, 140}, .35f * noise(u * 3, v * 3, 3, K0 + 63));
    if (st < .1f || cr > .9f) c = c * .66f;
    if (w > .66f) c = mixc(c, {104, 118, 66}, .45f);
    return c * (.9f + .2f * h01(x, y, K0 + 64));
  });
  make(t[T_SAND], 64, 64, [](float u, float v, int x, int y) {
    C c = mixc({224, 202, 158}, {244, 226, 188}, fbm(u, v, 4, K0 + 70));
    c = c * (.97f + .05f * sinf((v * 8 + .6f * noise(u * 3, v * 3, 3, K0 + 71)) * 2 * PI));
    return c * (.95f + .1f * h01(x, y, K0 + 72));
  });
  make(t[T_PAVING], 64, 64, [](float u, float v, int x, int y) {
    const int r = (int)(v * 8), c0 = (int)(u * 4 + (r & 1) * .5f) % 4;
    float g = 176 + 26 * (h01(c0, r, K0 + 80) - .5f) + 10 * (h01(x, y, K0 + 81) - .5f) + 20 * (fbm(u, v, 3, K0 + 82) - .5f);
    if (edge(v, 8) < .08f || edge(u + (r & 1) * .125f, 4) < .04f) g *= .76f;
    return C{g + 8, g - 2, g - 18};
  });
  make(t[T_WATER], 64, 64, [](float u, float v, int, int) {
    const float a = fbm(u + .1f * sinf(v * 2 * PI), v, 4, K0 + 90), b = noise(u * 9 + a * 2, v * 14, 0x7fffffff, K0 + 91);
    C c = mixc({28, 96, 116}, {64, 148, 160}, a);
    if (noise(u * 8 + a * 1.5f, v * 16 + a, 16, K0 + 92) > .80f) c = {164, 210, 212};
    (void)b;
    return c;
  });
  make(t[T_FIELD], 64, 64, [](float u, float v, int x, int y) {
    const float f = fmodf(u * 8, 1.f);
    C c = f < .45f ? C{116, 88, 58} : mixc({112, 140, 56}, {176, 172, 84}, h01((int)(u * 8), y / 3, K0 + 100));
    (void)v;
    return c * (.82f + .36f * h01(x, y, K0 + 101));
  });
  make(t[T_WOOD], 64, 64, [](float u, float v, int x, int y) {
    const int p = (int)(u * 6);
    C c = mixc({148, 104, 66}, {196, 152, 104}, .55f * h01(p, 0, K0 + 110) + .45f * noise(u * 24, v * 3, 24, K0 + 111));
    if (edge(u, 6) < .05f) c = c * .6f;
    return c * (.95f + .1f * h01(x, y, K0 + 112));
  });
  make(t[T_COURT], 128, 64, [](float u, float v, int x, int y) {
    // Cancha completa: pintura verde azulada y lineas blancas.
    const float X = fabsf(u - .5f) * 28, Z = (v - .5f) * 15, r = sqrtf(X * X + Z * Z), q = sqrtf((X - 8.2f) * (X - 8.2f) + Z * Z);
    C c = X > 8.2f && fabsf(Z) < 2.4f ? C{186, 92, 66} : C{66, 128, 122};
    if (X > 13.2f || fabsf(Z) > 7.f) c = {104, 140, 92};
    auto line = [&](float d) { return fabsf(d) < .11f; };
    if ((line(X - 13.f) && fabsf(Z) < 7) || (line(fabsf(Z) - 6.9f) && X < 13) || (line(X) && fabsf(Z) < 7) || line(r - 1.8f) || (line(q - 1.8f) && X < 8.2f) ||
        (line(fabsf(Z) - 2.4f) && X > 8.2f && X < 13) || (line(X - 8.2f) && fabsf(Z) < 2.4f))
      c = {232, 232, 224};
    return c * (.93f + .12f * h01(x, y, K0 + 120));
  });
  make(t[T_PATH], 64, 64, [](float u, float v, int x, int y) {
    C c = mixc({192, 168, 130}, {214, 194, 158}, fbm(u, v, 4, K0 + 130));
    return c * (.88f + .22f * h01(x, y, K0 + 131));
  });
  make(t[T_FOREST], 64, 64, [](float u, float v, int x, int y) {
    const float f = fbm(u, v, 4, K0 + 140);
    C c = mixc({60, 84, 40}, {112, 106, 62}, f);
    if (h01(x / 2, y / 2, K0 + 141) > .86f) c = mixc(c, {150, 112, 62}, .6f);
    return c * (.78f + .4f * h01(x, y, K0 + 142));
  });
  // ---- Muros --------------------------------------------------------------------
  make(t[T_TUNNEL], 64, 64, [](float u, float v, int x, int y) {
    float g = 196 + 8 * (h01(x, y, K0 + 150) - .5f);
    if (edge(u, 4) < .05f || edge(v, 8) < .08f) g *= .84f;
    C c = gray(g, 6);
    if (v > .72f) c = C{92, 100, 108} * (.9f + .2f * noise(u * 6, v * 4, 6, K0 + 151));
    if (v > .69f && v < .72f) c = {232, 178, 52};
    return c * (.86f + .14f * (1 - v));
  });
  make(t[T_SIDING], 64, 64, [](float u, float v, int x, int y) {
    const float f = fmodf(v * 10, 1.f);
    float g = 232 - 30 * smooth(.35f, 0, f) + 8 * (h01(x, y, K0 + 160) - .5f) - 12 * noise(u * 3, v * 10, 10, K0 + 161);
    if (f < .1f) g *= .74f;
    return C{g, g, g};
  });
  make(t[T_TILES], 64, 64, [](float u, float v, int x, int y) {
    const int r = (int)(v * 8);
    const float f = fmodf(v * 8, 1.f), a = fmodf(u * 10 + (r & 1) * .5f, 1.f);
    C c = mixc({196, 122, 88}, {164, 88, 62}, h01((int)(u * 10 + (r & 1) * .5f) % 10, r, K0 + 170));
    c = c * (.72f + .42f * sinf(a * PI)) * (.78f + .3f * f);
    return c * (.95f + .1f * h01(x, y, K0 + 171));
  });
  make(t[T_METAL], 64, 64, [](float u, float v, int x, int y) {
    const float g = 206 + 34 * sinf(u * 12 * 2 * PI) + 8 * (h01(x, y, K0 + 180) - .5f) - 30 * smooth(.62f, .9f, noise(u * 14, v * 2, 14, K0 + 181));
    return edge(v, 2) < .02f ? gray(g * .8f) : gray(g);
  });
  make(t[T_GARAGE], 64, 64, [](float u, float v, int x, int y) {
    const float f = fmodf(v * 8, 1.f);
    float g = 214 - 46 * smooth(.3f, 0, f) + 8 * (h01(x, y, K0 + 190) - .5f);
    if (u < .04f || u > .96f || v < .03f) g = 96;
    if (v > .95f) g = 60;
    return gray(g, 2);
  });
  // ---- Ventanas y escaparates con luz nocturna ------------------------------------
  makeG(t[T_WINA], 128, 128, [](float u, float v, int, int) {
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - cx, b = v * 4 - cy;
    Px p = window(a, b, 19 + cx * 7 + cy * 31);
    const bool wide = (cx + cy) & 1;
    if (a < .05f || a > .95f || b < .04f || b > .96f || (!wide && fabsf(a - .5f) < .03f) || (cy & 1 && fabsf(b - .45f) < .025f)) p = {{226, 224, 216}, 0, 0};
    return p;
  });
  makeG(t[T_WINB], 128, 128, [](float u, float v, int, int) {
    // Muro cortina: 4 paneles x 4 plantas.
    const int cx = (int)(u * 8), cy = (int)(v * 4);
    const float a = u * 8 - cx, b = v * 4 - cy;
    Px p;
    C c = mixc({148, 192, 214}, {64, 104, 132}, b * .7f + .3f * h01(cx, cy, K0 + 200));
    c = c * (.84f + .34f * noise(u * 3 + v, v * 3, 3, K0 + 201));
    p.c = c;
    const uint32_t h = hash2(cx / 2, cy, K0 + 202);
    p.glow = (uint8_t)(h % 7 < 5 ? 1 + h / 7 % 4 : 0);
    if (h % 5 == 0 && b < .4f) p.c = mixc(c, {206, 204, 196}, .55f);
    if (b > .84f) p = {{102, 120, 132}, 0, 0};
    if (a < .07f) p = {{186, 196, 202}, 0, 0};
    return p;
  });
  makeG(t[T_WINC], 128, 64, [](float u, float v, int, int) {
    // Dos plantas de ventana corrida con antepecho claro.
    const int cx = (int)(u * 8), cy = (int)(v * 2);
    const float a = u * 8 - cx, b = v * 2 - cy;
    if (b < .26f || b > .86f) return Px{gray(216 + 14 * noise(u * 8, v * 4, 8, K0 + 210) - (b > .82f && b < .9f ? 40 : 0), 4), 0, 0};
    const uint32_t s = 77 + cx / 2 * 5 + cy * 11;
    Px p = window(a, (b - .26f) / .6f, s);
    p.glow = (uint8_t)(1 + s % 4);
    if (a < .06f || b < .3f) p = {{84, 92, 98}, 0, 0};
    return p;
  });
  makeG(t[T_SHOPS], 256, 128, [](float u, float v, int, int) {
    // Escaparates con fondo: maniquies, estantes, mesas... y luz interior.
    const int cx = (int)(u * 4), cy = (int)(v * 2), k = cy * 4 + cx;
    const float a = u * 4 - cx, b = v * 2 - cy;
    const C A[8] = {{210, 120, 90}, {90, 150, 170}, {222, 184, 110}, {130, 160, 100}, {180, 100, 140}, {110, 130, 180}, {216, 150, 70}, {150, 150, 150}};
    Px p;
    if (b < .04f || b > .93f || a < .02f || a > .98f || (fabsf(a - .5f) < .012f && k % 3) || fabsf(b - .16f) < .01f) return Px{{50, 54, 58}, 0, 0};
    C c = mixc({196, 188, 172}, {110, 100, 92}, smooth(.1f, .95f, b));
    const int s = (int)(a * 7);
    if (k % 4 == 0) {  // ropa
      const float x = fmodf(a * 5, 1.f) - .5f, y = b;
      if (y > .3f && y < .86f && fabsf(x) < (y < .4f ? .12f : .24f - .1f * smooth(.4f, .8f, y))) c = mixc(A[(int)(a * 5) % 8], {240, 230, 220}, .2f);
    } else if (k % 4 == 1) {  // estantes
      const float r = fmodf((b - .2f) * 6, 1.f);
      if (b > .2f && b < .88f) c = r > .86f ? C{96, 84, 74} : r > .25f + .3f * h01((int)(a * 22), (int)((b - .2f) * 6), 7) ? A[hash2((int)(a * 22), (int)((b - .2f) * 6), 9) % 8] : c;
    } else if (k % 4 == 2) {  // cafe: barra y mesas
      if (b > .62f && b < .7f) c = {120, 76, 48};
      if (b > .7f && b < .92f && fabsf(fmodf(a * 3, 1.f) - .5f) < .07f) c = {74, 56, 44};
      if (b < .34f && b > .22f && fabsf(fmodf(a * 4, 1.f) - .5f) < .14f) c = {250, 226, 160};
    } else {  // oficina o servicio
      if (b > .55f && a > .15f && a < .85f && b < .85f) c = mixc(A[(k + s) % 8], {230, 226, 216}, .55f);
      if (b > .24f && b < .46f && s % 2) c = mixc({236, 236, 230}, A[(k + s) % 8], .4f);
    }
    p.c = mixc(c, {168, 200, 216}, .28f * (1 - b) + .12f * noise(u * 9, v * 5, 9, K0 + 220));
    p.glow = (uint8_t)(1 + k % 3);
    return p;
  });
  // ---- Rotulos: negocios ficticios. La fila la elige el generador de edificios ---------
  static const char* const N0[] = {"APARTAMENTOS", "SÚPER BAHÍA", "MODA PRISMA", "CAFÉ NUBE", "LA MAREA", "RUEDA LIBRE", "AUTOS HORIZONTE", "HOSPITAL",
                                   "COMISARÍA", "BANCO AUSTRAL", "GIMNASIO PULSO", "TIENDA SIERRA", "CAFÉ PUERTO", "TAXIS AURORA", "GASOLINA", "HOTEL CORAL"};
  static const uint16_t C0[][2] = {{rgb(238, 230, 214), rgb(70, 80, 96)},   {rgb(30, 128, 92), rgb(250, 246, 230)},  {rgb(196, 52, 110), rgb(255, 238, 244)},
                                   {rgb(96, 60, 42), rgb(250, 224, 178)},   {rgb(24, 92, 140), rgb(240, 250, 255)},  {rgb(222, 150, 30), rgb(40, 36, 34)},
                                   {rgb(30, 36, 60), rgb(130, 220, 255)},   {rgb(244, 246, 248), rgb(206, 40, 48)},  {rgb(28, 52, 104), rgb(244, 246, 250)},
                                   {rgb(20, 70, 66), rgb(232, 204, 122)},   {rgb(40, 40, 44), rgb(180, 246, 84)},    {rgb(120, 78, 44), rgb(252, 238, 208)},
                                   {rgb(34, 98, 116), rgb(252, 226, 178)},  {rgb(250, 204, 44), rgb(36, 34, 30)},    {rgb(210, 44, 48), rgb(255, 250, 236)},
                                   {rgb(236, 92, 110), rgb(255, 246, 226)}};
  static const char* const N1[] = {"HOTEL MARINA", "FARMACIA VIDA", "LIBRERÍA LUNA", "PANADERÍA SOL", "ZAPATOS PASO", "ÓPTICA CLARA", "DISCOS ECO", "HELADOS POLO",
                                   "FLORES IRIS", "CINE ALBA", "PIZZA HORNO", "TÉ Y MENTA", "RELOJES TIC", "JUGUETES LÍO", "ALMACÉN 21", "SE VENDE"};
  static const uint16_t C1[][2] = {{rgb(44, 32, 78), rgb(255, 120, 200)},   {rgb(240, 248, 242), rgb(24, 150, 84)},  {rgb(42, 50, 92), rgb(250, 236, 180)},
                                   {rgb(236, 176, 70), rgb(96, 52, 24)},    {rgb(150, 40, 44), rgb(250, 236, 220)},  {rgb(230, 240, 246), rgb(30, 90, 160)},
                                   {rgb(34, 30, 40), rgb(110, 250, 230)},   {rgb(250, 190, 206), rgb(150, 40, 84)},  {rgb(56, 104, 62), rgb(250, 214, 230)},
                                   {rgb(120, 24, 36), rgb(255, 220, 110)},  {rgb(200, 56, 34), rgb(255, 240, 190)},  {rgb(120, 160, 120), rgb(250, 250, 232)},
                                   {rgb(52, 46, 42), rgb(230, 200, 140)},   {rgb(66, 130, 210), rgb(255, 236, 90)},  {rgb(112, 118, 124), rgb(250, 230, 90)},
                                   {rgb(250, 250, 244), rgb(200, 40, 40)}};
  sign(t[T_SIGN0], N0, C0, 16);
  sign(t[T_SIGN1], N1, C1, 16);
  // ---- Varios -------------------------------------------------------------------
  makeG(t[T_FENCE], 64, 32, [](float u, float v, int x, int y) {
    const float f = fmodf(u * 6, 1.f);
    const bool post = f > .2f && f < .8f && v > .08f + .1f * fabsf(f - .5f) * 2, rail = (v > .3f && v < .4f) || (v > .72f && v < .82f);
    const float g = (post ? 236 : 206) + 10 * (h01(x, y, K0 + 230) - .5f);
    return Px{gray(g, 3), 0, (uint8_t)!(post || rail)};
  });
  make(t[T_HEDGE], 64, 64, [](float u, float v, int x, int y) {
    const float n = h01(x / 2, y / 2, K0 + 240);
    C c = mixc({44, 84, 34}, {112, 148, 62}, .5f * fbm(u, v, 6, K0 + 241) + .5f * n);
    return n > .93f ? C{196, 120, 140} : c;
  });
  make(t[T_SHELF], 128, 64, [](float u, float v, int, int) {
    const int r = (int)(v * 4);
    const float f = v * 4 - r;
    const int i = (int)(u * 26);
    if (f > .88f) return C{206, 204, 198};
    const float hh = .15f + .3f * h01(i, r, K0 + 250);
    if (f < hh) return C{120, 112, 104};
    static const C A[7] = {{206, 62, 52}, {236, 186, 60}, {66, 134, 84}, {58, 108, 176}, {232, 226, 212}, {186, 108, 150}, {226, 128, 58}};
    C c = A[hash2(i / 2, r, K0 + 251) % 7];
    return edge(u, 26) < .1f ? c * .6f : (f > .5f && f < .66f ? mixc(c, {246, 242, 230}, .7f) : c);
  });
  make(t[T_FLOOR], 64, 64, [](float u, float v, int x, int y) {
    float g = 214 + 16 * (h01((int)(u * 4), (int)(v * 4), K0 + 260) - .5f) + 6 * (h01(x, y, K0 + 261) - .5f);
    if (edge(u, 4) < .03f || edge(v, 4) < .03f) g *= .84f;
    return gray(g, 4);
  });
  make(t[T_POSTER], 128, 64, [](float u, float v, int, int) {
    // Atlas 4x2 de cuadros y carteles abstractos propios.
    const int cx = (int)(u * 4), cy = (int)(v * 2), k = cy * 4 + cx;
    const float a = u * 4 - cx, b = v * 2 - cy;
    if (a < .05f || a > .95f || b < .05f || b > .95f) return C{60, 52, 46};
    static const C A[8] = {{238, 120, 90}, {70, 150, 170}, {250, 206, 110}, {110, 90, 160}, {96, 170, 120}, {240, 150, 170}, {60, 80, 130}, {220, 210, 190}};
    C c = mixc(A[k], A[(k + 3) % 8], b);
    const float r = sqrtf((a - .5f) * (a - .5f) + (b - .42f) * (b - .42f));
    if (k % 2 && r < .24f) c = A[(k + 2) % 8];
    if (b > .62f + .12f * sinf(a * 6 + k)) c = mixc(A[(k + 5) % 8], {30, 34, 50}, .4f);
    if (k % 3 == 0 && b > .82f && b < .9f && a > .2f && a < .8f) c = {250, 246, 236};
    return c;
  });
}
}  // namespace gp4
