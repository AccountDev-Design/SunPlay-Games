// El juego elige solo el modo USB:  prueba_usb USB CONFIG
#include <cstring>
#include "tools/sim/host.h"
using namespace gp4;
void* gp4::bigAlloc(size_t n) { return calloc(1, n); }
void* gp4::fastAlloc(size_t n) { return calloc(1, n); }
static int fails, checks;
static void check(bool ok, const char* t) { ++checks, fails += !ok, printf("  %s %s\n", ok ? "ok   " : "FALLO", t); }
int main(int c, char** v) {
  if (c < 3) return puts("prueba_usb USB CONFIG"), 2;
  remove(v[2]);
  HostPlatform P(v[1], nullptr, v[2]);
  static Game G;
  static Controls K;
  if (!G.begin(&P)) return 1;
  auto run = [&](float s) {
    for (int n = (int)(s * 30); n > 0; --n) {
      P.clock += 33333;
      G.update(1 / 30.f, K.take(G.cfg));
      if (G.scene()) G.gfx()->renderSingle();
      G.overlay(1 / 30.f), G.perf.endFrame(33333);
      for (int i = 0; i < 64 && G.io(); ++i) {}
    }
  };
  auto tap = [&](uint8_t k) {
    const uint8_t a[6] = {k}, z[6] = {};
    K.keyboardReport(0, a), run(.1f), K.keyboardReport(0, z), run(.2f);
  };
  auto shot = [&](const char* n) {
    if (FILE* o = getenv("FOTOS") ? fopen((std::string(getenv("FOTOS")) + "/" + n + ".565").c_str(), "wb") : nullptr) fwrite(G.pixels(), 2, 320 * 180, o), fclose(o);
  };
  auto saved = [&] { Settings s; return P.loadConfig(&s, sizeof s) && s.valid() ? s.usbMode : -1; };
  run(1);
  check(!P.restarts && !G.cfg.usbMode, "sin concentrador no se toca nada");
  P.advice = 1, run(1.2f), shot("cambio");
  check(!P.restarts, "primero avisa en pantalla");
  run(2);
  check(P.restarts == 1 && saved() == 1, "teclado detras de un concentrador: guarda el modo hub y reinicia una vez");
  P.advice = 0, run(6);
  check(P.restarts == 1, "ya en modo hub no vuelve a reiniciar");
  P.advice = -1, run(4);
  check(P.restarts == 2 && saved() == 0, "memoria sola, sin concentrador: vuelve al modo directo, el rapido");
  P.advice = 1, P.noSave = true, run(20);
  check(P.restarts == 2 && !G.cfg.usbMode, "si no puede guardar el cambio, no entra en un bucle de reinicios");
  P.noSave = false, P.advice = 0, run(1);
  // En plena partida pregunta
  for (int i = 0; i < 40 && G.screen != Screen::Main; ++i) tap(G.screen == Screen::Intro ? 0x2C : 0x28);
  tap(0x28), run(3);
  check(G.screen == Screen::Play, "partida en marcha");
  P.advice = 1, run(1), shot("pregunta");
  check(G.screen == Screen::Confirm && P.restarts == 2, "jugando no reinicia: pregunta");
  tap(0x29), run(5);
  check(G.screen == Screen::Play && P.restarts == 2, "si se rechaza, sigue la partida y no insiste");
  printf("%s %d comprobaciones, %d fallos\n", fails ? "FALLO:" : "ok:", checks, fails);
  return fails != 0;
}
