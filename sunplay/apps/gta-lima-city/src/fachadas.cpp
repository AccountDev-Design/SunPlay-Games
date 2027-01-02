// Mallas del distrito. La mesa de trabajo, las caras con rotulos y toldos y los edificios grandes vienen de GTA VI TSE (src/fachadas.cpp); las viviendas, el
// viaducto, la estacion, las masas lejanas y el suelo por paginas son de aqui.
#include "metro.h"
#include "gp4/cuadra.h"
#include <algorithm>
#include "game/platform.h"
namespace vi {
// ---- Mesa de trabajo ------------------------------------------------------------------------------------------
bool Mesher::create() { return (q_ = (Q*)bigAlloc(sizeof(Q) * kMax)) && (order_ = (uint16_t*)bigAlloc(2 * kMax)); }
uint8_t Mesher::light(V3 p) const {
  const float h = p.y - street, k = h > 40 ? 1.f : h < 0 ? .72f : .72f + .28f * (1 - 1 / (1 + h * .22f));   // al pie de la fachada llega menos cielo
  return (uint8_t)clampf(248 * k * shade, 0, 255);
}
void Mesher::quad(Mt m, V3 a, V3 b, V3 c, V3 d, V2 ta, V2 tb, V2 tc, V2 td) {
  const V2 t[4] = {ta, tb, tc, td};
  const uint8_t l[4] = {light(a), light(b), light(c), light(d)};
  quad(m, a, b, c, d, t, l);
}
void Mesher::quad(Mt m, V3 a, V3 b, V3 c, V3 d, const V2 t[4], const uint8_t ao[4]) {
  if (n_ == kMax) return (void)++dropped;
  Q& q = q_[n_++];
  if (c_ != 1 || s_ != 0 || o_.x != 0 || o_.y != 0 || o_.z != 0) {   // de los ejes del edificio a los de la malla
    auto to = [&](V3 p) { return V3{o_.x + p.x * c_ + p.z * s_, o_.y + p.y, o_.z - p.x * s_ + p.z * c_}; };
    a = to(a), b = to(b), c = to(c), d = to(d);
  }
  q.p[0] = a, q.p[1] = b, q.p[2] = c, q.p[3] = d, q.mt = (uint8_t)m, q.cola = cola;
  const float u0 = floorf((minF2(minF2(t[0].u, t[1].u), minF2(t[2].u, t[3].u)) + maxF2(maxF2(t[0].u, t[1].u), maxF2(t[2].u, t[3].u))) / 2), v0 = floorf((minF2(minF2(t[0].v, t[1].v), minF2(t[2].v, t[3].v)) + maxF2(maxF2(t[0].v, t[1].v), maxF2(t[2].v, t[3].v))) / 2);
  for (int i = 0; i < 4; ++i) q.uv[i][0] = (int16_t)clampf((t[i].u - u0) * kUvOne, -32000, 32000), q.uv[i][1] = (int16_t)clampf((t[i].v - v0) * kUvOne, -32000, 32000), q.ao[i] = ao[i];
  const V3 n = cross(b - a, c - a);
  const float x = fabsf(n.x), y = fabsf(n.y), z = fabsf(n.z);
  q.face = (uint8_t)(x >= y && x >= z ? (n.x > 0 ? 0 : 1) : y >= z ? (n.y > 0 ? 2 : 3) : (n.z > 0 ? 4 : 5));
}
void Mesher::box(Mt m, V3 a, V3 b, float r, unsigned skip) {
  const float X = r > 0 ? (b.x - a.x) / r : 1, Y = r > 0 ? (b.y - a.y) / r : 1, Z = r > 0 ? (b.z - a.z) / r : 1;
  auto q = [&](V3 p, V3 s, V3 t, V3 u, float w, float h) { quad(m, p, s, t, u, {0, h}, {w, h}, {w, 0}, {0, 0}); };
  if (!(skip & 1)) q({b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, Z, Y);
  if (!(skip & 2)) q({a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, Z, Y);
  if (!(skip & 4)) q({a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, X, Z);
  if (!(skip & 8)) q({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, X, Z);
  if (!(skip & 16)) q({a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, X, Y);
  if (!(skip & 32)) q({b.x, a.y, a.z}, {a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, X, Y);
}
uint32_t Mesher::finish(uint8_t* out, uint32_t room, Mesh& mesh) {
  mesh = Mesh{};
  if (!n_) return 0;
  int per[MT_COUNT] = {};
  for (int i = 0; i < n_; ++i) ++per[q_[i].mt], order_[i] = (uint16_t)i;
  // Rotulos y luces, delante: a igual profundidad gana lo primero que se dibuja. Los materiales con muchas caras se
  // separan por orientacion: lo que da la espalda se descarta de golpe
  // Los tableros de la autopista, antes que las rampas y que el terreno que tapan: asi no se pinta dos veces
  auto key = [&](uint16_t i) { const Q& q = q_[i]; return (uint32_t)q.cola << 28 | (uint32_t)(q.mt < MT_SHOP) << 27 | (uint32_t)(q.mt + 2) << 19 | (uint32_t)(per[q.mt] >= (junto ? 28 : 14) ? q.face : 7) << 16 | i; };
  // Dentro de cada material, por casillas de 20 m en zigzag: los grupos salen compactos y lo que queda fuera de la vista se descarta entero. Sin esto, las
  // piezas de una estacion iban mezcladas de punta a punta y habia que transformarlas todas
  auto zona = [&](uint16_t i) { const V3& p = q_[i].p[0]; const int z = (int)clampf((p.z + 160) * .05f, 0, 15), x = (int)clampf((p.x + 160) * .05f, 0, 15); return z << 4 | (z & 1 ? 15 - x : x); };
  std::sort(order_, order_ + n_, [&](uint16_t a, uint16_t b) {
    const uint32_t u = key(a), v = key(b);
    if (u >> 16 != v >> 16) return u < v;
    const int m = zona(a), n = zona(b);
    return m != n ? m < n : a < b;
  });
  V3 lo = q_[0].p[0], hi = lo;
  for (int i = 0; i < n_; ++i)
    for (const V3& p : q_[i].p) lo = {minF2(lo.x, p.x), minF2(lo.y, p.y), minF2(lo.z, p.z)}, hi = {maxF2(hi.x, p.x), maxF2(hi.y, p.y), maxF2(hi.z, p.z)};
  const float ext = maxF2(maxF2(maxF2(fabsf(lo.x), fabsf(hi.x)), maxF2(fabsf(lo.y), fabsf(hi.y))), maxF2(fabsf(lo.z), fabsf(hi.z)));
  const float sc = ext * 1.001f / 32767, inv = 1 / sc;
  auto group = [&](int i) { return key(order_[i]) >> 16; };
  // Donde acaba el grupo que empieza en i: hasta 48 piezas, y con seis ya no se estira mas de 24 m
  auto fin = [&](int i) {
    const V3& p = q_[order_[i]].p[0];
    int e = i + 1;
    for (; e < n_ && group(e) == group(i) && e - i < (junto ? 63 : 48); ++e) if (const V3& q = q_[order_[e]].p[0]; !junto && e - i >= 6 && (fabsf(q.x - p.x) > 24 || fabsf(q.z - p.z) > 24)) break;
    return e;
  };
  int ncl = 0;
  for (int i = 0; i < n_; i = fin(i)) ++ncl;
  const uint32_t need = (uint32_t)(n_ * 4 * (int)sizeof(PVtx) + ncl * (int)sizeof(Cluster) + n_ * 6 + 16);
  if (need > room) return 0;
  PVtx* v = (PVtx*)out;
  Cluster* cl = (Cluster*)(out + (size_t)n_ * 4 * sizeof(PVtx));
  uint8_t* ix = (uint8_t*)(cl + ncl);
  mesh.v = v, mesh.cl = cl, mesh.idx = ix, mesh.scale = sc;
  uint32_t nv = 0, ni = 0;
  int k = 0;
  for (int i = 0; i < n_; ++k) {
    const int e = fin(i);
    Cluster& c = cl[k];
    const MatRef& m = mat_[q_[order_[i]].mt];
    c = Cluster{};
    c.tex = m.tex, c.pal = m.pal, c.flags = m.flags, c.alpha = m.alpha, c.flags2 = m.flags2, c.vofs = nv, c.iofs = ni;
    // Los cimientos bajan cinco metros bajo la acera, por si hay cuesta. De cerca tapaban media pantalla y luego el suelo se pintaba encima
    if (q_[order_[i]].mt == MT_BASE || q_[order_[i]].cola) c.flags2 |= CF2_LAST;
    V3 a = q_[order_[i]].p[0], b = a, axis{0, 0, 0};
    const uint32_t base = nv;
    for (int j = i; j < e; ++j) {
      const Q& q = q_[order_[j]];
      const V3 n = norm(cross(q.p[1] - q.p[0], q.p[2] - q.p[0]));
      axis = axis + n;
      const int8_t N[3] = {(int8_t)(n.x * 127), (int8_t)(n.y * 127), (int8_t)(n.z * 127)};
      for (int t = 0; t < 4; ++t) {
        const V3& p = q.p[t];
        a = {minF2(a.x, p.x), minF2(a.y, p.y), minF2(a.z, p.z)}, b = {maxF2(b.x, p.x), maxF2(b.y, p.y), maxF2(b.z, p.z)};
        v[nv++] = {(int16_t)lroundf(p.x * inv), (int16_t)lroundf(p.y * inv), (int16_t)lroundf(p.z * inv), N[0], N[1], N[2], q.ao[t], q.uv[t][0], q.uv[t][1], 0, 255};
      }
      const auto o = (uint8_t)(nv - base - 4);
      const bool three = q.p[2].x == q.p[3].x && q.p[2].y == q.p[3].y && q.p[2].z == q.p[3].z;
      ix[ni++] = o, ix[ni++] = (uint8_t)(o + 1), ix[ni++] = (uint8_t)(o + 2);
      if (!three) ix[ni++] = o, ix[ni++] = (uint8_t)(o + 2), ix[ni++] = (uint8_t)(o + 3);
    }
    const V3 mid = (a + b) * .5f;
    c.cx = mid.x, c.cy = mid.y, c.cz = mid.z, c.r = len(b - mid) + sc * 2;
    axis = norm(axis);
    float mn = 1;
    for (int j = i; j < e; ++j) { const Q& q = q_[order_[j]]; mn = minF2(mn, dot(axis, norm(cross(q.p[1] - q.p[0], q.p[2] - q.p[0])))); }
    c.coneSin = 255;
    if (!(m.flags & CF_TWOSIDED) && mn > .15f) c.ax = (int8_t)(axis.x * 127), c.ay = (int8_t)(axis.y * 127), c.az = (int8_t)(axis.z * 127), c.coneSin = (uint8_t)minF2(254, sqrtf(1 - mn * mn) * 254 + 6);
    if (c.coneSin != 255 && c.r > 0) {             // el grosor a lo largo del eje, para descartarlo de espaldas aunque sea muy largo (Gfx::processObject)
      float fondo = 0;
      for (int j = i; j < e; ++j) for (const V3& p : q_[order_[j]].p) fondo = maxF2(fondo, dot(mid - p, axis));
      c.flags2 = (uint16_t)((c.flags2 & ~(31 << 3)) | (int)minF2(31, 2 + fondo / c.r * 30) << 3);
    }
    c.nv = (uint16_t)(nv - base), c.nt = (uint16_t)((ni - c.iofs) / 3);
    cuadra(c, v + c.vofs, ix + c.iofs, sc, 1);
    i = e;
  }
  mesh.nv = nv, mesh.nidx = ni, mesh.ncl = (uint32_t)ncl;
  mesh.bound.c = (lo + hi) * .5f, mesh.bound.r = len(hi - mesh.bound.c) + sc * 2;
  return (need + 15) & ~15u;
}


// ---- Fachadas ---------------------------------------------------------------------------------------------------------
namespace {
struct Face {              // cara de un volumen: u de izquierda a derecha vista desde fuera
  Mesher& m;
  V3 o, u, n;
  float w, y0, y1;
  V3 at(float a, float y, float d = 0) const { return {o.x + u.x * a + n.x * d, y, o.z + u.z * a + n.z * d}; }
  void rect(Mt t, float a0, float h0, float a1, float h1, float d, V2 lt, V2 rb) const { m.quad(t, at(a0, h0, d), at(a1, h0, d), at(a1, h1, d), at(a0, h1, d), {lt.u, rb.v}, rb, {rb.u, lt.v}, lt); }
  void plain(Mt t, float a0, float h0, float a1, float h1, float d, float rep = 4) const { rect(t, a0, h0, a1, h1, d, {a0 / rep, -h1 / rep}, {a1 / rep, -h0 / rep}); }
  void slab(Mt t, float a0, float h0, float a1, float h1, float d0, float d1, bool ends = true, bool under = true) const {  // pieza que sobresale
    plain(t, a0, h0, a1, h1, d1, 3);
    m.quad(t, at(a0, h1, d1), at(a1, h1, d1), at(a1, h1, d0), at(a0, h1, d0));
    if (under) { const float k = m.shade; m.shade = k * .6f; m.quad(t, at(a0, h0, d0), at(a1, h0, d0), at(a1, h0, d1), at(a0, h0, d1)); m.shade = k; }
    if (ends) m.quad(t, at(a1, h0, d1), at(a1, h0, d0), at(a1, h1, d0), at(a1, h1, d1)), m.quad(t, at(a0, h0, d0), at(a0, h0, d1), at(a0, h1, d1), at(a0, h1, d0));
  }
  void awning(Mt t, float a0, float a1, float h, float drop, float out) const {  // toldo inclinado, por las dos caras
    m.quad(t, at(a0, h - drop, out), at(a1, h - drop, out), at(a1, h, .02f), at(a0, h, .02f), {a0 / 2.4f, 1}, {a1 / 2.4f, 1}, {a1 / 2.4f, 0}, {a0 / 2.4f, 0});
    plain(t, a0, h - drop - .22f, a1, h - drop, out, 2.4f);
  }
  void sign(int k, float a0, float h0, float a1, float h1, float d) const {  // k 0..63: hoja y fila
    const float v = (float)(k & 15) / 16;
    rect((Mt)(MT_SIGN0 + (k >> 4 & 3)), a0, h0, a1, h1, d, {0, v + .003f}, {1, v + .0595f});
  }
};
Face faceOf(Mesher& m, const Box& b, int side) {
  switch (side) {
    case 0: return {m, {b.x0, 0, b.z1}, {1, 0, 0}, {0, 0, 1}, b.x1 - b.x0, b.y0, b.y1};
    case 1: return {m, {b.x1, 0, b.z1}, {0, 0, -1}, {1, 0, 0}, b.z1 - b.z0, b.y0, b.y1};
    case 2: return {m, {b.x1, 0, b.z0}, {-1, 0, 0}, {0, 0, -1}, b.x1 - b.x0, b.y0, b.y1};
    default: return {m, {b.x0, 0, b.z0}, {0, 0, 1}, {-1, 0, 0}, b.z1 - b.z0, b.y0, b.y1};
  }
}
enum RoofKind : uint8_t { RF_FLAT, RF_GABLE, RF_HIP };
struct Look {
  Mt wall, trim, roof, neon;
  float bay, story;        // metros por repeticion de la textura (4 modulos x 4 plantas)
  bool shops, crown, units, brows;
  RoofKind rk;
};
Look lookOf(const Building& b) {   // los edificios que no son viviendas
  Rng r(b.seed ^ 0x5151);
  const float f = r.f(), g = r.f();
  Look l{MT_FLAT0, MT_WHITE, MT_ROOF, MT_NEONP, 12.8f, 12.8f, false, false, false, false, RF_FLAT};
  auto wall = [&](int base, int n) { l.wall = (Mt)(base + r.i(n)); };
  l.neon = (Mt)(MT_NEONP + r.i(4));
  switch (b.style) {
    case Style::Corner: f < .5f ? wall(MT_FLAT0, 5) : f < .75f ? wall(MT_MAYO0, 3) : wall(MT_LADR0, 2); l.shops = true, l.units = true; break;
    case Style::Walkup: f < .6f ? wall(MT_FLAT0, 5) : f < .8f ? wall(MT_MAYO0, 3) : wall(MT_CASA0, 8); l.units = true; break;
    case Style::Mall: f < .5f ? wall(MT_GLASS0, 4) : wall(MT_BAND0, 3); l.shops = true, l.bay = 14, l.story = 15.2f; break;
    case Style::Shops: f < .6f ? wall(MT_WALL0, 6) : wall(MT_PINT0, 8); l.shops = true, l.units = true; break;
    case Style::Hospital: l.wall = MT_BAND0, l.story = 15.2f, l.bay = 14; break;
    case Style::Civic: l.wall = MT_BAND2, l.story = 15.2f, l.bay = 12; break;
    case Style::Colegio: wall(MT_BAND0, 3), l.story = 12.8f, l.bay = 12; break;
    case Style::Warehouse: case Style::Factory: f < .6f ? wall(MT_INDU0, 3) : wall(MT_BRUTO, 2); l.bay = 12, l.story = 9, l.roof = MT_CALAMINA, l.trim = MT_GREY; break;
    case Style::Mercado: wall(MT_WALL0, 6), l.shops = true, l.roof = MT_CALAMINA; break;
    case Style::Office: f < .6f ? wall(MT_GLASS0, 4) : wall(MT_BAND0, 3); l.story = 15.2f, l.bay = 13, l.shops = g < .5f; break;
    // Del valle del Rimac hacia Chosica: casas con jardin, de techo a dos aguas o de teja, y multifamiliares
    case Style::Villa: wall(MT_CASA0, 8), l.rk = f < .5f ? RF_HIP : RF_FLAT, l.roof = f < .5f ? MT_TILES : MT_ROOF; break;
    case Style::House: wall(MT_CASA0, 8), l.rk = f < .3f ? RF_GABLE : f < .5f ? RF_HIP : RF_FLAT, l.roof = f < .5f ? (g < .6f ? MT_TILES : MT_CALAMINA) : MT_ROOF; break;
    case Style::Bungalow: f < .7f ? wall(MT_CASA0, 8) : wall(MT_LADR0, 2), l.rk = f < .45f ? RF_GABLE : RF_FLAT, l.roof = f < .45f ? (g < .5f ? MT_TILES : MT_CALAMINA) : MT_ROOF; break;
    case Style::Slab: f < .7f ? wall(MT_FLAT0, 5) : wall(MT_BAND0, 3); l.units = true; break;
    case Style::Church: l.wall = MT_WHITE, l.rk = RF_GABLE, l.roof = MT_TILES; break;
    case Style::Gas: l.wall = MT_WHITE, l.trim = MT_WALL3; break;
    default: l.wall = MT_WHITE; break;
  }
  return l;
}
bool plainWall(Mt m) { return m >= MT_PINT0; }
void windows(const Face& f, const Look& l, float ground, float y0, float y1, float phase) {
  if (y1 - y0 < .05f) return;
  if (plainWall(l.wall)) return f.plain(l.wall, 0, y0, f.w, y1, 0, 5);
  // La textura empieza en una planta entera y el ancho se ajusta a modulos: ninguna ventana sale cortada
  const float k = l.bay / 4, n = maxF2(1, roundf(f.w / k)) / 4, v0 = -(y1 - ground) / l.story, v1 = -(y0 - ground) / l.story;
  f.rect(l.wall, 0, y0, f.w, y1, 0, {phase, v0}, {phase + n, v1});
}
void parapet(Mesher& m, const Box& b, Mt t, float h, float w) {
  m.box(t, {b.x0, b.y1, b.z1 - w}, {b.x1, b.y1 + h, b.z1}, 3, 8), m.box(t, {b.x0, b.y1, b.z0}, {b.x1, b.y1 + h, b.z0 + w}, 3, 8);
  m.box(t, {b.x0, b.y1, b.z0 + w}, {b.x0 + w, b.y1 + h, b.z1 - w}, 3, 8 | 16 | 32), m.box(t, {b.x1 - w, b.y1, b.z0 + w}, {b.x1, b.y1 + h, b.z1 - w}, 3, 8 | 16 | 32);
}
void flatRoof(Mesher& m, const Box& b, Mt t) { m.quad(t, {b.x0, b.y1, b.z1}, {b.x1, b.y1, b.z1}, {b.x1, b.y1, b.z0}, {b.x0, b.y1, b.z0}, {0, (b.z1 - b.z0) / 8}, {(b.x1 - b.x0) / 8, (b.z1 - b.z0) / 8}, {(b.x1 - b.x0) / 8, 0}, {0, 0}); }
void pitched(Mesher& m, const Box& k, const Look& l, bool detail) {  // a dos aguas o a cuatro
  const float e = .55f, x0 = k.x0 - e, x1 = k.x1 + e, z0 = k.z0 - e, z1 = k.z1 + e, y = k.y1, W = x1 - x0, D = z1 - z0, rep = 3.2f;
  const bool along = W >= D;             // la cumbrera, a lo largo del lado mayor
  const float half = (along ? D : W) / 2, rise = half * (l.rk == RF_HIP ? .42f : .52f), S = sqrtf(half * half + rise * rise) / rep, xm = (x0 + x1) / 2, zm = (z0 + z1) / 2, in = l.rk == RF_HIP ? minF2(half * .95f, (along ? W : D) / 2 - .1f) : 0;
  if (along) {
    const V3 a{x0 + in, y + rise, zm}, b{x1 - in, y + rise, zm};
    m.quad(l.roof, {x0, y - .06f, z1}, {x1, y - .06f, z1}, b, a, {0, S}, {W / rep, S}, {(W - in) / rep, 0}, {in / rep, 0});
    m.quad(l.roof, {x1, y - .06f, z0}, {x0, y - .06f, z0}, a, b, {0, S}, {W / rep, S}, {(W - in) / rep, 0}, {in / rep, 0});
    if (in > 0) m.quad(l.roof, {x1, y - .06f, z1}, {x1, y - .06f, z0}, b, b, {0, S}, {D / rep, S}, {D / 2 / rep, 0}, {D / 2 / rep, 0}), m.quad(l.roof, {x0, y - .06f, z0}, {x0, y - .06f, z1}, a, a, {0, S}, {D / rep, S}, {D / 2 / rep, 0}, {D / 2 / rep, 0});
    else { const Mt w = MT_WHITE; const uint8_t ao[3] = {220, 220, 200}; m.tri(w, {k.x1, y, k.z1}, {k.x1, y, k.z0}, {k.x1, y + rise * .96f, zm}, ao), m.tri(w, {k.x0, y, k.z0}, {k.x0, y, k.z1}, {k.x0, y + rise * .96f, zm}, ao); }
  } else {
    const V3 a{xm, y + rise, z0 + in}, b{xm, y + rise, z1 - in};
    m.quad(l.roof, {x1, y - .06f, z1}, {x1, y - .06f, z0}, a, b, {0, S}, {D / rep, S}, {(D - in) / rep, 0}, {in / rep, 0});
    m.quad(l.roof, {x0, y - .06f, z0}, {x0, y - .06f, z1}, b, a, {0, S}, {D / rep, S}, {(D - in) / rep, 0}, {in / rep, 0});
    if (in > 0) m.quad(l.roof, {x0, y - .06f, z1}, {x1, y - .06f, z1}, b, b, {0, S}, {W / rep, S}, {W / 2 / rep, 0}, {W / 2 / rep, 0}), m.quad(l.roof, {x1, y - .06f, z0}, {x0, y - .06f, z0}, a, a, {0, S}, {W / rep, S}, {W / 2 / rep, 0}, {W / 2 / rep, 0});
    else { const Mt w = MT_WHITE; const uint8_t ao[3] = {220, 220, 200}; m.tri(w, {k.x0, y, k.z1}, {k.x1, y, k.z1}, {xm, y + rise * .96f, k.z1}, ao), m.tri(w, {k.x1, y, k.z0}, {k.x0, y, k.z0}, {xm, y + rise * .96f, k.z0}, ao); }
  }
  if (detail) {  // alero visto desde abajo
    const float s = m.shade; m.shade = .55f;
    m.quad(MT_WHITE, {x0, y - .07f, z0}, {x1, y - .07f, z0}, {x1, y - .07f, z1}, {x0, y - .07f, z1});
    m.shade = s;
  }
}
bool covered(const Box* q, int n, int self, int side, float y0, float y1) {  // otra pieza tapa la cara entera
  const Box& b = q[self];
  for (int i = 0; i < n; ++i) {
    if (i == self || q[i].y0 > y0 + .1f || q[i].y1 < y1 - .1f) continue;
    const Box& o = q[i];
    const bool x = o.x0 <= b.x0 + .05f && o.x1 >= b.x1 - .05f, z = o.z0 <= b.z0 + .05f && o.z1 >= b.z1 - .05f;
    if ((side == 0 && x && o.z1 > b.z1 && o.z0 <= b.z1) || (side == 2 && x && o.z0 < b.z0 && o.z1 >= b.z0) || (side == 1 && z && o.x1 > b.x1 && o.x0 <= b.x1) || (side == 3 && z && o.x0 < b.x0 && o.x1 >= b.x0)) return true;
  }
  return false;
}
// Locales a pie de calle: escaparates, toldos y rotulos
void shopfront(const Face& f, const Building& b, float y, float h, bool detail, uint32_t salt) {
  const int n = std::max(1, (int)(f.w / 5.4f));
  const float s = f.w / (float)n;
  for (int i = 0; i < n; ++i) {
    const uint32_t k = hash(b.seed + salt, (uint32_t)i);
    const float a = s * (float)i, u = (float)(k & 3) * .25f, v = (float)(k >> 2 & 1) * .5f;
    if ((k >> 5 & 15) == 0) f.rect(MT_SHUTTER, a + .3f, y, a + s - .3f, y + h - .9f, .03f, {0, 0}, {1.5f, 1});
    else f.rect(MT_SHOP, a + .25f, y + .12f, a + s - .25f, y + h - .85f, .03f, {u + .004f, v + .012f}, {u + .246f, v + .488f});
    if (!detail) continue;
    if ((k >> 9 & 3) < 2 && b.sign != kPropio) f.awning((Mt)(MT_AWN0 + (k >> 12 & 3)), a + .2f, a + s - .2f, y + h - .75f, .55f, 1.15f);
    if ((k >> 14 & 3) < 3 && !b.sign) f.sign(48 + (int)(k >> 17 & 15), a + .35f, y + h - .68f, a + s - .35f, y + h - .08f, .10f);
  }
}
}  // namespace

// Hasta donde bajan los cimientos: medio metro largo por debajo de lo mas hondo que hay al pie, tambien en las esquinas de atras, que en ladera quedan en el
// aire. En llano no se ven, y cinco metros de muro bajo tierra tapaban, de cerca, media pantalla
constexpr float kZocalo = 9;                      // el mismo tope que en herramientas/geo/mundo.py
static float footing(const Face& f, const Building& b, float y) {
  float low = y;
  for (int i = 0; i <= 4; ++i)
    for (float d : {.3f, 2.f}) {
      const V3 p = b.world(f.at(f.w * (float)i * .25f, 0, d));
      if (!mundo->loaded(p.x, p.z)) return y - 5;   // sin el relieve cargado no se sabe
      low = minF2(low, mundo->terrain(p.x, p.z));
    }
  for (float u : {-.5f, 0.f, .5f}) for (float v : {-.5f, 0.f}) { const V3 p = b.world({b.w_ * u, 0, b.d_ * v}); if (mundo->loaded(p.x, p.z)) low = minF2(low, mundo->terrain(p.x, p.z)); }
  return maxF2(y - kZocalo, low - .6f);
}
static void buildBuilding(Mesher& m, const Building& b, int lod) {
  Box q[kMaxBoxes];
  const int n = layout(b, q);
  const Look l = lookOf(b);
  Rng r(b.seed ^ 0xA7A7);
  const float y = b.y, H = buildingHeight(b), phase = (float)r.i(4) * .25f;
  const bool near = lod == 0, house = false;
  m.street = y;
  const float shop = l.shops ? 3.9f : 0;
  for (int i = 0; i < n; ++i) {
    const Box& k = q[i];
    const bool small = k.x1 - k.x0 < 1.2f && k.z1 - k.z0 < 1.2f;
    if (small && b.style != Style::Tanks) {  // pilotes, surtidores y postes
      m.box(b.style == Style::Stilt ? MT_WOOD : MT_GREY, {k.x0, maxF2(k.y0, y - 1), k.z0}, {k.x1, k.y1, k.z1}, 2, 12);
      continue;
    }
    for (int s = 0; s < 4; ++s) {
      if (covered(q, n, i, s, maxF2(k.y0, y), k.y1)) continue;
      const Face f = faceOf(m, k, s);
      const bool bottom = k.y0 < y;
      const float foot = bottom ? y : k.y0;
      if (b.style == Style::Tanks || (b.style == Style::Factory && i >= 2) || (b.style == Style::Control && i == 0) || b.style == Style::Lookout) { f.plain(b.style == Style::Factory ? MT_GREY : MT_WHITE, 0, bottom ? y - 5 : k.y0, f.w, k.y1, 0, 6); continue; }
      if (b.style == Style::Gas) {
        if (i == 1) { f.plain(MT_WALL3, 0, k.y0, f.w, k.y1, 0); f.plain(MT_LAMP, 0, k.y0 + .28f, f.w, k.y0 + .42f, .02f); continue; }
        if (bottom) f.plain(MT_BASE, 0, footing(f, b, y), f.w, y, 0);
        if (i == 0 && s == 0) { f.plain(MT_WHITE, 0, y, f.w, k.y1, 0), f.rect(MT_SHOP, .3f, y + .1f, f.w - .3f, y + 2.7f, .03f, {.254f, .012f}, {.496f, .488f}); continue; }
        f.plain(i == 0 ? MT_WHITE : MT_WALL3, 0, foot, f.w, k.y1, 0);
        continue;
      }
      if (bottom) f.plain(MT_BASE, 0, footing(f, b, y), f.w, y + (house ? .35f : .0f), house ? .02f : 0, 6);
      if (bottom && shop > 0) {
        const bool front = s == 0 || ((s & 1) && hash(b.seed, (uint32_t)s) % 3 == 0);
        f.plain(b.style == Style::Shops ? l.wall : (Mt)(MT_WALL0 + (b.seed >> 9) % 6), 0, y, f.w, y + shop, 0, 5);
        if (front && f.w > 3) shopfront(f, b, y, shop, near, (uint32_t)(s * 7 + i));
      }
      const float w0 = bottom ? y + shop : k.y0;
      if (b.style == Style::Church) {
        f.plain(MT_WHITE, 0, foot, f.w, k.y1, 0, 5);
        if (near && (s & 1)) for (float a = 1.6f; a + 1 < f.w; a += 3) f.rect(MT_GLASS2, a, foot + 2, a + .9f, foot + 5, .03f, {0, .2f}, {.125f, .8f});
      } else windows(f, l, y + shop, w0, k.y1, phase + (float)s * .25f);
      // Neones: solo se encienden de noche
      if (l.crown && i == 0 && k.y1 - y > 26 && s == 0) f.plain(l.neon, 0, k.y1 - .5f, f.w, k.y1 - .1f, .12f);
      if (l.brows && b.style == Style::Deco && s == 0 && k.y1 - y > 5) f.plain(i ? l.neon : (Mt)(MT_NEONP + (l.neon - MT_NEONP + 1) % 4), .1f, k.y1 - .30f, f.w - .1f, k.y1 - .16f, .32f);
      if (!near) continue;
      // Relieve de cerca: viseras, cornisas, aparatos de aire, balcones
      const float top = minF2(k.y1, y + 30);
      if (l.brows && s != 2) for (float h = maxF2(k.y0, y + shop) + 2.85f; h < top; h += 3.2f) f.slab(MT_WHITE, .1f, h - .12f, f.w - .1f, h, 0, .5f, true);
      if (l.units && f.w > 5) for (int c = 0; c < 5; ++c) { const uint32_t z = hash(b.seed + (uint32_t)s * 91, (uint32_t)(c + i * 13)); const float a = 1 + (float)(z & 255) / 256 * (f.w - 3), h = maxF2(k.y0, y + 3.6f) + (float)((z >> 8) % 7) * 3.2f + .25f; if (h < top - 1) f.slab(MT_GREY, a, h, a + .85f, h + .55f, 0, .42f); }
      if (bottom && f.w > 4 && shop == 0 && s == 0 && b.style != Style::Warehouse && b.style != Style::Garage && b.style != Style::Stilt) {  // portal
        const bool home = house || b.style == Style::Church;
        const float c = i ? f.w / 2 : f.w * .5f, w = home ? .55f : 1.3f;
        f.rect(MT_DOOR, c - w, y, c + w, y + 2.3f, .06f, {0, 0}, {home ? 1.f : 2.f, 1});
        f.slab(MT_WHITE, c - w - .6f, y + 2.55f, c + w + .6f, y + 2.75f, 0, 1.2f);
        if (home) f.slab(MT_BASE, c - w - .5f, y - .2f, c + w + .5f, y + .12f, 0, 1.3f, true, false);
        f.plain(MT_LAMP, c - .25f, y + 2.42f, c + .25f, y + 2.52f, .9f);
      }
      if ((b.style == Style::Warehouse || b.style == Style::Factory) && s == 0 && f.w > 9) for (float a = 2; a + 4.5f < f.w; a += 7) f.rect(MT_SHUTTER, a, y, a + 4.4f, y + 4.2f, .05f, {0, 0}, {2, 1}), f.slab(MT_GREY, a - .3f, y + 4.4f, a + 4.7f, y + 4.55f, 0, 1.4f);
    }
    // Cubiertas
    const bool main = i == 0 || b.style == Style::Row || b.style == Style::Court || b.style == Style::Bungalow || b.style == Style::House || b.style == Style::Boatyard;
    if (l.rk != RF_FLAT && main && k.y1 - y > 2.4f && !small) pitched(m, k, l, near);
    else {
      flatRoof(m, k, b.style == Style::Gas ? MT_WHITE : l.roof);
      if (near && k.y1 - y < 50 && k.x1 - k.x0 > 3 && b.style != Style::Gas && b.style != Style::Hangar) parapet(m, k, l.brows ? MT_WHITE : l.wall >= MT_WALL0 ? l.wall : MT_WHITE, b.style == Style::Shops ? .5f : .7f, .25f);
    }
    if (b.style == Style::Tanks) for (int s = 0; s < 4; ++s) faceOf(m, k, s).plain(MT_WALL3, 0, k.y1 - 1.2f, s & 1 ? k.z1 - k.z0 : k.x1 - k.x0, k.y1 - .8f, .03f);
  }
  // Remates
  int hi = 0;
  for (int i = 1; i < n; ++i) if (q[i].y1 > q[hi].y1) hi = i;
  const Box& top = q[hi];
  const float cx = (top.x0 + top.x1) / 2, cz = (top.z0 + top.z1) / 2;
  if (l.crown && H > 30) {
    const int kind = (int)(b.seed >> 5 & 3);
    if (kind == 0) for (int s = 0; s < 4; ++s) { const Face f = faceOf(m, top, s); f.plain(l.neon, 0, top.y1 - .7f, f.w, top.y1 - .2f, .10f); }
    if (kind == 1) m.box(MT_GREY, {mix(top.x0, cx, .35f), top.y1, mix(top.z0, cz, .35f)}, {mix(top.x1, cx, .35f), top.y1 + 3.4f, mix(top.z1, cz, .35f)}, 4, 8);
    if (kind >= 2) m.box(MT_STEEL, {cx - .3f, top.y1, cz - .3f}, {cx + .3f, top.y1 + H * .14f, cz + .3f}, 0, 8), m.box(MT_REDL, {cx - .45f, top.y1 + H * .14f, cz - .45f}, {cx + .45f, top.y1 + H * .14f + .7f, cz + .45f}, 0, 8);
  }
  if (b.sign && b.sign != kPropio) {  // local abierto al publico: rotulo sobre la puerta
    const Box& t = b.style == Style::Gas ? q[1] : q[0];
    const Face f = faceOf(m, t, 0);
    const float w = minF2(f.w * .92f, 8.5f), a = (f.w - w) / 2, h = b.style == Style::Gas ? t.y0 - .1f : y + (shop > 0 ? shop + .1f : 2.95f);
    if (b.style != Style::Stilt) f.sign(b.sign - 1, a, h, a + w, h + w * .105f + .12f, b.style == Style::Gas ? .05f : l.brows ? .56f : .16f);
    if (shop == 0 && b.style != Style::Gas && b.style != Style::Stilt) f.rect(MT_DOOR, f.w / 2 - 1, y, f.w / 2 + 1, y + 2.4f, .08f, {0, 0}, {2, 1});
  }
  if (b.style == Style::Hospital) { const Face f = faceOf(m, q[1], 0); const float c = f.w / 2, h = q[1].y1 - 3; f.rect(MT_REDL, c - .5f, h - 1.7f, c + .5f, h + 1.7f, .2f, {}, {}), f.rect(MT_REDL, c - 1.7f, h - .5f, c + 1.7f, h + .5f, .22f, {}, {}); }
  if (b.style == Style::Church) { const Box& t = q[1]; const V3 a{(t.x0 + t.x1) / 2, t.y1 + 2.4f, (t.z0 + t.z1) / 2}; const uint8_t ao[3] = {240, 240, 200}; m.tri(MT_TILES, {t.x0, t.y1, t.z1}, {t.x1, t.y1, t.z1}, a, ao), m.tri(MT_TILES, {t.x1, t.y1, t.z1}, {t.x1, t.y1, t.z0}, a, ao), m.tri(MT_TILES, {t.x1, t.y1, t.z0}, {t.x0, t.y1, t.z0}, a, ao), m.tri(MT_TILES, {t.x0, t.y1, t.z0}, {t.x0, t.y1, t.z1}, a, ao); }
  if (b.style == Style::Factory) for (int i = 2; i < n; ++i) { const Box& k = q[i]; m.box(MT_WALL3, {k.x0 - .05f, k.y1 - 2.2f, k.z0 - .05f}, {k.x1 + .05f, k.y1 - 1.1f, k.z1 + .05f}, 0, 12); }
  if (!near) return;
  for (int i = 0; i < 4 && H < 90 && l.rk == RF_FLAT; ++i) {  // depositos y maquinas en la cubierta
    if (top.x1 - top.x0 < 7 || top.z1 - top.z0 < 7 || b.style == Style::Villa || b.style == Style::Hangar || b.style == Style::Gas) break;
    const float w = 1.2f + 1.6f * r.f(), x = mix(top.x0 + 1, top.x1 - 1 - w, r.f()), z = mix(top.z0 + 1, top.z1 - 1 - w, r.f());
    m.box(r.f() < .5f ? MT_METAL : MT_GREY, {x, top.y1, z}, {x + w, top.y1 + .8f + r.f() * 1.2f, z + w * .8f}, 2, 8);
    if (r.f() < .25f) m.box(MT_STEEL, {x, top.y1, z}, {x + .1f, top.y1 + 4, z + .1f}, 0, 12);
  }
}


// ---- Viviendas -----------------------------------------------------------------------------------------------------------
// El color de una casa: la fachada con ventanas y el mismo tono en liso
static Mt fachadaDe(const Building& b, Mt& liso, Mt& lado) {
  const int fin = b.look & 3, k = (int)(b.seed >> 4 & 7);
  lado = b.seed >> 7 & 1 ? MT_BRUTO : MT_BRUTO2;
  if (fin == 0) return liso = lado, (Mt)(MT_LADR0 + (b.seed >> 8 & 1));
  liso = (Mt)(MT_PINT0 + k);
  if (fin == 1) lado = liso;
  return fin == 3 ? (Mt)(MT_MAYO0 + k % 3) : (Mt)(MT_CASA0 + k);
}
static void casaMid(Mesher& m, const Building& b, bool near) {
  constexpr float P = 2.75f;
  const float W = b.w_, D = b.d_, y = b.y, H = (float)b.floors * P, T = y + H;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y, T};
  Mt liso, lado;
  const Mt cara = fachadaDe(b, liso, lado);
  const int bajo = b.look >> 3 & 3;
  const uint32_t s = b.seed;
  m.street = y;
  const float n = maxF2(1, roundf(W / 3.2f)) / 4, fase = (float)(s >> 10 & 3) * .25f, v0 = (float)(s >> 12 & 3) * .25f;
  // Vuelo del segundo piso sobre la acera: lo mas normal en el distrito
  const bool vuelo = near && b.floors > 1 && (s >> 14 & 3) != 0 && W > 4 && (b.look >> 3 & 3) != 0;
  const Face f = faceOf(m, k, 0);
  const float base = footing(f, b, y);
  if (base < y - .05f) f.plain(MT_BASE, 0, base, W, y, 0, 6);
  // Planta baja
  f.plain(liso, 0, y, W, y + P, 0, 4);
  if (bajo == 2) {                               // negocio
    const float a = W > 5.5f ? W * .06f : .25f, z = W > 5.5f ? W * (.5f + .3f * hash01(s, 9)) : W - .25f, u = (float)(s >> 16 & 3) * .25f, v = (float)(s >> 18 & 1) * .5f;
    if (s >> 19 & 1) f.rect(MT_SHUTTER, a, y, z, y + 2.3f, .03f, {0, 0}, {(z - a) / 3, 1});
    else f.rect(MT_SHOP, a, y + .05f, z, y + 2.3f, .03f, {u + .004f, v + .012f}, {u + .246f, v + .488f});
    if (W > 5.5f) f.rect(MT_DOOR, W - 1.4f, y, W - .45f, y + 2.1f, .03f, {0, 0}, {1, 1});
    if (near) {
      if ((s >> 20 & 3) < 2 && b.sign != kPropio) f.awning((Mt)(MT_AWN0 + (s >> 22 & 3)), a, z, y + 2.55f, .45f, 1.0f);
      if (b.sign != kPropio) f.sign(48 + (int)(s >> 24 & 15), a, y + 2.3f, z, y + 2.3f + minF2(.55f, (z - a) * .105f), .09f);
    }
  } else if (bajo == 1) {                        // cochera
    f.rect(MT_PORTON, W * .07f, y, W * .07f + 2.9f, y + 2.35f, .03f, {0, 0}, {1, 1});
    if (W > 4.8f) f.rect(MT_DOOR, W - 1.5f, y, W - .5f, y + 2.1f, .03f, {0, 0}, {1, 1});
  } else {
    const float d = s >> 16 & 1 ? .4f : W - 1.4f;
    f.rect(MT_DOOR, d, y, d + 1, y + 2.1f, .03f, {0, 0}, {1, 1});
    const float a = s >> 16 & 1 ? 1.9f : .5f, z = s >> 16 & 1 ? W - .5f : W - 1.9f;
    if (z - a > .9f) f.rect(cara, a, y + .55f, minF2(z, a + 2.4f), y + 2.35f, .02f, {fase + .055f, v0 + .045f}, {fase + .195f, v0 + .205f});
  }
  // Pisos de arriba
  if (b.floors > 1) {
    const float up = vuelo ? .55f : 0, y1 = y + P;
    f.rect(cara, 0, y1, W, T, up, {fase, v0 - (float)(b.floors - 1) * .25f}, {fase + n, v0});
    if (vuelo) {
      m.shade = .6f, m.quad(liso, f.at(0, y1, 0), f.at(W, y1, 0), f.at(W, y1, up), f.at(0, y1, up)), m.shade = 1;
      m.quad(lado, f.at(W, y1, up), f.at(W, y1, 0), f.at(W, T, 0), f.at(W, T, up)), m.quad(lado, f.at(0, y1, 0), f.at(0, y1, up), f.at(0, T, up), f.at(0, T, 0));
      m.quad(MT_ROOF, f.at(0, T, up), f.at(W, T, up), f.at(W, T, 0), f.at(0, T, 0));
    }
  }
  // Costados y trasera: medianeras. Las que tapa una casa vecina no se construyen (generador: bits 5 a 7 de `look`)
  if (!(b.look & 32)) { const Face g = faceOf(m, k, 1); g.plain(lado, 0, base, g.w, T, 0, 4); }
  if (!(b.look & 64)) { const Face g = faceOf(m, k, 2); g.plain(MT_BRUTO, 0, base, g.w, T, 0, 4); }
  if (!(b.look & 128)) { const Face g = faceOf(m, k, 3); g.plain(lado, 0, base, g.w, T, 0, 4); }
  flatRoof(m, k, MT_ROOF);
  if (!near) return;
  // La azotea: parapeto o fierros esperando el siguiente piso, tanque de agua, caja de escalera, ropa tendida
  const bool sin = (b.look & 3) == 0 || (s >> 25 & 3) == 0;
  if (W > 3 && D > 3) {
    if (sin) {
      for (int i = 0; i < 4; ++i) {
        const float x = i & 1 ? k.x1 - .28f : k.x0 + .08f, z = i & 2 ? k.z1 - .28f : k.z0 + .08f;
        m.box(MT_GREY, {x, T, z}, {x + .2f, T + .5f, z + .2f}, 0, 8), m.box(MT_WOOD, {x + .07f, T + .5f, z + .07f}, {x + .12f, T + 1.5f, z + .12f}, 0, 12);
      }
    } else parapet(m, k, liso, .8f, .15f);
    if (hash01(s, 21) < .6f) {                   // tanque
      const float x = mix(k.x0 + .5f, k.x1 - 1.6f, hash01(s, 22)), z = mix(k.z0 + .5f, k.z0 + D * .5f, hash01(s, 23));
      const bool alto = s >> 27 & 1;
      if (alto) m.box(MT_GREY, {x, T, z}, {x + 1.1f, T + 1.4f, z + 1.1f}, 3, 12);
      m.box(s >> 28 & 1 ? MT_TANQUE : MT_TANQUE2, {x + .08f, T + (alto ? 1.4f : 0), z + .08f}, {x + 1.02f, T + (alto ? 1.4f : 0) + 1.25f, z + 1.02f}, 1.2f, 8);
    }
    if (D > 7 && hash01(s, 24) < .45f) m.box(lado, {k.x0 + .2f, T, k.z0 + .4f}, {k.x0 + 2.4f, T + 2.3f, k.z0 + 3.2f}, 4, 8 | 4), m.quad(MT_CALAMINA, {k.x0, T + 2.32f, k.z0 + 3.5f}, {k.x0 + 2.7f, T + 2.32f, k.z0 + 3.5f}, {k.x0 + 2.7f, T + 2.5f, k.z0 + .2f}, {k.x0, T + 2.5f, k.z0 + .2f}, {0, 2}, {2, 2}, {2, 0}, {0, 0});
    if (W > 4.5f && hash01(s, 25) < .3f) m.quad(MT_ROPA, {k.x0 + 1, T + .9f, 0}, {k.x1 - .8f, T + .9f, .3f}, {k.x1 - .8f, T + 1.8f, .3f}, {k.x0 + 1, T + 1.8f, 0}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
  }
  // Lo que hace distinta a cada una: balcon, escalera de fierro, un piso a medio levantar, antena y parabola. Con la semilla, asi que siempre es la misma
  const uint32_t e = hash(s, 77);
  if (b.floors > 1 && !vuelo && W > 3.6f && (e & 3) != 0) {      // balcon corrido o corto, con baranda de fierro o de ladrillo
    const float a0 = e >> 2 & 1 ? .2f : W * .5f, a1 = e >> 2 & 1 ? W - .2f : W - .25f;
    for (int i = 1; i < std::min<int>(b.floors, 4); ++i) {
      if (i > 1 && !(e >> (3 + i) & 1)) continue;
      const float h = y + (float)i * P;
      f.slab(MT_GREY, a0, h - .14f, a1, h, 0, .8f);
      if (e >> 8 & 1) f.plain(liso, a0, h, a1, h + .85f, .8f, 3), m.quad(liso, f.at(a1, h, .72f), f.at(a0, h, .72f), f.at(a0, h + .85f, .72f), f.at(a1, h + .85f, .72f));
      else f.rect(MT_REJA, a0, h, a1, h + .95f, .78f, {0, .5f}, {(a1 - a0) / 1.6f, 1});
      const float d = a0 + .3f + (a1 - a0 - 1.2f) * hash01(s, (uint32_t)i + 40);
      if (a1 - a0 > 1.6f) f.rect(MT_DOOR, d, h, d + .85f, h + 2.05f, .03f, {0, 0}, {1, 1});
    }
  }
  if (b.floors > 1 && !(b.look & 32) && D > 6.5f && (e >> 12 & 3) == 0) {   // escalera exterior por el costado libre
    const Face g = faceOf(m, k, 1);
    const int n = 8;
    for (int i = 0; i < n; ++i) { const float a0 = .4f + .52f * (float)i, h = y + P * (float)(i + 1) / (float)n; m.quad(MT_GREY, g.at(a0, h, .85f), g.at(a0 + .56f, h, .85f), g.at(a0 + .56f, h, .02f), g.at(a0, h, .02f)), g.plain(MT_GREY, a0, h - P / (float)n - .1f, a0 + .56f, h, .85f, 2); }
    m.quad(MT_REJA, g.at(.4f, y + .35f, .84f), g.at(.4f + .52f * n, y + P, .84f), g.at(.4f + .52f * n, y + P + .9f, .84f), g.at(.4f, y + 1.25f, .84f), {0, 1}, {2.4f, 1}, {2.4f, .5f}, {0, .5f});
    g.slab(MT_GREY, .4f + .52f * n, y + P - .12f, fminf(D - .2f, .4f + .52f * n + 1.1f), y + P, 0, .85f), g.rect(MT_DOOR, .45f + .52f * n, y + P, 1.3f + .52f * n, y + P + 2, .03f, {0, 0}, {1, 1});
  }
  if (sin && W > 4 && D > 5 && (e >> 16 & 7) < 3) {              // el piso que viene: muros a media altura y un cuarto techado al fondo
    const float h = .7f + .9f * hash01(s, 51), z0 = k.z0 + D * .45f;
    m.box(lado, {k.x0 + .05f, T, k.z0 + .05f}, {k.x0 + .2f, T + h, k.z1 - .3f}, 4, 8), m.box(lado, {k.x1 - .2f, T, z0}, {k.x1 - .05f, T + h * .7f, k.z1 - .3f}, 4, 8);
    m.box(lado, {k.x0 + .2f, T, k.z0 + .05f}, {k.x1 - .05f, T + 2.3f, z0}, 4, 8 | 4), m.quad(MT_CALAMINA, {k.x0, T + 2.32f, z0 + .3f}, {k.x1 + .1f, T + 2.32f, z0 + .3f}, {k.x1 + .1f, T + 2.6f, k.z0 - .1f}, {k.x0, T + 2.6f, k.z0 - .1f}, {0, 2}, {W / 2, 2}, {W / 2, 0}, {0, 0});
    m.quad(MT_DOOR, {k.x0 + 1, T, z0 + .02f}, {k.x0 + 1.8f, T, z0 + .02f}, {k.x0 + 1.8f, T + 1.95f, z0 + .02f}, {k.x0 + 1, T + 1.95f, z0 + .02f}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
  }
  if ((e >> 20 & 3) == 0) {                                     // antena de television
    const float x = mix(k.x0 + .6f, k.x1 - .6f, hash01(s, 61)), z = k.z1 - 1;
    m.box(MT_STEEL, {x, T, z}, {x + .05f, T + 2.8f, z + .05f}, 0, 12);
    for (float h : {2.25f, 2.5f, 2.75f}) m.box(MT_STEEL, {x - .55f, T + h, z}, {x + .6f, T + h + .04f, z + .04f}, 0, 3);
  }
  if ((e >> 22 & 3) == 0 && W > 3) {                            // antena parabolica en la fachada
    const float a0 = W * (.2f + .6f * hash01(s, 62)), h = T - .55f;
    const V3 c = f.at(a0, h, vuelo ? .95f : .45f);
    for (int i = 0; i < 6; ++i) { const float p0 = (float)i * PI / 3, p1 = (float)(i + 1) * PI / 3; const uint8_t ao[3] = {250, 225, 225}; m.tri(MT_WHITE, c + V3{0, 0, -.08f}, c + V3{cosF(p0) * .36f, sinF(p0) * .36f, 0}, c + V3{cosF(p1) * .36f, sinF(p1) * .36f, 0}, ao); }
  }
  // Rejas en las ventanas de abajo y fluorescente sobre la puerta
  if (bajo == 3 && W > 4) f.rect(MT_REJA, .2f, y + .2f, W - .2f, y + 2.3f, .35f, {0, 0}, {(W - .4f) / 2.4f, 1});
  if (s >> 29 & 1) f.plain(MT_LAMP, W * .5f - .3f, y + 2.45f, W * .5f + .3f, y + 2.53f, .12f);
}
static void precaria(Mesher& m, const Building& b, bool near) {   // madera, triplay y calamina
  const float W = b.w_, D = b.d_, y = b.y, T = y + 2.3f + .3f * hash01(b.seed, 3);
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y, T};
  const Mt w = (Mt)(MT_PREC0 + b.seed % 3);
  m.street = y;
  const Face f = faceOf(m, k, 0);
  const float base = footing(f, b, y), n = maxF2(1, roundf(W / 1.6f)) / 4;
  if (base < y - .05f) f.plain(MT_QUAY, 0, base, W, y, .04f, 4);   // pirca
  f.rect(w, 0, y, W, T, 0, {0, 0}, {n, 1});
  if (!(b.look & 32)) { const Face g = faceOf(m, k, 1); g.rect(w, 0, base, D, T, 0, {.5f, 0}, {.5f + maxF2(1, roundf(D / 1.6f)) / 4, 1}); }
  if (!(b.look & 64)) { const Face g = faceOf(m, k, 2); g.rect(w, 0, base, W, T, 0, {.5f, 0}, {.5f + n, 1}); }
  if (!(b.look & 128)) { const Face g = faceOf(m, k, 3); g.rect(w, 0, base, D, T, 0, {.5f, 0}, {.5f + maxF2(1, roundf(D / 1.6f)) / 4, 1}); }
  const float e = near ? .25f : 0, d = .35f;     // techo de calamina a un agua
  m.quad(MT_CALAMINA, {k.x0 - e, T, k.z1 + e}, {k.x1 + e, T, k.z1 + e}, {k.x1 + e, T + d, k.z0 - e}, {k.x0 - e, T + d, k.z0 - e}, {0, D / 3}, {W / 3, D / 3}, {W / 3, 0}, {0, 0});
  if (!near) return;
  const float a = b.seed >> 5 & 1 ? W * .15f : W * .6f;
  f.rect(MT_DOOR, a, y, a + .85f, y + 1.95f, .03f, {0, 0}, {1, 1});
  if (hash01(b.seed, 7) < .4f) { const float x = k.x1 + .15f; m.box(MT_TANQUE, {x, y, k.z1 - 1.4f}, {x + .8f, y + 1, k.z1 - .6f}, 1.2f, 8); }
}
// Muro de cerco. `look`: 0 el del dato, de ladrillo o tarrajeado; 1 el de un colegio, pintado y con zocalo; 2 el del patio de maniobras, de concreto con alambre
static void muro(Mesher& m, const Building& b, bool near) {
  const float W = b.w_ + .12f, H = 2.6f, t = .11f, y = b.y;
  const Mt w = b.look == 2 ? MT_GREY : b.look == 1 ? MT_WALL0 : b.seed & 1 ? (b.seed & 2 ? MT_BRUTO : MT_BRUTO2) : MT_WHITE;
  m.street = y;
  // El pie sigue el terreno: en cuesta el muro no deja hueco debajo
  const V3 l = b.world({-W / 2, 0, 0}), r = b.world({W / 2, 0, 0});
  const float yl = mundo->terrain(l.x, l.z), yr = mundo->terrain(r.x, r.z), T = maxF2(yl, yr) + H;
  const V3 A{-W / 2, yl - .3f, 0}, B{W / 2, yr - .3f, 0};
  auto cara = [&](float s, float y0, float y1, Mt q, float d) {   // y0, y1 sobre el terreno; y1 < 0: hasta arriba
    const V3 a{A.x, yl + y0, d * s}, c{B.x, yr + y0, d * s}, e{B.x, y1 < 0 ? T : yr + y1, d * s}, f{A.x, y1 < 0 ? T : yl + y1, d * s};
    const V2 ta{0, H / 4}, tb{W / 4, H / 4}, tc{W / 4, 0}, td{0, 0};
    if (s > 0) m.quad(q, a, c, e, f, ta, tb, tc, td); else m.quad(q, c, a, f, e, ta, tb, tc, td);
  };
  cara(1, -.3f, -1, w, t), cara(-1, -.3f, -1, b.look == 1 ? MT_BRUTO : w, t);
  m.quad(w, {A.x, T, t}, {B.x, T, t}, {B.x, T, -t}, {A.x, T, -t});
  if (b.look == 1) cara(1, 0, .85f, MT_WALL2, t + .012f);
  if (!near) return;
  for (float x : {-W / 2 + .12f, W / 2 - .12f}) m.box(MT_GREY, {x - .12f, minF2(yl, yr) - .3f, -t - .04f}, {x + .12f, T + .06f, t + .04f}, 3, 8);   // columnas de amarre
  if (b.look == 2) for (float h : {.18f, .36f, .54f}) m.quad(MT_DARK, {A.x, T + h, 0}, {B.x, T + h, 0}, {B.x, T + h + .03f, 0}, {A.x, T + h + .03f, 0}), m.quad(MT_DARK, {B.x, T + h, 0}, {A.x, T + h, 0}, {A.x, T + h + .03f, 0}, {B.x, T + h + .03f, 0});
}
// Templo de barrio: nave con fronton, portada con cruz y vitrales a los lados. El nombre lo pone su letrero
static void templo(Mesher& m, const Building& b, bool near) {
  const float W = b.w_, D = b.d_, y = b.y, H = buildingHeight(b), T = y + H;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y, T};
  static const Mt C[5] = {MT_WHITE, MT_PINT2, MT_PINT6, MT_PINT5, MT_WALL0};
  const Mt w = C[b.seed % 5];
  m.street = y;
  for (int s = 0; s < 4; ++s) {
    const Face f = faceOf(m, k, s);
    const float base = footing(f, b, y);
    f.plain(s ? (b.seed >> 5 & 1 ? w : MT_BRUTO) : w, 0, base, f.w, T, 0, 4);
    if (s & 1 && near) for (float a = 1.4f; a + 1 < f.w; a += 3.2f) f.rect(MT_GLASS2, a, y + 1.7f, a + .8f, y + 3.3f, .03f, {0, .2f}, {.125f, .8f});
  }
  const Face f = faceOf(m, k, 0);
  // Cubierta a dos aguas, con la cumbrera hacia el fondo; el fronton, delante
  const float sube = minF2(W * .22f, 2.6f), xm = 0, z0 = k.z0 - .2f, z1 = k.z1 + .25f;
  const uint8_t ao[3] = {235, 235, 225};
  m.tri(w, {k.x0, T, k.z1}, {k.x1, T, k.z1}, {xm, T + sube, k.z1}, ao), m.tri(w, {k.x1, T, k.z0}, {k.x0, T, k.z0}, {xm, T + sube, k.z0}, ao);
  const float l = (z1 - z0) / 3.2f, v = sqrtf(W * W / 4 + sube * sube) / 3.2f;
  m.quad(MT_CALAMINA, {k.x1 + .25f, T - .1f, z1}, {k.x1 + .25f, T - .1f, z0}, {xm, T + sube + .06f, z0}, {xm, T + sube + .06f, z1}, {0, v}, {l, v}, {l, 0}, {0, 0});
  m.quad(MT_CALAMINA, {k.x0 - .25f, T - .1f, z0}, {k.x0 - .25f, T - .1f, z1}, {xm, T + sube + .06f, z1}, {xm, T + sube + .06f, z0}, {0, v}, {l, v}, {l, 0}, {0, 0});
  f.rect(MT_DOOR, f.w / 2 - 1.1f, y, f.w / 2 + 1.1f, y + 2.5f, .05f, {0, 0}, {2, 1});
  // Pilastras, moldura y una cruz grande en relieve sobre el letrero
  for (float a : {0.f, f.w - .45f}) f.slab(MT_WHITE, a, y, a + .45f, T, 0, .14f, true, false);
  f.slab(MT_WHITE, 0, T - .22f, f.w, T, 0, .18f);
  if (T - y > 4.2f) f.plain(MT_BASE, f.w / 2 - .07f, y + 3.5f, f.w / 2 + .07f, T + sube * .55f, .05f), f.plain(MT_BASE, f.w / 2 - .42f, T + sube * .55f - .62f, f.w / 2 + .42f, T + sube * .55f - .48f, .05f);
  if (W > 7) for (float a : {f.w * .16f, f.w * .84f - .9f}) f.rect(MT_GLASS2, a, y + 1.2f, a + .9f, y + 3.0f, .04f, {0, .2f}, {.125f, .8f});
  const float cy = T + sube;                      // la cruz, sobre el fronton
  m.box(MT_DARK, {-.09f, cy - .1f, k.z1 - .12f}, {.09f, cy + 1.7f, k.z1 + .06f}, 0, 8), m.box(MT_DARK, {-.5f, cy + 1.0f, k.z1 - .10f}, {.5f, cy + 1.18f, k.z1 + .04f});
  if (near) f.slab(MT_WHITE, f.w / 2 - 1.6f, y + 2.55f, f.w / 2 + 1.6f, y + 2.7f, 0, .9f), f.slab(MT_BASE, f.w / 2 - 1.8f, y - .2f, f.w / 2 + 1.8f, y + .14f, 0, 1.0f, true, false);
}

// ---- Lima centro ---------------------------------------------------------------------------------------------------------------------------------
// El color viaja en look: 0 crema, 1 ocre, 2 blanco, 3 gris, 4 rosado, 5 azul. Son los de las fachadas del Centro Historico
static Mt colorCentro(const Building& b) { static const Mt C[6] = {MT_WALL0, MT_WALL4, MT_WHITE, MT_GREY, MT_WALL1, MT_WALL5}; return C[(b.look & 7) % 6]; }
static void cuerpo(Mesher& m, const Building& b, const Box& k, Mt w, Mt lados, float rep = 4) {   // cuatro paredes hasta el terreno y el techo
  for (int s = 0; s < 4; ++s) { const Face f = faceOf(m, k, s); f.plain(s ? lados : w, 0, k.y0 <= b.y ? footing(f, b, b.y) : k.y0, f.w, k.y1, 0, rep); }
  flatRoof(m, k, MT_ROOF);
}
// Balcon de cajon: la caja de madera cerrada, con su celosia, que vuela sobre la calle
static void balcon(const Face& f, float a0, float a1, float h, bool near) {
  constexpr float V = .95f;
  f.slab(MT_WOOD, a0, h, a1, h + 1.15f, 0, V), f.slab(MT_WOOD, a0 - .12f, h + 2.55f, a1 + .12f, h + 2.85f, 0, V + .14f);
  f.plain(MT_GLASS0, a0 + .04f, h + 1.15f, a1 - .04f, h + 2.55f, V - .05f, 3);
  Mesher& m = f.m;
  for (float a : {a0 + .04f, a1 - .04f}) { const V3 p = f.at(a, h + 1.15f, 0), q = f.at(a, h + 1.15f, V - .05f), u{0, 1.4f, 0}; if (a < (a0 + a1) / 2) m.quad(MT_WOOD, p, q, q + u, p + u); else m.quad(MT_WOOD, q, p, p + u, q + u); }
  if (!near) return;
  const int n = std::max(2, (int)((a1 - a0) / .75f));
  for (int i = 0; i <= n; ++i) { const float a = mix(a0, a1, (float)i / (float)n); f.plain(MT_WOOD, a - .05f, h + 1.15f, a + .05f, h + 2.55f, V - .02f); }
  for (float a : {a0 + .35f, a1 - .35f}) f.slab(MT_WOOD, a - .09f, h - .4f, a + .09f, h, 0, .7f, true, false);   // canes
}
static void ventana(const Face& f, float a, float w, float h0, float h1, bool reja, bool near) {
  f.rect(MT_GLASS2, a - w / 2, h0, a + w / 2, h1, .03f, {0, .2f}, {.125f, .8f});
  if (near) f.slab(MT_WHITE, a - w / 2 - .14f, h1, a + w / 2 + .14f, h1 + .18f, 0, .14f, false, false);
  if (reja && near) f.rect(MT_REJA, a - w / 2, h0, a + w / 2, h1, .10f, {0, 0}, {w / 2, 1});
}
static void casona(Mesher& m, const Building& b, bool near) {
  const float W = b.w_, D = b.d_, y = b.y, H = buildingHeight(b), T = y + H;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y - 5, T};
  const Mt w = colorCentro(b);
  Rng r(b.seed ^ 0xBA1C);
  m.street = y;
  cuerpo(m, b, k, w, r.f() < .5f ? w : MT_BRUTO2);
  const Face f = faceOf(m, k, 0);
  f.plain(MT_GREY, 0, y, f.w, y + .85f, .03f, 3);
  f.slab(MT_WHITE, 0, T - .38f, f.w, T + .22f, 0, .34f), f.slab(MT_WHITE, 0, y + 4.05f, f.w, y + 4.22f, 0, .12f, false, false);
  // Portada: puerta alta de dos hojas entre pilastras, y a los lados ventanas de reja o tiendas
  const int n = std::max(1, (int)(f.w / 3.5f)), p = n > 2 ? n / 2 : (int)(b.seed & 1) % n;
  const float s = f.w / (float)n;
  const bool tienda = (b.look >> 3 & 3) == 2;
  for (int i = 0; i < n; ++i) {
    const float a = s * ((float)i + .5f);
    if (i == p) {
      f.rect(MT_DOOR, a - 1.05f, y, a + 1.05f, y + 3.2f, .05f, {0, 0}, {2, 1});
      for (float d : {-1.45f, 1.1f}) f.slab(MT_WHITE, a + d, y, a + d + .35f, y + 3.5f, 0, .16f, near, false);
      f.slab(MT_WHITE, a - 1.6f, y + 3.5f, a + 1.6f, y + 3.85f, 0, .24f);
    } else if (tienda) {
      const uint32_t q = hash(b.seed, (uint32_t)i);
      const float u = (float)(q & 3) * .25f, v = (float)(q >> 2 & 1) * .5f;
      if (q >> 5 & 3) f.rect(MT_SHOP, a - s / 2 + .3f, y + .1f, a + s / 2 - .3f, y + 3.0f, .05f, {u + .004f, v + .012f}, {u + .246f, v + .488f}); else f.rect(MT_SHUTTER, a - s / 2 + .3f, y, a + s / 2 - .3f, y + 3.0f, .05f, {0, 0}, {1.5f, 1});
    } else ventana(f, a, 1.15f, y + 1.0f, y + 3.1f, true, near);
  }
  if (b.floors < 2) return;
  const float h = y + 4.25f;                     // el piso noble
  if (f.w < 5.5f) balcon(f, f.w * .14f, f.w * .86f, h, near);
  else if (f.w < 11) { const float a = r.f() < .5f ? .05f : .5f; balcon(f, f.w * a, f.w * (a + .45f), h, near), ventana(f, f.w * (a < .3f ? .76f : .24f), 1.2f, h + .2f, h + 2.8f, false, near); }
  else {
    const float l = minF2(f.w * .30f, 7.f);
    balcon(f, f.w * .04f, f.w * .04f + l, h, near), balcon(f, f.w * .96f - l, f.w * .96f, h, near);
    const int c = std::max(1, (int)((f.w * .92f - 2 * l) / 3.2f));
    for (int i = 0; i < c; ++i) ventana(f, f.w * .04f + l + (f.w * .92f - 2 * l) * ((float)i + .5f) / (float)c, 1.2f, h + .1f, h + 2.8f, false, near);
  }
  if (near && D > 9) m.box(MT_WOOD, {-.9f, T, -1.6f}, {.9f, T + 1.1f, .6f}, 2, 8);   // teatina: la claraboya de madera de las casas limenas
}
static void republicano(Mesher& m, const Building& b, bool near) {
  const float W = b.w_, D = b.d_, y = b.y, H = buildingHeight(b), T = y + H;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y - 5, T};
  static const Mt V[6] = {MT_FLAT0, MT_FLAT1, MT_FLAT0, MT_FLAT2, MT_FLAT1, MT_FLAT2};
  Look l{};
  l.wall = V[(b.look & 7) % 6], l.bay = 12.8f, l.story = 15.6f;
  const Mt w = colorCentro(b);
  m.street = y;
  for (int s = 0; s < 4; ++s) {
    const Face f = faceOf(m, k, s);
    f.plain(w, 0, footing(f, b, y), f.w, y + 4.3f, 0);
    windows(f, l, y, y + 4.3f, T, (float)(b.seed & 3) * .25f);
  }
  flatRoof(m, k, MT_ROOF);
  for (int s = 0; s < 4; s += near ? 1 : 2) {      // cornisas: sobre los portales, bajo el ultimo piso y el remate
    const Face f = faceOf(m, k, s);
    f.slab(MT_WHITE, -.3f, T - .1f, f.w + .3f, T + .55f, 0, .5f, false), f.slab(MT_WHITE, 0, y + 4.1f, f.w, y + 4.45f, 0, .3f, false);
    if (b.floors > 3) f.slab(MT_WHITE, 0, T - 3.95f, f.w, T - 3.7f, 0, .22f, false, false);
  }
  const Face f = faceOf(m, k, 0);
  const int n = std::max(2, (int)roundf(f.w / 4.2f));   // portales: pilares claros y, detras, las tiendas
  for (int i = 0; i < n; ++i) {
    const float a = f.w * (float)i / (float)n, c = f.w * (float)(i + 1) / (float)n;
    const uint32_t q = hash(b.seed, (uint32_t)i + 31);
    const float u = (float)(q & 3) * .25f, v = (float)(q >> 2 & 1) * .5f;
    f.rect(MT_SHOP, a + .45f, y + .08f, c - .45f, y + 3.35f, .04f, {u + .004f, v + .012f}, {u + .246f, v + .488f});
    f.slab(MT_WHITE, a - .02f, y, a + .5f, T - .1f, 0, .18f, near, false);
  }
  f.slab(MT_WHITE, f.w - .5f, y, f.w, T - .1f, 0, .18f, near, false);
  if (near) { f.slab(MT_WHITE, f.w * .12f, y + 4.45f, f.w * .88f, y + 4.6f, 0, 1.0f); f.rect(MT_REJA, f.w * .12f, y + 4.6f, f.w * .88f, y + 5.5f, .96f, {0, .5f}, {f.w * .38f, 1}); }
}
static void torre(Mesher& m, const Box& k, float y, Mt w, bool near) {   // campanario: vanos oscuros, cornisas y media naranja con su cruz
  const float T = k.y1, hx = (k.x1 - k.x0) / 2, hz = (k.z1 - k.z0) / 2, cx = (k.x0 + k.x1) / 2, cz = (k.z0 + k.z1) / 2, h = (T - y) * .30f;
  for (int s = 0; s < 4; ++s) {
    const Face f = faceOf(m, k, s);
    f.rect(MT_DARK, f.w * .28f, T - h, f.w * .72f, T - h * .22f, .04f, {}, {});
    f.slab(MT_WHITE, -.2f, T - .2f, f.w + .2f, T + .35f, 0, .35f, false), f.slab(MT_WHITE, 0, T - h * 1.28f, f.w, T - h * 1.12f, 0, .25f, false, false);
  }
  const float r0 = minF2(hx, hz) * .78f, t0 = T + .35f, H1 = r0 * 1.1f;
  m.box(w, {cx - r0, T, cz - r0}, {cx + r0, t0 + r0 * .5f, cz + r0}, 3, 8);
  V3 p0[4], p1[4];
  const float R[3] = {r0 * 1.02f, r0 * .74f, r0 * .16f}, Y[3] = {t0 + r0 * .5f, t0 + r0 * .5f + H1 * .6f, t0 + r0 * .5f + H1};
  for (int q = 0; q < 2; ++q) for (int i = 0; i < 8; ++i) {
    const float a = PI / 4 * (float)i + PI / 8, c = a + PI / 4;
    m.quad(w, {cx + cosF(c) * R[q], Y[q], cz + sinF(c) * R[q]}, {cx + cosF(a) * R[q], Y[q], cz + sinF(a) * R[q]}, {cx + cosF(a) * R[q + 1], Y[q + 1], cz + sinF(a) * R[q + 1]}, {cx + cosF(c) * R[q + 1], Y[q + 1], cz + sinF(c) * R[q + 1]});
  }
  (void)p0, (void)p1;
  m.box(MT_DARK, {cx - .08f, Y[2] - .1f, cz - .08f}, {cx + .08f, Y[2] + 1.9f, cz + .08f}, 0, 8);
  if (near) m.box(MT_DARK, {cx - .5f, Y[2] + 1.1f, cz - .06f}, {cx + .5f, Y[2] + 1.28f, cz + .06f});
}
static void catedral(Mesher& m, const Building& b, bool near) {
  Box q[kMaxBoxes];
  const int n = layout(b, q);
  const float y = b.y;
  const Mt w = colorCentro(b);
  m.street = y;
  for (int i = 0; i < n; ++i) cuerpo(m, b, q[i], w, w, 5);
  if (n < 5) return;
  torre(m, q[0], y, w, near), torre(m, q[1], y, w, near);
  const Face f = faceOf(m, q[2], 0);             // portada de tres calles, en relieve
  const float T = q[2].y1, c = f.w / 2, h = T - y;
  f.rect(MT_DOOR, c - minF2(1.7f, f.w * .14f), y, c + minF2(1.7f, f.w * .14f), y + h * .38f, .06f, {0, 0}, {2, 1});
  for (float a : {.02f, .22f, .36f, .60f, .74f, .94f}) f.slab(MT_WHITE, f.w * a, y, f.w * (a + .04f), y + h * .84f, 0, .35f, near, false);
  f.slab(MT_WHITE, 0, y + h * .44f, f.w, y + h * .49f, 0, .5f, false), f.slab(MT_WHITE, 0, y + h * .84f, f.w, y + h * .9f, 0, .55f, false);
  f.rect(MT_DARK, c - f.w * .07f, y + h * .56f, c + f.w * .07f, y + h * .76f, .06f, {}, {});
  if (f.w > 9) for (float a : {.13f, .87f}) f.rect(MT_DOOR, f.w * a - 1.1f, y, f.w * a + 1.1f, y + h * .28f, .06f, {0, 0}, {2, 1});
  const uint8_t ao[3] = {240, 240, 230};
  m.tri(w, f.at(f.w * .2f, T, 0), f.at(f.w * .8f, T, 0), f.at(c, T + h * .16f, 0), ao);
  // Cupula del crucero
  const Box& k = q[4];
  const float r0 = (k.x1 - k.x0) * .42f, cz = mix(k.z0, k.z1, .38f);
  for (int i = 0; i < 8; ++i) {
    const float a = PI / 4 * (float)i, e = a + PI / 4;
    for (int l = 0; l < 2; ++l) { const float ra = r0 * (l ? .72f : 1), rb = r0 * (l ? .1f : .72f), ya = k.y1 + r0 * (l ? .62f : 0), yb = k.y1 + r0 * (l ? .95f : .62f); m.quad(MT_WHITE, {cosF(e) * ra, ya, cz + sinF(e) * ra}, {cosF(a) * ra, ya, cz + sinF(a) * ra}, {cosF(a) * rb, yb, cz + sinF(a) * rb}, {cosF(e) * rb, yb, cz + sinF(e) * rb}); }
  }
  f.slab(MT_BASE, -1, y - .4f, f.w + 1, y + .32f, 0, 2.4f);   // atrio
}
static void palacio(Mesher& m, const Building& b, bool near) {
  const float W = b.w_, D = b.d_, y = b.y, H = buildingHeight(b), T = y + H;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y - 5, T};
  const Mt w = colorCentro(b);
  m.street = y;
  cuerpo(m, b, k, w, w, 5);
  const float P = H / (float)std::max<int>(1, b.floors);
  for (int s = 0; s < 4; ++s) {
    const Face f = faceOf(m, k, s);
    f.plain(MT_GREY, 0, y, f.w, y + 1.1f, .04f, 3);
    f.slab(MT_WHITE, -.35f, T - .15f, f.w + .35f, T + .85f, 0, .6f, false);
    for (int l = 1; l < b.floors; ++l) f.slab(MT_WHITE, 0, y + P * (float)l - .15f, f.w, y + P * (float)l + .2f, 0, .28f, false, false);
    const int n = std::min(s ? 9 : 17, std::max(2, (int)(f.w / (s ? 6.5f : 4.6f))));
    for (int i = 0; i < n; ++i) {                // ventanas altas, todas iguales, y pilastras entre ellas
      const float a = f.w * ((float)i + .5f) / (float)n;
      if (!s && fabsf(a - f.w / 2) < f.w * .12f) continue;
      for (int l = 0; l < b.floors; ++l) f.rect(MT_GLASS2, a - .8f, y + P * (float)l + 1.2f, a + .8f, y + P * (float)l + P - .8f, .04f, {0, .2f}, {.125f, .8f});
      if (!s && near) f.slab(MT_WHITE, f.w * (float)i / (float)n - .2f, y + 1.1f, f.w * (float)i / (float)n + .2f, T - .15f, 0, .2f, true, false);
    }
  }
  // Cuerpo central: portico de columnas, fronton y asta
  const Face f = faceOf(m, k, 0);
  const float c = f.w / 2, h = f.w * .12f, v = 1.6f;
  for (int i = 0; i < 6; ++i) { const float a = c - h + 2 * h * (float)i / 5; const V3 p = f.at(a, y, v - .45f); m.box(MT_WHITE, {p.x - .42f, y, p.z - .42f}, {p.x + .42f, T - .6f, p.z + .42f}, 3, 12); }
  f.slab(MT_WHITE, c - h - .9f, T - .6f, c + h + .9f, T + .9f, 0, v + .3f), f.slab(MT_BASE, c - h - 1.6f, y - .3f, c + h + 1.6f, y + .45f, 0, v + 1.2f);
  f.rect(MT_DOOR, c - 1.6f, y + .45f, c + 1.6f, y + P - .4f, .06f, {0, 0}, {2, 1});
  const uint8_t ao[3] = {240, 240, 230};
  m.tri(MT_WHITE, f.at(c - h - .9f, T + .9f, v + .3f), f.at(c + h + .9f, T + .9f, v + .3f), f.at(c, T + .9f + h * .34f, v + .3f), ao);
  const V3 a = f.at(c, T + .9f, .4f);
  m.box(MT_STEEL, {a.x - .07f, a.y, a.z - .07f}, {a.x + .07f, a.y + 8, a.z + .07f}, 0, 8);
  m.quad(MT_WALL3, {a.x + .07f, a.y + 6.2f, a.z}, {a.x + .9f, a.y + 6.2f, a.z}, {a.x + .9f, a.y + 7.8f, a.z}, {a.x + .07f, a.y + 7.8f, a.z}), m.quad(MT_WHITE, {a.x + .9f, a.y + 6.2f, a.z}, {a.x + 1.7f, a.y + 6.2f, a.z}, {a.x + 1.7f, a.y + 7.8f, a.z}, {a.x + .9f, a.y + 7.8f, a.z}), m.quad(MT_WALL3, {a.x + 1.7f, a.y + 6.2f, a.z}, {a.x + 2.5f, a.y + 6.2f, a.z}, {a.x + 2.5f, a.y + 7.8f, a.z}, {a.x + 1.7f, a.y + 7.8f, a.z});   // la bandera
  if (w == MT_WALL4) { balcon(f, f.w * .05f, f.w * .33f, y + P + .3f, near), balcon(f, f.w * .67f, f.w * .95f, y + P + .3f, near); }   // los dos grandes balcones del Palacio Municipal
}
static void acho(Mesher& m, const Building& b, bool near) {   // plaza de toros: el anillo, sus tendidos y el ruedo
  const float R = b.w_ / 2, r0 = R - 13, y = b.y, H = buildingHeight(b), T = y + H;
  const Mt w = colorCentro(b);
  constexpr int N = 24;
  m.street = y;
  auto p = [&](int i, float r, float h) { const float a = 2 * PI * ((float)i + .5f) / N; return V3{sinF(a) * r, h, cosF(a) * r}; };
  for (int i = 0; i < N; ++i) {
    const int j = i + 1;
    const bool puerta = i == N - 1;              // delante, hacia la alameda
    const float l = 2 * PI * R / N / 4;
    m.quad(w, p(i, R, puerta ? y + 4.2f : y - 3), p(j, R, puerta ? y + 4.2f : y - 3), p(j, R, T), p(i, R, T), {0, (T - y) / 4}, {l, (T - y) / 4}, {l, 0}, {0, 0});
    m.quad(MT_WHITE, p(i, R + .25f, T - .5f), p(j, R + .25f, T - .5f), p(j, R + .25f, T), p(i, R + .25f, T)), m.quad(MT_TILES, p(i, R + .3f, T), p(j, R + .3f, T), p(j, R - 4.5f, T + 1.4f), p(i, R - 4.5f, T + 1.4f), {0, 1.5f}, {3.6f, 1.5f}, {3.3f, 0}, {.3f, 0});
    m.quad(w, p(j, R - 4.5f, T - 2.2f), p(i, R - 4.5f, T - 2.2f), p(i, R - 4.5f, T + 1.4f), p(j, R - 4.5f, T + 1.4f));
    if (!puerta) m.quad(MT_STEPS, p(j, r0, y + 2), p(i, r0, y + 2), p(i, R - 4.5f, T - 2.2f), p(j, R - 4.5f, T - 2.2f), {0, 0}, {1, 0}, {1, 9}, {0, 9}), m.quad(MT_WALL3, p(j, r0, y - .5f), p(i, r0, y - .5f), p(i, r0, y + 2), p(j, r0, y + 2));
    else for (int q : {i, j}) { const V3 A = p(q, R, y - .5f), B = p(q, r0, y - .5f), C = p(q, r0, y + 2), E = p(q, R, T - 2.2f); if (q == i) m.quad(w, A, B, C, E); else m.quad(w, B, A, E, C); }
    m.quad(MT_SAND, {0, y + .2f, 0}, p(i, r0, y + .2f), p(j, r0, y + .2f), p(j, r0, y + .2f), {0, 0}, {1.4f, 0}, {1.4f, 1.4f}, {0, 1.4f});
    if (!puerta) { const V3 a = p(i, R + .05f, 0), c = p(j, R + .05f, 0); auto q = [&](float t, float h) { const V3 v = lerp(a, c, t); return V3{v.x, y + h, v.z}; }; m.quad(MT_DARK, q(.34f, 5.6f), q(.66f, 5.6f), q(.66f, 8.0f), q(.34f, 8.0f)); if (near) m.quad(MT_WHITE, q(.04f, 4.3f), q(.96f, 4.3f), q(.96f, 4.65f), q(.04f, 4.65f)); }
  }
}
static void galeria(Mesher& m, const Building& b, bool near) {   // Gamarra: todo escaparate y letrero, piso sobre piso
  const float W = b.w_, D = b.d_, y = b.y, H = buildingHeight(b), T = y + H, P = 3.3f;
  const Box k{-W / 2, -D / 2, W / 2, D / 2, y - 5, T};
  const Mt w = colorCentro(b);
  m.street = y;
  cuerpo(m, b, k, w, b.seed & 1 ? w : MT_BRUTO2);
  const Face f = faceOf(m, k, 0);
  shopfront(f, b, y, 3.9f, near, 5);
  for (int l = 1; l < b.floors; ++l) {
    const uint32_t q = hash(b.seed, (uint32_t)l + 77);
    const float h = y + P * (float)l + .55f;
    f.plain((Mt)(MT_GLASS0 + (q & 1)), .35f, h + .75f, f.w - .35f, h + P - .25f, .04f, 4);
    if (q >> 3 & 3) f.sign((int)(q >> 8 & 63), f.w * .08f, h + .02f, f.w * .92f, h + .68f, .08f); else f.plain((Mt)(MT_AWN0 + (q >> 5 & 3)), .35f, h + .05f, f.w - .35f, h + .65f, .06f);
  }
  if (!near) return;
  for (float a : {.0f, f.w - .3f}) f.slab(MT_WHITE, a, y, a + .3f, T, 0, .16f, true, false);
  parapet(m, k, MT_WHITE, .9f, .15f);
  m.box(MT_TANQUE, {-W * .3f, T, -D * .2f}, {-W * .3f + 1.3f, T + 1.6f, -D * .2f + 1.3f}, 0, 8);
}
// Monumentos de las plazas y la cruz del cerro. Sitio: dato abierto; forma a grandes rasgos y altura estimada. look: 0 columna, 1 ecuestre, 2 cruz, 3 fuente
static void monumento(Mesher& m, const Building& b, bool near) {
  const float y = b.y, H = buildingHeight(b), w = minF2(b.w_, b.d_) / 2;
  m.street = y;
  auto anillo = [&](Mt t, float r0, float h0, float r1, float h1, int n = 8) {   // tronco de cono
    for (int i = 0; i < n; ++i) { const float a = 2 * PI * (float)i / (float)n, c = 2 * PI * (float)(i + 1) / (float)n; m.quad(t, {sinF(a) * r0, y + h0, cosF(a) * r0}, {sinF(c) * r0, y + h0, cosF(c) * r0}, {sinF(c) * r1, y + h1, cosF(c) * r1}, {sinF(a) * r1, y + h1, cosF(a) * r1}, {0, (h1 - h0) / 2}, {1, (h1 - h0) / 2}, {1, 0}, {0, 0}); }
  };
  auto caja = [&](Mt t, float u, float h0, float h1, float v = 0) { m.box(t, {-u, y + h0, -(v > 0 ? v : u)}, {u, y + h1, v > 0 ? v : u}, 2, 8); };
  if (b.look == 3) {                             // la fuente de bronce de la Plaza Mayor: pila de piedra, dos tazas y el angel de la fama
    anillo(MT_BASE, w, -1, w, .75f, 12), anillo(MT_BASE, w, .75f, w - .5f, .75f, 12), anillo(MT_WATER, w - .5f, .55f, .1f, .55f, 12);
    anillo(MT_DARK, .7f, .5f, .35f, H * .36f), anillo(MT_DARK, .4f, H * .34f, 2.1f, H * .40f, 10), anillo(MT_WATER, 2.1f, H * .40f, .2f, H * .40f, 10);
    anillo(MT_DARK, .32f, H * .40f, .24f, H * .66f), anillo(MT_DARK, .3f, H * .64f, 1.2f, H * .69f, 10), anillo(MT_WATER, 1.2f, H * .69f, .1f, H * .69f, 10);
    anillo(MT_DARK, .2f, H * .69f, .26f, H * .84f, 6), anillo(MT_DARK, .26f, H * .84f, .05f, H, 6);
    if (near) for (int i = 0; i < 4; ++i) { const float a = PI / 4 + PI / 2 * (float)i, c = cosF(a) * (w - 1.2f), s = sinF(a) * (w - 1.2f); m.box(MT_DARK, {s - .22f, y + .5f, c - .22f}, {s + .22f, y + 1.5f, c + .22f}, 0, 8); }
    return;
  }
  for (int i = 0; i < 3; ++i) caja(MT_BASE, w - .7f * (float)i, i ? .35f * (float)i : -2.f, .35f * (float)(i + 1));   // gradas
  if (b.look == 2) {                             // cruz del cerro San Cristobal, con sus luces
    caja(MT_WHITE, w * .55f, 1, 4);
    const float h = H * .66f;
    caja(MT_GREY, .9f, 4, H), m.box(MT_GREY, {-H * .24f, y + h, -.8f}, {H * .24f, y + h + 1.8f, .8f}, 2);
    for (float s : {.92f, -.92f}) for (float q = 5; q < H; q += 2.4f) { const float d = .3f; if (s > 0) m.quad(MT_LAMP, {-d, y + q, s}, {d, y + q, s}, {d, y + q + .6f, s}, {-d, y + q + .6f, s}); else m.quad(MT_LAMP, {d, y + q, s}, {-d, y + q, s}, {-d, y + q + .6f, s}, {d, y + q + .6f, s}); }
    return;
  }
  const bool caballo = b.look == 1;
  const float p = caballo ? H * .62f : 5.f;
  if (caballo) caja(MT_WHITE, 1.5f, 1, p, 2.4f), caja(MT_BASE, 1.75f, p - .5f, p, 2.65f), caja(MT_BASE, 2.1f, 1, 2.1f, 3.f);
  else caja(MT_WHITE, w * .42f, 1, p), caja(MT_BASE, w * .5f, p - .5f, p);
  if (caballo) {                                 // el jinete de bronce
    const float h = H - p, k = h / 4.2f;
    for (float x : {-.42f, .42f}) for (float z : {-1.25f, 1.1f}) m.box(MT_DARK, {x * k - .13f, y + p, z * k - .13f}, {x * k + .13f, y + p + 1.35f * k, z * k + .13f}, 0, 8 | 4);
    m.box(MT_DARK, {-.52f * k, y + p + 1.3f * k, -1.45f * k}, {.52f * k, y + p + 2.25f * k, 1.4f * k}), m.box(MT_DARK, {-.26f * k, y + p + 2 * k, 1.15f * k}, {.26f * k, y + p + 3.1f * k, 1.75f * k}), m.box(MT_DARK, {-.22f * k, y + p + 2.7f * k, 1.6f * k}, {.22f * k, y + p + 3.15f * k, 2.35f * k});
    m.box(MT_DARK, {-.34f * k, y + p + 2.2f * k, -.35f * k}, {.34f * k, y + p + 3.5f * k, .25f * k}), m.box(MT_DARK, {-.2f * k, y + p + 3.5f * k, -.22f * k}, {.2f * k, y + H, .2f * k}), m.box(MT_DARK, {.3f * k, y + p + 2.9f * k, 0}, {.5f * k, y + p + 3.2f * k, .95f * k});
    return;
  }
  anillo(MT_WHITE, 1.05f, p, .85f, H - 4.2f, near ? 10 : 6), caja(MT_BASE, 1.25f, H - 4.3f, H - 3.7f);   // columna con su Victoria de bronce
  anillo(MT_DARK, .5f, H - 3.7f, .3f, H - 1, 6), anillo(MT_DARK, .3f, H - 1, .05f, H - .2f, 6);
  for (float s : {-1.f, 1.f}) m.quad(MT_DARK, {s * .2f, y + H - 2.6f, -.05f}, {s * 1.3f, y + H - 1.6f, -.25f}, {s * 1.4f, y + H - .6f, -.25f}, {s * .2f, y + H - 1.3f, -.05f}), m.quad(MT_DARK, {s * .2f, y + H - 1.3f, -.05f}, {s * 1.4f, y + H - .6f, -.25f}, {s * 1.3f, y + H - 1.6f, -.25f}, {s * .2f, y + H - 2.6f, -.05f});
  if (near) for (int i = 0; i < 4; ++i) { const float a = PI / 2 * (float)i, c = cosF(a) * w * .62f, s = sinF(a) * w * .62f; m.box(MT_DARK, {s - .35f, y + 1, c - .35f}, {s + .35f, y + 3, c + .35f}, 0, 8); }
}
float chunkY(int sub) { return floorf(mundo->terrain(((float)(sub % kSectorsX) + .5f) * kSectorSize, ((float)(sub / kSectorsX) + .5f) * kSectorSize)); }
int groupHouses(int sub, int g, int* out, int max) {
  const int big = Mundo::bigOf(sub), p = mundo->pageOf(big), q = Mundo::inBig(sub);
  if (p < 0) return 0;
  const Page& P = mundo->slot(p);
  const int gx = q % 4 * 3 + g % 3, gz = q / 4 * 3 + g / 3;
  int n = 0;
  for (int k = P.casaOf[q]; k < P.casaOf[q + 1] && n < max; ++k) {
    const PCasa& c = P.casa[k];
    if (std::min(kGrupos - 1, std::max(0, (int)((float)c.x * (1 / 64.f) / kGrupo))) == gx && std::min(kGrupos - 1, std::max(0, (int)((float)c.z * (1 / 64.f) / kGrupo))) == gz) out[n++] = Mundo::casaId(p, k);
  }
  return n;
}
void buildGroup(Mesher& m, int sub, int g, V3 at, int lod) {
  int id[160];
  const int n = groupHouses(sub, g, id, 160);
  for (int i = 0; i < n; ++i) {
    const Building b = mundo->casa(id[i]);
    m.frame(b, at), m.shade = 1;
    if (b.style == Style::Casa) casaMid(m, b, lod == 0);
    else if (b.style == Style::Precaria) precaria(m, b, lod == 0);
    else if (b.style == Style::Estacion) estacion(m, b, lod == 0);
    else if (b.style == Style::Muro) muro(m, b, lod == 0);
    else if (b.style == Style::Templo) templo(m, b, lod == 0);
    else if (b.style == Style::Casona) casona(m, b, lod == 0);
    else if (b.style == Style::Republicano) republicano(m, b, lod == 0);
    else if (b.style == Style::Catedral) catedral(m, b, lod == 0);
    else if (b.style == Style::Palacio) palacio(m, b, lod == 0);
    else if (b.style == Style::Acho) acho(m, b, lod == 0);
    else if (b.style == Style::Galeria) galeria(m, b, lod == 0);
    else if (b.style == Style::Monumento) monumento(m, b, lod == 0);
    else buildBuilding(m, b, lod);
  }
}

// ---- Lejos ----------------------------------------------------------------------------------------------------------------
static Mt farMat(uint8_t g, float slope) {
  switch (g) {
    case G_ROCK: return MT_ROCK;
    case G_WILD: case G_LIMIT: return slope > .55f ? MT_ROCK : MT_FIELD;
    case G_SAND: return MT_SAND;
    case G_WATER: return MT_WATER;
    case G_PARK: case G_FOREST: return MT_PARK;
    case G_ROAD: case G_CROSS: case G_RURAL: return MT_ASPHALT;
    case G_PLAZA: case G_SIDEWALK: case G_CONCRETE: case G_PITCH: return MT_CONCRETE;
    default: return MT_YARD;
  }
}
void buildFar(Mesher& m, int sub, V3 at) {
  const Lejana* l = mundo->lejana(Mundo::bigOf(sub));
  if (!l) return;
  const int q = Mundo::inBig(sub), I = q % 4 * 3, J = q / 4 * 3;
  constexpr float F = Mundo::kFar;
  m.junto = true;
  // Primero las casas y las avenidas, y al final el cerro. A 400 m un escalon de profundidad son 6 m y a 600, 14 (16 bits para todo el alcance): una casa y la ladera que
  // tiene detras caen en el mismo, y gana lo que se pinta antes. Con el cerro delante en la cola, la ladera se comia las casas y las calles que tiene al pie
  // Masas: cada una son varias casas pegadas, a su altura media. Sin suelo ni trasera: cuatro lados y techo
  for (int k = 0; k < l->nmasa; ++k) {
    const PMasa& q2 = l->masa[k];
    const float x = (float)q2.x * (1 / 64.f), z = (float)q2.z * (1 / 64.f);
    if ((int)(x / kSectorSize) != q % 4 || (int)(z / kSectorSize) != q / 4) continue;
    Building b{};
    const float a = (float)q2.yaw * (2 * PI / 65536);
    b.x = at.x + x - (float)(q % 4) * kSectorSize, b.z = at.z + z - (float)(q / 4) * kSectorSize, b.y = (float)q2.y * .125f, b.c = cosF(a), b.s = sinF(a), b.w_ = (float)q2.w2 * .5f, b.d_ = (float)q2.d2 * .5f;
    const float H = (float)q2.h4 * .25f, y0 = minF2(b.y - 3, mundo->farTerrain(b.x, b.z) - 2.5f), y1 = b.y + H, W = b.w_, D = b.d_;
    const int look = q2.look & 3, s = q2.look >> 2;
    const Mt w = look == 3 ? (Mt)(MT_PREC0 + s % 3) : look == 0 ? (Mt)(MT_LADR0 + (s & 1)) : (Mt)(MT_CASA0 + (s & 7)), e = look == 3 ? w : look == 1 ? (Mt)(MT_PINT0 + (s & 7)) : (Mt)(MT_BRUTO + (s & 1));
    m.frame(b, at), m.street = b.y;
    const Box c{-W / 2, -D / 2, W / 2, D / 2, y0, y1};
    const float v = look == 3 ? 1 : (y1 - y0) / 11.f;
    for (int i = 0; i < 4; ++i) { const Face f = faceOf(m, c, i); if (i & 1 && look != 3) f.plain(e, 0, y0, f.w, y1, 0, 5); else f.rect(w, 0, y0, f.w, y1, 0, {0, 0}, {maxF2(1, roundf(f.w / 3.2f)) / 4, v}); }
    m.quad(look == 3 ? MT_CALAMINA : MT_ROOF, {c.x0, y1, c.z1}, {c.x1, y1, c.z1}, {c.x1, y1, c.z0}, {c.x0, y1, c.z0}, {0, D / 8}, {W / 8, D / 8}, {W / 8, 0}, {0, 0});
  }
  // Avenidas: la pagina las trae a su cota, y el relieve lejano pasa siempre por debajo (mundo.py, relieve_lejano)
  m.frame(Building{0, 0, 0, 1, 0}, {});
  m.street = -1e6f;
  for (int k = 0; k < l->nvia; ++k) {
    const PVia& e = l->via[k];
    const float mx = (float)(e.x0 + e.x1) * (.5f / 64), mz = (float)(e.z0 + e.z1) * (.5f / 64), ox = (float)(q % 4) * kSectorSize, oz = (float)(q / 4) * kSectorSize;
    if (mx < ox || mz < oz || mx >= ox + kSectorSize || mz >= oz + kSectorSize) continue;
    const V3 a{(float)e.x0 * (1 / 64.f) - ox, (float)e.y0 * .125f + .05f - at.y, (float)e.z0 * (1 / 64.f) - oz}, b{(float)e.x1 * (1 / 64.f) - ox, (float)e.y1 * .125f + .05f - at.y, (float)e.z1 * (1 / 64.f) - oz};
    const V3 f = norm(V3{b.x - a.x, 0, b.z - a.z}) * 1.f, r = V3{f.z, 0, -f.x} * ((float)e.hw8 * .125f), x = f * .4f;
    const float n = len(b - a) / 16;
    static const uint8_t O[4] = {240, 240, 240, 240};
    const V2 T[4] = {{0, 0}, {1, 0}, {1, n}, {0, n}};
    m.quad(e.firme == 0 ? MT_AVENUE : e.firme == 1 ? MT_STREET : MT_RURAL, a + r - x, a - r - x, b - r + x, b + r + x, T, O);
  }
  m.cola = true;
  auto P = [&](int i, int j) { return V3{(float)i * F, (float)l->h[(J + j) * kFarH + I + i] * .125f - .5f - at.y, (float)j * F}; };
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) {
      const V3 a = P(i, j + 1), b = P(i + 1, j + 1), c = P(i + 1, j), d = P(i, j);
      const float lo = minF2(minF2(a.y, b.y), minF2(c.y, d.y)), hi = maxF2(maxF2(a.y, b.y), maxF2(c.y, d.y));
      const V3 n = norm(cross(b - a, d - a) + cross(d - c, b - c));
      const Mt t = farMat(l->g[(J + j) * kFarG + I + i], (hi - lo) / F);
      const auto ao = (uint8_t)clampf(128 + 122 * n.y, 90, 255);
      const uint8_t A[4] = {ao, ao, ao, ao};
      const float k = 3, u = (float)i, w = (float)j;
      const V2 Q[4] = {{u * k, w * k + k}, {u * k + k, w * k + k}, {u * k + k, w * k}, {u * k, w * k}}, t1[4] = {Q[0], Q[1], Q[2], Q[2]}, t2[4] = {Q[0], Q[2], Q[3], Q[3]};
      if (fabsf(a.y + c.y - b.y - d.y) < .8f) m.quad(t, a, b, c, d, Q, A);
      else m.quad(t, a, b, c, c, t1, A), m.quad(t, a, c, d, d, t2, A);
    }
  m.cola = false;
  m.frame(Building{0, 0, 0, 1, 0}, {});
  viaducto(m, sub, at, false);
}

// ---- Suelo de cerca ----------------------------------------------------------------------------------------------------------
// Casillas de ciudad que ni el pavimento ni el relieve cubren. `have`: un bit por casilla de 2,25 m, las que ya tienen suelo. Van un poco por debajo: en los
// bordes manda lo que ya hay
static void missing(Mesher& m, int sub, uint64_t have[52], V3 at) {
  const Page* S = mundo->page(Mundo::bigOf(sub));
  if (!S) return;
  const int q = Mundo::inBig(sub);
  const float X = at.x, Z = at.z, ox = X - S->X, oz = Z - S->Z;
  for (uint32_t i = S->partOf[q]; i < S->partOf[q + 1]; ++i) {
    const GroundPart& p = S->part[i];
    if (p.wall) continue;
    for (int t = 0; t < p.nt; ++t) {
      float x[3], z[3];
      for (int k = 0; k < 3; ++k) { const GroundPos& g = S->gv[p.vofs + S->idx[p.iofs + (uint32_t)(t * 3 + k)]]; x[k] = ((float)g.x * (1 / 64.f) - ox) / kCell, z[k] = ((float)g.z * (1 / 64.f) - oz) / kCell; }
      const float a = (x[1] - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (z[1] - z[0]), s = a < 0 ? -1.f : 1.f;
      if (a * s < 1e-4f) continue;
      const int i0 = std::max(0, (int)(minF2(x[0], minF2(x[1], x[2])) - .5f)), i1 = std::min(51, (int)maxF2(x[0], maxF2(x[1], x[2]))), j0 = std::max(0, (int)(minF2(z[0], minF2(z[1], z[2])) - .5f)), j1 = std::min(51, (int)maxF2(z[0], maxF2(z[1], z[2])));
      for (int j = j0; j <= j1; ++j)
        for (int c = i0; c <= i1; ++c) {          // el centro de la casilla, dentro o en el borde
          const float u = (float)c + .5f, v = (float)j + .5f;
          bool in = true;
          for (int k = 0; k < 3 && in; ++k) { const int n = k == 2 ? 0 : k + 1; in = s * ((x[n] - x[k]) * (v - z[k]) - (z[n] - z[k]) * (u - x[k])) >= -.01f; }
          if (in) have[j] |= 1ull << c;
        }
    }
  }
  uint8_t kind[52][52];
  for (int j = 0; j < 52; ++j) for (int i = 0; i < 52; ++i) {
    const uint8_t g = mundo->cell(X + ((float)i + .5f) * kCell, Z + ((float)j + .5f) * kCell);
    kind[j][i] = have[j] >> i & 1 || g == G_WATER || g == G_BUILDING ? 255 : g;
  }
  const uint8_t A[4] = {240, 240, 240, 240};
  for (int j = 0; j < 52; ++j)
    for (int i = 0; i < 52; ++i) {
      const uint8_t g = kind[j][i];
      if (g == 255) continue;
      int w = 1, h = 1;                           // hasta 18 m de lado: con eso el relieve sigue siendo un plano
      while (w < 8 && i + w < 52 && kind[j][i + w] == g) ++w;
      for (bool ok = true; ok && h < 8 && j + h < 52; h += ok) for (int c = 0; c < w && ok; ++c) ok = kind[j + h][i + c] == g;
      for (int b = 0; b < h; ++b) for (int c = 0; c < w; ++c) kind[j + b][i + c] = 255;
      if (w * h < 4) continue;                    // rendijas entre piezas: no se notan
      const Mt t = g == G_SIDEWALK ? MT_SIDEWALK : g == G_PLAZA ? MT_PLAZA : g == G_PARK ? MT_PARK : g == G_YARD ? MT_YARD : g == G_CONCRETE || g == G_PITCH ? MT_CONCRETE : g == G_SAND ? MT_SAND : g == G_ROCK ? MT_ROCK : g == G_WILD || g == G_LIMIT ? MT_FIELD : MT_ASPHALT;
      const float rep = t == MT_SIDEWALK ? 4 : t == MT_PLAZA ? 7 : t == MT_YARD ? 8 : t == MT_ASPHALT ? 10 : 9, drop = -.12f - .006f * (float)g;   // cada clase, a su altura: donde se montan no parpadean
      const float e = kCell * .6f, x0 = maxF2(0, (float)i * kCell - e), x1 = minF2(kSectorSize, (float)(i + w) * kCell + e), z0 = maxF2(0, (float)j * kCell - e), z1 = minF2(kSectorSize, (float)(j + h) * kCell + e);
      auto P = [&](float x, float z) { return V3{x, mundo->terrain(X + x, Z + z) + drop - at.y, z}; };
      const V2 q4[4] = {{x0 / rep, z1 / rep}, {x1 / rep, z1 / rep}, {x1 / rep, z0 / rep}, {x0 / rep, z0 / rep}};
      m.quad(t, P(x0, z1), P(x1, z1), P(x1, z0), P(x0, z0), q4, A);
    }
}
void buildLand(Mesher& m, int sub, int step, V3 at) {
  const int I = sub % kSectorsX * 13, J = sub / kSectorsX * 13;
  const float X = at.x, Z = at.z;
  m.street = -1e6f;
  uint64_t have[52] = {};
  // Bajo una calle el relieve va un palmo hundido, porque la calzada se dibuja encima; y el rio, medio metro. Lo que se hunde es el vertice, con lo que pida la casilla
  // mas honda de las cuatro que lo tocan: si se hundiera cada casilla por su cuenta, entre dos quedaria un escalon abierto por el que se ve el cielo
  constexpr int M = 13 + 2;
  struct Casilla { int8_t best = -1; uint16_t hun = 0; } cas[M][M];   // hun: centimetros
  const int nc = (13 + step - 1) / step;         // casillas por lado, mas una de borde
  auto lado = [&](int c) { return c < 0 || c >= nc ? step : std::min(step, 13 - c * step); };
  auto desde = [&](int c) { return c >= nc ? 13 : c * step; };
  bool algo = false;
  auto mira = [&](int ci, int cj) {
    const int i = desde(ci), j = desde(cj), si = lado(ci), sj = lado(cj);
    // Superficie dominante; si todo es ciudad pavimentada no hay nada que dibujar
    int kinds[G_COUNT] = {}, any = 0;
    for (int b = 0; b < 4; ++b) for (int a = 0; a < 4; ++a) {
      const uint8_t g = mundo->cell(X + ((float)i + ((float)a + .5f) * (float)si * .25f) * kHc, Z + ((float)j + ((float)b + .5f) * (float)sj * .25f) * kHc);
      ++kinds[g], any += wild(g) || g == G_RURAL || g == G_WATER;
    }
    if (!any) return;
    int best = -1;
    for (int g : {(int)G_WILD, (int)G_ROCK, (int)G_SAND, (int)G_WATER, (int)G_LIMIT, (int)G_FOREST}) if (kinds[g] && (best < 0 || kinds[g] > kinds[best])) best = g;
    if (best < 0) best = G_WILD;
    const bool calle = kinds[G_ROAD] + kinds[G_RURAL] + kinds[G_CROSS] + kinds[G_SIDEWALK] + kinds[G_YARD] + kinds[G_CONCRETE] + kinds[G_PARK] > 0;
    // A media distancia la casilla es de 18 m y las calles siguen el relieve de 9: donde el terreno se hunde en medio, las dos caras de la casilla pasaban por encima de la
    // pista. Se baja lo que sobresalga, medido con los mismos dos triangulos que se dibujan
    float sobra = 0;
    if (calle && step > 1) {
      const int x0 = I + i, z0 = J + j;
      const float p = mundo->raw(x0, z0), q = mundo->raw(x0 + si, z0), r = mundo->raw(x0, z0 + sj), t = mundo->raw(x0 + si, z0 + sj);
      for (int b = 0; b <= sj; ++b) for (int a = 0; a <= si; ++a) {
        const float u = (float)a / (float)si, v = (float)b / (float)sj;
        sobra = maxF2(sobra, (u + v <= 1 ? p + (q - p) * u + (r - p) * v : t + (r - t) * (1 - u) + (q - t) * (1 - v)) - mundo->raw(x0 + a, z0 + b));
      }
    }
    cas[cj + 1][ci + 1] = {(int8_t)best, (uint16_t)((best == G_WATER ? 50 : calle ? 22 : 0) + minF2(sobra, 40) * 115)}, algo = true;
  };
  for (int j = 0; j < nc; ++j) for (int i = 0; i < nc; ++i) mira(i, j);
  if (algo) for (int k = -1; k <= nc; ++k) { mira(k, -1), mira(k, nc); if (k >= 0 && k < nc) mira(-1, k), mira(nc, k); }
  auto hondo = [&](int ci, int cj) { return .01f * (float)std::max(std::max(cas[cj][ci].hun, cas[cj][ci + 1].hun), std::max(cas[cj + 1][ci].hun, cas[cj + 1][ci + 1].hun)); };   // esquina noroeste de la casilla
  for (int cj = 0; cj < nc; ++cj)
    for (int ci = 0; ci < nc; ++ci) {
      const int best = cas[cj + 1][ci + 1].best;
      if (best < 0) continue;
      const int i = ci * step, j = cj * step, si = lado(ci), sj = lado(cj);
      for (int b = j * 4; b < (j + sj) * 4; ++b) have[b] |= ((1ull << (si * 4)) - 1) << (i * 4);
      auto H = [&](int a, int b) { return mundo->raw(a, b) - at.y - hondo(ci + (a > I + i), cj + (b > J + j)); };
      const V3 a{(float)i * kHc, H(I + i, J + j + sj), (float)(j + sj) * kHc}, b{(float)(i + si) * kHc, H(I + i + si, J + j + sj), (float)(j + sj) * kHc}, c{(float)(i + si) * kHc, H(I + i + si, J + j), (float)j * kHc}, d{(float)i * kHc, H(I + i, J + j), (float)j * kHc};
      const V3 n = norm(cross(b - a, d - a) + cross(d - c, b - c));
      const Mt t = best == G_WATER ? MT_WATER : best == G_ROCK || n.y < .74f ? MT_ROCK : best == G_SAND ? MT_SAND : best == G_FOREST ? MT_WOODS : MT_FIELD;
      auto ao = [&](int p, int q) { const V3 e = norm({mundo->raw(p - 1, q) - mundo->raw(p + 1, q), 18, mundo->raw(p, q - 1) - mundo->raw(p, q + 1)}); return (uint8_t)clampf(128 + 122 * e.y, 80, 255); };
      const uint8_t A[4] = {ao(I + i, J + j + sj), ao(I + i + si, J + j + sj), ao(I + i + si, J + j), ao(I + i, J + j)};
      const float k = t == MT_ROCK ? 1.f : 1.5f, u = (float)(i % 2) * k, w = (float)(j % 2) * k, ku = (float)si * k, kv = (float)sj * k;
      const V2 q[4] = {{u, w + kv}, {u + ku, w + kv}, {u + ku, w}, {u, w}}, t1[4] = {q[0], q[1], q[2], q[2]}, t2[4] = {q[0], q[2], q[3], q[3]};
      const uint8_t A1[4] = {A[0], A[1], A[2], A[2]}, A2[4] = {A[0], A[2], A[3], A[3]};
      // La misma diagonal que usa Mundo::terrain
      if (fabsf(a.y + c.y - b.y - d.y) < .25f) m.quad(t, a, b, c, d, q, A);
      else m.quad(t, a, b, c, c, t1, A1), m.quad(t, a, c, d, d, t2, A2);
    }
  missing(m, sub, have, at);
  viaducto(m, sub, at, true);
}
uint32_t pavingBytes(int sub) {
  const Page* S = mundo->page(Mundo::bigOf(sub));
  const int q = Mundo::inBig(sub);
  uint32_t n = 0;
  if (S) for (uint32_t i = S->partOf[q]; i < S->partOf[q + 1]; ++i) n += S->part[i].nv * (uint32_t)sizeof(PVtx) + (uint32_t)sizeof(Cluster) + S->part[i].nt * 3u;
  return n + 16;
}
uint32_t buildPaving(const MatRef* mat, int sub, uint8_t* out, uint32_t room, Mesh& mesh, V3 at) {
  mesh = Mesh{};
  const int q = Mundo::inBig(sub);
  const Page* S = mundo->page(Mundo::bigOf(sub));
  if (!S) return 0;
  const uint32_t a = S->partOf[q], e = S->partOf[q + 1];
  if (a == e) return 0;
  uint32_t nv = 0, ni = 0;
  for (uint32_t i = a; i < e; ++i) nv += S->part[i].nv, ni += S->part[i].nt * 3u;
  const uint32_t need = nv * (uint32_t)sizeof(PVtx) + (e - a) * (uint32_t)sizeof(Cluster) + ni + 16;
  if (need > room) return 0;
  PVtx* v = (PVtx*)out;
  Cluster* cl = (Cluster*)(out + nv * sizeof(PVtx));
  uint8_t* ix = (uint8_t*)(cl + (e - a));
  constexpr float sc = 1 / 100.f;
  mesh.v = v, mesh.cl = cl, mesh.idx = ix, mesh.scale = sc, mesh.nv = nv, mesh.nidx = ni, mesh.ncl = e - a;
  V3 LO{1e9f, 1e9f, 1e9f}, HI{-1e9f, -1e9f, -1e9f};
  uint32_t vo = 0, io = 0;
  for (uint32_t i = a; i < e; ++i, ++cl) {
    const GroundPart& p = S->part[i];
    const MatRef& m = mat[p.mat];
    *cl = Cluster{};
    cl->tex = m.tex, cl->pal = m.pal, cl->flags = (uint8_t)(m.flags | (p.mat == M_PARAPET ? CF_TWOSIDED : 0)), cl->alpha = m.alpha, cl->flags2 = m.flags2, cl->vofs = vo, cl->iofs = io, cl->nv = p.nv, cl->nt = p.nt, cl->coneSin = 255;
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    const float lift = liftedMat(p.mat) ? kCurb : p.mat == M_STEPS || p.uvofs == 0xFFFF ? 0 : .01f, rep = planar(p.mat);
    // Textura pegada al plano: se cuenta desde una vuelta entera cercana, para que no se salga de los 16 bits
    float u0 = 0, w0 = 0;
    const bool flat = p.uvofs == 0xFFFF;
    if (flat) { const GroundPos& g = S->gv[p.vofs]; u0 = floorf((S->X + (float)g.x * (1 / 64.f)) / rep), w0 = floorf((S->Z + (float)g.z * (1 / 64.f)) / rep); }
    for (int k = 0; k < p.nv; ++k) {
      const GroundPos& g = S->gv[p.vofs + (uint32_t)k];
      const float wx = S->X + (float)g.x * (1 / 64.f), wz = S->Z + (float)g.z * (1 / 64.f), x = wx - at.x, z = wz - at.z;
      float y = mundo->terrainIn(*S, wx, wz) + lift - at.y;
      V3 n{0, 1, 0};
      uint8_t ao = 240;
      if (p.wall) {
        const bool top = k & 1;
        y += p.mat == M_PARAPET ? (top ? .95f : 0) : top ? kCurb : p.mat == M_CURB ? -.03f : -.9f;
        n = {0, .5f, 0}, ao = p.mat == M_CURB && !top ? 170 : 225;
      } else {
        const float hx = mundo->terrainIn(*S, wx - 2, wz) - mundo->terrainIn(*S, wx + 2, wz), hz = mundo->terrainIn(*S, wx, wz - 2) - mundo->terrainIn(*S, wx, wz + 2);
        n = norm(V3{hx, 4, hz});
      }
      lo = {minF2(lo.x, x), minF2(lo.y, y), minF2(lo.z, z)}, hi = {maxF2(hi.x, x), maxF2(hi.y, y), maxF2(hi.z, z)};
      GroundUv t;
      if (flat) t = {(int16_t)clampf((wx / rep - u0) * 1024, -32000, 32000), (int16_t)clampf((wz / rep - w0) * 1024, -32000, 32000)};
      else t = S->uv[p.uvofs + (uint32_t)k];
      v[vo + (uint32_t)k] = {(int16_t)clampf(x / sc, -32000, 32000), (int16_t)clampf(y / sc, -32000, 32000), (int16_t)clampf(z / sc, -32000, 32000), (int8_t)(n.x * 127), (int8_t)(n.y * 127), (int8_t)(n.z * 127), ao, t.u, t.v, 0, 255};
    }
    memcpy(ix + io, S->idx + p.iofs, p.nt * 3u);
    cuadra(*cl, v + vo, ix + io, sc, 12);
    const V3 c = (lo + hi) * .5f;
    cl->cx = c.x, cl->cy = c.y, cl->cz = c.z, cl->r = len(hi - c) + .05f;
    LO = {minF2(LO.x, lo.x), minF2(LO.y, lo.y), minF2(LO.z, lo.z)}, HI = {maxF2(HI.x, hi.x), maxF2(HI.y, hi.y), maxF2(HI.z, hi.z)};
    vo += p.nv, io += p.nt * 3u;
  }
  mesh.bound.c = (LO + HI) * .5f, mesh.bound.r = len(HI - mesh.bound.c) + .05f;
  return (need + 15) & ~15u;
}
}  // namespace vi
