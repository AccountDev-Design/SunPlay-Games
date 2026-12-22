// Recorre todas las ordenes del cable llamando directamente a Remote, sin puerto ni tiempo real.
//   prueba_cable USB CONFIG
#include <cstring>
#include "game/remote.h"
#include "tools/sim/host.h"
using namespace gp4;
void* gp4::bigAlloc(size_t n) { return calloc(1, n); }
void* gp4::fastAlloc(size_t n) { return calloc(1, n); }
static std::string got;
static int fails = 0;
int main(int c, char** v) {
  if (c < 3) return puts("prueba_cable USB CONFIG"), 2;
  HostPlatform P(v[1], nullptr, v[2]);
  static Game G;
  static Controls K;
  static Remote R;
  if (!G.begin(&P) || !R.begin(&G, &K, [](const char* s, int n) { got.append(s, (size_t)n); })) return 1;
  auto frame = [&] {
    P.clock += 33333;
    R.before(1 / 30.f);
    G.update(1 / 30.f, K.take(G.cfg));
    if (G.scene()) G.gfx()->renderSingle();
    G.overlay(1 / 30.f);
    R.after();
    G.perf.endFrame(33333);
    P.drive().budget = 700000;
    for (int i = 0; i < 64 && P.drive().budget > 0 && G.io(); ++i) {}
    static int16_t b[735];
    G.audio.mix(b, 735);
    R.send();
  };
  auto run = [&](float s) { for (int i = 0; i < (int)(s * 30); ++i) frame(); };
  int id = 0;
  auto ask = [&](const char* cmd, bool want = true, float limit = 80) -> std::string {
    char q[128], ok[24], bad[24];
    ++id;
    snprintf(ok, sizeof ok, "\n@%d ok", id), snprintf(bad, sizeof bad, "\n@%d error", id);
    const int n = snprintf(q, sizeof q, "%d %s\r\n", id, cmd), before = P.restarts;
    got.clear();
    R.feed(q, n);
    for (int i = 0; i < (int)(limit * 30) && got.find(ok) == got.npos && got.find(bad) == got.npos; ++i) frame();
    const bool good = got.find(ok) != got.npos, some = good || got.find(bad) != got.npos;
    const std::string r = got;
    run(1);  // una respuesta no debe traer consecuencias despues
    const bool reset = P.restarts != before, reboot = !strncmp(cmd, "reinicio", 8) || !strncmp(cmd, "modo_usb", 8);
    if (!some || good != want || reset != reboot) ++fails, printf("FALLO: '%s' -> %s%s\n", cmd, some ? r.substr(r.rfind("\n@")).c_str() : "sin respuesta", reset ? " y reinicia" : "");
    return r;
  };
  auto field = [](const std::string& r, const char* k) {
    const size_t i = r.find(std::string("| ") + k + "=");
    return i == r.npos ? std::string() : r.substr(i + strlen(k) + 3, r.find('\n', i) - i - strlen(k) - 3);
  };
  auto until = [&](const char* s, float t) {
    for (; t > 0; t -= 1) if (field(ask("estado"), "pantalla") == s) return true;
    return ++fails, printf("FALLO: no llega a %s\n", s), false;
  };
  run(2);
  ask("hola"), ask("placa"), ask("sonido"), ask("inventada", false), ask("nueva", false), ask("tecla 4"), ask("tecla 51 300"), ask("tecla zz", false);
  ask("raton 5 5 0 0"), ask("usb");
  const std::string f = ask("foto");
  if (std::count(f.begin(), f.end(), '#') != 480) ++fails, puts("FALLO: foto incompleta");
  ask("toque 300 170");
  ask("medida", false), ask("medir");
  for (int i = 0; i < 200 && ask("estado").find("Bench") == got.npos && i < 60; ++i) {}
  std::string m;
  for (int i = 0; i < 200; ++i) {
    got.clear();
    run(1);
    char q[32];
    R.feed(q, snprintf(q, sizeof q, "%d medida\n", ++id));
    for (int k = 0; k < 90 && got.find("\n@") == got.npos; ++k) frame();
    if ((m = got).find("ok archivo: guardado") != m.npos) break;
  }
  if (std::count(m.begin(), m.end(), ';') < 100) ++fails, puts("FALLO: medicion sin resultado");
  ask("tecla 29"), ask("nueva"), until("Play", 30);
  ask("hora 22"), ask("clima 2"), ask("ir 1154 545 90"), ask("tecla 1A+E1 1500");
  const std::string a = field(ask("estado"), "posicion");
  ask("guardar 3"), ask("ir 430 500 0"), ask("abrir 3"), run(3);
  const std::string b = field(ask("estado"), "posicion");
  if (fabs(atof(a.c_str()) - atof(b.c_str())) > 3) ++fails, printf("FALLO: partida guardada en %s y abierta en %s\n", a.c_str(), b.c_str());
  ask("conducir 2");
  run(130);
  const std::string e = ask("estado");
  printf("conduccion: %s s, %s viajes, %s gruas\n", field(e, "auto_hecho").c_str(), field(e, "auto_viajes").c_str(), field(e, "auto_gruas").c_str());
  if (atof(field(e, "auto_queda").c_str()) > 0 || field(e, "auto_viajes") == "0") ++fails, puts("FALLO: la conduccion no avanza");
  ask("abrir 2", false), ask("reinicio"), ask("modo_usb 1"), ask("modo_usb 0");
  printf("%s: %d ordenes, %d fallos\n", fails ? "FALLO" : "ok", id, fails);
  return fails != 0;
}
