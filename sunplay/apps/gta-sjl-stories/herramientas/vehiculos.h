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
// Coche de 18 m. Origen en el piso de los bogies; el piso de viajeros, a 0,70 m. `punta`: con cabina de conduccion hacia +Z
inline Model buildTren(const Extras& e, bool punta, int lod) {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  const float W = 1.45f, H = 3.62f, L = 17.8f, z0 = -L / 2, z1 = L / 2, y0 = .12f, cab = punta ? 1.35f : 0;
  Mat lado;
  lado.tex = e.tren;
  b.mat = lado;
  const float u1 = 1 - cab / 19;
  b.quad({W, y0, z1 - cab}, {W, y0, z0}, {W, H - .25f, z0}, {W, H - .25f, z1 - cab}, {1 - u1, 1}, {1, 1}, {1, .02f}, {1 - u1, .02f});
  b.quad({-W, y0, z0}, {-W, y0, z1 - cab}, {-W, H - .25f, z1 - cab}, {-W, H - .25f, z0}, {0, 1}, {u1, 1}, {u1, .02f}, {0, .02f});
  b.mat = flat(rgb(188, 192, 194));
  b.quad({W, H - .25f, z1 - cab}, {W, H - .25f, z0}, {W * .72f, H, z0}, {W * .72f, H, z1 - cab}), b.quad({-W, H - .25f, z0}, {-W, H - .25f, z1 - cab}, {-W * .72f, H, z1 - cab}, {-W * .72f, H, z0});
  b.quad({-W * .72f, H, z1 - cab}, {W * .72f, H, z1 - cab}, {W * .72f, H, z0}, {-W * .72f, H, z0});
  b.mat = flat(rgb(60, 62, 68));
  b.quad({-W, y0, z0}, {-W, H - .25f, z0}, {W, H - .25f, z0}, {W, y0, z0});
  if (punta) {                                                                         // cabina inclinada: parabrisas negro, franja verde y faros
    const float zc = z1 - cab, yb = 1.55f, yt = H - .32f;
    b.mat = flat(rgb(66, 146, 84));
    b.quad({-W, y0, zc}, {-W * .80f, y0, z1}, {-W * .80f, yb, z1}, {-W, yb, zc}), b.quad({W * .80f, y0, z1}, {W, y0, zc}, {W, yb, zc}, {W * .80f, yb, z1});
    b.quad({-W * .80f, y0, z1}, {W * .80f, y0, z1}, {W * .80f, yb, z1}, {-W * .80f, yb, z1});
    b.mat = flat(rgb(26, 27, 30));
    b.quad({-W * .80f, yb, z1}, {W * .80f, yb, z1}, {W * .74f, yt, zc + .35f}, {-W * .74f, yt, zc + .35f});
    b.quad({-W, yb, zc}, {-W * .80f, yb, z1}, {-W * .74f, yt, zc + .35f}, {-W, H - .25f, zc}), b.quad({W * .80f, yb, z1}, {W, yb, zc}, {W, H - .25f, zc}, {W * .74f, yt, zc + .35f});
    b.mat = flat(rgb(188, 192, 194));
    b.quad({-W * .74f, yt, zc + .35f}, {W * .74f, yt, zc + .35f}, {W * .72f, H, zc}, {-W * .72f, H, zc}), b.tri({-W, H - .25f, zc}, {-W * .74f, yt, zc + .35f}, {-W * .72f, H, zc}), b.tri({W * .74f, yt, zc + .35f}, {W, H - .25f, zc}, {W * .72f, H, zc});
    Mat luz = flat(rgb(236, 240, 244));
    luz.unlit = true, b.mat = luz;
    if (lod < 2) for (float x : {-.86f, .86f}) b.box({x, .98f, z1 + .01f}, {.34f, .16f, .04f}, 0, Builder::SKIP_NZ);
  } else b.quad({W, y0, z1}, {W, H - .25f, z1}, {-W, H - .25f, z1}, {-W, y0, z1});
  if (lod < 2) {
    b.mat = flat(rgb(38, 40, 44));
    for (float z : {6.3f, -6.3f}) for (float x : {-.95f, .95f}) b.box({x, -.06f, z}, {.18f, .46f, 2.9f});
    b.mat = flat(rgb(188, 192, 194));
    for (float z : {4.2f, -4.2f}) b.box({0, H + .14f, z}, {1.7f, .28f, 3.2f}, 0, Builder::SKIP_NY);
    if (punta && lod == 0) { b.mat = flat(rgb(60, 62, 68)); b.tube({-.7f, H, -1.2f}, {-.2f, H + 1.0f, .1f}, .03f, .03f, 4, false, false), b.tube({.7f, H, -1.2f}, {.2f, H + 1.0f, .1f}, .03f, .03f, 4, false, false), b.box({0, H + 1.03f, .1f}, {1.6f, .05f, .22f}); }
  }
  return b.finish(30);
}
// Por dentro: asientos corridos verdes, pasamanos amarillos, puertas y ventanas por las que se ve la calle
inline Model buildTrenDentro() {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  const float W = 1.36f, H = 2.95f, z0 = -8.7f, z1 = 8.7f, y0 = .70f, yv = 1.55f, yt = 2.50f;
  const Mat claro = flat(rgb(216, 220, 220)), gris = flat(rgb(140, 146, 150)), verde = flat(rgb(66, 146, 84)), amarillo = flat(rgb(236, 200, 80));
  Mat piso;
  piso.tex = T_CONCRETE, piso.color = rgb(176, 180, 182), b.mat = piso;
  for (int i = 0; i < 6; ++i) { const float a = mix(z0, z1, (float)i / 6), c = mix(z0, z1, (float)(i + 1) / 6); b.quad({-W, y0, c}, {W, y0, c}, {W, y0, a}, {-W, y0, a}, {0, 1}, {1, 1}, {1, 0}, {0, 0}); }
  b.mat = claro;
  b.quad({W, H, z1}, {-W, H, z1}, {-W, H, z0}, {W, H, z0});
  Mat luz = flat(rgb(250, 250, 240));
  luz.unlit = true, b.mat = luz;
  for (float x : {-.62f, .62f}) for (int i = 0; i < 6; ++i) { const float z = -7.4f + 2.95f * (float)i; b.quad({x + .09f, H - .01f, z + 1.1f}, {x - .09f, H - .01f, z + 1.1f}, {x - .09f, H - .01f, z - 1.1f}, {x + .09f, H - .01f, z - 1.1f}); }
  static const float D[4] = {-6.3f, -1.9f, 2.5f, 6.9f};                               // centro de las puertas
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
  b.mat = gris;
  b.quad({-W, y0, z0}, {W, y0, z0}, {W, H, z0}, {-W, H, z0}), b.quad({W, y0, z1}, {-W, y0, z1}, {-W, H, z1}, {W, H, z1});
  return b.finish(30);
}
}  // namespace gp4
