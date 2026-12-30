#pragma once
// Helicoptero de la policia, por piezas: fuselaje con el hueco de las puertas y la cabina a la vista, puerta corrediza, rotor principal, rotor de
// cola, faro y un metro de cuerda. Modelo inventado, sin parecido buscado con ninguno real. Solo usa colores que ya tienen otros objetos.
//
// Espacio: +Z al frente, el origen en el centro de la cabina. Lo coloca game/crime/helicoptero, que usa estas mismas medidas (kHeli).
#include "../game/crime/helicoptero_medidas.h"
#include "gp4/model.h"
namespace gp4 {
namespace heli_modelo {
inline Mat liso(uint16_t c, uint8_t em = 0) { Mat m; m.color = c, m.em = em, m.unlit = em == EM_ALWAYS; return m; }
struct Aro { float z, cy, rx, ry; };
// Seccion algo cuadrada: k en [0, n), empieza en el costado derecho y sube
inline V3 punto(const Aro& a, int k, int n) {
  const float t = 2 * PI * ((float)k + .5f) / (float)n, c = cosf(t), s = sinf(t);
  auto q = [](float v) { return (v < 0 ? -1.f : 1.f) * powf(fabsf(v), .72f); };
  return {q(c) * a.rx, a.cy + q(s) * a.ry, a.z};
}
}  // namespace heli_modelo
inline Model buildHeli(int lod) {
  using namespace heli_modelo;
  Builder b;
  const uint16_t BLANCO = rgb(238, 238, 236), AZUL = rgb(44, 62, 118), CRISTAL = rgb(40, 44, 54), ACERO = rgb(150, 154, 160), OSCURO = rgb(26, 27, 30), GRIS = rgb(96, 100, 108);
  const Aro A[] = {{-5.7f, .74f, .10f, .13f}, {-4.0f, .60f, .19f, .21f}, {-2.5f, .46f, .33f, .36f}, {-1.75f, .26f, .74f, .72f}, {-1.05f, .04f, 1.04f, 1.02f}, {kHeli.puertaZ0, 0, 1.08f, 1.06f}, {kHeli.puertaZ1, 0, 1.08f, 1.06f},
                   {1.35f, -.05f, 1.02f, .98f}, {2.05f, -.18f, .82f, .76f}, {2.62f, -.32f, .50f, .46f}, {2.95f, -.40f, .16f, .16f}};
  static const int TODO[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, POCO[] = {0, 2, 3, 4, 7, 8, 10};
  const int n = lod == 0 ? 12 : lod == 1 ? 8 : 6, m = lod < 1 ? 11 : 7;
  for (int i = 0; i + 1 < m; ++i) {
    const Aro &p = A[lod < 1 ? TODO[i] : POCO[i]], &q = A[lod < 1 ? TODO[i + 1] : POCO[i + 1]];
    const bool cabina = lod < 1 && p.z == kHeli.puertaZ0;   // de lejos, sin hueco: las puertas no se dibujan
    for (int k = 0; k < n; ++k) {
      const V3 a = punto(p, k, n), d = punto(p, k + 1, n), e = punto(q, k + 1, n), f = punto(q, k, n), c = (a + d + e + f) * .25f;
      if (cabina && fabsf(c.x) > .72f) continue;   // ahi van las puertas
      const bool vidrio = c.z > .8f && c.z < 2.72f && c.y > .12f - .28f * (c.z - .8f);
      b.mat = liso(vidrio ? CRISTAL : c.y < -.30f || c.z < -3.2f ? AZUL : BLANCO);
      b.quad(a, d, e, f);
    }
  }
  if (lod < 1) {                                 // interior: suelo, techo, mamparo y banco corrido
    const float z0 = kHeli.puertaZ0, z1 = kHeli.puertaZ1, w = 1.0f, y0 = kHeli.suelo, y1 = .70f;
    b.mat = liso(GRIS), b.quad({-w, y0, z1}, {w, y0, z1}, {w, y0, z0}, {-w, y0, z0});
    b.mat = liso(OSCURO), b.quad({-w, y1, z0}, {w, y1, z0}, {w, y1, z1}, {-w, y1, z1});
    b.quad({-w, y0, z0}, {w, y0, z0}, {w, y1, z0}, {-w, y1, z0}), b.quad({w, y0, z1}, {-w, y0, z1}, {-w, y1, z1}, {w, y1, z1});
    b.mat = liso(AZUL), b.box({0, y0 + .20f, z0 + .22f}, {1.5f, .40f, .40f}, 0, Builder::SKIP_NY);
    for (float s : {-1.f, 1.f}) b.mat = liso(ACERO), b.box({s * 1.07f, .74f, (z0 + z1) / 2}, {.09f, .06f, z1 - z0 + 1.2f}), b.box({s * 1.09f, y0 - .03f, (z0 + z1) / 2}, {.10f, .06f, z1 - z0 + 1.2f});   // guias
  }
  // Carenado del motor, mastil y tubo de escape
  b.mat = liso(BLANCO), b.box({0, 1.18f, -.55f}, {.95f, .52f, 2.1f}, 0, Builder::SKIP_NY);
  if (lod < 1) {
    b.mat = liso(CRISTAL), b.box({0, 1.18f, .54f}, {.62f, .30f, .06f});
    b.mat = liso(ACERO), b.tube({0, 1.4f, kHeli.rotorZ}, {0, kHeli.rotorY, kHeli.rotorZ}, .10f, .07f, 6, false, false);
    for (float s : {-1.f, 1.f}) b.mat = liso(GRIS), b.tube({s * .28f, 1.16f, -1.5f}, {s * .40f, 1.22f, -1.95f}, .13f, .13f, 6, false, true);
  }
  // Cola: deriva, planos y quilla
  b.mat = liso(AZUL), b.box({0, 1.28f, -5.55f}, {.09f, 1.35f, .62f}), b.box({0, .28f, -5.55f}, {.08f, .62f, .46f});
  b.mat = liso(BLANCO), b.box({0, .66f, -4.75f}, {2.0f, .06f, .46f});
  for (float s : {-1.f, 1.f}) b.box({s * 1.0f, .72f, -4.75f}, {.05f, .50f, .50f});
  if (lod == 1) b.mat = liso(ACERO), b.box({0, 1.6f, kHeli.rotorZ}, {.12f, .5f, .12f});
  // Patines
  b.mat = liso(OSCURO);
  const int g = lod == 0 ? 5 : 4;
  for (float s : {-1.f, 1.f}) {
    const float x = s * kHeli.patinX, y = kHeli.patinY;
    b.tube({x, y, -1.6f}, {x, y, 1.75f}, .045f, .045f, g, true, true);
    if (lod < 2) b.tube({x, y, 1.75f}, {x, y + .22f, 2.05f}, .045f, .035f, g, false, true);
    for (float z : {-.95f, .95f}) b.tube({s * .62f, -.86f, z}, {x, y, z}, .04f, .04f, g, false, false);
  }
  if (lod < 1) {
    // Camara giroscopica bajo el morro, antenas y luces fijas de posicion
    b.mat = liso(OSCURO), b.tube({0, -1.18f, 1.9f}, {0, -.86f, 1.9f}, .17f, .15f, 7, true, false);
    b.mat = liso(CRISTAL), b.box({0, -1.05f, 2.05f}, {.16f, .13f, .06f});
    b.mat = liso(OSCURO), b.box({0, .92f, 1.55f}, {.03f, .30f, .10f}), b.box({0, -.98f, -.9f}, {.03f, .22f, .12f});
    b.mat = liso(rgb(240, 40, 44), EM_ALWAYS), b.box({-1.02f, .98f, -4.75f}, {.06f, .06f, .12f}), b.box({0, 1.98f, -5.6f}, {.08f, .06f, .14f});
    b.mat = liso(rgb(120, 250, 170), EM_ALWAYS), b.box({1.02f, .98f, -4.75f}, {.06f, .06f, .12f});
    b.mat = liso(AZUL);                          // franja del costado
    for (float s : {-1.f, 1.f}) b.box({s * .70f, .42f, -2.05f}, {.05f, .16f, .9f}, 0, s > 0 ? Builder::SKIP_NX : Builder::SKIP_PX);
  }
  return b.finish(42);
}
// Puerta derecha, centrada en su hueco: la izquierda es la misma girada media vuelta
inline Model buildHeliDoor() {
  using namespace heli_modelo;
  Builder b;
  const float h = (kHeli.puertaZ1 - kHeli.puertaZ0) / 2;
  const Aro p{-h, 0, 1.10f, 1.06f}, q{h, 0, 1.10f, 1.06f};
  for (int k = 0; k < 12; ++k) {
    const V3 a = punto(p, k, 12), d = punto(p, k + 1, 12), e = punto(q, k + 1, 12), f = punto(q, k, 12), c = (a + d + e + f) * .25f;
    if (c.x < .72f) continue;
    b.mat = liso(c.y < -.30f ? rgb(44, 62, 118) : rgb(238, 238, 236)), b.quad(a, d, e, f), b.quad(f, e, d, a);
  }
  b.mat = liso(rgb(40, 44, 54)), b.box({1.105f, .24f, 0}, {.03f, .52f, h * 1.35f});
  b.mat = liso(rgb(26, 27, 30)), b.box({1.13f, -.16f, h * .72f}, {.05f, .05f, .20f});
  return b.finish(42);
}
inline Model buildHeliRotor(int lod) {           // cuatro palas; el centro, en el origen
  using namespace heli_modelo;
  Builder b;
  const float R = kHeli.rotorR;
  b.mat = liso(rgb(60, 62, 68)), b.tube({0, -.12f, 0}, {0, .10f, 0}, .20f, .15f, lod ? 5 : 8, false, true);
  for (int i = 0; i < 4; ++i) {
    b.xf = rotY(PI / 2 * (float)i);
    b.mat = liso(rgb(40, 44, 54)), b.box({R * .5f + .1f, .02f, 0}, {R - .2f, .035f, .27f});
    if (!lod) b.mat = liso(rgb(222, 180, 90)), b.box({R - .22f, .02f, 0}, {.30f, .042f, .275f});
  }
  return b.finish(30);
}
inline Model buildHeliDisc() {                   // lo que se ve cuando giran deprisa: un velo, y mas denso hacia las puntas
  Builder b;
  const float R = kHeli.rotorR;
  Mat m;
  m.color = rgb(96, 100, 108), m.alpha = 36, m.twoSided = true;
  b.mat = m;
  for (int i = 0; i < 16; ++i) {
    const float a = 2 * PI * (float)i / 16, c = 2 * PI * (float)(i + 1) / 16;
    b.quad({cosf(a) * R, 0, sinf(a) * R}, {cosf(c) * R, 0, sinf(c) * R}, {cosf(c) * R * .16f, 0, sinf(c) * R * .16f}, {cosf(a) * R * .16f, 0, sinf(a) * R * .16f});
  }
  return b.finish(30);
}
inline Model buildHeliTail() {                   // rotor de cola: gira en el plano YZ
  using namespace heli_modelo;
  Builder b;
  b.mat = liso(rgb(60, 62, 68)), b.tube({-.10f, 0, 0}, {.10f, 0, 0}, .09f, .09f, 6, true, true);
  b.mat = liso(rgb(40, 44, 54)), b.box({.06f, 0, 0}, {.03f, kHeli.colaR * 2, .13f}), b.box({.06f, 0, 0}, {.03f, .13f, kHeli.colaR * 2});
  return b.finish(30);
}
inline Model buildHeliLamp() {                   // faro orientable: alumbra hacia +Z
  using namespace heli_modelo;
  Builder b;
  b.mat = liso(rgb(26, 27, 30)), b.tube({0, 0, -.16f}, {0, 0, .14f}, .13f, .20f, 8, true, false);
  b.mat = liso(rgb(255, 240, 206), EM_ALWAYS), b.tube({0, 0, .13f}, {0, 0, .15f}, .185f, .185f, 8, false, true);
  return b.finish(30);
}
inline Model buildRope() {                       // un metro hacia abajo; se estira al dibujarla
  using namespace heli_modelo;
  Builder b;
  b.mat = liso(rgb(40, 44, 54)), b.tube({0, -1, 0}, {0, 0, 0}, .024f, .024f, 4, false, false);
  return b.finish(30);
}
}  // namespace gp4
