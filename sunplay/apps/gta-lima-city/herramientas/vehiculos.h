#pragma once
// Vehiculos que no existian en GTA VI TSE: mototaxi, coches de la Linea 1 y la rotulacion de la Policia Nacional sobre las patrullas de serie.
#include <functional>
#include "gp4/mesh.h"
#include "gp4/model.h"
#include "texturas_sjl.h"
#include "src/vagon.h"
namespace gp4 {
struct MototaxiSpec { float L, W, H, r, frontZ, rearZ; uint16_t paint, seat; int trim, deco, cargo; };
inline Model buildMototaxi(const MototaxiSpec& s, int lod) {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  Mat paint;
  paint.tex = T_PAINT, paint.color = s.paint, paint.matcap = true;
  Mat lamp = flat(rgb(236, 240, 244)), tail = flat(rgb(196, 26, 28)), glass, seat;
  lamp.unlit = tail.unlit = true;
  glass.tex = T_PAINT, glass.matcap = true, glass.color = lod ? rgb(58, 74, 84) : rgb(108, 134, 148), glass.alpha = lod ? 255 : 110;
  seat.tex = T_CLOTH, seat.color = s.seat;
  const Mat dark = flat(rgb(26, 27, 30)), fierro = flat(rgb(58, 60, 64));
  const uint16_t DE[5] = {rgb(240, 236, 226), rgb(222, 180, 62), rgb(206, 60, 54), rgb(60, 110, 176), rgb(40, 42, 48)};
  const float H2 = s.L / 2, W = s.W / 2, back = -H2, mid = H2 - 1.22f, front = H2 - .52f, y0 = s.r + .06f, belt = .86f, top = s.H - .05f;
  auto lado = [&](float x, V2 p0, V2 p1, V2 p2, V2 p3) {   // panel lateral: puntos (z, y), por fuera
    const V3 a{x, p0.v, p0.u}, c{x, p1.v, p1.u}, d{x, p2.v, p2.u}, e{x, p3.v, p3.u};
    x > 0 ? b.quad(a, c, d, e) : b.quad(c, a, e, d);
  };
  // Cabina de pasajeros: costados bajos, espaldar, techo
  b.mat = paint;
  for (float x : {W, -W}) {
    lado(x, {mid, y0}, {back + .04f, y0}, {back, belt}, {mid - .10f, belt});
    if (lod < 2) { b.mat = flat(DE[s.trim]); lado(x * 1.006f, {mid - .02f, y0 + .22f}, {back + .02f, y0 + .22f}, {back + .01f, y0 + .34f}, {mid - .05f, y0 + .34f}); b.mat = paint; }
  }
  b.quad({W, y0, back + .04f}, {-W, y0, back + .04f}, {-W, belt, back}, {W, belt, back});
  b.quad({W, belt, back}, {-W, belt, back}, {-W * .92f, top - .05f, back + .14f}, {W * .92f, top - .05f, back + .14f});
  b.quad({-W, y0, back + .04f}, {W, y0, back + .04f}, {W, y0, mid}, {-W, y0, mid});   // piso
  b.mat = s.deco & 1 ? flat(DE[(s.trim + 1) % 5]) : paint;                             // techo de lona o de fibra
  b.quad({-W * .94f, top, front - .10f}, {W * .94f, top, front - .10f}, {W * .94f, top, back + .12f}, {-W * .94f, top, back + .12f});
  for (float x : {W * .94f, -W * .94f}) lado(x, {front - .10f, top - .09f}, {back + .12f, top - .09f}, {back + .12f, top}, {front - .10f, top});
  b.quad({-W * .94f, top - .09f, front - .10f}, {W * .94f, top - .09f, front - .10f}, {W * .94f, top, front - .10f}, {-W * .94f, top, front - .10f});
  if (lod < 2) {
    b.mat = glass;                                                                     // luna trasera y parabrisas
    b.quad({W * .60f, belt + .16f, back + .025f}, {-W * .60f, belt + .16f, back + .025f}, {-W * .55f, top - .20f, back + .095f}, {W * .55f, top - .20f, back + .095f});
  } else b.mat = glass;
  b.quad({-W * .66f, 1.02f, front + .06f}, {W * .66f, 1.02f, front + .06f}, {W * .80f, top - .08f, front - .10f}, {-W * .80f, top - .08f, front - .10f});
  if (lod == 0) b.quad({W * .66f, 1.02f, front + .06f}, {-W * .66f, 1.02f, front + .06f}, {-W * .80f, top - .08f, front - .10f}, {W * .80f, top - .08f, front - .10f});
  // Tubos del armazon
  b.mat = fierro;
  const float t = .022f;
  const int seg = lod ? 3 : 5;
  if (lod < 2) for (float x : {W * .92f, -W * .92f}) {
    b.tube({x, y0, mid}, {x, top - .04f, mid + .06f}, t, t, seg, false, false), b.tube({x * .86f, .98f, front + .02f}, {x, top - .06f, front - .12f}, t, t, seg, false, false);
    b.tube({x, y0, mid}, {x * .80f, .62f, front - .06f}, t, t, seg, false, false);
    if (lod == 0) b.tube({x, belt + .02f, back + .10f}, {x, belt + .02f, mid}, t, t, seg, false, false);
  }
  // Delantera: tanque, asiento del conductor, guardafango y faro
  b.mat = paint;
  b.box({0, .74f, H2 - .82f}, {.28f, .20f, .46f}, 0, Builder::SKIP_NY);
  b.box({0, s.r * 2 + .06f, s.frontZ}, {.16f, .05f, .52f});
  b.quad({-W * .62f, .52f, front + .10f}, {W * .62f, .52f, front + .10f}, {W * .66f, 1.02f, front + .06f}, {-W * .66f, 1.02f, front + .06f});
  b.quad({W * .62f, .52f, front + .10f}, {-W * .62f, .52f, front + .10f}, {-W * .66f, 1.02f, front + .06f}, {W * .66f, 1.02f, front + .06f});
  b.mat = seat, b.box({0, .80f, H2 - 1.22f}, {.34f, .10f, .52f});
  b.box({0, .58f, back + .40f}, {W * 1.7f, .12f, .46f}), b.quad({W * .85f, .60f, back + .16f}, {W * .85f, 1.14f, back + .12f}, {-W * .85f, 1.14f, back + .12f}, {-W * .85f, .60f, back + .16f});
  b.mat = dark;
  b.box({0, .46f, H2 - 1.05f}, {.26f, .34f, .60f});
  if (lod < 2) {
    b.tube({0, s.r, s.frontZ}, {0, .98f, front - .02f}, .035f, .03f, seg, false, false);
    b.tube({-.34f, 1.00f, front - .12f}, {.34f, 1.00f, front - .12f}, .016f, .016f, seg, true, true);
    b.box({0, y0 - .05f, back + .5f}, {W * 1.5f, .06f, .09f});
    if (s.cargo & 1) for (float x : {-W * .7f, W * .7f}) b.box({x, top + .06f, (front + back) / 2}, {.03f, .10f, s.L * .55f});   // parrilla
    b.mat = flat(DE[s.trim]);
    if (s.cargo & 2) b.box({0, top + .10f, front - .12f}, {.62f, .16f, .03f});          // cartel de la asociacion
  }
  b.mat = lamp, b.box({0, .84f, front + .13f}, {.17f, .15f, .06f}, 0, Builder::SKIP_NZ);
  b.mat = tail;
  for (float x : {W * .82f, -W * .82f}) b.box({x, .62f, back - .005f}, {.10f, .14f, .04f}, 0, Builder::SKIP_PZ);
  if (lod == 2) {                                                                      // lejos, las ruedas van en la malla
    b.mat = dark;
    auto rueda = [&](float x, float z) { const float r = s.r; for (float k : {x - .045f, x + .045f}) { const float g = k > x ? 1.f : -1.f; const V3 a{k, 0, z + r * .5f}, c{k, 0, z - r * .5f}, d{k, r, z - r}, e{k, r * 2, z - r * .5f}, f{k, r * 2, z + r * .5f}, h{k, r, z + r}; g > 0 ? (b.quad(a, c, d, h), b.quad(h, d, e, f)) : (b.quad(c, a, h, d), b.quad(d, h, f, e)); } };
    rueda(0, s.frontZ), rueda(W - .10f, s.rearZ), rueda(-W + .10f, s.rearZ);
  }
  return b.finish(34);
}
// Policia Nacional: la franja azul de las patrullas de serie pasa a verde y lleva POLICIA en los costados y en el capo
inline void rotulaPNP(Model& m, int16_t tex, float L, float W, float belt, float hoodZ0, float hoodZ1, float hoodY, float zm, int lod) {
  for (Part& p : m.parts) if (p.mat.tex < 0 && p.mat.color == rgb(28, 62, 140)) p.mat.color = rgb(20, 92, 58);
  if (lod > 1) return;
  Builder b;
  b.mat.tex = tex;
  const float h = .24f, w = 1.9f, y = belt - .36f, x = W / 2 + .022f;
  b.quad({x, y, zm + w / 2}, {x, y, zm - w / 2}, {x, y + h, zm - w / 2}, {x, y + h, zm + w / 2});
  b.quad({-x, y, zm - w / 2}, {-x, y, zm + w / 2}, {-x, y + h, zm + w / 2}, {-x, y + h, zm - w / 2});
  (void)L;
  const float a = W * .34f, zc = (hoodZ0 + hoodZ1) / 2;
  b.quad({-a, hoodY, zc + .15f}, {a, hoodY, zc + .15f}, {a, hoodY + .03f, zc - .15f}, {-a, hoodY + .03f, zc - .15f}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
  for (const Part& p : b.finish(40).parts) m.parts.push_back(p);
}
// ---- Linea 1 -------------------------------------------------------------------------------------------------------------------------------
// Un coche de lejos, con los costados pintados. Origen 0,35 m sobre el carril; el piso de viajeros, a 0,70 m. `punta`: con cabina de conduccion hacia +Z. Medidas publicadas: Alstom Metropolis 9000,
// 102 m de tren, 2,71 de ancho y 3,86 de alto; AnsaldoBreda MB-300 (`rojo`), 107, 2,85 y 3,67. La forma del frente, los equipos y el reparto de puertas (cuatro
// por costado) son estimados
inline Model buildTren(const Extras& e, bool punta, int lod, bool rojo = false) {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  const float W = rojo ? 1.425f : 1.355f, H = rojo ? 3.32f : 3.51f, L = rojo ? 17.5f : 16.7f, z0 = -L / 2, z1 = L / 2, y0 = .10f, cab = punta ? (rojo ? .75f : 1.55f) : 0, zc = z1 - cab;
  const uint16_t claro = rojo ? rgb(206, 208, 210) : rgb(236, 240, 240), marca = rojo ? rgb(190, 44, 46) : rgb(62, 154, 84), negro = rgb(24, 26, 30), techo = rgb(176, 180, 184), bajo = rgb(58, 62, 68);
  // Seccion: faldon metido, costado casi recto, hombro y techo. v de la textura, segun la altura
  const float hs = H - .38f, Y[4] = {y0, 1.05f, 2.35f, hs}, X[4] = {W * .955f, W, W * .985f, W * .90f}, xh = W * .62f;
  Mat lado;
  lado.tex = rojo ? e.tren2 : e.tren, b.mat = lado;
  const float u1 = 1 - cab / L;
  const int f0 = lod == 2 ? 3 : 1;
  for (int i = 0; i < 3; i += f0) {
    const int j = i + f0;
    const float va = 1 - (Y[i] - y0) / (hs - y0), vb = fmaxf(.015f, 1 - (Y[j] - y0) / (hs - y0));
    b.quad({X[i], Y[i], zc}, {X[i], Y[i], z0}, {X[j], Y[j], z0}, {X[j], Y[j], zc}, {2 - 2 * u1, va}, {2, va}, {2, vb}, {2 - 2 * u1, vb});
    b.quad({-X[i], Y[i], z0}, {-X[i], Y[i], zc}, {-X[j], Y[j], zc}, {-X[j], Y[j], z0}, {0, va}, {2 * u1, va}, {2 * u1, vb}, {0, vb});
  }
  b.mat = flat(techo);
  b.quad({X[3], hs, zc}, {X[3], hs, z0}, {xh, H, z0}, {xh, H, zc}), b.quad({-X[3], hs, z0}, {-X[3], hs, zc}, {-xh, H, zc}, {-xh, H, z0});
  b.quad({-xh, H, zc}, {xh, H, zc}, {xh, H, z0}, {-xh, H, z0});
  auto testero = [&](float z, float s) {         // cara plana de un extremo sin cabina, y el fuelle por el que se pasa de un coche a otro
    b.mat = flat(claro);
    auto q = [&](V3 p, V3 o, V3 c, V3 d) { s > 0 ? b.quad(p, o, c, d) : b.quad(o, p, d, c); };
    q({-X[0], y0, z}, {X[0], y0, z}, {X[2], hs, z}, {-X[2], hs, z}), q({-X[3], hs, z}, {X[3], hs, z}, {xh, H, z}, {-xh, H, z});
    if (lod < 2) b.mat = flat(rgb(44, 46, 52)), b.box({0, 1.72f, z + s * .14f}, {1.75f, 2.2f, .34f}, 0, s > 0 ? Builder::SKIP_NZ : Builder::SKIP_PZ);
  };
  testero(z0, -1);
  if (!punta) testero(z1, 1);
  else if (rojo) {                               // MB-300: frente plano, dos lunas negras y puerta de emergencia en medio
    const float yb = 1.62f, yt = 2.75f, zf = z1, x1 = W * .90f;
    b.mat = flat(marca);
    b.quad({X[0], y0, zf - .12f}, {X[0], y0, zc}, {W, yb, zc}, {x1, yb, zf}), b.quad({-X[0], y0, zc}, {-X[0], y0, zf - .12f}, {-x1, yb, zf}, {-W, yb, zc});
    b.quad({-X[0], y0, zf - .12f}, {X[0], y0, zf - .12f}, {x1, yb, zf}, {-x1, yb, zf});
    b.mat = flat(claro);
    b.quad({x1, yb, zf}, {W, yb, zc}, {X[2], hs, zc}, {x1, yt, zf - .22f}), b.quad({-W, yb, zc}, {-x1, yb, zf}, {-x1, yt, zf - .22f}, {-X[2], hs, zc});
    b.quad({-x1, yb, zf}, {x1, yb, zf}, {x1, yt, zf - .22f}, {-x1, yt, zf - .22f});
    b.quad({-x1, yt, zf - .22f}, {x1, yt, zf - .22f}, {X[3], hs, zc}, {-X[3], hs, zc}), b.quad({-X[3], hs, zc}, {X[3], hs, zc}, {xh, H, zc}, {-xh, H, zc});
    b.mat = flat(negro);
    for (float s : {1.f, -1.f}) { const float a = s > 0 ? .40f : -x1 + .08f, c = s > 0 ? x1 - .08f : -.40f; b.quad({a, yb + .06f, zf + .01f}, {c, yb + .06f, zf + .01f}, {c, yt - .08f, zf - .20f}, {a, yt - .08f, zf - .20f}); }
    if (lod < 2) b.mat = flat(marca), b.quad({-.32f, y0 + .5f, zf - .02f}, {.32f, y0 + .5f, zf - .02f}, {.32f, yt - .05f, zf - .19f}, {-.32f, yt - .05f, zf - .19f});
    Mat luz = flat(rgb(244, 246, 236));
    luz.unlit = true, b.mat = luz;
    if (lod < 2) for (float x : {-.92f, .92f}) b.box({x, 1.18f, zf + .0f}, {.34f, .22f, .06f}, 0, Builder::SKIP_NZ);
  } else {                                       // Metropolis 9000: morro redondeado en tres paños, luna negra envolvente que sube hasta el techo y labio verde
    const float yb = 1.30f, yt = H - .42f, xc = W * .52f, xl = W * .94f, zl = z1 - .42f, zs = zc + .28f;
    const V3 a0{-xc, y0, z1 - .10f}, a1{xc, y0, z1 - .10f}, b0{-xc, yb, z1}, b1{xc, yb, z1}, l0{-xl, y0, zl - .06f}, l1{xl, y0, zl - .06f}, m0{-xl, yb, zl}, m1{xl, yb, zl};
    const V3 t0{-xc * .92f, yt, zs}, t1{xc * .92f, yt, zs}, s0{-xl * .93f, yt - .12f, zc + .10f}, s1{xl * .93f, yt - .12f, zc + .10f};
    b.mat = flat(marca);
    b.quad(a0, a1, b1, b0), b.quad(a1, l1, m1, b1), b.quad(l0, a0, b0, m0);
    b.quad(l1, {X[0], y0, zc}, {W, yb, zc}, m1), b.quad({-X[0], y0, zc}, l0, m0, {-W, yb, zc});
    b.mat = flat(negro);
    b.quad(b0, b1, t1, t0), b.quad(b1, m1, s1, t1), b.quad(m0, b0, t0, s0);
    b.mat = flat(claro);
    b.quad(m1, {W, yb, zc}, {X[2], hs, zc}, s1), b.quad({-W, yb, zc}, m0, s0, {-X[2], hs, zc});
    b.quad(t0, t1, {xh, H, zc}, {-xh, H, zc}), b.quad(t1, s1, {X[3], hs, zc}, {xh, H, zc}), b.quad(s0, t0, {-xh, H, zc}, {-X[3], hs, zc});
    if (lod < 2) {
      Mat luz = flat(rgb(246, 248, 240));
      luz.unlit = true, b.mat = luz;
      b.quad({xc * .55f, .92f, z1 - .015f}, {xc, .92f, z1 - .015f}, {xc, 1.10f, z1 + .012f}, {xc * .55f, 1.10f, z1 + .012f}), b.quad({-xc, .92f, z1 - .015f}, {-xc * .55f, .92f, z1 - .015f}, {-xc * .55f, 1.10f, z1 + .012f}, {-xc, 1.10f, z1 + .012f});
      Mat led = flat(rgb(255, 176, 60));                                               // el destino, en letras luminosas
      led.unlit = true, b.mat = led;
      const float k = .80f, y = mix(yb, yt, k), z = mix(z1, zs, k) + .02f;
      for (int i = 0; i < 7; ++i) b.quad({-.40f + .115f * (float)i, y, z}, {-.32f + .115f * (float)i, y, z}, {-.32f + .115f * (float)i, y + .10f, z - .045f}, {-.40f + .115f * (float)i, y + .10f, z - .045f});
      b.mat = flat(negro), b.box({0, .34f, z1 + .06f}, {.42f, .26f, .36f}, 0, Builder::SKIP_NZ);   // enganche
    }
  }
  if (lod < 2) {
    b.mat = flat(bajo);
    for (float z : {6.1f, -6.1f}) {              // bogies: bastidor y cuatro ruedas
      for (float x : {-.98f, .98f}) b.box({x, .06f, z}, {.16f, .30f, 2.7f});
      if (lod == 0) for (float x : {-.76f, .76f}) for (float o : {-1.05f, 1.05f}) b.tube({x - .06f, .08f, z + o}, {x + .06f, .08f, z + o}, .42f, .42f, 10, true, true);
      else for (float x : {-.76f, .76f}) b.box({x, .0f, z}, {.12f, .55f, 2.4f});
    }
    for (float z : {-2.6f, .4f, 2.9f}) b.box({0, -.02f, z}, {2.2f, .50f, z == .4f ? 2.0f : 1.7f}, 0, Builder::SKIP_PY);   // equipos bajo el piso
    b.mat = flat(rgb(196, 200, 202));
    for (float z : {3.9f, -3.9f}) b.box({0, H + .13f, z}, {1.55f, .26f, 3.3f}, 0, Builder::SKIP_NY);   // climatizacion
    if (punta && lod == 0) {                     // pantografo
      b.mat = flat(rgb(70, 72, 78));
      for (float x : {-.45f, .45f}) b.tube({x, H + .04f, -1.5f}, {x * .8f, H + .72f, .2f}, .03f, .03f, 4, false, false), b.tube({x * .8f, H + .72f, .2f}, {x * .5f, H + 1.18f, -1.0f}, .025f, .025f, 4, false, false);
      b.box({0, H + 1.20f, -1.0f}, {1.7f, .05f, .26f}), b.box({0, H + .05f, -1.1f}, {1.3f, .08f, 1.4f}, 0, Builder::SKIP_NY);
    }
  }
  return b.finish(30);
}
// ---- El tren de cerca: carroceria con sus huecos, hojas de puerta que se mueven, cristal por el que se ve e interior entero. Medidas comunes con el juego: src/vagon.h ----
namespace tren {
using namespace vagon;
inline Mat liso(uint16_t c) { Mat m; m.color = c; return m; }
inline Mat cristal() { Mat m; m.color = rgb(150, 186, 196), m.alpha = 44, m.twoSided = true; return m; }   // poco tinte: se ve la ciudad desde dentro y los pasajeros desde fuera
// Ventanas entre puerta y puerta: de donde a donde
constexpr float kV0 = 1.50f, kV1 = 2.46f;
constexpr Banco kVentana[5] = {{-8.05f, -6.98f}, {-5.12f, -2.98f}, {-1.12f, 1.12f}, {2.98f, 5.12f}, {6.98f, 8.05f}};
}  // namespace tren
// La caja por fuera, sin las hojas de las puertas. lod: 0 cerca, 1 a media distancia
inline Model buildTrenCaja(bool punta, int lod, bool rojo) {
  using namespace tren;
  Builder b;
  const float W = rojo ? 1.425f : 1.355f, H = rojo ? 3.32f : 3.51f, L = rojo ? 17.5f : 16.7f, z0 = -L / 2, z1 = L / 2, y0 = .10f, cab = punta ? (rojo ? 1.90f : 1.57f) : 0, zc = z1 - cab;
  const uint16_t claro = rojo ? rgb(206, 208, 210) : rgb(238, 242, 242), marca = rojo ? rgb(190, 44, 46) : rgb(84, 184, 52), negro = rgb(26, 28, 32), techo = rgb(150, 154, 158), bajo = rgb(58, 62, 68);
  const float hs = H - .38f, xh = W * .62f, X1 = W * .985f, X2 = W * .90f, yd = kPiso + kDintel;
  const int nv = punta ? 4 : 5;
  for (float s : {1.f, -1.f}) {
    // Un pano del costado entre dos alturas; por fuera siempre
    auto pano = [&](float a, float c, float ya, float xa, float yb, float xb) { s > 0 ? b.quad({xa, ya, c}, {xa, ya, a}, {xb, yb, a}, {xb, yb, c}) : b.quad({-xa, ya, a}, {-xa, ya, c}, {-xb, yb, c}, {-xb, yb, a}); };
    b.mat = liso(bajo), pano(z0, zc, y0, W * .955f, .52f, W * .98f);                  // faldon
    b.mat = liso(rojo ? marca : claro);
    float a = z0;
    for (int k = 0; k <= kPuertas; ++k) {                                            // bajo las ventanas, de puerta a puerta
      const float c = k < kPuertas ? kPuerta[k] - kAnchoHoja : zc;
      if (c > a) pano(a, c, .52f, W * .98f, kV0, W);
      a = k < kPuertas ? kPuerta[k] + kAnchoHoja : zc;
    }
    b.mat = liso(claro);
    a = z0;
    for (int k = 0; k < nv; ++k) { pano(a, kVentana[k].z0, kV0, W, kV1, X1); a = kVentana[k].z1; if (k < nv - 1 || !punta) { const float p0 = k < kPuertas ? kPuerta[k] - kAnchoHoja : zc, p1 = k < kPuertas ? kPuerta[k] + kAnchoHoja : zc; if (k < kPuertas) pano(a, p0, kV0, W, kV1, X1), a = p1; } }
    if (punta) { pano(a, kPuerta[3] - kAnchoHoja, kV0, W, kV1, X1), pano(kPuerta[3] + kAnchoHoja, zc, kV0, W, kV1, X1); } else pano(a, zc, kV0, W, kV1, X1);
    a = z0;
    for (int k = 0; k <= kPuertas; ++k) { const float c = k < kPuertas ? kPuerta[k] - kAnchoHoja : zc; pano(a, c, kV1, X1, yd, X1); a = k < kPuertas ? kPuerta[k] + kAnchoHoja : zc; }
    pano(z0, zc, yd, X1, hs - .16f, X2 + .012f);
    b.mat = liso(marca), pano(z0, zc, hs - .16f, X2 + .012f, hs, X2);                 // filete a lo largo del techo
    b.mat = liso(negro);                                                             // marco de cada ventana y de cada vano
    if (lod == 0) for (int k = 0; k < nv; ++k) { const Banco& v = kVentana[k]; const float g = .06f, x = W + .004f; pano(v.z0 - g, v.z1 + g, kV0 - g, x, kV0, x), pano(v.z0 - g, v.z1 + g, kV1, x - .016f, kV1 + g, x - .02f), pano(v.z0 - g, v.z0, kV0, x, kV1, x - .016f), pano(v.z1, v.z1 + g, kV0, x, kV1, x - .016f); }
    if (lod == 0) for (float p : kPuerta) pano(p - kAnchoHoja, p + kAnchoHoja, kPiso - .18f, W + .01f, kPiso, W + .01f);   // estribo
    b.mat = cristal();
    for (int k = 0; k < nv; ++k) pano(kVentana[k].z0, kVentana[k].z1, kV0, W - .03f, kV1, X1 - .03f);
  }
  b.mat = liso(techo);
  b.quad({X2, hs, zc}, {X2, hs, z0}, {xh, H, z0}, {xh, H, zc}), b.quad({-X2, hs, z0}, {-X2, hs, zc}, {-xh, H, zc}, {-xh, H, z0}), b.quad({-xh, H, zc}, {xh, H, zc}, {xh, H, z0}, {-xh, H, z0});
  // Testeros con el paso abierto, y el fuelle que lo une con el coche de al lado
  const float fu = (rojo ? kPasoR : kPaso) / 2;
  auto testero = [&](float z, float s) {
    auto q = [&](V3 p, V3 o, V3 c, V3 d) { s > 0 ? b.quad(p, o, c, d) : b.quad(o, p, d, c); };
    const float h = kPiso + 1.98f, g = kPasillo;
    b.mat = liso(claro);
    q({-W * .955f, y0, z}, {-g, y0, z}, {-g, h, z}, {-W, h, z}), q({g, y0, z}, {W * .955f, y0, z}, {W, h, z}, {g, h, z}), q({-W, h, z}, {W, h, z}, {X2, hs, z}, {-X2, hs, z}), q({-X2, hs, z}, {X2, hs, z}, {xh, H, z}, {-xh, H, z});
    b.mat = liso(rgb(52, 54, 60));
    const float e = s * fu;
    for (float x : {g + .10f, -g - .10f}) { const bool d = x > 0; const V3 A{x, kPiso - .1f, z}, B{x, kPiso - .1f, e}, u{0, h + .1f - kPiso + .1f, 0}; (d == (s > 0)) ? b.quad(B, A, A + u, B + u) : b.quad(A, B, B + u, A + u); const float y = d ? g : -g; const V3 a{y, kPiso, z}, c{y, kPiso, e}, v{0, h - kPiso, 0}; (d == (s > 0)) ? b.quad(a, c, c + v, a + v) : b.quad(c, a, a + v, c + v); }
    q({-g, h, z}, {-g, h, e}, {g, h, e}, {g, h, z}), q({-g - .1f, h + .1f, e}, {-g - .1f, h + .1f, z}, {g + .1f, h + .1f, z}, {g + .1f, h + .1f, e});
    b.mat = liso(rgb(110, 114, 118)), q({g, kPiso, z}, {g, kPiso, e}, {-g, kPiso, e}, {-g, kPiso, z});
  };
  testero(z0, -1);
  if (!punta) testero(z1, 1);
  else {
    Mat luna = cristal();
    luna.alpha = 84, luna.color = rgb(70, 90, 100);
    const float yb = rojo ? 1.62f : 1.42f, yt = rojo ? 2.75f : H - .42f;
    if (rojo) {                                  // MB-300: frente plano, dos lunas y la puerta de emergencia en medio
      const float zf = z1, x1 = W * .90f, X0 = W * .955f;
      b.mat = liso(marca);
      b.quad({X0, y0, zf - .12f}, {X0, y0, zc}, {W, yb, zc}, {x1, yb, zf}), b.quad({-X0, y0, zc}, {-X0, y0, zf - .12f}, {-x1, yb, zf}, {-W, yb, zc}), b.quad({-X0, y0, zf - .12f}, {X0, y0, zf - .12f}, {x1, yb, zf}, {-x1, yb, zf});
      b.mat = liso(claro);
      b.quad({x1, yb, zf}, {W, yb, zc}, {X1, hs, zc}, {x1, yt, zf - .22f}), b.quad({-W, yb, zc}, {-x1, yb, zf}, {-x1, yt, zf - .22f}, {-X1, hs, zc});
      b.quad({-x1, yt, zf - .22f}, {x1, yt, zf - .22f}, {X2, hs, zc}, {-X2, hs, zc}), b.quad({-X2, hs, zc}, {X2, hs, zc}, {xh, H, zc}, {-xh, H, zc});
      b.mat = liso(marca), b.quad({-.34f, yb, zf}, {.34f, yb, zf}, {.34f, yt, zf - .22f}, {-.34f, yt, zf - .22f});
      b.mat = luna;
      for (float s : {1.f, -1.f}) { const float a = s > 0 ? .34f : -x1, c = s > 0 ? x1 : -.34f; b.quad({a, yb, zf}, {c, yb, zf}, {c, yt, zf - .22f}, {a, yt, zf - .22f}); }
      Mat luz = liso(rgb(244, 246, 236));
      luz.unlit = true, b.mat = luz;
      for (float x : {-.92f, .92f}) b.box({x, 1.18f, zf + .0f}, {.34f, .22f, .06f}, 0, Builder::SKIP_NZ);
    } else {                                     // Metropolis 9000: morro redondeado, luna envolvente hasta el techo, labio verde y destino en ambar
      const float X0 = W * .955f, xc = W * .56f, xl = W * .95f, zl = z1 - .42f, zs = zc + .34f;
      const V3 a0{-xc, y0, z1 - .10f}, a1{xc, y0, z1 - .10f}, b0{-xc, yb, z1}, b1{xc, yb, z1}, l0{-xl, y0, zl - .06f}, l1{xl, y0, zl - .06f}, m0{-xl, yb, zl}, m1{xl, yb, zl};
      const V3 t0{-xc * .92f, yt, zs}, t1{xc * .92f, yt, zs}, s0{-xl * .93f, yt - .12f, zc + .12f}, s1{xl * .93f, yt - .12f, zc + .12f};
      b.mat = liso(marca);
      b.quad(a0, a1, b1, b0), b.quad(a1, l1, m1, b1), b.quad(l0, a0, b0, m0), b.quad(l1, {X0, y0, zc}, {W, yb, zc}, m1), b.quad({-X0, y0, zc}, l0, m0, {-W, yb, zc});
      b.mat = luna, b.quad(b0, b1, t1, t0), b.quad(b1, m1, s1, t1), b.quad(m0, b0, t0, s0);
      b.mat = liso(negro);
      b.quad(m1, {W, yb, zc}, {X1, hs, zc}, s1), b.quad({-W, yb, zc}, m0, s0, {-X1, hs, zc});
      b.quad(t0, t1, {xh, H, zc}, {-xh, H, zc}), b.quad(t1, s1, {X2, hs, zc}, {xh, H, zc}), b.quad(s0, t0, {-xh, H, zc}, {-X2, hs, zc});
      Mat luz = liso(rgb(246, 248, 240));
      luz.unlit = true, b.mat = luz;
      for (float s : {1.f, -1.f}) b.box({s * xc * .86f, .98f, z1 - .03f}, {.26f, .18f, .08f}, 0, Builder::SKIP_NZ);
      b.mat = liso(negro), b.box({0, mix(yb, yt, .82f), mix(z1, zs, .82f) - .06f}, {1.15f, .24f, .05f});
      Mat led = liso(rgb(255, 150, 40));
      led.unlit = true, b.mat = led;
      if (lod == 0) for (int i = 0; i < 9; ++i) b.box({-.44f + .11f * (float)i, mix(yb, yt, .82f), mix(z1, zs, .82f) - .03f}, {.07f, .11f, .02f}, 0, Builder::SKIP_NZ);
      b.mat = liso(bajo), b.box({0, .34f, z1 + .06f}, {.42f, .26f, .36f}, 0, Builder::SKIP_NZ), b.box({0, .22f, z1 - .10f}, {W * 1.7f, .24f, .30f}, 0, Builder::SKIP_NZ);   // enganche y paragolpes
    }
    // El puesto de conduccion: mamparo, piso, pupitre y silla
    b.mat = liso(rgb(92, 98, 104));
    b.quad({-W, kPiso, kCabina + .03f}, {W, kPiso, kCabina + .03f}, {W, hs, kCabina + .03f}, {-W, hs, kCabina + .03f}), b.quad({-W, kPiso, z1 - .2f}, {W, kPiso, z1 - .2f}, {W, kPiso, kCabina}, {-W, kPiso, kCabina});
    b.mat = liso(rgb(44, 48, 54)), b.box({0, kPiso + .42f, z1 - .58f}, {2.1f, .84f, .50f}, 0, Builder::SKIP_NY), b.box({.35f, kPiso + .62f, kCabina + .34f}, {.46f, .80f, .10f}), b.box({.35f, kPiso + .40f, kCabina + .52f}, {.46f, .12f, .40f});
  }
  b.mat = liso(bajo);
  for (float z : {6.1f, -6.1f}) {                // bogies
    for (float x : {-.98f, .98f}) b.box({x, .06f, z}, {.16f, .30f, 2.7f});
    if (lod == 0) for (float x : {-.76f, .76f}) for (float o : {-1.05f, 1.05f}) b.tube({x - .06f, .08f, z + o}, {x + .06f, .08f, z + o}, .42f, .42f, 8, true, true);
    else for (float x : {-.76f, .76f}) b.box({x, .0f, z}, {.12f, .55f, 2.4f});
  }
  for (float z : {-2.6f, .4f, 2.9f}) b.box({0, -.02f, z}, {2.2f, .50f, z == .4f ? 2.0f : 1.7f}, 0, Builder::SKIP_PY);
  b.mat = liso(rgb(188, 192, 194));
  for (float z : {3.9f, -3.9f}) b.box({0, H + .13f, z}, {1.55f, .26f, 3.3f}, 0, Builder::SKIP_NY);
  if (punta && lod == 0) {                       // pantografo
    b.mat = liso(rgb(70, 72, 78));
    for (float x : {-.45f, .45f}) b.tube({x, H + .04f, -1.5f}, {x * .8f, H + .72f, .2f}, .03f, .03f, 4, false, false), b.tube({x * .8f, H + .72f, .2f}, {x * .5f, H + 1.18f, -1.0f}, .025f, .025f, 4, false, false);
    b.box({0, H + 1.20f, -1.0f}, {1.7f, .05f, .26f}), b.box({0, H + .05f, -1.1f}, {1.3f, .08f, 1.4f}, 0, Builder::SKIP_NY);
  }
  return b.finish(30);
}
// Cuatro hojas de un costado, las que se corren juntas: `mano` 1 hacia +z, -1 hacia -z. Cerradas; el juego las mueve enteras. Con x hacia fuera; para el otro costado se giran
inline Model buildTrenHojas(int mano, int lod, bool rojo) {
  using namespace tren;
  Builder b;
  const float W = (rojo ? 1.425f : 1.355f) + .012f, X1 = W * .985f, yd = kPiso + kDintel, y0 = kPiso - .02f, m = .11f, va = kPiso + .82f, vb = yd - .20f;
  const Mat verde = liso(rojo ? rgb(190, 44, 46) : rgb(74, 174, 46)), goma = liso(rgb(30, 32, 36));
  for (float p : kPuerta) {
    const float a = mano > 0 ? p + .012f : p - kAnchoHoja, c = mano > 0 ? p + kAnchoHoja : p - .012f;
    auto cara = [&](float za, float zb, float ya, float yb) {
      const float xa = mix(W, X1, clampf((ya - 1.5f) / .96f, 0, 1)), xb = mix(W, X1, clampf((yb - 1.5f) / .96f, 0, 1));
      b.quad({xa, ya, zb}, {xa, ya, za}, {xb, yb, za}, {xb, yb, zb}), b.quad({xa - .05f, ya, za}, {xa - .05f, ya, zb}, {xb - .05f, yb, zb}, {xb - .05f, yb, za});
    };
    b.mat = verde;
    cara(a, c, y0, va), cara(a, c, vb, yd), cara(a, a + m, va, vb), cara(c - m, c, va, vb);
    b.mat = goma;
    const float g = mano > 0 ? a : c, x = W - .05f;                                   // el labio de goma
    if (lod == 0) { if (mano > 0) b.quad({x, y0, g}, {W, y0, g}, {X1, yd, g}, {X1 - .05f, yd, g}); else b.quad({W, y0, g}, {x, y0, g}, {X1 - .05f, yd, g}, {X1, yd, g}); }
    b.mat = cristal();
    const float xm = (W + X1) / 2 - .025f;
    b.quad({xm, va, c - m}, {xm, va, a + m}, {xm, vb, a + m}, {xm, vb, c - m});
  }
  return b.finish(30);
}
// Por dentro. punta: con el mamparo de la cabina. lod: 0 entero; 1, lo que se ve por la ventana desde el anden o desde el coche de al lado
inline Model buildTrenDentro(bool punta, int lod) {
  using namespace tren;
  Builder b;
  const float W = kAncho, y0 = kPiso, H = kPiso + kAlto, z0 = -kLargo, z1 = punta ? kCabina : kLargo, yd = kPiso + kDintel;
  const Mat claro = liso(rgb(222, 226, 226)), gris = liso(rgb(140, 146, 150)), verde = liso(rgb(66, 156, 74)), rojo = liso(rgb(206, 66, 52)), amarillo = liso(rgb(240, 200, 60)), oscuro = liso(rgb(40, 44, 50));
  Mat piso;
  piso.tex = T_CONCRETE, piso.color = rgb(150, 154, 158), b.mat = lod ? liso(rgb(128, 132, 136)) : piso;
  const int np = lod ? 1 : 6;
  for (int i = 0; i < np; ++i) { const float a = mix(z0, z1, (float)i / (float)np), c = mix(z0, z1, (float)(i + 1) / (float)np); b.quad({-W, y0, c}, {W, y0, c}, {W, y0, a}, {-W, y0, a}, {0, 1}, {1, 1}, {1, 0}, {0, 0}); }
  b.mat = claro, b.quad({W, H, z1}, {-W, H, z1}, {-W, H, z0}, {W, H, z0});
  Mat luz = liso(rgb(252, 252, 244));
  luz.unlit = true, b.mat = luz;
  const int nl = lod ? 2 : 6;
  for (float x : {-.62f, .62f}) for (int i = 0; i < nl; ++i) { const float l = (z1 - z0) / (float)nl, z = z0 + l * ((float)i + .5f), e = l * .40f; b.quad({x + .09f, H - .01f, z + e}, {x - .09f, H - .01f, z + e}, {x - .09f, H - .01f, z - e}, {x + .09f, H - .01f, z - e}); }
  const int nv = punta ? 4 : 5;
  for (float s : {1.f, -1.f}) {
    auto pared = [&](float a, float c, float ya, float yb) { if (c - a > .01f) { if (s > 0) b.quad({W, ya, a}, {W, ya, c}, {W, yb, c}, {W, yb, a}); else b.quad({-W, ya, c}, {-W, ya, a}, {-W, yb, a}, {-W, yb, c}); } };
    b.mat = claro;
    float a = z0;
    for (int k = 0; k <= kPuertas; ++k) { const float c = k < kPuertas ? kPuerta[k] - kAnchoHoja : z1; pared(a, c, y0, kV0), pared(a, c, kV1, H); a = k < kPuertas ? kPuerta[k] + kAnchoHoja : z1; }
    for (float p : kPuerta) pared(p - kAnchoHoja, p + kAnchoHoja, yd, H);
    a = z0;                                      // montantes entre ventana y puerta
    for (int k = 0; k < nv; ++k) { pared(a, kVentana[k].z0, kV0, kV1); const float c = k < kPuertas ? kPuerta[k] - kAnchoHoja : z1; pared(kVentana[k].z1, c, kV0, kV1); a = k < kPuertas ? kPuerta[k] + kAnchoHoja : z1; }
    if (punta) pared(a, z1, kV0, kV1);
    // Bancos, con sus plazas marcadas; las reservadas, de otro color
    const int nb = punta ? 4 : 5;
    for (int k = 0; k < nb; ++k) {
      const Banco& q = kBancos[k];
      const float x = s * (W + kBanco) / 2, w = W - kBanco;
      b.mat = gris, b.box({x + s * .06f, y0 + .20f, (q.z0 + q.z1) / 2}, {w * .7f, .40f, q.z1 - q.z0 - .1f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
      if (lod) { b.mat = verde, b.box({x, y0 + kAsientoY - .03f, (q.z0 + q.z1) / 2}, {w, .07f, q.z1 - q.z0}), b.box({s * (W - .05f), y0 + .74f, (q.z0 + q.z1) / 2}, {.07f, .52f, q.z1 - q.z0}); continue; }
      for (int i = 0; i < fila(punta); ++i) {
        const float z = kAsiento[i];
        if (z < q.z0 || z > q.z1) continue;
        b.mat = reservado(i) ? rojo : verde;
        b.box({x, y0 + kAsientoY - .03f, z}, {w, .06f, .47f}, 0, Builder::SKIP_NY), b.box({s * (W - .05f), y0 + .72f, z}, {.06f, .50f, .47f}, 0, Builder::SKIP_NY);
      }
      b.mat = gris;                              // mampara de cristal al final del banco: solo el marco
      for (float z : {q.z0, q.z1}) b.box({s * 1.04f, y0 + .78f, z}, {.46f, .03f, .03f});
    }
    b.mat = amarillo;
    if (lod == 0) for (int k = 0; k < nb; ++k) b.box({s * .80f, y0 + 1.90f, (kBancos[k].z0 + kBancos[k].z1) / 2}, {.035f, .035f, kBancos[k].z1 - kBancos[k].z0});
    if (lod == 0) for (int k = 0; k < kPuertas; ++k) {   // sobre cada puerta, el plano de la linea; al lado, el tirador de emergencia
      b.mat = liso(rgb(248, 250, 248)), b.box({s * (W - .01f), yd + .11f, kPuerta[k]}, {.02f, .16f, 1.2f});
      b.mat = liso(rgb(74, 174, 46)), b.box({s * (W - .025f), yd + .10f, kPuerta[k]}, {.02f, .025f, 1.1f});
      b.mat = rojo, b.box({s * (W - .02f), y0 + 1.25f, kPuerta[k] + kAnchoHoja + .09f}, {.05f, .16f, .10f});
    }
  }
  b.mat = amarillo;
  if (lod == 0) for (int k = 0; k < kBarras; ++k) { const Sitio p = barra(k); if (!punta || p.z < z1) b.tube({p.x, y0, p.z}, {p.x, H, p.z}, .019f, .019f, 5, false, false); }
  else for (int k = 8; k < kBarras; ++k) b.box({barra(k).x, (y0 + H) / 2, barra(k).z}, {.04f, kAlto, .04f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
  // Testeros con el paso al otro coche; en el de punta, la puerta de la cabina
  auto testero = [&](float z, float s, bool paso) {
    auto q = [&](float xa, float xb, float ya, float yb, float d = 0) { const float k = z - s * d; if (s > 0) b.quad({xb, ya, k}, {xa, ya, k}, {xa, yb, k}, {xb, yb, k}); else b.quad({xa, ya, k}, {xb, ya, k}, {xb, yb, k}, {xa, yb, k}); };
    const float g = kPasillo, h = y0 + 1.98f;
    b.mat = claro;
    if (paso) q(-W, -g, y0, H), q(g, W, y0, H), q(-g, g, h, H);
    else q(-W, W, y0, H), b.mat = gris, q(-.38f, .38f, y0, y0 + 1.95f, .01f);
    b.mat = oscuro, q(-.52f, .52f, h + .03f, H - .02f, .02f);                          // panel de la proxima estacion
    Mat led = liso(rgb(255, 150, 40));
    led.unlit = true, b.mat = led;
    for (int i = 0; i < 9; ++i) q(-.44f + .1f * (float)i, -.38f + .1f * (float)i, h + .07f, H - .06f, .03f);
  };
  testero(z0, -1, true), testero(z1, 1, !punta);
  return b.finish(30);
}
}  // namespace gp4
