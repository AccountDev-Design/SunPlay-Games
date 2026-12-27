// Juega la campana entera (o una mision) sin nadie a los mandos y comprueba que se puede terminar.
//   prueba_campana RAIZ [PRIMERA] [ULTIMA] [DECISION 1|2] [SEMILLA]
#include "bot.h"
#include "consola.h"
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const int first = argc > 2 ? atoi(argv[2]) : 0, last = argc > 3 ? atoi(argv[3]) : kMissions - 1;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  g.newGame();
  Session& s = *g.s;
  Missions& m = *g.mis;
  Bot bot;
  bot.choose = argc > 4 ? atoi(argv[4]) : 1;
  int bad = 0;
  if (first) {  // entra en la historia a medias
    m.abort(""), m.giveUp();
    m.done = (1u << first) - 1;
    for (int i = 0; i < SC_COUNT; ++i) m.choice[i] = (uint8_t)bot.choose;
    if (kMission[first].hero < 2 && s.hero != kMission[first].hero) s.swapHero();
    C.settle();
  }
  Input in;
  double cost = 0, worst = 0;
  for (int k = first; k <= last; ++k) {
    const int f0 = C.frames, r0 = bot.rescues;
    int fails = 0;
    const char* why = "";
    float reach = 0;
    if (argc > 5) for (int i = 0; i < atoi(argv[5]) * 7; ++i) C.frame({}, false);
    // Para llegar al principio de cada mision no hace falta cruzar la ciudad conduciendo: se aparece a unos pasos
    if (!m.active() && k) {
      if (m.offered() < 0 && m.offeredTo(s.hero ^ 1) >= 0) s.swapHero(), C.settle();
      const int o = m.offered();
      if (o < 0) { printf("%2d %-24s FALLO: no se ofrece\n", k, kMission[k].title), ++bad; break; }
      float y;
      const V3 p = m.anchor(kMission[o].start, &y);
      s.go(Session::Go::Place, -1, p + V3{0, .5f, 0} - V3{sinF(y), 0, cosF(y)} * 6.f, y), C.settle();
      k = o < k ? k : k;
    }
    const uint32_t before = m.done;
    while (m.done == before && C.frames - f0 < 30 * 60 * 14) {
      bot.update(1 / 30.f, g, in);
      Input now_ = in;
      now_.held |= bot.taps, now_.pressed = bot.taps;
      const double t0 = now();
      C.frame(now_, C.frames % 6 == 0);
      const double dt = now() - t0;
      cost += dt, worst = fmax(worst, dt);
      reach = fmaxf(reach, m.timer);
      if (int fm, fs; getenv("FOTO") && sscanf(getenv("FOTO"), "%d:%d", &fm, &fs) == 2 && fm == m.index && C.frames - f0 == fs * 30) C.frame(in, true), C.shot("foto.ppm");
      if (getenv("TRAZA") && (C.frames - f0) % (30 * atoi(getenv("TRAZA"))) == 0) {
        const V3 p = s.player.pos();
        const int c = s.player.car();
        const int e = s.world->nearestEdge(p.x, p.z, 60, nullptr, nullptr, p.y);
        printf("  t %4d paso %2d (%.0f %.1f %.0f) %s v %.1f salud %.0f/%.0f gps %.0f m tramo %d cls %d estr %d atasco %.0f\n", (C.frames - f0) / 30, m.step() ? (int)m.step()->op : -1, p.x, p.y, p.z, s.inside() >= 0 ? "dentro" : c >= 0 ? "coche" : "a pie", s.player.speed(), c >= 0 ? s.cars[c].health : 0, s.player.health, s.gps.on ? s.gps.meters : -1, e, e >= 0 ? s.world->edge[e].cls : -1, s.crime.wanted.stars(), bot.ap.stuck);
        if (getenv("CERCA") && c >= 0)  // quien esta alrededor
          for (int i = 0; i < Vehicles::kMax; ++i) {
            const Vehicle& v = s.cars[i];
            if (v.mode == CarMode::None || i == c || Bot::flat(v.p, p) > 28) continue;
            printf("       coche %d modo %d en %.1f %.1f guinada %.2f v %.1f salud %.0f ficha %d\n", i, (int)v.mode, v.p.x, v.p.z, v.yaw, v.speed(), v.health, v.fleet);
          }
      }
      if (m.failed()) {
        why = m.why ? m.why : "?";
        if (++fails > 3) break;
        printf("     repite %s: %s\n", kMission[m.index < 0 ? k : m.index].title, why);
        C.tap(A_USE), C.settle(), bot.helper = -1, bot.wait = 1;
      }
    }
    const uint32_t got = m.done & ~before;
    int which = -1;
    for (int i = 0; i < kMissions; ++i) if (got >> i & 1) which = i;
    if (which < 0) {
      const Step* q = m.step();
      const V3 p = s.player.pos();
      printf("%2d %-24s FALLO: %s (paso %d, objetivo %s, en %.0f %.0f, meta %.0f %.0f, estrellas %d)\n", k, kMission[k].title, fails > 3 ? why : "no termina", q ? (int)q->op : -1, m.objective ? m.objective : "-", p.x, p.z, m.target.x, m.target.z, s.crime.wanted.stars());
      ++bad;
      break;
    }
    printf("%2d %-24s %-6s %5.0f s  reintentos %d  gruas %d  %d $\n", which, kMission[which].title, kMission[which].hero ? "Lucia" : "Jason", (C.frames - f0) / 30.f, fails, bot.rescues - r0, s.eco.money);
    in = Input{};
    C.wait(3), C.settle();
    while (g.screen != Screen::Play && C.frames < 1 << 24) C.tap(A_CANCEL);
    s.crime.clear(), s.player.health = 100, bot.helper = -1;
  }
  if (g.unvoiced) ++bad, printf("FALLO: %d frases sin voz, la ultima: %s\n", g.unvoiced, g.unvoicedText);
  printf("campana: misiones %x, casa %d, %d imagenes, %.2f ms de media, peor %.1f\n%s\n", m.done, s.homeStage, C.frames, cost / C.frames, worst, bad ? "MAL" : "OK");
  return bad != 0;
}
