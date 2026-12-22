#pragma once
// Piezas basicas para construir fachadas (solo PC).
#include "gp4/models.h"
namespace gp4 {
namespace {
// Sistema de coordenadas de fachada: o = esquina inferior izquierda vista desde fuera.
struct Face {
  V3 o, u, n;
};
struct Fac {
  Builder& b;
  Face f;
  V3 at(float x, float y, float d = 0) const { return f.o + f.u * x + V3{0, y, 0} + f.n * d; }
  void rect(float x0, float y0, float x1, float y1, float d, V2 a, V2 c) {
    b.quad(at(x0, y0, d), at(x1, y0, d), at(x1, y1, d), at(x0, y1, d), {a.u, c.v}, {c.u, c.v}, {c.u, a.v},
           {a.u, a.v});
  }
  void wall(float x0, float y0, float x1, float y1, float d = 0, float m = 2.4f) {
    rect(x0, y0, x1, y1, d, {x0 / m, -y1 / m}, {x1 / m, -y0 / m});
  }
  // Prisma saliente (cornisas, alfeizares, losas): frente, arriba, abajo y lados.
  void slab(float x0, float y0, float x1, float y1, float d0, float d1, bool ends = true, bool under = true) {
    b.quad(at(x0, y0, d1), at(x1, y0, d1), at(x1, y1, d1), at(x0, y1, d1), {0, (y1 - y0) / 2},
           {(x1 - x0) / 2, (y1 - y0) / 2}, {(x1 - x0) / 2, 0}, {0, 0});
    b.quad(at(x0, y1, d1), at(x1, y1, d1), at(x1, y1, d0), at(x0, y1, d0));
    if (under) b.quad(at(x0, y0, d0), at(x1, y0, d0), at(x1, y0, d1), at(x0, y0, d1));
    if (ends) {
      b.quad(at(x1, y0, d1), at(x1, y0, d0), at(x1, y1, d0), at(x1, y1, d1));
      b.quad(at(x0, y0, d0), at(x0, y0, d1), at(x0, y1, d1), at(x0, y1, d0));
    }
  }
};
[[maybe_unused]] V2 cell(int i, int n, V2 k) { return {((i % n) + mix(.02f, .98f, k.u)) / n, ((i / n) + mix(.02f, .98f, k.v)) / n}; }
[[maybe_unused]] Mat tex(Tex t, uint16_t c = 0xFFFF) {
  Mat m;
  m.tex = t;
  m.color = c;
  return m;
}
[[maybe_unused]] Mat flat(uint16_t c) {
  Mat m;
  m.color = c;
  return m;
}
}  // namespace
}  // namespace gp4
