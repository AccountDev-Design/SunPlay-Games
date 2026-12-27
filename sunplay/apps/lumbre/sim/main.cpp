// LUMBRE en el PC, sin ventana: ordenes por la linea de comandos y capturas.
//   juego DATOS PARTIDAS orden...
//     carga | corre S | foto ARCHIVO.565 | tecla NOMBRE | mantiene NOMBRE | suelta NOMBRE | raton DX DY | episodio N [punto] | ir SITIO | mira GRADOS [alto]
//     robot S [ver]        juega solo durante S segundos        campana [ver] [explora]    juega los episodios desde el que haya hasta el final
//     pelicula CARPETA S N   guarda una captura cada N segundos mientras juega el robot, sin saltar escenas
//     limpia | quieto | hora N | ente TIPO | da | luz | estado | medidor | wav ARCHIVO S
#include <map>
#include "sim/robot.h"
#include "sim/pc_host.h"
using namespace lb;
static const std::map<std::string, int> K = {{"arriba", K_UP}, {"abajo", K_DOWN}, {"izq", K_LEFT}, {"der", K_RIGHT}, {"intro", K_ENTER}, {"esc", K_ESC}, {"tab", K_TAB}, {"espacio", K_SPACE}, {"mayus", K_SHIFT}, {"ctrl", K_CTRL}, {"f3", K_F3}, {"concentra", KEY_MOUSE + 1}, {"clic", KEY_MOUSE}};
static int code(const std::string& s) { const auto i = K.find(s); return i != K.end() ? i->second : s[0] >= 'a' && s[0] <= 'z' ? s[0] - 'a' + 4 : 0; }
int main(int c, char** v) {
  if (c < 3) return puts("uso: juego DATOS PARTIDAS orden..."), 2;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  static PcHost pc;
  host = &pc, pc.app = v[1], pc.save = v[2], pc.clock = 1000000;
  static Game g;
  if (!g.begin()) return 3;
  static Robot bot(g);
  bool play = false, draw = true, clean = false;
  FILE* wav = nullptr;
  uint32_t wavN = 0;
  auto frame = [&] {
    if (play) bot.step();
    g.update(kFrame);
    if (g.scene() && draw) { Gfx& G = g.sc.gfx(); G.geometry(0), G.geometry(1), G.raster(0); }
    if (draw && !clean) g.overlay();
    for (int k = 0; k < 6 && g.background(); ++k) {}
    pc.clock += 33333;
    static int16_t b[512];
    static float owed = 0;
    owed += kAudioRate / 30.f;
    while (owed >= 256) { g.audio.mix(b, 256), owed -= 256; if (wav) fwrite(b, 4, 256, wav), wavN += 256; }
  };
  auto run = [&](float s) { for (int i = 0; i < std::max(1, (int)(s * 30 + .5f)); ++i) frame(); };
  auto shot = [&](const std::string& p) { if (!draw) { draw = true; frame(); draw = false; } FILE* f = fopen(p.c_str(), "wb"); if (f) fwrite(g.pixels(), 2, kW * kH, f), fclose(f); };
  auto tap = [&](int k) { g.input.key((uint8_t)k, true, pc.micros()), frame(), g.input.key((uint8_t)k, false, pc.micros()), frame(); };
  int bad = 0;
  for (int i = 3; i < c; ++i) {
    const std::string o = v[i];
    auto arg = [&](const char* d) -> const char* { return i + 1 < c ? v[++i] : d; };
    auto num = [&](float d) { if (i + 1 < c && (isdigit(v[i + 1][0]) || ((v[i + 1][0] == '-' || v[i + 1][0] == '.') && (isdigit(v[i + 1][1]) || v[i + 1][1] == '.')))) return (float)atof(v[++i]); return d; };
    auto word = [&](const char* w) { if (i + 1 < c && !strcmp(v[i + 1], w)) return ++i, true; return false; };
    if (o == "carga") { int k = 0; while (g.screen == Screen::Load && ++k < 400) frame(); if (g.error) printf("error: %s\n", g.error), ++bad; }
    else if (o == "corre") run(num(1));
    else if (o == "foto") shot(arg("x.565"));
    else if (o == "tecla") tap(code(arg("a")));
    else if (o == "mantiene") g.input.key((uint8_t)code(arg("a")), true, pc.micros());
    else if (o == "suelta") g.input.key((uint8_t)code(arg("a")), false, pc.micros());
    else if (o == "raton") { const int x = (int)num(0), y = (int)num(0); g.input.move(x, y, pc.micros()); frame(); }
    else if (o == "episodio") { const int e = (int)num(1) - 1, p = (int)num(0); g.prog = Progress{}, g.prog.unlocked = 6, g.prog.torch = e > 0, g.prog.spares = 2, g.prog.flares = 2, g.prog.canName = e > 1; g.loadPoint(e, p, p == 0); run(.1f); }
    else if (o == "ir") { const char* n = arg("plaza"); if (const Place* p = world->place(n)) g.cast.warp(g.cast.me(), {p->x, p->y, p->z}, p->yaw); else printf("no existe %s\n", n), ++bad; run(.5f); }
    else if (o == "mira") { g.cast.camYaw = num(0) * PI / 180, g.cast.camPitch = num(-4) * PI / 180; }
    else if (o == "salta") g.script.skip();
    else if (o == "control") g.script.reset(), g.script.stage.fade = 0, g.script.stage.fadeTo = 0;
    else if (o == "hora") g.sc.mood((Mood)(int)num(3), 0);
    else if (o == "ente") { const int k = (int)num(0); const float d = num(5); const V3 p = g.cast.me().p + fwd(g.cast.camYaw) * d; g.cast.spawnFoe(90 + k, (Foe)k, p, g.cast.camYaw + PI, FoeState::Hunt); }
    else if (o == "da") g.cast.pack = {100, 3, 3, true}, g.cast.lit = true;
    else if (o == "robot") { const float s = num(60); bot.verbose = word("ver"); play = true; run(s); play = false; bot.release(); }
    else if (o == "rapido") draw = !draw;
    else if (o == "sinsaltar") bot.skip = !bot.skip;
    else if (o == "campana") {   // hasta los creditos, o 40 minutos por episodio
      bot.verbose = word("ver"), bot.explore = word("explora"), play = true, draw = false;
      int ep = g.script.episode;
      float at = bot.t;
      while (g.screen != Screen::Credits && bot.t - at < 2400 && g.screen != Screen::Error) { frame(); if (g.script.episode != ep) printf("episodio %d terminado en %.1f min simulados; muertes %d, atascos %d, escenas saltadas %d\n", ep + 1, (double)(bot.t - at) / 60, bot.deaths, bot.warps, bot.skipped), ep = g.script.episode, at = bot.t; }
      play = false, draw = true;
      if (g.screen != Screen::Credits) printf("NO TERMINA: episodio %d, objetivo «%s», en %.1f %.1f\n", ep + 1, g.script.stage.goal ? g.script.stage.goal : "", (double)g.cast.me().p.x, (double)g.cast.me().p.z), ++bad;
      else printf("campana terminada: muertes %d, atascos %d, nombres %d, papeles %d, errores de guion %u\n", bot.deaths, bot.warps, __builtin_popcount(g.prog.names), __builtin_popcount(g.prog.docs), g.script.errors);
    }
    else if (o == "pelicula") { const std::string d = arg("."); const float s = num(60), each = num(5); play = true, bot.skip = false; for (int k = 0; k * each < s; ++k) { run(each); char n[32]; snprintf(n, sizeof n, "/%03d.565", k); shot(d + n); } play = false; }
    else if (o == "wav") { const char* n = arg("x.wav"); const float s = num(10); wav = fopen(n, "wb"); uint8_t h[44] = {}; fwrite(h, 1, 44, wav), wavN = 0; run(s); const uint32_t b = wavN * 4; uint32_t w[11] = {0x46464952, 36 + b, 0x45564157, 0x20746D66, 16, 1 | 2 << 16, kAudioRate, kAudioRate * 4, 4 | 16 << 16, 0x61746164, b}; fseek(wav, 0, SEEK_SET), fwrite(w, 4, 11, wav), fclose(wav), wav = nullptr; }
    else if (o == "limpia") clean = !clean;   // sin textos, para la portada
    else if (o == "quieto") for (FoeInst& f : g.cast.foes) f.state = FoeState::Still;
    else if (o == "medidor") g.settings.meter ^= 1;
    else if (o == "estado") { const GfxStats q = g.sc.gfx().stats(); printf("pantalla %d ep %d punto %d; en %.1f %.1f %.1f; temple %.0f pila %.0f; tri %d obj %d; sectores %d; errores %u; objetivo: %s\n", (int)g.screen, g.script.episode + 1, g.prog.point, (double)g.cast.me().p.x, (double)g.cast.me().p.y, (double)g.cast.me().p.z, (double)g.cast.calm, (double)g.cast.pack.battery, q.trisOut, q.objects, (int)world->stats.loaded, g.script.errors, g.script.stage.goal ? g.script.stage.goal : "-"); }
    else printf("orden desconocida: %s\n", o.c_str()), ++bad;
  }
  return bad != 0;
}
