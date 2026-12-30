#pragma once
// Las caras de cuatro lados de un modelo: dos triangulos seguidos que son las dos mitades de lo mismo. Se buscan una sola vez, al cocinar los modelos o al
// levantar los edificios, y en cada grupo van delante, asi: a b c, a c d. Gfx las transforma, las descarta y las pinta de una vez.
// Cuantas hay, en los 8 bits altos de Cluster::flags2.
#include <cmath>
#include <cstring>
#include "gp4/mesh.h"
namespace gp4 {
inline int cuatros(const Cluster& c) { return c.flags2 >> 8; }
// t y q, los dos triangulos. En `sale`, los vertices a b c d; se conserva la diagonal
// `suave`: cuerpos y chapa, que son curvos. Ahi un doblez de milimetros no se nota. En lo demas, 0
inline bool mitades(const PVtx* v, const uint8_t* t, const uint8_t* q, float escala, float uv, int suave, uint8_t* sale) {
  int o = -1, d = -1;
  for (int i = 0; i < 3; ++i) {
    if (t[i] != q[0] && t[i] != q[1] && t[i] != q[2]) { if (o >= 0) return false; o = i; }
    if (q[i] != t[0] && q[i] != t[1] && q[i] != t[2]) { if (d >= 0) return false; d = i; }
  }
  if (o < 0 || d < 0) return false;
  const uint8_t O = t[o], A = t[(o + 1) % 3], B = t[(o + 2) % 3], D = q[d];
  if (q[(d + 1) % 3] != B || q[(d + 2) % 3] != A) return false;   // mira hacia el otro lado
  const PVtx &vo = v[O], &va = v[A], &vb = v[B], &vd = v[D];
  const float ax = (float)(va.x - vo.x), ay = (float)(va.y - vo.y), az = (float)(va.z - vo.z), bx = (float)(vb.x - vo.x), by = (float)(vb.y - vo.y), bz = (float)(vb.z - vo.z),
              dx = (float)(vd.x - vo.x), dy = (float)(vd.y - vo.y), dz = (float)(vd.z - vo.z);
  const float aa = ax * ax + ay * ay + az * az, ab = ax * bx + ay * by + az * bz, bb = bx * bx + by * by + bz * bz, da = dx * ax + dy * ay + dz * az, db = dx * bx + dy * by + dz * bz, det = aa * bb - ab * ab;
  if (!(det > aa * bb * 1e-5f)) return false;
  const float p = (da * bb - db * ab) / det, r = (db * aa - da * ab) / det, k = 1 - p - r;
  if (p < .03f || r < .03f || k > -.03f) return false;            // no es convexa
  const float ex = dx - ax * p - bx * r, ey = dy - ay * p - by * r, ez = dz - az * p - bz * r, lejos = ex * ex + ey * ey + ez * ez;
  const float cm = (uv > 99 ? .025f : suave ? .012f : .02f) / escala, uno = (uv > 99 ? .15f : suave ? .06f : .01f) * sqrtf(aa > bb ? aa : bb), tol = fmaxf(fminf(cm, uno), 1.5f), tn = suave ? (float)suave : 9.f;
  if (lejos > tol * tol) return false;                            // no es plana
  auto cambia = [&](int fo, int fa, int fb, int fd, float t) { return fabsf((float)fo * k + (float)fa * p + (float)fb * r - (float)fd) > t; };
  if (uv > 0 && (cambia(vo.u, va.u, vb.u, vd.u, uv) || cambia(vo.v, va.v, vb.v, vd.v, uv))) return false;
  if (cambia(vo.nx, va.nx, vb.nx, vd.nx, tn) || cambia(vo.ny, va.ny, vb.ny, vd.ny, tn) || cambia(vo.nz, va.nz, vb.nz, vd.nz, tn) || cambia(vo.ao, va.ao, vb.ao, vd.ao, tn)) return false;
  sale[0] = A, sale[1] = D, sale[2] = B, sale[3] = O;
  return true;
}
// Pone delante las del grupo. `v` e `id`, los suyos; `mira`: entre cuantos triangulos mas alla se busca la otra mitad
inline void cuadra(Cluster& c, const PVtx* v, uint8_t* id, float escala, int mira = 256, int tela = -1) {
  c.flags2 &= 255;
  if (c.flags & (CF_BLEND | CF_SHADOW | CF_HOLES) || c.nt < 2 || c.nt > 255) return;
  uint8_t caras[256 * 3], queda[256 * 3];
  bool usado[256] = {};
  int nq = 0, nr = 0;
  const bool fijo = !(c.flags & CF_SKINNED);
  const int suave = fijo ? 0 : c.flags & CF_MATCAP ? 22 : 45;   // cuanto puede cambiar la normal, de 127: en la chapa, el reflejo sale de ella
  const float uv = c.tex < 0 || c.flags & CF_MATCAP ? 0 : !fijo && c.tex == tela ? 170 : 10;   // y su sitio en la textura, de 1024: el tejido de la ropa casi no se ve
  auto une = [&](const uint8_t* s) {
    uint8_t* const o = caras + nq++ * 6;
    o[0] = s[0], o[1] = s[1], o[2] = s[2], o[3] = s[0], o[4] = s[2], o[5] = s[3];
  };
#ifdef GP4_COCINA
  // Con tiempo por delante: primero los que menos donde elegir tienen, y asi quedan menos sueltos
  static thread_local uint8_t con[256][3], n[256];
  (void)mira, memset(n, 0, sizeof n);
  uint8_t s[4];
  for (int i = 0; i < c.nt; ++i)
    for (int j = i + 1; j < c.nt; ++j)
      if (n[i] < 3 && n[j] < 3 && mitades(v, id + i * 3, id + j * 3, escala, uv, suave, s)) con[i][n[i]++] = (uint8_t)j, con[j][n[j]++] = (uint8_t)i;
  for (;;) {
    int m = -1, mn = 9, b = -1, bn = 9;
    auto libres = [&](int i) { int k = 0; for (int q = 0; q < n[i]; ++q) k += !usado[con[i][q]]; return k; };
    for (int i = 0; i < c.nt; ++i) if (!usado[i]) if (const int k = libres(i); k && k < mn) mn = k, m = i;
    if (m < 0) break;
    for (int q = 0; q < n[m]; ++q) if (!usado[con[m][q]]) if (const int k = libres(con[m][q]); k < bn) bn = k, b = con[m][q];
    usado[m] = usado[b] = true;
    mitades(v, id + (m < b ? m : b) * 3, id + (m < b ? b : m) * 3, escala, uv, suave, s), une(s);   // en el mismo orden en que se probaron
  }
  for (int i = 0; i < c.nt; ++i) if (!usado[i]) memcpy(queda + nr++ * 3, id + i * 3, 3);
#else
  for (int i = 0; i < c.nt; ++i) {
    if (usado[i]) continue;
    const uint8_t* const t = id + i * 3;
    bool junto = false;
    for (int j = i + 1; j < c.nt && j <= i + mira && !junto; ++j) {
      uint8_t s[4];
      if (usado[j] || !mitades(v, t, id + j * 3, escala, uv, suave, s)) continue;
      une(s), usado[j] = junto = true;
    }
    if (!junto) memcpy(queda + nr++ * 3, t, 3);
  }
#endif
  memcpy(id, caras, (size_t)nq * 6), memcpy(id + nq * 6, queda, (size_t)nr * 3);
  c.flags2 = (uint16_t)(c.flags2 | nq << 8);
}
}  // namespace gp4
