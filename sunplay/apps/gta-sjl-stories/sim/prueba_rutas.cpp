// Se puede conducir por el distrito: rutas al azar por toda la red, con el GPS y sin trafico, para encontrar calles tapadas, cuestas imposibles y cruces malos.
//   prueba_rutas RAIZ [CUANTAS] [SEMILLA] [CARROS 0|1]
#include "bot.h"
#include "consola.h"
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  const int N = argc > 2 ? atoi(argv[2]) : 12;
  Rng rng(argc > 3 ? (uint32_t)atoi(argv[3]) : 1);
  g.cfg.autosave = 0, g.newGame();
  Session& s = *g.s;
  g.mis->abort(""), g.mis->giveUp(), s.edad = 2, s.crece(2);
  if (argc < 5 || !atoi(argv[4])) g.cfg.traffic = g.cfg.people = 0, s.traffic.limit = s.crowd.limit = 0, s.caravana.on = s.multitud.on = false;
  const WorldData& w = *s.world;
  int bad = 0;
  float metros = 0, segundos = 0;
  for (int k = 0; k < N; ++k) {
    const WGNode &a = w.gnode[rng.i(w.ngnode)];
    const float ax = (float)a.x * .5f, az = (float)a.z * .5f;
    int b = -1;
    for (int t = 0; t < 4000 && b < 0; ++t) { const int q = rng.i(w.ngnode); const float d = hypotf((float)w.gnode[q].x * .5f - ax, (float)w.gnode[q].z * .5f - az); if (d > 350 && d < 900) b = q; }
    if (b < 0) continue;
    s.cars.clear(), s.crime.clear(), s.player.health = 100;
    s.go(Session::Go::Place, -1, {ax, vi::mundo->farTerrain(ax, az) + 2, az}, 0), C.settle();
    const int car = s.deliver(CarKind::Hatch, 2, 100, 1);
    if (car < 0) { printf("%3d  sin sitio para el carro en %.0f %.0f\n", k, ax, az); continue; }
    const V3 to{(float)w.gnode[b].x * .5f, 0, (float)w.gnode[b].z * .5f};
    s.gps.set(to, "ruta");
    Bot bot;
    bot.helper = car;
    Input in;
    int gruas = 0;
    float quieto = 0, peor = 0, d0 = 0;
    V3 donde, ant = s.player.pos();
    int f = 0;
    bool ok = false;
    for (; f < 30 * 240 && !ok; ++f) {
      in.lookX = in.lookY = 0, bot.taps = 0;
      bot.wait -= 1 / 30.f, bot.t += 1 / 30.f;
      if (s.moving()) { bot.release(in); }
      else {
        if (s.player.stuck > 14 && s.player.driving()) bot.tap(A_USE, 1), ++gruas;
        ok = bot.reach(s, in, 1 / 30.f, to, 14, true, false);
      }
      if (f == 60) d0 = s.gps.meters;
      Input n = in;
      n.held |= bot.taps, n.pressed = bot.taps;
      C.frame(n, f % 8 == 0);
      const V3 p = s.player.pos();
      const float v = fabsf(s.player.speed());
      quieto = v < .7f ? quieto + 1 / 30.f : 0;
      if (quieto > peor) peor = quieto, donde = p;
      metros += Bot::flat(p, ant), ant = p;
      if (getenv("TRAZA") && f % 15 == 0) {
        float at, lat;
        const int e = w.nearestEdge(p.x, p.z, 30, &at, &lat);
        const V3 a = Autopilot::ahead(s.gps, p, 6);
        printf("   %5.1f s (%.1f %.1f) v %.1f rumbo %.2f hacia %.2f lat %.1f hw %.1f teclas %x atasco %.1f atras %.1f/%.1f gps %.0f n %d estado %d\n", (float)f / 30, p.x, p.z, s.player.speed(), s.player.heading(), atan2f(a.x - p.x, a.z - p.z), lat, e >= 0 ? w.edge[e].hw : 0, in.held, bot.ap.stuck, bot.ap.back, bot.back, s.gps.meters, s.gps.n, (int)s.player.state);
      }
    }
    segundos += (float)f / 30;
    const bool mal = !ok || gruas > 0;
    bad += mal;
    if (mal || peor > 5) {
      float at, lat;
      const int e = w.nearestEdge(donde.x, donde.z, 30, &at, &lat);
      printf("%3d %s de %.0f %.0f a %.0f %.0f (%.0f m): %3d s, gruas %d, parado %.0f s en %.1f %.1f; tramo %d hw %.1f, a %.1f del eje, rumbo %.2f; salud %.0f\n", k, ok ? "lento" : "NO LLEGA", ax, az, to.x, to.z, d0, f / 30, gruas, peor, donde.x, donde.z, e, e >= 0 ? w.edge[e].hw : 0, lat, s.player.heading(), s.player.car() >= 0 ? s.cars[s.player.car()].health : -1);
      if (getenv("FOTO")) { char b2[200]; snprintf(b2, sizeof b2, "%s/r%d.ppm", getenv("FOTO"), k); C.frame({}, true), C.shot(b2); }
    }
  }
  printf("rutas %d, con problemas %d; %.1f km a %.1f km/h de media\n%s\n", N, bad, metros / 1000, metros / segundos * 3.6f, bad * 10 > N ? "MAL" : "OK");
  return bad * 10 > N;
}
