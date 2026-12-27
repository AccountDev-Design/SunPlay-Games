#pragma once
// Jugador automatico: juega con teclas y raton, como una persona. Sigue el objetivo, usa lo que encuentra, resuelve los
// cuadros y pelea con la luz. Sirve para comprobar que la campana se puede terminar.
#include <cstdio>
#include <string>
#include "game.h"
namespace lb {
struct Robot {
  Game& g;
  bool skip = true, tellStuck = false, verbose = false, explore = false;
  uint32_t held[8] = {};
  float hush = 0;                                 // segundos que quedan de andar en sigilo
  float t = 0, stuckT = 0, useT = 0, routeT = 0, idleT = 0, bored = 0, sideT = 0;
  Path path;
  V3 last{}, routeTo{};
  int skipped = 0, talks = 0, fights = 0, warps = 0, deaths = 0;
  std::string lastGoal;
  int want = -1;
  float seek = 0;                                 // tiempo esperando a una entidad que no se ve
  float wantT = 0;
  uint64_t gave = 0;
  const char* wantGoal = nullptr;
  explicit Robot(Game& q) : g(q) {}
  uint64_t now() const { return host->micros(); }
  void key(uint8_t k, bool d) { uint32_t& w = held[k >> 5]; const uint32_t b = 1u << (k & 31); if (((w & b) != 0) == d) return; w = d ? w | b : w & ~b; g.input.key(k, d, now()); }
  void act(Action a, bool d) { key(g.settings.binds.key[(int)a][0], d); }
  void tap(Action a) { act(a, false); g.input.key(g.settings.binds.key[(int)a][0], true, now()), g.input.key(g.settings.binds.key[(int)a][0], false, now()); }
  void tapKey(uint8_t k) { g.input.key(k, true, now()), g.input.key(k, false, now()); }
  void release() { for (int a = 0; a < kActions; ++a) act((Action)a, false); }
  void aim(V3 to, float k = 1) {   // mueve el raton lo que haga falta para mirar a un punto
    const V3 e = to - g.cast.camEye;
    const float yaw = atan2f(e.x, e.z), pitch = atan2f(e.y, sqrtf(e.x * e.x + e.z * e.z)), s = (g.cast.focus > .5f ? g.settings.binds.aimSensitivity : g.settings.binds.sensitivity) * .00017f;
    const float dy = clampf(wrap(yaw - g.cast.camYaw), -.5f, .5f) * k, dp = clampf(pitch - g.cast.camPitch, -.3f, .3f) * k;
    g.input.move((int)(-dy / s), (int)(-dp / s), now());
  }
  bool walk(V3 to, bool run) {   // true: ya esta
    Person& me = g.cast.me();
    const float d = sqrtf(dist2(me.p, to));
    if (d < .9f) { act(Action::Forward, false), act(Action::Run, false); return true; }
    if ((routeT -= .0333f) <= 0 || dist2(to, routeTo) > 1 || !path.n) { routeT = 1.2f, routeTo = to; if (!world->route(me.p, to, path)) path.n = 0; }
    V3 q = to;
    if (path.n) { while (path.at < path.n - 1 && dist2(me.p, path.p[path.at]) < .3f) ++path.at; q = path.p[path.at]; if (path.at == path.n - 1 && dist2(me.p, q) < .3f) q = to; }
    {  // para andar se mira desde el cuerpo, no desde la camara, que va detras y a un lado
      const float s = g.settings.binds.sensitivity * .00017f, dy = clampf(wrap(yawTo(me.p, q) - g.cast.camYaw), -.5f, .5f) * .6f, dp = clampf(-.06f - g.cast.camPitch, -.3f, .3f) * .5f;
      g.input.move((int)(-dy / s), (int)(-dp / s), now());
    }
    const float off = fabsf(wrap(yawTo(me.p, q) - g.cast.camYaw));
    act(Action::Forward, off < 1.0f), act(Action::Run, run && off < .5f && d > 3 && hush <= 0), act(Action::Quiet, hush > 0), hush = maxF2(0, hush - .0333f);
    if (dist2(me.p, last) > .04f) last = me.p, stuckT = 0; else stuckT += .0333f;
    if (stuckT > 1.2f) { sideT = .6f, stuckT = 0, ++bored; }
    if (sideT > 0) sideT -= .0333f, act((int)(t * 3) & 1 ? Action::Left : Action::Right, true); else act(Action::Left, false), act(Action::Right, false);
    if (bored > 14) { bored = 0; V3 p = to; if (world->nearest(p, 3)) { p.y = world->floor(p.x, p.z, to.y + .5f); if (verbose || tellStuck) { printf("  [robot atascado en %.2f %.2f yendo a %.1f %.1f; camino %d de %d:", (double)me.p.x, (double)me.p.z, (double)to.x, (double)to.z, path.at, path.n); for (int i = path.at; i < path.n && i < path.at + 3; ++i) printf(" %.2f %.2f", (double)path.p[i].x, (double)path.p[i].z); printf("; se anda %d]\n", world->walkable(me.p.x, me.p.z)); } g.cast.warp(me, p, me.yaw), ++warps; } }
    return false;
  }
  bool fight() {
    Cast& c = g.cast;
    Person& me = c.me();
    FoeInst* best = nullptr;
    float bd = 1e9f;
    for (FoeInst& f : c.foes) if (f.on && f.state != FoeState::Hidden && f.state != FoeState::Still && f.state != FoeState::Dissolve) { const float d = sqrtf(dist2(f.p, me.p)), v = d + (f.kind == F_CAN && f.state != FoeState::Attack ? 6 : 0) + (f.kind == F_LAVANDERA && f.state == FoeState::Wander ? 30 : 0) + (f.kind == F_ZAHORI && f.state != FoeState::Chase ? 25 : 0); if (v < bd) bd = v, best = &f; }
    if (best && !world->sees(me.p + V3{0, 1.4f, 0}, best->p + V3{0, .7f, 0}) && bd > 2) best = nullptr;   // detras de un muro no se pelea
    if (!best || bd > 12) { act(Action::Focus, false); return false; }
    FoeInst& f = *best;
    const float d = sqrtf(dist2(f.p, me.p));
    if (f.kind == F_ZAHORI) {   // sin una luz fija encendida cerca no hay nada que hacer: en silencio y a oscuras
      bool lamp = false;
      for (int i = 0; i < world->nlamp; ++i) { const LampState& q = world->lamp[i]; lamp |= q.on && q.def.power >= .75f && dist2({q.def.x, 0, q.def.z}, me.p) < 200; }
      if (!lamp) { hush = 1.5f; if (c.lit) tap(Action::Torch); if (f.state == FoeState::Chase && d < 4 && fmodf(t, .9f) < .05f) tap(Action::Dodge); return false; }
    }
    act(Action::Forward, false), act(Action::Run, false), act(Action::Left, false), act(Action::Right, false), act(Action::Quiet, false);
    if (c.nameable) { tap(Action::Use); return true; }
    if (f.kind == F_CAPATAZ) {   // junto a un interruptor, y pulsarlo cuando lo tenga encima
      Thing* q = nullptr; float qd = 1e9f;
      for (Thing& k : g.script.thing) if (k.on && k.kind == 0 && k.prompt && strstr(k.prompt, "corriente")) { const float e = dist2(k.p, me.p) - .5f * dist2(k.p, f.p); if (e < qd) qd = e, q = &k; }
      if (q) {
        const bool there = walk(q->p, true);
        if (there) { V3 e = q->p; e.y += 1; aim(e, .8f); if (d < 5.5f && (useT -= .0333f) < 0) useT = .4f, tap(Action::Use); }
        if (d < 2.6f && fmodf(t, .9f) < .05f) act(Action::Left, true), tap(Action::Dodge);
        return true;
      }
    }
    if (f.kind == F_CAPATAZ || f.kind == F_ZAHORI) {   // hasta la luz fuerte mas cercana, y que venga
      const LampState* l = nullptr; float ld = 1e9f;
      for (int i = 0; i < world->nlamp; ++i) { const LampState& q = world->lamp[i]; if (!q.on || q.def.power < .75f) continue; const float e = dist2({q.def.x, 0, q.def.z}, me.p); if (e < ld && e < 3600) ld = e, l = &q; }
      if (f.kind == F_ZAHORI && c.lit && d > 5) tap(Action::Torch);
      if (l) { V3 p{l->def.x, me.p.y, l->def.z}; const V3 away = norm(p - f.p); p = p + V3{away.x, 0, away.z} * 2.6f; world->nearest(p, 3); if (!walk(p, true)) { if (d < 2.4f && fmodf(t, .9f) < .05f) tap(Action::Dodge); return true; } }
      aim(f.p + V3{0, 1.3f, 0}, .7f);
      if (d < 2.6f && fmodf(t, .9f) < .05f) act(Action::Back, true), tap(Action::Dodge); else act(Action::Back, d < 3);
      return true;
    }
    if (!c.lit && c.pack.torch) tap(Action::Torch);
    if (c.calm < 35 && c.pack.flares > 0 && !c.flare[0].on) tap(Action::Flare);
    aim(f.p + V3{0, f.kind == F_CAN ? .6f : 1.25f, 0}, .8f);
    act(Action::Focus, d < 11 && c.pack.battery > 3);
    act(Action::Back, d < 3.2f && f.state != FoeState::Kneel);
    if (f.state == FoeState::Kneel && c.canName && d > 2.6f) act(Action::Back, false), act(Action::Forward, true);
    if (f.attack > .2f && d < 2.4f) tap(Action::Dodge);
    if (d > 9 || c.pack.battery < 3) return false;
    return true;
  }
  void step() {   // una vez por imagen, antes de update()
    t += .0333f;
    const Screen s = g.screen;
    Stage& st = g.script.stage;
    if (s == Screen::Read || s == Screen::Closing || s == Screen::Title) { release(); if ((idleT += .0333f) > .6f) idleT = 0, tapKey(K_SPACE); return; }
    if (s == Screen::Dead) { release(); if ((idleT += .0333f) > 2) idleT = 0, ++deaths, tapKey(K_ENTER); return; }
    if (s != Screen::Play) { release(); return; }
    if (st.goal && lastGoal != st.goal) { lastGoal = st.goal; bored = 0; if (verbose) printf("  %6.1f s  %s\n", (double)t, st.goal); }
    if (st.board.on) {
      Board& b = st.board;
      release();
      if ((idleT += .0333f) < .15f) return;
      idleT = 0;
      for (int m = 1; m < 64; ++m) { float q = 0; for (int i = 0; i < 6; ++i) q += m >> i & 1 ? b.load[i] : 0; if (fabsf(q - b.want) > .01f) continue; for (int i = 0; i < 6; ++i) if ((m >> i & 1) != b.sw[i]) { if (b.pick != i) tapKey(K_RIGHT); else tapKey(K_SPACE); return; } }
      return;
    }
    if (st.cine) { release(); if (skip && g.script.canSkip() && st.cineT > .5f && (idleT += .0333f) > .2f) idleT = 0, ++skipped, tapKey(K_SPACE); return; }
    if (!st.control || g.cast.dead) { release(); return; }
    if (st.goal && strstr(st.goal, "Apaga la linterna")) { release(); if (g.cast.lit && (useT -= .0333f) < 0) useT = 1, tap(Action::Torch); return; }
    if (fight()) { ++fights; return; }
    act(Action::Focus, false), act(Action::Back, false);
    // Que hacer: lo que haya a mano con guion, el objetivo, o la zona mas cercana
    if ((useT -= .0333f) < 0) if (Thing* q = g.script.reachable(g.cast.me().p, g.cast.camYaw)) { const bool goal = st.hasGoalAt && dist2(q->p, st.goalAt) < 9; if (q->kind == 0 || q->kind == 1 || q->kind == 2 || q->kind == 4 || (q->kind == 3 && !(g.prog.docs >> q->value & 1)) || (q->kind == 5 && (goal || !st.hasGoalAt))) { useT = 1.0f, ++talks, tap(Action::Use); return; } }
    V3 to{};
    bool have = false;
    if (explore) {   // lo mas cercano, sin cambiar de idea por el camino ni insistir mas de un minuto
      auto worth = [&](const Thing& q) { return q.on && !(gave >> (&q - g.script.thing) & 1) && (q.kind == 1 || q.kind == 2 || q.kind == 4 || (q.kind == 3 && !(g.prog.docs >> q.value & 1))); };
      if (st.goal != wantGoal) wantGoal = st.goal, gave = 0;
      if (want >= 0 && (wantT -= .0333f) < 0) gave |= 1ull << want, want = -1;
      if (want >= 0 && !worth(g.script.thing[want])) want = -1;
      if (want < 0) { float b = 900; for (Thing& q : g.script.thing) if (worth(q)) { const float d = dist2(q.p, g.cast.me().p); if (d < b && fabsf(q.p.y - g.cast.me().p.y) < 8) b = d, want = (int)(&q - g.script.thing), wantT = 60; } }
      if (want >= 0) to = g.script.thing[want].p, have = true;
    }
    if (!have && st.hasGoalAt) to = st.goalAt, have = true;
    if (!have) { float b = 1e9f; for (Thing& q : g.script.thing) if (q.on && q.kind == 0) { const float d = dist2(q.p, g.cast.me().p); if (d < b) b = d, to = q.p, have = true; } }
    if (!have) { float b = 1e9f; for (Zone& q : g.script.zone) if (q.on) { const float d = dist2(q.p, g.cast.me().p); if (d < b) b = d, to = q.p, have = true; } }
    if (!have) { release(); return; }
    if (walk(to, true)) {
      if (g.cast.lit) {   // nada mas que hacer aqui y queda alguno: a por el
        const FoeInst* f = nullptr; float b = 900;
        for (const FoeInst& k : g.cast.foes) if (k.on && k.state != FoeState::Hidden && k.state != FoeState::Still && (k.kind == F_CALLADO || k.kind == F_CAN)) { const float d = dist2(k.p, g.cast.me().p); if (d < b) b = d, f = &k; }
        if (f && (seek += .0333f) > 5) { if (walk(f->p, false) || seek > 25) seek = 0; return; }
      }
      V3 q = to; q.y += .3f;
      { float b = 10; for (Thing& k : g.script.thing) if (k.on && k.prompt) { const float d = dist2(k.p, g.cast.me().p); if (d < b) b = d, q = k.p; } }   // lo que haya que usar, de frente
      aim(q, .5f); if ((idleT += .0333f) > 6) { idleT = 0; float b = 1e9f; V3 z{}; for (Zone& k : g.script.zone) if (k.on) { const float d = dist2(k.p, g.cast.me().p); if (d < b && d > .8f) b = d, z = k.p; } for (Thing& k : g.script.thing) if (k.on && k.kind == 0) { const float d = dist2(k.p, g.cast.me().p); if (d < b && d > .8f) b = d, z = k.p; } if (b < 400) st.goalAt = z, st.hasGoalAt = true; } }
    else idleT = 0;
  }
};
}  // namespace lb
