#pragma once
// Objetos pequenos: lo que se lleva en la mano en cada gesto, lo que cae al suelo y las puertas de los locales.
// Los de mano se modelan en la postura de reposo: con el antebrazo horizontal, el +Z de la mano queda hacia arriba.
#include "gp4/models.h"
#include "gp4/model.h"
namespace gp4 {
// Cada color gasta una paleta: aqui solo se usan los que ya tienen otros objetos
inline Mat plainMat(uint16_t c) { Mat m; m.color = c; return m; }
constexpr V3 kPalmR{-.215f, .815f, .03f}, kPalmL{.215f, .815f, .03f};
enum class Prop : int { Bag, Pad, Cup, Food, Remote, Cash, Loot, Count };  // en el orden de game/player/people.h (G_BAG...)
inline Model buildProp(Prop p) {
  Builder b;
  switch (p) {
    case Prop::Bag: {  // bolsa de deporte, en la izquierda
      const V3 c{.235f, .60f, .02f};
      b.mat = plainMat(rgb(58, 60, 64));
      const float z[5] = {-.25f, -.20f, 0, .20f, .25f}, r[5] = {.05f, .115f, .125f, .115f, .05f};
      for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 7; ++k) {
          const float a = 2 * PI * (float)k / 7, d = 2 * PI * (float)(k + 1) / 7;
          auto P = [&](int j, float t) { return c + V3{cosf(t) * r[j] * .8f, sinf(t) * r[j], z[j]}; };
          b.quad(P(i, a), P(i, d), P(i + 1, d), P(i + 1, a), {0, 0}, {.3f, 0}, {.3f, .3f}, {0, .3f});
          b.quad(P(i + 1, a), P(i + 1, d), P(i, d), P(i, a), {0, 0}, {.3f, 0}, {.3f, .3f}, {0, .3f});
        }
      b.mat = plainMat(rgb(196, 170, 130));
      b.box(c + V3{0, .127f, 0}, {.02f, .012f, .34f});
      b.mat = plainMat(rgb(26, 27, 30));
      for (float s : {-.11f, .11f}) b.tube(c + V3{0, .11f, s}, {.222f, .80f, .02f}, .010f, .010f, 4, false, false);
      break;
    }
    case Prop::Pad:  // libreta con tapa, en la izquierda
      b.mat = plainMat(rgb(40, 38, 40)), b.box(kPalmL + V3{-.01f, -.05f, .010f}, {.10f, .15f, .012f});
      b.mat = plainMat(rgb(236, 236, 234)), b.box(kPalmL + V3{-.01f, -.05f, .020f}, {.09f, .14f, .008f});
      break;
    case Prop::Cup:
      b.mat = plainMat(rgb(170, 52, 50)), b.tube(kPalmR + V3{.015f, -.02f, -.04f}, kPalmR + V3{.015f, -.02f, .085f}, .027f, .032f, 7, true, false);
      b.mat = plainMat(rgb(236, 236, 234)), b.tube(kPalmR + V3{.015f, -.02f, .085f}, kPalmR + V3{.015f, -.02f, .095f}, .033f, .030f, 7, false, true);
      break;
    case Prop::Food:
      b.mat = plainMat(rgb(196, 170, 130)), b.tube(kPalmR + V3{.012f, -.05f, .012f}, kPalmR + V3{.012f, -.05f, .032f}, .045f, .030f, 8, true, true);
      b.mat = plainMat(rgb(112, 74, 48)), b.tube(kPalmR + V3{.012f, -.05f, .000f}, kPalmR + V3{.012f, -.05f, .012f}, .047f, .047f, 8, false, false);
      b.mat = plainMat(rgb(196, 170, 130)), b.tube(kPalmR + V3{.012f, -.05f, -.018f}, kPalmR + V3{.012f, -.05f, .000f}, .042f, .045f, 8, true, false);
      break;
    case Prop::Remote:
      b.mat = plainMat(rgb(34, 35, 38)), b.box(kPalmR + V3{.012f, -.055f, .010f}, {.040f, .150f, .020f});
      b.mat = plainMat(rgb(170, 52, 50)), b.box(kPalmR + V3{.012f, -.110f, .022f}, {.012f, .012f, .006f});
      break;
    case Prop::Cash:
      b.mat = plainMat(rgb(150, 154, 160)), b.box(kPalmR + V3{.010f, -.055f, .006f}, {.066f, .145f, .016f});
      b.mat = plainMat(rgb(226, 222, 212)), b.box(kPalmR + V3{.010f, -.055f, .007f}, {.068f, .030f, .018f});
      break;
    default:  // cartera
      b.mat = plainMat(rgb(112, 74, 48)), b.box(kPalmR + V3{.010f, -.055f, .006f}, {.085f, .105f, .022f});
      break;
  }
  return b.finish(40);
}
// Lo que se le ha caido a alguien: cartera, telefono y un par de billetes. Origen en el suelo.
inline Model buildDropped() {
  Builder b;
  b.mat = plainMat(rgb(112, 74, 48)), b.box({0, .018f, 0}, {.12f, .030f, .095f}, .4f, Builder::SKIP_NY);
  b.mat = plainMat(rgb(26, 27, 30)), b.box({.19f, .010f, .07f}, {.075f, .014f, .150f}, .9f, Builder::SKIP_NY);
  b.mat = plainMat(rgb(150, 154, 160)), b.quad({.157f, .0185f, .135f}, {.223f, .0185f, .135f}, {.223f, .0185f, .005f}, {.157f, .0185f, .005f});
  b.mat = plainMat(rgb(150, 154, 160));
  b.quad({-.20f, .008f, .13f}, {-.06f, .008f, .17f}, {-.04f, .008f, .10f}, {-.18f, .008f, .06f}), b.quad({-.17f, .012f, -.05f}, {-.05f, .012f, -.10f}, {-.08f, .012f, -.17f}, {-.20f, .012f, -.12f});
  return b.finish(40);
}
// Puerta de local de dos hojas. Hueco: marco y fondo oscuro, con el origen en el centro del umbral y mirando a -Z (a la calle).
inline Model buildDoorway() {
  Builder b;
  const float w = 1.02f, h = 2.34f;
  b.mat = plainMat(rgb(26, 27, 30));
  b.quad({w, 0, -.02f}, {-w, 0, -.02f}, {-w, h, -.02f}, {w, h, -.02f});
  b.mat = plainMat(rgb(60, 62, 68));  // un poco de suelo, para que el fondo no sea un agujero plano
  b.quad({w, 0, -.024f}, {-w, 0, -.024f}, {-w * .72f, .34f, -.024f}, {w * .72f, .34f, -.024f});
  b.mat = plainMat(rgb(226, 222, 212));
  for (float s : {-1.f, 1.f}) b.box({s * (w + .05f), h / 2, -.05f}, {.10f, h, .14f}, 0, Builder::SKIP_NY | Builder::SKIP_PZ);
  b.box({0, h + .06f, -.05f}, {2 * w + .20f, .12f, .14f}, 0, Builder::SKIP_PZ);
  return b.finish(40);
}
// Hoja: bisagra en x = 0, hacia +X. Cristal con marco; se ve por las dos caras.
inline Model buildDoorLeaf() {
  Builder b;
  const float w = 1.f, h = 2.30f;
  Mat frame = plainMat(rgb(60, 62, 68)), glass = plainMat(rgb(150, 154, 160)), bar = plainMat(rgb(226, 222, 212));
  b.mat = frame;
  b.box({.05f, h / 2, 0}, {.10f, h, .045f}, 0, Builder::SKIP_NY), b.box({w - .05f, h / 2, 0}, {.10f, h, .045f}, 0, Builder::SKIP_NY);
  b.box({w / 2, .13f, 0}, {w - .2f, .26f, .045f}, 0, Builder::SKIP_NY | Builder::SKIP_PX | Builder::SKIP_NX), b.box({w / 2, h - .06f, 0}, {w - .2f, .12f, .045f}, 0, Builder::SKIP_PX | Builder::SKIP_NX);
  b.mat = glass;
  b.quad({w - .1f, .26f, 0}, {.1f, .26f, 0}, {.1f, h - .12f, 0}, {w - .1f, h - .12f, 0}), b.quad({.1f, .26f, 0}, {w - .1f, .26f, 0}, {w - .1f, h - .12f, 0}, {.1f, h - .12f, 0});
  b.mat = bar;
  for (float s : {-1.f, 1.f}) b.box({w - .13f, 1.08f, s * .06f}, {.03f, .46f, .03f});
  return b.finish(40);
}
}  // namespace gp4
