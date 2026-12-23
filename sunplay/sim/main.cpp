// Simulador de SunPlay OS en el PC, sin ventana: ordenes por la linea de comandos y capturas PNG.
//   simulador CARPETA orden...        CARPETA/int, usb0 y usb1 hacen de unidades
//   espera MS | c6 ausente|viejo | tecla NOMBRE | texto T | raton X Y | clic X Y | rueda N | foto ARCHIVO.png | elige TEXTO | quitar N | poner N | lento
#include <fcntl.h>
#include <zlib.h>
#include "os/ui/ui.h"
#include "sim/sim_hal.h"
#include "tests/juego_prueba.h"
using namespace sim;
void png(const char* path, const std::vector<uint16_t>& px, int w, int h) {
  std::string raw;
  for (int y = 0; y < h; ++y) {
    raw += '\0';
    for (int x = 0; x < w; ++x) {
      const uint16_t c = px[(size_t)(y * w + x)];
      raw += (char)((c >> 11) * 255 / 31), raw += (char)((c >> 5 & 63) * 255 / 63), raw += (char)((c & 31) * 255 / 31);
    }
  }
  uLongf n = compressBound(raw.size());
  std::string z(n, 0);
  compress2((Bytef*)&z[0], &n, (const Bytef*)raw.data(), raw.size(), 6);
  z.resize(n);
  std::ofstream f(path, std::ios::binary);
  auto be = [](uint32_t v) { return std::string{(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; };
  auto chunk = [&](std::string t, const std::string& d) { t += d, f << be((uint32_t)d.size()) << t << be((uint32_t)crc32(0, (const Bytef*)t.data(), (uInt)t.size())); };
  f << "\x89PNG\r\n\x1a\n";
  chunk("IHDR", be((uint32_t)w) + be((uint32_t)h) + std::string{8, 2, 0, 0, 0}), chunk("IDAT", z), chunk("IEND", "");
}
int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  if (c < 3 || chdir(v[1])) return puts("uso: simulador CARPETA orden..."), 2;
  auto& hal = *new SimHal;
  auto& sys = *new System(hal);
  hal.time = 1766485440;  // 10:24
  if (fs::exists("ajustes.txt")) { std::ifstream f("ajustes.txt"); hal.kv["ajustes"].assign(std::istreambuf_iterator<char>(f), {}); }
  hal.native["prueba"] = (void*)test_game_main;
  extern void addGames(SimHal&);
  addGames(hal);
  sys.begin();
  auto& ui = *new ui::Ui(sys);
  if (!ui.begin()) return 3;
  const uint64_t born = micros();
  struct D { const char* root; DriveKind k; const char* name; uint32_t id; uint64_t size; } drives[] = {{"int", DriveKind::Internal, "Interno", 1, 5898240}, {"usb0", DriveKind::Usb, "SUNPLAY_USB", 2, 32000000000ull}, {"usb1", DriveKind::Ssd, "SSD_EXTERNO", 3, 256000000000ull}};
  auto plug = [&](const D& d) {
    if (fs::is_directory(d.root)) hal.room[d.root] = d.size, sys.vols.attach(drive(d.root, d.k, d.name, d.id, d.size));
  };
  for (auto& d : drives) plug(d);
  sys.startDrivesDone();
  int kb = -1, ms = -1;
  auto run = [&](int t) { for (const uint64_t e = micros() + (uint64_t)t * 1000; micros() < e;) ui.frame(); };
  static const std::map<std::string, int> K = {{"arriba", 0x52}, {"abajo", 0x51}, {"izq", 0x50}, {"der", 0x4F}, {"intro", 0x28}, {"esc", 0x29}, {"tab", 0x2B}, {"f1", 0x3A}, {"f2", 0x3B}, {"f3", 0x3C}, {"f4", 0x3D}, {"f5", 0x3E}, {"espacio", 0x2C}, {"w", 0x1A}, {"borrar", 0x2A}};
  auto press = [&](uint8_t mod, int code) {
    if (kb < 0) kb = sys.input.attach(nullptr, 0, 1, "Teclado de prueba");
    const uint8_t a[8] = {mod, 0, (uint8_t)code}, z[8] = {};
    sys.input.report(kb, a, 8), run(30), sys.input.report(kb, z, 8), run(60);
  };
  auto mouse = [&](uint8_t b, int dx, int dy, int w) {
    if (ms < 0) ms = sys.input.attach(nullptr, 0, 2, "Raton de prueba");
    const uint8_t a[4] = {b, (uint8_t)dx, (uint8_t)dy, (uint8_t)w};
    sys.input.report(ms, a, 4);
  };
  auto go = [&](int x, int y) {
    mouse(0, 0, 0, 0);
    sys.input.touch(x, y, true), sys.input.touch(x, y, false);  // coloca el puntero
    sys.input.pointer(), mouse(0, 1, 0, 0), run(40);
  };
  int bad = 0;
  for (int i = 2; i < c; ++i) {
    const std::string o = v[i];
    const char* a = i + 1 < c ? v[i + 1] : "";
    if (o == "espera") run(atoi(a)), ++i;
    else if (o == "tecla") press(0, K.count(a) ? K.at(a) : a[0] - 'a' + 4), ++i;
    else if (o == "menu") press(3, 0x29);
    else if (o == "c6") {  // ausente | viejo
      hal.wifi.present = strcmp(a, "ausente"), ++i;
      if (!strcmp(a, "viejo")) hal.wifi.version = "2.3.0", hal.wifi.old = true;
    }
    else if (o == "texto") { for (const char* q = a; *q; ++q) press(*q >= 'A' && *q <= 'Z' ? 2 : 0, *q == ' ' ? 0x2C : *q >= '1' && *q <= '9' ? *q - '1' + 0x1E : *q == '0' ? 0x27 : (*q | 32) - 'a' + 4); ++i; }
    else if (o == "raton") go(atoi(a), atoi(v[i + 2])), i += 2;
    else if (o == "clic") go(atoi(a), atoi(v[i + 2])), mouse(1, 0, 0, 0), run(40), mouse(0, 0, 0, 0), run(80), i += 2;
    else if (o == "rueda") mouse(0, 0, 0, atoi(a)), run(80), ++i;
    else if (o == "elige") { if (!ui.focusOn(a)) printf("no esta: %s\n", a), ++bad; else press(0, 0x28); run(60), ++i; }
    else if (o == "enfoca") { if (!ui.focusOn(a)) printf("no esta: %s\n", a), ++bad; run(40), ++i; }
    else if (o == "foto") { std::lock_guard l(hal.screenLock); png(a, hal.shown, 800, 480), ++i; }
    else if (o == "quitar") sys.vols.lost(drives[atoi(a)].root), sys.vols.detach(drives[atoi(a)].root), run(60), ++i;
    else if (o == "poner") plug(drives[atoi(a)]), run(60), ++i;
    else if (o == "fps") { const uint32_t f = hal.frames; const uint64_t t = micros(); run(1000); printf("%.0f imagenes por segundo\n", (hal.frames - f) * 1e6 / (double)(micros() - t)), ++i, --i; }
    else if (o == "wifi") sys.wifiJoin("Casa", "secreta123"), run(1500);
    else if (o == "tienda") { for (auto& f : fs::directory_iterator(a)) { std::ifstream s(f.path(), std::ios::binary); hal.web["https://sim.test/" + f.path().filename().string()].body.assign(std::istreambuf_iterator<char>(s), {}); } sys.settings.storeUrl = "https://sim.test/catalogo.json", ++i; }
    else if (o == "estado") printf("pagina %d, capas %d, elegido \"%s\", juego %d, imagenes %u, mal uso %d\n", (int)ui.page(), ui.layers(), ui.focusText(), (int)sys.host.state(), (unsigned)hal.frames, (int)hal.misuse);
    else printf("orden desconocida: %s\n", o.c_str()), ++bad;
  }
  (void)born;
  fflush(stdout);
  _exit(bad ? 1 : 0);
}
