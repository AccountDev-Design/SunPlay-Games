#include "game/input_hid.h"
namespace gp4 {
void HidDecoder::add(Kind k, uint8_t id, uint32_t bit, uint32_t size, uint32_t count, uint32_t first, bool sign) {
  if (n_ >= kMax || !size || size > 32 || !count || bit > 0xFFFF || first > 0xFF) return;
  f_[n_++] = {k, id, (uint8_t)size, (uint8_t)(count > 255 ? 255 : count), (uint8_t)first, sign, (uint16_t)bit};
  (k == KeyBits || k == KeyArray ? kb_ : ms_) = true;
}
void HidDecoder::boot(bool keyboard) {
  *this = HidDecoder{};
  if (keyboard) {
    add(KeyBits, 0, 0, 1, 8, 0xE0, false);
    add(KeyArray, 0, 16, 8, 6, 0, false);
  } else {
    add(Button, 0, 0, 1, 3, 1, false);
    add(X, 0, 8, 8, 1, 0, true);
    add(Y, 0, 16, 8, 1, 0, true);
    add(Wheel, 0, 24, 8, 1, 0, true);
  }
}
bool HidDecoder::parse(const uint8_t* d, size_t n) {
  *this = HidDecoder{};
  struct Global {
    uint32_t page = 0, size = 0, count = 0;
    int32_t lo = 0;
    uint8_t id = 0;
  } g, stack[4];
  int sp = 0, depth = 0;
  uint32_t use[16], nuse = 0, lo = 0, hi = 0;  // usos del elemento siguiente, con la pagina arriba
  bool range = false;
  struct {
    uint8_t id;
    uint32_t bits;
  } pos[16] = {};  // bits ya ocupados en cada informe
  int npos = 0;
  int kind = 0, kindDepth = 0;  // coleccion actual: 1 raton, 2 teclado
  for (size_t i = 0; i < n;) {
    const uint8_t b = d[i++];
    if (b == 0xFE) {  // elemento largo: se salta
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
      // globales
      case 0x04: g.page = v; break;
      case 0x14: g.lo = sv; break;
      case 0x74: g.size = v; break;
      case 0x94: g.count = v; break;
      case 0x84: g.id = (uint8_t)v, ids_ = true; break;
      case 0xA4:
        if (sp < 4) stack[sp++] = g;
        break;
      case 0xB4:
        if (sp) g = stack[--sp];
        break;
      // locales
      case 0x08:
        if (nuse < 16) use[nuse++] = full;
        break;
      case 0x18: lo = full, range = true; break;
      case 0x28: hi = full, range = true; break;
      // principales
      case 0xA0:
        ++depth;
        if (!kind && nuse) {
          const uint32_t u = use[0];
          kind = u == 0x10002 || u == 0x10001 ? 1 : u == 0x10006 || u == 0x10007 ? 2 : 0;
          if (kind) kindDepth = depth;
        }
        break;
      case 0xC0:
        if (kind && depth == kindDepth) kind = 0;
        if (depth) --depth;
        break;
      case 0x80: {  // entrada
        int q = 0;
        while (q < npos && pos[q].id != g.id) ++q;
        if (q == npos) {
          if (npos == 16) return n_ > 0;
          pos[npos++] = {g.id, 0};
        }
        const uint32_t at = pos[q].bits;
        if (g.size > 32 || g.count > 1024) return n_ > 0;
        pos[q].bits += g.size * g.count;
        if (!kind || v & 1) break;  // relleno, o una coleccion que no interesa
        const bool variable = v & 2, relative = v & 4;
        const uint32_t first = range ? lo : nuse ? use[0] : 0, page = first >> 16;
        if (page == 7) {
          if (variable) {
            if (range) add(KeyBits, g.id, at, g.size, g.count, first & 0xFFFF, false);
            else
              for (uint32_t k = 0; k < g.count && k < nuse; ++k) add(KeyBits, g.id, at + k * g.size, g.size, 1, use[k] & 0xFFFF, false);
          } else if ((first & 0xFFFF) == 0 || g.lo <= 0)
            add(KeyArray, g.id, at, g.size, g.count, 0, false);
        } else if (page == 9 && kind == 1 && variable)
          add(Button, g.id, at, g.size, range ? (hi - lo + 1 < g.count ? hi - lo + 1 : g.count) : g.count, first & 0xFFFF, false);
        else if (page == 1 && kind == 1 && variable && relative)
          for (uint32_t k = 0; k < g.count; ++k) {
            const uint32_t u = range ? lo + k : k < nuse ? use[k] : nuse ? use[nuse - 1] : 0;
            const uint32_t o = at + k * g.size;
            if (u == 0x10030) add(X, g.id, o, g.size, 1, 0, g.lo < 0);
            if (u == 0x10031) add(Y, g.id, o, g.size, 1, 0, g.lo < 0);
            if (u == 0x10038) add(Wheel, g.id, o, g.size, 1, 0, g.lo < 0);
          }
        break;
      }
    }
    if ((b & 0x0C) == 0) nuse = 0, range = false, lo = hi = 0;  // los locales duran un elemento principal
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
  if (sign && size && size < 32 && v >> (size - 1) & 1) v |= ~0u << size;
  return (int32_t)v;
}
bool HidDecoder::decode(const uint8_t* p, size_t n, Controls& out) {
  uint8_t id = 0;
  if (ids_) {
    if (!n) return false;
    id = *p++, --n;
  }
  uint8_t key[6] = {}, mod = 0, btn = 0;
  int nk = 0, dx = 0, dy = 0, w = 0;
  bool k = false, m = false, bad = false;
  auto press = [&](uint32_t u) {
    if (u >= 0xE0 && u <= 0xE7) mod |= (uint8_t)(1 << (u - 0xE0));
    else if (u >= 4 && u < 0xE0 && nk < 6) key[nk++] = (uint8_t)u;
    else if (u >= 1 && u < 4) bad = true;  // el teclado avisa de que no puede distinguir tantas teclas
  };
  for (int i = 0; i < n_; ++i) {
    const Field& f = f_[i];
    if (f.id != id || (size_t)(f.bit >> 3) >= n) continue;
    switch (f.kind) {
      case KeyBits:
        k = true;
        for (uint32_t j = 0; j < f.count; ++j)
          if (bits(p, n, f.bit + j * f.size, f.size, false)) press(f.first + j);
        break;
      case KeyArray:
        k = true;
        for (uint32_t j = 0; j < f.count; ++j) press((uint32_t)bits(p, n, f.bit + j * f.size, f.size, false));
        break;
      case Button:
        m = true;
        for (uint32_t j = 0; j < f.count; ++j) {
          const uint32_t u = f.first + j;
          if (u >= 1 && u <= 3 && bits(p, n, f.bit + j * f.size, f.size, false)) btn |= (uint8_t)(1 << (u - 1));
        }
        break;
      case X: m = true, dx += bits(p, n, f.bit, f.size, f.sign); break;
      case Y: m = true, dy += bits(p, n, f.bit, f.size, f.sign); break;
      case Wheel: m = true, w += bits(p, n, f.bit, f.size, f.sign); break;
    }
  }
  if (k && !bad) out.keyboardReport(mod, key);
  if (m) out.mouseReport(btn, dx, dy, w);
  return k || m;
}
}  // namespace gp4
