// Texturas procedurales originales. No se copia ningun recurso externo.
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
// Un cristal de ventana: cortinas, luz interior y reflejo del cielo.
C windowGlass(float u, float v, uint32_t s) {
  C sky = mixc({150, 178, 196}, {58, 78, 92}, clampf(v * 1.25f, 0, 1));
  float ref = noise(u * 2 + v, v * 2, 8, s);
  C c = mixc(sky, {34, 44, 52}, .35f + .4f * ref);
  int k = s % 4;
  if (k == 0 && (u < .24f || u > .76f)) {
    float f = .82f + .18f * sinf(u * 60);
    c = C{196, 184, 160} * f;
  }
  if (k == 1 && v < .45f) {
    float f = ((int)(v * 40) & 1) ? .74f : .92f;
    c = C{188, 186, 176} * f;
  }
  if (k == 2) c = mixc(c, {214, 172, 104}, .35f * smooth(0, 1, v));
  if (fabsf(u - .5f) < .035f || fabsf(v - .42f) < .025f) c = {206, 204, 196};
  return c;
}
}  // namespace
void buildTextures(Texture t[T_COUNT]) {
  // Calzada completa a lo ancho (u): 4 carriles, linea doble amarilla central.
  make(t[T_ROAD], 128, 128, [](float u, float v, int x, int y) {
    float n = h01(x, y, 1) * 14 - 7, b = fbm(u, v, 4, 2) * 22 - 11;
    float g = 78 + n + b;
    float lane = fabsf(fmodf(u * 4, 1.f) - .5f);
    g -= 9 * smooth(.32f, .1f, fabsf(lane - .27f));  // rodada
    C c{g, g, g + 3};
    float wear = .72f + .28f * h01(x, y, 3);
    if (fabsf(u - .489f) < .0045f || fabsf(u - .511f) < .0045f) c = C{214, 168, 48} * wear;
    if ((fabsf(u - .25f) < .006f || fabsf(u - .75f) < .006f) && v < .42f) c = C{214, 214, 208} * wear;
    if (fabsf(u - .022f) < .005f || fabsf(u - .978f) < .005f) c = C{206, 206, 200} * wear;
    if (noise(u * 8 + .7f * noise(u * 8, v * 8, 8, 5), v * 8, 8, 6) > .93f) c = c * .72f;
    return c;
  });
  make(t[T_ASPHALT], 64, 64, [](float u, float v, int x, int y) {
    float g = 80 + h01(x, y, 11) * 18 - 9 + fbm(u, v, 4, 12) * 18 - 9;
    return C{g, g, g + 3};
  });
  make(t[T_SIDEWALK], 64, 64, [](float u, float v, int x, int y) {
    float g = 158 + h01(x, y, 21) * 12 - 6 + fbm(u, v, 4, 22) * 26 - 13;
    int cx = (int)(u * 2), cy = (int)(v * 2);
    g += h01(cx, cy, 23) * 14 - 7;
    float e = fminf(fminf(fmodf(u * 2, 1.f), 1 - fmodf(u * 2, 1.f)), fminf(fmodf(v * 2, 1.f), 1 - fmodf(v * 2, 1.f)));
    if (e < .035f) g *= .7f;
    return C{g + 4, g, g - 8};
  });
  make(t[T_BRICK], 64, 64, [](float u, float v, int x, int y) {
    float row = v * 12;
    int r = (int)row;
    float col = u * 5 + (r & 1) * .5f;
    int c = ((int)col) % 5;
    float fu = fmodf(col, 1.f), fv = fmodf(row, 1.f);
    C k = mixc({158, 82, 62}, {122, 60, 48}, h01(c, r, 31));
    if (h01(c, r, 32) > .88f) k = {176, 112, 86};
    k = k * (.93f + .14f * h01(x, y, 33));
    if (fv < .16f || fu < .07f) k = C{176, 164, 148} * (.9f + .1f * h01(x, y, 34));
    return k * (.92f + .16f * fbm(u, v, 3, 35));
  });
  make(t[T_PLASTER], 64, 64, [](float u, float v, int x, int y) {
    float g = 226 + h01(x, y, 41) * 10 - 5 + fbm(u, v, 4, 42) * 34 - 17;
    g -= 16 * smooth(.6f, .9f, noise(u * 10, v * 2, 10, 43));
    return C{g, g, g};
  });
  // Atlas 4x4 de ventanas distintas.
  make(t[T_WINDOWS], 128, 128, [](float u, float v, int, int) {
    int cx = (int)(u * 4), cy = (int)(v * 4);
    return windowGlass(u * 4 - cx, v * 4 - cy, 51 + cx * 7 + cy * 5);
  });
  make(t[T_CURTAIN], 64, 64, [](float u, float v, int, int) {
    float fu = fmodf(u * 4, 1.f), fv = fmodf(v * 2, 1.f);
    int cx = (int)(u * 4), cy = (int)(v * 2);
    C c = mixc({112, 158, 182}, {52, 84, 106}, fv * .8f + .2f * h01(cx, cy, 61));
    c = c * (.86f + .3f * noise(u * 3 + v, v * 3, 3, 62));
    if (h01(cx, cy, 63) > .8f) c = mixc(c, {212, 190, 140}, .3f);
    if (fv > .8f) c = {92, 104, 112};
    if (fu < .07f) c = {176, 184, 188};
    return c;
  });
  make(t[T_GRASS], 64, 64, [](float u, float v, int x, int y) {
    float n = h01(x, y, 71), f = fbm(u, v, 4, 72);
    C c = mixc({66, 100, 40}, {112, 138, 62}, f);
    return c * (.8f + .4f * n);
  });
  make(t[T_ROOF], 64, 64, [](float u, float v, int x, int y) {
    float g = 128 + h01(x, y, 81) * 34 - 17 + fbm(u, v, 4, 82) * 26 - 13;
    if (fmodf(v * 4, 1.f) < .04f) g *= .75f;
    return C{g + 4, g, g - 5};
  });
  // Atlas 2x2 de escaparates: cafe, ropa, electronica, mercado.
  make(t[T_SHOP], 128, 128, [](float u, float v, int, int) {
    int cx = (int)(u * 2), cy = (int)(v * 2), k = cy * 2 + cx;
    float a = u * 2 - cx, b = v * 2 - cy;
    const C sign[4] = {{42, 92, 84}, {168, 54, 72}, {38, 62, 128}, {196, 120, 36}};
    C c;
    if (b < .2f) {
      c = sign[k];
      float w = fabsf(b - .1f) < .035f && a > .18f && a < .82f && h01((int)(a * 26), k, 91) > .3f ? 1.f : 0.f;
      return mixc(c, {244, 238, 220}, w);
    }
    c = mixc({132, 150, 158}, {52, 56, 60}, smooth(.2f, .7f, b));
    float warm = smooth(.75f, .25f, fabsf(b - .5f));
    c = mixc(c, {226, 184, 118}, warm * .45f);
    int sh = (int)(a * 9);
    float hh = .5f + .25f * h01(sh, k, 92);
    if (b > hh && b < .88f && (a < .4f || a > .6f))
      c = mixc(sign[(sh + k) % 4], {230, 214, 190}, .35f + .4f * h01(sh, k, 93));
    if (b > .92f) c = C{70, 66, 62};
    if (fabsf(a - .4f) < .012f || fabsf(a - .6f) < .012f || a < .02f || a > .98f || fabsf(b - .21f) < .012f)
      c = {40, 42, 44};
    if (a > .57f && a < .585f && b > .5f && b < .66f) c = {216, 208, 190};
    return c;
  });
  make(t[T_DOOR], 32, 64, [](float u, float v, int x, int y) {
    C c = C{104, 62, 38} * (.85f + .3f * noise(u * 16, v * 2, 16, 101));
    if (v < .3f && u > .2f && u < .8f) c = windowGlass((u - .2f) / .6f, v / .3f, 7);
    float fu = fmodf(u * 2, 1.f), fv = fmodf((v - .34f) * 3, 1.f);
    if (v > .34f && (fu < .14f || fu > .86f || fv < .1f || fv > .9f)) c = c * .7f;
    if (u > .82f && u < .92f && v > .5f && v < .56f) c = {224, 190, 104};
    (void)x;
    (void)y;
    return c;
  });
  // Rueda: neumatico + llanta de cinco radios.
  make(t[T_WHEEL], 64, 64, [](float u, float v, int x, int y) {
    float dx = u - .5f, dy = v - .5f, r = sqrtf(dx * dx + dy * dy) * 2, a = atan2f(dy, dx);
    C c{30, 30, 32};
    if (r < .72f) {
      float s = fabsf(sinf(a * 2.5f));
      c = r > .62f ? C{198, 200, 204}
                   : (s > .72f - .25f * (1 - r) ? C{186, 188, 194} * (.8f + .3f * (.5f - dy)) : C{34, 34, 38});
      if (r < .16f) c = {160, 162, 168};
    } else if (r < .76f)
      c = {16, 16, 17};
    else
      c = c * (.9f + .25f * h01(x, y, 111));
    return c;
  });
  // Cara: ocupa la parte frontal de la cabeza; el resto es piel lisa.
  make(t[T_FACE], 64, 64, [](float u, float v, int, int) {
    C c{255, 255, 255};
    float dx = fabsf(u - .5f);
    c = c * (1 - .1f * smooth(.2f, .5f, dx));
    auto E = [&](float cx, float cy, float rx, float ry) {
      float a = (dx - cx) / rx, b = (v - cy) / ry;
      return a * a + b * b;
    };
    if (E(.16f, .43f, .085f, .05f) < 1) c = {236, 232, 226};
    if (E(.155f, .43f, .034f, .046f) < 1) c = {56, 40, 32};
    if (E(.16f, .40f, .09f, .018f) < 1) c = {70, 48, 40};
    if (E(.165f, .33f, .1f, .022f) < 1) c = {74, 52, 40};
    if (dx < .055f && v > .42f && v < .62f) c = c * (.9f + .1f * (1 - dx / .055f));
    if (E(.04f, .61f, .02f, .014f) < 1) c = {150, 104, 88};
    if (E(0, .735f, .11f, .026f) < 1) c = {196, 120, 108};
    if (E(0, .73f, .1f, .007f) < 1) c = {118, 62, 58};
    if (v > .78f) c = c * .95f;
    return c;
  });
  make(t[T_CLOTH], 32, 32, [](float u, float v, int x, int y) {
    float g = 224 + 26 * (fbm(u, v, 3, 121) - .5f) * 2 + 8 * (h01(x, y, 122) - .5f);
    g -= 26 * smooth(.62f, .85f, noise(u * 3 + v * 2, v * 5, 5, 123));
    return C{g, g, g};
  });
  // Pintura: cielo claro arriba, linea de horizonte marcada, suelo oscuro abajo.
  make(t[T_PAINT], 32, 64, [](float u, float v, int, int) {
    float g;
    if (v < .44f)
      g = mix(255, 206, v / .44f);
    else if (v < .5f)
      g = mix(206, 250, (v - .44f) / .06f);
    else
      g = mix(168, 92, (v - .5f) / .5f);
    g -= 16 * fabsf(u - .5f);
    return C{g, g, g};
  });
  make(t[T_BARK], 32, 32, [](float u, float v, int x, int y) {
    float f = noise(u * 8, v * 3, 8, 131);
    C c = mixc({88, 66, 46}, {136, 112, 84}, f);
    if (fmodf(v * 4 + .2f * f, 1.f) < .16f) c = c * .7f;
    return c * (.9f + .2f * h01(x, y, 132));
  });
  make(t[T_LEAF], 64, 64, [](float u, float v, int x, int y) {
    float f = fbm(u, v, 6, 141), n = h01(x / 2, y / 2, 142);
    C c = mixc({38, 72, 28}, {116, 146, 60}, f * .7f + n * .3f);
    if (n > .9f) c = {158, 176, 88};
    return c;
  });
  // Rotulo ficticio propio, sin marcas reales.
  make(t[T_SIGN], 128, 32, [](float u, float v, int x, int y) {
    static const uint8_t F[7][7] = {{14, 17, 16, 14, 1, 17, 14},  {17, 17, 17, 17, 17, 17, 14},
                                    {17, 25, 21, 19, 17, 17, 17}, {30, 17, 17, 30, 16, 16, 16},
                                    {16, 16, 16, 16, 16, 16, 31}, {14, 17, 17, 31, 17, 17, 17},
                                    {17, 17, 10, 4, 4, 4, 4}};
    C bg = mixc({232, 92, 96}, {248, 168, 84}, v);
    if (v < .08f || v > .92f) return C{250, 240, 220};
    int lx = (x - 6) / 17, px = ((x - 6) % 17) / 3, py = (y - 5) / 3;
    if (x >= 6 && lx < 7 && px < 5 && py >= 0 && py < 7 && (F[lx][py] >> (4 - px) & 1)) return C{255, 250, 236};
    (void)u;
    return bg;
  });
  make(t[T_PLATE], 32, 16, [](float u, float v, int x, int y) {
    C c{232, 234, 228};
    if (v < .2f) c = {52, 104, 148};
    if (v > .35f && v < .85f && u > .08f && u < .92f && h01(x / 2, y / 5, 151) > .45f && (x % 5)) c = {40, 48, 72};
    return c;
  });
  // Fachadas de un vano por repeticion, para edificios a media distancia.
  auto facade = [](C wall, uint32_t s) {
    return [wall, s](float u, float v, int x, int y) {
      C c = wall * (.94f + .1f * h01(x, y, s));
      if (v > .95f || v < .03f) c = c * .82f;
      if (u > .26f && u < .74f && v > .2f && v < .74f) {
        c = windowGlass((u - .26f) / .48f, (v - .2f) / .54f, s);
      } else if (u > .22f && u < .78f && v > .74f && v < .8f)
        c = {214, 208, 196};
      else if (u > .24f && u < .76f && v > .16f && v < .2f)
        c = c * .6f;
      return c;
    };
  };
  make(t[T_FACADE_A], 64, 64, facade({226, 224, 220}, 161));
  make(t[T_FACADE_B], 64, 64, facade({150, 86, 66}, 164));
  make(t[T_CONCRETE], 64, 64, [](float u, float v, int x, int y) {
    float g = 170 + h01(x, y, 171) * 12 - 6 + fbm(u, v, 4, 172) * 36 - 18;
    g -= 20 * smooth(.6f, .95f, noise(u * 6, v * 1.f, 6, 173));
    return C{g + 2, g, g - 5};
  });
}
}  // namespace gp4
