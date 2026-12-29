#include "game/world/figuras.h"
#include <cstring>
namespace gp4 {
const char* Figuras::open(const uint8_t* b, size_t size) {
  const Head* h = (const Head*)b;
  if (size < sizeof(Head) || h->magic != kMagic || h->nsub > 80) return "figuras.bin no es de esta version";
  sub_ = (const FigSubject*)(b + sizeof(Head)), ofs_ = (const uint32_t*)(sub_ + h->nsub), data_ = b;
  if ((const uint8_t*)(ofs_ + h->ncell) > b + size || ofs_[h->ncell - 1] >= size) return "figuras.bin esta incompleto";
  head_ = h;
  return nullptr;
}
const Cell* Figuras::pick(int sub, int frame, float a, float px, bool& flip) const {
  const FigSubject& S = sub_[sub];
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  flip = a < 0;
  const int v = (int)(fabsf(a) * (float)(S.views - 1) / PI + .5f);
  if (flip && frame < FP_RUN && S.frames > 1) frame = (frame + 4) & 7;            // en el espejo, el paso lo da la otra pierna
  else if (flip && frame < FP_IDLE && S.frames > 1) frame = FP_RUN + ((frame + 2) & 3);
  const Cell* c = (const Cell*)(data_ + ofs_[S.first + (frame * S.views + v) * S.mips]);
  for (int m = 1; m < S.mips && (float)c->h > px * 1.5f; ++m) c = (const Cell*)(data_ + ofs_[S.first + (frame * S.views + v) * S.mips + m]);
  return c;
}
void Figuras::colors(const Gfx& g, int sub, const uint16_t* pals, int boost, uint16_t out[64]) const {
  const FigSubject& S = sub_[sub];
  const uint16_t* lut[16];
  for (int i = 0; i < 16; ++i) lut[i] = S.pal[i] == 0xFFFF ? nullptr : g.palette(S.part[i] ? pals[S.part[i]] : S.pal[i]);
  for (int i = 0; i < S.nent; ++i) {
    const FigSubject::Ent& e = S.ent[i];
    const int l = e.level + boost;
    out[i] = lut[e.reg][(l > 31 ? 31 : l) * kColors + e.c];
  }
}
}  // namespace gp4
