// Cuanto se pinta de mas: superficie de los triangulos de una imagen por clase de material y por distancia, y filas que cuestan.
//   medir_relleno RAIZ [X Z GUINADA HORA]...
#include "host.h"
struct P2 { float x, y; };
int main(int argc, char** v) {
  static Partida P(v[1]);
  Session& s = P.s;
  Gfx& g = *P.r.gfx;
  for (int a = 2; a + 3 < argc; a += 4) {
    s.start({(float)atof(v[a]), 30, (float)atof(v[a + 1])}, (float)atof(v[a + 2]), (float)atof(v[a + 3]), 5);
    P.settle();
    for (int f = 0; f < 60; ++f) { s.step(1 / 30.f, {}, true); for (int k = 0; k < 4 && s.stream.step(); ++k) {} }
    s.drawPlay(), g.endScene(), g.geometry(0), g.geometry(1);
    const float W = (float)P.r.w(), H = (float)P.r.h();
    struct Sum { double area, rows; int n; } c[4] = {}, d[6] = {};
    int small = 0;
    for (int i = 0; i < g.nrun_; ++i) {
      const auto& r = g.run_[i];
      const int k = r.flags & CF_LIGHT ? 3 : r.flags & CF_SHADOW ? 2 : r.flags & CF_BLEND ? 1 : 0;
      for (int j = 0; j < r.n; ++j) {
        const STri& t = r.tri[j];
        P2 q[8] = {{t.x[0] / 16.f, t.y[0] / 16.f}, {t.x[1] / 16.f, t.y[1] / 16.f}, {t.x[2] / 16.f, t.y[2] / 16.f}};
        int n = 3;
        for (int e = 0; e < 4 && n; ++e) {  // recorte a la pantalla
          P2 o[8]; int m = 0;
          auto in = [&](P2 p) { return e == 0 ? p.x : e == 1 ? W - p.x : e == 2 ? p.y : H - p.y; };
          for (int z = 0; z < n; ++z) { const P2 A = q[z], B = q[(z + 1) % n]; const float ia = in(A), ib = in(B); if (ia >= 0) o[m++] = A; if ((ia >= 0) != (ib >= 0)) { const float w = ia / (ia - ib); o[m++] = {A.x + (B.x - A.x) * w, A.y + (B.y - A.y) * w}; } }
          n = m; for (int z = 0; z < n; ++z) q[z] = o[z];
        }
        double A = 0; float y0 = 1e9f, y1 = -1e9f;
        for (int z = 0; z < n; ++z) { const P2 a0 = q[z], b0 = q[(z + 1) % n]; A += a0.x * b0.y - b0.x * a0.y, y0 = fminf(y0, a0.y), y1 = fmaxf(y1, a0.y); }
        if (!n) continue;
        A = fabs(A) / 2;
        const float w = (t.iw[0] + t.iw[1] + t.iw[2]) / 3, dist = 1 / w;
        const int b = dist < 15 ? 0 : dist < 40 ? 1 : dist < 100 ? 2 : dist < 250 ? 3 : dist < 600 ? 4 : 5;
        c[k].area += A, c[k].rows += y1 - y0, ++c[k].n, small += A < 6;
        if (!k) d[b].area += A, d[b].rows += y1 - y0, ++d[b].n;
      }
    }
    printf("%s %s: %dx%d, %d objetos, %d tandas, %d triangulos (%d de menos de 6 pixeles)\n", v[a], v[a + 1], (int)W, (int)H, g.nobj_, g.nrun_, c[0].n + c[1].n + c[2].n + c[3].n, small);
    const char* N[4] = {"macizo", "cristal", "sombra", "luz"};
    for (int k = 0; k < 4; ++k) printf("  %-8s %5d tri  %.2f pantallas  %6.0f filas\n", N[k], c[k].n, c[k].area / (W * H), c[k].rows);
    const char* M[6] = {"<15", "<40", "<100", "<250", "<600", "mas"};
    for (int k = 0; k < 6; ++k) printf("  a %-5s  %5d tri  %.2f pantallas  %6.0f filas\n", M[k], d[k].n, d[k].area / (W * H), d[k].rows);
  }
}
