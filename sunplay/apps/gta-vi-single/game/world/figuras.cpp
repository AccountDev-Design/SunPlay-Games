#include "game/world/figuras.h"
#include <cstring>
#include <utility>
namespace gp4 {
const char* Figuras::open(const uint8_t* b, size_t size) {
  const Head* h = (const Head*)b;
  if (size < sizeof(Head) || h->magic != kMagic || h->nsub > 80) return "figuras.bin no es de esta version";
  sub_ = (const FigSubject*)(b + sizeof(Head)), ofs_ = (const uint32_t*)(sub_ + h->nsub), data_ = b;
  if ((const uint8_t*)(ofs_ + h->ncell) > b + size || ofs_[h->ncell - 1] >= size) return "figuras.bin esta incompleto";
  head_ = h;
  return nullptr;
}
static float half(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
float Figuras::seen(int sub, int frame, float a) const {
  const int n = views(sub_[sub], frame) - 1;
  return (float)(int)(fabsf(half(a)) * (float)n / PI + .5f) * PI / (float)n;
}
const Cell* Figuras::pick(int sub, int frame, float a, float px, bool& flip) const {
  const FigSubject& S = sub_[sub];
  a = half(a);
  flip = a > 0;                                  // el retrato v esta hecho con la camara girada +v alrededor del cuerpo, o sea, con el cuerpo girado -v
  const int v = (int)(fabsf(a) * (float)(views(S, frame) - 1) / PI + .5f);
  if (flip && frame < FP_RUN && S.frames > 1) frame = (frame + 4) & 7;            // en el espejo, el paso lo da la otra pierna
  else if (flip && frame < FP_IDLE && S.frames > 1) frame = FP_RUN + ((frame + 2) & 3);
  const uint32_t* const at = ofs_ + S.first + shot(S, frame, v) * S.mips;
  const Cell* c = (const Cell*)(data_ + at[0]);
  for (int m = 1; m < S.mips && (float)c->h > px * 1.5f; ++m) c = (const Cell*)(data_ + at[m]);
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
bool Figurantes::begin() {
  in_ = (Figure*)bigAlloc(sizeof(Figure) * kMax), bin_ = (uint8_t*)bigAlloc(kMax);
  return in_ && bin_;
}
static constexpr float kEdge[Figurantes::kBins] = {0, 10, 16, 24, 36, 52, 75, 105, 150};
void Figurantes::add(V3 base, float hw, float h, const Cell* c, const uint16_t* lut, bool flip, float d) {
  if (n_ >= kMax) { ++lost; return; }
  int b = kBins - 1;
  while (b > 0 && d < kEdge[b]) --b;
  in_[n_] = {base, hw, h, c, lut, flip}, bin_[n_++] = (uint8_t)b;
}
void Figurantes::flush(Gfx& g) {
  int at[kBins + 1] = {};
  for (int i = 0; i < n_; ++i) ++at[bin_[i] + 1];
  for (int b = 0; b < kBins; ++b) at[b + 1] += at[b];
  // Cada una a su tramo, en el sitio: sin una segunda tabla del mismo tamano
  int to[kBins];
  for (int b = 0; b < kBins; ++b) to[b] = at[b];
  for (int b = 0; b < kBins; ++b)
    while (to[b] < at[b + 1]) {
      const int i = to[b], k = bin_[i];
      if (k == b) { ++to[b]; continue; }
      const int j = to[k]++;
      std::swap(in_[i], in_[j]), std::swap(bin_[i], bin_[j]);
    }
  for (int b = 0; b < kBins; ++b) g.figures(in_ + at[b], at[b + 1] - at[b], kEdge[b] + 2);
}
}  // namespace gp4
