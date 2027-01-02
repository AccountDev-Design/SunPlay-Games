// Recoger cosas, atracos, expedientes, multas y detencion.
//   prueba_robos CARPETA [parte]
#include "host.h"
#include <algorithm>
#include <cstring>
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-58s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static constexpr float DT = 1 / 30.f;
static void loot(Partida& P) {
  puts("Recoger lo de quien ha quedado aturdido");
  Session& s = P.s;
  int took = 0, cash = 0, goods = 0, again = 0, stoops = 0, woke = 0, calls = 0;
  for (int n = 0; n < 12; ++n) {
    s.start(antes(2996, 231, 14220), 0, 12, 60 + n), P.settle();
    s.eco.reset();
    const int i = s.crowd.agent(Role::Civil, randomLook(n * 7 + 1), s.player.p + V3{0, 0, 1.4f}, PI);
    s.crowd.ped[i].folk = (int16_t)(200 + n * 31);
    s.crime.hurtPed(i, 90, {0, 0, 1}, kPlayer);
    for (int k = 0; k < 45; ++k) P.frame({}, DT, false);
    const auto pock = s.crime.pockets(i);
    s.player.p = s.crime.spilled(i) + V3{-1.0f, 0, -.4f};
    P.frame({}, DT, false);
    const Prompt q = s.prompt();
    if (q.what != Do::Loot) { check(false, "aparece la accion de recoger", "caso %.0f, accion %.0f", n, (double)q.what); continue; }
    const int m0 = s.eco.money;
    s.act(q);
    bool down = false, up = false;
    float low = 9;
    int t = 0;
    for (; t < 150 && s.player.state == PState::Stoop; ++t) {
      P.frame({}, DT, false);
      const float y = solvePose(s.player.body.cur).bone[B_HAND_R].point({-.226f, .83f, .02f}).y;
      low = fminf(low, y), down |= y < .12f;
    }
    up = s.player.state == PState::Foot;
    stoops += down && up;
    int g = 0;
    for (uint8_t k : s.eco.goods) g += k;
    took += s.crowd.ped[i].empty && s.eco.money == m0 + pock.cash && g == (pock.good >= 0), cash += pock.cash, goods += g;
    s.findPrompt();
    again += s.prompt().what == Do::Loot;
    for (int k = 0; k < 30 * 22 && s.crowd.ped[i].on; ++k) {
      P.frame({}, DT, false);
      if (s.crowd.ped[i].st == PedDo::Call || s.crowd.ped[i].st == PedDo::Panic) ++woke, k = 9999;
    }
    calls += s.crowd.ped[i].st == PedDo::Call;
  }
  check(stoops == 12, "se agacha, llega al suelo y se levanta", "%.0f de 12", stoops);
  check(took == 12, "el dinero y los objetos pasan a la mochila", "%.0f de 12: %.0f $ y %.0f objetos", took, cash, goods);
  check(again == 0, "no se le puede quitar dos veces");
  check(woke >= 10, "al despertar se da cuenta y reacciona", "%.0f de 12", woke);
  {  // si nadie toca nada, recoge sus cosas el mismo
    s.start(antes(2996, 231, 14220), 0, 12, 99), P.settle();
    const int i = s.crowd.agent(Role::Civil, randomLook(5), s.player.p + V3{0, 0, 1.4f}, PI);
    s.crime.hurtPed(i, 90, {0, 0, 1}, kPlayer);
    bool own = false;
    for (int k = 0; k < 30 * 22; ++k) P.frame({}, DT, false), own |= s.crowd.ped[i].on && s.crowd.ped[i].body.anim == Anim::PickUp;
    check(own, "si no se lo quitan, recoge lo suyo al levantarse");
  }
  {  // equipo del suelo: el mismo gesto
    s.start(antes(2996, 231, 14220), 0, 12, 98), P.settle();
    s.crime.drop(G_PULSE, s.player.p + V3{.9f, 0, .3f});
    P.frame({}, DT, false);
    const Prompt q = s.prompt();
    s.act(q);
    for (int k = 0; k < 90; ++k) P.frame({}, DT, false);
    check(q.what == Do::Gear && s.crime.gear == G_PULSE && s.player.state == PState::Foot, "recoger equipo del suelo");
  }
}
struct Run { bool cash = false, alarm = false, refused = false, robbed = false; int money = 0; float time = 0; int runners = 0; };
static bool enter(Partida& P, int poi) {
  Session& s = P.s;
  const WPoi& q = s.poi(poi);
  s.go(Session::Go::Place, -1, s.outside(q) + V3{0, .3f, 0}, q.yaw), P.settle();
  s.go(Session::Go::Enter, poi);
  for (int i = 0; i < 400 && (s.inside() != poi || s.moving()); ++i) P.frame({}, DT, false);
  return s.inside() == poi;
}
static Run rob(Partida& P, uint8_t gear, float patience) {
  Session& s = P.s;
  Run r;
  s.crime.gear = gear, s.crime.ammo = gear >= G_PULSE ? 14 : 0;
  int c = -1;
  for (int i = 0; i < s.nroom; ++i) if (s.room[i].clerk) c = i;
  if (c < 0) return r;
  const V3 till = s.crime.counter();
  s.player.p = till;
  s.player.yaw = s.cam.yaw = atan2f(s.room[c].p.x - till.x, s.room[c].p.z - till.z);
  const int m0 = s.eco.money;
  for (float t = 0; t < patience; t += DT) {
    Input in;
    s.cam.yaw = atan2f(s.room[c].p.x - s.player.p.x, s.room[c].p.z - s.player.p.z);
    if (s.crime.heist_.st != CrimeSystem::Heist::Hand) in.held |= 1u << A_BLOCK;
    P.frame(in, DT, false);
    r.time = t, r.alarm |= s.crime.heist_.alarm == 0;
    r.refused |= s.crime.heist_.stubborn;
    if (s.eco.money > m0) { r.cash = true; break; }
    if (s.crime.heist_.st == CrimeSystem::Heist::Done) break;
  }
  for (int i = 0; i < s.nroom; ++i) r.runners += s.room[i].gone || s.room[i].runs;
  r.money = s.eco.money - m0;
  return r;
}
static bool leave(Partida& P) {
  Session& s = P.s;
  s.go(Session::Go::Leave, -1);
  for (int i = 0; i < 500 && (s.inside() >= 0 || s.moving()); ++i) P.frame({}, DT, false);
  return s.inside() < 0;
}
static void heists(Partida& P) {
  puts("Atracos: un local de cada clase, con cada cosa en la mano");
  Session& s = P.s;
  int tries = 0, cash = 0, refused = 0, alarms = 0, runners = 0, stars = 0, cars = 0, cases = 0, total = 0;
  const char* const T[] = {"market", "gas", "clothes", "cafe", "food", "bar", "bank"};
  for (const char* t : T)
    for (uint8_t gear : {(uint8_t)G_NONE, (uint8_t)G_BATON, (uint8_t)G_PULSE}) {
      int poi = -1, skip = gear;
      for (int i = 0; i < s.world->npoi; ++i) if (!strcmp(s.poiType(i), t) && s.poi(i).interior >= 0 && (poi < 0 || skip-- > 0)) poi = i;
      s.start({s.poi(poi).x, s.poi(poi).y, s.poi(poi).z}, 0, 13, 300 + tries), s.crime.cases.clear(), P.settle();
      s.eco.reset(), s.weather.setDay(5 + tries);
      if (!enter(P, poi)) { check(false, "entra en el local"); continue; }
      const Run r = rob(P, gear, 40);
      ++tries, cash += r.cash, refused += r.refused, alarms += r.alarm, runners += r.runners, total += r.money;
      const bool shut = s.crime.cases.closed(poi, s.weather.day(), s.weather.hour());
      if (r.cash && !shut) check(false, "queda precintado");
      leave(P);
      int best = 0;
      bool seen = false;
      for (int i = 0; i < 30 * 45; ++i) {
        P.frame({}, DT, false);
        best = std::max(best, s.crime.wanted.stars()), seen |= s.crime.police.stats.units > 0;
        if (s.crime.busted) break;
      }
      stars += best >= 2, cars += seen, cases += s.crime.cases.open(s.hero) > 0;
      printf("       %-8s mano %d: %4d $ en %4.1f s%s%s, %d clientes huyen, %d estrellas%s\n", t, gear, r.money, r.time, r.refused ? ", se niega" : "", r.alarm ? ", alarma" : "", r.runners, best, s.crime.busted ? ", detenido" : "");
    }
  check(cash >= tries * 2 / 3, "la mayoria entrega la caja", "%.0f de %.0f, %.0f $", cash, tries, total);
  check(refused >= 1, "alguno se niega", "%.0f", refused);
  check(alarms >= tries / 3, "avisan a la policia desde dentro", "%.0f", alarms);
  check(stars == tries && cars >= tries - 1, "la policia acude siempre", "%.0f con estrellas, %.0f con patrullas", stars, cars);
  check(cases == tries || cases >= tries - 2, "queda expediente", "%.0f", cases);
}
static void aftermath(Partida& P) {
  puts("Consecuencias: precinto, memoria, reconocimiento, ropa y detencion");
  Session& s = P.s;
  int poi = -1;
  for (int i = 0; i < s.world->npoi && poi < 0; ++i) if (!strcmp(s.poiType(i), "cafe")) poi = i;
  s.start({s.poi(poi).x, s.poi(poi).y, s.poi(poi).z}, 0, 13, 500), s.crime.cases.clear(), P.settle();
  s.eco.reset(), s.weather.setDay(5);
  enter(P, poi);
  Run r = rob(P, G_PULSE, 40);
  leave(P);
  const int money = s.eco.money;
  for (int i = 0; i < 30 * 8; ++i) P.frame({}, DT, false);
  // Despista a la policia: lejos y sin que lo vean
  s.crime.wanted.clear(), s.crime.police.clear();
  check(r.cash && s.crime.cases.open(0) == 1, "atraco con expediente", "%.0f $", r.money);
  s.player.p = s.outside(s.poi(poi));
  P.frame({}, DT, false), s.findPrompt();
  check(s.prompt().what != Do::Door, "el local esta precintado");
  const Seen me = s.crime.appearance();
  Seen other = me;
  other.outfit = 3;
  check(s.crime.cases.match(me) > .6f && s.crime.cases.match(other) < .2f, "otra ropa despista", "%.2f contra %.2f", s.crime.cases.match(me), s.crime.cases.match(other));
  auto meet = [&](int outfit) {  // un agente a seis metros: cuanto tarda en reconocerlo
    s.crime.wanted.clear(), s.crime.police.clear();
    s.start(antes(2996, 231, 14220), 0, 12, 700 + outfit), s.weather.setDay(5), P.settle();
    s.eco.wearing = (uint8_t)outfit;
    s.crime.police.newOfficer(Role::Police, s.player.p + V3{0, 0, 6}, PI, -1);
    float t = 0;
    for (; t < 40 && !s.crime.wanted.stars(); t += DT) {
      for (Ped& p : s.crowd.ped) if (p.on && p.role == Role::Police && p.st != PedDo::Agent) p.st = PedDo::Idle, p.t = 5, p.p = s.player.p + V3{0, 0, 6}, p.yaw = PI;
      P.frame({}, DT, false);
    }
    return t;
  };
  const float a = meet(me.outfit), b = meet(3);
  check(a > 1.5f && a < 20, "un agente lo reconoce por la ropa", "en %.1f s", a);
  check(b >= 40 || b > a * 2.5f, "con otra ropa, no", "%.1f s", b);
  s.crime.wanted.clear(), s.crime.police.clear();
  // Al dia siguiente, abierto pero con rencor y mas caro
  check(!s.crime.cases.closed(poi, 6, 10) && s.crime.cases.closed(poi, 6, 8) && s.crime.cases.grudge(poi, 6) && !s.crime.cases.grudge(poi, 8) && s.crime.cases.markup(poi, 9) > 1 && s.crime.cases.till(poi, 6) < .5f, "reabre a la manana siguiente, con rencor y poca caja");
  // Investigadores en el lugar
  s.eco.wearing = 3;  // que no lo reconozcan a el
  s.start({s.poi(poi).x - 70, s.poi(poi).y, s.poi(poi).z}, 0, 16, 510), s.weather.setDay(5), P.settle();
  int posted = 0, writes = 0;
  for (int i = 0; i < 30 * 60; ++i) {
    s.cam.yaw = i * .02f;
    P.frame({}, DT, false);
    for (const Unit& u : s.crime.police.unit) posted |= u.st != Unit::St::Free && u.post >= 0;
    for (const Ped& p : s.crowd.ped) writes |= p.on && p.role == Role::Police && p.body.anim == Anim::Write;
  }
  check(posted && writes, "una pareja investiga en el lugar");
  // El tiempo lo enfria
  Cases c = s.crime.cases;
  int alive = 0;
  for (float h = 0; h < 200; h += 2) c.age(s.crime.clock() + h), alive += c.open(0) > 0;
  check(alive > 25 && c.open(0) == 0, "con los dias se olvida", "a las %.0f h", alive * 2);
  // Coche a su nombre: la multa llega sola
  Cases m;
  Seen car = me;
  car.inCar = car.owned = true, car.garage = 2;
  m.report(Crime::Carjack, 100, 100, -1, car, CLUE_CAR | CLUE_PLATE, 100, 1);
  int due = 0;
  for (float h = 100; h < 120; h += 1) due += m.age(h);
  check(due == kCrime[(int)Crime::Carjack].fine && !m.open(0), "si apuntan la matricula de su coche, le llega la multa", "%.0f $", due);
  (void)money;
}
static void fines(Partida& P) {
  puts("Multas");
  Session& s = P.s;
  int given = 0, freed = 0;
  for (int n = 0; n < 6; ++n) {
    s.start(antes(2996, 231, 14220), 0, 12, 800 + n), s.crime.cases.clear(), P.settle();
    s.eco.reset(), s.eco.money = 500;
    const int i = s.crime.police.newOfficer(Role::Police, s.player.p + V3{0, 0, 7}, PI, -1);
    s.crowd.ped[i].st = PedDo::Agent;
    s.crime.commit(Crime::Disorder, s.player.p);
    int t = 0;
    bool wrote = false;
    for (; t < 30 * 40 && s.crime.stats.tickets <= given; ++t) P.frame({}, DT, false), wrote |= s.crowd.ped[i].body.anim == Anim::Write;
    if (s.crime.stats.tickets <= given) { printf("       sin multa: estrellas %d, estado %d\n", s.crime.wanted.stars(), (int)s.crime.arrest); continue; }
    ++given;
    for (int k = 0; k < 120; ++k) P.frame({}, DT, false);
    freed += s.player.state == PState::Foot && !s.crime.wanted.stars() && s.eco.money < 500 && s.eco.fines > 0 && wrote;
  }
  check(given >= 5 && freed == given, "por poca cosa, multa y a otra cosa", "%.0f multas, %.0f libres", given, freed);
  s.start(antes(2996, 231, 14220), 0, 12, 900), P.settle();
  s.eco.reset(), s.eco.money = 50;
  s.eco.fine(200);
  check(s.eco.money == 0 && s.eco.debt == 150 && s.eco.fines == 200, "si no alcanza, queda deuda");
}
static void raid(Partida& P) {
  puts("Si se queda dentro, entran a por el");
  Session& s = P.s;
  int poi = -1;
  for (int i = 0; i < s.world->npoi && poi < 0; ++i) if (!strcmp(s.poiType(i), "bank")) poi = i;
  s.start({s.poi(poi).x, s.poi(poi).y, s.poi(poi).z}, 0, 13, 950), s.crime.cases.clear(), P.settle();
  s.eco.reset();
  enter(P, poi);
  const Run r = rob(P, G_PULSE, 40);
  if (s.crime.heist_.alarm < 0) s.crime.heist_.alarm = 0;   // que alguien haya avisado depende de quien atiende: aqui se da por hecho
  int cops = 0, t = 0;
  for (; t < 30 * 110 && !s.crime.busted; ++t) {
    P.frame({}, DT, false);
    cops = 0;
    for (int i = 0; i < s.nroom; ++i) cops += s.room[i].cop;
  }
  check(r.cash && cops == 2 && s.crime.busted, "dos agentes entran y lo detienen", "a los %.0f s, botin de %.0f $", t / 30.0, r.money);
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_robos CARPETA [parte]"), 1;
  static Partida P(v[1]);
  const int part = n > 2 ? atoi(v[2]) : -1;
  if (part < 0 || part == 0) loot(P);
  if (part < 0 || part == 1) heists(P);
  if (part < 0 || part == 2) aftermath(P);
  if (part < 0 || part == 3) fines(P), raid(P);
  puts(gFail ? "MAL" : "Robos: bien");
  return gFail != 0;
}
