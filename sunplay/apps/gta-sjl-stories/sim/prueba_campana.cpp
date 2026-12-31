// Juega la campana entera (o una mision) sin nadie a los mandos y comprueba que se puede terminar.
//   prueba_campana RAIZ [PRIMERA] [ULTIMA] [DECISION 1|2] [SEMILLA]
#include "bot.h"
#include "consola.h"
// DELITOS=1: como han sido las persecuciones, para comparar versiones: segundos, agentes, patrullas, parte a pie, parte parado, cuerpos y
// coches a menos de 25 m; y cuantos delitos de cada clase
static double H[7];
static void mira(Session& s) {
  if (!s.crime.wanted.stars()) return;
  H[0] += 1;
  for (int i = 0; i < Crowd::kMax; ++i) H[1] += s.crime.police.officer(i), H[5] += s.crowd.ped[i].on;
  for (const Unit& u : s.crime.police.unit) H[2] += u.st != Unit::St::Free;
  const int c = s.player.car();
  H[3] += c < 0, H[4] += c >= 0 && fabsf(s.cars[c].speed()) < 1;
  for (int i = 0; i < Vehicles::kMax; ++i) H[6] += i != c && s.cars[i].mode != CarMode::None && Bot::flat(s.cars[i].p, s.player.pos()) < 25;
}
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const int first = argc > 2 ? atoi(argv[2]) : 0, last = argc > 3 ? atoi(argv[3]) : kMissions - 1;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  // Para averiguar quien estorba: SIN=gente,trafico,visitas quita esa parte de la vida de la calle
  if (const char* sin = getenv("SIN")) g.s->multitud.on = !strstr(sin, "gente"), g.s->caravana.on = !strstr(sin, "trafico"), g.s->caravana.visits = !strstr(sin, "visitas");
  g.newGame();
  Session& s = *g.s;
  Missions& m = *g.mis;
  Bot bot;
  bot.choose = argc > 4 ? atoi(argv[4]) : 1;
  int bad = 0;
  if (first) {  // entra en la historia a medias
    m.abort(""), m.giveUp();
    m.done = (1ull << first) - 1;
    s.crece(first < 4 ? 0 : first < 10 ? 1 : 2), s.homeStage = first < 10 ? 0 : first < 30 ? 1 : 2;
    for (int i = 0; i < SC_COUNT; ++i) m.choice[i] = (uint8_t)bot.choose;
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
      const int o = m.offered();
      if (o < 0) { printf("%2d %-24s FALLO: no se ofrece\n", k, kMission[k].title), ++bad; break; }
      float y;
      const V3 p = m.anchor(kMission[o].start, &y);
      if (!strcmp(kMission[o].start, "Centro de reinserción")) { if (s.inside() < 0) s.go(Session::Go::Enter, s.world->poiNamed(kMission[o].start)); }
      else s.go(Session::Go::Place, -1, p + V3{0, .5f, 0} - V3{sinF(y), 0, cosF(y)} * 3.f, y);
      C.settle();
      k = o < k ? k : k;
    }
    const uint64_t before = m.done;
    while (m.done == before && C.frames - f0 < 30 * 60 * 25) {
      bot.update(1 / 30.f, g, in);
      Input now_ = in;
      now_.held |= bot.taps, now_.pressed = bot.taps;
      const double t0 = now();
      C.frame(now_, C.frames % 6 == 0), mira(s);
      const double dt = now() - t0;
      cost += dt, worst = fmax(worst, dt);
      reach = fmaxf(reach, m.timer);
      if (int fm, fs; getenv("FOTO") && sscanf(getenv("FOTO"), "%d:%d", &fm, &fs) == 2 && fm == m.index && C.frames - f0 == fs * 30) C.frame(in, true), C.shot("foto.ppm");
      if (getenv("TRAZA") && (C.frames - f0) % (30 * atoi(getenv("TRAZA"))) == 0) {
        const V3 p = s.player.pos();
        const int c = s.player.car();
        const int e = s.world->nearestEdge(p.x, p.z, 60, nullptr, nullptr, p.y);
        printf("  t %4d paso %2d (%.0f %.1f %.0f) %s v %.1f salud %.0f/%.0f gps %.0f m tramo %d cls %d estr %d atasco %.0f\n", (C.frames - f0) / 30, m.step() ? (int)m.step()->op : -1, p.x, p.y, p.z, s.inside() >= 0 ? "dentro" : c >= 0 ? "coche" : "a pie", s.player.speed(), c >= 0 ? s.cars[c].health : 0, s.player.health, s.gps.on ? s.gps.meters : -1, e, e >= 0 ? s.world->edge[e].cls : -1, s.crime.wanted.stars(), bot.ap.stuck);
        if (getenv("COLA")) for (int k = 0; k < Vehicles::kMax; ++k) {   // quien espera a quien, a menos de 60 m
          const Vehicle& c = s.cars[k];
          if (c.mode == CarMode::None || hypotf(c.p.x - p.x, c.p.z - p.z) > 60) continue;
          const Driver& D = s.traffic.driver(k);
          printf("       #%d clase %d modo %d (%.1f %.1f) v %.1f rumbo %.1f", k, (int)c.kind, (int)c.mode, c.p.x, c.p.z, c.speed(), c.yaw);
          if (D.on) { const Lane l = D.lane; const WorldData& w = *s.world; const WEdge& E = w.edge[Lanes::edge(l)]; const int n = Lanes::dir(l) ? E.a : E.b; printf(" tramo %d.%d s %.1f de %.1f, nudo %d tipo %d brazos %d, curva %d paso %d espera %.0f tapado %.1f obst %d sale %d", Lanes::edge(l), Lanes::dir(l), D.s, s.traffic.lanes.stopAt(l), n, w.node[n].type, w.node[n].narms, D.inCurve, D.granted, D.wait, D.blocked, D.obstacle, D.next < 0 ? -1 : Lanes::edge(D.next)); }
          if (D.on && D.wait > 60 && D.next >= 0) {   // por que no le dejan pasar
            Traffic& T = s.traffic;
            const int n = T.lanes.endNode(D.lane), arm = T.lanes.armOf(n, Lanes::edge(D.lane), Lanes::dir(D.lane) ? 0 : 1);
            printf(" | luz %d salida %d largo %.1f", T.color_[n * 8 + arm], T.exitRoom(k), T.lanes.length(D.next));
            for (const Traffic::Pass& q : T.pass_) if (q.car >= 0 && q.node == n) printf(" [cruza #%d de %d a %d]", q.car, Lanes::edge(q.from), Lanes::edge(q.to));
          }
          puts("");
        }
        if (getenv("PASO") && m.camCar >= 0) { const Driver& D = s.traffic.driver(m.camCar); const Vehicle& c = s.cars[m.camCar]; printf("       coche %.0f %.0f v %.1f modo %d tramo %d s %.0f curva %d paso %d camino %d/%d meta %.0f llegado %d pausa %.1f espera %.0f ritmo %.2f\n", c.p.x, c.p.z, c.speed(), (int)c.mode, D.lane < 0 ? -1 : Lanes::edge(D.lane), D.s, D.inCurve, D.granted, D.ipath, D.npath, D.goalS, D.arrived, D.pause, D.wait, D.pace); }
        if (getenv("PASO")) { V3 q = m.target; q.y = p.y; printf("       meta libre %d, aqui libre %d, camino %zu/%zu, teclas %x\n", Autopilot::clear(s, q), Autopilot::clear(s, p), bot.ap.at, bot.ap.way.size(), in.held); { const V3 z = Autopilot::ahead(s.gps, p, 9); printf("       gps n %d first %d a %.0f %.0f; adelante %.1f %.1f, cam %.2f, obj %.0f %.0f\n", s.gps.n, s.gps.first, s.gps.to.x, s.gps.to.z, z.x, z.z, s.cam.yaw, m.target.x, m.target.z); } printf("       estado %d gesto %d pantalla %d pide %d «%s» mover %d habla %d jack %d espera %.1f\n", (int)s.player.state, (int)s.player.body.anim, (int)g.screen, (int)s.prompt().what, s.prompt().text, s.moving(), m.talking(), s.player.jack_, bot.wait); }
        if (getenv("AGENTES")) {                 // que hace la policia que tiene cerca
          printf("       agarre %.2f detencion %d puerta %.1f fuerza %s estado %d menor %d gracia %.0f provoca %.1f\n", s.crime.grab, (int)s.crime.arrest, s.crime.police.doorT_, Amenaza::nombre(s.crime.amenaza.fuerza()), (int)s.player.state, s.crime.minor(), s.grace, s.crime.provoke);
          for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& q = s.crowd.ped[i]; s.crime.police.officer(i) && Bot::flat(q.p, p) < 40) printf("       agente %d a %.1f m, estado %d, %s, gesto %.1f (%d), unidad %d, ritmo %.1f, meta a %.1f, contra %d\n", i, Bot::flat(q.p, p), (int)q.st, Police::nombre(s.crime.police.deber(i)), q.actT, (int)q.act, q.unit, q.pace, Bot::flat(q.goal, p), q.foe);
          for (int i = 0; i < Police::kUnits; ++i) if (const Unit& u = s.crime.police.unit[i]; u.st != Unit::St::Free && u.car >= 0) printf("       patrulla %d estado %d a %.1f m, dentro %d, recoge %.1f\n", i, (int)u.st, Bot::flat(s.cars[u.car].p, p), u.seats, u.back);
        }
        if (getenv("CERCA") && c >= 0)
          for (const Ped& q : s.crowd.ped) {
            const V3 o = q.p - p;
            const Vehicle& v = s.cars[c];
            float a2, lat;
            const int e = s.world->nearestEdge(q.p.x, q.p.z, 30, &a2, &lat);
            if (q.on && Bot::flat(q.p, p) < 14) printf("       peaton %d a %.1f m: delante %.1f, al lado %.1f; estado %d, vel %.1f, a %.1f m del eje (calzada %.1f)\n", (int)(&q - s.crowd.ped), Bot::flat(q.p, p), dot(o, v.fwd()), dot(o, v.side()), (int)q.st, len(q.v), e >= 0 ? fabsf(lat) : -1, e >= 0 ? s.world->edge[e].hw : 0);
          }
        if (getenv("CERCA") && c >= 0)  // quien esta alrededor
          for (int i = 0; i < Vehicles::kMax; ++i) {
            const Vehicle& v = s.cars[i];
            if (v.mode == CarMode::None || i == c || Bot::flat(v.p, p) > 28) continue;
            const Driver& d = s.traffic.d_[i];
            printf("       coche %d modo %d en %.1f %.1f guinada %.2f v %.1f salud %.0f ficha %d mision %d suyo %d%d plaza %d policia %d", i, (int)v.mode, v.p.x, v.p.z, v.yaw, v.speed(), v.health, v.fleet, v.mission, v.owned, v.used, v.garage, v.police);
            printf(d.on ? "; carril %d sigue %d%s%s espera %.0f trabado %.0f giro %.1f s %.1f\n" : "\n", d.lane, d.next, d.inCurve ? " en el cruce" : "", d.granted ? " con paso" : "", d.wait, d.blocked, d.turn, d.s);
            if (d.on && (v.fleet < 0 || d.blocked > 60)) {
              float lv = 0;
              int who = -1;
              const float gap = s.traffic.leaderGap(i, lv, who);
              printf("         va detras de %d a %.1f m; pausa %.1f, llega %d, meta %.1f, ruta %d/%d, ritmo %.2f, reaccion %.1f\n", who, gap, d.pause, d.arrived, d.goalS, d.ipath, d.npath, d.pace, d.react);
              const Lanes& L = s.traffic.lanes;
              const int n = L.endNode(d.lane);
              printf("         cruce %d (tipo %d) a %.1f m, salida libre %d, mision %d;", n, (int)s.world->node[n].type, L.stopAt(d.lane) - d.s, d.next >= 0 ? s.traffic.exitRoom(i) : -1, v.mission);
              for (const auto& q : s.traffic.pass_) if (q.car >= 0 && q.node == n) printf(" paso de %d (%.1f %.1f, espera %.0f, modo %d)", q.car, s.cars[q.car].p.x, s.cars[q.car].p.z, s.traffic.d_[q.car].wait, (int)s.cars[q.car].mode);
              puts("");
              if (who >= 0) printf("           ese: en %.1f %.1f v %.1f, espera %.0f trabado %.0f pausa %.1f modo %d\n", s.cars[who].p.x, s.cars[who].p.z, s.cars[who].speed(), s.traffic.d_[who].wait, s.traffic.d_[who].blocked, s.traffic.d_[who].pause, (int)s.cars[who].mode);
            }
            for (int k = 0; d.on && d.blocked > 20 && k < Crowd::kMax; ++k) if (const Ped& q = s.crowd.ped[k]; q.on && Bot::flat(q.p, v.p) < 9) printf("         peaton %d a %.1f m, estado %d (t %.0f), papel %d, v %.1f\n", k, Bot::flat(q.p, v.p), (int)q.st, q.t, (int)q.role, len(q.v));
          }
      }
      if (m.failed()) {
        why = m.why ? m.why : "?";
        if (++fails > 3) break;
        if (getenv("SITIO") && !strncmp(why, "No hab", 6)) {   // quien ocupa el sitio del vehiculo de la mision
          const V3 yo = s.player.pos();
          float d0, l0;
          const int e = s.world->nearestEdge(yo.x, yo.z, 120, &d0, &l0);
          const WEdge& E = s.world->edge[e];
          printf("       tramo %d de %.0f m, recortes %.0f y %.0f, a %.0f del principio\n", e, E.len, E.trimA, E.trimB, d0);
          for (int t = 0; t < 16; ++t) {         // los mismos sitios que prueba la mision, y que hay en cada uno
            const float x = clampf(d0 + (t & 1 ? 1 : -1) * (5 + t / 2 * 4.5f), E.trimA + 9, fmaxf(E.trimA + 9, E.len - E.trimB - 9));
            const V3 g = s.world->along(e, x, (l0 >= 0 ? 1.f : -1.f) * (E.hw - 1.15f));
            printf("       sitio a %.0f m: libre %d, aparcados %d;", x, s.cars.clearSpot(g, 3), s.cars.parkedNear(g, 5.5f));
            for (int i = 0; i < Vehicles::kMax; ++i) if (s.cars[i].mode != CarMode::None && Bot::flat(s.cars[i].p, g) < 6) printf(" coche %d modo %d a %.1f", i, (int)s.cars[i].mode, Bot::flat(s.cars[i].p, g));
            for (int k = 0; k < s.cars.fleet.nnear; ++k) if (const Fleet::Car& q = s.cars.fleet.car[s.cars.fleet.near[k]]; Bot::flat({q.x, 0, q.z}, g) < 5.5f) printf(" ficha %d estado %d de paso %d a %.1f", s.cars.fleet.near[k], (int)q.st, s.cars.fleet.visiting(s.cars.fleet.near[k]), Bot::flat({q.x, 0, q.z}, g));
            puts("");
          }
          int n = 0;
          for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& v = s.cars[i]; v.mode != CarMode::None) ++n, printf("       coche %d modo %d ficha %d conductor %d policia %d mision %d suyo %d en %.0f %.0f\n", i, (int)v.mode, v.fleet, v.driver, v.police, v.mission, v.owned, v.p.x, v.p.z);
          printf("       %d de %d huecos; jugador en %.0f %.0f\n", n, Vehicles::kMax, s.player.pos().x, s.player.pos().z);
        }
        printf("     repite %s: %s\n", kMission[m.index < 0 ? k : m.index].title, why);
        C.tap(A_USE), C.settle(), bot.helper = -1, bot.wait = 1;
      }
    }
    const uint64_t got = m.done & ~before;
    int which = -1;
    for (int i = 0; i < kMissions; ++i) if (got >> i & 1) which = i;
    if (which < 0) {
      const Step* q = m.step();
      const V3 p = s.player.pos();
      printf("%2d %-24s FALLO: %s (paso %d, objetivo %s, en %.0f %.0f, meta %.0f %.0f, estrellas %d)\n", k, kMission[k].title, fails > 3 ? why : "no termina", q ? (int)q->op : -1, m.objective ? m.objective : "-", p.x, p.z, m.target.x, m.target.z, s.crime.wanted.stars());
      ++bad;
      break;
    }
    printf("%2d %-28s edad %d %5.0f s  reintentos %d  gruas %d  S/ %d\n", which, kMission[which].title, s.edad, (C.frames - f0) / 30.f, fails, bot.rescues - r0, s.eco.money);
    in = Input{};
    C.wait(3), C.settle();
    while (g.screen != Screen::Play && C.frames < 1 << 24) C.tap(A_CANCEL);
    s.crime.clear(), s.player.health = 100, bot.helper = -1;
  }
  if (g.s->dialogo.sinVoz) ++bad, printf("FALLO: %d frases sin voz, la ultima: %s\n", g.s->dialogo.sinVoz, g.s->dialogo.sinVozTexto);
  if (getenv("DELITOS")) {
    printf("huida: %.0f %.2f %.2f %.2f %.2f %.2f %.2f\n", H[0] / 30, H[1] / H[0], H[2] / H[0], H[3] / H[0], H[4] / H[0], H[5] / H[0], H[6] / H[0]);
    printf("delitos:");
    for (int i = 0; i < (int)Crime::Count; ++i) printf(" %d", (int)s.crime.stats.count[i]);
    printf(" | avisos %d vistos %d patrullas %d agentes %d mejor %d\n", (int)s.crime.stats.reported, (int)s.crime.stats.seen, (int)s.crime.police.stats.dispatched, (int)s.crime.police.stats.adopted, (int)s.crime.stats.best);
  }
  printf("campana: misiones %llx, casa %d, %d imagenes, %.2f ms de media, peor %.1f\n%s\n", (unsigned long long)m.done, s.homeStage, C.frames, cost / C.frames, worst, bad ? "MAL" : "OK");
  return bad != 0;
}
