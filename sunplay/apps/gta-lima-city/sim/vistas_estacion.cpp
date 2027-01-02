// Capturas de cada estacion de la Linea 1: desde la calle, por dentro, en el anden con el tren y desde el aire.   vistas_estacion CARPETA SALIDA [HORA] [ESTACION...]
#include "host.h"
#include "src/metro.h"
int main(int c, char** v) {
  if (c < 3) return puts("vistas_estacion CARPETA SALIDA [HORA] [ESTACION...]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  Tren& T = s.tren;
  const float hora = c > 3 ? (float)atof(v[3]) : 11;
  s.start(vi::entradaDe(13, 0) + V3{0, .5f, 0}, 0, hora, 3), s.crece(2), P.settle();
  s.weather.frozen = true;
  for (int i = 4; i < c; ++i) {
    const int e = atoi(v[i]);
    const vi::Anden a = vi::andenDe(e);
    int n = 0;
    const int dir = e == T.estaciones() - 1 ? -1 : 1;
    float f, yaw;
    T.siguiente(e, dir, &f), T.pon(T.reloj() + f - 14);
    const V3 pl = T.llegada(e, dir, &yaw);
    s.go(Session::Go::Place, -1, pl + V3{0, .2f, 0}, yaw + PI), P.settle();
    auto foto = [&](V3 eye, V3 at, const char* q) {
      s.cam.forced = true, s.cam.manual = Camera{}, s.cam.manual.zNear = .22f, s.cam.manual.zFar = 1500, s.cam.manual.fovY = 56, s.cam.manual.eye = eye, s.cam.manual.at = at;
      for (int k = 0; k < 8; ++k) P.frame({}, 1 / 30.f);
      char t[300];
      snprintf(t, sizeof t, "%s/%02d_%d_%s.ppm", v[2], e, n++, q);
      P.shot(t);
      s.cam.forced = false;
    };
    for (int k = 0; k < vi::entradas(e) && k < 2; ++k) {
      const V3 b = vi::entradaDe(e, k), l = a.local(b);
      const V3 c0 = a.world({a.A, b.y, 0});
      V3 u = norm(V3{b.x - c0.x, 0, b.z - c0.z});
      if (fabsf(l.z) > 14) { const V3 q = a.world({l.x, b.y, 0}); u = norm(V3{b.x - q.x, 0, b.z - q.z}); }   // puente peatonal o edificio aparte: desde enfrente
      foto(b + u * 17 + V3{u.z * 6, 3.2f, -u.x * 6}, b + V3{0, 2.6f, 0} - u * 4, k ? "puerta2" : "puerta");
    }
    const Pasaje::Camino cm = T.pasaje.camino(e, dir);
    if (cm.n > 3) { const V3 q = cm.punto(1), r = cm.punto(std::min(3, cm.n - 1)); const V3 A = a.world({q.x, a.o.y + q.y + 1.9f, q.z}), B = a.world({r.x, a.o.y + r.y + 1.2f, r.z}); foto(A, B, "vestibulo"); }
    foto(a.world({a.A - a.H + 6, a.R + 2.3f, (float)dir * (vi::kBorde + 2.2f)}), a.world({a.A + 10, a.R + 1.0f, (float)dir * 2.4f}), "anden");
    foto(a.world({a.A + 95, a.R + 42, 75}), a.world({a.A, a.R - 4, 0}), "aire");
  }
}
