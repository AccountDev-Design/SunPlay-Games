// Recoger lo que se le ha caido a alguien aturdido. Lo que lleva cada vecino depende de quien es y del dia: siempre lo mismo.
#include <algorithm>
#include "game/session.h"
namespace gp4 {
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
CrimeSystem::Pockets CrimeSystem::pockets(int i) const {
  const Ped& p = s_->crowd.ped[i];
  Pockets k;
  if (p.empty) return k;
  const uint32_t id = p.folk >= 0 ? (uint32_t)p.folk : p.id * 31u + 9000u, h = vi::hash(id, (uint32_t)s_->weather.day() * 7u + 3u);
  const float r = (float)(h & 1023) / 1023;
  if (p.role == Role::Police || p.role == Role::Special) {
    k.cash = 10 + (int)(r * 25);
    if ((h >> 10 & 3) == 0) k.good = (int8_t)Good::Radio;
    return k;
  }
  static const int Wage[(int)FolkJob::Count] = {46, 30, 26, 24, 34, 38, 12, 18, 40, 28, 30, 36, 34};  // por oficio
  k.cash = 4 + (int)((p.folk >= 0 ? Wage[(int)s_->crowd.folk.job(p.folk)] : 24) * (.35f + 1.3f * r * r));
  static const int8_t G[16] = {(int)Good::Phone, (int)Good::Phone, (int)Good::Phone, (int)Good::Headset, (int)Good::Headset, (int)Good::Glasses, (int)Good::Glasses, (int)Good::Watch, (int)Good::Lighter, (int)Good::Camera, (int)Good::Chain, -1, -1, -1, -1, -1};
  k.good = G[h >> 12 & 15];
  if ((h >> 20 & 7) == 0) k.item = h >> 23 & 1 ? (int8_t)Item::Snack : (int8_t)Item::Water;
  return k;
}
V3 CrimeSystem::spilled(int i) const {  // junto a la mano de quien esta en el suelo
  const Ped& p = s_->crowd.ped[i];
  V3 q = p.p + V3{cosF(p.yaw), 0, -sinF(p.yaw)} * -.62f - V3{sinF(p.yaw), 0, cosF(p.yaw)} * .45f;
  GroundHit g;
  if (s_->col.ground(q.x, q.z, p.p.y + .9f, g)) q.y = g.y;
  return q;
}
bool CrimeSystem::helpless(int i) const {
  const Ped& p = s_->crowd.ped[i];
  if (const Accidentado* a = s_->accidentes.de(p.caido); a && a->st != CharState::Downed) return false;   // aun va rodando
  return p.on && p.st == PedDo::Down && p.hp <= 0 && p.t > .7f && p.body.anim == Anim::Fall && !p.empty;
}
int CrimeSystem::lootable(V3 p) const {
  int b = -1;
  float bd = 1.7f;
  for (int i = 0; i < Crowd::kMax; ++i) {
    if (!helpless(i) || fabsf(s_->crowd.ped[i].p.y - p.y) > 1.2f) continue;
    if (const float d = fminf(flat(spilled(i), p), flat(s_->crowd.ped[i].p, p) + .3f); d < bd) bd = d, b = i;
  }
  return b;
}
bool CrimeSystem::loot(int i) {
  if (i < 0 || !helpless(i) || !s_->player.stoop(spilled(i))) return false;
  prey_ = i, crate_ = -1;
  return true;
}
void CrimeSystem::hands() {  // lo que la mano acaba de coger pasa al bolsillo
  Player& P = s_->player;
  if (P.state != PState::Stoop && !P.took) {
    prey_ = crate_ = -1;
    return;
  }
  if (!P.took) return;
  if (crate_ >= 0) {
    if (box[crate_].gear && box[crate_].t >= 0) take(crate_);
    crate_ = -1;
  }
  if (prey_ < 0) return;
  const int i = prey_;
  prey_ = -1;
  if (!helpless(i)) return;  // se ha levantado antes
  Ped& p = s_->crowd.ped[i];
  const Pockets k = pockets(i);
  Economy& e = s_->eco;
  if (k.cash) e.earn(k.cash);
  if (k.item >= 0 && e.items[k.item] < 9) ++e.items[k.item];
  if (k.good >= 0) e.take((Good)k.good);
  p.empty = true;
  ++stats.looted, stats.lootCash += k.cash;
  cue.add(Sfx::Pickup, p.p, .8f, rng_.r(.95f, 1.08f));
  if (p.folk >= 0) s_->crowd.folk.remember(p.folk, Memory::Robbed, s_->weather.day());
  commit(police.officer(i) ? Crime::AssaultCop : Crime::Loot, p.p, i);
}
// Al despertar: si aun estan sus cosas en el suelo, las recoge; si no, pide ayuda.
void CrimeSystem::wakeUp(int i) {
  Ped& p = s_->crowd.ped[i];
  if (p.role != Role::Civil) return;
  if (!p.empty) {
    const V3 q = spilled(i);
    p.yaw = atan2f(q.x - p.p.x, q.z - p.p.z);
    s_->crowd.act(i, Anim::PickUp, gestureTime(Anim::PickUp));
  } else if (p.mine) {
    p.mute = 0, s_->crowd.say(i, Say::Help);
    s_->crowd.react(i, s_->crowd.folk.temper(p.folk < 0 ? 0 : p.folk, 1) > .35f ? PedDo::Call : PedDo::Panic, s_->player.pos(), .3f);
  }
  p.mine = false;
}
}  // namespace gp4
