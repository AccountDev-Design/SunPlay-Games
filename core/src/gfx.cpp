// Preparacion del frame, etapa de geometria, luz y atmosfera.
#include "gp4/gfx.h"
#include <algorithm>
#include <cstring>
#include "gfx_internal.h"
namespace gp4 {
namespace {

// Vertice ya proyectado (16 bytes).
struct TVert {
  int16_t x, y;  // 1/16 de pixel
  float iw;      // 1/w; <0 si esta detras del plano cercano
  int16_t u, v;
  uint8_t l, oc;  // luz y codigo de recorte
#ifdef GP4_LUZ
  uint8_t f, pad;  // cuanto mira hacia la linterna
#else
  uint16_t pad;
#endif
};
static_assert(sizeof(TVert) == 16, "TVert debe ocupar 16 bytes");

enum : uint8_t { OC_L = 1, OC_R = 2, OC_T = 4, OC_B = 8, OC_NEAR = 16, OC_GUARD = 32 };
constexpr int kGuard = 16300;          // +-1018 px: el area cabe en 32 bits
constexpr float kAmbientLevel = .42f;  // fraccion de la escala de luz reservada a la sombra

struct Xf {                // transformacion de un objeto o de un hueso
  float m[12];             // filas: x*16, y*16, w (posicion en unidades de PVtx)
  int32_t lx, ly, lz, up;  // sol y vertical en espacio del modelo
#ifdef GP4_LUZ
  int32_t amb;             // luz de sombra
#endif
};

inline uint16_t pack565(float r, float g, float b) {
  int R = (int)(clampf(r, 0, 1) * 31 + .5f), G = (int)(clampf(g, 0, 1) * 63 + .5f),
      B = (int)(clampf(b, 0, 1) * 31 + .5f);
  return (uint16_t)(R << 11 | G << 5 | B);
}

#ifdef GP4_LUZ
float gAmb = 1, gSun = 1, gFlash = 0;  // ganancias de la escena en curso
// Una direccion del mundo, en espacio del modelo, con |v| = k para una normal de 127
void toModel(const M4& w, V3 d, float k, int32_t* out) {
  for (int i = 0; i < 3; ++i) {
    const V3 c{w.m[i * 4], w.m[i * 4 + 1], w.m[i * 4 + 2]};
    out[i] = (int32_t)(dot(c, d) / sqrtf(dot(c, c) + 1e-12f) * k);
  }
}
#endif
void makeXf(Xf& x, const float* vp, const M4& w, float s, V3 sun) {
  for (int r = 0; r < 3; ++r) {
    const float a = vp[r * 4], b = vp[r * 4 + 1], c = vp[r * 4 + 2];
    for (int k = 0; k < 3; ++k) x.m[r * 4 + k] = (a * w.m[k * 4] + b * w.m[k * 4 + 1] + c * w.m[k * 4 + 2]) * s;
    x.m[r * 4 + 3] = a * w.m[12] + b * w.m[13] + c * w.m[14] + vp[r * 4 + 3];
  }
  int32_t* out = &x.lx;
#ifdef GP4_LUZ
  const float k = (1 - kAmbientLevel) * 255.f / 127.f * 256.f * gSun;
  x.amb = (int32_t)(kAmbientLevel * .78f * 255 * gAmb + gFlash * 150);
#else
  const float k = (1 - kAmbientLevel) * 255.f / 127.f * 256.f;
#endif
  for (int i = 0; i < 3; ++i) {
    V3 c{w.m[i * 4], w.m[i * 4 + 1], w.m[i * 4 + 2]};
    float inv = 1.f / sqrtf(dot(c, c) + 1e-12f);
    out[i] = (int32_t)(dot(c, sun) * inv * k);
    if (i == 1) x.up = (int32_t)(c.y * inv * kAmbientLevel * .22f * 255.f / 127.f * 256.f);
#ifdef GP4_LUZ
    if (i == 1) x.up = (int32_t)((float)x.up * gAmb);
#endif
  }
}

inline int lightOf(const PVtx& v, const Xf& x, bool twoSided) {
  int d = (v.nx * x.lx + v.ny * x.ly + v.nz * x.lz) >> 8;
  if (d < 0) d = twoSided ? -d : 0;
#ifdef GP4_LUZ
  int a = x.amb + ((v.ny * x.up) >> 8);
#else
  int a = (int)(kAmbientLevel * .78f * 255) + ((v.ny * x.up) >> 8);
#endif
  int l = ((a + d) * (v.ao + 1)) >> 8;
  return l < 2 ? 2 : l > 252 ? 252 : l;  // margen para el redondeo al interpolar
}

inline float asFloat(int v) { return (float)v; }

// Transforma un grupo entero. INSIDE: el grupo cabe entero en pantalla, no hace
// falta calcular codigos de recorte.
template <bool INSIDE>
GP4_HOT void transformRigid(const PVtx* v, int n, const Xf& x, TVert* o, float zn, int W16, int H16, bool two) {
  const float a0 = x.m[0], a1 = x.m[1], a2 = x.m[2], a3 = x.m[3], b0 = x.m[4], b1 = x.m[5], b2 = x.m[6], b3 = x.m[7],
              c0 = x.m[8], c1 = x.m[9], c2 = x.m[10], c3 = x.m[11];
  for (const PVtx* e = v + n; v != e; ++v, ++o) {
    const float px = asFloat(v->x), py = asFloat(v->y), pz = asFloat(v->z);
    const float w = c0 * px + c1 * py + c2 * pz + c3;
    if (!INSIDE && w < zn) {
      o->iw = -1;
      o->oc = OC_NEAR;
      o->u = v->u;
      o->v = v->v;
#ifdef GP4_LUZ
      o->l = (uint8_t)lightOf(*v, x, two);
#endif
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
      l = (l * v->weight + lightOf(*v, B, false) * (255 - v->weight)) >> 8;
    }
    o->u = v->u;
    o->v = v->v;
    if (w < zn) {
      o->iw = -1;
      o->oc = OC_NEAR;
#ifdef GP4_LUZ
      o->l = (uint8_t)l;
#endif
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
#ifdef GP4_LUZ
    t->f[0] = a->f;
    t->f[1] = b->f;
    t->f[2] = c->f;
#endif
    if (a->y < ymin) ymin = a->y;
    if (c->y > ymax) ymax = c->y;
    int info = 0;
    if (texArea > 0) {
      // Nivel de mip = log2(texeles por pixel)/2, leido del exponente del float.
      int uvc = (b->u - a->u) * (c->v - a->v) - (c->u - a->u) * (b->v - a->v);
      if (uvc < 0) uvc = -uvc;
      if (area < 0) area = -area;
      int lv = (floatBits(asFloat(uvc) * texArea) - floatBits(asFloat(area)) + (1 << 23)) >> 24;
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
#ifdef GP4_LUZ
  float f = 0;
#endif
};  // antes de dividir, para recortar
// `same`: vertice original sin tocar. Se reutiliza su proyeccion exacta para que el
// triangulo recortado encaje al milimetro con sus vecinos sin recortar.
CVert mixC(const CVert& a, const CVert& b, float t) {
  return {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.w, b.w, t), mix(a.u, b.u, t),
          mix(a.v, b.v, t), mix(a.l, b.l, t), nullptr
#ifdef GP4_LUZ
          , mix(a.f, b.f, t)
#endif
          };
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
#ifdef GP4_LUZ
    t[i].f = (uint8_t)p[i].f;
#endif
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
#ifdef GP4_NEON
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
static void lightPalette(const Palette& p, const Environment& e, uint16_t* out) {
#ifdef GP4_LUZ   // bombillas y candiles
  static const float kGlowRgb[kGlowGroups][3] = {{255, 196, 112}, {255, 214, 150}, {255, 160, 84}, {190, 208, 232}};
#elif defined(GP4_NEON)  // tonos de ventana de Neon Requiem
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
  for (; budget > 0 && relit_ < (int)bank_.npal; --budget, ++relit_)
    lightPalette(bank_.pal[relit_], env_, buf_.lut + relit_ * kLevels * kColors);
}

void Gfx::beginFrame(const Camera& c) {
  cam_ = c;
  view_ = c.view();
#ifdef GP4_NEON
  nshade_ = 0;
#endif
  nobj_ = nrun_ = nocc_ = 0;
  total_ = GfxStats{};
#ifdef GP4_LUZ
  nlamp_ = 0, torch_.on = false, shadowMap_ = nullptr;
  gAmb = env_.ambGain, gSun = env_.sunGain, gFlash = env_.flash;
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
  for (int x = 0; x < W_; ++x)
    skyCol_[x] = (uint16_t)((int)((yaw + atanf((x + .5f - halfW_) / focal_)) * (1024 / (2 * PI)) + 4096) & 1023);
  for (int y = 0; y < H_; ++y) {
    V3 d = norm(fwd + up * ((halfH_ - y - .5f) / focal_));
    const float e = clampf(d.y, 0, 1);
    const float lv = 31.f * sqrtf(clampf(e * 1.15f, 0, 1));
    const int a = (int)(lv + ((y & 1) ? .25f : .75f)), b = (int)(lv + ((y & 1) ? .99f : .5f));
    skyRow_[y].lut[0] = skyLut_ + (a > 31 ? 31 : a) * kColors;
    skyRow_[y].lut[1] = skyLut_ + (b > 31 ? 31 : b) * kColors;
    skyRow_[y].tex = bank_.sky + (int)(63 * (1 - sqrtf(clampf(e * 1.3f, 0, 1)))) * 1024;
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
void Gfx::skySprites(int y0, int y1) {
  for (int i = 0; i < ndot_; ++i) {
    const Dot& d = dot_[i];
    for (int y = d.y - d.r < y0 ? y0 : d.y - d.r; y <= d.y + d.r && y < y1; ++y) {
      const int dy = y - d.y, hw = d.r ? (int)sqrtf((float)(d.r * d.r - dy * dy) + .5f) : 0;
      uint16_t* c = buf_.work + y * 2 * kPitch;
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
  ++nobj_;
  nrun_ += m.ncl;
}

#ifdef GP4_NEON
// Primera y ultima columna con algo pintado en cada fila de cada celda del atlas: las esquinas de humo y halos estan vacias
void Gfx::trim(int tex, int cells, uint8_t* mem) {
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
        *mem++ = (uint8_t)a, *mem++ = (uint8_t)(b + 1);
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
  ++nobj_;
  ++nrun_;
}

// ---- Oclusion --------------------------------------------------------------------
// Un edificio tapa, en cada columna de pantalla, todo lo que esta detras y por debajo
// de su tejado (el suelo es continuo: lo que quedaria mas abajo lo tapa el terreno).
void Gfx::occluder(const Occluder& o) {
  if (nocc_ < kMaxOcc) addOccluder(o);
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
  int c0 = floorI((sx - sr) / kOccStep), c1 = floorI((sx + sr) / kOccStep);
  if (c0 < 0) c0 = 0;
  if (c1 >= W_ / kOccStep) c1 = W_ / kOccStep - 1;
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
  int c0 = floorI((halfW_ + lo / (lo < 0 ? w0 : w1)) / kOccStep), c1 = floorI((halfW_ + hi / (hi > 0 ? w0 : w1)) / kOccStep);
  if (c0 < 0) c0 = 0;
  if (c1 >= W_ / kOccStep) c1 = W_ / kOccStep - 1;
  if (c0 > c1) return false;
  // Fila mas alta del borde superior, en la orilla cercana o en la lejana
  const V3 p{c.x, c.y + up, c.z};
  const float sy = (vp_[4] * p.x + vp_[5] * p.y + vp_[6] * p.z + vp_[7]) / 16 - (w + y1) * halfH_, lean = look.y * focal_, a = w + y1;
  const float t0 = (sy - r * lean) / (a - r * flat), t1 = (sy + r * lean) / (a + r * flat);
  const int top = floorI(halfH_ + minF(t0, t1)) - 1;
  int8_t back[kMaxOcc];
  for (int i = 0; i < nshade_; ++i) back[i] = -1;
  for (int k = c0; k <= c1; ++k) {
    int i = 0;
    for (; i < nshade_; ++i) {
      if (shade_[i]->top[k] >= top) continue;
      if (back[i] < 0) back[i] = shade_[i]->behind(c.x, c.z, r, r);
      if (back[i]) break;
    }
    if (i == nshade_) return false;
  }
  return true;
}
#endif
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
  for (int i = 0; i < nobj_; ++i) {
    Object& o = obj_[order_[i]];
    o.firstRun = (uint16_t)n;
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
    if (o.spr)
      processSprites(o, c);
    else
      processObject(o, c, scratch);
  }
}

GP4_HOT void Gfx::processSprites(const Object& o, Core& core) {
  Run& run = run_[o.firstRun];
  run.n = 0;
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
#ifdef GP4_LUZ
  run.torch = 0;
#endif
#ifdef GP4_NEON
  run.alpha = tx ? 24 | 0x80 : 24;  // la marca dice que son rectangulos: se rellenan por otro camino mas corto
#else
  run.alpha = 24;
#endif
  run.tex = tx;
  run.texels = bank_.texels;
  run.lut = buf_.lut + (size_t)o.pal * kLevels * kColors;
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

#ifdef GP4_LUZ
  // Que lamparas llegan al objeto. `one`: es pequeno, y le llegan como una sola direccion
  const V3 wc = w.point(m.bound.c);
  const float wr = m.bound.r * smax;
  const bool one = o.bones || wr < 1.3f || !uniform;
  uint8_t near[kMaxLamps];
  int nl = 0;
  V3 sum{0, 0, 0};
  float flat = 0;
  for (int i = 0; i < nlamp_; ++i) {
    const V3 e = lamp_[i].p - wc;
    const float d2 = dot(e, e), reach = lamp_[i].r + wr;
    if (d2 > reach * reach) continue;
    near[nl++] = (uint8_t)i;
    if (one) { const float t = maxF(0, 1 - d2 / (lamp_[i].r * lamp_[i].r)), g = t * t * lamp_[i].power; sum = sum + e * (g / sqrtf(d2 + .01f)), flat += g; }
  }
  int32_t lb[16][3], tb[16][3];
  const bool plus = one && nl && flat > .004f;
  const int soft = (int)(flat * 40);
  if (plus || (one && torch_.on)) {
    const V3 e = norm(torch_.p - wc);
    for (int i = 0; i < (o.bones ? 16 : 1); ++i) {
      const M4 b = o.bones ? w * o.bones[i] : w;
      if (plus) toModel(b, sum, 190.f / 127.f * 256.f, lb[i]);
      if (torch_.on) toModel(b, e, 229.f / 127.f * 256.f, tb[i]);
    }
  }
#endif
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
      if ((d.x * c.ax + d.y * c.ay + d.z * c.az) * (1 / 127.f) >= len(d) * (c.coneSin * (1 / 254.f)) + c.r) {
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

#ifdef GP4_LUZ
    const V3 cw = o.bones || !uniform ? wc : w.point({c.cx, c.cy, c.cz});
    const float cr = o.bones ? wr : c.r * smax;
    const bool lit = !(c.flags & (CF_UNLIT | CF_SHADOW));
    // Lamparas cercanas. A lo pequeno y a los personajes les llega como una sola direccion
    if (lit && nl) {
      if (one) {
        if (plus) for (int i = 0; i < c.nv; ++i) {
          const int32_t* L = o.bones ? lb[v[i].bones >> 4] : lb[0];
          int d = (v[i].nx * L[0] + v[i].ny * L[1] + v[i].nz * L[2]) >> 8;
          if (d < 0) d = two ? -d : 0;
          const int l = tv[i].l + (((d + soft) * (v[i].ao + 256)) >> 9);
          tv[i].l = (uint8_t)(l > 252 ? 252 : l);
        }
      } else for (int k = 0; k < nl; ++k) {
        const Lamp& q = lamp_[near[k]];
        const V3 e = q.p - cw;
        const float reach = q.r + cr;
        if (dot(e, e) > reach * reach) continue;
        const V3 r0 = q.p - w.pos();
        const float ms = 1 / (smax * m.scale), is = 1 / (smax * smax);   // lampara en unidades de la malla
        const V3 L{dot(r0, {w.m[0], w.m[1], w.m[2]}) * is / m.scale, dot(r0, {w.m[4], w.m[5], w.m[6]}) * is / m.scale, dot(r0, {w.m[8], w.m[9], w.m[10]}) * is / m.scale};
        const float R = q.r * ms, iR2 = 1 / (R * R), gain = q.power * 190.f, bias = .22f * gain;
        for (int i = 0; i < c.nv; ++i) {
          const float x0 = L.x - asFloat(v[i].x), y0 = L.y - asFloat(v[i].y), z0 = L.z - asFloat(v[i].z), d2 = x0 * x0 + y0 * y0 + z0 * z0, t = 1 - d2 * iR2;
          if (t <= 0) continue;
          float n = (asFloat(v[i].nx) * x0 + asFloat(v[i].ny) * y0 + asFloat(v[i].nz) * z0) * (1 / 127.f) / sqrtf(d2 + 1.f);
          if (n < 0) n = two ? -n : 0;
          const int l = tv[i].l + ((int)(t * t * (bias + n * gain)) * (v[i].ao + 256) >> 9);
          tv[i].l = (uint8_t)(l > 252 ? 252 : l);
        }
      }
    }
    run.torch = lit && torch_.on && !(c.flags & CF_BLEND) && torchHits(cw, cr);
    if (run.torch) {
      if (one) for (int i = 0; i < c.nv; ++i) {
        const int32_t* L = o.bones ? tb[v[i].bones >> 4] : tb[0];
        int d = 26 + ((v[i].nx * L[0] + v[i].ny * L[1] + v[i].nz * L[2]) >> 8);
        if (d < 0) d = two ? -d : 0;
        tv[i].f = (uint8_t)(d > 255 ? 255 : d);
      } else {
        const V3 r0 = torch_.p - w.pos();
        const float is = 1 / (smax * smax * m.scale);
        const V3 L{dot(r0, {w.m[0], w.m[1], w.m[2]}) * is, dot(r0, {w.m[4], w.m[5], w.m[6]}) * is, dot(r0, {w.m[8], w.m[9], w.m[10]}) * is};
        for (int i = 0; i < c.nv; ++i) {
          const float x0 = L.x - asFloat(v[i].x), y0 = L.y - asFloat(v[i].y), z0 = L.z - asFloat(v[i].z);
          float n = (asFloat(v[i].nx) * x0 + asFloat(v[i].ny) * y0 + asFloat(v[i].nz) * z0) * (215.f / 127.f) / sqrtf(x0 * x0 + y0 * y0 + z0 * z0 + 1.f);
          if (n < 0) n = two ? -n : n * .3f;
          const int d = 40 + (int)n;
          tv[i].f = (uint8_t)(d < 0 ? 0 : d);
        }
      }
    }
#endif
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
    for (const uint8_t* end = id + c.nt * 3; id != end; id += 3) {
      const TVert *A = tv + id[0], *B = tv + id[1], *C = tv + id[2];
      if (!in) {
        if (A->oc & B->oc & C->oc) continue;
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
              const float f = p.weight / 255.f;
              cv[k].x = mix(b.x, a.x, f);
              cv[k].y = mix(b.y, a.y, f);
              cv[k].w = mix(b.w, a.w, f);
            } else
              eval(x, cv[k]);
            const TVert& t = tv[id[k]];
            cv[k].u = t.u;
            cv[k].v = t.v;
            cv[k].same = t.oc & (OC_NEAR | OC_GUARD) ? nullptr : &t;
#ifdef GP4_LUZ
            cv[k].l = t.l, cv[k].f = t.f;   // ya con lamparas: tambien se calculan detras de la camara
#else
            cv[k].l = c.flags & CF_UNLIT    ? 252
                      : c.flags & CF_SHADOW ? p.ao
                                            : lightOf(p, o.bones ? bx[p.bones >> 4] : x, two);
#endif
          }
          clipAndEmit(cv, e, zn, two);
          continue;
        }
      }
      const int area = (B->x - A->x) * (C->y - A->y) - (C->x - A->x) * (B->y - A->y);
      if (area >= 0 && (!two || area == 0)) continue;
      e.emit(A, B, C, area);
    }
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
    run.lut = pal >= kLocalPal ? m.local->lut + (size_t)(pal - kLocalPal) * kLevels * kColors
                               : buf_.lut + (size_t)pal * kLevels * kColors;
    run.y0 = (int16_t)((e.ymin + 7) >> 4);
    run.y1 = (int16_t)((e.ymax + 7) >> 4);
#ifdef GP4_NEON
    if (run.y1 > o.bottom) run.y1 = o.bottom;
#endif
  }
}

#ifdef GP4_LUZ
// ---- Linterna --------------------------------------------------------------------------------
void Gfx::torch(const Torch& t, uint16_t* mem) {
  torch_ = t, torch_.dir = norm(t.dir), shadowMap_ = mem;
  if (!t.on) return;
  const V3 f = torch_.dir;
  tr_ = norm(cross(fabsf(f.y) > .95f ? V3{1, 0, 0} : V3{0, 1, 0}, f)), tu_ = cross(f, tr_);
  const float* v = view_.m;
  const V3 X{v[0], v[4], v[8]}, Y{v[1], v[5], v[9]}, Z{-v[2], -v[6], -v[10]}, o = t.p - cam_.eye;
  auto axis = [&](V3 a, float* k, float& k3) {   // P = eye + w * (Z + X * (x - cx) / f - Y * (y - cy) / f)
    const float x = dot(a, X) / focal_, y = -dot(a, Y) / focal_;
    k[0] = dot(a, Z) + x * (.5f - halfW_) + y * (.5f - halfH_), k[1] = x, k[2] = y, k3 = dot(a, o);
  };
  axis(tr_, tv_.a, tv_.a3), axis(tu_, tv_.b, tv_.b3), axis(f, tv_.c, tv_.c3);
  tv_.zs = zScale_ * 65536.f, tv_.inv = 1 / t.tanOut, tv_.att = att_, tv_.attK = 128 / t.range, tv_.shadow = mem, tv_.step = t.step;
  for (int i = 0; i <= 128; ++i) { const float d = (float)i / 128, q = d * t.range * (1 / 11.f); att_[i] = t.power * 205.f * 65536.f * (1 - d * d) / (1 + q * q); }
  if (mem) memset(mem, 0xFF, kShadowMap * kShadowMap * 2);
}
bool Gfx::torchHits(V3 c, float r) const {
  const V3 d = c - torch_.p;
  const float z = dot(d, torch_.dir);
  if (z < -r || z > torch_.range + r) return false;
  const float a = dot(d, tr_), b = dot(d, tu_), side = sqrtf(a * a + b * b);
  return side < maxF(z, 0) * torch_.tanOut + r * sqrtf(1 + torch_.tanOut * torch_.tanOut);
}
void Gfx::torchCaster(V3 a, V3 b, float ra, float rb) {
  if (!torch_.on || !shadowMap_) return;
  const V3 f = torch_.dir;
  V3 p = a - torch_.p, q = b - torch_.p;
  float zp = dot(p, f), zq = dot(q, f);
  if ((zp < .35f && zq < .35f) || minF(zp, zq) > torch_.range * .8f) return;
  if (zp < .35f) { const float t = (.35f - zp) / (zq - zp); p = lerp(p, q, t), ra = mix(ra, rb, t), zp = .35f; }
  if (zq < .35f) { const float t = (.35f - zq) / (zp - zq); q = lerp(q, p, t), rb = mix(rb, ra, t), zq = .35f; }
  const float k = kShadowMap * .5f / torch_.tanOut, h = kShadowMap * .5f;
  const float x0 = h + dot(p, tr_) / zp * k, y0 = h + dot(p, tu_) / zp * k, r0 = ra / zp * k, x1 = h + dot(q, tr_) / zq * k, y1 = h + dot(q, tu_) / zq * k, r1 = rb / zq * k, rm = maxF(r0, r1);
  int xa = (int)maxF(0, minF(x0, x1) - rm), xb = (int)minF(kShadowMap - 1, maxF(x0, x1) + rm + 1), ya = (int)maxF(0, minF(y0, y1) - rm), yb = (int)minF(kShadowMap - 1, maxF(y0, y1) + rm + 1);
  const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, il = l2 > 1e-4f ? 1 / l2 : 0;
  for (int y = ya; y <= yb; ++y) {
    uint16_t* row = shadowMap_ + y * kShadowMap;
    for (int x = xa; x <= xb; ++x) {
      const float px = (float)x + .5f - x0, py = (float)y + .5f - y0;
      const float t = clampf((px * dx + py * dy) * il, 0, 1), ex = px - dx * t, ey = py - dy * t, r = r0 + (r1 - r0) * t;
      if (ex * ex + ey * ey > r * r) continue;
      const int z = (int)((zp + (zq - zp) * t) * 256);
      if (z < row[x]) row[x] = (uint16_t)z;
    }
  }
}
#endif
GfxStats Gfx::stats() const {
  GfxStats s = total_;
  for (auto& c : core_) {
    s.clusters += c.st.clusters;
    s.clustersCulled += c.st.clustersCulled;
    s.trisIn += c.st.trisIn;
    s.trisOut += c.st.trisOut;
    s.trisDropped += c.st.trisDropped;
    s.verts += c.st.verts;
  }
  return s;
}
}  // namespace gp4
