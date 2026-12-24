// Poblacion: identidad, percepcion, memoria, decisiones, escuadrones y navegacion.
#include <algorithm>
#include <cstdio>
#include "world.h"
#include "sfx.h"
#include "mind.h"
namespace nr {
const char* const kMindName[(int)Mind::Count] = {"Tranquilo", "Impulsivo", "Analítico", "Sociable", "Desconfiado", "Leal", "Competitivo", "Reservado"};
const char* const kLevelName[(int)Level::Count] = {"Recruit", "Operative", "Veteran", "Elite", "Nightmare"};
const char* const kActName[(int)Act::Count] = {"Atento", "Patrulla", "Recoge equipo", "Carga", "Combate", "A cubierto", "Se repliega", "Se cura", "Busca", "Va al vehículo", "En vehículo", "Caído", "Usa algo", "Se reagrupa", "Vigila", "Aturdido"};
const char* const kTacticName[(int)Tactic::Count] = {"", "Avanza", "Se desplaza", "Retrocede", "A cubierto", "Flanquea", "Toma posición", "Apoya", "Aguanta", "Se repliega"};
// Facciones: distrito, cuerpos, colores, luz, pintura de los vehiculos y armas por calidad (ligera, buena y de elite)
const FactionInfo kFaction[kFactions] = {
    {"Libres", 0, {0, 3, 4}, {0, 5, 11}, {0, 1}, 0, {3, 0}, {{Gun::Mp40, Gun::Ump45, Gun::Pump, Gun::Usp}, {Gun::Ak47, Gun::Famas, Gun::Mp5, Gun::G36}, {Gun::M4a1, Gun::Vector, Gun::Dmr, Gun::ScarL}}, .5f},
    {"Praxis", 5, {6, 7, 5}, {9, 1, 9}, {1, 0}, 3, {1, 9}, {{Gun::Mp5, Gun::Glock17, Gun::Ump45, Gun::P250}, {Gun::M4a1, Gun::P90, Gun::ScarL, Gun::G36}, {Gun::ScarL, Gun::Awp, Gun::Pulse, Gun::Vector}}, .5f},
    {"Hijos del Neón", 2, {1, 1, 3}, {12, 2, 3}, {3, 6}, 1, {8, 4}, {{Gun::Mp40, Gun::Double, Gun::Revolver, Gun::M1911}, {Gun::Vector, Gun::Ak47, Gun::Pump, Gun::Magnum}, {Gun::Vector, Gun::Blaster, Gun::P90, Gun::Pulse}}, .85f},
    {"Acero-09", 3, {2, 2, 4}, {10, 8, 11}, {4, 2}, 4, {6, 7}, {{Gun::Pump, Gun::Ump45, Gun::Double, Gun::Mp40}, {Gun::Ak47, Gun::Pump, Gun::Ak47, Gun::Ump45}, {Gun::Ak47, Gun::Blaster, Gun::ScarL, Gun::M24}}, .65f},
    {"Cresta Negra", 4, {4, 0, 4}, {7, 13, 7}, {2, 1}, 7, {10, 7}, {{Gun::Usp, Gun::Mp5, Gun::Pump, Gun::Ak47}, {Gun::G36, Gun::M24, Gun::Ak47, Gun::Famas}, {Gun::Awp, Gun::Dmr, Gun::M24, Gun::ScarL}}, .35f},
    {"Guardia de Vidrio", 1, {5, 5, 7}, {4, 6, 4}, {7, 2}, 6, {2, 2}, {{Gun::Usp, Gun::P90, Gun::Mp5, Gun::M1911}, {Gun::Famas, Gun::P90, Gun::Dmr, Gun::M4a1}, {Gun::Plasma, Gun::Dmr, Gun::Pulse, Gun::Awp}}, .45f}};
// miss: fallos de base; react: segundos hasta disparar; range: alcance de la vista; share: cuanto tarda el aviso
// al escuadron; flank, cover: con que frecuencia rodea y se cubre; burst: disparos por rafaga; loot: ansia de equipo
const Tuning kTuning[(int)Level::Count] = {{.345f, 1.15f, .72f, 3.0f, .05f, .25f, .7f, .5f}, {.32f, .85f, .86f, 2.0f, .20f, .45f, .85f, .7f}, {.29f, .62f, 1.0f, 1.2f, .40f, .65f, 1, .85f}, {.26f, .45f, 1.1f, .7f, .62f, .80f, 1.15f, 1}, {.23f, .32f, 1.2f, .35f, .80f, .92f, 1.3f, 1}};
static const char* const NAMES[96] = {"Ada", "Kaito", "Mara", "Iker", "Noor", "Bruno", "Yuki", "Tessa", "Darío", "Lena", "Omar", "Zoe", "Hugo", "Mei", "Raúl", "Ivy", "Teo", "Nadia", "Kenji", "Sol", "Axel", "Vera", "Milo", "Irina", "Leo", "Aiko", "Bastian", "Cleo", "Dante", "Elsa", "Fausto", "Greta",
                                      "Hana", "Ivo", "Jade", "Kira", "Luca", "Mina", "Nico", "Olga", "Pau", "Quim", "Rita", "Saúl", "Tina", "Ugo", "Valeria", "Wen", "Ximena", "Yago", "Zaira", "Abel", "Berta", "Ciro", "Dalia", "Eloy", "Fara", "Gael", "Helga", "Ian", "Juno", "Kai", "Lía", "Marco",
                                      "Nerea", "Oto", "Petra", "Rex", "Sara", "Taro", "Uma", "Víctor", "Wanda", "Xavi", "Yara", "Zeno", "Alma", "Boris", "Carla", "Dimas", "Esther", "Félix", "Gala", "Héctor", "Inés", "Jonás", "Karen", "Lucio", "Moira", "Nilo", "Orla", "Pablo", "Reina", "Simón", "Tara", "Vico"};
bool Loadout::empty() const { for (int i = 0; i < 2; ++i) if (gun[i]) return false; for (uint16_t a : ammo) if (a) return false; for (uint8_t t : tier) if (t) return false; return !meds && !stims && !credits && melee < 1; }
const char* World::nameOf(int i) const { return i == 0 ? "Tú" : a_[i].role == Role::Boss ? "REQUIEM-0" : NAMES[a_[i].name % 96]; }
bool see(V3 a, V3 b) { return city->sees(a, b); }
bool World::enemies(int a, int b) const {  // guerra permanente: otra faccion es enemiga, y quien compite lo es de todos
  const Actor &x = a_[a], &y = a_[b];
  if (friends(a, b) || !x.alive || !y.alive || (attract && (!a || !b)) || x.squad < 0 || y.squad < 0) return false;
  const Squad &p = sq_[x.squad], &q = sq_[y.squad];
  return p.rival || q.rival || p.faction != q.faction;
}
int World::alliesAlive() const { int n = 0; for (int i = 1; i < nActors; ++i) n += a_[i].alive && a_[i].squad == a_[0].squad; return n; }

// ---- Creacion ---------------------------------------------------------------------------------------
const char* World::create() {
  a_ = bigNew<Actor>(kMaxActors), sq_ = bigNew<Squad>(kMaxSquads), car_ = bigNew<Vehicle>(kMaxCars), bag_ = bigNew<Bag>(kMaxBags), fx_ = bigNew<Puff>(kMaxFx);
  binNext_ = bigNew<int16_t>(kMaxActors), mid_ = bigNew<int16_t>(kMaxActors), path_ = bigNew<Path>(kPaths), open_ = bigNew<uint8_t>(64 * 64 * 12), anims_ = bigNew<AnimMem>(48), turn_ = bigNew<Turn>(kMaxCars), edgeBad_ = bigNew<float>((size_t)city->nEdge);
  return edgeBad_ && a_ && sq_ && car_ && bag_ && fx_ && binNext_ && mid_ && path_ && open_ && anims_ && turn_ ? nullptr : "no hay memoria para la partida";
}
void World::outfit(Actor& a, uint32_t s, int f) {
  const FactionInfo& F = kFaction[std::clamp(f, 0, kFactions - 1)];
  a.look = {F.body[hash(s, 1) % 3], (uint8_t)(hash(s, 2) % 6), (uint8_t)(hash(s, 3) % 8), F.top[hash(s, 4) % 3], F.bottom[hash(s, 5) & 1], (uint8_t)(hash(s, 6) % 4), F.glow};
  if (a.role == Role::Operator) a.look.body = (uint8_t)(hash(s, 1) % 8), a.look.top = (uint8_t)(hash(s, 4) % 14), a.look.bottom = (uint8_t)(hash(s, 5) % 8);  // los que compiten visten a su aire
  a.name = (uint8_t)(hash(s, 7) % 96), a.voice = (uint8_t)(hash(s, 8) & 255);
}
void World::equip(Actor& a, uint32_t seed, int q, int f) {  // q 1 .. 5 de elite. Nadie va desarmado
  Rng r(seed);
  Loadout& l = a.bag;
  l = Loadout{};
  l.cur = 2;
  static const Gun T[5][8] = {{Gun::Glock17, Gun::P250, Gun::Usp, Gun::Glock17, Gun::M1911, Gun::Mp40, Gun::P250, Gun::Usp}, {Gun::Mp40, Gun::Mp5, Gun::Revolver, Gun::Pump, Gun::Ump45, Gun::M1911, Gun::Double, Gun::Mp40}, {Gun::Ak47, Gun::Ump45, Gun::Famas, Gun::G36, Gun::Pump, Gun::Mp5, Gun::M24, Gun::P90},
                              {Gun::M4a1, Gun::ScarL, Gun::Vector, Gun::Ak47, Gun::Dmr, Gun::Pulse, Gun::Famas, Gun::M24}, {Gun::Plasma, Gun::Awp, Gun::ScarL, Gun::Pulse, Gun::Vector, Gun::M4a1, Gun::Dmr, Gun::Blaster}};
  const int t = std::clamp(q - 1, 0, 4);
  l.gun[0] = (uint8_t)(f >= 0 && r.f() < .75f ? kFaction[f % kFactions].arms[std::min(2, (t + 1) / 2)][r.i(4)] : T[t][r.i(8)]);
  if (t && r.f() < .55f) l.gun[1] = (uint8_t)T[0][r.i(8)];
  l.melee = (uint8_t)(r.f() < .35f + .1f * (float)t ? r.f() < .7f ? Gun::Knife : Gun::Baton : Gun::Fists);
  for (int i = 0; i < 2; ++i)
    if (l.gun[i]) {
      const GunInfo& g = kGun[l.gun[i]];
      l.mag[i] = (uint8_t)g.mag, l.wear[i] = (uint8_t)(55 + r.i(45));
      const AmmoInfo& m = kAmmo[(int)g.ammo];
      l.ammo[(int)g.ammo] = (uint16_t)std::min<int>(m.most, l.ammo[(int)g.ammo] + m.box * (2 + r.i(3)));
    }
  for (int i = 0; i < SLOT_COUNT; ++i) if (r.f() < .25f + .15f * (float)t || (f >= 0 && i == SLOT_VEST)) l.tier[i] = (uint8_t)std::clamp(t + r.i(2), 1, 5), l.plate[i] = (uint8_t)(kPlate[l.tier[i]] / (i ? 2 : 1));
  l.meds = (uint8_t)(r.f() < .5f ? 1 + r.i(2) : 0), l.stims = (uint8_t)(r.f() < .2f), l.credits = (uint16_t)(20 + r.i(60 + 50 * t));
  l.cur = 0;
}
static float walkOffset(const Edge& e, int seed) { return e.half + (e.cls == R_RURAL ? -.6f : 1.5f + (float)(seed & 3) * .35f); }
static V3 onEdge(const Edge& e, float s, int side, int seed) {
  float yaw;
  const Point q = city->at(e, s, &yaw);
  const V3 r = fwd(yaw + PI / 2 * (float)side);
  V3 p;
  for (float k = walkOffset(e, seed);; k -= .6f) {  // en un puente estrecho o junto al agua, mas cerca de la calzada
    p = {q.x + r.x * k, 0, q.z + r.z * k}, p.y = city->ground(p.x, p.z, q.y + .8f);
    if (k < .5f || p.y > q.y - 1.5f || city->cell(p.x, p.z) != G_WATER) return p;
  }
}
bool World::freeSpot(V3& p, float r0, float r1) {
  for (int k = 0; k < 40; ++k) {
    const float a = rng.f() * 2 * PI, r = mix(r0, r1, rng.f());
    V3 q{p.x + sinF(a) * r, p.y, p.z + cosF(a) * r};
    if (!city->inside(q.x, q.z) || !walkable(city->cell(q.x, q.z)) || city->cell(q.x, q.z) == G_BUILDING) continue;
    q.y = city->terrain(q.x, q.z) + .1f;
    if (city->blocked(q.x, q.z, q.y, .5f)) continue;
    q.y = city->ground(q.x, q.z, q.y);
    return p = q, true;
  }
  return false;
}
static void place(Actor& a, int edge, float s, int side) {
  const Edge& e = city->edge_[edge];
  a.edge = (int16_t)edge, a.s = s, a.side = (int8_t)side, a.node = (int16_t)(side > 0 ? e.b : e.a), a.dest = a.node;
  a.p = a.was = a.way = onEdge(e, s, side, a.voice);
}
void World::emerge(Actor& a, int edge, float s, int side) { place(a, edge, s, side), a.act = Act::Travel, a.thinkAt = 0, a.stuck = 0, a.path = -1, a.v = {}; }
static void recruit(Actor& a, Role r, uint32_t s, int si, Rng& rng) {  // un combatiente nuevo, con todo a cero menos quien es
  a = Actor{};
  a.role = r, a.mind = (Mind)(s % 8), a.skill = (uint8_t)(25 + rng.i(65)), a.hp = 100, a.alive = 1, a.squad = (int16_t)si, a.car = a.target = a.talk = a.path = a.prop = -1, a.joy = (uint8_t)(80 + rng.i(90));
  a.slide = rng.f() < .5f ? 1 : -1, a.thinkAt = 0, a.phase = rng.f() * 6;
  for (Bond& b : a.bond) b.who = -1;
}
int World::spawnSquad(V3 at, float r0, float r1, int size, int quality, int faction, int team) {
  int si = -1;
  for (int i = 1; i < kMaxSquads; ++i) if (i >= nSquads || !sq_[i].n) { si = i; break; }
  if (si < 0) return -1;
  V3 p = at;
  if (!freeSpot(p, r0, r1)) return -1;
  Squad& q = sq_[si];
  q = Squad{};
  q.car = q.foe = q.dest = -1, q.team = (uint8_t)team, q.faction = (uint8_t)faction, q.size = 0;
  if (si >= nSquads) nSquads = si + 1;
  for (int k = 0; k < size; ++k) {
    int id = -1;
    for (int i = 1; i < kMaxActors; ++i) if (i >= nActors || (!a_[i].alive && now - a_[i].actT > 12 && a_[i].tier == Tier::Far)) { id = i; break; }
    if (id < 0) break;
    if (id >= nActors) nActors = id + 1;
    Actor& a = a_[id];
    const uint32_t s = rng.u();
    recruit(a, Role::Soldier, s, si, rng), outfit(a, s, faction), equip(a, s, quality, faction);
    for (int m = 0; m < q.n; ++m) if (a_[q.m[m]].name == a.name) a.name = (uint8_t)((a.name + 17) % 96), m = -1;  // en un equipo, cada uno con su nombre
    V3 v = p;
    if (k) freeSpot(v, 1.5f, 5);
    a.p = a.was = a.way = v, a.yaw = rng.f() * 6;
    a.edge = (int16_t)city->nearestEdge(v, &a.s), a.side = 1, a.node = (int16_t)city->edge_[a.edge].b, a.dest = a.node;
    q.m[q.n++] = (int16_t)id;
  }
  q.size = q.n, q.lead = q.n ? q.m[0] : -1, q.rally = p;
  return q.n ? si : -1;
}
void World::spawnPeople() {
  nActors = 1, nSquads = 0;
  // Donde se concentran las tropas: mas en el centro y el barrio rojo que en el monte
  float* w = (float*)open_;
  float total = 0;
  for (int i = 0; i < city->nEdge; ++i) {
    const Edge& e = city->edge_[i];
    const Point m = city->at(e, e.len / 2);
    static const float D[(int)District::Count] = {1.6f, .5f, 1.5f, .7f, .25f, 1.1f};
    const float d = D[(int)city->district(m.x, m.z)];
    w[i] = total += e.cls == R_HIGHWAY || e.cls == R_TUNNEL ? 0 : e.len * d;
  }
  auto anywhere = [&](Actor& a, float keep) {  // un punto de la red, lejos del jugador
    for (int k = 0; k < 30; ++k) {
      const float t = rng.f() * total;
      const int e = (int)(std::lower_bound(w, w + city->nEdge, t) - w);
      if (e >= city->nEdge) continue;
      const Edge& E = city->edge_[e];
      if (E.len < 26) continue;
      place(a, e, rng.r(10, E.len - 10), rng.f() < .5f ? 1 : -1);
      if (dist2(a.p, a_[0].p) > keep * keep && !city->blocked(a.p.x, a.p.z, a.p.y, .3f)) return;
    }
  };
  auto actor = [&](Role r, int si) -> int {
    if (nActors >= kMaxActors) return -1;
    Actor& a = a_[nActors];
    const uint32_t s = rng.u();
    recruit(a, r, s, si, rng), a.thinkAt = rng.f() * .5f, outfit(a, s, sq_[si].faction);
    return nActors++;
  };
  auto squad = [&](int team, int faction, bool rival) { Squad& q = sq_[nSquads]; q = Squad{}; q.car = q.foe = q.dest = q.lead = -1, q.team = (uint8_t)team, q.faction = (uint8_t)faction, q.rival = rival, q.planT = rng.f() * 3; return nSquads++; };
  auto join = [&](int s, int a) { Squad& q = sq_[s]; a_[a].squad = (int16_t)s; if (q.n < 4) q.m[q.n++] = (int16_t)a; q.size = q.n; if (q.lead < 0) q.lead = (int16_t)a; };
  auto rename = [&](int s, int i) { for (int m = 0; m < sq_[s].n; ++m) if (sq_[s].m[m] != i && a_[sq_[s].m[m]].name == a_[i].name) a_[i].name = (uint8_t)((a_[i].name + 17) % 96), m = -1; };
  const bool versus = rules.mode == Mode::LastSquad;
  // Escuadron del jugador
  const int mine = squad(1, (int)Faction::Free, versus);
  join(mine, 0);
  for (int k = 0; k < rules.squad && !attract; ++k) {
    const int i = actor(Role::Operator, mine);
    if (i < 0) break;
    Actor& a = a_[i];
    static const Mind M[3] = {Mind::Loyal, Mind::Analyst, Mind::Social};
    a.mind = M[k], a.skill = (uint8_t)(62 + 8 * k);
    V3 p = a_[0].p;
    freeSpot(p, 1.6f, 4), a.p = a.was = a.way = p, a.edge = (int16_t)city->nearestEdge(p, &a.s), a.side = 1, a.node = a.dest = (int16_t)city->edge_[a.edge].b;
    equip(a, rng.u(), 2 + rng.i(2), 0);
    join(mine, i), rename(mine, i), bond(i, 0, 60);
  }
  auto group = [&](int s, int n, Role r, float keep) {  // aparece junto, y sus miembros se conocen
    int lead = -1;
    for (int k = 0; k < n; ++k) {
      const int i = actor(r, s);
      if (i < 0) break;
      Actor& a = a_[i];
      if (lead < 0) anywhere(a, keep), lead = i;
      else { V3 p = a_[lead].p; freeSpot(p, 1.5f, 5), a.p = a.was = a.way = p, a.edge = a_[lead].edge, a.s = a_[lead].s, a.side = a_[lead].side, a.node = a_[lead].node, a.dest = a.node; }
      equip(a, rng.u(), 1 + (rng.f() < .40f) + (rng.f() < .12f), sq_[s].faction);
      join(s, i), rename(s, i);
      for (int q = 0; q < sq_[s].n - 1; ++q) bond(i, sq_[s].m[q], 30 + rng.i(40)), bond(sq_[s].m[q], i, 30 + rng.i(40));
    }
    return lead >= 0;
  };
  // Rivales que compiten: solos, duos, trios y escuadras
  for (int left = rules.operators; left > 0 && nSquads < kMaxSquads - 150;) {
    const float f = rng.f();
    const int n = std::min(left, rules.squad == 0 ? (f < .55f ? 1 : f < .8f ? 2 : f < .92f ? 3 : 4) : (f < .2f ? 1 : f < .45f ? 2 : f < .7f ? 3 : 4));
    if (!group(squad(0, rng.i(kFactions), true), n, Role::Operator, 150)) break;
    left -= n;
  }
  // Guarniciones: las seis facciones, en escuadrones de dos a cuatro, cada una mas fuerte en su distrito
  const int top = std::min<int>(rules.npcs + 1, kMaxActors);
  for (int k = 0; nActors < top && nSquads < kMaxSquads - 24; ++k) {
    const float f = rng.f();
    const int n = std::min(top - nActors, f < .3f ? 2 : f < .65f ? 3 : 4), s = squad(0, k % kFactions, false);
    if (rng.f() < .45f) {  // en casa
      const District home = (District)kFaction[k % kFactions].home;
      for (int t = 0; t < 12; ++t) { group(s, 1, Role::Soldier, 90); if (sq_[s].n && (city->district(a_[sq_[s].lead].p.x, a_[sq_[s].lead].p.z) == home || t == 11)) break; if (sq_[s].n) { --nActors; sq_[s].n = 0, sq_[s].lead = -1; } }
      for (int q = 1; q < n; ++q) { const int i = actor(Role::Soldier, s); if (i < 0) break; Actor& a = a_[i]; const Actor& L = a_[sq_[s].lead]; V3 p = L.p; freeSpot(p, 1.5f, 5), a.p = a.was = a.way = p, a.edge = L.edge, a.s = L.s, a.side = L.side, a.node = L.node, a.dest = a.node; equip(a, rng.u(), 1 + (rng.f() < .40f) + (rng.f() < .12f), sq_[s].faction); join(s, i), rename(s, i); }
    } else group(s, n, Role::Soldier, 90);
  }
  soldiers_ = 0;
  for (int i = 1; i < nActors; ++i) soldiers_ += a_[i].role == Role::Soldier;
}
// Las bajas de las tropas se cubren: llega un escuadron nuevo, con gente nueva, de la faccion que va perdiendo
void World::reinforce(float) {
  if (soldiers_ <= 0) return;
  for (int k = 0; k < 30 && nDead_ < 3; ++k) {
    if (++reAt_ >= nActors) reAt_ = 1;
    const Actor& a = a_[reAt_];
    if (a.alive || a.role == Role::Boss || now - a.actT < 24 || dist2(a.p, a_[follow].p) < 120 * 120 || (a.squad >= 0 && sq_[a.squad].team)) continue;
    bool in = false;
    for (int q = 0; q < nDead_; ++q) in |= dead_[q] == reAt_;
    if (!in) dead_[nDead_++] = (int16_t)reAt_;
  }
  if (nDead_ < 3) return;
  int si = -1, f = 0, e = -1;
  for (int i = 1; i < nSquads; ++i) if (!sq_[i].n) { si = i; break; }
  if (si < 0 && nSquads < kMaxSquads) si = nSquads++;
  if (si < 0) return void(nDead_ = 0);
  for (int k = 1; k < kFactions; ++k) if (troops_[k] < troops_[f]) f = k;
  for (int k = 0; k < 20 && e < 0; ++k) {
    const int q = rng.i(city->nEdge);
    const Edge& E = city->edge_[q];
    if (E.len < 24 || E.cls == R_TUNNEL || E.cls == R_HIGHWAY) continue;
    const Point m = city->at(E, E.len / 2);
    if (dist2({m.x, 0, m.z}, a_[follow].p) > 300 * 300 && (k > 12 || (int)city->district(m.x, m.z) == kFaction[f].home)) e = q;
  }
  if (e < 0) return;
  Squad& q = sq_[si];
  q = Squad{};
  q.car = q.foe = q.dest = q.lead = -1, q.faction = (uint8_t)f, q.planT = -1e3f;
  const float s0 = rng.r(8, city->edge_[e].len - 8);
  const int side = rng.f() < .5f ? 1 : -1;
  for (int i = 0; i < nActors; ++i) {  // nadie confunde al recien llegado con el que cayo
    Actor& a = a_[i];
    auto gone = [&](int w) { for (int k = 0; k < nDead_; ++k) if (dead_[k] == w) return true; return false; };
    if (gone(a.target)) a.target = -1;
    for (Percept& m : a.seenMem) if (gone(m.who)) m = Percept{};
    for (Episode& m : a.epi) if (gone(m.who)) m.who = -1;
    for (Bond& m : a.bond) if (gone(m.who)) m = {-1, 0, 0};
  }
  for (int k = 0; k < nDead_; ++k) {
    Actor& a = a_[dead_[k]];
    const uint32_t s = rng.u();
    recruit(a, Role::Soldier, s, si, rng), outfit(a, s, f), equip(a, s, 1 + (rng.f() < .40f) + (rng.f() < .12f), f), a.tier = Tier::Far;
    place(a, e, clampf(s0 + (float)k * 1.6f, 0, city->edge_[e].len), side);
    q.m[q.n++] = dead_[k];
  }
  q.size = q.n, q.lead = q.m[0], troops_[f] += q.n, nDead_ = 0, stats.recruits += q.n;
}

// ---- Memoria y relaciones --------------------------------------------------------------------------------
void World::remember(int i, int who, int kind, V3 p, int sure) {
  Actor& a = a_[i];
  Percept* w = a.seenMem;
  for (Percept& m : a.seenMem) { if (m.t > 0 && m.who == who) { w = &m; break; } if (m.t < w->t) w = &m; }
  *w = {(int16_t)who, (uint8_t)kind, (uint8_t)sure, p.x, p.y, p.z, now};
}
void World::episode(int i, int kind, int who) {
  Actor& a = a_[i];
  for (const Episode& e : a.epi) if (e.kind == kind && e.who == who && now - e.t < 20) return;
  memmove(a.epi + 1, a.epi, sizeof a.epi - sizeof a.epi[0]);
  a.epi[0] = {(uint8_t)kind, (uint8_t)city->district(a.p.x, a.p.z), (int16_t)who, now};
}
int World::likes(int i, int who) const { for (const Bond& b : a_[i].bond) if (b.who == who) return b.like; return 0; }
void World::bond(int i, int who, int d) {
  if (i == who || who < 0) return;
  Actor& a = a_[i];
  Bond* w = a.bond;
  for (Bond& b : a.bond) { if (b.who == who) { w = &b; break; } if (b.who < 0 || (w->who >= 0 && abs(b.like) < abs(w->like))) w = &b; }
  if (w->who != who) *w = {(int16_t)who, 0, 0};
  w->like = (int8_t)std::clamp(w->like + d, -100, 100), w->met = (uint8_t)std::min(255, w->met + 1);
}

// ---- Percepcion -------------------------------------------------------------------------------------------------
void World::perceive(int i) {
  Actor& a = a_[i];
  const Tuning& T = kTuning[(int)rules.level];
  static const float SKY[(int)Sky::Count] = {1, .78f, 1.15f, .42f};
  const float reach = (a.tier == Tier::Near ? 78 : 58) * (a.squad == a_[0].squad ? 1.05f : T.range) * SKY[(int)rules.sky] * (a.role == Role::Boss ? 1.5f : 1);
  const V3 eye = a.p + V3{0, a.crouch ? 1.05f : 1.6f, 0}, face = fwd(a.aiming ? a.aimYaw : a.yaw);
  int best = -1, tried = 0;
  float score = 0;
  struct C { int k; float s; } list[8];
  int n = 0;
  static const uint8_t CAP[(int)Level::Count] = {1, 2, 3, 5, 8};   // cuantos pueden ir a la vez a por el jugador: la guerra no gira en torno a el
  around(a.p, reach, [&](int k) {
    if (k == i || !a_[k].alive || a_[k].act == Act::Down) return;
    if (!enemies(i, k)) return;
    const Actor& b = a_[k];
    const V3 d = b.p - a.p;
    const float l = maxF2(len(d), .1f), c = (d.x * face.x + d.z * face.z) / l;
    if (c < .42f && l > (b.crouch ? 2.f : b.speed > 3 ? 9 : 4)) return;               // fuera del campo visual (65 grados a cada lado); muy cerca se oyen los pasos
    // Que tan facil es verlo: distancia, postura, movimiento y si dispara
    float v = (1 - l / reach) * (b.crouch ? .55f : 1) * (b.speed > 2.5f ? 1.3f : b.speed < .2f ? .75f : 1) * (c > .85f ? 1.2f : .8f) + (now - b.shotT < 1 ? .5f : 0);
    if (b.car >= 0) v += .3f;
    if (k == a.target) v += .6f;
    if (v < .08f || (k != a.target && rng.f() > v * 1.6f)) return;
    int busy = 0;                                                                       // que no vayan todos a por el mismo
    if (a.squad >= 0) for (int m = 0; m < sq_[a.squad].n; ++m) busy += a_[sq_[a.squad].m[m]].target == k;
    const bool crowd = !attract && !k && a.target != 0 && aimers_ >= CAP[(int)rules.level] && a.role != Role::Boss;
    if (crowd && dist2(a.p, b.p) > 15 * 15 && !(now - a.hurtT < 4 && a.hurtT > 0)) return;   // ya tiene bastantes encima: sigue con su propia guerra
    // Sigue con el suyo mientras lo tenga delante; si se ha escondido, cualquiera a la vista vale mas
    const float s = v + (k == a.target ? (now - a.seen < 1 ? .35f : -.1f) : 0) + (100 - b.hp) * .003f - .12f * (float)busy - (float)likes(i, k) * .002f + (b.target == i ? .3f : 0) - (crowd ? 1.2f : 0) - (k != a.target && aimed_[k] > 6 ? .8f : 0);
    if (n < 8) list[n++] = {k, s};
    else { int w = 0; for (int q = 1; q < 8; ++q) if (list[q].s < list[w].s) w = q; if (s > list[w].s) list[w] = {k, s}; }
  });
  for (int x = 1; x < n; ++x) for (int y = x; y > 0 && list[y].s > list[y - 1].s; --y) std::swap(list[y], list[y - 1]);
  for (int q = 0; q < n && tried < 3 && rayBudget_ > 0; ++q) {
    const Actor& b = a_[list[q].k];
    ++tried, --rayBudget_, ++stats.rays;
    const V3 body = b.p + V3{0, b.crouch ? .8f : 1.25f, 0};
    if (see(eye, body) || (tried == 1 && b.tier == Tier::Near && see(eye, b.p + V3{0, b.crouch ? 1.1f : 1.68f, 0}))) { best = list[q].k, score = list[q].s; break; }
  }
  (void)score;
  Squad* s = a.squad >= 0 ? sq_ + a.squad : nullptr;
  if (best >= 0) {
    const bool fresh = a.target != best || now - a.seen > 3;
    if (fresh) ++aimed_[best], a.react = now + T.react * (1.35f - (float)a.skill * .006f) * rng.r(.8f, 1.25f) * (now - a.hurtT < 2 ? .5f : 1);
    a.target = (int16_t)best, a.seen = now, a.known = a_[best].p, a.sureness = 100;
    if (best == 0) a.sawPlayer = 1;
    remember(i, best, 0, a.known, 100);
    if (s) {  // lo cuenta: los demas lo saben al cabo de un momento, no al instante
      if (now - s->spotT > 1) s->contactT = now + kTuning[(int)rules.level].share * (1.3f - kMind[(int)a.mind].share);
      s->foe = (int16_t)best, s->spot = a.known, s->spotT = now;
      front_[s->faction % kFactions] = {a.known, now};  // y por radio, a su faccion: la zona del contacto, no la posicion de nadie
      if (fresh && a.tier == Tier::Near && now - a.sayT > 7 && rng.f() < .5f) { static const char* const L[6] = {"¡Contacto!", "¡Ahí están!", "¡Los veo!", "¡Enemigo a la vista!", "¡Atentos, movimiento!", "¡Objetivo localizado!"}; say(i, L[rng.i(6)]); }
    }
    return;
  }
  // Oido: da una direccion con error, nunca la posicion exacta
  if (now - a.seen > 1.5f)
    for (int q = 0; q < nNoise_; ++q) {
      const Noise& z = noise_[q];
      if (z.t <= a.lookAt || z.who == i || (z.who >= 0 && friends(i, z.who))) continue;
      const float d = sqrtf(dist2(z.p, a.p)), l = z.loud * (z.kind == 1 && d > 40 ? .85f : 1);
      if (d > l) continue;
      a.lookAt = now;
      if (z.kind == 1 || z.kind == 3) episode(i, z.kind == 1 ? EP_SAW_FIGHT : EP_EXPLOSION, z.who);
      if (z.kind == 2 || (z.kind == 1 && kMind[(int)a.mind].aggro < .45f && d > 70 && a.target < 0 && rng.f() < .6f)) continue;  // no todo ruido merece ir a mirar
      const float e = d * (z.kind == 0 ? .10f : .16f);
      a.known = z.p + V3{rng.r(-e, e), 0, rng.r(-e, e)}, a.target = z.who >= 0 && enemies(i, z.who) ? z.who : -1, a.sureness = (uint8_t)(z.kind == 0 ? 55 : 40), a.seen = now - 1.6f;
      remember(i, z.who, 1, a.known, a.sureness);
      if (a.act != Act::Fight && a.act != Act::Flee) a.act = Act::Search, a.actT = now;
      break;
    }
  // Lo que cuenta el escuadron
  if (s && s->foe >= 0 && now - s->spotT < 9 && now > s->contactT && now - a.seen > 2 && a_[s->foe].alive) a.target = s->foe, a.known = s->spot, a.sureness = 60, a.seen = s->spotT, remember(i, s->foe, 2, s->spot, 60);
}

// ---- Conversaciones ------------------------------------------------------------------------------------------------
static const char* const LINES[(int)Mind::Count][5] = {
    {"Respira y apunta. En ese orden.", "Sin prisa. Que vengan ellos.", "Cuento los cargadores, no los enemigos.", "Hoy aguantamos la calle.", "Un paso detrás de otro."},
    {"¡Vamos ya, que me aburro!", "Si empujan, empujo más fuerte.", "Primero entro y luego miro.", "¿A qué esperamos? ¡Al frente!", "¡Esa esquina la tomo yo!"},
    {"Dos accesos, una salida. Anotado.", "Los números no mienten: nos faltan dos.", "Ese patrón de patrulla se repite.", "Desde allí arriba se domina el cruce.", "Observa antes de moverte."},
    {"¿Todos enteros?", "¡Qué alegría verte de una pieza!", "Cubro yo, descansa un segundo.", "Cuando esto acabe, os invito.", "Avisad si veis movimiento."},
    {"No me fío de ese callejón.", "Alguien nos sigue, seguro.", "Baja la voz.", "Demasiado silencio para un frente.", "Yo no saldría a esa plaza."},
    {"Yo voy donde vayáis.", "Nadie se queda atrás.", "Te debo una, no lo olvido.", "Juntos salimos de peores.", "Tu flanco es mío."},
    {"Hoy caen más míos que tuyos.", "Yo ya voy por delante.", "Eso ha sido suerte.", "Voy a ser el último en pie.", "Mírame y aprende."},
    {"...", "Prefiero escuchar.", "Contacto cuando yo diga.", "Ya veremos.", "Hm."}};
static const char* const PLACE[(int)District::Count] = {"Quien tenga estas torres tiene la ciudad.", "Las villas ya son trincheras.", "En el Distrito Rojo se lucha puerta a puerta.", "Los contenedores paran balas. Úsalos.", "Desde la montaña se ve todo el frente.", "La Corporativa está llena de tiradores."};
void World::chat(int i, int j) {
  Actor &a = a_[i], &b = a_[j];
  char t[96];
  const int like = likes(i, j);
  const Episode& e = a.epi[0];
  const float f = rng.f();
  if (e.kind && now - e.t < 240 && f < .55f) {  // habla de lo que ha vivido, no de lo que no sabe
    const char* w = e.who >= 0 ? nameOf(e.who) : "alguien";
    const char* d = kDistrictName[e.place % (int)District::Count];
    switch (e.kind) {
      case EP_SAW_FIGHT: snprintf(t, sizeof t, a.mind == Mind::Impulsive ? "Hay jaleo en %s. ¡Vamos!" : a.mind == Mind::Wary ? "Disparos en %s. Demasiado fácil para ser verdad." : "Hay combate por %s.", d); break;
      case EP_HURT_BY: snprintf(t, sizeof t, "%s me dio de lleno. No se me olvida.", w); break;
      case EP_WON: snprintf(t, sizeof t, a.mind == Mind::Rival ? "Le gané a %s sin despeinarme." : "%s ya no molestará más.", w); break;
      case EP_LOST_FRIEND: snprintf(t, sizeof t, "Perdimos a %s en %s.", w, d); break;
      case EP_HELPED: snprintf(t, sizeof t, "%s me sacó de una buena.", w); break;
      case EP_FOUND: snprintf(t, sizeof t, "Encontré buen material en %s.", d); break;
      case EP_EXPLOSION: snprintf(t, sizeof t, "Un coche voló por los aires en %s.", d); break;
      case EP_ESCAPED: snprintf(t, sizeof t, "Me libré de %s por los pelos.", w); break;
      default: snprintf(t, sizeof t, "Con %s cubriendo voy tranquilo.", w); break;
    }
  } else if (now - b.hurtT < 30 && b.hp < 60) snprintf(t, sizeof t, like > 20 ? "%s, estás herido. Deja que mire eso." : "Tienes mala cara, %s.", nameOf(j));
  else if (sq_[a.squad].rival && !inZone(a.p)) snprintf(t, sizeof t, "El campo se cierra. Hay que moverse.");
  else if (f < .72f) snprintf(t, sizeof t, "%s", PLACE[(int)city->district(a.p.x, a.p.z)]);
  else if (like < -20) snprintf(t, sizeof t, "Tú a lo tuyo, %s.", nameOf(j));
  else snprintf(t, sizeof t, "%s", LINES[(int)a.mind][rng.i(5)]);
  say(i, t);
  a.talk = (int16_t)j, b.talk = (int16_t)i, a.says = b.says = 1;
  bond(i, j, a.mind == Mind::Reserved ? 1 : 3), bond(j, i, b.mind == Mind::Wary ? 0 : 2);
  episode(j, EP_TALKED, i);
  a.joy = (uint8_t)std::min(255, a.joy + 10), b.stress = (uint8_t)(b.stress * 3 / 4);
}
void World::say(int i, const char* t) {
  Actor& a = a_[i];
  a.sayT = now;
  if (attract) return;
  const float d = sqrtf(dist2(a.p, a_[follow].p));
  if (d < 26 && (now - subT > 2.2f || d < 8)) snprintf(subtitle, sizeof subtitle, "%s", t), snprintf(subName, sizeof subName, "%s", nameOf(i)), subT = now;
  if (snd && d < 30) snd->at(SFX_VOICE0 + (a.voice & 3), a.p + V3{0, 1.6f, 0}, .8f, .82f + (float)(a.voice >> 2) / 160);
}

// ---- Navegacion --------------------------------------------------------------------------------------------------------
void World::route(int i, int dest) {
  Actor& a = a_[i];
  dest = std::clamp(dest, 0, city->nNode - 1);
  // Si el camino empieza por una calle que se sabe cortada, prueba con otro destino de la misma zona
  auto cut = [&](int d) { int n = a.node; for (int h = 0; h < 3 && n != d; ++h) { const int k = city->nextHop(n, d); if (k >= city->node_[n].narms) return false; const City::Arm& m = city->arm(city->node_[n], k); if (edgeBad_[m.edge] > now) return true; n = city->other(m.edge, n); } return false; };
  if (cut(dest)) {
    ++stats.reroutes;
    const Node& z = city->node_[dest];
    for (int t = 0; t < 24; ++t) { const int d = (int)(rng.u() % (uint32_t)city->nNode); const Node& q = city->node_[d]; if ((hypotf(q.x - z.x, q.z - z.z) < 260 || t > 16) && !cut(d)) { dest = d; break; } }
  }
  a.dest = (int16_t)dest;
}
// Avanza por la acera hacia `dest`. Devuelve false al llegar. Deja en `way` el punto a unos metros
bool World::walkRoute(int i, float ahead) {
  Actor& a = a_[i];
  const Edge* e = city->edge_ + a.edge;
  float s = a.s;
  // Donde esta de verdad dentro del tramo
  {
    float yaw;
    const Point q = city->at(*e, s, &yaw);
    const V3 f = fwd(yaw);
    s = clampf(s + (a.p.x - q.x) * f.x + (a.p.z - q.z) * f.z, 0, e->len), a.s = s;
  }
  const bool up = e->b == a.node;
  const float r = minF2(city->node_[a.node].r * .6f + 2, e->len * .45f), left = up ? e->len - s : s;
  if (left < r + 1.5f) {  // cruce: elige el siguiente tramo
    if (a.node == a.dest) return false;
    const int k = city->nextHop(a.node, a.dest);
    const Node& n = city->node_[a.node];
    if (k >= n.narms) return false;
    const City::Arm& m = city->arm(n, k);
    const Edge& q = city->edge_[m.edge];
    const int next = city->other(m.edge, a.node);
    // La acera que quede mas a mano al otro lado del cruce
    const float s0 = m.end ? q.len - minF2(q.len * .4f, n.r * .6f + 3) : minF2(q.len * .4f, n.r * .6f + 3);
    const V3 l = onEdge(q, s0, 1, a.voice), g = onEdge(q, s0, -1, a.voice);
    a.side = dist2(l, a.p) < dist2(g, a.p) ? 1 : -1;
    a.edge = (int16_t)m.edge, a.node = (int16_t)next, a.s = s0, e = city->edge_ + a.edge, s = s0;
    a.way = onEdge(*e, s, a.side, a.voice);
    return true;
  }
  a.way = onEdge(*e, clampf(s + (up ? ahead : -ahead), 0, e->len), a.side, a.voice);
  return true;
}
static bool open2(int i, int j) {  // celda de 2 m por la que se puede pasar, contando interiores
  const uint8_t g = city->cellAt(i, j);
  if (g == G_WATER || g == G_ROCK) return false;
  const float x = (float)i * 2 + 1, z = (float)j * 2 + 1;
  if (g != G_BUILDING) {
    // pegado a una pared la celda sigue libre: solo se mira de verdad junto a edificios
    if (city->cellAt(i + 1, j) != G_BUILDING && city->cellAt(i - 1, j) != G_BUILDING && city->cellAt(i, j + 1) != G_BUILDING && city->cellAt(i, j - 1) != G_BUILDING) return true;
  }
  return !city->blocked(x, z, city->terrain(x, z) + .1f, .36f);
}
bool World::localPath(int i, V3 to) {  // A* en una ventana de 64 x 64 celdas
  if (pathBudget_ <= 0) return false;
  --pathBudget_, ++stats.paths;
  Actor& a = a_[i];
  const int N = 64, ox = (int)((a.p.x + to.x) / 4) - N / 2, oz = (int)((a.p.z + to.z) / 4) - N / 2;
  const int sx = (int)a.p.x / 2 - ox, sz = (int)a.p.z / 2 - oz;
  int gx = (int)to.x / 2 - ox, gz = (int)to.z / 2 - oz;
  if (sx < 1 || sz < 1 || sx >= N - 1 || sz >= N - 1) return false;
  gx = std::clamp(gx, 1, N - 2), gz = std::clamp(gz, 1, N - 2);
  uint16_t* cost = (uint16_t*)open_;
  uint8_t* from = open_ + N * N * 2;
  uint16_t *heap = (uint16_t*)(open_ + N * N * 4), *key = (uint16_t*)(open_ + N * N * 6);
  memset(cost, 0xFF, (size_t)(N * N * 2));
  // Lo que se mueve o se planta en medio: vehiculos y mobiliario grande. cost 0 = cerrada
  auto stamp = [&](float x, float z, float c, float s, float hw, float hl) {
    const float r = sqrtf(hw * hw + hl * hl);
    for (int Z = std::max(0, (int)((z - r) / 2) - oz); Z <= std::min(N - 1, (int)((z + r) / 2) - oz); ++Z)
      for (int X = std::max(0, (int)((x - r) / 2) - ox); X <= std::min(N - 1, (int)((x + r) / 2) - ox); ++X) {
        const float dx = (float)(X + ox) * 2 + 1 - x, dz = (float)(Z + oz) * 2 + 1 - z, u = c * dx - s * dz, v = s * dx + c * dz;
        if (fabsf(u) < hw && fabsf(v) < hl && !(X == sx && Z == sz) && !(X == gx && Z == gz)) cost[Z * N + X] = 0;
      }
  };
  for (int k = 0; k < nNearCar; ++k) { const Vehicle& q = car_[nearCar_[k]]; if (q.state == Traffic::Free || fabsf(q.speed) > 3) continue; const auto [qs, qc] = sinCos(q.yaw); stamp(q.p.x, q.p.z, qc, qs, kCar[(int)q.kind].width / 2 + .75f, kCar[(int)q.kind].length / 2 + .75f); }
  {
    uint32_t list[96];
    const int np = propsNear((a.p + to) * .5f, 46, list, 96);
    for (int k = 0; k < np; ++k) { const Prop& q = city->prop_[list[k]]; const float r = kProp[q.kind].radius * q.scale * (1 / 64.f); if (r < .45f) continue; const auto [qs, qc] = sinCos(q.yaw * (2 * PI / 256)); const bool box = (PropKind)q.kind == PropKind::Container; stamp(q.x * (1 / 32.f), q.z * (1 / 32.f), qc, qs, (box ? 1.22f : r) + .5f, (box ? 3.03f : r) + .5f); }
  }
  int nh = 0;
  auto h = [&](int c) { const int dx = abs(c % N - gx), dz = abs(c / N - gz); return (uint16_t)(10 * std::max(dx, dz) + 4 * std::min(dx, dz)); };
  auto push = [&](int c, uint16_t k) { if (nh >= N * N - 1) return; int q = nh++; while (q && key[heap[(q - 1) / 2]] > k) heap[q] = heap[(q - 1) / 2], q = (q - 1) / 2; heap[q] = (uint16_t)c, key[c] = k; };
  auto pop = [&]() { const int c = heap[0], l = heap[--nh]; int q = 0; for (;;) { int m = 2 * q + 1; if (m >= nh) break; if (m + 1 < nh && key[heap[m + 1]] < key[heap[m]]) ++m; if (key[heap[m]] >= key[l]) break; heap[q] = heap[m], q = m; } heap[q] = (uint16_t)l; return c; };
  const int S = sz * N + sx, G = gz * N + gx;
  cost[S] = 0, from[S] = 8, push(S, h(S));
  int best = S, bh = h(S), steps = 0;
  static const int8_t DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  while (nh && steps++ < 900) {
    const int c = pop();
    if (c == G) { best = c; break; }
    if (h(c) < bh) bh = h(c), best = c;
    const int x = c % N, z = c / N;
    for (int d = 0; d < 8; ++d) {
      const int X = x + DX[d], Z = z + DZ[d], n = Z * N + X;
      if (X < 0 || Z < 0 || X >= N || Z >= N) continue;
      const int k = cost[c] + (d < 4 ? 10 : 14);
      if (k >= cost[n]) continue;
      if (!open2(X + ox, Z + oz) || (d >= 4 && (!open2(x + ox + DX[d], z + oz) || !open2(x + ox, z + oz + DZ[d])))) { cost[n] = 0; continue; }
      cost[n] = (uint16_t)k, from[n] = (uint8_t)d, push(n, (uint16_t)std::min(65000, k + h(n)));
    }
  }
  if (best == S) return false;
  int slot = a.path;
  if (slot < 0 || path_[slot].owner != i) { slot = -1; for (int q = 0; q < kPaths; ++q) if (path_[q].owner == i || path_[q].n == 0 || a_[path_[q].owner].path != q || a_[path_[q].owner].tier != Tier::Near) { slot = q; break; } }
  if (slot < 0) slot = (int)(rng.u() % kPaths);
  // De atras adelante, guardando solo los giros
  int16_t turns[200];
  int nt = 0, c = best, last = -1;
  while (c != S && nt < 199) { const int d = from[c]; if (d != last) turns[nt++] = (int16_t)c, last = d; c = (c / N - DZ[d]) * N + (c % N - DX[d]); }
  Path& p = path_[slot];
  p.owner = (int16_t)i, p.at = 0, p.n = std::min(nt, 14);
  for (int q = 0; q < p.n; ++q) { const int w = turns[nt - 1 - q]; p.p[q] = {(float)(w % N + ox) * 2 + 1, 0, (float)(w / N + oz) * 2 + 1}; p.p[q].y = city->ground(p.p[q].x, p.p[q].z, a.p.y + 1); }
  if (best == G && p.n == nt && !city->blocked(to.x, to.z, to.y, .3f)) p.p[p.n - 1] = to;
  a.path = (int16_t)slot;
  return true;
}
bool World::freeStep(V3 p, V3 d, float dist) const {
  const V3 q{p.x + d.x * dist, p.y, p.z + d.z * dist};
  if (city->blocked(q.x, q.z, p.y + .05f, kBody * .9f)) return false;
  V3 c = q;
  return !carHit(c, kBody);
}
// Recuperacion por pasos: rodear, cambiar de lado, dar la calle por cortada y, solo si nadie mira, volver a la acera
void World::unstick(int i) {
  Actor& a = a_[i];
  ++stats.unstuck;
  a.slide = (int8_t)-a.slide;
  if (a.act == Act::Fight || a.act == Act::Cover) { a.path = -1, a.tacT = 0, a.wantPath = 0; if (a.fails < 4) return; }  // en combate, otra idea
  if (a.fails <= 1) { a.path = -1, a.wantPath = 1; return; }
  if (a.fails == 2) {
    a.path = -1, a.wantPath = 1, a.side = (int8_t)-a.side;
    for (float t : {1.6f, -1.6f, 2.5f, -2.5f, 3.1f}) { const V3 d = fwd(a.yaw + t * (float)a.slide); if (freeStep(a.p, d, 1.2f) && freeStep(a.p, d, 2.4f)) { a.way = a.p + d * 3.5f; break; } }
    return;
  }
  if (a.fails == 3) {
    a.path = -1, a.wantPath = 0;
    if (a.act == Act::Travel || a.act == Act::Regroup) {  // por aqui no se pasa: media vuelta y otra ruta. Los demas tampoco lo intentaran
      edgeBad_[a.edge] = now + 25;
      const Edge& e = city->edge_[a.edge];
      a.node = a.node == e.a ? e.b : e.a;
      Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
      if (q && q->lead == i) q->planT = -1e3f, q->dest = -1;
      route(i, a.dest == a.node ? (int)(rng.u() % (uint32_t)city->nNode) : a.dest);
    } else a.act = Act::Travel, a.actT = now, a.prop = -1, a.target = -1;  // lo que buscaba no merece la pena
    return;
  }
  a.fails = 2;
  if (!attract && a_[follow].alive && dist2(a.p, a_[follow].p) < 60 * 60 && see(a_[follow].p + V3{0, 1.6f, 0}, a.p + V3{0, 1, 0})) return;
  float s;
  const int e = city->nearestEdge(a.p, &s);
  a.edge = (int16_t)e, a.s = s, a.node = city->edge_[e].b, a.p = a.was = onEdge(city->edge_[e], s, a.side = 1, a.voice), a.fails = 0, a.path = -1, a.wantPath = 0;
}
void World::goTo(int i, V3 to, float speed, float dt) {
  Actor& a = a_[i];
  const float d = sqrtf(dist2(a.p, to));
  if (a.path < 0 && d > 2.2f && a.tier == Tier::Near && ((tick_ + (uint32_t)i) % 11) == 0) {  // ¿se llega en linea recta?
    const V3 u{(to.x - a.p.x) / d, 0, (to.z - a.p.z) / d};
    if (city->ray(a.p + V3{0, .7f, 0}, u, minF2(d, 40), nullptr)) a.wantPath = 1;
  }
  if (a.wantPath && a.tier == Tier::Near && pathBudget_ > 0) a.wantPath = 0, localPath(i, to);
  steer(i, to, speed, dt);
}
void World::steer(int i, V3 to, float speed, float dt) {
  Actor& a = a_[i];
  if (a.path >= 0) {  // siguiendo una ruta local
    Path& p = path_[a.path];
    if (p.owner != i) a.path = -1;
    else {
      while (p.at < p.n && dist2(a.p, p.p[p.at]) < 1.1f) ++p.at;
      if (p.at >= p.n) p.n = 0, a.path = -1;
      else to = p.p[p.at];
    }
  }
  V3 d{to.x - a.p.x, 0, to.z - a.p.z};
  const float l = sqrtf(d.x * d.x + d.z * d.z);
  if (l < .35f) speed = 0;
  else d = d * (1 / l);
  a.wish = speed * minF2(1, .35f + l * .5f);
  const bool near = a.tier == Tier::Near;
  // Mira un paso por delante: si da a una pared, un coche o un objeto, toma el hueco mas cercano por el lado que ya llevaba
  if (speed > .3f && l > .5f && (near || ((tick_ + (uint32_t)i) & 1))) {
    const float ahead = minF2(l, .55f + speed * .22f);
    if (!freeStep(a.p, d, ahead)) {
      static const float T[7] = {.55f, -.55f, 1.1f, -1.1f, 1.75f, -1.75f, 2.5f};
      const float yaw = atan2f(d.x, d.z);
      bool found = false;
      for (int k = 0; k < (near ? 7 : 4) && !found; ++k) { const V3 e = fwd(yaw + T[k] * (float)a.slide); if (freeStep(a.p, e, ahead * .9f)) { d = e, found = true; if (T[k] < 0) a.slide = (int8_t)-a.slide; } }
      if (!found) a.wish *= .4f;
      if (a.path < 0 && near) a.wantPath = 1;
    }
  }
  // Los vehiculos que vienen: se quita de su trayectoria. Uno a punto de estallar: lejos
  V3 push_{0, 0, 0};
  for (int q = 0; q < nNearCar && a.tier != Tier::Far; ++q) {
    const Vehicle& k = car_[nearCar_[q]];
    const V3 e{a.p.x - k.p.x, 0, a.p.z - k.p.z};
    const float m = e.x * e.x + e.z * e.z;
    if (m > 324 || k.state == Traffic::Free) continue;
    const V3 f = fwd(k.yaw);
    const float along = e.x * f.x + e.z * f.z, side = e.x * f.z - e.z * f.x, sp = fabsf(k.speed);
    if (k.fuse > 0 && m < 120) push_ = push_ + e * (9 / maxF2(m, 1)), a.wish = maxF2(a.wish, kRun);
    else if (sp > 2 && along * (k.speed > 0 ? 1.f : -1.f) > 0 && fabsf(along) < 4 + sp * 1.1f && fabsf(side) < 2.4f) push_ = push_ + V3{f.z, 0, -f.x} * (side > 0 ? 4.2f : -4.2f), a.wish = maxF2(a.wish, 4.2f);
  }
  // Sin amontonarse: en marcha se dejan sitio y, en combate, se abren para no ser un solo blanco
  if (near && a.act != Act::Cover) {
    const float room = a.target >= 0 ? 2.6f : 1.2f;
    for (int q = 0; q < nNear; ++q) {
      const Actor& b = a_[near_[q]];
      const float x = a.p.x - b.p.x, z = a.p.z - b.p.z, m = x * x + z * z;
      if (near_[q] == i || m > room * room || m < 1e-4f || !b.alive || b.car >= 0 || fabsf(a.p.y - b.p.y) > 1.5f) continue;
      const float r = sqrtf(m), k = (room - r) / room * 2.6f / r;
      push_.x += x * k, push_.z += z * k;
    }
    if (a.wish < 1.2f && push_.x * push_.x + push_.z * push_.z > .5f) a.wish = 1.2f;
  }
  V3 want = d * a.wish + push_;
  const float w = sqrtf(want.x * want.x + want.z * want.z), top = maxF2(a.wish, .6f);
  if (w > top) want = want * (top / w);
  const float acc = minF2(1, dt * (speed > 3 ? 7 : 6));
  a.v.x += (want.x - a.v.x) * acc, a.v.z += (want.z - a.v.z) * acc;
  const V3 old = a.p;
  a.p.x += a.v.x * dt, a.p.z += a.v.z * dt;
  if (a.tier != Tier::Far) {
    V3 n{0, 0, 0};
    if (city->collide(a.p, kBody, 1.7f, &n)) { const float k = a.v.x * n.x + a.v.z * n.z; if (k < 0) a.v.x -= n.x * k, a.v.z -= n.z * k; }  // resbala por la pared en vez de empujarla
    if (carHit(a.p, kBody, -1, &n)) { const float k = a.v.x * n.x + a.v.z * n.z; if (k < 0) a.v.x -= n.x * k, a.v.z -= n.z * k; }
  }
  const float g = city->ground(a.p.x, a.p.z, a.p.y + .3f);
  a.p.y += (g - a.p.y) * minF2(1, dt * 14);
  const float step = sqrtf(dist2(a.p, old)), moved = step / maxF2(dt, .001f);
  a.speed += (moved - a.speed) * minF2(1, dt * 9);
  a.phase += step * stride(a.speed) * (a.crouch ? 1.5f : 1);
  if (a.speed > .3f && !a.aiming) a.yaw = turn(a.yaw, atan2f(a.v.x, a.v.z), dt * (a.speed > 3 ? 9 : 6));
  // Avance de verdad, no pasos: quien va y viene en el sitio tambien esta atascado
  a.probeT += dt, a.loopT += dt, a.loopD += step;
  if (l > .8f) a.want += a.wish * dt;
  if (a.probeT >= .9f) {
    const float net = sqrtf(dist2(a.p, a.was)), least = a.act == Act::Fight ? .12f : .35f;
    if (a.want > .5f && net < a.want * least) ++a.fails, unstick(i);
    else if (a.fails && net > a.want * .6f) --a.fails;
    a.was = a.p, a.want = 0, a.probeT = 0;
  }
  if (a.loopT > 10) {  // diez segundos andando para no llegar a ningun sitio: cambia de objetivo
    if (a.loopD > 16 && dist2(a.p, a.loopP) < 25 && a.target < 0 && (a.act == Act::Travel || a.act == Act::Search || a.act == Act::Regroup)) {
      ++stats.loops, a.path = -1, a.act = Act::Travel, a.actT = now;
      if (a.squad >= 0 && sq_[a.squad].lead == i) sq_[a.squad].planT = -1e3f, sq_[a.squad].dest = -1;
      else route(i, (int)(rng.u() % (uint32_t)city->nNode));
    }
    a.loopP = a.p, a.loopT = a.loopD = 0;
  }
}
void World::separate() {  // si dos se solapan, cada uno cede la mitad. Los intermedios, por turnos
  auto apart = [&](int i, int k, bool both) {
    Actor &a = a_[i], &b = a_[k];
    if (!a.alive || !b.alive || a.car >= 0 || b.car >= 0 || fabsf(a.p.y - b.p.y) > 1.3f) return;
    float x = a.p.x - b.p.x, z = a.p.z - b.p.z, r = sqrtf(x * x + z * z);
    constexpr float D = .78f;
    if (r >= D) return;
    const float over = D - r;
    if (r < .02f) x = sinF((float)i), z = cosF((float)i), r = 1;   // justo encima: cada uno por su lado
    const float ka = k == 0 || b.stun > 0 || !both ? 1.f : i == 0 || a.stun > 0 ? .0f : .5f;
    a.p.x += x / r * over * ka, a.p.z += z / r * over * ka, b.p.x -= x / r * over * (both ? 1 - ka : 0), b.p.z -= z / r * over * (both ? 1 - ka : 0);
    if (ka > 0) city->collide(a.p, kBody, 1.7f);
    if (both && ka < 1) city->collide(b.p, kBody, 1.7f);
  };
  for (int q = 0; q < nNear; ++q) for (int k = q + 1; k < nNear; ++k) apart(near_[q], near_[k], true);
  for (int k = (int)(tick_ % 5); k < nMid; k += 5) { const int i = mid_[k]; if (a_[i].tier != Tier::Mid || !a_[i].alive) continue; int o = -1; around(a_[i].p, .7f, [&](int q) { if (q != i) o = q; }); if (o >= 0) apart(i, o, false); }
}

// ---- Objetos y vehiculos a mano ----
int World::freeCar(V3 p, float r) const {
  int b = -1;
  float d = r * r;
  for (int i = 0; i < nCars; ++i) { const Vehicle& c = car_[i]; if (c.state != Traffic::Parked || c.used || c.hp < 40 || c.fuse > 0) continue; const float e = dist2(c.p, p); if (e < d) d = e, b = i; }
  return b;
}
int World::nearestBag(V3 p, float r, int i) const {
  int b = -1;
  float d = r * r;
  for (int k = 0; k < kMaxBags; ++k) if (bag_[k].used && bag_[k].owner != -7 && bag_[k].seenBy != (uint8_t)(i & 255)) { const float e = dist2(bag_[k].p, p) + (bag_[k].p.y - p.y) * (bag_[k].p.y - p.y) * 4; if (e < d) d = e, b = k; }
  return b;
}
bool World::bestGun(Actor& a) {  // la mejor arma con municion; false si solo le quedan las manos
  auto usable = [&](int k) { return a.bag.gun[k] && (a.bag.mag[k] || a.bag.ammo[(int)kGun[a.bag.gun[k]].ammo]); };
  auto worth = [&](int k) { const GunInfo& g = kGun[a.bag.gun[k]]; return g.damage * g.pellets * (float)g.rpm * (g.cls == GunClass::Pistol ? .7f : 1); };
  const bool x = usable(0), y = usable(1);
  if (!x && !y) return a.bag.cur = 2, false;
  a.bag.cur = (uint8_t)(x && y ? (worth(1) > worth(0) ? 1 : 0) : y ? 1 : 0);
  return true;
}
void World::pickUp(int i, int b) {  // se queda con lo que mejora su equipo; el resto sigue en la bolsa
  Actor& a = a_[i];
  Loadout &l = bag_[b].l, &m = a.bag;
  bool got = false;
  for (int k = 0; k < 2; ++k) {
    if (!l.gun[k]) continue;
    const GunInfo& g = kGun[l.gun[k]];
    int slot = !m.gun[0] ? 0 : !m.gun[1] ? 1 : kGun[m.gun[0]].rarity <= kGun[m.gun[1]].rarity ? 0 : 1;
    if (!m.gun[slot] || g.rarity > kGun[m.gun[slot]].rarity) { std::swap(m.gun[slot], l.gun[k]), std::swap(m.mag[slot], l.mag[k]), std::swap(m.wear[slot], l.wear[k]), got = true; }
  }
  for (int k = 1; k < kAmmos; ++k) {
    const bool fits = (m.gun[0] && (int)kGun[m.gun[0]].ammo == k) || (m.gun[1] && (int)kGun[m.gun[1]].ammo == k);
    if (!fits || !l.ammo[k]) continue;
    const int n = std::min<int>(l.ammo[k], kAmmo[k].most - m.ammo[k]);
    if (n > 0) m.ammo[k] = (uint16_t)(m.ammo[k] + n), l.ammo[k] = (uint16_t)(l.ammo[k] - n), got = true;
  }
  for (int k = 0; k < SLOT_COUNT; ++k) if (l.tier[k] * 1000 + l.plate[k] > m.tier[k] * 1000 + m.plate[k]) std::swap(l.tier[k], m.tier[k]), std::swap(l.plate[k], m.plate[k]), got = true;
  const int md = std::min<int>(l.meds, 4 - m.meds);
  if (md > 0) m.meds = (uint8_t)(m.meds + md), l.meds = (uint8_t)(l.meds - md), got = true;
  if (l.credits) m.credits = (uint16_t)(m.credits + l.credits), l.credits = 0, got = true;
  if (l.melee > m.melee) std::swap(l.melee, m.melee), got = true;
  bag_[b].seenBy = (uint8_t)(i & 255);
  if (l.empty()) bag_[b].used = 0;
  if (got) episode(i, EP_FOUND, bag_[b].owner), a.joy = (uint8_t)std::min(255, a.joy + 20);
  bestGun(a);
}
void World::updateNear(int i, float dt) {
  Actor& a = a_[i];
  if (now >= a.thinkAt && a.stun <= 0) think(i), a.thinkAt = now + (a.target >= 0 ? .16f : .26f) + rng.f() * .06f;
  if (a.stun <= 0) combat(i, dt);
  moveActor(i, dt);
}
void World::updateMid(int i, float dt) {
  Actor& a = a_[i];
  if (now >= a.thinkAt && a.stun <= 0) think(i), a.thinkAt = now + .6f + rng.f() * .4f;
  if (a.stun <= 0) combat(i, dt);
  moveActor(i, dt);
}
void World::updateFar(int i, float dt) {  // sin rayos ni choques: avanza por la red y conserva todo lo demas
  Actor& a = a_[i];
  if (a.car >= 0) return moveActor(i, dt);
  Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
  a.fear = (uint8_t)maxF2(0, a.fear - 10 * dt), a.path = -1, a.aiming = a.crouch = a.fails = a.wantPath = 0, a.stun = 0, a.tactic = Tactic::None;
  if (a.target >= 0 && now - a.seen > 8) a.target = -1;
  if (a.act != Act::Travel && a.act != Act::Regroup) a.act = Act::Travel, a.actT = now;
  if (a.hp < 60 && a.bag.meds && a.target < 0) healNow(i);
  if (q && q->lead != i && q->lead >= 0 && a_[q->lead].alive && a_[q->lead].car < 0) {  // con su jefe
    const Actor& L = a_[q->lead];
    a.edge = L.edge, a.s = L.s, a.side = L.side, a.node = L.node, a.dest = L.dest;
    a.p = onEdge(city->edge_[a.edge], clampf(a.s + (float)(i & 3) * 1.4f - 2, 0, city->edge_[a.edge].len), a.side, a.voice), a.was = a.way = a.p;  // por la acera: tambien en los puentes
    return;
  }
  const bool rush = q && q->rival && !inZone(a.p);
  float left = dt * (rush ? kRun * .9f : q && q->mood == 1 ? 3.2f : 2.4f);
  a.speed = left / dt;
  for (int guard = 0; left > 0 && guard < 6; ++guard) {
    const Edge& e = city->edge_[a.edge];
    const bool up = e.b == a.node;
    const float to = up ? e.len - a.s : a.s;
    if (left < to) { a.s += up ? left : -left; left = 0; break; }
    left -= to;
    if (a.node == a.dest) { if (q && q->lead == i) q->planT = -1e3f; else route(i, (int)(rng.u() % (uint32_t)city->nNode)); a.s = up ? e.len : 0; break; }
    const int k = city->nextHop(a.node, a.dest);
    if (k >= city->node_[a.node].narms) { a.dest = a.node; break; }
    const City::Arm& m = city->arm(city->node_[a.node], k);
    a.node = (int16_t)city->other(m.edge, a.node), a.edge = (int16_t)m.edge, a.s = m.end ? city->edge_[m.edge].len : 0;
  }
  a.p = a.was = a.way = onEdge(city->edge_[a.edge], a.s, a.side, a.voice);
  // Equipo por el camino: solo lo que hay de verdad en cajas y bolsas cercanas
  if (rng.f() < .35f * kTuning[(int)rules.level].loot) { const int b = nearestBag(a.p, 40, i); if (b >= 0) pickUp(i, b); }
}
// Encuentro lejos del jugador: las mismas armas, municion, armadura y vida, resuelto por estadistica
void World::squadFight(int si) {
  Squad& q = sq_[si];
  if (!q.n || q.lead < 0 || !a_[q.lead].alive || a_[q.lead].tier != Tier::Far) return;
  const V3 at = a_[q.lead].p;
  int foe = -1;
  float d = 75 * 75;
  around(at, 75, [&](int k) { const Actor& b = a_[k]; if (b.tier == Tier::Far && b.alive && enemies(q.lead, k) && dist2(b.p, at) < d) d = dist2(b.p, at), foe = b.squad; });
  if (foe < 0 || foe == si) return;
  // Que esten cerca no basta: tienen que descubrirse
  if (now - q.contactT > 12 && rng.f() > (.05f + .07f * kMind[(int)a_[q.lead].mind].aggro) * (q.rival ? .42f : .34f)) return;
  if (rng.f() < .45f) { q.contactT = now - 20; return; }  // uno de los dos se retira
  q.contactT = now;
  ++stats.simFights;
  Squad* side[2] = {&q, sq_ + foe};
  const float dt = 2.4f;
  for (int s = 0; s < 2; ++s)
    for (int k = 0; k < side[s]->n; ++k) {
      const int i = side[s]->m[k];
      Actor& a = a_[i];
      if (!a.alive || !side[!s]->n) continue;
      const bool gun = bestGun(a);
      const GunInfo& g = kGun[(int)a.bag.held()];
      int shots = gun ? (int)(dt * minF2((float)g.rpm / 60, 5) * .45f) + 1 : 1;
      if (gun) { const int have = a.bag.mag[a.bag.cur] + a.bag.ammo[(int)g.ammo]; shots = std::min(shots, have); int use = shots; const int m = std::min<int>(use, a.bag.mag[a.bag.cur]); a.bag.mag[a.bag.cur] = (uint8_t)(a.bag.mag[a.bag.cur] - m), use -= m; a.bag.ammo[(int)g.ammo] = (uint16_t)(a.bag.ammo[(int)g.ammo] - use); }
      const float hit = (.42f + (float)a.skill * .003f) * (gun ? 1 : .3f);
      for (int n = 0; n < shots; ++n) {
        if (rng.f() > hit) continue;
        const int t = side[!s]->m[rng.i(side[!s]->n)];
        if (!a_[t].alive) continue;
        hurt(t, g.damage * (float)std::max<int>(1, g.pellets / 3), rng.f() < .07f ? 1 : rng.f() < .3f ? 2 : 0, i, {0, 0, 1}, g.pierce);
      }
    }
  front_[q.faction % kFactions] = {at, now}, front_[side[1]->faction % kFactions] = {at, now};
  if (rng.f() < .5f) noise(at, 150, q.lead, 1);
}

// ---- Niveles y casillas ------------------------------------------------------------------------------------------------------------------
void World::bins() {
  memset(bin_, 0xFF, sizeof bin_);
  for (int i = nActors - 1; i >= 0; --i) {
    if (!a_[i].alive) continue;
    const int k = std::clamp((int)a_[i].p.z >> 6, 0, 31) * 32 + std::clamp((int)a_[i].p.x >> 6, 0, 31);
    binNext_[i] = bin_[k], bin_[k] = (int16_t)i;
  }
}
void World::tiers(V3 f) {
  struct N { float d; int16_t i; } n[64];
  int c = 0;
  int aim = 0;
  memset(aimed_, 0, sizeof aimed_);
  stats.near = stats.mid = stats.far = stats.crowd = 0, nMid = nFallen = 0;
  for (int i = attract; i < nActors; ++i) if (!a_[i].alive && a_[i].act == Act::Down && now - a_[i].actT < 22 && nFallen < 64 && dist2(a_[i].p, f) < 140 * 140) fallen_[nFallen++] = (int16_t)i;
  for (int i = 1; i < nActors; ++i) {
    Actor& a = a_[i];
    const float d = dist2(a.p, f);
    if (!a.alive) { if (d > 110 * 110) a.tier = Tier::Far; continue; }
    if (a.p.y < -1.5f && a.car < 0 && city->cell(a.p.x, a.p.z) == G_WATER) { float s; if (const int e = city->nearestEdge(a.p, &s); e >= 0) a.edge = (int16_t)e, a.s = s, a.p = a.was = a.way = onEdge(city->edge_[e], s, a.side, a.voice), ++stats.unstuck; }  // ha caido al agua: vuelve a la calle
    stats.crowd += d < 230 * 230 && a.car < 0, aimed_[a.target >= 0 ? a.target : kMaxActors] += a.target >= 0 && now - a.seen < 2.5f, aim += a.target == 0 && now - a.seen < 2.5f && a.act != Act::Flee;
    const bool mate = a.squad == a_[0].squad && !attract;
    if (d < 85 * 85 || mate) {
      a.tier = Tier::Mid;
      const float k = mate ? 0 : d;
      if (c < 64) n[c++] = {k, (int16_t)i};
      else { int w = 0; for (int q = 1; q < 64; ++q) if (n[q].d > n[w].d) w = q; if (k < n[w].d) n[w] = {k, (int16_t)i}; }
    } else {
      const Tier t = d < 250 * 250 ? Tier::Mid : Tier::Far;
      if (t != Tier::Far && a.tier == Tier::Far) a.thinkAt = now + rng.f() * .5f;
      a.tier = t;
    }
    ++(a.tier == Tier::Far ? stats.far : stats.mid);
    if (a.tier == Tier::Mid) mid_[nMid++] = (int16_t)i;
  }
  aimers_ = aim, nNearCar = 0;
  for (int k = 0; k < nCars && nNearCar < 48; ++k) if (car_[k].state != Traffic::Free && dist2(car_[k].p, f) < 150 * 150) nearCar_[nNearCar++] = (int16_t)k;
  std::sort(n, n + c, [](const N& x, const N& y) { return x.d < y.d; });
  nNear = 0;
  if (!attract) near_[nNear++] = 0;
  for (int i = 0; i < c && nNear < kNear; ++i) near_[nNear++] = n[i].i, a_[n[i].i].tier = Tier::Near, ++stats.near, --stats.mid;
}
}  // namespace nr
