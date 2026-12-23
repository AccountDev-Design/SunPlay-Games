// Equipo ficticio, esposas y accesorios de la moto policial. Formas de juguete a proposito.
#include "gp4/mesh.h"
#include "gp4/models.h"
namespace gp4 {
namespace {
constexpr V3 HAND{-.226f, .845f, .02f};  // mano derecha en la postura de reposo
Mat flat(uint16_t c) {
  Mat m;
  m.color = c;
  return m;
}
Mat glow(uint16_t c) {
  Mat m = flat(c);
  m.unlit = true, m.em = EM_ALWAYS;
  return m;
}
const uint16_t DARK = rgb(40, 44, 54), SHELL = rgb(228, 232, 238), CYAN = rgb(70, 230, 240), HOT = rgb(255, 150, 60);
}  // namespace
Model buildGear(int k) {
  Builder b;
  if (k == 1) {  // baston de luz: empunadura y tubo brillante hacia delante
    b.mat = flat(DARK);
    b.tube(HAND + V3{0, 0, -.07f}, HAND + V3{0, 0, .07f}, .020f, .020f, 6, true, true);
    b.mat = glow(rgb(255, 236, 140));
    b.tube(HAND + V3{0, 0, .07f}, HAND + V3{0, 0, .56f}, .017f, .013f, 6, false, true);
  } else if (k == 2 || k == 3) {  // pulsor y rafaga: prolongan el brazo (abajo en reposo, delante al apuntar)
    const float L = k == 2 ? .20f : .38f, r = k == 2 ? .036f : .042f;
    const uint16_t c = k == 2 ? CYAN : HOT;
    b.mat = flat(k == 2 ? SHELL : DARK);
    b.tube(HAND + V3{0, .05f, .035f}, HAND + V3{0, -L, .035f}, r, r * .85f, 7, true, false);
    b.mat = flat(DARK);
    b.box(HAND + V3{0, 0, -.005f}, {.03f, .05f, .07f});
    b.mat = glow(c);
    for (int i = 0; i < (k == 2 ? 2 : 3); ++i) b.tube(HAND + V3{0, -.06f - i * .085f, .035f}, HAND + V3{0, -.085f - i * .085f, .035f}, r * 1.35f, r * 1.35f, 7, true, true);
    b.tube(HAND + V3{0, -L, .035f}, HAND + V3{0, -L - .045f, .035f}, r * .8f, r * 1.25f, 7, false, true);
  } else {  // telefono
    b.mat = flat(DARK);
    b.box(HAND + V3{0, -.03f, .03f}, {.016f, .14f, .066f});
    b.mat = glow(rgb(150, 214, 255));
    b.box(HAND + V3{.010f, -.03f, .03f}, {.004f, .115f, .052f});
  }
  return b.finish(44);
}
Model buildCuffs() {
  Builder b;
  Mat m;
  m.tex = T_PAINT, m.matcap = true, m.color = rgb(206, 210, 218);
  b.mat = m;
  for (float s : {-1.f, 1.f})
    for (int i = 0; i < 8; ++i) {
      const float a = 2 * PI * i / 8, c = 2 * PI * (i + 1) / 8, r = .046f;
      const V3 o{s * .062f, 0, 0};
      b.tube(o + V3{0, cosf(a) * r, sinf(a) * r}, o + V3{0, cosf(c) * r, sinf(c) * r}, .011f, .011f, 4, false, false);
    }
  b.tube({-.055f, .03f, 0}, {.055f, .03f, 0}, .008f, .008f, 4, false, false);
  return b.finish(60);
}
Model buildGearBox() {
  Builder b;
  b.mat = flat(DARK);
  b.box({0, .11f, 0}, {.52f, .20f, .34f});
  b.mat = flat(SHELL);
  b.box({0, .215f, 0}, {.54f, .03f, .36f});
  b.mat = glow(CYAN);
  b.box({0, .13f, .172f}, {.34f, .05f, .012f});
  b.box({0, .13f, -.172f}, {.34f, .05f, .012f});
  b.box({0, .233f, 0}, {.10f, .012f, .22f});
  b.box({0, .233f, 0}, {.22f, .012f, .10f});
  return b.finish(40);
}
Model buildMotoKit(int lod) {
  Builder b;
  for (float s : {-1.f, 1.f}) {  // maletas con franja
    b.mat = flat(SHELL);
    b.box({s * .27f, .66f, -.58f}, {.17f, .30f, .42f});
    b.mat = flat(rgb(28, 62, 140));
    b.box({s * .357f, .67f, -.58f}, {.008f, .10f, .40f});
  }
  b.mat = flat(rgb(28, 62, 140));  // frontal
  b.box({0, .98f, .50f}, {.30f, .20f, .10f});
  if (lod < 2) {
    Mat g = flat(rgb(150, 186, 204));
    g.alpha = 130, g.twoSided = true;
    b.mat = g;
    b.quad({-.17f, 1.06f, .53f}, {.17f, 1.06f, .53f}, {.13f, 1.40f, .40f}, {-.13f, 1.40f, .40f});
  }
  b.mat = flat(DARK);
  b.box({0, 1.02f, -.84f}, {.03f, .36f, .03f});
  b.mat = glow(rgb(40, 80, 255));
  b.box({.05f, 1.22f, -.84f}, {.09f, .10f, .10f});
  b.mat = glow(rgb(255, 32, 40));
  b.box({-.05f, 1.22f, -.84f}, {.09f, .10f, .10f});
  return b.finish(40);
}
}  // namespace gp4
