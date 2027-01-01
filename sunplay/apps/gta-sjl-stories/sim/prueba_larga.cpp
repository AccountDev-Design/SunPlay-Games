// Estabilidad: horas de juego sin parar por toda la ciudad, cambiando de protagonista, de clima y de hora, entrando en locales,
// guardando, cargando y con tirones de cable. Comprueba en cada tramo que nada crece, se pierde ni se sale de su sitio.
//   prueba_larga RAIZ [MINUTOS] [SEMILLA]
#include "bot.h"
#include "consola.h"
static int bad = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++bad, printf("FALLO: " __VA_ARGS__), puts("")))
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const int minutes = argc > 2 ? atoi(argv[2]) : 60;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  C.wait(1);
  g.newGame(), C.settle();
  g.mis->abort(""), g.mis->giveUp();
  Session& s = *g.s;
  s.edad = 2, s.crece(2);
  Rng r((uint32_t)(argc > 3 ? atoi(argv[3]) : 1) * 77 + 5);
  Bot bot;
  bot.ap.patient = true;
  Input in;
  const size_t mem = gUsed;
  bool sector[64] = {};
  int trips = 0, reached = 0, rooms = 0, loads = 0, pulls = 0, swaps = 0, arrests = 0, tris = 0, noRoad = 0, perdidos = 0, dibujadas = 0;
  double sum = 0, worst = 0, km = 0, rodado = 0;
  int alVolante = 0;
  uint32_t n = 0;
  V3 to = s.player.p, last = to;
  float left = 0;
  const int all = minutes * 60 * 30;
  for (int f = 0; f < all; ++f) {
    const float dt = 1 / 30.f;
    if (g.screen == Screen::Lost) { C.frame({}, false); continue; }
    if (g.screen != Screen::Play) { if (g.screen == Screen::Main) { CHECK(false, "ha vuelto al menu"); break; } C.tap(A_CANCEL); ++f; continue; }
    left -= dt;
    const bool there = Bot::flat(s.player.pos(), to) < 14;
    if (left <= 0 || there) {  // otro destino: un cruce cualquiera del mapa
      if (trips) reached += there;
      if (trips && !there && getenv("DONDE")) {
        const V3 p = s.player.pos();
        const int c = s.player.car();
        printf("  t %d: no llega a %.0f %.0f %.0f; esta en %.0f %.1f %.0f (estado %d, coche %d salud %.0f, prestado %d, gps %.0f m, estrellas %d, %s)\n", f / 30, to.x, to.y, to.z, p.x, p.y, p.z, (int)s.player.state, c, c >= 0 ? s.cars[c].health : 0, bot.helper, s.gps.on ? s.gps.meters : -1, s.crime.wanted.stars(), s.inside() >= 0 ? "dentro" : "fuera");
        if (bot.helper >= 0 && c < 0) {
          const Vehicle& h = s.cars[bot.helper];
          const V3 d = s.cars.door(bot.helper);
          printf("     prestado en %.1f %.1f %.1f guinada %.2f modo %d, puerta %.1f %.1f; el mas cercano %d; pantalla %d, control %d\n", h.p.x, h.p.y, h.p.z, h.yaw, (int)h.mode, d.x, d.z, s.cars.nearest(p, 2.4f), (int)g.screen, (int)in.held);
          if (getenv("FOTO")) C.frame(in, true), C.shot(getenv("FOTO"));
        }
      }
      ++trips, left = 420;
      int k0 = r.i(s.world->nnode);
      while (!s.world->node[k0].narms) k0 = r.i(s.world->nnode);
      const WNode& q = s.world->node[k0];
      to = {q.x, q.y, q.z};
      if (r.i(6) == 0) {
        const WMNode& z = s.world->mnode[r.i(s.world->nmnode)];
        to = {(float)z.x, 0, (float)z.z}, to.y = vi::mundo->farTerrain(to.x, to.z);
        s.go(Session::Go::Place, -1, to + V3{0, 2, 0}, r.r(-3, 3)), C.settle(); continue;
      }  // de golpe a la otra punta
      switch (r.i(9)) {
        case 0: s.weather.setSky((Sky)r.i((int)Sky::Count), 60); break;
        case 1: s.weather.setHour(r.r(0, 24)); break;
        case 3: if (!s.player.driving() && s.player.state == PState::Foot) {  // un local cualquiera
          const int k = r.i(s.world->npoi);
          if (s.roomOf(k) < 0) break;
          s.go(Session::Go::Enter, k), C.settle();
          ++rooms, C.wait(3, true);
          CHECK(s.inside() == k, "no entra en %s", s.world->str(s.world->poi[k].name));
          s.go(Session::Go::Leave, -1), C.settle();
          CHECK(s.inside() < 0, "no sale del local");
          bot.helper = -1;
        } break;
        case 4: if (g.saveSlot(1, true)) { for (int i = 0; i < 60; ++i) C.frame({}, false); CHECK(g.saves.lastOk(), "no guarda"); CHECK(g.loadSlot(1), "no carga"); C.settle(), ++loads, bot.helper = -1; } break;
        case 5: C.fs.on = false; for (int i = 0; i < 150; ++i) C.frame({}, false); C.fs.on = true; for (int i = 0; i < 200 && g.screen != Screen::Play; ++i) C.frame({}, false); ++pulls; CHECK(g.screen == Screen::Play, "no vuelve tras reconectar (pantalla %d)", (int)g.screen); break;
        case 6: s.crime.wanted.set(1 + r.i(3), s.player.pos()); break;
        default: break;
      }
    }
    bot.taps = 0, bot.wait -= dt, bot.t += dt;
    in.lookX = in.lookY = 0;
    if (!s.moving() && s.player.state != PState::Held) {
      if (s.crime.wanted.stars()) bot.escape(s, in, dt); else bot.reach(s, in, dt, to, 14, true, false);
      if (s.player.stuck > 14 && s.player.driving()) bot.tap(A_USE, 1);
    } else bot.release(in);
    Input now_ = in;
    now_.held |= bot.taps, now_.pressed = bot.taps;
    const double t0 = now();
    C.frame(now_, f % 10 == 0);
    const double ms = now() - t0;
    if (f % 10) sum += ms, worst = fmax(worst, ms), ++n;
    if (f % 10 == 0) tris = std::max(tris, (int)(g.gfx()->stats().trisOut + g.gfx()->stats().trisDropped)), perdidos += g.gfx()->stats().trisDropped > 0, ++dibujadas;
    if (getenv("FOTOT") && (f == atoi(getenv("FOTOT")) * 30 || f == atoi(getenv("FOTOT")) * 30 + 240)) {
      char b2[200];
      snprintf(b2, sizeof b2, "%s_%d.ppm", getenv("FOTO"), f / 30);
      C.frame(now_, true), C.shot(b2);
      const V3 q = s.player.pos();
      for (int k = 0; k < Vehicles::kMax; ++k) if (const Vehicle& v = s.cars[k]; v.mode != CarMode::None && Bot::flat(v.p, q) < 40) printf("   coche %d modo %d clase %d en %.1f %.1f v %.1f a %.1f m, espera %.0f\n", k, (int)v.mode, (int)v.kind, v.p.x, v.p.z, v.speed(), Bot::flat(v.p, q), s.traffic.driver(k).wait);
      for (int k = 0; k < Crowd::kMax; ++k) if (const Ped& v = s.crowd.ped[k]; v.on && Bot::flat(v.p, q) < 12) printf("   persona %d en %.1f %.1f a %.1f m estado %d\n", k, v.p.x, v.p.z, Bot::flat(v.p, q), (int)v.st);
    }
    if (getenv("TRAZA") && f % 60 == 0 && s.player.driving()) {
      float at, lat;
      const V3 q = s.player.pos();
      const int e = s.world->nearestEdge(q.x, q.z, 30, &at, &lat);
      printf("  %5d s (%.0f %.0f) v %.1f lat %.1f hw %.1f teclas %x atasco %.1f atras %.1f/%.1f jam %.1f gps %.0f\n", f / 30, q.x, q.z, s.player.speed(), lat, e >= 0 ? s.world->edge[e].hw : 0, in.held, bot.ap.stuck, bot.ap.back, bot.back, bot.jam, s.gps.meters);
    }
    const V3 p = s.player.pos();
    CHECK(p.x == p.x && p.y == p.y && p.x > -20 && p.z > -20 && p.x < kWorldW + 20 && p.z < kWorldD + 20 && p.y > -30 && p.y < 1200, "el jugador esta en %.0f %.0f %.0f", p.x, p.y, p.z);
    if (s.player.driving()) rodado += fabsf(s.player.speed()), ++alVolante;
    if (bad > 8) break;
    if (const float d = Bot::flat(p, last); d < 5) km += d / 1000;
    last = p;
    sector[std::min(63, std::max(0, (int)(p.x / (kWorldW / 8))) + 8 * std::max(0, (int)(p.z / (kWorldD / 8))))] = true;
    if (f % 900 == 0) {
      s.cars.fleet.count();
      const auto& F = s.cars.fleet.stats;
      CHECK(F.light + F.active + F.parked + F.shop + F.garage == Fleet::kCars, "el parque suma %d", F.light + F.active + F.parked + F.shop + F.garage);
      for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = s.cars[i]; c.mode != CarMode::None) CHECK(c.p.x == c.p.x && c.p.y > -40 && c.p.y < 1200 && c.yaw == c.yaw, "coche %d en %.0f %.0f %.0f", i, c.p.x, c.p.y, c.p.z);
      for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& q = s.crowd.ped[i]; q.on) CHECK(q.p.x == q.p.x && q.p.y > -40 && q.p.y < 1200, "vecino %d en %.0f %.0f %.0f", i, q.p.x, q.p.y, q.p.z);
      noRoad += s.world->nearestEdge(p.x, p.z, 200) < 0;
    }
  }
  int seen = 0;
  for (bool b : sector) seen += b;
  arrests = s.crime.stats.arrests;
  CHECK(gUsed == mem, "la memoria crece: %zu y %zu", mem, gUsed);
  CHECK(!g.s->dialogo.sinVoz, "%d frases sin voz: %s", g.s->dialogo.sinVoz, g.s->dialogo.sinVozTexto);
  // Los dos nucleos sacan los triangulos del mismo sitio. Una escena imposible puede dejar algo sin dibujar una imagen suelta, no mas
  CHECK(perdidos * 5000 <= dibujadas, "en %d de %d imagenes no caben los triangulos (la que mas pide, %d de %d)", perdidos, dibujadas, tris, GP4_MAX_TRIS);
  printf("%d min de juego, %.0f km, %d de 64 sectores pisados; %d viajes (%d llegan), %d locales, %d cargas, %d desconexiones, %d cambios de protagonista, %d detenciones; %.0f km/h al volante\n", minutes, km, seen, trips, reached, rooms, loads, pulls, swaps, arrests, alVolante ? 3.6 * rodado / alVolante : 0);
  // Una ciudad llena no puede ser una ciudad en la que no se puede conducir
  CHECK(alVolante < 20000 || 3.6 * rodado / alVolante > 11, "a %.0f km/h de media: hay atascos", 3.6 * rodado / alVolante);
  printf("logica %.2f ms de media en el PC, peor %.1f; hasta %d triangulos; memoria %zu KB, sin crecer\n%s\n", sum / n, worst, tris, gUsed >> 10, bad ? "MAL" : "OK");
  return bad != 0;
}
