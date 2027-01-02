#include "obra.h"
#include <algorithm>
#include <cstring>
#include <new>
#include "game/platform.h"
namespace vi {
uint8_t* Bloques::alloc(uint32_t n) {
  n = (n + 63) & ~63u;
  if (n_ == kMax) return nullptr;
  uint32_t best = 0xFFFFFFFF, at = 0, end = 0;   // el hueco mas ajustado: deja intactos los grandes
  int pos = -1;
  for (int i = 0; i <= n_; ++i) {
    const uint32_t gap = (i < n_ ? b_[i].ofs : size_) - end;
    if (gap >= n && gap < best) best = gap, at = end, pos = i;
    if (i < n_) end = b_[i].ofs + b_[i].n;
  }
  if (pos < 0) return nullptr;
  memmove(b_ + pos + 1, b_ + pos, (size_t)(n_ - pos) * sizeof b_[0]);
  b_[pos] = {at, n}, ++n_;
  return mem_ + at;
}
void Bloques::free(const uint8_t* p) {
  for (int i = 0; i < n_; ++i)
    if (mem_ + b_[i].ofs == p) {
      memmove(b_ + i, b_ + i + 1, (size_t)(n_ - i - 1) * sizeof b_[0]), --n_;
      return;
    }
}
bool Obra::begin(const Extra* x) {
  x_ = x;
  if (!gate) {                                   // memoria interna: ver Gate
    void* g = fastAlloc(sizeof(Gate));
    if (!g) return false;
    gate = new (g) Gate;
  }
  if (!mesher_.create()) return false;
  for (int16_t& k : farAt_) k = -1;
  uint8_t *a = (uint8_t*)bigAlloc(kNearBytes), *b = (uint8_t*)bigAlloc(kDetailBytes);
  if (!a || !b) return false;
  nearMem_.begin(a, kNearBytes), detailMem_.begin(b, kDetailBytes);
  far_ = (FarSlot*)bigAlloc(sizeof(FarSlot) * kFarN);
  uint8_t* m = (uint8_t*)bigAlloc(kFarBytes);
  if (!far_ || !m || !(temp_ = (uint8_t*)bigAlloc(kTemp))) return false;
  for (int i = 0; i < kFarN; ++i) new (far_ + i) FarSlot;
  farMem_.begin(m, kFarBytes);
  return true;
}
namespace {
struct S { int32_t s; float d; };
int around(V3 e, float want, S* list, int max) {
  const int si = (int)clampf(e.x / kSectorSize, 0, kSectorsX - 1), sj = (int)clampf(e.z / kSectorSize, 0, kSectorsZ - 1), R = (int)(want / kSectorSize) + 1;
  int n = 0;
  for (int j = std::max(0, sj - R); j <= std::min(kSectorsZ - 1, sj + R); ++j)
    for (int i = std::max(0, si - R); i <= std::min(kSectorsX - 1, si + R); ++i) {
      const float x0 = (float)i * kSectorSize, z0 = (float)j * kSectorSize, dx = e.x - clampf(e.x, x0, x0 + kSectorSize), dz = e.z - clampf(e.z, z0, z0 + kSectorSize), d = sqrtf(dx * dx + dz * dz);
      if (d < want && n < max) list[n++] = {j * kSectorsX + i, d};
    }
  std::sort(list, list + n, [](const S& a, const S& b) { return a.d < b.d; });
  return n;
}
}  // namespace
void Obra::want(V3 e, V3 look, float want) {
  ++frame_;
  S list[100];
  const int n = around(e, want + 40, list, 100);
  for (int i = 0; i < n; ++i) {
    const int s = list[i].s;
    const V3 mid{((float)(s % kSectorsX) + .5f) * kSectorSize, e.y, ((float)(s / kSectorsX) + .5f) * kSectorSize};
    const float ahead = dot(norm(mid - e), look), urgency = list[i].d + (ahead < 0 ? 60 : 0);
    const uint8_t step = list[i].d < 100 ? 1 : 2;
    int k = near_[nearAt_[nearKey(s)]].sub == s ? nearAt_[nearKey(s)] : -1;
    if (k >= 0 && near_[k].state.load(std::memory_order_acquire) == 4) {   // no quedaba memoria: se suelta lo mas lejano que no sea mas urgente, y a repetir
      int far = -1;
      float d = urgency + 20;
      for (int j = 0; j < kNear; ++j) {
        const uint8_t st = near_[j].state.load(std::memory_order_acquire);
        if (j == k || near_[j].sub < 0 || st == 3 || st == 1) continue;
        if (const float u = near_[j].urgency + (near_[j].used + 2 < frame_ ? 1000.f : 0.f); u > d) d = u, far = j;
      }
      if (far >= 0) near_[far].state.store(0, std::memory_order_release), near_[far].sub = -1, near_[k].state.store(1, std::memory_order_release), ++desaloja_;
      near_[k].used = frame_, near_[k].urgency = urgency;
      continue;
    }
    if (k >= 0) {
      NearSlot& q = near_[k];
      q.used = frame_, q.urgency = urgency;
      if (step < q.step && q.state.load(std::memory_order_acquire) == 2 && q.land.ncl) q.step = step, q.state.store(1, std::memory_order_release);
      continue;
    }
    if (list[i].d > want || !mundo->page(Mundo::bigOf(s))) continue;
    int best = -1;
    uint32_t old = frame_ - 2;
    for (int j = 0; j < kNear; ++j) {
      const NearSlot& q = near_[j];
      if (q.sub < 0 && q.state.load(std::memory_order_acquire) == 0) { best = j; break; }
      const uint8_t st = q.state.load(std::memory_order_acquire);
      if (st == 3 || (st == 1 && q.used + 40 > frame_)) continue;
      if (q.used < old) old = q.used, best = j;
    }
    if (best < 0) continue;
    NearSlot& q = near_[best];
    q.sub = s, q.used = frame_, q.urgency = urgency, q.step = step, nearAt_[nearKey(s)] = (uint8_t)best;
    q.state.store(1, std::memory_order_release);
  }
}
void Obra::wantFar(V3 e, V3 look, float reach) {
  // Lo que se queda atras se devuelve; no se dibuja desde hace rato
  for (int k = 0; k < kFarN; ++k) {
    FarSlot& q = far_[k];
    if (q.sub < 0) {                             // retirado para dejar sitio: su memoria, cuando ya nadie lo este pintando
      if (q.used + 4 <= frame_ && q.state.load(std::memory_order_acquire) == 6) q.state.store(5, std::memory_order_release);
      continue;
    }
    const float x = ((float)(q.sub % kSectorsX) + .5f) * kSectorSize - e.x, z = ((float)(q.sub / kSectorsX) + .5f) * kSectorSize - e.z;
    const uint8_t st = q.state.load(std::memory_order_acquire);
    if (x * x + z * z < (reach + 170) * (reach + 170) || st == 3 || st == 5 || (st == 2 && q.used + 4 > frame_)) continue;
    if (farAt_[farKey(q.sub)] == k) farAt_[farKey(q.sub)] = -1;
    q.sub = -1, q.state.store(st == 2 ? 5 : 0, std::memory_order_release);
  }
  S list[330];
  const int n = around(e, reach, list, 330);
  int at = 0;
  float falta = 1e9f;                            // el mas cercano que no ha cabido
  for (int i = 0; i < n; ++i) {
    const int s = list[i].s;
    const V3 mid{((float)(s % kSectorsX) + .5f) * kSectorSize, e.y, ((float)(s / kSectorsX) + .5f) * kSectorSize};
    const float urgency = 260 + list[i].d + (dot(norm(mid - e), look) < .2f ? 400 : 0);
    if (const int k = farAt_[farKey(s)]; k >= 0 && far_[k].sub == s) {
      far_[k].urgency = urgency;
      if (far_[k].state.load(std::memory_order_acquire) == 4 && mundo->lejana(Mundo::bigOf(s))) falta = minF2(falta, list[i].d), far_[k].state.store(1, std::memory_order_release);   // no cupo, o su pagina se fue: otra vez
      continue;
    }
    if (!mundo->lejana(Mundo::bigOf(s))) continue;
    while (at < kFarN && (far_[at].sub >= 0 || far_[at].state.load(std::memory_order_acquire) != 0)) ++at;
    if (at == kFarN) break;
    FarSlot& q = far_[at];
    q.sub = s, q.used = 0, q.urgency = urgency, farAt_[farKey(s)] = (int16_t)at;
    q.state.store(1, std::memory_order_release);
  }
  if (falta < 1e8f) {                            // sitio para el: fuera el mas lejano, que es el que mas niebla tiene delante
    int peor = -1;
    float pd = falta + 120;
    for (int k = 0; k < kFarN; ++k)
      if (const FarSlot& q = far_[k]; q.sub >= 0 && q.mem && q.state.load(std::memory_order_acquire) == 2) {
        const float x = ((float)(q.sub % kSectorsX) + .5f) * kSectorSize - e.x, z = ((float)(q.sub / kSectorsX) + .5f) * kSectorSize - e.z, d = sqrtf(x * x + z * z);
        if (d > pd) pd = d, peor = k;
      }
    if (peor >= 0) farAt_[farKey(far_[peor].sub)] = -1, far_[peor].sub = -1, far_[peor].state.store(6, std::memory_order_release);
  }
}
bool Obra::forget(int big) {
  for (NearSlot& q : near_) if (q.sub >= 0 && Mundo::bigOf(q.sub) == big && q.state.load(std::memory_order_acquire) == 3) return false;
  for (DetailSlot& q : detail_) if (q.group >= 0 && Mundo::bigOf(q.group / 9) == big && q.state.load(std::memory_order_acquire) == 3) return false;
  for (NearSlot& q : near_) if (q.sub >= 0 && Mundo::bigOf(q.sub) == big) q.state.store(0, std::memory_order_release), q.sub = -1;
  for (DetailSlot& q : detail_) if (q.group >= 0 && Mundo::bigOf(q.group / 9) == big) q.state.store(0, std::memory_order_release), q.group = -1;
  return true;
}
const DetailSlot* Obra::detail(int id, float dist, bool ask) {
  for (DetailSlot& t : detail_)
    if (t.group == id) {
      t.used = frame_, t.urgency = dist;
      const uint8_t st = t.state.load(std::memory_order_acquire);
      if (st == 4) {                             // sin sitio: se suelta el mas lejano
        int far = -1;
        float d = dist + 4;
        for (int j = 0; j < kDetail; ++j)
          if (const uint8_t o = detail_[j].state.load(std::memory_order_acquire); detail_[j].group >= 0 && detail_ + j != &t && o == 2 && detail_[j].urgency + (detail_[j].used + 2 < frame_ ? 1000 : 0) > d) d = detail_[j].urgency + (detail_[j].used + 2 < frame_ ? 1000 : 0), far = j;
        if (far >= 0) detail_[far].state.store(0, std::memory_order_release), detail_[far].group = -1, t.state.store(1, std::memory_order_release);
        return nullptr;
      }
      return st == 2 && t.mesh.ncl ? &t : nullptr;
    }
  if (!ask || !gate->enter()) return nullptr;
  int best = -1;
  uint32_t old = frame_ - 2;
  for (int j = 0; j < kDetail; ++j) {
    const DetailSlot& t = detail_[j];
    const uint8_t st = t.state.load(std::memory_order_acquire);
    if (t.group < 0 && st == 0) { best = j; break; }
    if (st == 1 || st == 3) continue;
    if (t.used < old) old = t.used, best = j;
  }
  if (best >= 0) {
    DetailSlot& t = detail_[best];
    t.group = id, t.used = frame_, t.urgency = dist;
    t.state.store(1, std::memory_order_release);
  }
  return gate->leave(), nullptr;
}
bool Obra::settled(V3 at, float r) const {
  S list[60];
  for (int i = 0, n = around(at, r, list, 60); i < n; ++i) if (mundo->page(Mundo::bigOf(list[i].s)) && !near(list[i].s)) return false;
  return true;
}
// La malla se construye en la mesa y se copia a su sitio: asi se sabe cuanto pide. Lo que apuntan sus piezas se corre con ella
static void corre(Mesh& m, ptrdiff_t d) {
  if (!m.ncl) return;
  m.v = (const PVtx*)((const uint8_t*)m.v + d), m.idx += d, m.cl = (const Cluster*)((const uint8_t*)m.cl + d);
}
bool Obra::buildNear(NearSlot& n) {
  const int s = n.sub;
  n.y = chunkY(s);
  const V3 o = chunkOrigin(s, n.y);
  if (n.mem) nearMem_.free(n.mem), n.mem = nullptr;
  uint32_t at = buildPaving(x_->mat, s, temp_, kTemp, n.pave, o);
  auto piece = [&](Mesh& to) {
    late = late + mesher_.dropped;
    to = Mesh{};
    if (!mesher_.count()) return;
    const uint32_t k = kTemp - at < 256 ? 0 : mesher_.finish(temp_ + at, kTemp - at, to);
    if (!k) to = Mesh{}, late = late + 1;        // no deberia pasar: el mayor del distrito ocupa 108 KB
    at += k;
  };
  mesher_.begin(x_->mat);
  buildLand(mesher_, s, n.step, o);
  piece(n.land);
  for (int g = 0; g < 9; ++g) {
    mesher_.begin(x_->mat);
    buildGroup(mesher_, s, g, o, 1);
    piece(n.grupo[g]);
  }
  if (at > nearTop) nearTop = at;
  if (!(n.mem = nearMem_.alloc(at))) {           // lo de los trozos que ya nadie usa
    for (NearSlot& q : near_) if (q.mem && q.state.load(std::memory_order_acquire) == 0) nearMem_.free(q.mem), q.mem = nullptr;
    if (!(n.mem = nearMem_.alloc(at))) return false;
  }
  memcpy(n.mem, temp_, at);
  const ptrdiff_t d = n.mem - temp_;
  corre(n.pave, d), corre(n.land, d);
  for (Mesh& g : n.grupo) corre(g, d);
  nearUsed = nearMem_.used();
  return true;
}
bool Obra::buildFar_(FarSlot& f) {
  f.y = chunkY(f.sub), f.mesh = Mesh{}, f.mem = nullptr;
  if (!mundo->lejana(Mundo::bigOf(f.sub))) return false;
  mesher_.begin(x_->mat);
  buildFar(mesher_, f.sub, chunkOrigin(f.sub, f.y));
  const uint32_t k = mesher_.finish(temp_, kTemp, f.mesh);
  if (!k) return true;
  if (!(f.mem = farMem_.alloc(k))) { f.mesh = Mesh{}, late = late + 1; return false; }
  memcpy(f.mem, temp_, k);
  corre(f.mesh, f.mem - temp_);
  farUsed = farMem_.used();
  return true;
}
bool Obra::pick(Job& w) {
  if (ask_.load(std::memory_order_acquire)) return false;   // el juego quiere poner o quitar un sector
  NearSlot* a = nullptr;
  DetailSlot* d = nullptr;
  FarSlot* f = nullptr;
  int left = 0;
  float best = 1e9f;
  for (NearSlot& n : near_) if (n.state.load(std::memory_order_acquire) == 1) { ++left; if (n.urgency < best) best = n.urgency, a = &n; }
  for (DetailSlot& t : detail_) if (t.state.load(std::memory_order_acquire) == 1) { ++left; if (t.urgency < best) best = t.urgency, d = &t, a = nullptr; }
  for (int i = 0; i < kFarN; ++i) {
    FarSlot& t = far_[i];
    const uint8_t st = t.state.load(std::memory_order_acquire);
    if (st == 5) { if (t.mem) farMem_.free(t.mem), t.mem = nullptr; t.state.store(0, std::memory_order_release); }
    if (st == 1) { ++left; if (t.urgency < best) best = t.urgency, f = &t, a = nullptr, d = nullptr; }
  }
  pending = left;
  if (!a && !d && !f) return false;
  (a ? a->state : d ? d->state : f->state).store(3, std::memory_order_release);
  building_.store(1, std::memory_order_release);
  return w = {a, d, f}, true;
}
void Obra::make(const Job& w) {
  if (DetailSlot* d = w.detail) {
    bool ok = true;
    const int s = d->group / 9;
    d->y = chunkY(s);
    mesher_.begin(x_->mat);
    buildGroup(mesher_, s, d->group % 9, chunkOrigin(s, d->y), 0);
    late = late + mesher_.dropped;
    if (d->mem) detailMem_.free(d->mem), d->mem = nullptr;
    d->mesh = Mesh{};
    if (const uint32_t k = mesher_.count() ? mesher_.finish(temp_, kTemp, d->mesh) : 0; k) {
      if (k > detailTop) detailTop = k;
      if (!(d->mem = detailMem_.alloc(k))) {
        for (DetailSlot& q : detail_) if (q.mem && q.state.load(std::memory_order_acquire) == 0) detailMem_.free(q.mem), q.mem = nullptr;
        d->mem = detailMem_.alloc(k);
      }
      if (d->mem) memcpy(d->mem, temp_, k), corre(d->mesh, d->mem - temp_), detailUsed = detailMem_.used(); else d->mesh = Mesh{}, ok = false;
    }
    d->state.store(ok ? 2 : 4, std::memory_order_release);   // 4: no quedaba memoria
  } else if (FarSlot* f = w.far) { const bool ok = buildFar_(*f); f->state.store(ok ? 2 : 4, std::memory_order_release); }
  else {
    const bool ok = buildNear(*w.near);
    w.near->state.store(ok ? 2 : 4, std::memory_order_release);
  }
  building_.store(0, std::memory_order_release);
  built = built + 1;
}
}  // namespace vi
