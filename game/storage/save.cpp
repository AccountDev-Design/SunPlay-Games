#include "game/storage/save.h"
#include <cstdio>
#include <cstring>
#include <type_traits>
#include "gp4/pack.h"
namespace gp4 {
static_assert(std::is_trivially_copyable_v<SaveData>);
static const char kDirS[] = "gp4/partidas";
static void name(char* o, size_t n, int slot, const char* ext) { snprintf(o, n, "%s/ranura%d.%s", kDirS, slot, ext); }

uint32_t SaveFile::sum() const { return crc32((const uint8_t*)&data, size, crc32((const uint8_t*)&version, 12)); }

bool SaveSystem::readOne(FileSystem& fs, const char* p, SaveFile& f, bool& bad) {
  const int h = fs.open(p, false);
  if (h < 0) return false;
  SaveFile t{};
  constexpr uint32_t H = offsetof(SaveFile, data);
  bool ok = fs.read(h, 0, &t, H) == (int32_t)H && t.magic == kSaveMagic && t.size <= sizeof(SaveData) && t.size > 64;
  if (ok && t.version > kSaveVersion) bad = true, ok = false;  // de un juego mas nuevo: no se toca
  if (ok) ok = fs.read(h, H, &t.data, t.size) == (int32_t)t.size && t.sum() == t.crc;
  fs.close(h);
  if (ok) f = t;
  return ok;
}
bool SaveSystem::fetch(FileSystem& fs, int slot, Slot& o) {
  o = Slot{};
  char p[48];
  static const char* const E[3] = {"sav", "bak", "tmp"};
  // La valida de numero mas alto. Si solo sirve la copia, se avisa.
  int from = -1;
  for (int i = 0; i < 3; ++i) {
    name(p, sizeof p, slot, E[i]);
    SaveFile f;
    if (!readOne(fs, p, f, o.badVersion)) continue;
    if (from >= 0 && f.seq <= o.seq) continue;
    from = i;
    o.used = true, o.seq = f.seq, o.data = f.data;
    o.data.place[sizeof o.data.place - 1] = 0;
  }
  o.recovered = from > 0;
  return o.used;
}
bool SaveSystem::store(FileSystem& fs, int slot, const SaveData& d, uint32_t seq) {
  if (!fs.present() || !fs.mkdir("gp4") || !fs.mkdir(kDirS)) return false;
  char sav[48], bak[48], tmp[48];
  name(sav, sizeof sav, slot, "sav"), name(bak, sizeof bak, slot, "bak"), name(tmp, sizeof tmp, slot, "tmp");
  SaveFile f{};
  f.magic = kSaveMagic, f.version = kSaveVersion, f.size = sizeof(SaveData), f.seq = seq;
  f.data = d;
  f.crc = f.sum();
  // Convierte el temporal en la partida buena; la buena anterior pasa a ser la copia.
  auto activate = [&]() {
    SaveFile old;
    bool bad = false;
    const bool good = readOne(fs, sav, old, bad);
    if (!good && bad) {  // partida de una version mas nueva del juego: se aparta, no se borra
      char q[48];
      for (int i = 1; i < 10; ++i) {
        snprintf(q, sizeof q, "%s/ranura%d.v%d", kDirS, slot, i);
        if (fs.size(q) < 0) break;
      }
      if (!fs.rename(sav, q)) return false;
    } else if (good) {
      if (fs.size(bak) >= 0 && !fs.remove(bak)) return false;
      if (!fs.rename(sav, bak)) return false;
    } else if (fs.size(sav) >= 0 && !fs.remove(sav))  // danada: no debe pisar la copia
      return false;
    return fs.rename(tmp, sav);
  };
  if (fs.size(tmp) >= 0) {
    // Resto de un corte. Si es valido y mas nuevo, es la mejor partida que hay: se asciende.
    SaveFile t, s;
    bool bad = false;
    if (readOne(fs, tmp, t, bad) && (!readOne(fs, sav, s, bad) || t.seq > s.seq)) {
      if (!activate()) return false;
    } else
      fs.remove(tmp);
  }
  const int h = fs.open(tmp, true);
  if (h < 0) return false;
  bool ok = fs.write(h, &f, sizeof f);
  ok = fs.close(h) && ok;
  bool bad = false;
  SaveFile r;
  if (!ok || !readOne(fs, tmp, r, bad) || r.crc != f.crc || r.seq != seq) {  // releer antes de confiar
    fs.remove(tmp);
    return false;
  }
  return activate();
}
void SaveSystem::doScan(void* s) {
  auto& S = *(SaveSystem*)s;
  uint32_t top = 0;
  for (int i = 0; i < kSlots; ++i) {
    fetch(*S.fs_, i, S.fresh_[i]);
    if (S.fresh_[i].seq > top) top = S.fresh_[i].seq;
  }
  S.seq_ = top;
  S.done_.store(true, std::memory_order_release);
}
void SaveSystem::doWrite(void* s) {
  auto& S = *(SaveSystem*)s;
  S.ok_ = store(*S.fs_, S.target_, S.pending_, ++S.seq_);
  if (S.ok_) {
    Slot& k = S.fresh_[S.target_];
    k.used = true, k.recovered = k.badVersion = false;
    k.seq = S.seq_, k.data = S.pending_;
  }
  S.done_.store(true, std::memory_order_release);
}
bool SaveSystem::scan() {
  if (busy()) return false;
  op_ = Scan;
  if (q_->post(doScan, this)) return true;
  op_ = None;
  return false;
}
bool SaveSystem::write(int k, const SaveData& d) {
  if (busy()) return false;
  target_ = k, pending_ = d;
  op_ = Write;
  if (q_->post(doWrite, this)) return true;
  op_ = None;
  return false;
}
void SaveSystem::poll() {
  if (op_ == None || !done_.load(std::memory_order_acquire)) return;
  if (op_ == Scan)
    for (int i = 0; i < kSlots; ++i) slot[i] = fresh_[i];
  else if (ok_) slot[target_] = fresh_[target_];
  done_.store(false, std::memory_order_relaxed);
  op_ = None;
}
int SaveSystem::newest() const {
  int b = -1;
  for (int i = 0; i < kSlots; ++i)
    if (slot[i].used && (b < 0 || slot[i].seq > slot[b].seq)) b = i;
  return b;
}
}  // namespace gp4
