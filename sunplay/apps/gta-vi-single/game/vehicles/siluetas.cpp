#include "game/vehicles/siluetas.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
bool Siluetas::begin(const Figuras* f, Figurantes* out, const vi::Extra* x) {
  fig_ = f, out_ = out, x_ = x;
  const int from = f->cars(), n = f->count() - from;
  if (n <= 0 || n > kSub) return false;
  of_ = (uint8_t*)bigAlloc(kModels + (int)CarKind::Count), lut_ = (uint16_t(*)[64])bigAlloc(sizeof(uint16_t[64]) * kSub * kPaint), when_ = (uint32_t*)bigAlloc(4 * kSub * kPaint);
  if (!of_ || !lut_ || !when_) return false;
  memset(when_, 0, 4 * kSub * kPaint);
  for (int m = 0; m < kModels + (int)CarKind::Count; ++m) {   // el retrato de su clase que mas se le parece
    const ModelKind k = m < kModels ? catalogue.kind(m) : ModelKind((CarKind)(m - kModels));
    const CarDims& D = Vehicles::dims(k);
    float bd = 1e9f;
    for (int i = 0; i < n; ++i) {
      const FigSubject& S = f->subject(from + i);
      const float d = (S.kind == (int)k.k ? 0 : 100) + fabsf(S.len - D.length) + 2 * fabsf(S.high - D.height);
      if (d < bd) bd = d, of_[m] = (uint8_t)(from + i);
    }
  }
  return true;
}
bool Siluetas::draw(const Gfx& g, const WorldView& w, ModelKind k, int paint, V3 p, float yaw, float d) {
  if (!lut_) return false;
  const int sub = subject(k), own = Vehicles::ownPaint(k), c = own ? paint & 15 : 16, slot = (sub - fig_->cars()) * kPaint + c;
  if (frame_ - when_[slot] >= (uint32_t)kLife + (uint32_t)(slot * 7 % 23)) {   // la luz cambia despacio: se repinta cada segundo y pico, cada uno a su turno
    uint16_t pal[8] = {};
    pal[PT_PAINT] = own ? x_->paint[c] : x_->paintBase;
    fig_->colors(g, sub, pal, 0, lut_[slot]), when_[slot] = frame_;
  }
  const FigSubject& S = fig_->subject(sub);
  const CarDims& D = Vehicles::dims(k);
  const float h = S.h * D.height / S.high, e = 1.f / d;
  bool flip;
  const V3 v = w.eye() - p;
  const Cell* cell = fig_->pick(sub, 0, yaw - rumbo(v.x, v.z), h * w.focal() * e, flip);
  out_->add(p, S.w * .5f * D.length / S.len, h, cell, lut_[slot], flip, d);
  return true;
}
}  // namespace gp4
