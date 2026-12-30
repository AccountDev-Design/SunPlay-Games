// Etapa de relleno de GTA VI The Single Edition. Sustituye a core/src/gfx_raster.cpp solo en este juego; la clase Gfx es la misma.
//
// Hace lo de siempre (franjas, triangulos, cielo y niebla) con cuatro diferencias:
//
//   Bloques tapados  Cada franja recuerda, por bloques de 16x8, la profundidad que ya esta garantizada. Un triangulo que queda entero por
//                    detras no se prepara siquiera, y a un tramo largo se le recortan las puntas tapadas. Se apunta al rellenar, sin releer.
//   Perspectiva      Los tramos se corrigen cada 16 a 128 puntos segun lo que de verdad se curvaria la textura: el suelo casi nada.
//   Figuras          Gente y coches lejanos: una imagen con su silueta fila a fila y los colores de esa persona. Un rectangulo, una lectura.
//   Salida           La imagen sale a la resolucion elegida, de 320x192 a 800x480, y encima se dibuja la interfaz. Llevarla a la pantalla es lo
//                    ultimo: lo hace el chip de imagen o, sin filtros que emborronen, amplia().
#include <algorithm>
#include "core/src/gfx_internal.h"
#include "gp4/gfx.h"
namespace gp4 {
namespace {
constexpr float kPaso2[12] = {1, 1 / 2.f, 1 / 4.f, 1 / 8.f, 1 / 16.f, 1 / 32.f, 1 / 64.f, 1 / 128.f, 1 / 256.f, 1 / 512.f, 1 / 1024.f, 1 / 2048.f};
enum { TX_FLAT = 0, TX_AFFINE = 1, TX_PERSP = 2 };
enum { OP_SOLID = 0, OP_HOLES = 1, OP_BLEND = 2, OP_SHADOW = 3, OP_LIGHT = 4 };
// Dos avisos para el compilador, que aqui decide mal: esta suma ya esta hecha, no la repitas en cada punto; y esto no lo adelantes, que la
// mitad de las veces no hace falta
#define KEEP(v) asm("" : "+r"(v))
#define HERE asm volatile("")
// Y uno mas: los trozos internos de una rutina, dentro de ella. Fuera, cada constante se vuelve a leer de la memoria en cada punto
#define DENTRO __attribute__((always_inline))
constexpr int P = Gfx::kPitch, ROW = 2 * P, BW = Gfx::kBlocksX;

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
  uint16_t* hz;   // bloques de la franja
  uint32_t* used;  // y, por cada dos filas, donde ya hay algo
  const uint32_t* suma;                         // los 32 tonos de una luz sin textura, partidos para suma2()
  float grueso;                                  // cuantas unidades de textura por punto se toleran con una lectura para dos
  int top, end;   // primera fila de la franja y la que sigue a la ultima
};

inline uint32_t spread(uint32_t c) { return (c | c << 16) & 0x07E0F81Fu; }
inline uint16_t packed(uint32_t s) {
  s &= 0x07E0F81Fu;
  return (uint16_t)(s | s >> 16);
}

// Una textura entera mide 65536 en cada eje, sea cual sea su nivel: U va en la mitad alta de una palabra y V en la baja, y las dos dan la vuelta solas.
// U sale con un desplazamiento, sin mascara; V, con otro que ya la deja multiplicada por el ancho
struct TexView {
  const uint8_t* t;
  uint32_t su, sv, vm;
  float mu, mv;                                   // por debajo de este avance por punto, dos puntos seguidos leen casi siempre lo mismo
};
inline uint32_t texel(const TexView& v, uint32_t uv) { return v.t[uv >> v.su | (uv >> v.sv & v.vm)]; }
inline uint32_t par(float u, float v) { return ((uint32_t)roundI(u) << 16) + (uint32_t)roundI(v); }
constexpr float kUv = 64;                         // de 1/1024 de textura a 1/65536
GP4_INLINE TexView vista(const uint8_t* texels, const Tex8* tex, int lv, float grueso) {
  while (lv && tex->wlog - lv < 1) --lv;          // al menos dos de ancho: U necesita un bit
  const int wl = tex->wlog - lv, hl = tex->hlog > lv ? tex->hlog - lv : 0;
  return {texels + tex->ofs[lv], (uint32_t)(32 - wl), (uint32_t)(16 - hl - wl), ((1u << hl) - 1) << wl, grueso * kPaso2[wl], grueso * kPaso2[hl]};
}
inline uint16_t shade(const uint8_t* lut, uint32_t row, uint32_t tx) { return *(const uint16_t*)(lut + (row | tx)); }

// Tramo de lo que tapa. uv = V(8.8) en los 16 bits altos, U(8.8) en los bajos. Una sola vuelta por punto, sin estados: con tramos de una
// docena de puntos, preparar un bucle mas listo cuesta mas de lo que ahorra
template <bool TEX, int OP>
GP4_INLINE void cover(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t l, uint32_t dl, uint32_t uv, uint32_t duv, const TexView tv, const uint8_t* lut) {
  uint16_t* const e = c + n;
  if (!(((l + dl * (uint32_t)(n - 1)) ^ l) >> 19)) {  // el tramo cae en un solo nivel de luz
    const uint8_t* row = lut + ((l >> 12) & 0xF80);
    const uint32_t flat = TEX ? 0 : *(const uint16_t*)row;
    KEEP(row);
    do {
      const uint32_t zi = z >> 16;
      if (zi > c[P]) {
        HERE;
        const uint32_t x = TEX ? texel(tv, uv) : 0;
        if (OP == OP_SOLID || x != kHole) c[P] = (uint16_t)zi, c[0] = TEX ? *(const uint16_t*)(row + x) : (uint16_t)flat;
      }
      z += dz;
      if (TEX) uv += duv;
    } while (++c != e);
  } else {
    do {
      const uint32_t zi = z >> 16;
      if (zi > c[P]) {
        HERE;
        const uint32_t x = TEX ? texel(tv, uv) : 0;
        if (OP == OP_SOLID || x != kHole) c[P] = (uint16_t)zi, c[0] = shade(lut, (l >> 12) & 0xF80, x);
      }
      z += dz, l += dl;
      if (TEX) uv += duv;
    } while (++c != e);
  }
}
// Con la textura ampliada (un punto de textura ocupa dos o mas de la imagen), una lectura para cada dos. La profundidad y el contorno, punto a punto
template <int OP>
GP4_INLINE void parejas(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t l, uint32_t uv, uint32_t duv, const TexView tv, const uint8_t* lut) {
  const uint8_t* row = lut + ((l >> 12) & 0xF80);
  KEEP(row);
  auto uno = [&]() DENTRO {
    if (const uint32_t zi = z >> 16; zi > c[P]) if (const uint32_t x = texel(tv, uv); OP == OP_SOLID || x != kHole) c[P] = (uint16_t)zi, c[0] = *(const uint16_t*)(row + x);
  };
  if ((uintptr_t)c & 2) uno(), ++c, --n, z += dz, uv += duv;   // siempre las mismas columnas: si no, los bordes salen a dientes
  uint16_t* const e = c + (n & ~1);
  const uint32_t dz2 = dz * 2, duv2 = duv * 2;
  // El suelo, y todo lo que se mira de frente: en la fila entera la profundidad no llega a cambiar. Una para todos, y donde no hay nada, ni comparar
  if (const int32_t var = (int32_t)dz * n; var < 0xC000 && var > -0xC000) {
    const uint32_t zi = (z + (uint32_t)(var >> 1)) >> 16, zw = zi << 16 | zi;
    for (; c != e; c += 2, uv += duv2) {
      const uint32_t zz = *(const uint32_t*)(c + P);
      if (!zz) {
        const uint32_t x = texel(tv, uv);
        if (OP == OP_HOLES && x == kHole) continue;
        const uint32_t k = *(const uint16_t*)(row + x);
        *(uint32_t*)(c + P) = zw, *(uint32_t*)c = k << 16 | k;
        continue;
      }
      const bool a = zi > (zz & 0xFFFF), b = zi > zz >> 16;
      if (!(a || b)) continue;
      HERE;
      const uint32_t x = texel(tv, uv);
      if (OP == OP_HOLES && x == kHole) continue;
      const uint16_t k = *(const uint16_t*)(row + x);
      if (a) c[P] = (uint16_t)zi, c[0] = k;
      if (b) c[P + 1] = (uint16_t)zi, c[1] = k;
    }
    if (n & 1) z += dz * (uint32_t)(n - 1), uno();
    return;
  }
  do {
    const uint32_t zi = z >> 16, zj = (z + dz) >> 16;
    const bool a = zi > c[P], b = zj > c[P + 1];
    if (a || b) {
      HERE;
      const uint32_t x = texel(tv, uv);
      if (OP == OP_SOLID || x != kHole) {
        const uint16_t k = *(const uint16_t*)(row + x);
        if (a) c[P] = (uint16_t)zi, c[0] = k;
        if (b) c[P + 1] = (uint16_t)zj, c[1] = k;
      }
    }
    z += dz2, uv += duv2, c += 2;
  } while (c != e);
  if (n & 1) uno();
}
// Tramo de bloques de 2x2, a 800x480: una lectura de textura para los cuatro puntos. `c` apunta a la fila de arriba; n, bloques.
// La profundidad si es la de cada fila (dzr: de una a la siguiente): con una para las dos, en el suelo las sombras salian a rayas.
// SAME: en lo que esta de pie apenas cambia de una fila a la otra, y ahi basta con una. SIDE: muy de canto, cada punto lleva la suya
template <bool TEX, int OP, bool PLAIN, bool SAME, bool SIDE>
GP4_INLINE void quads(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t dzr, uint32_t l, uint32_t dl, uint32_t uv, uint32_t duv, const TexView tv, const uint8_t* lut) {
  const uint8_t* row = lut + ((l >> 12) & 0xF80);
  const uint16_t flat = PLAIN && !TEX ? *(const uint16_t*)row : 0;
  KEEP(row);
  uint16_t *d = c + ROW, *const e = c + n * 2;
  do {
    const uint32_t zl = SIDE ? z - (uint32_t)((int32_t)dz >> 2) : z, zr = SIDE ? zl + (uint32_t)((int32_t)dz >> 1) : z;   // dz: de un bloque al siguiente
    const uint32_t zi = zl >> 16, zj = SAME ? zi : (zl + dzr) >> 16, zk = SIDE ? zr >> 16 : zi, zm = SIDE ? (zr + dzr) >> 16 : zj;
    auto color = [&]() DENTRO { return !TEX && PLAIN ? 0 : TEX ? texel(tv, uv) : 0; };
    auto tono = [&](uint32_t x) DENTRO -> uint32_t { return !PLAIN ? shade(lut, (l >> 12) & 0xF80, x) : TEX ? *(const uint16_t*)(row + x) : flat; };
    if (zi > c[P] && zj > d[P] && zk > c[P + 1] && zm > d[P + 1]) {
      HERE;
      const uint32_t x = color();
      if (OP == OP_SOLID || x != kHole) {
        uint32_t k = tono(x);
        k |= k << 16;
        c[P] = (uint16_t)zi, c[P + 1] = (uint16_t)zk, d[P] = (uint16_t)zj, d[P + 1] = (uint16_t)zm;
        *(uint32_t*)c = k, *(uint32_t*)d = k;
      }
    } else if (zi > c[P] || zj > d[P] || zk > c[P + 1] || zm > d[P + 1]) {   // un contorno de algo mas cercano
      const uint32_t x = color();
      if (OP == OP_SOLID || x != kHole) {
        const uint16_t k = (uint16_t)tono(x);
        if (zi > c[P]) c[P] = (uint16_t)zi, c[0] = k;
        if (zk > c[P + 1]) c[P + 1] = (uint16_t)zk, c[1] = k;
        if (zj > d[P]) d[P] = (uint16_t)zj, d[0] = k;
        if (zm > d[P + 1]) d[P + 1] = (uint16_t)zm, d[1] = k;
      }
    }
    z += dz, d += 2;
    if (!PLAIN) l += dl;
    if (TEX) uv += duv;
  } while ((c += 2) != e);
}
// Lo mismo donde aun no hay nada pintado, que a 800x480 es casi toda la pantalla: ni se lee ni se compara lo que habia. Un solo nivel de luz.
// STEP: cada cuantos bloques se vuelve a calcular la profundidad. 4, si en ese trozo no llega a un escalon; 1, en cada uno; 0, muy de canto: en cada punto
template <bool TEX, int OP, int STEP>
GP4_INLINE void fresh(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t dzr, uint32_t l, uint32_t uv, uint32_t duv, const TexView tv, const uint8_t* lut) {
  const uint8_t* row = lut + ((l >> 12) & 0xF80);
  const uint32_t flat = TEX ? 0 : *(const uint16_t*)row * 0x10001u;
  KEEP(row);
  uint16_t *d = c + ROW, *const e = c + n * 2;
  uint32_t za = 0, zb = 0;
  auto depth = [&]() DENTRO {
    if (STEP) { za = z >> 16, zb = (z + dzr) >> 16, za |= za << 16, zb |= zb << 16; return; }
    const uint32_t l = z - (uint32_t)((int32_t)dz >> 2), r = l + (uint32_t)((int32_t)dz >> 1);
    za = l >> 16 | (r & 0xFFFF0000u), zb = (l + dzr) >> 16 | ((r + dzr) & 0xFFFF0000u);
  };
  auto one = [&](int i) DENTRO {
    uint32_t k = flat;
    const uint32_t x = TEX ? texel(tv, uv) : 0;
    if (TEX) uv += duv;
    if (OP == OP_SOLID || !TEX || x != kHole) {
      if (TEX) k = *(const uint16_t*)(row + x), k |= k << 16;
      *(uint32_t*)(c + i) = k, *(uint32_t*)(d + i) = k, *(uint32_t*)(c + i + P) = za, *(uint32_t*)(d + i + P) = zb;
    }
  };
  if (STEP == 4) {
    z += dz + (uint32_t)((int32_t)dz >> 1);      // en el centro de cada cuatro
    for (uint16_t* const e4 = c + (n & ~3) * 2; c != e4; c += 8, d += 8, z += dz * 4) depth(), one(0), one(2), one(4), one(6);
    if (c == e) return;
    depth();
  }
  if (STEP <= 1) {
    if (n & 1) depth(), z += dz, one(0), c += 2, d += 2;
    for (; c != e; c += 4, d += 4) {
      depth(), z += dz, one(0);
      depth(), z += dz, one(2);
    }
    return;
  }
  if ((e - c) & 2) one(0), c += 2, d += 2;
  for (; c != e; c += 4, d += 4) one(0), one(2);
}
// Dos puntos de 16 bits mas otros dos, canal a canal; lo que se pasa, al tope. Los sumandos, ya partidos en sus dos mitades
constexpr uint32_t kLo = 0x07E0F81Fu, kHi = 0x07C0F83Fu;
GP4_INLINE uint32_t suma2(uint32_t p, uint32_t sl, uint32_t sh) {
  // Sin saltos: el acarreo menos el mismo 5 bits mas abajo es el canal entero a uno. Al verde le falta el ultimo bit, que no se ve
  uint32_t lo = (p & kLo) + sl, hi = (p >> 5 & kHi) + sh;
  const uint32_t a = lo & 0x08010020u, b = hi & 0x08010040u;
  lo |= a - (a >> 5), hi |= b - (b >> 5);
  return (lo & kLo) | (hi & kHi) << 5;
}
// Un bloque de 2x2 bajo una luz: `zt`, su profundidad en las dos mitades, con el bit alto puesto. Donde hay algo delante o nada, ese punto no se toca
template <typename F>
GP4_INLINE void bloque(uint32_t* a, uint32_t zt, F color) {
  constexpr uint32_t K = 0x80008000u, U = 0x00010001u;
  uint32_t* const b = a + ROW / 2;
  const uint32_t za = a[P / 2], zb = b[P / 2];
  // za y zb sueltos: a menos de un metro la profundidad ya usa el bit alto, y eso siempre queda delante
  if (((~((zt - za) & (zt - zb) & ((za | K) - U) & ((zb | K) - U)) | za | zb) & K) == 0) { *a = color(*a), *b = color(*b); return; }
  const uint32_t q = zt & 0x7FFF;
  auto media = [&](uint32_t* c, uint32_t zz) DENTRO {
    uint32_t v = 0;
    if ((zz & 0xFFFF) - 1 < q - 1) v = 0xFFFF;
    if ((zz >> 16) - 1 < q - 1) v |= 0xFFFF0000u;
    if (v) { const uint32_t p = *c; *c = (color(p) & v) | (p & ~v); }
  };
  media(a, za), media(b, zb);
}
GP4_INLINE void alumbra(uint32_t* a, uint32_t zt, uint32_t sl, uint32_t sh) { bloque(a, zt, [=](uint32_t p) DENTRO { return suma2(p, sl, sh); }); }
// Y bajo una sombra: k treintaidosavos de lo que habia
GP4_INLINE void oscurece(uint32_t* a, uint32_t zt, uint32_t k) { bloque(a, zt, [=](uint32_t p) DENTRO { return (((p & kLo) * k >> 5) & kLo) | (((p >> 5 & kHi) * k) & (kHi << 5)); }); }
inline uint32_t suma2(uint32_t p, uint32_t s) { return suma2(p, s & kLo, s >> 5 & kHi); }
// Tramo de lo que se mezcla con lo de debajo
template <bool TEX, int OP>
GP4_INLINE void mixIn(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t l, uint32_t dl, uint32_t uv, uint32_t duv, const TexView& tv, const uint8_t* lut, uint32_t alpha, uint32_t sky) {
  uint16_t* const e = c + n;
  if (OP == OP_SHADOW) {                         // dos puntos en cada cuenta: rojo y azul de uno con el verde del otro, y al reves
    auto one = [&]() DENTRO {
      const uint32_t zi = z >> 16, zd = c[P];
      if (zd && zi + (zi >> 7) + 1 > zd) c[0] = packed((spread(c[0]) * (32 - (l >> 19))) >> 5);
      ++c, z += dz, l += dl;
    };
    if ((uintptr_t)c & 2) one();
    for (; e - c >= 2; c += 2, z += dz * 2, l += dl * 2) {
      const uint32_t k = 32 - (l >> 19), zi = z >> 16, zt = zi + (zi >> 7) + 1, a = c[P], b = c[P + 1];
      if (zt <= a || zt <= b || !a || !b) {       // un contorno, el cielo o algo delante
        if (a && zt > a) c[0] = packed((spread(c[0]) * k) >> 5);
        if (b && zt > b) c[1] = packed((spread(c[1]) * k) >> 5);
        continue;
      }
      HERE;
      const uint32_t p = *(const uint32_t*)c;
      *(uint32_t*)c = (((p & 0x07E0F81Fu) * k >> 5) & 0x07E0F81Fu) | (((p >> 5 & 0x07C0F83Fu) * k) & 0xF81F07E0u);
    }
    if (c != e) one();
  } else if (OP == OP_LIGHT) {
    // Suma con saturacion por canal. De noche, un charco de luz sobre otro llena media pantalla varias veces
    auto uno = [&]() DENTRO {
      const uint32_t zi = z >> 16, zd = c[P], x = TEX ? texel(tv, uv) : 0, s = x == kHole ? 0 : shade(lut, (l >> 12) & 0xF80, x);
      if (s && zi + (zi >> 7) + 1 > zd) {
        uint32_t dst = c[0];
        if (!zd) dst = sky, c[P] = (uint16_t)zi;
        const uint32_t q = spread(dst) + spread(s), ov = q & 0x08010020u;
        c[0] = packed(q | (ov - ((ov >> 5) & 0x00000801u) - ((ov >> 6) & 0x00200000u)));
      }
      ++c, z += dz, l += dl;
      if (TEX) uv += duv;
    };
    if (!TEX && n >= 8) {
      // Sin textura, cuatro puntos por vuelta: una profundidad para los cuatro y un tono por pareja, que en `tv.t` ya viene partido en dos mitades
      if ((uintptr_t)c & 2) uno();
      constexpr uint32_t K = 0x80008000u, U = 0x00010001u;
      const uint32_t dz4 = dz * 4, dl2 = dl * 2;
      uint32_t zm = z + dz + (uint32_t)((int32_t)dz >> 1), lm = l + (uint32_t)((int32_t)dl >> 1);
      for (; e - c >= 4; c += 4, zm += dz4, lm += dl2 * 2) {
        const uint32_t zi = zm >> 16, zt = (zi + (zi >> 7) + 1) * U | K, a = *(const uint32_t*)(c + P), b = *(const uint32_t*)(c + P + 2);
        if ((~((zt - a) & (zt - b) & ((a | K) - U) & ((b | K) - U)) & K) == 0) {   // en las cuatro hay algo, y la luz no queda detras
          HERE;
          const uint32_t *const s = (const uint32_t*)(tv.t + (lm >> 16 & 0xF8)), *const r = (const uint32_t*)(tv.t + ((lm + dl2) >> 16 & 0xF8));
          ((uint32_t*)c)[0] = suma2(((const uint32_t*)c)[0], s[0], s[1]);
          ((uint32_t*)c)[1] = suma2(((const uint32_t*)c)[1], r[0], r[1]);
          continue;
        }
        const uint32_t m = zi + (zi >> 7) + 1;
        if ((a & 0xFFFF) >= m && a >> 16 >= m && (b & 0xFFFF) >= m && b >> 16 >= m) continue;   // tapados los cuatro
        z = zm - dz - (uint32_t)((int32_t)dz >> 1), l = lm - (uint32_t)((int32_t)dl >> 1);
        uno(), uno(), uno(), uno(), c -= 4;
      }
      z = zm - dz - (uint32_t)((int32_t)dz >> 1), l = lm - (uint32_t)((int32_t)dl >> 1);
    }
    while (c != e) uno();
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
template <bool TEX, int OP>
GP4_INLINE void span(uint16_t* c, int n, uint32_t z, uint32_t dz, uint32_t l, uint32_t dl, uint32_t uv, uint32_t duv, const TexView& tv, const uint8_t* lut, uint32_t alpha, uint32_t sky, bool gordo = false) {
  if (OP == OP_SOLID || OP == OP_HOLES) {
    if (TEX && gordo && n >= 6 && !(((l + dl * (uint32_t)(n - 1)) ^ l) >> 19)) parejas<OP>(c, n, z, dz, l, uv, duv, tv, lut);
    else cover<TEX, OP>(c, n, z, dz, l, dl, uv, duv, tv, lut);
  }
  else mixIn<TEX, OP>(c, n, z, dz, l, dl, uv, duv, tv, lut, alpha, sky);
}

// Los trozos de 32 puntos que toca un tramo; x1, el que sigue al ultimo
inline uint32_t trozos(int x0, int x1) { return ~0u << (x0 >> 5) & ~0u >> (31 - ((x1 - 1) >> 5)); }
inline int32_t fix16(float v) { return roundI(v * 65536.f); }

// Lo que ya esta tapado en las dos puntas de una fila se quita antes de hacer ninguna cuenta: entre un quinto y un tercio de lo macizo queda detras de
// gente, coches o el edificio de delante. `z` y `dz`, la profundidad en x0 y lo que cambia por punto. Falso: no se ve nada
GP4_INLINE bool asoma(const uint16_t* row, int& x0, int& x1, uint32_t z, uint32_t dz) {
  const uint32_t zm = ((int32_t)dz > 0 ? z + dz * (uint32_t)(x1 - 1 - x0) : z) >> 16;   // lo mas cerca que llega
  const uint16_t *a = row + P + x0, *b = row + P + x1;
  if (*a >= zm) {
    do if (++a == b) return false; while (*a >= zm);
    x0 = (int)(a - row) - P;
  }
  if (b[-1] >= zm) {
    do --b; while (b[-1] >= zm);
    x1 = (int)(b - row) - P;
  }
  return true;
}
// Los lados de un cuadrilatero, de arriba abajo por cada costado. Cada uno sale de su vertice de arriba, con la misma cuenta que el del vecino
struct Lados {
  uint32_t a = 0, b = 0, sa = 0, sb = 0;         // los dos bordes de la fila en curso y lo que cambian en la siguiente
  int cambio;                                    // en que fila se acaba uno de los dos
  int d = 0, i = 4, fd, fi, primera;
  GP4_INLINE void baja(const SQuad& q, int de, int al, int y, uint32_t& x, uint32_t& s) {
    const int ya = q.y[de], f0 = (ya + 7) >> 4;
    const float k = (float)(q.x[al] - q.x[de]) / (float)(q.y[al] - ya);
    s = (uint32_t)roundI(k * 65536.f), x = (uint32_t)roundI(((float)q.x[de] + (float)(f0 * 16 + 8 - ya) * k) * 4096.f) + (65535 - 32768) + s * (uint32_t)(y - f0);
  }
  GP4_INLINE void entra(const SQuad& q, int y) {  // el tramo de cada costado que pasa por la fila y
    if (fd <= y) { do ++d, fd = (q.y[d] + 7) >> 4; while (fd <= y); baja(q, d - 1, d, y, b, sb); }
    if (fi <= y) { do --i, fi = (q.y[i] + 7) >> 4; while (fi <= y); baja(q, (i + 1) & 3, i, y, a, sa); }
    cambio = fd < fi ? fd : fi;
  }
};
template <int TX, int OP, bool Q>
GP4_INLINE void rellena(const STri& t, const Target& T, int yTop, int yBot) {
  const SQuad& c4 = (const SQuad&)t;             // Q: es un cuadrilatero. Los gradientes salen de sus dos diagonales; de los lados, uno de tres
  const int X0 = Q ? c4.x[0] : t.x[0], Y0 = Q ? c4.y[0] : t.y[0], Y1 = Q ? 0 : t.y[1], Y2 = Q ? c4.y[c4.bajo] : t.y[2];
  const int yFirst = (Y0 + 7) >> 4;
  int y = yFirst < yTop ? yTop : yFirst, yEnd = (Y2 + 7) >> 4;
  if (yEnd > yBot) yEnd = yBot;
  if (y >= yEnd) return;
  const int dx1 = Q ? c4.x[2] - X0 : t.x[1] - X0, dy1 = Q ? c4.y[2] - Y0 : Y1 - Y0, dx2 = Q ? c4.x[3] - c4.x[1] : t.x[2] - X0, dy2 = Q ? c4.y[3] - c4.y[1] : Y2 - Y0;
  const int area = dx1 * dy2 - dx2 * dy1;

  // Gradientes por pixel. Los triangulos casi sin area, o tan finos que el gradiente
  // se dispara, usan valores constantes: evita puntos sueltos parpadeando.
  const float zs = T.zScale, z0 = (Q ? c4.iw[0] : t.iw[0]) * zs, z1 = (Q ? c4.iw[2] : t.iw[1]) * zs, z2 = (Q ? c4.iw[3] : t.iw[2]) * zs, z3 = Q ? c4.iw[1] * zs : z0;   // las dos diferencias: z1 - z0 y z2 - z3
  float ia = 16.f / (float)area, zx, zy;
  const float fdy1 = (float)dy1, fdy2 = (float)dy2, fdx1 = (float)dx1, fdx2 = (float)dx2;
  const int xr = X0 >> 4;
  float rx = (float)(xr * 16 + 8 - X0) * (1 / 16.f), ry = (float)(yFirst * 16 + 8 - Y0) * (1 / 16.f);
  {
    const float d1 = z1 - z0, d2 = z2 - z3;
    zx = (d1 * fdy2 - d2 * fdy1) * ia;
    zy = (d2 * fdx1 - d1 * fdx2) * ia;
  }
  if ((area < 256 && area > -256) || absF(zx) > 8000.f || absF(zy) > 8000.f) {
    ia = zx = zy = 0;
  }
  const float k1 = fdy2 * ia, k2 = fdy1 * ia, k3 = fdx1 * ia, k4 = fdx2 * ia;
  const uint32_t dzx = (uint32_t)fix16(zx), dzy = (uint32_t)fix16(zy);
  const int skip = y - yFirst;
  const float zc = z0 + zx * rx + zy * ry;     // en (xr, yFirst)
  uint32_t z = ((uint32_t)roundI(zc * 16384.f) << 2) + dzy * (uint32_t)skip;
  const float l0 = Q ? c4.l[0] : t.l[0], ld1 = (float)(Q ? c4.l[2] - c4.l[0] : t.l[1] - t.l[0]), ld2 = (float)(Q ? c4.l[3] - c4.l[1] : t.l[2] - t.l[0]), lx = ld1 * k1 - ld2 * k2,
              ly = ld2 * k3 - ld1 * k4;
  const uint32_t dlx = (uint32_t)fix16(lx), dly = (uint32_t)fix16(ly);
  uint32_t l = (uint32_t)fix16(l0 + lx * rx + ly * ry) + dly * (uint32_t)skip;

  TexView tv{OP == OP_LIGHT && TX == TX_FLAT ? (const uint8_t*)T.suma : nullptr, 0, 0, 0, 0, 0};
  uint32_t uv = 0, duvx = 0, duvy = 0;
  float ur = 0, vr = 0, ux = 0, uy = 0, vx = 0, vy = 0, zmin = 0, fr = (float)skip, azx = 0;
  bool gordo = false;
  if (TX != TX_FLAT) {
    tv = vista(T.texels, T.tex, t.info & 7, T.grueso);
    const int16_t(*const w)[2] = Q ? c4.uv : t.uv;
    float u0 = w[0][0] * kUv, u1 = w[Q ? 2 : 1][0] * kUv, u2 = w[Q ? 3 : 2][0] * kUv, v0 = w[0][1] * kUv,
          v1 = w[Q ? 2 : 1][1] * kUv, v2 = w[Q ? 3 : 2][1] * kUv, u3 = Q ? w[1][0] * kUv : 0, v3 = Q ? w[1][1] * kUv : 0;
    if (TX == TX_PERSP) {
      u0 *= z0;
      u1 *= z1;
      u2 *= z2;
      v0 *= z0;
      v1 *= z1;
      v2 *= z2;
      if (Q) u3 *= z3, v3 *= z3;
    }
    u1 -= u0;
    u2 -= Q ? u3 : u0;
    v1 -= v0;
    v2 -= Q ? v3 : v0;
    ux = u1 * k1 - u2 * k2;
    uy = u2 * k3 - u1 * k4;
    vx = v1 * k1 - v2 * k2;
    vy = v2 * k3 - v1 * k4;
    ur = u0 + ux * rx + uy * ry;
    vr = v0 + vx * rx + vy * ry;
    if (TX == TX_AFFINE) {
      duvx = par(ux, vx), duvy = par(uy, vy), uv = par(ur, vr) + duvy * (uint32_t)skip;
      gordo = absF(ux) < tv.mu && absF(vx) < tv.mv;
    } else {
      zmin = minF(z0, minF(z1, Q ? minF(z2, z3) : z2));
      azx = absF(zx) * 1.08f;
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
  Lados L;
  if (Q) L.fd = L.fi = yFirst, L.entra(c4, y);
  const float sl = Q ? 0 : fdx2 / fdy2;
  uint32_t sxl = Q ? L.sa : (uint32_t)fix16(sl);
  uint32_t xl = Q ? L.a : edge(X0, Y0, yFirst, sl) + sxl * (uint32_t)skip;
  uint32_t xs, sxs;
  int ySplit = Q ? L.cambio : (Y1 + 7) >> 4;
  if (Q) xs = L.b, sxs = L.sb;
  else if (y < ySplit) {
    const float s = fdx1 / fdy1;
    sxs = (uint32_t)fix16(s);
    xs = edge(X0, Y0, yFirst, s) + sxs * (uint32_t)skip;
  } else {
    const float s = (fdx2 - fdx1) / (fdy2 - fdy1);
    sxs = (uint32_t)fix16(s);
    xs = edge(t.x[1], Y1, ySplit, s) + sxs * (uint32_t)(y - ySplit);
  }
  const bool longLeft = Q || area > 0;
  const int W1 = T.w;
  const uint8_t* const lut = (const uint8_t*)T.lut;
  const uint32_t alpha = T.alpha;
  uint16_t* row = T.work + y * ROW;
  // Bloques que este triangulo cubre enteros: hl y hr, lo comun a las filas del bloque; firme, desde que fila vale
  const bool ancho = OP == OP_SOLID && (area > 60000 || area < -60000) && yEnd - y >= 8;
  int hl = 0, hr = W1, firme = (y - T.top) & 7 ? 1 << 20 : y;
  for (;;) {
    int x0 = (int32_t)(longLeft ? xl : xs) >> 16, x1 = (int32_t)(longLeft ? xs : xl) >> 16;
    if (x0 < 0) x0 = 0;
    if (x1 > W1) x1 = W1;
    if (ancho) hl = x0 > hl ? x0 : hl, hr = x1 < hr ? x1 : hr;
    int n = x1 - x0;
    if (n > 0) {
      if (ancho && n > 14) {  // puntas tapadas: se quitan de bloque en bloque
        const uint16_t* const hb = T.hz + ((y - T.top) >> 3) * BW;
        auto tapado = [&](int b) {
          const int a = b * 16;
          const uint32_t p = (z + dzx * (uint32_t)((a > x0 ? a : x0) - xr)) >> 16, q = (z + dzx * (uint32_t)((a + 15 < x1 ? a + 15 : x1 - 1) - xr)) >> 16;
          return hb[b] >= (p > q ? p : q);
        };
        int b0 = x0 >> 4, b1 = (x1 - 1) >> 4;
        while (b0 <= b1 && tapado(b0)) ++b0;
        if (b0 > b1) n = 0;
        else {
          while (tapado(b1)) --b1;
          if (b0 * 16 > x0) x0 = b0 * 16;
          if (b1 * 16 + 16 < x1) x1 = b1 * 16 + 16;
          n = x1 - x0;
        }
      }
    }
    if (n > 0 && OP <= OP_BLEND) {
      if (asoma(row, x0, x1, z + dzx * (uint32_t)(x0 - xr), dzx)) n = x1 - x0; else n = 0;
    }
    if (n > 0) {
      const int dx = x0 - xr;
      const uint32_t zi = z + dzx * (uint32_t)dx;
      const uint32_t li = l + dlx * (uint32_t)dx;
      const uint32_t sky = OP == OP_BLEND || OP == OP_LIGHT ? T.skyFlat[y * T.skyStride] : 0;
      if (TX == TX_FLAT)
        span<false, OP>(row + x0, n, zi, dzx, li, dlx, 0, 0, tv, lut, alpha, sky);
      else if (TX == TX_AFFINE)
        span<true, OP>(row + x0, n, zi, dzx, li, dlx, uv + duvx * (uint32_t)dx, duvx, tv, lut, alpha, sky, gordo);
      else {  // perspectiva exacta cada `most` pixeles: los que hagan falta para que la textura no se desvie medio texel
        uint16_t* c = row + x0;
        const float fx = (float)dx, dzn = zx * (float)n;
        const float fz0 = zc + zx * fx + zy * fr, fzm = fz0 + dzn * .5f;
        // Tramo corto: con la inclinacion en su centro basta, y solo hay que dividir una vez. En las puntas se desvia, como mucho, tres decimas de punto
        if (n <= 64 && absF(dzn) * (float)n < fzm * 1.2f) {
          const float h = (float)n * .5f, xm = fx + h, iz = 1.f / fzm, um = (ur + ux * xm + uy * fr) * iz, vm = (vr + vx * xm + vy * fr) * iz, du = (ux - um * zx) * iz, dv = (vx - vm * zx) * iz;
          span<true, OP>(c, n, zi, dzx, li, dlx, par(um - (float)roundI(du) * h, vm - (float)roundI(dv) * h), par(du, dv), tv, lut, alpha, sky, absF(du) < tv.mu && absF(dv) < tv.mv);
        } else {
        uint32_t zz = zi, ll = li;
        float fz = maxF(fz0, zmin), fu = ur + ux * fx + uy * fr, fv = vr + vx * fx + vy * fr, iz = 1.f / fz, u = fu * iz, v = fv * iz;
        const float far = maxF(minF(fz, fz + dzn), zmin);
        const int most = far > azx * 16384 ? 128 : far > azx * 4096 ? 64 : far > azx * 1024 ? 32 : 16;
        do {
          const int seg = n > most ? most : n;
          const float fs = (float)seg;
          fz = maxF(fz + zx * fs, zmin);
          fu += ux * fs;
          fv += vx * fs;
          iz = 1.f / fz;
          const float ue = fu * iz, ve = fv * iz, is = seg == 16 ? 1 / 16.f : 1.f / fs, du = (ue - u) * is, dv = (ve - v) * is;
          span<true, OP>(c, seg, zz, dzx, ll, dlx, par(u, v), par(du, dv), tv, lut, alpha, sky, absF(du) < tv.mu && absF(dv) < tv.mv);
          u = ue;
          v = ve;
          c += seg;
          n -= seg;
          zz += dzx * (uint32_t)seg;
          ll += dlx * (uint32_t)seg;
        } while (n > 0);
        }
      }
    }
    ++y;
    if (ancho && (((y - T.top) & 7) == 0 || y == T.end)) {  // acaba una fila de bloques
      if (firme < y && hr - hl >= 16) {
        const int b0 = (hl + 15) >> 4, b1 = hr == W1 ? (W1 + 15) >> 4 : hr >> 4;
        const float base = zc + zy * (float)(y - 1 - yFirst) - maxF(zy * 7.f, 0.f) + minF(zx * 15.f, 0.f) - 3.f, step = zx * 16.f;
        float q = base + zx * (float)(b0 * 16 - xr);
        uint16_t* h = T.hz + ((y - 1 - T.top) >> 3) * BW + b0;
        for (int b = b0; b < b1; ++b, ++h, q += step) {
          const int zq = roundI(q);
          if (zq > *h) *h = (uint16_t)(zq > 65535 ? 65535 : zq);
        }
      }
      hl = 0, hr = W1, firme = y;
    }
    if (y >= yEnd) break;
    row += ROW;
    z += dzy;
    l += dly;
    xl += sxl;
    if (TX == TX_AFFINE) uv += duvy;
    if (TX == TX_PERSP) fr += 1.f;
    if (Q) {
      if (xs += sxs; y == ySplit) L.a = xl, L.b = xs, L.entra(c4, y), xl = L.a, xs = L.b, sxl = L.sa, sxs = L.sb, ySplit = L.cambio;
    } else if (y == ySplit) {
      const float s = (fdx2 - fdx1) / (fdy2 - fdy1);
      sxs = (uint32_t)fix16(s);
      xs = edge(t.x[1], Y1, y, s);
    } else
      xs += sxs;
  }
}

// En la memoria interna, solo lo que se lleva tiempo: lo macizo en perspectiva y los cristales. Lo demas va en la grande, con la cache delante. Son
// caras lisas o con la textura sin perspectiva de mas de 31 puntos de ancho, huecos, y luces y sombras pegadas a la camara: en la peor escena medida,
// ninguna llega al 1,5 % del tiempo. La interna de la placa es poca y este segmento tiene que salir de una pieza: si crece, el juego no abre
template <int TX, int OP, bool Q = false>
GP4_HOT void fill(const STri& t, const Target& T, int yTop, int yBot) { rellena<TX, OP, Q>(t, T, yTop, yBot); }
template <int TX, int OP, bool Q = false>
__attribute__((noinline)) void raro(const STri& t, const Target& T, int yTop, int yBot) { rellena<TX, OP, Q>(t, T, yTop, yBot); }
// Luz sin textura: charcos de farolas y faros, y el foco del helicoptero. Son degradados suaves, asi que van por bloques de 2x2: un tono y una
// profundidad para los cuatro puntos. El recorte con lo que hay delante si es punto a punto. Los bordes se miran en la raya que separa las dos
// filas y se redondean a bloques enteros: dos triangulos vecinos encajan igual, sin rendijas ni puntos sumados dos veces
// Muchos se pisan: las farolas de una acera y los faros de un atasco. Con `foco` no se pinta: se apunta en cada bloque cuanta luz le llega entre todos, y
// Gfx::enfoca la pone de una vez. Los apuntes van en la mitad derecha de la ventana, que hasta 400 puntos de ancho no se usa: arriba la profundidad, y
// abajo la suma
constexpr int FOCO = P / 4;                      // en palabras, desde el bloque
template <bool SOMBRA>
GP4_HOT __attribute__((noinline)) void charco(const STri& t, const Target& T, int yTop, int yBot, int16_t (*foco)[2]) {
  const int X0 = t.x[0], Y0 = t.y[0], Y1 = t.y[1], Y2 = t.y[2], W2 = T.w >> 1;
  int k = (Y0 + 15) >> 5, kEnd = (Y2 + 15) >> 5;  // parejas de filas: la raya de la pareja k esta en k * 32 + 16
  if (k * 2 < yTop) k = yTop >> 1;
  if (kEnd * 2 > yBot) kEnd = yBot >> 1;
  if (k >= kEnd) return;
  const int dx1 = t.x[1] - X0, dy1 = Y1 - Y0, dx2 = t.x[2] - X0, dy2 = Y2 - Y0, area = dx1 * dy2 - dx2 * dy1;
  if (area < 256 && area > -256) return;
  const float fdx1 = (float)dx1, fdx2 = (float)dx2, fdy1 = (float)dy1, fdy2 = (float)dy2, ia = 32.f / (float)area, zs = T.zScale;
  const float z0 = t.iw[0] * zs, d1 = t.iw[1] * zs - z0, d2 = t.iw[2] * zs - z0, zx = (d1 * fdy2 - d2 * fdy1) * ia, zy = (d2 * fdx1 - d1 * fdx2) * ia;
  if (absF(zx) > 16000.f || absF(zy) > 16000.f) return;
  const float l0 = (float)t.l[0], e1 = (float)t.l[1] - l0, e2 = (float)t.l[2] - l0, lx = (e1 * fdy2 - e2 * fdy1) * ia, ly = (e2 * fdx1 - e1 * fdx2) * ia;
  const uint32_t dz = (uint32_t)fix16(zx), dl = (uint32_t)fix16(lx);
  const float rx = (16 - (float)X0) * (1 / 32.f);    // del vertice al centro del bloque 0, en bloques
  float ry = (float)(k * 32 + 16 - Y0) * (1 / 32.f);
  const float sl = fdx2 / fdy2, su = dy1 ? fdx1 / fdy1 : 0, sd = Y2 != Y1 ? (fdx2 - fdx1) / (fdy2 - fdy1) : 0;
  const bool longLeft = area > 0;
  const float zb = z0 + (absF(zx) + absF(zy)) * .5f;   // la esquina mas cercana del bloque: a ras de suelo, de una fila a la siguiente hay metros
  for (uint16_t* row = T.work + k * 2 * ROW; k < kEnd; ++k, row += ROW * 2, ry += 1.f) {
    const int Y = k * 32 + 16;
    const float xl = (float)X0 + (float)(Y - Y0) * sl, xs = Y < Y1 ? (float)X0 + (float)(Y - Y0) * su : (float)t.x[1] + (float)(Y - Y1) * sd;
    int i = roundI((longLeft ? xl : xs) * (1 / 32.f)), iEnd = roundI((longLeft ? xs : xl) * (1 / 32.f));
    if (i < 0) i = 0;
    if (iEnd > W2) iEnd = W2;
    if (i >= iEnd) continue;
    const float fx = (float)i + rx;
    uint32_t z = (uint32_t)roundI((zb + zx * fx + zy * ry) * 16384.f) << 2, l = (uint32_t)fix16(clampf(l0 + lx * fx + ly * ry, 0, 255));
    uint32_t *a = (uint32_t*)row + i, *const e = (uint32_t*)row + iEnd;
    if (!SOMBRA && foco) {
      int16_t* const f = foco[k - (T.top >> 1)];
      if (i < f[0]) f[0] = (int16_t)i;
      if (iEnd > f[1]) f[1] = (int16_t)iEnd;
      do {
        const uint32_t w = a[FOCO], n = z >> 16, v = l >> 16 & 255;
        if (!w) a[FOCO] = n << 16 | v;
        else if (const uint32_t zw = w >> 16; n - zw + (zw >> 5) <= zw >> 4) a[FOCO] = w + v;   // el mismo suelo
        else { const uint32_t* const s = T.suma + (v >> 3 << 1); alumbra(a, (n + (n >> 7) + 1) * 0x00010001u | 0x80008000u, s[0], s[1]); }
        z += dz, l += dl;
      } while (++a != e);
      continue;
    }
    do {
      const uint32_t zi = z >> 16, zt = (zi + (zi >> 7) + 1) * 0x00010001u | 0x80008000u;
      if (SOMBRA) oscurece(a, zt, 32 - (l >> 19));
      else { const uint32_t* const s = T.suma + ((l >> 19 & 31) << 1); alumbra(a, zt, s[0], s[1]); }
      z += dz, l += dl;
    } while (++a != e);
  }
}

// Lo mismo para lo que mas abunda: triangulos macizos de hasta 32 puntos de ancho. Un solo tramo por fila y nada de bloques
constexpr float kInv[33] = {0, 1, 1 / 2.f, 1 / 3.f, 1 / 4.f, 1 / 5.f, 1 / 6.f, 1 / 7.f, 1 / 8.f, 1 / 9.f, 1 / 10.f, 1 / 11.f, 1 / 12.f, 1 / 13.f, 1 / 14.f, 1 / 15.f, 1 / 16.f,
                            1 / 17.f, 1 / 18.f, 1 / 19.f, 1 / 20.f, 1 / 21.f, 1 / 22.f, 1 / 23.f, 1 / 24.f, 1 / 25.f, 1 / 26.f, 1 / 27.f, 1 / 28.f, 1 / 29.f, 1 / 30.f, 1 / 31.f, 1 / 32.f};
template <int TX, bool Q>
GP4_INLINE bool estrecho(const STri& t, const Target& T, int yTop, int yBot) {
  const SQuad& c4 = (const SQuad&)t;             // Q: como en fill
  const int X0 = Q ? c4.x[0] : t.x[0], Y0 = Q ? c4.y[0] : t.y[0], Y1 = Q ? 0 : t.y[1], Y2 = Q ? c4.y[c4.bajo] : t.y[2];
  const int yFirst = (Y0 + 7) >> 4;
  int y = yFirst < yTop ? yTop : yFirst, yEnd = (Y2 + 7) >> 4;
  if (yEnd > yBot) yEnd = yBot;
  if (y >= yEnd) return true;
  const int dx1 = Q ? c4.x[2] - X0 : t.x[1] - X0, dy1 = Q ? c4.y[2] - Y0 : Y1 - Y0, dx2 = Q ? c4.x[3] - c4.x[1] : t.x[2] - X0, dy2 = Q ? c4.y[3] - c4.y[1] : Y2 - Y0;
  const int area = dx1 * dy2 - dx2 * dy1;
  const float zs = T.zScale, z0 = (Q ? c4.iw[0] : t.iw[0]) * zs, z1 = (Q ? c4.iw[2] : t.iw[1]) * zs, z2 = (Q ? c4.iw[3] : t.iw[2]) * zs, z3 = Q ? c4.iw[1] * zs : z0;
  float ia = 16.f / (float)area, zx, zy;
  const float fdy1 = (float)dy1, fdy2 = (float)dy2, fdx1 = (float)dx1, fdx2 = (float)dx2;
  const int xr = X0 >> 4;
  const float rx = (float)(xr * 16 + 8 - X0) * (1 / 16.f), ry = (float)(yFirst * 16 + 8 - Y0) * (1 / 16.f);
  {
    const float d1 = z1 - z0, d2 = z2 - z3;
    zx = (d1 * fdy2 - d2 * fdy1) * ia, zy = (d2 * fdx1 - d1 * fdx2) * ia;
  }
  if ((area < 256 && area > -256) || absF(zx) > 8000.f || absF(zy) > 8000.f) ia = zx = zy = 0;
  const float zmin = minF(z0, minF(z1, Q ? minF(z2, z3) : z2));
  if (TX == TX_PERSP && zmin < absF(zx) * 1000.f) return false;   // muy de canto: hace falta corregir mas a menudo
  const float k1 = fdy2 * ia, k2 = fdy1 * ia, k3 = fdx1 * ia, k4 = fdx2 * ia;
  const uint32_t dzx = (uint32_t)fix16(zx), dzy = (uint32_t)fix16(zy), skip = (uint32_t)(y - yFirst);
  float zr = z0 + zx * rx + zy * ry;
  uint32_t z = ((uint32_t)roundI(zr * 16384.f) << 2) + dzy * skip;
  const float ld1 = (float)(Q ? c4.l[2] - c4.l[0] : t.l[1] - t.l[0]), ld2 = (float)(Q ? c4.l[3] - c4.l[1] : t.l[2] - t.l[0]), lx = ld1 * k1 - ld2 * k2, ly = ld2 * k3 - ld1 * k4;
  const uint32_t dlx = (uint32_t)fix16(lx), dly = (uint32_t)fix16(ly);
  uint32_t l = (uint32_t)fix16((float)(Q ? c4.l[0] : t.l[0]) + lx * rx + ly * ry) + dly * skip;
  TexView tv{nullptr, 0, 0, 0, 0, 0};
  uint32_t uv = 0, duvx = 0, duvy = 0;
  float ur = 0, vr = 0, ux = 0, uy = 0, vx = 0, vy = 0;
  if (TX != TX_FLAT) {
    tv = vista(T.texels, T.tex, t.info & 7, T.grueso);
    const float m0 = TX == TX_PERSP ? z0 : 1.f, m1 = TX == TX_PERSP ? z1 : 1.f, m2 = TX == TX_PERSP ? z2 : 1.f, m3 = TX == TX_PERSP ? z3 : 1.f;
    const int16_t(*const w)[2] = Q ? c4.uv : t.uv;
    const float u0 = (float)w[0][0] * kUv * m0, v0 = (float)w[0][1] * kUv * m0, u3 = Q ? (float)w[1][0] * kUv * m3 : u0, v3 = Q ? (float)w[1][1] * kUv * m3 : v0;
    const float u1 = (float)w[Q ? 2 : 1][0] * kUv * m1 - u0, u2 = (float)w[Q ? 3 : 2][0] * kUv * m2 - u3, v1 = (float)w[Q ? 2 : 1][1] * kUv * m1 - v0, v2 = (float)w[Q ? 3 : 2][1] * kUv * m2 - v3;
    ux = u1 * k1 - u2 * k2, uy = u2 * k3 - u1 * k4, vx = v1 * k1 - v2 * k2, vy = v2 * k3 - v1 * k4;
    ur = u0 + ux * rx + uy * ry, vr = v0 + vx * rx + vy * ry;
    if (TX == TX_AFFINE) {
      duvx = par(ux, vx), duvy = par(uy, vy), uv = par(ur, vr) + duvy * skip;
    }
  }
  constexpr uint32_t BIAS = 65535 - 32768;
  auto edge = [](int ex, int ey, int row0, float s) { return (uint32_t)roundI(((float)ex + (float)(row0 * 16 + 8 - ey) * s) * 4096.f) + BIAS; };
  // Borde largo y borde corto; izquierda y derecha se cambian una vez, no en cada fila
  const float sl = Q ? 0 : fdx2 / fdy2;
  const uint32_t sxl = (uint32_t)fix16(sl), xl = Q ? 0 : edge(X0, Y0, yFirst, sl) + sxl * skip;
  Lados L;
  if (Q) L.fd = L.fi = yFirst;
  const int ySplit = (Y1 + 7) >> 4;
  const bool longLeft = area > 0;
  const int W1 = T.w;
  const uint8_t* const lut = (const uint8_t*)T.lut;
  uint16_t* row = T.work + y * ROW;
  uint32_t xa = xl, xb = xl, sa = sxl, sb = sxl;
  float fr = (float)(int)skip;
  for (int part = 0; Q ? y < yEnd : part < 2; ++part) {
    if (Q) L.a = xa, L.b = xb, L.entra(c4, y), xa = L.a, xb = L.b, sa = L.sa, sb = L.sb;
    const int corte = Q ? L.cambio : ySplit, stop = !Q && part ? yEnd : corte < yEnd ? corte : yEnd;
    if (!Q && y >= stop) continue;
    if (!Q) {
      const float s = part ? (fdx2 - fdx1) / (fdy2 - fdy1) : fdx1 / fdy1;
      const uint32_t ss = (uint32_t)fix16(s), xs = part ? edge(t.x[1], Y1, ySplit, s) + ss * (uint32_t)(y - ySplit) : edge(X0, Y0, yFirst, s) + ss * skip;
      longLeft ? (xb = xs, sb = ss) : (xa = xs, sa = ss);
    }
    do {
      int x0 = (int32_t)xa >> 16, x1 = (int32_t)xb >> 16;
      if (x0 < 0) x0 = 0;
      if (x1 > W1) x1 = W1;
      if (x0 < x1 && asoma(row, x0, x1, z + dzx * (uint32_t)(x0 - xr), dzx)) {
        const int n = x1 - x0;
        const uint32_t dx = (uint32_t)(x0 - xr);
        if (TX == TX_FLAT) cover<false, OP_SOLID>(row + x0, n, z + dzx * dx, dzx, l + dlx * dx, dlx, 0, 0, tv, lut);
        else if (TX == TX_AFFINE) cover<true, OP_SOLID>(row + x0, n, z + dzx * dx, dzx, l + dlx * dx, dlx, uv + duvx * dx, duvx, tv, lut);
        else {
          const float h = (float)n * .5f, xm = (float)(int)dx + h, iz = 1.f / maxF(zr + zx * xm + zy * fr, zmin), um = (ur + ux * xm + uy * fr) * iz, vm = (vr + vx * xm + vy * fr) * iz, du = (ux - um * zx) * iz, dv = (vx - vm * zx) * iz;
          cover<true, OP_SOLID>(row + x0, n, z + dzx * dx, dzx, l + dlx * dx, dlx, par(um - du * h, vm - dv * h), par(du, dv), tv, lut);
        }
      }
      ++y, row += ROW, z += dzy, l += dly, xa += sa, xb += sb;
      if (TX == TX_AFFINE) uv += duvy;
      if (TX == TX_PERSP) fr += 1.f;
    } while (y != stop);
  }
  return true;
}

template <int TX, bool Q = false>
GP4_HOT __attribute__((noinline)) bool narrow(const STri& t, const Target& T, int yTop, int yBot) { return estrecho<TX, Q>(t, T, yTop, yBot); }
template <int TX, bool Q = false>                 // en perspectiva hay pocos: como raro()
__attribute__((noinline)) bool narrowRaro(const STri& t, const Target& T, int yTop, int yBot) { return estrecho<TX, Q>(t, T, yTop, yBot); }

// Y para los diminutos, que son casi la mitad: hasta cuatro puntos de ancho. A ese tamano no se aprecia que la textura, la luz o la profundidad
// cambien por dentro: se miran una vez, en el centro. Los bordes salen de la misma cuenta que en los demas, y encajan con sus vecinos sin huecos
template <bool Q = false>
GP4_HOT __attribute__((noinline)) bool tiny(const STri& t, const Target& T, int yTop, int yBot) {
  const SQuad& c4 = (const SQuad&)t;
  const float a0 = Q ? c4.iw[0] : t.iw[0], a1 = Q ? c4.iw[1] : t.iw[1], a2 = Q ? c4.iw[2] : t.iw[2], a3 = Q ? c4.iw[3] : a0, lo = minF(minF(a0, a3), minF(a1, a2)), hi = Q ? c4.cerca : maxF(a0, maxF(a1, a2));
  if (hi - lo > lo * .05f) return false;         // muy de canto: la profundidad si importa
  const int X0 = Q ? 0 : t.x[0], Y0 = Q ? c4.y[0] : t.y[0], Y1 = Q ? 0 : t.y[1], Y2 = Q ? c4.y[c4.bajo] : t.y[2], yFirst = (Y0 + 7) >> 4;
  int y = yFirst < yTop ? yTop : yFirst, yEnd = (Y2 + 7) >> 4;
  if (yEnd > yBot) yEnd = yBot;
  if (y >= yEnd) return true;
  const int dx1 = Q ? 0 : t.x[1] - X0, dy1 = Y1 - Y0, dx2 = Q ? 0 : t.x[2] - X0, dy2 = Y2 - Y0;
  const uint32_t zi = (uint32_t)roundI(Q ? (a0 + a1 + a2 + a3) * T.zScale * .25f : (a0 + a1 + a2) * T.zScale * (1 / 3.f));
  uint32_t x = 0;
  if (T.tex) {
    const int lv = t.info & 7, wl = T.tex->wlog > lv ? T.tex->wlog - lv : 0, hl = T.tex->hlog > lv ? T.tex->hlog - lv : 0;
    const int u = Q ? (c4.uv[0][0] + c4.uv[1][0] + c4.uv[2][0] + c4.uv[3][0]) >> 2 : (t.uv[0][0] + t.uv[1][0] + t.uv[2][0]) * 21845 >> 16, v = Q ? (c4.uv[0][1] + c4.uv[1][1] + c4.uv[2][1] + c4.uv[3][1]) >> 2 : (t.uv[0][1] + t.uv[1][1] + t.uv[2][1]) * 21845 >> 16;   // en 1/1024 de textura
    x = T.texels[T.tex->ofs[lv] + (((v << hl >> 10) & ((1 << hl) - 1)) << wl | ((u << wl >> 10) & ((1 << wl) - 1)))];
  }
  const uint16_t color = shade((const uint8_t*)T.lut, (Q ? (uint32_t)(c4.l[0] + c4.l[1] + c4.l[2] + c4.l[3]) << 2 : (uint32_t)(t.l[0] + t.l[1] + t.l[2]) * 21846 >> 12) & 0xF80, x);
  constexpr uint32_t BIAS = 65535 - 32768;
  auto edge = [](int ex, int ey, int row0, float s) { return (uint32_t)roundI(((float)ex + (float)(row0 * 16 + 8 - ey) * s) * 4096.f) + BIAS; };
  const float fdx1 = (float)dx1, fdx2 = (float)dx2, fdy1 = (float)dy1, fdy2 = (float)dy2, sl = Q ? 0 : fdx2 / fdy2;
  const uint32_t sxl = (uint32_t)fix16(sl), skip = (uint32_t)(y - yFirst), xl = Q ? 0 : edge(X0, Y0, yFirst, sl) + sxl * skip;
  Lados L;
  if (Q) L.fd = L.fi = yFirst;
  const int ySplit = (Y1 + 7) >> 4, W1 = T.w;
  const bool longLeft = dx1 * dy2 - dx2 * dy1 > 0;
  uint16_t* row = T.work + y * ROW;
  uint32_t xa = xl, xb = xl, sa = sxl, sb = sxl;
  for (int part = 0; Q ? y < yEnd : part < 2; ++part) {
    if (Q) L.a = xa, L.b = xb, L.entra(c4, y), xa = L.a, xb = L.b, sa = L.sa, sb = L.sb;
    const int corte = Q ? L.cambio : ySplit, stop = !Q && part ? yEnd : corte < yEnd ? corte : yEnd;
    if (!Q) {
      if (y >= stop) continue;
      const float s = part ? (fdx2 - fdx1) / (fdy2 - fdy1) : fdx1 / fdy1;
      const uint32_t ss = (uint32_t)fix16(s), xs = part ? edge(t.x[1], Y1, ySplit, s) + ss * (uint32_t)(y - ySplit) : edge(X0, Y0, yFirst, s) + ss * skip;
      longLeft ? (xb = xs, sb = ss) : (xa = xs, sa = ss);
    }
    do {
      int x0 = (int32_t)xa >> 16, x1 = (int32_t)xb >> 16;
      if (x0 < 0) x0 = 0;
      if (x1 > W1) x1 = W1;
      for (uint16_t *c = row + x0, *const e = row + x1; c < e; ++c) if (zi > c[P]) c[P] = (uint16_t)zi, c[0] = color;
      row += ROW, xa += sa, xb += sb;
    } while (++y != stop);
  }
  return true;
}

// A 800x480, lo macizo de cierto tamano: dos filas de una vez. Por dentro, bloques de 2x2 con una sola lectura de textura; en los bordes,
// punto a punto. Los contornos salen a la resolucion completa de la pantalla y cuesta la mitad que pintar cada punto
// (Va en la memoria grande, con la cache delante: la interna es de lo que usa el modo de 30 imagenes por segundo.)
// SIDE: caras muy de canto. De un punto al siguiente la profundidad cambia mas que los tres centimetros que separan una puerta de su pared; con una
// por bloque salian a rayas, y aqui cada punto lleva la suya. Funcion aparte: juntas no caben en los registros y las demas pagaban un milisegundo
template <int TX, int OP, bool SIDE = false>
void fill2(const STri& t, const Target& T, int yTop, int yBot) {
  const int X0 = t.x[0], Y0 = t.y[0], Y1 = t.y[1], Y2 = t.y[2];
  const int yFirst = (Y0 + 7) >> 4;
  int y = yFirst < yTop ? yTop : yFirst, yEnd = (Y2 + 7) >> 4;
  if (yEnd > yBot) yEnd = yBot;
  if (y >= yEnd) return;
  const int dx1 = t.x[1] - X0, dy1 = Y1 - Y0, dx2 = t.x[2] - X0, dy2 = Y2 - Y0;
  const int area = dx1 * dy2 - dx2 * dy1;
  const float zs = T.zScale, z0 = t.iw[0] * zs, z1 = t.iw[1] * zs, z2 = t.iw[2] * zs;
  float ia = 16.f / (float)area, zx, zy;
  const float fdy1 = (float)dy1, fdy2 = (float)dy2, fdx1 = (float)dx1, fdx2 = (float)dx2;
  const int xr = X0 >> 4;
  const float rx = (float)(xr * 16 + 8 - X0) * (1 / 16.f), ry = (float)(yFirst * 16 + 8 - Y0) * (1 / 16.f);
  {
    const float d1 = z1 - z0, d2 = z2 - z0;
    zx = (d1 * fdy2 - d2 * fdy1) * ia, zy = (d2 * fdx1 - d1 * fdx2) * ia;
  }
  if ((area < 256 && area > -256) || absF(zx) > 8000.f || absF(zy) > 8000.f) ia = zx = zy = 0;
  const float zmin = minF(z0, minF(z1, z2)), azx = absF(zx) * 1.08f;
  if (!SIDE && absF(zx) * zs > zmin * zmin * .05f && (maxF(z0, maxF(z1, z2)) * 40.f > zs || absF(zx) > zmin * .006f)) return fill2<TX, OP, true>(t, T, yTop, yBot);
  const float k1 = fdy2 * ia, k2 = fdy1 * ia, k3 = fdx1 * ia, k4 = fdx2 * ia;
  const uint32_t dzx = (uint32_t)fix16(zx), dzy = (uint32_t)fix16(zy), skip = (uint32_t)(y - yFirst);
  const float zc = z0 + zx * rx + zy * ry;
  uint32_t z = ((uint32_t)roundI(zc * 16384.f) << 2) + dzy * skip;
  const float ld1 = (float)(t.l[1] - t.l[0]), ld2 = (float)(t.l[2] - t.l[0]), lx = ld1 * k1 - ld2 * k2, ly = ld2 * k3 - ld1 * k4;
  const uint32_t dlx = (uint32_t)fix16(lx), dly = (uint32_t)fix16(ly);
  uint32_t l = (uint32_t)fix16((float)t.l[0] + lx * rx + ly * ry) + dly * skip;
  TexView tv{nullptr, 0, 0, 0, 0, 0};
  uint32_t uv = 0, duvx = 0, duvy = 0;
  float ur = 0, vr = 0, ux = 0, uy = 0, vx = 0, vy = 0;
  if (TX != TX_FLAT) {
    tv = vista(T.texels, T.tex, t.info & 7, T.grueso);
    const float m0 = TX == TX_PERSP ? z0 : 1.f, m1 = TX == TX_PERSP ? z1 : 1.f, m2 = TX == TX_PERSP ? z2 : 1.f;
    const float u0 = (float)t.uv[0][0] * kUv * m0, v0 = (float)t.uv[0][1] * kUv * m0, u1 = (float)t.uv[1][0] * kUv * m1 - u0, u2 = (float)t.uv[2][0] * kUv * m2 - u0, v1 = (float)t.uv[1][1] * kUv * m1 - v0, v2 = (float)t.uv[2][1] * kUv * m2 - v0;
    ux = u1 * k1 - u2 * k2, uy = u2 * k3 - u1 * k4, vx = v1 * k1 - v2 * k2, vy = v2 * k3 - v1 * k4;
    ur = u0 + ux * rx + uy * ry, vr = v0 + vx * rx + vy * ry;
    if (TX == TX_AFFINE) {
      duvx = par(ux, vx), duvy = par(uy, vy), uv = par(ur, vr) + duvy * skip;
    }
  }
  constexpr uint32_t BIAS = 65535 - 32768;
  auto edge = [](int ex, int ey, int row0, float s) DENTRO { return (uint32_t)roundI(((float)ex + (float)(row0 * 16 + 8 - ey) * s) * 4096.f) + BIAS; };
  const float sl = fdx2 / fdy2;
  const uint32_t sxl = (uint32_t)fix16(sl);
  uint32_t xl = edge(X0, Y0, yFirst, sl) + sxl * skip, xs, sxs;
  const int ySplit = (Y1 + 7) >> 4;
  auto lower = [&](int at) DENTRO {
    const float s = (fdx2 - fdx1) / (fdy2 - fdy1);
    sxs = (uint32_t)fix16(s), xs = edge(t.x[1], Y1, ySplit, s) + sxs * (uint32_t)(at - ySplit);
  };
  if (y < ySplit) {
    const float s = fdx1 / fdy1;
    sxs = (uint32_t)fix16(s), xs = edge(X0, Y0, yFirst, s) + sxs * skip;
  } else lower(y);
  const bool longLeft = area > 0;
  const int W1 = T.w;
  const uint8_t* const lut = (const uint8_t*)T.lut;
  const bool ancho = OP == OP_SOLID && (area > 60000 || area < -60000) && yEnd - y >= 8;
  int hl = 0, hr = W1, firme = (y - T.top) & 7 ? 1 << 20 : y;
  // Siempre por parejas de filas, la primera par. Si el triangulo empieza en la segunda, o acaba en la primera, la otra va vacia
  int py = y & ~1;
  if (py != y) z -= dzy, l -= dly, uv -= duvy;
  uint16_t* row = T.work + py * ROW;
  float fr = (float)(py - yFirst) + .5f;
  // Se mira en el centro del bloque; la profundidad, en el centro de cada fila
  const uint32_t zh = (uint32_t)((int32_t)dzx >> 1), lh = (uint32_t)((int32_t)(dlx + dly) >> 1), dz2 = dzx * 2, dl2 = dlx * 2, duv2 = duvx * 2;
  const float zxs = zx * .5f, uxs = ux * .5f, vxs = vx * .5f, lejos[3] = {azx * 1024, azx * 4096, azx * 16384};
  const bool dePie = dzy + 0x4000u < 0x8000u;   // menos de un cuarto de escalon de profundidad por fila
  // Bordes de una fila, y paso a la siguiente
  uint32_t xa = longLeft ? xl : xs, xb = longLeft ? xs : xl, sa = longLeft ? sxl : sxs, sb = longLeft ? sxs : sxl;
  auto spanAt = [&](int& a, int& b) DENTRO {
    a = (int32_t)xa >> 16, b = (int32_t)xb >> 16;
    if (a < 0) a = 0;
    if (b > W1) b = W1;
    if (ancho) hl = a > hl ? a : hl, hr = b < hr ? b : hr;
  };
  auto step = [&](int next) DENTRO {
    xa += sa, xb += sb;
    if (next == ySplit) {
      lower(next);
      if (longLeft) xb = xs, sb = sxs; else xa = xs, sa = sxs;
    }
  };
  int tb0 = X0, tb1 = X0;
  for (int i = 1; i < 3; ++i) { if (t.x[i] < tb0) tb0 = t.x[i]; if (t.x[i] > tb1) tb1 = t.x[i]; }
  tb0 = tb0 < 0 ? 0 : tb0 >> 8, tb1 = (tb1 >> 4 >= W1 ? W1 - 1 : tb1 >> 4) >> 4;
  uint32_t* us = T.used + ((py - T.top) >> 1);     // donde ya hay algo pintado, en estas dos filas
  int ta = 0, tb = W1;                             // lo que queda entre las puntas tapadas, para toda la fila de bloques
  uint32_t tras = 0;                               // y, por dentro, los trozos de 32 puntos que quedan detras de algo
  const float zbx = zx * 16.f, zhi = maxF(zx * 15.f, 0.f) + 1.f, zbase = zc + zx * (float)(tb0 * 16 - xr);
  auto tapado = [&]() DENTRO {
    {
      const uint16_t* const hb = T.hz + ((py - T.top) >> 3) * BW;
      const int f0 = py < y ? y : py, f1 = py + 7 < yEnd ? py + 7 : yEnd - 1;
      float q = zbase + zy * (float)((zy > 0 ? f1 : f0) - yFirst) + zhi;   // lo mas cerca que llega en cada bloque
      int b = tb0, e = tb1;
      while (b <= e && hb[b] && (float)hb[b] >= q) ++b, q += zbx;
      q += zbx * (float)(e - b);
      while (e > b && hb[e] && (float)hb[e] >= q) --e, q -= zbx;
      ta = b * 16, tb = e < b ? 0 : e * 16 + 16;
      tras = 0;
      q = zbase + zy * (float)((zy > 0 ? f1 : f0) - yFirst) + zhi + zbx * (float)(((b + 1) & ~1) - tb0) + maxF(zbx, 0.f);
      for (int c = (b + 1) >> 1; c * 2 < e; ++c, q += zbx * 2) if (hb[c * 2] && hb[c * 2 + 1] && (float)hb[c * 2] >= q && (float)hb[c * 2 + 1] >= q) tras |= 1u << c;
    }
  };
  if (ancho) tapado();
  for (;;) {
    int a0 = 0, a1 = 0, b0 = 0, b1 = 0;
    if (py >= y) spanAt(a0, a1), step(py + 1);
    if (py + 1 < yEnd) spanAt(b0, b1), step(py + 2);
    if (a1 <= a0) a0 = a1 = b1 > b0 ? b1 : 0;      // una fila vacia no cuenta, pero no estorba a la otra
    if (b1 <= b0) b0 = b1 = a1;
    int x0 = a0 < b0 ? a0 : b0, x1 = a1 > b1 ? a1 : b1;
    if (x0 < x1) {
      if (ancho && (x0 < ta || x1 > tb)) {
        if (x0 < ta) x0 = ta;
        if (x1 > tb) x1 = tb;
        if (a0 < x0) a0 = x0;
        if (a1 > x1) a1 = x1;
        if (b0 < x0) b0 = x0;
        if (b1 > x1) b1 = x1;
      }
      if (x0 < x1) {
        const uint32_t mio = trozos(x0, x1), hay = *us & mio;
        *us |= mio;
        x0 &= ~1, x1 = (x1 + 1) & ~1;
        int i0 = ((a0 > b0 ? a0 : b0) + 1) & ~1, i1 = (a1 < b1 ? a1 : b1) & ~1;   // por dentro, los bloques enteros
        const uint32_t dx = (uint32_t)(x0 - xr);
        uint32_t zz = z + dzx * dx + zh, ll = l + dlx * dx + lh, t0 = uv + duvx * dx, dt = duv2;
        uint16_t* q = row + x0;
        int x = x0, se = x1;                       // hasta donde vale esta recta de la textura
        // La perspectiva se divide una vez por fila y otra cada `most` puntos: los bordes van con la misma cuenta que lo de dentro
        float fz = 0, fu = 0, fv = 0, u = 0, v = 0;
        int most = 0;
        auto recta = [&]() DENTRO {
          const int n = x1 - x > most ? most : x1 - x;
          const float fs = (float)n, is = n == 16 ? 1 / 8.f : 2.f / fs;
          fz = maxF(fz + zx * fs, zmin), fu += ux * fs, fv += vx * fs;
          const float iz = 1.f / fz, ue = fu * iz, ve = fv * iz;
          t0 = par(u, v), dt = par((ue - u) * is, (ve - v) * is);
          u = ue, v = ve, se = x + n;
        };
        if (TX == TX_PERSP) {
          const float fx = (float)(int)dx;
          fz = maxF(zc + zx * fx + zy * fr + zxs, zmin), fu = ur + ux * fx + uy * fr + uxs, fv = vr + vx * fx + vy * fr + vxs;
          const float iz = 1.f / fz, fe = fz + zx * (float)(x1 - x0), far = fe < fz ? maxF(fe, zmin) : fz;
          u = fu * iz, v = fv * iz;
          most = far > lejos[1] ? far > lejos[2] ? 128 : 64 : far > lejos[0] ? 32 : 16;
          recta();
        }
        auto avanza = [&](int n) DENTRO {
          x += n, q += n, zz += dzx * (uint32_t)n, ll += dlx * (uint32_t)n, t0 += dt * (uint32_t)(n >> 1);
          if (TX == TX_PERSP && x == se && x < x1) recta();
        };
        // Bloques a medias: los mismos colores, y cada punto si le toca. izq, der: que lado puede quedar fuera
        auto borde = [&](int hasta, bool izq, bool der) DENTRO {
          while (x < hasta) {
            const uint32_t k = TX == TX_FLAT ? 0 : texel(tv, t0);
            if (OP == OP_SOLID || k != kHole) {
              const uint32_t zi = SIDE ? zz - zh : zz, zd = zz + zh, za = zi >> 16, zb = (zi + dzy) >> 16, ze = SIDE ? zd >> 16 : za, zf = SIDE ? (zd + dzy) >> 16 : zb;
              const uint16_t color = shade(lut, (ll >> 12) & 0xF80, k);
              uint16_t* const d = q + ROW;
              if ((!izq || x >= a0) && (!der || x < a1) && za > q[P]) q[P] = (uint16_t)za, q[0] = color;
              if ((!izq || x + 1 >= a0) && (!der || x + 1 < a1) && ze > q[P + 1]) q[P + 1] = (uint16_t)ze, q[1] = color;
              if ((!izq || x >= b0) && (!der || x < b1) && zb > d[P]) d[P] = (uint16_t)zb, d[0] = color;
              if ((!izq || x + 1 >= b0) && (!der || x + 1 < b1) && zf > d[P + 1]) d[P + 1] = (uint16_t)zf, d[1] = color;
            }
            avanza(2);
          }
        };
        auto dentro = [&](int hasta, bool nada) DENTRO {
          while (x < hasta) {
            const int n = (hasta < se ? hasta : se) - x, m = n >> 1;
            if (!(((ll + dl2 * (uint32_t)(m - 1)) ^ ll) >> 19)) {
              if (nada && SIDE) fresh<TX != TX_FLAT, OP, 0>(q, m, zz, dz2, dzy, ll, t0, dt, tv, lut);
              else if (nada) dz2 + 0x4000u < 0x8000u ? fresh<TX != TX_FLAT, OP, 4>(q, m, zz, dz2, dzy, ll, t0, dt, tv, lut) : fresh<TX != TX_FLAT, OP, 1>(q, m, zz, dz2, dzy, ll, t0, dt, tv, lut);
              else if (!SIDE && dePie) quads<TX != TX_FLAT, OP, true, true, false>(q, m, zz, dz2, 0, ll, 0, t0, dt, tv, lut);
              else quads<TX != TX_FLAT, OP, true, false, SIDE>(q, m, zz, dz2, dzy, ll, 0, t0, dt, tv, lut);
            } else quads<TX != TX_FLAT, OP, false, false, SIDE>(q, m, zz, dz2, dzy, ll, dl2, t0, dt, tv, lut);
            avanza(n);
          }
        };
        if (i0 >= i1) borde(x1, true, true);
        else {
          borde(i0, true, false);
          if (!hay) dentro(i1, true);              // lo mas corriente: aqui no habia nada
          else if (hay != mio || tras & mio) {
            for (uint32_t b = 1u << (x >> 5); x < i1;) {   // a ratos si, a ratos no, y a ratos detras de algo
              const uint32_t nada = hay & b, no = tras & b;
              int e = x;
              do e = (e | 31) + 1, b <<= 1; while (e < i1 && !(hay & b) == !nada && !(tras & b) == !no);
              if (e > i1) e = i1;
              if (!no) dentro(e, !nada);
              else while (x < e) avanza((e < se ? e : se) - x);
            }
          } else dentro(i1, false);
          borde(x1, false, true);
        }
      }
    }
    py += 2;
    const int yn = py < yEnd ? py : yEnd;
    if (ancho && (((yn - T.top) & 7) == 0 || yn == T.end)) {   // acaba una fila de bloques
      if (firme < yn && hr - hl >= 16) {
        const int b0 = (hl + 15) >> 4, b1 = hr == W1 ? (W1 + 15) >> 4 : hr >> 4;
        const float base = zc + zy * (float)(yn - 1 - yFirst) - maxF(zy * 7.f, 0.f) + minF(zx * 15.f, 0.f) - 3.f - .5f * (absF(zx) + absF(zy)), dq = zx * 16.f;
        float q = base + zx * (float)(b0 * 16 - xr);
        uint16_t* h = T.hz + ((yn - 1 - T.top) >> 3) * BW + b0;
        for (int b = b0; b < b1; ++b, ++h, q += dq) {
          const int zq = roundI(q);
          if (zq > *h) *h = (uint16_t)(zq > 65535 ? 65535 : zq);
        }
      }
      if (yn == yEnd) break;
      hl = 0, hr = W1, firme = yn;
      tapado();
    } else if (yn == yEnd) break;
    ++us;
    row += ROW * 2, z += dzy * 2, l += dly * 2;
    if (TX == TX_AFFINE) uv += duvy * 2;
    if (TX == TX_PERSP) fr += 2.f;
  }
}
typedef void (*FillFn)(const STri&, const Target&, int, int);
const FillFn kFill2[2][3] = {{fill2<TX_FLAT, OP_SOLID>, fill2<TX_AFFINE, OP_SOLID>, fill2<TX_PERSP, OP_SOLID>}, {fill2<TX_FLAT, OP_SOLID>, fill2<TX_AFFINE, OP_HOLES>, fill2<TX_PERSP, OP_HOLES>}};
const FillFn kFill[5][3] = {{raro<TX_FLAT, OP_SOLID>, raro<TX_AFFINE, OP_SOLID>, fill<TX_PERSP, OP_SOLID>},
                            {raro<TX_FLAT, OP_SOLID>, raro<TX_AFFINE, OP_HOLES>, raro<TX_PERSP, OP_HOLES>},
                            {raro<TX_FLAT, OP_BLEND>, raro<TX_AFFINE, OP_BLEND>, fill<TX_PERSP, OP_BLEND>},
                            {raro<TX_FLAT, OP_SHADOW>, raro<TX_FLAT, OP_SHADOW>, raro<TX_FLAT, OP_SHADOW>},
                            {raro<TX_FLAT, OP_LIGHT>, raro<TX_AFFINE, OP_LIGHT>, raro<TX_PERSP, OP_LIGHT>}};

// Halos, fogonazos y destellos: tambien son manchas suaves, asi que van por bloques de 2x2. Contra el cielo, punto a punto y poniendolo debajo
GP4_HOT __attribute__((noinline)) void halo(uint16_t* row, int x0, int x1, int n, uint32_t zi, uint32_t u0, uint32_t du, uint32_t v, uint32_t dv, const uint8_t* texels, int wl, uint32_t um, uint32_t vm, const uint8_t* lut, const uint16_t* sky, int skyStride) {
  const uint32_t zq = zi + (zi >> 7) + 1, zt = (zq > 0x7FFF ? 0x7FFF : zq) * 0x00010001u | 0x80008000u;
  u0 += du >> 1, v += dv >> 1;
  for (; n > 0; n -= 2, row += ROW * 2, v += dv * 2, sky += skyStride * 2) {
    const uint8_t* const t = texels + ((v >> 8 & vm) << wl);
    uint32_t u = u0;
    for (uint32_t *a = (uint32_t*)(row + x0), *const e = (uint32_t*)(row + x1); a < e; ++a, u += du * 2) {
      const uint32_t x = t[u >> 8 & um];
      if (x == kHole) continue;
      uint32_t s = *(const uint16_t*)(lut + x);
      if (!s) continue;
      const uint32_t za = a[P / 2], zb = a[ROW / 2 + P / 2];
      if (!(za & 0xFFFF) | !(za >> 16) | !(zb & 0xFFFF) | !(zb >> 16)) {   // aqui hay cielo: se pone debajo, y el halo pasa a ser la superficie
        auto cielo = [&](uint16_t* c, uint32_t s) DENTRO { if (!c[P]) c[0] = (uint16_t)s, c[P] = (uint16_t)zi; };
        uint16_t* const c = (uint16_t*)a;
        cielo(c, sky[0]), cielo(c + 1, sky[0]), cielo(c + ROW, sky[skyStride]), cielo(c + ROW + 1, sky[skyStride]);
        asm volatile("" ::: "memory");           // lo de abajo lo relee de dos en dos
      }
      s |= s << 16;
      alumbra(a, zt, s & kLo, s >> 5 & kHi);
    }
  }
}

// Halos, fogonazos y humo son imagenes de frente: misma profundidad, misma luz y la textura avanza solo en horizontal.
// Lo que no cambia se saca del bucle, no se lee la textura de lo tapado y no hay que recorrer los bordes de dos triangulos.
template <int OP>
GP4_HOT void imageRows(uint16_t* row, int x0, int x1, int n, uint32_t zi, uint32_t u0, uint32_t du, uint32_t v, uint32_t dv, const uint8_t* texels,
                       int wl, uint32_t um, uint32_t vm, const uint8_t* lut, uint32_t alpha, const uint16_t* sky, int skyStride, const uint8_t* trim, int cells) {
  const uint32_t zt = OP == OP_LIGHT ? zi + (zi >> 7) + 1 : zi, cell = (u0 >> 8 & um) & ~(((um + 1) / (uint32_t)cells) - 1);   // primera columna de la celda
  const float inv = du ? 1.f / (float)(int32_t)du : 0;
  uint32_t last = ~0u;
  int xa = x0, xb = x1;
  bool solido = false;
  for (; n > 0; --n, row += ROW, v += dv, sky += skyStride) {
    const uint32_t line = v >> 8 & vm;
    if (trim && line != last) {  // solo lo que tiene algo pintado en esta fila
      last = line;
      const uint8_t* q = trim + line * (uint32_t)cells * 2;   // `trim` ya apunta a la celda
      const int fin = q[1] & 127;
      solido = q[1] & 128;
      const float base = (float)(int32_t)u0;
      xa = x0 + ceilI(((float)((cell + q[0]) << 8) - base) * inv), xb = x0 + ceilI(((float)((cell + (uint32_t)fin) << 8) - base) * inv);
      if (xa < x0) xa = x0;
      if (xb > x1) xb = x1;
      if (q[0] >= fin) xb = xa;
      const uint8_t* const f = texels + (line << wl);   // por el redondeo de la division, un punto de mas en cada punta
      if (xa < xb && f[(u0 + du * (uint32_t)(xa - x0)) >> 8 & um] == kHole) ++xa;
      if (xa < xb && f[(u0 + du * (uint32_t)(xb - 1 - x0)) >> 8 & um] == kHole) --xb;
    }
    if (xa >= xb) continue;
    const uint8_t* const t = texels + (line << wl);
    uint32_t u = u0 + du * (uint32_t)(xa - x0);
    if (OP == OP_HOLES && du < 128) {            // muy ampliada (una palmera de cerca): de texel en texel, y los huecos de un salto
      uint16_t *c = row + xa, *const e = row + xb;
      do {
        const uint32_t x = t[u >> 8 & um];
        int n = (int)((float)(256 - (u & 255)) * inv) + 1;   // puntos que quedan de este texel
        if (n > e - c) n = (int)(e - c);
        u += du * (uint32_t)n;
        if (x == kHole) { c += n; continue; }
        const uint16_t s = *(const uint16_t*)(lut + x);
        for (uint16_t* const f = c + n; c != f; ++c) if (zt > c[P]) c[P] = (uint16_t)zi, c[0] = s;
      } while (c < e);
      continue;
    }
    if (OP == OP_HOLES && solido) {
      for (uint16_t *c = row + xa, *const e = row + xb; c != e; ++c, u += du)
        if (zt > c[P]) c[P] = (uint16_t)zi, c[0] = *(const uint16_t*)(lut + t[u >> 8 & um]);
      continue;
    }
    for (uint16_t *c = row + xa, *const e = row + xb; c != e; ++c, u += du) {
      const uint32_t zd = c[P];
      if (zt <= zd) continue;
      const uint32_t x = t[u >> 8 & um];
      if (x == kHole) continue;
      const uint32_t s = *(const uint16_t*)(lut + x);
      if (OP == OP_HOLES) {
        c[P] = (uint16_t)zi, c[0] = (uint16_t)s;
        continue;
      }
      uint32_t dst = c[0];
      if (!zd) dst = *sky, c[P] = (uint16_t)zi;
      c[0] = packed((spread(s) * alpha + spread(dst) * (32 - alpha)) >> 5);
    }
  }
}
}  // namespace

// Una figura: recortes[fila] dice donde empieza y donde acaba lo pintado, asi que no hay puntos vacios que saltar
GP4_HOT void Gfx::stamp(const Stamp& s, int y0, int y1, uint16_t* work) {
  const int a = s.y0 < y0 ? y0 : s.y0, b = s.y1 < y1 ? s.y1 : y1;
  if (a >= b) return;
  const uint32_t zi = s.z;
  {  // tapada entera por algo mas cercano
    const int c0 = (s.x0 < 0 ? 0 : s.x0) >> 4, c1 = ((s.x1 > W_ ? W_ : s.x1) - 1) >> 4;
    const uint16_t* const hz = hz_[work_(work, y0)];
    bool ve = false;
    for (int r = (a - y0) >> 3; r <= (b - 1 - y0) >> 3 && !ve; ++r) for (int c = c0; c <= c1; ++c) if (hz[r * BW + c] < zi) { ve = true; break; }
    if (!ve) return;
  }
  const Cell& C = *(const Cell*)s.cell;
  const uint8_t* line_ = C.rows();
  const uint16_t* const lut = s.lut;
  uint32_t v = s.v0 + s.dv * (uint32_t)(a - s.y0), at = 0;
  uint16_t* row = work + a * ROW;
  const float inv = s.inv;
  for (int y = a; y < b; ++y, v += s.dv, row += ROW) {
    const uint32_t line = v >> 16;
    if (line >= C.h) break;
    for (; at < line; ++at) line_ = Cell::next(line_);   // las filas se recorren en orden: no hace falta una tabla de donde empieza cada una
    const uint8_t* q = line_;
    const int ta = q[0], tb = q[1];
    if (ta >= tb) continue;
    q += 2;
    // De columnas del dibujo a columnas de pantalla. Al menos un punto: a lo lejos las piernas miden menos que eso
    int xa, xb;
    if (s.flip) xa = s.x0 + roundI((float)(C.w - tb) * inv), xb = s.x0 + roundI((float)(C.w - ta) * inv);
    else xa = s.x0 + roundI((float)ta * inv), xb = s.x0 + roundI((float)tb * inv);
    if (xb <= xa) xb = xa + 1;
    int32_t u = s.flip ? ((tb - ta) << 16) - 1 - (s.du >> 1) : s.du >> 1;
    const int32_t du = s.flip ? -s.du : s.du, top = ((tb - ta) << 16) - 1;
    if (xa < 0) u -= du * xa, xa = 0;
    if (xb > W_) xb = W_;
    for (uint16_t *c = row + xa, *const e = row + xb; c < e; ++c, u += du) {
      if (zi <= c[P]) continue;
      const uint32_t x = q[(u < 0 ? 0 : u > top ? top : u) >> 16];
      if (x == kHole) continue;
      c[P] = (uint16_t)zi, c[0] = *(const uint16_t*)((const uint8_t*)lut + x);
    }
  }
}

// Tan pequeno y tan de frente que la perspectiva no llega a mover la textura un punto
GP4_INLINE bool casiPlano(const STri& t) {
  const float a = t.iw[0], b = t.iw[1], c = t.iw[2], lo = minF(a, minF(b, c)), hi = maxF(a, maxF(b, c));
  return hi - lo < lo * .12f;
}
GP4_HOT void Gfx::rasterRun(const Run& r, int y0, int y1, uint16_t* work) {
  uint32_t* const used = used_[work_(work, y0)];
  const int W1 = W_ - 1, paso = pairs_ ? 1 : 2;     // a 800x480, cada dos filas; si no, cada cuatro: solo sirven para saber donde es todo cielo
  auto mark = [&](int xa, int xb, int ya, int yb) {   // puntos, los dos extremos incluidos
    if (xa < 0) xa = 0;
    if (xb > W1) xb = W1;
    if (ya < y0) ya = y0;
    if (yb >= y1) yb = y1 - 1;
    if (xa > xb) return;
    const uint32_t m = trozos(xa, xb + 1);
    for (int r = (ya - y0) >> paso; r <= (yb - y0) >> paso; ++r) used[r] |= m;
  };
  if (r.alpha & 0x40) {  // gente y coches lejanos
    for (const Stamp *s = (const Stamp*)r.tri, *e = s + r.n; s != e; ++s) if (s->y1 > y0 && s->y0 < y1) stamp(*s, y0, y1, work), mark(s->x0, s->x1, s->y0, s->y1 - 1);
    return;
  }
  if (r.alpha & 0x80) {  // lote de imagenes: cada par de triangulos es un rectangulo
    for (const STri *t = r.tri, *e = t + r.n; t < e; t += 2) {
      const int X0 = t->x[0], X1 = t->x[2], Y0 = t->y[0], Y1 = t->y[2], top = (Y0 + 7) >> 4, xa = (X0 + 7) >> 4;
      const int b = (Y1 + 7) >> 4, x0 = xa < 0 ? 0 : xa, xb = (X1 + 7) >> 4, x1 = xb > W_ ? W_ : xb;
      int a = top < y0 ? y0 : top, bot = b > y1 ? y1 : b;
      if (a >= bot || x0 >= x1) continue;
      const uint32_t zi = (uint32_t)roundI(t->iw[0] * zScale_ * 16384.f) >> 14;
      {  // las filas de bloques de arriba y de abajo donde algo la tapa entera: un arbol detras de un edificio se recorria punto a punto
        const uint16_t* const hz = hz_[work_(work, y0)];
        auto shut = [&](int r) { for (int c = x0 >> 4; c <= (x1 - 1) >> 4; ++c) if (hz[r * BW + c] < zi) return false; return true; };
        while (a < bot && shut((a - y0) >> 3)) a = y0 + (((a - y0) >> 3) + 1) * 8;
        while (a < bot && shut((bot - 1 - y0) >> 3)) bot = y0 + ((bot - 1 - y0) >> 3) * 8;
        if (a >= bot) continue;
      }
      mark(x0, x1 - 1, a, bot - 1);
      const int lv = t->info & 7, wl = r.tex->wlog > lv ? r.tex->wlog - lv : 0, hl = r.tex->hlog > lv ? r.tex->hlog - lv : 0;
      const float ku = (float)(1 << wl) * .25f, kv = (float)(1 << hl) * .25f, du = (float)(t->uv[2][0] - t->uv[0][0]) * ku * 16 / (float)(X1 - X0), dv = (float)(t->uv[2][1] - t->uv[0][1]) * kv * 16 / (float)(Y1 - Y0);
      const uint32_t u = (uint32_t)roundI((float)t->uv[0][0] * ku + du * ((float)(x0 * 16 + 8 - X0) * (1 / 16.f))), v = (uint32_t)roundI((float)t->uv[0][1] * kv + dv * ((float)(top * 16 + 8 - Y0) * (1 / 16.f))) + (uint32_t)roundI(dv) * (uint32_t)(a - top);   // desde su primera fila: igual sea cual sea la franja
      const uint8_t* lut = (const uint8_t*)r.lut + (((uint32_t)t->l[0] << 4) & 0xF80);
      if ((r.flags & CF_LIGHT) == CF_LIGHT) {    // a bloques enteros: un punto mas o menos en el borde de un halo no se ve
        const int a2 = a & ~1, xa2 = x0 & ~1;
        halo(work + a2 * ROW, xa2, (x1 + 1) & ~1, ((bot + 1) & ~1) - a2, zi, u - (uint32_t)roundI(du) * (uint32_t)(x0 - xa2), (uint32_t)roundI(du), v - (uint32_t)roundI(dv) * (uint32_t)(a - a2), (uint32_t)roundI(dv), r.texels + r.tex->ofs[lv], wl,
             (1u << wl) - 1, (1u << hl) - 1, lut, &skyRow_[a2].flat, (int)(sizeof(SkyRow) / 2));
        continue;
      }
      const auto rows = r.flags & CF_BLEND ? imageRows<OP_BLEND> : imageRows<OP_HOLES>;
      rows(work + a * ROW, x0, x1, bot - a, zi, u, (uint32_t)roundI(du), v, (uint32_t)roundI(dv), r.texels + r.tex->ofs[lv], wl, (1u << wl) - 1, (1u << hl) - 1, lut, r.alpha & 63, &skyRow_[a].flat, (int)(sizeof(SkyRow) / 2),
           r.tex == trimTex_ && lv < 5 && trimAt_[lv] >= 0 && (1 << wl) >= trimCells_ && du > 1 ? trim_ + trimAt_[lv] + ((u >> 8 & ((1u << wl) - 1)) / (uint32_t)((1 << wl) / trimCells_)) * 2 : nullptr, trimCells_);
    }
    return;
  }
  uint16_t* const hz = hz_[work_(work, y0)];
  const Target T{work, W_, zScale_, r.lut, r.texels, r.tex, r.alpha, &skyRow_[0].flat, (int)(sizeof(SkyRow) / 2), hz, used, suma_[work_(work, y0)], grueso_, y0, y1};
  const int op = (r.flags & CF_LIGHT) == CF_LIGHT ? OP_LIGHT
                 : r.flags & CF_SHADOW  ? OP_SHADOW
                 : r.flags & CF_BLEND ? OP_BLEND
                 : r.flags & CF_HOLES ? OP_HOLES
                                      : OP_SOLID;
  // Solo a 800x480. A menos resolucion se nota: corta las lineas finas del suelo y raya las sombras, aunque se limite a las texturas ampliadas
  const bool doble = pairs_ && op <= OP_HOLES;
  const FillFn* const K = doble ? kFill2[op] : kFill[op];
  const FillFn flat = K[0], affine = K[1], persp = K[2];
  const bool tex = r.tex != nullptr, test = op != OP_SHADOW && op != OP_LIGHT;   // esas dos admiten quedar un pelo por detras
  const int lo = y0 * 16 + 8, hi = y1 * 16 - 8;  // centros de la primera y la ultima fila
  const float zs = zScale_;
  for (const STri *t = r.tri, *e = t + r.n; t != e; ++t) {
    const SQuad* const q = op == OP_SOLID && t->info & kCuatro ? (const SQuad*)t++ : nullptr;   // dos en uno
    if (q ? q->y[q->bajo] <= lo || q->y[0] > hi : t->y[2] <= lo || t->y[0] > hi) continue;
    if (test) {  // entero detras de lo que ya hay?
      const int zt = roundI((q ? q->cerca : maxF(t->iw[0], maxF(t->iw[1], t->iw[2]))) * zs) + 1;
      int x0, x1;
      if (q) x0 = q->x0, x1 = q->x1;
      else {
        x0 = x1 = t->x[0];
        if (t->x[1] < x0) x0 = t->x[1]; else x1 = t->x[1];
        if (t->x[2] < x0) x0 = t->x[2]; else if (t->x[2] > x1) x1 = t->x[2];
      }
      x0 >>= 4, x1 >>= 4;
      if (x0 > W1 || x1 < 0) continue;
      const int ya = (q ? q->y[0] : t->y[0]) >> 4, yb = (q ? q->y[q->bajo] : t->y[2]) >> 4;
      const int b0 = (x0 < 0 ? 0 : x0) >> 4, b1 = (x1 > W1 ? W1 : x1) >> 4;
      int r0 = (ya < y0 ? 0 : ya - y0) >> 3, r1 = ((yb >= y1 ? y1 - 1 : yb) - y0) >> 3;
      const uint16_t* h = hz + r0 * BW;
      auto open = [&] { for (int b = b0; b <= b1; ++b) if (h[b] < zt) return true; return false; };
      while (r0 <= r1 && !open()) ++r0, h += BW;
      if (r0 > r1) continue;
      h = hz + r1 * BW;
      while (!open()) --r1, h -= BW;
      const int a = y0 + r0 * 8, z = y0 + r1 * 8 + 8;   // solo las filas donde podria asomarse
      const int b = z < y1 ? z : y1;
      auto pintado = [&]() DENTRO {
        const uint32_t m = trozos(x0 < 0 ? 0 : x0, x1 >= W1 ? W1 + 1 : x1 + 1);
        for (int r = ((ya > a ? ya : a) - y0) >> paso; r <= ((yb < b ? yb : b - 1) - y0) >> paso; ++r) used[r] |= m;
      };
      if (q) {
        const STri& c = *(const STri*)q;
        pintado();
        if (x1 - x0 < 4 && r1 - r0 < 2 && tiny<true>(c, T, a, b)) continue;
        const bool lejos = c.info & 8;
        if (x1 - x0 < 31 && (!tex ? narrow<TX_FLAT, true>(c, T, a, b) : lejos ? narrowRaro<TX_PERSP, true>(c, T, a, b) : narrow<TX_AFFINE, true>(c, T, a, b))) continue;
        (!tex ? raro<TX_FLAT, OP_SOLID, true> : lejos ? fill<TX_PERSP, OP_SOLID, true> : raro<TX_AFFINE, OP_SOLID, true>)(c, T, a, b);
        continue;
      }
      if (op == OP_SOLID && x1 - x0 < 4 && r1 - r0 < 2 && tiny(*t, T, a, b)) { pintado(); continue; }
      if (op == OP_SOLID && x1 - x0 < (doble ? 18 : 31) && (!tex ? narrow<TX_FLAT>(*t, T, a, b) : t->info & 8 && !(doble && casiPlano(*t)) ? narrowRaro<TX_PERSP>(*t, T, a, b) : narrow<TX_AFFINE>(*t, T, a, b))) { pintado(); continue; }
      (!tex ? flat : t->info & 8 ? persp : affine)(*t, T, a, b);
      if (!doble) pintado();         // a 800x480 se apunta el solo, y al acabar cada fila de bloques: mientras se pinta, lo suyo no cuenta
      continue;
    }
    if (op == OP_LIGHT) {
      if (!tex && sumaDe_[work_(work, y0)] != r.lut) {
        uint32_t* s = suma_[work_(work, y0)];
        sumaDe_[work_(work, y0)] = r.lut;
        const int c = work_(work, y0);
        if (focos_[c]) enfoca(c, y0, work);  // los pendientes eran de otro color
        for (int k = 0; k < kLevels; ++k, s += 2) { const uint32_t q = r.lut[k * kColors] * 0x10001u; s[0] = q & kLo, s[1] = q >> 5 & kHi; }
        for (int k = kLevels; k < kFocos; ++k, s += 2) {
          const uint32_t q = suma2(r.lut[(kLevels - 1) * kColors] * 0x10001u, s[-62], s[-61]);
          s[0] = q & kLo, s[1] = q >> 5 & kHi;
        }
      }
      const int xa = t->x[1] < t->x[0] ? t->x[1] : t->x[0], xb = t->x[1] > t->x[0] ? t->x[1] : t->x[0];
      mark((t->x[2] < xa ? t->x[2] : xa) >> 4, (t->x[2] > xb ? t->x[2] : xb) >> 4, t->y[0] >> 4, t->y[2] >> 4);
    }
    const bool pegado = op != OP_SOLID && maxF(t->iw[0], maxF(t->iw[1], t->iw[2])) * zs > 32000.f;   // casi tocando la camara: punto a punto
    if (op == OP_SHADOW && !tex && !pegado) { charco<true>(*t, T, y0, y1, nullptr); continue; }
    if (op == OP_LIGHT && !tex && !pegado) {
      const int c = work_(work, y0);
      if (W_ <= P / 2 && !focos_[c]) {             // el primero: sitio limpio para los apuntes
        focos_[c] = true;
        for (int y = y0, k = 0; k < GP4_TILES / 2; y += 2, ++k) foco_[c][k][0] = 32767, foco_[c][k][1] = 0, memset((uint32_t*)(work + y * ROW) + FOCO, 0, (size_t)W_ * 2);
      }
      charco<false>(*t, T, y0, y1, W_ <= P / 2 ? foco_[c] : nullptr);
      continue;
    }
    (!tex ? flat : t->info & 8 ? persp : affine)(*t, T, y0, y1);
  }
}

// Reloj de ciclos. En el PC no hace falta: alli manda la altura de cada franja
static inline uint32_t ticks() {
#ifdef __riscv
  uint32_t c;
  asm volatile("csrr %0, mcycle" : "=r"(c));
  return c;
#else
  return 0;
#endif
}
GP4_HOT void Gfx::raster(int core) {
  // Casi todo es macizo: lo demas se apunta una vez y no se vuelve a buscar en cada franja
  uint16_t* const other = (uint16_t*)(buf_.scratch + core * kScratch);
  int nother = 0;
  collect();
  for (int i = 0; i < nlist_; ++i) if (run_[list_[i]].flags & (CF_BLEND | CF_SHADOW) && nother < kScratch / 2) other[nother++] = list_[i];
  for (int i; (i = taken_.fetch_add(1, std::memory_order_relaxed)) < strips_;) {
    const uint32_t t = ticks();
    strip(core, seq_[i], other, nother);
    if (const uint32_t d = ticks() - t) cost_[seq_[i]] = d;
  }
}
GP4_HOT void Gfx::enfoca(int core, int y0, uint16_t* work) {
  focos_[core] = false;
  const uint32_t* const suma = suma_[core];
  uint32_t* row = (uint32_t*)(work + y0 * ROW);
  for (int k = 0; k < GP4_TILES / 2; ++k, row += ROW) {
    for (uint32_t *a = row + foco_[core][k][0], *const e = row + foco_[core][k][1]; a < e; ++a) {
      const uint32_t w = a[FOCO], v = w >> 3 & 0x1FFF;
      if (!v) continue;
      const uint32_t n = w >> 16, *const s = suma + (v < (uint32_t)kFocos ? v : kFocos - 1) * 2;
      alumbra(a, (n + (n >> 7) + 1) * 0x00010001u | 0x80008000u, s[0], s[1]);
    }
  }
}
GP4_HOT void Gfx::strip(int core, int s, const uint16_t* other, int nother) {
  const int y0 = cut_[s], y1 = cut_[s + 1];
  uint16_t* const work = buf_.work + (core ? GP4_TILES * ROW : 0) - y0 * ROW;
  memset(hz_[core], 0, sizeof hz_[core]), memset(used_[core], 0, sizeof used_[core]), sumaDe_[core] = nullptr, focos_[core] = false;
  auto pass = [&](const Run& r, int want) {
    if (r.y0 < y1 && r.y1 > y0 && (r.flags & (CF_BLEND | CF_SHADOW)) == want) rasterRun(r, y0, r.y1 < y1 ? r.y1 : y1, work);
  };
  for (int i = 0; i < nlist_; ++i) {
    if (i == farRun_[0]) closeBlocks(core, y0, y1, work, 40);       // lo cercano ya esta: lo lejano solo se asoma por los huecos
    else if (i == farRun_[1]) closeBlocks(core, y0, y1, work, 130);
    const Run* const r = run_ + list_[i];
    if (r->y0 < y1 && r->y1 > y0 && !(r->flags & (CF_BLEND | CF_SHADOW))) rasterRun(*r, y0, y1, work);
  }
  for (int i = 0; i < nother; ++i) pass(run_[other[i]], CF_SHADOW);      // sombras pegadas al suelo
  for (int i = nother - 1; i >= 0; --i) pass(run_[other[i]], CF_BLEND);  // cristales, de lejos a cerca
  for (int i = 0; i < nother; ++i) pass(run_[other[i]], CF_LIGHT);       // charcos de luz y halos
  if (focos_[core]) enfoca(core, y0, work);
  if (ndot_) {
    skySprites(y0, y1, work);
    for (int i = 0; i < ndot_; ++i) {              // sol, luna y estrellas caen en el cielo, donde no hay nada marcado
      const Dot& d = dot_[i];
      const int ya = d.y - d.r < y0 ? y0 : d.y - d.r, yb = d.y + d.r >= y1 ? y1 - 1 : d.y + d.r, xa = d.x - d.r < 0 ? 0 : d.x - d.r, xb = d.x + d.r >= W_ ? W_ - 1 : d.x + d.r;
      for (int r = (ya - y0) >> (pairs_ ? 1 : 2); ya <= yb && xa <= xb && r <= (yb - y0) >> (pairs_ ? 1 : 2); ++r) used_[core][r] |= trozos(xa, xb + 1);
    }
  }
  resolve(y0, y1, work);
}

// Los bloques que muchas piezas pequenas han ido tapando entre todas: aqui se mira la profundidad de verdad, solo donde aun podria verse
// algo a mas de `dist` metros
GP4_HOT void Gfx::closeBlocks(int core, int y0, int y1, const uint16_t* work, float dist) {
  const uint32_t done = (uint32_t)(zScale_ / dist);     // mas cerca que esto: cerrado
  const int nb = (W_ + 15) >> 4;
  for (int r = 0; y0 + r * 8 < y1; ++r) {
    const int h = y1 - (y0 + r * 8) < 8 ? y1 - (y0 + r * 8) : 8;
    const uint16_t* const z0 = work + (y0 + r * 8) * ROW + P;
    uint16_t* hz = hz_[core] + r * BW;
    for (int b = 0; b < nb; ++b, ++hz) {
      if (*hz >= done) continue;
      const int w = W_ - b * 16 < 16 ? (W_ - b * 16) >> 1 : 8;
      const uint32_t* q = (const uint32_t*)(z0 + b * 16);
      uint32_t m = 65535;
      if (!q[0] || !*(const uint32_t*)(z0 + b * 16 + (h - 1) * ROW)) continue;   // cielo: abierto
      for (int y = 0; y < h && m > *hz; ++y, q += ROW / 2)
        for (const uint32_t *c = q, *const e = q + w; c != e; ++c) {
          const uint32_t v = *c, a = v & 0xFFFF, d = v >> 16;
          if (a < m) m = a;
          if (d < m) m = d;
        }
      if (m > *hz) *hz = (uint16_t)m;
    }
  }
}

// Remata la franja: cielo donde no hay geometria, niebla donde esta lejos. A la vez deja la profundidad a cero para la siguiente.
// Escribe a la resolucion elegida, sin ampliar: encima se dibuja la interfaz, y lo ultimo de todo es llevarlo a la pantalla (amplia(), o el chip).
// Va por bloques de 16x8. En uno vacio todo es cielo; en uno tapado entero por algo mas cerca de donde empieza la niebla, los colores ya son los
// definitivos. Entre los dos son casi toda la imagen, y ninguno necesita mirar la profundidad punto a punto.
namespace {
enum { B_SKY, B_COPY, B_MIX };
}  // namespace
template <bool VEIL>
GP4_INLINE void Gfx::output(int y0, int y1, uint16_t* work) {
  const uint32_t fogMax = (uint32_t)fogMaxZ_, clear = fogMax << 16;
  const int fs = fogShift_, w2 = W_ >> 1, next = W_, nb = (W_ + 15) >> 4;
  const uint8_t* const ft = fogTab_;
  const uint32_t* const fm = fogMul_;
  const uint32_t vk = 32 - (uint32_t)veil_, vc = spread(veilNow_) * (uint32_t)veil_;
  const uint32_t* const col = (const uint32_t*)skyCol_;
  const int core = work_(work, y0);
  struct { uint8_t to, kind; } part[BW + 1];
  int parts = 0;
  uint32_t antes = 0;
  const bool dos0 = pairs_, dos = !VEIL && pairs_;                // a 800x480 los bloques son de 2x2: la niebla tambien se mira una vez para los cuatro
  for (int y = y0; y < y1; ++y) {
    if (const uint32_t u = used_[core][(y - y0) >> (dos0 ? 1 : 2)]; !((y - y0) & 7) || (!(y & 1) && u != antes)) {   // que hay en cada bloque, juntando los seguidos
      const uint16_t* const hz = hz_[core] + ((y - y0) >> 3) * BW;
      antes = u, parts = 0;
      for (int b = 0; b < nb; ++b) {
        const uint8_t k = VEIL ? B_MIX : !(u >> (b >> 1) & 1) ? B_SKY : hz[b] >= fogMax ? B_COPY : B_MIX;
        if (!parts || part[parts - 1].kind != k) part[parts++].kind = k;
        part[parts - 1].to = (uint8_t)(b + 1);
      }
    }
    uint32_t *const c0 = (uint32_t*)(work + y * ROW), *c = c0;
    uint32_t* o = (uint32_t*)(buf_.color + y * W_);
    const SkyRow& sr = skyRow_[y];
    const uint8_t *la = (const uint8_t*)sr.lut[0], *lb = (const uint8_t*)sr.lut[1], *st = sr.tex;
    // Vecinos del mismo color y a la misma distancia hay muchos: la mezcla de antes vale
    uint32_t fp = ~0u, ff = 0, fr = 0;
    auto fog = [&](uint32_t p, uint32_t zi) -> uint32_t {
      const uint32_t f = ft[zi >> fs];
      if (p == fp && f == ff) return fr;
      HERE;
      return fp = p, ff = f, fr = packed((spread(p) * (32 - f) + fm[f]) >> 5);
    };
    for (int i = 0; i < parts; ++i) {
      const int to = part[i].to * 8;
      if (dos && part[i].kind == B_MIX) {
        uint32_t* const e = c0 + (to < w2 ? to : w2);
        if (y & 1) { o += e - c, c = e; continue; }        // salio con la de arriba
        const SkyRow& s2 = skyRow_[y + 1];
        for (; c != e; ++c, ++o) {
          uint32_t* const d = c + ROW / 2;
          const uint32_t za = c[P / 2], zb = d[P / 2], a = za & 0xFFFF, b = zb & 0xFFFF;
          uint32_t p = *c, q = *d;
          c[P / 2] = 0, d[P / 2] = 0;
          if (za >= clear && zb >= clear && a >= fogMax && b >= fogMax) { o[0] = p, o[next >> 1] = q; continue; }
          HERE;
          if (p == q && a && b && a == za >> 16 && b == zb >> 16 && (p & 0xFFFF) == p >> 16 && ft[a >> fs] == ft[b >> fs]) {
            p = fog(p & 0xFFFF, a), p |= p << 16;
            o[0] = p, o[next >> 1] = p;
            continue;
          }
          auto fila = [&](uint32_t p, uint32_t zz, const SkyRow& s) DENTRO -> uint32_t {
            const uint32_t a = zz & 0xFFFF, b = zz >> 16, k = col[c - c0] & 0xFFFF;
            uint32_t lo = p & 0xFFFF, hi = p >> 16;
            if (!a) lo = *(const uint16_t*)((const uint8_t*)s.lut[0] + s.tex[k]);
            else if (a < fogMax) lo = fog(lo, a);
            if (!b) hi = *(const uint16_t*)((const uint8_t*)s.lut[1] + s.tex[k]);
            else if (b < fogMax) hi = fog(hi, b);
            return lo | hi << 16;
          };
          o[0] = fila(p, za, sr), o[next >> 1] = fila(q, zb, s2);
        }
        continue;
      }
      uint32_t* const e = c0 + (to < w2 ? to : w2);
      if (!VEIL && part[i].kind == B_COPY) {
        do {
#pragma GCC unroll 4
          for (int k = 0; k < 4; ++k) o[k] = c[k], c[k + P / 2] = 0;
          c += 4, o += 4;
        } while (c != e);
        continue;
      }
      if (!VEIL && part[i].kind == B_SKY) {
        const uint32_t* cc = col + (c - c0);
        do {                                       // cada columna del cielo ocupa mas de un punto y son nubes: se mira una vez por pareja
          const uint32_t t = st[*(const uint16_t*)cc++];
          *o++ = *(const uint16_t*)(la + t) | (uint32_t)*(const uint16_t*)(lb + t) << 16;
        } while (++c != e);
        continue;
      }
      if (!VEIL) {                                 // de dos en dos: cielo, cerca, o a la misma distancia. Solo los contornos van punto a punto
        const uint32_t fogHi = fm[32] >> 5;        // la niebla, en los canales de kLo; los otros tres salen de repetirla
        const uint32_t fog2 = (packed(fogHi) * 0x10001u) >> 5 & kHi;
        for (; c != e; ++c) {
          const uint32_t zz = c[P / 2];
          if (!zz) {
            const uint32_t t = st[*(const uint16_t*)(col + (c - c0))];
            *o++ = *(const uint16_t*)(la + t) | (uint32_t)*(const uint16_t*)(lb + t) << 16;
            continue;
          }
          const uint32_t a = zz & 0xFFFF, b = zz >> 16, p = *c;
          c[P / 2] = 0;
          if (a >= fogMax && b >= fogMax) { *o++ = p; continue; }
          HERE;
          if (const uint32_t ia = a >> fs; ia == b >> fs && a) {
            const uint32_t f = ft[ia], k = 32 - f;
            *o++ = (((p & kLo) * k + fm[f]) >> 5 & kLo) | (((p >> 5 & kHi) * k + fog2 * f) & (kHi << 5));
            continue;
          }
          uint32_t lo = p & 0xFFFF, hi = p >> 16;
          if (!a) lo = *(const uint16_t*)(la + st[col[c - c0] & 0xFFFF]); else if (a < fogMax) lo = fog(lo, a);
          if (!b) hi = *(const uint16_t*)(lb + st[col[c - c0] >> 16]); else if (b < fogMax) hi = fog(hi, b);
          *o++ = lo | hi << 16;
        }
        continue;
      }
      for (; c != e; ++c) {
        const uint32_t zz = c[P / 2], a = zz & 0xFFFF;
        uint32_t p = *c;
        c[P / 2] = 0;
        if (zz < clear || a < fogMax) {
          const uint32_t b = zz >> 16;
          uint32_t lo = p & 0xFFFF, hi = p >> 16;
          if (a && a == b && lo == hi) {   // dentro de un bloque de 2x2 los dos puntos son iguales: una sola cuenta
            lo = fog(lo, a), p = lo | lo << 16;
            if (VEIL) p = packed((spread(lo) * vk + vc) >> 5) * 0x10001u;
            *o++ = p;
            continue;
          }
          if (!a)
            lo = *(const uint16_t*)(la + st[col[c - c0] & 0xFFFF]);
          else if (a < fogMax)
            lo = fog(lo, a);
          if (!b)
            hi = *(const uint16_t*)(lb + st[col[c - c0] >> 16]);
          else if (b < fogMax)
            hi = fog(hi, b);
          p = lo | hi << 16;
        }
        if (VEIL) p = packed((spread(p & 0xFFFF) * vk + vc) >> 5) | (uint32_t)packed((spread(p >> 16) * vk + vc) >> 5) << 16;
        *o++ = p;
      }
    }
  }
}
// ---- Ampliar ----
// Lo ultimo de cada imagen, con la interfaz ya puesta: de P puntos salen Q, a lo ancho y a lo alto por igual. Un punto de la pantalla que cae entero
// dentro de uno de la imagen lleva su color tal cual; el que cae entre dos los mezcla segun la parte de cada uno, en cuartos. Es lo minimo para que
// todos los puntos midan lo mismo: repetirlos sin mas haria unos mas anchos que otros y las lineas temblarian; un filtro de los de siempre lo
// emborrona todo. Dos puntos por palabra, y la mezcla no lleva ni una multiplicacion.
// Se hace en el mismo sitio: la imagen pequena esta al final del bloque de 800x480 y la grande la va pisando desde el principio. Por olas: en cada
// una entran los trozos cuyo destino ya no pisa nada sin leer, y esos los hacen los dos nucleos en cualquier orden.
namespace {
GP4_INLINE uint32_t mid2(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xF7DEF7DEu) >> 1); }   // la mitad de cada uno
struct Take { uint8_t a, k; };                   // de los puntos a y a + 1: k 0, solo a; 1, tres cuartos de a; 2, mitad y mitad; 3, un cuarto de a
constexpr Take T25[5] = {{0, 0}, {0, 0}, {0, 2}, {1, 0}, {1, 0}},
               T920[20] = {{0, 0}, {0, 0}, {0, 3}, {1, 0}, {1, 2}, {2, 0}, {2, 1}, {3, 0}, {3, 0}, {4, 0}, {4, 0}, {5, 0}, {5, 0}, {5, 3}, {6, 0}, {6, 2}, {7, 0}, {7, 1}, {8, 0}, {8, 0}},
               T35[5] = {{0, 0}, {0, 1}, {1, 0}, {1, 3}, {2, 0}}, T34[4] = {{0, 0}, {0, 3}, {1, 1}, {2, 0}}, T45[5] = {{0, 0}, {0, 3}, {1, 2}, {2, 1}, {3, 0}};
GP4_INLINE uint32_t blend(uint32_t a, uint32_t b, int k) {
  if (k == 0 || a == b) return a;                // de cada diez vecinos, siete son iguales
  HERE;
  const uint32_t m = mid2(a, b);
  return k == 2 ? m : mid2(k == 1 ? a : b, m);
}
// Una fila, en su sitio: de derecha a izquierda, porque lo que sale ocupa mas que lo que entra
template <int P1, int Q1, const Take* T>
GP4_INLINE void widen(uint16_t* row, int w) {
  const uint16_t* s = row + w;
  uint16_t* d = row + w / P1 * Q1;
  do {
    s -= P1, d -= Q1;
    uint32_t v[P1];
#pragma GCC unroll 20
    for (int i = 0; i < P1; ++i) v[i] = s[i];
#pragma GCC unroll 20
    for (int i = Q1 - 1; i >= 0; --i) d[i] = (uint16_t)blend(v[T[i].a], v[T[i].k ? T[i].a + 1 : T[i].a], T[i].k);
  } while (s != row);
}
template <int K>
GP4_INLINE void mixRow(uint32_t* o, const uint32_t* a, const uint32_t* b) {
  uint32_t* const e = o + Gfx::kOutW / 2;
  do {
#pragma GCC unroll 4
    for (int i = 0; i < 4; ++i) { const uint32_t p = a[i]; o[i] = K ? blend(p, b[i], K) : p; }
    o += 4, a += 4, b += 4;
  } while (o != e);
}
// Un trozo: P1 filas entran en la memoria interna, se ensanchan alli y salen Q1
template <int P1, int Q1, const Take* T>
void grow(const uint16_t* in, uint16_t* out, int w, uint16_t* work) {
  for (int y = 0; y < P1; ++y) memcpy(work + y * ROW, in + y * w, (size_t)w * 2), widen<P1, Q1, T>(work + y * ROW, w);
  uint32_t* o = (uint32_t*)out;
  for (int i = 0; i < Q1; ++i, o += Gfx::kOutW / 2) {
    const uint32_t *const a = (const uint32_t*)(work + T[i].a * ROW), *const b = a + ROW / 2;
    switch (T[i].k) {
      case 0: mixRow<0>(o, a, a); break;
      case 1: mixRow<1>(o, a, b); break;
      case 2: mixRow<2>(o, a, b); break;
      default: mixRow<3>(o, a, b); break;
    }
  }
}
void twice(const uint16_t* in, uint16_t* out, int w, uint16_t* work) {   // 400x240: cada punto, un cuadrado de 2x2
  const uint32_t *s = (const uint32_t*)in, *const e = s + w / 2;
  uint32_t* d = (uint32_t*)work;
  do {
    const uint32_t p = *s++, l = p << 16, h = p >> 16;
    d[0] = l | (l >> 16), d[1] = h | (h << 16), d += 2;
  } while (s != e);
  mixRow<0>((uint32_t*)out, (const uint32_t*)work, (const uint32_t*)work), mixRow<0>((uint32_t*)out + Gfx::kOutW / 2, (const uint32_t*)work, (const uint32_t*)work);
}
}  // namespace
bool Gfx::ola(uint16_t* pantalla) {
  if (pantalla) grande_ = pantalla, hecho_ = 0; else hecho_ = tope_;
  const int n = H_ / scale_->from;
  if (hecho_ >= n) return false;
  const int sale = scale_->to * kOutW, entra = scale_->from * W_;   // puntos de cada trozo
  tope_ = (kOutW * kOutH - W_ * H_ + hecho_ * entra) / sale;
  tope_ = tope_ <= hecho_ ? hecho_ + 1 : tope_ > n ? n : tope_;
  return trozo_.store(hecho_, std::memory_order_release), true;
}
void Gfx::amplia(int core) {
  const uint16_t* const in = grande_ + kOutW * kOutH - W_ * H_;
  uint16_t* const work = buf_.work + (core ? GP4_TILES * ROW : 0);   // solo la mitad del color: la profundidad se queda a cero para la siguiente
  for (int g; (g = trozo_.fetch_add(1, std::memory_order_relaxed)) < tope_;) {
    const uint16_t* const a = in + g * scale_->from * W_;
    uint16_t* const o = grande_ + g * scale_->to * kOutW;
    switch (scale_->from * 100 + scale_->to) {
      case 102: twice(a, o, W_, work); break;
      case 205: grow<2, 5, T25>(a, o, W_, work); break;
      case 920: grow<9, 20, T920>(a, o, W_, work); break;
      case 305: grow<3, 5, T35>(a, o, W_, work); break;
      case 304: grow<3, 4, T34>(a, o, W_, work); break;
      default: grow<4, 5, T45>(a, o, W_, work); break;
    }
  }
}
// Con un velo por encima (menus y fundidos) va desde la memoria grande: la interna es para lo que se usa jugando
void Gfx::resolveVeil(int y0, int y1, uint16_t* work) { output<true>(y0, y1, work); }
GP4_HOT void Gfx::resolve(int y0, int y1, uint16_t* work) {
  if (veil_) return resolveVeil(y0, y1, work);
  output<false>(y0, y1, work);
}
}  // namespace gp4
