#include "architecture.h"
#include <algorithm>
namespace nr {
// ---- Mesa de trabajo -----------------------------------------------------------------------------
bool Mesher::create() { return (q_ = bigNew<Q>(kMax)) && (order_ = bigNew<uint16_t>(kMax)); }
uint8_t Mesher::light(V3 p) const {
  const float h = p.y - street, k = h < 0 ? 1 : 1 / (1 + h * .03f);  // el resplandor de la calle se pierde con la altura
  return (uint8_t)clampf((112 + 143 * k) * shade, 0, 255);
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
  // Rotulos y luces, delante: a igual profundidad gana lo primero que se dibuja, y a lo lejos la pared no los muerde.
  // Los materiales con muchas caras se separan por orientacion: lo que da la espalda se descarta de golpe
  auto key = [&](uint16_t i) { const Q& q = q_[i]; return (uint32_t)(q.mt < MT_SHOP) << 27 | (uint32_t)q.mt << 19 | (uint32_t)(per[q.mt] >= 14 ? q.face : 7) << 16 | i; };
  std::sort(order_, order_ + n_, [&](uint16_t a, uint16_t b) { return key(a) < key(b); });
  V3 lo = q_[0].p[0], hi = lo;
  for (int i = 0; i < n_; ++i)
    for (const V3& p : q_[i].p) lo = {minF2(lo.x, p.x), minF2(lo.y, p.y), minF2(lo.z, p.z)}, hi = {maxF2(hi.x, p.x), maxF2(hi.y, p.y), maxF2(hi.z, p.z)};
  const float ext = maxF2(maxF2(maxF2(fabsf(lo.x), fabsf(hi.x)), maxF2(fabsf(lo.y), fabsf(hi.y))), maxF2(fabsf(lo.z), fabsf(hi.z)));
  const float sc = ext * 1.001f / 32767, inv = 1 / sc;
  // Cuenta de grupos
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
    i = e;
  }
  mesh.nv = nv, mesh.nidx = ni, mesh.ncl = (uint32_t)ncl;
  mesh.bound.c = (lo + hi) * .5f, mesh.bound.r = len(hi - mesh.bound.c) + sc * 2;
  return (need + 15) & ~15u;
}

// ---- Fachadas ------------------------------------------------------------------------------------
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
    if (under) m.quad(t, at(a0, h0, d0), at(a1, h0, d0), at(a1, h0, d1), at(a0, h0, d1));
    if (ends) m.quad(t, at(a1, h0, d1), at(a1, h0, d0), at(a1, h1, d0), at(a1, h1, d1)), m.quad(t, at(a0, h0, d0), at(a0, h0, d1), at(a0, h1, d1), at(a0, h1, d0));
  }
  void sign(int k, float a0, float h0, float a1, float h1, float d) const {  // k 0..31
    const float v = (float)(k & 15) / 16;
    rect(k & 16 ? MT_SIGN1 : MT_SIGN0, a0, h0, a1, h1, d, {0, v + .003f}, {1, v + .0595f});
  }
  void screen(int k, float a0, float h0, float a1, float h1, float d) const { const float u0 = (k & 3) * .25f, v = (k >> 2 & 1) * .5f; rect(MT_HOLO, a0, h0, a1, h1, d, {u0 + .006f, v + .01f}, {u0 + .244f, v + .49f}); }
};
Face faceOf(Mesher& m, const Box& b, int side) {
  switch (side) {
    case 0: return {m, {b.x0, 0, b.z1}, {1, 0, 0}, {0, 0, 1}, b.x1 - b.x0, b.y0, b.y1};
    case 1: return {m, {b.x1, 0, b.z1}, {0, 0, -1}, {1, 0, 0}, b.z1 - b.z0, b.y0, b.y1};
    case 2: return {m, {b.x1, 0, b.z0}, {-1, 0, 0}, {0, 0, -1}, b.x1 - b.x0, b.y0, b.y1};
    default: return {m, {b.x0, 0, b.z0}, {0, 0, 1}, {-1, 0, 0}, b.z1 - b.z0, b.y0, b.y1};
  }
}
struct Look {
  Mt wall, trim, roof, neon, neon2;
  float bay, story;        // metros por repeticion de la textura (4 modulos x 4 plantas)
  bool shops, led, balcony, units, crown;
};
Look lookOf(const Building& b) {
  Rng r(b.seed ^ 0x5151);
  const int k = r.i(3);
  static const Mt NEON[6] = {MT_CYAN, MT_MAGENTA, MT_VIOLET, MT_BLUE, MT_AMBER, MT_CYAN};
  Look l{(Mt)(MT_FLAT0 + k), MT_WALL0, MT_ROOF, NEON[r.i(6)], NEON[r.i(6)], 9.6f, 12.8f, false, false, false, false, false};
  auto wall = [&](int base, int n) { l.wall = (Mt)(base + r.i(n)); };
  const District d = (District)b.district;
  switch (b.style) {
    case Style::Setback: case Style::Cross: case Style::Twin: r.f() < .5f ? wall(MT_GLASS0, 3) : wall(MT_BAND0, 3); l.bay = 11, l.story = 15.2f, l.led = true, l.crown = true, l.shops = r.f() < .6f; break;
    case Style::Ziggurat: r.f() < .5f ? wall(MT_BAND0, 3) : wall(MT_BARS0, 2); l.bay = 11, l.story = 15.2f, l.led = true, l.crown = true; break;
    case Style::Octagon: wall(MT_GLASS0, 3), l.bay = 12, l.story = 15.2f, l.led = true, l.crown = true; break;
    case Style::Fins: wall(MT_BARS0, 2), l.bay = 10, l.story = 15.2f, l.crown = true, l.shops = r.f() < .5f; break;
    case Style::Arcology: wall(MT_GLASS0, 3), l.bay = 13, l.story = 15.2f, l.led = true, l.crown = true; break;
    case Style::Slab: wall(MT_FLAT0, 3), l.balcony = true, l.units = true; break;
    case Style::Corner: r.f() < .6f ? wall(MT_FLAT0, 3) : wall(MT_BAND0, 3); l.shops = true, l.units = true; break;
    case Style::Capsule: wall(MT_BAND0, 3), l.bay = 8, l.led = r.f() < .5f; break;
    case Style::Tenement: wall(MT_OLD0, 3), l.shops = r.f() < .7f, l.units = true, l.balcony = r.f() < .4f, l.bay = 9.6f; break;
    case Style::Row: r.f() < .6f ? wall(MT_OLD0, 3) : wall(MT_FLAT0, 3); l.bay = 8.4f; break;
    case Style::House: wall(MT_VILLA0, 2), l.bay = 12, l.story = 6.4f, l.roof = MT_ROOF2; break;
    case Style::Villa: case Style::Court: case Style::Classic: wall(MT_VILLA0, 2), l.bay = 13, l.story = 7.6f, l.trim = MT_WALL2; break;
    case Style::Mall: wall(MT_GLASS0, 3), l.shops = true, l.led = true, l.bay = 11, l.story = 15.2f; break;
    case Style::Shops: wall(MT_FLAT0, 3), l.shops = true, l.units = true; break;
    case Style::Hotel: r.f() < .5f ? wall(MT_BAND0, 3) : wall(MT_FLAT0, 3); l.shops = true, l.crown = true, l.story = 15.2f; break;
    case Style::Hospital: l.wall = MT_BAND0, l.neon = MT_GREEN, l.neon2 = MT_CYAN, l.trim = MT_WALL2, l.story = 15.2f; break;
    case Style::Civic: wall(MT_BAND0, 3), l.story = 15.2f, l.bay = 11, l.led = true; break;
    case Style::Warehouse: case Style::Factory: case Style::Tanks: wall(MT_PANEL0, 2), l.bay = 16, l.story = 9, l.roof = MT_ROOF2, l.trim = MT_STEEL; break;
    case Style::Garage: l.wall = MT_WALL1, l.trim = MT_WALL0, l.bay = 8, l.story = 9; break;
    case Style::Campus: wall(MT_GLASS0, 3), l.bay = 11, l.story = 15.2f, l.led = true, l.trim = MT_WALL2; break;
    case Style::DataCenter: wall(MT_PANEL0, 2), l.bay = 14, l.story = 11, l.led = true, l.trim = MT_STEEL; break;
    case Style::Observatory: l.wall = MT_WALL2, l.bay = 8, l.story = 8, l.led = true; break;
    default: l.wall = MT_WALL1, l.bay = 6, l.story = 6, l.shops = true; break;
  }
  if (d == District::RedDistrict && r.f() < .5f) l.neon = r.f() < .6f ? MT_MAGENTA : MT_RED;
  return l;
}
// Pared con ventanas, partida en altura para que la luz de la calle se note abajo
void windows(const Face& f, const Look& l, float lift, float base, float y0, float y1, float phase) {
  const float cut = base + 22;
  auto part = [&](float a, float b) { if (b - a > .05f) f.rect(l.wall, 0, a, f.w, b, 0, {phase, -(b - lift) / l.story}, {phase + f.w / l.bay, -(a - lift) / l.story}); };
  if (y0 < cut - 6 && y1 > cut + 6) part(y0, cut), part(cut, y1);
  else part(y0, y1);
}
void parapet(Mesher& m, const Box& b, Mt t, float h, float w) {
  m.box(t, {b.x0, b.y1, b.z1 - w}, {b.x1, b.y1 + h, b.z1}, 3, 8), m.box(t, {b.x0, b.y1, b.z0}, {b.x1, b.y1 + h, b.z0 + w}, 3, 8);
  m.box(t, {b.x0, b.y1, b.z0 + w}, {b.x0 + w, b.y1 + h, b.z1 - w}, 3, 8 | 16 | 32), m.box(t, {b.x1 - w, b.y1, b.z0 + w}, {b.x1, b.y1 + h, b.z1 - w}, 3, 8 | 16 | 32);
}
void flatRoof(Mesher& m, const Box& b, Mt t) { m.quad(t, {b.x0, b.y1, b.z1}, {b.x1, b.y1, b.z1}, {b.x1, b.y1, b.z0}, {b.x0, b.y1, b.z0}, {0, (b.z1 - b.z0) / 8}, {(b.x1 - b.x0) / 8, (b.z1 - b.z0) / 8}, {(b.x1 - b.x0) / 8, 0}, {0, 0}); }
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
// Locales a pie de calle: escaparates, toldos, puertas y rotulos
void shopfront(const Face& f, const Building& b, const Look& l, float y, float h, bool detail, uint32_t salt) {
  const int n = std::max(1, (int)(f.w / 5.2f));
  const float s = f.w / (float)n;
  for (int i = 0; i < n; ++i) {
    const uint32_t k = hash(b.seed + salt, (uint32_t)i);
    const float a = s * (float)i, u = (k & 3) * .25f, v = (k >> 2 & 1) * .5f;
    if ((k >> 5 & 7) == 0) f.rect(MT_SHUTTER, a + .3f, y, a + s - .3f, y + h - .7f, .02f, {0, 0}, {1.5f, 1});
    else f.rect(MT_SHOP, a + .2f, y, a + s - .2f, y + h - .5f, .02f, {u + .004f, v + .012f}, {u + .246f, v + .488f});
    if (!detail) continue;
    if (k >> 8 & 1) f.slab((k >> 9 & 1) ? l.trim : MT_STEEL, a + .2f, y + h - .55f, a + s - .2f, y + h - .4f, 0, 1.1f);
    if ((k >> 10 & 3) < 3) f.sign((int)(k >> 12 & 31), a + .4f, y + h - .30f, a + s - .4f, y + h + .55f, .16f);
    if (k >> 17 & 1) {  // banderola vertical
      const float x = a + s - .15f;
      f.m.box((k >> 18 & 1) ? l.neon : l.neon2, {std::min(f.at(x, 0, .1f).x, f.at(x - .08f, 0, 1.0f).x), y + h + .8f, std::min(f.at(x, 0, .1f).z, f.at(x - .08f, 0, 1.0f).z)}, {std::max(f.at(x, 0, .1f).x, f.at(x - .08f, 0, 1.0f).x), y + h + 3.2f, std::max(f.at(x, 0, .1f).z, f.at(x - .08f, 0, 1.0f).z)});
    }
  }
}
// Interior visible de un local: suelo, techo, paredes, luces y muebles
void interior(Mesher& m, const Building& b, const Box* q, int n, const Look& l) {
  const float W = b.w() / 2, D = b.d() / 2, y = b.y + kCurb, h = q[0].y0, t = .5f;
  const bool big = b.room == ROOM_GARAGE || b.room == ROOM_WAREHOUSE;
  m.shade = .85f;
  m.quad(big ? MT_CONCRETE : MT_FLOOR, {-W, y, D}, {W, y, D}, {W, y, -D}, {-W, y, -D}, {0, b.d() / 5}, {b.w() / 5, b.d() / 5}, {b.w() / 5, 0}, {0, 0});
  m.quad(MT_WALL1, {-W, h, -D}, {W, h, -D}, {W, h, D}, {-W, h, D}, {0, 0}, {b.w() / 5, 0}, {b.w() / 5, b.d() / 5}, {0, b.d() / 5});
  const Mt in = big ? MT_PANEL1 : b.room == ROOM_CLINIC ? MT_WALL2 : b.room == ROOM_BAR ? MT_WALL1 : MT_WALL0;
  auto wall = [&](V3 a, V3 c, float len) { m.quad(in, a, c, {c.x, h, c.z}, {a.x, h, a.z}, {0, (h - y) / 4}, {len / 4, (h - y) / 4}, {len / 4, 0}, {0, 0}); };
  if (b.room != ROOM_GARAGE) {
    wall({-W + t, y, D - t}, {-W + t, y, -D + t}, b.d()), wall({W - t, y, -D + t}, {W - t, y, D - t}, b.d());
    if (b.room != ROOM_WAREHOUSE) wall({-W + t, y, -D + t}, {W - t, y, -D + t}, b.w());
  }
  const int rows = std::max(1, (int)(b.d() / 6));
  const Mt lamp = b.room == ROOM_BAR ? l.neon : b.room == ROOM_CLINIC ? MT_GREEN : b.room == ROOM_ARMORY ? MT_AMBER : MT_WHITE;
  for (int i = 0; i < rows; ++i) { const float z = -D + b.d() * ((float)i + .5f) / (float)rows; m.quad(lamp, {-W * .7f, h - .06f, z - .12f}, {W * .7f, h - .06f, z - .12f}, {W * .7f, h - .06f, z + .12f}, {-W * .7f, h - .06f, z + .12f}); }
  // Muebles: los mismos volumenes con los que se choca
  const int first = b.room == ROOM_GARAGE ? 3 : b.room == ROOM_WAREHOUSE ? 7 : 6;
  for (int i = first; i < n; ++i) {
    const Box& k = q[i];
    if (b.room == ROOM_GARAGE) m.box(MT_WALL0, {k.x0, y, k.z0}, {k.x1, k.y1, k.z1}, 3, 12);
    else if (b.room == ROOM_WAREHOUSE) m.box(MT_CRATE, {k.x0, y, k.z0}, {k.x1, k.y1, k.z1}, 1.3f, 8);
    else if (i == first) { m.box(b.room == ROOM_BAR ? MT_WALL1 : MT_STEEL, {k.x0, y, k.z0}, {k.x1, k.y1, k.z1}, 2, 8); m.box(l.neon, {k.x0 - .03f, k.y1 - .16f, k.z0}, {k.x0, k.y1 - .08f, k.z1}, 0, 8); }
    else m.box(MT_SHELF, {k.x0, y, k.z0}, {k.x1, k.y1, k.z1}, 2.2f, 8);
  }
  if (b.room == ROOM_BAR || b.room == ROOM_ARMORY || b.room == ROOM_STORE) { const Box k{-W + t, -D + t, W - t, D - t, y, h}; const Face f{m, {-W + t, 0, -D + t + .04f}, {1, 0, 0}, {0, 0, 1}, k.x1 - k.x0, y, h}; b.room == ROOM_STORE ? f.rect(MT_SHELF, 1, y + .3f, f.w - 1, h - .8f, 0, {0, 0}, {f.w / 3, 1}) : f.screen((int)(b.seed & 7), f.w * .25f, y + 1.2f, f.w * .75f, h - .3f, 0); }
  m.shade = 1;
}
bool ornate(Style s) { return s == Style::Setback || s == Style::Corner || s == Style::Tenement || s == Style::Hotel || s == Style::Hospital || s == Style::Civic || s == Style::Slab || s == Style::Cross; }
}  // namespace

void buildBuilding(Mesher& m, int index, int lod) {
  const Building& b = city->bld_[index];
  int n;
  const Box* q = city->boxes(index, n);
  const Look l = lookOf(b);
  Rng r(b.seed ^ 0xA7A7);
  const float y = b.y, H = buildingHeight(b), phase = (float)r.i(4) * .25f;
  const bool near = lod == 0;
  const float LIFT = near ? .06f : .22f;
  m.street = y;
  const float ground = b.room ? 4.f : l.shops ? 4.f : 0;
  const int solid = b.room ? (b.room == ROOM_GARAGE ? 1 : 1) : n;
  for (int i = 0; i < n; ++i) {
    const Box& k = q[i];
    if (b.room && i >= solid) {  // paredes exteriores de la planta baja hueca
      const bool wall = b.room == ROOM_GARAGE ? i <= 2 || i == n - 1 : b.room == ROOM_WAREHOUSE ? i <= 6 : i <= 5;
      if (!wall) continue;
      for (int s = 0; s < 4; ++s) {
        const Face f = faceOf(m, k, s);
        const float px = f.at(f.w / 2, 0, .1f).x, pz = f.at(f.w / 2, 0, .1f).z;
        if (fabsf(px) < b.w() / 2 && fabsf(pz) < b.d() / 2 && !(near && f.w < .6f)) continue;  // la cara de dentro va con el interior
        if (s == 0 && k.z1 > b.d() / 2 - .1f && b.room != ROOM_WAREHOUSE && b.room != ROOM_GARAGE && f.w > 2) shopfront(f, b, l, y, 3.9f, false, (uint32_t)i);
        else f.plain(b.room == ROOM_WAREHOUSE ? l.wall : MT_WALL0, 0, y - 3, f.w, k.y1, 0, b.room == ROOM_WAREHOUSE ? 9 : 4);
      }
      continue;
    }
    for (int s = 0; s < 4; ++s) {
      if (covered(q, n, i, s, k.y0, k.y1)) continue;
      const Face f = faceOf(m, k, s);
      const bool bottom = k.y0 < y;
      const float base = bottom ? y - 9 : k.y0, foot = bottom ? y : k.y0;
      if (b.style == Style::Tanks || (b.style == Style::Factory && i >= 2)) { f.plain(i & 1 ? MT_PANEL0 : MT_ROOF2, 0, base, f.w, k.y1, 0, 6); continue; }
      if (bottom) f.plain(l.trim, 0, base, f.w, foot + (ground > 0 ? 0 : .5f), 0);
      if (bottom && ground > 0 && !b.room) {
        const bool front = s == 0 || (s & 1 && hash(b.seed, (uint32_t)s) % 3 == 0);
        if (front && f.w > 3) shopfront(f, b, l, y, ground, near, (uint32_t)(s * 7 + i));
        f.plain(MT_WALL1, 0, y, f.w, y + ground, 0);
        if (!front && near && f.w > 6)  // lateral ciego: carteles, tubos de neon y persianas
          for (int c = 0; c < (int)(f.w / 6); ++c) {
            const uint32_t z = hash(b.seed + 400 + (uint32_t)s, (uint32_t)c);
            const float a = 1 + (float)c * 6 + (float)(z & 7) * .3f;
            if (z >> 4 & 1) f.screen((int)(z >> 5 & 7), a, y + 1, a + 1.5f, y + 2.6f, .05f);
            else if (z >> 8 & 1) f.rect(MT_SHUTTER, a, y, a + 3, y + 2.7f, .04f, {0, 0}, {1.2f, 1});
            if (z >> 9 & 1) f.rect(z >> 10 & 1 ? l.neon : l.neon2, a - .5f, y + 3.3f, a + 3.4f, y + 3.42f, .08f, {}, {});
          }
      }
      const float w0 = bottom ? y + maxF2(ground, .5f) : k.y0;
      if (b.style == Style::Garage && !b.room) { f.plain(MT_WALL1, 0, w0, f.w, k.y1, 0); }
      else if (b.style == Style::Garage) {  // plantas abiertas: franja oscura y petos
        for (float h = k.y0; h < k.y1 - 1; h += 4.5f) { f.plain(MT_WALL0, 0, h, f.w, minF2(h + 1.3f, k.y1), 0); f.rect(MT_STEEL, 0, h + 1.3f, f.w, minF2(h + 4.5f, k.y1), -.02f, {}, {}); if (near) f.plain(l.neon, 0, h + 1.12f, f.w, h + 1.2f, .03f); }
      } else windows(f, l, y + ground, y, w0, k.y1, phase + (float)s * .25f);
      // Aristas iluminadas: lo que define las torres de noche
      if (l.led && k.y1 - k.y0 > 9 && !(b.style == Style::Campus && i == 3)) {
        const float e = maxF2(.22f, H * .0032f);
        if ((s & 1) == 0 || near) f.rect(s & 1 ? l.neon2 : l.neon, 0, maxF2(k.y0, y + 5), e, k.y1, LIFT, {}, {}), f.rect(s & 1 ? l.neon2 : l.neon, f.w - e, maxF2(k.y0, y + 5), f.w, k.y1, LIFT, {}, {});
        f.rect(l.neon, 0, k.y1 - e * 1.6f, f.w, k.y1, LIFT, {}, {});
      }
      if (!near) continue;
      // Relieve de cerca: cornisas, balcones, aparatos de aire, tuberias
      const float top = minF2(k.y1, y + 34);
      if (l.balcony && f.w > 6 && !(s & 1))
        for (float h = maxF2(k.y0, y + maxF2(ground, 3.2f)); h < top - 2.5f; h += 3.2f)
          for (int c = 0; c < (int)(f.w / 6.4f); ++c) { const float a = 1 + (float)c * 6.4f; if (hash01(b.seed + (uint32_t)c * 31, (uint32_t)(h * 7)) < .55f) f.slab(MT_WALL1, a, h, a + 3.4f, h + .9f, 0, 1.1f); }
      if (l.units && f.w > 4)
        for (int c = 0; c < 7; ++c) { const uint32_t z = hash(b.seed + (uint32_t)s * 91, (uint32_t)(c + i * 13)); const float a = 1 + (float)(z & 255) / 256 * (f.w - 3), h = maxF2(k.y0, y + 4.4f) + (float)((z >> 8) % 9) * 3.2f + .3f; if (h < top - 1) f.slab(MT_WALL0, a, h, a + .85f, h + .6f, 0, .45f); }
      if (f.w > 8 && ornate(b.style)) for (float h = maxF2(k.y0, y + ground) + 12.8f; h < top; h += 12.8f) f.slab(l.trim, 0, h - .3f, f.w, h + .1f, 0, .35f, false);
      if (bottom && f.w > 5 && ground == 0 && s == 0 && b.style != Style::Warehouse) {  // portal
        const float c = f.w / 2, w = b.style == Style::Villa || b.style == Style::Classic || b.style == Style::House ? 1.1f : 2.2f;
        f.rect(MT_DOOR, c - w, y, c + w, y + 2.9f, .06f, {0, 0}, {w > 2 ? 2.f : 1.f, 1});
        f.slab(l.trim, c - w - .7f, y + 3.1f, c + w + .7f, y + 3.35f, 0, 1.8f);
        f.plain(l.neon, c - w - .7f, y + 3.02f, c + w + .7f, y + 3.1f, 1.82f);
      }
      if ((b.style == Style::Factory || b.style == Style::Warehouse || b.style == Style::DataCenter) && f.w > 9) {
        for (int c = 0; c < 2; ++c) { const float a = f.w * (.2f + .5f * (float)c); m.box(MT_ROOF2, {minF2(f.at(a, 0, 0).x, f.at(a + .5f, 0, .5f).x), y, minF2(f.at(a, 0, 0).z, f.at(a + .5f, 0, .5f).z)}, {maxF2(f.at(a, 0, 0).x, f.at(a + .5f, 0, .5f).x), minF2(k.y1 - .5f, y + 12), maxF2(f.at(a, 0, 0).z, f.at(a + .5f, 0, .5f).z)}, 3, 8); }
        if (b.style == Style::Factory && s == 0) f.rect(MT_SHUTTER, f.w * .36f, y, f.w * .36f + 4.6f, y + 4, .05f, {0, 0}, {2, 1});
      }
    }
    // Cubiertas
    if ((b.style == Style::House || (b.style == Style::Classic && i == 0) || b.style == Style::Row) && k.y1 > y + 4) {  // a dos aguas
      const float e = .5f, rise = (k.z1 - k.z0) * (b.style == Style::Row ? .22f : .34f), zm = (k.z0 + k.z1) / 2, x0 = k.x0 - e, x1 = k.x1 + e, lift = k.y1;
      const float L = (x1 - x0) / 3, S = len({0, rise, (k.z1 - k.z0) / 2 + e}) / 3;
      m.quad(l.roof, {x0, lift - .1f, k.z1 + e}, {x1, lift - .1f, k.z1 + e}, {x1, lift + rise, zm}, {x0, lift + rise, zm}, {0, S}, {L, S}, {L, 0}, {0, 0});
      m.quad(l.roof, {x1, lift - .1f, k.z0 - e}, {x0, lift - .1f, k.z0 - e}, {x0, lift + rise, zm}, {x1, lift + rise, zm}, {0, S}, {L, S}, {L, 0}, {0, 0});
      const uint8_t ao[3] = {200, 200, 160};
      m.tri(l.trim, {k.x1, lift, k.z1}, {k.x1, lift, k.z0}, {k.x1, lift + rise, zm}, ao), m.tri(l.trim, {k.x0, lift, k.z0}, {k.x0, lift, k.z1}, {k.x0, lift + rise, zm}, ao);
    } else if (b.style == Style::Observatory && i == 1) {  // cupula
      const float R = (k.x1 - k.x0) * .7f, cx = (k.x0 + k.x1) / 2, cz = (k.z0 + k.z1) / 2;
      const int g = near ? 10 : 6;
      for (int j = 0; j < (near ? 3 : 2); ++j)
        for (int a = 0; a < g; ++a) {
          const float p0 = (float)j / (near ? 3 : 2) * PI / 2, p1 = (float)(j + 1) / (near ? 3 : 2) * PI / 2, t0 = 2 * PI * (float)a / (float)g, t1 = 2 * PI * (float)(a + 1) / (float)g;
          auto P = [&](float p, float t) { return V3{cx + sinF(t) * cosF(p) * R, k.y1 - 1 + sinF(p) * R, cz + cosF(t) * cosF(p) * R}; };
          m.quad(a == 1 ? MT_CYAN : MT_WALL2, P(p0, t0), P(p0, t1), P(p1, t1), P(p1, t0));
        }
    } else {
      flatRoof(m, k, l.roof);
      if (near && k.y1 - y < 60) parapet(m, k, l.trim, .7f, .25f);
    }
  }
  if (b.room && near) interior(m, b, q, n, l);
  // Azoteas y remates
  const Box& t = q[0];
  int hi = 0;
  for (int i = 1; i < solid; ++i) if (q[i].y1 > q[hi].y1) hi = i;
  const Box& top = q[hi];
  const float cx = (top.x0 + top.x1) / 2, cz = (top.z0 + top.z1) / 2, tw = top.x1 - top.x0, td = top.z1 - top.z0;
  if (l.crown) {
    const float h = 1.6f + H * .012f;
    const int kind = (int)(b.seed >> 5 & 3);
    if (kind == 0) for (int s = 0; s < 4; ++s) faceOf(m, top, s).rect(l.neon2, 0, top.y1 - h * 2, s & 1 ? td : tw, top.y1 - h, .08f, {}, {});
    if (kind == 1) m.box(l.neon, {cx - tw * .3f, top.y1, cz - td * .3f}, {cx + tw * .3f, top.y1 + h, cz + td * .3f}, 0, 8);
    if (kind >= 2) m.box(MT_STEEL, {cx - .4f, top.y1, cz - .4f}, {cx + .4f, top.y1 + H * .12f, cz + .4f}, 0, 8), m.box(MT_RED, {cx - .5f, top.y1 + H * .12f, cz - .5f}, {cx + .5f, top.y1 + H * .12f + .8f, cz + .5f}, 0, 8);
  }
  if (H > 26 || b.style == Style::Hotel || b.style == Style::Mall) {  // pantalla o rotulo gigante
    const int s = (int)(hash(b.seed, 77) & 1);
    const Face f = faceOf(m, b.style == Style::Mall ? t : top, s);
    const float w = minF2(f.w * .8f, 16), a = (f.w - w) / 2;
    if (hash(b.seed, 5) % 3 == 0) f.screen((int)(b.seed >> 9 & 7), a, maxF2(f.y1 - w * 1.5f, maxF2(f.y0, y + 9)), a + w, f.y1 - w * .5f, .25f);
    else f.sign((int)(b.seed >> 11 & 31), a, f.y1 - w * .30f, a + w, f.y1 - w * .30f + w * .2f, .3f);
  }
  if (b.style == Style::Hospital) { const Face f = faceOf(m, q[1], 0); const float c = f.w / 2, h = q[1].y1 - 4; f.rect(MT_GREEN, c - .7f, h - 2.4f, c + .7f, h + 2.4f, .2f, {}, {}), f.rect(MT_GREEN, c - 2.4f, h - .7f, c + 2.4f, h + .7f, .22f, {}, {}); }
  if (!near) return;
  for (int i = 0; i < 3 && H < 90; ++i) {  // depositos, aire y antenas en la cubierta
    const float w = 1 + 1.6f * r.f(), x = mix(top.x0 + 2, top.x1 - 2 - w, r.f()), z = mix(top.z0 + 2, top.z1 - 2 - w, r.f());
    if (top.x1 - top.x0 < 8 || top.z1 - top.z0 < 8 || b.style == Style::House || b.style == Style::Row || b.style == Style::Classic || b.style == Style::Observatory) break;
    m.box(r.f() < .5f ? MT_ROOF2 : MT_WALL0, {x, top.y1, z}, {x + w, top.y1 + 1 + r.f() * 1.4f, z + w * .8f}, 2, 8);
    if (r.f() < .3f) m.box(MT_STEEL, {x, top.y1, z}, {x + .12f, top.y1 + 5, z + .12f}, 0, 12);
  }
  if (b.style == Style::Villa || b.style == Style::Court) {  // piscina en el jardin
    const float w = b.w() * .32f, x = b.style == Style::Court ? 0 : (b.seed & 1 ? 1.f : -1.f) * b.w() * .18f, z = b.style == Style::Court ? b.d() * .12f : b.d() / 2 + 3.4f, py = y + kCurb;
    m.quad(MT_WALL2, {x - w / 2 - .7f, py + .12f, z + 2.4f}, {x + w / 2 + .7f, py + .12f, z + 2.4f}, {x + w / 2 + .7f, py + .12f, z - 2.4f}, {x - w / 2 - .7f, py + .12f, z - 2.4f});
    m.quad(MT_POOL, {x - w / 2, py + .16f, z + 1.7f}, {x + w / 2, py + .16f, z + 1.7f}, {x + w / 2, py + .16f, z - 1.7f}, {x - w / 2, py + .16f, z - 1.7f});
  }
  if (b.style == Style::Classic) for (int i = 0; i < 4; ++i) { const float x = b.w() * (-.18f + .12f * (float)i), z = b.d() / 2 - .4f; m.box(MT_WALL2, {x - .22f, y, z - .22f}, {x + .22f, y + H - 1.2f, z + .22f}, 0, 12); }
  if (b.style == Style::Tanks) for (int i = 0; i < n; ++i) { const Box& k = q[i]; m.box(MT_AMBER, {k.x0 - .04f, k.y1 - .8f, k.z0 - .04f}, {k.x1 + .04f, k.y1 - .6f, k.z1 + .04f}, 0, 12); }
  if (b.style == Style::Factory) for (int i = 2; i < n; ++i) { const Box& k = q[i]; m.box(MT_RED, {k.x0 - .05f, k.y1 - 1.2f, k.z0 - .05f}, {k.x1 + .05f, k.y1 - .9f, k.z1 + .05f}, 0, 12); }
}

// ---- Sector lejano: volumenes con fachada, el terreno a grandes trazos y nada mas ----------------------------
void buildFar(Mesher& m, int sector) {
  const float X = (float)(sector % kSectors * kSector), Z = (float)(sector / kSectors * kSector);
  const V3 o{X, 0, Z};
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 4; ++i) {
      const float x0 = X + (float)i * 32, z0 = Z + (float)j * 32;
      int kind[G_COUNT] = {};
      for (int a = 0; a < 16; ++a) ++kind[city->cell(x0 + 4 + (float)(a & 3) * 8, z0 + 4 + (float)(a >> 2) * 8)];
      if (kind[G_WATER] >= 14) continue;
      const int wild = kind[G_WILD] + kind[G_ROCK] + kind[G_RURAL];
      const Mt t = wild > 7 ? MT_TERRAIN : kind[G_PARK] > 6 ? MT_PARK : kind[G_ROAD] + kind[G_CROSS] > 6 ? MT_ASPHALT : kind[G_YARD] > 4 ? MT_YARD : MT_CONCRETE;
      auto P = [&](float x, float z) { return V3{x - X, city->terrain(minF2(x, 2047), minF2(z, 2047)) - .3f, z - Z}; };
      m.street = -1e6f, m.shade = wild > 7 ? 1.5f : .8f;
      const float k = 32 / 9.f;
      m.quad(t, P(x0, z0 + 32), P(x0 + 32, z0 + 32), P(x0 + 32, z0), P(x0, z0), {0, k}, {k, k}, {k, 0}, {0, 0});
    }
  m.shade = 1;
  for (int j = (int)Z / City::kBin; j < (int)(Z + kSector) / City::kBin; ++j)
    for (int i = (int)X / City::kBin; i < (int)(X + kSector) / City::kBin; ++i) {
      int n;
      const uint16_t* l = city->bin(i, j, n);
      for (int k = 0; k < n; ++k) {
        const Building& b = city->bld_[l[k]];
        if ((int)b.x / City::kBin != i || (int)b.z / City::kBin != j) continue;  // cada edificio, en la casilla de su centro
        int nb;
        const Box* q = city->boxes(l[k], nb);
        const Look s = lookOf(b);
        m.street = b.y;
        for (int e = 0; e < (b.room ? 1 : nb); ++e) {
          Box a = q[e];
          if (a.y0 < b.y || b.room) a.y0 = b.y - 4;
          if (a.y1 - b.y < 9 && e) continue;
          auto P = [&](float x, float y, float z) { return b.world({x, y, z}) - o; };
          const float v0 = -(a.y0 - b.y) / s.story, v1 = -(a.y1 - b.y) / s.story, w = (a.x1 - a.x0) / s.bay, d = (a.z1 - a.z0) / s.bay;
          m.quad(s.wall, P(a.x0, a.y0, a.z1), P(a.x1, a.y0, a.z1), P(a.x1, a.y1, a.z1), P(a.x0, a.y1, a.z1), {0, v0}, {w, v0}, {w, v1}, {0, v1});
          m.quad(s.wall, P(a.x1, a.y0, a.z1), P(a.x1, a.y0, a.z0), P(a.x1, a.y1, a.z0), P(a.x1, a.y1, a.z1), {0, v0}, {d, v0}, {d, v1}, {0, v1});
          m.quad(s.wall, P(a.x1, a.y0, a.z0), P(a.x0, a.y0, a.z0), P(a.x0, a.y1, a.z0), P(a.x1, a.y1, a.z0), {0, v0}, {w, v0}, {w, v1}, {0, v1});
          m.quad(s.wall, P(a.x0, a.y0, a.z0), P(a.x0, a.y0, a.z1), P(a.x0, a.y1, a.z1), P(a.x0, a.y1, a.z0), {0, v0}, {d, v0}, {d, v1}, {0, v1});
          m.quad(MT_ROOF, P(a.x0, a.y1, a.z1), P(a.x1, a.y1, a.z1), P(a.x1, a.y1, a.z0), P(a.x0, a.y1, a.z0));
          if ((s.led || s.crown) && a.y1 - b.y > 40) {  // la corona se ve desde toda la ciudad
            const float h = 1.5f + (a.y1 - b.y) * .008f, g = .15f;
            m.quad(s.neon, P(a.x0 - g, a.y1 - h, a.z1 + g), P(a.x1 + g, a.y1 - h, a.z1 + g), P(a.x1 + g, a.y1, a.z1 + g), P(a.x0 - g, a.y1, a.z1 + g));
            m.quad(s.neon, P(a.x1 + g, a.y1 - h, a.z1 + g), P(a.x1 + g, a.y1 - h, a.z0 - g), P(a.x1 + g, a.y1, a.z0 - g), P(a.x1 + g, a.y1, a.z1 + g));
            m.quad(s.neon, P(a.x1 + g, a.y1 - h, a.z0 - g), P(a.x0 - g, a.y1 - h, a.z0 - g), P(a.x0 - g, a.y1, a.z0 - g), P(a.x1 + g, a.y1, a.z0 - g));
            m.quad(s.neon, P(a.x0 - g, a.y1 - h, a.z0 - g), P(a.x0 - g, a.y1 - h, a.z1 + g), P(a.x0 - g, a.y1, a.z1 + g), P(a.x0 - g, a.y1, a.z0 - g));
          }
        }
      }
    }
  m.street = 0;
}

// ---- Suelo -------------------------------------------------------------------------------------------------
uint32_t buildPaving(const MatRef* mat, int sector, uint8_t* out, uint32_t room, Mesh& mesh) {
  mesh = Mesh{};
  const uint32_t a = city->partOf_[sector], e = city->partOf_[sector + 1];
  if (a == e) return 0;
  uint32_t nv = 0, ni = 0;
  for (uint32_t i = a; i < e; ++i) nv += city->part_[i].nv, ni += city->part_[i].nt * 3u;
  const uint32_t need = nv * (uint32_t)sizeof(PVtx) + (e - a) * (uint32_t)sizeof(Cluster) + ni + 16;
  if (need > room) return 0;
  const float X = (float)(sector % kSectors * kSector), Z = (float)(sector / kSectors * kSector);
  PVtx* v = (PVtx*)out;
  Cluster* cl = (Cluster*)(out + nv * sizeof(PVtx));
  uint8_t* ix = (uint8_t*)(cl + (e - a));
  constexpr float sc = 1 / 100.f;  // 1 cm: el sector llega a 200 m desde su origen y la montana a 200 de alto
  mesh.v = v, mesh.cl = cl, mesh.idx = ix, mesh.scale = sc, mesh.nv = nv, mesh.nidx = ni, mesh.ncl = e - a;
  V3 LO{1e9f, 1e9f, 1e9f}, HI{-1e9f, -1e9f, -1e9f};
  uint32_t vo = 0, io = 0;
  for (uint32_t i = a; i < e; ++i, ++cl) {
    const GroundPart& p = city->part_[i];
    const MatRef& m = mat[p.mat];
    *cl = Cluster{};
    cl->tex = m.tex, cl->pal = m.pal, cl->flags = (uint8_t)(m.flags | (p.mat == M_PARAPET ? CF_TWOSIDED : 0)), cl->alpha = m.alpha, cl->flags2 = m.flags2, cl->vofs = vo, cl->iofs = io, cl->nv = p.nv, cl->nt = p.nt, cl->coneSin = 255;
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    const float lift = liftedMat(p.mat) ? kCurb : 0;
    for (int k = 0; k < p.nv; ++k) {
      const GroundVtx& g = city->gv_[p.vofs + (uint32_t)k];
      const float wx = g.x * (1 / 32.f), wz = g.z * (1 / 32.f), x = wx - X, z = wz - Z;
      float y = city->terrain(wx, wz) + lift;
      V3 n{0, 1, 0};
      if (p.wall) {
        const bool top = k & 1;
        y += p.mat == M_CURB ? (top ? kCurb : -.02f) : p.mat == M_QUAY ? (top ? kCurb : 0) : top ? 1.0f : 0;
        if (p.mat == M_QUAY && !top) y = -4;
        n = {0, .5f, 0};
      } else if (wz < 700) n = city->normal(wx, wz);
      lo = {minF2(lo.x, x), minF2(lo.y, y), minF2(lo.z, z)}, hi = {maxF2(hi.x, x), maxF2(hi.y, y), maxF2(hi.z, z)};
      v[vo + (uint32_t)k] = {(int16_t)lroundf(x / sc), (int16_t)lroundf(y / sc), (int16_t)lroundf(z / sc), (int8_t)(n.x * 127), (int8_t)(n.y * 127), (int8_t)(n.z * 127), (uint8_t)(p.mat == M_CURB && !(k & 1) ? 150 : 235), g.u, g.v, 0, 255};
    }
    memcpy(ix + io, city->gi_ + p.iofs, p.nt * 3u);
    const V3 c = (lo + hi) * .5f;
    cl->cx = c.x, cl->cy = c.y, cl->cz = c.z, cl->r = len(hi - c) + .05f;
    LO = {minF2(LO.x, lo.x), minF2(LO.y, lo.y), minF2(LO.z, lo.z)}, HI = {maxF2(HI.x, hi.x), maxF2(HI.y, hi.y), maxF2(HI.z, hi.z)};
    vo += p.nv, io += p.nt * 3u;
  }
  mesh.bound.c = (LO + HI) * .5f, mesh.bound.r = len(HI - mesh.bound.c) + .05f;
  return (need + 15) & ~15u;
}
static bool wildAt(float x, float z) { const uint8_t g = city->cell(x, z); return g == G_WILD || g == G_ROCK || g == G_RURAL || (g == G_CONCRETE && z < 480) || (g == G_BUILDING && z < 420); }
void buildGround(Mesher& m, int sector, bool hills) {
  const float X = (float)(sector % kSectors * kSector), Z = (float)(sector / kSectors * kSector);
  m.street = -1e6f, m.shade = 1;
  // Monte: rejilla de 8 m (cerca) o 16 m
  if (Z < 640) {
    const float s = hills ? 8 : 16;
    auto P = [&](float x, float z) {
      const int i = std::min(kHeightGrid - 1, (int)(x / 8)), j = std::min(kHeightGrid - 1, (int)(z / 8)), h = city->height_[j * kHeightGrid + i];
      return V3{x - X, h * kHeightUnit - (h & 1 ? .32f : 0), z - Z};  // bajo las carreteras, algo hundido
    };
    for (float z = Z; z < Z + kSector; z += s)
      for (float x = X; x < X + kSector; x += s) {
        bool any = false;
        for (float a = 1; a < s && !any; a += 3) for (float b = 1; b < s && !any; b += 3) any = wildAt(x + a, z + b);
        if (!any) continue;
        if (fabsf(z + s / 2 - 176) < 9 && ((x + s > 840 && x < 857) || (x + s > 983 && x < 1000))) continue;  // bocas del tunel
        const V3 a = P(x, z + s), b = P(x + s, z + s), c = P(x + s, z), d = P(x, z);
        const V3 n = norm(cross(b - a, d - a));
        const auto ao = (uint8_t)clampf(150 + 105 * n.y + 30 * (n.x + n.z), 90, 255);
        const float k = s / 14, u = x / 14, w = z / 14;
        const uint8_t A[4] = {ao, ao, ao, ao}, B3[3] = {ao, ao, ao};
        const V2 t[4] = {{u, w + k}, {u + k, w + k}, {u + k, w}, {u, w}};
        if (fabsf((a.y + c.y) - (b.y + d.y)) < .3f) m.quad(MT_TERRAIN, a, b, c, d, t, A);
        else {  // la misma diagonal que usa City::terrain: de (x, z+s) a (x+s, z)
          (void)B3;
          const V2 t1[4] = {t[0], t[1], t[2], t[2]}, t2[4] = {t[0], t[2], t[3], t[3]};
          m.quad(MT_TERRAIN, a, b, c, c, t1, A), m.quad(MT_TERRAIN, a, c, d, d, t2, A);
        }
      }
  }
  // Agua
  bool wet = false;
  for (float z = Z + 4; z < Z + kSector && !wet; z += 8) for (float x = X + 4; x < X + kSector && !wet; x += 8) wet = city->cell(x, z) == G_WATER;
  if (wet)
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i) { const float x = (float)i * 64, z = (float)j * 64; m.quad(MT_WATER, {x, -1.1f, z + 64}, {x + 64, -1.1f, z + 64}, {x + 64, -1.1f, z}, {x, -1.1f, z}, {0, 4}, {4, 4}, {4, 0}, {0, 0}); }
  // Tableros
  for (int i = 0; i < city->nDeck; ++i) {
    const Deck& d = city->deck_[i];
    const float mx = (d.x0 + d.x1) / 2, mz = (d.z0 + d.z1) / 2;
    if (d.kind == 0 ? (int)mx / kSector != sector % kSectors || (int)mz / kSector != sector / kSectors : (int)(d.x0 + 1) / kSector > sector % kSectors || (int)d.x1 / kSector < sector % kSectors || (int)mz / kSector != sector / kSectors) continue;
    const V3 a{d.x0 - X, d.y0, d.z0 - Z}, b{d.x1 - X, d.y1, d.z1 - Z};
    auto side = [&](int k) {  // normal de la junta con el tramo vecino, para que la curva no se abra
      const Deck& e = city->deck_[k < 0 || k >= city->nDeck || city->deck_[k].kind != d.kind ? i : k];
      const V3 u = norm({d.x1 - d.x0, 0, d.z1 - d.z0}), w = norm({e.x1 - e.x0, 0, e.z1 - e.z0}), t = norm(u + w);
      return V3{t.z, 0, -t.x} * (d.half / maxF2(.5f, dot(t, u)));
    };
    const V3 r0 = side(i - 1), r1 = side(i + 1);  // hacia la izquierda de la marcha
    const float L = len(b - a);
    if (d.kind == 0) {
      const V3 u{0, 1, 0};
      const float v0 = 0, v1 = L / 15;
      m.quad(MT_AVENUE, a + r0, a - r0, b - r1, b + r1, {0, v0}, {1, v0}, {1, v1}, {0, v1});
      for (float s : {1.f, -1.f}) {
        const V3 p = a + r0 * s, q = b + r1 * s, w0 = r0 * (s * .03f), w1 = r1 * (s * .03f);
        const V3 p2 = p + w0, q2 = q + w1;
        auto face = [&](Mt t, V3 A, V3 B, V3 C, V3 D) { s > 0 ? m.quad(t, A, B, C, D) : m.quad(t, B, A, D, C); };
        face(MT_WALL0, p2 - u * 1.1f, q2 - u * 1.1f, q2 + u * .95f, p2 + u * .95f);        // por fuera
        face(MT_CYAN, p2 + w0 * .3f - u * .1f, q2 + w1 * .3f - u * .1f, q2 + w1 * .3f + u * .08f, p2 + w0 * .3f + u * .08f);
        face(MT_WALL0, q + u * 0.f, p + u * 0.f, p + u * .95f, q + u * .95f);              // por dentro
        face(MT_WALL0, p2 + u * .95f, q2 + u * .95f, q + u * .95f, p + u * .95f);
      }
      m.quad(MT_WALL1, a - r0 - u * 1.1f, a + r0 - u * 1.1f, b + r1 - u * 1.1f, b - r1 - u * 1.1f);
      if (d.pillar) {
        const float g = city->terrain(d.x0, d.z0) - .5f;
        m.box(MT_WALL0, {a.x - .85f, g, a.z - .85f}, {a.x + .85f, a.y - 1.9f, a.z + .85f}, 4, 12);
        const V3 t = r0 * .72f;
        const V3 f = norm(b - a) * .8f;
        m.quad(MT_WALL1, a + t - f - u * 1.1f, a - t - f - u * 1.1f, a - t * .3f - f - u * 2.1f, a + t * .3f - f - u * 2.1f), m.quad(MT_WALL1, a - t + f - u * 1.1f, a + t + f - u * 1.1f, a + t * .3f + f - u * 2.1f, a - t * .3f + f - u * 2.1f);
        m.box(MT_MAGENTA, {a.x - .88f, a.y - 3.1f, a.z - .88f}, {a.x + .88f, a.y - 2.95f, a.z + .88f}, 0, 12);
      }
    } else {  // tunel: solo el trozo que cae en este sector
      const float x0 = maxF2(d.x0, X) - X, x1 = minF2(d.x1, X + kSector) - X, z0 = d.z0 - d.half - Z, z1 = d.z0 + d.half - Z, y = d.y0, h = 6;
      m.shade = .8f;
      const float u = (x1 - x0) / 10, w = (x1 - x0) / 5;
      m.quad(MT_RURAL, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, {x0, y, z1}, {0, 0}, {1, 0}, {1, u}, {0, u});
      m.quad(MT_WALL1, {x0, y, z0}, {x1, y, z0}, {x1, y + h, z0}, {x0, y + h, z0}, {0, 1}, {w, 1}, {w, 0}, {0, 0});
      m.quad(MT_WALL1, {x1, y, z1}, {x0, y, z1}, {x0, y + h, z1}, {x1, y + h, z1}, {0, 1}, {w, 1}, {w, 0}, {0, 0});
      m.quad(MT_WALL1, {x0, y + h, z0}, {x1, y + h, z0}, {x1, y + h, z1}, {x0, y + h, z1}, {0, 0}, {w, 0}, {w, 2}, {0, 2});
      for (float x = ceilf(x0 / 8) * 8; x + 4 < x1; x += 8) m.quad(MT_AMBER, {x, y + h - .05f, z0 + 2.2f}, {x + 4, y + h - .05f, z0 + 2.2f}, {x + 4, y + h - .05f, z0 + 2.6f}, {x, y + h - .05f, z0 + 2.6f}), m.quad(MT_CYAN, {x, y + 1.0f, z0 + .03f}, {x + 5, y + 1.0f, z0 + .03f}, {x + 5, y + 1.12f, z0 + .03f}, {x, y + 1.12f, z0 + .03f});
      m.shade = 1;
      for (int e = 0; e < 2; ++e) {  // portales
        const float x = (e ? d.x1 : d.x0) - X, o = e ? 1.f : -1.f, zc = d.z0 - Z, R = 17, T = 15;
        if (x < -.1f || x > kSector + .1f) continue;
        auto slab = [&](Mt t, float za, float zb, float ya, float yb, float off) { const V3 p{x + off, y + ya, za}, q{x + off, y + ya, zb}, s{x + off, y + yb, zb}, v{x + off, y + yb, za}; const float a2 = (zb - za) / 5, b2 = (yb - ya) / 5; e ? m.quad(t, q, p, v, s, {0, b2}, {a2, b2}, {a2, 0}, {0, 0}) : m.quad(t, p, q, s, v, {0, b2}, {a2, b2}, {a2, 0}, {0, 0}); };
        slab(MT_WALL0, zc - R, z0, -3, T, 0), slab(MT_WALL0, z1, zc + R, -3, T, 0), slab(MT_WALL0, z0, z1, h, T, 0);
        slab(MT_CYAN, z0 - .4f, z1 + .4f, h, h + .3f, o * .05f), slab(MT_CYAN, z0 - .4f, z0, 0, h, o * .05f), slab(MT_CYAN, z1, z1 + .4f, 0, h, o * .05f);
        const float ex = x - o * 18;
        m.quad(MT_WALL1, {minF2(x, ex), y + T, zc + R}, {maxF2(x, ex), y + T, zc + R}, {maxF2(x, ex), y + T, zc - R}, {minF2(x, ex), y + T, zc - R}, {0, 7}, {4, 7}, {4, 0}, {0, 0});
      }
    }
  }
}
}  // namespace nr
