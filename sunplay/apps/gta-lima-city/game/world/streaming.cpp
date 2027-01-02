#include "game/world/streaming.h"
#include "src/metro.h"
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
  if (!b.tab && !(b.tab = (Pieza*)bigAlloc(b.n * sizeof(Pieza)))) return false;
  return fs_->read(b.file, 16, b.tab, b.n * (uint32_t)sizeof(Pieza)) == (int32_t)(b.n * sizeof(Pieza));
}
bool Streamer::begin(FileSystem* fs, WorldData* w, const Assets* common) {
  fs_ = fs, w_ = w, common_ = common;
  if (!openCars() || !openBin(rooms_, "gp4/interiores.bin")) return false;
  for (Slot& s : sec_) if (!(s.data = (uint8_t*)bigAlloc(w->hdr->maxSector))) return false;
  if (!(in_.data = (uint8_t*)bigAlloc(rooms_.most))) return false;
  for (EstSlot& s : est_) if (!(s.data = (uint8_t*)bigAlloc(w->hdr->maxObra + 16))) return false;
  uint8_t* far = (uint8_t*)bigAlloc(kFarBytes);
  if (!far) return false;
  farArena_.begin(far, kFarBytes);
  uint8_t* idx = (uint8_t*)bigAlloc(kHojaBytes + 64);
  if (!idx || w->hdr->maxHoja > kHojaBytes / 4) return false;
  hojaArena_.begin((uint8_t*)(((uintptr_t)idx + 63) & ~(uintptr_t)63), kHojaBytes);
  stats.used += w->hdr->maxSector * kSec + rooms_.most + kFarBytes + kHojaBytes;
  const vi::Extra* x = (const vi::Extra*)common->extra();
  if (common->extraSize() < sizeof(vi::Extra) || x->magic != vi::kExtraMagic) return false;
  return obra.begin(x);
}
bool Streamer::sueltaHoja(int k) {
  HojaSlot& s = hoja_[k];
  const int id = s.hoja;
  if (id < 0 || s.state.load(std::memory_order_acquire) == LOADING || !obra.free()) return false;
  // Antes, las paginas de sus sectores: los nombres de sus calles estan en ella
  for (int i = 0; i < kSec; ++i) {
    Slot& q = sec_[i];
    if (q.chunk < 0 || WorldData::hojaDeSector(q.chunk) != id) continue;
    if (q.used == frame_ || q.state.load(std::memory_order_acquire) == LOADING || !obra.forget(q.chunk)) return false;
    if (mundo->slot(i).sector >= 0) w_->unmount(i);
    q.chunk = -1, q.state.store(FREE, std::memory_order_release);
  }
  for (FarPage& f : lejos_) if (f.sector >= 0 && WorldData::hojaDeSector(f.sector) == id && f.state.load(std::memory_order_acquire) == LOADING) return false;
  for (FarPage& f : lejos_) if (f.sector >= 0 && WorldData::hojaDeSector(f.sector) == id && f.state.load(std::memory_order_acquire) == QUEUED) farArena_.free(f.data), f.sector = -1, f.data = nullptr, f.state.store(FREE, std::memory_order_release);
  w_->quitaHoja(k), hojaArena_.free(s.data), s.hoja = -1, s.data = nullptr;
  s.state.store(FREE, std::memory_order_release);
  return true;
}
void Streamer::hojas(V3 p, V3 q) {
  // Lo que se necesita, por orden: lo que pisa el jugador, lo que ensena el mapa, el resto de su alrededor, y el destino
  struct N { int16_t id; float d; } need[96];
  int n = 0;
  auto dist = [](V3 a, int h) { const float x0 = (float)(h % kHojasX) * kHojaSize, z0 = (float)(h / kHojasX) * kHojaSize, dx = a.x - clampf(a.x, x0, x0 + kHojaSize), dz = a.z - clampf(a.z, z0, z0 + kHojaSize); return sqrtf(dx * dx + dz * dz); };
  auto mas = [&](int h, float d) {
    if (!w_->donde[h].size) return;
    for (int i = 0; i < n; ++i) if (need[i].id == h) { need[i].d = std::min(need[i].d, d); return; }
    if (n < 96) need[n++] = {(int16_t)h, d};
  };
  constexpr float R = kHojaCerca;
  w_->hojasDe({true, p.x, p.z, p.x, p.z, R}, [&](int h, float) { const float d = std::min(dist(p, h), dist(q, h) + 200); if (d < R) mas(h, d < 950 ? d : 3000 + d); });
  for (int k = 0; k < WorldData::Q_COUNT; ++k) if (w_->pedido[k].on) w_->hojasDe(w_->pedido[k], [&](int h, float d) { mas(h, (k == WorldData::Q_MAPA ? 1000 : 6000) + std::min(1900.f, d * .25f)); });
  std::sort(need, need + n, [](const N& a, const N& b) { return a.d < b.d; });
  stats.hojasFaltan = 0;
  bool puesta = false;
  for (int i = 0; i < n; ++i) {
    int at = -1, libre = -1;
    for (int k = 0; k < WorldData::kSlots; ++k) { if (hoja_[k].hoja == need[i].id) at = k; if (hoja_[k].hoja < 0 && libre < 0) libre = k; }
    if (at >= 0) {
      HojaSlot& s = hoja_[at];
      s.used = frame_, s.prio = need[i].d;
      const uint8_t st = s.state.load(std::memory_order_acquire);
      if (st == READY) continue;
      ++stats.hojasFaltan;
      if (st == BAD) s.state.store(QUEUED, std::memory_order_release);
      if (st != LOADED || puesta) continue;
      puesta = true;                             // una por imagen
      if (w_->ponHoja(at, s.hoja, s.data, w_->donde[s.hoja].size)) s.state.store(READY, std::memory_order_release), --stats.hojasFaltan;
      else {                                     // no quedan numeros para sus cruces: se suelta la menos urgente y a la proxima imagen se vuelve a probar
        int o = -1;
        for (int k = 0; k < WorldData::kSlots; ++k) if (k != at && hoja_[k].hoja >= 0 && (hoja_[k].used != frame_ || hoja_[k].prio > need[i].d) && (o < 0 || (hoja_[k].used == frame_ ? hoja_[k].prio.load() : 1e9f) > (hoja_[o].used == frame_ ? hoja_[o].prio.load() : 1e9f))) o = k;
        if (o < 0 || !sueltaHoja(o)) ++stats.denied;
      }
      continue;
    }
    ++stats.hojasFaltan;
    const uint32_t size = w_->donde[need[i].id].size;
    uint8_t* m = libre >= 0 ? hojaArena_.alloc(size) : nullptr;
    for (int tries = 0; !m && tries < 12; ++tries) {   // sitio: primero lo que ya nadie pide, lo mas viejo; despues, lo pedido con menos prisa que esto
      int o = -1;
      for (int k = 0; k < WorldData::kSlots; ++k) {
        const HojaSlot& s = hoja_[k];
        if (s.hoja < 0 || s.state.load(std::memory_order_acquire) == LOADING) continue;
        if (s.used == frame_) continue;
        if (o < 0 || s.used < hoja_[o].used) o = k;
      }
      if (o < 0) for (int j = n - 1; j > i && o < 0; --j) for (int k = 0; k < WorldData::kSlots; ++k) if (hoja_[k].hoja == need[j].id && hoja_[k].state.load(std::memory_order_acquire) != LOADING) o = k;
      if (o < 0 || !sueltaHoja(o)) break;
      if (libre < 0) libre = o;
      m = hojaArena_.alloc(size);
    }
    if (!m) { ++stats.denied; break; }           // no cabe: lo que queda es menos urgente
    HojaSlot& s = hoja_[libre];
    s.hoja = need[i].id, s.data = m, s.used = frame_, s.prio = need[i].d;
    s.state.store(QUEUED, std::memory_order_release);
  }
  stats.hojas = 0;
  for (const HojaSlot& s : hoja_) stats.hojas += s.state.load(std::memory_order_acquire) == READY;
  uint32_t pide = 0;
  for (const HojaSlot& s : hoja_) if (s.hoja >= 0 && s.used == frame_) pide += w_->donde[s.hoja].size;
  stats.hojaBytes = hojaArena_.used(), stats.hojaMax = std::max(stats.hojaMax, pide);
}
// Antes que la pagina en la que esta cada estacion: sus mallas y sus choques salen de estas piezas
void Streamer::estaciones(V3 p) {
  int best[kObras];
  float d[kObras];
  int n = 0;
  for (int i = 0; i < w_->nstation; ++i) {
    const float x = w_->station[i].x - p.x, z = w_->station[i].z - p.z, q = x * x + z * z;
    if (q > 1400.f * 1400.f || !w_->obra[i].size) continue;
    int k = n < kObras ? n++ : kObras;
    for (; k > 0 && d[k - 1] > q; --k) if (k < kObras) d[k] = d[k - 1], best[k] = best[k - 1];
    if (k < kObras) d[k] = q, best[k] = i;
  }
  for (EstSlot& s : est_) if (s.est >= 0 && s.state.load(std::memory_order_acquire) == LOADED) vi::ponObra(s.est, (const WPieza*)s.data, (int)(w_->obra[s.est].size / sizeof(WPieza))), s.state.store(READY, std::memory_order_release);
  for (int i = 0; i < n; ++i) {
    bool hay = false;
    for (EstSlot& s : est_) if (s.est == best[i]) { hay = true; if (s.state.load(std::memory_order_acquire) == BAD) s.state.store(QUEUED, std::memory_order_release); }
    if (hay || !obra.free()) continue;
    for (EstSlot& s : est_) {
      bool sirve = false;
      for (int j = 0; j < n; ++j) sirve |= s.est == best[j];
      if (sirve || s.state.load(std::memory_order_acquire) == LOADING) continue;
      if (s.est >= 0) vi::ponObra(s.est, nullptr, 0);
      s.est = (int8_t)best[i], s.state.store(QUEUED, std::memory_order_release);
      break;
    }
  }
}
// Un sector con estacion no se pone hasta que han llegado las piezas de esta: si no, su malla se haria sin ellas y se quedaria asi
bool Streamer::conObra(int sector) const {
  const float x0 = (float)(sector % kBigX) * kBigSize, z0 = (float)(sector / kBigX) * kBigSize;
  for (int i = 0; i < w_->nstation; ++i) {
    const WStation& q = w_->station[i];
    if (w_->obra[i].size && q.x > x0 - 90 && q.x < x0 + kBigSize + 90 && q.z > z0 - 90 && q.z < z0 + kBigSize + 90 && !vi::tieneObra(i)) return false;
  }
  return true;
}
void Streamer::update(V3 p, V3 v, V3 look, const Gfx&, int, bool active) {
  ++frame_, focus_ = p, active_ = active;
  if (!obra.gate->enter()) return;               // la tarea esta eligiendo trabajo: a la proxima imagen
  obra.begin();
  estaciones(p), hojas(p, p + v * 8);
  // Sectores: los que quedan a menos de 300 m, o a menos de 200 de donde se estara en cuatro segundos
  const V3 q = p + v * 4;
  struct N { int32_t id; float d; } need[49];
  auto dist = [](V3 a, int s) { const float x0 = (float)(s % kBigX) * kBigSize, z0 = (float)(s / kBigX) * kBigSize, dx = a.x - clampf(a.x, x0, x0 + kBigSize), dz = a.z - clampf(a.z, z0, z0 + kBigSize); return sqrtf(dx * dx + dz * dz); };
  const int ci = (int)(p.x / kBigSize), cj = (int)(p.z / kBigSize);
  int n = 0;
  for (int j = std::max(0, cj - 1); j <= std::min(kBigZ - 1, cj + 1); ++j)
    for (int i = std::max(0, ci - 1); i <= std::min(kBigX - 1, ci + 1); ++i) {
      const int s = j * kBigX + i;
      const float d = std::min(dist(p, s), dist(q, s) + 60);
      if (const WPage* W = w_->pagina(s); d < 300 && W && W->near.size) need[n++] = {s, d};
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
      if (st == LOADED && obra.free() && conObra(s.chunk)) {  // lo que hace falta de el ya se puede usar
        vi::Page P;
        const WPage* W = w_->pagina(s.chunk);
        if (W && P.attach(s.chunk, W->baseY, s.data, W->near.size)) w_->mount(at, P), s.state.store(READY, std::memory_order_release);
        else s.state.store(FREE, std::memory_order_release), s.chunk = -1, add(errors_, 1);
        break;                                   // una por imagen: ponerla cuesta un milisegundo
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
      if (mundo->slot(best).sector >= 0) w_->unmount(best);
    }
    s.chunk = need[i].id, s.used = frame_, s.prio = need[i].d;
    s.state.store(QUEUED, std::memory_order_release);
  }
  // Paginas lejanas: relieve y masas hasta donde alcanza la vista
  if ((frame_ & 7) == 0 || !lejosN_) {
    const int R = (int)((reach + 60) / kBigSize) + 1;
    int have = 0;
    // Las que ya no se ven se sueltan: pasados dos segundos, o en el acto si quedaron lejos (un viaje, un cambio de protagonista). Esperar los dos segundos dejaba sin sitio
    // a las de la llegada, y por un momento faltaban cerros y barrios enteros en el horizonte
    auto sobra = [&](const FarPage& f) { return f.sector >= 0 && f.state.load(std::memory_order_acquire) != LOADING && (f.used + 60 < frame_ || (f.used + 1 < frame_ && dist(p, f.sector) > reach + 700)); };
    for (int j = std::max(0, cj - R); j <= std::min(kBigZ - 1, cj + R); ++j)
      for (int i = std::max(0, ci - R); i <= std::min(kBigX - 1, ci + R); ++i) {
        const int s = j * kBigX + i;
        const float d = dist(p, s);
        const WPage* W = w_->pagina(s);
        if (d > reach + 60 || !W) continue;
        ++have;
        int at = -1, best = -1;
        uint32_t old = 0xFFFFFFFF;
        for (int k = 0; k < vi::kLejos && at < 0; ++k) {
          const FarPage& f = lejos_[k];
          if (f.sector == s) at = k;
          else if (f.sector < 0) { if (best < 0 || lejos_[best].sector >= 0) best = k; }
          else if (f.used < old && (best < 0 || lejos_[best].sector >= 0) && sobra(f)) old = f.used, best = k;
        }
        if (at >= 0) {
          FarPage& f = lejos_[at];
          f.used = frame_, f.prio = d;
          if (const uint8_t st = f.state.load(std::memory_order_acquire); st == LOADED && obra.free()) {
            const uint32_t size = W->farSize & 0xFFFF, nm = W->farSize >> 16;
            if (const uint32_t m = (uint32_t)kFarHead + nm * sizeof(PMasa); size >= m) mundo->putFar(at, {s, (const int16_t*)f.data, f.data + kFarH * kFarH * 2, (const PMasa*)(f.data + kFarHead), (const PVia*)(f.data + m), (int)nm, (int)((size - m) / sizeof(PVia))}), f.state.store(READY, std::memory_order_release);
          } else if (st == BAD) f.state.store(QUEUED, std::memory_order_release);
          continue;
        }
        if (best < 0) continue;
        FarPage& f = lejos_[best];
        if (f.sector >= 0) {
          if (!obra.free()) continue;
          mundo->dropFar(best), farArena_.free(f.data), f.sector = -1, f.data = nullptr, f.state.store(FREE, std::memory_order_release);
        }
        if (!(f.data = farArena_.alloc(W->farSize & 0xFFFF))) {   // sitio: el mas viejo de los que ya no se ven
          int o = -1;
          for (int k = 0; k < vi::kLejos; ++k) if (sobra(lejos_[k]) && (o < 0 || lejos_[k].used < lejos_[o].used)) o = k;
          if (o >= 0 && obra.free()) mundo->dropFar(o), farArena_.free(lejos_[o].data), lejos_[o].sector = -1, lejos_[o].data = nullptr, lejos_[o].state.store(FREE, std::memory_order_release);
          continue;
        }
        f.sector = s, f.used = frame_, f.prio = d;
        f.state.store(QUEUED, std::memory_order_release);
      }
    lejosN_ = have;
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
  if (active) { obra.want(p, look, 205 * lod); if (frame_ % 6 == 1 || !farAsked_) obra.wantFar(p, look, reach), farAsked_ = true; }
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
  const WPage* W = w_->pagina(s);
  if (s >= 0 && !W) return false;                // ni siquiera se sabe donde esta su pagina
  for (const EstSlot& e : est_) if (const uint8_t st = e.state.load(std::memory_order_acquire); e.est >= 0 && (st == QUEUED || st == LOADING || st == LOADED)) return false;
  for (int k = 0; k < kSec; ++k)
    if (sec_[k].chunk >= 0 && sec_[k].used == frame_ && sec_[k].prio < 200 && sec_[k].state.load(std::memory_order_acquire) != READY) return false;
  return (s < 0 || !W->near.size || mundo->sector(s)) && (!active_ || obra.settled(focus_, 90));
}
bool Streamer::fetch(int& file, const char* path, const WChunk& c, uint8_t* to, bool sum) {
  if (file < 0) file = fs_->open(path, false);
  if (file < 0) return add(errors_, 1), false;
  for (uint32_t o = 0; o < c.size; o += 32768) {
    const uint32_t n = std::min<uint32_t>(32768, c.size - o);
    if (fs_->read(file, c.ofs + o, to + o, n) != (int32_t)n) return fs_->close(file), file = -1, add(errors_, 1), false;
  }
  if (sum && crc32(to, c.size) != c.crc) return add(crcErrors_, 1), add(errors_, 1), false;
  errors_ = 0, add(loads_, 1), add(bytes_, c.size);
  return true;
}
bool Streamer::step() {
  // Primero el suelo que se pisa; despues, la puerta que se acaba de cruzar, las mallas y los coches. Se elige con la puerta
  // cerrada, para que el juego no cambie el hueco a la vez, y se lee o se construye con ella abierta.
  if (!obra.gate->enter()) return false;
  for (EstSlot& q : est_)
    if (q.state.load(std::memory_order_acquire) == QUEUED) {
      q.state.store(LOADING, std::memory_order_release);
      const WObra& o = w_->obra[q.est];
      obra.gate->leave();
      return q.state.store(fetch(file_, "gp4/mundo.bin", {o.ofs, o.size, o.crc}, q.data) ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release), true;
    }
  auto queued = [](const Slot& q) { return q.state.load(std::memory_order_acquire) == QUEUED; };
  Slot *s = nullptr, *what = nullptr;
  CarSlot* car = nullptr;
  FarPage* far = nullptr;
  HojaSlot* hoja = nullptr;
  vi::Obra::Job job;
  for (HojaSlot& q : hoja_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!hoja || q.prio < hoja->prio)) hoja = &q;
  for (Slot& q : sec_) if (queued(q) && (!s || q.prio < s->prio)) s = &q;
  for (FarPage& q : lejos_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!far || q.prio < far->prio)) far = &q;
  if (far && (s && s->prio < 160)) far = nullptr;
  // Del indice, lo que pisa el jugador y lo que tiene el mapa delante, antes que nada; lo demas, cuando el suelo de cerca ya este
  if (hoja && hoja->prio >= 2900 && ((s && s->prio < 160) || queued(in_))) hoja = nullptr;
  if (hoja) s = nullptr, far = nullptr;
  else if (queued(in_) && !(s && s->prio < 60)) what = &in_, far = nullptr;
  else if (s && s->prio < 160) what = s;
  else if (far) {}
  else if (!obra.pick(job)) {
    // Coches: lo que se esta dibujando ahora, y antes lo mas lejano, que son mil bytes y ya se ve como es
    for (CarSlot& q : car_) if (q.state.load(std::memory_order_acquire) == QUEUED && (!car || q.used > car->used || (q.used == car->used && q.chunk % 3 > car->chunk % 3))) car = &q;
    if (!car) what = s;
  }
  const int id = car ? car->chunk : what ? what->chunk : -1;
  if (car) car->state.store(LOADING, std::memory_order_release);
  if (what) what->state.store(LOADING, std::memory_order_release);
  if (far) far->state.store(LOADING, std::memory_order_release);
  if (hoja) hoja->state.store(LOADING, std::memory_order_release);
  // Donde esta lo que se va a leer se mira ahora: con la puerta abierta, su hoja podria irse
  const WPage nada{}, *W = far ? w_->pagina(far->sector) : what && what != &in_ ? w_->pagina(what->chunk) : nullptr;
  const WPage sitio = W ? *W : nada;
  obra.gate->leave();
  if (hoja) return hoja->state.store(fetch(file_, "gp4/mundo.bin", w_->donde[hoja->hoja], hoja->data) ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release), true;
  if (far) {
    const uint32_t size = sitio.farSize & 0xFFFF;
    const WChunk c{sitio.farOfs, size, 0};
    bool ok = fetch(file_, "gp4/mundo.bin", c, far->data, false);
    if (ok && (!size || (crc32(far->data, size) & 0xFFFF) != sitio.farCrc)) ok = false, add(crcErrors_, 1), add(errors_, 1);
    return far->state.store(ok ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release), true;
  }
  if (job.near || job.detail || job.far) return obra.make(job), true;
  if (car) return car->state.store(fetchCar(id, car->data) ? (uint8_t)LOADED : (uint8_t)BAD, std::memory_order_release), true;
  if (!what) return false;
  bool ok = false;
  if (what == &in_) ok = id >= 0 && id < (int)rooms_.n && fetch(rooms_.file, "gp4/interiores.bin", {rooms_.tab[id].ofs, rooms_.tab[id].size, rooms_.tab[id].crc}, in_.data);
  else ok = sitio.near.size && fetch(file_, "gp4/mundo.bin", sitio.near, what->data);
  what->state.store(ok ? (uint8_t)LOADED : what == &in_ ? (uint8_t)QUEUED : (uint8_t)BAD, std::memory_order_release);
  return ok || what != &in_;
}
void Streamer::dump() const {
  for (const Slot& s : sec_) printf("sector %d estado %d prio %.0f\n", s.chunk, (int)s.state.load(), (double)s.prio);
}
}  // namespace gp4
