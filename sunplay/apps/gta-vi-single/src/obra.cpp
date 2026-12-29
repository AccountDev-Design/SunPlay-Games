#include "obra.h"
#include <algorithm>
#include <new>
#include "game/platform.h"
namespace vi {
bool Obra::begin(const Extra* x) {
  x_ = x;
  if (!gate) {                                   // memoria interna: ver Gate
    void* g = fastAlloc(sizeof(Gate));
    if (!g) return false;
    gate = new (g) Gate;
  }
  if (!mesher_.create()) return false;
  for (int16_t& k : nearOf_) k = -1;
  for (NearSlot& n : near_) if (!(n.mem = (uint8_t*)bigAlloc(n.room = &n - near_ < kNearBig ? kNearBytes : kNearSmall))) return false;
  for (DetailSlot& d : detail_) if (!(d.mem = (uint8_t*)bigAlloc(d.room = &d - detail_ < kDetailBig ? kDetailBytes : kDetailSmall))) return false;
  if (!(bigBld_ = (uint8_t*)bigAlloc((size_t)mundo->nbld / 8 + 1))) return false;
  detailOf_ = (int8_t*)bigAlloc((size_t)mundo->nbld);
  if (!detailOf_) return false;
  memset(detailOf_, -1, (size_t)mundo->nbld);
  return true;
}
bool Obra::far(void (*progress)(int)) {
  int tall = 0;
  if (!(tall_ = (int16_t*)bigAlloc((size_t)mundo->nbld * 2))) return false;
  for (int i = 0; i < mundo->nbld; ++i) tall_[i] = buildingHeight(mundo->bld[i]) >= kLow ? (int16_t)tall++ : (int16_t)-1;
  const int n = kSectors + tall;
  if (!(far_ = (Mesh*)bigAlloc((size_t)n * sizeof(Mesh)))) return false;
  uint8_t* tmp = near_[0].mem;                   // todavia no lo usa nadie
  uint8_t* pool = nullptr;
  uint32_t left = 0;
  int id = 0;
  for (int i = 0; i < n; ++i) {
    new (far_ + i) Mesh;
    mesher_.begin(x_->mat);
    if (i < kSectors) buildFar(mesher_, i);
    else {
      while (tall_[id] < 0) ++id;
      buildSilhouette(mesher_, id++, {}, true);
    }
    if (progress && !(i & 31)) progress(i * 100 / n);
    late = late + mesher_.dropped;
    const uint32_t k = mesher_.finish(tmp, kNearBytes, far_[i]);
    if (!k) continue;
    if (k > left) {
      left = std::max<uint32_t>(k, 192 << 10);
      if (!(pool = (uint8_t*)bigAlloc(left))) return false;
      farBytes += left;
    }
    memcpy(pool, tmp, k);
    const ptrdiff_t d = pool - tmp;
    far_[i].v = (const PVtx*)((const uint8_t*)far_[i].v + d), far_[i].idx += d, far_[i].cl = (const Cluster*)((const uint8_t*)far_[i].cl + d);
    pool += k, left -= k;
  }
  return true;
}
void Obra::want(V3 e, V3 look, float want) {
  ++frame_;
  const int si = (int)clampf(e.x / kSectorSize, 0, kSectorsX - 1), sj = (int)clampf(e.z / kSectorSize, 0, kSectorsZ - 1), R = (int)(want / kSectorSize) + 1;
  struct S { int16_t s; float d; } list[100];
  int n = 0;
  for (int j = std::max(0, sj - R); j <= std::min(kSectorsZ - 1, sj + R); ++j)
    for (int i = std::max(0, si - R); i <= std::min(kSectorsX - 1, si + R); ++i) {
      const float x0 = (float)i * kSectorSize, z0 = (float)j * kSectorSize, dx = e.x - clampf(e.x, x0, x0 + kSectorSize), dz = e.z - clampf(e.z, z0, z0 + kSectorSize), d = sqrtf(dx * dx + dz * dz);
      if (d < want + 40 && n < 100) list[n++] = {(int16_t)(j * kSectorsX + i), d};
    }
  std::sort(list, list + n, [](const S& a, const S& b) { return a.d < b.d; });
  for (int i = 0; i < n; ++i) {
    const int s = list[i].s;
    const V3 mid{((float)(s % kSectorsX) + .5f) * kSectorSize, e.y, ((float)(s / kSectorsX) + .5f) * kSectorSize};
    const float ahead = dot(norm(mid - e), look), urgency = list[i].d + (ahead < 0 ? 60 : 0);
    const uint8_t step = list[i].d < 100 ? 1 : 2;
    int k = nearOf_[s];
    if (k >= 0 && near_[k].state.load(std::memory_order_acquire) == 4)   // no cabia: a uno grande
      bigSub_[s >> 3] |= (uint8_t)(1 << (s & 7)), near_[k].sub = nearOf_[s] = -1, near_[k].state.store(0, std::memory_order_release), k = -1;
    if (k >= 0) {
      NearSlot& q = near_[k];
      q.used = frame_, q.urgency = urgency;
      if (step < q.step && q.state.load(std::memory_order_acquire) == 2 && q.land.ncl) q.step = step, q.state.store(1, std::memory_order_release);
      continue;
    }
    if (list[i].d > want || !mundo->sector((s / kSectorsX / 4) * kBigX + s % kSectorsX / 4)) continue;
    int best = -1;
    uint32_t old = frame_ - 2;
    const bool wide = big(bigSub_, s);
    for (int j = kNear - 1; j >= (wide ? 0 : kNearBig) || (j >= 0 && best < 0); --j) {   // primero los pequenos, si no se sabe que no cabe
      const NearSlot& q = near_[j];
      if (wide && j >= kNearBig) continue;
      if (q.sub < 0) { best = j; break; }
      const uint8_t st = q.state.load(std::memory_order_acquire);
      if (st == 3 || (st == 1 && q.used + 40 > frame_)) continue;
      if (q.used < old) old = q.used, best = j;
    }
    if (wide && best < 0)                        // todos los grandes en uso: lo cede uno que quepa en otro o, si no, el mas lejano
      for (int j = 0; j < kNearBig; ++j) {
        const NearSlot& q = near_[j];
        if (q.state.load(std::memory_order_acquire) == 3) continue;
        const float away = q.urgency + (big(bigSub_, q.sub) ? 0 : 1000);
        if (away > urgency + 25 && (best < 0 || away > near_[best].urgency + (big(bigSub_, near_[best].sub) ? 0 : 1000))) best = j;
      }
    if (best < 0) continue;
    NearSlot& q = near_[best];
    if (q.sub >= 0) nearOf_[q.sub] = -1;
    q.sub = (int16_t)s, q.used = frame_, q.urgency = urgency, q.step = step, nearOf_[s] = (int16_t)best;
    q.state.store(1, std::memory_order_release);
  }
}
bool Obra::forget(int big) {
  for (NearSlot& q : near_) {
    if (q.sub < 0 || (q.sub / kSectorsX / 4) * kBigX + q.sub % kSectorsX / 4 != big) continue;
    if (q.state.load(std::memory_order_acquire) == 3) return false;
    q.state.store(0, std::memory_order_release);
    nearOf_[q.sub] = -1, q.sub = -1;
  }
  return true;
}
const Mesh* Obra::detail(int id, float dist, bool ask) {
  int k = detailOf_[id];
  if (k >= 0 && detail_[k].state.load(std::memory_order_acquire) == 4)
    bigBld_[id >> 3] |= (uint8_t)(1 << (id & 7)), detail_[k].building = -1, detailOf_[id] = -1, detail_[k].state.store(0, std::memory_order_release), k = -1;
  if (k >= 0) {
    DetailSlot& t = detail_[k];
    t.used = frame_, t.urgency = dist;
    return t.state.load(std::memory_order_acquire) == 2 && t.mesh.ncl ? &t.mesh : nullptr;
  }
  if (!ask || !gate->enter()) return nullptr;
  int best = -1;
  uint32_t old = frame_ - 2;
  const bool wide = big(bigBld_, id);
  for (int j = kDetail - 1; j >= (wide ? 0 : kDetailBig) || (j >= 0 && best < 0); --j) {
    const DetailSlot& t = detail_[j];
    if (wide && j >= kDetailBig) continue;
    if (t.building < 0) { best = j; break; }
    if (const uint8_t st = t.state.load(std::memory_order_acquire); st == 1 || st == 3) continue;
    if (t.used < old) old = t.used, best = j;
  }
  if (wide && best < 0)
    for (int j = 0; j < kDetailBig; ++j) {
      const DetailSlot& t = detail_[j];
      if (const uint8_t st = t.state.load(std::memory_order_acquire); st == 1 || st == 3) continue;
      const float away = t.urgency + (big(bigBld_, t.building) ? 0 : 1000);
      if (away > dist + 12 && (best < 0 || away > detail_[best].urgency + (big(bigBld_, detail_[best].building) ? 0 : 1000))) best = j;
    }
  if (best < 0) return gate->leave(), nullptr;
  DetailSlot& t = detail_[best];
  if (t.building >= 0) detailOf_[t.building] = -1;
  t.building = (int16_t)id, t.used = frame_, t.urgency = dist, detailOf_[id] = (int8_t)best;
  t.state.store(1, std::memory_order_release);
  gate->leave();
  return nullptr;
}
bool Obra::settled(V3 at, float r) const {
  const int i0 = std::max(0, (int)((at.x - r) / kSectorSize)), i1 = std::min(kSectorsX - 1, (int)((at.x + r) / kSectorSize)), j0 = std::max(0, (int)((at.z - r) / kSectorSize)), j1 = std::min(kSectorsZ - 1, (int)((at.z + r) / kSectorSize));
  for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) if (!near(j * kSectorsX + i)) return false;
  return true;
}
bool Obra::buildNear(NearSlot& n) {
  const int s = n.sub;
  const uint32_t b0 = mundo->bldOf[s], b1 = mundo->bldOf[s + 1];
  const float X = (float)(s % kSectorsX) * kSectorSize, Z = (float)(s / kSectorsX) * kSectorSize;
  uint32_t at = 0;
  n.nbld = (int)(b1 - b0);
  n.bld = (Mesh*)n.mem, at = (uint32_t)((sizeof(Mesh) * (size_t)n.nbld + 15) & ~(size_t)15);
  n.tree = (Tree8*)(n.mem + at), n.ntree = 0;
  const float T = Mundo::kTreeCell;
  Tree t;
  for (int j = (int)(Z / T) - 1; (float)j * T < Z + kSectorSize; ++j)
    for (int i = (int)(X / T) - 1; (float)i * T < X + kSectorSize; ++i)
      if (i >= 0 && j >= 0 && mundo->treeAt(i, j, t) && t.x >= X && t.z >= Z && t.x < X + kSectorSize && t.z < Z + kSectorSize && n.ntree < 280)
        n.tree[n.ntree++] = {(uint16_t)((t.x - X) * 256), (uint16_t)((t.z - Z) * 256), (int16_t)(t.y * 64), t.kind, (uint8_t)((int)(t.yaw * (15 / (2 * PI))) << 4 | (int)((t.scale - .75f) / .55f * 15))};
  at += (uint32_t)((sizeof(Tree8) * (size_t)n.ntree + 15) & ~(size_t)15);
  // Lo que no cabe se nota porque la pieza sale vacia
  if (at + pavingBytes(s) > n.room) return false;
  at += buildPaving(x_->mat, s, n.mem + at, n.room - at, n.pave);
  if (n.room - at < 512) return false;
  mesher_.begin(x_->mat);
  buildLand(mesher_, s, n.step);
  late = late + mesher_.dropped;
  const bool land = mesher_.count() > 0;
  const uint32_t kl = mesher_.finish(n.mem + at, n.room - at, n.land);
  if (land && !kl) return false;
  at += kl;
  for (int i = 0; i < n.nbld; ++i) {
    mesher_.begin(x_->mat);
    buildBuilding(mesher_, (int)b0 + i, 1);
    const uint32_t k = mesher_.finish(n.mem + at, n.room - at, n.bld[i]);
    if (!k && n.room < kNearBytes) return false;
    if (!k) late = late + 1;
    at += k;
  }
  return true;
}
bool Obra::pick(Job& w) {
  if (ask_.load(std::memory_order_acquire)) return false;   // el juego quiere poner o quitar un sector
  NearSlot* a = nullptr;
  DetailSlot* d = nullptr;
  int left = 0;
  for (NearSlot& n : near_) if (n.state.load(std::memory_order_acquire) == 1) { ++left; if (!a || n.urgency < a->urgency) a = &n; }
  for (DetailSlot& t : detail_) if (t.state.load(std::memory_order_acquire) == 1) { ++left; if (!d || t.urgency < d->urgency) d = &t; }
  pending = left;
  if (!a && !d) return false;
  if (d && (!a || d->urgency < a->urgency)) a = nullptr; else d = nullptr;
  (a ? a->state : d->state).store(3, std::memory_order_release);
  building_.store(1, std::memory_order_release);
  return w = {a, d}, true;
}
void Obra::make(const Job& w) {
  if (DetailSlot* d = w.detail) {
    bool ok = true;
    mesher_.begin(x_->mat);
    buildBuilding(mesher_, d->building, 0);
    if (!mesher_.finish(d->mem, d->room, d->mesh)) {
      if (d->room < kDetailBytes) ok = false;
      else late = late + 1;
    }
    d->state.store(ok ? 2 : 4, std::memory_order_release);   // 4: no cabia; el juego le busca un hueco grande
  } else {
    const bool ok = buildNear(*w.near);
    w.near->state.store(ok ? 2 : 4, std::memory_order_release);
  }
  building_.store(0, std::memory_order_release);
  built = built + 1;
}
bool Obra::build() {
  Job j;
  if (!gate->enter()) return false;
  const bool ok = pick(j);
  gate->leave();
  if (ok) make(j);
  return ok;
}
}  // namespace vi
