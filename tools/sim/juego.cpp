// Juega partidas con un guion, sin placa: mismas pantallas, mismas teclas (codigos USB HID),
// misma carga por sectores. Guarda capturas y comprueba que nada se quede bloqueado.
//
//   juego USB CONFIG ordenes...
//   tap T | hold T s | +T | -T | mouse dx dy | click | wheel n | run s | shot NOMBRE | wait PANTALLA [s]
//   (con HILOS=1 en el entorno, dibujo, archivos y sonido van en hilos aparte, como en la placa)
//   buscado N | equipo N | robo | pelea | ley | boton 0-3 (raton) | posa CUERPO GESTO EQUIPO LADO   (criminalidad)
//   unplug | plug | tp x z yaw | hour h | sky n | poi NOMBRE | money n | stat | drive x z vmax | mix ARCHIVO s
#include <map>
#include <thread>
#include <vector>
#include "tools/sim/bot.h"
#include "tools/sim/host.h"
using namespace gp4;
static size_t gBig, gFast;
void* gp4::bigAlloc(size_t n) { return gBig += n, calloc(1, n); }
void* gp4::fastAlloc(size_t n) {
  if (getenv("MEM")) printf("memoria rapida: %zu\n", n);
  return gFast += n, calloc(1, n);
}
static const char* const kScreen[] = {"Launcher", "Install", "Loading", "Intro", "Main", "Play", "Pause", "Slots", "Options", "Graphics", "Keys", "Credits", "Map", "Shop", "Phone", "Confirm", "Lost", "Stats", "Fatal", "Board", "Bench", "Busted"};
static uint8_t hid(const std::string& k) {
  static const std::map<std::string, int> M{{"ENTER", 0x28}, {"ESC", 0x29}, {"BACK", 0x2A}, {"TAB", 0x2B}, {"SPACE", 0x2C}, {"UP", 0x52}, {"DOWN", 0x51}, {"LEFT", 0x50}, {"RIGHT", 0x4F}, {"SHIFT", 0xE1}, {"CTRL", 0xE0}, {"PLUS", 0x2E}, {"MINUS", 0x2D}, {"F3", 0x3C}};
  if (k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z') return (uint8_t)(4 + k[0] - 'A');
  auto i = M.find(k);
  if (i == M.end()) printf("tecla desconocida: %s\n", k.c_str()), exit(2);
  return (uint8_t)i->second;
}
int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  if (c < 3) return puts("juego USB CONFIG ordenes..."), 2;
  HostPlatform P(v[1], getenv("SRC"), v[2]);
  static Game G;
  static Controls K;
  if (!G.begin(&P)) return puts("sin memoria"), 1;
  std::vector<uint8_t> down;
  uint8_t mod = 0, btn = 0;
  auto report = [&] {
    uint8_t k[6] = {};
    for (size_t i = 0; i < down.size() && i < 6; ++i) k[i] = down[i];
    K.keyboardReport(mod, k);
  };
  auto press = [&](uint8_t k, bool on) {
    if (k >= 0xE0) mod = (uint8_t)(on ? mod | 1 << (k - 0xE0) : mod & ~(1 << (k - 0xE0)));
    else {
      std::erase(down, k);
      if (on) down.push_back(k);
    }
    report();
  };
  const float dt = 1 / 30.f;
  const int64_t perFrame = getenv("IO") ? atoll(getenv("IO")) : 700000;  // ~20 MB/s: ritmo de una USB 2.0
  double drawMs = 0, updMs = 0;
  int frames = 0, scenes = 0, maxOut = 0, dropped = 0;
  static int16_t snd[kAudioRate / 30];
  FILE* rec = nullptr;
  // Mismo reparto que firmware/main: archivos y sonido por su cuenta, y el dibujo entre dos.
  const bool par = getenv("HILOS");
  std::atomic<bool> stop{false};
  std::vector<std::thread> side;
  auto end = [&] {
    stop = true;
    for (auto& t : side) t.join();
    side.clear();
  };
  auto both = [&](auto f) {
    std::thread t([&] { f(1); });
    f(0), t.join();
  };
  P.fixed = !par;
  if (par) {
    side.emplace_back([&] { while (!stop) if (!G.io()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
    side.emplace_back([&] {
      static int16_t b[128];
      while (!stop) G.audio.mix(b, 128), std::this_thread::sleep_for(std::chrono::milliseconds(1));
    });
  }
  auto now = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
  auto frame = [&](bool draw) {
    P.clock += 33333;
    const double a = now();
    G.update(dt, K.take(G.cfg));
    const double b = now();
    if (G.scene() && (draw || par)) {
      if (par) G.gfx()->endScene(), both([&](int k) { G.gfx()->geometry(k); }), both([&](int k) { G.gfx()->raster(k); });
      else G.gfx()->renderSingle();
      const GfxStats s = G.gfx()->stats();
      maxOut = std::max(maxOut, s.trisOut), dropped += s.trisDropped, ++scenes;
    }
    if (draw) G.overlay(dt);
    else {  // los menus viven en overlay(): hay que ejecutarlo tambien al avanzar deprisa
      G.overlay(dt);
    }
    updMs += b - a, drawMs += now() - b;
    G.perf.endFrame(33333);
    ++frames;
    if (par) return std::this_thread::sleep_for(std::chrono::milliseconds(1));
    P.drive().budget = perFrame;
    for (int i = 0; i < 64 && P.drive().budget > 0 && G.io(); ++i) {}
    G.audio.mix(snd, kAudioRate / 30);
    if (rec) fwrite(snd, 2, kAudioRate / 30, rec);
  };
  auto shot = [&](const char* nm) {
    frame(true);
    char f[160];
    snprintf(f, sizeof f, "%s.565", nm);
    FILE* o = fopen(f, "wb");
    fwrite(G.pixels(), 2, 320 * 180, o);
    fclose(o);
  };
  Autopilot ap;
  for (int i = 3; i < c; ++i) {
    const std::string a = v[i];
    auto f = [&] { return i + 1 < c ? (float)atof(v[++i]) : 0.f; };
    auto w = [&] { return std::string(i + 1 < c ? v[++i] : ""); };
    if (a[0] == '+') press(hid(a.substr(1)), true);
    else if (a[0] == '-') press(hid(a.substr(1)), false);
    else if (a == "tap") {
      const uint8_t k = hid(w());
      press(k, true), frame(false), press(k, false), frame(false);
    } else if (a == "hold") {
      const uint8_t k = hid(w());
      press(k, true);
      for (int n = (int)(f() / dt); n > 0; --n) frame(false);
      press(k, false), frame(false);
    } else if (a == "run")
      for (int n = (int)(f() / dt); n > 0; --n) frame(false);
    else if (a == "mouse") {
      const int x = (int)f(), y = (int)f();
      K.mouseReport(btn, x, y, 0), frame(false);
    } else if (a == "click")
      K.mouseReport(1, 0, 0, 0), frame(false), K.mouseReport(0, 0, 0, 0), frame(false);
    else if (a == "wheel")
      K.mouseReport(btn, 0, 0, (int)f()), frame(false);
    else if (a == "shot")
      shot(w().c_str());
    else if (a == "wait") {
      const std::string s = w();
      float lim = 60;
      if (i + 1 < c && isdigit(v[i + 1][0])) lim = f();
      int n = 0;
      while (s != kScreen[(int)G.screen] && n < lim / dt) frame(false), ++n;
      printf("%s %s tras %.1f s\n", s == kScreen[(int)G.screen] ? "ok:" : "FALLO: sigue en otra pantalla, se esperaba", s.c_str(), n * dt);
      if (s != kScreen[(int)G.screen]) printf("  pantalla actual %s %s\n", kScreen[(int)G.screen], G.error ? G.error : "");
    } else if (a == "unplug") P.drive().plugged = false;
    else if (a == "plug") P.drive().plugged = true;
    else if (a == "tp") {
      V3 p;
      p.x = f(), p.z = f();
      const float y = f() * PI / 180;
      float q, l;
      const int e = G.s->world->nearestEdge(p.x, p.z, 200, &q, &l);
      if (e >= 0) p.y = G.s->world->along(e, q, 0).y + 1;
      G.s->go(Session::Go::Place, -1, p, y);
      do frame(false);
      while (G.s->moving());
    } else if (a == "poi") {
      const int k = G.s->world->poiNamed(w().c_str());
      if (k < 0) return puts("no existe ese sitio"), 2;
      const WPoi& p = G.s->poi(k);
      G.s->go(Session::Go::Place, -1, V3{p.x, p.y + .5f, p.z}, p.yaw);
      do frame(false);
      while (G.s->moving());
    } else if (a == "mission") {  // juega la siguiente mision (o el trabajo en curso) de principio a fin
      Bot bot;
      if (getenv("FAST")) bot.fast = (float)atof(getenv("FAST"));
      Input in;
      const bool had = G.mis->active();
      const uint32_t was = G.mis->done;
      const int which = had ? -1 : G.mis->offered();
      const JobKind job = had ? G.mis->job : JobKind::Story;
      const char* last = nullptr;
      int n = 0;
      bool started = had, shots = getenv("MSHOTS") != nullptr;
      float hp = 100;
      int unst = 0;
      const int most = (int)(30 * (getenv("MAXT") ? atof(getenv("MAXT")) : 840));
      for (; n < most; ++n) {
        bot.update(dt, G, in);
        for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_BRAKE, A_RUN}) press(G.cfg.key[q], in.on(q));
        if (bot.tapF) press(G.cfg.key[A_VEHICLE], true);
        if (bot.tapE) press(G.cfg.key[A_USE], true);
        if (in.lookX != 0 || in.lookY != 0) K.mouseReport(0, (int)(in.lookX / (.0011f * (.35f + G.cfg.sens * .13f))), (int)(in.lookY / (.0011f * (.35f + G.cfg.sens * .13f))), 0);
        frame(false);
        if (bot.tapF) press(G.cfg.key[A_VEHICLE], false);
        if (bot.tapE) press(G.cfg.key[A_USE], false);
        started |= G.mis->active();
        if (G.mis->vehicle() >= 0) hp = fminf(hp, G.s->cars[G.mis->vehicle()].health);
        if (G.mis->objective != last) {
          last = G.mis->objective;
          if (getenv("V")) printf("  t=%5.0f %s (%.0f, %.0f) prisa %.0f\n", n * dt, last ? last : "-", G.s->player.pos().x, G.s->player.pos().z, G.mis->timer);
        }
        if (getenv("V") && *getenv("V") == '2' && n % 300 == 299)
          printf("    t=%.0f %.1f %.1f estado %d vel %.1f camino %d teclas %d gps %.0f mov %d pant %d\n", n * dt, G.s->player.pos().x, G.s->player.pos().z, (int)G.s->player.state, G.s->player.speed(), (int)bot.ap.way.size(), (int)in.on(A_FORWARD), G.s->gps.meters, (int)G.s->moving(), (int)G.screen);
        if (getenv("V") && bot.ap.unstuck != unst) {
          unst = bot.ap.unstuck;
          const V3 q = G.s->player.pos();
          if (unst % 3 == 1 || *getenv("V") == '3') printf("    atasco t=%.0f en %.1f %.1f %.1f estado %d gps %.0f m hacia %.0f %.0f\n", n * dt, q.x, q.y, q.z, (int)G.s->player.state, G.s->gps.meters, G.s->gps.to.x, G.s->gps.to.z);
        }
        if (shots && n % 240 == 239) {
          char nm[40];
          snprintf(nm, sizeof nm, "m%03d", n / 240);
          shot(nm);
        }
        if (G.mis->failed() || (started && !G.mis->active() && G.mis->bannerT > 0)) break;
      }
      for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_BRAKE, A_RUN}) press(G.cfg.key[q], false);
      const bool ok = !G.mis->failed() && started && !G.mis->active() && (job != JobKind::Story || G.mis->done != was);
      printf("%s %s en %.0f s: %s | vehiculo %.0f %% atascos %d (max %.0f s) gruas %d dinero %d\n", ok ? "ok:" : "FALLO:", which >= 0 ? kMission[which].title : "trabajo", n * dt, G.mis->sub, hp, bot.ap.unstuck, bot.ap.maxStuck, bot.rescues, G.s->eco.money);
      if (!ok && G.mis->vehicle() >= 0) {
        const V3 q = G.s->cars[G.mis->vehicle()].p, d = G.s->cars.door(G.mis->vehicle()), p = G.s->player.pos();
        printf("  jugador %.1f %.1f %.1f estado %d | coche %.1f %.1f %.1f puerta %.1f %.1f\n", p.x, p.y, p.z, (int)G.s->player.state, q.x, q.y, q.z, d.x, d.z);
      }
      if (G.mis->failed()) G.mis->giveUp();
    } else if (a == "boton") {  // botones del raton mantenidos: 1 izquierdo, 2 derecho, 3 los dos
      btn = (uint8_t)f();
      K.mouseReport(btn, 0, 0, 0), frame(false);
    } else if (a == "buscado") {
      G.s->crime.wanted.set((int)f(), G.s->player.pos());
    } else if (a == "equipo") {
      G.s->crime.gear = (uint8_t)f(), G.s->crime.ammo = 40;
    } else if (a == "robo") {  // se planta junto a un coche parado con conductor
      Session& S = *G.s;
      int k = -1;
      for (int n = 0; n < 900 && k < 0; ++n) {
        frame(false);
        for (int i = 0; i < Vehicles::kMax && k < 0; ++i)
          if (const Vehicle& q = S.cars[i]; q.mode == CarMode::Rail && q.driver && !q.police && q.kind != CarKind::Bus && len(q.p - S.player.p) < 80 && fabsf(q.speed()) < 1) k = i;
      }
      if (k < 0) puts("FALLO: no hay coches parados cerca");
      else {
        S.traffic.driver(k).pause = 9;
        S.player.place(S.cars.door(k) + S.cars[k].side() * .8f + V3{0, .2f, 0}, S.cars[k].yaw - PI / 2);
        S.cam.reset(S.player.target());
        S.cam.yaw = S.cars[k].yaw + .5f;
      }
    } else if (a == "pelea") {
      printf("%s pelea entre vecinos\n", G.s->crime.brawl() ? "ok:" : "FALLO: no hay candidatos para una");
    } else if (a == "posa") {  // figura quieta delante del jugador: cuerpo gesto equipo lado
      const V3 u{sinf(G.s->cam.yaw), 0, cosf(G.s->cam.yaw)};
      Look l;
      l.body = (uint8_t)f();
      const Anim an = (Anim)(int)f();
      const int gr = (int)f();
      const float side = f();
      const V3 at = G.s->player.p + u * 2.2f + V3{u.z, 0, -u.x} * side;
      const int k = G.s->crowd.script(l, at, atan2f(-u.x, -u.z));
      G.s->crowd.ped[k].nside = (int8_t)an, G.s->crowd.ped[k].gear = (uint8_t)gr;
    } else if (a == "ley") {
      const CrimeSystem& c = G.s->crime;
      const auto& q = c.police.stats;
      printf("estrellas %d fase %d calor %.0f oculto %.0f%% visto %d | patrullas %d agentes %d enviadas %d adoptadas %d controles %d | infracciones %d (vistas %d avisadas %d sin testigos %d) | detencion %d agarre %.2f | proyectiles %d chispas %d | salud %.0f\n", c.wanted.stars(), (int)c.wanted.phase, c.wanted.heat, c.wanted.hidden() * 100, c.police.seen(), q.units, q.officers, q.dispatched, q.adopted, q.blocks, c.stats.crimes, c.stats.seen,
             c.stats.reported, c.stats.unseen, (int)c.arrest, c.grab, c.fx.shots(), c.fx.sparks(), G.s->player.health);
      for (int i = 0; i < Police::kUnits; ++i)
        if (const Unit& u = c.police.unit[i]; u.st != Unit::St::Free) {
          const Vehicle& v = G.s->cars[u.car];
          printf("  patrulla %d estado %d tipo %d coche %d modo %d a %.0f m v %.1f salud %.0f ve %d dentro %d fuera %d %d atasco %.1f lejos %.1f\n", i, (int)u.st, (int)u.kind, u.car, (int)v.mode, len(v.p - G.s->player.pos()), v.speed(), v.health, u.sees, u.seats, u.crew[0], u.crew[1], u.stuck, u.away);
        }
      for (int i = 0; i < Crowd::kMax; ++i)
        if (const Ped& p = G.s->crowd.ped[i]; c.police.officer(i)) printf("  agente %d estado %d a %.1f m patrulla %d contra %d equipo %d salud %.0f\n", i, (int)p.st, len(p.p - G.s->player.pos()), p.unit, p.foe, p.gear, p.hp);
    } else if (a == "gente") {  // que hace cada peaton; los sentados, con su sitio
      int n[32] = {};
      for (const Ped& q : G.s->crowd.ped)
        if (q.on) {
          ++n[(int)q.st];
          if (q.st == PedDo::Sit) printf("  sentado en %.1f %.1f %.1f rumbo %.2f\n", q.p.x, q.p.y, q.p.z, q.yaw);
        }
      printf("andan %d esquina %d esperan %d cruzan %d parados %d hablan %d sentados %d a puerta %d bus %d\n", n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], n[8] + n[9] + n[10]);
    } else if (a == "rays") {  // que hay alrededor del jugador: distancia libre en 16 rumbos y a varias alturas
      const V3 p = G.s->player.pos();
      for (float y : {.2f, .7f, 1.2f}) {
        printf("alto %.1f:", y);
        for (int i = 0; i < 16; ++i) {
          const V3 h = p + V3{0, y, 0};
          printf(" %.1f", 8 * G.s->col.ray(h, h + V3{sinf(i * PI / 8), 0, cosf(i * PI / 8)} * 8.f, .3f));
        }
        puts("");
      }
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Vehicle& c = G.s->cars[i];
        if (c.mode != CarMode::None && len(c.p - p) < 9) printf("  coche %d salud %.0f gasolina %.3f v %.2f %.2f gas %.1f aire %d modo %d en %.1f %.1f %.1f yaw %.2f\n", i, G.s->cars[i].health, G.s->cars[i].fuel, G.s->cars[i].v.x, G.s->cars[i].v.z, G.s->cars[i].throttle, G.s->cars[i].air, (int)c.mode, c.p.x, c.p.y, c.p.z, c.yaw);
      }
      if (const int k = G.mis->camCar; k >= 0) {  // coche al que se sigue: por que no avanza
        const Vehicle& c = G.s->cars[k];
        const Driver& d = G.s->traffic.driver(k);
        printf("  seguido %d modo %d en %.1f %.1f v %.1f curva %d paso %d de %d espera %.1f bloqueado %.1f obstaculo %d ritmo %.2f\n", k, (int)c.mode, c.p.x, c.p.z, d.v, d.inCurve, d.ipath, d.npath, d.wait, d.blocked, d.obstacle, d.pace);
        for (int i = 0; i < Vehicles::kMax; ++i)
          if (const Vehicle& q = G.s->cars[i]; i != k && q.mode != CarMode::None && len(q.p - c.p) < 16) printf("    junto a el: %d modo %d en %.1f %.1f yaw %.2f v %.1f\n", i, (int)q.mode, q.p.x, q.p.z, q.yaw, q.speed());
      }
    } else if (a == "skip") {  // da por hechas las n primeras misiones
      G.mis->done = (1u << (int)f()) - 1;
    } else if (a == "bus") {  // espera el autobus en la parada k, sube, viaja una parada y baja
      const int k = (int)f();
      Session& S = *G.s;
      if (k >= S.traffic.nstops()) {
        puts("fin de paradas");
        continue;
      }
      const BusStop b = S.traffic.stops()[k];
      S.go(Session::Go::Place, -1, b.p + V3{0, .6f, 0}, 0);
      do frame(false);
      while (S.moving());
      auto until = [&](float secs, auto ok) {
        int n = 0;
        while (n < secs * 30 && !ok()) frame(false), ++n;
        return n / 30.f;
      };
      const float t1 = until(150, [&] {
        if (static int q = 0; getenv("V") && ++q % 300 == 0) S.traffic.dumpLines();
        return S.prompt().what == Do::Bus;
      });
      if (S.prompt().what != Do::Bus) {
        printf("FALLO: parada %d linea %d (%.0f, %.0f): no pasa ningun autobus en %.0f s\n", k, b.line, b.p.x, b.p.z, t1);
        S.traffic.dumpLines();
        continue;
      }
      press(G.cfg.key[A_USE], true), frame(false), press(G.cfg.key[A_USE], false);
      for (int i = 0; i < 15; ++i) frame(false);
      const bool on = S.player.state == PState::Ride;
      const V3 from = S.player.pos();
      until(12, [&] { return S.prompt().what != Do::Bus && S.cars[std::max(0, S.player.car())].speed() > 1; });
      int tick = 0;
      const float t2 = until(240, [&] {
        if (getenv("V") && ++tick % 300 == 0) {
          const Driver& d = S.traffic.driver(S.player.car());
          const V3 p = S.player.pos();
          printf("  %.0f %.0f v %.1f carril %d s %.0f/%.0f sig %d curva %d ipath %d espera %.0f bloq %.0f obst %d pausa %.1f parada %d dlat %.1f\n", p.x, p.z, d.v, d.lane, d.s, S.traffic.lanes.length(d.lane), d.next, d.inCurve, d.ipath, d.wait, d.blocked, d.obstacle, d.pause, d.stop, d.dlat);
          for (int i = 0; i < Vehicles::kMax; ++i)
            if (const Vehicle& q = S.cars[i]; d.wait > 8 && i != S.player.car() && q.mode != CarMode::None && len(q.p - p) < 18) {
              const Driver& e = S.traffic.driver(i);
              printf("     %d modo %d %s en %.0f %.0f v %.1f carril %d s %.0f sig %d curva %d espera %.0f\n", i, (int)q.mode, carTune(q.kind).name, q.p.x, q.p.z, q.speed(), e.lane, e.s, e.next, e.inCurve, e.wait);
            }
        }
        return S.player.state != PState::Ride || (S.cars[S.player.car()].speed() < .1f && S.traffic.driver(S.player.car()).pause > 0);
      });
      const float d = len(S.player.pos() - from);
      press(G.cfg.key[A_USE], true), frame(false), press(G.cfg.key[A_USE], false);
      const float t3 = until(8, [&] { return S.player.state == PState::Foot; });
      printf("%s: parada %d linea %d (%.0f, %.0f): espera %.0f s, sube %d, viaja %.0f m en %.0f s, baja en %.1f s\n", on && t3 < 8 && d > 50 ? "ok" : "FALLO", k, b.line, b.p.x, b.p.z, t1, on, d, t2, t3);
    } else if (a == "walk") {  // dentro de un local: anda hasta mostrador|asiento|cama|salida
      const std::string k = w();
      const WInteriorData* R = G.s->inside() >= 0 ? G.s->col.room.d : nullptr;
      if (!R) printf("FALLO: walk fuera de un local\n");
      else {
        V3 to{0, 0, R->d / 2 - .9f};
        float best = 1e9f;
        const int use = k == "mostrador" ? USE_COUNTER : k == "asiento" ? USE_SEAT : k == "cama" ? USE_BED : -1;
        for (uint32_t i = 0; i < R->nspot && use >= 0; ++i) {
          const InteriorSpot& q = G.s->col.room.spot[i];
          if (q.use == use && len(V3{q.x, 0, q.z} - G.s->player.p) < best) to = {q.x, 0, q.z}, best = len(to - G.s->player.p);
        }
        Autopilot ap;
        Input in;
        int n = 0;
        while (n < 450 && !ap.walk(*G.s, in, dt, to, use < 0 ? .4f : .9f, false)) {
          for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_RUN}) press(G.cfg.key[q], in.on(q));
          if (in.lookX != 0) K.mouseReport(0, (int)(in.lookX / (.0011f * (.35f + G.cfg.sens * .13f))), 0, 0);
          frame(false), ++n;
        }
        for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_RUN}) press(G.cfg.key[q], false);
        for (int i = 0; i < 12; ++i) frame(false);
        printf("%s: %s en %.1f s: '%s'\n", n < 450 && (use < 0 || best < 1e8f) ? "ok" : "FALLO", k.c_str(), n * dt, G.s->prompt().text);
      }
    } else if (a == "own") {  // coche de la clase k junto al jugador, que queda en su puerta
      const int c = G.s->deliver((CarKind)(int)f(), 0, 100, 1);
      if (c >= 0) G.s->player.place(G.s->cars.door(c), G.s->cars[c].yaw);
      else printf("FALLO: no cabe el coche\n");
    } else if (a == "job") {
      const int k = (int)f();
      printf("%s trabajo %d\n", (k == 0 ? G.mis->startDelivery() : k == 1 ? G.mis->startTaxi() : G.mis->startRace(k - 2)) ? "ok:" : "FALLO: no empieza el", k);
    } else if (a == "cam") {  // plano suelto: ojo x y z, mira x y z, campo, hora, clima (alturas sobre el suelo)
      static Shot q;
      q.eye0.x = f(), q.eye0.y = f(), q.eye0.z = f(), q.at0.x = f(), q.at0.y = f(), q.at0.z = f();
      q.eye1 = q.eye0, q.at1 = q.at0, q.time = 9, q.fov = f(), q.hour = f(), q.sky = (Sky)(int)f(), q.text = nullptr, q.flags = 0;
      Director D;
      D.bars = false;
      D.play(&q, 1, false);
      for (int n = 0; n < 400 && !(D.showing() && D.shotTime() > 1); ++n) {
        D.update(dt, *G.s);
        while (G.io()) {}
      }
      G.s->drawPlay();
      if (getenv("DUMP")) G.s->stream.dump(), fflush(stdout);
      G.gfx()->renderSingle();
      const Hud h{G.pixels(), 320, 180};
      D.overlay(h);
      G.s->overlay(h, dt);
      int near = 0;
      for (int k = 0; k < Vehicles::kMax; ++k) near += G.s->cars[k].mode == CarMode::Rail && len(G.s->cars[k].p - G.s->cam.camera().eye) < 100;
      h.printf(4, 4, 0xFFFF, "%s coches %d tri %d", v[i + 1], near, G.gfx()->stats().trisOut);
      char nm[160];
      snprintf(nm, sizeof nm, "%s.565", w().c_str());
      FILE* o = fopen(nm, "wb");
      fwrite(G.pixels(), 2, 320 * 180, o), fclose(o);
      D.stop(*G.s);
    } else if (a == "hour") G.s->weather.setHour(f());
    else if (a == "sky") G.s->weather.setSky((Sky)(int)f()), G.s->weather.snap();
    else if (a == "money") G.s->eco.money = (int)f();
    else if (a == "rec") rec = fopen(w().c_str(), "wb");
    else if (a == "drive") {
      V3 t;
      t.x = f(), t.z = f();
      const float vm = f();
      G.s->gps.set(t, "destino");
      if (G.s->player.driving()) G.s->cars[G.s->player.car()].fuel = 1, G.s->cars[G.s->player.car()].health = 100;  // lleno y reparado: aqui se prueba el mundo
      Input in;
      bool there = false;
      int n = 0;
      for (; n < 30 * 400 && !there && G.s->player.driving(); ++n) {
        there = ap.drive(*G.s, in, dt, 14, vm);
        if (G.s->player.stuck > 14) press(G.cfg.key[A_USE], n & 1), G.s->player.stuck = n & 1 ? 20 : 5;
        for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_BRAKE}) press(G.cfg.key[q], in.on(q));
        frame(false);
      }
      for (Action q : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_BRAKE}) press(G.cfg.key[q], false);
      printf("%s conduccion %.0f s, %d atascos\n", there ? "ok:" : "FALLO:", n * dt, ap.unstuck);
    } else if (a == "stat") {
      const V3 p = G.s->where();
      printf("pantalla %s t=%.0f pos %.0f %.1f %.0f %s | dinero %d deuda %d salud %.0f | mision %d/%d obj '%s' hechas %x sitios %x | tri max %d perdidos %d | cortes de musica %u robos %d | ram grande %.2f MB rapida %.1f KB | guardado %s\n", kScreen[(int)G.screen], G.played, p.x, p.y, p.z, G.playing ? G.s->street() : "-",
             G.s->eco.money, G.s->eco.debt, G.s->player.health, (int)G.mis->job, G.mis->index, G.mis->objective ? G.mis->objective : "", G.mis->done, G.mis->spots, maxOut, dropped, G.audio.stats.underruns.load(), G.audio.stats.stolen, gBig / 1048576., gFast / 1024.,
             G.saves.busy() ? "en marcha" : G.saves.lastOk() ? "bien" : "FALLO");
    } else
      return end(), printf("orden desconocida: %s\n", a.c_str()), 2;
  }
  end();
  printf("%d frames, logica %.2f ms, dibujo %.2f ms (PC)\n", frames, updMs / frames, drawMs / frames);
  if (rec) fclose(rec);
}
