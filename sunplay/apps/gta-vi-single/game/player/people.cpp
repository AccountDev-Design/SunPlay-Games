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
Look officerLook(uint32_t badge, bool special) {
  Rng r(badge * 131 + 7);
  Look l;
  l.body = special ? People::kSpecial : People::kPolice;
  l.skin = (uint8_t)(1 + r.i(6)), l.hair = (uint8_t)(1 + r.i(6));
  l.height = r.r(.98f, 1.06f);
  return l;
}
Look randomLook(uint32_t seed) { return folkLook(seed, false); }
rig::Style styleOf(const Look& l, bool elder) {
  rig::Style s;
  const uint32_t h = vi::hash(l.body * 31u + l.top, l.bottom * 7u + l.hair);
  s.arms = .82f + .36f * (float)(h & 15) / 15, s.legs = .95f + .10f * (float)(h >> 4 & 15) / 15;
  s.sway = femaleBody(l.body) ? 1.35f : .85f;
  if (elder) s.arms *= .7f, s.legs *= .84f, s.stoop = .13f;
  return s;
}
uint8_t inHand(const Body& b, uint8_t gear) {
  auto during = [&](float a, float z) { return b.t > a && b.t < z; };
  switch (b.anim) {
    case Anim::PickUp: return isArm(gear) ? gear : during(.62f, 1.46f) ? (uint8_t)G_LOOT : (uint8_t)0;
    case Anim::Fridge: return during(1.02f, 2.6f) ? (uint8_t)G_CUP : (uint8_t)0;
    case Anim::Drink: return during(.12f, 1.5f) ? (uint8_t)G_CUP : (uint8_t)0;
    case Anim::Eat: return during(.12f, 1.4f) ? (uint8_t)G_FOOD : (uint8_t)0;
    case Anim::Remote: return during(.12f, .84f) ? (uint8_t)G_REMOTE : (uint8_t)0;
    case Anim::Pay: return during(.26f, .86f) ? (uint8_t)G_CASH : (uint8_t)0;
    case Anim::Give: return during(.22f, .95f) ? (uint8_t)G_CASH : (uint8_t)0;
    case Anim::Bag: return G_BAG;
    case Anim::Write: return G_PAD;
    default: return gear;
  }
}
void Body::track(V3 p, float yaw, float dt, V3 n) {
  V3 d = p - last;
  float a = yaw - lastYaw;
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  const float far = d.x * d.x + d.z * d.z;
  if (!known || far > 1.44f + 200 * dt * dt || fabsf(d.y) > 1.5f) {  // aparece aqui: nada de estirar las piernas hasta donde estaba
    known = true, d = {}, a = 0, went = turn = lag = 0, slow = 1;
    for (int s = 0; s < 2; ++s) leg[s] = Leg{}, leg[s].at.x = s ? -.115f : .115f;
  }
  last = p, lastYaw = yaw, tracked = true;
  const auto [s, c] = sinCos(yaw);
  const V3 l{d.x * c - d.z * s, 0, d.x * s + d.z * c};
  const auto [sa, ca] = sinCos(-a);
  for (Leg& k : leg) {
    if (!k.down) continue;
    const V3 q = k.at - l;
    k.at.x = q.x * ca + q.z * sa, k.at.z = q.z * ca - q.x * sa, k.yaw -= a;
  }
  went = sqrtf(l.x * l.x + l.z * l.z);
  if (dt > 0) turn += (clampf(a / dt, -7, 7) - turn) * fminf(1, dt * 9);
  if (went > .15f * dt && went > 1e-4f) {
    way = way + (l * (1 / went) - way) * fminf(1, dt * 11);
    const float k = sqrtf(way.x * way.x + way.z * way.z);
    way = k > .1f ? way * (1 / k) : l * (1 / went);
  }
  slow = went < .12f * dt ? slow + dt : 0;
  // Un bordillo: los pies suben de golpe, el cuerpo tarda un instante
  const float rise = d.y - went * clampf(gx * way.x + gz * way.z, -.6f, .6f);
  if (fabsf(rise) > .012f) lag = clampf(lag - rise, -.22f, .22f);
  if (n.y > .5f) {
    const float x = -n.x / n.y, z = -n.z / n.y, k = fminf(1, dt * 12);
    gx += (x * c - z * s - gx) * k, gz += (x * s + z * c - gz) * k;
  }
}
void Body::shift(V3 d) {
  cur.move = cur.move + d, from.move = from.move + d;
  for (Leg& k : leg) k.at.x += d.x, k.at.z += d.z;
  known = false;  // el proximo track no lo toma por un paso
}
void Body::land(float v) { dipV -= clampf(v, 0, 9) * .42f, legFade = fmaxf(legFade, .4f); }
void Body::walk(float dt, float speed, float go, Joints& g) {
  pace += (speed - pace) * fminf(1, dt * 12);
  const rig::Gait G = rig::gait(pace, fabsf(way.x), style.legs);
  if (!gaiting) {  // arranca con el pie que este mas atras
    const float a = leg[0].at.x * way.x + leg[0].at.z * way.z, b = leg[1].at.x * way.x + leg[1].at.z * way.z;
    const int hold = fabsf(a - b) < .03f ? (int)(seed & 1) : a > b ? 0 : 1;
    const float s = hold ? b + .115f * way.x : a - .115f * way.x, u = clampf(.5f - (s + .02f) / fmaxf(G.travel, .2f), .15f, .68f);
    cyc = u * G.duty + (hold ? .5f : 0), gaiting = true;
  } else
    cyc += go / G.stride;
  cyc -= floorf(cyc);
  phase = cyc * 2 * PI;
  g = rig::walkUpper(G, cyc, way.z, style);
  g.r[B_SPINE].x += push;
  g.r[B_PELVIS].z -= clampf(turn * pace * .022f, -.22f, .22f), g.r[B_HEAD].y += clampf(turn * .10f, -.35f, .35f);
  for (int s = 0; s < 2; ++s) {
    Leg& l = leg[s];
    const float c = s ? (cyc < .5f ? cyc + .5f : cyc - .5f) : cyc;
    rig::Foot f = rig::step(G, c, way, s ? -1.f : 1.f);
    if (c < G.duty) {
      if (!l.down) l.at = {f.at.x, 0, f.at.z}, l.down = stepped = true, l.w = 1;  // apoya: de aqui no se mueve
      const V3 d = l.at - f.at;
      const float r = sqrtf(d.x * d.x + d.z * d.z), most = .20f + .12f * G.run;
      if (r > most) l.at = f.at + V3{d.x, 0, d.z} * (most / r);  // no llega: se ha quedado demasiado atras
      l.at.y = 0, l.pitch += (f.pitch - l.pitch) * fminf(1, dt * 40);
    } else {
      const float w = (c - G.duty) / (1 - G.duty);
      if (l.down) l.down = false, l.w0 = w, l.off = l.at - f.at, l.offP = l.pitch - f.pitch, l.ya = l.yaw;
      const float k = 1 - smooth(l.w0, l.w0 + (1 - l.w0) * .8f, w);
      l.at = f.at + l.off * k, l.pitch = f.pitch + l.offP * k, l.yaw = mix(f.yaw, l.ya, k);
    }
  }
}
// De pie: cada pie sigue donde se apoyo. Si queda lejos de su sitio, da un paso corto; nunca los dos a la vez.
void Body::stand(float dt, const V3* goal, const float* yaw) {
  float err[2];
  for (int s = 0; s < 2; ++s) {
    Leg& l = leg[s];
    const float x = l.at.x - goal[s].x, z = l.at.z - goal[s].z;
    err[s] = sqrtf(x * x + z * z) + .22f * fabsf(l.yaw - yaw[s]);
    if (!l.down && l.w >= 1) l.w = 0, l.a = l.at, l.ya = l.yaw, l.offP = l.pitch;  // venia por el aire: termina el paso
  }
  wait = err[0] > .035f || err[1] > .035f ? wait + dt : 0;
  if (leg[0].down && leg[1].down) {
    const int s = err[1] > err[0];
    if (err[s] > .13f || (wait > .9f && err[s] > .035f)) {
      Leg& l = leg[s];
      l.down = false, l.w = 0, l.a = l.at, l.ya = l.yaw, l.offP = l.pitch;
    }
  }
  for (int s = 0; s < 2; ++s) {
    Leg& l = leg[s];
    if (l.down) {
      l.at.y = 0, l.pitch += (0 - l.pitch) * fminf(1, dt * 14);
      continue;
    }
    l.w = fminf(1, l.w + dt / (.17f + .28f * fminf(err[s], .5f)));
    const float k = smooth(.12f, .88f, l.w);  // primero sube y luego avanza
    l.at = lerp({l.a.x, 0, l.a.z}, goal[s], k), l.at.y = l.a.y * (1 - k) + 4 * l.w * (1 - l.w) * (.035f + .10f * fminf(err[s], .4f));
    l.yaw = mix(l.ya, yaw[s], k), l.pitch = l.offP * (1 - k) - .28f * 4 * l.w * (1 - l.w) * (1 - k);
    if (l.w >= 1) l.down = true, l.at.y = 0;
  }
}
void Body::pose(const Joints& j, float dt) {
  if (anim != Anim::Board) from = cur, anim = Anim::Board, fade = t = 0;
  t += dt, fade = fminf(1, fade + dt / .22f);
  cur = fade < 1 ? blend(from, j, smooth(0, 1, fade)) : j;
  legFade = 0, gaiting = false, known = false, dip = dipV = lag = pace = 0;
}
void Body::update(float dt, float speed, float steer) {
  t += dt, stepped = false;
  push += (clampf((speed - pace) * .10f, -.13f, .16f) - push) * fminf(1, dt * 7);
  dipV += (-dip * 210 - dipV * 21) * dt, dip = clampf(dip + dipV * dt, -.26f, .05f);
  lag -= lag * fminf(1, dt * 11);
  const float go = tracked ? went : speed * dt;
  if (anim == Anim::Move && tracked && speed < .05f && slow > .3f) slow = 1;
  const bool moving = anim == Anim::Move && !(tracked && slow > .12f);
  Joints g;
  // Donde quiere cada pie estando quieto, en el espacio del cuerpo
  V3 goal[2] = {{.115f, 0, 0}, {-.115f, 0, -.035f}};
  float yaw[2] = {.13f, -.16f}, kneel = 0;
  bool feet = true, fixed = false;
  auto split = [&](float x, float f, float b, float ya = .12f, float yb = -.38f) { goal[0] = {x, 0, f}, goal[1] = {-x, 0, b}, yaw[0] = ya, yaw[1] = yb; };
  switch (anim) {
    case Anim::Move: if (!moving) g = idlePose(t, seed, false); break;
    case Anim::Idle: case Anim::Count_: g = idlePose(t, seed, true); break;
    case Anim::Jump: g = jumpPose(t), feet = false; break;
    case Anim::Sit: {
      g = sitPose(1), g.move.z = 0;
      g.r[B_HEAD].y = .32f * sinF(t * .4f + (float)(seed & 7)), g.r[B_CHEST].x += .015f * sinF(t * 1.6f);
      goal[0] = {.12f, 0, kSeatBack}, goal[1] = {-.12f, 0, kSeatBack - .05f}, fixed = true;
      break;
    }
    case Anim::SitDown: g = sitPose(clampf(t / gestureTime(anim), 0, 1)), goal[0] = {.12f, 0, 0}, goal[1] = {-.12f, 0, -.05f}; break;
    case Anim::StandUp: g = sitPose(1 - clampf(t / gestureTime(anim), 0, 1)), goal[0] = {.12f, 0, 0}, goal[1] = {-.12f, 0, -.05f}; break;
    case Anim::Drive: g = jointsSeat(t, steer, true), feet = false; break;
    case Anim::Ride: g = jointsMoto(steer), feet = false; break;
    case Anim::Board: g = cur, feet = false; break;
    case Anim::Talk: g = talkPose(t + (float)(seed & 31) * .7f, seed); break;
    case Anim::Wave: g = jointsWave(t); break;
    case Anim::Fall: g = jointsFall(clampf(t / .45f, 0, 1)), feet = false; break;
    case Anim::Rise: g = risePose(clampf(t / gestureTime(anim), 0, 1), goal), yaw[0] = .1f, yaw[1] = -.1f, fixed = true; break;
    case Anim::Guard: g = jointsGuard(t), split(.13f, .19f, -.20f); break;
    case Anim::PunchR: g = jointsPunch(t / .36f, 0), split(.13f, .19f, -.20f); break;
    case Anim::PunchL: g = jointsPunch(t / .36f, 1), split(.13f, .19f, -.20f); break;
    case Anim::Kick: g = jointsKick(t / .50f), split(.10f, .06f, -.20f); break;
    case Anim::Swing: g = jointsSwing(t / .45f), split(.13f, .22f, -.22f); break;
    case Anim::Hurt: g = jointsHurt(t / .38f), split(.13f, .10f, -.22f); break;
    case Anim::Aim: g = jointsAim(clampf(1 - t / .22f, 0, 1)), split(.13f, .16f, -.18f); break;
    case Anim::AimLow: g = jointsAim(clampf(1 - t / .22f, 0, 1)), kneel = .9f, g.move.y -= .40f, split(.13f, .26f, -.24f, .10f, -.12f); break;   // rodilla en tierra
    case Anim::Pull: g = jointsPull(t / .8f), split(.14f, .20f, -.18f); break;
    case Anim::HandsUp: g = jointsHandsUp(t); break;
    case Anim::Cuffed: g = jointsCuffed(t); break;
    case Anim::Cuffing: g = jointsCuffing(t), split(.12f, .08f, -.10f); break;
    case Anim::Cower: g = jointsCower(t), kneel = .55f, split(.12f, .06f, -.10f); break;
    case Anim::Phone: g = jointsPhone(t); break;
    default:
      g = gesture(anim, t, seed, kneel);
      if (kneel > 0 || anim == Anim::PickUp || anim == Anim::Check || anim == Anim::Rummage) split(.125f, .16f, -.21f, .10f, -.12f);
      else if (anim == Anim::Threat || anim == Anim::DoorPull || anim == Anim::DoorPush || anim == Anim::Bag) split(.13f, .13f, -.14f);
      break;
  }
  if (moving) walk(dt, speed, go, g);
  else {
    gaiting = false, pace = 0;
    if (feet && fixed)
      for (int s = 0; s < 2; ++s) leg[s] = Leg{}, leg[s].at = goal[s], leg[s].yaw = yaw[s];
    else if (feet) stand(dt, goal, yaw);
  }
  if (hold.kind || hold.grip > 0 || hold.reach > 0) hold.apply(g, anim, t, dt);
  if (fade < 1) {
    fade = fminf(1, fade + dt / (anim >= Anim::PunchR && anim <= Anim::Aim ? .06f : anim == Anim::Jump ? .09f : .2f));  // los golpes entran rapido
    cur = blend(from, g, smooth(0, 1, fade));
  } else
    cur = g;
  tracked = false, pendiente = false;
  if (!feet) {
    legFade = 0;
    for (int s = 0; s < 2; ++s) leg[s] = Leg{}, leg[s].at = goal[s], leg[s].yaw = yaw[s];
    return;
  }
  kneel_ = kneel, run_ = moving ? smooth(2.05f, 3.3f, pace) : 0, fixed_ = fixed, pendiente = true;
  if (visto) apoya(dt);
}
void Body::apoya(float dt) {
  if (!pendiente) return;
  pendiente = false;
  const float kneel = kneel_, run = run_;
  const bool fixed = fixed_;
  // La pelvis baja lo justo para que los dos pies lleguen a su sitio, y las piernas se doblan solas
  if (dip < -.002f || dip > .002f) cur.move.y += dip;
  cur.move.y += lag;
  rig::Foot f[2];
  float room[2];
  for (int s = 0; s < 2; ++s) {
    f[s].at = leg[s].at, f[s].yaw = leg[s].yaw, f[s].pitch = leg[s].pitch;
    if (!fixed) f[s].at.y += gx * f[s].at.x + gz * f[s].at.z;
    if (kneel > 0) f[s].pitch -= (s ? .95f : .22f) * kneel;
    room[s] = rig::hipRoom(cur, s, f[s]) + (leg[s].down ? .02f : .16f) * run;
  }
  const float k = .035f, h = clampf(.5f + .5f * (room[1] - room[0]) / k, 0, 1), low = mix(room[1], room[0], h) - k * h * (1 - h);
  if (low < 0) cur.move.y += fmaxf(low, -.19f);
  Joints was;
  if (legFade < 1) was = cur;
  const bool kick = anim == Anim::Kick;
  rig::leg(cur, 0, f[0]);
  if (!kick) rig::leg(cur, 1, f[1]);
  if (legFade < 1) {  // venia de una postura sin apoyo (sentado, en el aire, en el suelo)
    legFade = fminf(1, legFade + dt / .20f);
    const float q = smooth(0, 1, legFade);
    for (int b = B_THIGH_L; b <= B_FOOT_R; ++b) cur.r[b] = lerp(from.r[b], cur.r[b], q);
  }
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
  static const char* const K[G_COUNT] = {nullptr, "gear1", "gear2", "gear3", "gear4", "cuffs", "prop0", "prop1", "prop2", "prop3", "prop4", "prop5", "prop6"};
  for (int i = 1; i < G_COUNT; ++i)
    if (!(gear_[i] = common->find(K[i]))) return false;
  if (!forge.begin(common)) return false;
  return (shadow_ = common->find("sh_human")) != nullptr;
}
People::Tonos People::tonos(const Look& l) const {
  const PackSet& p = *set_[l.body]->info;
  return {x_->skin[0], l.skin ? x_->skin[(l.skin - 1) % 8] : p.paint[3], x_->top[0], l.top ? x_->top[(l.top - 1) % 24] : p.paint[0]};
}
void People::palettes(const Look& l, uint16_t p[8]) const {
  const PackSet& s = *set_[l.body]->info;
  p[0] = 0, p[7] = 0;
  p[1] = l.top ? x_->top[(l.top - 1) % 24] : s.paint[0], p[2] = l.bottom ? x_->bottom[(l.bottom - 1) % 12] : s.paint[1], p[3] = l.hair ? x_->hair[(l.hair - 1) % 12] : s.paint[2];
  p[4] = l.skin ? x_->skin[(l.skin - 1) % 8] : s.paint[3], p[5] = l.skin ? x_->face[(l.skin - 1) % 8] : s.paint[4], p[6] = l.shoe ? x_->shoe[(l.shoe - 1) % 6] : s.paint[5];
}
void People::shade(Gfx& g, const WorldView& w, V3 p, const Collision* c) const {
  GroundHit h;
  if (len(p - w.eye()) < 40 && c->ground(p.x, p.z, p.y + .5f, h) && p.y - h.y < 6) w.shadow(g, *shadow_, {p.x, h.y, p.z}, h.n, 0);
}
void People::held(Gfx& g, const WorldView&, uint8_t gear, int boost) {
  if (drawn_ && gear && gear < G_COUNT) g.draw(*gear_[gear]->lod[0], last_ * pose_[n_ - 1].bone[gear == G_BAG || gear == G_PAD ? B_HAND_L : B_HAND_R], nullptr, false, nullptr, 0, boost);
}
void People::draw(Gfx& g, const WorldView& w, const Look& l, const Joints& j, const M4& m, int boost, bool shadow, uint8_t gear, const Face* face, float grip, uint8_t back) {
  drawn_ = false;
  const V3 p = m.pos();
  const float d = len(p - w.eye());
  const bool simple = this->simple;
  this->simple = false;
  if (d > 135 || !g.visible(m.point({0, .9f, 0}), 1.2f)) return;   // el centro del cuerpo, tambien si va dando vueltas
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
  ++w.lods.people[simple || d / w.lod() > set_[l.body]->d1 ? LOD_SIMPLE : LOD_FULL];
  g.draw(set_[l.body]->pick(simple ? fmaxf(d, 9) / w.lod() : d / w.lod()), k, pose_[n_].bone, false, r, n, boost);
  if (d < faceRange) {
    // Sin orden expresa, parpadea y mira alrededor por su cuenta
    static const Face none;
    const Face& f = face ? *face : none;
    g.draw(*eye_[f.eye & 7]->lod[0], k * pose_[n_].bone[B_HEAD], nullptr, false, nullptr, 0, boost);
    g.draw(*mouth_[f.mouth & 7]->lod[0], k * pose_[n_].bone[B_HEAD], nullptr, false, nullptr, 0, boost);
  }
  const bool funda = back == kPistola;
  if (const Mesh* m2 = d < (funda ? 16 : 30) ? weapon(back, d) : nullptr) g.draw(*m2, k * (funda ? pistolOnHip(pose_[n_].bone[B_PELVIS]) : armOnBack(pose_[n_].bone[B_CHEST])), nullptr, false, nullptr, 0, boost);
  if (isArm(gear) && d < 48) {
    const M4 &r = pose_[n_].bone[B_HAND_R], &l = pose_[n_].bone[B_HAND_L];
    if (const Mesh* m2 = weapon(gear, d)) g.draw(*m2, k * (gear == kPistola ? pistolInHand(r, r.point(kPalm), grip) : armInHands(r, r.point(kPalm), l.point({-kPalm.x, kPalm.y, kPalm.z}), grip)), nullptr, false, nullptr, 0, boost);
  } else if (gear && gear < G_COUNT && d < 48) {
    const M4* bone = pose_[n_].bone;
    if (gear == G_CUFFS) {  // entre las dos munecas
      const V3 a = bone[B_HAND_L].point({.226f, .90f, .01f}), b = bone[B_HAND_R].point({-.226f, .90f, .01f});
      g.draw(*gear_[gear]->lod[0], k * translate((a + b) * .5f), nullptr, false, nullptr, 0, boost);
    } else
      g.draw(*gear_[gear]->lod[0], k * bone[gear == G_BAG || gear == G_PAD ? B_HAND_L : B_HAND_R], nullptr, false, nullptr, 0, boost);
  }
  ++n_, last_ = k, drawn_ = d < 48;
  if (shadow && d < 40) w.shadow(g, *shadow_, p, {0, 1, 0}, 0);
}
}  // namespace gp4
