#include "game/world/doors.h"
namespace gp4 {
bool Doors::begin(const WorldData* w, const Collision* c, const Assets* common) {
  w_ = w, c_ = c;
  way_ = common->find("doorway"), door_ = common->find("doorleaf");
  return way_ && door_ && w->npoi <= kPuertas;
}
bool Doors::sill(int i, V3* at) const {
  if (i < 0 || i >= w_->npoi) return false;
  const WPoi& q = w_->poi[i];
  const V3 f{sinF(q.yaw), 0, cosF(q.yaw)}, p{q.x, q.y, q.z};
  if (!gap_[i]) {
    if (!c_->loaded(q.x, q.z)) return false;
    const float k = c_->ray(p + V3{0, 1.2f, 0} - f * .3f, p + V3{0, 1.2f, 0} + f * 3.2f);
    // La pared tiene que ser lisa: medio metro a cada lado, a la misma distancia
    const V3 s{f.z, 0, -f.x};
    const float a = c_->ray(p + V3{0, 1.2f, 0} - f * .3f + s * .9f, p + V3{0, 1.2f, 0} + f * 3.2f + s * .9f), b = c_->ray(p + V3{0, 1.2f, 0} - f * .3f - s * .9f, p + V3{0, 1.2f, 0} + f * 3.2f - s * .9f);
    gap_[i] = k >= 1 || fabsf(a - k) > .02f || fabsf(b - k) > .02f ? 255 : (uint8_t)clampf((k * 3.5f - .3f) * 50, 1, 254);
  }
  if (gap_[i] == 255) return false;
  *at = p + f * (float)gap_[i] * .02f;
  return true;
}
void Doors::use(int poi, float hold) {
  V3 at;
  if (!sill(poi, &at)) return;
  Leaf* q = nullptr;
  for (Leaf& l : leaf_)
    if (l.poi == poi) q = &l;
  if (!q)
    for (Leaf& l : leaf_)
      if (l.poi < 0 || !q) q = &l;
  if (q->poi != poi) *q = Leaf{(int16_t)poi}, cue = at, rang = true;
  q->hold = fmaxf(q->hold, hold);
}
float Doors::open(int poi) const {
  for (const Leaf& l : leaf_)
    if (l.poi == poi) return l.open;
  return 0;
}
void Doors::step(float dt, V3 p) {
  for (Leaf& l : leaf_) {
    if (l.poi < 0) continue;
    l.hold -= dt;
    l.open = clampf(l.open + (l.hold > 0 ? dt * 2.6f : -dt * 1.3f), 0, 1);
    if (l.hold <= 0 && l.open <= 0) l = Leaf{};
  }
  nnear_ = 0;
  for (int i = 0; i < w_->npoi && nnear_ < 8; ++i) {
    const WPoi& q = w_->poi[i];
    if (q.interior >= 0 && fabsf(q.x - p.x) < 42 && fabsf(q.z - p.z) < 42) near_[nnear_++] = (int16_t)i;
  }
}
void Doors::draw(Gfx& g, WorldView& w) const {
  for (int k = 0; k < nnear_; ++k) {
    const int i = near_[k];
    V3 at;
    if (!sill(i, &at) || !g.visible(at + V3{0, 1.2f, 0}, 1.6f)) continue;
    const WPoi& q = w_->poi[i];
    const M4 m = translate(at) * rotY(q.yaw) * translate({0, 0, -.09f});
    const int boost = w.lampBoost(at);
    const float o = smooth(0, 1, open(i));
    g.draw(*way_->lod[0], m, nullptr, false, nullptr, 0, boost);
    for (int s = 0; s < 2; ++s) {  // cada hoja gira sobre su lado; una se adelanta un poco a la otra
      const float a = clampf(o * 1.12f - (s ? .12f : 0), 0, 1) * 1.45f;
      g.draw(*door_->lod[0], m * translate({s ? 1.0f : -1.0f, 0, -.05f}) * rotY(s ? PI - a : a), nullptr, false, nullptr, 0, boost);
    }
  }
}
}  // namespace gp4
