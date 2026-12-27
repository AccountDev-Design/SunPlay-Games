// Lo que el PC prepara para las armas: colores, persiana y los modelos expuestos en la armeria. Las mallas las hace la consola.
#include "armas.h"
#include "gp4/mesh.h"
namespace gp4 {
static Mat matOf(int c) {
  Mat m;
  m.color = rgb(kArmColor[c][0], kArmColor[c][1], kArmColor[c][2]);
  if (c >= kGlowFrom) m.unlit = true, m.em = EM_ALWAYS;
  return m;
}
void emitArm(Builder& b, const ArmDef& d, const M4& at, int lod) {
  Prim p[kMaxPrims];
  const int n = buildArm(d, p);
  const M4 keep = b.xf;
  for (int i = 0; i < n; ++i) {
    const Prim& q = p[i];
    if (lod && (q.small || fmaxf(fmaxf(q.s.x, q.s.y), q.s.z) < .03f || fminf(q.s.x, fminf(q.s.y, q.s.z)) < .008f)) continue;
    b.mat = matOf(q.color);
    b.xf = keep * at * translate(q.c) * rotZ(q.tilt);
    const float x = q.s.x / 2;
    switch (q.k) {
      case Bit::Box: b.box({}, q.s); break;
      case Bit::Tube: b.tube({-x, 0, 0}, {x, 0, 0}, q.s.y / 2, q.s.z / 2, lod ? 4 : 6, !lod, true); break;
      case Bit::Disc: b.tube({0, 0, -q.s.z / 2}, {0, 0, q.s.z / 2}, x, x, lod ? 6 : 9, true, true); break;
      case Bit::Pan: b.tube({0, -q.s.y / 2, 0}, {0, q.s.y / 2, 0}, x, x, lod ? 6 : 9, true, true); break;
    }
  }
  b.xf = keep;
}
Model colorModel() {  // una pieza por color, separadas un metro: de aqui toma la consola las paletas (game/arsenal/forge)
  Builder b;
  for (int i = 0; i < 16; ++i) {
    const float x = (float)i;
    b.mat = matOf(i), b.quad({x - .1f, 0, 0}, {x + .1f, 0, 0}, {x + .1f, .2f, 0}, {x - .1f, .2f, 0});
  }
  return b.finish();
}
Model shutterModel() {
  Builder b;
  Mat m;
  for (int i = 0; i < 9; ++i) {
    m.color = i & 1 ? rgb(150, 154, 160) : rgb(178, 182, 188);
    b.mat = m, b.box({0, .14f + .28f * (float)i, 0}, {1.9f, .275f, i & 1 ? .07f : .10f});
  }
  m.color = rgb(40, 44, 54), b.mat = m, b.box({0, 2.60f, 0}, {2.1f, .20f, .22f});
  m.color = rgb(190, 40, 44), b.mat = m, b.box({0, 1.50f, .08f}, {.70f, .34f, .03f});
  m.color = rgb(228, 232, 238), b.mat = m, b.box({0, 1.50f, .10f}, {.52f, .07f, .012f});   // prohibido el paso
  return b.finish(30);
}
}  // namespace gp4
