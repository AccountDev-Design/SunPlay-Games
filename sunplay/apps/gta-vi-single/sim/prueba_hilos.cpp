// El juego con sus cuatro tareas de verdad, como en la placa: juego y medio dibujo, el otro medio dibujo, archivos y sonido. Un
// robot cruza la ciudad a toda prisa para que se carguen y se suelten sectores sin parar. Con TSAN=1 delata las carreras.
//   prueba_hilos RAIZ [SEGUNDOS_REALES] [SEMILLA]
#include <atomic>
#include <functional>
#include <semaphore>
#include <thread>
#include "bot.h"
#include "consola.h"
#include "game/opt/bucle.h"
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const int secs = argc > 2 ? atoi(argv[2]) : 30;
  g.instant = true;
  if (!g.begin(&C)) return puts("sin memoria"), 1;
  std::atomic<bool> stop{false};
  // El mismo reparto que en la consola: game/opt/bucle
  struct Hilos : Bucle::Sistema {
    std::atomic<int> job{0};
    std::binary_semaphore go{0}, done{0};
    int muestras = 0;
    void lanza(int k) override { job = k, go.release(); }
    void espera() override { done.acquire(); }
    void libre() override {}
    void muestra() override { ++muestras; const uint16_t* p = juego->r.salida(); uint32_t h = 0; for (int i = 0; i < 4000; ++i) h += p[i]; suma = suma + h; }   // la pantalla la lee: con el detector, quien escriba a la vez canta
    uint64_t micros() override { return (uint64_t)(now() * 1000); }
    Game* juego = nullptr;
    volatile uint32_t suma = 0;
  };
  static Hilos H;
  static Bucle B;
  H.juego = &g, B.begin(&g, &H);
  std::thread helper([&] { for (;;) { H.go.acquire(); const int k = H.job; B.ayuda(k); H.done.release(); if (k == Bucle::FIN) return; } });
  std::thread files([&] { while (!stop) if (!g.io()) std::this_thread::sleep_for(std::chrono::microseconds(300)); });
  std::thread sound([&] { int16_t b[128]; while (!stop) g.audio.mix(b, 128), std::this_thread::sleep_for(std::chrono::milliseconds(3)); });
  auto frame = [&](const Input& in) {
    C.us += 33333, ++C.frames;
    g.perf.endFrame(20000, g.budget());
    B.imagen(1 / 30.f, in);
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
  stop = true, files.join(), sound.join(), B.acaba(), H.lanza(Bucle::FIN), H.espera(), helper.join();
  puts(bad ? "MAL" : "OK");
  return bad;
}
