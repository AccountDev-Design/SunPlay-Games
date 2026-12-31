#include "game/ui/mapa.h"
#include <algorithm>
#include <cstring>
#include "gp4/frio.h"
#include "src/mundo.h"
namespace gp4 {
namespace {
constexpr uint16_t C(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
constexpr uint32_t abre(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07E0F81F; }
constexpr uint16_t cierra(uint32_t c) { c &= 0x07E0F81F; return (uint16_t)(c | c >> 16); }
inline uint16_t mezcla(uint16_t f, uint32_t c, int a) { const uint32_t b = abre(f); return cierra(b + (((c - b) * (uint32_t)a) >> 5)); }
constexpr uint16_t kCasa = C(70, 68, 76), kCiudad = C(88, 86, 94), kBorde = C(46, 46, 54);
struct Via { uint16_t c; float min, desde; };    // color, puntos que ocupa como poco, y a partir de que acercamiento (metros por punto) se ve
constexpr Via kVia[3] = {{C(206, 204, 212), .9f, 11.f}, {C(238, 226, 190), 1.3f, 34.f}, {C(252, 206, 96), 1.8f, 1e9f}};
}  // namespace
uint16_t Mapa::colorClase(int k) {
  static const uint16_t c[CL_COUNT] = {C(224, 88, 80), C(240, 168, 60), C(92, 176, 104), C(80, 190, 130), C(80, 128, 220), C(236, 74, 84), C(120, 168, 240), C(206, 176, 236), C(150, 110, 200), C(232, 104, 70), C(160, 164, 176), C(236, 120, 176), C(90, 210, 220), C(84, 150, 240), C(130, 160, 200), C(250, 90, 90), C(200, 200, 200), C(60, 200, 130)};
  return c[k < CL_COUNT ? k : CL_SERVICIO];
}
const char* Mapa::nombreClase(int k) {
  static const char* const n[CL_COUNT] = {"Tienda", "Comida", "Mercado", "Farmacia", "Banco", "Salud", "Colegio", "Templo", "Hostal", "Grifo", "Taller", "Belleza", "Ocio", "Institución", "Servicios", "Centro comercial", "Calle", "Línea 1"};
  return n[k < CL_COUNT ? k : CL_SERVICIO];
}
void Lienzo::punto(int x, int y, uint16_t c, int a) const {
  if (x < x0 || y < y0 || x >= x1 || y >= y1) return;
  uint16_t& q = h.px[y * h.w + x];
  q = a >= 32 ? c : mezcla(q, abre(c), a);
}
static inline int piso(float v) { const int i = (int)v; return i - ((float)i > v); }   // floorf() no es una instruccion en el P4
void Lienzo::trazo(float ax, float ay, float bx, float by, float w, uint16_t c, int al) const {
  const float r = w * .5f + 1;
  if (std::max(ax, bx) < (float)x0 - r || std::min(ax, bx) > (float)x1 + r || std::max(ay, by) < (float)y0 - r || std::min(ay, by) > (float)y1 + r) return;
  const bool alto = fabsf(by - ay) > fabsf(bx - ax);         // se recorre por el eje en que mas avanza
  if (alto) std::swap(ax, ay), std::swap(bx, by);
  if (ax > bx) std::swap(ax, bx), std::swap(ay, by);
  const float dx = bx - ax, m = dx > 1e-3f ? (by - ay) / dx : 0, k = sqrtf(1 + m * m);
  float e = w * .5f * k;                                     // medio grosor medido en el otro eje
  int fuerza = al;
  if (w < 1) fuerza = (int)((float)al * w + .5f), e = .5f * k;   // mas fina que un punto: del ancho de uno, y mas tenue
  const int u0 = alto ? y0 : x0, u1 = alto ? y1 : x1, v0 = alto ? x0 : y0, v1 = alto ? x1 : y1;
  const float cabo = w > 2 ? w * .22f : 0;                   // las puntas se alargan un poco: en los codos no queda muesca
  const float a0 = ax - cabo, a1 = bx + cabo;
  const int i0 = std::max(u0, piso(a0)), i1 = std::min(u1 - 1, piso(a1));
  const uint32_t col = abre(c);
  const int paso = alto ? h.w : 1, otro = alto ? 1 : h.w;
  for (int i = i0; i <= i1; ++i) {
    const float px = (float)i + .5f, y = ay + (clampf(px, ax, bx) - ax) * m, lado = std::min(1.f, std::min((float)(i + 1) - a0, a1 - (float)i));   // lo que cubre de esta columna
    if (lado <= 0) continue;
    const float lo = y - e, hi = y + e;
    const int j0 = std::max(v0, piso(lo)), j1 = std::min(v1 - 1, piso(hi));
    const int F = lado < 1 ? (int)((float)fuerza * lado) : fuerza;
    uint16_t* q = h.px + i * paso + j0 * otro;
    for (int j = j0; j <= j1; ++j, q += otro) {
      const float t = std::min((float)(j + 1), hi) - std::max((float)j, lo);
      const int a = t >= 1 ? F : (int)((float)F * t + .5f);
      if (a >= 32) *q = c; else if (a > 0) *q = mezcla(*q, col, a);
    }
  }
}
void Lienzo::disco(float x, float y, float r, uint16_t c, int a) const {
  for (int j = (int)floorf(y - r - 1); j <= (int)(y + r + 1); ++j)
    for (int i = (int)floorf(x - r - 1); i <= (int)(x + r + 1); ++i) {
      const float dx = (float)i + .5f - x, dy = (float)j + .5f - y, t = r + .5f - sqrtf(dx * dx + dy * dy);
      if (t > 0) punto(i, j, c, t >= 1 ? a : (int)((float)a * t));
    }
}
void Lienzo::poligono(const float* p, int n, uint16_t c, int a) const {
  float lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < n; ++i) lo = std::min(lo, p[2 * i + 1]), hi = std::max(hi, p[2 * i + 1]);
  const int j0 = std::max(y0, (int)ceilf(lo - .5f)), j1 = std::min(y1 - 1, (int)floorf(hi - .5f));
  const uint32_t col = abre(c);
  float x[32];
  for (int j = j0; j <= j1; ++j) {
    const float y = (float)j + .5f;
    int k = 0;
    for (int i = 0, q = n - 1; i < n && k < 32; q = i++) {
      const float ya = p[2 * q + 1], yb = p[2 * i + 1];
      if ((ya <= y) != (yb <= y)) x[k++] = p[2 * q] + (p[2 * i] - p[2 * q]) * (y - ya) / (yb - ya);
    }
    std::sort(x, x + k);
    for (int s = 0; s + 1 < k; s += 2) {
      const int i0 = std::max(x0, (int)ceilf(x[s] - .5f)), i1 = std::min(x1 - 1, (int)floorf(x[s + 1] - .5f));
      uint16_t* q = h.px + j * h.w + i0;
      for (int i = i0; i <= i1; ++i, ++q) *q = a >= 32 ? c : mezcla(*q, col, a);
    }
  }
}
// ---- Fondo --------------------------------------------------------------------------------------------------------------------------------------------
void Mapa::fondo(const Lienzo& l, const WorldData& w, const Vista& v) {
  // Relieve: el plano de 24 m por punto, suavizado entre sus puntos. Es una mancha de color, sin una sola linea: no puede salir a cuadros. De dos en dos puntos
  uint32_t pal[16];
  for (int i = 0; i < 16; ++i) pal[i] = abre(WorldData::kMapColor[i]);
  pal[4] = abre(kCiudad);
  const float s = v.mpp / kMapScale;
  const int32_t d = (int32_t)(s * 2 * 65536);
  for (int j = l.y0; j < l.y1; j += 2) {
    const int32_t mz = (int32_t)((v.z + ((float)j + 1 - v.cy) * v.mpp) / kMapScale * 65536) - 32768;
    int32_t mx = (int32_t)((v.x + ((float)l.x0 + 1 - v.cx) * v.mpp) / kMapScale * 65536) - 32768;
    const int y = mz >> 16, fz = mz >> 11 & 31;
    for (int i = l.x0; i < l.x1; i += 2, mx += d) {
      const int x = mx >> 16, fx = mx >> 11 & 31;
      const uint32_t a = pal[w.mapIndex(x, y)], b = pal[w.mapIndex(x + 1, y)], e = pal[w.mapIndex(x, y + 1)], f = pal[w.mapIndex(x + 1, y + 1)];
      uint32_t c = a;
      if (a != b || a != e || a != f) {
        const uint32_t p = (a + (((b - a) * (uint32_t)fx) >> 5)) & 0x07E0F81F, q = (e + (((f - e) * (uint32_t)fx) >> 5)) & 0x07E0F81F;
        c = p + (((q - p) * (uint32_t)fz) >> 5);
      }
      const uint16_t k = cierra(c);
      uint16_t* o = l.h.px + j * l.h.w + i;
      const bool der = i + 1 < l.x1;
      o[0] = k;
      if (der) o[1] = k;
      if (j + 1 < l.y1) { o[l.h.w] = k; if (der) o[l.h.w + 1] = k; }
    }
  }
  // Contornos. 0 distrito, 1 parque, 2 loza, 3 plaza, 4 colegio, 5 rio, 6 patio
  static const uint16_t K[7] = {C(236, 96, 84), C(92, 152, 84), C(84, 150, 128), C(150, 142, 130), C(126, 132, 166), C(70, 122, 160), C(116, 124, 116)};
  static float p[2 * 1200] GP4_FRIO;
  for (int i = 0; i < w.npoli; ++i) {
    const WPoli& q = w.poli[i];
    const WPunto* t = w.punto + q.primero;
    if (q.clase == 0) {                          // el limite, solo la linea
      for (int k = 0, o = q.n - 1; k < q.n; o = k++) l.trazo(v.X((float)t[o].x * .5f), v.Y((float)t[o].z * .5f), v.X((float)t[k].x * .5f), v.Y((float)t[k].z * .5f), 1.4f, K[0], 26);
      continue;
    }
    if (q.clase >= 2 && q.clase <= 4 && v.mpp > 9) continue;   // de lejos no se distinguen
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    const int n = std::min<int>(q.n, 1200);
    for (int k = 0; k < n; ++k) { const float x = v.X((float)t[k].x * .5f), y = v.Y((float)t[k].z * .5f); p[2 * k] = x, p[2 * k + 1] = y, x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y); }
    if (x1 < (float)l.x0 || y1 < (float)l.y0 || x0 > (float)l.x1 || y0 > (float)l.y1 || x1 - x0 + y1 - y0 < 3) continue;
    l.poligono(p, n, K[q.clase]);
    if (x1 - x0 + y1 - y0 > 9) for (int k = 0, o = n - 1; k < n; o = k++) l.trazo(p[2 * o], p[2 * o + 1], p[2 * k], p[2 * k + 1], 1, K[q.clase]);
  }
}
void Mapa::calles(const Lienzo& l, const WorldData& w, const Vista& v) {
  const float hw = std::max(v.cx - (float)l.x0, (float)l.x1 - v.cx) * v.mpp + 240, hh = std::max(v.cy - (float)l.y0, (float)l.y1 - v.cy) * v.mpp + 240;
  // Casas de las paginas cargadas: planta de verdad, una a una
  if (v.mpp < 2.2f)
    for (int k = 0; k < vi::kPages; ++k) {
      const vi::Page& P = vi::mundo->slot(k);
      if (P.sector < 0 || fabsf(P.X + 234 - v.x) > hw + 234 || fabsf(P.Z + 234 - v.z) > hh + 234) continue;
      for (int i = 0; i < P.ncasa; ++i) {
        const PCasa& q = P.casa[i];
        const float x = v.X(P.X + (float)q.x * (1 / 64.f)), y = v.Y(P.Z + (float)q.z * (1 / 64.f));
        if (x < (float)l.x0 - 40 || y < (float)l.y0 - 40 || x > (float)l.x1 + 40 || y > (float)l.y1 + 40) continue;
        const vi::Building b = vi::mundo->casa(vi::Mundo::casaId(k, i));
        if (b.style == vi::Style::Estacion) continue;
        const float u = b.w_ * .5f / v.mpp, t = b.d_ * .5f / v.mpp;
        if (b.style == vi::Style::Muro) { l.trazo(x - u * b.c, y + u * b.s, x + u * b.c, y - u * b.s, .8f, C(150, 144, 138)); continue; }
        const float p[8] = {x + u * b.c + t * b.s, y - u * b.s + t * b.c, x - u * b.c + t * b.s, y + u * b.s + t * b.c, x - u * b.c - t * b.s, y + u * b.s - t * b.c, x + u * b.c - t * b.s, y - u * b.s - t * b.c};
        const uint16_t c = b.style == vi::Style::Colegio ? C(104, 116, 160) : b.style == vi::Style::Templo || b.style == vi::Style::Church ? C(140, 118, 168) : b.style == vi::Style::Hospital ? C(170, 92, 98) : b.style == vi::Style::Mercado || b.style == vi::Style::Mall ? C(150, 116, 84) : kCasa;
        l.poligono(p, 4, c);
        if (v.mpp < 1.1f) for (int e = 0, o = 3; e < 4; o = e++) l.trazo(p[2 * o], p[2 * o + 1], p[2 * e], p[2 * e + 1], .8f, C(112, 108, 116), 24);
      }
    }
  // Calles: primero todos los bordes, despues los rellenos, y de menor a mayor. Asi los cruces salen abiertos, como en un plano
  auto clase = [](const WGEdge& E) { return E.flags & 2 ? 2 : E.flags & 4 ? 1 : 0; };
  const bool borde = v.mpp < 5;
  for (int pasada = borde ? 0 : 1; pasada < 2; ++pasada)
    for (int c = 0; c < 3; ++c) {
      if (v.mpp > kVia[c].desde) continue;
      const WCurva *k = w.curva, *const fin = w.curva + w.ncurva;
      for (int e = 0; e < w.ngedge; ++e) {
        const WGEdge& E = w.gedge[e];
        const WCurva* q = nullptr;
        while (k < fin && k->tramo < e) ++k;
        if (k < fin && k->tramo == e) q = k;
        if (clase(E) != c) continue;
        const WGNode &a = w.gnode[E.a], &b = w.gnode[E.b];
        if (fabsf(((float)a.x + (float)b.x) * .25f - v.x) > hw || fabsf(((float)a.z + (float)b.z) * .25f - v.z) > hh) continue;
        const float ancho = std::max(kVia[c].min, (float)(E.flags >> 3) / v.mpp);   // en medios metros de media calzada: su ancho en metros
        tramo(w, e, v.mpp < 14 ? q : nullptr, [&](float ax, float az, float bx, float bz) { l.trazo(v.X(ax), v.Y(az), v.X(bx), v.Y(bz), pasada ? ancho : ancho + 1.8f, pasada ? kVia[c].c : kBorde); });
      }
    }
  // Linea 1: la via, el ramal y el patio
  const uint16_t verde = C(60, 200, 130), blanco = C(250, 252, 250);
  const float g = clampf(9.f / v.mpp, 2.2f, 14);
  for (int pasada = 0; pasada < 2; ++pasada) {
    for (int i = 0; i + 1 < w.nvia; ++i) if (w.via[i + 1].s > w.via[i].s && v.mpp < 12) l.trazo(v.X(w.via[i].x), v.Y(w.via[i].z), v.X(w.via[i + 1].x), v.Y(w.via[i + 1].z), std::max(1.f, 3.2f / v.mpp) + (pasada ? 0 : 1.4f), pasada ? verde : blanco);
    for (int i = 0; i + 1 < w.nrail; ++i) l.trazo(v.X(w.rail[i].x), v.Y(w.rail[i].z), v.X(w.rail[i + 1].x), v.Y(w.rail[i + 1].z), g + (pasada ? 0 : 1.8f), pasada ? verde : blanco);
  }
  if (v.mpp < 3) for (int i = 0; i + 1 < w.nrail; ++i) for (float o : {-2.05f, 2.05f}) {   // las dos vias, por dentro
    const WRail &a = w.rail[i], &b = w.rail[i + 1];
    const float L = std::max(.1f, sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z))), nx = (b.z - a.z) / L * o, nz = -(b.x - a.x) / L * o;
    l.trazo(v.X(a.x + nx), v.Y(a.z + nz), v.X(b.x + nx), v.Y(b.z + nz), .9f, C(24, 84, 56));
  }
  for (int i = 0; i < w.nstation; ++i) {         // cada estacion, con su largo
    const WStation& q = w.station[i];
    const float x = v.X(q.x), y = v.Y(q.z);
    if (v.mpp > 6) { l.disco(x, y, 3.6f, C(20, 40, 32)), l.disco(x, y, 2.7f, blanco), l.disco(x, y, 1.5f, verde); continue; }
    int k = 0;
    while (k + 2 < w.nrail && w.rail[k + 1].s < q.s) ++k;
    const float L = std::max(.1f, sqrtf((w.rail[k + 1].x - w.rail[k].x) * (w.rail[k + 1].x - w.rail[k].x) + (w.rail[k + 1].z - w.rail[k].z) * (w.rail[k + 1].z - w.rail[k].z)));
    const float ux = (w.rail[k + 1].x - w.rail[k].x) / L * q.largo * .5f / v.mpp, uy = (w.rail[k + 1].z - w.rail[k].z) / L * q.largo * .5f / v.mpp, W = std::max(5.f, (q.izq1 - q.der1) / v.mpp);
    l.trazo(x - ux, y - uy, x + ux, y + uy, W + 2, C(20, 40, 32)), l.trazo(x - ux, y - uy, x + ux, y + uy, W, blanco), l.trazo(x - ux, y - uy, x + ux, y + uy, W * .4f, verde);
  }
}
}  // namespace gp4
