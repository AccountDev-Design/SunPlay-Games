// Pruebas del sistema de criminalidad: los escenarios del encargo, jugados con el juego completo.
//
//   prueba_crimen USB [N]     USB: carpeta preparada con preparar_usb.py; N: un solo escenario (1..15)
//
// Se maneja con teclas y raton, como una persona. En CADA paso se vigila ademas que nadie se
// teletransporte, que no aparezca ni desaparezca nada a la vista, que las tablas no se desborden y que
// no salgan numeros invalidos. Termina con codigo 1 si algo falla.
#include <algorithm>
#include <cstdarg>
#include <cstring>
#include <vector>
#include "tools/sim/bot.h"
#include "gp4/pack.h"
#include "tools/sim/host.h"
using namespace gp4;
static size_t gBig, gFast;
void* gp4::bigAlloc(size_t n) { return gBig += n, calloc(1, n); }
void* gp4::fastAlloc(size_t n) { return gFast += n, calloc(1, n); }
namespace {
int fails = 0, checks = 0;
void check(bool ok, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void check(bool ok, const char* fmt, ...) {
  char b[300];
  va_list a;
  va_start(a, fmt);
  vsnprintf(b, sizeof b, fmt, a);
  va_end(a);
  ++checks, fails += !ok;
  printf("  %s %s\n", ok ? "ok   " : "FALLO", b);
}
float flat(V3 a, V3 b) { return hypotf(a.x - b.x, a.z - b.z); }
constexpr float dt = 1 / 30.f;
struct Sim {
  HostPlatform P;
  Game& G;
  Controls K;
  uint8_t mod = 0, btn = 0;
  std::vector<uint8_t> down;
  // Vigilancia
  struct Was {
    CarMode m;
    V3 p;
    CarKind k;
  } car[Vehicles::kMax];
  struct WasPed {
    bool on;
    uint32_t id;
    V3 p;
    PedDo st;
  } ped[Crowd::kMax];
  bool armed = false;
  int jumps = 0, pops = 0, nans = 0, frames = 0, maxUnits = 0, maxCops = 0, maxPeds = 0, maxCars = 0, maxShots = 0;
  bool sawArrest[5] = {};
  Sim(const char* usb, Game& g) : P(usb, nullptr, "/dev/null"), G(g) {}
  Session& S() { return *G.s; }
  CrimeSystem& C() { return G.s->crime; }
  void report() {
    uint8_t k[6] = {};
    for (size_t i = 0; i < down.size() && i < 6; ++i) k[i] = down[i];
    K.keyboardReport(mod, k);
  }
  void press(uint8_t k, bool on) {
    if (k >= 0xF0) btn = (uint8_t)(on ? btn | 1 << (k - 0xF0) : btn & ~(1 << (k - 0xF0))), K.mouseReport(btn, 0, 0, 0);
    else if (k >= 0xE0) mod = (uint8_t)(on ? mod | 1 << (k - 0xE0) : mod & ~(1 << (k - 0xE0)));
    else {
      std::erase(down, k);
      if (on) down.push_back(k);
    }
    report();
  }
  void key(Action a, bool on) { press(G.cfg.key[a], on); }
  void none() {
    down.clear(), mod = btn = 0, report(), K.mouseReport(0, 0, 0, 0);
  }
  bool inView(V3 p) {
    const V3 e = S().cam.camera().eye;
    return flat(e, p) < 60 && G.gfx()->visible({p.x, p.y + 1, p.z}, 0) && S().col.ray(e, {p.x, p.y + 1.2f, p.z}) > .98f;
  }
  void watch() {
    Session& s = S();
    if (G.screen != Screen::Play || s.moving() || s.inside() >= 0) {
      armed = false;
      return;
    }
    int nc = 0, np = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& v = s.cars[i];
      Was& w = car[i];
      nc += v.mode != CarMode::None;
      if (v.mode != CarMode::None && !(v.p.x == v.p.x && v.v.x == v.v.x && v.yaw == v.yaw && v.health == v.health)) ++nans;
      if (armed) {
        const bool same = w.m != CarMode::None && v.mode != CarMode::None && w.k == v.kind;
        const float d = same ? flat(w.p, v.p) : 0, lim = sqrtf(v.v.x * v.v.x + v.v.z * v.v.z) * dt * 2.2f + 1.1f;
        if (same && d > lim && d < 1e3f) {
          if (inView(v.p) || inView(w.p)) ++jumps, printf("    salto: coche %d %s modo %d->%d %.1f m (limite %.1f) trabajo %d carril %d s %.1f curva %d mando %d policia %d en %.0f %.0f\n", i, carTune(v.kind).name, (int)w.m, (int)v.mode, d, lim, (int)s.traffic.driver(i).job, s.traffic.driver(i).lane, s.traffic.driver(i).s, s.traffic.driver(i).inCurve, s.traffic.driver(i).granted, v.police, v.p.x, v.p.z);
        } else if (v.mode != CarMode::None && w.m == CarMode::None && v.mode != CarMode::Parked && v.parkedId < 0 && !v.owned && inView(v.p))
          ++pops, printf("    aparece a la vista: coche %d %s policia %d a %.0f m\n", i, carTune(v.kind).name, v.police, flat(v.p, s.cam.camera().eye));
        else if (v.mode == CarMode::None && w.m != CarMode::None && inView(w.p))
          ++pops, printf("    desaparece a la vista: coche %d %s a %.0f m\n", i, carTune(w.k).name, flat(w.p, s.cam.camera().eye));
      }
      w = {v.mode, v.p, v.kind};
    }
    for (int i = 0; i < Crowd::kMax; ++i) {
      const Ped& q = s.crowd.ped[i];
      WasPed& w = ped[i];
      np += q.on;
      if (q.on && !(q.p.x == q.p.x && q.yaw == q.yaw && q.hp == q.hp)) ++nans;
      if (armed && q.on && w.on && q.id == w.id && q.st != PedDo::Aboard && w.st != PedDo::Aboard) {
        if (flat(q.p, w.p) > 1.35f && inView(q.p)) ++jumps, printf("    salto: peaton %d estado %d->%d %.1f m\n", i, (int)w.st, (int)q.st, flat(q.p, w.p));
      } else if (armed && w.on && (!q.on || q.id != w.id) && w.st == PedDo::Agent && inView(w.p)) {  // un agente solo desaparece subiendo a su coche
        bool door = false;
        for (int k = 0; k < Vehicles::kMax; ++k) door |= s.cars[k].police && s.cars[k].mode != CarMode::None && flat(s.cars[k].p, w.p) < 4.6f;
        if (!door) ++pops, printf("    desaparece a la vista: agente %d a %.0f m\n", i, flat(w.p, s.cam.camera().eye));
      } else if (armed && q.on && (!w.on || q.id != w.id) && q.st == PedDo::Agent && inView(q.p)) {
        bool door = false;
        for (int k = 0; k < Vehicles::kMax; ++k) door |= s.cars[k].mode != CarMode::None && flat(s.cars[k].p, q.p) < 4.6f;
        if (!door) ++pops, printf("    aparece a la vista: agente %d papel %d\n", i, (int)q.role);
      }
      w = {q.on, q.id, q.p, q.st};
    }
    const V3 p = s.player.pos();
    if (!(p.x == p.x && s.player.health == s.player.health && C().wanted.heat == C().wanted.heat)) ++nans;
    maxUnits = std::max(maxUnits, C().police.stats.units), maxCops = std::max(maxCops, C().police.stats.officers), maxPeds = std::max(maxPeds, np), maxCars = std::max(maxCars, nc), maxShots = std::max(maxShots, C().fx.shots());
    sawArrest[(int)C().arrest] = true;
    armed = true;
  }
  bool draw = false;
  void frame() {
    P.clock += 33333;
    G.update(dt, K.take(G.cfg));
    if (G.scene() && (draw || frames % 40 == 0)) G.gfx()->renderSingle();
    G.overlay(dt);
    G.perf.endFrame(33333);
    P.drive().budget = 700000;
    for (int i = 0; i < 64 && P.drive().budget > 0 && G.io(); ++i) {}
    static int16_t snd[kAudioRate / 30];
    G.audio.mix(snd, kAudioRate / 30);
    ++frames;
    watch();
  }
  void run(float s) {
    for (int n = (int)(s / dt); n > 0; --n) frame();
  }
  template <class F>
  float until(float lim, F f) {  // segundos que ha tardado; `lim` si no ocurre
    float t = 0;
    while (t < lim && !f()) frame(), t += dt;
    return t;
  }
  void tap(Action a) { key(a, true), frame(), key(a, false), frame(); }
  bool boot() {
    if (!G.begin(&P)) return false;
    for (int i = 0; i < 40; ++i) frame();
    for (int i = 0; i < 600 && G.screen != Screen::Main; ++i) {
      const uint8_t k = G.screen == Screen::Intro ? 0x2C : 0x28;
      if (i % 20 == 0) press(k, true);
      frame();
      if (i % 20 == 1) press(k, false);
    }
    return G.screen == Screen::Main;
  }
  void fresh(float x, float z, float yaw = 0, float hour = 12) {  // partida nueva en un sitio
    none();
    G.newGame();
    until(20, [&] { return !S().moving(); });
    S().weather.setHour(hour), S().weather.setSky(Sky::Clear), S().weather.snap(), S().weather.frozen = true;
    tp(x, z, yaw);
    run(3);
    G.mis->bannerT = 0;
    memset(sawArrest, 0, sizeof sawArrest);
  }
  void tp(float x, float z, float yaw = 0) {
    V3 p{x, 0, z};
    float q, l;
    const int e = S().world->nearestEdge(x, z, 200, &q, &l);
    if (e >= 0) p.y = S().world->along(e, q, 0).y + 1;
    armed = false;
    S().go(Session::Go::Place, -1, p, yaw * PI / 180);
    do frame();
    while (S().moving());
  }
  int nearPed(float max, Role r = Role::Civil) {
    int b = -1;
    for (int i = 0; i < Crowd::kMax; ++i)
      if (const Ped& q = S().crowd.ped[i]; q.up() && q.role == r && q.st != PedDo::Scripted && flat(q.p, S().player.p) < max) max = flat(q.p, S().player.p), b = i;
    return b;
  }
  // Se acerca a alguien andando y le pega hasta tumbarlo.
  Autopilot ap;
  void keys(const Input& in) {
    for (Action a : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_RUN, A_BRAKE}) key(a, in.on(a));
    if (in.lookX != 0) K.mouseReport(btn, (int)(in.lookX / (.0011f * (.35f + G.cfg.sens * .13f))), 0, 0);
  }
  bool attack(int who, float lim, bool stopOnHit = false) {
    Input in;
    const uint32_t id = S().crowd.ped[who].id;
    const int hits = C().stats.hits;
    for (float t = 0; t < lim; t += dt) {
      const Ped& q = S().crowd.ped[who];
      if (!q.on || q.id != id) return false;
      if (q.st == PedDo::Down || (stopOnHit && C().stats.hits > hits)) return none(), true;
      const bool close = flat(q.p, S().player.p) < 1.6f;
      if (close) ap.release(in), in.lookX = 0;
      else ap.walk(S(), in, dt, q.p, 1.f, true);
      keys(in);
      key(A_ATTACK, close && fmodf(t, .2f) < .1f);
      frame();
    }
    none();
    return false;
  }
  bool ride(CarKind k = CarKind::Sport) {  // coche propio, ya al volante
    const int c = S().deliver(k, 0, 100, 1);
    if (c < 0) return false;
    armed = false;
    S().player.place(S().cars.door(c), S().cars[c].yaw);
    tap(A_VEHICLE);
    return until(5, [&] { return S().player.driving(); }) < 5;
  }
  void flee(float secs, float vmax, const std::vector<V3>& way, bool hold = false) {  // conduce de un sitio a otro
    Input in;
    size_t k = 0;
    S().gps.set(way[0], "x");
    for (float t = 0; t < secs && S().player.driving(); t += dt) {
      S().cars[S().player.car()].fuel = 1;
      if (hold) S().cars[S().player.car()].health = 100, S().player.health = 100;
      if (ap.drive(S(), in, dt, 14, vmax)) S().gps.set(way[++k % way.size()], "x");
      if (S().player.stuck > 10) key(A_USE, frames & 1);
      keys(in), frame();
      if (G.screen == Screen::Busted) break;
    }
    none();
  }
  void sane(const char* what) {
    check(!jumps && !pops && !nans, "%s: %d teletransportes, %d apariciones a la vista, %d valores invalidos en %d pasos", what, jumps, pops, nans, frames);
    check(maxPeds <= Crowd::kMax && maxCars <= Vehicles::kMax && maxUnits <= Police::kUnits, "tablas: gente %d/%d, coches %d/%d, patrullas %d, agentes %d, proyectiles %d/%d", maxPeds, Crowd::kMax, maxCars, Vehicles::kMax, maxUnits, maxCops, maxShots, Fx::kShots);
  }
};
const std::vector<V3> kTour{{1154, 0, 545}, {892, 0, 600}, {1290, 0, 575}, {1101, 0, 300}, {1563, 0, 905}, {1240, 0, 760}};
Game game;
}  // namespace

int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  if (c < 2) return puts("prueba_crimen USB [N]"), 2;
  static Sim s(v[1], game);
  if (!s.boot()) return puts("FALLO: el juego no arranca con esa carpeta"), 1;
  const int only = c > 2 ? atoi(v[2]) : 0;
  const size_t mem = gBig + gFast;
  auto want = [&](int n, const char* t) {
    if (only && only != n) return false;
    printf("%d. %s\n", n, t);
    s.jumps = s.pops = s.nans = s.frames = s.maxUnits = s.maxCops = s.maxPeds = s.maxCars = s.maxShots = 0;
    return true;
  };
  Session& S = *game.s;
  CrimeSystem& C = S.crime;

  if (want(1, "Explorar sin cometer infracciones: ninguna persecucion")) {
    int bad = 0, seen = 0;
    for (const V3 at : {V3{1140, 0, 545}, V3{892, 0, 600}, V3{1101, 0, 300}}) {
      s.fresh(at.x, at.z);
      Input in;
      for (float t = 0; t < 75; t += dt) {
        const float a = t * .12f;
        s.ap.walk(S, in, dt, at + V3{cosf(a) * 22, 0, sinf(a) * 22}, 1, fmodf(t, 20) < 8);
        s.keys(in), s.frame();
        bad += C.wanted.stars() > 0 || C.police.stats.units > 0 || C.holds();
        for (int i = 0; i < Crowd::kMax; ++i) seen += C.police.officer(i) && flat(S.crowd.ped[i].p, S.player.p) < 25;
      }
    }
    check(bad == 0, "225 s paseando: %d pasos con busqueda", bad);
    check(C.stats.crimes == 0, "infracciones contadas: %d", C.stats.crimes);
    check(seen > 0, "habia agentes cerca (%d pasos) y no han hecho nada", seen);
    s.sane("paseo");
  }
  if (want(2, "Una infraccion activa la respuesta que le toca; sin testigos, ninguna")) {
    s.fresh(1140, 545);
    s.until(20, [&] { return s.nearPed(14) >= 0; });
    const int money = S.eco.money, debt = S.eco.debt, a = s.nearPed(25);
    check(a >= 0 && s.attack(a, 25, true), "el jugador golpea a un vecino");
    const float t = s.until(20, [&] { return C.wanted.stars() > 0; });
    check(t < 20, "alguien lo cuenta y sale 1 estrella a los %.1f s (vistas %d, avisadas %d)", t, C.stats.seen, C.stats.reported);
    check(C.wanted.stars() == 1 && C.wanted.phase != Wanted::Phase::Calm, "nivel %d", C.wanted.stars());
    check(S.eco.money == money && S.eco.debt == debt, "el dinero no cambia: %d $ (deuda %d)", S.eco.money, S.eco.debt);
    // El mismo hecho, sin nadie delante
    s.fresh(430, 500);
    for (Ped& p : S.crowd.ped) p.on = false;
    S.crowd.limit = 0;
    const int d = S.cars.spawn(CarKind::Sedan, 1, S.player.p + V3{2, 0, 3}, 0, CarMode::Loose);
    s.armed = false;
    for (int i = 0; i < Vehicles::kMax; ++i)
      if (i != d) S.traffic.detach(i), S.cars.remove(i);
    C.commit(Crime::VehicleHit, S.cars[d].p, d);
    s.run(8);
    check(C.stats.unseen == 1 && !C.wanted.stars(), "sin testigos no hay busqueda (sin ver: %d)", C.stats.unseen);
    S.crowd.limit = 20;
    // Gravedad: agredir a un agente pesa mas que molestar
    Wanted w1, w2;
    w1.commit(Crime::Disorder, {}, true), w2.commit(Crime::AssaultCop, {}, true);
    check(w1.stars() == 1 && w2.stars() == 2 && w2.heat > w1.heat, "desorden: %d; agredir a un agente: %d", w1.stars(), w2.stars());
  }
  if (want(3, "Los vecinos y los conductores reaccionan, y no todos igual")) {
    int fled = 0, watched = 0, cowered = 0, sheltered = 0, calls = 0, braked = 0, rushed = 0, most = 0;
    for (int k = 0; k < 4; ++k) {
      s.fresh(kTour[(size_t)k % 3].x, kTour[(size_t)k % 3].z, k * 90.f, 12 + k);
      s.run(6);
      const auto a = S.crowd.stats;
      const auto b = S.traffic.stats;
      for (int i = 0; i < 4; ++i) C.commit(Crime::Shots, S.player.p), s.run(3);
      int kinds = 0, n[24] = {};
      for (const Ped& p : S.crowd.ped)
        if (p.on && !n[(int)p.st]++) ++kinds;
      most = std::max(most, kinds);
      s.run(4);
      fled += S.crowd.stats.fled - a.fled, watched += S.crowd.stats.watched - a.watched, cowered += S.crowd.stats.cowered - a.cowered, sheltered += S.crowd.stats.sheltered - a.sheltered, calls += S.crowd.stats.calls - a.calls;
      braked += S.traffic.stats.braked - b.braked, rushed += S.traffic.stats.rushed - b.rushed;
    }
    check(fled && watched && cowered && sheltered && calls, "huyen %d, miran %d, se agachan %d, se refugian %d, llaman %d", fled, watched, cowered, sheltered, calls);
    check(braked && rushed, "conductores: frenan %d, aceleran %d; evitan la zona %d veces", braked, rushed, S.traffic.stats.avoided);
    check(most >= 4, "hasta %d comportamientos distintos a la vez", most);
    s.sane("reacciones");
  }
  if (want(4, "La policia ve al jugador: persecucion a pie y en coche")) {
    s.fresh(1140, 545);
    C.wanted.set(2, S.player.p);
    const float t = s.until(90, [&] { return C.wanted.phase == Wanted::Phase::Pursuit; });
    check(t < 90, "lo encuentran a los %.0f s; patrullas enviadas %d, aprovechadas %d", t, C.police.stats.dispatched, C.police.stats.adopted);
    float best = 1e9f;
    s.until(40, [&] {
      const int k = C.police.nearest(S.player.p, 99);
      if (k >= 0) best = fminf(best, flat(S.crowd.ped[k].p, S.player.p));
      return best < 2;
    });
    check(best < 2.5f, "un agente a pie llega hasta el jugador (%.1f m)", best);
    // Cuanto tardan en llegar a un aviso, en distintos barrios
    std::vector<float> wait;
    for (const V3 at : {V3{1154, 0, 545}, V3{892, 0, 600}, V3{1290, 0, 575}, V3{1101, 0, 300}, V3{1563, 0, 905}, V3{1240, 0, 760}, V3{760, 0, 330}, V3{1700, 0, 640}, V3{1400, 0, 330}}) {
      s.fresh(at.x, at.z);
      C.wanted.set(2, S.player.p);
      wait.push_back(s.until(60, [&] { return C.wanted.phase == Wanted::Phase::Pursuit; }));
      if (getenv("V")) {
        printf("    %.0f %.0f: %.0f s |", at.x, at.z, wait.back());
        for (const Unit& u : C.police.unit)
          if (u.st != Unit::St::Free) printf(" estado %d a %.0f m v %.0f bloqueo %.0f arrived %d;", (int)u.st, flat(S.cars[u.car].p, S.player.p), S.cars[u.car].speed(), S.traffic.driver(u.car).blocked, S.traffic.driver(u.car).arrived);
        puts("");
      }
    }
    std::sort(wait.begin(), wait.end());
    check(wait[4] < 25 && wait[6] < 45, "tiempo de llegada a un aviso en 9 sitios: mediana %.0f s, peor %.0f s", wait[4], wait[8]);
    // En coche, a 60 km/h por la ciudad
    s.fresh(1140, 545);
    check(s.ride(), "coche listo");
    C.wanted.set(3, S.player.pos());
    int near = 0, n = 0, drive = 0;
    float pursuit = 0;
    for (int k = 0; k < 9; ++k) {
      s.flee(10, 17, kTour, true);
      for (const Unit& u : C.police.unit) {
        drive += u.st == Unit::St::Drive;
        if (u.st != Unit::St::Free && u.car >= 0) near += flat(S.cars[u.car].p, S.player.pos()) < 45;
      }
      ++n, pursuit += C.wanted.phase == Wanted::Phase::Pursuit;
    }
    check(near >= 3 && drive >= 2, "en 90 s de huida: %d de %d controles con patrulla a menos de 45 m por control, %d conduciendo con fisica, %.0f a la vista", near, n, drive, pursuit);
    check(C.police.stats.chases > 0, "patrullas que pasan del carril a la persecucion: %d", C.police.stats.chases);
    s.sane("persecucion");
  }
  if (want(5, "Robar un coche ocupado: cada conductor reacciona a su manera")) {
    int how[(int)CrimeSystem::Driver::Count] = {}, got = 0, tries = 0, away = 0, crimes = 0;
    for (int k = 0; k < 24; ++k) {
      const V3 at = kTour[(size_t)k % 5];
      s.fresh(at.x, at.z, 0, 9 + k * .5f);
      // Un coche parado en su carril, con su conductor
      int car = -1;
      s.until(25, [&] {
        for (int i = 0; i < Vehicles::kMax && car < 0; ++i)
          if (const Vehicle& q = S.cars[i]; q.mode == CarMode::Rail && q.driver && !q.police && q.kind != CarKind::Bus && flat(q.p, S.player.p) < 70 && fabsf(q.speed()) < 1) car = i;
        return car >= 0;
      });
      if (car < 0) continue;
      S.traffic.driver(car).pause = 9;
      s.armed = false;
      V3 door = S.cars.door(car) + S.cars[car].side() * .8f;
      door.y = S.cars[car].p.y + .2f;
      S.player.place(door, S.cars[car].yaw - PI / 2);
      s.run(.2f);
      if (S.prompt().what != Do::Jack) continue;
      ++tries;
      const int id = S.prompt().id, mood = k % (int)CrimeSystem::Driver::Count;
      for (int q = 1; q < 250 && (int)C.mood(id) != mood; ++q) S.cars[id].driver = (uint8_t)q;  // uno de cada caracter
      ++how[(int)C.mood(id)];
      const int before = C.stats.count[(int)Crime::Carjack];
      s.tap(A_VEHICLE);
      s.until(9, [&] { return S.player.driving() || S.player.state == PState::Foot; });
      const bool in = S.player.driving() && S.player.car() == id;
      got += in, away += !in;
      crimes += C.stats.count[(int)Crime::Carjack] > before;
      if (in) {
        const V3 p0 = S.player.pos();
        s.key(A_FORWARD, true), s.run(2.5f), s.none();
        if (flat(p0, S.player.pos()) < 2 && k == 0) printf("    (el coche robado no avanza: atasco)\n");
      }
    }
    int kinds = 0;
    for (int h : how) kinds += h > 0;
    check(tries >= 10 && got >= tries / 2, "%d intentos: %d conseguidos, %d se escapan", tries, got, away);
    check(kinds == 6, "caracteres: se resiste %d, defiende el coche %d, lo deja %d, miedo %d, enfado %d, pide ayuda %d", how[0], how[1], how[2], how[3], how[4], how[5]);
    check(crimes == got, "cada robo cuenta como infraccion (%d de %d)", crimes, got);
    s.sane("robos");
  }
  if (want(6, "Peleas entre otros: vecinos, pandilla y policia")) {
    s.fresh(1140, 545);
    s.until(30, [&] { return C.brawl(); });
    check(C.stats.brawls > 0, "dos vecinos se enzarzan");
    int fighting = 0, down = 0, cop = 0;
    for (float t = 0; t < 30; t += dt) {
      s.frame();
      for (int i = 0; i < Crowd::kMax; ++i) {
        const Ped& p = S.crowd.ped[i];
        fighting += p.on && p.foe >= 0, down += p.on && p.st == PedDo::Down && p.hp <= 0, cop += C.police.officer(i) && p.foe >= 0;
      }
    }
    check(fighting > 30 && !C.wanted.stars(), "pelean (%d pasos), alguien cae (%d), interviene un agente (%d), y al jugador no lo buscan", fighting, down, cop);
    // Un agente de paseo ve una pelea: va a separarlos
    s.armed = false;
    for (int i = 0; i < Crowd::kMax; ++i)
      if (Ped& p = S.crowd.ped[i]; p.on && p.st == PedDo::Walk && flat(p.p, S.player.p) < 60) {
        p.role = Role::Police, p.look.body = People::kPolice, p.hp = 90;
        const int a = S.crowd.agent(Role::Civil, randomLook(1), p.p + V3{8, 0, 0}, 0), b = S.crowd.agent(Role::Civil, randomLook(2), p.p + V3{9.2f, 0, 0}, 0);
        C.fight(a, (int16_t)b), C.fight(b, (int16_t)a);
        const float t = s.until(15, [&] { return S.crowd.ped[i].foe >= 0; });
        check(t < 15, "un agente que paseaba interviene en una pelea a los %.1f s", t);
        break;
      }
    // Pandilla contra policia
    const V3 q = S.player.p + V3{9, 0, 6};
    int gang[2], law[2];
    s.armed = false;
    for (int k = 0; k < 2; ++k) {
      gang[k] = S.crowd.agent(Role::Crew, randomLook(5 + k), q + V3{k * 1.f, 0, 0}, 0), law[k] = S.crowd.agent(Role::Police, Look{People::kPolice}, q + V3{k * 1.f, 0, 4}, PI);
      S.crowd.ped[gang[k]].gear = G_BATON, S.crowd.ped[law[k]].gear = k ? G_PULSE : G_BATON;
    }
    for (int k = 0; k < 2; ++k) C.fight(gang[k], (int16_t)law[k]), C.fight(law[k], (int16_t)gang[k]);
    const float hp = S.crowd.ped[gang[0]].hp + S.crowd.ped[gang[1]].hp + S.crowd.ped[law[0]].hp + S.crowd.ped[law[1]].hp;
    s.run(12);
    float now = 0;
    for (int k = 0; k < 2; ++k) now += S.crowd.ped[gang[k]].hp + S.crowd.ped[law[k]].hp;
    check(now < hp - 40, "pandilla y policia se pegan: salud total %.0f -> %.0f", hp, now);
    check(!C.wanted.stars(), "al jugador, que solo miraba, no lo buscan");
    s.sane("peleas");
  }
  if (want(7, "Detencion completa: manos arriba, esposas, comisaria y resultado")) {
    for (int how = 0; how < 7; ++how) {
      const V3 at = how < 3 ? V3{1140, 0, 545} : kTour[(size_t)how - 2];
      s.fresh(at.x, at.z);
      const int money = S.eco.money, debt = S.eco.debt, had = C.stats.arrests;
      C.gear = G_PULSE, C.ammo = 9;
      if (how >= 2) s.ride(CarKind::Sedan);
      C.wanted.set(2, S.player.pos());
      if (how == 1) {  // se rinde en cuanto puede
        s.until(90, [&] { return S.prompt().what == Do::Surrender; });
        s.tap(A_USE);
      }
      float cuffT = 0, inst = 0;
      const float t = s.until(120, [&] {
        if (C.arrest == CrimeSystem::Arrest::Cuff) cuffT += dt;
        if (C.holds()) inst += dt;
        return game.screen == Screen::Busted;
      });
      static const char* const H[] = {"a pie, quieto", "rindiendose", "dentro de un coche parado"};
      const char* name = H[std::min(how, 2)];
      check(t < 120 && C.stats.arrests == had + 1, "%s: detenido a los %.0f s", name, t);
      check(s.sawArrest[(int)CrimeSystem::Arrest::Approach] && cuffT > 1.5f && inst > 4, "transicion visible: %.1f s en total, %.1f s de esposas", inst, cuffT);
      s.run(4);
      const int st = S.world->findPoi("police", S.player.pos());
      check(flat({S.world->poi[st].x, 0, S.world->poi[st].z}, S.player.pos()) < 9 && !C.wanted.stars() && !C.holds(), "aparece ante la comisaria, sin busqueda");
      s.press(0x28, true), s.frame(), s.press(0x28, false), s.run(.5f);
      check(game.screen == Screen::Play && S.player.state == PState::Foot, "y sigue jugando");
      check(S.eco.money == money && S.eco.debt == debt && !C.gear, "dinero intacto (%d $); equipo retirado", S.eco.money);
      memset(s.sawArrest, 0, sizeof s.sawArrest);
    }
    s.sane("detencion");
  }
  if (want(8, "Escapar: la busqueda baja de una en una")) {
    s.fresh(1140, 545);
    C.wanted.set(4, S.player.p);
    s.run(1);
    int last = C.wanted.stars(), steps = 0;
    bool one = true;
    s.tp(430, 500);  // lejos y sin nadie
    float t = 0, first = 0;
    for (; t < 200 && C.wanted.stars(); t += dt) {
      s.frame();
      if (const int k = C.wanted.stars(); k != last) one &= k == last - 1, last = k, ++steps, first = first > 0 ? first : t;
    }
    check(!C.wanted.stars() && steps == 4 && one, "4 -> 0 en %d pasos de una estrella; el primero a los %.0f s, el ultimo a los %.0f s", steps, first, t);
    // Dentro de un local tambien
    s.fresh(1140, 545);
    C.wanted.set(1, S.player.p);
    C.wanted.phase = Wanted::Phase::Search, C.wanted.lost = 3;
    const int cafe = S.world->findPoi("cafe", S.player.p);
    S.go(Session::Go::Enter, cafe);
    s.until(20, [&] { return !S.moving(); });
    const float in = s.until(40, [&] { return !C.wanted.stars(); });
    check(S.inside() >= 0 && in < 40, "escondido en %s: se olvidan a los %.0f s", S.poiName(cafe), in);
    // Corriendo: es posible despegarse de los agentes a pie
    s.fresh(1140, 545);
    s.armed = false;
    const int k = S.crowd.agent(Role::Police, Look{People::kPolice}, S.player.p + V3{0, 0, -6}, 0);
    C.wanted.set(2, S.player.p);
    const float d0 = flat(S.crowd.ped[k].p, S.player.p);
    Input r;
    for (float q = 0; q < 9; q += dt) s.ap.walk(S, r, dt, {1140, 0, 640}, 1, true), s.keys(r), s.frame();
    check(!S.crowd.ped[k].on || flat(S.crowd.ped[k].p, S.player.p) > d0 - 3, "corriendo se le escapa a un agente (%.0f -> %.0f m)", d0, flat(S.crowd.ped[k].p, S.player.p));
  }
  if (want(9, "Convive con el trafico normal")) {
    s.fresh(1140, 545);
    s.run(8);
    const int calm = S.traffic.stats.active;
    s.ride();
    int least = 99, over = 0, most = 0;
    for (int k = 0; k < 10; ++k) {
      if (C.wanted.stars() < 4) C.wanted.set(4, S.player.pos());
      s.flee(9, 16, kTour, true);
      least = std::min(least, S.traffic.stats.active);
      int all = 0;
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Vehicle& a = S.cars[i];
        all += a.mode != CarMode::None;
        for (int j = i + 1; j < Vehicles::kMax; ++j) {
          const Vehicle& b = S.cars[j];
          V3 n, at;
          float dep;
          if (a.mode == CarMode::None || b.mode == CarMode::None || fabsf(a.p.y - b.p.y) > 2 || !obbHit(a.p, a.yaw, Vehicles::dims(a.kind).length, Vehicles::dims(a.kind).width, b.p, b.yaw, Vehicles::dims(b.kind).length, Vehicles::dims(b.kind).width, n, dep, at)) continue;
          over += dep > .45f;
        }
      }
      most = std::max(most, all);
    }
    check(least >= 3, "sigue habiendo trafico: %d coches en calma, minimo %d durante la persecucion", calm, least);
    check(over <= 1, "coches montados unos en otros: %d; vehiculos a la vez: hasta %d de %d", over, most, Vehicles::kMax);
    check(S.traffic.stats.yielded > 0, "conductores que se apartan de las sirenas: %d", S.traffic.stats.yielded);
    // Al acabar, las patrullas se van solas
    C.clear();
    S.gps.clear();
    s.run(20);
    int siren = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) siren += S.cars[i].mode != CarMode::None && S.cars[i].driver && S.cars[i].lights & CL_SIREN;
    check(!siren && !C.police.stats.units, "despues, nadie va con sirena (%d)", siren);
    s.sane("trafico");
  }
  if (want(10, "Aguante: cinco estrellas, a pie y en coche, sin fugas ni desbordes")) {
    float worst = 0;
    int arrests = 0, blocks = 0;
    const int turns = getenv("VUELTAS") ? atoi(getenv("VUELTAS")) : 6;
    for (int k = 0; k < turns; ++k) {
      const V3 at = kTour[(size_t)k % kTour.size()];
      s.fresh(at.x + k / 6 * 3.f, at.z, k * 60.f, k & 1 ? 22 : 13);
      if (k & 1) S.weather.setSky(Sky::Storm), S.weather.snap();
      C.gear = k % 3 ? G_BURST : G_PULSE, C.ammo = 200;
      if (k % 6 < 3) s.ride();
      for (int q = 0; q < 6; ++q) {
        if (game.screen == Screen::Busted) s.run(4), s.press(0x28, true), s.frame(), s.press(0x28, false), s.run(.5f);
        if (C.wanted.stars() < 5) C.wanted.set(5, S.player.pos());
        S.player.health = 100, C.ammo = 200;
        if (S.player.driving()) s.flee(9, 20, kTour, true);
        else {
          Input in;
          for (float t = 0; t < 9 && game.screen == Screen::Play; t += dt) {
            s.ap.walk(S, in, dt, S.player.p + V3{sinf(t + k) * 20, 0, cosf(t * .7f + q) * 20}, 1, true);
            s.keys(in), s.key(A_ATTACK, fmodf(t, 1) < .5f), s.key(A_BLOCK, fmodf(t, 4) > 3);
            S.player.health = fmaxf(S.player.health, 40);
            s.frame();
          }
          s.none();
        }
        worst = fmaxf(worst, C.wanted.heat);
      }
      arrests = C.stats.arrests, blocks += C.police.stats.blocks;
    }
    check(gBig + gFast == mem, "memoria reservada: %.2f MB al cargar y %.2f MB al terminar", mem / 1048576., (gBig + gFast) / 1048576.);
    check(blocks > 0 && worst <= 300, "calor maximo %.0f; controles de carretera %d; detenciones %d; canales robados %d", worst, blocks, arrests, game.audio.stats.stolen);
    s.sane("aguante");
  }
  if (want(11, "Economia: atropellar o tumbar no da ni quita dinero")) {
    s.fresh(1140, 545);
    int m = S.eco.money, d = S.eco.debt, e = S.eco.earned, sp = S.eco.spent, f = S.eco.fines;
    s.until(20, [&] { return s.nearPed(20) >= 0; });
    int down = 0;
    for (int k = 0; k < 3; ++k)
      if (const int i = s.nearPed(40); i >= 0) down += s.attack(i, 25), S.player.health = 100, C.wanted.clear();
    check(down > 0 && C.stats.knocked > 0, "vecinos tumbados: %d", down);
    check(S.eco.money == m && S.eco.earned == e && S.eco.spent == sp, "dinero igual tras las peleas: %d $", S.eco.money);
    S.eco = Economy{}, S.eco.money = m = 500, d = e = sp = f = 0;
    game.mis->spots = ~0u;  // que descubrir un sitio nuevo no pague en mitad de la cuenta
    // Una recta: el coche coge velocidad y un vecino aparece delante sin tiempo de apartarse
    int ran = 0, fast = 0;
    for (const V3 at : {V3{564, 0, 475}, V3{1563, 0, 905}, V3{1290, 0, 575}}) {
      s.tp(at.x, at.z);
      if (!s.ride(CarKind::Suv)) continue;
      const Vehicle& q = S.cars[S.player.car()];
      const int before = C.stats.count[(int)Crime::RunOver];
      s.key(A_FORWARD, true);
      if (s.until(6, [&] { return q.speed() > 9; }) >= 6) continue;
      ++fast;
      s.armed = false;
      S.crowd.agent(Role::Civil, randomLook(9), q.p + q.fwd() * 4.f, 0);
      s.run(.8f), s.none(), s.key(A_BRAKE, true), s.run(1.5f), s.none();
      ran += C.stats.count[(int)Crime::RunOver] > before;
      C.wanted.clear();
    }
    check(fast > 0 && ran == fast, "atropellos: %d de %d cuentan como infraccion", ran, fast);
    check(S.eco.money == m && S.eco.debt == d && S.eco.earned == e && S.eco.spent == sp && S.eco.fines == f, "dinero %d -> %d, deuda %d, multas %d", m, S.eco.money, S.eco.debt, S.eco.fines);
  }
  if (want(12, "Combate: cubrirse, equipo, energia y aturdimiento")) {
    s.fresh(1140, 545);
    auto spar = [&](bool guard) {  // cuanto dano hace un agente en 10 s
      s.armed = false;
      S.player.health = 100;
      const int i = S.crowd.agent(Role::Crew, randomLook(3), S.player.p + V3{sinf(S.cam.yaw), 0, cosf(S.cam.yaw)} * 1.6f, 0);
      C.fight(i, kPlayer);
      s.key(A_BLOCK, guard);
      const float h = S.player.health;
      s.run(10);
      s.key(A_BLOCK, false);
      const float lost = h - S.player.health;
      s.armed = false;
      S.crowd.ped[i].on = false;
      s.run(.5f);
      return lost;
    };
    const float open = spar(false), closed = spar(true);
    check(open > 12 && closed < open * .55f, "dano en 10 s: %.0f sin cubrirse, %.0f cubierto", open, closed);
    S.player.health = 100;
    C.take(C.boxNear(C.box[1].p) >= 0 ? 1 : 0);
    check(C.gear != G_NONE, "recoge: %s (%d cargas)", CrimeSystem::gearName(C.gear), C.ammo);
    C.gear = G_PULSE, C.ammo = 3;
    s.armed = false;
    const V3 u{sinf(S.cam.yaw), 0, cosf(S.cam.yaw)};
    const int i = S.crowd.agent(Role::Crew, randomLook(4), S.player.p + u * 9.f, 0);
    const float hp = S.crowd.ped[i].hp;
    for (int k = 0; k < 3; ++k) s.tap(A_ATTACK), s.run(.7f);
    check(S.crowd.ped[i].hp < hp && C.ammo == 0, "tres pulsos: salud del rival %.0f -> %.0f, cargas %d", hp, S.crowd.ped[i].hp, C.ammo);
    C.hurtPed(i, 200, {}, kPlayer);
    s.run(1);
    const bool down = S.crowd.ped[i].st == PedDo::Down;
    const float up = s.until(25, [&] { return S.crowd.ped[i].st != PedDo::Down; });
    check(down && up > 8 && up < 20 && S.crowd.ped[i].on, "queda aturdido y se levanta a los %.0f s: nadie muere", up);
    check(S.player.health >= 5, "el jugador nunca baja de 5");
  }
  if (want(13, "Agredir a un agente trae refuerzos")) {
    s.fresh(1140, 545);
    s.armed = false;
    const int k = S.crowd.agent(Role::Police, Look{People::kPolice}, S.player.p + V3{sinf(S.cam.yaw), 0, cosf(S.cam.yaw)} * 1.3f, 0);
    S.crowd.ped[k].st = PedDo::Watch, S.crowd.ped[k].t = 30;
    s.tap(A_ATTACK), s.run(.4f);
    check(C.wanted.stars() == 2 && C.police.hostile(), "al primer golpe: %d estrellas y respuesta con fuerza", C.wanted.stars());
    check(S.crowd.ped[k].foe == kPlayer || S.crowd.ped[k].st == PedDo::Down, "el agente se defiende");
    S.player.health = 100;
    s.attack(k, 20), s.run(1);
    check(C.wanted.stars() >= 3, "tumbarlo: %d estrellas", C.wanted.stars());
    int most = 0;
    s.until(45, [&] { S.player.health = 100, most = std::max(most, C.police.stats.units); return most >= 3 || game.screen != Screen::Play; });
    check(most >= 2, "patrullas en camino: %d", most);
  }
  if (want(14, "Guardado: equipo y contadores; con busqueda no se guarda")) {
    s.fresh(1140, 545);
    C.gear = G_BURST, C.ammo = 21, C.stats.arrests = 2, C.stats.escapes = 5;
    SaveData d;
    game.capture(d);
    C.wanted.set(1, S.player.p);
    check(!game.saveSlot(3, false), "con estrellas no se guarda");
    game.newGame();
    s.until(20, [&] { return !S.moving(); });
    check(!C.gear && !C.wanted.stars(), "partida nueva: sin equipo ni busqueda");
    game.restore(d);
    s.until(20, [&] { return !S.moving(); });
    check(C.gear == G_BURST && C.ammo == 21 && C.stats.arrests == 2 && C.stats.escapes == 5, "al cargar vuelve todo");
    // Ajustes de la version anterior: se conservan
    Settings old;
    old.defaults();
    struct V3Cfg {
      uint32_t magic, version;
      uint8_t key[27], rest[15];
      uint32_t introFor, crc;
    } q{};
    static_assert(sizeof q == sizeof old);
    q.magic = kCfgMagic, q.version = 3, q.introFor = 1;
    memcpy(q.key, old.key, 27);
    old.usbMode = 1, old.sens = 9;
    memcpy(q.rest, &old.sens, 15);
    q.crc = crc32(&q, 56);
    Settings n;
    memcpy((void*)&n, &q, sizeof q);
    check(!n.valid() && n.upgrade() && n.usbMode == 1 && n.sens == 9 && n.key[A_FORWARD] == 0x1A && n.key[A_ATTACK] == 0xF0 && n.introFor == 1, "ajustes de la version anterior convertidos (modo hub y sensibilidad intactos)");
  }
  if (want(15, "Patrullas averiadas, alarmas, y que el vigilante de estas pruebas vigila")) {
    s.fresh(1290, 575);
    C.wanted.set(3, S.player.p);
    Unit* u = nullptr;
    s.until(60, [&] {
      S.player.health = 100;
      for (Unit& q : C.police.unit)
        if (q.st == Unit::St::Drive && q.seats) u = &q;
      return u != nullptr;
    });
    check(u != nullptr, "una patrulla persigue");
    if (u) {
      const int car = u->car;
      S.cars[car].health = 0;
      const float t = s.until(12, [&] { return S.cars[car].driver == 0; });
      s.run(1);
      check(t < 12 && C.police.stats.officers > 0, "averiada: se para y los agentes siguen a pie (%d) a los %.1f s", C.police.stats.officers, t);
      const V3 p = S.cars[car].p;
      s.run(4);
      check(flat(p, S.cars[car].p) < 3, "el coche averiado se queda donde estaba");
    }
    // Un coche aparcado protesta si le pegan
    s.fresh(1140, 545);
    s.armed = false;
    const int c2 = S.cars.spawn(CarKind::Sedan, 1, S.player.p + V3{sinf(S.cam.yaw), 0, cosf(S.cam.yaw)} * 2.2f, S.cam.yaw + PI / 2, CarMode::Loose);
    s.run(.5f);
    const float hp = S.cars[c2].health;
    s.tap(A_ATTACK), s.run(.6f);
    check(S.cars[c2].alarm > 0 && S.cars[c2].health < hp && C.stats.count[(int)Crime::VehicleHit] > 0, "golpear un coche: alarma, dano (%.0f -> %.0f) e infraccion", hp, S.cars[c2].health);
    // Autocomprobacion: un salto provocado a la vista tiene que saltar en la vigilancia
    s.run(1);
    const int j = s.jumps;
    S.cars[c2].p = S.cars[c2].p + V3{0, 0, 4}, s.frame();
    check(s.jumps == j + 1, "un teletransporte provocado se detecta");
    s.jumps = j;
  }
  printf("%s %d comprobaciones, %d fallos\n", fails ? "FALLO:" : "ok:", checks, fails);
  return fails != 0;
}
