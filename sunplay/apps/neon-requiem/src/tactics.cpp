// Decisiones: planes de escuadron, tacticas de combate por caracter y situacion, coberturas y movimiento.
//
// Nadie decide por todos. El escuadron propone (asalto, defensa, repliegue) y reparte papeles; cada uno puntua nueve
// tacticas con su caracter, lo que sabe y lo que ya hacen sus companeros, y se queda con una durante unos segundos.
#include <algorithm>
#include "mind.h"
#include "sfx.h"
namespace nr {
namespace {
constexpr int TN = (int)Tactic::Count;
// Gusto de cada caracter por cada tactica
constexpr float LIKES[(int)Mind::Count][TN] = {
    //     nada avanza lado  atras cubre flanco puesto apoyo aguanta repliega
    {0, .40f, .60f, .50f, .80f, .40f, .70f, .50f, .95f, .45f},   // tranquilo
    {0, 1.25f, 1.0f, .10f, .12f, .65f, .20f, .30f, .10f, .05f},  // impulsivo
    {0, .30f, .50f, .50f, .85f, .80f, 1.2f, .40f, .80f, .45f},   // analitico
    {0, .45f, .90f, .40f, .80f, .40f, .45f, 1.0f, .40f, .55f},   // sociable
    {0, .10f, .45f, .95f, 1.2f, .30f, .75f, .30f, .70f, 1.0f},   // desconfiado
    {0, .75f, .50f, .15f, .35f, .45f, .35f, 1.5f, .60f, .08f},   // leal
    {0, 1.05f, 1.0f, .20f, .28f, 1.15f, .60f, .15f, .20f, .15f}, // competitivo
    {0, .30f, .50f, .60f, .90f, .95f, 1.05f, .15f, .90f, .55f}}; // reservado
float ideal(const GunInfo& g) { return g.cls == GunClass::Shotgun ? 8 : clampf(g.range * .45f, 9, 46); }
V3 flat(V3 a, V3 b) { return norm(V3{b.x - a.x, 0, b.z - a.z}); }
}  // namespace

// ---- Escuadrones --------------------------------------------------------------------------------------------------------
void World::squadPlan(int si) {
  Squad& q = sq_[si];
  // Bajas y jefe
  int n = 0;
  for (int k = 0; k < q.n; ++k) if (a_[q.m[k]].alive && a_[q.m[k]].squad == si) q.m[n++] = q.m[k];
  q.n = (uint8_t)n;
  if (!n) return;
  if (q.lead < 0 || !a_[q.lead].alive || a_[q.lead].squad != si) {
    int b = q.m[0];
    for (int k = 1; k < n; ++k) if (a_[q.m[k]].skill + (a_[q.m[k]].mind == Mind::Analyst ? 15 : 0) > a_[b].skill) b = q.m[k];
    q.lead = (int16_t)b, q.planT = -1e3f;
  }
  if (si == a_[0].squad && !attract) {  // los companeros siguen al jugador; q.plan: 0 seguir, 1 mantener
    q.lead = a_[0].alive ? 0 : q.lead;
    if (a_[0].alive) return;
  }
  Actor& L = a_[q.lead];
  if (L.car >= 0) return;
  const MindInfo& M = kMind[(int)L.mind];
  // El que se ha quedado solo busca a los suyos y se une a un grupo incompleto de su faccion
  if (n == 1 && !q.rival && q.team != 1 && q.foe < 0 && L.mind != Mind::Reserved) {
    int to = -1;
    around(L.p, 90, [&](int k) { const int s = a_[k].squad; if (s >= 0 && s != si && !sq_[s].rival && sq_[s].team == q.team && sq_[s].faction == q.faction && sq_[s].n < 4 && a_[k].car < 0 && to < 0) to = s; });
    if (to >= 0) {
      Squad& t = sq_[to];
      t.m[t.n++] = q.lead, t.size = std::max(t.size, t.n), L.squad = (int16_t)to, L.act = Act::Regroup, L.actT = now, q.n = 0, q.lead = -1;
      if (L.tier == Tier::Near) say(t.m[t.n - 1], "¿Hay sitio para uno más?");
      return;
    }
  }
  if (q.foe >= 0 && (!a_[q.foe].alive || now - q.spotT > 16)) q.foe = -1;
  if (q.foe >= 0) {  // en contacto
    // ¿Va bien? Compara lo que queda del grupo con lo que ha visto delante
    float hp = 0;
    int foes = 0;
    for (int k = 0; k < n; ++k) hp += a_[q.m[k]].hp, foes = std::max(foes, foesKnown(q.m[k]));
    const float odds = hp / 100 / (float)std::max(1, foes);
    if (q.mood != 3 && odds < .45f && hash01((uint32_t)si, (uint32_t)(now / 6)) > M.brave * .8f && q.team != 2) {
      q.mood = 3, q.moodT = now + rng.r(9, 15), q.rally = L.p + flat(q.spot, L.p) * 55;
      if (L.tier == Tier::Near) { static const char* const T[4] = {"¡Atrás, atrás!", "¡Nos superan, repliegue!", "¡Reagrupaos conmigo!", "¡Fuera de aquí!"}; say(q.lead, T[rng.i(4)]); }
    } else if (q.mood == 3 && now > q.moodT) q.mood = 0;
    const Tuning& T = kTuning[(int)rules.level];
    int role = 0;
    for (int k = 0; k < n; ++k) {  // papeles sin repetir: apoyo, flancos y frente
      const float f = hash01((uint32_t)q.m[k], (uint32_t)(q.spotT / 8));
      a_[q.m[k]].goal = (uint8_t)(k == 0 && n > 1 ? 2 : f < T.flank ? 1 + 2 * (role++ & 1) : 0);
    }
    return;
  }
  if (q.mood == 3) { if (now > q.moodT) q.mood = 0, q.planT = -1e3f; else if (now - q.planT > 5) q.planT = now, q.dest = (int16_t)city->nearestNode(q.rally.x, q.rally.z), route(q.lead, q.dest); return; }
  q.rally = L.p;
  // Sin contacto: al frente, a defender su distrito, a por equipo o dentro de la zona
  const bool arrive = L.node == L.dest || q.dest < 0;
  const float ex = L.p.x - zone.tx, ez = L.p.z - zone.tz;
  const bool out = q.rival && ex * ex + ez * ez > zone.tr * zone.tr * .8f;
  if (!arrive && now - q.planT < (out ? 25 : 45)) return;
  q.planT = now;
  const Front& f = front_[q.faction % kFactions];
  const float push = .5f * M.aggro + .5f * kFaction[q.faction % kFactions].aggro;
  const bool live = now - f.t < 75 && f.t > 0;
  q.mood = q.rival ? 0 : (uint8_t)(live && rng.f() < .35f + push * .6f ? 1 : rng.f() < .4f ? 2 : 0);
  int best = -1;
  float bs = -1e9f;
  for (int k = 0; k < 16; ++k) {  // unas cuantas ideas y se queda con la mejor
    const int m = (int)(rng.u() % (uint32_t)city->nNode);
    const Node& z = city->node_[m];
    const float d = hypotf(z.x - L.p.x, z.z - L.p.z);
    float s = -fabsf(d - 220) * .004f - (z.z < 480 && kFaction[q.faction % kFactions].home != 4 ? 1.2f : 0) + rng.f() * M.roam;
    if (q.rival) s -= hypotf(z.x - zone.tx, z.z - zone.tz) > zone.tr * .85f ? 3 + hypotf(z.x - zone.tx, z.z - zone.tz) * .01f : 0;
    if (q.mood == 1) s -= hypotf(z.x - f.p.x, z.z - f.p.z) * .008f;                                     // va hacia el combate
    if (q.mood == 2) s += (int)city->district(z.x, z.z) == kFaction[q.faction % kFactions].home ? 1.6f : 0;
    if (q.team == 2) s -= hypotf(z.x - a_[0].p.x, z.z - a_[0].p.z) * .004f * (attract ? 0 : 1);          // el modo ya les dice a que barrio ir
    if (s > bs) bs = s, best = m;
  }
  route(q.lead, best), q.dest = L.dest;
  // Con el destino lejos, un vehiculo ahorra tiempo
  const Node& z = city->node_[q.dest];
  if (q.car < 0 && n <= 4 && hypotf(z.x - L.p.x, z.z - L.p.z) > 300 && L.tier != Tier::Far && rng.f() < .7f) {
    const int c = freeCar(L.p, 60);
    if (c >= 0) { q.car = (int16_t)c, car_[c].used = 1; for (int k = 0; k < n; ++k) if (a_[q.m[k]].act != Act::Fight) a_[q.m[k]].act = Act::ToCar, a_[q.m[k]].actT = now; }
  }
}

// ---- Lo que sabe y lo que hay alrededor -------------------------------------------------------------------------------------
int World::foesKnown(int i) const { int n = 0; for (const Percept& m : a_[i].seenMem) n += m.t > 0 && now - m.t < 8 && m.who >= 0 && m.kind != 1 && a_[m.who].squad != a_[i].squad; return n; }
int World::mates(int i, float r) const {
  const Actor& a = a_[i];
  int n = 0;
  if (a.squad >= 0) for (int k = 0; k < sq_[a.squad].n; ++k) { const int m = sq_[a.squad].m[k]; n += m != i && a_[m].alive && dist2(a_[m].p, a.p) < r * r; }
  return n;
}
bool World::taken(int i, V3 p) const {
  for (int q = 0; q < nNear; ++q) {
    const int k = near_[q];
    if (k == i || !a_[k].alive || a_[k].car >= 0) continue;
    if (dist2(a_[k].p, p) < 1.7f * 1.7f) return true;
    const Tactic t = a_[k].tactic;
    if ((t == Tactic::Cover || t == Tactic::Flank || t == Tactic::Vantage || t == Tactic::Support) && dist2(a_[k].post, p) < 2.4f * 2.4f) return true;
  }
  return false;
}
V3 World::coverFrom(int i, V3 threat) {  // esquina, objeto grande o vehiculo que tape la linea con la amenaza y este libre
  Actor& a = a_[i];
  V3 best = a.p;
  float bs = 1e9f;
  auto tryAt = [&](V3 q, float bonus) {
    const float d = sqrtf(dist2(q, a.p)) - bonus - (dist2(q, threat) < dist2(a.p, threat) ? 0 : 2);  // mejor si no obliga a acercarse
    if (d > 20 || d >= bs || rayBudget_ <= 0 || dist2(q, threat) < 16 || city->blocked(q.x, q.z, a.p.y + .1f, .4f) || taken(i, q)) return;
    q.y = city->ground(q.x, q.z, a.p.y + .6f);
    V3 c = q;
    if (carHit(c, .3f)) return;
    --rayBudget_, ++stats.rays;
    if (see(q + V3{0, .9f, 0}, threat + V3{0, 1.4f, 0})) return;
    bs = d, best = q;
  };
  const int bi = (int)a.p.x / City::kBin, bj = (int)a.p.z / City::kBin;
  const int si = a.p.x - (float)(bi * City::kBin) > City::kBin / 2 ? 1 : -1, sj = a.p.z - (float)(bj * City::kBin) > City::kBin / 2 ? 1 : -1;
  for (int c = 0; c < 4; ++c) {
    int n;
    const uint16_t* l = city->bin(bi + (c & 1 ? si : 0), bj + (c & 2 ? sj : 0), n);
    for (int k = 0; k < n; ++k) {
      const Building& b = city->bld_[l[k]];
      const float w = b.w() / 2 + .75f, d = b.d() / 2 + .75f;
      for (int e = 0; e < 4; ++e) { V3 q = b.world({e & 1 ? w : -w, 0, e & 2 ? d : -d}); q.y = a.p.y; tryAt(q, 0); }
    }
  }
  // Contenedores, cajas y jardineras: tapan a quien se agacha detras. No cortan los rayos de la ciudad, asi que cuentan por tamano
  uint32_t list[40];
  const int np = propsNear(a.p, 16, list, 40);
  for (int k = 0; k < np; ++k) {
    const Prop& p = city->prop_[list[k]];
    const PropInfo& I = kProp[p.kind];
    const float r = I.radius * p.scale * (1 / 64.f);
    if (r < .55f || I.height < .85f || I.height > 5) continue;
    const V3 c{p.x * (1 / 32.f), a.p.y, p.z * (1 / 32.f)}, o = flat(threat, c), q = c + o * (((PropKind)p.kind == PropKind::Container ? 2.2f : r) + .7f);
    const float d = sqrtf(dist2(q, a.p));
    if (d < bs && d < 15 && dist2(q, threat) > 16 && !city->blocked(q.x, q.z, a.p.y + .1f, .4f) && !taken(i, q)) bs = d, best = {q.x, city->ground(q.x, q.z, a.p.y + .6f), q.z};
  }
  for (int c = 0; c < nNearCar; ++c) {
    const Vehicle& k = car_[nearCar_[c]];
    if (k.state == Traffic::Free || dist2(k.p, a.p) > 200 || fabsf(k.speed) > 1 || k.fuse > 0 || k.kind == Car::Moto) continue;
    const V3 o = flat(threat, k.p), g = fwd(k.yaw);
    const CarInfo& I = kCar[(int)k.kind];
    const V3 q = k.p + o * (fabsf(o.x * g.x + o.z * g.z) * I.length * .5f + fabsf(o.x * g.z - o.z * g.x) * I.width * .5f + .75f);
    const float d = sqrtf(dist2(q, a.p));
    if (d < bs && d < 15 && dist2(q, threat) > 16 && !city->blocked(q.x, q.z, a.p.y + .1f, .4f) && !taken(i, q)) bs = d, best = {q.x, a.p.y, q.z};
  }
  return best;
}

// ---- Tacticas ------------------------------------------------------------------------------------------------------------------
bool World::setTactic(int i, Tactic t) {  // prepara el puesto. false: ahora no se puede
  Actor& a = a_[i];
  const GunInfo& g = kGun[(int)a.bag.held()];
  const float R = ideal(g), d = sqrtf(dist2(a.p, a.known));
  const V3 f = flat(a.p, a.known), r{f.z, 0, -f.x};
  auto stand = [&](V3& q) {
    if (city->blocked(q.x, q.z, a.p.y + .1f, .45f)) return false;
    const uint8_t c = city->cell(q.x, q.z);
    if (c == G_WATER || c == G_ROCK || taken(i, q)) return false;
    q.y = city->ground(q.x, q.z, a.p.y + 1);
    V3 k = q;
    return fabsf(q.y - a.p.y) < 6 && !carHit(k, .4f);
  };
  float hold = rng.r(1.8f, 3.6f);
  Act act = Act::Fight;
  switch (t) {
    case Tactic::Push: hold = rng.r(1.6f, 3.2f); break;
    case Tactic::Strafe: {  // hacia el lado que tenga sitio
      const bool l = freeStep(a.p, r, 1.4f) && freeStep(a.p, r, 2.8f), m = freeStep(a.p, r * -1, 1.4f) && freeStep(a.p, r * -1, 2.8f);
      if (!l && !m) return false;
      a.slide = l && m ? (rng.f() < .5f ? 1 : -1) : l ? 1 : -1, a.peekT = now + rng.r(.8f, 1.9f);
      break;
    }
    case Tactic::Back: if (!freeStep(a.p, f * -1, 1.5f)) return false; hold = rng.r(1.4f, 2.6f); break;
    case Tactic::Cover: {
      if (a.act == Act::Cover && a.tactic == Tactic::Cover && dist2(a.p, a.post) < 4) { hold = rng.r(3, 6); act = Act::Cover; break; }
      const V3 c = coverFrom(i, a.known);
      if (dist2(c, a.p) < .25f) return false;
      a.post = c, a.phase2 = 0, a.peekT = 0, hold = rng.r(5, 9), act = Act::Cover;
      break;
    }
    case Tactic::Flank: {  // rodea: entre 60 y 110 grados respecto a su linea, a su distancia
      bool ok = false;
      const float side = a.goal == 1 ? 1.f : a.goal == 3 ? -1.f : (float)a.slide, base = atan2f(-f.x, -f.z);
      for (int k = 0; k < 6 && !ok; ++k) { const float y = base + side * (k & 1 ? -1.f : 1.f) * rng.r(1.0f, 1.9f), q = clampf(R * rng.r(.5f, .9f), 8, 26); V3 p = a.known + fwd(y) * q; p.y = a.p.y; if (dist2(p, a.p) < 46 * 46 && stand(p)) a.post = p, ok = true; }
      if (!ok) return false;
      hold = 7.5f;
      break;
    }
    case Tactic::Vantage: {  // ve al enemigo desde lejos, algo mas alto o arrimado a una pared
      float bs = -1e9f;
      for (int k = 0; k < 7 && rayBudget_ > 6; ++k) {
        V3 p = a.p + fwd(rng.f() * 2 * PI) * rng.r(4, 22);
        p.y = a.p.y;
        if (!stand(p)) continue;
        const float q = sqrtf(dist2(p, a.known));
        if (q < 6) continue;
        --rayBudget_, ++stats.rays;
        if (!see(p + V3{0, 1.45f, 0}, a.known + V3{0, 1.2f, 0})) continue;
        const float wall = !freeStep(p, V3{r.x, 0, r.z}, 1.8f) || !freeStep(p, V3{-r.x, 0, -r.z}, 1.8f) ? .8f : 0;
        const float s = -fabsf(q - R * 1.15f) * .06f + clampf((p.y - a.known.y) * .25f, -1, 1.2f) + wall + rng.f() * .3f;
        if (s > bs) bs = s, a.post = p;
      }
      if (bs < -1e8f) return false;
      hold = 7;
      break;
    }
    case Tactic::Support: {  // con el companero que peor lo tiene
      int who = -1;
      float bs = .1f;
      const Squad& q = sq_[a.squad];
      for (int k = 0; k < q.n; ++k) {
        const int m = q.m[k];
        const Actor& b = a_[m];
        if (m == i || !b.alive || b.car >= 0 || dist2(b.p, a.p) > 55 * 55) continue;
        const float s = (100 - b.hp) * .012f + (now - b.hurtT < 3 ? .6f : 0) + (b.act == Act::Fight ? .3f : 0) + (float)likes(i, m) * .004f;
        if (s > bs) bs = s, who = m;
      }
      if (who < 0) return false;
      const Actor& b = a_[who];
      const V3 fb = flat(b.p, a.known), rb{fb.z, 0, -fb.x};
      bool ok = false;
      for (float s : {(float)a.slide, -(float)a.slide}) for (float k : {3.2f, 4.6f}) { V3 p = b.p + rb * (s * k) - fb * .8f; p.y = a.p.y; if (!ok && stand(p)) a.post = p, ok = true; }
      if (!ok) return false;
      a.talk = (int16_t)who, hold = 6;
      break;
    }
    case Tactic::Hold: hold = rng.r(1.6f, 3.4f); break;
    case Tactic::Retreat: {  // un sitio que el enemigo no vea, y alli curarse y recargar
      bool ok = false;
      const bool plan = sq_[a.squad].mood == 3;
      for (int k = 0; k < 7 && !ok && rayBudget_ > 4; ++k) {
        V3 p = plan && k < 3 ? sq_[a.squad].rally + V3{rng.r(-9, 9), 0, rng.r(-9, 9)} : a.p + fwd(atan2f(-f.x, -f.z) + rng.r(-1.1f, 1.1f)) * rng.r(16, 34);
        p.y = a.p.y;
        if (!city->inside(p.x, p.z) || !stand(p)) continue;
        --rayBudget_, ++stats.rays;
        ok = (plan && k < 3) || !see(p + V3{0, 1.2f, 0}, a.known + V3{0, 1.4f, 0});
        if (ok) a.post = a.way = p;
      }
      if (!ok) return false;
      hold = 8, act = Act::Flee;
      break;
    }
    default: return false;
  }
  (void)d;
  a.before = a.tactic, a.tactic = t, a.tacT = now + hold, a.path = -1, a.wantPath = t == Tactic::Flank || t == Tactic::Retreat || t == Tactic::Support || t == Tactic::Vantage || t == Tactic::Cover;
  if (a.act != act) a.act = act, a.actT = now;
  ++stats.tactics;
  return true;
}
void World::chooseTactic(int i, bool visible) {
  Actor& a = a_[i];
  const MindInfo& M = kMind[(int)a.mind];
  const Tuning& T = kTuning[(int)rules.level];
  const GunInfo& g = kGun[(int)a.bag.held()];
  const Squad& q = sq_[a.squad];
  const float R = ideal(g), d = sqrtf(dist2(a.p, a.known)), ammo = a.bag.cur < 2 ? (float)a.bag.mag[a.bag.cur] / (float)std::max<int>(1, g.mag) : 1;
  const int foes = foesKnown(i), near = mates(i, 45);
  float s[TN];
  for (int t = 1; t < TN; ++t) s[t] = LIKES[(int)a.mind][t] * (.62f + .76f * rng.f());
  auto add = [&](Tactic t, float k) { s[(int)t] += k; };
  if (a.hp < 50) add(Tactic::Cover, .45f), add(Tactic::Back, .25f), add(Tactic::Retreat, .7f * (1.1f - M.brave) + (a.hp < 28 ? .35f : 0)), add(Tactic::Push, -.6f), add(Tactic::Flank, -.3f);
  if (ammo < .25f) add(Tactic::Cover, .5f), add(Tactic::Back, .35f), add(Tactic::Push, -.5f);
  if (now - a.hurtT < 1.5f && a.hurtT > 0) add(Tactic::Strafe, .35f), add(Tactic::Cover, .35f), add(Tactic::Hold, -.7f);
  if (foes > near + 1) add(Tactic::Retreat, .3f), add(Tactic::Cover, .3f), add(Tactic::Support, .2f), add(Tactic::Push, -.5f);
  if (foes <= near) add(Tactic::Push, .25f), add(Tactic::Flank, .2f);
  if (d > R * 1.4f) add(Tactic::Push, .65f), add(Tactic::Flank, .3f), add(Tactic::Back, -.9f), add(Tactic::Retreat, -.2f);
  if (d < R * .5f) add(Tactic::Back, .45f), add(Tactic::Push, -.35f);
  if (d < 5) add(Tactic::Strafe, .4f), add(Tactic::Hold, -.6f);
  if (g.cls == GunClass::Sniper) add(Tactic::Vantage, .5f), add(Tactic::Hold, .5f), add(Tactic::Push, -.7f), add(Tactic::Strafe, -.3f);
  if (g.cls == GunClass::Shotgun) add(Tactic::Push, .6f), add(Tactic::Vantage, -.6f), add(Tactic::Hold, -.5f);
  if (a.target >= 0 && visible && a_[a.target].hp < 35) add(Tactic::Push, .3f);
  if (a.goal & 1) add(Tactic::Flank, .5f);
  if (a.goal == 2) add(Tactic::Hold, .2f), add(Tactic::Vantage, .25f);
  s[(int)Tactic::Flank] *= .45f + T.flank * 1.1f, s[(int)Tactic::Cover] *= .5f + T.cover * .8f;
  if (q.mood == 3) add(Tactic::Retreat, .9f), add(Tactic::Back, .4f), add(Tactic::Push, -.8f);
  if (a.squad == a_[0].squad && !attract) add(Tactic::Retreat, -.8f), add(Tactic::Flank, -.2f);
  if (a.role == Role::Boss) add(Tactic::Retreat, -9), add(Tactic::Push, .5f), add(Tactic::Support, -9);
  if (!visible) add(Tactic::Strafe, -9), add(Tactic::Back, -.7f), add(Tactic::Hold, -.3f), add(Tactic::Support, .3f);
  bool ally = false;
  for (int k = 0; k < q.n; ++k) {
    const Actor& b = a_[q.m[k]];
    if (q.m[k] == i || !b.alive) continue;
    if (dist2(b.p, a.p) < 55 * 55) ally = true, s[(int)Tactic::Support] += b.hp < 45 ? .4f : 0;
    if (b.tactic != Tactic::None && (b.act == Act::Fight || b.act == Act::Cover || b.act == Act::Flee)) s[(int)b.tactic] -= .42f;  // que no hagan todos lo mismo
  }
  if (!ally) add(Tactic::Support, -9);
  if (a.tactic != Tactic::None) s[(int)a.tactic] -= a.tactic == Tactic::Cover ? .05f : .38f;
  for (int k = 0; k < 4; ++k) {
    int b = 1;
    for (int t = 2; t < TN; ++t) if (s[t] > s[b]) b = t;
    if (setTactic(i, (Tactic)b)) return;
    s[b] = -99;
  }
  if (!setTactic(i, visible ? Tactic::Hold : Tactic::Push)) a.tacT = now + 1;
}
// Moverse mientras se combate. La punteria la lleva combat(); aqui, los pies
void World::moveFight(int i, float dt) {
  Actor& a = a_[i];
  const GunInfo& g = kGun[(int)a.bag.held()];
  const float R = ideal(g), d = sqrtf(dist2(a.known, a.p)), run = kRun * kBoots[a.bag.tier[SLOT_BOOTS] % 6];
  const bool visible = now - a.seen < .8f;
  const V3 f = flat(a.p, a.known), r{f.z, 0, -f.x};
  a.aiming = 1;
  const float dir = (float)a.slide;
  switch (a.tactic) {
    case Tactic::Push: {  // en zigzag, no en linea recta
      if (now > a.peekT) a.slide = (int8_t)-a.slide, a.peekT = now + rng.r(.7f, 1.5f);
      if (d < maxF2(3.5f, R * .4f)) a.tacT = minF2(a.tacT, now);
      const float v = d > R * 1.5f && !visible ? run : d > R ? 3.3f : 2.4f;
      a.aiming = v < 3.4f, goTo(i, a.p + f * 3 + r * (dir * 1.5f), v, dt);
      break;
    }
    case Tactic::Strafe:
      if (now > a.peekT || !freeStep(a.p, r * dir, 1.1f)) a.slide = (int8_t)-a.slide, a.peekT = now + rng.r(.9f, 2.1f);
      steer(i, a.p + r * ((float)a.slide * 3) + f * clampf((d - R) * .12f, -1.2f, 1.2f), 2.3f, dt);
      break;
    case Tactic::Back:
      if (d > R * 1.7f || !freeStep(a.p, f * -1, 1.0f)) a.tacT = minF2(a.tacT, now);
      steer(i, a.p - f * 3 + r * (dir * .9f), 2.0f, dt);
      break;
    case Tactic::Flank: case Tactic::Vantage: case Tactic::Support: {
      const float m = sqrtf(dist2(a.p, a.post));
      if (m > 1.2f) {
        const bool shoot = visible && (d < R * 1.1f || a.tactic == Tactic::Support) && m < 14;
        a.aiming = shoot, goTo(i, a.post, shoot ? 2.7f : run, dt);
      } else {
        if (a.tactic == Tactic::Support && a.talk >= 0) {  // llega con el companero: si esta mal y le sobra, le pasa un botiquin
          Actor& b = a_[a.talk];
          if (b.alive && b.hp < 45 && a.bag.meds && dist2(b.p, a.p) < 30 && a.talk != 0) { --a.bag.meds, b.hp = minF2(100, b.hp + 40), bond(a.talk, i, 25), episode(a.talk, EP_HELPED, i); if (a.tier == Tier::Near) say(i, "Aguanta, toma esto."); if (snd) snd->at(SFX_HEAL, b.p, .6f); }
          a.talk = -1;
        }
        if (!visible && a.tacT > now + 1.5f) a.tacT = now + 1.5f;
        a.crouch = a.tactic == Tactic::Vantage;
        steer(i, a.p, 0, dt);
      }
      break;
    }
    default: a.crouch = d > 12 && a.skill > 35, steer(i, a.p, 0, dt); break;   // aguanta: quieto y con mas punteria
  }
}
// Cobertura: oculto y recargando; se asoma por el lado que tenga linea, dispara una rafaga y vuelve
void World::moveCover(int i, float dt) {
  Actor& a = a_[i];
  const float d = dist2(a.p, a.post), run = kRun * kBoots[a.bag.tier[SLOT_BOOTS] % 6];
  a.aimYaw = turn(a.aimYaw, yawTo(a.p, a.known), dt * 6);
  if (!a.phase2) {
    if (d > .8f) { goTo(i, a.post, run, dt); if (a.peekT <= 0) a.crouch = 0; return; }
    a.crouch = 1, steer(i, a.p, 0, dt), a.yaw = turn(a.yaw, a.aimYaw, dt * 7);
    if (a.peekT <= 0) a.peekT = now + rng.r(.4f, 1.3f);
    if (a.bag.cur < 2 && a.reload <= 0 && a.bag.mag[a.bag.cur] < kGun[a.bag.gun[a.bag.cur]].mag * .55f) startReload(i);
    if (now < a.peekT || a.reload > 0) return;
    const V3 f = flat(a.post, a.known), r{f.z, 0, -f.x};
    for (float s : {(float)a.slide, -(float)a.slide}) for (float k : {.0f, 1.1f, 1.9f}) {
      const V3 q = a.post + r * (s * k);
      if (k > 0 && (rayBudget_ <= 0 || city->blocked(q.x, q.z, a.p.y + .1f, .36f))) continue;
      --rayBudget_, ++stats.rays;
      if (!see(q + V3{0, 1.45f, 0}, a.known + V3{0, 1.2f, 0})) continue;
      a.way = q, a.phase2 = 1, a.slide = s > 0 ? 1 : -1, a.peekT = now + rng.r(1.1f, 2.4f);
      return;
    }
    a.tacT = minF2(a.tacT, now);  // desde aqui no se ve nada: otra idea
  } else {
    a.aiming = 1, steer(i, a.way, 2.4f, dt);
    if (now > a.peekT || (now - a.hurtT < .3f && a.hurtT > 0) || (a.bag.cur < 2 && !a.bag.mag[a.bag.cur])) a.phase2 = 0, a.peekT = now + rng.r(.7f, 1.8f) * (a.hp < 45 ? 1.5f : 1);
  }
}

// ---- Pensar -----------------------------------------------------------------------------------------------------------------------
void World::think(int i) {
  Actor& a = a_[i];
  ++stats.thinks;
  a.fear = (uint8_t)maxF2(0, a.fear - (now - a.hurtT < 6 ? 0 : 3)), a.anger = (uint8_t)maxF2(0, a.anger - 1), a.stress = (uint8_t)maxF2(0, a.stress - 1);
  perceive(i);
  const MindInfo& M = kMind[(int)a.mind];
  const Tuning& T = kTuning[(int)rules.level];
  Squad& q = sq_[a.squad];
  const bool mate = a.squad == a_[0].squad && !attract;
  if (a.target >= 0 && (!a_[a.target].alive || !enemies(i, a.target))) a.target = -1;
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
    if (a.act == Act::Flee) { if (dist2(a.p, a.post) < 6 || now > a.tacT) { a.tactic = Tactic::None; if (a.hp < 70 && a.bag.meds) a.act = Act::Heal, a.actT = now, a.heal = 3.0f; else a.act = Act::Regroup, a.actT = now, a.target = visible ? a.target : (int16_t)-1; } return; }
    if (a.act == Act::Heal && !visible) return;
    if (a.hp < 55 && a.bag.meds && !visible && since > 1.2f) { a.act = Act::Heal, a.actT = now, a.heal = 3.0f; return; }
    if (visible) {
      if (a.bag.cur == 2 && a.role != Role::Boss) {  // sin municion: por una bolsa si la hay cerca; si no, cuerpo a cuerpo
        const int b = a.act == Act::Loot ? a.prop : nearestBag(a.p, 25, i);
        if (b >= 0 && bag_[b].used) { if (a.act != Act::Loot) a.act = Act::Loot, a.actT = now, a.prop = (int16_t)b, a.way = bag_[b].p, a.path = -1; return; }
        a.act = Act::Chase, a.way = a.known;
        return;
      }
      const bool fighting = a.act == Act::Fight || a.act == Act::Cover;
      // Cambia de idea al acabarse el plazo o si la situacion cambia de golpe
      const bool shaken = now - a.hurtT < .25f && a.hurtT > 0 && (a.tactic == Tactic::Hold || a.hp < 40) && a.tacT - now > .4f && rng.f() < .5f;
      if (!fighting || now >= a.tacT || shaken) chooseTactic(i, true);
      return;
    }
    // No lo ve, pero sabe por donde anda
    if (a.act == Act::Cover) { if (now > a.tacT) a.act = Act::Search, a.actT = now, a.way = a.known, a.wantPath = 1; return; }
    if (a.act == Act::Fight && now < a.tacT && (a.tactic == Tactic::Flank || a.tactic == Tactic::Vantage || a.tactic == Tactic::Support || a.tactic == Tactic::Push)) return;
    const float patience = .8f + M.cover * 3.5f * (d < 45 ? 1 : .3f);
    if (a.act != Act::Search) {
      if (a.act == Act::Fight && since < patience) { a.tactic = Tactic::Hold; return; }   // apunta a la esquina por la que se ha ido
      if (rng.f() < .35f + M.cover * .4f && d < 60) { chooseTactic(i, false); if (a.act == Act::Fight || a.act == Act::Cover || a.act == Act::Flee) return; }
      a.act = Act::Search, a.actT = now, a.tactic = Tactic::None, a.path = -1;
      V3 to = a.known;
      if (a.goal & 1 && d > 14) { const V3 f = flat(a.p, a.known); to = a.known + V3{f.z, 0, -f.x} * (a.goal == 1 ? 15.f : -15.f); }
      if (city->blocked(to.x, to.z, a.p.y + .1f, .4f)) to = a.known;
      a.way = to, a.wantPath = d > 8;
    } else if (dist2(a.p, a.way) < 6) {  // registra los alrededores, cada vez en un sitio distinto y accesible
      for (int k = 0; k < 6; ++k) { V3 p = a.known + V3{rng.r(-13, 13), 0, rng.r(-13, 13)}; p.y = a.p.y; if (!city->blocked(p.x, p.z, p.y + .1f, .4f) && city->cell(p.x, p.z) != G_WATER && !taken(i, p)) { a.way = p, a.wantPath = 1; break; } }
      if (now - a.actT > 9) a.target = -1;
    }
    return;
  }
  a.tactic = Tactic::None;
  // Sin objetivo: repasa la memoria. Lo visto u oido hace poco merece una mirada; ya mirado, se olvida
  if (a.act == Act::Fight || a.act == Act::Cover || a.act == Act::Chase || a.act == Act::Search || a.act == Act::Flee) {
    if (a.act == Act::Search && now - a.actT < 8) { if (dist2(a.p, a.way) < 6) a.way = a.known + V3{rng.r(-10, 10), 0, rng.r(-10, 10)}, a.wantPath = 1; return; }
    Percept* m = nullptr;
    for (Percept& e : a.seenMem) if (e.t > 0 && now - e.t < 14 && e.who >= 0 && e.sure >= 40 && (!m || e.t > m->t)) m = &e;
    if (m && M.brave > .42f && a.hp > 45 && dist2({m->x, m->y, m->z}, a.p) > 16) { a.known = a.way = {m->x, m->y, m->z}, a.act = Act::Search, a.actT = now, a.path = -1, a.wantPath = 1, m->sure = 0; return; }
    a.act = Act::Regroup, a.actT = now, a.path = -1;
  }
  // En calma: curarse, recargar, recoger, hablar
  if (a.act == Act::Heal || a.act == Act::Interact) return;
  if (a.hp < 70 && a.bag.meds) { a.act = Act::Heal, a.actT = now, a.heal = 3.0f; return; }
  if (a.bag.cur < 2 && a.reload <= 0 && a.bag.mag[a.bag.cur] < kGun[a.bag.gun[a.bag.cur]].mag * .6f) startReload(i);
  if (a.act == Act::Loot) { if (a.prop < 0 || !bag_[a.prop].used || now - a.actT > 14) a.act = Act::Travel, a.prop = -1; return; }
  if (a.act == Act::ToCar) { if (q.car < 0 || now - a.actT > 16) a.act = Act::Travel, q.car = -1; return; }
  if (rng.f() < .25f * T.loot + (gun ? 0 : .4f)) {
    const int b = nearestBag(a.p, gun ? 22 : 45, i);
    if (b >= 0 && (a.tier != Tier::Near || fabsf(bag_[b].p.y - a.p.y) < 3)) { a.act = Act::Loot, a.actT = now, a.prop = (int16_t)b, a.way = bag_[b].p, a.path = -1, a.wantPath = 1; return; }
  }
  if (a.tier == Tier::Near && q.n > 1 && now - a.sayT > 14 && now - subT > 6 && rng.f() < .016f * M.talk * (mate ? 2.f : 1)) {
    const int k = q.m[rng.i(q.n)];
    if (k != i && a_[k].alive && dist2(a_[k].p, a.p) < 60) chat(i, k);
  }
  a.act = q.lead == i ? Act::Travel : mate && q.plan == 1 ? Act::Guard : Act::Regroup;
}
void World::moveActor(int i, float dt) {
  Actor& a = a_[i];
  if (a.car >= 0) { const Vehicle& c = car_[a.car]; a.p = c.p, a.yaw = c.yaw, a.speed = 0, a.v = c.v; return; }
  if (a.stun > 0) {  // derribado por un vehiculo: rueda, para y se levanta solo
    a.stun -= dt, a.aiming = a.crouch = 0;
    const float k = maxF2(0, 1 - dt * 4.5f);
    a.v.x *= k, a.v.z *= k, a.p.x += a.v.x * dt, a.p.z += a.v.z * dt;
    city->collide(a.p, kBody, 1.7f), carHit(a.p, kBody);
    a.p.y += (city->ground(a.p.x, a.p.z, a.p.y + .3f) - a.p.y) * minF2(1, dt * 14), a.speed = 0, a.was = a.p, a.want = a.probeT = 0;
    if (a.stun <= 0) a.stun = 0, a.act = a.target >= 0 ? Act::Fight : Act::Regroup, a.actT = now, a.tacT = 0, a.path = -1;
    return;
  }
  const Squad* q = a.squad >= 0 ? sq_ + a.squad : nullptr;
  const float boots = kBoots[a.bag.tier[SLOT_BOOTS] % 6], run = kRun * boots * (a.hp < 30 ? .8f : 1), walk = kWalk * (.92f + (float)(a.voice & 31) * .008f);
  a.aiming = a.crouch = 0;
  const bool out = q && q->rival && !inZone(a.p);
  switch (a.act) {
    case Act::Travel: {
      if (q && q->lead != i && q->lead >= 0 && a_[q->lead].alive) { a.act = Act::Regroup; steer(i, a.p, 0, dt); break; }
      // El jefe no deja atras a los suyos: afloja si se alejan
      float far = 0;
      if (q) for (int k = 0; k < q->n; ++k) if (q->m[k] != i && a_[q->m[k]].car < 0 && a_[q->m[k]].tier == a.tier) far = maxF2(far, dist2(a_[q->m[k]].p, a.p));
      const float pace = out || (q && q->mood == 3) ? run : q && q->mood == 1 ? run * .85f : hash((uint32_t)i, (uint32_t)(now / 20)) % 3 ? walk * 1.45f : run * .8f;
      if (!walkRoute(i, 5)) { if (q && q->lead == i) sq_[a.squad].planT = -1e3f, sq_[a.squad].dest = -1; else route(i, (int)(rng.u() % (uint32_t)city->nNode)); }
      goTo(i, a.way, far > 34 * 34 ? .8f : far > 18 * 18 ? minF2(pace, walk) : pace, dt);
      break;
    }
    case Act::Regroup: {  // cada uno en su hueco: abierto en marcha, mas junto si el jefe para
      if (!q || q->lead < 0 || q->lead == i || !a_[q->lead].alive) { a.act = Act::Travel; steer(i, a.p, 0, dt); break; }
      const Actor& L = a_[q->lead];
      int k = 0;
      while (k < q->n && q->m[k] != i) ++k;
      if (L.car >= 0) { V3 to = L.p + V3{sinF((float)k * 2.1f) * 4, 0, cosF((float)k * 2.1f) * 4}; goTo(i, to, dist2(to, a.p) > 9 ? run : 0, dt); break; }
      const float wide = L.speed > .5f ? 1.35f : 1;
      const V3 f = fwd(L.yaw), r{f.z, 0, -f.x};
      V3 to = L.p + r * ((k & 1 ? 1.f : -1.f) * (2.4f + .5f * (float)(k / 2)) * wide) - f * ((1.4f + (float)(k / 2) * 2.2f) * wide);
      if (city->blocked(to.x, to.z, L.p.y + .1f, .4f)) to = L.p - f * (1.8f + (float)k * 1.3f);  // en un paso estrecho, en fila
      const float d = sqrtf(dist2(to, a.p));
      if (d > 60 && a.path < 0) { a.dest = (int16_t)city->nearestNode(L.p.x, L.p.z); if (walkRoute(i, 6)) { goTo(i, a.way, run, dt); break; } }
      if (d < 1.3f && L.speed < .4f) { steer(i, a.p, 0, dt), a.yaw = turn(a.yaw, L.yaw + (float)k * 1.9f + .35f * sinF(now * .4f + (float)i), dt * 2), a.crouch = L.crouch || (q->mood == 2 && (k & 1)); break; }  // vigila su sector
      goTo(i, to, clampf(L.speed + (d - .6f) * .8f, .9f, run * 1.1f), dt);
      a.crouch = L.crouch && d < 6;
      break;
    }
    case Act::Guard: steer(i, a.p, 0, dt), a.yaw = turn(a.yaw, a.aimYaw + .8f * sinF(now * .3f + (float)i), dt), a.crouch = 1; break;
    case Act::Fight: moveFight(i, dt); break;
    case Act::Cover: moveCover(i, dt); break;
    case Act::Chase: { a.way = a.known; goTo(i, a.way, run, dt); if (a.target >= 0 && dist2(a.p, a_[a.target].p) < 3.2f && a.cool <= 0) a.yaw = yawTo(a.p, a_[a.target].p), swing(i); break; }
    case Act::Search: goTo(i, a.way, dist2(a.p, a.way) > 200 ? run * .85f : 2.4f, dt); a.aimYaw = yawTo(a.p, a.known); break;
    case Act::Flee: goTo(i, a.post, run, dt); break;
    case Act::Heal: steer(i, a.p, 0, dt); a.crouch = 1; if ((a.heal -= dt) <= 0) { if (a.bag.meds) healNow(i); a.act = Act::Regroup, a.actT = now; } break;
    case Act::Loot: if (a.prop >= 0 && bag_[a.prop].used) { goTo(i, a.way, dist2(a.p, a.way) > 30 || a.target >= 0 ? run : 2.4f, dt); if (dist2(a.p, a.way) < 1.7f) { a.act = Act::Interact, a.actT = now; } } else a.act = Act::Regroup; break;
    case Act::Interact: steer(i, a.p, 0, dt); a.crouch = 1; if (now - a.actT > (a.target >= 0 ? .6f : 1.2f)) { if (a.prop >= 0 && bag_[a.prop].used) pickUp(i, a.prop); a.prop = -1, a.act = Act::Regroup, a.actT = now; } break;
    case Act::ToCar: {
      if (!q || q->car < 0 || car_[q->car].state == Traffic::Wreck || car_[q->car].fuse > 0) { a.act = Act::Regroup; steer(i, a.p, 0, dt); break; }
      const Vehicle& c = car_[q->car];
      const V3 r = fwd(c.yaw + PI / 2);
      const float s = dot(a.p - c.p, r) > 0 ? 1.f : -1.f;
      const V3 door = c.p + r * (s * (kCar[(int)c.kind].width / 2 + .5f));
      goTo(i, door, run, dt);
      if (dist2(a.p, door) < 1.9f) enterCar(i, q->car, q->lead == i ? 0 : -1);
      break;
    }
    default: a.act = Act::Regroup, a.actT = now; steer(i, a.p, 0, dt); break;
  }
}
}  // namespace nr
