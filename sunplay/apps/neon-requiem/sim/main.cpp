// NEON REQUIEM en el PC, sin ventana: ordenes por la linea de comandos y capturas.
//   juego DATOS PARTIDAS orden...
//     corre S | foto ARCHIVO.565 | tecla NOMBRE | mantiene NOMBRE | suelta NOMBRE | raton DX DY | boton N | espera MENU
//     partida MODO [dificultad [escuadron [distrito [cielo [npc]]]]] | mision N | ir X Z [grados] | mira GRADOS [alto]
//     coche TIPO | arma N | vida N | creditos N | hacha ... | estado | medidor | limpia
#include <map>
#include <thread>
#include "game.h"
#include "sim/pc_host.h"
namespace nr {
struct Probe {  // acceso de las pruebas a lo que el juego no ensena
  static void view(Game& g, float yaw, float pitch) { g.yaw_ = yaw, g.pitch_ = pitch; }
  static Rules& pick(Game& g) { return g.pick_; }
  static int focus(const Game& g) { return g.focus_; }
  static const Row* rows(const Game& g, int& n) { return n = g.nrow_, g.rows_; }
  static void title(Game& g, int x, int y) {
    const Hud& h = g.h_;
    static const uint16_t A[3] = {rgb(6, 4, 18), rgb(24, 110, 140), rgb(70, 230, 250)}, B[3] = {rgb(6, 4, 18), rgb(130, 20, 90), rgb(255, 74, 184)};
    for (int k = 0; k < 3; ++k) for (int q = k ? 0 : -1; q < (k ? 1 : 2); ++q) h.text(x + (k == 1 ? 2 : q), y + (k == 1 ? 2 : q), "NEON", A[k], 6), h.text(x + (k == 1 ? 2 : q), y + 48 + (k == 1 ? 2 : q), "REQUIEM", B[k], 4);
  }
  static bool has(const Game& g) { return g.hasMatch_; }
};
}
namespace nr { extern Camera* gFix; }
using namespace nr;
static const std::map<std::string, int> K = {{"arriba", K_UP}, {"abajo", K_DOWN}, {"izq", K_LEFT}, {"der", K_RIGHT}, {"intro", K_ENTER}, {"esc", K_ESC}, {"tab", K_TAB}, {"espacio", K_SPACE}, {"mayus", K_SHIFT}, {"ctrl", K_CTRL}, {"f3", K_F3}, {"fuego", KEY_MOUSE}, {"apunta", KEY_MOUSE + 1}};
static int code(const std::string& s) { const auto i = K.find(s); return i != K.end() ? i->second : s[0] >= 'a' && s[0] <= 'z' ? s[0] - 'a' + 4 : s[0] >= '1' && s[0] <= '9' ? s[0] - '1' + 30 : 0; }
int main(int c, char** v) {
  if (c < 3) return puts("uso: juego DATOS PARTIDAS orden..."), 2;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  static PcHost pc;
  host = &pc, pc.app = v[1], pc.save = v[2];
  static Game g;
  if (!g.begin()) return 3;
  double busy = 0, worst = 0;
  long frames = 0;
  bool clean = false;
  auto frame = [&] {
    const uint64_t t0 = pc.micros();
    ++g.perf.frames;
    g.update(kFrame);
    if (g.scene()) g.scene3d.gfx().geometry(0), g.scene3d.gfx().geometry(1), g.scene3d.gfx().raster(0);
    if (!clean) g.overlay();
    const uint64_t t1 = pc.micros();
    g.presented(t1);
    for (int k = 0; k < 3 && g.background(); ++k) {}
    if (g.ran > 40) busy += (double)(t1 - t0), worst = std::max(worst, (double)(t1 - t0)), ++frames;
  };
  auto run = [&](float s) { for (int i = 0; i < std::max(1, (int)(s * 30 + .5f)); ++i) frame(); };
  auto tap = [&](int k) { g.input.key((uint8_t)k, true, pc.micros()), frame(), g.input.key((uint8_t)k, false, pc.micros()), frame(); };
  int bad = 0;
  for (int i = 3; i < c; ++i) {
    const std::string o = v[i];
    auto arg = [&](const char* d) -> const char* { return i + 1 < c ? v[++i] : d; };
    auto num = [&](float d) { if (i + 1 < c && (isdigit(v[i + 1][0]) || ((v[i + 1][0] == '-' || v[i + 1][0] == '.') && (isdigit(v[i + 1][1]) || v[i + 1][1] == '.')))) return (float)atof(v[++i]); return d; };
    if (o == "corre") run(num(1));
    else if (o == "carga") { int k = 0; while (g.screen == Screen::Load && ++k < 400) frame(); if (g.error) printf("error: %s\n", g.error), ++bad; }
    else if (o == "foto") { FILE* f = fopen(arg("x.565"), "wb"); fwrite(g.pixels(), 2, kW * kH, f), fclose(f); }
    else if (o == "tecla") tap(code(arg("a")));
    else if (o == "mantiene") g.input.key((uint8_t)code(arg("a")), true, pc.micros());
    else if (o == "suelta") g.input.key((uint8_t)code(arg("a")), false, pc.micros());
    else if (o == "raton") { const int x = (int)num(0), y = (int)num(0); g.input.move(x, y, pc.micros()); frame(); }
    else if (o == "partida") { Rules r; r.mode = (Mode)(int)num(0), r.level = (Level)(int)num(1), r.squad = (uint8_t)num(2), r.district = (int8_t)num(0), r.sky = (Sky)(int)num(0); const int n = (int)num(0); if (n) g.settings.npcs = (uint16_t)n; g.startMatch(r); run(.4f); }
    else if (o == "mision") { Rules r; r.mode = Mode::Tactical, r.mission = (uint8_t)num(0), r.squad = 2; g.startMatch(r); run(.4f); }
    else if (o == "ir") { Actor& a = g.world.me(); if (a.car >= 0) g.world.leaveCar(0); a.p.x = num(1000), a.p.z = num(1000), a.p.y = city->terrain(a.p.x, a.p.z) + .3f, a.v = {}; const float y = num(-999); if (y > -900) Probe::view(g, y * PI / 180, -.05f); run(.6f); }
    else if (o == "mira") { const float y = num(0) * PI / 180, p = num(-3) * PI / 180; Probe::view(g, y, p); }
    else if (o == "coche") { World& w = g.world; const int k = (int)num(0); int b = -1; for (int q = 0; q < w.nCars && b < 0; ++q) if (w.car_[q].state == Traffic::Parked) b = q; Vehicle& q = w.car_[b]; q.kind = (Car)k, q.hp = kCar[k].hp, q.p = w.me().p + fwd(w.me().yaw) * 4, q.yaw = w.me().yaw, w.enterCar(0, b, 0); }
    else if (o == "averia") { World& w = g.world; int b = -1; float d = 1e9f; for (int q = 0; q < w.nCars; ++q) if (w.car_[q].state != Traffic::Free) { const float e = dist2(w.car_[q].p, w.me().p); if (e < d) d = e, b = q; } if (d > 100) { b = 0; w.car_[0].state = Traffic::Parked, w.car_[0].p = w.me().p + fwd(w.me().aimYaw) * 9, w.car_[0].p.y = w.groundY(w.car_[0].p), w.car_[0].yaw = w.me().aimYaw + 1.2f; } w.hitCar(b, 9999, 0); }   // el coche mas cercano entra en llamas
    else if (o == "arma") { Loadout& l = g.world.me().bag; const int k = (int)num(14); const GunInfo& q = kGun[k]; l.gun[0] = (uint8_t)k, l.mag[0] = (uint8_t)q.mag, l.wear[0] = 100, l.ammo[(int)q.ammo] = kAmmo[(int)q.ammo].most, l.cur = q.cls == GunClass::Melee ? 2 : 0; if (l.cur == 2) l.melee = (uint8_t)k; }
    else if (o == "gira") { const float y = num(90) * PI / 180; Probe::view(g, g.world.me().aimYaw + y, -.05f); g.input.menu(); }
    else if (o == "vida") g.world.me().hp = num(100);
    else if (o == "creditos") g.profile.credits = (uint32_t)num(9999);
    else if (o == "abre") g.open((Screen)(int)num(3)), run(.3f);
    else if (o == "campana") g.profile.missions = (uint8_t)num(63);
    else if (o == "medidor") g.settings.meter = !g.settings.meter;
    else if (o == "limpia") clean = !clean;                                     // sin textos: para portada y capturas
    else if (o == "camara") { static Camera k; gFix = &k; const float x = num(0), y = num(0), z = num(0), a = num(0) * PI / 180, b = num(0) * PI / 180; k.eye = {x, city->terrain(x, z) + y, z}, k.at = k.eye + V3{sinF(a) * cosF(b), sinF(b), cosF(a) * cosF(b)} * 10, k.fovY = num(50), k.zNear = .3f, k.zFar = 700; }
    else if (o == "rotulo") { const int x = (int)num(10); Probe::title(g, x, (int)num(10)); }
    else if (o == "guarda") printf("guardar: %d\n", g.saveNow());
    else if (o == "estado") {
      World& w = g.world;
      if (const int q = w.a_[0].car; q >= 0) { Vehicle k = w.car_[q]; V3 n{}; const float m = w.carWorld(q, &n); w.car_[q] = k; printf("  coche %d (%.2f %.2f) rumbo %.3f a %.2f m/s, ultima buena (%.2f %.2f %.3f), metido %.3f hacia %.2f %.2f", q, (double)k.p.x, (double)k.p.z, (double)k.yaw, (double)k.speed, (double)k.okP.x, (double)k.okP.z, (double)k.okYaw, (double)m, (double)n.x, (double)n.z); for (int o2 = 0; o2 < w.nCars; ++o2) { V3 z; float d; if (o2 != q && w.car_[o2].state != Traffic::Free && World::overlap(k, w.car_[o2], .3f, z, d)) printf(", toca el %d", o2); } puts(""); }
      const Actor& a = w.a_[0];
      printf("pantalla %d, t %.0f, jugador (%.0f %.1f %.0f) vida %.0f, vivos %d, equipos %d, zona %.0f, NC %lu+%d, %.2f ms por imagen (peor %.1f), IA %.2f ms, construidos %d, no caben %d\n", (int)g.screen, (double)w.now, (double)a.p.x, (double)a.p.y, (double)a.p.z, (double)a.hp, w.operatorsLeft, w.teamsLeft, (double)w.zone.r, (unsigned long)g.profile.credits, w.earned, frames ? busy / (double)frames / 1e3 : 0, worst / 1e3, (double)w.cost(), g.scene3d.stats.built, g.scene3d.stats.late);
    } else printf("orden desconocida: %s\n", o.c_str()), ++bad;
  }
  return bad != 0;
}
