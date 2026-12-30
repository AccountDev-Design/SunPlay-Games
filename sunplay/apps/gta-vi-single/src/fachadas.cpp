#include "fachadas.h"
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
  q.p[0] = a, q.p[1] = b, q.p[2] = c, q.p[3] = d, q.mt = (uint8_t)m;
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
  auto key = [&](uint16_t i) { const Q& q = q_[i]; return (uint32_t)(q.mt < MT_SHOP) << 27 | (uint32_t)(q.mt == MT_HIGHWAY ? 0 : q.mt == MT_RAMP ? 1 : q.mt + 2) << 19 | (uint32_t)(per[q.mt] >= 14 ? q.face : 7) << 16 | i; };
  std::sort(order_, order_ + n_, [&](uint16_t a, uint16_t b) { return key(a) < key(b); });
  V3 lo = q_[0].p[0], hi = lo;
  for (int i = 0; i < n_; ++i)
    for (const V3& p : q_[i].p) lo = {minF2(lo.x, p.x), minF2(lo.y, p.y), minF2(lo.z, p.z)}, hi = {maxF2(hi.x, p.x), maxF2(hi.y, p.y), maxF2(hi.z, p.z)};
  const float ext = maxF2(maxF2(maxF2(fabsf(lo.x), fabsf(hi.x)), maxF2(fabsf(lo.y), fabsf(hi.y))), maxF2(fabsf(lo.z), fabsf(hi.z)));
  const float sc = ext * 1.001f / 32767, inv = 1 / sc;
  auto group = [&](int i) { return key(order_[i]) >> 16; };
  int ncl = 0;
  for (int i = 0; i < n_;) {
    int e = i;
    while (e < n_ && group(e) == group(i) && e - i < 48) ++e;
    ++ncl, i = e;
  }
  const uint32_t need = (uint32_t)(n_ * 4 * (int)sizeof(PVtx) + ncl * (int)sizeof(Cluster) + n_ * 6 + 16);
  if (need > room) return 0;
  PVtx* v = (PVtx*)out;
  Cluster* cl = (Cluster*)(out + (size_t)n_ * 4 * sizeof(PVtx));
  uint8_t* ix = (uint8_t*)(cl + ncl);
  mesh.v = v, mesh.cl = cl, mesh.idx = ix, mesh.scale = sc;
  uint32_t nv = 0, ni = 0;
  int k = 0;
  for (int i = 0; i < n_; ++k) {
    int e = i;
    while (e < n_ && group(e) == group(i) && e - i < 48) ++e;
    Cluster& c = cl[k];
    const MatRef& m = mat_[q_[order_[i]].mt];
    c = Cluster{};
    c.tex = m.tex, c.pal = m.pal, c.flags = m.flags, c.alpha = m.alpha, c.flags2 = m.flags2, c.vofs = nv, c.iofs = ni;
    // Los cimientos bajan cinco metros bajo la acera, por si hay cuesta. De cerca tapaban media pantalla y luego el suelo se pintaba encima
    if (q_[order_[i]].mt == MT_BASE) c.flags2 |= CF2_LAST;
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
Look lookOf(const Building& b) {
  Rng r(b.seed ^ 0x5151);
  const float f = r.f(), g = r.f();
  Look l{MT_FLAT0, MT_WHITE, MT_ROOF, MT_NEONP, 12.8f, 12.8f, false, false, false, false, RF_FLAT};
  auto wall = [&](int base, int n) { l.wall = (Mt)(base + r.i(n)); };
  l.neon = (Mt)(MT_NEONP + r.i(4));
  switch (b.style) {
    case Style::Tower: case Style::Cross: case Style::Twin: f < .5f ? wall(MT_GLASS0, 4) : f < .8f ? wall(MT_BAND0, 3) : wall(MT_FINS0, 3); l.bay = 14, l.story = 15.2f, l.crown = true, l.shops = g < .5f; break;
    case Style::Octagon: wall(MT_GLASS0, 4), l.bay = 13, l.story = 15.2f, l.crown = true; break;
    case Style::Fins: wall(MT_FINS0, 3), l.bay = 12, l.story = 15.2f, l.crown = true, l.shops = g < .5f; break;
    case Style::Slab: wall(MT_BALC0, 4), l.bay = 14, l.units = true, l.crown = b.floors > 9; break;
    case Style::Corner: f < .6f ? wall(MT_FLAT0, 5) : wall(MT_BRICK0, 2); l.shops = true, l.units = true; break;
    case Style::Deco: wall(MT_DECO0, 6), l.brows = true, l.shops = g < .3f; break;
    case Style::Motel: wall(MT_FLAT0, 5), l.trim = MT_WALL3; break;
    case Style::Walkup: f < .75f ? wall(MT_FLAT0, 5) : wall(MT_BALC0, 4); l.units = true, l.rk = g < .3f ? RF_HIP : RF_FLAT, l.roof = l.rk ? MT_TILES : MT_ROOF; break;
    case Style::Row: f < .5f ? wall(MT_HOUSE0, 6) : wall(MT_FLAT0, 5); l.rk = RF_GABLE, l.roof = g < .5f ? MT_SHINGLE : MT_TILES2; break;
    case Style::House: wall(MT_HOUSE0, 6), l.story = 6.4f, l.bay = 12.8f, l.rk = g < .55f ? RF_GABLE : RF_HIP, l.roof = f < .4f ? MT_TILES : f < .75f ? MT_SHINGLE : MT_TILES2; break;
    case Style::Bungalow: wall(MT_HOUSE0, 6), l.story = 6.4f, l.rk = RF_HIP, l.roof = f < .5f ? MT_TILES : f < .8f ? MT_SHINGLE : MT_TILES2; break;
    case Style::Villa: l.wall = MT_WHITE, l.bay = 13, l.story = 12.8f; break;
    case Style::Court: wall(MT_FLAT0, 5), l.rk = RF_HIP, l.roof = MT_TILES; break;
    case Style::Mall: f < .5f ? wall(MT_GLASS0, 4) : wall(MT_BAND0, 3); l.shops = true, l.bay = 14, l.story = 15.2f; break;
    case Style::Shops: f < .5f ? wall(MT_WALL0, 6) : wall(MT_BRICK0, 2); l.shops = true, l.units = true; break;
    case Style::Hotel: f < .5f ? wall(MT_BALC0, 4) : wall(MT_BAND0, 3); l.shops = true, l.crown = true, l.story = 15.2f, l.bay = 14; break;
    case Style::Hospital: l.wall = MT_BAND0, l.story = 15.2f, l.bay = 14; break;
    case Style::Civic: l.wall = MT_BAND0, l.story = 15.2f, l.bay = 12; break;
    case Style::Warehouse: case Style::Factory: case Style::Hangar: wall(MT_INDU0, 3), l.bay = 12, l.story = 9, l.roof = MT_METAL, l.trim = MT_GREY; break;
    case Style::Tanks: l.wall = MT_WHITE, l.bay = 6, l.story = 6, l.trim = MT_GREY; break;
    case Style::Garage: l.wall = MT_PARKING, l.bay = 14, l.story = 13.6f; break;
    case Style::Office: f < .4f ? wall(MT_GLASS0, 4) : f < .7f ? wall(MT_BAND0, 3) : wall(MT_FINS0, 3); l.story = 15.2f, l.bay = 13, l.shops = g < .3f; break;
    case Style::Church: l.wall = MT_WHITE, l.rk = RF_GABLE, l.roof = MT_TILES; break;
    case Style::Terminal: l.wall = MT_GLASS1, l.bay = 16, l.story = 15.2f; break;
    case Style::Control: l.wall = MT_WHITE; break;
    case Style::Stilt: l.wall = MT_HOUSE2, l.story = 6.4f, l.bay = 12.8f, l.rk = RF_HIP, l.roof = MT_METAL; break;
    case Style::Boatyard: l.wall = MT_INDU1, l.bay = 12, l.story = 9, l.rk = RF_GABLE, l.roof = MT_METAL; break;
    case Style::Gas: l.wall = MT_WHITE, l.trim = MT_WALL3; break;
    default: l.wall = MT_WHITE; break;
  }
  if (b.zone == WZ_BEACH && b.style != Style::Garage && f > .3f && b.floors < 6 && b.style != Style::Shops && b.style != Style::House) l.brows = true;
  return l;
}
bool plainWall(Mt m) { return m >= MT_WALL0; }
void windows(const Face& f, const Look& l, float ground, float y0, float y1, float phase) {
  if (y1 - y0 < .05f) return;
  if (plainWall(l.wall)) return f.plain(l.wall, 0, y0, f.w, y1, 0, 5);
  const bool house = l.wall >= MT_HOUSE0 && l.wall <= MT_HOUSE5;
  // La textura empieza en una planta entera y el ancho se ajusta a modulos: ninguna ventana sale cortada
  const float k = l.bay / 4, n = maxF2(1, roundf(f.w / k)) / 4, v0 = -(y1 - ground) / l.story, v1 = -(y0 - ground) / l.story;
  const float cut = ground + 20;
  auto part = [&](float a, float b) { f.rect(l.wall, 0, a, f.w, b, 0, {phase, -(b - ground) / l.story}, {phase + n, -(a - ground) / l.story}); };
  if (house || y0 > cut - 6 || y1 < cut + 6) f.rect(l.wall, 0, y0, f.w, y1, 0, {phase, v0}, {phase + n, v1});
  else part(y0, cut), part(cut, y1);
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
    else { const Mt w = l.wall >= MT_HOUSE0 && l.wall <= MT_HOUSE5 ? (Mt)(MT_WALL0 + (l.wall - MT_HOUSE0)) : MT_WHITE; const uint8_t ao[3] = {220, 220, 200}; m.tri(w, {k.x1, y, k.z1}, {k.x1, y, k.z0}, {k.x1, y + rise * .96f, zm}, ao), m.tri(w, {k.x0, y, k.z0}, {k.x0, y, k.z1}, {k.x0, y + rise * .96f, zm}, ao); }
  } else {
    const V3 a{xm, y + rise, z0 + in}, b{xm, y + rise, z1 - in};
    m.quad(l.roof, {x1, y - .06f, z1}, {x1, y - .06f, z0}, a, b, {0, S}, {D / rep, S}, {(D - in) / rep, 0}, {in / rep, 0});
    m.quad(l.roof, {x0, y - .06f, z0}, {x0, y - .06f, z1}, b, a, {0, S}, {D / rep, S}, {(D - in) / rep, 0}, {in / rep, 0});
    if (in > 0) m.quad(l.roof, {x0, y - .06f, z1}, {x1, y - .06f, z1}, b, b, {0, S}, {W / rep, S}, {W / 2 / rep, 0}, {W / 2 / rep, 0}), m.quad(l.roof, {x1, y - .06f, z0}, {x0, y - .06f, z0}, a, a, {0, S}, {W / rep, S}, {W / 2 / rep, 0}, {W / 2 / rep, 0});
    else { const Mt w = l.wall >= MT_HOUSE0 && l.wall <= MT_HOUSE5 ? (Mt)(MT_WALL0 + (l.wall - MT_HOUSE0)) : MT_WHITE; const uint8_t ao[3] = {220, 220, 200}; m.tri(w, {k.x0, y, k.z1}, {k.x1, y, k.z1}, {xm, y + rise * .96f, k.z1}, ao), m.tri(w, {k.x1, y, k.z0}, {k.x0, y, k.z0}, {xm, y + rise * .96f, k.z0}, ao); }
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
    if ((k >> 9 & 3) < 2) f.awning((Mt)(MT_AWN0 + (k >> 12 & 3)), a + .2f, a + s - .2f, y + h - .75f, .55f, 1.15f);
    if ((k >> 14 & 3) < 3) f.sign(48 + (int)(k >> 17 & 15), a + .35f, y + h - .68f, a + s - .35f, y + h - .08f, .10f);
  }
}
}  // namespace

// Hasta donde bajan los cimientos en una cara: medio metro largo por debajo de lo mas hondo que hay al pie. En llano no se ven, y cinco metros de
// muro bajo tierra tapaban, de cerca, media pantalla
static float footing(const Face& f, const Building& b, float y) {
  float low = y;
  for (int i = 0; i <= 4; ++i)
    for (float d : {.3f, 2.f}) {
      const V3 p = b.world(f.at(f.w * (float)i * .25f, 0, d));
      if (!mundo->loaded(p.x, p.z)) return y - 5;   // sin el relieve cargado no se sabe
      low = minF2(low, mundo->terrain(p.x, p.z));
    }
  return maxF2(y - 5, low - .6f);
}
void buildBuilding(Mesher& m, int index, int lod) {
  const Building& b = mundo->bld[index];
  int n;
  const Box* q = mundo->boxes(index, n);
  const Look l = lookOf(b);
  Rng r(b.seed ^ 0xA7A7);
  const float y = b.y, H = buildingHeight(b), phase = (float)r.i(4) * .25f;
  const bool near = lod == 0, house = l.wall >= MT_HOUSE0 && l.wall <= MT_HOUSE5;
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
      if (b.style == Style::Control || b.style == Style::Terminal || b.style == Style::Hangar) {
        if (bottom) f.plain(MT_BASE, 0, footing(f, b, y), f.w, y, 0);
        if (b.style == Style::Hangar && i == 0 && s == 0) {  // portones
          f.plain(l.wall, 0, y, f.w, k.y1, 0, 9);
          f.rect(MT_SHUTTER, f.w * .12f, y, f.w * .88f, k.y1 - 1.6f, .05f, {0, 0}, {6, 2});
        } else if (b.style == Style::Hangar) windows(f, l, y, foot, k.y1, 0);
        else f.rect(b.style == Style::Control ? MT_GLASS1 : l.wall, 0, foot, f.w, k.y1, 0, {0, -(k.y1 - y) / 15.2f}, {maxF2(1, roundf(f.w / 4)) / 4, -(foot - y) / 15.2f});
        continue;
      }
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
      if (b.style == Style::Villa) {  // vidrio de lado a lado entre losas blancas
        f.plain(MT_WHITE, 0, foot, f.w, k.y1, 0, 5);
        if (k.y1 - foot > 2 && f.w > 3 && s != 3) f.rect(MT_GLASS0, .5f, foot + .35f, f.w - .5f, minF2(k.y1 - .5f, foot + 3.f), .03f, {0, -.22f}, {maxF2(1, roundf((f.w - 1) / 1.8f)) / 8, -.02f});
        if (near) f.slab(MT_WHITE, -.3f, k.y1 - .32f, f.w + .3f, k.y1, 0, .55f, false);
      } else if (b.style == Style::Church) {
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
      if (l.wall >= MT_BALC0 && l.wall <= MT_BALC3 && !(s & 1)) for (float h = maxF2(k.y0, y + maxF2(shop, 3.2f)); h < top - 2; h += 3.2f) f.slab(MT_WHITE, .2f, h - .16f, f.w - .2f, h + .02f, 0, 1.15f), f.plain(MT_GLASS2, .2f, h + .02f, f.w - .2f, h + .95f, 1.12f, 9);
      if (l.units && f.w > 5) for (int c = 0; c < 5; ++c) { const uint32_t z = hash(b.seed + (uint32_t)s * 91, (uint32_t)(c + i * 13)); const float a = 1 + (float)(z & 255) / 256 * (f.w - 3), h = maxF2(k.y0, y + 3.6f) + (float)((z >> 8) % 7) * 3.2f + .25f; if (h < top - 1) f.slab(MT_GREY, a, h, a + .85f, h + .55f, 0, .42f); }
      if (bottom && f.w > 4 && shop == 0 && s == 0 && b.style != Style::Warehouse && b.style != Style::Garage && b.style != Style::Stilt) {  // portal
        const bool home = house || b.style == Style::Villa || b.style == Style::Church;
        const float c = i ? f.w / 2 : f.w * .5f, w = home ? .55f : 1.3f;
        f.rect(MT_DOOR, c - w, y, c + w, y + 2.3f, .06f, {0, 0}, {home ? 1.f : 2.f, 1});
        f.slab(MT_WHITE, c - w - .6f, y + 2.55f, c + w + .6f, y + 2.75f, 0, 1.2f);
        if (home) f.slab(MT_BASE, c - w - .5f, y - .2f, c + w + .5f, y + .12f, 0, 1.3f, true, false);
        f.plain(MT_LAMP, c - .25f, y + 2.42f, c + .25f, y + 2.52f, .9f);
      }
      if ((b.style == Style::Warehouse || b.style == Style::Factory) && s == 0 && f.w > 9) for (float a = 2; a + 4.5f < f.w; a += 7) f.rect(MT_SHUTTER, a, y, a + 4.4f, y + 4.2f, .05f, {0, 0}, {2, 1}), f.slab(MT_GREY, a - .3f, y + 4.4f, a + 4.7f, y + 4.55f, 0, 1.4f);
      if (house && s == 0 && i == 1 && b.zone == WZ_SUBURB) f.rect(MT_SHUTTER, f.w * .14f, y, f.w * .86f, y + 2.25f, .05f, {0, 0}, {1, .7f});   // garaje
    }
    // Cubiertas
    const bool main = i == 0 || b.style == Style::Row || b.style == Style::Court || b.style == Style::Bungalow || b.style == Style::House || b.style == Style::Boatyard;
    if (l.rk != RF_FLAT && main && k.y1 - y > 2.4f && !small) pitched(m, k, l, near);
    else {
      flatRoof(m, k, b.style == Style::Villa || b.style == Style::Gas || b.style == Style::Control ? MT_WHITE : l.roof);
      if (near && k.y1 - y < 50 && k.x1 - k.x0 > 3 && b.style != Style::Gas && b.style != Style::Hangar) parapet(m, k, l.brows ? MT_WHITE : l.wall >= MT_WALL0 ? l.wall : MT_WHITE, b.style == Style::Shops ? .5f : .7f, .25f);
    }
    if (b.style == Style::Stilt && i == 0) {  // suelo de la casa visto desde el porche, y baranda
      m.shade = .55f, m.quad(MT_WOOD, {k.x0, k.y0, k.z0}, {k.x1, k.y0, k.z0}, {k.x1, k.y0, k.z1}, {k.x0, k.y0, k.z1}, {0, 0}, {4, 0}, {4, 3}, {0, 3}), m.shade = 1;
      const float z = b.d() / 2 - .1f;
      m.box(MT_WOOD, {k.x0, y + 2.55f, k.z1}, {k.x1, y + 2.75f, z}, 2);
      for (float x = k.x0; x < k.x1 - .5f; x += 2.1f) m.box(MT_WHITE, {x, y + 2.75f, z - .08f}, {x + .08f, y + 3.65f, z}, 0, 8);
      m.box(MT_WHITE, {k.x0, y + 3.6f, z - .1f}, {k.x1, y + 3.7f, z}, 0);
      for (int j = 0; j < 9; ++j) { const float t = (float)j / 9; m.box(MT_WOOD, {b.w() * .22f, y + 2.6f * t, z + .3f * (float)(8 - j)}, {b.w() * .36f, y + 2.6f * t + .1f, z + .3f * (float)(9 - j)}, 0); }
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
  if (b.sign) {  // local abierto al publico: rotulo sobre la puerta
    const Box& t = b.style == Style::Gas ? q[1] : q[0];
    const Face f = faceOf(m, t, 0);
    const float w = minF2(f.w * .92f, 8.5f), a = (f.w - w) / 2, h = b.style == Style::Gas ? t.y0 - .1f : y + (shop > 0 ? shop + .1f : 2.95f);
    if (b.style != Style::Stilt) f.sign(b.sign - 1, a, h, a + w, h + w * .105f + .12f, b.style == Style::Gas ? .05f : l.brows ? .56f : .16f);
    if (shop == 0 && b.style != Style::Gas && b.style != Style::Stilt) f.rect(MT_DOOR, f.w / 2 - 1, y, f.w / 2 + 1, y + 2.4f, .08f, {0, 0}, {2, 1});
  }
  if (b.style == Style::Hospital) { const Face f = faceOf(m, q[1], 0); const float c = f.w / 2, h = q[1].y1 - 3; f.rect(MT_REDL, c - .5f, h - 1.7f, c + .5f, h + 1.7f, .2f, {}, {}), f.rect(MT_REDL, c - 1.7f, h - .5f, c + 1.7f, h + .5f, .22f, {}, {}); }
  if (b.style == Style::Church) { const Box& t = q[1]; const V3 a{(t.x0 + t.x1) / 2, t.y1 + 6, (t.z0 + t.z1) / 2}; const uint8_t ao[3] = {240, 240, 200}; m.tri(MT_TILES, {t.x0, t.y1, t.z1}, {t.x1, t.y1, t.z1}, a, ao), m.tri(MT_TILES, {t.x1, t.y1, t.z1}, {t.x1, t.y1, t.z0}, a, ao), m.tri(MT_TILES, {t.x1, t.y1, t.z0}, {t.x0, t.y1, t.z0}, a, ao), m.tri(MT_TILES, {t.x0, t.y1, t.z0}, {t.x0, t.y1, t.z1}, a, ao); }
  if (b.style == Style::Factory) for (int i = 2; i < n; ++i) { const Box& k = q[i]; m.box(MT_WALL3, {k.x0 - .05f, k.y1 - 2.2f, k.z0 - .05f}, {k.x1 + .05f, k.y1 - 1.1f, k.z1 + .05f}, 0, 12); }
  if (!near) return;
  if (b.style == Style::Deco) { const Face f = faceOf(m, q[1], 0); f.sign(48 + (int)(b.seed >> 13 & 15), -.02f, q[1].y1 - 1.5f, f.w + .02f, q[1].y1 - .8f, .12f); }
  for (int i = 0; i < 4 && H < 90 && l.rk == RF_FLAT; ++i) {  // depositos y maquinas en la cubierta
    if (top.x1 - top.x0 < 7 || top.z1 - top.z0 < 7 || b.style == Style::Villa || b.style == Style::Hangar || b.style == Style::Gas) break;
    const float w = 1.2f + 1.6f * r.f(), x = mix(top.x0 + 1, top.x1 - 1 - w, r.f()), z = mix(top.z0 + 1, top.z1 - 1 - w, r.f());
    m.box(r.f() < .5f ? MT_METAL : MT_GREY, {x, top.y1, z}, {x + w, top.y1 + .8f + r.f() * 1.2f, z + w * .8f}, 2, 8);
    if (r.f() < .25f) m.box(MT_STEEL, {x, top.y1, z}, {x + .1f, top.y1 + 4, z + .1f}, 0, 12);
  }
}

// ---- Lejos ----------------------------------------------------------------------------------------------------------------
void buildSilhouette(Mesher& m, int id, V3 at, bool own) {
  const Building& b = mundo->bld[id];
  int nb;
  const Box* q = mundo->boxes(id, nb);
  const Look s = lookOf(b);
  m.street = own ? b.y : b.y - at.y, m.shade = 1;
  auto P = [&](float x, float y, float z) { if (own) return V3{x, y, z}; const V3 w = b.world({x, y, z}); return w - at; };
  for (int e = 0; e < nb; ++e) {
    Box a = q[e];
    if (e && (a.y1 - b.y < 5 || (own && (a.y1 - a.y0 < 6 || (a.x1 - a.x0) * (a.z1 - a.z0) < 40)))) continue;  // de lejos, solo los volumenes que se notan
    if (e && !own) break;                        // de las casas bajas, a lo lejos, solo el cuerpo principal
    if (a.y0 < b.y) a.y0 = b.y - 2;
    const bool flat = plainWall(s.wall);
    const float ground = s.shops ? b.y + 3.9f : b.y, v0 = -(a.y0 - ground) / s.story, v1 = -(a.y1 - ground) / s.story, w = flat ? (a.x1 - a.x0) / 6 : maxF2(1, roundf((a.x1 - a.x0) / s.bay * 4)) / 4, d = flat ? (a.z1 - a.z0) / 6 : maxF2(1, roundf((a.z1 - a.z0) / s.bay * 4)) / 4;
    m.quad(s.wall, P(a.x0, a.y0, a.z1), P(a.x1, a.y0, a.z1), P(a.x1, a.y1, a.z1), P(a.x0, a.y1, a.z1), {0, v0}, {w, v0}, {w, v1}, {0, v1});
    m.quad(s.wall, P(a.x1, a.y0, a.z1), P(a.x1, a.y0, a.z0), P(a.x1, a.y1, a.z0), P(a.x1, a.y1, a.z1), {0, v0}, {d, v0}, {d, v1}, {0, v1});
    m.quad(s.wall, P(a.x1, a.y0, a.z0), P(a.x0, a.y0, a.z0), P(a.x0, a.y1, a.z0), P(a.x1, a.y1, a.z0), {0, v0}, {w, v0}, {w, v1}, {0, v1});
    m.quad(s.wall, P(a.x0, a.y0, a.z0), P(a.x0, a.y0, a.z1), P(a.x0, a.y1, a.z1), P(a.x0, a.y1, a.z0), {0, v0}, {d, v0}, {d, v1}, {0, v1});
    if (s.rk != RF_FLAT && e == 0 && own) {  // tejado: una piramide achatada basta
      const V3 t = P((a.x0 + a.x1) / 2, a.y1 + minF2(a.x1 - a.x0, a.z1 - a.z0) * .22f, (a.z0 + a.z1) / 2);
      const uint8_t ao[3] = {240, 240, 250};
      m.tri(s.roof, P(a.x0, a.y1, a.z1), P(a.x1, a.y1, a.z1), t, ao), m.tri(s.roof, P(a.x1, a.y1, a.z1), P(a.x1, a.y1, a.z0), t, ao), m.tri(s.roof, P(a.x1, a.y1, a.z0), P(a.x0, a.y1, a.z0), t, ao), m.tri(s.roof, P(a.x0, a.y1, a.z0), P(a.x0, a.y1, a.z1), t, ao);
    } else m.quad(b.style == Style::Villa ? MT_WHITE : MT_ROOF, P(a.x0, a.y1, a.z1), P(a.x1, a.y1, a.z1), P(a.x1, a.y1, a.z0), P(a.x0, a.y1, a.z0));
    if (own && s.crown && a.y1 - b.y > 40) {  // la corona se ve desde toda la ciudad
      const float y = a.y1 - 1.2f - (a.y1 - b.y) * .006f, g = .15f, x0 = a.x0 - g, x1 = a.x1 + g, z0 = a.z0 - g, z1 = a.z1 + g;
      m.quad(s.neon, {x0, y, z1}, {x1, y, z1}, {x1, a.y1, z1}, {x0, a.y1, z1}), m.quad(s.neon, {x1, y, z1}, {x1, y, z0}, {x1, a.y1, z0}, {x1, a.y1, z1});
      m.quad(s.neon, {x1, y, z0}, {x0, y, z0}, {x0, a.y1, z0}, {x1, a.y1, z0}), m.quad(s.neon, {x0, y, z0}, {x0, y, z1}, {x0, a.y1, z1}, {x0, a.y1, z0});
    }
  }
  m.street = -1e6f;
}
static Mt farMat(uint8_t g, float y, float slope) {
  switch (g) {
    case G_WILD: return y > 90 && slope > .5f ? MT_ROCK : MT_FIELD;
    case G_ROCK: return MT_ROCK;
    case G_FOREST: return MT_WOODS;
    case G_SAND: return MT_SAND;
    case G_MARSH: return MT_MARSH;
    case G_PARK: return MT_PARK;
    case G_ROAD: case G_CROSS: case G_RURAL: case G_RUNWAY: return MT_ASPHALT;
    case G_YARD: return MT_YARD;
    case G_PLAZA: return MT_PLAZA;
    default: return MT_CONCRETE;
  }
}
static void decksOf(Mesher& m, int sub, bool detail) {
  const float X = (float)(sub % kSectorsX) * kSectorSize, Z = (float)(sub / kSectorsX) * kSectorSize;
  uint16_t seen[96];
  int ns = 0;
  for (int bj = 0; bj < 3; ++bj)
    for (int bi = 0; bi < 3; ++bi) {
      int n;
      const uint16_t* l = mundo->decks(X + (float)bi * 39 + 1, Z + (float)bj * 39 + 1, n);
      for (int q = 0; q < n; ++q) {
        const int i = l[q];
        const Deck& d = mundo->deck[i];
        const float mx = (d.x0 + d.x1) / 2, mz = (d.z0 + d.z1) / 2;
        if (d.kind == 1 || mx < X || mz < Z || mx >= X + kSectorSize || mz >= Z + kSectorSize) continue;
        bool rep = false;
        for (int k = 0; k < ns; ++k) rep |= seen[k] == i;
        if (rep || ns == 96) continue;
        seen[ns++] = (uint16_t)i;
        const V3 a{d.x0 - X, d.y0, d.z0 - Z}, b{d.x1 - X, d.y1, d.z1 - Z}, u{0, 1, 0};
        auto side = [&](int k, bool prev) {  // normal de la junta con el tramo vecino: la curva no se abre
          const Deck* e = k < 0 || k >= mundo->ndeck ? &d : mundo->deck + k;
          if (e->kind != d.kind || (prev ? fabsf(e->x1 - d.x0) + fabsf(e->z1 - d.z0) : fabsf(e->x0 - d.x1) + fabsf(e->z0 - d.z1)) > .1f) e = &d;
          const V3 p = norm({d.x1 - d.x0, 0, d.z1 - d.z0}), w = norm({e->x1 - e->x0, 0, e->z1 - e->z0}), t = norm(p + w);
          return V3{t.z, 0, -t.x} * (d.half / maxF2(.5f, dot(t, p)));
        };
        const V3 r0 = side(i - 1, true), r1 = side(i + 1, false);  // hacia la izquierda de la marcha
        const float L = len(b - a), ga = mundo->terrain(d.x0, d.z0), gb = mundo->terrain(d.x1, d.z1);
        const bool high = d.y0 - ga > .9f || d.y1 - gb > .9f;
        const Mt road = d.kind == 0 ? MT_HIGHWAY : d.kind == 2 ? MT_RAMP : MT_AVENUE;
        const float w = d.kind == 3 ? .5f + .5f * (d.half / (d.half - 1.5f)) : 1, lo = 1 - w, rep_ = d.kind == 2 ? 8.f : 16.f, v1 = L / rep_;
        const uint8_t A[4] = {240, 240, 240, 240};
        const V2 T[4] = {{lo, 0}, {w, 0}, {w, v1}, {lo, v1}};
        if (d.kind == 3) {  // calzada y dos aceras
          const float k = (d.half - 1.5f) / d.half;
          const V2 T0[4] = {{0, 0}, {1, 0}, {1, v1}, {0, v1}};
          m.quad(road, a + r0 * k, a - r0 * k, b - r1 * k, b + r1 * k, T0, A);
          for (float s : {1.f, -1.f}) { const V3 p = a + r0 * s, p2 = a + r0 * (s * k), q0 = b + r1 * s, q2 = b + r1 * (s * k), e{0, .02f, 0}; const V2 S[4] = {{0, 0}, {.4f, 0}, {.4f, L / 4}, {0, L / 4}}; s > 0 ? m.quad(MT_SIDEWALK, p + e, p2 + e, q2 + e, q0 + e, S, A) : m.quad(MT_SIDEWALK, p2 + e, p + e, q0 + e, q2 + e, S, A); }
        } else m.quad(road, a + r0, a - r0, b - r1, b + r1, T, A);
        for (float s : {1.f, -1.f}) {
          const bool open = d.flags & (s > 0 ? 2 : 4);
          const V3 p = a + r0 * s, q0 = b + r1 * s, w0 = r0 * (s * .034f), w1 = r1 * (s * .034f), p2 = p + w0, q2 = q0 + w1;
          auto face = [&](Mt t, V3 A_, V3 B_, V3 C_, V3 D_, float k) { m.shade = k; const float h = 1; s > 0 ? m.quad(t, A_, B_, C_, D_, {0, h}, {L / 5, h}, {L / 5, 0}, {0, 0}) : m.quad(t, B_, A_, D_, C_, {0, h}, {L / 5, h}, {L / 5, 0}, {0, 0}); m.shade = 1; };
          const float up = open ? -.02f : .82f, down = high ? 1.05f : .5f;
          face(MT_GREY, p2 - u * down, q2 - u * down, q2 + u * up, p2 + u * up, .9f);
          if (open || !detail) continue;
          face(MT_WHITE, q0, p, p + u * up, q0 + u * up, .82f);
          m.quad(MT_WHITE, s > 0 ? p2 + u * up : p + u * up, s > 0 ? q2 + u * up : q0 + u * up, s > 0 ? q0 + u * up : q2 + u * up, s > 0 ? p + u * up : p2 + u * up);
        }
        if (high && detail) m.shade = .5f, m.quad(MT_GREY, a - r0 - u * 1.05f, a + r0 - u * 1.05f, b + r1 - u * 1.05f, b - r1 - u * 1.05f, {0, 0}, {3, 0}, {3, L / 5}, {0, L / 5}), m.shade = 1;
        if (d.flags & 1) {
          const float g = minF2(ga, d.y0) - 1.5f;
          m.box(MT_GREY, {a.x - .8f, g, a.z - .8f}, {a.x + .8f, a.y - 1.7f, a.z + .8f}, 4, 12);
          if (detail) {
            const V3 t = r0 * .78f, f = norm(b - a) * .8f;
            m.quad(MT_GREY, a + t - f - u * 1.05f, a - t - f - u * 1.05f, a - t * .25f - f - u * 2.1f, a + t * .25f - f - u * 2.1f), m.quad(MT_GREY, a - t + f - u * 1.05f, a + t + f - u * 1.05f, a + t * .25f + f - u * 2.1f, a - t * .25f + f - u * 2.1f);
          }
        }
      }
    }
}
static void tunnelOf(Mesher& m, int sub) {
  const float X = (float)(sub % kSectorsX) * kSectorSize, Z = (float)(sub / kSectorsX) * kSectorSize;
  for (int i = mundo->ndeck - 1; i >= 0 && mundo->deck[i].kind == 1; --i) {
    const Deck& d = mundo->deck[i];
    if (d.x1 < X || d.x0 > X + kSectorSize || d.z0 < Z || d.z0 >= Z + kSectorSize) continue;
    const float x0 = maxF2(d.x0, X) - X, x1 = minF2(d.x1, X + kSectorSize) - X, z0 = d.z0 - d.half - Z, z1 = d.z0 + d.half - Z, y = d.y0, h = 5.6f, u = (x1 - x0) / 10, w = (x1 - x0) / 5;
    m.shade = .62f;
    m.quad(MT_RURAL, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, {x0, y, z1}, {0, 0}, {1, 0}, {1, u}, {0, u});
    m.quad(MT_WHITE, {x0, y, z0}, {x1, y, z0}, {x1, y + h, z0}, {x0, y + h, z0}, {0, 1}, {w, 1}, {w, 0}, {0, 0}), m.quad(MT_WHITE, {x1, y, z1}, {x0, y, z1}, {x0, y + h, z1}, {x1, y + h, z1}, {0, 1}, {w, 1}, {w, 0}, {0, 0});
    m.quad(MT_GREY, {x0, y + h, z0}, {x1, y + h, z0}, {x1, y + h, z1}, {x0, y + h, z1}, {0, 0}, {w, 0}, {w, 2}, {0, 2});
    m.shade = 1;
    for (float x = ceilf(x0 / 9) * 9; x + 4 < x1; x += 9) m.quad(MT_LAMP, {x, y + h - .05f, z0 + 2.2f}, {x + 4, y + h - .05f, z0 + 2.2f}, {x + 4, y + h - .05f, z0 + 2.6f}, {x, y + h - .05f, z0 + 2.6f});
    for (int e = 0; e < 2; ++e) {  // portales
      const float x = (e ? d.x1 : d.x0) - X, zc = d.z0 - Z, R = 19, T = 17, o = e ? 1.f : -1.f, ex = x - o * 19;
      if (x < -.1f || x > kSectorSize + .1f) continue;
      auto slab = [&](Mt t, float za, float zb, float ya, float yb, float off) { const V3 p{x + off, y + ya, za}, q{x + off, y + ya, zb}, s{x + off, y + yb, zb}, v{x + off, y + yb, za}; const float a2 = (zb - za) / 5, b2 = (yb - ya) / 5; e ? m.quad(t, q, p, v, s, {0, b2}, {a2, b2}, {a2, 0}, {0, 0}) : m.quad(t, p, q, s, v, {0, b2}, {a2, b2}, {a2, 0}, {0, 0}); };
      slab(MT_GREY, zc - R, z0, -4, T, 0), slab(MT_GREY, z1, zc + R, -4, T, 0), slab(MT_GREY, z0, z1, h, T, 0);
      m.quad(MT_FIELD, {minF2(x, ex), y + T, zc + R}, {maxF2(x, ex), y + T, zc + R}, {maxF2(x, ex), y + T, zc - R}, {minF2(x, ex), y + T, zc - R}, {0, 3}, {2, 3}, {2, 0}, {0, 0});
    }
  }
}
// El agua, solo donde la hay y una casilla alrededor. Antes, con una casilla mojada bastaba para poner el mar debajo de todo el trozo: no se
// veia, pero en una calle junto al canal eran doscientos mil puntos por imagen que habia que mirar. fila[j]: un bit por casilla; rep: vueltas de textura
static void sea(Mesher& m, const uint16_t* fila, int n, float rep) {
  uint16_t w[15] = {};
  for (int j = 0; j < n; ++j) for (int k = j - 1; k <= j + 1; ++k) if (k >= 0 && k < n) w[j] |= (uint16_t)(fila[k] | fila[k] << 1 | fila[k] >> 1);
  const float c = kSectorSize / (float)n, k = rep / kSectorSize, e = .05f;
  const uint8_t A[4] = {235, 235, 235, 235};
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) {
      if (!(w[j] >> i & 1)) continue;
      int a = i, b = j;
      while (a + 1 < n && w[j] >> (a + 1) & 1) ++a;
      const uint16_t run = (uint16_t)(((1u << (a - i + 1)) - 1) << i);
      while (b + 1 < n && (w[b + 1] & run) == run) ++b;
      for (int r = j; r <= b; ++r) w[r] &= (uint16_t)~run;
      const float x0 = maxF2(0, (float)i * c - e), x1 = minF2(kSectorSize, (float)(a + 1) * c + e), z0 = maxF2(0, (float)j * c - e), z1 = minF2(kSectorSize, (float)(b + 1) * c + e);
      const V2 t[4] = {{x0 * k, z1 * k}, {x1 * k, z1 * k}, {x1 * k, z0 * k}, {x0 * k, z0 * k}};
      m.quad(MT_WATER, {x0, kSea, z1}, {x1, kSea, z1}, {x1, kSea, z0}, {x0, kSea, z0}, t, A);
    }
}
void buildFar(Mesher& m, int sub) {
  const int I = sub % kSectorsX, J = sub / kSectorsX;
  const float X = (float)I * kSectorSize, Z = (float)J * kSectorSize, F = Mundo::kFar;
  m.street = -1e6f;
  uint16_t wet[3] = {};
  auto P = [&](int i, int j) { return V3{(float)i * F - X, (float)mundo->farh_[j * (Mundo::kFarN + 1) + i] * kHeightUnit - .3f, (float)j * F - Z}; };
  for (int j = J * 3; j < J * 3 + 3; ++j)
    for (int i = I * 3; i < I * 3 + 3; ++i) {
      const uint8_t g = mundo->farm_[j * Mundo::kFarN + i];
      const V3 a = P(i, j + 1), b = P(i + 1, j + 1), c = P(i + 1, j), d = P(i, j);
      const float lo = minF2(minF2(a.y, b.y), minF2(c.y, d.y)), hi = maxF2(maxF2(a.y, b.y), maxF2(c.y, d.y));
      if (g == G_WATER || lo < kSea + .2f) wet[j - J * 3] |= (uint16_t)(1 << (i - I * 3));
      if (g == G_WATER && hi < .4f) continue;
      const V3 n = norm(cross(b - a, d - a));
      const Mt t = farMat(g == G_WATER ? (uint8_t)G_SAND : g, hi, (hi - lo) / F);
      const auto ao = (uint8_t)clampf(140 + 112 * n.y, 90, 255);
      const uint8_t A[4] = {ao, ao, ao, ao};
      const float k = 3, u = (float)(i % 3), w = (float)(j % 3);
      const V2 q[4] = {{u * k, w * k + k}, {u * k + k, w * k + k}, {u * k + k, w * k}, {u * k, w * k}}, t1[4] = {q[0], q[1], q[2], q[2]}, t2[4] = {q[0], q[2], q[3], q[3]};
      if (fabsf(a.y + c.y - b.y - d.y) < .4f) m.quad(t, a, b, c, d, q, A);
      else m.quad(t, a, b, c, c, t1, A), m.quad(t, a, c, d, d, t2, A);
    }
  sea(m, wet, 3, 6);
  decksOf(m, sub, false);
  for (uint32_t k = mundo->bldOf[sub]; k < mundo->bldOf[sub + 1]; ++k)
    if (buildingHeight(mundo->bld[k]) < kLow) buildSilhouette(m, (int)k, {X, 0, Z}, false);
}
// Suelo que falta: casillas de ciudad que ni el pavimento ni el relieve cubren. Alrededor de la pista del aeropuerto eran 14 trozos enteros, y por el
// hueco se veia el mar. `have`: un bit por casilla de 2,25 m, las que ya tienen suelo. Van un poco por debajo: en los bordes manda lo que ya hay
static void missing(Mesher& m, int sub, uint64_t have[52]) {
  const int I = sub % kSectorsX, J = sub / kSectorsX, q = (J % 4) * 4 + I % 4;
  const float X = (float)I * kSectorSize, Z = (float)J * kSectorSize, BX = (float)(I / 4) * kBigSize, BZ = (float)(J / 4) * kBigSize;
  const Sector* S = mundo->sector((J / 4) * kBigX + I / 4);
  if (!S) return;
  for (uint32_t i = S->partOf[q]; i < S->partOf[q + 1]; ++i) {
    const GroundPart& p = S->part[i];
    if (p.wall) continue;
    for (int t = 0; t < p.nt; ++t) {
      float x[3], z[3];
      for (int k = 0; k < 3; ++k) { const GroundVtx& g = S->gv[p.vofs + S->idx[p.iofs + (uint32_t)(t * 3 + k)]]; x[k] = (BX + (float)g.x * (1 / 64.f) - X) / kCell, z[k] = (BZ + (float)g.z * (1 / 64.f) - Z) / kCell; }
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
      const Mt t = g == G_SIDEWALK ? MT_SIDEWALK : g == G_PLAZA ? MT_PLAZA : g == G_PARK ? MT_PARK : g == G_YARD ? MT_YARD : g == G_CONCRETE ? MT_CONCRETE : g == G_FOREST ? MT_WOODS : g == G_MARSH ? MT_MARSH : g == G_SAND ? MT_SAND : g == G_ROCK ? MT_ROCK : g == G_WILD ? MT_FIELD : MT_ASPHALT;
      const float rep = t == MT_SIDEWALK ? 4 : t == MT_PLAZA ? 7 : t == MT_YARD ? 8 : t == MT_ASPHALT ? 10 : 9, drop = -.12f - .006f * (float)g;   // cada clase, a su altura: donde se montan no parpadean
      // Metro y pico de mas por cada lado: el borde de lo que ya hay no cae justo en la casilla y quedaba una rendija
      const float e = kCell * .6f, x0 = maxF2(0, (float)i * kCell - e), x1 = minF2(kSectorSize, (float)(i + w) * kCell + e), z0 = maxF2(0, (float)j * kCell - e), z1 = minF2(kSectorSize, (float)(j + h) * kCell + e);
      auto P = [&](float x, float z) { return V3{x, mundo->terrain(X + x, Z + z) + drop, z}; };
      const V2 q4[4] = {{x0 / rep, z1 / rep}, {x1 / rep, z1 / rep}, {x1 / rep, z0 / rep}, {x0 / rep, z0 / rep}};
      m.quad(t, P(x0, z1), P(x1, z1), P(x1, z0), P(x0, z0), q4, A);
    }
}
void buildLand(Mesher& m, int sub, int step) {
  const int I = sub % kSectorsX * 13, J = sub / kSectorsX * 13;
  const float X = (float)(sub % kSectorsX) * kSectorSize, Z = (float)(sub / kSectorsX) * kSectorSize;
  m.street = -1e6f;
  auto H = [&](int i, int j) { return mundo->raw(i, j) - (mundo->sunk(i, j) ? .34f : 0); };
  uint16_t wet[13] = {};
  uint64_t have[52] = {};
  const Deck& tun = mundo->deck[mundo->ndeck - 1];               // las bocas del tunel, abiertas
  const bool bore = tun.kind == 1 && tun.x1 > X && tun.x0 < X + kSectorSize && tun.z0 > Z - 20 && tun.z0 < Z + kSectorSize + 20;
  if (bore) step = 1;
  for (int j = 0; j < 13; j += step)
    for (int i = 0; i < 13; i += step) {
      const int si = std::min(step, 13 - i), sj = std::min(step, 13 - j);
      if (bore) {
        const float cx = X + ((float)i + .5f) * kHc, cz = Z + ((float)j + .5f) * kHc;
        if (fabsf(cz - tun.z0) < tun.half + 4.4f && ((cx > tun.x0 - 1 && cx < tun.x0 + 18) || (cx < tun.x1 + 1 && cx > tun.x1 - 18))) {
          for (int b = j * 4; b < j * 4 + 4; ++b) have[b] |= 15ull << (i * 4);   // este hueco es a proposito
          continue;
        }
      }
      // Superficie dominante; si todo es ciudad pavimentada no hay nada que dibujar
      int kinds[G_COUNT] = {}, any = 0;
      for (int b = 0; b < 4; ++b) for (int a = 0; a < 4; ++a) {
        const uint8_t g = mundo->cell(X + ((float)i + ((float)a + .5f) * (float)si * .25f) * kHc, Z + ((float)j + ((float)b + .5f) * (float)sj * .25f) * kHc);
        ++kinds[g];
        any += wild(g) || g == G_RURAL || (g == G_CONCRETE && mundo->raw(I + i, J + j) > 60) || (g == G_BUILDING && mundo->raw(I + i, J + j) > 60);
        if (g == G_WATER || mundo->raw(I + i, J + j) < kSea + .4f) for (int r = 0; r < sj; ++r) wet[j + r] |= (uint16_t)(((1 << si) - 1) << i);
      }
      if (!any && !(kinds[G_PARK] && kinds[G_WATER])) { if (!kinds[G_WATER]) continue; if (kinds[G_WATER] < 16 && !kinds[G_SAND]) continue; }
      if (!any && kinds[G_WATER] == 16 && H(I + i, J + j) < -2.4f) continue;
      for (int b = j * 4; b < (j + sj) * 4; ++b) have[b] |= ((1ull << (si * 4)) - 1) << (i * 4);
      int best = -1;
      for (int g : {(int)G_WILD, (int)G_ROCK, (int)G_SAND, (int)G_FOREST, (int)G_MARSH}) if (kinds[g] && (best < 0 || kinds[g] > kinds[best])) best = g;
      if (best < 0) best = kinds[G_WATER] ? (X > 3000 ? G_SAND : G_MARSH) : G_WILD;
      const V3 a{(float)i * kHc, H(I + i, J + j + sj), (float)(j + sj) * kHc}, b{(float)(i + si) * kHc, H(I + i + si, J + j + sj), (float)(j + sj) * kHc}, c{(float)(i + si) * kHc, H(I + i + si, J + j), (float)j * kHc}, d{(float)i * kHc, H(I + i, J + j), (float)j * kHc};
      const V3 n = norm(cross(b - a, d - a) + cross(d - c, b - c));
      Mt t = best == G_ROCK || (n.y < .74f && best != G_SAND) ? MT_ROCK : best == G_SAND ? MT_SAND : best == G_FOREST ? MT_WOODS : best == G_MARSH ? MT_MARSH : MT_FIELD;
      auto ao = [&](int p, int q) { const V3 e = norm({mundo->raw(p - 1, q) - mundo->raw(p + 1, q), 18, mundo->raw(p, q - 1) - mundo->raw(p, q + 1)}); return (uint8_t)clampf(128 + 122 * e.y, 80, 255); };
      const uint8_t A[4] = {ao(I + i, J + j + sj), ao(I + i + si, J + j + sj), ao(I + i + si, J + j), ao(I + i, J + j)};
      const float k = t == MT_ROCK ? 1.f : 1.5f, u = (float)(i % 2) * k, w = (float)(j % 2) * k, ku = (float)si * k, kv = (float)sj * k;
      const V2 q[4] = {{u, w + kv}, {u + ku, w + kv}, {u + ku, w}, {u, w}}, t1[4] = {q[0], q[1], q[2], q[2]}, t2[4] = {q[0], q[2], q[3], q[3]};
      const uint8_t A1[4] = {A[0], A[1], A[2], A[2]}, A2[4] = {A[0], A[2], A[3], A[3]};
      // La misma diagonal que usa Mundo::terrain
      if (fabsf(a.y + c.y - b.y - d.y) < .25f) m.quad(t, a, b, c, d, q, A);
      else m.quad(t, a, b, c, c, t1, A1), m.quad(t, a, c, d, d, t2, A2);
    }
  sea(m, wet, 13, 10), missing(m, sub, have);
  decksOf(m, sub, true), tunnelOf(m, sub);
}
uint32_t pavingBytes(int sub) {
  const int I = sub % kSectorsX, J = sub / kSectorsX, q = (J % 4) * 4 + I % 4;
  const Sector* S = mundo->sector((J / 4) * kBigX + I / 4);
  uint32_t n = 0;
  if (S) for (uint32_t i = S->partOf[q]; i < S->partOf[q + 1]; ++i) n += S->part[i].nv * (uint32_t)sizeof(PVtx) + (uint32_t)sizeof(Cluster) + S->part[i].nt * 3u;
  return n + 16;
}
uint32_t buildPaving(const MatRef* mat, int sub, uint8_t* out, uint32_t room, Mesh& mesh) {
  mesh = Mesh{};
  const int I = sub % kSectorsX, J = sub / kSectorsX, big = (J / 4) * kBigX + I / 4, q = (J % 4) * 4 + I % 4;
  const Sector* S = mundo->sector(big);
  if (!S) return 0;
  const uint32_t a = S->partOf[q], e = S->partOf[q + 1];
  if (a == e) return 0;
  uint32_t nv = 0, ni = 0;
  for (uint32_t i = a; i < e; ++i) nv += S->part[i].nv, ni += S->part[i].nt * 3u;
  const uint32_t need = nv * (uint32_t)sizeof(PVtx) + (e - a) * (uint32_t)sizeof(Cluster) + ni + 16;
  if (need > room) return 0;
  const float X = (float)I * kSectorSize, Z = (float)J * kSectorSize, BX = (float)(I / 4) * kBigSize, BZ = (float)(J / 4) * kBigSize;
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
    const float lift = liftedMat(p.mat) ? kCurb : 0;
    for (int k = 0; k < p.nv; ++k) {
      const GroundVtx& g = S->gv[p.vofs + (uint32_t)k];
      const float wx = BX + (float)g.x * (1 / 64.f), wz = BZ + (float)g.z * (1 / 64.f), x = wx - X, z = wz - Z;
      float y = mundo->terrain(wx, wz) + lift;
      V3 n{0, 1, 0};
      uint8_t ao = 240;
      if (p.wall) {
        const bool top = k & 1;
        y += p.mat == M_CURB ? (top ? kCurb : -.03f) : p.mat == M_QUAY ? (top ? kCurb : 0) : top ? .95f : 0;
        if (p.mat == M_QUAY && !top) y = -3;
        n = {0, .5f, 0}, ao = p.mat == M_CURB && !top ? 170 : 225;
      } else if (y > 14) n = mundo->normal(wx, wz);
      lo = {minF2(lo.x, x), minF2(lo.y, y), minF2(lo.z, z)}, hi = {maxF2(hi.x, x), maxF2(hi.y, y), maxF2(hi.z, z)};
      v[vo + (uint32_t)k] = {(int16_t)lroundf(x / sc), (int16_t)lroundf(y / sc), (int16_t)lroundf(z / sc), (int8_t)(n.x * 127), (int8_t)(n.y * 127), (int8_t)(n.z * 127), ao, g.u, g.v, 0, 255};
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
