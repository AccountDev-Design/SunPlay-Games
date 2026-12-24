// Reglas: arranque de la partida, zona, oleadas, misiones, jefe, arena, resultado y foto de la partida.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include "world.h"
#include "missions.h"
#include "sfx.h"
namespace nr {
const char* const kModeName[(int)Mode::Count] = {"LAST SQUAD STANDING", "ENDLESS SURVIVAL", "TACTICAL OPERATIONS", "BOSS PROTOCOL", "ARENA CHALLENGE"};
const Mission kMission[kMissions] = {
    {"SEÑAL CERO", "Alguien emite desde el Distrito Rojo con la clave de tu antiguo equipo.", 1200, {{OB_GOTO, 2, 0, "Ve al punto de la señal"}, {OB_HACK, 2, 0, "Intercepta el terminal"}, {OB_HOLD, 2, 45, "Aguanta mientras se descarga"}, {OB_EXTRACT, 2, 0, "Llega al punto de extracción"}}},
    {"CARGA FANTASMA", "Praxis mueve contenedores que no constan en ningún registro.", 1500, {{OB_GOTO, 3, 0, "Entra en Industrial-09"}, {OB_CLEAR, 3, 7, "Neutraliza a los guardias"}, {OB_COLLECT, 3, 3, "Recupera los chips de la carga"}, {OB_EXTRACT, 3, 0, "Sácalos de allí"}}},
    {"CRISTAL ROTO", "En las villas de Crystal Heights se reúnen los que pagan la guerra.", 1800, {{OB_GOTO, 1, 0, "Sube a Crystal Heights"}, {OB_CLEAR, 1, 9, "Abre paso entre la escolta"}, {OB_HACK, 1, 0, "Copia la lista de pagos"}, {OB_EXTRACT, 1, 0, "Vuelve con la lista"}}},
    {"INTERFERENCIA", "La antena de Black Mountains controla los implantes de media ciudad.", 2100, {{OB_GOTO, 4, 0, "Sube al Observatorio Cresta Negra"}, {OB_CLEAR, 4, 8, "Limpia el mirador"}, {OB_HACK, 4, 0, "Apaga la antena"}, {OB_HOLD, 4, 50, "Resiste el contraataque"}, {OB_EXTRACT, 4, 0, "Baja de la montaña"}}},
    {"CADENA DE MANDO", "Sin convoy no hay órdenes. Corta la cadena en la Zona Corporativa.", 2400, {{OB_GOTO, 5, 0, "Acércate al convoy"}, {OB_DESTROY, 5, 2, "Destruye los vehículos del convoy"}, {OB_CLEAR, 5, 10, "Acaba con la escolta"}, {OB_HACK, 5, 0, "Roba los códigos del núcleo"}, {OB_EXTRACT, 5, 0, "Desaparece"}}},
    {"RÉQUIEM", "El Protocolo Réquiem despierta en Neo Central. Solo queda entrar.", 3200, {{OB_GOTO, 0, 0, "Entra en Neo Central"}, {OB_HACK, 0, 0, "Desbloquea el primer sello"}, {OB_CLEAR, 0, 12, "Rompe el cerco"}, {OB_HACK, 0, 0, "Desbloquea el segundo sello"}, {OB_HOLD, 0, 70, "Aguanta hasta que caiga la red"}, {OB_EXTRACT, 0, 0, "Sal antes de que REQUIEM-0 llegue"}}}};
static const V3 HEART[(int)District::Count] = {{850, 0, 1010}, {1600, 0, 650}, {360, 0, 1240}, {1500, 0, 1640}, {1690, 0, 186}, {1680, 0, 1090}};

void World::objective(int kind, V3 p, int need, const char* f, ...) {
  va_list v;
  va_start(v, f);
  vsnprintf(goal.text, sizeof goal.text, f, v);
  va_end(v);
  goal.kind = kind, goal.p = p, goal.need = need, goal.have = 0, goal.active = true;
}
void World::reward(int nc, const char* why) {
  if (attract) return;
  earned = std::max(0, earned + nc), score += std::max(0, nc);
  tell(nc < 0 ? 0xF9A6 : 0xFFE0, "%+d NC  %s", nc, why);
}
void World::finish(bool won) {
  if (outcome != Outcome::Playing || attract) return;
  outcome = won ? Outcome::Won : Outcome::Lost, endT = now;
  a_[0].aiming = 0;
  if (won) {
    static const int B[(int)Mode::Count] = {900, 0, 0, 1800, 0};
    const int lv = (int)rules.level;
    if (B[(int)rules.mode]) reward(B[(int)rules.mode] * (10 + 3 * lv) / 10, rules.mode == Mode::LastSquad ? "Último escuadrón en pie" : "REQUIEM-0 desactivado");
  }
  if (snd) snd->ui(won ? SFX_WIN : SFX_LOSE);
}
void World::start(const Rules& r, const Loadout& kit, const Outfit& look) {
  rules = r, rng = Rng(r.seed ? r.seed : 1), owed_ = 0;
  now = 1, endT = 0, outcome = Outcome::Playing, follow = 0, attract = false;
  score = streak = wave = earned = step = 0, boss = -1, bossPhase = 0, arenaT = bonus = 0, goal = {}, nfeed = 0, subT = -99, subtitle[0] = prompt[0] = 0;
  hitMark = headMark = hurtFlash = 0, nNoise_ = 0, tick_ = 0, tierT_ = spawnT_ = chatT_ = 0, farAt_ = squadAt_ = 0, stats = {}, nNear = 0, nearBag = nearCar = nearSpot = -1;
  memset((void*)bag_, 0, sizeof(Bag) * kMaxBags), memset((void*)shot_, 0, sizeof shot_), memset((void*)fx_, 0, sizeof(Puff) * kMaxFx), memset((void*)a_, 0, sizeof(Actor) * kMaxActors), memset((void*)sq_, 0, sizeof(Squad) * kMaxSquads);
  for (int k = 0; k < kPaths; ++k) path_[k].n = 0, path_[k].owner = -1;
  for (int16_t& o : animOwner_) o = -1;
  for (int k = 0; k < city->nEdge; ++k) edgeBad_[k] = 0;
  for (Front& f : front_) f = {};
  nDead_ = reAt_ = aimers_ = nNearCar = nMid = nFallen = 0;
  memset(bin_, 0xFF, sizeof bin_);
  // Donde empieza el jugador
  int d = rules.district < 0 ? rng.i((int)District::Count) : rules.district;
  if (rules.mode == Mode::Tactical) d = kMission[rules.mission % kMissions].step[0].where;
  if (rules.mode == Mode::Boss) d = (int)District::NeoCentral;
  Actor& me = a_[0];
  me.slide = 1, me.role = Role::Operator, me.mind = Mind::Calm, me.skill = 60, me.hp = 100, me.alive = 1, me.car = me.target = me.talk = me.path = me.prop = -1, me.bag = kit, me.look = look, me.tier = Tier::Near;
  for (Bond& b : me.bond) b.who = -1;
  V3 p = HEART[d];
  const float r0 = rules.mode == Mode::Tactical ? 210 : 20, r1 = rules.mode == Mode::Tactical ? 320 : d == (int)District::BlackMountains ? 60 : 230;
  for (int k = 0; k < 12 && !freeSpot(p, r0, r1); ++k) p = HEART[d];
  me.p = me.was = me.way = p, me.edge = (int16_t)city->nearestEdge(p, &me.s), me.side = 1, me.node = me.dest = (int16_t)city->edge_[me.edge].b;
  { float y; city->at(city->edge_[me.edge], me.s, &y); me.yaw = me.aimYaw = y; }
  spawnPeople();
  nCars = 0;
  bins(), tiers(me.p);
  spawnCars();   // antes de repartir gente por las calles: las patrullas salen en estos vehiculos
  for (int k = 0; k < 60; ++k) populate(me.p), stats.crowd += 2, stats.traffic += k & 1;  // el frente ya esta en marcha al empezar
  // Cajas de equipo: mejor en armerias y almacenes
  int crates = 0;
  for (int i = 0; i < city->nSpot; ++i) crates += city->spot_[i].kind == SPOT_CRATE;
  const int want = kMaxBags - 80;
  float take = 0;
  int n = 0;
  for (int i = 0; i < city->nSpot && n < want; ++i) {
    const Spot& s = city->spot_[i];
    if (s.kind != SPOT_CRATE || (take += (float)want / (float)std::max(want, crates)) < 1) continue;
    take -= 1;
    Actor t{};
    const float f = rng.f();
    equip(t, rng.u(), 1 + (s.arg == ROOM_ARMORY ? 2 : s.arg ? 1 : 0) + (f < .25f) + (f < .05f));
    if (rng.f() < .35f) t.bag.gun[1] = 0;
    t.bag.meds = (uint8_t)(s.arg == ROOM_CLINIC ? 3 : rng.f() < .45f), t.bag.melee = 0;
    addBag({s.x, city->ground(s.x, s.z, s.y + .6f), s.z}, t.bag, 0, -1, 1e8f), ++n;
  }
  begin();
}
void World::begin() {
  zone = {1024, 1080, 1500, 1024, 1080, 1500, 0, 1e9f, 1, 0};
  switch (rules.mode) {
    case Mode::LastSquad: zone = {1024, 1060, 1240, 1024, 1060, 1240, 0, 70, 60, 0}; objective(OB_NONE, {}, 0, "Sé el último escuadrón en pie"); break;
    case Mode::Endless: objective(OB_NONE, {}, 0, "Resiste todas las oleadas que puedas"); spawnT_ = now + 6; break;
    case Mode::Tactical: step = -1, goal.active = false; break;
    case Mode::Boss: {
      V3 p = a_[0].p;
      freeSpot(p, 45, 70);
      const int s = spawnSquad(p, 0, 4, 1, 5, (int)Faction::Praxis);
      if (s >= 0) {
        boss = sq_[s].m[0];
        Actor& b = a_[boss];
        b.role = Role::Boss, b.hp = 900, b.skill = 92, b.mind = Mind::Rival, b.look = {7, 5, 3, 4, 1, 1, 2}, b.boss = 1;
        b.bag = Loadout{}, b.bag.gun[0] = (uint8_t)Gun::Plasma, b.bag.gun[1] = (uint8_t)Gun::Pulse, b.bag.mag[0] = 24, b.bag.mag[1] = 40, b.bag.wear[0] = b.bag.wear[1] = 100, b.bag.ammo[(int)Ammo::Cell] = 160, b.bag.melee = (uint8_t)Gun::Baton;
        for (int i = 0; i < SLOT_COUNT; ++i) b.bag.tier[i] = 5, b.bag.plate[i] = kPlate[5];
      }
      objective(OB_NONE, p, 0, "Desactiva a REQUIEM-0");
      break;
    }
    case Mode::Arena: arenaT = 180, zone = {a_[0].p.x, a_[0].p.z, 95, a_[0].p.x, a_[0].p.z, 95, 0, 1e9f, 1, 0}, objective(OB_NONE, {}, 0, "Suma todo lo que puedas en tres minutos"), spawnT_ = now + 3; break;
    default: break;
  }
}
// ---- Zona: se cierra por fases hacia un punto al azar; solo afecta a los operadores ---------------------------------
void World::moveZone(float dt) {
  if (rules.mode != Mode::LastSquad) return;
  static const struct { float wait, shrink, k, dmg; } P[8] = {{70, 60, .62f, 0}, {55, 55, .60f, 1.2f}, {48, 50, .58f, 2}, {40, 45, .55f, 3}, {32, 40, .50f, 4.5f}, {26, 34, .45f, 6}, {20, 28, .35f, 8}, {15, 25, .05f, 11}};
  zone.t += dt;
  if (zone.t < zone.wait) return;
  const float k = (zone.t - zone.wait) / zone.shrink;
  if (zone.t - dt < zone.wait) {  // empieza a cerrarse
    if (snd) snd->ui(SFX_ZONE);
    tell(0xF81F, "El campo Réquiem se cierra");
  }
  if (k >= 1) {
    zone.x = zone.tx, zone.z = zone.tz, zone.r = zone.tr, zone.t = 0, ++zone.phase;
    const auto& q = P[std::min(zone.phase, 7)];
    zone.wait = q.wait, zone.shrink = q.shrink;
  }
  if (zone.t == 0 || (zone.phase == 0 && zone.tr >= zone.r)) {  // elige el siguiente circulo, dentro del actual y en tierra firme
    const auto& q = P[std::min(zone.phase, 7)];
    zone.tr = zone.r * q.k;
    for (int i = 0; i < 30; ++i) {
      const float a = rng.f() * 2 * PI, r = rng.f() * (zone.r - zone.tr), x = zone.x + sinF(a) * r, z = zone.z + cosF(a) * r;
      if (!city->inside(x, z) || city->cell(x, z) == G_WATER || z < 560 || z > 1720) continue;
      zone.tx = x, zone.tz = z;
      break;
    }
    if (zone.phase == 0) zone.t = zone.wait;
    return;
  }
  // Interpola respecto al inicio de la fase
  const float left = zone.shrink * (1 - k) + dt, f = minF2(1, dt / left);
  zone.x += (zone.tx - zone.x) * f, zone.z += (zone.tz - zone.z) * f, zone.r += (zone.tr - zone.r) * f;
}
void World::spawnWave() {
  ++wave;
  const int teams = 1 + wave / 2, size = std::min(4, 1 + (wave + 1) / 2), q = std::min(5, 1 + wave / 3);
  for (int i = 0; i < std::min(teams, 7); ++i) spawnSquad(a_[follow].p, 55, 95, size, q, 1 + (wave + i / 3) % (kFactions - 1));
  tell(0xF81F, "Oleada %d", wave);
  if (snd) snd->ui(SFX_ALERT);
  if (wave % 3 == 0) { V3 p = a_[follow].p; if (freeSpot(p, 8, 25)) { Actor t{}; equip(t, rng.u(), std::min(5, 2 + wave / 4)); t.bag.meds = 3; addBag(p, t.bag, 0, -1, 1e8f); tell(0x57F0, "Suministros cerca de ti"); } }
}
// ---- Marcha de la partida ------------------------------------------------------------------------------------------------
static int hostilesAlive(const World& w, V3 p, float r) { int n = 0; for (int i = 1; i < w.nActors; ++i) n += w.a_[i].alive && w.a_[i].squad >= 0 && w.sq_[w.a_[i].squad].team == 2 && (r <= 0 || dist2(w.a_[i].p, p) < r * r); return n; }
void World::judge(float dt) {
  Actor& me = a_[0];
  // Fuera de la zona, los implantes fallan
  if ((tick_ % 15) == 0 && (rules.mode == Mode::LastSquad || rules.mode == Mode::Arena)) {
    static const float D[8] = {.5f, 1.2f, 2, 3, 4.5f, 6, 8, 11};
    const float dmg = rules.mode == Mode::Arena ? 4 : D[std::min(zone.phase, 7)];
    for (int i = 0; i < nActors; ++i) {
      Actor& a = a_[i];
      if (!a.alive || inZone(a.p) || (rules.mode == Mode::Arena ? i != 0 : a.squad < 0 || !sq_[a.squad].rival)) continue;   // las guarniciones no compiten
      a.hp -= dmg * .5f;
      if (i == 0) hurtFlash = maxF2(hurtFlash, .12f);
      if (a.hp <= 0) kill(i, -1, false);
    }
  }
  if ((tick_ % 10) == 0) {
    static uint8_t team[kMaxSquads / 8 + 1];
    memset(team, 0, sizeof team), memset(troops_, 0, sizeof troops_), operatorsLeft = teamsLeft = 0;
    for (int i = 0; i < nActors; ++i) if (a_[i].alive && a_[i].squad >= 0) { ++troops_[sq_[a_[i].squad].faction % kFactions]; if (!sq_[a_[i].squad].rival) continue; ++operatorsLeft; const int s = a_[i].squad; if (!(team[s >> 3] >> (s & 7) & 1)) team[s >> 3] = (uint8_t)(team[s >> 3] | 1 << (s & 7)), ++teamsLeft; }
  }
  if (outcome != Outcome::Playing) return;
  switch (rules.mode) {
    case Mode::LastSquad:
      if (tick_ > 60 && teamsLeft <= 1) finish(me.alive || alliesAlive() > 0);
      if (!me.alive && !alliesAlive()) finish(false);
      break;
    case Mode::Endless:
      if (now > spawnT_ && hostilesAlive(*this, {}, 0) <= wave / 4) { if (wave) reward(40 + 15 * wave, "Oleada superada"); spawnWave(); spawnT_ = now + 10; }
      break;
    case Mode::Arena:
      arenaT -= dt;
      if (now > spawnT_) { spawnT_ = now + 3; if (hostilesAlive(*this, {}, 0) < 5 + (int)rules.level * 2) spawnSquad({zone.x, me.p.y, zone.z}, 40, 85, 1 + rng.i(2), 1 + rng.i(3), 1 + rng.i(kFactions - 1)); }
      if (arenaT <= 0) arenaT = 0, reward(score / 4, "Bonificación de arena"), finish(true);
      break;
    case Mode::Boss: {
      if (boss < 0) break;
      Actor& b = a_[boss];
      goal.p = b.p;
      const int ph = b.hp > 600 ? 0 : b.hp > 300 ? 1 : 2;
      if (b.alive && ph > bossPhase) {
        bossPhase = ph;
        tell(0xF800, ph == 1 ? "REQUIEM-0 pide refuerzos" : "REQUIEM-0 libera el protocolo final");
        if (snd) snd->ui(SFX_ALERT);
        say(boss, ph == 1 ? "Unidades, conmigo." : "No sois más que ruido.");
        for (int i = 0; i <= ph; ++i) spawnSquad(b.p, 6, 24, 2 + ph, 2 + ph, (int)Faction::Praxis);
        b.skill = (uint8_t)(92 + ph * 4), b.bag.ammo[(int)Ammo::Cell] = 160;
        for (int i = 0; i < SLOT_COUNT; ++i) b.bag.plate[i] = kPlate[5];
      }
      if (b.alive && b.target < 0 && (tick_ % 90) == 0) b.known = me.p + V3{rng.r(-14, 14), 0, rng.r(-14, 14)}, b.target = 0, b.seen = now - 1.5f, b.act = Act::Search, b.way = b.known;  // te busca por la zona: sabe el barrio, no el sitio
      if (!b.alive) finish(true);
      break;
    }
    case Mode::Tactical: {
      const Mission& M = kMission[rules.mission % kMissions];
      static const Faction FOE[(int)District::Count] = {Faction::Praxis, Faction::Vidrio, Faction::Neon, Faction::Acero, Faction::Cresta, Faction::Praxis};  // quien defiende cada distrito
      const int foe = (int)FOE[M.step[0].where % (int)District::Count];
      if (goal.active) {
        const float d = sqrtf(dist2(me.p, goal.p));
        bool done = false;
        switch (goal.kind) {
          case OB_GOTO: done = d < 22; break;
          case OB_HACK:
            nearSpot = d < 2.6f && me.car < 0 ? 0 : -1;
            if (nearSpot >= 0) snprintf(prompt, sizeof prompt, "Mantén usar: intervenir");
            done = goal.have >= goal.need;
            break;
          case OB_CLEAR: goal.have = goal.need - std::min(goal.need, hostilesAlive(*this, goal.p, 130)); done = goal.have >= goal.need; break;
          case OB_COLLECT: { int left = 0; for (int i = 0; i < kMaxBags; ++i) left += bag_[i].used && bag_[i].owner == -7; goal.have = goal.need - left; done = !left; for (int i = 0; i < kMaxBags; ++i) if (bag_[i].used && bag_[i].owner == -7) { goal.p = bag_[i].p; break; } break; }
          case OB_HOLD: bonus += dt; goal.have = (int)bonus; if (now > spawnT_) spawnT_ = now + 11, spawnSquad(me.p, 45, 80, 2 + rules.mission / 3, 1 + rules.mission / 2, foe); done = goal.have >= goal.need; break;
          case OB_DESTROY: done = goal.have >= goal.need; break;
          case OB_EXTRACT: done = d < 9; break;
          default: break;
        }
        if (!done) break;
        goal.active = false, nearSpot = -1;
        if (snd) snd->ui(SFX_OK);
        reward(60, "Objetivo cumplido");
      }
      if (++step >= kSteps || M.step[step].text == nullptr) { reward(M.pay, M.name); finish(true); break; }
      const Step& s = M.step[step];
      V3 p = HEART[s.where];
      // Cada paso ocurre en un sitio real de la ciudad
      if (s.kind == OB_HACK) {
        float best = 1e18f;
        for (int i = 0; i < city->nSpot; ++i) { const Spot& q = city->spot_[i]; if (q.kind != SPOT_TERMINAL && !(s.where == 4 && q.kind == SPOT_POI)) continue; const float d = dist2({q.x, 0, q.z}, HEART[s.where]) * (1 + .6f * hash01((uint32_t)i, rules.seed + (uint32_t)step)); if (d < best) best = d, p = {q.x, q.y, q.z}; }
      } else if (s.kind == OB_EXTRACT) p = me.p, freeSpot(p, 190, 300);
      else if (s.kind == OB_HOLD) p = me.p;
      else if (step) p = goal.p, freeSpot(p, 0, 40);
      else freeSpot(p, 0, 60);
      p.y = city->ground(p.x, p.z, s.kind == OB_HACK ? p.y + .5f : city->terrain(p.x, p.z) + .5f);
      objective(s.kind, p, s.kind == OB_HACK ? 100 : s.need, "%s", s.text);
      bonus = 0, spawnT_ = now + 3;
      const int q = 1 + rules.mission / 2 + (int)rules.level / 2;
      if (s.kind == OB_CLEAR) { int left = s.need; while (left > 0) { const int k = std::min(left, 2 + rng.i(3)), t = spawnSquad(p, 6, 55, k, q, foe); left -= t < 0 ? 1 : sq_[t].n; } goal.need = std::max(1, hostilesAlive(*this, p, 130)); }
      if (s.kind == OB_HACK) spawnSquad(p, 18, 45, 2 + rules.mission / 3, q, foe);
      if (s.kind == OB_COLLECT) for (int i = 0; i < s.need; ++i) { V3 v = p; if (!freeSpot(v, 10, 60)) v = p; Loadout l{}; l.credits = 50, l.stims = 1; addBag(v, l, 0, -7, 1e8f); if (i) spawnSquad(v, 3, 12, 1, q, foe); }
      if (s.kind == OB_DESTROY)
        for (int i = 0, c = 0; i < nCars && c < s.need; ++i) {
          Vehicle& k = car_[i];
          if (k.state != Traffic::Parked || k.seat[0] >= 0 || dist2(k.p, me.p) < 60 * 60) continue;
          V3 v = p;
          for (int t = 0; t < 20; ++t) { v = p; if (freeSpot(v, 4, 38) && drivable(city->cell(v.x, v.z))) break; }
          k.p = v, k.kind = c ? Car::Luxury : Car::Patrol, k.hp = kCar[(int)k.kind].hp * .7f, k.used = 1, k.siren = 1, k.lights = 1, k.yaw = rng.f() * 6, ++c;
          spawnSquad(v, 4, 14, 3, q, foe);
        }
      if (snd) snd->ui(SFX_ALERT, .7f);
      break;
    }
    default: break;
  }
}
// ---- Un paso de simulacion ---------------------------------------------------------------------------------------------------
// En dos partes. lead(): lo del jugador, antes de colocar la camara, para que responda en la misma imagen. rest(): los demas,
// que se puede hacer mientras el otro nucleo ya esta dibujando, porque el dibujo no lee nada del mundo
void World::update(float dt, const Pad& pad, float yaw, float pitch, V3 eye, V3 dir) { lead(dt, pad, yaw, pitch, eye, dir), rest(); }
void World::lead(float dt, const Pad& pad, float yaw, float pitch, V3 eye, V3 dir) {
  rest();   // lo que quedara de la imagen anterior
  owed_ = dt, owedPad_ = pad, owedEye_ = eye, drove_ = false;
  ++tick_, now += dt;
  rayBudget_ = 64, pathBudget_ = 1, stats.rays = stats.thinks = 0;
  hitMark = maxF2(0, hitMark - dt), headMark = maxF2(0, headMark - dt), hurtFlash = maxF2(0, hurtFlash - dt);
  while (nNoise_ && now - noise_[nNoise_ - 1].t > 1.6f) --nNoise_;
  if (!attract) {
    if (a_[0].alive && outcome == Outcome::Playing) playerUpdate(dt, pad, yaw, pitch, eye, dir);
    else if (a_[0].alive) { const Pad none; playerUpdate(dt, none, yaw, pitch, eye, dir); }
    if (goal.active && goal.kind == OB_HACK && nearSpot >= 0 && pad.is(Action::Use)) { bonus += dt * 28; goal.have = std::min(100, (int)bonus); if (snd && (tick_ % 12) == 0) snd->ui(SFX_HACK, .5f, .8f + bonus * .005f); }
    if (a_[0].alive && a_[0].car < 0) propCollide(a_[0].p, kBody);
    if (a_[0].car >= 0) { const uint64_t t = host->micros(); drove_ = true, cars(dt, pad, a_[follow].p), stats.carUs = (uint32_t)(host->micros() - t); }   // conduciendo, la camara va con el coche
  }
}
void World::rest() {
  const float dt = owed_;
  if (dt <= 0) return;
  owed_ = 0;
  const V3 eye = owedEye_;
  const uint64_t t0 = host->micros();
  if ((tick_ & 3) == 0) bins();
  if (now >= tierT_) tierT_ = now + .25f, tiers(attract ? eye : a_[follow].p), populate(attract ? eye : a_[follow].p);
  for (int k = 0; k < nNear; ++k) if (near_[k] && a_[near_[k]].alive) { updateNear(near_[k], dt); if (a_[near_[k]].car < 0 && ((tick_ + (uint32_t)k) & 1)) propCollide(a_[near_[k]].p, kBody); }
  // Un tercio de los intermedios en cada imagen; los lejanos, todos cada dos segundos y medio
  for (int k = (int)(tick_ % 3); k < nMid; k += 3) if (const int i = mid_[k]; a_[i].alive && a_[i].tier == Tier::Mid) updateMid(i, dt * 3);
  const int batch = nActors / 75 + 1;
  for (int k = 0; k < batch; ++k) { if (++farAt_ >= nActors) farAt_ = 1; if (a_[farAt_].alive && a_[farAt_].tier == Tier::Far) updateFar(farAt_, dt * (float)nActors / (float)batch); }
  for (int k = 0; k < nSquads / 40 + 1; ++k) { if (++squadAt_ >= nSquads) squadAt_ = 0; if (sq_[squadAt_].n) { squadPlan(squadAt_); if ((tick_ / 40 & 1) == 0 && rules.mode == Mode::LastSquad) squadFight(squadAt_); } }
  const uint64_t t1 = host->micros();
  if (!drove_) cars(dt, owedPad_, attract ? eye : a_[follow].p);
  separate();
  if ((tick_ & 7) == 0) reinforce(dt);
  projectiles(dt);
  moveZone(dt);
  judge(dt);
  if (follow && !a_[follow].alive) { follow = 0; for (int i = 1; i < nActors; ++i) if (a_[i].alive && a_[i].squad == a_[0].squad) { follow = i; break; } }
  stats.aiUs = (uint32_t)(t1 - t0);
  if (!drove_) stats.carUs = (uint32_t)(host->micros() - t1);
  stats.active = stats.near + stats.mid + stats.drivers;
}
// ---- Foto de la partida ---------------------------------------------------------------------------------------------------------
struct SnapHead { uint32_t magic, version, actors, squads, cars, size; Rules rules; float now, arenaT, bonus, spawnT; World::Zone zone; World::Objective goal; int score, streak, wave, earned, step, boss, bossPhase, follow; uint32_t rng; };
uint32_t World::snapshot(uint8_t* o, uint32_t room) const {
  SnapHead h{};
  h.magic = 0x5353524E, h.version = 3, h.actors = (uint32_t)nActors, h.squads = (uint32_t)nSquads, h.cars = (uint32_t)nCars;
  h.rules = rules, h.now = now, h.arenaT = arenaT, h.bonus = bonus, h.spawnT = spawnT_, h.zone = zone, h.goal = goal, h.score = score, h.streak = streak, h.wave = wave, h.earned = earned, h.step = step, h.boss = boss, h.bossPhase = bossPhase, h.follow = follow, h.rng = rng.s;
  const uint32_t n[4] = {h.actors * (uint32_t)sizeof(Actor), h.squads * (uint32_t)sizeof(Squad), h.cars * (uint32_t)sizeof(Vehicle), kMaxBags * (uint32_t)sizeof(Bag)};
  h.size = (uint32_t)sizeof h + n[0] + n[1] + n[2] + n[3];
  if (h.size > room) return 0;
  const void* p[4] = {a_, sq_, car_, bag_};
  memcpy(o, &h, sizeof h), o += sizeof h;
  for (int i = 0; i < 4; ++i) memcpy(o, p[i], n[i]), o += n[i];
  return h.size;
}
bool World::restore(const uint8_t* in, uint32_t n) {
  SnapHead h;
  if (n < sizeof h) return false;
  memcpy(&h, in, sizeof h);
  if (h.magic != 0x5353524E || h.version != 3 || h.size != n || h.actors > (uint32_t)kMaxActors || h.squads > (uint32_t)kMaxSquads || h.cars > (uint32_t)kMaxCars || h.rules.mode >= Mode::Count || h.rules.level >= Level::Count) return false;
  owed_ = 0;
  const uint32_t k[4] = {h.actors * (uint32_t)sizeof(Actor), h.squads * (uint32_t)sizeof(Squad), h.cars * (uint32_t)sizeof(Vehicle), kMaxBags * (uint32_t)sizeof(Bag)};
  if (sizeof h + k[0] + k[1] + k[2] + k[3] != n) return false;
  Loadout kit{};
  Rules r = h.rules;
  r.npcs = 1, r.operators = 0, r.squad = 0;
  start(r, kit, {});                              // deja todo lo demas en su sitio
  void* p[4] = {a_, sq_, car_, bag_};
  in += sizeof h;
  for (int i = 0; i < 4; ++i) memcpy(p[i], in, k[i]), in += k[i];
  rules = h.rules, now = h.now, arenaT = h.arenaT, bonus = h.bonus, spawnT_ = h.spawnT, zone = h.zone, goal = h.goal, score = h.score, streak = h.streak, wave = h.wave, earned = h.earned, step = h.step, boss = h.boss, bossPhase = h.bossPhase, follow = h.follow, rng.s = h.rng ? h.rng : 1;
  nActors = (int)h.actors, nSquads = (int)h.squads, nCars = (int)h.cars, nfeed = 0, tierT_ = 0, soldiers_ = 0;
  for (int i = 1; i < nActors; ++i) soldiers_ += a_[i].role == Role::Soldier;
  for (int i = 0; i < nActors; ++i) a_[i].path = -1;
  for (int i = nCars; i < kMaxCars; ++i) car_[i].state = Traffic::Free;
  for (int i = 0; i < kMaxCars; ++i) turn_[i] = Turn{};
  bins(), tiers(a_[follow].p);
  return true;
}
}  // namespace nr
