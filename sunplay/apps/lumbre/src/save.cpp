#include "save.h"
#include <cstdio>
namespace lb {
// ---- Archivo con cabecera y suma ---------------------------------------------------------------
struct FileHead { uint32_t magic, serial, size, crc; };
static constexpr uint32_t kFileMagic = 0x5653424C;  // "LBSV"
static uint32_t lastSerial = 0;
static bool headOf(const char* path, FileHead& h) { return host->size(true, path) > (int64_t)sizeof h && host->read(true, path, 0, &h, sizeof h) && h.magic == kFileMagic && host->size(true, path) == (int64_t)(sizeof h + h.size); }
static bool names(const char* n, char (&a)[3][40]) { snprintf(a[0], 40, "%s.sav", n), snprintf(a[1], 40, "%s.new", n), snprintf(a[2], 40, "%s.bak", n); return true; }
bool safeSave(const char* name, const void* p, uint32_t n) {
  char f[3][40];
  names(name, f);
  FileHead h{kFileMagic, 0, n, crc32(p, n)}, o;
  for (auto& q : f) if (headOf(q, o) && o.serial > lastSerial) lastSerial = o.serial;
  h.serial = ++lastSerial;
  static uint8_t* mem = nullptr;
  static uint32_t room = 0;
  if (room < n + sizeof h) { room = n + (uint32_t)sizeof h + 1024; mem = (uint8_t*)host->big(room); if (!mem) return room = 0, false; }
  memcpy(mem, &h, sizeof h), memcpy(mem + sizeof h, p, n);
  // Si quedo un .new valido y mas nuevo que el actual (corte anterior), se asciende antes de pisarlo
  FileHead a, c;
  if (headOf(f[1], a) && (!headOf(f[0], c) || a.serial > c.serial)) { if (headOf(f[0], c)) host->remove(f[2]), host->rename(f[0], f[2]); else host->remove(f[0]); host->rename(f[1], f[0]); }
  if (host->size(true, f[1]) >= 0) host->remove(f[1]);
  if (!host->write(f[1], mem, n + (uint32_t)sizeof h)) return false;
  // Se vuelve a leer antes de dar por buena la copia
  uint32_t crc = 0;
  uint8_t t[512];
  for (uint32_t i = 0; i < n; i += sizeof t) { const uint32_t k = n - i < sizeof t ? n - i : (uint32_t)sizeof t; if (!host->read(true, f[1], (uint32_t)sizeof h + i, t, k)) return false; crc = crc32(t, k, crc); }
  if (crc != h.crc) return false;
  if (host->size(true, f[2]) >= 0) host->remove(f[2]);
  if (host->size(true, f[0]) >= 0 && !host->rename(f[0], f[2])) return false;
  return host->rename(f[1], f[0]);
}
int32_t safeLoad(const char* name, void* p, uint32_t room) {
  char f[3][40];
  names(name, f);
  bool tried[3] = {};
  for (int n = 0; n < 3; ++n) {  // de la mas nueva a la mas vieja, hasta dar con una sana
    int best = -1;
    FileHead h, b{};
    for (int i = 0; i < 3; ++i) if (!tried[i] && headOf(f[i], h) && (best < 0 || h.serial > b.serial)) best = i, b = h;
    if (best < 0) return -1;
    tried[best] = true;
    if (b.size > room) continue;
    if (host->read(true, f[best], sizeof b, p, b.size) && crc32(p, b.size) == b.crc) { if (b.serial > lastSerial) lastSerial = b.serial; return (int32_t)b.size; }
  }
  return -1;
}
bool safeExists(const char* name) { char f[3][40]; FileHead h; names(name, f); for (auto& q : f) if (headOf(q, h)) return true; return false; }
void safeErase(const char* name) { char f[3][40]; names(name, f); for (auto& q : f) if (host->size(true, q) >= 0) host->remove(q); }

bool Settings::load() {
  Settings t;
  if (safeLoad("ajustes", &t, sizeof t) == (int32_t)sizeof t && t.version == 1 && t.binds.valid() && t.music <= 10 && t.sfx <= 10 && t.voice <= 10 && t.level < 3 && t.detail < 4) return *this = t, true;
  return defaults(), false;
}
bool Settings::save() const { return safeSave("ajustes", this, sizeof *this); }
bool loadProgress(Progress& p, int slot) {
  Progress t;
  char n[16];
  snprintf(n, sizeof n, "partida%d", slot);
  if (safeLoad(n, &t, sizeof t) != (int32_t)sizeof t || t.version != 1 || t.episode >= kEpisodes || t.unlocked < 1 || t.unlocked > kEpisodes || t.spares < 0 || t.spares > 99 || !(t.battery >= 0 && t.battery <= 100)) return false;
  t.where[sizeof t.where - 1] = 0;
  return p = t, true;
}
bool saveProgress(const Progress& p, int slot) { char n[16]; snprintf(n, sizeof n, "partida%d", slot); return safeSave(n, &p, sizeof p); }
}  // namespace lb
