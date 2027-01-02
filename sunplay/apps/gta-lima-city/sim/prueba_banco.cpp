// El banco de conduccion dentro del juego entero: se lanza, termina, deja su informe y sale igual dos veces. Los tiempos son del PC.
//   prueba_banco CARPETA [captura.ppm]
#include "consola.h"
static int bad = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++bad, printf("FALLO: " __VA_ARGS__), puts("")))
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  sonda.mhz = 1000;                    // nanosegundos
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  C.wait(1);
  V3 fin[2][Escenario::kN];
  const size_t mem = gUsed;
  const uint8_t meter = g.cfg.showFps;
  for (int pass = 0; pass < 2; ++pass) {
    g.bench();
    CHECK(g.screen == Screen::Bench && g.pasada->on, "el banco no arranca");
    int was = 0;
    for (int i = 0; i < 30 * 200 && g.pasada->on; ++i) {
      if (g.pasada->hechas == was) { V3 q; for (int k = 0; k < Vehicles::kMax; ++k) if (const Vehicle& c = g.s->cars[k]; c.mode == CarMode::Loose || c.mode == CarMode::Player) q = q + c.p; fin[pass][was] = q; }
      was = g.pasada->hechas < Escenario::kN ? g.pasada->hechas : was;
      C.frame({}, i % 60 == 0);
    }
    CHECK(!g.pasada->on && g.pasada->hechas == Escenario::kN, "no termina");
    C.wait(.3f, true);
  }
  for (int k = 0; k < Escenario::kN; ++k) CHECK(len(fin[0][k] - fin[1][k]) < 16, "%s no sale igual dos veces: %.3f m", Escenario::sitio(k).name, (double)len(fin[0][k] - fin[1][k]));
  printf("lo que se aparta cada escena de una vez a otra:");
  for (int k = 0; k < Escenario::kN; ++k) printf(" %.1f", (double)len(fin[0][k] - fin[1][k]));
  puts(" m");
  char b[700];
  for (int k = -1; k < Escenario::kN; ++k) g.pasada->texto(b, sizeof b, "sim", k), fputs(b, stdout);
  CHECK(C.fs.size("gp4/banco.txt") > 300, "no deja el informe");
  C.fs.remove("gp4/banco.txt");
  if (argc > 2) C.shot(argv[2]);
  CHECK(gUsed == mem, "pide memoria al medir");
  C.tap(A_CANCEL);
  CHECK(g.screen == Screen::Settings, "no vuelve a Configuracion");
  CHECK(!sonda.on && g.cfg.showFps == meter, "deja la sonda encendida");
  g.bench(), C.wait(3), C.tap(A_PAUSE);  // a medias
  CHECK(!g.pasada->on && g.screen == Screen::Settings, "no se puede cancelar");
  puts(bad ? "MAL" : "OK");
  return bad != 0;
}
