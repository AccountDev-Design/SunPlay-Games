#include "game/world/collision.h"
#include <algorithm>
namespace gp4 {
using vi::mundo;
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
    case PropKind::Kiosk: return 1.1f;
    case PropKind::Lighthouse: return 2.4f;
    case PropKind::Bench: case PropKind::Table: return .55f;
    case PropKind::BusStop: return .1f;
    case PropKind::Barrier: return .8f;
    case PropKind::Umbrella: return .75f;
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
static const uint8_t kMat[vi::G_COUNT] = {GM_GRASS, GM_ROCK, GM_ROAD2, GM_CROSSWALK, GM_SIDEWALK, GM_PAVING, GM_GRASS, GM_DIRT, GM_CONCRETE, GM_WATER, GM_CONCRETE, GM_RURAL, GM_SAND, GM_FOREST, GM_DIRT, GM_COURT};
bool Collision::height(float x, float z, float yMax, float& y, uint8_t& mat) const {
  if (room.d) return y = 0, mat = GM_WOOD, true;
  if (!mundo->loaded(x, z)) return false;
  int deck;
  y = mundo->ground(x, z, yMax - 1, &deck);
  mat = deck >= 0 ? (uint8_t)GM_RAIL : kMat[mundo->cell(x, z)];
  return true;
}
bool Collision::ground(float x, float z, float yMax, GroundHit& h) const {
  if (room.d) return h = GroundHit{0, {0, 1, 0}, GM_WOOD}, true;
  if (!mundo->loaded(x, z)) return false;
  int deck;
  h.y = mundo->ground(x, z, yMax - 1, &deck);
  if (deck >= 0) {
    const vi::Deck& d = mundo->deck(deck);
    const float L = sqrtf((d.x1 - d.x0) * (d.x1 - d.x0) + (d.z1 - d.z0) * (d.z1 - d.z0)), k = (d.y1 - d.y0) / L;
    h.n = norm({-(d.x1 - d.x0) / L * k, 1, -(d.z1 - d.z0) / L * k}), h.mat = GM_RAIL;
    return true;
  }
  h.mat = kMat[mundo->cell(x, z)], h.n = mundo->normal(x, z);
  return true;
}
bool Collision::water(float x, float z, float y) const {
  if (room.d || mundo->cell(x, z) != vi::G_WATER) return false;
  const float t = mundo->terrain(x, z);
  if (y >= t + .3f || mundo->ground(x, z, y) >= t + .1f) return false;   // el Rimac: poca agua, pero moja. Encima de un puente, no
  // En la orilla el tablero nace algo por debajo del suelo y se pisa el suelo: es la calle, no el rio
  bool puente = false;
  mundo->decksNear(x, z, [&](int, const vi::Deck& d) { float a, b; puente |= vi::Mundo::onDeck(d, x, z, a, b) && fabsf(b) < d.half + .5f && fabsf(d.y0 + (d.y1 - d.y0) * a - t) < 1.3f; });
  return !puente;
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
    na /= d, nb /= d, depth = r - d;
  } else {  // centro dentro de la caja: por la cara mas cercana
    const float ea = hx - fabsf(a), eb = hz - fabsf(b);
    if (ea < eb) na = a < 0 ? -1.f : 1.f, nb = 0, depth = ea + r;
    else na = 0, nb = b < 0 ? -1.f : 1.f, depth = eb + r;
  }
  const V3 w{na * ux - nb * uz, 0, na * uz + nb * ux};
  p = p + w * depth;
  if (depth > best) { best = depth; if (n) *n = w; }
  return true;
}
bool Collision::Cerca::vale(V3 p, float radio) const {
  const float dx = p.x - at.x, dz = p.z - at.z;
  return epoca == mundo->epoca && radio <= r && dx * dx + dz * dz < kAndar * kAndar && fabsf(p.y - at.y) < .8f;
}
void Collision::look(Cerca& c, V3 p, float r) const {
  c.at = p, c.r = r, c.epoca = mundo->epoca, c.n = 0, c.libre = false;
  if (room.d) { c.epoca = 0; return; }
  const float R = r + Cerca::kAndar + .6f;
  // Objetos: los que pueda tocar cualquier punto del vehiculo mientras esto valga
  const float Q = R + 6;                          // push() no mira mas alla de 6 m
  const int i0 = std::max(0, (int)((p.x - Q) / kSectorSize)), i1 = std::min(kSectorsX - 1, (int)((p.x + Q) / kSectorSize)), j0 = std::max(0, (int)((p.z - Q) / kSectorSize)), j1 = std::min(kSectorsZ - 1, (int)((p.z + Q) / kSectorSize));
  for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i) {
      const int s = j * kSectorsX + i;
      const WorldData::Range R_ = w_->props(s);
      for (uint32_t k = R_.a; k < R_.b; ++k) {
        const WProp& q = w_->prop[k];
        const V3 o = WorldData::propPos(q);
        const float dx = p.x - o.x, dz = p.z - o.z;
        if (fabsf(dx) > Q || fabsf(dz) > Q) continue;
        const float w = q.kind == (int)PropKind::Container ? 3.3f : q.kind == (int)PropKind::Barrier ? 1.6f : q.kind == (int)PropKind::Bench ? .9f : propRadius(q.kind) * (float)q.scale / 64.f;
        if (w <= 0 || dx * dx + dz * dz > (R + w) * (R + w)) continue;
        if (c.n >= Cerca::kProps) { c.n = -1; return; }
        c.prop[c.n++] = (int32_t)k;
      }
    }
  if (c.n) return;
  c.libre = !mundo->algoCerca(p, R);
}
bool Collision::push(V3& p, float r, float height, V3* n, bool props) const { return pushAll(p, r, height, n, props, nullptr); }
bool Collision::push(V3& p, float r, float height, V3* n, const Cerca& c) const { return pushAll(p, r, height, n, true, c.n >= 0 ? &c : nullptr); }
bool Collision::pushAll(V3& p, float r, float height, V3* n, bool props, const Cerca* near) const {
  const V3 from = p;
  float best = 0;
  bool hit = false;
  if (room.d) {
    // Ni por el hueco de la puerta se sale andando de una sala: a la calle se pasa con la puerta
    const float lx = room.d->w / 2 - r, lz = room.d->d / 2 - r;
    if (p.x < -lx || p.x > lx || p.z < -lz || p.z > lz) p.x = clampf(p.x, -lx, lx), p.z = clampf(p.z, -lz, lz);
    for (int it = 0; it < 2; ++it)
      for (uint32_t i = 0; i < room.d->nbox; ++i) hit |= boxOut(p, r, room.box[i].x, room.box[i].z, 1, 0, room.box[i].hx, room.box[i].hz, best, n);
    return hit;
  }
  hit = mundo->collide(p, r, height, n, &best);
  if (hit) mundo->collide(p, r, height, nullptr, nullptr);
  if (!props) return hit;
  // Un edificio lo ha echado lejos: lo que se habia mirado alrededor ya no es lo que tiene alrededor
  if (near && hit && (fabsf(p.x - from.x) > .35f || fabsf(p.z - from.z) > .35f)) near = nullptr;
  auto round = [&](float x, float z, float R) {
    const float dx = p.x - x, dz = p.z - z, d2 = dx * dx + dz * dz, k = r + R;
    if (d2 >= k * k || d2 < 1e-8f) return;
    const float d = sqrtf(d2), dep = k - d;
    p.x += dx / d * dep, p.z += dz / d * dep, hit = true;
    if (dep > best) { best = dep; if (n) *n = {dx / d, 0, dz / d}; }
  };
  auto one = [&](const WProp& q) {
    const V3 o = WorldData::propPos(q);
    if (fabsf(p.x - o.x) > 6 || fabsf(p.z - o.z) > 6) return;
    const float R = propRadius(q.kind) * (q.kind == (int)PropKind::Container ? 1 : (float)q.scale / 64.f);
    if (R <= 0 || o.y > p.y + height || o.y + 4 < p.y) return;
    if (q.kind == (int)PropKind::Container || q.kind == (int)PropKind::Barrier || q.kind == (int)PropKind::Bench) {
      const float far = (q.kind == (int)PropKind::Container ? 3.3f : q.kind == (int)PropKind::Barrier ? 1.6f : .9f) + r;   // su media diagonal: ni girandolo llega
      if (fabsf(p.x - o.x) > far || fabsf(p.z - o.z) > far) return;
      const float a = (float)q.yaw * (2 * PI / 256);
      const bool c = q.kind == (int)PropKind::Container;
      hit |= boxOut(p, r, o.x, o.z, cosF(a), -sinF(a), c ? 3.03f : q.kind == (int)PropKind::Barrier ? 1.5f : .8f, c ? 1.22f : .3f, best, n);
    } else round(o.x, o.z, R);
  };
  if (near) for (int k = 0; k < near->n; ++k) one(w_->prop[near->prop[k]]);
  else {
    const int i0 = std::max(0, (int)((p.x - 6) / kSectorSize)), i1 = std::min(kSectorsX - 1, (int)((p.x + 6) / kSectorSize)), j0 = std::max(0, (int)((p.z - 6) / kSectorSize)), j1 = std::min(kSectorsZ - 1, (int)((p.z + 6) / kSectorSize));
    for (int j = j0; j <= j1; ++j)
      for (int i = i0; i <= i1; ++i) {
        const int s = j * kSectorsX + i;
        const WorldData::Range R_ = w_->props(s);
        for (uint32_t k = R_.a; k < R_.b; ++k) one(w_->prop[k]);
      }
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
  const V3 d = b - a;
  if (room.d) {  // paredes y techo de la sala; los muebles no estorban a la camara
    const float hw = room.d->w / 2 - pad, hd = room.d->d / 2 - pad, ceil = room.d->h - pad;
    float t0 = 0, t1 = 1;
    slab(a.x, d.x, -hw, hw, t0, t1), slab(a.z, d.z, -hd, hd, t0, t1), slab(a.y, d.y, pad, ceil, t0, t1);
    return clampf(t1, 0, 1);
  }
  const float l = len(d);
  if (l < .01f) return 1;
  vi::Hit h;
  if (!mundo->ray(a, d * (1 / l), l + pad, &h)) return 1;
  return clampf((h.t - pad) / l, 0, 1);
}
}  // namespace gp4
