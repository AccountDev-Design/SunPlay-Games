#include "nr.h"
namespace nr {
Host* host = nullptr;
// ---- Deflate (RFC 1951) minimo: los recursos viajan comprimidos y ocupan la mitad al instalar y al leer ----
namespace {
struct Bits {
  const uint8_t *p, *e;
  uint32_t b = 0;
  int n = 0;
  bool bad = false;
  uint32_t get(int k) { while (n < k) { if (p >= e) return bad = true, 0; b |= (uint32_t)*p++ << n, n += 8; } const uint32_t r = b & ((1u << k) - 1); b >>= k, n -= k; return r; }
};
struct Tree { uint16_t count[16], sym[288]; };
void make(Tree& t, const uint8_t* len, int n) {
  uint16_t at[16];
  for (uint16_t& c : t.count) c = 0;
  for (int i = 0; i < n; ++i) ++t.count[len[i]];
  t.count[0] = 0, at[0] = at[1] = 0;
  for (int i = 1; i < 15; ++i) at[i + 1] = (uint16_t)(at[i] + t.count[i]);
  for (int i = 0; i < n; ++i) if (len[i]) t.sym[at[len[i]]++] = (uint16_t)i;
}
int decode(Bits& s, const Tree& t) {
  int code = 0, first = 0, index = 0;
  for (int l = 1; l < 16; ++l) {
    code |= (int)s.get(1);
    if (s.bad) return -1;
    const int c = t.count[l];
    if (code - c < first) return t.sym[index + code - first];
    index += c, first = (first + c) << 1, code <<= 1;
  }
  return -1;
}
bool inflate(const uint8_t* in, uint32_t n, uint8_t* out, uint32_t size) {
  static const uint16_t LB[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, DB[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t LX[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0}, DX[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  Bits s{in, in + n};
  uint32_t o = 0;
  Tree lit, dst;
  uint8_t len[320];
  for (bool last = false; !last && !s.bad;) {
    last = s.get(1);
    const uint32_t kind = s.get(2);
    if (kind == 0) {
      s.b = 0, s.n = 0;
      if (s.e - s.p < 4) return false;
      const uint32_t k = s.p[0] | (uint32_t)s.p[1] << 8;
      s.p += 4;
      if ((uint32_t)(s.e - s.p) < k || o + k > size) return false;
      memcpy(out + o, s.p, k), o += k, s.p += k;
      continue;
    }
    if (kind == 3) return false;
    if (kind == 1) {
      for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      make(lit, len, 288);
      for (int i = 0; i < 30; ++i) len[i] = 5;
      make(dst, len, 30);
    } else {
      static const uint8_t ORD[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      const int nl = (int)s.get(5) + 257, nd = (int)s.get(5) + 1, nc = (int)s.get(4) + 4;
      if (nl > 286 || nd > 30) return false;
      memset(len, 0, 19);
      for (int i = 0; i < nc; ++i) len[ORD[i]] = (uint8_t)s.get(3);
      make(lit, len, 19);
      for (int i = 0; i < nl + nd;) {
        const int c = decode(s, lit);
        if (c < 0) return false;
        if (c < 16) { len[i++] = (uint8_t)c; continue; }
        if (c == 16 && !i) return false;
        const uint8_t v = c == 16 ? len[i - 1] : 0;
        int k = c == 16 ? 3 + (int)s.get(2) : c == 17 ? 3 + (int)s.get(3) : 11 + (int)s.get(7);
        if (i + k > nl + nd) return false;
        while (k--) len[i++] = v;
      }
      uint8_t d[30];
      memcpy(d, len + nl, (size_t)nd);
      make(lit, len, nl), make(dst, d, nd);
    }
    for (;;) {
      const int c = decode(s, lit);
      if (c < 0) return false;
      if (c < 256) { if (o >= size) return false; out[o++] = (uint8_t)c; continue; }
      if (c == 256) break;
      if (c > 285) return false;
      const uint32_t l = LB[c - 257] + s.get(LX[c - 257]);
      const int q = decode(s, dst);
      if (q < 0 || q > 29) return false;
      const uint32_t w = DB[q] + s.get(DX[q]);
      if (w > o || o + l > size) return false;
      for (uint32_t i = 0; i < l; ++i, ++o) out[o] = out[o - w];
    }
  }
  return !s.bad && o == size;
}
}  // namespace
uint8_t* loadFile(const char* path, uint32_t& size) {
  const int64_t n = host->size(false, path);
  if (n < 16 || n > (8 << 20)) return nullptr;
  uint8_t* b = (uint8_t*)host->big((size_t)n);
  if (!b) return nullptr;
  for (uint32_t o = 0; o < (uint32_t)n; o += 65536) {
    const uint32_t k = (uint32_t)n - o < 65536 ? (uint32_t)n - o : 65536;
    if (!host->read(false, path, o, b + o, k)) return host->drop(b), nullptr;
  }
  uint32_t h[3];  // magia, tamano original, crc del original
  memcpy(h, b, sizeof h);
  if (h[0] != 0x315A524E) return size = (uint32_t)n, b;
  uint8_t* o = h[1] < (12u << 20) ? (uint8_t*)host->big(h[1]) : nullptr;
  const bool ok = o && inflate(b + 12, (uint32_t)n - 12, o, h[1]) && crc32(o, h[1]) == h[2];
  host->drop(b);
  if (!ok) { if (o) host->drop(o); return nullptr; }
  return size = h[1], o;
}
}  // namespace nr
