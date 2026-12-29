// Lo que ve el jugador en la calle y cuanto hay en pantalla de verdad: gente y vehiculos dentro del encuadre y sin nada delante.
//   calle RAIZ CARPETA X Z HORA SENTIDO [SEGUNDOS] [ETIQUETA] [ANDAR: 0 quieto, 1 anda]
#include "cuenta.h"
int main(int n, char** v) {
  if (n < 7) return puts("calle RAIZ CARPETA X Z HORA SENTIDO [SEGUNDOS] [ETIQUETA] [ANDAR]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  if (getenv("MODO")) P.r.setMode(atoi(getenv("MODO")));   // 0 a 6: de 320x192 a 800x480
  const float secs = n > 7 ? (float)atof(v[7]) : 20;
  const char* tag = n > 8 ? v[8] : "calle";
  const bool walk = n > 9 && atoi(v[9]);
  s.traffic.limit = 29, s.crowd.limit = 26;
  // En la acera mas cercana a ese punto, mirando a lo largo de la calle (0) o hacia el otro lado (180)
  float at = 0, lat = 0;
  const int e = P.w.nearestEdge((float)atof(v[3]), (float)atof(v[4]), 150, &at, &lat);
  if (e < 0) return puts("ahi no hay calle"), 2;
  const bool back = atoi(v[6]) != 0;
  V3 dir;
  const V3 p0 = P.w.along(e, at, (back ? -1.f : 1.f) * (P.w.edge[e].hw + 1.9f), &dir);
  if (back) dir = dir * -1.f;
  s.start(p0 + V3{0, .5f, 0}, atan2f(dir.x, dir.z), (float)atof(v[5]), 7);
  P.settle();
  Input in;
  if (walk) in.held = 1u << A_FORWARD;
  Cuenta m;
  int k = 0;
  for (int f = 0; f < (int)(secs * 30); ++f) {
    P.frame(in, 1 / 30.f, true);
    if (f % 15 == 14) { const Cuenta c = cuenta(P); m.suma(c), ++k; }
  }
  const Cuenta c = cuenta(P);
  printf("%s: en pantalla ahora %d personas y %d vehiculos (%d aparcados); media %.0f y %.0f; peor %d y %d\n", tag, c.gente, c.coches + c.aparcados, c.aparcados, (float)m.gente / k, (float)(m.coches + m.aparcados) / k, m.peorGente, m.peorCoches);
  detalle(P);
  char b[200];
  snprintf(b, sizeof b, "%s/%s.ppm", v[2], tag), P.shot(b);
  return 0;
}
