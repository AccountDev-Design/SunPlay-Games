#include "game/world/streaming.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "game/vehicles/model.h"
namespace gp4 {
using vi::mundo;
uint8_t* Arena::alloc(uint32_t n) {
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
  memmove(b_ + pos + 1, b_ + pos, (size_t)(n_ - pos) * sizeof(Block));
  b_[pos] = {at, n}, ++n_;
  return mem_ + at;
}
void Arena::free(const uint8_t* p) {
  for (int i = 0; i < n_; ++i)
    if (mem_ + b_[i].ofs == p) {
      memmove(b_ + i, b_ + i + 1, (size_t)(n_ - i - 1) * sizeof(Block)), --n_;
      return;
    }
}
uint32_t Arena::used() const {
  uint32_t n = 0;
  for (int i = 0; i < n_; ++i) n += b_[i].n;
  return n;
}
bool Streamer::openCars() {
  const char* const path = "gp4/coches.bin";
  vi::CarFileHeader& h = carHead_;
  if ((carFile_ = fs_->open(path, false)) < 0) return false;
  if (fs_->read(carFile_, 0, &h, sizeof h) != (int32_t)sizeof h || h.magic != vi::kCarMagic || h.n != (uint32_t)(kModels + (int)CarKind::Count)) return false;
  uint32_t most = 0;
  for (int l = 0; l < 3; ++l) if (h.packed[l] > 65535 || h.most[l] > 512 << 10) return false; else most = std::max(most, h.packed[l]);
  const uint32_t nt = h.n * (uint32_t)sizeof(vi::CarEntry);
  uint8_t lens[vi::CS_COUNT][256];
  if (!carTab_ && (!(carTab_ = (vi::CarEntry*)bigAlloc(nt)) || !(carOf_ = (uint8_t*)bigAlloc(h.n * 3)) || !(packed_ = (uint8_t*)bigAlloc(most + 1024)))) return false;
  for (uint32_t o = 0; o < nt; o += 32768) if (const uint32_t k = std::min<uint32_t>(32768, nt - o); fs_->read(carFile_, (uint32_t)sizeof h + o, (uint8_t*)carTab_ + o, k) != (int32_t)k) return false;
  if (fs_->read(carFile_, (uint32_t)sizeof h + nt, lens, sizeof lens) != (int32_t)sizeof lens || !codec_.begin(lens)) return false;
  memset(carOf_, 255, h.n * 3);
  auto* m = (uint8_t*)bigAlloc(kCarBytes + 64);
  if (!m) return false;
  arena_.begin((uint8_t*)(((uintptr_t)m + 63) & ~(uintptr_t)63), kCarBytes);
  stats.used += kCarBytes;
  return true;
}
bool Streamer::fetchCar(int id, uint8_t* to) {
  const vi::CarEntry& e = carTab_[id / 3];
  const int l = id % 3;
  uint32_t at = e.ofs;
  for (int k = 0; k < l; ++k) at += e.size[k];
  if (carFile_ < 0) carFile_ = fs_->open("gp4/coches.bin", false);
  if (carFile_ < 0) return add(errors_, 1), false;
  // Se piden sectores enteros de 512: la unidad los lee sin copiarlos dos veces
  const uint32_t a = at & ~511u, n = at + e.size[l] - a;
  auto* buf = (uint8_t*)(((uintptr_t)packed_ + 63) & ~(uintptr_t)63);
  if (fs_->read(carFile_, a, buf, n) != (int32_t)n) return fs_->close(carFile_), carFile_ = -1, add(errors_, 1), false;
  const uint8_t* p = buf + (at - a);
  const uint32_t size = e.size[l] - 2u;
  if ((uint16_t)crc32(p + 2, size) != (p[0] | p[1] << 8) || !codec_.decode(p + 2, size, to, e.mem[l] * 8u, common_->bank().ntex, common_->bank().npal)) return add(crcErrors_, 1), add(errors_, 1), false;
  errors_ = 0, add(loads_, 1), add(bytes_, n);
  return true;
}
bool Streamer::openBin(Bin& b, const char* path) {
  uint32_t h[4];
  if ((b.file = fs_->open(path, false)) < 0) return false;
  if (fs_->read(b.file, 0, h, 16) != 16 || h[0] != 0x4E494256 || h[1] > 4096) return false;   // "VBIN"
  b.n = h[1], b.most = h[2];
  if (!b.tab && !(b.tab = (WChunk*)bigAlloc(b.n * sizeof(WChunk)))) return false;
  return fs_->read(b.file, 16, b.tab, b.n * (uint32_t)sizeof(WChunk)) == (int32_t)(b.n * sizeof(WChunk));
}
bool Streamer::begin(FileSystem* fs, const WorldData* w, const Assets* common) {
  fs_ = fs, w_ = w, common_ = common;
  if (!openCars() || !openBin(rooms_, "gp4/interiores.bin")) return false;
  for (Slot& s : sec_) if (!(s.data = (uint8_t*)bigAlloc(w->hdr->maxSector))) return false;
  if (!(in_.data = (uint8_t*)bigAlloc(rooms_.most))) return false;
  stats.used += w->hdr->maxSector * kSec + rooms_.most;
  const vi::Extra* x = (const vi::Extra*)common->extra();
  if (common->extraSize() < sizeof(vi::Extra) || x->magic != vi::kExtraMagic) return false;
  return obra.begin(x);
}
void Streamer::update(V3 p, V3 v, V3 look, const Gfx&, int, bool active) {
  ++frame_, focus_ = p, active_ = active;
  if (!obra.gate->enter()) return;               // la tarea esta eligiendo trabajo: a la proxima imagen
  obra.begin();
  // Sectores: los que quedan a menos de 330 m, o a menos de 200 de donde se estara en cuatro segundos
  const V3 q = p + v * 4;
  struct N { int16_t id; float d; } need[kBig];
  int n = 0;
  for (int s = 0; s < kBig; ++s) {
    const float x0 = (float)(s % kBigX) * kBigSize, z0 = (float)(s / kBigX) * kBigSize;
    auto dist = [&](V3 a) { const float dx = a.x - clampf(a.x, x0, x0 + kBigSize), dz = a.z - clampf(a.z, z0, z0 + kBigSize); return sqrtf(dx * dx + dz * dz); };
    const float d = std::min(dist(p), dist(q) + 60);
    if (d < 330) need[n++] = {(int16_t)s, d};
  }
  std::sort(need, need + n, [](const N& a, const N& b) { return a.d < b.d; });
  stats.pending = 0, stats.ready = 0;
  for (int i = 0; i < n; ++i) {
    int at = -1;
    for (int k = 0; k < kSec; ++k) if (sec_[k].chunk == need[i].id) at = k;
    if (at >= 0) {
      Slot& s = sec_[at];
      s.used = frame_, s.prio = need[i].d;
      const uint8_t st = s.state.load(std::memory_order_acquire);
      if (st == LOADED && obra.free()) {  // lo que hace falta de el ya se puede usar
        vi::Sector S;
        if (S.attach(s.data, w_->chunk[s.chunk].size)) mundo->put(s.chunk, S), s.state.store(READY, std::memory_order_release);
        else s.state.store(FREE, std::memory_order_release), s.chunk = -1, add(errors_, 1);
      }
      if (st == BAD) s.state.store(QUEUED, std::memory_order_release);   // se reintenta
      (st == READY ? stats.ready : stats.pending)++;
      continue;
    }
    ++stats.pending;
    int best = -1;
    uint32_t old = frame_ - 30;                   // recien usado: puede hacer falta al dar la vuelta
    for (int k = 0; k < kSec; ++k) {
      Slot& s = sec_[k];
      const uint8_t st = s.state.load(std::memory_order_acquire);
      if (s.chunk < 0) { best = k; break; }
      if (st != LOADING && s.used < old) old = s.used, best = k;
    }
    if (best < 0) { ++stats.denied; continue; }
    Slot& s = sec_[best];
    if (s.chunk >= 0) {
      if (!obra.free() || !obra.forget(s.chunk)) continue;   // a la proxima imagen
      mundo->drop(s.chunk);
    }
    s.chunk = need[i].id, s.used = frame_, s.prio = need[i].d;
    s.state.store(QUEUED, std::memory_order_release);
  }
  // Interior
  if (interior_ != in_.chunk && in_.state.load(std::memory_order_acquire) != LOADING) {
    in_.pack.close();
    in_.chunk = (int16_t)interior_;
    in_.state.store(interior_ >= 0 ? (uint8_t)QUEUED : (uint8_t)FREE, std::memory_order_release);
  }
  if (in_.state.load(std::memory_order_acquire) == LOADED) {
    const char* e = in_.pack.open(in_.data, rooms_.tab[in_.chunk].size, common_, false);
    if (e) printf("interior %d: %s\n", in_.chunk, e), add(errors_, 1);
    in_.state.store(e ? (uint8_t)BAD : (uint8_t)READY, std::memory_order_release);
  }
  for (CarSlot& s : car_)
    if (s.state.load(std::memory_order_acquire) == LOADED) {
      if (onCar) onCar(s.chunk / 3, ((vi::CarPiece*)s.data)->mesh[0]);
      s.state.store(READY, std::memory_order_release);
    }
  if (active) obra.want(p, look, 205 * lod);
  obra.gate->leave();
  stats.loads = loads_, stats.bytes = bytes_, stats.crcErrors = crcErrors_;
}
const vi::CarPiece* Streamer::piece(int m, int level) {
  if (m < 0 || m >= (int)carHead_.n) return nullptr;
  const int id = m * 3 + level;
  if (const int k = carOf_[id]; k < kPieces) {
    CarSlot& s = car_[k];
    s.used = frame_;
    const uint8_t st = s.state.load(std::memory_order_acquire);
    if (st == BAD && !(frame_ & 127)) s.state.store(QUEUED, std::memory_order_release);   // se reintenta de vez en cuando
    return st == READY ? (const vi::CarPiece*)s.data : nullptr;
  }
  if (!obra.gate->enter()) return nullptr;
  // Sitio: el hueco libre, y si no hay memoria se sueltan las piezas que llevan mas tiempo sin dibujarse
  const uint32_t need = carTab_[m].mem[level] * 8u;
  uint8_t* mem = nullptr;
  int at = -1;
  for (int tries = 0; tries < 24; ++tries) {
    if (at < 0) for (int k = 0; k < kPieces && at < 0; ++k) if (car_[k].chunk < 0) at = k;
    if (at >= 0 && (mem = arena_.alloc(need))) break;
    int old = -1;
    uint32_t t = frame_ - 20;
    for (int k = 0; k < kPieces; ++k) {
      const uint8_t st = car_[k].state.load(std::memory_order_acquire);
      if (car_[k].chunk >= 0 && st != LOADING && st != LOADED && car_[k].used < t) t = car_[k].used, old = k;
    }
    if (old < 0) break;
    CarSlot& s = car_[old];
    arena_.free(s.data), carOf_[s.chunk] = 255, s.chunk = -1, s.data = nullptr;
    s.state.store(FREE, std::memory_order_release);
  }
  if (!mem) return ++stats.denied, obra.gate->leave(), nullptr;
  CarSlot& s = car_[at];
  s.chunk = (int16_t)id, s.used = frame_, s.data = mem, carOf_[id] = (uint8_t)at;
  s.state.store(QUEUED, std::memory_order_release);
  obra.gate->leave();
  return nullptr;
}
const ObjSet* Streamer::car(int m, ObjSet& o) {
  o = ObjSet{}, o.levels = 3, o.d1 = 11, o.d2 = 30;
  for (int l = 0; l < 3; ++l) if (const vi::CarPiece* p = piece(m, l)) o.lod[l] = &p->mesh[0];
  return o.lod[0] && o.lod[1] && o.lod[2] ? &o : nullptr;
}
bool Streamer::settled() const {
  if (interior_ >= 0) return interior(interior_) != nullptr;
  const int s = vi::Mundo::sectorId(focus_.x, focus_.z);
  for (int k = 0; k < kSec; ++k)
    if (sec_[k].chunk >= 0 && sec_[k].used == frame_ && sec_[k].prio < 200 && sec_[k].state.load(std::memory_order_acquire) != READY) return false;
  return (s < 0 || mundo->sector(s)) && (!active_ || obra.settled(focus_, 90));
}
bool Streamer::fetch(int& file, const char* path, const WChunk& c, uint8_t* to) {
  if (file < 0) file = fs_->open(path, false);
  if (file < 0) return add(errors_, 1), false;
  for (uint32_t o = 0; o < c.size; o += 32768) {
    const uint32_t n = std::min<uint32_t>(32768, c.size - o);
    if (fs_->read(file, c.ofs + o, to + o, n) != (int32_t)n) return fs_->close(file), file = -1, add(errors_, 1), false;
  }
  if (crc32(to, c.size) != c.crc) return add(crcErrors_, 1), add(errors_, 1), false;
  errors_ = 0, add(loads_, 1), add(bytes_, c.size);
  return true;
}
bool Streamer::step() {
  // Primero el suelo que se pisa; despues, la puerta que se acaba de cruzar, las mallas y los coches. Se elige con la puerta
  // cerrada, para que el juego no cambie el hueco a la vez, y se lee o se construye con ella abierta.
  if (!obra.gate->enter()) return false;
  auto queued = [](const Slot& q) { return q.state.load(std::memory_order_acquire) == QUEUED; };
  Slot *s = nullptr, *what = nullptr;
  CarSlot* car = nullptr;
  vi::Obra::Job job;
  for (Slot& q : sec_) if (queued(q) && (!s || q.prio < s->prio)) s = &q;
  if (queued(in_) && !(s && s->prio < 60)) what = &in_;
  else if (s && s->prio < 160) what = s;
  else if (!obra.pick(job)) {
    // Coches: lo que se esta dibujando ahora, y antes lo mas lejano, que son mil bytes y ya se ve como es
    for (CarSlot& q : car_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!car || q.used > car->used || (q.used == car->used && q.chunk % 3 > car->chunk % 3))) car = &q;
    if (!car) what = s;
  }
  const int id = car ? car->chunk : what ? what->chunk : -1;
  if (car) car->state.store(LOADING, std::memory_order_release);
  if (what) what->state.store(LOADING, std::memory_order_release);
  obra.gate->leave();
  if (job.near || job.detail) return obra.make(job), true;
  if (car) return car->state.store(fetchCar(id, car->data) ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release), true;
  if (!what) return false;
  bool ok = false;
  if (what == &in_) ok = id >= 0 && id < (int)rooms_.n && fetch(rooms_.file, "gp4/interiores.bin", rooms_.tab[id], in_.data);
  else ok = fetch(file_, "gp4/mundo.bin", w_->chunk[id], what->data);
  what->state.store(ok ? (uint8_t)LOADED : what == &in_ ? (uint8_t)QUEUED : (uint8_t)BAD, std::memory_order_release);
  return ok || what != &in_;
}
void Streamer::dump() const {
  for (const Slot& s : sec_) printf("sector %d estado %d prio %.0f\n", s.chunk, (int)s.state.load(), (double)s.prio);
}
}  // namespace gp4
