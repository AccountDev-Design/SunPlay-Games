// El juego con sus cuatro tareas de verdad, como en la placa: juego y medio dibujo, el otro medio dibujo, archivos y sonido. Un
// robot cruza la ciudad a toda prisa para que se carguen y se suelten sectores sin parar. Con TSAN=1 delata las carreras.
//   prueba_hilos RAIZ [SEGUNDOS_REALES] [SEMILLA]
#include <atomic>
#include <functional>
#include <semaphore>
#include <thread>
#include "bot.h"
#include "consola.h"
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const int secs = argc > 2 ? atoi(argv[2]) : 30;
  g.instant = true;
  if (!g.begin(&C)) return puts("sin memoria"), 1;
  std::atomic<bool> stop{false};
  std::atomic<int> job{0};
  std::binary_semaphore go{0}, done{0};
  std::thread helper([&] { for (;;) { go.acquire(); const int j = job; if (j == 1) g.gfx()->geometry(1); if (j == 2) g.gfx()->raster(1); if (j == 4) g.back(); if (j == 5) g.gfx()->amplia(1); done.release(); if (j == 3) return; } });
  std::thread files([&] { while (!stop) if (!g.io()) std::this_thread::sleep_for(std::chrono::microseconds(300)); });
  std::thread sound([&] { int16_t b[128]; while (!stop) g.audio.mix(b, 128), std::this_thread::sleep_for(std::chrono::milliseconds(3)); });
  static bool ahead = false;
  static std::function<void(int)> start = [&](int j) { job = j, go.release(); };
  g.gfx()->onOpen = [] { if (!ahead) ahead = true, start(1); };   // como en puerto.cpp: la geometria empieza antes de acabar de anadir
  auto both = [&](int j) { if (j != 1 || !ahead) start(j); ahead = false; if (j == 1) g.gfx()->geometry(0); if (j == 2) g.gfx()->raster(0); if (j == 4) g.overlay(1 / 30.f), g.luz(); if (j == 5) g.gfx()->amplia(0); done.acquire(); };
  auto frame = [&](const Input& in) {
    C.us += 33333, ++C.frames;
    g.perf.endFrame(20000, g.budget());
    g.update(1 / 30.f, in);
    if (g.scene() || ahead) g.gfx()->endScene(), both(1), both(2);
    if (g.calm()) both(4); else g.overlay(1 / 30.f);
    for (bool q = g.r.ola(true); q; q = g.r.ola(false)) both(5);
    g.r.siguiente();
  };
  const double t0 = now();
  while (!(g.ready() && g.screen != Screen::Boot) && now() - t0 < 60000) frame({}), std::this_thread::sleep_for(std::chrono::milliseconds(2));
  int bad = !g.ready(), trips = 0, saves = 0, rooms = 0, tallas = 0;
  if (!bad) {
    for (int i = 0; i < 60; ++i) frame({});
    g.newGame();
    for (int i = 0; i < 30; ++i) frame({});
    g.film.playing() ? (void)g.film.update(0, *g.s, true) : (void)0;
    g.mis->abort(""), g.mis->giveUp(), g.screen = Screen::Play;
    Session& s = *g.s;
    Rng r((uint32_t)(argc > 3 ? atoi(argv[3]) : 1) * 31 + 7);
    Bot bot;
    Input in;
    V3 to = s.player.p;
    int left = 0;
    for (int f = 0; now() - t0 < secs * 1000.; ++f) {
      if (--left <= 0) {
        const WNode& q = s.world->node[r.i(s.world->nnode)];
        to = {q.x, q.y, q.z}, left = 300, ++trips;
        if (trips % 2) g.cfg.res = (uint8_t)Renderer::resOf(trips / 2 % 7, trips / 14 % 2 == 0), g.applySettings(), ++tallas;   // otra resolucion, con su letra y su ampliacion, en plena partida
        const int k = r.i(8);
        if (k < 4) s.go(Session::Go::Place, -1, to + V3{0, 1, 0}, r.r(-3, 3));
        else if (k == 4) { const int p = r.i(s.world->npoi); if (s.roomOf(p) >= 0 && s.inside() < 0) s.go(Session::Go::Enter, p), ++rooms; }
        else if (k == 5) saves += g.saveSlot(1, true);
        else if (k == 6) s.crowd.folk.remember(r.i(Folk::kPeople), Memory::Hurt, 1);
        if (s.inside() >= 0 && k != 4) s.go(Session::Go::Leave, -1);
      }
      bot.taps = 0, bot.wait -= 1 / 30.f, bot.t += 1 / 30.f, in.lookX = in.lookY = 0;
      if (!s.moving() && s.inside() < 0) bot.reach(s, in, 1 / 30.f, to, 14, true, false); else bot.release(in);
      Input n = in;
      n.held |= bot.taps, n.pressed = bot.taps;
      if (g.screen != Screen::Play) n = {}, n.pressed = n.held = f & 1 ? 1u << A_CANCEL : 0;
      frame(n);
    }
    printf("%d imagenes, %d viajes, %d locales, %d partidas, %d resoluciones; %u lecturas (%u MB), %u con error, %u denegadas; %d mallas, %d tarde\n", C.frames, trips, rooms, saves, tallas, (unsigned)s.stream.stats.loads, (unsigned)(s.stream.stats.bytes >> 20), (unsigned)s.stream.stats.crcErrors, (unsigned)s.stream.stats.denied, s.stream.obra.built.load(), s.stream.obra.late.load());
    bad = s.stream.stats.crcErrors || s.stream.failed() || s.stream.obra.late.load();
  }
  stop = true, files.join(), sound.join(), both(3), helper.join();
  puts(bad ? "MAL" : "OK");
  return bad;
}
