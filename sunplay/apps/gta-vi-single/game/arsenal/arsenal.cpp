#include "game/arsenal/arsenal.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "game/session.h"
#include "game/ui/art.h"
namespace gp4 {
bool carriable(int g) { return (g >= G_BATON && g <= G_BURST) || isArm(g); }
bool isGun(int g) { return g == G_PULSE || g == G_BURST || isArm(g); }
bool repeats(int g) { return g == G_BURST || (isArm(g) && arm(g).repeat); }
int packOf(int g) { return g == G_PULSE ? 14 : g == G_BURST ? 36 : isArm(g) ? arm(g).pack : 0; }
int priceOf(int g) { return g == G_BATON ? 120 : g == G_PULSE ? 300 : g == G_BURST ? 500 : isArm(g) ? arm(g).price : 0; }
const char* armName(int g) { return isArm(g) ? arm(g).name : CrimeSystem::gearName(g); }
uint8_t issued(int g, uint32_t badge, bool crew) {
  static const uint8_t Single[4] = {armId(Family::Rifle, 5), armId(Family::Shotgun, 1), armId(Family::Shotgun, 2), armId(Family::Shotgun, 7)},
                       Burst[4] = {armId(Family::Rifle, 1), armId(Family::Rifle, 3), armId(Family::Smg, 1), armId(Family::Shotgun, 4)},
                       Crew[4] = {armId(Family::Shotgun, 8), armId(Family::Projector, 5), armId(Family::Shotgun, 1), armId(Family::Shotgun, 8)};
  return g == G_PULSE ? (crew ? Crew : Single)[badge & 3] : g == G_BURST ? Burst[badge & 3] : (uint8_t)g;
}

// ---- Escondites y regalos ------------------------------------------------------------------------------
namespace {
struct Stash {
  const char* place;
  float x, z;      // desde el centro del lugar
  uint8_t id;
};
constexpr Stash kStash[Arsenal::kStashes] = {
    {"Mirador Centella", 9, 7, armId(Family::Rifle, 8)},     {"Humedal del Sur", -8, 6, armId(Family::Smg, 3)},        {"Playa del Lido", 6, 26, armId(Family::Smg, 9)},
    {"Muelle del Cayo", 7, -6, armId(Family::Shotgun, 5)},   {"Mirador del Halcón", -8, 9, armId(Family::Shotgun, 6)}, {"Faro del Cayo", 7, 8, armId(Family::Projector, 2)},
    {"Laguna Escondida", -14, 10, armId(Family::Projector, 4)}, {"Bosque Alto", 10, -7, armId(Family::Projector, 8)}};
constexpr struct { uint8_t mission, id; } kGift[] = {{4, armId(Family::Shotgun, 0)}, {6, armId(Family::Projector, 1)}, {12, armId(Family::Rifle, 6)}, {13, armId(Family::Smg, 5)}, {16, armId(Family::Projector, 3)}, {21, armId(Family::Projector, 7)}};
}  // namespace
const char* Arsenal::stashPlace(int i, int* id, V3* off) {
  if (id) *id = kStash[i].id;
  if (off) *off = {kStash[i].x, 0, kStash[i].z};
  return kStash[i].place;
}
int Arsenal::gift(int m) {
  for (auto& g : kGift) if (g.mission == m) return g.id;
  return 0;
}
void Arsenal::hide() {
  const WorldData& w = *s_->world;
  for (int i = 0; i < kStashes; ++i) {
    CrimeSystem::Box& b = c_->box[CrimeSystem::kFixed + i];
    b = {};
    if (found >> i & 1) continue;
    for (int k = 0; k < w.nplace; ++k)
      if (!strcmp(w.str(w.place[k].name), kStash[i].place)) {
        b.p = {w.place[k].x + kStash[i].x, w.place[k].y, w.place[k].z + kStash[i].z};
        b.gear = kStash[i].id, b.fixed = true, b.stash = (int8_t)i;
        break;
      }
  }
}
void Arsenal::reward(int m) {
  const int id = gift(m);
  if (!id) return;
  if (give(id, packOf(id) * 2, false) < 0) c_->drop((uint8_t)id, s_->player.pos() + V3{.8f, 0, .4f}, packOf(id) * 2, 600);
  c_->cue.add(Sfx::Pickup, s_->player.pos(), .8f, .8f);
}

// ---- Inventario ------------------------------------------------------------------------------------------
void Arsenal::clear() {
  bag = Bag{};
  swap_ = show = takeT_ = 0, to_ = last_ = -1, takeK_ = -1, took_ = out_ = false;
  c_->gear = 0, c_->ammo = 0;
}
void Arsenal::set(const Bag& b) {
  clear();
  int n = 0, now = -1;
  for (int i = 0; i < Bag::kSlots; ++i) {  // sin huecos, repetidas ni numeros raros
    const int id = b.slot[i].id;
    if (!carriable(id) || bag.find(id) >= 0) continue;
    bag.slot[n].id = (uint8_t)id, bag.slot[n].ammo = (uint16_t)std::min((int)b.slot[i].ammo, packOf(id) * 3);
    if (i == b.now) now = n;
    ++n;
  }
  equip(now);
  show = 0;
}
const Bag& Arsenal::stored() { return sync(), bag; }
void Arsenal::sync() {  // lo que haya cambiado fuera: disparos, una detencion, una prueba
  if (bag.now >= 0 && bag.slot[bag.now].id == c_->gear) bag.slot[bag.now].ammo = (uint16_t)std::max(c_->ammo, 0);
  else if (!c_->gear) bag.now = -1;
  else if (const int k = bag.find(c_->gear); k >= 0) bag.now = (int8_t)k, bag.slot[k].ammo = (uint16_t)std::max(c_->ammo, 0);
  else if (const int n = give(c_->gear, c_->ammo, false); n >= 0) bag.now = (int8_t)n;
}
void Arsenal::equip(int k) {
  if (bag.now >= 0 && bag.now != k) last_ = bag.now;
  bag.now = (int8_t)k;
  c_->gear = k < 0 ? (uint8_t)0 : bag.slot[k].id, c_->ammo = k < 0 ? 0 : bag.slot[k].ammo;
  show = 1.7f;
}
int Arsenal::give(int id, int n, bool draw) {
  if (!carriable(id)) return -1;
  int k = bag.find(id);
  const int most = packOf(id) * 3;
  if (k >= 0) {
    if (k == bag.now) bag.slot[k].ammo = (uint16_t)std::max(c_->ammo, 0);
    bag.slot[k].ammo = (uint16_t)std::min(bag.slot[k].ammo + n, most);
    if (k == bag.now) c_->ammo = bag.slot[k].ammo;
  } else {
    for (int i = 0; i < Bag::kSlots && k < 0; ++i) if (!bag.slot[i].id) k = i;
    if (k < 0) return -1;
    bag.slot[k].id = (uint8_t)id, bag.slot[k].ammo = (uint16_t)std::min(n, most);
  }
  if (draw && k != bag.now) sync(), equip(k);
  show = 1.7f;
  return k;
}
int Arsenal::refillCost() const {  // lo que falta para llevarlas todas llenas
  int c = 0;
  for (int i = 0; i < Bag::kSlots; ++i)
    if (const int id = bag.slot[i].id, p = packOf(id); p) c += (p * 3 - (i == bag.now && c_->gear == id ? c_->ammo : bag.slot[i].ammo)) * (4 + priceOf(id) / 60) / p * 2;
  return c;
}
void Arsenal::refill() {
  for (auto& s : bag.slot) if (s.id) s.ammo = (uint16_t)(packOf(s.id) * 3);
  if (bag.now >= 0) c_->ammo = bag.slot[bag.now].ammo;
}
void Arsenal::lose(int k) {
  if (k < 0 || k >= Bag::kSlots || !bag.slot[k].id) return;
  if (k == bag.now) equip(-1);
  if (to_ == k) to_ = -1;
  for (int i = k; i + 1 < Bag::kSlots; ++i) bag.slot[i] = bag.slot[i + 1];  // las demas se corren un puesto
  bag.slot[Bag::kSlots - 1] = {};
  for (int8_t* q : {&bag.now, &to_}) if (*q > k) --*q;
  last_ = -1;
}
void Arsenal::select(int k) {
  sync();
  if (k >= Bag::kSlots || (k >= 0 && !bag.slot[k].id) || picking()) return;
  if (k == (swap_ > 0 && !out_ ? to_ : bag.now)) { show = 1.2f; return; }
  if (s_->player.state != PState::Foot || s_->inside() >= 0) return equip(k);
  to_ = (int8_t)k;
  if (swap_ <= 0 || out_) swap_ = .001f, out_ = false;
}
void Arsenal::cycle(int d) {
  const int n = bag.count(), from = swap_ > 0 && !out_ ? to_ : bag.now;
  if (n) select((from + 1 + d + n + 1) % (n + 1) - 1);  // -1: manos libres, tambien entra en la vuelta
}
uint8_t Arsenal::back() const {
  if (picking() && bag.now >= 0 && !took_) return bag.slot[bag.now].id;
  if (last_ >= 0 && last_ != bag.now && isArm(bag.slot[last_].id)) return bag.slot[last_].id;
  for (int i = 0; i < Bag::kSlots; ++i) if (i != bag.now && isArm(bag.slot[i].id)) return bag.slot[i].id;
  return 0;
}
bool Arsenal::pick(int k) {
  Player& P = s_->player;
  if (k < 0 || !ready() || P.state != PState::Foot || !P.ground) return false;
  const V3 d = c_->box[k].p - P.p;
  if (d.x * d.x + d.z * d.z > .04f) P.yaw = atan2f(d.x, d.z);
  P.act(Anim::PickUp);
  takeK_ = k, takeT_ = 0, took_ = false;
  return true;
}
void Arsenal::update(float dt, const Input& in, bool control) {
  Player& P = s_->player;
  sync();
  show = fmaxf(0, show - dt);
  // Cambio de arma: la mano va a la espalda con una y vuelve con la otra
  if (swap_ > 0) {
    swap_ += dt;
    if (P.state != PState::Foot) out_ = true, swap_ = kSwapTime, equip(to_);
    if (!out_ && swap_ >= kSwapAt) out_ = true, equip(to_), c_->cue.add(Sfx::Pickup, P.p, .30f, to_ < 0 ? 1.1f : 1.45f, 14);
    P.body.hold.reach = swap_ < kSwapAt ? swap_ / kSwapAt : 1 - (swap_ - kSwapAt) / (kSwapTime - kSwapAt);
    if (swap_ >= kSwapTime) swap_ = 0;
  }
  if (swap_ <= 0) P.body.hold.reach = 0;
  // Recogida
  if (picking()) {
    takeT_ += dt;
    const bool on = P.state == PState::Foot && P.acting() == Anim::PickUp;
    CrimeSystem::Box& b = c_->box[takeK_];
    if (on && !took_ && takeT_ > .60f) {
      took_ = true;
      if (b.gear && b.t >= 0) {
        const int id = b.gear, n = b.ammo >= 0 ? b.ammo : packOf(id);
        if (b.stash >= 0) found |= 1u << b.stash, b = {};
        else if (b.fixed) b.t = -240;
        else b = {};
        if (bag.find(id) < 0 && bag.count() == Bag::kSlots) {  // no cabe: deja en el sitio la que llevaba
          const int k = bag.now >= 0 ? bag.now : last_ >= 0 ? last_ : 0;
          const uint8_t old = bag.slot[k].id;
          const int left = bag.slot[k].ammo;
          lose(k), c_->drop(old, P.p + V3{sinF(P.yaw + 1.2f), 0, cosF(P.yaw + 1.2f)} * .7f, left);
        }
        give(id, n);
        c_->cue.add(Sfx::Pickup, P.p, .8f);
      }
    }
    if (!on || takeT_ > 3) takeK_ = -1;
  }
  P.gear = picking() && !took_ ? (uint8_t)0 : c_->gear;
  P.back = back();
  P.body.hold.kind = P.state == PState::Foot && isArm(P.gear) ? (familyOf(P.gear) == Family::Smg || arm(P.gear).stock == 0 ? 2 : 1) : 0;
  // Mandos de siempre: las flechas, que en el coche cambian la emisora, a pie cambian de arma. 1..8: esa; abajo: guardar o sacar
  if (!control || P.state != PState::Foot || picking() || !bag.count()) return;
  if (in.hit(A_MRIGHT) && !in.on(A_RIGHT)) cycle(1);
  else if (in.hit(A_MLEFT) && !in.on(A_LEFT)) cycle(-1);
  else if (in.hit(A_DOWN) && !in.on(A_BACK)) select(bag.now >= 0 ? -1 : last_ >= 0 && bag.slot[last_].id ? last_ : 0);
  else if (in.rawKey >= 0x1E && in.rawKey < 0x1E + Bag::kSlots && !in.pressed) select(in.rawKey - 0x1E == bag.now ? -1 : in.rawKey - 0x1E);
}

// ---- En pantalla ----------------------------------------------------------------------------------------------
// Solo la silueta y las cargas, un instante: al cambiar, al recoger y mientras apunta o dispara.
void Arsenal::overlay(const Art& a, float right, float y, bool aiming) const {
  const float k = aiming ? 1 : fminf(1, show * 3);
  if (k <= .03f || (!c_->gear && !swap_)) return;
  const int al = (int)(k * 32);
  char b[8];
  if (packOf(c_->gear)) {
    snprintf(b, sizeof b, "%d", c_->ammo);
    const uint16_t c = c_->ammo ? 0xFFFF : 0xFA8A;
    a.textR(right + .8f, y - 4.2f, b, 0, F_TEXT, al), a.textR(right, y - 5, b, c, F_TEXT, al);
    right -= a.width(b) + 4;
  }
  if (!isArm(c_->gear)) return a.iconHalf(right - 5, y, I_BOX, 0xFFFF, al);
  Prim p[kMaxPrims];
  const int n = buildArm(arm(c_->gear), p);
  float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
  for (int i = 0; i < n; ++i) x0 = fminf(x0, p[i].c.x - p[i].s.x / 2), x1 = fmaxf(x1, p[i].c.x + p[i].s.x / 2), y0 = fminf(y0, p[i].c.y - p[i].s.y / 2), y1 = fmaxf(y1, p[i].c.y + p[i].s.y / 2);
  const float unit = 40 / fmaxf(x1 - x0, .7f), px = unit * a.k();  // puntos por metro
  constexpr int W = 64, H = 40;
  uint8_t m[H][W] = {};
  const int w = std::min(W, (int)((x1 - x0) * px) + 1), h = std::min(H, (int)((y1 - y0) * px) + 1);
  for (int i = 0; i < n; ++i) {
    const Prim& q = p[i];
    const float c = cosF(q.tilt), s = sinF(q.tilt), r = (q.s.x + fmaxf(q.s.y, q.s.z)) * .5f;
    const int ya = std::max(0, (int)((y1 - q.c.y - r) * px)), yb = std::min(h, (int)((y1 - q.c.y + r) * px) + 2);
    const int xa = std::max(0, (int)((q.c.x - r - x0) * px)), xb = std::min(w, (int)((q.c.x + r - x0) * px) + 2);
    for (int j = ya; j < yb; ++j)
      for (int e = xa; e < xb; ++e) {
        const float X = x0 + ((float)e + .5f) / px - q.c.x, Y = y1 - ((float)j + .5f) / px - q.c.y, u = X * c + Y * s, v = Y * c - X * s;
        const bool in = q.k == Bit::Disc ? u * u + v * v < q.s.x * q.s.x * .25f : fabsf(u) <= q.s.x / 2 && fabsf(v) <= (q.k == Bit::Tube ? q.s.y + (q.s.z - q.s.y) * (u / q.s.x + .5f) : q.s.y) / 2;
        if (in) m[j][e] = q.color >= kGlowFrom ? 2 : 1;
      }
  }
  const Hud& g = a.hud();
  const int X = a.u(right) - w, Y = a.u(y) - h / 2;
  for (int j = 0; j < h; ++j)
    for (int e = 0; e < w;) {
      const uint8_t v = m[j][e];
      int f = e + 1;
      while (f < w && m[j][f] == v) ++f;
      if (v) g.blend(X + e, Y + j, f - e, 1, v > 1 ? 0x4EB9 : 0xFFFF, al);
      e = f;
    }
}
}  // namespace gp4
