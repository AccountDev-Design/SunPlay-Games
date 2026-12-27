// Etapa de relleno: franjas, triangulos, cielo y niebla. Aqui se va casi todo el
// tiempo de un frame, asi que el bucle por pixel es entero y sin multiplicaciones.
//
// Memoria de trabajo: cada fila guarda primero el color y a continuacion la
// profundidad (kPitch pixeles cada uno). Asi un solo puntero sirve para los dos y
// la fila cabe junta en la cache.
#include <algorithm>
#include "gfx_internal.h"
#include "gp4/gfx.h"
namespace gp4 {
namespace {
enum { TX_FLAT = 0, TX_AFFINE = 1, TX_PERSP = 2 };
enum { OP_SOLID = 0, OP_HOLES = 1, OP_BLEND = 2, OP_SHADOW = 3, OP_LIGHT = 4 };
constexpr int P = Gfx::kPitch, ROW = 2 * P;

struct Target {
  uint16_t* work;
  int w;
  float zScale;
  const uint16_t* lut;
  const uint8_t* texels;
  const Tex8* tex;
  uint32_t alpha;
  const uint16_t* skyFlat;
  int skyStride;  // color del cielo por fila (cristal contra el cielo)
#ifdef GP4_LUZ
  const Gfx::TorchView* torch;
#endif
};

inline uint32_t spread(uint32_t c) { return (c | c << 16) & 0x07E0F81Fu; }
inline uint16_t packed(uint32_t s) {
  s &= 0x07E0F81Fu;
  return (uint16_t)(s | s >> 16);
}

struct TexView {
  const uint8_t* t;
  uint32_t um, vm;
  int sh;
};
inline uint32_t texel(const TexView& v, uint32_t uv) { return v.t[((uv >> v.sh) & v.vm) | ((uv >> 8) & v.um)]; }
inline uint16_t shade(const uint8_t* lut, uint32_t row, uint32_t tx) { return *(const uint16_t*)(lut + (row | tx)); }

// Un tramo horizontal de pixeles. uv = V(8.8) en los 16 bits altos, U(8.8) en los bajos.
template <bool TEX, int OP>
GP4_INLINE void span(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t l, uint32_t dl, uint32_t uv, uint32_t duv,
                     const TexView& tv, const uint8_t* lut, uint32_t alpha, uint32_t sky) {
  uint16_t* const e = c + n;
  if (OP == OP_SOLID || OP == OP_HOLES) {
    // Dos bucles encadenados: uno salta pixeles tapados (6 instrucciones) y otro
    // dibuja mientras siga visible. La oclusion viene a rachas, asi que casi no
    // hay cambios de uno a otro.
    const uint16_t* const c0 = c;
    uint32_t zi = z >> 16;
    const bool constant = !(((l + dl * (uint32_t)(n - 1)) ^ l) >> 19);  // el tramo cae en un solo nivel de luz
    const uint8_t* const row = lut + ((l >> 12) & 0xF80);
    const uint32_t flat = TEX ? 0 : *(const uint16_t*)row;
    for (;;) {
      while (zi <= c[P]) {
        z += dz;
        if (++c == e) return;
        zi = z >> 16;
      }
      const int k = (int)(c - c0);
      uint32_t t = TEX ? uv + duv * (uint32_t)k : 0;
      if (constant) {
        do {
          if (TEX) {
            const uint32_t x = texel(tv, t);
            if (OP == OP_SOLID || x != kHole) {
              c[P] = (uint16_t)zi;
              c[0] = *(const uint16_t*)(row + x);
            }
            t += duv;
          } else {
            c[P] = (uint16_t)zi;
            c[0] = (uint16_t)flat;
          }
          z += dz;
          if (++c == e) return;
          zi = z >> 16;
        } while (zi > c[P]);
      } else {
        uint32_t li = l + dl * (uint32_t)k;
        do {
          const uint32_t x = TEX ? texel(tv, t) : 0;
          if (OP == OP_SOLID || x != kHole) {
            c[P] = (uint16_t)zi;
            c[0] = shade(lut, (li >> 12) & 0xF80, x);
          }
          if (TEX) t += duv;
          li += dl;
          z += dz;
          if (++c == e) return;
          zi = z >> 16;
        } while (zi > c[P]);
      }
    }
  } else if (OP == OP_SHADOW) {
    do {
      const uint32_t zi = z >> 16, zd = c[P];
      if (zd && zi + (zi >> 7) + 1 > zd) c[0] = packed((spread(c[0]) * (32 - (l >> 19))) >> 5);
      ++c;
      z += dz;
      l += dl;
    } while (c != e);
  } else if (OP == OP_LIGHT) {
    // Suma con saturacion por canal, sin saltos: los bits de acarreo forman la mascara.
    do {
      const uint32_t zi = z >> 16, zd = c[P];
      const uint32_t x = TEX ? texel(tv, uv) : 0;
      if (zi + (zi >> 7) + 1 > zd && x != kHole) {
        uint32_t dst = c[0];
        if (!zd) {
          dst = sky;
          c[P] = (uint16_t)zi;
        }
        const uint32_t s = spread(dst) + spread(shade(lut, (l >> 12) & 0xF80, x)), ov = s & 0x08010020u;
        c[0] = packed(s | (ov - ((ov >> 5) & 0x00400801u) - ((ov >> 6) & 0x00200000u)));
      }
      ++c;
      z += dz;
      l += dl;
      if (TEX) uv += duv;
    } while (c != e);
  } else {
    do {
      const uint32_t zi = z >> 16, zd = c[P];
      if (zi > zd) {
        const uint32_t s = shade(lut, (l >> 12) & 0xF80, TEX ? texel(tv, uv) : 0);
        uint32_t dst = c[0];
        if (!zd) {
          dst = sky;
          c[P] = (uint16_t)zi;
        }  // detras solo hay cielo: el cristal pasa a ser la superficie
        c[0] = packed((spread(s) * alpha + spread(dst) * (32 - alpha)) >> 5);
      }
      ++c;
      z += dz;
      l += dl;
      if (TEX) uv += duv;
    } while (c != e);
  }
}

inline int32_t fix16(float v) { return roundI(v * 65536.f); }
#ifdef GP4_LUZ
// Luz de la linterna en un punto de la pantalla a profundidad z (16.16), en la escala de `l` (16.16)
struct TorchRow { float a, b, c; };
GP4_INLINE float torchAt(const Gfx::TorchView& t, const TorchRow& r, float x, uint32_t z) {
  const float w = t.zs / (float)z, c = w * (r.c + t.c[1] * x) - t.c3;
  if (c < .15f) return 0;
  const float q = t.inv / c, u = (w * (r.a + t.a[1] * x) - t.a3) * q, v = (w * (r.b + t.b[1] * x) - t.b3) * q, k = 1 - u * u - v * v;
  const float d = c * t.attK;
  if (k <= 0 || d >= 128) return 0;
  float i = t.att[(int)d] * k * (.30f + .70f * k);
  if (t.shadow) {
    const int s = t.shadow[(int)((v + 1) * (Gfx::kShadowMap * .5f)) * Gfx::kShadowMap + (int)((u + 1) * (Gfx::kShadowMap * .5f))];
    if ((int)(c * 256) > s + 90) i *= .10f;
  }
  return i;
}
#endif


#ifdef GP4_LUZ
template <int TX, int OP, bool TORCH = false>
GP4_INLINE void fillBody(const STri& t, const Target& T, int yTop, int yBot) {
#else
template <int TX, int OP>
GP4_HOT void fill(const STri& t, const Target& T, int yTop, int yBot) {
#endif
  const int X0 = t.x[0], Y0 = t.y[0], Y1 = t.y[1], Y2 = t.y[2];
  const int yFirst = (Y0 + 7) >> 4;
  int y = yFirst < yTop ? yTop : yFirst, yEnd = (Y2 + 7) >> 4;
  if (yEnd > yBot) yEnd = yBot;
  if (y >= yEnd) return;
  const int dx1 = t.x[1] - X0, dy1 = Y1 - Y0, dx2 = t.x[2] - X0, dy2 = Y2 - Y0;
  const int area = dx1 * dy2 - dx2 * dy1;

  // Gradientes por pixel. Los triangulos casi sin area, o tan finos que el gradiente
  // se dispara, usan valores constantes: evita puntos sueltos parpadeando.
  const float zs = T.zScale, z0 = t.iw[0] * zs, z1 = t.iw[1] * zs, z2 = t.iw[2] * zs;
  float ia = 16.f / (float)area, zx, zy;
  const float fdy1 = (float)dy1, fdy2 = (float)dy2, fdx1 = (float)dx1, fdx2 = (float)dx2;
  const int xr = X0 >> 4;
  float rx = (float)(xr * 16 + 8 - X0) * (1 / 16.f), ry = (float)(yFirst * 16 + 8 - Y0) * (1 / 16.f);
  {
    const float d1 = z1 - z0, d2 = z2 - z0;
    zx = (d1 * fdy2 - d2 * fdy1) * ia;
    zy = (d2 * fdx1 - d1 * fdx2) * ia;
  }
  if ((area < 256 && area > -256) || absF(zx) > 8000.f || absF(zy) > 8000.f) {
    ia = zx = zy = 0;
  }
  const float k1 = fdy2 * ia, k2 = fdy1 * ia, k3 = fdx1 * ia, k4 = fdx2 * ia;
  const uint32_t dzx = (uint32_t)fix16(zx), dzy = (uint32_t)fix16(zy);
  const int skip = y - yFirst;
  uint32_t z = ((uint32_t)roundI((z0 + zx * rx + zy * ry) * 16384.f) << 2) + dzy * (uint32_t)skip;
  const float l0 = t.l[0], ld1 = (float)(t.l[1] - t.l[0]), ld2 = (float)(t.l[2] - t.l[0]), lx = ld1 * k1 - ld2 * k2,
              ly = ld2 * k3 - ld1 * k4;
  const uint32_t dlx = (uint32_t)fix16(lx), dly = (uint32_t)fix16(ly);
  uint32_t l = (uint32_t)fix16(l0 + lx * rx + ly * ry) + dly * (uint32_t)skip;

#ifdef GP4_LUZ
  const float g0 = t.f[0] * (1 / 255.f), gd1 = (float)(t.f[1] - t.f[0]) * (1 / 255.f), gd2 = (float)(t.f[2] - t.f[0]) * (1 / 255.f), gx = gd1 * k1 - gd2 * k2, gy = gd2 * k3 - gd1 * k4,
              gr = g0 + gx * rx + gy * ry;
#endif
  TexView tv{nullptr, 0, 0, 0};
  uint32_t uv = 0, duvx = 0, duvy = 0;
  float ur = 0, vr = 0, ux = 0, uy = 0, vx = 0, vy = 0, zr = 0, zmin = 0, fr = (float)skip;
  if (TX != TX_FLAT) {
    const int lv = t.info & 7;
    int wl = T.tex->wlog - lv, hl = T.tex->hlog - lv;
    if (wl < 0) wl = 0;
    if (hl < 0) hl = 0;
    tv.t = T.texels + T.tex->ofs[lv];
    tv.sh = 24 - wl;
    tv.um = (1u << wl) - 1;
    tv.vm = ((1u << hl) - 1) << wl;
    const float ku = (float)(1 << wl) * .25f, kv = (float)(1 << hl) * .25f;  // UV/1024 -> texel 8.8
    float u0 = t.uv[0][0] * ku, u1 = t.uv[1][0] * ku, u2 = t.uv[2][0] * ku, v0 = t.uv[0][1] * kv,
          v1 = t.uv[1][1] * kv, v2 = t.uv[2][1] * kv;
    if (TX == TX_PERSP) {
      u0 *= z0;
      u1 *= z1;
      u2 *= z2;
      v0 *= z0;
      v1 *= z1;
      v2 *= z2;
    }
    u1 -= u0;
    u2 -= u0;
    v1 -= v0;
    v2 -= v0;
    ux = u1 * k1 - u2 * k2;
    uy = u2 * k3 - u1 * k4;
    vx = v1 * k1 - v2 * k2;
    vy = v2 * k3 - v1 * k4;
    ur = u0 + ux * rx + uy * ry;
    vr = v0 + vx * rx + vy * ry;
    if (TX == TX_AFFINE) {
      duvx = ((uint32_t)roundI(vx) << 16) + (uint32_t)roundI(ux);
      duvy = ((uint32_t)roundI(vy) << 16) + (uint32_t)roundI(uy);
      uv = ((uint32_t)roundI(vr) << 16) + (uint32_t)roundI(ur) + duvy * (uint32_t)skip;
    } else {
      zr = z0 + zx * rx + zy * ry;
      zmin = minF(z0, minF(z1, z2));
    }
  }

  // Bordes en 16.16, ya desplazados para que (x >> 16) sea el primer pixel cubierto.
  // El lado largo (0-2) queda a la izquierda si el vertice 1 esta a la derecha.
  // Cada borde se evalua en SU primera fila y avanza en enteros: el resultado no
  // depende de en que franja empiece el dibujo, y los vecinos encajan sin huecos.
  constexpr uint32_t BIAS = 65535 - 32768;
  auto edge = [](int ex, int ey, int row0, float s) {
    return (uint32_t)roundI(((float)ex + (float)(row0 * 16 + 8 - ey) * s) * 4096.f) + BIAS;
  };
  const float sl = fdx2 / fdy2;
  const uint32_t sxl = (uint32_t)fix16(sl);
  uint32_t xl = edge(X0, Y0, yFirst, sl) + sxl * (uint32_t)skip;
  uint32_t xs, sxs;
  int ySplit = (Y1 + 7) >> 4;
  if (y < ySplit) {
    const float s = fdx1 / fdy1;
    sxs = (uint32_t)fix16(s);
    xs = edge(X0, Y0, yFirst, s) + sxs * (uint32_t)skip;
  } else {
    const float s = (fdx2 - fdx1) / (fdy2 - fdy1);
    sxs = (uint32_t)fix16(s);
    xs = edge(t.x[1], Y1, ySplit, s) + sxs * (uint32_t)(y - ySplit);
  }
  const bool longLeft = area > 0;
  const int W1 = T.w;
  const uint8_t* const lut = (const uint8_t*)T.lut;
  const uint32_t alpha = T.alpha;
  uint16_t* row = T.work + y * ROW;
  for (;;) {
    int x0 = (int32_t)(longLeft ? xl : xs) >> 16, x1 = (int32_t)(longLeft ? xs : xl) >> 16;
    if (x0 < 0) x0 = 0;
    if (x1 > W1) x1 = W1;
    int n = x1 - x0;
    if (n > 0) {
      const int dx = x0 - xr;
      const uint32_t zi = z + dzx * (uint32_t)dx;
      const uint32_t li = l + dlx * (uint32_t)dx;
      const uint32_t sky = OP == OP_BLEND || OP == OP_LIGHT ? T.skyFlat[y * T.skyStride] : 0;
#ifdef GP4_LUZ
      if (TORCH) {  // tramos alineados de 8 pixeles (o 16, si hace falta tiempo): la luz se calcula en los extremos
        const Gfx::TorchView& tt = *T.torch;
        const float fy = (float)y;
        const TorchRow tr{tt.a[0] + tt.a[2] * fy, tt.b[0] + tt.b[2] * fy, tt.c[0] + tt.c[2] * fy};
        uint16_t* c = row + x0;
        uint32_t zz = zi;
        int x = x0, i0 = 0;
        const int S = tt.step, sh = S == 16 ? 4 : 3;
        uint32_t la = 0;
        float u = 0, v = 0;
        bool fresh = true;  // hay que calcular el extremo izquierdo
        auto level = [&](uint32_t base, float add) { const float s = (float)base + add; return (uint32_t)(int32_t)(s > 16515072.f ? 16515072.f : s); };
        auto facing = [](float k) { return k < 0 ? 0.f : k > 1 ? 1.f : k; };
        const float g0y = gr + gx * (float)dx + gy * (float)(y - yFirst), fx = (float)dx, z0y = zr + zx * fx + zy * fr, u0y = ur + ux * fx + uy * fr, v0y = vr + vx * fx + vy * fr;
        for (;;) {
          // Lo tapado se salta antes de calcular ninguna luz
          if ((zz >> 16) <= c[P]) {
            const uint16_t* const c0 = c;
            const uint16_t* const e = c + n;
            do { zz += dzx; if (++c == e) break; } while ((zz >> 16) <= c[P]);
            const int k = (int)(c - c0);
            if (!(n -= k)) break;
            x += k, i0 += k, fresh = true;
          }
          if (fresh) {
            const float fi = (float)i0;
            fresh = false, la = level(li + dlx * (uint32_t)i0, facing(g0y + gx * fi) * torchAt(tt, tr, (float)x, zz));
            if (TX == TX_PERSP) { const float iz = 1.f / maxF(z0y + zx * fi, zmin); u = (u0y + ux * fi) * iz, v = (v0y + vx * fi) * iz; }
          }
          int seg = S - (x & (S - 1));
          if (seg > n) seg = n;
          const int i1 = i0 + seg;
          const float f1 = (float)i1;
          const uint32_t zn = zz + dzx * (uint32_t)seg;
          const uint32_t lb = level(li + dlx * (uint32_t)i1, facing(g0y + gx * f1) * torchAt(tt, tr, (float)(x + seg), zn < 65536 ? 65536 : zn));
          const uint32_t dl = seg == S ? (uint32_t)((int32_t)(lb - la) >> sh) : (uint32_t)((int32_t)(lb - la) / seg);
          if (TX == TX_PERSP) {
            const float iz = 1.f / maxF(z0y + zx * f1, zmin), ue = (u0y + ux * f1) * iz, ve = (v0y + vx * f1) * iz, is = seg == 8 ? .125f : seg == 16 ? .0625f : 1.f / (float)seg;
            span<true, OP>(c, seg, zz, dzx, la, dl, ((uint32_t)roundI(v) << 16) + (uint32_t)roundI(u), ((uint32_t)roundI((ve - v) * is) << 16) + (uint32_t)roundI((ue - u) * is), tv, lut, alpha, 0);
            u = ue, v = ve;
          } else {
            span<TX != TX_FLAT, OP>(c, seg, zz, dzx, la, dl, uv + duvx * (uint32_t)(dx + i0), duvx, tv, lut, alpha, 0);
          }
          if (!(n -= seg)) break;
          c += seg, x += seg, i0 = i1, zz = zn, la = lb;
        }
      } else
#endif
      if (TX == TX_FLAT)
        span<false, OP>(row + x0, n, zi, dzx, li, dlx, 0, 0, tv, lut, alpha, sky);
      else if (TX == TX_AFFINE)
        span<true, OP>(row + x0, n, zi, dzx, li, dlx, uv + duvx * (uint32_t)dx, duvx, tv, lut, alpha, sky);
      else {  // perspectiva exacta cada 16 pixeles
        uint16_t* c = row + x0;
        uint32_t zz = zi;
        uint32_t ll = li;
        const float fx = (float)dx;
        float fz = maxF(zr + zx * fx + zy * fr, zmin), fu = ur + ux * fx + uy * fr, fv = vr + vx * fx + vy * fr,
              iz = 1.f / fz, u = fu * iz, v = fv * iz;
        do {
          const int seg = n > 16 ? 16 : n;
          const float fs = (float)seg;
          fz = maxF(fz + zx * fs, zmin);
          fu += ux * fs;
          fv += vx * fs;
          iz = 1.f / fz;
          const float ue = fu * iz, ve = fv * iz, is = seg == 16 ? 1 / 16.f : 1.f / fs;
          span<true, OP>(c, seg, zz, dzx, ll, dlx, ((uint32_t)roundI(v) << 16) + (uint32_t)roundI(u),
                         ((uint32_t)roundI((ve - v) * is) << 16) + (uint32_t)roundI((ue - u) * is), tv, lut, alpha,
                         sky);
          u = ue;
          v = ve;
          c += seg;
          n -= seg;
          zz += dzx * (uint32_t)seg;
          ll += dlx * (uint32_t)seg;
        } while (n > 0);
      }
    }
    if (++y >= yEnd) break;
    row += ROW;
    z += dzy;
    l += dly;
    xl += sxl;
    if (TX == TX_AFFINE) uv += duvy;
    if (TX == TX_PERSP) fr += 1.f;
    if (y == ySplit) {
      const float s = (fdx2 - fdx1) / (fdy2 - fdy1);
      sxs = (uint32_t)fix16(s);
      xs = edge(t.x[1], Y1, y, s);
    } else
      xs += sxs;
  }
}

typedef void (*FillFn)(const STri&, const Target&, int, int);
#ifdef GP4_LUZ
// Lo que llena la pantalla va en memoria interna; lo demas se ejecuta desde la PSRAM a traves de la cache
template <int TX, int OP, bool TORCH = false>
GP4_HOT void fill(const STri& t, const Target& T, int yTop, int yBot) { fillBody<TX, OP, TORCH>(t, T, yTop, yBot); }
template <int TX, int OP, bool TORCH = false>
void rare(const STri& t, const Target& T, int yTop, int yBot) { fillBody<TX, OP, TORCH>(t, T, yTop, yBot); }
const FillFn kFill[5][3] = {{fill<TX_FLAT, OP_SOLID>, fill<TX_AFFINE, OP_SOLID>, fill<TX_PERSP, OP_SOLID>},
                            {fill<TX_FLAT, OP_SOLID>, fill<TX_AFFINE, OP_HOLES>, fill<TX_PERSP, OP_HOLES>},
                            {rare<TX_FLAT, OP_BLEND>, rare<TX_AFFINE, OP_BLEND>, rare<TX_PERSP, OP_BLEND>},
                            {rare<TX_FLAT, OP_SHADOW>, rare<TX_FLAT, OP_SHADOW>, rare<TX_FLAT, OP_SHADOW>},
                            {rare<TX_FLAT, OP_LIGHT>, rare<TX_AFFINE, OP_LIGHT>, rare<TX_PERSP, OP_LIGHT>}};
const FillFn kTorch[2][3] = {{rare<TX_FLAT, OP_SOLID, true>, fill<TX_AFFINE, OP_SOLID, true>, fill<TX_PERSP, OP_SOLID, true>},
                             {rare<TX_FLAT, OP_SOLID, true>, rare<TX_AFFINE, OP_HOLES, true>, rare<TX_PERSP, OP_HOLES, true>}};
#else
const FillFn kFill[5][3] = {{fill<TX_FLAT, OP_SOLID>, fill<TX_AFFINE, OP_SOLID>, fill<TX_PERSP, OP_SOLID>},
                            {fill<TX_FLAT, OP_SOLID>, fill<TX_AFFINE, OP_HOLES>, fill<TX_PERSP, OP_HOLES>},
                            {fill<TX_FLAT, OP_BLEND>, fill<TX_AFFINE, OP_BLEND>, fill<TX_PERSP, OP_BLEND>},
                            {fill<TX_FLAT, OP_SHADOW>, fill<TX_FLAT, OP_SHADOW>, fill<TX_FLAT, OP_SHADOW>},
                            {fill<TX_FLAT, OP_LIGHT>, fill<TX_AFFINE, OP_LIGHT>, fill<TX_PERSP, OP_LIGHT>}};
#endif
}  // namespace

#ifdef GP4_NEON
namespace {
// Halos, fogonazos y humo son imagenes de frente: misma profundidad, misma luz y la textura avanza solo en horizontal.
// Lo que no cambia se saca del bucle, no se lee la textura de lo tapado y no hay que recorrer los bordes de dos triangulos.
template <int OP>
GP4_HOT void imageRows(uint16_t* row, int x0, int x1, int n, uint32_t zi, uint32_t u0, uint32_t du, uint32_t v, uint32_t dv, const uint8_t* texels,
                       int wl, uint32_t um, uint32_t vm, const uint8_t* lut, uint32_t alpha, const uint16_t* sky, int skyStride, const uint8_t* trim, int cells) {
  const uint32_t zt = OP == OP_LIGHT ? zi + (zi >> 7) + 1 : zi, cell = (u0 >> 8 & um) & ~(((um + 1) / (uint32_t)cells) - 1);   // primera columna de la celda
  const float inv = du ? 1.f / (float)(int32_t)du : 0;
  uint32_t last = ~0u;
  int xa = x0, xb = x1;
  for (; n > 0; --n, row += ROW, v += dv, sky += skyStride) {
    const uint32_t line = v >> 8 & vm;
    if (trim && line != last) {  // solo lo que tiene algo pintado en esta fila
      last = line;
      const uint8_t* q = trim + line * (uint32_t)cells * 2;   // `trim` ya apunta a la celda
      const float base = (float)(int32_t)u0;
      xa = x0 + (int)(((float)((cell + q[0]) << 8) - base) * inv), xb = x0 + (int)(((float)((cell + q[1]) << 8) - base) * inv) + 1;
      if (xa < x0) xa = x0;
      if (xb > x1) xb = x1;
      if (q[0] >= q[1]) xb = xa;
    }
    if (xa >= xb) continue;
    const uint8_t* const t = texels + (line << wl);
    uint32_t u = u0 + du * (uint32_t)(xa - x0);
    for (uint16_t *c = row + xa, *const e = row + xb; c != e; ++c, u += du) {
      const uint32_t zd = c[P];
      if (zt <= zd) continue;
      const uint32_t x = t[u >> 8 & um];
      if (x == kHole) continue;
      const uint32_t s = *(const uint16_t*)(lut + x);
#ifdef GP4_LUZ
      if (OP == OP_BLEND) {  // sombra blanda: el brillo de la imagen dice cuanto tapa; no aporta color
        const uint32_t dst = zd ? c[0] : *sky;
        if (!zd) c[P] = (uint16_t)zi;
        const uint32_t k = s >> 6 & 31;
        c[0] = packed((spread(dst) * (32 - k) + 2 * k) >> 5);  // hacia un azul casi negro: hacia el negro, el redondeo tira a verde
        continue;
      }
#endif
      if (OP == OP_HOLES) {
        c[P] = (uint16_t)zi, c[0] = (uint16_t)s;
        continue;
      }
      uint32_t dst = c[0];
      if (!zd) dst = *sky, c[P] = (uint16_t)zi;
      if (OP == OP_LIGHT) {
        const uint32_t q = spread(dst) + spread(s), ov = q & 0x08010020u;
        c[0] = packed(q | (ov - ((ov >> 5) & 0x00400801u) - ((ov >> 6) & 0x00200000u)));
      } else
        c[0] = packed((spread(s) * alpha + spread(dst) * (32 - alpha)) >> 5);
    }
  }
}
}  // namespace
#endif

GP4_HOT void Gfx::rasterRun(const Run& r, int y0, int y1) {
#ifdef GP4_NEON
  if (r.alpha & 0x80) {  // lote de imagenes: cada par de triangulos es un rectangulo
    for (const STri *t = r.tri, *e = t + r.n; t < e; t += 2) {
      const int X0 = t->x[0], X1 = t->x[2], Y0 = t->y[0], Y1 = t->y[2], top = (Y0 + 7) >> 4, xa = (X0 + 7) >> 4;
      const int a = top < y0 ? y0 : top, b = (Y1 + 7) >> 4, bot = b > y1 ? y1 : b, x0 = xa < 0 ? 0 : xa, xb = (X1 + 7) >> 4, x1 = xb > W_ ? W_ : xb;
      if (a >= bot || x0 >= x1) continue;
      const int lv = t->info & 7, wl = r.tex->wlog > lv ? r.tex->wlog - lv : 0, hl = r.tex->hlog > lv ? r.tex->hlog - lv : 0;
      const float ku = (float)(1 << wl) * .25f, kv = (float)(1 << hl) * .25f, du = (float)(t->uv[2][0] - t->uv[0][0]) * ku * 16 / (float)(X1 - X0), dv = (float)(t->uv[2][1] - t->uv[0][1]) * kv * 16 / (float)(Y1 - Y0);
      const uint32_t u = (uint32_t)roundI((float)t->uv[0][0] * ku + du * ((float)(x0 * 16 + 8 - X0) * (1 / 16.f))), v = (uint32_t)roundI((float)t->uv[0][1] * kv + dv * ((float)(top * 16 + 8 - Y0) * (1 / 16.f))) + (uint32_t)roundI(dv) * (uint32_t)(a - top);   // desde su primera fila: igual sea cual sea la franja
      const uint32_t zi = (uint32_t)roundI(t->iw[0] * zScale_ * 16384.f) >> 14;
      const uint8_t* lut = (const uint8_t*)r.lut + (((uint32_t)t->l[0] << 4) & 0xF80);
      const auto rows = (r.flags & CF_LIGHT) == CF_LIGHT ? imageRows<OP_LIGHT> : r.flags & CF_BLEND ? imageRows<OP_BLEND> : imageRows<OP_HOLES>;
      rows(buf_.work + a * ROW, x0, x1, bot - a, zi, u, (uint32_t)roundI(du), v, (uint32_t)roundI(dv), r.texels + r.tex->ofs[lv], wl, (1u << wl) - 1, (1u << hl) - 1, lut, r.alpha & 63, &skyRow_[a].flat, (int)(sizeof(SkyRow) / 2),
           r.tex == trimTex_ && lv < 5 && trimAt_[lv] >= 0 && (1 << wl) >= trimCells_ && du > 1 ? trim_ + trimAt_[lv] + ((u >> 8 & ((1u << wl) - 1)) / (uint32_t)((1 << wl) / trimCells_)) * 2 : nullptr, trimCells_);
    }
    return;
  }
#endif
  const Target T{
      buf_.work, W_, zScale_, r.lut, r.texels, r.tex, r.alpha, &skyRow_[0].flat, (int)(sizeof(SkyRow) / 2)
#ifdef GP4_LUZ
      , &tv_
#endif
  };
  const int op = (r.flags & CF_LIGHT) == CF_LIGHT ? OP_LIGHT
                 : r.flags & CF_SHADOW  ? OP_SHADOW
                 : r.flags & CF_BLEND ? OP_BLEND
                 : r.flags & CF_HOLES ? OP_HOLES
                                      : OP_SOLID;
#ifdef GP4_LUZ
  const FillFn* const F = r.torch && op <= OP_HOLES ? kTorch[op] : kFill[op];
  const FillFn flat = F[0], affine = F[1], persp = F[2];
#else
  const FillFn flat = kFill[op][0], affine = kFill[op][1], persp = kFill[op][2];
#endif
  const bool tex = r.tex != nullptr;
  const int lo = y0 * 16 + 8, hi = y1 * 16 - 8;  // centros de la primera y la ultima fila
  for (const STri *t = r.tri, *e = t + r.n; t != e; ++t) {
    if (t->y[2] <= lo || t->y[0] > hi) continue;
    (!tex ? flat : t->info & 8 ? persp : affine)(*t, T, y0, y1);
  }
}

GP4_HOT void Gfx::raster(int core) {
  for (;;) {
    if (taken_.fetch_add(1, std::memory_order_relaxed) >= strips_) return;
    const int s = core == 0 ? fromTop_.fetch_add(1, std::memory_order_relaxed)
                            : strips_ - 1 - fromBottom_.fetch_add(1, std::memory_order_relaxed);
#ifdef GP4_NEON
#ifdef GP4_LUZ
    int y0 = cut_[s], y1 = cut_[s + 1];
    if (y0 < top_) memset(buf_.color + y0 * W_, 0, (size_t)((top_ < y1 ? top_ : y1) - y0) * W_ * 2), y0 = top_;
    if (y1 > bottom_) { const int from = bottom_ > y0 ? bottom_ : y0; if (from < y1) memset(buf_.color + from * W_, 0, (size_t)(y1 - from) * W_ * 2); y1 = bottom_; }
    if (y0 >= y1) continue;
#else
    const int y0 = cut_[s], y1 = cut_[s + 1];
#endif
#else
    const int y0 = H_ * s / strips_, y1 = H_ * (s + 1) / strips_;
#endif
    auto pass = [&](const Run& r, int want) {
      if (r.n && r.y0 < y1 && r.y1 > y0 && (r.flags & (CF_BLEND | CF_SHADOW)) == want)
#ifdef GP4_NEON
        rasterRun(r, y0, r.y1 < y1 ? r.y1 : y1);
#else
        rasterRun(r, y0, y1);
#endif
    };
    for (int i = 0; i < nrun_; ++i) pass(run_[i], 0);
    for (int i = 0; i < nrun_; ++i) pass(run_[i], CF_SHADOW);      // sombras pegadas al suelo
    for (int i = nrun_ - 1; i >= 0; --i) pass(run_[i], CF_BLEND);  // cristales, de lejos a cerca
    for (int i = 0; i < nrun_; ++i) pass(run_[i], CF_LIGHT);       // charcos de luz y halos
    if (ndot_) skySprites(y0, y1);
    resolve(y0, y1);
  }
}

// Copia la franja a la imagen final: cielo donde no hay geometria, niebla donde
// esta lejos. A la vez deja la profundidad a cero para el frame siguiente.
GP4_HOT void Gfx::resolve(int y0, int y1) {
  const uint32_t fogMax = (uint32_t)fogMaxZ_;
  const int fs = fogShift_, w2 = W_ >> 1;
  const uint8_t* const ft = fogTab_;
  const uint32_t* const fm = fogMul_;
  for (int y = y0; y < y1; ++y) {
    const uint32_t* c = (const uint32_t*)(buf_.work + y * ROW);
    uint32_t* z = (uint32_t*)(buf_.work + y * ROW + P);
    uint32_t* o = (uint32_t*)(buf_.color + y * W_);
    const uint32_t* col = (const uint32_t*)skyCol_;
    const SkyRow& sr = skyRow_[y];
    const uint8_t *la = (const uint8_t*)sr.lut[0], *lb = (const uint8_t*)sr.lut[1], *st = sr.tex;
    auto fog = [&](uint32_t p, uint32_t zi) -> uint32_t {
      const uint32_t f = ft[zi >> fs];
      return packed((spread(p) * (32 - f) + fm[f]) >> 5);
    };
    for (uint32_t* const oe = o + w2; o != oe; ++o, ++c, ++z, ++col) {
      const uint32_t zz = *z;
      uint32_t p = *c;
      *z = 0;
      const uint32_t a = zz & 0xFFFF, b = zz >> 16;
      if (a >= fogMax && b >= fogMax) {
        *o = p;
        continue;
      }
      uint32_t lo = p & 0xFFFF, hi = p >> 16;
      if (!a)
        lo = *(const uint16_t*)(la + st[*col & 0xFFFF]);
      else if (a < fogMax)
        lo = fog(lo, a);
      if (!b)
        hi = *(const uint16_t*)(lb + st[*col >> 16]);
      else if (b < fogMax)
        hi = fog(hi, b);
      *o = lo | hi << 16;
    }
  }
}
}  // namespace gp4
