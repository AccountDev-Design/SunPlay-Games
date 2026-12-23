#include "game/crime/fx.h"
namespace gp4 {
void Fx::clear() {
  for (Spark& s : sp_) s.t = 0;
  for (Bolt& s : shot) s.t = 0;
}
void Fx::burst(V3 p, int n, float speed, float size) {
  for (int i = 0; i < n; ++i) {
    Spark& s = next();
    const float a = rng_.r(0, 2 * PI), u = rng_.r(-.2f, 1);
    s = {p, V3{cosF(a), u, sinF(a)} * (speed * rng_.r(.5f, 1)), rng_.r(.22f, .42f), .42f, size * rng_.r(.6f, 1.1f), Star};
  }
  Spark& s = next();  // destello central
  s = {p, {}, .16f, .16f, size * 2.6f, Star};
}
void Fx::puff(V3 p, float size) {
  for (int i = 0; i < 3; ++i) next() = {p + V3{rng_.r(-.2f, .2f), 0, rng_.r(-.2f, .2f)}, {rng_.r(-.4f, .4f), .9f, rng_.r(-.4f, .4f)}, .6f, .6f, size, Smoke};
}
void Fx::ring(V3 p, bool hot) {
  for (int i = 0; i < 6; ++i) {
    const float a = i * (2 * PI / 6);
    next() = {p, V3{cosF(a) * 2.6f, rng_.r(-.4f, 1.6f), sinF(a) * 2.6f}, .28f, .28f, .34f, hot ? Hot : Cold};
  }
  next() = {p, {}, .18f, .18f, 1.1f, hot ? Hot : Cold};
}
bool Fx::shoot(V3 p, V3 v, float dmg, int16_t from, bool hot) {
  for (Bolt& s : shot)
    if (s.t <= 0) {
      s = {p, v, 1.25f, dmg, from, hot};
      return true;
    }
  return false;  // todos en el aire: este no sale
}
void Fx::update(float dt) {
  for (Spark& s : sp_) {
    if (s.t <= 0) continue;
    s.t -= dt;
    s.p = s.p + s.v * dt;
    s.v = s.v * (1 - fminf(1, dt * 4));
    if (s.kind == Star) s.v.y -= 4 * dt;
  }
}
void Fx::draw(WorldView& w, float time, const Crowd& c) const {
  const V3 e = w.eye();
  for (const Spark& s : sp_) {
    if (s.t <= 0) continue;
    const float k = s.t / s.life;
    switch (s.kind) {
      case Star: w.star(s.p, s.size * (.5f + .5f * k), k); break;
      case Smoke: w.smoke(s.p, s.size * (1.6f - k * .8f), k * .5f); break;
      case Cold: w.halo(s.p, s.size, k, HC_BLUE), w.halo(s.p, s.size * .5f, k, HC_WHITE); break;
      case Hot: w.halo(s.p, s.size, k, HC_WARM); break;
    }
  }
  for (const Bolt& s : shot) {  // bola de luz con estela
    if (s.t <= 0) continue;
    const V3 u = norm(s.v);
    for (int i = 0; i < 4; ++i) w.halo(s.p - u * (i * .28f), .52f - i * .09f, 1 - i * .22f, s.hot ? HC_WARM : HC_BLUE);
    w.halo(s.p, .24f, 1, HC_WHITE);
  }
  for (const Ped& p : c.ped) {  // aturdidos: estrellas dando vueltas sobre la cabeza
    if (!p.on || p.st != PedDo::Down || p.hp > 0 || p.t < .5f || len(p.p - e) > 34) continue;
    const V3 h = p.p + V3{-sinF(p.yaw) * .75f, .55f, -cosF(p.yaw) * .75f};
    for (int i = 0; i < 3; ++i) {
      const float a = time * 3.2f + i * (2 * PI / 3);
      w.star(h + V3{cosF(a) * .30f, .05f * sinF(a * 2), sinF(a) * .30f}, .24f, .95f);
    }
  }
}
int Fx::shots() const {
  int n = 0;
  for (const Bolt& s : shot) n += s.t > 0;
  return n;
}
int Fx::sparks() const {
  int n = 0;
  for (const Spark& s : sp_) n += s.t > 0;
  return n;
}
}  // namespace gp4
