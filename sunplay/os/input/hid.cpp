#include "os/input/hid.h"
#include <cstring>
namespace sp {
void HidDecoder::add(Field f) {
  if (n_ >= kMax || !f.size || f.size > 32 || !f.count) return;
  f_[n_++] = f;
  (f.kind == KeyBits || f.kind == KeyArray ? kb_ : f.kind == MediaBit || f.kind == MediaArray ? md_ : ms_) = true;
}
void HidDecoder::boot(bool keyboard) {
  *this = HidDecoder{};
  if (keyboard) {
    add({KeyBits, 0, 1, 8, false, false, 0, 0xE0, 0, 1});
    add({KeyArray, 0, 8, 6, false, false, 16, 0, 0, 255});
  } else {
    add({Button, 0, 1, 3, false, false, 0, 1, 0, 1});
    add({X, 0, 8, 1, true, false, 8, 0, -127, 127});
    add({Y, 0, 8, 1, true, false, 16, 0, -127, 127});
    add({Wheel, 0, 8, 1, true, false, 24, 0, -127, 127});
  }
}
bool HidDecoder::parse(const uint8_t* d, size_t n) {
  *this = HidDecoder{};
  struct Global {
    uint32_t page = 0, size = 0, count = 0;
    int32_t lo = 0, hi = 0;
    uint8_t id = 0;
  } g, stack[4];
  int sp = 0, depth = 0;
  uint32_t use[32], nuse = 0, lo = 0, hi = 0;
  bool range = false;
  struct {
    uint8_t id;
    uint32_t bits;
  } pos[24] = {};
  int npos = 0, kind = 0, kindDepth = 0;  // 1 raton, 2 teclado, 3 multimedia
  for (size_t i = 0; i < n;) {
    const uint8_t b = d[i++];
    if (b == 0xFE) {  // elemento largo
      if (i + 1 >= n) break;
      i += 2u + d[i];
      continue;
    }
    const uint32_t len = (b & 3) == 3 ? 4 : b & 3;
    if (i + len > n) break;
    uint32_t v = 0;
    for (uint32_t k = 0; k < len; ++k) v |= (uint32_t)d[i + k] << (8 * k);
    i += len;
    const int32_t sv = len == 1 ? (int8_t)v : len == 2 ? (int16_t)v : (int32_t)v;
    const uint32_t full = len == 4 ? v : g.page << 16 | v;
    switch (b & 0xFC) {
      case 0x04: g.page = v; break;
      case 0x14: g.lo = sv; break;
      case 0x24: g.hi = sv < 0 && g.lo >= 0 ? (int32_t)v : sv; break;  // 0xFF sin signo, tal como lo escriben muchos
      case 0x74: g.size = v; break;
      case 0x94: g.count = v; break;
      case 0x84: g.id = (uint8_t)v, ids_ = true; break;
      case 0xA4: if (sp < 4) stack[sp++] = g; break;
      case 0xB4: if (sp) g = stack[--sp]; break;
      case 0x08: if (nuse < 32) use[nuse++] = full; break;
      case 0x18: lo = full, range = true; break;
      case 0x28: hi = full, range = true; break;
      case 0xA0:
        ++depth;
        if (!kind && nuse) {
          const uint32_t u = use[0];
          kind = u == 0x10002 || u == 0x10001 ? 1 : u == 0x10006 || u == 0x10007 ? 2 : u == 0xC0001 ? 3 : 0;
          if (kind) kindDepth = depth;
        }
        break;
      case 0xC0:
        if (kind && depth == kindDepth) kind = 0;
        if (depth) --depth;
        break;
      case 0x80: {
        int q = 0;
        while (q < npos && pos[q].id != g.id) ++q;
        if (q == npos) {
          if (npos == 24) return n_ > 0;
          pos[npos++] = {g.id, 0};
        }
        const uint32_t at = pos[q].bits;
        if (g.size > 32 || g.count > 1024 || at > 0xF000) return n_ > 0;
        pos[q].bits += g.size * g.count;
        if (!kind || v & 1) break;
        const bool variable = v & 2, relative = v & 4;
        const uint32_t first = range ? lo : nuse ? use[0] : 0, page = first >> 16;
        const auto cnt = (uint8_t)(g.count > 255 ? 255 : g.count), sz = (uint8_t)g.size;
        auto field = [&](Kind k, uint32_t bit, uint8_t c, uint32_t f, bool sign = false, bool abs = false) { add({k, g.id, sz, c, sign, abs, (uint16_t)bit, (uint16_t)f, g.lo, g.hi}); };
        if (page == 7) {
          if (!variable) field(KeyArray, at, cnt, 0);
          else if (range) field(KeyBits, at, cnt, first & 0xFFFF);
          else for (uint32_t k = 0; k < g.count && k < nuse; ++k) field(KeyBits, at + k * g.size, 1, use[k] & 0xFFFF);
        } else if (page == 9 && kind == 1 && variable)
          field(Button, at, range && hi - lo + 1 < g.count ? (uint8_t)(hi - lo + 1) : cnt, first & 0xFFFF);
        else if (page == 0xC && kind != 1) {
          if (!variable) field(MediaArray, at, cnt, 0);
          else for (uint32_t k = 0; k < g.count && (range || k < nuse); ++k) field(MediaBit, at + k * g.size, 1, (range ? lo + k : use[k]) & 0xFFFF);
        } else if (page == 1 && kind == 1 && variable)
          for (uint32_t k = 0; k < g.count; ++k) {
            const uint32_t u = range ? lo + k : k < nuse ? use[k] : nuse ? use[nuse - 1] : 0, o = at + k * g.size;
            if (u == 0x10030) field(X, o, 1, 0, g.lo < 0, !relative);
            if (u == 0x10031) field(Y, o, 1, 0, g.lo < 0, !relative);
            if (u == 0x10038 && relative) field(Wheel, o, 1, 0, g.lo < 0);
          }
        break;
      }
    }
    if ((b & 0x0C) == 0) nuse = 0, range = false, lo = hi = 0;
  }
  return n_ > 0;
}
static int32_t bits(const uint8_t* p, size_t n, uint32_t at, uint32_t size, bool sign) {
  uint32_t v = 0;
  for (uint32_t i = 0; i < size; ++i) {
    const uint32_t b = at + i;
    if (b >> 3 >= n) return 0;
    v |= (uint32_t)(p[b >> 3] >> (b & 7) & 1) << i;
  }
  if (sign && size < 32 && v >> (size - 1) & 1) v |= ~0u << size;
  return (int32_t)v;
}
bool HidDecoder::decode(const uint8_t* p, size_t n, HidReport& o) const {
  o = HidReport{};
  uint8_t id = 0;
  if (ids_) {
    if (!n) return false;
    id = *p++, --n;
  }
  auto press = [&](uint32_t u) {
    if (u >= 1 && u < 4) o.overflow = true;
    else if (u >= 4 && u < 256) o.key[u >> 5] |= 1u << (u & 31);
  };
  for (int i = 0; i < n_; ++i) {
    const Field& f = f_[i];
    if (f.id != id || (size_t)(f.bit >> 3) >= n) continue;
    auto at = [&](uint32_t j) { return bits(p, n, f.bit + j * f.size, f.size, f.sign); };
    switch (f.kind) {
      case KeyBits:
        o.keys = true;
        for (uint32_t j = 0; j < f.count; ++j) if (at(j)) press(f.first + j);
        break;
      case KeyArray:
        o.keys = true;
        for (uint32_t j = 0; j < f.count; ++j) press((uint32_t)at(j));
        break;
      case Button:
        o.pointer = true;
        for (uint32_t j = 0; j < f.count; ++j)
          if (const uint32_t u = f.first + j; u >= 1 && u <= 16 && at(j)) o.buttons |= 1u << (u - 1);
        break;
      case X:
      case Y: {
        o.pointer = true;
        const int32_t v = at(0);
        const bool x = f.kind == X;
        if (!f.absolute) (x ? o.dx : o.dy) += v;
        else if (f.hi > f.lo) o.absolute = true, (x ? o.ax : o.ay) = (float)(v - f.lo) / (float)(f.hi - f.lo);
        break;
      }
      case Wheel: o.pointer = true, o.wheel += at(0); break;
      case MediaBit:
        o.media = true;
        if (at(0)) o.mediaKey = f.first;
        break;
      case MediaArray:
        o.media = true;
        for (uint32_t j = 0; j < f.count; ++j) if (const int32_t u = at(j); u > 0) o.mediaKey = (uint16_t)u;
        break;
    }
  }
  return o.keys || o.pointer || o.media;
}
}  // namespace sp
