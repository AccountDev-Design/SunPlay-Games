// Rutas del GPS de un punto a otro, sin recorrerlas.   rutas_gps CARPETA x z x z ...
#include "host.h"
int main(int c, char** v) {
  static Partida P(v[1]);
  Session& s = P.s;
  for (int i = 2; i + 3 < c; i += 4) {
    const V3 a{(float)atof(v[i]), 0, (float)atof(v[i + 1])}, b{(float)atof(v[i + 2]), 0, (float)atof(v[i + 3])};
    s.start(a + V3{0, 300, 0}, 0, 11, 3), P.settle();
    const V3 p = s.player.p;
    s.gps.set(b, "x");
    int k = 0;
    for (; k < 600 && !s.gps.ready(); ++k) s.gps.update(1 / 30.f, p, 0, true), s.stream.update(p, {}, {0, 0, 1}, *P.r.gfx, 0), s.stream.step(), s.stream.step();
    float l = 0;
    for (int q = 1; q < s.gps.n; ++q) l += hypotf(s.gps.line[q].x - s.gps.line[q - 1].x, s.gps.line[q].z - s.gps.line[q - 1].z);
    printf("%.0f %.0f -> %.0f %.0f: n %d, mirados %d, %.0f m, salidas %d, cerca %d a %.0f, desde %d meta %d, unidad %u, coste meta %u\n", a.x, a.z, b.x, b.z, s.gps.n, s.gps.expanded, l, s.gps.salidas_, s.gps.cerca_, sqrtf(s.gps.cercaD_), s.gps.from_, s.gps.goal_, s.gps.unidad_, s.gps.goal_ >= 0 ? Gps::cost_[s.gps.goal_] : 0);
  }
}
