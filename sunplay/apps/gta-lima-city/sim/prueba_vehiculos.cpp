// Subir y bajar: todos los tipos de vehiculo, la policia, un conductor al que le quitan el coche y los vecinos. Nadie puede
// aparecer, desaparecer ni saltar de sitio delante de la camara.
//   prueba_vehiculos CARPETA
#include "host.h"
#include <vector>
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-56s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
// Vigila a todo el que se ve a menos de 45 m
struct Watch {
  struct Was { bool on, seen; uint32_t id; V3 p; PedDo st; int16_t folk; } was[Crowd::kMax] = {};
  std::vector<V3> light = std::vector<V3>(Folk::kPeople, V3{-1e6f, 0, 0});   // los de la multitud, en la imagen anterior: quien cambia de nivel en el sitio no aparece ni desaparece
  bool first = true;
  V3 car[Vehicles::kMax];
  float door[Vehicles::kMax][4] = {}, slam = 0;  // sin contar las que ceden de golpe cuando sacan a alguien a la fuerza (hvde/npc_bridge)
  int ceden = 0;                                 // lo mas que se mueve una puerta entre dos imagenes
  int born = 0, gone = 0, jump = 0, out = 0, in = 0, doors = 0;
  bool verbose = getenv("VER") != nullptr;
  void look(Session& s, float dt) {
    const Camera cam = s.cam.camera();
    std::vector<V3> now(Folk::kPeople, V3{-1e6f, 0, 0});
    if (s.multitud.g) for (int i = 0; i < Multitud::kMax; ++i) if (const auto& q = s.multitud.g[i]; q.folk >= 0) now[(size_t)q.folk] = q.p;
    for (int i = 0; i < Crowd::kMax; ++i) {
      const Ped& p = s.crowd.ped[i];
      Was& w = was[i];
      const bool on = p.on && p.st != PedDo::Aboard, seen = on && flat(p.p, cam.eye) < 45 && s.r->gfx->visible(p.p + V3{0, 1, 0}, .4f) && s.col.ray(cam.eye, p.p + V3{0, 1.4f, 0}) > .96f;
      const bool same = w.on && on && w.id == p.id;
      auto door = [&](V3 q) {  // un local o un autobus
        for (int k = 0; k < s.world->npoi; ++k) if (flat({s.poi(k).x, 0, s.poi(k).z}, q) < 2.6f) return true;
        for (int k = 0; k < Vehicles::kMax; ++k) if (s.cars[k].mode != CarMode::None && s.cars[k].kind == CarKind::Bus && flat(s.cars[k].p, q) < 8) return true;
        return false;
      };
      if (seen && p.st == PedDo::Alight && !(same && w.seen && w.st == PedDo::Alight)) ++out;
      if (!same && seen && !first) {  // alguien nuevo a la vista
        bool thrown = false;                     // de una moto o de un coche, en un choque
        for (int k = 0; k < Vehicles::kMax && p.st == PedDo::Down; ++k) thrown |= s.cars[k].mode != CarMode::None && flat(s.cars[k].p, p.p) < 9;
        if (p.st == PedDo::Alight || (p.st == PedDo::Down && (p.role != Role::Civil || thrown)) || (p.folk >= 0 && flat(light[(size_t)p.folk], p.p) < 1)) {}
        else if (door(p.p)) ++doors;
        else if (!s.moving()) { ++born; if (verbose) printf("   aparece %d estado %d rol %d a %.0f m\n", i, (int)p.st, (int)p.role, flat(p.p, cam.eye)); }
      }
      if (!same && w.on && w.seen) {
        if (w.st == PedDo::Board) ++in;
        else if (w.folk >= 0 && flat(now[(size_t)w.folk], w.p) < 1) {}
        else if (door(w.p)) ++doors;
        else if (!s.moving()) { ++gone; if (verbose) printf("   desaparece %d estado %d\n", i, (int)w.st); }
      }
      bool empujon = false;                      // al que esquiva un carro en marcha lo aparta el parachoques: hasta 70 cm no es un salto
      for (int k = 0; k < Vehicles::kMax && p.st == PedDo::Dodge; ++k) empujon |= s.cars[k].mode != CarMode::None && s.cars[k].speed() > 3 && flat(s.cars[k].p, p.p) < 3.4f;
      if (same && seen && w.seen && p.st != PedDo::Down && flat(p.p, w.p) > (empujon ? .70f : .35f + 8 * dt)) { ++jump; if (verbose) printf("   salta %d estado %d -> %d: %.2f m\n", i, (int)w.st, (int)p.st, flat(p.p, w.p)); }
      w = {on, seen, p.id, p.p, p.st, p.folk};
    }
    for (int k = 0; k < Vehicles::kMax; ++k)
      for (int d = 0; d < 4; ++d) {
        const Vehicle& c = s.cars[k];
        const float o = c.mode == CarMode::None ? 0 : c.door[d];
        if (!first && c.mode != CarMode::None && flat(c.p, cam.eye) < 34 && flat(c.p, car[k]) < 4) { if (o >= 1 && door[k][d] <= 0) ++ceden; else slam = fmaxf(slam, fabsf(o - door[k][d])); }
        door[k][d] = o;
        if (d == 3) car[k] = c.p;                // en el hueco de un carro que se va puede nacer otro, con sus puertas
      }
    light = now, first = false;
  }
};
static const char* const kName[] = {"turismo", "compacto", "todoterreno", "camioneta", "taxi", "deportivo", "patrulla", "furgoneta", "ambulancia", "autobus", "camion", "moto"};
static void rides(Partida& P) {
  puts("El protagonista sube y baja de cada clase de vehiculo, desde los dos lados");
  Session& s = P.s;
  s.people01 = 0, s.traffic01 = 0;
  for (int k = 0; k < (int)CarKind::Count; ++k)
    for (int side = 0; side < 2; ++side) {
      s.start(antes(2996, 231, 14220), 0, 12, 3 + (getenv("SEMILLA") ? (uint32_t)atoi(getenv("SEMILLA")) * 16 : 0)), P.settle();
      const int c = s.cars.spawn((CarKind)k, 2, s.player.p + V3{4.6f, 0, 1.0f}, .4f, CarMode::Loose);
      s.cars[c].brake = 1, s.cars[c].used = true;
      const CarDims& D = Vehicles::dims(s.cars[c].kind);
      const float x = (side ? -1.f : 1.f) * (D.width * .5f + 1.1f);
      s.player.p = s.cars[c].p + s.cars[c].side() * x + s.cars[c].fwd() * (k == 9 ? 4.2f : k == 10 ? 2.6f : 0.f), s.player.p.y = s.cars[c].p.y;
      for (int i = 0; i < 10; ++i) P.frame({}, 1 / 30.f, false);
      const bool in = s.player.tryEnter();
      float most = 0, open = 0, sink = 0;
      int t = 0;
      V3 last = s.player.p;
      auto run = [&](PState st) {
        for (t = 0; s.player.state == st && t < 260; ++t) {
          P.frame({}, 1 / 30.f, false);
          if (s.player.state != st) break;
          if (t || k != 9) most = fmaxf(most, flat(s.player.p, last));  // dentro del autobus no se ve
          last = s.player.p;
          for (float d : s.cars[c].door) open = fmaxf(open, d);
          const Pose q = solvePose(s.player.body.cur);
          if (st == PState::Exit || s.player.step_ >= 2) for (int h = 0; h < 2; ++h) sink = fmaxf(sink, -q.bone[h ? B_FOOT_R : B_FOOT_L].point({h ? -.1f : .1f, 0, 0}).y);
        }
      };
      run(PState::Enter);
      const float tin = t / 30.f;
      const bool drove = s.player.driving();
      const float mIn = most;
      for (int i = 0; i < 35; ++i) P.frame({}, 1 / 30.f, false);
      bool shut = true;
      for (float d : s.cars[c].door) shut &= d < .02f;
      const bool out = s.player.tryExit();
      last = s.player.p = s.cars.seat(c), most = 0;
      run(PState::Exit);
      const float tout = t / 30.f;
      char n[80];
      snprintf(n, sizeof n, "%s, por la %s", kName[k], side ? "derecha" : "izquierda");
      check(in && drove && out && s.player.state == PState::Foot && shut && (open > .95f || k == 11) && mIn < .30f && most < .40f && tin < 6 && tout < 2.3f && sink < .20f, n, "sube %.1f s, baja %.1f s, paso mas largo %.2f m", tin, tout, fmaxf(mIn, most));
      if (sink >= .20f || !shut || (open < .95f && k != 11)) printf("       pie %.2f m bajo el suelo, puerta %.2f, cerrada %d\n", sink, open, shut);
    }
  s.people01 = 1, s.traffic01 = 1;
}
static void police(Partida& P) {
  puts("La policia llega, baja, busca y vuelve a su coche");
  Session& s = P.s;
  s.reach = 300;
  Watch w;
  int most = 0, boarded = 0;
  w.verbose = getenv("VER") != nullptr;
  for (uint32_t vez = 0; vez < 5; ++vez) {       // cinco persecuciones: lo que tarda cada patrulla depende del trafico que encuentre
  static const V3 At[5] = {antes(2996, 231, 14220), antes(4423, 271, 12390), antes(3159, 246, 12913), antes(5019, 304, 11384), antes(3105, 215, 16650)};   // junto a la playa, en el centro y en barrios
  s.start(At[vez], 0, 12, 3 + vez + (getenv("SEMILLA") ? (uint32_t)atoi(getenv("SEMILLA")) * 16 : 0)), P.settle();
  for (int i = 0; i < 240; ++i) P.frame({}, 1 / 30.f);
  for (auto& q : w.was) q = {};
  w.first = true, w.look(s, 1 / 30.f);
  s.crime.wanted.set(3, s.player.p);
  for (int i = 0; i < 30 * 100; ++i) {
    s.player.health = 100;
    if (i < 1500 && s.crime.wanted.stars() < 3) s.crime.wanted.set(3, s.player.p);
    if (i == 1500) s.crime.wanted.clear();
    Input in;
    if (i < 1500) {  // da vueltas corriendo para que no lo atrapen enseguida
      in.held |= 1u << A_BACK | (i % 200 < 120 ? 1u << A_RUN : 0);
      float bd = 200;  // la camara mira a la patrulla mas cercana mientras se aleja de ella
      for (int k = 0; k < Vehicles::kMax; ++k)
        if (const Vehicle& c = s.cars[k]; c.mode != CarMode::None && c.police && flat(c.p, s.player.p) < bd) bd = flat(c.p, s.player.p), s.cam.yaw = atan2f(c.p.x - s.player.p.x, c.p.z - s.player.p.z);
    }
    s.crime.grab = 0;
    if (s.player.state == PState::Down || s.player.state == PState::Held) s.crime.arrest = CrimeSystem::Arrest::None, s.player.state = PState::Foot;
    P.frame(in, 1 / 30.f);
    w.look(s, 1 / 30.f);
    most = std::max(most, s.crime.police.stats.officers);
    if (w.verbose && i % 90 == 0) {
      printf("   t %d estrellas %d jugador %.0f %.0f;", i / 30, s.crime.wanted.stars(), s.player.p.x, s.player.p.z);
      for (auto& u : s.crime.police.unit) if (u.st != Unit::St::Free) printf(" [%d a %.0f m, %.0f m/s, quedan %d; coche %d modo %d parado %.0f carril %d s %.0f, fuera %d fase %d]", (int)u.st, flat(s.cars[u.car].p, s.player.p), s.cars[u.car].speed(), u.seats, u.car, (int)s.cars[u.car].mode, s.traffic.driver(u.car).blocked, s.traffic.driver(u.car).lane, s.traffic.driver(u.car).s, s.crime.police.nOut_, (int)s.crime.wanted.phase);
      puts("");
    }
  }
  boarded += s.crime.police.stats.boarded;
  if (w.verbose) printf("   persecucion %u: van %d a la vista\n", vez, w.out);
  }
  check(w.out >= 3 && most >= 2, "bajan de sus coches a la vista", "%.0f a la vista, hasta %.0f agentes a pie", w.out, most);
  check(boarded >= 1, "vuelven a subir", "%.0f, %.0f a la vista", boarded, w.in);
  check(w.born == 0 && w.gone == 0, "nadie aparece ni desaparece", "%.0f y %.0f (por puertas de locales, %.0f)", w.born, w.gone, w.doors);
  check(w.jump <= 1, "nadie salta de sitio", "%.0f", w.jump);
  check(w.slam < .3f, "las puertas se mueven sin saltos", "%.2f por imagen", w.slam);
}
static void jacks(Partida& P) {
  puts("Quitar un coche ocupado: el conductor sale por su puerta");
  Session& s = P.s;
  int done = 0, tries = 0, seen = 0;
  float slam = 0;
  Watch w;
  for (int seed = 0; seed < 10; ++seed) {
    s.start(antes(2996, 231, 14220), 0, 12, 40 + seed), P.settle();
    int c = -1;
    for (int i = 0; i < 1500 && c < 0; ++i) {
      P.frame({}, 1 / 30.f, false);
      for (int k = 0; k < Vehicles::kMax; ++k)
        if (s.cars[k].mode == CarMode::Rail && s.cars[k].driver && !s.cars[k].police && s.cars[k].kind != CarKind::Bus && s.cars[k].kind != CarKind::Moto && flat(s.cars[k].p, s.player.p) < 60) c = k;
    }
    if (c < 0) continue;
    s.traffic.driver(c).pause = 60;
    for (int i = 0; i < 90; ++i) P.frame({}, 1 / 30.f, false);
    s.player.p = s.cars.door(c) + s.cars[c].side() * 1.0f;
    s.cam.reset(s.player.target()), s.cam.yaw = s.cars[c].yaw - .6f;
    for (int i = 0; i < 6; ++i) P.frame({}, 1 / 30.f);
    w = Watch{}, w.look(s, 1 / 30.f);
    if (!s.crime.startJack(c)) continue;
    ++tries;
    bool alight = false;
    for (int i = 0; i < 400 && !s.player.driving(); ++i) {
      P.frame({}, 1 / 30.f), w.look(s, 1 / 30.f);
      for (const Ped& p : s.crowd.ped) alight |= p.on && p.st == PedDo::Alight && p.ride == c;
      if (s.player.state == PState::Foot && i > 30) break;
    }
    seen += alight, done += s.player.driving();
    slam = fmaxf(slam, w.slam);
    if (w.born + w.gone + w.jump) w.verbose = true, printf("   semilla %d: aparecen %d, desaparecen %d, saltan %d\n", seed, w.born, w.gone, w.jump), ++gFail;
  }
  check(tries >= 6 && done >= tries / 2 && seen >= done, "robos con conductor", "%.0f intentos, %.0f coches, %.0f conductores vistos salir", tries, done, seen);
  check(slam < .3f, "las puertas se mueven sin saltos", "%.2f por imagen", slam);
}
static void street(Partida& P) {
  puts("Tres minutos en una calle del centro");
  Session& s = P.s;
  s.start(antes(4423, 271, 12390), 0, 13, 11), P.settle();
  Watch w;
  for (int i = 0; i < 30 * 180; ++i) {
    Input in;
    if ((i / 300) % 3 == 0) in.held |= 1u << A_FORWARD;
    if (i % 150 == 0) s.cam.yaw += .8f;
    P.frame(in, 1 / 30.f);
    if (i > 90) w.look(s, 1 / 30.f);
  }
  check(w.born <= 1 && w.gone <= 1, "nadie aparece ni desaparece", "%.0f y %.0f (por puertas, %.0f)", w.born, w.gone, w.doors);
  check(w.jump <= 2, "nadie salta de sitio", "%.0f", w.jump);
  check(s.crowd.stats.dropped + s.crowd.stats.drivenOff > 0, "hay quien baja de un coche o coge el suyo", "dejados en la acera %.0f, se van en su coche %.0f", s.crowd.stats.dropped, s.crowd.stats.drivenOff);
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_vehiculos CARPETA [parte]"), 1;
  static Partida P(v[1]);
  const int part = n > 2 ? atoi(v[2]) : -1;
  if (part < 0 || part == 0 || part == 9) rides(P);
  if (part < 0 || part == 1 || part == 9) police(P);
  if (part < 0 || part == 2) jacks(P);
  if (part < 0 || part == 3) street(P);
  puts(gFail ? "MAL" : "Vehiculos: bien");
  return gFail != 0;
}
