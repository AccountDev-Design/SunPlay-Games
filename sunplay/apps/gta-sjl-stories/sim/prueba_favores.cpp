// Los favores del barrio, de principio a fin, con el mismo robot que juega la campana.
//   prueba_favores RAIZ [PRIMERO ULTIMO]      MINUTOS=40: mas tiempo para cada uno
#include "bot.h"
#include "consola.h"
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  const int first = argc > 3 ? atoi(argv[2]) : 0, last = argc > 3 ? atoi(argv[3]) : kFavores - 1;
  g.cfg.autosave = 0, g.newGame();
  Session& s = *g.s;
  Missions& m = *g.mis;
  int bad = 0;
  const int minutos = getenv("MINUTOS") ? atoi(getenv("MINUTOS")) : 20;   // lo que se le deja al robot para cada uno
  m.abort(""), m.giveUp();
  // Cada uno en su etapa: ni antes ni cuando ya paso el momento
  for (int i = 0; i < kFavores; ++i) {
    m.done = (1ull << (kFavor[i].desde - 1)) - 1;
    const bool antes = m.favorAbierto(i);
    m.done = (1ull << kFavor[i].desde) - 1;
    const bool ahora = m.favorAbierto(i);
    m.done = kFavor[i].hasta < kMissions ? (1ull << kFavor[i].hasta) - 1 : 0;
    const bool tarde = m.favorAbierto(i);
    if (antes || !ahora || tarde) ++bad, printf("%s: FALLO: se abre cuando no toca (%d %d %d)\n", kFavor[i].title, antes, ahora, tarde);
  }
  for (int k = first; k <= last && k < kFavores; ++k) {
    m.done = (1ull << kFavor[k].desde) - 1, s.crece(2), s.homeStage = kFavor[k].desde < 30 ? 1 : 2;
    const Step* q = kFavor[k].step;
    while (q->op != Op::Go) ++q;
    float y;
    const V3 p = m.anchor(q->a, &y);
    s.crime.clear(), s.go(Session::Go::Place, -1, p + V3{0, .5f, 0} - V3{sinF(y), 0, cosF(y)} * 9.f, y), C.settle();
    if (!m.startFavor(k)) { ++bad, printf("%2d %s FALLO: no empieza\n", k, kFavor[k].title); continue; }
    Bot bot;
    Input in;
    int f = 0, fails = 0;
    const int before = s.eco.earned;
    for (; f < 30 * 60 * minutos && !(m.favores >> k & 1); ++f) {
      bot.update(1 / 30.f, g, in);
      Input n = in;
      n.held |= bot.taps, n.pressed = bot.taps;
      C.frame(n, f % 6 == 0);
      if (getenv("TRAZA") && f % (30 * atoi(getenv("TRAZA"))) == 0) printf("  t %4d paso %2d (%.0f %.0f) gps %.0f objetivo %s\n", f / 30, m.step() ? (int)m.step()->op : -1, s.player.pos().x, s.player.pos().z, s.gps.on ? s.gps.meters : -1, m.objective ? m.objective : "-");
      if (m.failed()) { printf("     repite %s: %s\n", kFavor[k].title, m.why ? m.why : "?"); if (++fails > 3) break; bot.helper = -1, C.tap(A_USE), C.settle(); }
    }
    const bool ok = m.favores >> k & 1;
    bad += !ok;
    printf("%2d %-28s %s  %4d s  S/ %d\n", k, kFavor[k].title, ok ? "ok" : "FALLO: no termina", f / 30, s.eco.earned - before);
    if (!ok) m.abort(""), m.giveUp();
  }
  if (s.dialogo.sinVoz) ++bad, printf("FALLO: %d frases sin voz, la ultima: %s\n", s.dialogo.sinVoz, s.dialogo.sinVozTexto);
  puts(bad ? "MAL" : "OK");
  return bad > 0;
}
