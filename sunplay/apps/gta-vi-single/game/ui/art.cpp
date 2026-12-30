#include "game/ui/art.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
namespace gp4 {
void (*Art::trace)(const Art&, float, float, float, float, const char*, int) = nullptr;
bool Art::open(const uint8_t* b, size_t size) {
  uint32_t head, all;
  if (size < 32) return false;
  memcpy(&head, b, 4), memcpy(&all, b + 4, 4);
  uint32_t magic;
  uint16_t n[4];
  memcpy(&magic, b + 8, 4), memcpy(n, b + 12, 8);
  if (magic != 0x33495556 || all != size || n[1] != I_COUNT || n[2] != 1 || n[3] != 3) return false;
  iconSize_ = b[20], miniSize_ = b[21];
  nglyph_ = n[0], nicon_ = n[1];
  const uint8_t* p = b + 24;
  for (Font& f : fonts_) f.asc = p[0], f.h = p[1], f.g = (const Glyph*)(p + 4), p += 4 + sizeof(Glyph) * (size_t)nglyph_;
  icon_ = (const uint32_t*)p, mini_ = icon_ + nicon_, pic_ = mini_ + nicon_;
  blob_ = b + head;
  return true;
}
// Las letras van en orden de codigo; las ASCII, en su sitio
const Art::Glyph& Art::glyph(const Font& f, uint32_t cp) const {
  if (cp >= 32 && cp < 127) return f.g[cp - 32];
  for (int i = 95; i < nglyph_; ++i) if (f.g[i].cp == cp) return f.g[i];
  return f.g['?' - 32];
}
void Art::alpha(int X, int Y, int w, int h, const uint8_t* a, uint16_t c, int k) const {
  const int row = (w + 1) >> 1, x0 = X < 0 ? -X : 0, x1 = X + w > h_.w ? h_.w - X : w;
  const uint32_t C = (c | (uint32_t)c << 16) & 0x07E0F81F;
  uint32_t mul[16], left[16];                    // para cada grado de tinta, lo que pone la letra y lo que queda de debajo
  for (int v = 0; v < 16; ++v) { const uint32_t q = (uint32_t)(v * k * 17 + 128) >> 8; mul[v] = C * q, left[v] = q >= 31 ? 0 : 32 - q; }
  auto dot = [&](uint16_t* o, uint32_t v) {
    if (!v) return;
    if (!left[v]) { *o = c; return; }
    const uint32_t D = (*o | (uint32_t)*o << 16) & 0x07E0F81F, r = ((mul[v] + D * left[v]) >> 5) & 0x07E0F81F;
    *o = (uint16_t)(r | r >> 16);
  };
  for (int y = Y < 0 ? -Y : 0; y < h && Y + y < h_.h; ++y) {
    uint16_t* const o = h_.px + (Y + y) * h_.w + X;
    const uint8_t* p = a + y * row;
    int x = x0;
    if (x & 1 && x < x1) dot(o + x, p[x >> 1] >> 4), ++x;
    for (; x + 1 < x1; x += 2)
      if (const uint32_t b = p[x >> 1]) dot(o + x, b & 15), dot(o + x + 1, b >> 4);
    if (x < x1) dot(o + x, p[x >> 1] & 15);
  }
}
float Art::width(const char* s, FontId f, int n) const {
  if (!ready()) return (float)textLen(s) * 6;
  const Font& F = fonts_[f];
  int w = 0;
  for (uint32_t c; n && (c = utf8Next(s)); --n) w += glyph(F, c).adv;
  return (float)w / (4 * k_);   // los avances van en cuartos de pixel
}
void Art::text(float x, float y, const char* s, uint16_t c, FontId f, int a, int n) const {
  if (!ready()) { h_.text(u(x), u(y), s, c, f == F_BIG ? 2 : 1); return; }
  if (trace) trace(*this, x, y, width(s, f, n), line(f), s, n);
  const Font& F = fonts_[f];
  int X = u(x) * 4 + 2;
  const int Y = u(y) + F.asc;
  for (uint32_t cp; n && (cp = utf8Next(s)); --n) {
    const Glyph& g = glyph(F, cp);
    if (g.w) alpha((X >> 2) + g.x, Y + g.y, g.w, g.h, blob_ + g.ofs, c, a);
    X += g.adv;
  }
}
void Art::textC(float x, float y, const char* s, uint16_t c, FontId f, int a) const { text(x - width(s, f) / 2, y, s, c, f, a); }
void Art::textR(float x, float y, const char* s, uint16_t c, FontId f, int a) const { text(x - width(s, f), y, s, c, f, a); }
float Art::fit(float x, float y, float w, const char* s, uint16_t c, FontId f, int a) const {
  const float all = width(s, f);
  if (all <= w || !ready()) return text(x, y, s, c, f, a), all;
  const float dots = width("…", f);
  int n = 0;
  float used = 0;
  for (const char* q = s; const uint32_t cp = utf8Next(q); ++n) {
    const float g = (float)glyph(fonts_[f], cp).adv / (4 * k_);
    if (used + g + dots > w) break;
    used += g;
  }
  text(x, y, s, c, f, a, n), text(x + used, y, "…", c, f, a);
  return used + dots;
}
void Art::shade(float x, float y, const char* s, uint16_t c, FontId f, int a) const {
  text(x + 1.1f / k_, y + 1.1f / k_, s, 0x0841, f, a), text(x, y, s, c, f, a);
}
void Art::printf(float x, float y, uint16_t c, const char* fmt, ...) const {
  char b[160];
  va_list l;
  va_start(l, fmt), vsnprintf(b, sizeof b, fmt, l), va_end(l);
  text(x, y, b, c);
}
float Art::lines(float x, float y, float w, const char* s, uint16_t c, FontId f, bool center, int a, bool measure, int first, int last) const {
  int row = 0;
  const float L = line(f) * 1.02f;
  while (*s) {
    const char *e = s, *cut = nullptr;
    float used = 0;
    int n = 0, ncut = 0;
    const Font* F = ready() ? &fonts_[f] : nullptr;
    for (;;) {
      const char* q = e;
      const uint32_t cp = utf8Next(q);
      if (!cp || cp == '\n') { cut = e, ncut = n; break; }
      if (cp == ' ') cut = e, ncut = n;
      used += F ? (float)glyph(*F, cp).adv / (4 * k_) : 6;
      if (used > w && cut) break;
      e = q, ++n;
    }
    if (!measure && row >= first && row < last) {
      if (center) text(x + (w - width(s, f, ncut)) / 2, y, s, c, f, a, ncut); else text(x, y, s, c, f, a, ncut);
    }
    if (row++ >= first) y += L;
    s = cut;
    if (*s == ' ' || *s == '\n') ++s;
  }
  return y;
}
float Art::wrap(float x, float y, float w, const char* s, uint16_t c, FontId f, bool center, int a, bool measure) const { return lines(x, y, w, s, c, f, center, a, measure, 0, 1 << 20); }
int Art::pages(float x, float y, float w, float h, const char* s, uint16_t c, int page, FontId f) const {
  const float L = line(f) * 1.02f;
  const int all = (int)(lines(x, 0, w, s, c, f, false, 32, true, 0, 1 << 20) / L + .5f), fit = (int)(h / L), n = fit < 1 ? 1 : (all + fit - 1) / fit;
  page = page < 0 ? 0 : page >= n ? n - 1 : page;
  lines(x, y, w, s, c, f, false, 32, false, page * fit, (page + 1) * fit);
  return n;
}
void Art::icon(float x, float y, Icon i, uint16_t c, int a) const {
  if (!ready()) return;
  const int z = iconSize_;
  alpha(u(x) - z / 2, u(y) - z / 2, z, z, blob_ + icon_[i], c, a);
}
void Art::iconHalf(float x, float y, Icon i, uint16_t c, int al) const {
  if (!ready()) return;
  const int z = miniSize_;
  alpha(u(x) - z / 2, u(y) - z / 2, z, z, blob_ + mini_[i], c, al);
}
void Art::picture(float x, float y, Picture p, int a) const {
  if (!ready() || (p != P_TITLE && !logo_)) return;
  const uint8_t* const q = p == P_TITLE ? blob_ + pic_[0] : logo_ + ((const uint32_t*)logo_)[p - P_SMARK];
  uint16_t w, h;
  memcpy(&w, q, 2), memcpy(&h, q + 2, 2);
  const uint16_t* px = (const uint16_t*)(q + 4);
  const uint8_t* m = q + 4 + w * h * 2;
  const int X = u(x) - w / 2, Y = u(y) - h / 2, row = (w + 1) >> 1;
  for (int j = Y < 0 ? -Y : 0; j < h && Y + j < h_.h; ++j) {
    uint16_t* o = h_.px + (Y + j) * h_.w + X;
    const uint8_t* const mj = m + j * row;
    const uint16_t* const pj = px + j * w;
    auto dot = [&](int i, uint32_t v) {
      if (!v) return;
      const uint32_t k = (v * (uint32_t)a * 17 + 128) >> 8, c = pj[i];
      if (k >= 31) { o[i] = (uint16_t)c; return; }
      const uint32_t C = (c | c << 16) & 0x07E0F81F, D = (o[i] | (uint32_t)o[i] << 16) & 0x07E0F81F, r = ((C * k + D * (32 - k)) >> 5) & 0x07E0F81F;
      o[i] = (uint16_t)(r | r >> 16);
    };
    int i = X < 0 ? -X : 0;
    const int e = X + w > h_.w ? h_.w - X : w;
    if (i & 1 && i < e) dot(i, mj[i >> 1] >> 4), ++i;
    for (; i + 1 < e; i += 2) {                  // de dos en dos: casi todo es del todo transparente o del todo opaco
      const uint32_t b = mj[i >> 1];
      if (!b) continue;
      if (b == 0xFF && a >= 32) { o[i] = pj[i], o[i + 1] = pj[i + 1]; continue; }
      dot(i, b & 15), dot(i + 1, b >> 4);
    }
    if (i < e) dot(i, mj[i >> 1] & 15);
  }
}
void Art::round(float x, float y, float w, float h, uint16_t c, int a) const {
  const int X = u(x), Y = u(y), W = u(x + w) - X, H = u(y + h) - Y;
  if (k_ < 1.4f) {                               // con pocos puntos, la esquina es uno solo
    h_.blend(X + 1, Y, W - 2, 1, c, a), h_.blend(X, Y + 1, W, H - 2, c, a), h_.blend(X + 1, Y + H - 1, W - 2, 1, c, a);
    return;
  }
  h_.blend(X + 2, Y, W - 4, 1, c, a), h_.blend(X + 1, Y + 1, W - 2, 1, c, a);
  h_.blend(X, Y + 2, W, H - 4, c, a);
  h_.blend(X + 1, Y + H - 2, W - 2, 1, c, a), h_.blend(X + 2, Y + H - 1, W - 4, 1, c, a);
}
}  // namespace gp4
