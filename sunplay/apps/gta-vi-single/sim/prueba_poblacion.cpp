// La poblacion entera: 3.500 vehiculos con su conductor y 6.000 vecinos con familia, amigos y horario. Primero el padron, dato a dato; luego
// la ciudad en marcha, cambiando de barrio, de hora y de dia, sin que nadie se duplique, se pierda ni conduzca un coche que no es suyo.
//   prueba_poblacion RAIZ [SEGUNDOS POR SITIO] [parte: 0 todo, 1 datos, 2 en marcha] [CAPTURAS]
// Delante: SITIO=0..7 solo ese barrio; TODOS=1 compara las 3.500 formas y no una de cada cinco. Para la suma, 100 segundos por sitio.
#include <algorithm>
#include <map>
#include <set>
#include "host.h"
#include "game/gameplay/missions.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-72s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
static const char* const kCarZone[10] = {"Downtown", "Residencial", "Suburbio", "Financiero", "Autopistas", "Vice Beach", "Industrial", "Aeropuerto", "Bosque y sierra", "Rurales"};
static const char* const kFolkZone[10] = {"Downtown", "Residencial", "Financiero", "Vice Beach", "Suburbio", "Industrial", "Aeropuerto", "Parques", "Bosque y sierra", "Rurales"};

static void vehicles(Partida& P) {
  puts("Vehiculos");
  Session& s = P.s;
  const Fleet& F = s.cars.fleet;
  const WorldData& w = *s.world;
  std::map<int, int> models, drivers, zone;
  std::set<uint32_t> plates;
  std::map<int, int> kinds;
  int base[3] = {}, backlink = 0;
  for (int i = 0; i < Fleet::kCars; ++i) {
    ++models[w.fleet[i].model], ++drivers[F.driver(i)], plates.insert(F.plate(i)), ++zone[w.fleet[i].zone], ++base[w.fleet[i].moving % 3], ++kinds[(int)F.kind(i).k];
    backlink += s.crowd.folk.car(F.driver(i)) == i;
  }
  int most = 0, twice = 0;
  for (auto& [m, n] : models) most = std::max(most, n), twice += n > 1;
  check(w.nfleet == 3500, "hay 3.500 vehiculos", "%.0f", w.nfleet);
  check(twice <= 3 && most <= 2, "como mucho 3 modelos repetidos", "%.0f modelos distintos, %.0f repetidos", (double)models.size(), twice);
  check(plates.size() == 3500, "ninguna matricula se repite");
  check(drivers.size() == 3500 && backlink == 3500, "cada uno tiene un conductor, que no lleva otro", "%.0f conductores, %.0f enlaces en los dos sentidos", (double)drivers.size(), backlink);
  // La historia ocurre donde siempre y con los coches de siempre: nadie nuevo aparca junto a un sitio de mision
  std::vector<V3> story;
  auto site = [&](const char* n) {
    float x, z;
    if (!n) return;
    if (n[0] == '@') { if (sscanf(n + 1, "%f,%f", &x, &z) == 2) story.push_back({x, 0, z}); return; }
    if (n[0] == '#') { for (int k = 0; k < w.nplace; ++k) if (!strcmp(w.str(w.place[k].name), n + 1)) story.push_back({w.place[k].x, 0, w.place[k].z}); return; }
    if (const int k = w.poiNamed(n); k >= 0) story.push_back({w.poi[k].x, 0, w.poi[k].z});
  };
  for (int m = 0; m < kMissions; ++m) {
    site(kMission[m].start);
    for (const Step* q = kMission[m].step; q->op != Op::End; ++q) site(q->a);
  }
  float closest = 1e9f;
  for (int i = 1000; i < Fleet::kCars; ++i) if (!w.fleet[i].moving) for (V3 q : story) closest = fminf(closest, flat(q, {w.spot[w.fleet[i].at].x, 0, w.spot[w.fleet[i].at].z}));
  check(story.size() > 40 && closest > 60, "ningun coche nuevo tiene su plaza junto a un sitio de la historia", "el mas cercano, a %.0f m de %.0f sitios", closest, (double)story.size());
  printf("       plaza en la calle %d, trabajan en la calle %d, en garaje %d\n       ", base[0], base[1], base[2]);
  for (int z = 0; z < 10; ++z) printf("%s %d%s", kCarZone[z], zone[z], z < 9 ? ", " : "\n");
  static const char* const K[] = {"turismos", "compactos", "todoterrenos", "camionetas", "taxis", "deportivos", "patrullas", "furgonetas", "ambulancias", "autobuses", "camiones", "motos"};
  printf("       ");
  for (int k = 0; k < 12; ++k) printf("%d %s%s", kinds[k], K[k], k < 11 ? ", " : "\n");
  const double centro = zone[0] / 1.27, sub = zone[2] / 1.24;
  check(centro > 2 * sub && zone[3] / .59 > 2 * sub, "el centro y el financiero, mas del doble de densos que el suburbio", "%.0f y %.0f por km2, contra %.0f", centro, zone[3] / .59, sub);
  // Las formas: silueta de cada malla, por delante, de lado y desde arriba. Dos modelos iguales darian cero
  constexpr int kSil = 210;                        // a lo largo: alto, bajo y ancho de cada tramo; a lo ancho: alto
  std::vector<std::array<float, kSil>> sil(kModels);
  ObjSet tres;
  int unread = 0, step = getenv("TODOS") ? 1 : 5;
  std::vector<int> id;
  for (int m = 0; m < kModels; m += step) {
    const vi::CarPiece* p = nullptr;
    for (int i = 0; i < 40 && !(p = s.stream.piece(m, 1)); ++i) s.stream.step(), s.stream.update(s.player.p, {}, {0, 0, 1}, *P.r.gfx, 0);
    if (!p) { ++unread; continue; }
    auto& q = sil[(size_t)m];
    q.fill(0);
    for (int z = 90; z < 150; ++z) q[(size_t)z] = 3;
    const Mesh& M = p->mesh[0];
    for (uint32_t c = 0; c < M.ncl; ++c)
      for (int t = 0; t < M.cl[c].nt * 3; t += 3) {
        V3 v[3];
        for (int j = 0; j < 3; ++j) { const PVtx& x = M.v[M.cl[c].vofs + M.idx[M.cl[c].iofs + (uint32_t)(t + j)]]; v[j] = {(float)x.x * M.scale, (float)x.y * M.scale, (float)x.z * M.scale}; }
        for (int a = 0; a <= 6; ++a) for (int b = 0; a + b <= 6; ++b) {
          const V3 r = v[0] * ((float)a / 6) + v[1] * ((float)b / 6) + v[2] * ((float)(6 - a - b) / 6);
          const int z = std::clamp((int)((r.z + 6.4f) / 12.8f * 60), 0, 59), x = std::clamp((int)((r.x + 1.5f) / 3 * 30), 0, 29);
          q[(size_t)z] = fmaxf(q[(size_t)z], r.y), q[(size_t)(60 + x)] = fmaxf(q[(size_t)(60 + x)], r.y);
          q[(size_t)(90 + z)] = fminf(q[(size_t)(90 + z)], r.y), q[(size_t)(150 + z)] = fmaxf(q[(size_t)(150 + z)], fabsf(r.x));
        }
      }
    id.push_back(m);
  }
  float least = 1e9f, sum = 0;
  int la = 0, lb = 0, close = 0;
  for (size_t a = 0; a < id.size(); ++a) {
    float near = 1e9f;
    for (size_t b = 0; b < id.size(); ++b) {
      if (a == b || catalogue.kind(id[a]).k != catalogue.kind(id[b]).k) continue;
      float d = 0;
      int full = 0;                                // solo cuentan los tramos que ocupa alguno de los dos: una moto es corta
      const auto &A = sil[(size_t)id[a]], &B = sil[(size_t)id[b]];
      for (int k = 0; k < kSil; ++k) if (const float x = A[(size_t)k], y = B[(size_t)k], none = k >= 90 && k < 150 ? 3.f : 0.f; x != none || y != none) d += fminf(fabsf(x - y), .5f), ++full;
      d = d / (float)std::max(full, 1) * 100;
      if (d < near) near = d;
      if (d < least) least = d, la = id[a], lb = id[b];
    }
    sum += near, close += near < .5f;
    if (getenv("TODOS") && near < .8f) printf("       %4d %-22s se parece a otro: %.2f cm\n", id[a], catalogue.name(catalogue.kind(id[a])), near);
  }
  check(!unread, "todas las mallas se leen y se descomprimen", "%.0f probadas", (double)id.size());
  check(least > 0 && close == 0, "ninguna silueta coincide con otra de su clase", "la pareja mas parecida (%.0f y %.0f) difiere %.2f cm de media en todo el contorno", la, lb, least);
  printf("       diferencia media con el mas parecido: %.1f cm\n", sum / (float)id.size());
}

static void people(Partida& P) {
  puts("Vecinos");
  Session& s = P.s;
  const Folk& K = s.crowd.folk;
  const WorldData& w = *s.world;
  std::set<std::string> names;
  std::set<std::string> looks;
  std::set<uint32_t> seeds;
  std::map<int, int> zone, job, role, kinds, bonds;
  int minor = 0, noCar = 0;
  char b[56];
  for (int i = 0; i < Folk::kPeople; ++i) {
    const Look l = K.look(i);
    names.insert((K.female(i) ? "F " : "M ") + std::string(K.name(i, b)));
    snprintf(b, sizeof b, "%d %d %d %d %d %d", l.body, l.top, l.bottom, l.hair, l.skin, l.shoe), looks.insert(b), seeds.insert(w.folk[i].seed);
    ++zone[w.folk[i].zone], ++job[(int)K.job(i)], ++role[w.social[i].role], minor += K.age(i) < 18, noCar += K.car(i) < 0;
  }
  check(w.nfolk == 6000, "hay 6.000 vecinos", "%.0f", w.nfolk);
  check(names.size() == 6000 && seeds.size() == 6000, "cada uno con su nombre y su semilla de aspecto, voz y caracter", "%.0f nombres distintos", (double)names.size());
  check(looks.size() >= 5990, "cuerpo, ropa, pelo, piel y calzado", "%.0f combinaciones distintas", (double)looks.size());
  check(!minor, "todos son mayores de edad");
  printf("       ");
  for (int z = 0; z < 10; ++z) printf("%s %d%s", kFolkZone[z], zone[z], z < 9 ? ", " : "\n");
  puts("Relaciones");
  int members = 0, wrong = 0, alone = 0, cross = 0, friends = 0, badFamily = 0, surname = 0, kids = 0, sameHome = 0, families = 0, ageBad = 0;
  std::set<std::pair<int, int>> pairs;
  for (int g = 0; g < w.ngroup; ++g) {
    const WGroup& q = K.G(g);
    ++kinds[q.kind], members += q.n;
    for (int a = 0; a < q.n; ++a) {
      const int i = K.member(g, a);
      bool in = false;
      for (int k = 0; k < K.groups(i); ++k) in |= K.group(i, k) == g;
      wrong += !in;
      for (int c = a + 1; c < q.n; ++c) {
        const int j = K.member(g, c);
        const Bond x = K.relation(i, j), y = K.relation(j, i);
        static const Bond Back[(int)Bond::Count] = {Bond::None, Bond::Partner, Bond::Child, Bond::Parent, Bond::Sibling, Bond::Grandchild, Bond::Grandparent, Bond::Relative, Bond::Flatmate, Bond::Friend, Bond::Coworker, Bond::Classmate, Bond::Neighbour, Bond::Regular};
        wrong += x == Bond::None || y != Back[(int)x];
        if (pairs.insert({std::min(i, j), std::max(i, j)}).second) ++bonds[(int)x];
        if ((GroupKind)q.kind == GroupKind::Friends) ++friends, cross += w.folk[i].zone != w.folk[j].zone;
        if ((GroupKind)q.kind == GroupKind::Family) {
          sameHome += w.folk[i].home != w.folk[j].home || w.social[i].flat != w.social[j].flat || w.social[i].house != g;
          if (x == Bond::Child) ++kids, surname += w.folk[i].last % 80 == w.folk[j].last % 80 || w.folk[i].last % 80 == w.social[j].last2 % 80, ageBad += K.age(i) - K.age(j) < 16;
          if (x == Bond::Parent) ++kids, surname += w.folk[j].last % 80 == w.folk[i].last % 80 || w.folk[j].last % 80 == w.social[i].last2 % 80, ageBad += K.age(j) - K.age(i) < 16;
        }
      }
    }
    if ((GroupKind)q.kind == GroupKind::Family && q.n > 1) ++families;
  }
  for (int i = 0; i < Folk::kPeople; ++i) {
    bool any = false;
    for (int k = 0; k < K.groups(i); ++k) any |= K.G(K.group(i, k)).n > 1;
    alone += !any, badFamily += !K.groups(i) || (GroupKind)K.G(K.group(i, 0)).kind != GroupKind::Family;
  }
  check(!wrong, "cada relacion vale igual en los dos sentidos (padre e hija, pareja, amigo...)", "%.0f grupos, %.0f pertenencias, %.0f parejas de conocidos", w.ngroup, members, (double)pairs.size());
  check(!badFamily && !sameHome, "cada familia comparte edificio y vivienda", "%.0f familias de dos o mas, %.0f casas", families, kinds[0]);
  check(!ageBad && surname == kids, "los hijos llevan el apellido de sus padres y la edad cuadra", "%.0f de %.0f", surname, kids);
  check(!alone, "nadie esta sin familia, amigos ni companeros");
  check(cross > friends / 6, "hay amistades entre barrios", "%.0f %% de las parejas de amigos", 100. * cross / friends);
  static const char* const G[] = {"casas", "parentelas", "grupos de amigos", "equipos de trabajo", "grupos de estudio", "de escalera o manzana", "de parroquianos"};
  printf("       ");
  for (int k = 0; k < 7; ++k) printf("%d %s%s", kinds[k], G[k], k < 6 ? ", " : "\n");
  printf("       ");
  for (int k = 1; k < (int)Bond::Count; ++k) printf("%s %d%s", Folk::bondName((Bond)k), bonds[k], k < (int)Bond::Count - 1 ? ", " : "\n");
  puts("Agenda de un dia");
  static const char* const D[] = {"duermen", "en casa", "de camino", "trabajan", "comen", "pasean", "de ocio", "han quedado"};
  std::set<uint64_t> days;
  int changes = 0;
  std::vector<uint64_t> sig(Folk::kPeople, 1469598103934665603ull);
  std::vector<int> last(Folk::kPeople, -1);
  for (int h = 0; h < 144; ++h) {                  // cada diez minutos
    int n[8] = {}, want = 0;
    uint16_t c;
    for (int i = 0; i < Folk::kPeople; ++i) {
      const int d = (int)K.doing(i, (float)h / 6, 3, &c);
      ++n[d], changes += last[(size_t)i] >= 0 && last[(size_t)i] != d, last[(size_t)i] = d;
      sig[(size_t)i] = (sig[(size_t)i] ^ (uint64_t)(d * 131071 + c)) * 1099511628211ull;
    }
    if (h % 18) continue;
    s.crowd.folk.plan((float)h / 6, 3);
    for (int i = 0; i < Fleet::kCars; ++i) want += K.vida[s.cars.fleet.driver(i)].quiere;
    { printf("       a las %2d: ", h / 6); for (int k = 0; k < 8; ++k) printf("%d %s, ", n[k], D[k]); printf("%d con el coche\n", want); }
  }
  for (uint64_t v : sig) days.insert(v);
  check(days.size() > 5400, "casi nadie tiene el mismo dia que otro", "%.0f dias distintos entre 6.000", (double)days.size());
  check(changes > 6000 * 4, "cambian de actividad con la hora", "%.1f veces al dia de media", changes / 6000.);
}

struct Suma { int visits = 0, cars = 0, drivers = 0, seen = 0, ghosts = 0, own = 0, pass = 0, groups = 0, walkers = 0, related = 0; } T;
// Todo lo que nunca debe pasar, mirando el parque y el padron enteros
static bool sane(Session& s, bool say) {
  int bad = 0;
  auto no = [&](const char* f, int a, int b = 0) { if (say && bad < 5) printf("       "), printf(f, a, b), puts(""); ++bad; };
  const Fleet& F = s.cars.fleet;
  const Folk& K = s.crowd.folk;
  std::map<int, int> at;                           // vecino -> en cuantos sitios esta
  for (int i = 0; i < Fleet::kCars; ++i) {
    if (F.car[i].st == Fleet::St::Light) ++at[F.driver(i)];
    if (F.car[i].st == Fleet::St::Active && (F.car[i].slot < 0 || s.cars[F.car[i].slot].fleet != i)) no("el vehiculo %d dice tener cuerpo y no lo tiene", i);
  }
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = s.cars[i];
    if (c.mode == CarMode::None) continue;
    if (c.fleet >= 0 && (F.car[c.fleet].st != Fleet::St::Active || F.car[c.fleet].slot != i)) no("el cuerpo %d y la ficha %d no coinciden", i, c.fleet);
    const bool wander = s.traffic.driver(i).on && c.mode == CarMode::Rail;
    if (wander && !c.driver) no("el coche %d circula sin nadie (parque %d)", i, c.fleet);
    if (wander && !c.police && !c.mission && c.fleet >= 0 && c.who != F.driver(c.fleet)) no("el coche %d no lo lleva su dueno sino %d", i, c.who);
    if (wander) ++T.cars, T.drivers += c.driver != 0, T.own += c.fleet >= 0 && c.who == F.driver(c.fleet), T.pass += c.con >= 0;
    if (c.driver && c.who >= 0) ++at[c.who];
    if (c.con >= 0 && c.mate) ++at[c.con];
  }
  for (int i = 0; i < Crowd::kMax; ++i) {
    const Ped& p = s.crowd.ped[i];
    if (!p.on || p.folk < 0) continue;
    if (!p.riding()) ++at[p.folk];
    if (K.memo[p.folk].slot != i || !K.vida[p.folk].cuerpo) no("el vecino %d y el cuerpo %d no coinciden", p.folk, i);
    ++T.walkers;
    if (p.party) {
      ++T.groups;
      if (p.lead >= 0 && s.crowd.ped[p.lead].on && s.crowd.ped[p.lead].party == p.party && s.crowd.ped[p.lead].folk >= 0) T.related += K.relation(p.folk, s.crowd.ped[p.lead].folk) != Bond::None, ++T.seen;
    }
  }
  int slots = 0, bodies = 0;
  for (int i = 0; i < Folk::kPeople; ++i) slots += K.memo[i].slot >= 0, bodies += K.vida[i].cuerpo != 0;
  const Multitud& M = s.multitud;                  // y los que van en la multitud: figura, pero persona del padron como los demas
  for (int i = 0; i < Multitud::kMax; ++i) {
    const auto& q = M.g[i];
    if (q.folk < 0) continue;
    ++slots, ++at[q.folk], ++T.walkers;
    if (K.vida[q.folk].cuerpo != 2) no("el vecino %d va en la multitud y su ficha dice %d", q.folk, K.vida[q.folk].cuerpo);
    if (q.lead >= 0 || q.n > 1) ++T.groups;
    if (getenv("VER") && q.lead >= 0 && M.g[q.lead].folk >= 0 && K.relation(q.folk, M.g[q.lead].folk) == Bond::None) printf("       %d va con %d (al reves: %s); estado %d y %d, puesto %d de %d\n", q.folk, M.g[q.lead].folk, Folk::bondName(K.relation(M.g[q.lead].folk, q.folk)), (int)q.st, (int)M.g[q.lead].st, q.rank, M.g[q.lead].n);
    if (q.lead >= 0 && M.g[q.lead].folk >= 0) T.related += K.relation(q.folk, M.g[q.lead].folk) != Bond::None, ++T.seen;
  }
  for (int i = 0; i < Caravana::kMax; ++i) if (const auto& q = s.caravana.v[i]; q.id >= 0 && (F.car[q.id].st != Fleet::St::Light || !F.car[q.id].guia)) no("el coche %d va en la caravana y su ficha dice %d", q.id, (int)F.car[q.id].st);
  if (slots != bodies) no("%d fichas con cuerpo y %d marcas", slots, bodies);
  for (auto& [who, n] : at) if (n > 1) no("el vecino %d esta en %d sitios a la vez", who, n), ++T.ghosts;
  if (say) for (auto& [who, n] : at) if (n > 1) {
    const Vida& v = K.vida[who];
    printf("         agenda %d, ocupado %d, cuerpo %d (%d), coche %d en estado %d\n", v.doing, v.busy, v.cuerpo, K.memo[who].slot, K.car(who), K.car(who) < 0 ? -1 : (int)F.car[K.car(who)].st);
    for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = s.cars[i]; c.mode != CarMode::None && (c.who == who || c.con == who)) printf("         hueco %d: parque %d, conductor %d (%d), acompanante %d (%d), modo %d\n", i, c.fleet, c.who, c.driver, c.con, c.mate, (int)c.mode);
  }
  return !bad;
}
static void running(Partida& P, int secs, const char* out) {
  puts("La ciudad en marcha");
  Session& s = P.s;
  struct Place { const char* name; V3 p; float hour; } L[] = {{"centro, 9 h", {2324, 30, 1560}, 9}, {"financiero, 14 h", {2700, 30, 2960}, 13.3f}, {"playa, 11 h", {3340, 20, 1500}, 11}, {"residencial, 18 h", {2280, 30, 2030}, 18}, {"suburbio, 10 h", {1700, 30, 2350}, 10}, {"industrial, 13 h", {2700, 20, 3200}, 13}, {"sierra, 15 h", {1010, 300, 720}, 15}, {"centro, 3 h", {2324, 30, 1560}, 3}};
  s.traffic.limit = 29, s.crowd.limit = 26;
  size_t mem = 0;
  bool clean = true, sum = true;
  double traf[8] = {}, folk[8] = {};
  int k = 0, most = 0;
  std::map<int, Look> face;
  std::map<int, int> carOf;
  int faces = 0, changed = 0, known = 0, waits = 0, came = 0, drove = 0;
  for (auto& q : L) {
    if (const char* solo = getenv("SITIO"); solo && atoi(solo) != (int)(&q - L)) continue;
    s.start(q.p, 0, q.hour, 5 + (uint32_t)k);
    if (!P.settle()) { check(false, q.name, "no carga"); continue; }
    if (!mem) mem = gUsed;
    Suma was = T;
    T = {};
    const auto st0 = s.crowd.stats;
    const auto m0 = s.multitud.stats;
    double cars = 0, peds = 0;
    int n = 0;
    for (int f = 0; f < secs * 30; ++f) {
      Input in;
      in.held = f % 300 < 150 ? 1u << A_FORWARD : 0, in.lookX = f % 200 < 60 ? .02f : 0;
      P.frame(in, 1 / 30.f, f % 6 == 0);
      cars += s.traffic.stats.active + 0., peds += s.crowd.stats.active + s.multitud.stats.all, ++n;
      if (f % 15 == 0) clean &= sane(s, clean);
      if (f % 30 == 0) for (const Ped& p : s.crowd.ped) if (p.on && p.folk >= 0 && p.role == Role::Civil) {
        const auto it = face.find(p.folk);
        ++faces;
        if (it == face.end()) face[p.folk] = p.look; else changed += memcmp(&it->second, &p.look, 6) != 0;
      }
    }
    s.cars.fleet.count();
    const auto& F = s.cars.fleet.stats;
    sum &= F.light + F.active + F.parked + F.shop + F.garage == Fleet::kCars;
    int near = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) near += s.traffic.driver(i).on;
    near += s.caravana.stats.all;
    most = std::max(most, near);
    traf[k] = T.cars / (n / 15.) + s.caravana.stats.all, folk[k] = peds / n;
    const auto& C = s.crowd.stats;
    printf("  %-18s %4.1f coches con conductor a su alrededor (%d con acompanante), %4.1f vecinos (%d %% en grupo) | circulan %d de 3500, aparcados %d, en garaje %d | se reconocen %d, esperan %d, llegan %d, cogen su coche %d\n", q.name, traf[k], T.pass / std::max(1, n / 15), folk[k], 100 * T.groups / std::max(1, T.walkers), F.light + F.active, F.parked, F.garage, C.known - st0.known,
           C.waits - st0.waits, C.arrived - st0.arrived, C.drivenOff - st0.drivenOff);
    known += s.multitud.stats.met - m0.met, came += s.multitud.stats.arrived - m0.arrived;
    known += C.known - st0.known, waits += C.waits - st0.waits, came += C.arrived - st0.arrived, drove += C.drivenOff - st0.drivenOff;
    printf("       piezas de coche en memoria %d (%u KB de %u), sin sitio %u; leido %u KB\n", s.stream.carPieces(), (unsigned)(s.stream.carBytes() >> 10), (unsigned)(Streamer::kCarBytes >> 10), (unsigned)s.stream.stats.denied, (unsigned)(s.stream.stats.bytes >> 10));
    if (out) { char b[200]; s.drawPlay(); Gfx& g = *P.r.gfx; g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1); snprintf(b, sizeof b, "%s/p%d.ppm", out, k), P.shot(b); }
    was.cars += T.cars, was.drivers += T.drivers, was.own += T.own, was.pass += T.pass, was.groups += T.groups, was.walkers += T.walkers, was.related += T.related, was.seen += T.seen, was.ghosts += T.ghosts;
    T = was, ++k;
  }
  check(clean, "nadie esta en dos sitios, ni hay cuerpos sin ficha ni conductores sin coche");
  check(sum, "el parque siempre suma 3.500");
  check(T.cars == T.drivers && T.cars > 0, "todo lo que circula lleva conductor", "%.0f de %.0f comprobaciones", T.drivers, T.cars);
  check(T.own > T.cars * .97, "y es el suyo", "%.0f; los demas son de servicio o de una mision", T.own);
  check(T.related == T.seen, "quienes van juntos son familia, amigos o conocidos de verdad", "%.0f de %.0f", T.related, T.seen);
  if (!getenv("SITIO")) {                          // esto se ve sumando la ciudad entera, no en un barrio suelto
  check(T.groups > T.walkers / 8, "se ven grupos por la calle", "%.0f %% de los vecinos", 100. * T.groups / T.walkers);
  check(traf[0] > 1.25 * traf[4] && traf[0] > 2.5 * traf[6], "el centro tiene mas trafico que el suburbio y la sierra", "%.1f, %.1f y %.1f", traf[0], traf[4], traf[6]);
  check(folk[0] > folk[4] && folk[0] > 2 * folk[7], "y mas gente; de madrugada, mucha menos", "%.1f, %.1f y %.1f", folk[0], folk[4], folk[7]);
  check(known > 0 && came > 0 && drove > 0, "se reconocen, llegan a sus destinos y cogen su propio coche", "%.0f, %.0f y %.0f", known, came, drove);
  check(waits > 0, "quien llega antes espera a los demas", "%.0f", waits);
  }
  check(changed == 0, "quien vuelve a aparecer es el mismo", "%.0f miradas a %.0f personas distintas", faces, (double)face.size());
  check(gUsed == mem, "no pide memoria nueva", "%.0f KB", (double)(gUsed >> 10));
}
// Ir y volver: los de un barrio siguen siendo los de ese barrio
static void round(Partida& P) {
  puts("Cambiar de sector y volver");
  Session& s = P.s;
  const V3 a{2324, 30, 1560}, b{1700, 30, 2350};
  s.start(a, 0, 11, 9), P.settle();
  auto near = [&](V3 at) { std::set<int> r; for (int i = 0; i < Fleet::kCars; ++i) { const auto& c = s.cars.fleet.car[i]; if (c.st == Fleet::St::Parked && flat({c.x, 0, c.z}, {at.x, 0, at.z}) < 400) r.insert(i); } return r; };
  std::vector<Fleet::Car> first(s.cars.fleet.car, s.cars.fleet.car + Fleet::kCars);
  const std::set<int> parked = near(a);
  s.crowd.folk.remember(4321, Memory::Saved, 1), s.crowd.folk.remember(2600, Memory::Hurt, 1);
  for (int t = 0; t < 4; ++t) {
    s.go(Session::Go::Place, -1, (t & 1 ? a : b) + V3{0, 1, 0}, 0);
    for (int i = 0; i < 600; ++i) P.frame({}, 1 / 30.f, i % 10 == 0);
    if (!sane(s, true)) { check(false, "sigue todo en su sitio tras cambiar de barrio"); return; }
  }
  const std::set<int> back = near(a);
  int same = 0, home = 0, plaza = 0;
  int away = 0;                                    // quien ya no esta ha salido con su dueno al volante
  for (int i : parked) same += back.count(i) > 0, away += s.cars.fleet.car[i].st != Fleet::St::Parked;
  for (int i = 0; i < Fleet::kCars; ++i) {
    const auto &c = s.cars.fleet.car[i];
    bool visita = false;                           // los de visita no estan en la suya, pero si en una de verdad
    for (int k = 0; k < s.cars.fleet.nvisit_; ++k) visita |= s.cars.fleet.visit_[k].id == i;
    if (c.st == Fleet::St::Parked && !visita) ++plaza, home += fabsf(c.x - s.world->spot[s.world->fleet[i].at].x) < .01f;
  }
  check(same + away == (int)parked.size() && same > 0, "los aparcados del centro son los mismos al volver, o han salido con su dueno", "%.0f de %.0f, y %.0f circulando", same, (double)parked.size(), away);
  check(home == plaza, "cada aparcado esta en su plaza", "%.0f", plaza);
  check(s.crowd.folk.memo[4321].mood > 200 && s.crowd.folk.memo[2600].fear > 100, "los vecinos recuerdan aunque el jugador se vaya");
}
int main(int n, char** v) {
  static Partida P(v[1]);
  const int secs = n > 2 ? atoi(v[2]) : 20, part = n > 3 ? atoi(v[3]) : 0;
  if (part != 2) vehicles(P), people(P);
  if (part != 1) running(P, secs, n > 4 ? v[4] : nullptr), round(P);
  printf("%s\n", gFail ? "MAL" : "OK");
  return gFail != 0;
}
