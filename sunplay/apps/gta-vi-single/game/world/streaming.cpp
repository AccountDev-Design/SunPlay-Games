#include "game/world/streaming.h"
#include <algorithm>
#include <cstdio>
namespace gp4 {
using vi::mundo;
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
  if (!openBin(cars_, "gp4/coches.bin") || !openBin(rooms_, "gp4/interiores.bin")) return false;
  for (int16_t& k : carOf_) k = -1;
  for (Slot& s : sec_) if (!(s.data = (uint8_t*)bigAlloc(w->hdr->maxSector))) return false;
  for (Slot& s : car_) if (!(s.data = (uint8_t*)bigAlloc(cars_.most))) return false;
  if (!(in_.data = (uint8_t*)bigAlloc(rooms_.most))) return false;
  stats.used = w->hdr->maxSector * kSec + cars_.most * kCarSlots + rooms_.most;
  const vi::Extra* x = (const vi::Extra*)common->extra();
  if (common->extraSize() < sizeof(vi::Extra) || x->magic != vi::kExtraMagic) return false;
  return obra.begin(x);
}
void Streamer::update(V3 p, V3 v, V3 look, const Gfx&, int, bool active) {
  ++frame_, focus_ = p, active_ = active;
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
      if (st == LOADED) {  // lo que hace falta de el ya se puede usar
        vi::Sector S;
        if (S.attach(s.data, w_->chunk[s.chunk].size)) mundo->put(s.chunk, S), s.state.store(READY, std::memory_order_release);
        else s.state.store(FREE, std::memory_order_release), s.chunk = -1, ++errors_;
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
      if (!obra.forget(s.chunk)) continue;        // a la proxima imagen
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
    if (e) printf("interior %d: %s\n", in_.chunk, e), ++errors_;
    in_.state.store(e ? (uint8_t)BAD : (uint8_t)READY, std::memory_order_release);
  }
  for (Slot& s : car_)
    if (s.state.load(std::memory_order_acquire) == LOADED) {
      const char* e = s.pack.open(s.data, cars_.tab[s.chunk].size, common_, false);
      s.state.store(e ? (uint8_t)BAD : (uint8_t)READY, std::memory_order_release);
    }
  if (active) obra.want(p, look, 205 * lod);
  stats.loads = loads_, stats.bytes = bytes_, stats.crcErrors = crcErrors_;
}
const ObjSet* Streamer::car(int m) {
  if (m < 0 || m >= (int)cars_.n) return nullptr;
  if (const int k = carOf_[m]; k >= 0) {
    Slot& s = car_[k];
    s.used = frame_;
    return s.state.load(std::memory_order_acquire) == READY ? &s.pack.set(0) : nullptr;
  }
  int best = -1;
  uint32_t old = frame_ - 20;
  for (int k = 0; k < kCarSlots; ++k) {
    if (car_[k].chunk < 0) { best = k; break; }
    const uint8_t st = car_[k].state.load(std::memory_order_acquire);
    if (st != LOADING && st != LOADED && car_[k].used < old) old = car_[k].used, best = k;
  }
  if (best < 0) return nullptr;
  Slot& s = car_[best];
  if (s.chunk >= 0) carOf_[s.chunk] = -1, s.pack.close();
  s.chunk = (int16_t)m, s.used = frame_, carOf_[m] = (int16_t)best;
  s.state.store(QUEUED, std::memory_order_release);
  return nullptr;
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
  if (file < 0) return ++errors_, false;
  for (uint32_t o = 0; o < c.size; o += 32768) {
    const uint32_t n = std::min<uint32_t>(32768, c.size - o);
    if (fs_->read(file, c.ofs + o, to + o, n) != (int32_t)n) return fs_->close(file), file = -1, ++errors_, false;
  }
  if (crc32(to, c.size) != c.crc) return ++crcErrors_, ++errors_, false;
  errors_ = 0, ++loads_, bytes_ += c.size;
  return true;
}
bool Streamer::step() {
  // Primero el suelo que se pisa; despues, la puerta que se acaba de cruzar, las mallas y los coches
  Slot* s = nullptr;
  for (Slot& q : sec_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!s || q.prio < s->prio)) s = &q;
  auto done = [](Slot& q, bool ok) { q.state.store(ok ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release); };
  if (in_.state.load(std::memory_order_acquire) == QUEUED && !(s && s->prio < 60)) {
    in_.state.store(LOADING, std::memory_order_release);
    const int c = in_.chunk;
    const bool ok = c >= 0 && c < (int)rooms_.n && fetch(rooms_.file, "gp4/interiores.bin", rooms_.tab[c], in_.data);
    in_.state.store(ok ? (uint8_t)LOADED : (uint8_t)QUEUED, std::memory_order_release);
    return ok;
  }
  if (s && s->prio < 160) {
    s->state.store(LOADING, std::memory_order_release);
    return done(*s, fetch(file_, "gp4/mundo.bin", w_->chunk[s->chunk], s->data)), true;
  }
  if (obra.build()) return true;
  Slot* c = nullptr;
  for (Slot& q : car_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!c || q.used > c->used)) c = &q;
  if (c) {
    c->state.store(LOADING, std::memory_order_release);
    return done(*c, fetch(cars_.file, "gp4/coches.bin", cars_.tab[c->chunk], c->data)), true;
  }
  if (s) {
    s->state.store(LOADING, std::memory_order_release);
    return done(*s, fetch(file_, "gp4/mundo.bin", w_->chunk[s->chunk], s->data)), true;
  }
  return false;
}
void Streamer::dump() const {
  for (const Slot& s : sec_) printf("sector %d estado %d prio %.0f\n", s.chunk, (int)s.state.load(), (double)s.prio);
}
}  // namespace gp4
