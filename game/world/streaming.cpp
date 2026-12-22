#include "game/world/streaming.h"
#include <cstdio>
#include <cstring>
#include <new>
#if defined(__SANITIZE_ADDRESS__)  // en las pruebas: usar un sector ya soltado es un error
#include <sanitizer/asan_interface.h>
#define GP4_POISON(p, n) __asan_poison_memory_region(p, n)
#define GP4_UNPOISON(p, n) __asan_unpoison_memory_region(p, n)
#else
#define GP4_POISON(p, n) (void)0
#define GP4_UNPOISON(p, n) (void)0
#endif
namespace gp4 {
uint8_t* Arena::alloc(uint32_t n) {
  n = (n + 63) & ~63u;
  if (n_ == kMax) return nullptr;
  // Hueco mas ajustado: deja intactos los grandes.
  uint32_t best = 0xFFFFFFFF, at = 0, end = 0;
  int pos = -1;
  for (int i = 0; i <= n_; ++i) {
    const uint32_t gap = (i < n_ ? b_[i].ofs : size_) - end;
    if (gap >= n && gap < best) best = gap, at = end, pos = i;
    if (i < n_) end = b_[i].ofs + b_[i].n;
  }
  if (pos < 0) return nullptr;
  memmove(b_ + pos + 1, b_ + pos, (size_t)(n_ - pos) * sizeof(Block));
  b_[pos] = {at, n};
  ++n_;
  GP4_UNPOISON(mem_ + at, n);
  return mem_ + at;
}
void Arena::free(const uint8_t* p) {
  for (int i = 0; i < n_; ++i)
    if (mem_ + b_[i].ofs == p) {
      GP4_POISON(p, b_[i].n);
      memmove(b_ + i, b_ + i + 1, (size_t)(n_ - i - 1) * sizeof(Block));
      --n_;
      return;
    }
}
uint32_t Arena::used() const {
  uint32_t n = 0;
  for (int i = 0; i < n_; ++i) n += b_[i].n;
  return n;
}

bool Streamer::begin(FileSystem* fs, const WorldData* w, const Assets* common, const char* path, uint32_t arenaBytes) {
  fs_ = fs, w_ = w, common_ = common;
  strncpy(path_, path, sizeof path_ - 1);
  for (auto& o : of_) o = -1;
  if (w->nchunk > (int)(sizeof of_ / sizeof of_[0])) return false;
  auto* m = (uint8_t*)bigAlloc(arenaBytes + 64);
  void* a = fastAlloc(kSlots * sizeof(std::atomic<uint8_t>));
  if (!m || !a) return false;
  state_ = new (a) std::atomic<uint8_t>[kSlots]();
  arena_.begin((uint8_t*)(((uintptr_t)m + 63) & ~(uintptr_t)63), arenaBytes);
  return true;
}
// Distancia de un punto a un sector.
static float rectDist(int s, V3 p) {
  const float x0 = (s % kSectorsX) * kSectorSize, z0 = (s / kSectorsX) * kSectorSize, dx = fmaxf(fmaxf(x0 - p.x, p.x - x0 - kSectorSize), 0), dz = fmaxf(fmaxf(z0 - p.z, p.z - z0 - kSectorSize), 0);
  return sqrtf(dx * dx + dz * dz);
}
float Streamer::need(int c, float margin) const {
  if (c == kFarChunk) return 0;
  if (c >= kFirstInterior) return c == interior_ ? .1f : -1;
  const bool det = c >= kFirstDetail;
  const int s = det ? c - kFirstDetail : c;
  const float d = fminf(rectDist(s, focus_), rectDist(s, ahead_) + 12), lim = (det ? 42 : 125) + margin;
  if (d > lim) return -1;
  // Primero lo que se pisa; luego lo que esta delante de la camara.
  const float cx = (s % kSectorsX + .5f) * kSectorSize - focus_.x, cz = (s / kSectorsX + .5f) * kSectorSize - focus_.z, l = sqrtf(cx * cx + cz * cz) + 1;
  return .2f + d * (1.25f - .45f * (cx * look_.x + cz * look_.z) / l) + (det ? 25 : 0);
}
bool Streamer::drop(int s) {
  Slot& k = slot_[s];
  uint8_t st = state_[s].load(std::memory_order_acquire);
  if (st == LOADING || (st == QUEUED && !state_[s].compare_exchange_strong(st, BAD, std::memory_order_acq_rel))) return false;
  arena_.free(k.data);
  of_[k.chunk] = -1;
  k.chunk = -1;
  k.data = nullptr;
  k.lut = nullptr;
  k.pack.close();
  state_[s].store(FREE, std::memory_order_release);
  return true;
}
bool Streamer::queue(int c, float prio) {
  int s = -1;
  for (int i = 0; i < kSlots; ++i)
    if (state_[i].load(std::memory_order_acquire) == FREE) {
      s = i;
      break;
    }
  const WChunk& w = w_->chunk[c];
  const uint32_t n = w.size + 64 + w.npal * (uint32_t)(kColors * kLevels * 2);
  uint8_t* m = s >= 0 ? arena_.alloc(n) : nullptr;
  while (!m) {  // desaloja lo menos util que ya no haga falta
    int worst = -1;
    float wd = prio;
    for (int i = 0; i < kSlots; ++i) {
      const uint8_t st = state_[i].load(std::memory_order_acquire);
      if (st == FREE || st == LOADING) continue;
      const float q = need(slot_[i].chunk, 0), d = q < 0 ? 1e6f + rectDist(slot_[i].chunk % kFirstDetail % kSectors, focus_) : q;
      if (d > wd) wd = d, worst = i;
    }
    if (worst < 0) {
      ++stats.denied;
      return false;
    }
    if (!drop(worst)) return false;
    if (s < 0) s = worst;
    m = arena_.alloc(n);
  }
  Slot& k = slot_[s];
  k.chunk = (int16_t)c;
  k.data = m;
  k.lut = w.npal ? (uint16_t*)(m + ((w.size + 63) & ~63u)) : nullptr;
  k.lit = 0;
  k.prio = prio;
  of_[c] = (int16_t)s;
  state_[s].store(QUEUED, std::memory_order_release);
  return true;
}

void Streamer::update(V3 focus, V3 vel, V3 look, const Gfx& g, int budget, bool active) {
  focus_ = focus;
  const float sp = sqrtf(vel.x * vel.x + vel.z * vel.z), k = sp > 1 ? fminf(1.6f, 60 / sp) : 0;
  ahead_ = focus + V3{vel.x * k, 0, vel.z * k};
  look_ = norm({look.x, 0, look.z});
  stats.ready = stats.pending = 0;
  for (int i = 0; i < kSlots; ++i) {
    Slot& q = slot_[i];
    const uint8_t st = state_[i].load(std::memory_order_acquire);
    if (st == FREE) continue;
    if (st == LOADING) {
      ++stats.pending;
      continue;
    }
    if (st == BAD || need(q.chunk, 35) < 0) {
      drop(i);
      continue;
    }
    if (st == QUEUED) {
      q.prio = need(q.chunk, 35);
      ++stats.pending;
    }
    if (st == LOADED) {  // primera iluminacion: antes de poder dibujarse
      const int n = w_->chunk[q.chunk].npal, m = n - q.lit < budget ? n - q.lit : budget;
      if (!q.lit) q.turn = g.envSerial();
      if (m > 0) g.lightPalettes((const Palette*)q.pack.bank().pal + q.lit, m, q.lut + q.lit * kColors * kLevels);
      q.lit += m;
      budget -= m;
      if (q.lit >= n) {
        q.pack.setLut(q.lut);
        q.lit = 0, q.serial = q.turn;
        state_[i].store(READY, std::memory_order_release);
      } else
        ++stats.pending;
    }
    if (st == READY) ++stats.ready;
  }
  // Con el tiempo que sobra, repaso ciclico: sigue los cambios de hora y de clima.
  for (int tries = 0; budget > 0 && tries < kSlots; ++tries) {
    Slot& q = slot_[spin_];
    const int n = q.chunk >= 0 ? w_->chunk[q.chunk].npal : 0;
    if (state_[spin_].load(std::memory_order_acquire) == READY && (q.lit || q.serial != g.envSerial())) {
      if (!q.lit) q.turn = g.envSerial();
      const int m = n - q.lit < budget ? n - q.lit : budget;
      g.lightPalettes((const Palette*)q.pack.bank().pal + q.lit, m, q.lut + q.lit * kColors * kLevels);
      q.lit += m;
      budget -= m;
      if (q.lit < n) break;
      q.lit = 0, q.serial = q.turn;
    }
    spin_ = (spin_ + 1) % kSlots;
  }
  if (active && !failed()) {
    // Como mucho dos peticiones nuevas por frame, la mas urgente primero.
    for (int r = 0; r < 2; ++r) {
      int best = -1;
      float bp = 1e9f;
      auto look1 = [&](int c) {
        if (of_[c] >= 0 || !w_->chunk[c].size) return;
        const float p = need(c, 0);
        if (p >= 0 && p < bp) bp = p, best = c;
      };
      look1(kFarChunk);
      if (interior_ >= 0) look1(interior_);
      const int ci = (int)(focus.x / kSectorSize), cj = (int)(focus.z / kSectorSize);
      for (int j = cj - 3; j <= cj + 3; ++j)
        for (int i = ci - 3; i <= ci + 3; ++i)
          if (i >= 0 && j >= 0 && i < kSectorsX && j < kSectorsZ) look1(j * kSectorsX + i), look1(kFirstDetail + j * kSectorsX + i);
      if (best < 0 || !queue(best, bp)) break;
      ++stats.pending;
    }
  }
  stats.used = arena_.used();
  stats.loads = loads_, stats.bytes = bytes_, stats.crcErrors = crcErrors_;
}

bool Streamer::step() {
  int best = -1;
  float bp = 1e9f;
  for (int i = 0; i < kSlots; ++i)
    if (state_[i].load(std::memory_order_acquire) == QUEUED)
      if (const float p = slot_[i].prio.load(std::memory_order_relaxed); p < bp) bp = p, best = i;
  if (best < 0) return false;
  Slot& k = slot_[best];
  uint8_t expect = QUEUED;
  if (!state_[best].compare_exchange_strong(expect, LOADING, std::memory_order_acq_rel)) return true;
  const WChunk& w = w_->chunk[k.chunk];
  bool ok = false;
  if (file_ < 0) file_ = fs_->open(path_, false);
  if (file_ >= 0) {
    ok = true;
    for (uint32_t o = 0; o < w.size && ok; o += 32768) {
      const uint32_t n = w.size - o < 32768 ? w.size - o : 32768;
      ok = fs_->read(file_, w.ofs + o, k.data + o, n) == (int32_t)n;
    }
    if (!ok) {
      fs_->close(file_);
      file_ = -1;
    }
  }
  if (ok) {
    loads_.store(loads_.load() + 1), bytes_.store(bytes_.load() + w.size);
    if (crc32(k.data, w.size) != w.crc || k.pack.open(k.data, w.size, common_, false)) {
      crcErrors_.store(crcErrors_.load() + 1);
      ok = false;
    }
  }
  if (ok)
    errors_ = 0;
  else
    errors_.store(errors_.load() + 1);
  state_[best].store(ok ? LOADED : BAD, std::memory_order_release);
  return true;
}
void Streamer::relightAll(const Gfx& g) {
  for (int i = 0; i < kSlots; ++i)
    if (Slot& q = slot_[i]; state_[i].load(std::memory_order_acquire) == READY) {
      g.lightPalettes((const Palette*)q.pack.bank().pal, w_->chunk[q.chunk].npal, q.lut);
      q.lit = 0, q.serial = g.envSerial();
    }
}
void Streamer::dump() const {
  static const char* const kName[] = {"libre", "en cola", "leyendo", "leido", "listo", "malo"};
  for (int i = 0; i < kSlots; ++i)
    if (const int st = state_[i].load(); st != FREE) printf("hueco %2d trozo %3d %-8s %p +%u\n", i, slot_[i].chunk, kName[st], (void*)slot_[i].data, (unsigned)w_->chunk[slot_[i].chunk].size);
}
bool Streamer::settled() const {
  if (!far()) return false;
  if (interior_ >= 0) return interior(interior_) != nullptr;
  for (int c = 0; c < kFirstInterior; ++c)
    if (w_->chunk[c].size && !get(c)) {
      const float p = need(c, -60 + (c >= kFirstDetail ? 45 : 0));
      if (p >= 0) return false;
    }
  return true;
}
}  // namespace gp4
