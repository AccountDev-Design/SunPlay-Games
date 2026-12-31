// Preparacion del frame, etapa de geometria, luz y atmosfera.
#include "gp4/gfx.h"
#ifdef GP4_VI
#include "gp4/cuadra.h"
#include "gp4/frio.h"
#endif
#include <algorithm>
#include <cstring>
#include "gfx_internal.h"
namespace gp4 {
#ifdef GP4_TILES
int gfxMipBias = 0;
#endif
namespace {

// Vertice ya proyectado (16 bytes).
struct TVert {
  int16_t x, y;  // 1/16 de pixel
  float iw;      // 1/w; <0 si esta detras del plano cercano
  int16_t u, v;
  uint8_t l, oc;  // luz y codigo de recorte
  uint16_t pad;
};
static_assert(sizeof(TVert) == 16, "TVert debe ocupar 16 bytes");

enum : uint8_t { OC_L = 1, OC_R = 2, OC_T = 4, OC_B = 8, OC_NEAR = 16, OC_GUARD = 32 };
constexpr int kGuard = 16300;          // +-1018 px: el area cabe en 32 bits
constexpr float kAmbientLevel = .42f;  // fraccion de la escala de luz reservada a la sombra

struct Xf {                // transformacion de un objeto o de un hueso
  float m[12];             // filas: x*16, y*16, w (posicion en unidades de PVtx)
  int32_t lx, ly, lz, up;  // sol y vertical en espacio del modelo
#ifdef GP4_TILES
  int32_t base;            // luz ambiental de una cara horizontal hacia el lado
#endif
};

inline uint16_t pack565(float r, float g, float b) {
  int R = (int)(clampf(r, 0, 1) * 31 + .5f), G = (int)(clampf(g, 0, 1) * 63 + .5f),
      B = (int)(clampf(b, 0, 1) * 31 + .5f);
  return (uint16_t)(R << 11 | G << 5 | B);
}

void makeXf(Xf& x, const float* vp, const M4& w, float s, V3 sun) {
  for (int r = 0; r < 3; ++r) {
    const float a = vp[r * 4], b = vp[r * 4 + 1], c = vp[r * 4 + 2];
    for (int k = 0; k < 3; ++k) x.m[r * 4 + k] = (a * w.m[k * 4] + b * w.m[k * 4 + 1] + c * w.m[k * 4 + 2]) * s;
    x.m[r * 4 + 3] = a * w.m[12] + b * w.m[13] + c * w.m[14] + vp[r * 4 + 3];
  }
  int32_t* out = &x.lx;
#ifdef GP4_TILES
  constexpr float kTope = 249;
  x.base = (int32_t)(kAmbientLevel * .78f * kTope);
#else
  constexpr float kTope = 255;
#endif
  const float k = (1 - kAmbientLevel) * kTope / 127.f * 256.f;
  for (int i = 0; i < 3; ++i) {
    V3 c{w.m[i * 4], w.m[i * 4 + 1], w.m[i * 4 + 2]};
    float inv = 1.f / sqrtf(dot(c, c) + 1e-12f);
    out[i] = (int32_t)(dot(c, sun) * inv * k);
    if (i == 1) x.up = (int32_t)(c.y * inv * kAmbientLevel * .22f * kTope / 127.f * 256.f);
  }
}

#ifdef GP4_TILES
// Con los topes metidos en las constantes (makeXf las deja en 249 de 255) no hay que comprobarlos en cada vertice
inline int lightOf(const PVtx& v, const Xf& x, bool twoSided) {
  int d = (v.nx * x.lx + v.ny * x.ly + v.nz * x.lz) >> 8;
  if (d < 0) d = twoSided ? -d : 0;
  return ((x.base + d + ((v.ny * x.up) >> 8)) * (v.ao + 1) >> 8) + 2;
}
#else
inline int lightOf(const PVtx& v, const Xf& x, bool twoSided) {
  int d = (v.nx * x.lx + v.ny * x.ly + v.nz * x.lz) >> 8;
  if (d < 0) d = twoSided ? -d : 0;
  int a = (int)(kAmbientLevel * .78f * 255) + ((v.ny * x.up) >> 8);
  int l = ((a + d) * (v.ao + 1)) >> 8;
  return l < 2 ? 2 : l > 252 ? 252 : l;  // margen para el redondeo al interpolar
}
#endif

inline float asFloat(int v) { return (float)v; }

// Donde se juntan varias caras el mismo punto viene repetido, con otra normal u otra textura. Al hornear se dejan seguidos y marcados (bake.cpp): del
// segundo en adelante se copia el sitio del anterior y solo se calcula la luz. La marca, en `bones` en lo rigido y en el bit alto de `weight` en lo demas
#ifdef GP4_VI
GP4_INLINE void repite(const PVtx* v, TVert* o, int luz) {
  const TVert& q = o[-1];
  o->x = q.x, o->y = q.y, o->iw = q.iw, o->oc = q.oc, o->u = v->u, o->v = v->v, o->l = (uint8_t)luz;
}
#endif
// Transforma un grupo entero. INSIDE: el grupo cabe entero en pantalla, no hace
// falta calcular codigos de recorte.
template <bool INSIDE>
GP4_HOT void transformRigid(const PVtx* v, int n, const Xf& x, TVert* o, float zn, int W16, int H16, bool two) {
  const float a0 = x.m[0], a1 = x.m[1], a2 = x.m[2], a3 = x.m[3], b0 = x.m[4], b1 = x.m[5], b2 = x.m[6], b3 = x.m[7],
              c0 = x.m[8], c1 = x.m[9], c2 = x.m[10], c3 = x.m[11];
  for (const PVtx* e = v + n; v != e; ++v, ++o) {
#ifdef GP4_VI
    if (v->bones == 1) { repite(v, o, lightOf(*v, x, two)); continue; }
#endif
    const float px = asFloat(v->x), py = asFloat(v->y), pz = asFloat(v->z);
    const float w = c0 * px + c1 * py + c2 * pz + c3;
    if (!INSIDE && w < zn) {
      o->iw = -1;
      o->oc = OC_NEAR;
      o->u = v->u;
      o->v = v->v;
      continue;
    }
    const float iw = 1.f / w;
    const int sx = roundI((a0 * px + a1 * py + a2 * pz + a3) * iw),
              sy = roundI((b0 * px + b1 * py + b2 * pz + b3) * iw);
    if (!INSIDE) {
      uint8_t oc = 0;
      if (sx < 0)
        oc = OC_L;
      else if (sx >= W16)
        oc = OC_R;
      if (sy < 0)
        oc |= OC_T;
      else if (sy >= H16)
        oc |= OC_B;
      if (oc && ((unsigned)(sx + kGuard) > 2u * kGuard || (unsigned)(sy + kGuard) > 2u * kGuard)) oc |= OC_GUARD;
      o->oc = oc;
    }
    o->x = (int16_t)sx;
    o->y = (int16_t)sy;
    o->iw = iw;
    o->u = v->u;
    o->v = v->v;
    o->l = (uint8_t)lightOf(*v, x, two);
  }
}

// Personajes: cada vertice mezcla como mucho dos huesos.
GP4_HOT void transformSkinned(const PVtx* v, int n, const Xf* bx, TVert* o, float zn, int W16, int H16) {
  for (const PVtx* e = v + n; v != e; ++v, ++o) {
#ifdef GP4_VI
    if (v->weight < 128) { repite(v, o, lightOf(*v, bx[v->bones >> 4], false)); continue; }
#endif
    const float px = asFloat(v->x), py = asFloat(v->y), pz = asFloat(v->z);
    const Xf& A = bx[v->bones >> 4];
    float X = A.m[0] * px + A.m[1] * py + A.m[2] * pz + A.m[3], Y = A.m[4] * px + A.m[5] * py + A.m[6] * pz + A.m[7],
          w = A.m[8] * px + A.m[9] * py + A.m[10] * pz + A.m[11];
    int l = lightOf(*v, A, false);
    if (v->weight != 255) {
      const Xf& B = bx[v->bones & 15];
      const float k = asFloat(v->weight) * (1.f / 255.f), j = 1.f - k;
      X = X * k + j * (B.m[0] * px + B.m[1] * py + B.m[2] * pz + B.m[3]);
      Y = Y * k + j * (B.m[4] * px + B.m[5] * py + B.m[6] * pz + B.m[7]);
      w = w * k + j * (B.m[8] * px + B.m[9] * py + B.m[10] * pz + B.m[11]);
#ifndef GP4_TILES                                // la del hueso que mas pesa: en un codo no se aprecia
      l = (l * v->weight + lightOf(*v, B, false) * (255 - v->weight)) >> 8;
#endif
    }
    o->u = v->u;
    o->v = v->v;
    if (w < zn) {
      o->iw = -1;
      o->oc = OC_NEAR;
      continue;
    }
    const float iw = 1.f / w;
    const int sx = roundI(X * iw), sy = roundI(Y * iw);
    uint8_t oc = 0;
    if (sx < 0)
      oc = OC_L;
    else if (sx >= W16)
      oc = OC_R;
    if (sy < 0)
      oc |= OC_T;
    else if (sy >= H16)
      oc |= OC_B;
    if (oc && ((unsigned)(sx + kGuard) > 2u * kGuard || (unsigned)(sy + kGuard) > 2u * kGuard)) oc |= OC_GUARD;
    o->x = (int16_t)sx;
    o->y = (int16_t)sy;
    o->iw = iw;
    o->l = (uint8_t)l;
    o->oc = oc;
  }
}

struct Emitter {  // salida de triangulos de un grupo
  STri* out;
  STri* end;
  float texArea;  // w*h/4096 de la textura (0 = sin textura)
  int maxLevel;
  int ymin = 32767, ymax = -32768;
  int dropped = 0;
#ifdef GP4_NEON
  int bottom = 32767;  // en 1/16 de pixel
#endif
#if defined(GP4_VI) && defined(GP4_TILES)
  // Una cara de cuatro lados, a b c d alrededor. Ocupa el sitio de dos triangulos. Falso: en la pantalla, por el redondeo, ha dejado de ser convexa
  inline bool emit4(const TVert* a, const TVert* b, const TVert* c, const TVert* d, bool two) {
    const int abx = b->x - a->x, aby = b->y - a->y, acx = c->x - a->x, acy = c->y - a->y, adx = d->x - a->x, ady = d->y - a->y;
    const int t1 = abx * acy - acx * aby, t2 = acx * ady - adx * acy;
    if (t1 >= 0 && t2 >= 0 && !two) return true;   // de espaldas
    const int t3 = abx * ady - adx * aby, t4 = t1 + t2 - t3;
    const bool reves = t1 < 0;                     // lo normal: la de cara gira al reves
    if (reves ? t2 >= 0 || t3 >= 0 || t4 >= 0 : t1 == 0 || t2 <= 0 || t3 <= 0 || t4 <= 0) return false;
    const TVert* v[4] = {a, reves ? d : b, c, reves ? b : d};   // de modo que hacia delante se baje por la derecha
    int alto = 0, x0 = v[0]->x, x1 = x0;
    for (int i = 1; i < 4; ++i) {
      if (v[i]->y < v[alto]->y) alto = i;
      const int x = v[i]->x;
      if (x < x0) x0 = x; else if (x > x1) x1 = x;
    }
    if (((x0 + 7) >> 4) == ((x1 + 7) >> 4)) return true;        // entre dos columnas
    SQuad& s = *(SQuad*)out;
    if (out + 2 > end) return dropped += 2, true;
    int bajo = 0;
    float lo = 1e9f, hi = 0;
#pragma GCC unroll 4
    for (int i = 0; i < 4; ++i) {
      const TVert& k = *v[(alto + i) & 3];
      s.x[i] = k.x, s.y[i] = k.y, s.iw[i] = k.iw, s.l[i] = k.l, s.uv[i][0] = k.u, s.uv[i][1] = k.v;
      if (k.y > s.y[bajo]) bajo = i;
      lo = minF(lo, k.iw), hi = maxF(hi, k.iw);
    }
    const int y0 = s.y[0], y1 = s.y[bajo];
    if (((y0 + 7) >> 4) == ((y1 + 7) >> 4)) return true;        // o entre dos filas
    if (y0 < ymin) ymin = y0;
    if (y1 > ymax) ymax = y1;
    int info = kCuatro;
    if (texArea > 0) {
      // En coma flotante: en una fachada o un campo enteros, el producto no cabe en 32 bits
      const float uvc = absF(asFloat(c->u - a->u) * asFloat(d->v - b->v) - asFloat(d->u - b->u) * asFloat(c->v - a->v));
      int area = t1 + t2;
      if (area < 0) area = -area;
      const int lv = (floatBits(uvc * texArea) - floatBits(asFloat(area)) + ((1 + gfxMipBias) << 23)) >> 24;
      info |= lv < 0 ? 0 : lv > maxLevel ? maxLevel : lv;
      const int ext = x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0;
      if ((hi - lo) * asFloat(ext) > lo * 48.f) info |= 8;
    }
    s.x0 = (int16_t)x0, s.x1 = (int16_t)x1, s.cerca = hi, s.bajo = (uint8_t)bajo, s.info = (uint8_t)info;
    out += 2;
    return true;
  }
#endif

  // Devuelve false si el triangulo no toca ningun centro de pixel.
  inline void emit(const TVert* a, const TVert* b, const TVert* c, int area) {
    if (a->y > b->y) std::swap(a, b);
    if (b->y > c->y) {
      std::swap(b, c);
      if (a->y > b->y) std::swap(a, b);
    }
    if (((a->y + 7) >> 4) == ((c->y + 7) >> 4)) return;
#ifdef GP4_NEON
    if (a->y >= bottom) return;
#endif
    int x0 = a->x, x1 = x0;
    if (b->x < x0)
      x0 = b->x;
    else
      x1 = b->x;
    if (c->x < x0)
      x0 = c->x;
    else if (c->x > x1)
      x1 = c->x;
    if (((x0 + 7) >> 4) == ((x1 + 7) >> 4)) return;
    if (out == end) {
      ++dropped;
      return;
    }
    STri* t = out++;
    t->x[0] = a->x;
    t->x[1] = b->x;
    t->x[2] = c->x;
    t->y[0] = a->y;
    t->y[1] = b->y;
    t->y[2] = c->y;
    const float wa = a->iw, wb = b->iw, wc = c->iw;
    t->iw[0] = wa;
    t->iw[1] = wb;
    t->iw[2] = wc;
    t->uv[0][0] = a->u;
    t->uv[0][1] = a->v;
    t->uv[1][0] = b->u;
    t->uv[1][1] = b->v;
    t->uv[2][0] = c->u;
    t->uv[2][1] = c->v;
    t->l[0] = a->l;
    t->l[1] = b->l;
    t->l[2] = c->l;
    if (a->y < ymin) ymin = a->y;
    if (c->y > ymax) ymax = c->y;
    int info = 0;
    if (texArea > 0) {
      // Nivel de mip = log2(texeles por pixel)/2, leido del exponente del float.
      int uvc = (b->u - a->u) * (c->v - a->v) - (c->u - a->u) * (b->v - a->v);
      if (uvc < 0) uvc = -uvc;
      if (area < 0) area = -area;
#ifdef GP4_TILES
      int lv = (floatBits(asFloat(uvc) * texArea) - floatBits(asFloat(area)) + ((1 + gfxMipBias) << 23)) >> 24;
#else
      int lv = (floatBits(asFloat(uvc) * texArea) - floatBits(asFloat(area)) + (1 << 23)) >> 24;
#endif
      info = lv < 0 ? 0 : lv > maxLevel ? maxLevel : lv;
      // Correccion de perspectiva solo si el error afin superaria ~3/4 de texel.
      const float lo = minF(wa, minF(wb, wc)), hi = maxF(wa, maxF(wb, wc));
      int ext = x1 - x0, ey = c->y - a->y;
      if (ey > ext) ext = ey;
      if ((hi - lo) * asFloat(ext) > lo * 48.f) info |= 8;
    }
    t->info = (uint8_t)info;
  }
};

struct CVert {
  float x, y, w, u, v, l;
  const TVert* same;
};  // antes de dividir, para recortar
// `same`: vertice original sin tocar. Se reutiliza su proyeccion exacta para que el
// triangulo recortado encaje al milimetro con sus vecinos sin recortar.
CVert mixC(const CVert& a, const CVert& b, float t) {
  return {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.w, b.w, t), mix(a.u, b.u, t),
          mix(a.v, b.v, t), mix(a.l, b.l, t), nullptr};
}
inline float side(const CVert& p, int plane, float zn) {
  switch (plane) {
    case 0:
      return p.w - zn;
    case 1:
      return p.x + kGuard * p.w;
    case 2:
      return kGuard * p.w - p.x;
    case 3:
      return p.y + kGuard * p.w;
    default:
      return kGuard * p.w - p.y;
  }
}
// Camino lento: triangulos que cruzan el plano cercano o se salen muchisimo.
void clipAndEmit(CVert* in, Emitter& e, float zn, bool two) {
  CVert buf[2][10];
  int n = 3;
  CVert* p = in;
  int k = 0;
  for (int plane = 0; plane < 5 && n >= 3; ++plane) {
    CVert* q = buf[k ^= 1];
    int m = 0;
    float da = side(p[n - 1], plane, zn);
    const CVert* A = &p[n - 1];
    for (int i = 0; i < n; ++i) {
      const float db = side(p[i], plane, zn);
      // Siempre del lado visible al oculto: los dos triangulos que comparten la
      // arista calculan asi exactamente el mismo punto y no queda grieta.
      if ((da >= 0) != (db >= 0)) q[m++] = da >= 0 ? mixC(*A, p[i], da / (da - db)) : mixC(p[i], *A, db / (db - da));
      if (db >= 0) q[m++] = p[i];
      A = &p[i];
      da = db;
    }
    p = q;
    n = m;
  }
  if (n < 3) return;
  TVert t[10];
  for (int i = 0; i < n; ++i) {
    if (p[i].same) {
      t[i] = *p[i].same;
      continue;
    }
    const float iw = 1.f / maxF(p[i].w, zn * .999f);
    t[i].x = (int16_t)roundI(clampf(p[i].x * iw, -16380, 16380));
    t[i].y = (int16_t)roundI(clampf(p[i].y * iw, -16380, 16380));
    t[i].iw = iw;
    t[i].u = (int16_t)p[i].u;
    t[i].v = (int16_t)p[i].v;
    t[i].l = (uint8_t)p[i].l;
  }
  for (int i = 2; i < n; ++i) {
    const TVert &a = t[0], &b = t[i - 1], &c = t[i];
    const int area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
    if (area < 0 || (two && area > 0)) e.emit(&a, &b, &c, area);
  }
}
}  // namespace

// Curva de revelado: recta hasta el 70 % y luego comprime, para que el pavimento claro
// conserve su dibujo a pleno sol en vez de quemarse. Indice 256 = blanco (1,0).
#ifdef GP4_VI
GP4_FRIO                                          // solo se mira al rehacer las tablas de luz, una paleta cada vez
#endif
static uint16_t gTone[3][512];
static void makeTone() {
  if (gTone[0][511]) return;
  for (int i = 0; i < 512; ++i) {
    const float x = i * (1 / 256.f), y = x < .7f ? x : .7f + .3f * (1 - expf(-(x - .7f) / .27f));
    gTone[0][i] = (uint16_t)((int)(y * 31 + .5f) << 11);
    gTone[1][i] = (uint16_t)((int)(y * 63 + .5f) << 5);
    gTone[2][i] = (uint16_t)(int)(y * 31 + .5f);
  }
}
#ifdef GP4_TILES
// Franjas: todo lo altas que cabe en el centro, donde esta el horizonte y mas trabajo hay, y mas bajas en los extremos
void Gfx::cut() {
  const int half = H_ / 2, unit = 4;
  int h[12], n = 0, left = half;
  while (left >= GP4_TILES * 7 / 3 || (left > GP4_TILES * 4 / 3 && n < 2)) h[n++] = GP4_TILES, left -= GP4_TILES;
  while (left > 0) { const int k = left <= 18 ? left : (left * 3 / 7 + unit - 1) / unit * unit; h[n++] = k, left -= k; }
  cut_[n] = (int16_t)half;
  for (int i = 0; i < n; ++i) cut_[n - i - 1] = (int16_t)(cut_[n - i] - h[i]), cut_[n + i + 1] = (int16_t)(cut_[n + i] + h[i]);
  strips_ = 2 * n;
  for (int i = 0; i < strips_; ++i) seq_[i] = (uint8_t)i, cost_[i] = (uint32_t)(cut_[i + 1] - cut_[i]);
}
bool Gfx::resize(int w, int h, bool pairs) {
  toca();
  for (const Scale& s : kScale) if (s.w == w && s.h == h) return W_ = w, H_ = h, scale_ = &s, pairs_ = pairs, cut(), true;
  return false;                                  // solo esas: las demas no llenan 800x480 con puntos iguales a lo ancho y a lo alto
}
#elif defined(GP4_NEON)
void Gfx::cut() {
  const int thin = H_ / 30, n = strips_ / 2;
  int m = (int)((float)H_ * half_ + .5f);
  const int lo = thin * (n - 1) + 4, hi = H_ - lo;
  m = m < lo ? lo : m > hi ? hi : m;
  for (int i = 0; i <= strips_; ++i) cut_[i] = (int16_t)(i == 0 ? 0 : i == strips_ ? H_ : m + (i - n) * thin);
}
#endif
bool Gfx::begin(int w, int h, const TexBank& bank, const GfxBuffers& b, int strips) {
  if (w > kMaxW || h > kMaxH || !b.color || !b.work || !b.lut || !b.tris || !b.scratch || !b.tables || !bank.sky)
    return false;
  W_ = w;
  H_ = h;
  bank_ = bank;
  buf_ = b;
  strips_ = strips < 1 ? 1 : strips > 16 ? 16 : strips;
#ifdef GP4_NEON
  cut();
#endif
  obj_ = (Object*)b.tables;
  run_ = (Run*)(obj_ + kMaxObjects);
  order_ = (uint16_t*)(run_ + kMaxRuns);
#ifdef GP4_TILES
  // Las paletas de un solo color no necesitan una tabla entera: van sesenta y cuatro en el sitio de una
  list_ = order_ + kMaxObjects;
  lutAt_ = (uint32_t*)(((uintptr_t)(list_ + kMaxRuns) + 3) & ~(uintptr_t)3);
  if (bank.npal > kMaxPal) return false;
  uint32_t full = 0, flat = 0;
  for (uint32_t i = 0; i < bank.npal; ++i) full += bank.pal[i].used != 1;
  for (uint32_t i = 0, k = 0; i < bank.npal; ++i) lutAt_[i] = bank.pal[i].used != 1 ? k++ * kLevels * kColors : (full + flat / kColors) * kLevels * kColors + flat % kColors, flat += bank.pal[i].used == 1;
  if (b.lutBlocks && full + (flat + kColors - 1) / kColors > b.lutBlocks) return false;
#endif
  memset(buf_.work, 0, (size_t)workSize(h) * 2);
  const int half = b.maxTris / kCores;
  for (int i = 0; i < kCores; ++i) {
    core_[i].tris = b.tris + i * half;
    core_[i].cap = half;
  }
  makeTone();
  setEnvironment(Environment{});
  return true;
}

// Ha cambiado lo bastante para notarse en una pantalla de 16 bits?
static bool shift(const V3& a, const V3& b) { return absF(a.x - b.x) > .006f || absF(a.y - b.y) > .006f || absF(a.z - b.z) > .006f; }
static bool shift(float a, float b) { return absF(a - b) > .008f; }

void Gfx::setEnvironment(const Environment& e, int budget) {
#ifdef GP4_TILES
  toca();
#endif
  env_ = e;
  env_.sunDir = norm(e.sunDir);
  const Environment &p = litEnv_, &q = skyEnv_;
  bool lit = !budget || shift(p.sun, e.sun) || shift(p.ambient, e.ambient) || shift(p.night, e.night) || shift(p.wet, e.wet) || (e.wet > 0 && (shift(p.fog, e.fog) || shift(p.zenith, e.zenith)));
  for (int i = 0; i < kGlowGroups; ++i) lit |= shift(p.glow[i], e.glow[i]);
  if (lit) {
    litEnv_ = env_;
    relit_ = 0;
    ++serial_;
    continueRelight(budget ? budget : (int)bank_.npal);
  }
  if (budget && !shift(q.fog, e.fog) && !shift(q.zenith, e.zenith) && !shift(q.cloud, e.cloud) && !shift(q.cloudCover, e.cloudCover)) return;
  skyEnv_ = env_;
  const uint32_t f = pack565(e.fog.x, e.fog.y, e.fog.z), f32 = (f | f << 16) & 0x07E0F81Fu;
  for (int i = 0; i <= 32; ++i) fogMul_[i] = f32 * i;
  for (int lv = 0; lv < kLevels; ++lv) {
    const float t = (float)lv / (kLevels - 1);
    V3 sky = lerp(e.fog, e.zenith, t);
    for (int c = 0; c < kColors; ++c) {
      float d = smooth(1 - e.cloudCover, 1.25f - e.cloudCover, (float)c / (kColors - 1)) * .92f;
      d *= smooth(0.f, .16f, t);  // las nubes se funden con la bruma del horizonte
      V3 k = lerp(sky, e.cloud, d);
      skyLut_[lv * kColors + c] = pack565(k.x, k.y, k.z);
    }
  }
}

// Una paleta: 32 niveles de luz x 64 colores. Coma fija (20.12): se llama en cada frame
// mientras cambia la hora del dia.
#ifdef GP4_TILES
static void lightPalette(const Palette& p, const Environment& e, uint16_t* out, bool one = false) {   // one: solo tiene un color
#else
static void lightPalette(const Palette& p, const Environment& e, uint16_t* out) {
#endif
#if defined(GP4_NEON) && !defined(GP4_VI)  // tonos de ventana de Neon Requiem
  static const float kGlowRgb[kGlowGroups][3] = {{255, 184, 104}, {176, 214, 255}, {255, 66, 184}, {54, 224, 250}};
#else
  static const float kGlowRgb[kGlowGroups][3] = {{255, 206, 128}, {255, 232, 190}, {250, 176, 92}, {176, 206, 255}};
#endif
  constexpr float Q = 4096 * 256 / 255.f;
  struct Mul {
    int r, g, b, ar, ag, ab;
    void set(const V3& k, const V3& a) { r = (int)(k.x * Q), g = (int)(k.y * Q), b = (int)(k.z * Q), ar = (int)(a.x * Q), ag = (int)(a.y * Q), ab = (int)(a.z * Q); }
    uint16_t operator()(const uint8_t* c) const {
      int x = (c[0] * r + ar) >> 12, y = (c[1] * g + ag) >> 12, z = (c[2] * b + ab) >> 12;
      if ((x | y | z) > 511) x = x > 511 ? 511 : x, y = y > 511 ? 511 : y, z = z > 511 ? 511 : z;
      return (uint16_t)(gTone[0][x] | gTone[1][y] | gTone[2][z]);
    }
  };
  const int first = p.glow ? p.glow : p.used;
  for (int lv = 0; lv < kLevels; ++lv, out += kColors) {
    // Hasta kAmbientLevel la luz es la del cielo; por encima se suma el sol.
    const float t = (lv + .5f) / kLevels, a = minF(t / kAmbientLevel, 1.f),
                s = maxF(0.f, (t - kAmbientLevel) / (1 - kAmbientLevel));
    V3 k = e.ambient * a + e.sun * s, add{0, 0, 0};
    if (p.emissive == EM_ALWAYS) k = {1, 1, 1};
    if (p.emissive == EM_NIGHT) k = lerp(k, {1, 1, 1}, e.night);
    if (p.emissive == EM_ADD) k = V3{1, 1, 1} * ((float)lv / (kLevels - 1));
    if (p.wet && e.wet > 0) {
      k = k * (1 - .42f * e.wet);
      add = (e.fog * .5f + e.zenith * .5f) * (.16f * e.wet * 255.f);
    }
    Mul m;
    m.set(k, add);
#ifdef GP4_TILES
    if (one) { out[0] = m(p.rgb[0]); continue; }
#endif
    for (int c = 0; c < first; ++c) out[c] = m(p.rgb[c]);
    if (first < p.used) {
      Mul w[kGlowGroups * 4];  // grupo de ventanas x cuatro intensidades
      const int ng = p.used - first < kGlowGroups * 4 ? p.used - first : kGlowGroups * 4;
      for (int i = 0; i < ng; ++i) {
        const int g = i % kGlowGroups;
        const float n = e.night * e.glow[g], v = n * (.72f + .28f * (float)(i / kGlowGroups & 3) / 3.f);
        w[i].set(k * (1 - n), {kGlowRgb[g][0] * v, kGlowRgb[g][1] * v, kGlowRgb[g][2] * v});
      }
      for (int c = first; c < p.used; ++c) out[c] = w[(c - first) % (kGlowGroups * 4)](p.rgb[c]);
    }
    for (int c = p.used; c < kColors; ++c) out[c] = 0xF81F;  // magenta: delata indices invalidos
  }
}

void Gfx::lightPalettes(const Palette* p, int n, uint16_t* lut) const {
  for (int i = 0; i < n; ++i) lightPalette(p[i], env_, lut + i * kLevels * kColors);
}

void Gfx::continueRelight(int budget) {
#ifdef GP4_TILES
  toca();
#endif
#ifdef GP4_TILES
  for (; budget > 0 && relit_ < (int)bank_.npal; --budget, ++relit_)
    lightPalette(bank_.pal[relit_], env_, buf_.lut + lutAt_[relit_], bank_.pal[relit_].used == 1);
#else
  for (; budget > 0 && relit_ < (int)bank_.npal; --budget, ++relit_)
    lightPalette(bank_.pal[relit_], env_, buf_.lut + relit_ * kLevels * kColors);
#endif
}

void Gfx::beginFrame(const Camera& c) {
#ifdef GP4_TILES
  toca();
#endif
  cam_ = c;
  view_ = c.view();
#ifdef GP4_NEON
  nshade_ = 0;
#endif
  nobj_ = nrun_ = nocc_ = 0;
  total_ = GfxStats{};
#ifdef GP4_TILES
  veil_ = veilNext_, veilNow_ = veilColor_, veilNext_ = 0;
  nextObj_ = 0, triNext_ = 0, listed_ = 0, ready_ = 0, closed_.store(false, std::memory_order_release);
  for (auto& k : core_) k.used = k.cap = 0, k.st = GfxStats{};
#endif
  const float ty = tanf(c.fovY * PI / 360);
  halfW_ = W_ * .5f;
  halfH_ = H_ * .5f;
  focal_ = halfH_ / ty;
  zScale_ = 65535.f * .98f * c.zNear;
  const float* v = view_.m;  // fila i de la vista: v[i], v[4+i], v[8+i], v[12+i]
  for (int k = 0; k < 4; ++k) {
    const float x = v[k * 4], y = v[k * 4 + 1], w = -v[k * 4 + 2];
    vp_[k] = 16 * (focal_ * x + halfW_ * w);
    vp_[4 + k] = 16 * (-focal_ * y + halfH_ * w);
    vp_[8 + k] = w;
    const float tx = halfW_ / focal_, tyy = ty, nx = 1 / sqrtf(1 + tx * tx), ny = 1 / sqrtf(1 + tyy * tyy);
    planes_[0][k] = w - (k == 3 ? c.zNear : 0);
    planes_[1][k] = (x + tx * w) * nx;
    planes_[2][k] = (-x + tx * w) * nx;
    planes_[3][k] = (y + tyy * w) * ny;
    planes_[4][k] = (-y + tyy * w) * ny;
  }
  // Niebla: tabla indexada por profundidad (z = zScale/w).
  fogShift_ = 0;
  float z0 = zScale_ / maxF(env_.fogStart, 1.f);
  while (z0 >= 1023) {
    z0 *= .5f;
    ++fogShift_;
  }
  fogMaxZ_ = ((int)z0) << fogShift_;
  for (int i = 0; i < 1024; ++i) {
    const float w = zScale_ / maxF((i + .5f) * (1 << fogShift_), .5f);
    fogTab_[i] =
        (uint8_t)(32 * env_.fogMax * smooth(0, 1, clampf((w - env_.fogStart) / (env_.fogEnd - env_.fogStart), 0, 1)) +
                  .5f);
  }
  prepareSky();
}

void Gfx::prepareSky() {
  const float* v = view_.m;
  const V3 right{v[0], v[4], v[8]}, up{v[1], v[5], v[9]}, fwd{-v[2], -v[6], -v[10]};
  const float yaw = atan2f(fwd.x, -fwd.z);
#ifdef GP4_TILES
  // El angulo de una columna de cada ocho; entre medias apenas se curva: una recta se desvia menos de una centesima de punto del cielo
  auto col = [&](int x) { return (yaw + atanf(((float)x + .5f - halfW_) / focal_)) * (1024 / (2 * PI)) + 4096; };
  float a0 = col(0);
  for (int x = 0; x < W_; x += 8) {
    const float a1 = col(x + 8), d = (a1 - a0) * .125f;
    for (int k = 0; k < 8 && x + k < W_; ++k) skyCol_[x + k] = (uint16_t)((int)(a0 + d * (float)k) & 1023);
    a0 = a1;
  }
#else
  for (int x = 0; x < W_; ++x)
    skyCol_[x] = (uint16_t)((int)((yaw + atanf((x + .5f - halfW_) / focal_)) * (1024 / (2 * PI)) + 4096) & 1023);
#endif
  for (int y = 0; y < H_; ++y) {
    V3 d = norm(fwd + up * ((halfH_ - y - .5f) / focal_));
    const float e = clampf(d.y, 0, 1);
    const float lv = 31.f * sqrtf(clampf(e * 1.15f, 0, 1));
    const int a = (int)(lv + ((y & 1) ? .25f : .75f)), b = (int)(lv + ((y & 1) ? .99f : .5f));
    skyRow_[y].lut[0] = skyLut_ + (a > 31 ? 31 : a) * kColors;
    skyRow_[y].lut[1] = skyLut_ + (b > 31 ? 31 : b) * kColors;
    skyRow_[y].tex = bank_.sky + (int)((GP4_SKY_ROWS - 1) * (1 - sqrtf(clampf(e * 1.3f, 0, 1)))) * 1024;
    skyRow_[y].flat = skyRow_[y].lut[0][0];
  }
  // Sol, luna y estrellas: puntos de pantalla que se pintan solo donde hay cielo.
  ndot_ = 0;
  auto put = [&](V3 d, int r, V3 col) {
    const float w = dot(d, fwd);
    if (w < .05f || ndot_ == (int)(sizeof dot_ / sizeof *dot_)) return;
    const float sx = halfW_ + focal_ * dot(d, right) / w, sy = halfH_ - focal_ * dot(d, up) / w;
    if (sx < -r || sy < -r || sx > W_ + r || sy > H_ + r) return;
    dot_[ndot_++] = {(int16_t)sx, (int16_t)sy, (int16_t)r, pack565(col.x, col.y, col.z)};
  };
  if (env_.discR > 0) put(norm(env_.discDir), (int)(env_.discR * focal_ + .5f), env_.disc);
  if (env_.stars > .05f)
    for (int i = 0; i < 160; ++i) {
      const float a = i * 2.39996f, e = .06f + .9f * ((i * 37 % 160) / 160.f), c = sqrtf(1 - e * e), b = env_.stars * (.45f + .55f * ((i * 53 % 97) / 97.f));
#ifdef GP4_NEON
      const V3 at{cosF(a) * c, e, sinF(a) * c};  // aqui siempre es de noche: sin las funciones lentas de la biblioteca
#else
      const V3 at{cosf(a) * c, e, sinf(a) * c};
#endif
      put(at, 0, lerp(lerp(env_.fog, env_.zenith, e), V3{1, 1, .95f}, b * (1 - env_.cloudCover)));
    }
}

// Se ejecuta antes de resolver la franja: la profundidad 0xFFFF evita la niebla.
void Gfx::skySprites(int y0, int y1 GP4_WARG) {
  for (int i = 0; i < ndot_; ++i) {
    const Dot& d = dot_[i];
    for (int y = d.y - d.r < y0 ? y0 : d.y - d.r; y <= d.y + d.r && y < y1; ++y) {
      const int dy = y - d.y, hw = d.r ? (int)sqrtf((float)(d.r * d.r - dy * dy) + .5f) : 0;
      uint16_t* c = GP4_WORK + y * 2 * kPitch;
      for (int x = d.x - hw < 0 ? 0 : d.x - hw; x <= d.x + hw && x < W_; ++x)
        if (!c[x + kPitch]) {
          c[x] = d.color;
          c[x + kPitch] = 0xFFFF;
        }
    }
  }
}

bool Gfx::visible(V3 c, float r) const {
  for (auto& p : planes_)
    if (p[0] * c.x + p[1] * c.y + p[2] * c.z + p[3] < -r) return false;
  return true;
}

void Gfx::draw(const Mesh& m, const M4& world, const M4* bones, bool last, const Recolor* rc, int nrc, int boost) {
  const float s = sqrtf(maxF(maxF(dot({world.m[0], world.m[1], world.m[2]}, {world.m[0], world.m[1], world.m[2]}),
                                  dot({world.m[4], world.m[5], world.m[6]}, {world.m[4], world.m[5], world.m[6]})),
                             dot({world.m[8], world.m[9], world.m[10]}, {world.m[8], world.m[9], world.m[10]})));
  const V3 c = world.point(m.bound.c);
  const float r = m.bound.r * s;
  ++total_.objects;
  if (!visible(c, r)) {
    ++total_.objectsCulled;
    return;
  }
  if (nobj_ == kMaxObjects || nrun_ + (int)m.ncl > kMaxRuns) {
    total_.trisDropped += m.nidx / 3;
    return;
  }
  Object& o = obj_[nobj_];
  o.m = &m;
  o.world = world;
  o.bones = bones;
  o.rc = rc;
  o.nrc = (uint8_t)nrc;
  o.boost = (uint8_t)(boost < 0 ? 0 : boost > 200 ? 200 : boost);
  o.spr = nullptr;
  o.dist = last ? 1e9f : maxF(0.f, len(c - cam_.eye) - r * .6f);
#ifdef GP4_NEON
  o.bottom = 16000;
#endif
  order_[nobj_] = (uint16_t)nobj_;
#ifdef GP4_TILES
  o.firstRun = (uint16_t)nrun_;
#endif
  ++nobj_;
  nrun_ += m.ncl;
#ifdef GP4_TILES
  ready_.store(nobj_, std::memory_order_release);
#endif
}

#ifdef GP4_NEON
// Primera y ultima columna con algo pintado en cada fila de cada celda del atlas: las esquinas de humo y halos estan vacias
void Gfx::trim(int tex, int cells, uint8_t* mem) {
#ifdef GP4_VI
  if (!bank_.texels) return;                     // aun no hay texturas: se vuelve a llamar cuando las haya
#endif
  trim_ = mem, trimTex_ = bank_.tex + tex, trimCells_ = cells;
  const Tex8& t = *trimTex_;
  for (int lv = 0; lv < t.levels && lv < 5; ++lv) {
    const int wl = t.wlog - lv, hl = t.hlog - lv, w = (1 << wl) / cells;
    trimAt_[lv] = (int)(mem - trim_);
    if (w < 1 || hl < 0) { trimAt_[lv] = -1; continue; }
    const uint8_t* d = bank_.texels + t.ofs[lv];
    for (int y = 0; y < 1 << hl; ++y)
      for (int c = 0; c < cells; ++c) {
        int a = 0, b = w - 1;
        while (a < w && d[(y << wl) + c * w + a] == kHole) ++a;
        while (b >= a && d[(y << wl) + c * w + b] == kHole) --b;
#ifdef GP4_VI
        // Y si entre medias no hay ni un hueco, en el bit alto: esa fila no hay que mirarla punto a punto
        bool solido = a <= b;
        for (int x = a; x <= b; ++x) solido &= d[(y << wl) + c * w + x] != kHole;
        *mem++ = (uint8_t)a, *mem++ = (uint8_t)((b + 1) | (solido ? 128 : 0));
#else
        *mem++ = (uint8_t)a, *mem++ = (uint8_t)(b + 1);
#endif
      }
  }
}
#endif
void Gfx::sprites(const Sprite* s, int n, int tex, int pal, uint8_t flags, float dist) {
  if (n <= 0) return;
  if (nobj_ == kMaxObjects || nrun_ >= kMaxRuns) {
    total_.trisDropped += n * 2;
    return;
  }
  Object& o = obj_[nobj_];
  o = Object{};
  o.spr = s;
  o.nspr = (uint16_t)n;
  o.tex = (int16_t)tex;
  o.pal = (int16_t)pal;
  o.flags = flags;
  o.dist = dist;
  order_[nobj_] = (uint16_t)nobj_;
#ifdef GP4_TILES
  o.firstRun = (uint16_t)nrun_;
#endif
  ++nobj_;
  ++nrun_;
#ifdef GP4_TILES
  ready_.store(nobj_, std::memory_order_release);
#endif
}

#ifdef GP4_TILES
void Gfx::figures(const Figure* f, int n, float dist) {
  if (n <= 0) return;
  if (nobj_ == kMaxObjects || nrun_ >= kMaxRuns) {
    total_.trisDropped += n;
    return;
  }
  Object& o = obj_[nobj_];
  o = Object{};
  o.spr = (const Sprite*)f, o.fig = true;
  o.nspr = (uint16_t)n;
  o.dist = dist;
  order_[nobj_] = (uint16_t)nobj_;
  o.firstRun = (uint16_t)nrun_;
  ++nobj_, ++nrun_;
  ready_.store(nobj_, std::memory_order_release);
}
GP4_HOT void Gfx::processFigures(const Object& o, Core& core) {
  Run& run = run_[o.firstRun];
  run.n = 0;
  room(core, (int)((o.nspr * sizeof(Stamp) + sizeof(STri) - 1) / sizeof(STri)) + 3);
  Stamp *const first = (Stamp*)(((uintptr_t)(core.tris + core.used) + 7) & ~(uintptr_t)7), *t = first, *const end = (Stamp*)(core.tris + core.cap) - 1;
  const float zn = maxF(cam_.zNear, 1.f), scale = focal_ * 16;
  int ymin = 32767, ymax = 0;
  for (const Figure *s = (const Figure*)o.spr, *e = s + o.nspr; s != e; ++s) {
    const V3 p = s->base;
    const float w = vp_[8] * p.x + vp_[9] * p.y + vp_[10] * p.z + vp_[11];
    if (w < zn) continue;
    const float iw = 1 / w, hw = s->hw * scale * iw, hh = s->h * scale * iw;
    const float cx = (vp_[0] * p.x + vp_[1] * p.y + vp_[2] * p.z + vp_[3]) * iw, cy = (vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7]) * iw;
    if (cx + hw < 8 || cx - hw > W_ * 16 - 8 || cy < 8 || cy - hh > H_ * 16 - 8 || cy > 16000 || hh > 16000 || hw > 8000) continue;
    const int x0 = roundI((cx - hw) * (1 / 16.f)), y1 = roundI(cy * (1 / 16.f)), nx = roundI(hw * (1 / 8.f)), ny = roundI(hh * (1 / 16.f));
    if (ny < 2 || nx < 1) continue;
    if (t >= end) { ++core.st.trisDropped; continue; }
    const float z = iw * zScale_ * 1.004f + 1;
    t->x0 = (int16_t)x0, t->x1 = (int16_t)(x0 + nx), t->y0 = (int16_t)(y1 - ny), t->y1 = (int16_t)y1;
    t->z = (uint16_t)(z > 65500 ? 65500 : roundI(z));
    t->flip = s->flip, t->cell = s->cell, t->lut = s->lut;
    t->dv = ((uint32_t)s->cell->h << 16) / (uint32_t)ny, t->v0 = t->dv >> 1;
    t->du = (int32_t)(((uint32_t)s->cell->w << 16) / (uint32_t)nx), t->inv = (float)nx / (float)s->cell->w;
    if (t->y0 < ymin) ymin = t->y0;
    if (y1 > ymax) ymax = y1;
    ++t;
  }
  const int n = (int)(t - first);
  if (!n) return;
  core.st.trisOut += n * 2, core.st.figures += n;
  core.used = (int)(((uintptr_t)t - (uintptr_t)core.tris + sizeof(STri) - 1) / sizeof(STri));
  run.tri = (const STri*)first, run.n = (uint16_t)n, run.flags = 0, run.alpha = 0x40, run.tex = nullptr, run.lut = nullptr;
  run.y0 = (int16_t)(ymin < 0 ? 0 : ymin), run.y1 = (int16_t)ymax;
}
#endif
// ---- Oclusion --------------------------------------------------------------------
// Un edificio tapa, en cada columna de pantalla, todo lo que esta detras y por debajo
// de su tejado (el suelo es continuo: lo que quedaria mas abajo lo tapa el terreno).
void Gfx::occluder(const Occluder& o) {
  if (nocc_ < (int)(sizeof occ_ / sizeof *occ_)) addOccluder(o);
}
void Gfx::addOccluder(const Occluder& o) {
  float sx[4], sy[4], far2 = 0;
  for (int i = 0; i < 4; ++i) {
    const float a = (i == 0 || i == 3 ? -1.f : 1.f) * o.hx, b = (i < 2 ? -1.f : 1.f) * o.hz;
    const V3 p{o.c.x + o.ux * a - o.uz * b, o.c.y + o.h, o.c.z + o.uz * a + o.ux * b};
    const float w = vp_[8] * p.x + vp_[9] * p.y + vp_[10] * p.z + vp_[11];
    if (w < 1.f) return;  // muy cerca o detras: no se usa
    sx[i] = (vp_[0] * p.x + vp_[1] * p.y + vp_[2] * p.z + vp_[3]) / (w * 16);
    sy[i] = (vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7]) / (w * 16);
    const V3 d = p - cam_.eye;
    far2 = maxF(far2, d.x * d.x + d.z * d.z);
  }
  if (cam_.eye.y > o.c.y + o.h) return;  // vista desde arriba: el tejado no tapa igual
  const float lo = minF(minF(sx[0], sx[1]), minF(sx[2], sx[3])), hi = maxF(maxF(sx[0], sx[1]), maxF(sx[2], sx[3]));
  int c0 = ceilI(lo / kOccStep), c1 = floorI(hi / kOccStep) - 1;  // solo columnas cubiertas del todo
  if (c0 < 0) c0 = 0;
  if (c1 >= W_ / kOccStep) c1 = W_ / kOccStep - 1;
  if (c1 - c0 < 2) return;
  auto& t = occ_[nocc_];
  for (int i = 0; i < W_ / kOccStep; ++i) t.top[i] = 32767;
  bool any = false;
  for (int c = c0; c <= c1; ++c) {
    // Borde superior visible = la arista mas alta en cada columna (la mas baja de las dos orillas).
    float y = -1e9f;
    for (const float x : {(float)(c * kOccStep), (float)((c + 1) * kOccStep)}) {
      float top = 1e9f;
      for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) & 3;
        const float a = minF(sx[i], sx[j]), b = maxF(sx[i], sx[j]);
        if (x < a || x > b || b - a < .01f) continue;
        top = minF(top, sy[i] + (sy[j] - sy[i]) * (x - sx[i]) / (sx[j] - sx[i]));
      }
      y = maxF(y, top);
    }
    if (y > H_ - 2) continue;
    t.top[c] = (int16_t)ceilI(maxF(y, -1.f));
    any = true;
  }
  if (!any) return;
  t.dist = sqrtf(far2);
  ++nocc_;
}
bool Gfx::hidden(const Object& o) const {
  const V3 c = o.world.point(o.m->bound.c);
#ifdef GP4_NEON
  const float *W = o.world.m, r = o.m->bound.r * sqrtf(maxF(W[0] * W[0] + W[1] * W[1] + W[2] * W[2], maxF(W[4] * W[4] + W[5] * W[5] + W[6] * W[6], W[8] * W[8] + W[9] * W[9] + W[10] * W[10])));
#else
  const float r = o.m->bound.r;  // los objetos escalados no usan oclusion
#endif
  const V3 d = c - cam_.eye;
  const float dist = sqrtf(d.x * d.x + d.z * d.z) - r;
  const float w = vp_[8] * c.x + vp_[9] * c.y + vp_[10] * c.z + vp_[11];
  if (w - r < 1.f) return false;
  const float iw = 1 / (w - r), sx = (vp_[0] * c.x + vp_[1] * c.y + vp_[2] * c.z + vp_[3]) / (w * 16),
              sy = (vp_[4] * c.x + vp_[5] * c.y + vp_[6] * c.z + vp_[7]) / (w * 16), sr = r * focal_ * iw * 1.12f + 1;
  int c0 = floorI((sx - sr) / occStep()), c1 = floorI((sx + sr) / occStep());
  if (c0 < 0) c0 = 0;
  if (c1 >= W_ / occStep()) c1 = W_ / occStep() - 1;
  const int top = (int)(sy - sr);
#ifdef GP4_NEON
  if (nshade_) {  // los edificios que lo tienen detras; entre varios, cada columna puede taparla uno distinto
    const Shade* s[kMaxOcc];
    int n = 0;
    for (int i = 0; i < nshade_; ++i) if (shade_[i]->behind(c.x, c.z, r, r)) s[n++] = shade_[i];
    if (!n) return false;
    for (int k = c0; k <= c1; ++k) {
      int i = 0;
      while (i < n && s[i]->top[k] >= top) ++i;
      if (i == n) return false;
    }
    return c0 <= c1;
  }
#endif
  for (int i = 0; i < nocc_; ++i) {
    if (occ_[i].dist > dist) continue;
    int k = c0;
    while (k <= c1 && occ_[i].top[k] < top) ++k;
    if (k > c1) return true;
  }
  // Varios edificios juntos: cada columna puede taparla uno distinto.
  for (int k = c0; k <= c1; ++k) {
    int i = 0;
    while (i < nocc_ && !(occ_[i].dist <= dist && occ_[i].top[k] < top)) ++i;
    if (i == nocc_) return false;
  }
  return nocc_ > 0;
}

#ifdef GP4_NEON
// Un trozo de suelo es ancho y bajo: con su esfera nunca quedaria tapado. Aqui cuenta lo que ocupa a lo ancho y lo que sube
bool Gfx::covered(V3 c, float r, float up, float down) const {
  const V3 look{vp_[8], vp_[9], vp_[10]}, d = c - cam_.eye;
  const float flat = sqrtf(look.x * look.x + look.z * look.z), w = dot(d, look), y0 = -down * look.y, y1 = up * look.y, w0 = w - r * flat + minF(y0, y1), w1 = w + r * flat + maxF(y0, y1);
  if (w0 < 1) return false;
  const float s = (vp_[0] * c.x + vp_[1] * c.y + vp_[2] * c.z + vp_[3]) / 16 - w * halfW_, rx = r * focal_, lo = s - rx, hi = s + rx;
  int c0 = floorI((halfW_ + lo / (lo < 0 ? w0 : w1)) / occStep()), c1 = floorI((halfW_ + hi / (hi > 0 ? w0 : w1)) / occStep());
  if (c0 < 0) c0 = 0;
  if (c1 >= W_ / occStep()) c1 = W_ / occStep() - 1;
  if (c0 > c1) return false;
  // Fila mas alta del borde superior, en la orilla cercana o en la lejana
  const V3 p{c.x, c.y + up, c.z};
  const float sy = (vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7]) / 16 - (w + y1) * halfH_, lean = look.y * focal_, a = w + y1;
  const float t0 = (sy - r * lean) / (a - r * flat), t1 = (sy + r * lean) / (a + r * flat);
  const int top = floorI(halfH_ + minF(t0, t1)) - 1;
  int8_t back[kMaxOcc];
  for (int i = 0; i < nshade_; ++i) back[i] = -1;
#ifdef GP4_VI
  int ultima = -1;                                 // casi siempre, la que tapaba la columna de al lado
#endif
  for (int k = c0; k <= c1; ++k) {
    int i = 0;
#ifdef GP4_VI
    if (ultima >= 0 && shade_[ultima]->top[k] < top) continue;
#endif
    for (; i < nshade_; ++i) {
      if (shade_[i]->top[k] >= top) continue;
      if (back[i] < 0) back[i] = shade_[i]->behind(c.x, c.z, r, r);
      if (back[i]) break;
    }
    if (i == nshade_) return false;
#ifdef GP4_VI
    ultima = i;
#endif
  }
  return true;
}
#endif
#ifdef GP4_TILES
void Gfx::endScene() {                           // los que esten detras de un edificio los descarta geometry()
  closed_.store(true, std::memory_order_release);
  std::sort(order_, order_ + nobj_, [this](uint16_t a, uint16_t b) { return obj_[a].dist != obj_[b].dist ? obj_[a].dist < obj_[b].dist : a < b; });
  // De la mas cara a la mas barata, segun costaron en la imagen anterior: lo ultimo que se reparte es poca cosa y ningun nucleo espera al otro
  std::sort(seq_, seq_ + strips_, [this](uint8_t a, uint8_t b) { return cost_[a] != cost_[b] ? cost_[a] > cost_[b] : a < b; });
  taken_ = 0;
}
void Gfx::geometry(int core) {
  Core& c = core_[core];
  uint8_t* scratch = buf_.scratch + core * kScratch;
  const bool shut = nocc_ || nshade_;
  for (;;) {
    const int i = nextObj_.fetch_add(1, std::memory_order_relaxed);
    while (i >= ready_.load(std::memory_order_acquire)) {
      if (!closed_.load(std::memory_order_acquire)) continue;      // aun puede haber mas
      if (i >= ready_.load(std::memory_order_acquire)) return;
    }
    const Object& o = obj_[i];
    if (!o.spr && shut && hidden(o)) {
      for (Run *r = run_ + o.firstRun, *const e = r + o.m->ncl; r != e; ++r) r->n = 0;
      ++c.st.occluded;
    } else if (o.spr && o.fig) processFigures(o, c);
    else if (o.spr) processSprites(o, c);
    else processObject(o, c, scratch);
  }
}
void Gfx::collect() {                            // el primero que llega la hace; el otro espera unos microsegundos
  int was = 0;
  if (!listed_.compare_exchange_strong(was, 1, std::memory_order_acquire)) {
    while (listed_.load(std::memory_order_acquire) != 2) {}
    return;
  }
  int n = 0, last = 0;
  farRun_[0] = farRun_[1] = -1;
  for (int i = 0; i < nobj_; ++i) {
    const Object& o = obj_[order_[i]];
    if (farRun_[0] < 0 && o.dist > 40) farRun_[0] = n;
    if (farRun_[1] < 0 && o.dist > 130 && o.dist < 1e8f) farRun_[1] = n;
    for (int r = o.firstRun, a = r, e = r + (o.spr ? 1 : (int)o.m->ncl); r < e; ++r)
      if (!run_[r].n) continue;
      else if (!o.spr && o.m->cl[r - a].flags2 & CF2_LAST) list_[kMaxRuns - ++last] = (uint16_t)r;
      else list_[n++] = (uint16_t)r;
  }
  for (int i = 1; i <= last; ++i) list_[n++] = list_[kMaxRuns - i];   // y lo que suele quedar debajo del suelo, despues del suelo
  nlist_ = n;
  listed_.store(2, std::memory_order_release);
}
#else
void Gfx::endScene() {
#ifdef GP4_NEON
  if (nocc_ || nshade_) {
#else
  if (nocc_) {  // quita lo que queda detras de los edificios
#endif
    int k = 0;
    for (int i = 0; i < nobj_; ++i) {
      const Object& o = obj_[order_[i]];
      if (!o.spr && hidden(o)) {
        ++total_.occluded;
        continue;
      }
      order_[k++] = order_[i];
    }
    nobj_ = k;
  }
  std::sort(order_, order_ + nobj_, [this](uint16_t a, uint16_t b) {
    return obj_[a].dist != obj_[b].dist ? obj_[a].dist < obj_[b].dist : a < b;
  });
  int n = 0;
#ifdef GP4_TILES
  farRun_[0] = farRun_[1] = -1;
#endif
  for (int i = 0; i < nobj_; ++i) {
    Object& o = obj_[order_[i]];
    o.firstRun = (uint16_t)n;
#ifdef GP4_TILES
    if (farRun_[0] < 0 && o.dist > 40) farRun_[0] = n;
    if (farRun_[1] < 0 && o.dist > 130 && o.dist < 1e8f) farRun_[1] = n;
#endif
    n += o.spr ? 1 : o.m->ncl;
  }
  nrun_ = n;  // sin los objetos tapados: sus lotes guardan triangulos de un frame anterior
  nextObj_ = 0;
  taken_ = 0;
  fromTop_ = 0;
  fromBottom_ = 0;
  for (auto& c : core_) {
    c.used = 0;
    c.st = GfxStats{};
  }
}

void Gfx::geometry(int core) {
  Core& c = core_[core];
  uint8_t* scratch = buf_.scratch + core * kScratch;
  int i;
  while ((i = nextObj_.fetch_add(1, std::memory_order_relaxed)) < nobj_) {
    const Object& o = obj_[order_[i]];
#ifdef GP4_TILES
    if (o.spr && o.fig) processFigures(o, c);
    else
#endif
    if (o.spr)
      processSprites(o, c);
    else
      processObject(o, c, scratch);
  }
}

#endif
GP4_HOT void Gfx::processSprites(const Object& o, Core& core) {
  Run& run = run_[o.firstRun];
  run.n = 0;
#ifdef GP4_TILES
  room(core, o.nspr * 2 + 2);
#endif
  const Tex8* tx = o.tex >= 0 ? bank_.tex + o.tex : nullptr;
  STri *t = core.tris + core.used, *const first = t, *const end = core.tris + core.cap;
  const float zn = maxF(cam_.zNear, .6f), scale = focal_ * 16;
  int ymin = 32767, ymax = -32768;
  for (const Sprite *s = o.spr, *e = s + o.nspr; s != e; ++s) {
    const V3 p = s->base;
    const float w = vp_[8] * p.x + vp_[9] * p.y + vp_[10] * p.z + vp_[11];
    if (w < zn) continue;
    const float iw = 1 / w, hw = s->hw * scale * iw, hh = s->h * scale * iw;
    const float cx = (vp_[0] * p.x + vp_[1] * p.y + vp_[2] * p.z + vp_[3]) * iw,
                cy = (vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7]) * iw;
    if (cx + hw < 0 || cx - hw > W_ * 16 || cy < 0 || cy - hh > H_ * 16 || hw < 6 || cy > 16000 || hh > 16000 || hw > 16000) continue;
    if (t + 2 > end) {
      core.st.trisDropped += 2;
      continue;
    }
    const int x0 = roundI(cx - hw), x1 = roundI(cx + hw), y0 = roundI(cy - hh), y1 = roundI(cy);
    if (x0 < -16000 || x1 > 16000 || x1 - x0 < 8 || y1 - y0 < 8) continue;
    int lv = 0;
    int16_t u0 = 0, u1 = 1023;
    if (s->cells > 1) u0 = (int16_t)(s->cell * 1024 / s->cells), u1 = (int16_t)((s->cell + 1) * 1024 / s->cells - 1);
    if (tx) {
      int px = (x1 - x0) >> 4, tw = (1 << tx->wlog) / (s->cells ? s->cells : 1);
      while (tw > px * 3 / 2 && lv < tx->levels - 1) tw >>= 1, ++lv;
    }
    for (int k = 0; k < 2; ++k, ++t) {  // dos triangulos: (arriba-izq, abajo-izq, abajo-der) y (arriba-izq, arriba-der, abajo-der)
      const int xs[3] = {x0, k ? x1 : x0, x1}, ys[3] = {y0, k ? y0 : y1, y1};
      const int16_t us[3] = {u0, k ? u1 : u0, u1}, vs[3] = {0, (int16_t)(k ? 0 : 1023), 1023};
      for (int j = 0; j < 3; ++j) {
        t->x[j] = (int16_t)xs[j];
        t->y[j] = (int16_t)ys[j];
        t->iw[j] = iw;
        t->uv[j][0] = us[j];
        t->uv[j][1] = vs[j];
        t->l[j] = s->light;
      }
      t->info = (uint8_t)lv;
    }
    if (y0 < ymin) ymin = y0;
    if (y1 > ymax) ymax = y1;
  }
  const int n = (int)(t - first);
  core.st.trisOut += n;
  core.used += n;
  if (!n) return;
  run.tri = first;
  run.n = (uint16_t)n;
  run.flags = o.flags;
#ifdef GP4_NEON
  run.alpha = tx ? 24 | 0x80 : 24;  // la marca dice que son rectangulos: se rellenan por otro camino mas corto
#else
  run.alpha = 24;
#endif
  run.tex = tx;
  run.texels = bank_.texels;
#ifdef GP4_TILES
  run.lut = palette(o.pal);
#else
  run.lut = buf_.lut + (size_t)o.pal * kLevels * kColors;
#endif
  run.y0 = (int16_t)((ymin + 7) >> 4);
  run.y1 = (int16_t)((ymax + 7) >> 4);
}

GP4_HOT void Gfx::processObject(const Object& o, Core& core, uint8_t* scratch) {
  const Mesh& m = *o.m;
  const M4& w = o.world;
  TVert* tv = (TVert*)scratch;
  const int W16 = W_ * 16, H16 = H_ * 16;
  const float zn = cam_.zNear;
  Xf x;
  makeXf(x, vp_, w, m.scale, env_.sunDir);
  const float s0 = dot({w.m[0], w.m[1], w.m[2]}, {w.m[0], w.m[1], w.m[2]}),
              s1 = dot({w.m[4], w.m[5], w.m[6]}, {w.m[4], w.m[5], w.m[6]}),
              s2 = dot({w.m[8], w.m[9], w.m[10]}, {w.m[8], w.m[9], w.m[10]});
  const float smax = sqrtf(maxF(s0, maxF(s1, s2)));
  // Planos y camara en espacio del modelo, para probar grupos sin transformarlos.
  float pl[5][4];
  bool objIn = true;
  for (int i = 0; i < 5; ++i) {
    const float* p = planes_[i];
    for (int k = 0; k < 3; ++k) pl[i][k] = p[0] * w.m[k * 4] + p[1] * w.m[k * 4 + 1] + p[2] * w.m[k * 4 + 2];
    pl[i][3] = p[0] * w.m[12] + p[1] * w.m[13] + p[2] * w.m[14] + p[3];
    if (pl[i][0] * m.bound.c.x + pl[i][1] * m.bound.c.y + pl[i][2] * m.bound.c.z + pl[i][3] < m.bound.r * smax)
      objIn = false;
  }
  const V3 rel = cam_.eye - w.pos();
  const V3 eye{dot(rel, {w.m[0], w.m[1], w.m[2]}) / s0, dot(rel, {w.m[4], w.m[5], w.m[6]}) / s1,
               dot(rel, {w.m[8], w.m[9], w.m[10]}) / s2};
  const bool uniform = fabsf(s0 - s1) < .02f * s0 && fabsf(s0 - s2) < .02f * s0;
#ifdef GP4_NEON
  const bool ground = nshade_ && o.dist >= 1e9f, part = o.bottom < H_;
#endif
  Xf bx[16];
  if (o.bones)
    for (int i = 0; i < 16; ++i) makeXf(bx[i], vp_, w * o.bones[i], m.scale, env_.sunDir);

  for (uint32_t ci = 0; ci < m.ncl; ++ci) {
    const Cluster& c = m.cl[ci];
    Run& run = run_[o.firstRun + ci];
    run.n = 0;
    ++core.st.clusters;
    bool in = objIn;
    if (!in) {
      in = true;
      bool out = false;
      const float r = (o.bones ? m.bound.r : c.r) * smax;
      const V3 cc = o.bones ? m.bound.c : V3{c.cx, c.cy, c.cz};
      for (int i = 0; i < 5; ++i) {
        const float d = pl[i][0] * cc.x + pl[i][1] * cc.y + pl[i][2] * cc.z + pl[i][3];
        if (d < -r) {
          out = true;
          break;
        }
        if (d < r) in = false;
      }
      if (out) {
        ++core.st.clustersCulled;
        continue;
      }
    }
    if (c.coneSin != 255 && uniform) {
      const V3 d{c.cx - eye.x, c.cy - eye.y, c.cz - eye.z};
#ifdef GP4_SJL
      // Bits 3 a 7 de flags2: cuanto se acerca el grupo a quien mira, a lo largo de su eje, en 1/30 del radio (mas uno; 0, no se sabe). Una pared de 60 m tiene
      // una esfera de 30 y casi ningun grosor: con la esfera no se descartaba nunca
      const float sn = c.coneSin * (1 / 254.f);
      const int fondo = c.flags2 >> 3 & 31;
      const float tope = fondo ? len(d) * sn + c.r * ((float)(fondo - 1) * (1 / 30.f) + sn) : len(d) * sn + c.r;
      if ((d.x * c.ax + d.y * c.ay + d.z * c.az) * (1 / 127.f) >= tope) {
#else
      if ((d.x * c.ax + d.y * c.ay + d.z * c.az) * (1 / 127.f) >= len(d) * (c.coneSin * (1 / 254.f)) + c.r) {
#endif
        ++core.st.clustersCulled;
        continue;
      }
    }
#ifdef GP4_NEON
    if (ground && covered(w.point({c.cx, c.cy, c.cz}), c.r, c.r * .35f + 1, c.r * .35f + 1)) {
      ++core.st.clustersCulled;
      continue;
    }
    if (part) {  // de un edificio medio tapado, los grupos que quedan enteros por debajo de lo visible
      const V3 q = w.point({c.cx, c.cy, c.cz});
      const float z = vp_[8] * q.x + vp_[9] * q.y + vp_[10] * q.z + vp_[11], r = c.r * smax;
      if (z - r > 1 && (vp_[4] * q.x + vp_[5] * q.y + vp_[6] * q.z + vp_[7]) / (16 * z) - r * focal_ * 1.12f / (z - r) - 1 > (float)o.bottom) {
        ++core.st.clustersCulled;
        continue;
      }
    }
#endif
    const PVtx* v = m.v + c.vofs;
    const uint8_t* id = m.idx + c.iofs;
    const bool two = c.flags & CF_TWOSIDED;
    core.st.verts += c.nv;
    core.st.trisIn += c.nt;
    if (o.bones) {
      transformSkinned(v, c.nv, bx, tv, zn, W16, H16);
      in = false;
    } else if (in)
      transformRigid<true>(v, c.nv, x, tv, zn, W16, H16, two);
    else
      transformRigid<false>(v, c.nv, x, tv, zn, W16, H16, two);

    if (o.boost)
      for (int i = 0; i < c.nv; ++i) {
        const int l = tv[i].l + o.boost;
        tv[i].l = (uint8_t)(l > 252 ? 252 : l);
      }
    if (c.flags2 & CF2_SCROLL)
      for (int i = 0; i < c.nv; ++i) tv[i].u = (int16_t)(tv[i].u + scrollU_), tv[i].v = (int16_t)(tv[i].v + scrollV_);
    if (c.flags & CF_UNLIT)
      for (int i = 0; i < c.nv; ++i) tv[i].l = 252;
    if (c.flags & CF_SHADOW)
      for (int i = 0; i < c.nv; ++i) tv[i].l = v[i].ao < 2 ? 2 : v[i].ao;
    if (c.flags & CF_MATCAP) {
      // Reflejo del entorno: vector reflejado -> textura (arriba cielo, abajo suelo).
      V3 d = norm(V3{c.cx, c.cy, c.cz} - eye);
      const V3 sd = norm(cross(d, {0, 1, 0}));
      const int dx = (int)(d.x * 256), dy = (int)(d.y * 256), dz = (int)(d.z * 256), sx = (int)(sd.x * 256),
                sz = (int)(sd.z * 256);
      for (int i = 0; i < c.nv; ++i) {
        const int nx = v[i].nx, ny = v[i].ny, nz = v[i].nz, dn = (dx * nx + dy * ny + dz * nz) >> 6;  // 2*dn en 1/256
        const int ry = dy - ((dn * ny) >> 7), rs = -((dn * (nx * sx + nz * sz)) >> 15);
        tv[i].v = (int16_t)(512 - ry * 2 + (ry >> 4));
        tv[i].u = (int16_t)(512 + rs + (rs >> 1));
      }
    }

#ifdef GP4_TILES
    room(core, in ? c.nt : c.nt + c.nt / 2 + 8);
#endif
    Emitter e;
    e.out = core.tris + core.used;
    e.end = core.tris + core.cap;
#ifdef GP4_NEON
    e.bottom = o.bottom * 16;
#endif
    const STri* first = e.out;
    const bool ownTex = c.tex >= kLocalTex;
    const Tex8* tx = c.tex < 0 ? nullptr : ownTex ? m.local->tex + (c.tex - kLocalTex) : bank_.tex + c.tex;
    e.texArea = tx ? (float)(1 << (tx->wlog + tx->hlog)) * (256.f / (kUvOne * kUvOne)) : 0.f;
    e.maxLevel = tx ? tx->levels - 1 : 0;
#if defined(GP4_VI) && defined(GP4_TILES)
#define SIGUE return
    auto triangulo = [&](const uint8_t* id) {
#else
#define SIGUE continue
    for (const uint8_t* end = id + c.nt * 3; id != end; id += 3) {
#endif
      const TVert *A = tv + id[0], *B = tv + id[1], *C = tv + id[2];
      if (!in) {
        if (A->oc & B->oc & C->oc) SIGUE;
        if ((A->oc | B->oc | C->oc) & (OC_NEAR | OC_GUARD)) {
          CVert cv[3];
          for (int k = 0; k < 3; ++k) {
            const PVtx& p = v[id[k]];
            const float px = p.x, py = p.y, pz = p.z;
            auto eval = [&](const Xf& t, CVert& q) {
              q.x = t.m[0] * px + t.m[1] * py + t.m[2] * pz + t.m[3];
              q.y = t.m[4] * px + t.m[5] * py + t.m[6] * pz + t.m[7];
              q.w = t.m[8] * px + t.m[9] * py + t.m[10] * pz + t.m[11];
            };
            if (o.bones) {
              CVert a, b;
              eval(bx[p.bones >> 4], a);
              eval(bx[p.bones & 15], b);
#ifdef GP4_VI
              const float f = (p.weight | 128) / 255.f;     // el bit alto es la marca de repetido
#else
              const float f = p.weight / 255.f;
#endif
              cv[k].x = mix(b.x, a.x, f);
              cv[k].y = mix(b.y, a.y, f);
              cv[k].w = mix(b.w, a.w, f);
            } else
              eval(x, cv[k]);
            const TVert& t = tv[id[k]];
            cv[k].u = t.u;
            cv[k].v = t.v;
            cv[k].same = t.oc & (OC_NEAR | OC_GUARD) ? nullptr : &t;
            cv[k].l = c.flags & CF_UNLIT    ? 252
                      : c.flags & CF_SHADOW ? p.ao
                                            : lightOf(p, o.bones ? bx[p.bones >> 4] : x, two);
          }
          clipAndEmit(cv, e, zn, two);
          SIGUE;
        }
      }
      const int area = (B->x - A->x) * (C->y - A->y) - (C->x - A->x) * (B->y - A->y);
      if (area >= 0 && (!two || area == 0)) SIGUE;
      e.emit(A, B, C, area);
#undef SIGUE
#if defined(GP4_VI) && defined(GP4_TILES)
    };
    const uint8_t* const end = id + c.nt * 3;
    // Primero las caras de cuatro lados. A 800x480 se pinta por bloques, de otra manera, y van como dos triangulos
    const uint8_t* const q4 = pairs_ ? id : id + cuatros(c) * 6;
    for (const uint8_t* q = id; q != end; q += 3) {
      if (q < q4) {
        const TVert *A = tv + q[0], *B = tv + q[1], *C = tv + q[2], *D = tv + q[5];
        if (in || !((A->oc | B->oc | C->oc | D->oc) & (OC_NEAR | OC_GUARD))) {
          if ((!in && A->oc & B->oc & C->oc & D->oc) || e.emit4(A, B, C, D, two)) { q += 3; continue; }
        }
        triangulo(q), q += 3;                      // no puede ser: por separado
      }
      triangulo(q);
    }
#else
    }
#endif
    const int n = (int)(e.out - first);
    core.st.trisDropped += e.dropped;
    core.st.trisOut += n;
    core.used += n;
    if (!n) continue;
    run.tri = first;
    run.n = (uint16_t)n;
    run.flags = c.flags;
    run.alpha = c.alpha;
    run.tex = tx;
    run.texels = ownTex ? m.local->texels : bank_.texels;
    uint32_t pal = c.pal;
    for (int i = 0; i < o.nrc; ++i)
      if (o.rc[i].from == pal) {
        pal = o.rc[i].to;
        break;
      }
#ifdef GP4_TILES
    run.lut = pal >= kLocalPal ? m.local->lut + (size_t)(pal - kLocalPal) * kLevels * kColors : palette((int)pal);
#else
    run.lut = pal >= kLocalPal ? m.local->lut + (size_t)(pal - kLocalPal) * kLevels * kColors
                               : buf_.lut + (size_t)pal * kLevels * kColors;
#endif
    run.y0 = (int16_t)((e.ymin + 7) >> 4);
    run.y1 = (int16_t)((e.ymax + 7) >> 4);
#ifdef GP4_NEON
    if (run.y1 > o.bottom) run.y1 = o.bottom;
#endif
  }
}

GfxStats Gfx::stats() const {
  GfxStats s = total_;
  for (auto& c : core_) {
    s.clusters += c.st.clusters;
    s.clustersCulled += c.st.clustersCulled;
    s.trisIn += c.st.trisIn;
    s.trisOut += c.st.trisOut;
    s.trisDropped += c.st.trisDropped;
#ifdef GP4_TILES
    s.occluded += c.st.occluded;
#endif
#ifdef GP4_TILES
    s.figures += c.st.figures;
#endif
    s.verts += c.st.verts;
  }
  return s;
}
}  // namespace gp4
