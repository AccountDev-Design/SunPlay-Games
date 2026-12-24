// Disparos, dano, armaduras, inventario y control del jugador.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include "world.h"
#include "sfx.h"
#include "mind.h"
namespace nr {
void World::tell(uint16_t color, const char* fmt, ...) {
  if (attract) return;
  memmove(feed_ + 1, feed_, sizeof feed_ - sizeof feed_[0]);
  va_list v;
  va_start(v, fmt);
  vsnprintf(feed_[0].text, sizeof feed_[0].text, fmt, v);
  va_end(v);
  feed_[0].t = now, feed_[0].color = color, nfeed = std::min(nfeed + 1, kFeed);
}
void World::noise(V3 p, float loud, int who, int kind) {
  memmove(noise_ + 1, noise_, sizeof noise_ - sizeof noise_[0]);
  noise_[0] = {p, loud, now, (int16_t)who, (uint8_t)kind}, nNoise_ = std::min(nNoise_ + 1, kMaxNoises);
}
void World::puff(Fx c, FxPal pal, V3 p, V3 v, float life, float size, float grow, float light, float fall) {
  if (dist2(p, a_[follow].p) > 140 * 140) return;
  fx_[fxAt_] = {p, v, 0, life, size, grow, c, pal, light, fall}, fxAt_ = (fxAt_ + 1) % kMaxFx;
}

// ---- Dano ------------------------------------------------------------------------------------------
void World::hurt(int who, float dmg, int part, int by, V3 dir, float pierce) {
  Actor& a = a_[who];
  if (!a.alive || dmg <= 0) return;
  // La pieza que cubre esa parte detiene una fraccion y se gasta
  const int slot = part == 1 ? SLOT_HELMET : part == 2 ? (rng.f() < .5f ? SLOT_GLOVES : SLOT_BOOTS) : SLOT_VEST;
  const int tier = a.bag.tier[slot];
  bool armor = false;
  if (tier && a.bag.plate[slot]) {
    const float stop = dmg * kGuard[tier] * (1 - pierce) * (slot == SLOT_GLOVES || slot == SLOT_BOOTS ? .5f : 1);
    const int wear = std::max(1, (int)(stop * 1.5f + .5f));
    a.bag.plate[slot] = (uint8_t)std::max(0, a.bag.plate[slot] - wear);
    dmg -= stop, armor = true;
    if (!a.bag.plate[slot] && who == 0) tell(0xFD20, "%s inservible", kSlot[slot]);
  }
  if (part == 2) dmg *= kLimb;
  a.hp -= dmg, a.hurtT = now;
  if (a.tier != Tier::Far || who == 0) {
    puff(armor ? FX_SPARK : FX_DUST, armor ? FP_CYAN : FP_PINK, a.p + V3{0, part == 1 ? 1.6f : 1.2f, 0}, {rng.r(-1, 1), 1, rng.r(-1, 1)}, .28f, .22f, .6f, .9f);
    if (snd) snd->at(armor ? SFX_HIT_ARMOR : SFX_HIT_BODY, a.p, .8f, rng.r(.9f, 1.12f));
  }
  a.fear = (uint8_t)std::min(255.f, a.fear + dmg * 3), a.anger = (uint8_t)std::min(255.f, a.anger + dmg * 2), a.stress = (uint8_t)std::min(255.f, a.stress + dmg * 2);
  if (by >= 0 && by != who) {
    a_[by].dealt += dmg;
    bond(who, by, -12), episode(who, EP_HURT_BY, by);
    if (by == 0 && !friends(0, who)) hitMark = .18f, headMark = part == 1 ? .25f : headMark;
    if (who && a.target < 0) {  // nota de donde viene el golpe: una direccion, no una posicion
      const float d = sqrtf(dist2(a.p, a_[by].p)), e = 3 + d * .15f;
      a.known = a_[by].p + V3{rng.r(-e, e), 0, rng.r(-e, e)}, a.target = (int16_t)by, a.seen = now - 1.3f, a.sureness = 50;
      if (a.act != Act::Stun && a.car < 0) a.act = Act::Search, a.actT = now, a.way = a.known;
    }
    // Un companero lo ve y lo recuerda
    if (a.squad >= 0) for (int k = 0; k < sq_[a.squad].n; ++k) if (sq_[a.squad].m[k] != who) bond(sq_[a.squad].m[k], by, -4);
  }
  if (who == 0) { hurtFlash = .35f, hurtDir = atan2f(-dir.x, -dir.z); if (snd && rng.f() < .35f) snd->ui(SFX_PAIN, .6f, rng.r(.95f, 1.05f)); }
  if (a.hp <= 0) kill(who, by, part == 1);
}
void World::addBag(V3 p, const Loadout& l, int kind, int owner, float life) {
  int s = 0;
  for (int i = 0; i < kMaxBags; ++i) { if (!bag_[i].used) { s = i; break; } if (bag_[i].kind == 1 && (bag_[s].kind != 1 || bag_[i].until < bag_[s].until)) s = i; }
  bag_[s] = {p, l, now + life, (int16_t)owner, (uint8_t)kind, 1, 255};
}
void World::drop(int who) {  // deja exactamente lo que llevaba
  Actor& a = a_[who];
  Loadout l = a.bag;
  l.clothes = (uint8_t)(1 + a.look.top % 14), l.cur = 0;
  if (l.melee == (uint8_t)Gun::Fists) l.melee = 0;
  V3 p = a.p + fwd(a.yaw) * .4f;
  p.y = city->ground(p.x, p.z, a.p.y + .5f);
  if (!l.empty()) addBag(p, l, 1, who, a.squad == a_[0].squad ? 600.f : 240.f);
  a.bag = Loadout{}, a.bag.cur = 2;
}
void World::kill(int who, int by, bool head) {
  Actor& a = a_[who];
  if (a.car >= 0) leaveCar(who);
  a.hp = 0, a.alive = 0, a.act = Act::Down, a.actT = now, a.target = a.talk = -1, a.stun = 0, a.tactic = Tactic::None;
  if (nFallen < 64) fallen_[nFallen++] = (int16_t)who;
  drop(who);
  if (snd && a.tier != Tier::Far) snd->at(SFX_FALL, a.p, .8f);
  const bool mate = who && a.squad == a_[0].squad && !attract;
  if (by >= 0 && by != who) {
    Actor& b = a_[by];
    ++b.kills, episode(by, EP_WON, who), b.joy = (uint8_t)std::min(255, b.joy + 30);
    if (by == 0) {
      { ++streak, reward(a.role == Role::Boss ? 1500 : 40 + (head ? 20 : 0) + std::min(streak, 10) * 2, head ? "Eliminación precisa" : "Eliminación"); if (snd) snd->ui(SFX_KILL, .7f); }
    }
  }
  // Quien estaba delante lo recuerda
  around(a.p, 40, [&](int k) {
    if (k == who) return;
    if (friends(k, who)) episode(k, EP_LOST_FRIEND, who), a_[k].stress = 200, a_[k].anger = (uint8_t)std::min(255, a_[k].anger + 80);
    else if (k) episode(k, EP_SAW_FIGHT, who);
  });
  const bool rival = a.squad >= 0 && sq_[a.squad].rival;
  if (rival || by == 0 || mate || who == 0) {
    const bool close = by == 0 || who == 0 || mate || dist2(a.p, a_[follow].p) < 300 * 300;
    if (close) tell(by == 0 ? 0x57F0 : who == 0 || mate ? 0xF9A6 : 0x9CF3, by >= 0 && by != who ? "%s > %s" : "%s%s", by >= 0 && by != who ? nameOf(by) : "", by >= 0 && by != who ? nameOf(who) : nameOf(who));
  }
  if (who == 0 && !attract) {
    follow = 0, streak = 0;
    for (int i = 1; i < nActors; ++i) if (a_[i].alive && a_[i].squad == a.squad) { follow = i; break; }
    if (rules.mode != Mode::LastSquad || !follow) finish(false);
    else tell(0xFFE0, "Eliminado. Tu escuadrón sigue en juego");
  }
}
void World::explode(V3 p, float r, float dmg, int by) {
  noise(p, 260, by, 3);
  if (snd) snd->at(SFX_BLAST, p, 1.4f, rng.r(.9f, 1.08f));
  for (int i = 0; i < 7; ++i) puff(FX_BLAST, i & 1 ? FP_FIRE : FP_AMBER, p + V3{rng.r(-1, 1), rng.r(0, 1.6f), rng.r(-1, 1)}, {rng.r(-3, 3), rng.r(1, 5), rng.r(-3, 3)}, .55f + rng.f() * .4f, 1.2f, 5, 1);
  puff(FX_RING, FP_WHITE, p + V3{0, -.4f, 0}, {}, .4f, 1, 16, .8f);
  for (int i = 0; i < 9; ++i) puff(FX_SMOKE, FP_DARK, p + V3{rng.r(-1, 1), .5f, rng.r(-1, 1)}, {rng.r(-1.5f, 1.5f), rng.r(1.5f, 4), rng.r(-1.5f, 1.5f)}, 2.4f + rng.f() * 1.6f, 1.2f, 1.6f, .7f);
  for (int i = 0; i < 10; ++i) puff(FX_SPARK, FP_SPARK, p + V3{0, .8f, 0}, {rng.r(-9, 9), rng.r(4, 11), rng.r(-9, 9)}, .8f, .12f, 0, 1, 14);
  int hit[24], n = 0;
  around(p, r, [&](int k) { if (n < 24) hit[n++] = k; });
  for (int i = 0; i < n; ++i) {
    const V3 d = a_[hit[i]].p + V3{0, 1, 0} - p;
    const float l = len(d);
    if (l > r || !see(p + V3{0, 1, 0}, a_[hit[i]].p + V3{0, 1, 0})) continue;
    episode(hit[i], EP_EXPLOSION, -1);
    a_[hit[i]].v = a_[hit[i]].v + d * (7 / maxF2(l, 1));
    hurt(hit[i], dmg * (1 - l / r), 0, by, norm(d), .3f);
  }
  for (int i = 0; i < nCars; ++i) if (car_[i].state != Traffic::Free && car_[i].state != Traffic::Wreck) { const float l = sqrtf(dist2(car_[i].p, p)); if (l < r && l > .5f) hitCar(i, dmg * 1.6f * (1 - l / r), by), car_[i].bounceV += 3 * (1 - l / r); }
}

// ---- Disparar ------------------------------------------------------------------------------------------------
int World::aimedAt(int i, V3 o, V3 d, float far, float& t, int& part) const {
  int best = -1;
  const float hl = maxF2(d.x * d.x + d.z * d.z, 1e-6f);
  auto test = [&](int k) {
    if (k == i) return;
    const Actor& b = a_[k];
    if (b.car >= 0) return;
    const V3 e = b.p - o;
    const float s = (e.x * d.x + e.z * d.z) / hl;              // punto del rayo mas cercano al eje del cuerpo
    if (s < 0 || s > t) return;
    const float x = o.x + d.x * s - b.p.x, z = o.z + d.z * s - b.p.z, y = o.y + d.y * s - b.p.y, q = x * x + z * z, H = b.crouch ? 1.25f : 1.78f;
    const float w = b.role == Role::Boss ? 1.35f : 1;
    if (y < -.05f || y > H * w + .06f) return;
    const bool head = y > (H - .26f) * w;
    const float r = (head ? .15f : y < .85f * w ? .22f : .30f) * w;
    if (q > r * r) return;
    t = maxF2(.01f, s - r * .5f), best = k, part = head ? 1 : y < .85f * w ? 2 : 0;
  };
  // Las casillas de 64 m que cruza el rayo
  const float L = minF2(far, 440);
  int last = -1;
  for (float s = 0; s <= L + 32; s += 32) {
    const V3 p = o + d * minF2(s, L);
    around(p, 26, [&](int k) { if (k != last) test(k); });
    if (best >= 0 && t < s) break;
  }
  return best;
}
bool World::fire(int i, V3 from, V3 dir, float spread, bool tracer) {
  Actor& a = a_[i];
  const GunInfo& g = kGun[(int)a.bag.held()];
  const bool energy = g.cls == GunClass::Energy;
  const V3 x = norm(cross(fabsf(dir.y) > .95f ? V3{1, 0, 0} : V3{0, 1, 0}, dir)), y = cross(dir, x);
  bool any = false;
  for (int p = 0; p < g.pellets; ++p) {
    const float r = sqrtf(rng.f()) * spread * PI / 180, w = rng.f() * 2 * PI;
    const V3 d = norm(dir + x * (r * cosF(w)) + y * (r * sinF(w)));
    const float far = g.range * 2.2f;
    Hit h;
    const bool wall = city->ray(from, d, far, &h);
    float t = wall ? h.t : far;
    int part = 0;
    const int who = aimedAt(i, from, d, t, t, part);
    // Vehiculos: caja girada
    int car = -1;
    for (int c = 0; c < nCars; ++c) {
      const Vehicle& k = car_[c];
      if (k.state == Traffic::Free || a.car == c) continue;
      const CarInfo& I = kCar[(int)k.kind];
      const V3 e = k.p - from;
      const float al = dot(e, d);
      if (al < -I.length || al > t + I.length || dot(e, e) - al * al > I.length * I.length) continue;
      const auto [s, cs] = sinCos(k.yaw);
      const V3 o{cs * -e.x - s * -e.z, -e.y, s * -e.x + cs * -e.z}, q{cs * d.x - s * d.z, d.y, s * d.x + cs * d.z};
      float t0 = 0, t1 = t;
      const float lo[3] = {-I.width / 2, .1f, -I.length / 2}, hi[3] = {I.width / 2, I.height, I.length / 2}, O[3] = {o.x, o.y, o.z}, Q[3] = {q.x, q.y, q.z};
      bool ok = true;
      for (int n = 0; n < 3 && ok; ++n) { if (fabsf(Q[n]) < 1e-6f) { ok = O[n] > lo[n] && O[n] < hi[n]; continue; } float u = (lo[n] - O[n]) / Q[n], v = (hi[n] - O[n]) / Q[n]; if (u > v) std::swap(u, v); t0 = maxF2(t0, u), t1 = minF2(t1, v), ok = t0 <= t1; }
      if (ok && t0 > .05f && t0 < t) t = t0, car = c;
    }
    const V3 end = from + d * t;
    const float fall = t < g.range ? 1 : maxF2(.5f, 1 - (t - g.range) / g.range * .5f), worn = .82f + .18f * (float)a.bag.wear[a.bag.cur & 1] / 100, dmg = g.damage * fall * worn;
    if (car >= 0) hitCar(car, dmg * 1.5f, i), puff(FX_SPARK, FP_SPARK, end, {rng.r(-2, 2), 2, rng.r(-2, 2)}, .25f, .16f, .3f, 1, 6), snd && p == 0 ? snd->at(SFX_HIT_METAL, end, .7f, rng.r(.9f, 1.2f)) : void();
    else if (who >= 0) {
      {  // entre los del mismo bando no hay fuego amigo
        if (enemies(i, who)) hurt(who, dmg * (part == 1 ? (g.cls == GunClass::Sniper ? kHeadSniper : kHead) : 1), part, i, d, g.pierce), any = true;
      }
    } else if (wall && p < 4) {
      const V3 n = h.n;
      puff(energy ? FX_FLASH : FX_DUST, energy ? (a.bag.held() == Gun::Pulse ? FP_PINK : a.bag.held() == Gun::Blaster ? FP_AMBER : FP_CYAN) : FP_SMOKE, end + n * .08f, n * 1.2f, .35f, .14f, .9f, .8f);
      if (rng.f() < .5f) puff(FX_SPARK, FP_SPARK, end + n * .05f, n * 3 + V3{rng.r(-2, 2), 2, rng.r(-2, 2)}, .3f, .09f, 0, 1, 9);
      if (snd && p == 0 && dist2(end, a_[follow].p) < 900) snd->at(rng.f() < .3f ? SFX_RICOCHET : SFX_HIT_WALL, end, .5f, rng.r(.85f, 1.2f));
    }
    if (i && !attract && a_[0].alive && who != 0) {  // la bala que pasa cerca silba
      const V3 e = a_[0].p + V3{0, 1.6f, 0} - from;
      const float al = clampf(dot(e, d), 0, t), m = len(e - d * al);
      if (m < 2 && al > 4) { if (snd) snd->ui(SFX_WHIZ, .5f, rng.r(.9f, 1.2f)); a_[0].stress = (uint8_t)std::min(255, a_[0].stress + 12); }
    }
    if (tracer && p < 3 && (energy || rng.f() < .6f || i == 0))
      for (Shot& s : shot_) if (s.life <= 0) { s = {from + d * .7f, end, 0, energy ? .13f : .055f, energy ? .05f : .018f, energy ? (a.bag.held() == Gun::Pulse ? MT_VIOLET : a.bag.held() == Gun::Blaster ? MT_AMBER : MT_CYAN) : MT_AMBER}; break; }
  }
  a.shotT = now, a.kick = 1;
  if (a.bag.cur < 2 && a.bag.wear[a.bag.cur] > 20 && rng.f() < .02f) --a.bag.wear[a.bag.cur];
  return any;
}
void World::swing(int i) {
  Actor& a = a_[i];
  const GunInfo& g = kGun[a.bag.cur == 2 ? a.bag.melee : (int)Gun::Fists];
  a.cool = 60.f / (float)g.rpm, a.animT = now, a.shotT = now;
  if (snd && a.tier != Tier::Far) snd->at(SFX_SWING, a.p, .5f, rng.r(.9f, 1.1f));
  const V3 f = fwd(i ? a.yaw : a.aimYaw);
  int hit = -1;
  around(a.p, g.range + .5f, [&](int k) { if (k == i || friends(i, k) || a_[k].car >= 0) return; const V3 d = a_[k].p - a.p; const float l = sqrtf(d.x * d.x + d.z * d.z); if (l < g.range && (l < .5f || (d.x * f.x + d.z * f.z) / l > .5f) && (i == 0 || enemies(i, k))) hit = k; });
  if (hit >= 0) { hurt(hit, g.damage, 0, i, f, g.pierce); a_[hit].v = a_[hit].v + f * 3; if (snd) snd->at(a.bag.melee == (uint8_t)Gun::Baton ? SFX_ZAP_LOAD : SFX_THUD, a.p, .8f); }
  noise(a.p, g.loud, i, 5);
}
void World::startReload(int i) {
  Actor& a = a_[i];
  if (a.bag.cur > 1 || a.reload > 0) return;
  const GunInfo& g = kGun[a.bag.gun[a.bag.cur]];
  if (g.cls == GunClass::Melee || a.bag.mag[a.bag.cur] >= g.mag || !a.bag.ammo[(int)g.ammo]) return;
  a.reload = g.reload * kGloves[a.bag.tier[SLOT_GLOVES] % 6] * (i ? 1.1f : 1);
  if (snd && a.tier != Tier::Far) snd->at(g.cls == GunClass::Energy ? SFX_ZAP_LOAD : g.cls == GunClass::Shotgun ? SFX_SHELL : SFX_RELOAD_A, a.p, i ? .5f : .8f, 1.25f - .1f * (float)(int)g.cls);
}
void World::finishReload(int i) {
  Actor& a = a_[i];
  a.reload = 0;
  if (a.bag.cur > 1) return;
  const GunInfo& g = kGun[a.bag.gun[a.bag.cur]];
  const int n = std::min<int>(g.mag - a.bag.mag[a.bag.cur], a.bag.ammo[(int)g.ammo]);
  a.bag.mag[a.bag.cur] = (uint8_t)(a.bag.mag[a.bag.cur] + n), a.bag.ammo[(int)g.ammo] = (uint16_t)(a.bag.ammo[(int)g.ammo] - n);
  if (snd && a.tier != Tier::Far) snd->at(SFX_RELOAD_B, a.p, i ? .5f : .8f, 1.2f - .08f * (float)(int)g.cls);
}
void World::healNow(int i) {
  Actor& a = a_[i];
  if (!a.bag.meds) return;
  --a.bag.meds, a.hp = minF2(100, a.hp + 45), a.fear /= 2;
  if (snd && a.tier != Tier::Far) snd->at(SFX_HEAL, a.p, .7f);
}
// Combate de un NPC: apunta a donde CREE que esta su objetivo, dispara a rafagas y falla como cualquiera
void World::combat(int i, float dt) {
  Actor& a = a_[i];
  a.cool -= dt, a.kick = maxF2(0, a.kick - dt * 6);
  if (a.reload > 0 && (a.reload -= dt) <= 0) finishReload(i);
  const bool peek = a.act == Act::Cover && a.phase2;
  if ((a.act != Act::Fight && a.act != Act::Search && !peek) || a.target < 0 || a.car >= 0) return;
  const Actor& t = a_[a.target];
  a.aimYaw = turn(a.aimYaw, yawTo(a.p, a.known), dt * (4 + (float)a.skill * .05f));
  if (a.aiming) a.yaw = turn(a.yaw, a.aimYaw, dt * 10);
  a.aimPitch = clampf(atan2f(a.known.y - a.p.y, sqrtf(maxF2(dist2(a.known, a.p), .5f))), -.7f, .7f);
  const bool visible = now - a.seen < .55f;
  if (!visible || !t.alive || now < a.react || a.reload > 0 || (!a.aiming && a.bag.cur < 2)) return;   // corriendo no dispara
  if (a.bag.cur == 2) { if (dist2(a.p, t.p) < 3.4f && a.cool <= 0) a.yaw = yawTo(a.p, t.p), swing(i); return; }
  const GunInfo& g = kGun[a.bag.gun[a.bag.cur]];
  if (!a.bag.mag[a.bag.cur]) { if (a.bag.ammo[(int)g.ammo]) startReload(i); else bestGun(a); return; }
  if (a.cool > 0 || fabsf(wrap(a.aimYaw - yawTo(a.p, a.known))) > .10f || fabsf(wrap(a.yaw - a.aimYaw)) > .55f) return;   // ni sin tener el cuerpo hacia el
  const Tuning& T = kTuning[(int)rules.level];
  const float d = sqrtf(dist2(a.p, t.p));
  if (d > g.range * 1.7f) return;
  const V3 from = a.p + V3{0, a.crouch ? 1.0f : 1.42f, 0} + fwd(a.aimYaw) * .55f, body = t.p + V3{0, t.crouch ? .75f : 1.15f, 0};
  // Rafaga y pausa: el que dispara sin parar no es creible
  static const float REST[(int)Level::Count] = {1.8f, 1.45f, 1.2f, 1, 1};     // y mas pausa entre rafagas si es contra el jugador
  if (!a.burst) a.burst = (uint8_t)std::max(1, (int)((g.automatic ? 3 + rng.i(5) : 1 + rng.i(2)) * T.burst));
  if (--a.burst == 0) a.cool = 60.f / (float)g.rpm + rng.r(.35f, 1.0f) * (1.4f - (float)a.skill * .006f) * (a.target == 0 && !attract ? REST[(int)rules.level] : 1);
  else a.cool = 60.f / (float)g.rpm * (g.automatic ? 1 : 1.35f);
  --a.bag.mag[a.bag.cur], ++stats.npcShots;
  static const float SKY[(int)Sky::Count] = {0, .04f, -.01f, .08f};
  static const float MISS[(int)Mind::Count] = {-.02f, .04f, -.04f, .01f, 0, 0, -.01f, -.02f};
  static const float ROOKIE[(int)Level::Count] = {.08f, .05f, .02f, 0, 0};   // contra el jugador, en los niveles bajos, algo menos de tino
  const float miss = clampf(T.miss + (a.target == 0 && !attract ? ROOKIE[(int)rules.level] : 0) + MISS[(int)a.mind] + SKY[(int)rules.sky] - ((float)a.skill - 50) * .0014f + maxF2(0, d / g.range - .5f) * .12f + (t.speed > 3.2f ? .07f : 0) + (t.crouch ? .04f : 0) + (a.speed > 1.5f ? .03f : a.tactic == Tactic::Hold ? -.03f : 0) + (a.hp < 35 ? .04f : 0) - (a.role == Role::Boss ? .06f : 0), .16f, .80f);
  const bool show = a.tier == Tier::Near || dist2(a.p, a_[follow].p) < 150 * 150;
  bool clear = true;
  if (rayBudget_ > 0) --rayBudget_, ++stats.rays, clear = see(from, body);
  const V3 aim = norm(body - from);
  if (clear && rng.f() > miss) {  // acierta
    ++stats.npcHits;
    int in = 0;
    for (int p = 0; p < g.pellets; ++p) in += g.pellets == 1 || rng.f() < clampf(1.25f - d / g.range * .7f, .15f, .95f);
    const float fall = d < g.range ? 1 : maxF2(.5f, 1 - (d - g.range) / g.range * .5f), q = rng.f();
    const int part = q < .06f ? 1 : q < .30f ? 2 : 0;
    if (t.car >= 0) hitCar(t.car, g.damage * (float)in, i), rng.f() < .35f ? hurt(a.target, g.damage * (float)in * fall * .6f, 0, i, aim, g.pierce) : void();
    else hurt(a.target, g.damage * (float)in * fall * (part == 1 ? kHead * .8f : 1), part, i, aim, g.pierce);
    if (show) for (Shot& s : shot_) if (s.life <= 0) { const bool e = g.cls == GunClass::Energy; s = {from, body, 0, e ? .13f : .055f, e ? .05f : .018f, e ? MT_CYAN : MT_AMBER}; break; }
    a.shotT = now, a.kick = 1;
  } else if (show) {  // falla: la bala existe y va a parar a algun sitio
    const V3 side = norm(cross(V3{0, 1, 0}, aim));
    fire(i, from, norm(body + side * (rng.f() < .5f ? rng.r(.45f, 1.3f) : -rng.r(.45f, 1.3f)) + V3{0, rng.r(-.3f, .9f), 0} - from), .4f, true);
  } else a.shotT = now;
  if (show) {
    puff(FX_FLASH, g.cls == GunClass::Energy ? FP_CYAN : FP_SPARK, from + aim * .35f - V3{0, .12f, 0}, {}, .05f, .22f, 0, 1);
    if (snd) snd->shot(a.bag.held(), a.p, false);
  }
  noise(a.p, g.loud, i, 1);
}
void World::projectiles(float dt) {
  for (Shot& s : shot_) if (s.life > 0) s.life -= dt;
  for (int i = 0; i < kMaxFx; ++i) { Puff& p = fx_[i]; if (p.life <= 0) continue; p.t += dt; if (p.t >= p.life) { p.life = 0; continue; } p.v.y -= p.fall * dt, p.p = p.p + p.v * dt, p.v = p.v * (1 - minF2(1, dt * 1.4f)), p.size += p.grow * dt; }
  for (int i = 0; i < kMaxBags; ++i) if (bag_[i].used && now > bag_[i].until) bag_[i].used = 0;
}

// ---- Inventario ------------------------------------------------------------------------------------------------------
int World::bagLines(const Loadout& l, char (*out)[40], uint8_t* id) const {
  int n = 0;
  auto add = [&](int k, const char* f, auto... v) { if (n < 24) snprintf(out[n], 40, f, v..., 0), id[n++] = (uint8_t)k; };
  for (int k = 0; k < 2; ++k) if (l.gun[k]) add(k, "%s  %d%%", kGun[l.gun[k]].name, l.wear[k]);
  if (l.melee) add(2, "%s", kGun[l.melee].name);
  for (int k = 1; k < kAmmos; ++k) if (l.ammo[k]) add(10 + k, "%s x%d", kAmmo[k].name, l.ammo[k]);
  for (int k = 0; k < SLOT_COUNT; ++k) if (l.tier[k]) add(20 + k, "%s %s  %d", kSlot[k], kTier[l.tier[k]], l.plate[k]);
  if (l.meds) add(30, "Botiquín x%d", l.meds);
  if (l.stims) add(31, "Estimulante x%d", l.stims);
  if (l.credits) add(32, "%d NC", l.credits);
  if (l.clothes) add(33, "Ropa del caído");
  return n;
}
bool World::take(int b, int what) {
  if (b < 0 || !bag_[b].used) return false;
  Actor& a = a_[0];
  Loadout &l = bag_[b].l, &m = a.bag;
  if (bag_[b].owner == -7) {  // objeto de mision: siempre se recoge, aunque no quepa lo demas
    m.credits = (uint16_t)std::min(60000, m.credits + l.credits), m.stims = (uint8_t)std::min(3, m.stims + l.stims), bag_[b].used = 0;
    if (snd) snd->ui(SFX_PICK, .8f);
    return true;
  }
  if (what < 0) { pickUp(0, b); bag_[b].seenBy = 255; if (snd) snd->ui(SFX_PICK, .7f); return true; }
  bool ok = false;
  if (what < 2 && l.gun[what]) { const int s = !m.gun[0] ? 0 : !m.gun[1] ? 1 : m.cur < 2 ? m.cur : 0; std::swap(m.gun[s], l.gun[what]), std::swap(m.mag[s], l.mag[what]), std::swap(m.wear[s], l.wear[what]), m.cur = (uint8_t)s, a.reload = 0, ok = true; }
  else if (what == 2 && l.melee) std::swap(m.melee, l.melee), ok = true;
  else if (what > 10 && what < 10 + kAmmos) { const int k = what - 10, n = std::min<int>(l.ammo[k], kAmmo[k].most - m.ammo[k]); m.ammo[k] = (uint16_t)(m.ammo[k] + n), l.ammo[k] = (uint16_t)(l.ammo[k] - n), ok = n > 0; }
  else if (what >= 20 && what < 20 + SLOT_COUNT && l.tier[what - 20]) std::swap(m.tier[what - 20], l.tier[what - 20]), std::swap(m.plate[what - 20], l.plate[what - 20]), ok = true;
  else if (what == 30 && l.meds) { const int n = std::min<int>(l.meds, 5 - m.meds); m.meds = (uint8_t)(m.meds + n), l.meds = (uint8_t)(l.meds - n), ok = n > 0; }
  else if (what == 31 && l.stims) { const int n = std::min<int>(l.stims, 3 - m.stims); m.stims = (uint8_t)(m.stims + n), l.stims = (uint8_t)(l.stims - n), ok = n > 0; }
  else if (what == 32 && l.credits) m.credits = (uint16_t)std::min(60000, m.credits + l.credits), l.credits = 0, ok = true;
  else if (what == 33 && l.clothes) { const uint8_t t = a.look.top; a.look.top = (uint8_t)(l.clothes - 1), l.clothes = (uint8_t)(t + 1), ok = true; }
  if (snd) snd->ui(ok ? SFX_PICK : SFX_DENY, .7f);
  if (l.empty() && !l.clothes) bag_[b].used = 0;
  return ok;
}
void World::dropGun(int s) {
  Actor& a = a_[0];
  if (s > 1 || !a.bag.gun[s]) return;
  Loadout l{};
  l.gun[0] = a.bag.gun[s], l.mag[0] = a.bag.mag[s], l.wear[0] = a.bag.wear[s];
  addBag(a.p + fwd(a.yaw) * .8f, l, 1, 0, 300);
  a.bag.gun[s] = a.bag.mag[s] = 0;
  if (a.bag.cur == s) a.bag.cur = a.bag.gun[!s] ? !s : 2;
}

// ---- Jugador ------------------------------------------------------------------------------------------------------------------
void World::useThing() {
  if (nearSpot >= 0) return;                    // lo gestiona la mision: hay que mantener pulsado
  if (nearBag >= 0) return (void)take(nearBag, -1);
}
void World::playerUpdate(float dt, const Pad& pad, float yaw, float pitch, V3 eye, V3 dir) {
  Actor& a = a_[0];
  a.cool -= dt, a.kick = maxF2(0, a.kick - dt * 7);
  if (a.reload > 0 && (a.reload -= dt) <= 0) finishReload(0);
  a.aimYaw = yaw, a.aimPitch = pitch;
  // Que hay a mano
  nearBag = nearCar = -1, prompt[0] = 0;
  if (a.car < 0) {
    float best = 2.1f * 2.1f;
    for (int k = 0; k < kMaxBags; ++k) if (bag_[k].used && fabsf(bag_[k].p.y - a.p.y) < 1.8f) { const float d = dist2(bag_[k].p, a.p); if (d < best) best = d, nearBag = k; }
    best = 1e9f;
    for (int k = 0; k < nCars; ++k) {
      const Vehicle& c = car_[k];
      if (c.state == Traffic::Free || c.state == Traffic::Wreck || c.fuse > 0 || fabsf(c.speed) > 4 || fabsf(c.p.y - a.p.y) > 2.5f) continue;
      const float d = dist2(c.p, a.p), r = kCar[(int)c.kind].length * .5f + 1.2f;
      if (d < r * r && d < best) best = d, nearCar = k;
    }
  }
  if (a.stun > 0) {  // arrollado: rueda un momento y recupera el control
    a.stun -= dt, a.aiming = a.crouch = 0, a.act = Act::Stun;
    const float k = maxF2(0, 1 - dt * 5);
    a.v.x *= k, a.v.z *= k, a.p.x += a.v.x * dt, a.p.z += a.v.z * dt;
    city->collide(a.p, kBody, 1.2f), carHit(a.p, kBody);
    a.p.y += (city->ground(a.p.x, a.p.z, a.p.y + .3f) - a.p.y) * minF2(1, dt * 14), a.speed = 0;
    if (a.stun <= 0) a.stun = 0, a.act = Act::Idle;
    return;
  }
  const bool busy = a.act == Act::Heal;
  if (pad.hit(Action::Vehicle)) { if (a.car >= 0) { if (fabsf(car_[a.car].speed) < 9) leaveCar(0); } else if (nearCar >= 0 && !busy) enterCar(0, nearCar, 0); }
  if (pad.hit(Action::Use)) useThing();
  if (pad.hit(Action::Order)) {
    Squad& q = sq_[a.squad];
    q.plan = (uint8_t)((q.plan + 1) % 2);
    if (q.n > 1) { tell(0x07FF, q.plan ? "Escuadrón: mantened la posición" : "Escuadrón: conmigo"); for (int k = 0; k < q.n; ++k) if (q.m[k]) { a_[q.m[k]].aimYaw = yaw; if (k == 1) say(q.m[k], q.plan ? "Aquí nos quedamos." : "Vamos contigo."); } }
  }
  if (a.car >= 0) { a.p = car_[a.car].p, a.yaw = car_[a.car].yaw, a.speed = 0, a.v = car_[a.car].v, a.aiming = 0, a.crouch = 0; return; }
  // Armas
  auto select = [&](int s) { if (a.bag.cur == s || (s < 2 && !a.bag.gun[s])) return; a.bag.cur = (uint8_t)s, a.reload = 0, a.cool = .28f, a.animT = now; if (snd) snd->ui(SFX_CLOTH, .6f); };
  if (pad.hit(Action::Gun1)) select(0);
  if (pad.hit(Action::Gun2)) select(1);
  if (pad.wheel) for (int k = 1, c = a.bag.cur; k < 3; ++k) { const int s = (c + (pad.wheel > 0 ? 3 - k : k)) % 3; if (s == 2 || a.bag.gun[s]) { select(s); break; } }
  if (pad.hit(Action::Reload)) startReload(0);
  if (pad.hit(Action::Heal) && !busy && a.hp < 99) { if (a.bag.meds) a.act = Act::Heal, a.actT = now, a.heal = 2.6f; else if (a.bag.stims) --a.bag.stims, a.hp = minF2(100, a.hp + 18), a.stress = 0, snd ? snd->ui(SFX_HEAL, .7f, 1.3f) : void(); else if (snd) snd->ui(SFX_DENY, .6f); }
  // Movimiento relativo a la camara
  const float fx = (float)pad.is(Action::Forward) - (float)pad.is(Action::Back), sx = (float)pad.is(Action::Left) - (float)pad.is(Action::Right);
  a.crouch = pad.is(Action::Crouch), a.aiming = pad.is(Action::Aim) && a.reload <= 0 && !busy;
  const bool air = a.p.y > groundY(a.p + V3{0, .2f, 0}) + .12f || a.v.y > .5f;
  const bool sprint = pad.is(Action::Sprint) && fx > 0 && !a.aiming && !a.crouch && !busy;
  const float top = (busy ? 1.2f : a.crouch ? kCrouch * 1.2f : a.aiming ? 2.1f : sprint ? kSprint : 3.5f) * kBoots[a.bag.tier[SLOT_BOOTS] % 6] * (a.hp < 25 ? .85f : 1);
  V3 want{0, 0, 0};
  if (fx != 0 || sx != 0) { const V3 f = fwd(yaw), l{f.z, 0, -f.x}; want = f * fx + l * sx; want = want * (top / sqrtf(want.x * want.x + want.z * want.z)); }
  const float acc = minF2(1, dt * (air ? 1.6f : 12));
  a.v.x += (want.x - a.v.x) * acc, a.v.z += (want.z - a.v.z) * acc;
  if (pad.hit(Action::Jump) && !air && !busy) { a.v.y = 5.0f; if (snd) snd->ui(SFX_JUMP, .5f); }
  const V3 old = a.p;
  a.p.x += a.v.x * dt, a.p.z += a.v.z * dt;
  V3 n{0, 0, 0};
  if (city->collide(a.p, kBody, a.crouch ? 1.2f : 1.75f, &n)) { const float k = a.v.x * n.x + a.v.z * n.z; if (k < 0) a.v.x -= n.x * k, a.v.z -= n.z * k; }
  if (carHit(a.p, kBody, -1, &n)) { const float k = a.v.x * n.x + a.v.z * n.z; if (k < 0) a.v.x -= n.x * k, a.v.z -= n.z * k; }
  a.v.y -= 14 * dt, a.p.y += a.v.y * dt;
  const float g = city->ground(a.p.x, a.p.z, a.p.y + .3f);
  if (a.p.y <= g || (a.v.y <= 0 && a.p.y - g < .30f)) {
    if (a.v.y < -11) hurt(0, (-a.v.y - 11) * 6, 2, -1, {0, 1, 0}, 1);
    if (a.p.y < g) a.p.y = minF2(g, a.p.y + maxF2(.05f, (g - a.p.y) * minF2(1, dt * 20)));  // un bordillo se sube, no se salta de golpe
    else a.p.y = g;
    a.v.y = 0;
  }
  const float sp = sqrtf(dist2(a.p, old)) / maxF2(dt, .001f), before = a.phase;
  a.speed += (sp - a.speed) * minF2(1, dt * 12), a.phase += sp * dt * stride(a.speed) * (a.crouch ? 1.5f : 1);
  if ((int)(a.phase / PI) != (int)(before / PI) && !air && a.speed > .6f) {  // un paso por zancada, con el sonido del suelo que pisa
    const uint8_t c = city->cell(a.p.x, a.p.z);
    const float q = (a.crouch ? .35f : a.speed > 4.4f ? 1.2f : .8f) * kQuiet[a.bag.tier[SLOT_BOOTS] % 6];
    if (snd) snd->ui(c == G_PARK || c == G_WILD ? (int)SFX_STEP_GRASS : c == G_BUILDING ? (int)SFX_STEP_METAL : (int)SFX_STEP0 + (int)(rng.u() & 1), .35f * q, rng.r(.92f, 1.08f));
    noise(a.p, 13 * q, 0, 0);
  }
  if (a.aiming || now - a.shotT < .6f || pad.is(Action::Fire)) a.yaw = turn(a.yaw, yaw, dt * 16);
  else if (a.speed > .4f) a.yaw = turn(a.yaw, atan2f(a.v.x, a.v.z), dt * 11);
  // Curarse lleva su tiempo y se interrumpe al disparar
  if (busy) { if ((a.heal -= dt) <= 0) healNow(0), a.act = Act::Idle, a.heal = 0; if (pad.hit(Action::Fire)) a.act = Act::Idle; return; }
  a.act = Act::Idle;
  if (pad.hit(Action::Melee) && a.cool <= 0) { const uint8_t c = a.bag.cur; a.bag.cur = 2, a.aimYaw = yaw, a.yaw = yaw, swing(0); if (c < 2) a.bag.cur = c; return; }
  // Fuego
  const bool melee = a.bag.cur == 2 || !a.bag.gun[a.bag.cur];
  const GunInfo& G = kGun[melee ? a.bag.melee : a.bag.gun[a.bag.cur]];
  if (!(G.automatic ? pad.is(Action::Fire) : pad.hit(Action::Fire)) || a.cool > 0 || a.reload > 0) return;
  if (melee) return a.yaw = yaw, swing(0);
  if (!a.bag.mag[a.bag.cur]) { if (pad.hit(Action::Fire) && snd) snd->ui(SFX_DRY, .7f); startReload(0); a.cool = .2f; return; }
  a.cool += 60.f / (float)G.rpm;
  if (a.cool < 0) a.cool = 60.f / (float)G.rpm;
  --a.bag.mag[a.bag.cur], ++stats.shots;
  // La camara marca el punto; la bala sale del arma. Si algo tapa el arma, da ahi
  Hit h;
  float t = city->ray(eye, dir, 420, &h) ? h.t : 420;
  int part = 0;
  aimedAt(0, eye, dir, t, t, part);
  const V3 at = eye + dir * t, from = a.p + V3{0, a.crouch ? 1.05f : 1.48f, 0} + fwd(yaw) * .35f;
  const float spread = G.spread * (a.aiming ? 1 : 2.6f) * (a.crouch ? .75f : 1) * (1 + a.speed * .22f) * (air ? 2.5f : 1) * (1 + (float)a.stress * .0015f) * (1 + a.kick * .5f);
  if (fire(0, from, norm(at - from), spread, true)) ++stats.shotsHit;
  if (snd) snd->shot(a.bag.held(), a.p, true);
  const V3 muzzle = from + norm(at - from) * .6f - V3{0, .1f, 0};
  puff(FX_FLASH, G.cls == GunClass::Energy ? FP_CYAN : FP_SPARK, muzzle, {}, .05f, .26f, 0, 1);
  noise(a.p, G.loud, 0, 1);
}
}  // namespace nr
