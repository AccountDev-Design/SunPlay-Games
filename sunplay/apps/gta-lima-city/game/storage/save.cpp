#include "game/storage/save.h"
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>
#include <type_traits>
#include "gp4/pack.h"
namespace gp4 {
static_assert(std::is_trivially_copyable_v<SaveData>);
static const char kDirS[] = "gp4/partidas";
static void name(char* o, size_t n, int slot, const char* ext) { snprintf(o, n, "%s/ranura%d.%s", kDirS, slot, ext); }
const char* SaveSystem::aviso(Guardado g) {
  switch (g) {
    case Guardado::Bien: return "Partida guardada";
    case Guardado::SinUnidad: return "No se guardó: no encuentro la unidad de las partidas";
    case Guardado::SinSitio: return "No se guardó: no queda sitio. Borra fotos en Galería";
    default: return "No se guardó: la unidad no deja escribir";
  }
}
Guardado SaveSystem::porque(FileSystem& fs) {
  uint64_t t = 0, f = 0;
  if (!fs.present()) return Guardado::SinUnidad;
  if (!fs.space(t, f)) return Guardado::SinUnidad;
  return f < kSitio ? Guardado::SinSitio : Guardado::NoEscribe;
}
uint32_t SaveFile::sum() const { return crc32((const uint8_t*)&data, size, crc32((const uint8_t*)&version, 12)); }

bool SaveSystem::begin(Storage* q, FileSystem* fs) {
  q_ = q, fs_ = fs;
  if (!m_) {
    void* p = bigAlloc(sizeof(Mem));
    if (!p) return false;
    m_ = new (p) Mem;
  }
  return true;
}
bool SaveSystem::readOne(FileSystem& fs, const char* p, SaveFile& f, bool& bad) {
  const int h = fs.open(p, false);
  if (h < 0) return false;
  f.data = SaveData{};
  constexpr uint32_t H = offsetof(SaveFile, data);
  bool ok = fs.read(h, 0, &f, H) == (int32_t)H && f.magic == kSaveMagic && f.size <= sizeof(SaveData) && f.size > 64;
  if (ok && f.version > kSaveVersion) bad = true, ok = false;  // de un juego mas nuevo: no se toca
  if (ok) ok = fs.read(h, H, &f.data, f.size) == (int32_t)f.size && f.sum() == f.crc;
  fs.close(h);
  if (ok && f.size < offsetof(SaveData, origen) + 4) f.data.origen = kOrigenPrimero;
  return ok;
}
bool SaveSystem::fetch(FileSystem& fs, int slot, Slot& o, SaveFile t[2]) {
  o.used = o.recovered = o.badVersion = false, o.seq = 0;
  char p[48];
  static const char* const E[3] = {"sav", "bak", "tmp"};
  // La valida de numero mas alto. Si solo sirve la copia, se avisa.
  int from = -1;
  for (int i = 0; i < 3; ++i) {
    name(p, sizeof p, slot, E[i]);
    if (!readOne(fs, p, t[0], o.badVersion)) continue;
    if (from >= 0 && t[0].seq <= o.seq) continue;
    from = i;
    o.used = true, o.seq = t[0].seq, o.data = t[0].data, o.data.corre();
    o.data.place[sizeof o.data.place - 1] = 0;
  }
  o.recovered = from > 0;
  return o.used;
}
bool SaveSystem::store(FileSystem& fs, int slot, const SaveData& d, uint32_t seq, SaveFile w[2]) {
  if (!fs.present()) return false;
  // Sin sitio no se empieza: ni temporal a medias, ni mover la buena. Lo que haya guardado no se toca
  if (uint64_t t, f; fs.space(t, f) && t && f < kSitio) return false;
  if (!fs.mkdir("gp4") || !fs.mkdir(kDirS)) return false;
  char sav[48], bak[48], tmp[48];
  name(sav, sizeof sav, slot, "sav"), name(bak, sizeof bak, slot, "bak"), name(tmp, sizeof tmp, slot, "tmp");
  SaveFile &f = w[0], &r = w[1];
  // Convierte el temporal en la partida buena; la buena anterior pasa a ser la copia.
  auto activate = [&]() {
    bool bad = false;
    const bool good = readOne(fs, sav, r, bad);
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
    bool bad = false;
    if (readOne(fs, tmp, r, bad)) {
      const uint32_t q = r.seq;
      if (!readOne(fs, sav, r, bad) || q > r.seq) {
        if (!activate()) return false;
      } else
        fs.remove(tmp);
    } else
      fs.remove(tmp);
  }
  f.magic = kSaveMagic, f.version = kSaveVersion, f.size = sizeof(SaveData), f.seq = seq;
  f.data = d;
  f.crc = f.sum();
  const int h = fs.open(tmp, true);
  if (h < 0) return false;
  bool ok = fs.write(h, &f, sizeof f);
  ok = fs.close(h) && ok;
  bool bad = false;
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
    fetch(*S.fs_, i, S.m_->fresh[i], S.m_->work);
    if (S.m_->fresh[i].seq > top) top = S.m_->fresh[i].seq;
  }
  S.seq_ = top;
  S.done_.store(true, std::memory_order_release);
}
void SaveSystem::doWrite(void* s) {
  auto& S = *(SaveSystem*)s;
  const bool bien = store(*S.fs_, S.target_, S.m_->pending, ++S.seq_, S.m_->work);
  S.ok_ = bien ? Guardado::Bien : porque(*S.fs_);
  if (bien) {
    Slot& k = S.m_->fresh[S.target_];
    k.used = true, k.recovered = k.badVersion = false;
    k.seq = S.seq_, k.data = S.m_->pending;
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
bool SaveSystem::write(int k) {
  if (busy()) return false;
  target_ = k;
  op_ = Write;
  if (q_->post(doWrite, this)) return true;
  op_ = None;
  return false;
}
void SaveSystem::poll() {
  if (op_ == None || !done_.load(std::memory_order_acquire)) return;
  if (op_ == Scan)
    for (int i = 0; i < kSlots; ++i) m_->slot[i] = m_->fresh[i];
  else if (lastOk()) m_->slot[target_] = m_->fresh[target_];
  done_.store(false, std::memory_order_relaxed);
  op_ = None;
}
int SaveSystem::newest() const {
  int b = -1;
  if (!m_) return b;
  for (int i = 0; i < kSlots; ++i)
    if (m_->slot[i].used && (b < 0 || m_->slot[i].seq > m_->slot[b].seq)) b = i;
  return b;
}
}  // namespace gp4
