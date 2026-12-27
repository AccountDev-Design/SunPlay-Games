#include "game/player/people.h"
#include <cstdio>
namespace gp4 {
Look folkLook(uint32_t seed, bool elder) {
  Rng r(seed * 7 + 3);
  Look l;
  l.body = (uint8_t)r.i(People::kCivil);
  l.top = (uint8_t)(1 + r.i(24));
  l.bottom = (uint8_t)(1 + r.i(12));
  if (l.top == 10 || l.top == 11 || l.top == 23) l.top = (uint8_t)(l.top - 5);  // tonos demasiado cercanos a la piel
  if (l.bottom == 12 || l.bottom == 3) l.bottom = (uint8_t)(l.bottom - 1);
  static const uint8_t Hair[12] = {1, 2, 3, 7, 11, 1, 2, 11, 4, 6, 12, 8};
  l.hair = elder ? (uint8_t)(r.f() < .6f ? 9 : 5) : Hair[r.i(12)];
  l.skin = (uint8_t)(1 + r.i(8));
  l.shoe = (uint8_t)(1 + r.i(6));
  l.height = r.r(.93f, 1.06f) * (femaleBody(l.body) ? .97f : 1);
  return l;
}
Look randomLook(uint32_t seed) { return folkLook(seed, false); }
void Body::update(float dt, float speed, float steer) {
  t += dt;
  const float run = clampf((speed - 2.1f) / 3.f, 0, 1);
  phase = fmodf(phase + dt * (speed / mix(.235f, .42f, run)), 2 * PI);  // 2*PI = dos pasos
  Joints g;
  switch (anim) {
    case Anim::Idle: g = jointsIdle(t); break;
    case Anim::Move: g = blend(jointsIdle(t), jointsWalk(phase, run), clampf(speed / .9f, 0, 1)); break;
    case Anim::Jump: g = jointsJump(clampf(t / .75f, 0, 1)); break;
    case Anim::Sit: g = jointsSeat(t, 0, false); break;
    case Anim::Drive: g = jointsSeat(t, steer, true); break;
    case Anim::Ride: g = jointsMoto(steer); break;
    case Anim::Talk: g = jointsTalk(t); break;
    case Anim::Wave: g = jointsWave(t); break;
    case Anim::Use: g = jointsUse(t / .8f); break;
    case Anim::Fall: g = jointsFall(clampf(t / .45f, 0, 1)); break;
    case Anim::Rise: g = jointsFall(1 - clampf(t / .9f, 0, 1)); break;
    case Anim::Guard: g = jointsGuard(t); break;
    case Anim::PunchR: g = jointsPunch(t / .36f, 0); break;
    case Anim::PunchL: g = jointsPunch(t / .36f, 1); break;
    case Anim::Kick: g = jointsKick(t / .50f); break;
    case Anim::Swing: g = jointsSwing(t / .45f); break;
    case Anim::Hurt: g = jointsHurt(t / .38f); break;
    case Anim::Aim: g = jointsAim(clampf(1 - t / .22f, 0, 1)); break;
    case Anim::Pull: g = jointsPull(t / .8f); break;
    case Anim::HandsUp: g = jointsHandsUp(t); break;
    case Anim::Cuffed: g = jointsCuffed(t); break;
    case Anim::Cuffing: g = jointsCuffing(t); break;
    case Anim::Cower: g = jointsCower(t); break;
    case Anim::Phone: g = jointsPhone(t); break;
    case Anim::Count_: g = jointsIdle(t); break;
  }
  if (fade < 1) {
    fade = fminf(1, fade + dt / (anim >= Anim::PunchR && anim <= Anim::Aim ? .06f : .2f));  // los golpes entran rapido
    cur = blend(from, g, smooth(0, 1, fade));
  } else
    cur = g;
}
bool People::begin(const Assets* common) {
  char s[16];
  x_ = (const vi::Extra*)common->extra();
  for (int i = 0; i < kBodies; ++i) {
    snprintf(s, sizeof s, "human%d", i);
    if (!(set_[i] = common->find(s)) || set_[i]->info->npaint != 6) return false;
  }
  for (int i = 0; i < 8; ++i) {
    snprintf(s, sizeof s, "eye%d", i), eye_[i] = common->find(s);
    snprintf(s, sizeof s, "mouth%d", i), mouth_[i] = common->find(s);
    if (!eye_[i] || !mouth_[i]) return false;
  }
  static const char* const K[G_COUNT] = {nullptr, "gear1", "gear2", "gear3", "gear4", "cuffs"};
  for (int i = 1; i < G_COUNT; ++i)
    if (!(gear_[i] = common->find(K[i]))) return false;
  return (shadow_ = common->find("sh_human")) != nullptr;
}
void People::draw(Gfx& g, const WorldView& w, const Look& l, const Joints& j, const M4& m, int boost, bool shadow, uint8_t gear, const Face* face) {
  const V3 p = m.pos();
  const float d = len(p - w.eye());
  if (d > 135 || !g.visible({p.x, p.y + .9f, p.z}, 1.2f)) return;
  if (n_ == kPool) return;
  const PackSet& ps = *set_[l.body]->info;
  Recolor* r = rc_[n_];
  int n = 0;
  auto swap = [&](int part, const uint16_t* set, int i) { if (ps.paint[part] != set[i]) r[n++] = {ps.paint[part], set[i]}; };
  if (l.top) swap(0, x_->top, (l.top - 1) % 24);
  if (l.bottom) swap(1, x_->bottom, (l.bottom - 1) % 12);
  if (l.hair) swap(2, x_->hair, (l.hair - 1) % 12);
  if (l.skin) swap(3, x_->skin, (l.skin - 1) % 8), swap(4, x_->face, (l.skin - 1) % 8);
  if (l.shoe) swap(5, x_->shoe, (l.shoe - 1) % 6);
  M4 k = m;
  if (l.height != 1)
    for (int i = 0; i < 12; ++i) k.m[i] *= l.height;
  if (face && (face->turn != 0 || face->tilt != 0)) {
    Joints t = j;
    t.r[B_HEAD].y = clampf(face->turn, -1.15f, 1.15f), t.r[B_HEAD].x += clampf(face->tilt, -.5f, .5f);
    pose_[n_] = solvePose(t);
  } else
    pose_[n_] = solvePose(j);
  g.draw(set_[l.body]->pick(d / w.lod()), k, pose_[n_].bone, false, r, n, boost);
  if (d < faceRange) {
    // Sin orden expresa, parpadea y mira alrededor por su cuenta
    static const Face none;
    const Face& f = face ? *face : none;
    g.draw(*eye_[f.eye & 7]->lod[0], k * pose_[n_].bone[B_HEAD], nullptr, false, nullptr, 0, boost);
    g.draw(*mouth_[f.mouth & 7]->lod[0], k * pose_[n_].bone[B_HEAD], nullptr, false, nullptr, 0, boost);
  }
  if (gear && gear < G_COUNT && d < 48) {
    const M4* bone = pose_[n_].bone;
    if (gear == G_CUFFS) {  // entre las dos munecas
      const V3 a = bone[B_HAND_L].point({.226f, .90f, .01f}), b = bone[B_HAND_R].point({-.226f, .90f, .01f});
      g.draw(*gear_[gear]->lod[0], k * translate((a + b) * .5f), nullptr, false, nullptr, 0, boost);
    } else
      g.draw(*gear_[gear]->lod[0], k * bone[B_HAND_R], nullptr, false, nullptr, 0, boost);
  }
  ++n_;
  if (shadow && d < 40) w.shadow(g, *shadow_, p, {0, 1, 0}, 0);
}
}  // namespace gp4
