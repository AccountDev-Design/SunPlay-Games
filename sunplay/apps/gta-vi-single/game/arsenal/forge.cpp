#include "game/arsenal/forge.h"
#include <new>
#include "game/platform.h"
namespace gp4 {
bool Forge::begin(const Assets* a) {
  const ObjSet* o = a->find("colores");           // una pieza por color, en x = 0, 1, 2...: de ahi salen las paletas
  if (!o) return false;
  const Mesh& m = *o->lod[0];
  int seen = 0;
  for (uint32_t i = 0; i < m.ncl; ++i) {
    const int k = (int)floorf(m.cl[i].cx + .5f);
    if (k >= 0 && k < 16) pal_[k] = m.cl[i].pal, flags_[k] = (uint8_t)(m.cl[i].flags & (CF_FLAT | CF_UNLIT)), seen |= 1 << k;
  }
  if (seen != 0xFFFF) return false;
  if (!kept_) {
    void* p = bigAlloc(sizeof(Kept) * kKeep);
    if (!p) return false;
    kept_ = (Kept*)p;
    for (int i = 0; i < kKeep; ++i) kept_[i].gear = 0, kept_[i].used = 0;
  }
  return true;
}
const Mesh* Forge::mesh(int g, bool far) {
  if (!isArm(g) || !kept_) return nullptr;
  Kept *old = nullptr, *other = nullptr;
  for (int i = 0; i < kKeep; ++i) {
    Kept& k = kept_[i];
    if (k.gear == g) {
      if (k.far == far) return k.used = now_, &k.mesh;
      other = &k;
    }
    // Las de las dos ultimas imagenes pueden estar aun dibujandose en el otro nucleo: no se tocan
    if (k.used + 3 <= now_ && (!old || k.used < old->used)) old = &k;
  }
  if (old && build(*old, g, far)) return old->used = now_, ++stats.built, &old->mesh;
  if (other) return other->used = now_, &other->mesh;
  return ++stats.missed, nullptr;
}
bool Forge::build(Kept& k, int gear, bool far) {
  Prim p[kMaxPrims];
  const int n = buildArm(arm(gear), p);
  k.gear = 0;
  constexpr float kUnit = 1 / 20000.f;            // hasta 1,6 m
  int nv = 0, ni = 0, nc = 0;
  V3 lo{9, 9, 9}, hi{-9, -9, -9};
  bool full = false;
  for (int c = 0; c < 16; ++c) {                  // un grupo por color, o mas si no cabe en 200 vertices
    Cluster* q = nullptr;
    V3 a, b;
    auto close = [&] {
      if (!q) return;
      const V3 m = (a + b) * .5f;
      q->cx = m.x, q->cy = m.y, q->cz = m.z, q->r = len(b - a) * .5f + .001f;
      lo = {fminf(lo.x, a.x), fminf(lo.y, a.y), fminf(lo.z, a.z)}, hi = {fmaxf(hi.x, b.x), fmaxf(hi.y, b.y), fmaxf(hi.z, b.z)};
      q = nullptr;
    };
    for (int i = 0; i < n && !full; ++i) {
      const Prim& r = p[i];
      if (r.color != c || (far && (r.small || fmaxf(fmaxf(r.s.x, r.s.y), r.s.z) < .03f))) continue;
      if (q && q->nv > 200 - 24) close();
      if (nv + 36 > kVerts || ni + 120 > kIndex || (!q && nc == kGroups)) { full = true; break; }
      if (!q) {
        q = &k.cl[nc++];
        *q = Cluster{};
        q->coneSin = 255, q->alpha = 32, q->tex = -1, q->pal = pal_[c], q->flags = flags_[c], q->vofs = (uint32_t)nv, q->iofs = (uint32_t)ni;
        a = {9, 9, 9}, b = {-9, -9, -9};
      }
      const float cs = cosF(r.tilt), sn = sinF(r.tilt);
      auto vert = [&](V3 o, V3 m) {
        const V3 w{r.c.x + o.x * cs - o.y * sn, r.c.y + o.x * sn + o.y * cs, r.c.z + o.z};
        a = {fminf(a.x, w.x), fminf(a.y, w.y), fminf(a.z, w.z)}, b = {fmaxf(b.x, w.x), fmaxf(b.y, w.y), fmaxf(b.z, w.z)};
        PVtx& v = k.v[nv++];
        v = PVtx{};
        v.x = (int16_t)(w.x / kUnit), v.y = (int16_t)(w.y / kUnit), v.z = (int16_t)(w.z / kUnit);
        v.nx = (int8_t)((m.x * cs - m.y * sn) * 127), v.ny = (int8_t)((m.x * sn + m.y * cs) * 127), v.nz = (int8_t)(m.z * 127);
        v.ao = 250, v.weight = 255;
        return q->nv++;
      };
      auto tri = [&](int x, int y, int z) { k.idx[ni++] = (uint8_t)x, k.idx[ni++] = (uint8_t)y, k.idx[ni++] = (uint8_t)z, ++q->nt; };
      const V3 h = r.s * .5f;
      if (r.k == Bit::Box) {
        for (int f = 0; f < 6; ++f) {
          const int ax = f >> 1, u = (ax + 1) % 3, v = (ax + 2) % 3;
          const float s = f & 1 ? -1.f : 1.f, e[3] = {h.x, h.y, h.z};
          int id[4];
          for (int j = 0; j < 4; ++j) {
            float o[3], m[3] = {};
            o[ax] = s * e[ax], o[u] = (j == 1 || j == 2 ? 1.f : -1.f) * e[u], o[v] = (j > 1 ? 1.f : -1.f) * e[v], m[ax] = s;
            id[j] = vert({o[0], o[1], o[2]}, {m[0], m[1], m[2]});
          }
          if (f & 1) tri(id[0], id[2], id[1]), tri(id[0], id[3], id[2]); else tri(id[0], id[1], id[2]), tri(id[0], id[2], id[3]);
        }
        continue;
      }
      // Tubo, disco de canto o plato: el mismo cilindro con otro eje
      const int seg = r.k == Bit::Tube ? (far ? 4 : 6) : far ? 6 : 8;
      const float half = r.k == Bit::Tube ? h.x : r.k == Bit::Disc ? h.z : h.y, r0 = r.k == Bit::Tube ? h.y : h.x, r1 = r.k == Bit::Tube ? h.z : h.x;
      auto turn = [&](float along, float c2, float s2) { return r.k == Bit::Tube ? V3{along, c2, s2} : r.k == Bit::Disc ? V3{c2, s2, along} : V3{s2, along, c2}; };
      int ring[2][8], cap[2][8];
      for (int e = 0; e < 2; ++e)
        for (int j = 0; j < seg; ++j) {
          const float t = ((float)j + .5f) * 2 * PI / (float)seg, cj = cosF(t), sj = sinF(t), rr = e ? r1 : r0, al = e ? half : -half;
          ring[e][j] = vert(turn(al, cj * rr, sj * rr), turn(0, cj, sj));
          if (!far || seg > 4 || e) cap[e][j] = vert(turn(al, cj * rr, sj * rr), turn(e ? 1.f : -1.f, 0, 0));
        }
      for (int j = 0; j < seg; ++j) {
        const int j1 = (j + 1) % seg;
        tri(ring[0][j], ring[0][j1], ring[1][j1]), tri(ring[0][j], ring[1][j1], ring[1][j]);
      }
      for (int j = 1; j + 1 < seg; ++j) {
        tri(cap[1][0], cap[1][j], cap[1][j + 1]);
        if (!far || seg > 4) tri(cap[0][0], cap[0][j + 1], cap[0][j]);
      }
    }
    close();
  }
  const V3 m = (lo + hi) * .5f;
  k.mesh = Mesh{};
  k.mesh.scale = kUnit, k.mesh.bound.c = m, k.mesh.bound.r = len(hi - lo) * .5f + .001f;
  k.mesh.v = k.v, k.mesh.idx = k.idx, k.mesh.cl = k.cl, k.mesh.nv = (uint32_t)nv, k.mesh.nidx = (uint32_t)ni, k.mesh.ncl = (uint32_t)nc;
  k.gear = (int16_t)gear, k.far = far;
  stats.verts = nv, stats.bytes = (int)sizeof(Kept) * kKeep;
  return !full;
}
}  // namespace gp4
