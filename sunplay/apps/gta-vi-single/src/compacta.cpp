#include "compacta.h"
#include "gp4/cuadra.h"
#include <cstring>
#include <new>
#include "game/platform.h"
namespace vi {
bool CarCodec::begin(const uint8_t (*lens)[256]) {
  if (!table_ && !(table_ = (uint16_t(*)[1 << kCarMaxBits])bigAlloc(sizeof(uint16_t) * CS_COUNT << kCarMaxBits))) return false;
  for (int s = 0; s < CS_COUNT; ++s) {           // codigo canonico, con los bits del reves: el primero que se lee es el de menos peso
    uint32_t code = 0;
    memset(table_[s], 0, sizeof table_[s]);
    for (int l = 1; l <= kCarMaxBits; ++l, code <<= 1)
      for (int k = 0; k < 256; ++k) {
        if (lens[s][k] != l) continue;
        if (code >> l) return false;
        uint32_t r = 0;
        for (int b = 0; b < l; ++b) r |= (code >> b & 1) << (l - 1 - b);
        for (; r < 1u << kCarMaxBits; r += 1u << l) table_[s][r] = (uint16_t)(k << 4 | l);
        ++code;
      }
  }
  return true;
}
namespace {
struct Bits {
  const uint8_t *p, *end;
  uint32_t acc = 0;
  int have = 0;
  bool bad = false;
  void fill() { while (have <= 24) acc |= (uint32_t)(p < end ? *p : 0) << have, ++p, have += 8; }
  uint32_t raw(int n) { fill(); const uint32_t v = acc & ((1u << n) - 1); acc >>= n, have -= n; return v; }
  int sym(const uint16_t* t) {
    fill();
    const uint16_t e = t[acc & ((1u << kCarMaxBits) - 1)];
    if (!e) return bad = true, 0;
    acc >>= e & 15, have -= e & 15;
    return e >> 4;
  }
  int32_t value(const uint16_t* t, Recent& r) {
    const int k = sym(t);
    if (k == kNew) { const int32_t v = (int32_t)raw(14) - 8192; return r.add(v), v; }
    if (k >= r.n) return bad = true, 0;
    if (k) r.front(k);
    return r.v[0];
  }
};
}  // namespace
bool CarCodec::decode(const uint8_t* in, uint32_t n, uint8_t* out, uint32_t cap, uint32_t ntex, uint32_t npal) const {
  Bits b{in, in + n};
  auto byte = [&] { return (uint32_t)b.sym(table_[CS_HEAD]); };
  auto word = [&] { const uint32_t lo = byte(); return lo | byte() << 8; };
  auto len = [&] { return (float)(int16_t)word() * kCarUnit; };
  auto* P = new (out) CarPiece;
  uint32_t at = (sizeof(CarPiece) + 7) & ~7u;
  for (Mesh& m : P->mesh) {
    const uint32_t nv = word(), nt = word(), nc = byte();
    m = Mesh{};
    if (b.bad) return false;
    if (!nc) continue;
    const uint32_t oV = at, oC = oV + nv * (uint32_t)sizeof(PVtx), oI = oC + nc * (uint32_t)sizeof(Cluster);
    at = (oI + nt * 3 + 7) & ~7u;
    if (at > cap) return false;
    m.scale = kCarUnit;
    m.bound.c.x = len(), m.bound.c.y = len(), m.bound.c.z = len(), m.bound.r = len();
    auto* V = (PVtx*)(out + oV);
    auto* C = (Cluster*)(out + oC);
    uint8_t* I = out + oI;
    m.v = V, m.cl = C, m.idx = I, m.nv = nv, m.nidx = nt * 3, m.ncl = nc;
    Recent X, Y, Z, N, U;
    uint32_t v = 0, i = 0, bone = 0;
    int ao = 31;
    for (uint32_t c = 0; c < nc; ++c) {
      Cluster& k = C[c];
      memset((void*)&k, 0, sizeof k);
      k.flags = (uint8_t)byte(), k.alpha = (uint8_t)byte(), k.tex = (int16_t)word(), k.pal = (uint16_t)word(), k.nv = (uint16_t)byte(), k.nt = (uint16_t)byte();
      k.cx = len(), k.cy = len(), k.cz = len(), k.r = len();
      k.ax = (int8_t)byte(), k.ay = (int8_t)byte(), k.az = (int8_t)byte(), k.coneSin = (uint8_t)byte();
      k.vofs = v, k.iofs = i;
      if (b.bad || !k.nv || v + k.nv > nv || i + k.nt * 3u > nt * 3 || k.pal >= npal || (k.tex >= 0 && (uint32_t)k.tex >= ntex)) return false;
      const bool uv = k.tex >= 0 && !(k.flags & CF_MATCAP);
      uint32_t seen = 0;
      for (uint32_t e = i + k.nt * 3u; i < e; ++i) {
        const uint32_t back = (uint32_t)b.sym(table_[CS_IDX]);
        if (back) {
          if (back > seen) return false;
          I[i] = (uint8_t)(seen - back);
          continue;
        }
        if (seen >= k.nv) return false;
        I[i] = (uint8_t)seen++;
        PVtx& q = V[v];
        memset(&q, 0, sizeof q);
        if (const uint32_t mir = (uint32_t)b.sym(table_[CS_MIRROR])) {
          if (mir > v) return false;
          const PVtx& o = V[v - mir];
          q.x = (int16_t)-o.x, q.y = o.y, q.z = o.z, q.nx = (int8_t)-o.nx, q.ny = o.ny, q.nz = o.nz, q.ao = o.ao;
        } else {
          q.x = (int16_t)b.value(table_[CS_X], X), q.y = (int16_t)b.value(table_[CS_Y], Y), q.z = (int16_t)b.value(table_[CS_Z], Z);
          const int s = b.sym(table_[CS_NORMAL]);
          if (s == kNew) { const int p0 = b.sym(table_[CS_NA]), p1 = b.sym(table_[CS_NB]); N.add(p0 << 8 | p1); }
          else if (s >= N.n) return false;
          else if (s) N.front(s);
          int8_t o[3];
          octNormal((N.v[0] >> 8) - kOct, (N.v[0] & 255) - kOct, o);
          q.nx = o[0], q.ny = o[1], q.nz = o[2];
          ao = (ao + b.sym(table_[CS_AO])) & 31;
          q.ao = (uint8_t)(ao * 255 / 31);
        }
        bone ^= (uint32_t)b.sym(table_[CS_BONE]);
        q.bones = (uint8_t)(bone << 4), q.weight = 255;
        if (uv) q.u = (int16_t)(b.value(table_[CS_UV], U) * 16), q.v = (int16_t)(b.value(table_[CS_UV], U) * 16);
        ++v;
      }
      if (seen != k.nv || b.bad) return false;
      cuadra(k, V + k.vofs, I + k.iofs, kCarUnit, 1);   // ya vienen seguidas: solo hay que contarlas
    }
    if (v != nv || i != nt * 3) return false;
  }
  return b.p - (b.have >> 3) <= b.end;
}
}  // namespace vi
