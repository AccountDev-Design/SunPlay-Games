// Poblacion: identidad, percepcion, memoria, decisiones, escuadrones y navegacion.
#include <algorithm>
#include <cstdio>
#include "world.h"
#include "sfx.h"
namespace nr {
const char* const kMindName[(int)Mind::Count] = {"Tranquilo", "Impulsivo", "Analítico", "Sociable", "Desconfiado", "Leal", "Competitivo", "Reservado"};
const char* const kLevelName[(int)Level::Count] = {"Recruit", "Operative", "Veteran", "Elite", "Nightmare"};
const char* const kActName[(int)Act::Count] = {"Quieto", "Camina", "Conversa", "Recoge", "Persigue", "Combate", "Se cubre", "Huye", "Se cura", "Busca", "Va al coche", "En vehículo", "Caído", "Se protege", "Sentado", "Usa algo", "Se reagrupa", "Vigila"};
// miss: fallos de base; react: segundos hasta disparar; range: alcance de la vista; share: cuanto tarda el aviso
// al escuadron; flank, cover: con que frecuencia rodea y se cubre; burst: disparos por rafaga; loot: ansia de equipo
const Tuning kTuning[(int)Level::Count] = {{.345f, 1.15f, .72f, 3.0f, .05f, .25f, .7f, .5f}, {.32f, .85f, .86f, 2.0f, .20f, .45f, .85f, .7f}, {.29f, .62f, 1.0f, 1.2f, .40f, .65f, 1, .85f}, {.26f, .45f, 1.1f, .7f, .62f, .80f, 1.15f, 1}, {.23f, .32f, 1.2f, .35f, .80f, .92f, 1.3f, 1}};
struct MindInfo { float brave, cover, talk, roam, share, miss, aggro; };   // caracter: 0,5 = normal
static const MindInfo kMind[(int)Mind::Count] = {{.55f, .6f, .5f, .5f, .6f, -.02f, .4f}, {.85f, .15f, .5f, .8f, .4f, .05f, .95f}, {.5f, .85f, .3f, .4f, .8f, -.04f, .45f}, {.45f, .5f, 1.f, .6f, .9f, .01f, .35f},
                                                 {.4f, .8f, .15f, .35f, .3f, 0, .5f}, {.7f, .5f, .6f, .4f, 1.f, 0, .5f}, {.8f, .3f, .4f, .75f, .5f, -.01f, .85f}, {.5f, .7f, .1f, .5f, .4f, -.02f, .4f}};
static const char* const NAMES[96] = {"Ada", "Kaito", "Mara", "Iker", "Noor", "Bruno", "Yuki", "Tessa", "Darío", "Lena", "Omar", "Zoe", "Hugo", "Mei", "Raúl", "Ivy", "Teo", "Nadia", "Kenji", "Sol", "Axel", "Vera", "Milo", "Irina", "Leo", "Aiko", "Bastian", "Cleo", "Dante", "Elsa", "Fausto", "Greta",
                                      "Hana", "Ivo", "Jade", "Kira", "Luca", "Mina", "Nico", "Olga", "Pau", "Quim", "Rita", "Saúl", "Tina", "Ugo", "Valeria", "Wen", "Ximena", "Yago", "Zaira", "Abel", "Berta", "Ciro", "Dalia", "Eloy", "Fara", "Gael", "Helga", "Ian", "Juno", "Kai", "Lía", "Marco",
                                      "Nerea", "Oto", "Petra", "Rex", "Sara", "Taro", "Uma", "Víctor", "Wanda", "Xavi", "Yara", "Zeno", "Alma", "Boris", "Carla", "Dimas", "Esther", "Félix", "Gala", "Héctor", "Inés", "Jonás", "Karen", "Lucio", "Moira", "Nilo", "Orla", "Pablo", "Reina", "Simón", "Tara", "Vico"};
bool Loadout::empty() const { for (int i = 0; i < 2; ++i) if (gun[i]) return false; for (uint16_t a : ammo) if (a) return false; for (uint8_t t : tier) if (t) return false; return !meds && !stims && !credits && melee < 1; }
const char* World::nameOf(int i) const { return i == 0 ? "Tú" : a_[i].role == Role::Boss ? "REQUIEM-0" : NAMES[a_[i].name % 96]; }
bool see(V3 a, V3 b) { return city->sees(a, b); }
bool World::enemies(int a, int b) const {
  const Actor &x = a_[a], &y = a_[b];
  if (friends(a, b) || !x.alive || !y.alive || (attract && (!a || !b))) return false;
  if (x.squad < 0 || y.squad < 0) return false;  // sin escuadron no hay bando
  const bool ha = sq_[x.squad].hostile, hb = sq_[y.squad].hostile;
  if (rules.mode != Mode::LastSquad && a && b && (sq_[x.squad].color == sq_[y.squad].color)) return false;  // en los demas modos, dos bandos
  return ha && hb;
}
int World::alliesAlive() const { int n = 0; for (int i = 1; i < nActors; ++i) n += a_[i].alive && a_[i].squad == a_[0].squad; return n; }

// ---- Creacion ---------------------------------------------------------------------------------------
const char* World::create() {
  a_ = bigNew<Actor>(kMaxActors), sq_ = bigNew<Squad>(kMaxSquads), car_ = bigNew<Vehicle>(kMaxCars), bag_ = bigNew<Bag>(kMaxBags), fx_ = bigNew<Puff>(kMaxFx);
  binNext_ = bigNew<int16_t>(kMaxActors), mid_ = bigNew<int16_t>(kMaxActors), path_ = bigNew<Path>(kPaths), open_ = bigNew<uint8_t>(64 * 64 * 12), anims_ = bigNew<AnimMem>(48), turn_ = bigNew<Turn>(kMaxCars);
  return a_ && sq_ && car_ && bag_ && fx_ && binNext_ && mid_ && path_ && open_ && anims_ && turn_ ? nullptr : "no hay memoria para la partida";
}
void World::outfit(Actor& a, uint32_t s) {
  a.look = {(uint8_t)(a.role == Role::Operator && (s >> 3 & 3) == 0 ? 6 + (s >> 5 & 1) : hash(s, 1) % 6), (uint8_t)(hash(s, 2) % 6), (uint8_t)(hash(s, 3) % 8), (uint8_t)(hash(s, 4) % 14), (uint8_t)(hash(s, 5) % 8), (uint8_t)(hash(s, 6) % 4)};
  a.name = (uint8_t)(hash(s, 7) % 96), a.voice = (uint8_t)(hash(s, 8) & 255);
}
void World::equip(Actor& a, uint32_t seed, int q) {  // q 0 nada .. 5 de elite
  Rng r(seed);
  Loadout& l = a.bag;
  l = Loadout{};
  l.cur = 2;
  if (q <= 0) return void(l.credits = (uint16_t)r.i(60));
  static const Gun T[5][8] = {{Gun::Glock17, Gun::P250, Gun::Usp, Gun::Glock17, Gun::M1911, Gun::Mp40, Gun::P250, Gun::Usp}, {Gun::Mp40, Gun::Mp5, Gun::Revolver, Gun::Pump, Gun::Ump45, Gun::M1911, Gun::Double, Gun::Mp40}, {Gun::Ak47, Gun::Ump45, Gun::Famas, Gun::G36, Gun::Pump, Gun::Mp5, Gun::M24, Gun::P90},
                              {Gun::M4a1, Gun::ScarL, Gun::Vector, Gun::Ak47, Gun::Dmr, Gun::Pulse, Gun::Famas, Gun::M24}, {Gun::Plasma, Gun::Awp, Gun::ScarL, Gun::Pulse, Gun::Vector, Gun::M4a1, Gun::Dmr, Gun::Blaster}};
  const int t = std::clamp(q - 1, 0, 4);
  l.gun[0] = (uint8_t)T[t][r.i(8)];
  if (t && r.f() < .55f) l.gun[1] = (uint8_t)T[0][r.i(8)];
  l.melee = (uint8_t)(r.f() < .25f + .1f * (float)t ? r.f() < .7f ? Gun::Knife : Gun::Baton : Gun::Fists);
  for (int i = 0; i < 2; ++i)
    if (l.gun[i]) {
      const GunInfo& g = kGun[l.gun[i]];
      l.mag[i] = (uint8_t)g.mag, l.wear[i] = (uint8_t)(55 + r.i(45));
      const AmmoInfo& m = kAmmo[(int)g.ammo];
      l.ammo[(int)g.ammo] = (uint16_t)std::min<int>(m.most, l.ammo[(int)g.ammo] + m.box * (1 + r.i(3)));
    }
  for (int i = 0; i < SLOT_COUNT; ++i) if (r.f() < .25f + .15f * (float)t) l.tier[i] = (uint8_t)std::clamp(t + r.i(2), 1, 5), l.plate[i] = (uint8_t)(kPlate[l.tier[i]] / (i ? 2 : 1));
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
int World::spawnSquad(V3 at, float r0, float r1, int size, int quality, bool hostile) {
  int si = -1;
  for (int i = 1; i < kMaxSquads; ++i) if (i >= nSquads || !sq_[i].n) { si = i; break; }
  if (si < 0) return -1;
  V3 p = at;
  if (!freeSpot(p, r0, r1)) return -1;
  Squad& q = sq_[si];
  q = Squad{};
  q.car = q.foe = q.dest = -1, q.hostile = hostile, q.color = hostile ? 2 : 1, q.size = 0;
  if (si >= nSquads) nSquads = si + 1;
  for (int k = 0; k < size; ++k) {
    int id = -1;
    for (int i = 1; i < kMaxActors; ++i) if (i >= nActors || (!a_[i].alive && now - a_[i].actT > 12 && a_[i].tier == Tier::Far)) { id = i; break; }
    if (id < 0) break;
    if (id >= nActors) nActors = id + 1;
    Actor& a = a_[id];
    a = Actor{};
    const uint32_t s = rng.u();
    a.role = Role::Operator, a.mind = (Mind)(s % 8), a.skill = (uint8_t)(30 + rng.i(60)), a.hp = 100, a.alive = 1, a.squad = (int16_t)si, a.car = a.target = a.talk = a.path = a.prop = -1;
    for (Bond& b : a.bond) b.who = -1;
    outfit(a, s), equip(a, s, quality);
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
  // Donde vive la gente: mas en el centro y el barrio rojo que en el monte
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
  auto actor = [&](Role r) -> int {
    if (nActors >= kMaxActors) return -1;
    Actor& a = a_[nActors];
    a = Actor{};
    const uint32_t s = rng.u();
    a.role = r, a.mind = (Mind)(s % 8), a.skill = (uint8_t)(20 + rng.i(75)), a.hp = 100, a.alive = 1, a.squad = a.car = a.target = a.talk = a.path = a.prop = -1, a.joy = (uint8_t)(80 + rng.i(90));
    for (Bond& b : a.bond) b.who = -1;
    outfit(a, s);
    a.thinkAt = rng.f() * .5f, a.phase = rng.f() * 6;
    return nActors++;
  };
  auto squad = [&](bool hostile) { Squad& q = sq_[nSquads]; q = Squad{}; q.car = q.foe = q.dest = q.lead = -1, q.hostile = hostile, q.color = (uint8_t)(hostile ? 2 + nSquads % 6 : 0), q.planT = rng.f() * 3; return nSquads++; };
  auto join = [&](int s, int a) { Squad& q = sq_[s]; a_[a].squad = (int16_t)s; if (q.n < 4) q.m[q.n++] = (int16_t)a; q.size = q.n; if (q.lead < 0) q.lead = (int16_t)a; };
  // Escuadron del jugador
  const int mine = squad(true);
  sq_[mine].color = 1;
  join(mine, 0);
  const bool solo = attract;
  for (int k = 0; k < rules.squad && !solo; ++k) {
    const int i = actor(Role::Operator);
    if (i < 0) break;
    Actor& a = a_[i];
    static const Mind M[3] = {Mind::Loyal, Mind::Analyst, Mind::Social};
    a.mind = M[k], a.skill = (uint8_t)(62 + 8 * k);
    V3 p = a_[0].p;
    freeSpot(p, 1.6f, 4), a.p = a.was = a.way = p, a.edge = (int16_t)city->nearestEdge(p, &a.s), a.side = 1, a.node = a.dest = (int16_t)city->edge_[a.edge].b;
    equip(a, rng.u(), 2 + rng.i(2));
    join(mine, i), bond(i, 0, 60);
  }
  // Rivales: solos, duos, trios y escuadras
  int left = rules.operators;
  while (left > 0 && nSquads < kMaxSquads - 90) {
    const float f = rng.f();
    const int n = std::min(left, rules.squad == 0 ? (f < .55f ? 1 : f < .8f ? 2 : f < .92f ? 3 : 4) : (f < .2f ? 1 : f < .45f ? 2 : f < .7f ? 3 : 4)), s = squad(true);
    int lead = -1;
    for (int k = 0; k < n; ++k) {
      const int i = actor(Role::Operator);
      if (i < 0) break;
      Actor& a = a_[i];
      if (lead < 0) anywhere(a, 150), lead = i;
      else { V3 p = a_[lead].p; freeSpot(p, 1.5f, 5), a.p = a.was = a.way = p, a.edge = a_[lead].edge, a.s = a_[lead].s, a.side = a_[lead].side, a.node = a_[lead].node, a.dest = a.node; }
      equip(a, rng.u(), 1 + (rng.f() < .35f) + (rng.f() < .1f));
      join(s, i);
      for (int q = 0; q < sq_[s].n - 1; ++q) bond(i, sq_[s].m[q], 30 + rng.i(40)), bond(sq_[s].m[q], i, 30 + rng.i(40));
    }
    left -= n;
    if (lead < 0) break;
  }
  // Civiles: gente suelta, parejas y grupos de amigos
  while (nActors < std::min<int>(rules.npcs + 1, kMaxActors) && nSquads < kMaxSquads) {
    const float f = rng.f();
    const int n = f < .5f ? 1 : f < .8f ? 2 : f < .93f ? 3 : 4, s = squad(false);
    int lead = -1;
    for (int k = 0; k < n && nActors < std::min<int>(rules.npcs + 1, kMaxActors); ++k) {
      const int i = actor(Role::Civilian);
      if (i < 0) break;
      Actor& a = a_[i];
      if (lead < 0) anywhere(a, 6), lead = i;
      else { V3 p = a_[lead].p; freeSpot(p, .9f, 2.5f), a.p = a.was = a.way = p, a.edge = a_[lead].edge, a.s = a_[lead].s, a.side = a_[lead].side, a.node = a_[lead].node, a.dest = a.node; }
      equip(a, rng.u(), rng.f() < .06f ? 1 : 0);
      join(s, i);
      for (int q = 0; q < sq_[s].n - 1; ++q) bond(i, sq_[s].m[q], 20 + rng.i(60)), bond(sq_[s].m[q], i, 20 + rng.i(60));
    }
    if (nSquads == kMaxSquads)  // sin mas grupos libres, el resto va por su cuenta
      while (nActors < std::min<int>(rules.npcs + 1, kMaxActors)) { const int i = actor(Role::Civilian); if (i < 0) break; anywhere(a_[i], 6), equip(a_[i], rng.u(), 0); }
  }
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
  const bool armed = a.role != Role::Civilian;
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
    const float s = v + (k == a.target ? .35f : 0) + (100 - b.hp) * .002f - .12f * (float)busy - (float)likes(i, k) * .002f + (b.target == i ? .3f : 0);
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
    if (fresh) a.react = now + (armed ? T.react : 2) * (1.35f - (float)a.skill * .006f) * rng.r(.8f, 1.25f) * (now - a.hurtT < 2 ? .5f : 1);
    a.target = (int16_t)best, a.seen = now, a.known = a_[best].p, a.sureness = 100;
    if (best == 0) a.sawPlayer = 1;
    remember(i, best, 0, a.known, 100);
    if (s && armed) {  // lo cuenta: los demas lo saben al cabo de un momento, no al instante
      if (now - s->spotT > 1) s->contactT = now + kTuning[(int)rules.level].share * (1.3f - kMind[(int)a.mind].share);
      s->foe = (int16_t)best, s->spot = a.known, s->spotT = now;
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
      if (!armed) { a.fear = (uint8_t)std::min(255, a.fear + (z.kind == 1 || z.kind == 3 ? 90 : 5)); if (z.kind) a.known = z.p, a.seen = maxF2(a.seen, now - 4); if (z.kind == 1) episode(i, EP_SAW_FIGHT, z.who); break; }
      if (z.kind == 2 || (z.kind == 1 && kMind[(int)a.mind].aggro < .45f && d > 70 && a.target < 0 && rng.f() < .6f)) continue;  // no todo ruido merece ir a mirar
      const float e = d * (z.kind == 0 ? .10f : .16f);
      a.known = z.p + V3{rng.r(-e, e), 0, rng.r(-e, e)}, a.target = z.who >= 0 && enemies(i, z.who) ? z.who : -1, a.sureness = (uint8_t)(z.kind == 0 ? 55 : 40), a.seen = now - 1.6f;
      remember(i, z.who, 1, a.known, a.sureness);
      if (a.act != Act::Fight && a.act != Act::Flee) a.act = Act::Search, a.actT = now;
      break;
    }
  // Lo que cuenta el escuadron
  if (s && armed && s->foe >= 0 && now - s->spotT < 9 && now > s->contactT && now - a.seen > 2 && a_[s->foe].alive) a.target = s->foe, a.known = s->spot, a.sureness = 60, a.seen = s->spotT, remember(i, s->foe, 2, s->spot, 60);
}

// ---- Conversaciones ------------------------------------------------------------------------------------------------
static const char* const LINES[(int)Mind::Count][5] = {
    {"Respira. Todo llega.", "Hoy la ciudad está casi en calma.", "No hace falta correr.", "Me gusta oír la lluvia en los tejados.", "Un paso detrás de otro."},
    {"¡Vamos ya, que me aburro!", "Si me empujan, empujo.", "Primero salto y luego miro.", "¿A qué esperamos?", "¡Eso lo arreglo yo en dos minutos!"},
    {"Tres salidas, dos cámaras. Anotado.", "Los números no mienten.", "Ese patrón se repite cada noche.", "Calculo un sesenta por ciento.", "Observa antes de moverte."},
    {"¿Conoces el bar de la esquina?", "¡Qué alegría verte entero!", "Luego os invito a unos fideos.", "Cuéntame, ¿cómo va todo?", "Aquí todo el mundo tiene una historia."},
    {"No me fío de esas luces.", "Alguien nos sigue, seguro.", "Baja la voz.", "Yo no firmaría nada con ellos.", "Demasiado silencio."},
    {"Yo voy donde vayáis.", "Nadie se queda atrás.", "Te debo una, no lo olvido.", "Juntos salimos de peores.", "Cuenta conmigo."},
    {"Apuesto a que llego antes.", "Yo ya voy por delante.", "Eso ha sido suerte.", "Voy a ser el último en pie.", "Mírame y aprende."},
    {"...", "Prefiero escuchar.", "Nada que contar.", "Ya veremos.", "Hm."}};
static const char* const PLACE[(int)District::Count] = {"Estas torres no dejan ver el cielo.", "Aquí una piscina vale más que mi barrio.", "En el Distrito Rojo todo tiene precio.", "Huele a soldadura y a sal.", "Desde arriba la ciudad parece dormida.", "En la Corporativa hasta el aire lleva logotipo."};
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
      case EP_SAW_FIGHT: snprintf(t, sizeof t, a.mind == Mind::Impulsive ? "Hubo tiros en %s. ¡Casi me meto!" : a.mind == Mind::Wary ? "Disparos en %s. Yo no vuelvo por allí." : "He oído disparos por %s.", d); break;
      case EP_HURT_BY: snprintf(t, sizeof t, "%s me dio de lleno. No se me olvida.", w); break;
      case EP_WON: snprintf(t, sizeof t, a.mind == Mind::Rival ? "Le gané a %s sin despeinarme." : "%s ya no molestará más.", w); break;
      case EP_LOST_FRIEND: snprintf(t, sizeof t, "Perdimos a %s en %s.", w, d); break;
      case EP_HELPED: snprintf(t, sizeof t, "%s me sacó de una buena.", w); break;
      case EP_FOUND: snprintf(t, sizeof t, "Encontré buen material en %s.", d); break;
      case EP_EXPLOSION: snprintf(t, sizeof t, "Un coche voló por los aires en %s.", d); break;
      case EP_ESCAPED: snprintf(t, sizeof t, "Me libré de %s por los pelos.", w); break;
      default: snprintf(t, sizeof t, "Hablé con %s. Buena gente.", w); break;
    }
  } else if (now - b.hurtT < 30 && b.hp < 60) snprintf(t, sizeof t, like > 20 ? "%s, estás herido. Deja que mire eso." : "Tienes mala cara, %s.", nameOf(j));
  else if (rules.mode == Mode::LastSquad && !inZone(a.p) && a.role == Role::Operator) snprintf(t, sizeof t, "El campo se cierra. Hay que moverse.");
  else if (f < .72f) snprintf(t, sizeof t, "%s", PLACE[(int)city->district(a.p.x, a.p.z)]);
  else if (like < -20) snprintf(t, sizeof t, "Contigo no tengo nada que hablar, %s.", nameOf(j));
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
void World::route(int i, int dest) { a_[i].dest = (int16_t)std::clamp(dest, 0, city->nNode - 1); }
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
void World::unstick(int i) {
  Actor& a = a_[i];
  ++stats.unstuck;
  if (a.stuck < 3.5f && localPath(i, a.way)) return;                    // primero, rodear
  if (a.stuck < 7) { a.path = -1, a.way = a.p + V3{rng.r(-6, 6), 0, rng.r(-6, 6)}, a.side = (int8_t)-a.side; return; }  // luego, probar otro lado
  // Ultimo recurso, solo si nadie lo ve: vuelve a la acera mas cercana
  if (a_[follow].alive && dist2(a.p, a_[follow].p) < 60 * 60 && see(a_[follow].p + V3{0, 1.6f, 0}, a.p + V3{0, 1, 0})) return;
  float s;
  const int e = city->nearestEdge(a.p, &s);
  a.edge = (int16_t)e, a.s = s, a.node = city->edge_[e].b, a.p = a.was = onEdge(city->edge_[e], s, a.side = 1, a.voice), a.stuck = 0, a.path = -1;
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
  // Espacio personal y coches
  V3 push_{0, 0, 0};
  if (a.tier == Tier::Near)
    for (int q = 0; q < nNear; ++q) {
      const int k = near_[q];
      if (k == i || a_[k].car >= 0) continue;
      const V3 e{a.p.x - a_[k].p.x, 0, a.p.z - a_[k].p.z};
      const float m = e.x * e.x + e.z * e.z;
      if (m < 1.2f && m > 1e-5f) { const float r = sqrtf(m); push_ = push_ + e * ((1.1f - r) * 2.4f / r); }
    }
  for (int c = 0; c < nCars && a.tier == Tier::Near; ++c) {
    const Vehicle& k = car_[c];
    if (k.state == Traffic::Free) continue;
    const V3 e{a.p.x - k.p.x, 0, a.p.z - k.p.z};
    const float m = e.x * e.x + e.z * e.z;
    if (m > 150) continue;
    const V3 f = fwd(k.yaw);
    const float along = e.x * f.x + e.z * f.z, side = e.x * f.z - e.z * f.x, sp = fabsf(k.speed);
    if (k.fuse > 0 && m < 120) push_ = push_ + e * (7 / m), a.wish = maxF2(a.wish, kRun);  // va a explotar: lejos
    else if (sp > 2 && along * (k.speed > 0 ? 1.f : -1.f) > 0 && fabsf(along) < 4 + sp * 1.1f && fabsf(side) < 2.2f) push_ = push_ + V3{f.z, 0, -f.x} * (side > 0 ? 3.2f : -3.2f), a.wish = maxF2(a.wish, 3.4f);  // se aparta de la trayectoria
    else if (m < 7.5f) push_ = push_ + e * (1.6f / maxF2(m, .3f));
  }
  V3 want = d * a.wish + push_;
  const float w = sqrtf(want.x * want.x + want.z * want.z), top = maxF2(a.wish, 1.2f);
  if (w > top) want = want * (top / w);
  const float acc = minF2(1, dt * (speed > 3 ? 7 : 5));
  a.v.x += (want.x - a.v.x) * acc, a.v.z += (want.z - a.v.z) * acc;
  const V3 old = a.p;
  a.p.x += a.v.x * dt, a.p.z += a.v.z * dt;
  if (a.tier != Tier::Far) city->collide(a.p, kBody, 1.7f);
  const float g = city->ground(a.p.x, a.p.z, a.p.y + .3f);
  a.p.y += (g - a.p.y) * minF2(1, dt * 14);
  const float moved = sqrtf(dist2(a.p, old)) / maxF2(dt, .001f);
  a.speed += (moved - a.speed) * minF2(1, dt * 9);
  a.phase += a.speed * dt * (a.speed > 3 ? 2.15f : 3.6f);
  if (a.speed > .3f && !a.aiming) a.yaw = turn(a.yaw, atan2f(a.v.x, a.v.z), dt * (a.speed > 3 ? 9 : 6));
  // Atascado: quiere moverse y no avanza
  if (a.wish > .5f && l > .8f) {
    if (dist2(a.p, a.was) > .5f) a.was = a.p, a.stuck = maxF2(0, a.stuck - .6f);
    else {
      const float b = a.stuck;
      a.stuck += dt;
      if ((b < 1.1f && a.stuck >= 1.1f) || (b < 3.6f && a.stuck >= 3.6f) || (b < 7.2f && a.stuck >= 7.2f)) unstick(i);
    }
  } else a.was = a.p, a.stuck = 0;
}

// ---- Escuadrones: un plan comun y un papel para cada uno -------------------------------------------------------------------------
void World::squadPlan(int si) {
  Squad& q = sq_[si];
  // Bajas y jefe
  int n = 0;
  for (int k = 0; k < q.n; ++k) if (a_[q.m[k]].alive) q.m[n++] = q.m[k];
  q.n = (uint8_t)n;
  if (!n) return;
  if (q.lead < 0 || !a_[q.lead].alive || a_[q.lead].squad != si) {
    int b = q.m[0];
    for (int k = 1; k < n; ++k) if (a_[q.m[k]].skill + (a_[q.m[k]].mind == Mind::Analyst ? 15 : 0) > a_[b].skill) b = q.m[k];
    q.lead = (int16_t)b;
  }
  if (si == a_[0].squad && !attract) {  // los companeros siguen al jugador; q.plan: 0 seguir, 1 mantener, 2 atacar
    q.lead = a_[0].alive ? 0 : q.lead;
    if (a_[0].alive) return;
  }
  Actor& L = a_[q.lead];
  if (L.car >= 0) return;
  q.rally = L.p;
  if (!q.hostile) {  // civiles: van y vienen por su barrio
    if (L.node == L.dest || now - q.planT > 90) { const int m = (int)(rng.u() % (uint32_t)city->nNode); if (hypotf(city->node_[m].x - L.p.x, city->node_[m].z - L.p.z) < 420 || rng.f() < .1f) route(q.lead, m), q.planT = now; }
    q.dest = L.dest;
    return;
  }
  if (q.foe >= 0 && (!a_[q.foe].alive || now - q.spotT > 16)) q.foe = -1;
  if (q.foe >= 0) {  // en contacto: reparte papeles sin repetirlos
    const Tuning& T = kTuning[(int)rules.level];
    int role = 0;
    for (int k = 0; k < n; ++k) {
      Actor& a = a_[q.m[k]];
      const float f = hash01((uint32_t)q.m[k], (uint32_t)(q.spotT));
      a.goal = (uint8_t)(k == 0 && n > 1 ? 2 : f < T.flank ? 1 + 2 * (role++ & 1) : 0);  // 0 frontal, 1 y 3 flancos, 2 apoyo
    }
    return;
  }
  // Sin contacto: zona, equipo o caza
  const bool arrive = L.node == L.dest || q.dest < 0;
  const float ex = L.p.x - zone.tx, ez = L.p.z - zone.tz;
  const bool out = rules.mode == Mode::LastSquad && ex * ex + ez * ez > zone.tr * zone.tr * .8f;
  if (!arrive && now - q.planT < (out ? 25 : 60)) return;
  q.planT = now;
  int best = -1;
  float bs = -1e9f;
  for (int k = 0; k < 14; ++k) {  // unas cuantas ideas y se queda con la mejor
    const int m = (int)(rng.u() % (uint32_t)city->nNode);
    const Node& z = city->node_[m];
    const float d = hypotf(z.x - L.p.x, z.z - L.p.z), r = hypotf(z.x - zone.tx, z.z - zone.tz);
    float s = -fabsf(d - 260) * .004f - (z.z < 480 ? 1.2f : 0) + rng.f() * kMind[(int)L.mind].roam;
    if (rules.mode == Mode::LastSquad) s -= r > zone.tr * .85f ? 3 + r * .01f : 0;
    if (rules.mode != Mode::LastSquad) s -= hypotf(z.x - a_[0].p.x, z.z - a_[0].p.z) * .004f * (attract ? 0 : 1);  // el modo ya les dice a que barrio ir
    if (s > bs) bs = s, best = m;
  }
  q.dest = (int16_t)best;
  route(q.lead, best);
  // Con el destino lejos, un coche ahorra tiempo
  if (q.car < 0 && n <= 4 && hypotf(city->node_[best].x - L.p.x, city->node_[best].z - L.p.z) > 330 && L.tier != Tier::Far && rng.f() < .7f) {
    const int c = freeCar(L.p, 60);
    if (c >= 0) { q.car = (int16_t)c, car_[c].used = 1; for (int k = 0; k < n; ++k) if (a_[q.m[k]].act != Act::Fight) a_[q.m[k]].act = Act::ToCar, a_[q.m[k]].actT = now; }
  }
}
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
V3 World::coverFrom(int i, V3 threat) {  // esquina o coche que tape la linea con la amenaza
  Actor& a = a_[i];
  V3 best = a.p;
  float bs = 1e9f;
  auto tryAt = [&](V3 q) {
    if (city->blocked(q.x, q.z, a.p.y + .1f, .4f)) return;
    const float d = sqrtf(dist2(q, a.p));
    if (d > 16) return;
    q.y = city->ground(q.x, q.z, a.p.y + .6f);
    if (rayBudget_ <= 0) return;
    --rayBudget_, ++stats.rays;
    if (see(q + V3{0, .9f, 0}, threat + V3{0, 1.4f, 0})) return;
    if (d < bs) bs = d, best = q;
  };
  int n;
  const uint16_t* l = city->bin((int)a.p.x / City::kBin, (int)a.p.z / City::kBin, n);
  for (int k = 0; k < n && bs > 1e8f; ++k) {
    const Building& b = city->bld_[l[k]];
    const float w = b.w() / 2 + .8f, d = b.d() / 2 + .8f;
    for (int c = 0; c < 4; ++c) { V3 q = b.world({c & 1 ? w : -w, 0, c & 2 ? d : -d}); q.y = a.p.y; tryAt(q); }
  }
  for (int c = 0; c < nCars && bs > 6; ++c) if (car_[c].state != Traffic::Free && dist2(car_[c].p, a.p) < 200 && fabsf(car_[c].speed) < 1 && car_[c].fuse <= 0) { const V3 o = norm(V3{car_[c].p.x - threat.x, 0, car_[c].p.z - threat.z}); const V3 q = car_[c].p + o * 1.9f; const float d = sqrtf(dist2(q, a.p)); if (d < bs && d < 14 && !city->blocked(q.x, q.z, a.p.y + .1f, .4f)) bs = d, best = {q.x, a.p.y, q.z}; }
  return best;
}

// ---- Decisiones ------------------------------------------------------------------------------------------------------------------------
void World::civilian(int i) {
  Actor& a = a_[i];
  const Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
  if (a.fear > 120) {  // se asusta segun su caracter: unos corren, otros se agachan, alguno mira
    if (a.act != Act::Cower && a.act != Act::Flee) {
      const float f = rng.f();
      a.act = a.mind == Mind::Impulsive || a.mind == Mind::Rival ? (f < .75f ? Act::Flee : Act::Idle) : f < .62f ? Act::Flee : Act::Cower;
      a.actT = now;
      const V3 d = norm(V3{a.p.x - a.known.x, 0, a.p.z - a.known.z});
      a.way = a.p + d * 40, a.talk = -1;
      if (a.tier == Tier::Near && now - a.sayT > 5 && rng.f() < .5f) { static const char* const L[5] = {"¡Corred!", "¡Disparos!", "¡Al suelo!", "¡Socorro!", "¡Otra vez no!"}; say(i, L[rng.i(5)]); if (snd) snd->at(SFX_GASP, a.p, .7f, .9f + .003f * (float)(a.voice & 63)); }
    } else if (now - a.actT > 7) a.fear = 90, a.act = Act::Travel, a.actT = now;
    return;
  }
  if (a.act == Act::Talk && now - a.actT < 9 + (float)(a.voice & 7)) { if (a.talk >= 0 && a_[a.talk].alive && now - a.sayT > 4.5f && now - a_[a.talk].sayT > 2.6f && rng.f() < .25f) chat(i, a.talk); return; }
  if (a.act == Act::Sit && now - a.actT < 25) return;
  if (a.act == Act::Idle && now - a.actT < 3 + (float)(a.voice & 3)) return;
  if (a.act != Act::Travel) a.act = Act::Travel, a.actT = now, a.talk = -1;
  if (a.tier != Tier::Near) return;
  if (now - a.actT > 12 && rng.f() < .05f) {  // un encuentro, un banco, un escaparate
    int who = -1;
    around(a.p, 5, [&](int k) { if (k != i && k && a_[k].role == Role::Civilian && a_[k].act == Act::Travel && a_[k].car < 0) who = k; });
    if (who >= 0 && rng.f() < kMind[(int)a.mind].talk) { a.act = a_[who].act = Act::Talk, a.actT = a_[who].actT = now; chat(i, who); return; }
    if (!q || q->lead == i) a.act = Act::Idle, a.actT = now;
  }
}
void World::think(int i) {
  Actor& a = a_[i];
  ++stats.thinks;
  a.fear = (uint8_t)maxF2(0, a.fear - (now - a.hurtT < 6 ? 0 : 3)), a.anger = (uint8_t)maxF2(0, a.anger - 1), a.stress = (uint8_t)maxF2(0, a.stress - 1);
  perceive(i);
  if (a.role == Role::Civilian) return civilian(i);
  const MindInfo& M = kMind[(int)a.mind];
  const Tuning& T = kTuning[(int)rules.level];
  Squad& q = sq_[a.squad];
  const bool mate = a.squad == a_[0].squad && !attract;
  if (a.target >= 0 && !a_[a.target].alive) a.target = -1;
  const float since = now - a.seen, memory = 6 + (float)a.skill * .10f;
  if (a.target >= 0 && since > memory) {  // lo ha perdido: deja de saber donde esta
    if (a.act == Act::Flee) episode(i, EP_ESCAPED, a.target);
    a.target = -1, a.sureness = 0;
  }
  if (a.car >= 0) return;
  const bool gun = a.bag.cur < 2 && (a.bag.mag[a.bag.cur] || a.bag.ammo[(int)kGun[a.bag.gun[a.bag.cur]].ammo]);
  if (!gun) bestGun(a);
  if (a.target >= 0) {
    const float d = sqrtf(dist2(a.p, a.known));
    const bool visible = since < .7f;
    // Retirada: depende del valor, de la vida y de cuantos quedan
    const float nerve = M.brave + .1f * (float)(q.n - 1) + (mate ? .3f : 0) + (a.role == Role::Boss ? 2 : 0) - (float)a.fear * .002f;
    if (a.hp < 34 && nerve < .75f && visible && a.act != Act::Flee && a.act != Act::Cover && rng.f() < .35f) { a.act = Act::Flee, a.actT = now, a.way = a.p + norm(V3{a.p.x - a.known.x, 0, a.p.z - a.known.z}) * 45, a.path = -1; return; }
    if (a.act == Act::Flee && now - a.actT < 5) return;
    if (a.hp < 55 && a.bag.meds && !visible && since > 1.2f) { if (a.act != Act::Heal) a.act = Act::Heal, a.actT = now, a.heal = 3.2f; return; }
    if (visible) {
      if (a.bag.cur == 2) { a.act = Act::Chase, a.way = a.known; return; }                // sin municion: a por el cuerpo a cuerpo o a por una bolsa
      if (a.act != Act::Fight && a.act != Act::Cover) {
        a.act = Act::Fight, a.actT = now, a.path = -1;
        if (rng.f() < T.cover * (.4f + M.cover)) { const V3 c = coverFrom(i, a.known); if (dist2(c, a.p) > .5f) a.act = Act::Cover, a.way = c; }
      } else if (a.act == Act::Cover && dist2(a.p, a.way) < 1.5f && now - a.actT > 2.2f) a.act = Act::Fight, a.actT = now;  // asoma y dispara
      else if (a.act == Act::Fight && now - a.actT > 3.5f + M.cover * 2 && rng.f() < T.cover * .35f) { a.act = Act::Cover, a.actT = now, a.way = coverFrom(i, a.known); }
      return;
    }
    // Lo tiene localizado pero no lo ve: avanza por donde le toca
    if (since > 1.2f && a.act != Act::Search) {
      a.act = Act::Search, a.actT = now;
      V3 to = a.known;
      if (a.goal & 1 && d > 14) { const V3 f = norm(V3{a.known.x - a.p.x, 0, a.known.z - a.p.z}); to = a.known + V3{f.z, 0, -f.x} * (a.goal == 1 ? 15.f : -15.f); }
      if (city->blocked(to.x, to.z, a.p.y + .1f, .4f)) to = a.known;
      a.way = to;
      if (d > 8) localPath(i, to);
    } else if (a.act == Act::Search && dist2(a.p, a.way) < 9) { a.way = a.known + V3{rng.r(-12, 12), 0, rng.r(-12, 12)}; if (now - a.actT > 9) a.target = -1; }
    return;
  }
  if (a.act == Act::Search && now - a.actT < 9) { if (dist2(a.p, a.way) < 6) a.way = a.known + V3{rng.r(-10, 10), 0, rng.r(-10, 10)}; return; }
  if (a.act == Act::Fight || a.act == Act::Cover || a.act == Act::Chase || a.act == Act::Flee || a.act == Act::Search) a.act = Act::Regroup, a.actT = now, a.path = -1;
  // En calma: curarse, recargar, recoger, hablar
  if (a.hp < 70 && a.bag.meds && a.act != Act::Heal) { a.act = Act::Heal, a.actT = now, a.heal = 3.2f; return; }
  if (a.act == Act::Heal) return;
  if (a.bag.cur < 2 && a.reload <= 0 && a.bag.mag[a.bag.cur] < kGun[a.bag.gun[a.bag.cur]].mag * .6f) startReload(i);
  if (a.act == Act::Loot) { if (a.prop < 0 || !bag_[a.prop].used || now - a.actT > 14) a.act = Act::Travel, a.prop = -1; return; }
  if (a.act == Act::ToCar) { if (q.car < 0 || now - a.actT > 16) a.act = Act::Travel, q.car = -1; return; }
  if (rng.f() < .25f * T.loot + (gun ? 0 : .4f)) {
    const int b = nearestBag(a.p, gun ? 22 : 45, i);
    if (b >= 0 && (a.tier != Tier::Near || fabsf(bag_[b].p.y - a.p.y) < 3)) { a.act = Act::Loot, a.actT = now, a.prop = (int16_t)b, a.way = bag_[b].p, a.path = -1; if (a.tier == Tier::Near) localPath(i, a.way); return; }
  }
  if (a.tier == Tier::Near && q.n > 1 && now - a.sayT > 14 && now - subT > 6 && rng.f() < .012f * kMind[(int)a.mind].talk * (mate ? 2.f : 1)) {
    const int k = q.m[rng.i(q.n)];
    if (k != i && a_[k].alive && dist2(a_[k].p, a.p) < 60) chat(i, k);
  }
  a.act = q.lead == i ? Act::Travel : mate && q.plan == 1 ? Act::Guard : Act::Regroup;
}
void World::moveActor(int i, float dt) {
  Actor& a = a_[i];
  if (a.car >= 0) { const Vehicle& c = car_[a.car]; a.p = c.p, a.yaw = c.yaw, a.speed = 0, a.v = c.v; return; }
  const Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
  const float boots = kBoots[a.bag.tier[SLOT_BOOTS] % 6], run = kRun * boots * (a.hp < 30 ? .8f : 1), walk = kWalk * (.88f + (float)(a.voice & 31) * .008f);
  a.aiming = a.crouch = 0;
  const bool out = a.role == Role::Operator && rules.mode == Mode::LastSquad && !inZone(a.p);
  switch (a.act) {
    case Act::Travel: {
      const float sp = a.role == Role::Civilian ? walk : out ? run : hash((uint32_t)i, (uint32_t)(now / 20)) % 3 ? walk * 1.35f : run * .85f;
      if (q && q->lead != i && q->lead >= 0 && a_[q->lead].alive) {  // va con su grupo, en formacion y sin pisarse
        const Actor& L = a_[q->lead];
        int k = 0;
        while (k < q->n && q->m[k] != i) ++k;
        const V3 f = fwd(L.yaw), r{f.z, 0, -f.x}, to = L.p + r * ((k & 1 ? 1.f : -1.f) * (a.role == Role::Civilian ? .95f : 2.4f)) - f * (float)(k / 2 + (a.role != Role::Civilian)) * 1.6f;
        const float d = sqrtf(dist2(to, a.p));
        if (d > 30) { a.dest = L.node; if (walkRoute(i, 6)) { steer(i, a.way, run, dt); break; } }
        if (L.speed < .2f && d < 1.6f) { steer(i, a.p, 0, dt); a.yaw = turn(a.yaw, yawTo(a.p, L.p), dt * 3); break; }
        steer(i, to, clampf(L.speed + (d - .5f) * .9f, .6f, run), dt);
        break;
      }
      if (!walkRoute(i, 5)) { if (q && q->lead == i) { sq_[a.squad].planT = -1e3f; } else route(i, (int)(rng.u() % (uint32_t)city->nNode)); }
      steer(i, a.way, sp, dt);
      break;
    }
    case Act::Regroup: {
      if (!q || q->lead < 0 || q->lead == i) { a.act = Act::Travel; break; }
      const Actor& L = a_[q->lead];
      if (L.car >= 0) { steer(i, a.p, 0, dt); break; }
      int k = 0;
      while (k < q->n && q->m[k] != i) ++k;
      const V3 f = fwd(L.yaw), r{f.z, 0, -f.x}, to = L.p + r * ((k & 1 ? 1.f : -1.f) * 2.6f) - f * (1.8f + (float)(k / 2) * 2);
      const float d = sqrtf(dist2(to, a.p));
      if (d > 26 && a.path < 0) { a.dest = (int16_t)(L.squad == a_[0].squad ? city->nearestNode(L.p.x, L.p.z) : L.node); if (d > 60 && walkRoute(i, 6)) { steer(i, a.way, run, dt); break; } if (a.tier == Tier::Near) localPath(i, to); }
      steer(i, to, d < 1 ? 0 : clampf(L.speed + d * .55f, 1, run * 1.1f), dt);
      if (d < 1.5f) a.yaw = turn(a.yaw, L.yaw + (k & 1 ? .8f : -.8f), dt * 2);  // cubre su lado
      a.crouch = L.crouch && d < 6;
      break;
    }
    case Act::Guard: steer(i, a.p, 0, dt), a.yaw = turn(a.yaw, a.aimYaw + sinF(now * .3f + (float)i), dt), a.crouch = 1; break;
    case Act::Fight: {
      a.aiming = 1;
      const Actor& t = a_[a.target >= 0 ? a.target : i];
      const float d = sqrtf(dist2(a.known, a.p)), best = kGun[(int)a.bag.held()].range * .6f;
      // Se mueve mientras dispara: acorta o abre distancia y cambia de lado
      const V3 f = norm(V3{a.known.x - a.p.x, 0, a.known.z - a.p.z}), r{f.z, 0, -f.x};
      const float w = sinF(now * .9f + (float)i * 1.7f);
      const V3 to = a.p + r * (w > .25f ? 2.f : w < -.25f ? -2.f : 0) + f * (d > best ? 3.f : d < 6 && a.bag.cur < 2 ? -2.f : 0);
      a.crouch = a.skill > 45 && d > 18 && fabsf(w) <= .25f;
      steer(i, to, a.crouch ? 0 : 1.9f, dt);
      (void)t;
      break;
    }
    case Act::Cover: { const float d = dist2(a.p, a.way); if (d > 1) steer(i, a.way, run, dt); else steer(i, a.p, 0, dt), a.crouch = 1, a.aimYaw = yawTo(a.p, a.known), a.yaw = turn(a.yaw, a.aimYaw, dt * 6); break; }
    case Act::Chase: { a.way = a.known; steer(i, a.way, run, dt); if (a.target >= 0 && dist2(a.p, a_[a.target].p) < 3.2f && a.cool <= 0) a.yaw = yawTo(a.p, a_[a.target].p), swing(i); break; }
    case Act::Search: steer(i, a.way, dist2(a.p, a.way) > 200 ? run * .85f : 2.4f, dt); a.aimYaw = yawTo(a.p, a.known); break;
    case Act::Flee: if (dist2(a.p, a.way) < 9 || now - a.actT > 6) { if (a.role == Role::Civilian) a.act = Act::Cower, a.actT = now; else a.act = Act::Heal, a.heal = a.bag.meds ? 3.2f : .1f, a.actT = now; } if (a.stuck > .9f) a.way = a.p + V3{rng.r(-25, 25), 0, rng.r(-25, 25)}, a.stuck = 0; steer(i, a.way, run, dt); break;
    case Act::Heal: steer(i, a.p, 0, dt); a.crouch = 1; if ((a.heal -= dt) <= 0) { if (a.bag.meds) healNow(i); a.act = Act::Regroup, a.actT = now; } break;
    case Act::Loot: if (a.prop >= 0 && bag_[a.prop].used) { steer(i, a.way, dist2(a.p, a.way) > 30 ? run : 2, dt); if (dist2(a.p, a.way) < 1.7f) { a.act = Act::Interact, a.actT = now; } } else a.act = Act::Travel; break;
    case Act::Interact: steer(i, a.p, 0, dt); a.crouch = 1; if (now - a.actT > 1.3f) { if (a.prop >= 0 && bag_[a.prop].used) pickUp(i, a.prop); a.prop = -1, a.act = Act::Regroup, a.actT = now; } break;
    case Act::ToCar: {
      if (!q || q->car < 0 || car_[q->car].state == Traffic::Wreck || car_[q->car].fuse > 0) { a.act = Act::Travel; break; }
      const Vehicle& c = car_[q->car];
      const V3 r = fwd(c.yaw + PI / 2);
      const float s = dot(a.p - c.p, r) > 0 ? 1.f : -1.f;
      const V3 door = c.p + r * (s * (kCar[(int)c.kind].width / 2 + .5f));
      if (a.path < 0 && dist2(a.p, door) > 120 && a.tier == Tier::Near) localPath(i, door);
      steer(i, door, run, dt);
      if (dist2(a.p, door) < 1.9f) enterCar(i, q->car, q->lead == i ? 0 : -1);
      break;
    }
    case Act::Talk: steer(i, a.p, 0, dt); if (a.talk >= 0) a.yaw = turn(a.yaw, yawTo(a.p, a_[a.talk].p), dt * 4); break;
    default: steer(i, a.p, 0, dt); break;
  }
}
void World::updateNear(int i, float dt) {
  Actor& a = a_[i];
  if (now >= a.thinkAt) think(i), a.thinkAt = now + (a.target >= 0 ? .16f : .26f) + rng.f() * .06f;
  if (a.role != Role::Civilian) combat(i, dt);
  moveActor(i, dt);
}
void World::updateMid(int i, float dt) {
  Actor& a = a_[i];
  if (now >= a.thinkAt) think(i), a.thinkAt = now + .7f + rng.f() * .5f;
  if (a.role != Role::Civilian) combat(i, dt);
  moveActor(i, dt);
}
void World::updateFar(int i, float dt) {  // sin rayos ni choques: avanza por la red y conserva todo lo demas
  Actor& a = a_[i];
  if (a.car >= 0) return moveActor(i, dt);
  Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
  a.fear = (uint8_t)maxF2(0, a.fear - 10 * dt), a.path = -1, a.aiming = a.crouch = 0, a.stuck = 0;
  if (a.target >= 0 && now - a.seen > 8) a.target = -1;
  if (a.act != Act::Travel && a.act != Act::Regroup) a.act = Act::Travel, a.actT = now;
  if (a.hp < 60 && a.bag.meds && a.target < 0) healNow(i);
  if (q && q->lead != i && q->lead >= 0 && a_[q->lead].alive && a_[q->lead].car < 0) {  // con su jefe
    const Actor& L = a_[q->lead];
    a.edge = L.edge, a.s = L.s, a.side = L.side, a.node = L.node, a.dest = L.dest;
    a.p = onEdge(city->edge_[a.edge], clampf(a.s + (float)(i & 3) * 1.4f - 2, 0, city->edge_[a.edge].len), a.side, a.voice), a.was = a.way = a.p;  // por la acera: tambien en los puentes
    return;
  }
  const bool rush = a.role == Role::Operator && rules.mode == Mode::LastSquad && !inZone(a.p);
  float left = dt * (a.role == Role::Civilian ? kWalk * .8f : rush ? kRun * .9f : 2.4f);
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
  if (a.role == Role::Operator && rng.f() < .35f * kTuning[(int)rules.level].loot) { const int b = nearestBag(a.p, 40, i); if (b >= 0) pickUp(i, b); }
}
// Encuentro lejos del jugador: las mismas armas, municion, armadura y vida, resuelto por estadistica
void World::squadFight(int si) {
  Squad& q = sq_[si];
  if (!q.n || !q.hostile || q.lead < 0 || !a_[q.lead].alive || a_[q.lead].tier != Tier::Far) return;
  const V3 at = a_[q.lead].p;
  int foe = -1;
  float d = 75 * 75;
  around(at, 75, [&](int k) { const Actor& b = a_[k]; if (b.tier == Tier::Far && b.alive && b.role == Role::Operator && enemies(q.lead, k) && dist2(b.p, at) < d) d = dist2(b.p, at), foe = b.squad; });
  if (foe < 0 || foe == si) return;
  // Que esten cerca no basta: tienen que descubrirse
  if (now - q.contactT > 12 && rng.f() > .05f + .07f * kMind[(int)a_[q.lead].mind].aggro) return;
  if (rng.f() < .35f) { q.contactT = now - 20; return; }  // uno de los dos se retira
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
  stats.near = stats.mid = stats.far = stats.crowd = 0, nMid = nFallen = 0;
  for (int i = attract; i < nActors; ++i) if (!a_[i].alive && a_[i].act == Act::Down && now - a_[i].actT < 22 && nFallen < 64 && dist2(a_[i].p, f) < 140 * 140) fallen_[nFallen++] = (int16_t)i;
  for (int i = 1; i < nActors; ++i) {
    Actor& a = a_[i];
    const float d = dist2(a.p, f);
    if (!a.alive) { if (d > 110 * 110) a.tier = Tier::Far; continue; }
    if (a.p.y < -1.5f && a.car < 0 && city->cell(a.p.x, a.p.z) == G_WATER) { float s; if (const int e = city->nearestEdge(a.p, &s); e >= 0) a.edge = (int16_t)e, a.s = s, a.p = a.was = a.way = onEdge(city->edge_[e], s, a.side, a.voice), ++stats.unstuck; }  // ha caido al agua: vuelve a la calle
    stats.crowd += d < 230 * 230 && a.role == Role::Civilian && a.car < 0;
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
  std::sort(n, n + c, [](const N& x, const N& y) { return x.d < y.d; });
  nNear = 0;
  if (!attract) near_[nNear++] = 0;
  for (int i = 0; i < c && nNear < kNear; ++i) near_[nNear++] = n[i].i, a_[n[i].i].tier = Tier::Near, ++stats.near, --stats.mid;
}
}  // namespace nr
