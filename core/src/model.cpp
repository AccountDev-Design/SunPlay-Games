#include "gp4/model.h"
#include <unordered_map>
#include <cstring>
namespace gp4 {
uint16_t Builder::matIndex() {
  for (size_t i = 0; i < mats_.size(); ++i)
    if (mats_[i] == mat) return (uint16_t)i;
  mats_.push_back(mat);
  return (uint16_t)(mats_.size() - 1);
}
void Builder::tri(V3 a, V3 b, V3 c, V2 ta, V2 tb, V2 tc) {
  T t;
  t.p[0] = xf.point(a);
  t.p[1] = xf.point(b);
  t.p[2] = xf.point(c);
  t.t[0] = ta;
  t.t[1] = tb;
  t.t[2] = tc;
  V3 n = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
  if (dot(n, n) < 1e-14f) return;  // degenerado
  t.n = n;
  t.m = matIndex();
  for (auto& s : t.s) s = {boneA, boneB, 1};
  tris_.push_back(t);
}
void Builder::quad(V3 a, V3 b, V3 c, V3 d, V2 ta, V2 tb, V2 tc, V2 td) {
  tri(a, b, c, ta, tb, tc);
  tri(a, c, d, ta, tc, td);
}
void Builder::skinnedQuad(const V3 p[4], const Skin s[4], const V2 t[4]) {
  const int o[2][3] = {{0, 1, 2}, {0, 2, 3}};
  for (auto& f : o) {
    size_t before = tris_.size();
    tri(p[f[0]], p[f[1]], p[f[2]], t[f[0]], t[f[1]], t[f[2]]);
    if (tris_.size() > before)
      for (int k = 0; k < 3; ++k) tris_.back().s[k] = s[f[k]];
  }
}
void Builder::box(V3 c, V3 s, float uv, unsigned skip) {
  V3 h = s * 0.5f;
  float x0 = c.x - h.x, x1 = c.x + h.x, y0 = c.y - h.y, y1 = c.y + h.y, z0 = c.z - h.z, z1 = c.z + h.z;
  auto q = [&](V3 a, V3 b, V3 d, V3 e, float w, float hh) {
    float u = uv > 0 ? w / uv : 1, v = uv > 0 ? hh / uv : 1;
    quad(a, b, d, e, {0, v}, {u, v}, {u, 0}, {0, 0});
  };
  if (!(skip & SKIP_PX)) q({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, s.z, s.y);
  if (!(skip & SKIP_NX)) q({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, s.z, s.y);
  if (!(skip & SKIP_PY)) q({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, s.x, s.z);
  if (!(skip & SKIP_NY)) q({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, s.x, s.z);
  if (!(skip & SKIP_PZ)) q({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, s.x, s.y);
  if (!(skip & SKIP_NZ)) q({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, s.x, s.y);
}
void Builder::tube(V3 a, V3 b, float ra, float rb, int seg, bool capA, bool capB, float uvLen) {
  V3 d = norm(b - a), u = norm(cross(fabsf(d.y) > 0.9f ? V3{1, 0, 0} : V3{0, 1, 0}, d)), w = cross(d, u);
  float vl = len(b - a) / uvLen;
  for (int i = 0; i < seg; ++i) {
    float t0 = 2 * PI * i / seg, t1 = 2 * PI * (i + 1) / seg;
    V3 r0 = u * cosf(t0) + w * sinf(t0), r1 = u * cosf(t1) + w * sinf(t1);
    float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;
    quad(a + r0 * ra, a + r1 * ra, b + r1 * rb, b + r0 * rb, {u0, vl}, {u1, vl}, {u1, 0}, {u0, 0});
    if (capA)
      tri(a, a + r1 * ra, a + r0 * ra, {.5f, .5f}, {.5f + .5f * cosf(t1), .5f + .5f * sinf(t1)},
          {.5f + .5f * cosf(t0), .5f + .5f * sinf(t0)});
    if (capB)
      tri(b, b + r0 * rb, b + r1 * rb, {.5f, .5f}, {.5f + .5f * cosf(t0), .5f - .5f * sinf(t0)},
          {.5f + .5f * cosf(t1), .5f - .5f * sinf(t1)});
  }
}
Sphere computeBound(const std::vector<Vtx>& v) {
  Sphere s;
  if (v.empty()) return s;
  V3 lo = v[0].p, hi = lo;
  for (auto& k : v) {
    lo = {fminf(lo.x, k.p.x), fminf(lo.y, k.p.y), fminf(lo.z, k.p.z)};
    hi = {fmaxf(hi.x, k.p.x), fmaxf(hi.y, k.p.y), fmaxf(hi.z, k.p.z)};
  }
  s.c = (lo + hi) * 0.5f;
  float r = 0;
  for (auto& k : v) r = fmaxf(r, dot(k.p - s.c, k.p - s.c));
  s.r = sqrtf(r);
  return s;
}
namespace {
struct Key {
  int32_t x, y, z;
  bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; }
};
struct KeyHash {
  size_t operator()(const Key& k) const {
    return (size_t)((uint32_t)k.x * 73856093u ^ (uint32_t)k.y * 19349663u ^ (uint32_t)k.z * 83492791u);
  }
};
Key keyOf(V3 p) { return {(int32_t)lroundf(p.x * 2000), (int32_t)lroundf(p.y * 2000), (int32_t)lroundf(p.z * 2000)}; }
}  // namespace
Model Builder::finish(float creaseDeg) {
  const float cc = cosf(creaseDeg * PI / 180);
  std::unordered_map<Key, std::vector<uint32_t>, KeyHash> faces;
  for (uint32_t i = 0; i < tris_.size(); ++i)
    for (auto& p : tris_[i].p) faces[keyOf(p)].push_back(i);
  Model m;
  m.parts.resize(mats_.size());
  struct VK {
    Key p;
    int16_t nx, ny, nz;
    int32_t u, v;
#ifdef GP4_VI
    // Dos vertices en el mismo punto pero de huesos distintos no son el mismo: el borde de una puerta y el de la carroceria se
    // separan al abrir. Si se sueldan, el panel de al lado se estira detras de la puerta.
    uint32_t bone = 0;
    bool operator==(const VK& o) const {
      return p == o.p && nx == o.nx && ny == o.ny && nz == o.nz && u == o.u && v == o.v && bone == o.bone;
    }
#else
    bool operator==(const VK& o) const {
      return p == o.p && nx == o.nx && ny == o.ny && nz == o.nz && u == o.u && v == o.v;
    }
#endif
  };
  struct VH {
    size_t operator()(const VK& k) const {
      return KeyHash()(k.p) ^ (size_t)((uint32_t)k.nx * 31u + (uint32_t)k.ny * 1009u + (uint32_t)k.nz * 9176u +
                                       (uint32_t)k.u * 7919u + (uint32_t)k.v * 104729u);
    }
  };
  std::vector<std::unordered_map<VK, uint16_t, VH>> weld(mats_.size());
  bool skinned = false;
  for (auto& t : tris_)
    for (auto& s : t.s)
      if (s.a || s.b) skinned = true;
  for (auto& t : tris_) {
    Part& part = m.parts[t.m];
    part.mat = mats_[t.m];
    V3 fn = norm(t.n);
    for (int k = 0; k < 3; ++k) {
      V3 n{0, 0, 0};
      for (uint32_t f : faces[keyOf(t.p[k])])
        if (dot(norm(tris_[f].n), fn) >= cc) n = n + tris_[f].n;
      n = norm(n);
      V2 uv = t.t[k];
      if (part.mat.matcap) uv = {0.5f + 0.45f * n.x, 0.5f - 0.48f * n.y};
      VK key{keyOf(t.p[k]),
             (int16_t)lroundf(n.x * 500),
             (int16_t)lroundf(n.y * 500),
             (int16_t)lroundf(n.z * 500),
             (int32_t)lroundf(uv.u * 4096),
             (int32_t)lroundf(uv.v * 4096)};
#ifdef GP4_VI
      const Skin& sk = t.s[k];
      key.bone = (uint32_t)sk.a << 24 | (uint32_t)sk.b << 16 | (uint32_t)lroundf(clampf(sk.w, 0, 1) * 4096);
#endif
      auto it = weld[t.m].find(key);
      uint16_t id;
      if (it == weld[t.m].end()) {
        id = (uint16_t)part.v.size();
        weld[t.m][key] = id;
        part.v.push_back({t.p[k], n, uv});
        if (skinned) part.skin.push_back(t.s[k]);
      } else
        id = it->second;
      part.idx.push_back(id);
    }
  }
  std::vector<Vtx> all;
  for (auto& p : m.parts) {
    p.bound = computeBound(p.v);
    all.insert(all.end(), p.v.begin(), p.v.end());
  }
  m.bound = computeBound(all);
  return m;
}
}  // namespace gp4
