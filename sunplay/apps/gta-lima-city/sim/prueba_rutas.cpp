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
  // ZONA=x0,z0,x1,z1 en metros: solo ese recuadro. LEJOS=metros: destinos a esa distancia como mucho, por la red principal
  float zo[4] = {0, 0, kWorldW, kWorldD};
  if (getenv("ZONA")) sscanf(getenv("ZONA"), "%f,%f,%f,%f", zo, zo + 1, zo + 2, zo + 3);
  const float lejos = getenv("LEJOS") ? (float)atof(getenv("LEJOS")) : 900;
  for (int k = 0; k < N; ++k) {
    const WMNode* m = nullptr;
    for (int t = 0; t < 9000 && !m; ++t) { const WMNode& q = w.mnode[rng.i(w.nmnode)]; if (q.x > zo[0] && q.z > zo[1] && q.x < zo[2] && q.z < zo[3]) m = &q; }
    if (!m) return puts("no hay calles en esa zona"), 1;
    // Un cruce cualquiera de las hojas de alrededor de esa avenida
    s.go(Session::Go::Place, -1, {(float)m->x, vi::mundo->farTerrain(m->x, m->z) + 2, (float)m->z}, 0), C.settle();
    auto azar = [&](float& x, float& z) {
      const Hoja* h = nullptr;
      for (int t = 0; t < 400 && !(h && h->nnode); ++t) h = w.hoja + rng.i(WorldData::kSlots);
      const int i = rng.i(h->nnode);
      x = h->X(i), z = h->Z(i);
    };
    float ax = m->x, az = m->z, bx = 0, bz = 0;
    for (int t = 0; t < 400; ++t) { float x, z; azar(x, z); if (hypotf(x - m->x, z - m->z) < 1200) { ax = x, az = z; break; } }
    bool hay = false;
    for (int t = 0; t < 6000 && !hay; ++t) {
      if (lejos > 1000) { const WMNode& q = w.mnode[rng.i(w.nmnode)]; bx = q.x, bz = q.z; } else azar(bx, bz);
      const float d = hypotf(bx - ax, bz - az);
      hay = d > lejos * .39f && d < lejos;
    }
    if (getenv("TRAMO")) hay = sscanf(getenv("TRAMO"), "%f,%f,%f,%f", &ax, &az, &bx, &bz) == 4;   // de un punto a otro, a tiro hecho
    if (!hay) continue;
    if (getenv("SOLO") && atoi(getenv("SOLO")) != k) continue;   // las demas solo se sortean
    s.cars.clear(), s.crime.clear(), s.player.health = 100;
    s.go(Session::Go::Place, -1, {ax, vi::mundo->farTerrain(ax, az) + 2, az}, 0), C.settle();
    const int car = s.deliver(CarKind::Hatch, 2, 100, 1);
    if (car < 0) { printf("%3d  sin sitio para el carro en %.0f %.0f\n", k, ax, az); continue; }
    const V3 to{bx, 0, bz};
    s.gps.set(to, "ruta");
    Bot bot;
    bot.helper = car;
    Input in;
    int gruas = 0;
    float quieto = 0, peor = 0, d0 = 0;
    V3 donde, ant = s.player.pos();
    int f = 0;
    bool ok = false;
    for (; f < 30 * (int)(240 + lejos * .2f) && !ok; ++f) {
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
      if (getenv("TRAZA") && f % atoi(getenv("TRAZA")) == 0) {
        float at, lat;
        const int e = w.nearestEdge(p.x, p.z, 30, &at, &lat);
        const V3 a = Autopilot::ahead(s.gps, p, 6);
        printf("   %5.1f s (%.1f %.1f %.1f) v %.1f rumbo %.2f hacia %.2f lat %.1f hw %.1f teclas %x atasco %.1f atras %.1f/%.1f gps %.0f n %d%s planes %d estado %d\n", (float)f / 30, p.x, p.y, p.z, s.player.speed(), s.player.heading(), atan2f(a.x - p.x, a.z - p.z), lat, e >= 0 ? w.edge[e].hw : 0, in.held, bot.ap.stuck, bot.ap.back, bot.back, s.gps.meters, s.gps.n, s.gps.lejana() ? " lejana" : "", s.gps.plans, (int)s.player.state);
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
