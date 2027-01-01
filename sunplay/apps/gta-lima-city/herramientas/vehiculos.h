#pragma once
// Vehiculos que no existian en GTA VI TSE: mototaxi, coches de la Linea 1 y la rotulacion de la Policia Nacional sobre las patrullas de serie.
#include <functional>
#include "gp4/mesh.h"
#include "gp4/model.h"
#include "texturas_sjl.h"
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
// Un coche. Origen 0,35 m sobre el carril; el piso de viajeros, a 0,70 m. `punta`: con cabina de conduccion hacia +Z. Medidas publicadas: Alstom Metropolis 9000,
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
// Por dentro: asientos corridos verdes, pasamanos amarillos, puertas y ventanas por las que se ve la calle
inline Model buildTrenDentro() {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  const float W = 1.28f, H = 2.90f, z0 = -8.3f, z1 = 8.3f, y0 = .70f, yv = 1.55f, yt = 2.50f;
  const Mat claro = flat(rgb(216, 220, 220)), gris = flat(rgb(140, 146, 150)), verde = flat(rgb(66, 146, 84)), amarillo = flat(rgb(236, 200, 80));
  Mat piso;
  piso.tex = T_CONCRETE, piso.color = rgb(176, 180, 182), b.mat = piso;
  for (int i = 0; i < 6; ++i) { const float a = mix(z0, z1, (float)i / 6), c = mix(z0, z1, (float)(i + 1) / 6); b.quad({-W, y0, c}, {W, y0, c}, {W, y0, a}, {-W, y0, a}, {0, 1}, {1, 1}, {1, 0}, {0, 0}); }
  b.mat = claro;
  b.quad({W, H, z1}, {-W, H, z1}, {-W, H, z0}, {W, H, z0});
  Mat luz = flat(rgb(250, 250, 240));
  luz.unlit = true, b.mat = luz;
  for (float x : {-.62f, .62f}) for (int i = 0; i < 6; ++i) { const float z = -7.4f + 2.95f * (float)i; b.quad({x + .09f, H - .01f, z + 1.1f}, {x - .09f, H - .01f, z + 1.1f}, {x - .09f, H - .01f, z - 1.1f}, {x + .09f, H - .01f, z - 1.1f}); }
  static const float D[4] = {-6.3f, -2.1f, 2.1f, 6.3f};                               // centro de las puertas
  for (float s : {1.f, -1.f}) {
    auto pared = [&](float a, float c, float ya, float yb) { s > 0 ? b.quad({W, ya, a}, {W, ya, c}, {W, yb, c}, {W, yb, a}) : b.quad({-W, ya, c}, {-W, ya, a}, {-W, yb, a}, {-W, yb, c}); };
    b.mat = claro;
    float z = z0;
    for (int i = 0; i <= 4; ++i) {
      const float e = i < 4 ? D[i] - .72f : z1;
      if (e > z + .1f) {
        pared(z, e, y0, yv), pared(z, e, yt, H), pared(z, z + .12f, yv, yt), pared(e - .12f, e, yv, yt);
        if (e - z > 2) pared((z + e) / 2 - .05f, (z + e) / 2 + .05f, yv, yt);
      }
      z = i < 4 ? D[i] + .72f : z1;
    }
    b.mat = verde;
    for (float d : D) { pared(d - .72f, d + .72f, y0, yv - .15f), pared(d - .72f, d + .72f, yt, H); b.mat = gris; pared(d - .72f, d - .62f, yv - .15f, yt), pared(d + .62f, d + .72f, yv - .15f, yt), pared(d - .03f, d + .03f, yv - .15f, yt); b.mat = verde; }
    for (int i = 0; i < 3; ++i) {                                                      // bancos
      const float a = D[i] + .86f, c = D[i + 1] - .86f, m = (a + c) / 2, l = c - a;
      b.box({s * (W - .24f), y0 + .43f, m}, {.46f, .06f, l}), b.box({s * (W - .03f), y0 + .72f, m}, {.05f, .50f, l});
    }
    b.mat = amarillo;
    for (float d : D) for (float o : {-.80f, .80f}) b.tube({s * (W - .48f), y0, d + o}, {s * (W - .48f), H, d + o}, .018f, .018f, 5, false, false);
    b.tube({s * .62f, 2.62f, z0}, {s * .62f, 2.62f, z1}, .016f, .016f, 5, false, false);
  }
  // Asideros colgantes, plano de la linea sobre las puertas y el paso abierto al coche de al lado
  b.mat = amarillo;
  for (float x : {-.62f, .62f}) for (int i = 0; i < 14; ++i) { const float z = -7.4f + 1.12f * (float)i; b.quad({x - .05f, 2.36f, z}, {x + .05f, 2.36f, z}, {x + .02f, 2.61f, z}, {x - .02f, 2.61f, z}), b.quad({x + .05f, 2.36f, z}, {x - .05f, 2.36f, z}, {x - .02f, 2.61f, z}, {x + .02f, 2.61f, z}); }
  for (float s : {1.f, -1.f}) for (float d : D) {
    const float x = s * (W - .012f), z = d;
    auto placa = [&](Mat m, float a, float c, float ya, float yb, float o) { b.mat = m; const float X = x - s * o; s > 0 ? b.quad({X, ya, a}, {X, ya, c}, {X, yb, c}, {X, yb, a}) : b.quad({X, ya, c}, {X, ya, a}, {X, yb, a}, {X, yb, c}); };
    placa(claro, z - .62f, z + .62f, 2.56f, 2.80f, 0), placa(verde, z - .54f, z + .54f, 2.665f, 2.695f, .004f);
    for (int i = 0; i < 8; ++i) placa(gris, z - .52f + .148f * (float)i - .018f, z - .52f + .148f * (float)i + .018f, 2.655f, 2.705f, .008f);   // las ocho estaciones del distrito
  }
  const Mat fuelle = flat(rgb(74, 78, 84));
  for (float z : {z0, z1}) {
    const float s = z > 0 ? 1.f : -1.f;
    auto pano = [&](float xa, float xb, float ya, float yb, float zz) { s > 0 ? b.quad({xb, ya, zz}, {xa, ya, zz}, {xa, yb, zz}, {xb, yb, zz}) : b.quad({xa, ya, zz}, {xb, ya, zz}, {xb, yb, zz}, {xa, yb, zz}); };
    b.mat = claro, pano(-W, -.72f, y0, H, z), pano(.72f, W, y0, H, z), pano(-.72f, .72f, 2.62f, H, z);
    b.mat = fuelle, pano(-.72f, .72f, y0, 2.62f, z + s * .7f);
    s > 0 ? (void)(b.quad({.72f, y0, z}, {.72f, y0, z + .7f}, {.72f, 2.62f, z + .7f}, {.72f, 2.62f, z}), b.quad({-.72f, y0, z + .7f}, {-.72f, y0, z}, {-.72f, 2.62f, z}, {-.72f, 2.62f, z + .7f})) : (void)(b.quad({.72f, y0, z - .7f}, {.72f, y0, z}, {.72f, 2.62f, z}, {.72f, 2.62f, z - .7f}), b.quad({-.72f, y0, z}, {-.72f, y0, z - .7f}, {-.72f, 2.62f, z - .7f}, {-.72f, 2.62f, z}));
  }
  return b.finish(30);
}
}  // namespace gp4
