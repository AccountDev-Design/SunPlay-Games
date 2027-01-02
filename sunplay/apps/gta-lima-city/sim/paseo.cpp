// Capturas de la partida de verdad, con gente, carros, trenes y letreros, desde camaras fijas.   paseo RAIZ CARPETA < planos
//   plano: NOMBRE X Y Z  AX AY AZ HORA [SEGUNDOS]     (Y negativa: altura sobre el suelo; una linea por plano)
#include "host.h"
#include "src/metro.h"
#include <algorithm>
int main(int c, char** v) {
  if (c < 3) return puts("paseo RAIZ CARPETA < planos"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  s.start(antes(4800, 500, 11800), 0, 11, 1), s.crece(2);
  static Art art;                                // la letra de la interfaz, para los letreros
  if (const int64_t n = P.fs.size("gp4/interfaz.bin"); n > 0) {
    uint8_t* b = (uint8_t*)bigAlloc((size_t)n);
    const int f = P.fs.open("gp4/interfaz.bin", false);
    for (int64_t o = 0; o < n; o += 1 << 16) P.fs.read(f, (uint32_t)o, b + o, (uint32_t)std::min<int64_t>(1 << 16, n - o));
    const auto& x = *(const Art::Index*)b;
    for (uint32_t i = 0; i < x.n; ++i) if (x.set[i].h == 240 && art.open(b + x.set[i].at, x.set[i].size)) s.letreros.fuente(&art);
  }
  char l[256], nm[64];
  while (fgets(l, sizeof l, stdin)) {
    V3 e, a;
    float h, seg = 3;
    if (sscanf(l, "%63s %f %f %f %f %f %f %f %f", nm, &e.x, &e.y, &e.z, &a.x, &a.y, &a.z, &h, &seg) < 8) continue;
    s.go(Session::Go::Place, -1, {e.x, 500, e.z}, 0);
    P.settle();
    if (e.y < 0) e.y = vi::mundo->terrain(e.x, e.z) - e.y;
    if (a.y < 0) a.y = vi::mundo->terrain(a.x, a.z) - a.y;
    s.weather.setHour(h);
    auto pon = [&] { Camera& k = s.cam.manual; k.eye = e, k.at = a, k.fovY = 55, k.zNear = .1f, k.zFar = 1100, s.cam.forced = true; s.player.p = {e.x, vi::mundo->terrain(e.x, e.z), e.z}; };
    double peor = 0;
    for (int i = 0; i < (int)(seg * 30); ++i) { pon(); const double t = now(); P.frame({}); peor = std::max(peor, now() - t); }
    const GfxStats st = P.r.gfx->stats();
    printf("%-12s tris %d perdidos %d letreros %d (escritos %d)\n", nm, st.trisOut, st.trisDropped, s.letreros.vistos, s.letreros.escritos);
    P.shot((std::string(v[2]) + "/" + nm + ".ppm").c_str());
    s.cam.forced = false;
  }
}
