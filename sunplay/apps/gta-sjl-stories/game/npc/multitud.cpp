#include "game/npc/multitud.h"
#include <algorithm>
#include <new>
namespace gp4 {
namespace {
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
V3 ahead(float yaw) { return {sinF(yaw), 0, cosF(yaw)}; }
// Gente por metro de acera a la mejor hora, y gente por cada mil metros cuadrados de plaza, playa o cesped
constexpr float kStreetD[WZ_COUNT] = {.250f, .270f, .085f, .060f, .210f, .040f, .004f, .003f, .020f, .060f};
constexpr float kOpenD[WZ_COUNT] = {6.5f, 6.5f, 2.6f, 1.6f, 5.f, .5f, .10f, .05f, 0, 2.6f};
// Cada barrio tiene sus horas: oficinas de dia, playa y centro hasta la noche
float hourly(int zone, float h) {
  static const float D[] = {.10f, .05f, .04f, .04f, .05f, .16f, .40f, .82f, .95f, .85f, .88f, .95f, 1, 1, .95f, .92f, .95f, 1, 1, .95f, .80f, .62f, .42f, .22f, .10f};
  const int i = (int)clampf(h, 0, 23.99f);
  float k = D[i] + (D[i + 1] - D[i]) * (h - (float)i);
  if (zone == WZ_FINANCIAL) k = h > 19 ? fmaxf(k, .9f - (h - 19) * .12f) : k;   // las avenidas comerciales siguen llenas hasta tarde
  else if (zone == WZ_BEACH) k = h > 19 ? fmaxf(k, .78f - (h - 19) * .07f) : h < 2.5f ? .34f : k * (h < 9 ? .5f : 1);
  else if (zone == WZ_DOWNTOWN) k = h > 20 ? fmaxf(k, .8f - (h - 20) * .1f) : h < 2 ? .30f : k;
  else if (zone == WZ_INDUSTRIAL) k *= h > 6 && h < 19 ? 1 : .3f;
  return k;
}
constexpr float kStride = 1.38f;                 // metros que avanza cada ciclo de dos pasos, andando
}  // namespace

bool Multitud::begin(WorldData* w, const Collision* c, Traffic* t, const Figuras* f, const People* people, Crowd* crowd) {
  C_ = crowd, w_ = w, c_ = c, t_ = t, fig_ = f, people_ = people;
  g = (Gente*)bigAlloc(sizeof(Gente) * kMax), lut_ = (uint16_t(*)[64])bigAlloc(sizeof(uint16_t[64]) * (kMax + Crowd::kMax)), st_ = (Street*)bigAlloc(sizeof(Street) * kStreets);
  mark_ = (uint8_t*)bigAlloc((size_t)w->nedge);
  if (!g || !lut_ || !st_ || !mark_) return false;
  for (int i = 0; i < kMax; ++i) new (g + i) Gente;
  memset(mark_, 0, (size_t)w->nedge);
  door_ = (Door*)bigAlloc(sizeof(Door) * kDoorPage * WorldData::kPages), doorOf_ = (uint16_t*)bigAlloc(2 * (size_t)w->nedge), doorN_ = (uint8_t*)bigAlloc((size_t)w->nedge);
  if (!door_ || !doorOf_ || !doorN_) return false;
  ndoor_ = kDoorPage * WorldData::kPages;
  for (int i = 0; i < ndoor_; ++i) door_[i] = Door{}, door_[i].edge = -1, door_[i].at = {-1e6f, 0, -1e6f};
  w->use(this);
  return true;
}
// Que comercios dan a cada calle: los locales, los puestos y todas las casas con negocio en la planta baja
void Multitud::pageIn(int slot) {
  Door* const D = door_ + slot * kDoorPage;
  int n = 0;
  const vi::Page& P = vi::mundo->slot(slot);
  auto put = [&](int poi, V3 at, V3 out, float reach) {
    float s, l;
    if (n >= kDoorPage) return;
    const int e = w_->nearestEdge(at.x, at.z, reach, &s, &l);
    if (e < 0 || e / WorldData::kE != slot || w_->edge[e].sw <= 0) return;
    if (out.x == 0 && out.z == 0) { const V3 mid = w_->along(e, s, 0); out = norm(V3{at.x - mid.x, 0, at.z - mid.z}); }   // se compra de espaldas a la calzada
    D[n++] = {(int16_t)poi, (int16_t)e, s, (int8_t)(l >= 0 ? 1 : -1), at, out};
  };
  for (int i = 0; i < w_->npoi; ++i) if (const WPoi& o = w_->poi[i]; o.x >= P.X && o.z >= P.Z && o.x < P.X + kBigSize && o.z < P.Z + kBigSize) put(i, {o.x, o.y, o.z}, {-sinF(o.yaw), 0, -cosF(o.yaw)}, 30);
  for (int i = slot * WorldData::kP; i < (slot + 1) * WorldData::kP; ++i) if (const WProp& q = w_->prop[i]; q.kind == (int)PropKind::Kiosk || q.kind == (int)PropKind::Umbrella) put(-1, WorldData::propPos(q), {}, 20);
  for (int k = 0; k < P.ncasa; ++k) {
    const PCasa& q = P.casa[k];
    const auto st = (vi::Style)q.style;
    const bool shop = st == vi::Style::Corner || st == vi::Style::Mall || st == vi::Style::Shops || st == vi::Style::Mercado || (st == vi::Style::Casa && (q.look >> 3 & 3) == 2);
    if (!shop || q.sign) continue;                 // con numero de local ya esta
    const vi::Building b = vi::mundo->casa(vi::Mundo::casaId(slot, k));
    put(-2, b.world({(vi::hash01(b.seed, 5) - .5f) * b.w() * .5f, b.y, b.d() * .5f}), {b.s, 0, b.c}, 14);
  }
  std::sort(D, D + n, [](const Door& a, const Door& b) { return a.edge < b.edge; });
  for (int i = n; i < kDoorPage; ++i) D[i] = Door{}, D[i].edge = -1, D[i].at = {-1e6f, 0, -1e6f};
  memset(doorN_ + slot * WorldData::kE, 0, WorldData::kE);
  for (int i = n - 1; i >= 0; --i) doorOf_[D[i].edge] = (uint16_t)(slot * kDoorPage + i), ++doorN_[D[i].edge];
  streetT_ = 0;
}
void Multitud::pageOut(int slot) {
  auto in = [&](int e) { return e >= 0 && e / WorldData::kE == slot; };
  for (int i = 0; i < kMax; ++i) if (g[i].folk >= 0 && in(g[i].edge)) drop(i, *C_);
  for (int i = slot * kDoorPage; i < (slot + 1) * kDoorPage; ++i) door_[i] = Door{}, door_[i].edge = -1, door_[i].at = {-1e6f, 0, -1e6f};
  memset(doorN_ + slot * WorldData::kE, 0, WorldData::kE), memset(mark_, 0, (size_t)w_->nedge);
  nst_ = nnear_ = 0, streetT_ = 0;
}
void Multitud::clear(Crowd& C) {
  for (int i = 0; i < kMax; ++i) if (g[i].folk >= 0) C.folk.vida[g[i].folk].cuerpo = 0, g[i] = Gente{};
  nst_ = 0, streetT_ = 0, top_ = 0, owed_ = 0;
  memset(mark_, 0, (size_t)w_->nedge);
}
void Multitud::drop(int i, Crowd& C) {
  for (int k = 0; k < top_; ++k)
    if (k != i && g[k].folk >= 0 && g[k].lead == i) C.folk.vida[g[k].folk].cuerpo = 0, g[k].folk = -1;
  if (g[i].folk >= 0) C.folk.vida[g[i].folk].cuerpo = 0, g[i].folk = -1;
}
// Nadie aparece ni desaparece delante del jugador: o esta tan lejos que mide tres puntos, o fuera de la vista, o detras de un edificio
bool Multitud::unseen(const Crowd::Context& c, V3 p) const {
  if (c.fill) return true;
  const float d = flat(c.camera, p);
  if (d > 97) return true;
  if (d < 13) return false;
  const V3 m{p.x, p.y + 1, p.z};
  return !c.gfx->visible(m, 2.4f) || c.gfx->covered(m, 1.3f, 1.1f, .6f);
}
int Multitud::add(int who, Crowd& C) {
  if (who < 0) return -1;
  Vida& v = C.folk.vida[who];
  if (v.cuerpo || v.busy || C.folk.memo[who].slot >= 0) return -1;
  if (const int k = C.folk.car(who); k >= 0 && t_->fleet().car[k].st == Fleet::St::Light) return -1;   // va conduciendo
  int i = 0;
  while (i < kMax && g[i].folk >= 0) ++i;
  if (i == kMax) return -1;
  if (i >= top_) top_ = i + 1;
  Gente& q = g[i];
  q = Gente{};
  q.folk = (int16_t)who, v.cuerpo = 2;
  const Look l = C.folk.look(who);
  q.sub = (uint8_t)fig_->person(l.body), q.fresh = true;
  q.v = 1.12f + .6f * C.folk.temper(who, 4) - (C.folk.elder(who) ? .28f : 0), q.phase = rng_.f();
  return i;
}
// Los suyos: familia o amigos que tambien tienen el rato libre
int Multitud::bring(int i, Crowd& C, int max) {
  int who[3], got = 0;
  const int n = C.folk.company(g[i].folk, who, max, rng_.u());
  for (int k = 0; k < n; ++k) {
    const int j = add(who[k], C);
    if (j < 0) continue;
    Gente& q = g[j];
    q.lead = (int16_t)i, q.rank = (uint8_t)++got, q.v = g[i].v;
  }
  g[i].n = (uint8_t)(1 + got);
  if (got) g[i].v = fminf(g[i].v, 1.45f), ++stats.groups;
  return got;
}
// Calles de alrededor y cuanta gente les toca a cada acera
void Multitud::streets(const Crowd::Context& c) {
  for (int k = 0; k < nst_; ++k) mark_[st_[k].e] = 0;
  nst_ = 0;
  const float R = kRadio, x = c.focus.x + clampf(c.playerVel.x, -30, 30) * .8f, z = c.focus.z + clampf(c.playerVel.z, -30, 30) * .8f;
  float all = 0;
  const float wet = 1 - .72f * c.rain;
  const int half = (int)(c.hour * 2);
  w_->edgesIn(x - R, z - R, x + R, z + R, [&](int e) {
    const WEdge& E = w_->edge[e];
    if (E.sw <= 0 || mark_[e] || nst_ == kStreets) return;
    const WPt* p = w_->pt + E.firstPt;
    float a = 1e9f, b = -1;
    for (int i = 0; i + 1 < E.npt; ++i) {        // que trozo queda dentro del circulo
      const float ux = p[i + 1].x - p[i].x, uz = p[i + 1].z - p[i].z, fx = p[i].x - x, fz = p[i].z - z, A = ux * ux + uz * uz, B = fx * ux + fz * uz, D = B * B - A * (fx * fx + fz * fz - R * R);
      if (A < 1e-6f || D <= 0) continue;
      const float r = sqrtf(D), t0 = fmaxf(0, (-B - r) / A), t1 = fminf(1, (-B + r) / A);
      if (t0 >= t1) continue;
      a = fminf(a, mix(p[i].s, p[i + 1].s, t0)), b = fmaxf(b, mix(p[i].s, p[i + 1].s, t1));
    }
    a = fmaxf(a, E.trimA + 4), b = fminf(b, E.len - E.trimB - 4);
    if (b - a < 6) return;
    Street& q = st_[nst_++];
    mark_[e] = (uint8_t)nst_, q = {(int16_t)e, a, b, {}, {}, {}};
    // Lo que queda lejos lo tapan casi siempre los edificios: ahi basta con la mitad
    const V3 mid = w_->along(e, clampf((a + b) * .5f, a, b), 0);
    const float dm = flat(mid, {x, 0, z}), near = dm < 50 ? 1 : 1 - .5f * clampf((dm - 50) / (R - 50), 0, 1);
    const float k = near * kStreetD[E.zone % WZ_COUNT] * hourly(E.zone, c.hour) * wet * (E.cls == WC_AVENUE ? 1.25f : 1.f) * (b - a) * density;
    for (int s = 0; s < 2; ++s) all += q.want[s] = k * (.62f + .76f * vi::hash01((uint32_t)(e * 2 + s), (uint32_t)half));   // unas aceras mas llenas que otras
  });
  nnear_ = 0;
  for (int i = 0; i < ndoor_ && nnear_ < 24; ++i) if (flat(door_[i].at, c.focus) < R * .85f) near_[nnear_++] = (int16_t)i;
  // Plazas, parques y playa: que parte de los alrededores es suelo donde estar. Se tantea y se guarda la media
  int hit = 0;
  for (int k = 0; k < 6; ++k) {
    const float a = rng_.r(0, 2 * PI), r = R * sqrtf(rng_.f());
    uint8_t m;
    hit += C_->open({x + sinF(a) * r, c.focus.y, z + cosF(a) * r}, m) && m != GM_SIDEWALK;
  }
  const float fresh = (float)hit / 6;
  share_ = c.fill || share_ < 0 ? fresh : share_ + (fresh - share_) * .12f;
  const int zone = w_->zoneAt(x, z);
  const float open = share_ * PI * R * R * .001f * kOpenD[zone % WZ_COUNT] * hourly(zone, c.hour) * (1 - .85f * c.rain) * density;
  all += open;
  const float top = (float)std::min(limit, kMax - 12) * (c.huida ? .10f : c.quiet ? .60f : 1.f), k = all > top ? top / all : 1;   // en mision, menos bulto
  for (int i = 0; i < nst_; ++i) for (float& q : st_[i].want) q *= k;
  wantOpen_ = open * k, stats.want = all * k;
}
void Multitud::populate(const Crowd::Context& c, Crowd& C, int tries) {
  for (; tries > 0; --tries) {
    const uint32_t r = rng_.u();
    if (r % 7 == 0 && haveOpen_ < wantOpen_ && open(c, C)) continue;
    if (r % 11 == 1 && bench(c, C)) continue;
    if (r % 13 == 2 && stop(c, C)) continue;
    if (r % 17 == 3 && queue(c, C)) continue;
    if (r % 23 == 4 && show(c, C)) continue;
    if (!nst_) continue;
    int k = (int)((r >> 8) % (uint32_t)nst_), s = (int)(r >> 7 & 1);
    // La calle mas necesitada de unas cuantas al azar
    float need = 0;
    int bk = -1, bs = 0;
    for (int z = 0; z < 8; ++z) {
      const Street& q = st_[k];
      if (const float f = q.want[s] - (float)q.have[s]; f > need) need = f, bk = k, bs = s;
      k = (k + 7) % nst_, s ^= z & 1;
    }
    if (bk < 0 || need < rng_.f()) continue;     // con decimales: 0,3 personas son una de cada tres veces
    place(bk, bs, c, C);
  }
}
bool Multitud::place(int k, int s, const Crowd::Context& c, Crowd& C) {
  Street& S = st_[k];
  const WEdge& E = w_->edge[S.e];
  Gente t;
  t.edge = S.e, t.side = s ? 1 : -1, t.dir = rng_.f() < .5f ? 1 : -1, t.s = rng_.r(S.s0, S.s1);
  // Se circula por la derecha: los que van y los que vienen no se atraviesan
  t.u = t.dir * t.side > 0 ? rng_.r(.56f, .98f) : rng_.r(.02f, .44f);
  if (E.special && t.s > E.spA - 2 && t.s < E.spB + 2) return false;
  V3 d;
  t.p = w_->along(S.e, t.s, (float)t.side * lat(S.e, t.u), &d), t.p.y += .14f;
  if (reserved(c, t.p) || !unseen(c, t.p)) return false;
  const int i = add(C.folk.pick(t.p, rng_.u(), E.zone), C);
  if (i < 0) return false;
  Gente& q = g[i];
  q.edge = t.edge, q.side = t.side, q.dir = t.dir, q.s = t.s, q.u = t.u, q.p = t.p, q.yaw = rumbo(d.x * t.dir, d.z * t.dir);
  const int who = q.folk;
  const bool sport = C.folk.has(who, H_SPORTY) && C.folk.age(who) < 66 && ((c.hour > 6.3f && c.hour < 9.6f) || (c.hour > 17.4f && c.hour < 20.6f));
  if (sport && rng_.f() < .35f) { q.jog = true, q.v = 2.6f + .7f * C.folk.temper(who, 4); ++S.have[s]; return true; }
  const int m = rng_.f() < (C.folk.vida[who].cita != 0xFFFF ? .95f : .55f) ? bring(i, C, 3) : 0;
  S.have[s] = (uint8_t)(S.have[s] + 1 + m);
  const float r = rng_.f();
  if (m && r > .80f && c.rain < .5f) {           // han quedado aqui: los otros vienen de frente por la misma acera
    const float s2 = q.s + (float)q.dir * rng_.r(22, 48);
    if (s2 > E.trimA + 4 && s2 < E.len - E.trimB - 4 && unseen(c, onPath(q, s2))) {
      int lead = -1;
      for (int j = 0; j < top_; ++j) {
        Gente& o = g[j];
        if (o.folk < 0 || o.lead != i) continue;
        o.edge = q.edge, o.side = q.side, o.dir = (int8_t)-q.dir, o.u = 1 - q.u, o.s = s2;
        if (lead < 0 || C.folk.relation(g[lead].folk, o.folk) == Bond::None) lead = lead < 0 ? j : lead, o.lead = -1, o.rank = 0, o.n = 1, o.p = onPath(o, o.s), o.yaw = wrap(q.yaw + PI);
        else o.lead = (int16_t)lead, o.rank = g[lead].n++, o.p = g[lead].p;
      }
      q.n = 1;
      return true;
    }
  }
  if (m && r < .34f && c.rain < .5f) q.st = St::Talk, q.t = rng_.r(15, 90), q.yaw = rng_.r(-PI, PI);
  else if (!m && r < .24f) still(q, c), q.t *= rng_.r(.3f, 2);
  for (int j = 0; m && j < top_; ++j) if (g[j].folk >= 0 && g[j].lead == i) g[j].p = q.p, follow(j, 9);   // cada uno en su sitio
  return true;
}
// Se para un momento: el telefono, un escaparate, a mirar
void Multitud::still(Gente& q, const Crowd::Context& c) {
  const float r = rng_.f();
  q.st = St::Stand, q.t = rng_.r(4, 16);
  if (c.rain > .4f || r < .40f) q.act = FP_PHONE, q.why = Telefono;
  else if (r < .72f && q.edge >= 0) {            // escaparate: pegado a la fachada y de espaldas a la calle
    V3 d;
    w_->along(q.edge, q.s, 0, &d);
    const float k = (float)q.side;
    q.act = FP_IDLE, q.why = Escaparate, q.yaw = rumbo(-d.z * k, d.x * k) + rng_.r(-.4f, .4f);
  } else q.act = (uint8_t)(FP_IDLE + (rng_.u() & 1)), q.why = 0, q.yaw += rng_.r(-1.4f, 1.4f);
}
bool Multitud::open(const Crowd::Context& c, Crowd& C) {
  const float a = rng_.r(0, 2 * PI), r = kRadio * sqrtf(rng_.f());
  V3 p{c.focus.x + sinF(a) * r, c.focus.y, c.focus.z + cosF(a) * r};
  uint8_t m;
  if (!C.open(p, m) || m == GM_SIDEWALK) return false;
  if (const int z = w_->zoneAt(p.x, p.z); (z == WZ_FOREST || z == WZ_MOUNTAIN) && rng_.f() < .8f) return false;
  if (GroundHit h; c_->ground(p.x, p.z, p.y + 2.5f, h)) p.y = h.y;
  if (reserved(c, p) || !unseen(c, p)) return false;
  const int i = add(C.folk.pick(p, rng_.u(), w_->zoneAt(p.x, p.z)), C);
  if (i < 0) return false;
  Gente& q = g[i];
  c_->push(p, .3f, 1.6f);
  q.p = q.home = q.to = p, q.yaw = rng_.r(-PI, PI), q.st = St::Roam, q.v *= .85f;
  const int m2 = rng_.f() < .72f ? bring(i, C, 3) : 0;
  const float k = rng_.f();
  if (m2 && k < .30f && (m == GM_GRASS || m == GM_SAND) && c.rain < .1f) q.st = St::Talk, q.t = rng_.r(60, 200), q.why = Suelo, q.act = FP_SIT;   // de merienda
  else if (m2 && k < .72f) q.st = St::Talk, q.t = rng_.r(25, 120);
  else if (k < .5f) q.st = St::Stand, q.t = rng_.r(8, 40), q.act = m == GM_SAND || k < .16f ? FP_SIT : k < .3f ? FP_PHONE : FP_IDLE;
  if (q.act == FP_SIT) q.p.y -= .40f;            // en el suelo, no en un banco
  for (int j = 0; m2 && j < top_; ++j) if (g[j].folk >= 0 && g[j].lead == i) g[j].p = q.p, follow(j, 9);
  haveOpen_ += 1 + m2;
  return true;
}
bool Multitud::bench(const Crowd::Context& c, Crowd& C) {
  if (c.rain > .3f || hourly(w_->zoneAt(c.focus.x, c.focus.z), c.hour) * density < rng_.f()) return false;
  const float a = rng_.r(0, 2 * PI), r = kRadio * .8f * sqrtf(rng_.f());
  const int s = WorldData::sectorAt(c.focus.x + sinF(a) * r, c.focus.z + cosF(a) * r);
  if (s < 0) return false;
  const WorldData::Range R_ = w_->props(s);
  for (uint32_t j = R_.a, e = R_.b; j < e; ++j) {
    const WProp& b = w_->prop[j];
    if (b.kind != (int)PropKind::Bench || rng_.f() < .4f) continue;
    const V3 at = WorldData::propPos(b);
    if (flat(at, c.focus) > kRadio || reserved(c, at) || !unseen(c, at)) continue;
    bool busy = false;
    for (int i = 0; i < top_ && !busy; ++i) busy = g[i].folk >= 0 && g[i].st == St::Sit && flat(g[i].p, at) < 1.6f;
    for (const Ped& o : C.ped) busy |= o.on && flat(o.p, at) < 1.6f;
    if (busy) continue;
    const int i = add(C.folk.pick(at, rng_.u(), w_->zoneAt(at.x, at.z)), C);
    if (i < 0) return false;
    const int m = rng_.f() < .6f ? bring(i, C, 1) : 0;
    const float ya = (float)b.yaw * (2 * PI / 256);
    auto sit = [&](Gente& q, float x) {
      q.st = St::Sit, q.act = FP_SIT, q.yaw = ya, q.t = rng_.r(30, 140);
      q.p = at + V3{sinF(ya) * .02f + cosF(ya) * x, .02f, cosF(ya) * .02f - sinF(ya) * x}, q.home = at + V3{sinF(ya) * .8f, 0, cosF(ya) * .8f};
    };
    sit(g[i], m ? -.42f : 0);
    for (int q = 0; m && q < top_; ++q) if (g[q].folk >= 0 && g[q].lead == i) sit(g[q], .42f);
    return true;
  }
  return false;
}
bool Multitud::stop(const Crowd::Context& c, Crowd& C) {   // en la marquesina, mirando a la calzada
  if (!t_->nstops() || hourly(w_->zoneAt(c.focus.x, c.focus.z), c.hour) < rng_.f()) return false;
  const BusStop& b = t_->stops()[rng_.i(t_->nstops())];
  if (b.lane < 0) return false;
  if (flat(b.p, c.focus) > kRadio || reserved(c, b.p) || !unseen(c, b.p)) return false;
  int n = 0;
  for (int i = 0; i < top_; ++i) n += g[i].folk >= 0 && flat(g[i].p, b.p) < 5;
  if (n >= 4) return false;
  const int i = add(C.folk.pick(b.p, rng_.u(), w_->zoneAt(b.p.x, b.p.z)), C);
  if (i < 0) return false;
  Gente& q = g[i];
  V3 d;
  q.p = t_->lanes.at(b.lane, b.s + rng_.r(-3, 3), t_->lanes.E(b.lane).hw + rng_.r(1.2f, 2.4f), &d), q.p.y += .14f;
  q.st = St::Stand, q.why = Autobus, q.act = rng_.f() < .4f ? FP_PHONE : FP_IDLE, q.t = rng_.r(40, 120), q.yaw = rumbo(d.z, -d.x) + rng_.r(-.5f, .5f);
  q.edge = (int16_t)Lanes::edge(b.lane), q.side = Lanes::dir(b.lane) ? -1 : 1, q.dir = 1;
  const WEdge& E = w_->edge[q.edge];
  q.s = Lanes::dir(b.lane) ? E.len - E.trimB - b.s : E.trimA + b.s;
  return true;
}
// El sitio de cada uno en la fila: a un lado de la puerta y pegados a la fachada
V3 Multitud::turnoFila(int d, int k, float* yaw) const {
  const V3 o = door_[d].at, out = door_[d].out, side = V3{-out.z, 0, out.x} * (o.x + o.z > floorf(o.x + o.z) + .5f ? 1.f : -1.f);
  const bool puesto = door_[d].poi == -1;        // en el quiosco, el primero esta ante el mostrador
  *yaw = puesto && !k ? rumbo(-out.x, -out.z) : rumbo(-side.x, -side.z);
  return o + out * ((puesto ? 1.65f : .95f) + .12f * (float)(k & 1)) + side * ((puesto ? 0 : 1.1f) + .82f * (float)k);
}
bool Multitud::queue(const Crowd::Context& c, Crowd& C) {
  if (!nnear_ || c.hour < 8 || c.hour > 22 || c.rain > .5f || c.quiet) return false;
  const int d = near_[rng_.i(nnear_)];
  const V3 at = door_[d].at;
  const uint32_t h = vi::hash((uint32_t)d * 7u + 3u, (uint32_t)(c.hour * 1.5f));
  if (h % 5 > 2) return false;                   // a cada hora, unos comercios con gente esperando y otros no
  const int most = 2 + (int)(h >> 8 & 3);
  int last = -1;
  for (int i = 0; i < top_; ++i) if (g[i].folk >= 0 && g[i].why == Fila && g[i].next == d) last = std::max(last, (int)g[i].nside);
  for (const Ped& p : C.ped) if (p.on && p.why == Fila && flat(p.p, at) < 8) return false;   // a esa ya le ha dado cuerpo el jugador
  if (last + 1 >= most) return false;
  float ya;
  V3 p = turnoFila(d, last + 1, &ya);
  uint8_t m;
  if (!C.open(p, m) || reserved(c, p) || !unseen(c, p)) return false;
  if (GroundHit q; c_->ground(p.x, p.z, p.y + 1.5f, q)) p.y = q.y;
  const int i = add(C.folk.pick(p, rng_.u(), w_->zoneAt(p.x, p.z)), C);
  if (i < 0) return false;
  Gente& q = g[i];
  q.p = q.to = q.home = p, q.yaw = ya, q.st = St::Stand, q.why = Fila, q.next = (int16_t)d, q.nside = (int8_t)(last + 1), q.t = last < 0 ? rng_.r(6, 20) : 90, q.act = rng_.f() < .3f ? FP_PHONE : FP_IDLE;
  q.edge = door_[d].edge, q.side = door_[d].side, q.dir = rng_.f() < .5f ? 1 : -1, q.s = clampf(door_[d].s, w_->edge[q.edge].trimA + 3.1f, w_->edge[q.edge].len - w_->edge[q.edge].trimB - 3.1f);
  return true;
}
bool Multitud::show(const Crowd::Context& c, Crowd& C) {
  if (c.hour < 10 || c.hour > 23.5f || c.rain > .15f || c.quiet || wantOpen_ < 10 || stats.artistas) return false;
  const float a = rng_.r(0, 2 * PI), r = kRadio * .8f * sqrtf(rng_.f());
  V3 at{c.focus.x + sinF(a) * r, c.focus.y, c.focus.z + cosF(a) * r};
  uint8_t m;
  if (!C.open(at, m) || m == GM_SIDEWALK) return false;
  if (const int z = w_->zoneAt(at.x, at.z); z != WZ_DOWNTOWN && z != WZ_FINANCIAL && z != WZ_BEACH && z != WZ_PARK) return false;
  if (vi::hash((uint32_t)(at.x / 140) * 71u + (uint32_t)(at.z / 140), (uint32_t)c.hour) % 5 > 1) return false;   // a esa hora, en unas plazas si y en otras no
  for (const Ped& p : C.ped) if (p.on && p.why == Artista) return false;
  auto suelo = [&](V3& p) { if (GroundHit h; c_->ground(p.x, p.z, p.y + 2.5f, h)) p.y = h.y; };
  suelo(at);
  bool lejos = !reserved(c, at) && unseen(c, at);
  for (int k = 0; k < 4 && lejos; ++k) lejos = unseen(c, at + ahead((float)k * PI * .5f) * 3.8f);   // el corro entero tiene que salir donde nadie mira
  if (!lejos) return false;
  float s, l;                                    // de cara a la calle, que es de donde llega la gente
  const int e = w_->nearestEdge(at.x, at.z, 60, &s, &l);
  const V3 calle = e >= 0 ? w_->along(e, s, 0) : c.focus;
  const float ya = rumbo(calle.x - at.x, calle.z - at.z);
  const int i = add(C.folk.pick(at, rng_.u(), w_->zoneAt(at.x, at.z)), C);
  if (i < 0) return false;
  const float dura = rng_.r(90, 220);
  g[i].p = g[i].to = g[i].home = at, g[i].yaw = ya, g[i].st = St::Stand, g[i].why = Artista, g[i].act = FP_WAVE, g[i].t = dura;
  int n = 0;
  for (int k = 0, all = 6 + rng_.i(6); k < all; ++k) {
    const float b = ya + ((float)k - (float)(all - 1) * .5f) * .36f + rng_.r(-.08f, .08f), d = 2.9f + (k & 1 ? .85f : 0) + rng_.r(-.15f, .25f);
    V3 p = at + ahead(b) * d;
    if (!C.open(p, m)) continue;
    suelo(p);
    int j = -1;
    for (int z = 0; z < 4 && j < 0; ++z) j = add(C.folk.pick(p, rng_.u(), w_->zoneAt(p.x, p.z)), C);
    if (j < 0) continue;
    Gente& q = g[j];
    q.p = q.to = q.home = p, q.yaw = rumbo(at.x - p.x, at.z - p.z) + rng_.r(-.15f, .15f), q.st = St::Stand, q.why = Publico, q.act = (uint8_t)(rng_.f() < .3f ? (int)FP_PHONE : FP_IDLE + (k & 1)), q.t = dura * rng_.r(.4f, 1);
    ++n;
  }
  haveOpen_ += 1 + n;
  return true;
}
// Fin de la acera: dobla la esquina o espera para cruzar. El mismo recorrido que hacen los peatones completos
void Multitud::corner(Gente& q) {
  const WEdge& E = w_->edge[q.edge];
  const int end = q.dir > 0 ? 1 : 0, n = end ? E.b : E.a;
  const WNode& N = w_->node[n];
  const int arm = t_->lanes.armOf(n, q.edge, end), out = end ? -q.side : q.side;
  if (N.narms >= 3 && (N.type == WN_SIGNAL || (N.type == WN_STOP && !ctx_.quiet)) && q.st != St::Run && !q.crossed && !ctx_.quiet && rng_.f() < .5f) {
    q.st = St::Wait, q.next = (int16_t)n, q.nside = (int8_t)arm, q.t = 0;
    q.to = w_->along(q.edge, end ? E.len - E.trimB - 3 : E.trimA + 3, (float)q.side * (E.hw + .55f + 1.1f * q.u * rng_.f())), q.to.y += .14f;
    return;
  }
  q.crossed = false;
  const int m = t_->lanes.around(n, arm, out), ar = w_->arm[N.firstArm + m], e2 = ar >> 1, end2 = ar & 1;
  if (N.narms <= 1 || w_->edge[e2].sw <= 0) { q.dir = (int8_t)-q.dir, q.u = 1 - q.u; return; }
  if (q.st != St::Run) q.st = St::Corner;
  q.next = (int16_t)e2, q.ndir = end2 ? -1 : 1, q.nside = (int8_t)(end2 ? out : -out);
  const WEdge& F = w_->edge[e2];
  q.to = w_->along(e2, end2 ? F.len - F.trimB - 3 : F.trimA + 3, (float)q.nside * lat(e2, q.u)), q.to.y += .14f;
  q.turn = true;
}
bool Multitud::shop(Gente& q, float was, const Crowd::Context& c) {
  for (int k = doorOf_[q.edge], e = k + doorN_[q.edge]; k < e; ++k) {
    const Door& d = door_[k];
    if (d.side != q.side || (was - d.s) * (q.s - d.s) > 0 || was == q.s) continue;
    if (c.hour < 8 || c.hour > 22.5f || rng_.f() > .34f || reserved(c, q.p)) return false;
    const V3 o = d.at;
    q.st = St::Stand, q.why = Escaparate, q.act = rng_.f() < .2f ? FP_PHONE : FP_IDLE, q.t = rng_.r(5, 26), q.yaw = rumbo(o.x - q.p.x, o.z - q.p.z) + rng_.r(-.3f, .3f);
    return ++stats.arrived, true;
  }
  return false;
}
void Multitud::meet(int i, const Crowd::Context& c, Crowd& C) {
  Gente& q = g[i];
  if (q.folk < 0 || q.lead >= 0 || q.st != St::Walk || q.jog || q.edge < 0 || c.quiet || c.rain > .5f || reserved(c, q.p)) return;
  for (int j = 0; j < top_; ++j) {
    Gente& o = g[j];
    if (o.folk < 0 || o.lead >= 0 || j == i || o.jog || (o.st != St::Walk && o.st != St::Stand) || o.edge != q.edge || o.side != q.side || q.n + o.n > 4) continue;
    const float dx = o.p.x - q.p.x, dz = o.p.z - q.p.z;
    if (dx * dx + dz * dz > 49 || C.folk.relation(q.folk, o.folk) == Bond::None) continue;
    if (rng_.f() < .35f && q.dir != o.dir) {     // van con prisa: se saludan con la mano y siguen
      auto hola = [&](Gente& z, float a) { z.st = St::Stand, z.why = Saluda, z.act = FP_WAVE, z.t = 1.5f, z.yaw = a; };
      hola(q, rumbo(dx, dz)), hola(o, rumbo(-dx, -dz)), ++stats.saludos, hola_ = (int16_t)i, holaA_ = (int16_t)j;
      return;
    }
    bool all = true;                             // los que van con uno tambien tienen que conocer al otro
    for (int k = 0; k < top_ && all; ++k) if (g[k].folk >= 0 && g[k].lead == j) all = C.folk.relation(q.folk, g[k].folk) != Bond::None;
    if (!all) continue;
    // Se reconocen: se paran, charlan un rato y luego siguen juntos
    for (int k = 0; k < top_; ++k) if (g[k].folk >= 0 && g[k].lead == j) g[k].lead = (int16_t)i, g[k].rank = q.n++;
    o.lead = (int16_t)i, o.rank = q.n++, o.n = 1;
    q.st = St::Talk, q.t = rng_.r(14, 60), q.yaw = rumbo(dx, dz), ++stats.met, ++stats.groups;
    return;
  }
}
// Gira hacia `to` y dice cuanto puede avanzar mientras tanto: de cara, todo; de lado, menos; de espaldas, primero se da la vuelta. Asi nadie
// anda de lado ni hacia atras
static float girar(Multitud::Gente& q, float to, float dt) {
  const float e = wrap(to - q.yaw), k = fminf(1, dt * 7);
  q.yaw = wrap(q.yaw + e * k);
  const float left = fabsf(e) * (1 - k);
  return left < .5f ? 1 : left > 1.1f ? 0 : (1.1f - left) / .6f;
}
// Acompana a otro: a su lado al andar, en corro cuando se paran
void Multitud::follow(int i, float dt) {
  Gente &q = g[i];
  const Gente& o = g[q.lead];
  if (o.st == St::Sit) return;
  const V3 f = ahead(o.yaw), r{f.z, 0, -f.x};
  const float hand = o.edge >= 0 ? (o.u > .5f) == (o.side * o.dir > 0) ? -1.f : 1.f : o.folk & 1 ? 1.f : -1.f;   // hacia el lado con sitio
  V3 to;
  bool round = false;
  if (o.st == St::Talk || o.st == St::Stand) {
    const float a = o.yaw + (q.rank == 1 ? .25f * hand : q.rank == 2 ? 1.75f * hand : -1.4f * hand);
    to = o.p + ahead(a) * (q.rank == 1 ? 1.05f : 1.2f), round = o.why != Escaparate;
    if (!round) to = o.p + r * (hand * .8f * (q.rank == 2 ? -1.f : (float)((q.rank + 1) / 2)));   // delante del escaparate, en fila
  } else
    to = o.p + r * (hand * (q.rank == 2 ? .08f : .78f)) - f * (q.rank == 1 ? 0 : q.rank == 2 ? 1.05f : 1.2f);
  const V3 d{to.x - q.p.x, 0, to.z - q.p.z};
  // Nadie se desliza: a lo sumo, un paso mas vivo que el de quien guia
  const float l = sqrtf(d.x * d.x + d.z * d.z), mv = dt > 5 ? l : fminf(l * fminf(1, dt * 3.2f), (o.now + 1.1f) * dt), k = l > 1e-4f ? mv / l : 1;
  q.p = {q.p.x + d.x * k, q.p.y + (o.p.y - q.p.y) * fminf(1, dt * 6), q.p.z + d.z * k};
  q.now = dt > 5 ? o.now : fminf(mv / dt, 5);
  q.st = o.st, q.edge = o.edge, q.side = o.side, q.dir = o.dir, q.s = o.s, q.jog = o.jog, q.why = o.why;
  if (o.why == Suelo) q.act = FP_SIT; else if (q.act == FP_SIT) q.act = FP_IDLE;
  const float way = rumbo(d.x, d.z);
  const float want = q.now > .5f && o.now > .3f && fabsf(wrap(way - o.yaw)) < .9f ? o.yaw : q.now > .5f ? way : round ? rumbo(o.p.x - q.p.x, o.p.z - q.p.z) : o.yaw;
  if (dt > 5) q.yaw = want; else girar(q, want, dt);
}
void Multitud::step(int i, float dt, const Crowd::Context& c, Crowd& C) {
  Gente& q = g[i];
  if (q.lead >= 0) {
    follow(i, dt);
    q.phase += q.now * dt / (q.now > 2.2f ? 2.1f : kStride), q.phase -= floorf(q.phase);
    return;
  }
  const V3 was = q.p;
  auto toward = [&](float v) {                   // en linea recta hacia `to`. true: ha llegado
    const V3 d{q.to.x - q.p.x, 0, q.to.z - q.p.z};
    const float l = sqrtf(d.x * d.x + d.z * d.z), m = v * dt * (l > .3f ? girar(q, rumbo(d.x, d.z), dt) : 1);
    if (l <= m + .05f) { q.p.x = q.to.x, q.p.z = q.to.z, q.p.y = q.to.y; return true; }
    q.p.x += d.x * m / l, q.p.z += d.z * m / l, q.p.y += (q.to.y - q.p.y) * m / l;
    return false;
  };
  const float hurry = 1 + .28f * c.rain;
  switch (q.st) {
    case St::Walk: case St::Run: {
      if (q.edge < 0) { if (toward(q.st == St::Run ? 3.8f : q.v)) q.st = St::Roam, q.t = 2; if (q.st == St::Run && (q.t -= dt) <= 0) q.st = St::Roam, q.to = q.home = q.p; break; }
      if (q.turn) {                              // corriendo por una esquina
        if (toward(3.8f)) q.turn = false, q.edge = q.next, q.side = q.nside, q.dir = q.ndir, q.s = q.dir > 0 ? w_->edge[q.edge].trimA + 3.01f : w_->edge[q.edge].len - w_->edge[q.edge].trimB - 3.01f;
        break;
      }
      const WEdge& E = w_->edge[q.edge];
      const float lo = E.trimA + 3, hi = E.len - E.trimB - 3;
      if (q.dir > 0 ? q.s >= hi : q.s <= lo) { corner(q); break; }
      const float before = q.s;
      V3 d;
      w_->along(q.edge, q.s, 0, &d);
      const float go = girar(q, rumbo(d.x * q.dir, d.z * q.dir), dt);
      q.s += (float)q.dir * (q.st == St::Run ? 3.9f : q.v * hurry) * dt * go;
      const V3 p = w_->along(q.edge, q.s, (float)q.side * lat(q.edge, q.u), &d);
      // Quien venia de otro sitio se acerca a su linea sin saltos
      const float k = fminf(1, dt * 4), ox = q.p.x - p.x, oz = q.p.z - p.z, off = ox * ox + oz * oz;
      q.p = off > .04f ? V3{q.p.x + (p.x - q.p.x) * k + d.x * (float)q.dir * q.v * dt * (1 - k) * go, p.y + .14f, q.p.z + (p.z - q.p.z) * k + d.z * (float)q.dir * q.v * dt * (1 - k) * go} : V3{p.x, p.y + .14f, p.z};
      if (q.st == St::Run) { if ((q.t -= dt) <= 0) q.st = St::Walk; }
      else if (!q.jog && doorN_[q.edge] && shop(q, before, c)) {}
      else if (!q.jog && rng_.f() < dt * (q.n > 1 ? .007f : .011f) && !reserved(c, q.p)) { if (q.n > 1 && rng_.f() < .6f) q.st = St::Talk, q.t = rng_.r(8, 40), q.yaw += rng_.r(-1.5f, 1.5f); else still(q, c); }
      break;
    }
    case St::Corner:
      if (toward(q.v * hurry)) {
        q.edge = q.next, q.side = q.nside, q.dir = q.ndir, q.turn = false;
        const WEdge& E = w_->edge[q.edge];
        q.s = q.dir > 0 ? E.trimA + 3.01f : E.len - E.trimB - 3.01f, q.st = St::Walk;
      }
      break;
    case St::Wait: {
      q.t += dt;
      if (!toward(q.v * hurry)) break;
      const WEdge& E = w_->edge[q.edge];
      const float s = q.dir > 0 ? E.len - E.trimB - 3 : E.trimA + 3;
      V3 d;
      V3 to = w_->along(q.edge, s + rng_.r(-1.2f, 1.2f), -(float)q.side * lat(q.edge, q.u), &d);
      q.yaw = wrap(q.yaw + wrap(rumbo(to.x - q.p.x, to.z - q.p.z) - q.yaw) * fminf(1, dt * 5));
      if (q.t < .8f || ((int)frame_ + i) % 6) break;
      if (t_->walk(q.next, q.nside) && t_->crossingClear(q.next, q.nside, q.p, to)) to.y += .14f, q.to = to, q.st = St::Cross, q.t = 0, ++stats.crossings;
      else if (q.t > 50) q.dir = (int8_t)-q.dir, q.u = 1 - q.u, q.st = St::Walk;
      break;
    }
    case St::Cross:
      if (toward(fmaxf(1.5f, q.v) * hurry)) {
        q.side = (int8_t)-q.side, q.st = St::Walk, q.crossed = true;
        if (rng_.f() < .5f) q.dir = (int8_t)-q.dir, q.crossed = false;
        const WEdge& E = w_->edge[q.edge];
        q.s = q.dir > 0 ? fminf(E.len - E.trimB - 3.2f, q.s) : fmaxf(E.trimA + 3.2f, q.s);
        q.s = clampf(q.s, E.trimA + 3.01f, E.len - E.trimB - 3.01f);
      }
      break;
    case St::Stand: case St::Talk:
      if (q.why == Fila) {                       // la fila avanza cuando sale el primero
        if (toward(1)) {
          float ya;
          bool busy = false;
          for (int k = 0; k < top_ && q.nside > 0; ++k) busy |= g[k].folk >= 0 && g[k].why == Fila && g[k].next == q.next && g[k].nside == q.nside - 1;
          if (q.nside > 0 && !busy && ((int)frame_ + i) % 5 == 0) --q.nside, q.t = q.nside ? 90 : rng_.r(5, 16);
          q.to = turnoFila(q.next, q.nside, &ya), q.yaw = wrap(q.yaw + wrap(ya - q.yaw) * fminf(1, dt * 5));
        }
      } else if (q.why == Artista) q.act = (uint8_t)((frame_ / 40 + (uint32_t)q.folk) % 5 < 2 ? (uint32_t)FP_WAVE : FP_TALK + (frame_ / 9) % 3), q.yaw = wrap(q.yaw + dt * .5f * sinF((float)frame_ * .013f));
      if ((q.t -= dt) > 0 && !(reserved(c, q.p) && q.t > .5f)) break;
      if (q.act == FP_SIT) q.p.y += .40f;
      q.why = Nada, q.act = FP_IDLE;
      if (q.edge >= 0) q.st = St::Walk; else q.st = St::Roam, q.to = q.p, q.home = q.p;
      break;
    case St::Sit:                                // se levanta y vuelve a la acera
      if ((q.t -= dt) > 0) break;
      {
        float s, l;
        const int e = w_->nearestEdge(q.p.x, q.p.z, 24, &s, &l);
        if (e < 0 || w_->edge[e].sw <= 0) { q.st = St::Roam, q.to = q.home; break; }
        const WEdge& E = w_->edge[e];
        q.edge = (int16_t)e, q.s = clampf(s, E.trimA + 4, fmaxf(E.trimA + 4, E.len - E.trimB - 4)), q.side = l >= 0 ? 1 : -1, q.dir = rng_.f() < .5f ? 1 : -1, q.st = St::Walk, q.act = FP_IDLE, q.p = q.home;
      }
      break;
    case St::Roam:
      if (q.t > 0) { q.t -= dt; break; }
      if (!toward(q.v)) break;
      if (rng_.f() < .3f) { still(q, c); break; }
      for (int k = 0; k < 4; ++k) {
        const float a = q.yaw + rng_.r(-1.3f, 1.3f) * (float)(k + 1) * .6f, l = rng_.r(6, 18);
        V3 p{q.p.x + sinF(a) * l, q.p.y, q.p.z + cosF(a) * l};
        uint8_t m;
        if (!C.open(p, m) || m == GM_SIDEWALK || flat(p, q.home) > 60) continue;
        if (GroundHit h; c_->ground(p.x, p.z, p.y + 2.5f, h)) p.y = h.y;
        c_->push(p, .3f, 1.6f), q.to = p;
        break;
      }
      if (flat(q.to, q.p) < 1) q.yaw = wrap(q.yaw + 2), q.t = 2;
      break;
  }
  q.now = flat(was, q.p) / dt;
  q.phase += q.now * dt / (q.now > 2.2f ? 2.1f : kStride), q.phase -= floorf(q.phase);
}
void Multitud::update(float dt, const Crowd::Context& c, Crowd& C) {
  if (!on || !fig_->ready()) return;
  ++frame_, C_ = &C;
  if ((streetT_ -= dt) <= 0 || c.fill || flat(streetAt_, c.focus) > 60) streets(c), streetT_ = .6f, streetAt_ = c.focus;
  for (int i = 0; i < nst_; ++i) st_[i].have[0] = st_[i].have[1] = 0;
  haveOpen_ = 0;
  auto& S = stats;
  S.filas = S.artistas = S.publico = S.suelo = 0;
  S.all = S.grouped = S.walking = S.talking = S.sitting = S.waiting = S.crossing = S.roaming = 0;
  const float speed = sqrtf(c.playerVel.x * c.playerVel.x + c.playerVel.z * c.playerVel.z);
  const bool driving = c.playerCar >= 0 && speed > 5;
  const V3 sweep = driving ? c.playerVel * 1.15f : V3{};   // al volante cuenta lo que va a tener delante
  const float sl = fmaxf(1e-3f, sweep.x * sweep.x + sweep.z * sweep.z);
  int last = 0;
  for (int i = 0; i < top_; ++i) {
    Gente& q = g[i];
    if (q.folk < 0) continue;
    last = i + 1;
    if (q.lead >= 0 && g[q.lead].folk < 0) q.lead = -1, q.rank = 0;   // se ha quedado solo
    const V3 r{q.p.x - c.focus.x, 0, q.p.z - c.focus.z};
    const float k = driving ? clampf((r.x * sweep.x + r.z * sweep.z) / sl, 0, 1) : 0, ex = r.x - sweep.x * k, ez = r.z - sweep.z * k, far = r.x * r.x + r.z * r.z;
    q.d = sqrtf(ex * ex + ez * ez) + (driving ? 6.5f : 0);
    if (!driving) q.d = fminf(q.d, flat(q.p, c.camera));
    if (far > (kRadio + 22) * (kRadio + 22)) {
      if (q.lead < 0) drop(i, C);
      continue;
    }
    ++S.all, S.grouped += q.lead >= 0 || q.n > 1;
    (q.st == St::Talk ? S.talking : q.st == St::Sit ? S.sitting : q.st == St::Wait ? S.waiting : q.st == St::Cross ? S.crossing : q.st == St::Roam || q.edge < 0 ? S.roaming : S.walking) += 1;
    S.filas += q.why == Fila, S.artistas += q.why == Artista, S.publico += q.why == Publico, S.suelo += q.why == Suelo;
    if (q.edge < 0) ++haveOpen_;
    else if (const int m = mark_[q.edge]) { uint8_t& h = st_[m - 1].have[q.side > 0]; if (h < 250) ++h; }
    q.voz = fmaxf(0, q.voz - dt);
    q.each = far < 45 * 45 ? 1 : far < 85 * 85 ? 2 : 4;   // cuanto mas lejos, menos a menudo
  }
  top_ = last, owed_ += dt, ctx_ = c;
  // Donde sobra gente (se ha hecho de noche, llueve), se va quien no se ve
  for (int n = c.huida ? 6 : 1; n > 0 && top_ && S.all > stats.want + 14; --n) if (const int i = (int)(rng_.u() % (uint32_t)top_); g[i].folk >= 0 && g[i].lead < 0 && unseen(c, g[i].p)) drop(i, C);
  exchange(c, C);
  populate(c, C, c.fill ? 90 : S.all < stats.want - 40 ? 5 : 3);
}
void Multitud::think() {
  if (owed_ <= 0 || !C_) return;
  const float dt = fminf(owed_, .12f);
  owed_ = 0;
  for (int k = 0; k < 4 && top_; ++k) { if (++meet_ >= top_) meet_ = 0; meet(meet_, ctx_, *C_); }
  dt_ = dt;
  for (int i = 0; i < top_; ++i)
    if (Gente& q = g[i]; q.folk >= 0 && (q.lead < 0 || g[q.lead].folk >= 0) && ++q.due >= q.each) { const float n = (float)q.due; q.due = 0, step(i, dt * n, ctx_, *C_); }
}
// ---- Cuerpos completos cerca del jugador ----
bool Multitud::promote(int i, Crowd& C, const Crowd::Context& c, bool force) {
  int who[4] = {i}, n = 1, free = 0;
  for (int k = 0; k < top_ && n < 4; ++k) if (g[k].folk >= 0 && g[k].lead == i) who[n++] = k;
  for (const Ped& o : C.ped) free += !o.on;
  if (free < n + (force ? 0 : 4)) return false;
  int lead = -1;
  for (int k = 0; k < n; ++k) {
    Gente o = g[who[k]];
    if (o.act == FP_SIT && o.st != St::Sit) o.p.y += .40f, o.home.y = o.to.y = o.p.y;   // del suelo
    C.folk.vida[o.folk].cuerpo = 0;
    const int a = C.alloc(o.folk);
    g[who[k]].folk = -1;
    if (a < 0) continue;                         // no deberia: su cuerpo estaba libre
    Ped& p = C.ped[a];
    p.p = o.p, p.yaw = o.yaw, p.u = o.u, p.jog = o.jog, p.pace = o.v, p.body.phase = o.phase * 2 * PI;
    p.v = ahead(o.yaw) * o.now, p.home = o.home, p.goal = o.p;
    p.why = o.why == Fila || o.why == Publico || o.why == Artista || o.why == Suelo ? o.why : 0;
    if (o.why == Suelo) p.body.set(Anim::Sit), p.body.fade = 1;
    if (o.now > .3f) {                           // el cuerpo llega ya andando, con los pies en su sitio: unos pasos en vacio
      p.body.set(Anim::Move), p.body.fade = 1;
      for (int z = 12; z >= 0; --z) p.body.track(o.p - p.v * ((float)z * (1 / 30.f)), o.yaw, 1 / 30.f), p.body.update(1 / 30.f, o.now);
    }
    ++stats.promoted;
    if (lead >= 0) {
      C.join(lead, a);
      if (o.st == St::Sit) p.st = PedDo::Sit, p.lead = -1, p.party = C.ped[lead].party, p.t = o.t;
      continue;
    }
    lead = a;
    p.edge = o.edge, p.s = o.s, p.side = o.side, p.dir = o.dir;
    if (o.now > .4f && !p.jog) p.dest = {};      // sigue por donde iba; en la proxima esquina decide
    switch (o.st) {
      case St::Walk: p.st = PedDo::Walk; break;
      case St::Corner: p.st = PedDo::Corner, p.goal = o.to, p.next = o.next, p.nside = o.nside, p.ndir = o.ndir, p.t = 0; break;
      case St::Wait: p.st = PedDo::WaitCross, p.goal = o.to, p.next = o.next, p.nside = o.nside, p.t = 0; break;
      case St::Cross: p.st = PedDo::Cross, p.goal = o.to, p.t = 0; break;
      case St::Sit: p.st = PedDo::Sit, p.t = o.t, p.body.anim = Anim::Sit; break;
      case St::Stand:
        if (o.act == FP_SIT) p.why = Suelo, p.body.set(Anim::Sit), p.body.fade = 1;
        p.st = PedDo::Idle, p.t = fmaxf(1, o.why == Fila ? fminf(o.t, 14 + 9 * (float)o.nside) : o.t), p.gear = o.act == FP_PHONE ? G_PHONE : 0, p.pose = o.act == FP_PHONE ? Anim::Phone : Anim::Idle;
        break;
      case St::Talk: p.st = PedDo::Idle, p.t = fmaxf(3, o.t); break;
      case St::Roam: p.st = PedDo::Roam, p.goal = o.to, p.t = o.t; break;
      case St::Run: p.st = PedDo::Walk, C.react(a, PedDo::Panic, o.home, .05f); break;
    }
    if (o.edge < 0 && !p.why && o.st != St::Sit && o.st != St::Run && o.st != St::Roam) p.st = PedDo::Roam, p.goal = o.p, p.home = o.home, p.t = fmaxf(1, o.t);
  }
  for (int k = 0; k < top_; ++k) if (g[k].folk >= 0 && g[k].lead == i) g[k].lead = -1, g[k].rank = 0, g[k].n = 1;   // el hueco de quien guiaba puede ser de otro enseguida
  (void)c;
  return true;
}
// Quien esta en otro nivel (en el anden, y el jugador en la calle, o al reves) cuenta como si estuviera 14 m mas lejos: los personajes completos son pocos, y son
// para quien se puede tocar y oir. Los de arriba se siguen viendo, en su version sencilla
static float otroNivel(const V3& p, const V3& yo) { return fabsf(p.y - yo.y) > 3.5f ? 14.f : 0.f; }
bool Multitud::demote(int i, Crowd& C, float out) {
  const Crowd::Context& c = ctx_;
  const bool walking = c.playerCar < 0;
  const bool force = out <= 0;                   // hace falta el hueco: vale casi cualquiera, tambien quien huye
  auto ok = [&](const Ped& p) {
    if (!p.on || p.folk < 0 || p.role != Role::Civil || p.foe != kNobody || p.stay || p.extra || p.caido >= 0 || p.hp < 60 || p.mine || p.st == PedDo::Down) return false;
    if (!force && (flat(p.p, c.focus) + otroNivel(p.p, c.focus) < out || (walking && flat(p.p, c.camera) + otroNivel(p.p, c.focus) < out) || p.scare > .2f || p.mute > 0 || p.stage)) return false;
    if (force && (p.st == PedDo::Panic || p.st == PedDo::Flee || p.st == PedDo::Watch || p.st == PedDo::Call || p.st == PedDo::Shelter || p.st == PedDo::Cower || p.st == PedDo::Startle || p.st == PedDo::Dodge)) return true;
    return p.st == PedDo::Walk || p.st == PedDo::Corner || p.st == PedDo::WaitCross || p.st == PedDo::Cross || p.st == PedDo::Idle || p.st == PedDo::Talk || p.st == PedDo::Sit || p.st == PedDo::Roam || p.st == PedDo::With;
  };
  int who[4] = {i}, n = 1;
  const Ped& L = C.ped[i];
  if (!ok(L) || (L.st == PedDo::With && !force)) return false;
  for (int k = 0; k < Crowd::kMax; ++k) {
    const Ped& o = C.ped[k];
    if (k == i || !o.on || !((L.party && o.party == L.party) || (L.st == PedDo::Talk && L.mate == k))) continue;
    if (n == 4 || !ok(o) || flat(o.p, L.p) > 9) { if (force) continue; return false; }   // si corre prisa, los demas ya se arreglaran sin el
    who[n++] = k;
  }
  int room = 0;
  for (int k = 0; k < kMax && room < n; ++k) room += g[k].folk < 0;
  if (room < n) return false;
  int lead = -1;
  for (int k = 0; k < n; ++k) {
    const Ped p = C.ped[who[k]];
    C.drop(C.ped[who[k]]);
    const int a = add(p.folk, C);
    if (a < 0) continue;
    Gente& q = g[a];
    q.p = p.p, q.yaw = p.yaw, q.v = p.pace, q.phase = p.body.phase / (2 * PI), q.phase -= floorf(q.phase), q.u = p.u, q.jog = p.jog, q.home = p.home, q.now = sqrtf(p.v.x * p.v.x + p.v.z * p.v.z);
    ++stats.demoted;
    if (p.why == Suelo && (p.st == PedDo::Idle || p.st == PedDo::With)) q.why = Suelo, q.act = FP_SIT, q.p.y -= .40f;
    else if (p.why == Artista || p.why == Publico) q.why = p.why;
    if (lead >= 0 && C.folk.relation(p.folk, g[lead].folk) == Bond::None) {   // dos desconocidos que charlaban: cada uno se ira por su lado
      q.st = p.edge >= 0 ? St::Talk : St::Stand, q.edge = p.edge, q.s = p.s, q.side = p.side, q.dir = p.dir, q.t = fmaxf(2, p.t);
      continue;
    }
    if (lead >= 0) { q.lead = (int16_t)lead, q.rank = g[lead].n++, q.st = g[lead].st, q.act = p.st == PedDo::Sit || q.why == Suelo ? FP_SIT : FP_IDLE; if (p.st == PedDo::Sit) q.st = St::Sit, q.t = p.t; continue; }
    lead = a, q.n = 1;
    q.edge = p.edge, q.s = p.s, q.side = p.side, q.dir = p.dir, q.to = p.goal, q.next = p.next, q.nside = p.nside, q.ndir = p.ndir, q.t = p.t;
    switch (p.st) {
      case PedDo::Corner: q.st = St::Corner; break;
      case PedDo::WaitCross: q.st = St::Wait; break;
      case PedDo::Cross: q.st = St::Cross; break;
      case PedDo::Idle: q.st = n > 1 ? St::Talk : St::Stand, q.act = q.why == Suelo ? FP_SIT : p.gear == G_PHONE ? FP_PHONE : FP_IDLE; break;
      case PedDo::Talk: q.st = St::Talk; break;
      case PedDo::Sit: q.st = St::Sit, q.act = FP_SIT; break;
      case PedDo::Panic: case PedDo::Flee: case PedDo::Dodge: q.st = St::Run, q.home = p.scene, q.t = 6, q.turn = false; break;
      case PedDo::Watch: case PedDo::Call: case PedDo::Shelter: case PedDo::Cower: case PedDo::Startle: q.st = St::Stand, q.act = p.st == PedDo::Call ? FP_PHONE : FP_IDLE, q.t = 6; break;
      case PedDo::Roam: q.st = p.t > 0 && n > 1 ? St::Talk : St::Roam, q.edge = -1; break;
      default: q.st = St::Walk; break;
    }
    if (q.edge < 0 && q.st != St::Roam && q.st != St::Sit && q.st != St::Talk && q.st != St::Stand) q.st = St::Roam, q.to = q.p;
  }
  return true;
}
void Multitud::exchange(const Crowd::Context& c, Crowd& C) {
  const float speed = sqrtf(c.playerVel.x * c.playerVel.x + c.playerVel.z * c.playerVel.z);
  const bool driving = c.playerCar >= 0 && speed > 5;
  int n = 0;
  for (const Ped& p : C.ped) n += p.on && p.st != PedDo::Aboard && p.st != PedDo::Scripted;
  const int most = std::min(c.quiet ? C.limit : C.limit + 4, Crowd::kMax - 4);
  // El radio se acomoda despacio a la gente que haya: asi nadie va y viene de un nivel a otro
  reach_ = clampf(reach_ + (n > most ? -.25f : n < most - 4 ? .04f : 0), 6, driving ? 11 : 15);
  const float in = reach_, out = reach_ + (driving ? 14 : 7);
  for (int k = 0, done = 0; k < Crowd::kMax && done < 2; ++k) {
    const int i = (int)((frame_ * 5 + (uint32_t)k) % Crowd::kMax);
    const Ped& p = C.ped[i];
    if (p.on && p.lead < 0) done += demote(i, C, out);
  }
  for (int z = 0; z < 2; ++z) {
    int best = -1;
    float bd = in;
    for (int i = 0; i < top_; ++i) if (g[i].folk >= 0 && g[i].d < bd) if (const float d = g[i].d + otroNivel(g[i].p, c.focus); d < bd) bd = d, best = i;
    if (best < 0) return;
    if (g[best].lead >= 0) best = g[best].lead;
    if (n + g[best].n > most + 2) {              // no caben mas: si esta encima, deja el sitio el que este mas lejos
      if (bd > 5) return;
      int far = -1;
      float fd = fmaxf(bd + 5, 12);
      for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = C.ped[i]; p.on && p.lead < 0 && flat(p.p, c.focus) + otroNivel(p.p, c.focus) > fd) fd = flat(p.p, c.focus) + otroNivel(p.p, c.focus), far = i;
      if (far < 0 || !demote(far, C, bd + 4)) return;
    }
    if (!promote(best, C, c)) return;
    n += 2;
  }
}
int Multitud::summon(Crowd& C, V3 at, float r, int max) {
  if (!on || !g) return 0;
  int got = 0;
  for (; got < max; ++got) {
    int best = -1;
    float bd = r;
    for (int i = 0; i < top_; ++i) if (g[i].folk >= 0) if (const float d = flat(g[i].p, at); d < bd) bd = d, best = i;
    if (best < 0 || !promote(g[best].lead >= 0 ? g[best].lead : best, C, {}, true)) break;
  }
  return got;
}
int Multitud::summon(Crowd& C, V3 from, float yaw, float reach, float cone) {
  if (!on || !g) return 0;
  int best = -1;
  float bs = 1e9f;
  for (int i = 0; i < top_; ++i) {
    if (g[i].folk < 0) continue;
    const V3 d = g[i].p - from;
    const float l = sqrtf(d.x * d.x + d.z * d.z);
    if (l > reach || fabsf(d.y) > 3) continue;
    const float e = fabsf(wrap(rumbo(d.x, d.z) - yaw));
    if (e > cone) continue;
    if (const float k = l + e * reach * .8f; k < bs) bs = k, best = i;
  }
  return best >= 0 && promote(g[best].lead >= 0 ? g[best].lead : best, C, {}, true);
}
void Multitud::alarm(V3 at, float radius) {
  if (!on || !g) return;
  for (int i = 0; i < top_; ++i) {
    Gente& q = g[i];
    if (q.folk < 0 || q.lead >= 0 || q.st == St::Cross) continue;
    const float d = flat(q.p, at);
    if (d > radius || fabsf(q.p.y - at.y) > 5) continue;
    const float brave = C_->folk.temper(q.folk, 1) - (d < 9 ? .25f : 0) + rng_.r(-.12f, .12f);
    if (q.act == FP_SIT && q.st != St::Sit) q.p.y += .40f;
    if (q.st == St::Sit) q.p = q.home, q.edge = -1;
    q.home = at, q.why = 0, q.act = FP_IDLE;
    if (brave > .66f && d > 12) { q.st = St::Stand, q.act = brave > .8f ? FP_IDLE : FP_PHONE, q.t = rng_.r(5, 12), q.yaw = rumbo(at.x - q.p.x, at.z - q.p.z); continue; }   // mira, o llama
    q.t = rng_.r(5, 11), q.turn = false;
    if (q.edge >= 0) {
      V3 e;
      w_->along(q.edge, clampf(q.s, 0, w_->edge[q.edge].len), 0, &e);
      q.dir = e.x * (q.p.x - at.x) + e.z * (q.p.z - at.z) >= 0 ? 1 : -1, q.st = St::Run;
    } else {
      const V3 a = norm(V3{q.p.x - at.x, 0, q.p.z - at.z} + V3{rng_.r(-.1f, .1f), 0, rng_.r(-.1f, .1f)});
      V3 to = q.p + a * 24;
      uint8_t m;
      for (int k = 0; k < 3 && !C_->open(to, m); ++k) to = q.p + (to - q.p) * .5f;
      q.to = to, q.st = St::Run;
    }
  }
}
int Multitud::crossing(Obstacle* o, int max, V3 focus) const {
  int n = 0;
  if (ctx_.quiet) return 0;                      // en mision, los conductores solo cuentan con los de siempre
  for (int i = 0; i < top_ && n < max; ++i) if (g[i].folk >= 0 && g[i].st == St::Cross && flat(g[i].p, focus) < 85) o[n++] = {g[i].p, ahead(g[i].yaw) * g[i].now, .3f, -1, true};
  return n;
}
// ---- Dibujo ----
bool Multitud::sketch(Gfx& G, const WorldView& w, const Ped& p, int slot) {
  if (!on || !out || !fig_->ready() || p.caido >= 0 || p.body.fade < 1) return false;
  const V3 e = w.eye();
  const float dx = p.p.x - e.x, dz = p.p.z - e.z, d2 = dx * dx + dz * dz;
  const bool agente = p.role != Role::Civil;
  const float near = agente ? kAgentFigure : fminf(4.5f + (kManFigure - 4.5f) * w.lod(), cerca), slack = pedId_[slot] == p.id && pedLod_[slot] ? 1 - kLodSlack : 1 + kLodSlack;
  pedLod_[slot] = d2 >= near * near * slack * slack;
  if (!pedLod_[slot]) return false;
  int frame;
  const float v = sqrtf(p.v.x * p.v.x + p.v.z * p.v.z), ph = p.body.phase / (2 * PI);
  switch (p.body.anim) {
    case Anim::Move: frame = v > 2.2f ? FP_RUN + ((int)(ph * 4 + 64) & 3) : v > .25f ? FP_WALK + ((int)(ph * 8 + 64) & 7) : FP_IDLE; break;
    case Anim::Idle: frame = p.gear == G_PHONE ? FP_PHONE : FP_IDLE + (int)((frame_ / 126 + p.id) & 1); break;
    case Anim::Talk: frame = FP_TALK + (int)((frame_ / 9 + (uint32_t)slot) % 3); break;
    case Anim::Phone: frame = FP_PHONE; break;
    case Anim::Sit: frame = FP_SIT; break;
    case Anim::Wave: frame = FP_WAVE; break;
    case Anim::Cower: if (d2 < 81) return false; frame = FP_SIT; break;   // encogido de miedo: de lejos, el mismo bulto que en cuclillas
    default: return false;
  }
  if (p.gear && p.gear != G_PHONE && !(agente && p.gear == G_BATON)) return false;   // un arma en la mano se tiene que ver; la porra, a esa distancia, no llega a un punto
  const V3 m{p.p.x, p.p.y + 1, p.p.z};
  if (!G.visible(m, 1.15f) || G.covered(m, .45f, .95f, .8f)) return true;
  const int sub = fig_->person(p.look.body);
  uint16_t* const lut = lut_[kMax + slot];
  if (pedId_[slot] != p.id || frame_ - pedAt_[slot] > 20) {
    uint16_t pal[8];
    people_->palettes(p.look, pal), fig_->colors(G, sub, pal, w.lampBoost(p.p) >> 3, lut), pedId_[slot] = p.id, pedAt_[slot] = frame_;
  }
  const FigSubject& S = fig_->subject(sub);
  const float d = sqrtf(d2);
  bool flip;
  const Cell* c = fig_->pick(sub, frame, p.yaw - rumbo(-dx, -dz), S.h * w.focal() / d, flip);
  ++w.lods.people[d > kManFar ? LOD_FAR : LOD_FIGURE];
  out->add(p.why == Suelo && frame == FP_SIT ? p.p - V3{0, .40f, 0} : p.p, S.w * .5f, S.h, c, lut, flip, d);
  return true;
}
void Multitud::draw(Gfx& G, const WorldView& w, Figurantes& f) {
  stats.drawn = 0;
  if (!on || !fig_->ready() || !C_) return;
  const V3 e = w.eye();
  auto paint = [&](int i) {
    uint16_t pal[8];
    people_->palettes(C_->folk.look(g[i].folk), pal);
    fig_->colors(G, g[i].sub, pal, w.lampBoost(g[i].p) >> 3, lut_[i]), g[i].fresh = false;
  };
  if (top_) for (int n = top_ / (w.night() > .3f ? 14 : 40) + 1; n > 0; --n) { if (++paint_ >= top_) paint_ = 0; if (g[paint_].folk >= 0) paint(paint_); }   // la luz cambia despacio
  const float far = kRadio + 25, focal = w.focal();
  const uint32_t beat = frame_ / 9;
  for (int i = 0; i < top_; ++i) {
    Gente& q = g[i];
    if (q.folk < 0) continue;
    const V3 p = seen(i);
    const float dx = p.x - e.x, dz = p.z - e.z, d2 = dx * dx + dz * dz;
    if (d2 > far * far || d2 < .5f) continue;
    const V3 m{p.x, p.y + 1, p.z};
    if (!G.visible(m, 1.15f)) continue;
    const float d = sqrtf(d2);
    if (d > 14 && G.covered(m, .45f, .95f, .8f)) continue;
    if (q.fresh) paint(i);
    int frame;
    if (q.now > .3f) frame = q.now > 2.2f ? FP_RUN + ((int)(q.phase * 4) & 3) : FP_WALK + ((int)(q.phase * 8) & 7);
    else if (q.act == FP_SIT) frame = FP_SIT;    // en un banco, o todos en el cesped
    else if (q.st == St::Talk) {                 // en un corro habla uno cada vez, y gesticula
      const Gente& o = q.lead >= 0 ? g[q.lead] : q;
      const uint32_t turn = (beat / 9 + (uint32_t)o.folk) % (uint32_t)(o.n ? o.n : 1);
      frame = q.voz > 0 || (o.voz <= 0 && turn == q.rank) ? FP_TALK + (int)((beat + (uint32_t)i) % 3) : FP_IDLE + (q.folk & 1);
    } else frame = q.st == St::Sit ? FP_SIT : q.st == St::Stand ? q.act : FP_IDLE + (int)((beat / 14 + (uint32_t)q.folk) & 1);
    const FigSubject& S = fig_->subject(q.sub);
    bool flip;
    const Cell* c = fig_->pick(q.sub, frame, q.yaw - rumbo(-dx, -dz), S.h * focal / d, flip);
    f.add(p, S.w * .5f, S.h, c, lut_[i], flip, d), ++stats.drawn, ++w.lods.people[d > kManFar ? LOD_FAR : LOD_FIGURE];
  }
}
}  // namespace gp4
