// Rutas del GPS entre dos puntos, punto a punto: para comparar versiones.   volcar_ruta RAIZ x0 z0 x1 z1 [...]
#include "consola.h"
int main(int c, char** v) {
  static Consola C(v[1]);
  Game& g = C.g;
  if (!C.begin()) return 1;
  g.cfg.autosave = 0, g.newGame();
  Session& s = *g.s;
  g.mis->abort(""), g.mis->giveUp(), s.edad = 2, s.crece(2);
  for (int i = 2; i + 3 < c; i += 4) {
    const V3 a{(float)atof(v[i]), 0, (float)atof(v[i + 1])}, b{(float)atof(v[i + 2]), 0, (float)atof(v[i + 3])};
    s.go(Session::Go::Place, -1, a + V3{0, 300, 0}, 0), C.settle();
    s.gps.set(b, "x");
    for (int k = 0; k < 300 && !s.gps.ready(); ++k) s.gps.update(1 / 30.f, s.player.pos(), 0, true), C.frame({}, false), s.gps.on ? (void)0 : s.gps.set(b, "x");
    printf("RUTA %d puntos, %.0f m\n", s.gps.n, s.gps.meters);
    for (int k = 0; k < s.gps.n; ++k) printf("%.1f %.1f\n", s.gps.line[k].x, s.gps.line[k].z);
  }
}
