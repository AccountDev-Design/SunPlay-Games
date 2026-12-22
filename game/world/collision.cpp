#include "game/world/collision.h"
#include <algorithm>
namespace gp4 {
float propRadius(int k) {
  switch ((PropKind)k) {
    case PropKind::Lamp: case PropKind::Lamp2: case PropKind::Signal: case PropKind::Pole: return .18f;
    case PropKind::Palm0: case PropKind::Palm1: return .32f;
    case PropKind::Tree: case PropKind::Tree2: case PropKind::Pine: return .3f;
    case PropKind::Bin: case PropKind::Hydrant: return .28f;
    case PropKind::Container: return 2.f;  // se trata como caja
    case PropKind::Tank: return 3.3f;
    case PropKind::Fountain: return 3.05f;
    case PropKind::Rock: return .95f;
    case PropKind::Chimney: return 1.75f;
    case PropKind::Kiosk: return 1.65f;
    case PropKind::Lighthouse: return 3.2f;
    case PropKind::Bench: case PropKind::Table: return .55f;
    case PropKind::BusStop: return .1f;
    case PropKind::Barrier: return .8f;
    default: return 0;
  }
}
void Collision::setRoom(const Assets* a) {
  room = Room{};
  if (!a) return;
  room.d = (const WInteriorData*)a->extra();
  room.box = (const InteriorBox*)(a->extra() + room.d->oBox);
  room.spot = (const InteriorSpot*)(a->extra() + room.d->oSpot);
}
bool Collision::sec(int s, Sec& o) const {
  const Assets* a = s < 0 ? nullptr : s_->sector(s);
  if (!a) return false;
  o.b = a->extra();
  o.d = (const WSectorData*)o.b;
  o.x0 = (s % kSectorsX) * kSectorSize, o.z0 = (s / kSectorsX) * kSectorSize;
  o.id = s;
  return true;
}
bool Collision::loaded(float x, float z) const {
  Sec s;
  return room.d || sec(WorldData::sectorAt(x, z), s);
}
template <class F>
void Collision::around(float x, float z, F f) const {
  const int i0 = (int)floorf(x / kSectorSize - .5f), j0 = (int)floorf(z / kSectorSize - .5f);
  Sec s;
  for (int j = j0; j < j0 + 2; ++j)
    for (int i = i0; i < i0 + 2; ++i)
      if (i >= 0 && j >= 0 && i < kSectorsX && j < kSectorsZ && sec(j * kSectorsX + i, s)) f(s);
}

bool Collision::ground(float x, float z, float yMax, GroundHit& h) const {
  if (room.d) {
    h = GroundHit{0, {0, 1, 0}, GM_WOOD};
    return true;
  }
  Sec s;
  if (!sec(WorldData::sectorAt(x, z), s)) return false;
  const float lx = (x - s.x0) * 256, lz = (z - s.z0) * 256;
  const int c = std::min((int)(lz / 2560), kCells - 1) * kCells + std::min((int)(lx / 2560), kCells - 1);
  const auto* cell = (const uint16_t*)(s.b + s.d->oCell);
  const auto* list = (const uint16_t*)(s.b + s.d->oList);
  const auto* tri = (const CTri*)(s.b + s.d->oTri);
  float best = -1e9f;
  const CTri* bt = nullptr;
  const float ym = yMax * 128;
  for (int i = cell[c]; i < cell[c + 1]; ++i) {
    const CTri& t = tri[list[i]];
    const float ax = t.x[0], az = t.z[0], bx = t.x[1] - ax, bz = t.z[1] - az, cx = t.x[2] - ax, cz = t.z[2] - az, px = lx - ax, pz = lz - az;
    const float d = bx * cz - cx * bz;  // casi siempre negativo: caras hacia arriba
    if (d > -1 && d < 1) continue;
    const float k = 1 / d, u = (px * cz - cx * pz) * k, v = (bx * pz - px * bz) * k;
    if (u < -.004f || v < -.004f || u + v > 1.004f) continue;
    const float y = t.y[0] + (t.y[1] - t.y[0]) * u + (t.y[2] - t.y[0]) * v;
    if (y <= ym && y > best) best = y, bt = &t;
  }
  if (!bt) return false;
  const V3 a{bt->x[0] / 256.f, bt->y[0] / 128.f, bt->z[0] / 256.f}, b{bt->x[1] / 256.f, bt->y[1] / 128.f, bt->z[1] / 256.f}, e{bt->x[2] / 256.f, bt->y[2] / 128.f, bt->z[2] / 256.f};
  h.n = norm(cross(b - a, e - a));
  if (h.n.y < 0) h.n = h.n * -1.f;
  h.y = best / 128;
  h.mat = bt->mat;
  return true;
}
bool Collision::water(float x, float z, float y) const {
  if (room.d) return false;
  if (z > 940 && y < -.6f) return true;  // mar
  GroundHit h;
  return ground(x, z, y + 6, h) && h.mat == GM_WATER && y < h.y - .7f;
}

// Circulo contra caja orientada. `best`: la salida mas profunda hasta ahora.
static bool boxOut(V3& p, float r, float cx, float cz, float ux, float uz, float hx, float hz, float& best, V3* n) {
  const float dx = p.x - cx, dz = p.z - cz, a = dx * ux + dz * uz, b = -dx * uz + dz * ux;
  if (fabsf(a) > hx + r || fabsf(b) > hz + r) return false;
  const float qa = clampf(a, -hx, hx), qb = clampf(b, -hz, hz);
  float na = a - qa, nb = b - qb, d2 = na * na + nb * nb, depth;
  if (d2 > r * r) return false;
  if (d2 > 1e-8f) {
    const float d = sqrtf(d2);
    na /= d, nb /= d;
    depth = r - d;
  } else {  // centro dentro de la caja: por la cara mas cercana
    const float ea = hx - fabsf(a), eb = hz - fabsf(b);
    if (ea < eb) na = a < 0 ? -1.f : 1.f, nb = 0, depth = ea + r;
    else na = 0, nb = b < 0 ? -1.f : 1.f, depth = eb + r;
  }
  const V3 w{na * ux - nb * uz, 0, na * uz + nb * ux};
  p = p + w * depth;
  if (depth > best) {
    best = depth;
    if (n) *n = w;
  }
  return true;
}
bool Collision::push(V3& p, float r, float height, V3* n, bool props) const {
  float best = 0;
  bool hit = false;
  if (room.d) {
    for (int it = 0; it < 2; ++it)
      for (uint32_t i = 0; i < room.d->nbox; ++i) hit |= boxOut(p, r, room.box[i].x, room.box[i].z, 1, 0, room.box[i].hx, room.box[i].hz, best, n);
    return hit;
  }
  const float y0 = p.y + .45f, y1 = p.y + height;  // hasta 45 cm se sube
  for (int it = 0; it < 2; ++it) {
    bool h = false;
    around(p.x, p.z, [&](const Sec& s) {
      const auto* bx = (const CBox*)(s.b + s.d->oBox);
      for (uint32_t i = 0; i < s.d->nbox; ++i) {
        const CBox& b = bx[i];
        if (b.y1 < y0 || b.y0 > y1) continue;
        h |= boxOut(p, r, b.cx, b.cz, b.ux, b.uz, b.hx, b.hz, best, n);
      }
      const auto* sg = (const CSeg*)(s.b + s.d->oSeg);
      for (uint32_t i = 0; i < s.d->nseg; ++i) {
        const CSeg& g = sg[i];
        if (g.y1 < y0 * 128 || g.y0 > y1 * 128) continue;
        const float ax = s.x0 + g.x0 / 256.f, az = s.z0 + g.z0 / 256.f, ex = (g.x1 - g.x0) / 256.f, ez = (g.z1 - g.z0) / 256.f, l2 = ex * ex + ez * ez;
        const float t = l2 > 0 ? clampf(((p.x - ax) * ex + (p.z - az) * ez) / l2, 0, 1) : 0, dx = p.x - ax - ex * t, dz = p.z - az - ez * t, d2 = dx * dx + dz * dz;
        if (d2 >= r * r || d2 < 1e-8f) continue;
        const float d = sqrtf(d2), dep = r - d;
        p.x += dx / d * dep, p.z += dz / d * dep;
        h = true;
        if (dep > best) {
          best = dep;
          if (n) *n = {dx / d, 0, dz / d};
        }
      }
      if (!props || it) return;
      for (uint32_t i = w_->propOf[s.id]; i < w_->propOf[s.id + 1]; ++i) {
        const WProp& q = w_->prop[i];
        const float dx = p.x - q.x / 32.f, dz = p.z - q.z / 32.f;
        if (fabsf(dx) > 7 || fabsf(dz) > 7) continue;
        const float R = propRadius(q.kind) * (q.kind == (int)PropKind::Container ? 1 : q.scale / 64.f), qy = q.y / 64.f;
        if (R <= 0 || qy > y1 || qy + 4 < p.y) continue;
        const bool box = q.kind == (int)PropKind::Container || q.kind == (int)PropKind::Barrier || q.kind == (int)PropKind::Bench;
        if (box) {
          const float a = q.yaw * (2 * PI / 256);
          const bool c = q.kind == (int)PropKind::Container;
          h |= boxOut(p, r, q.x / 32.f, q.z / 32.f, cosf(a), -sinf(a), c ? 3.03f : q.kind == (int)PropKind::Barrier ? 1.5f : .8f, c ? 1.22f : .3f, best, n);
          continue;
        }
        const float d2 = dx * dx + dz * dz, k = r + R;
        if (d2 >= k * k || d2 < 1e-8f) continue;
        const float d = sqrtf(d2), dep = k - d;
        p.x += dx / d * dep, p.z += dz / d * dep;
        h = true;
        if (dep > best) {
          best = dep;
          if (n) *n = {dx / d, 0, dz / d};
        }
      }
    });
    hit |= h;
    if (!h) break;
  }
  return hit;
}

static void slab(float o, float d, float lo, float hi, float& t0, float& t1) {
  if (fabsf(d) < 1e-7f) {
    if (o < lo || o > hi) t0 = 1, t1 = 0;
    return;
  }
  float a = (lo - o) / d, b = (hi - o) / d;
  if (a > b) std::swap(a, b);
  t0 = fmaxf(t0, a), t1 = fminf(t1, b);
}
float Collision::ray(V3 a, V3 b, float pad) const {
  float best = 1;
  const V3 d = b - a;
  auto box = [&](float cx, float cz, float ux, float uz, float hx, float hz, float y0, float y1) {
    const float ox = a.x - cx, oz = a.z - cz;
    float t0 = 0, t1 = best;
    slab(ox * ux + oz * uz, d.x * ux + d.z * uz, -hx - pad, hx + pad, t0, t1);
    if (t0 >= t1) return;
    slab(-ox * uz + oz * ux, -d.x * uz + d.z * ux, -hz - pad, hz + pad, t0, t1);
    slab(a.y, d.y, y0 - pad, y1 + pad, t0, t1);
    if (t0 < t1) best = t0;
  };
  if (room.d) {
    // Paredes y techo de la sala; los muebles no estorban a la camara.
    const float hw = room.d->w / 2 - pad, hd = room.d->d / 2 - pad, ceil = room.d->h - pad;
    float t0 = 0, t1 = 1;
    slab(a.x, d.x, -hw, hw, t0, t1), slab(a.z, d.z, -hd, hd, t0, t1), slab(a.y, d.y, pad, ceil, t0, t1);
    return clampf(t1, 0, 1);
  }
  const V3 m = (a + b) * .5f;
  around(m.x, m.z, [&](const Sec& s) {
    const auto* bx = (const CBox*)(s.b + s.d->oBox);
    for (uint32_t i = 0; i < s.d->nbox; ++i) box(bx[i].cx, bx[i].cz, bx[i].ux, bx[i].uz, bx[i].hx, bx[i].hz, bx[i].y0, bx[i].y1);
    const auto* sg = (const CSeg*)(s.b + s.d->oSeg);
    for (uint32_t i = 0; i < s.d->nseg; ++i) {
      const float ax = s.x0 + sg[i].x0 / 256.f, az = s.z0 + sg[i].z0 / 256.f, ex = (sg[i].x1 - sg[i].x0) / 256.f, ez = (sg[i].z1 - sg[i].z0) / 256.f, l = sqrtf(ex * ex + ez * ez);
      if (l > .01f) box(ax + ex / 2, az + ez / 2, ex / l, ez / l, l / 2, .05f, sg[i].y0 / 128.f, sg[i].y1 / 128.f);
    }
  });
  // Terreno: el segmento no debe pasar por debajo. Muestreo corto: solo se usa para la camara.
  const int n = 6;
  for (int i = 1; i <= n; ++i) {
    const float t = (float)i / n;
    if (t > best) break;
    const V3 p = a + d * t;
    GroundHit h;
    if (ground(p.x, p.z, p.y + 2.5f, h) && h.y + pad > p.y) {
      best = fmaxf(0, t - 1.f / n);
      break;
    }
  }
  return best;
}
}  // namespace gp4
