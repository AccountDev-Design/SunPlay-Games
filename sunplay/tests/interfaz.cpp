// Pruebas de la interfaz completa en el PC, con teclado, raton y unidades simuladas.
//   build/sunplay/interfaz [grupo]
#include <unistd.h>
#include <malloc.h>
#include "os/ui/ui.h"
#include "sim/sim_hal.h"
#include "tests/juego_prueba.h"
using namespace sim;
static int bad = 0, good = 0;
static void check(bool ok, const char* what, int line) {
  if (ok) ++good;
  else ++bad, printf("  FALLO linea %d  %s\n", line, what);
}
#define CHECK(x) check(x, #x, __LINE__)
struct Con {
  SimHal& hal = *new SimHal;
  System& sys = *new System(hal);
  ui::Ui& u = *new ui::Ui(sys);
  int kb = -1, ms = -1;
  void start(bool wait = true) {
    hal.native["prueba"] = (void*)test_game_main;
    hal.time = 1766485440;
    sys.begin();
    CHECK(u.begin());
    hal.room["int"] = 5898240;
    sys.vols.attach(drive("int", DriveKind::Internal, "Interno", 1, 5898240));
    sys.vols.attach(drive("usb0", DriveKind::Usb, "SUNPLAY_USB", 2));
    sys.vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3));
    sys.startDrivesDone();
    kb = sys.input.attach(nullptr, 0, 1, "Teclado"), ms = sys.input.attach(nullptr, 0, 2, "Raton");
    if (wait) run(3300);
  }
  void run(int t) { for (const uint64_t e = micros() + (uint64_t)t * 1000; micros() < e;) u.frame(); }
  bool until(const std::function<bool()>& f, int t = 6000) {
    for (const uint64_t e = micros() + (uint64_t)t * 1000; micros() < e;) {
      u.frame();
      if (f()) return true;
    }
    return false;
  }
  void key(uint8_t c, uint8_t mod = 0) {
    const uint8_t a[8] = {mod, 0, c}, z[8] = {};
    sys.input.report(kb, a, 8), run(20), sys.input.report(kb, z, 8), run(20);
  }
  void mouse(uint8_t b, int x, int y, int w = 0) {
    const uint8_t a[4] = {b, (uint8_t)x, (uint8_t)y, (uint8_t)w};
    sys.input.report(ms, a, 4);
  }
  int mx = 400, my = 240;
  void to(int x, int y) {  // mueve el raton como una mano: a pasos cortos hasta llegar
    sys.input.speed(7);
    for (int i = 0; i < 700; ++i) {
      int dx = x - mx, dy = y - my;
      if (abs(dx) < 2 && abs(dy) < 2) break;
      dx = std::clamp(dx, -4, 4), dy = std::clamp(dy, -4, 4);
      mouse(0, dx, dy);
      u.frame();
      mx = cursorX(), my = cursorY();
    }
    run(30);
  }
  int cursorX() const { return u.cursorX(); }
  int cursorY() const { return u.cursorY(); }
  void click(int x, int y) { to(x, y), mouse(1, 0, 0), run(30), mouse(0, 0, 0), run(60); }
  bool pick(const char* t) { return u.focusOn(t) && (key(0x28), run(40), true); }
  bool is(const char* t) const { return !strcmp(u.focusText(), t); }
  int bright(int x0, int y0, int x1, int y1) {  // pixeles que no son negros
    std::lock_guard l(hal.screenLock);
    int n = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) n += (hal.shown[(size_t)(y * 800 + x)] & 0xE79C) != 0;
    return n;
  }
};
static void clean() {
  for (const char* d : {"int", "usb0", "usb1"}) fs::remove_all(d), fs::create_directories(d);
  fs::copy("../juego.spg", "usb0/juego.spg");
}
static void boot() {
  Con c;
  c.start(false);
  CHECK(c.bright(0, 0, 800, 480) == 0);  // empieza en negro
  c.run(900);
  const int s = c.bright(300, 120, 500, 262), word = c.bright(190, 270, 610, 318);
  CHECK(s > 3000 && c.u.booting());                                // primero la S
  c.run(700);
  CHECK(c.bright(190, 270, 610, 318) > word + 3000);               // despues, SUNPLAY
  c.run(500);
  CHECK(c.bright(210, 326, 590, 348) > 700);                       // despues, GAMES
  CHECK(!c.bright(0, 0, 800, 60) && !c.bright(0, 400, 800, 480));  // y nada mas: ni avisos ni datos tecnicos
  CHECK(c.until([&] { return !c.u.booting(); }) && c.u.page() == ui::Page::Home && c.bright(0, 0, 800, 480) > 30000);
  CHECK(c.is("Instalar o agregar juego") && !c.hal.misuse);
}
static void keyboard() {
  Con c;
  c.start();
  c.key(0x51), CHECK(c.is("SunPlay Store"));
  c.key(0x4F), CHECK(c.is("Instalar desde USB"));
  c.key(0x4F), CHECK(c.is("Administrar almacenamiento"));
  c.key(0x4F), CHECK(c.is("Administrar almacenamiento"));  // no hay nada mas alla
  c.key(0x52), CHECK(c.is("Ver biblioteca"));
  c.key(0x52), c.key(0x28), CHECK(c.u.page() != ui::Page::Home);
  c.key(0x29), CHECK(c.u.page() == ui::Page::Home);        // Esc vuelve
  const ui::Page P[] = {ui::Page::Home, ui::Page::Library, ui::Page::Store, ui::Page::Storage, ui::Page::Settings};
  for (int i = 0; i < 5; ++i) c.key((uint8_t)(0x3A + i)), CHECK(c.u.page() == P[i]);
  c.key(0x3A), c.key(0x2B), CHECK(c.is("Ver biblioteca") || !c.is("Instalar o agregar juego"));
  c.key(0x2B, 2), CHECK(c.is("Instalar o agregar juego"));  // Mayus + Tab
  // Todas las subpaginas de Configuracion abren y vuelven
  for (const char* t : {"Pantalla", "Sonido", "Teclado y ratón", "Red", "Perfiles", "Juegos", "Fecha y hora", "Sistema", "Avisos", "Energía"}) {
    c.key(0x3E);
    CHECK(c.pick(t));
    c.run(60), CHECK(c.u.layers() == 1);
    c.key(0x29), CHECK(c.u.focusOn("Idioma"));
  }
  c.key(0x3E), CHECK(c.pick("Idioma") && c.u.layers() == 2 && c.pick("English") && c.u.focusOn("Language"));
  c.pick("Language"), c.pick("Español"), CHECK(c.u.focusOn("Idioma"));
  // Escribir: perfil nuevo
  CHECK(c.pick("Perfiles") && c.pick("Añadir perfil"));
  for (uint8_t k : {0x04, 0x11, 0x04}) c.key(k, k == 0x04 && c.sys.input.reports() % 2 ? 0 : 0);
  c.key(0x28), CHECK(c.sys.profiles.all().size() == 2 && c.sys.profiles.all()[1].name.is("ana") && c.u.layers() == 1);
}
static void pointer() {
  Con c;
  c.start();
  c.click(330, 32), CHECK(c.u.page() == ui::Page::Library);
  c.click(640, 32), CHECK(c.u.page() == ui::Page::Settings);
  c.click(230, 32), CHECK(c.u.page() == ui::Page::Home);
  c.to(650, 418), CHECK(c.is("Administrar almacenamiento"));  // el elegido sigue al raton
  c.key(0x50), CHECK(c.is("Instalar desde USB"));             // y el teclado sigue desde ahi
  c.click(120, 418), CHECK(c.u.page() == ui::Page::Store);
  // Boton derecho: atras
  c.mouse(2, 0, 0), c.run(30), c.mouse(0, 0, 0), c.run(30), CHECK(c.u.page() == ui::Page::Home);
  // Rueda: desplaza la lista bajo el puntero
  c.key(0x3E), c.pick("Sistema"), c.run(50), c.to(400, 300);
  const int before = c.bright(28, 110, 770, 470);
  for (int i = 0; i < 8; ++i) c.mouse(0, 0, 0, -1), c.run(20);
  CHECK(c.bright(28, 110, 770, 470) != before);
  // Teclado y raton en la misma imagen
  c.key(0x3A), c.to(300, 418);
  const uint8_t a[8] = {0, 0, 0x4F}, z[8] = {};
  c.mouse(0, 1, 0), c.sys.input.report(c.kb, a, 8), c.u.frame(), c.sys.input.report(c.kb, z, 8), c.run(30);
  CHECK(!c.is(""));
  // Pantalla tactil
  c.sys.input.touch(330, 32, true), c.run(40), c.sys.input.touch(330, 32, false), c.run(60);
  CHECK(c.u.page() == ui::Page::Library);
}
static void flow() {  // instalar, jugar, menu rapido, desconexion, salir
  Con c;
  c.start();
  CHECK(c.pick("Instalar desde USB") && c.pick("Elegir destino"));
  CHECK(c.pick("SSD_EXTERNO"));
  CHECK(c.until([&] { return !c.sys.working; }) && c.sys.jobError.empty());
  c.run(400), c.pick("Aceptar");
  CHECK(c.u.page() == ui::Page::Library && !fs::exists("int/SunPlay/juegos"));
  tg.frames = 0;
  CHECK(c.pick("Jugar") && c.until([&] { return tg.frames > 5; }));
  c.key(0x1A), CHECK(tg.presses > 0);
  c.key(0x29, 3), CHECK(c.until([&] { return c.u.quickOpen(); }));  // Ctrl + Mayus + Esc
  const uint32_t f = tg.frames;
  c.run(200), CHECK(tg.frames == f && c.is("Continuar jugando"));
  CHECK(c.pick("Guardar partida") && c.until([&] { return fs::exists("int/SunPlay/partidas/p1/prueba/partida.sav"); }));
  c.run(100);
  for (const char* t : {"Información del juego", "Configuración"}) {
    CHECK(c.pick(t) && c.u.layers() == 3);
    c.key(0x29), CHECK(c.u.layers() == 2);
  }
  CHECK(c.pick("Continuar") && c.until([&] { return tg.frames > f + 5; }) && !c.u.quickOpen());
  c.key(0x29, 3), c.run(100), c.key(0x29), CHECK(!c.u.quickOpen() && c.until([&] { return tg.frames > f + 20; }));  // Esc tambien continua
  // Otra unidad: el juego sigue. La suya: pantalla de recuperacion
  c.sys.vols.lost("usb0"), c.sys.vols.detach("usb0"), c.run(150), CHECK(!c.u.quickOpen());
  c.sys.vols.lost("usb1"), c.sys.vols.detach("usb1");
  CHECK(c.until([&] { return c.u.quickOpen(); }) && c.u.focusOn("Reconectar") && c.pick("Guardar el progreso"));
  c.run(400);
  c.sys.vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3));
  CHECK(c.until([&] { return c.is("Continuar jugando"); }));
  CHECK(c.pick("Salir al menú") && c.pick("Guardar y salir") && c.until([&] { return !c.sys.host.active(); }) && c.u.page() == ui::Page::Home);
  CHECK(c.u.focusOn("Juego de prueba"));
  c.run(300);
  // Desinstalar desde la biblioteca
  CHECK((c.key(0x3B), c.pick("Opciones")) && c.pick("Desinstalar") && c.pick("Desinstalar"));
  CHECK(c.until([&] { return c.sys.library.games().empty(); }) && fs::exists("int/SunPlay/partidas/p1/prueba/partida.sav") && !c.hal.misuse);
  // Sin sitio en la interna, se guarda en la unidad del juego: al sacarla no se ofrece guardar
  fs::remove_all("int/SunPlay/partidas");
  std::ofstream("int/SunPlay/partidas") << "";
  c.sys.vols.attach(drive("usb0", DriveKind::Usb, "SUNPLAY_USB", 2));  // se desconecto mas arriba
  CHECK(c.until([&] { return !c.sys.library.packages().empty(); }));
  JobState j;
  CHECK(c.sys.installer.install(c.sys.library.packages()[0], 1, j).empty()), c.run(300), c.key(0x3B);
  tg.frames = 0, CHECK(c.pick("Jugar") && c.until([&] { return tg.frames > 5; }));
  CHECK(fs::exists("usb0/SunPlay/partidas/p1/prueba"));
  c.sys.vols.lost("usb0"), c.sys.vols.detach("usb0");
  CHECK(c.until([&] { return c.u.quickOpen() && c.sys.host.state() == GameHost::State::Paused; }));
  c.run(300);
  CHECK(!c.u.focusOn("Guardar el progreso"));
  CHECK(c.pick("Salir al menú principal") && c.until([&] { return !c.sys.host.active(); }) && !c.hal.misuse);
}
static void frozen() {  // un juego colgado no se lleva la consola
  Con c;
  c.start();
  JobState j;
  c.sys.installer.install(c.sys.library.packages()[0], 1, j), c.run(100), c.key(0x3B);
  tg.frames = 0, CHECK(c.pick("Jugar") && c.until([&] { return tg.frames > 5; }));
  tg.hang = true;
  c.key(0x29, 3), CHECK(c.until([&] { return c.u.quickOpen(); }) && c.until([&] { return c.u.layers() == 3 && c.u.focusOn("Reiniciar"); }, 7000));
  CHECK(c.pick("Reiniciar") && c.hal.restarts == 1);
  tg.hang = false;
}
static void safe() {  // tras varios arranques fallidos
  Con c;
  c.hal.why = BootReason::Crash;
  for (int i = 0; i < 3; ++i) Recovery().boot(c.hal);
  c.sys.settings.wifiOn = true;
  c.start();
  CHECK(c.sys.bootReport.mode == Recovery::Mode::Safe && c.u.layers() == 2 && c.is("Entendido"));
  c.key(0x28), CHECK(c.u.focusOn("Diagnóstico") && c.pick("Diagnóstico") && c.until([&] { return c.u.layers() == 2; }));
}
static void speed() {  // memoria estable al recorrer paginas y coste de dibujar
  Con c;
  c.start();
  size_t first = 0;
  for (int i = 0; i < 120; ++i) {
    c.key((uint8_t)(0x3A + i % 5));
    if (i == 39) first = mallinfo2().uordblks;
  }
  const long grown = (long)mallinfo2().uordblks - (long)first;
  uint64_t t = 0;
  for (int i = 0; i < 40; ++i) {
    lv_obj_invalidate(lv_screen_active());
    const uint64_t a = micros();
    lv_refr_now(nullptr);
    t += micros() - a;
  }
  printf("  120 cambios de pagina: memoria %+ld bytes; pantalla completa en %.2f ms (PC)\n", grown, (double)t / 40000);
  CHECK(grown < 30000);
}
int main(int n, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  static const struct { const char* name; void (*f)(); } T[] = {{"arranque", boot}, {"teclado", keyboard}, {"raton", pointer}, {"recorrido", flow}, {"colgado", frozen}, {"seguro", safe}, {"memoria", speed}};
  if (n < 2) return puts("interfaz GRUPO (LVGL se inicia una vez por proceso)"), 2;
  fs::create_directories(v[1]), fs::current_path(v[1]);
  for (auto& t : T)
    if (!strcmp(v[1], t.name)) {
      clean();
      const uint64_t t0 = micros();
      t.f();
      printf("%-14s %s  %d comprobaciones, %.1f s\n", t.name, bad ? "MAL " : "bien", good + bad, (double)(micros() - t0) / 1e6);
    }
  fflush(stdout);
  _exit(bad != 0);
}
