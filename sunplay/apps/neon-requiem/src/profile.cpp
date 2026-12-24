#include "profile.h"
#include <cstdio>
#include "missions.h"
namespace nr {
// ---- Archivo con cabecera y suma ---------------------------------------------------------------
struct FileHead { uint32_t magic, serial, size, crc; };
static constexpr uint32_t kFileMagic = 0x5653524E;  // "NRSV"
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

// ---- Operadores ------------------------------------------------------------------------------------
const OperatorInfo kOperator[kOperators] = {{"KAI", "Mensajero sin mensajes. Conoce cada callejón del Distrito Rojo.", {0, 0, 0, 0, 0, 0}, 0},      {"VERA", "Ex seguridad de Praxis. Se fue con las llaves.", {5, 1, 2, 3, 1, 1}, 900},
                                                  {"ROOK", "Boxeador retirado. El gimnasio sigue abierto.", {2, 4, 1, 9, 3, 0}, 900},               {"NYX", "Canta de noche y desaparece de día.", {1, 0, 5, 12, 6, 2}, 1200},
                                                  {"DOC", "Médico de guerra. Cobra en favores.", {4, 2, 3, 4, 2, 1}, 1200},                         {"SABLE", "Nadie sabe para quién trabaja. Ella tampoco.", {3, 5, 4, 1, 1, 3}, 1600},
                                                  {"ORO", "Apostó su nombre y lo recuperó.", {0, 3, 6, 8, 5, 3}, 1600},                             {"VOLT", "Repara drones. Y a veces los hace volar.", {3, 1, 7, 5, 5, 2}, 2000},
                                                  {"BASTIÓN", "Blindaje completo, corazón blando.", {6, 0, 0, 7, 1, 0}, 2600},                      {"ESPECTRO", "Fue parte del Protocolo Réquiem. Quiere cerrarlo.", {7, 5, 3, 2, 1, 1}, 3500}};

// ---- Perfil ----------------------------------------------------------------------------------------------
void Profile::defaults() {
  *this = Profile{};
  auto own = [&](Gun g) { guns |= 1u << (int)g; };
  own(Gun::Glock17), own(Gun::Usp), own(Gun::Mp40), own(Gun::Ak47), own(Gun::Pump), own(Gun::Knife);
  preset[0] = {{(uint8_t)Gun::Ak47, (uint8_t)Gun::Glock17}, (uint8_t)Gun::Knife, {1, 0, 0, 0}, 2, 1, 0};
  preset[1] = {{(uint8_t)Gun::Mp40, (uint8_t)Gun::Usp}, (uint8_t)Gun::Knife, {1, 0, 0, 0}, 2, 1, 0};
  preset[2] = {{(uint8_t)Gun::Pump, (uint8_t)Gun::Glock17}, (uint8_t)Gun::Knife, {1, 0, 0, 0}, 3, 0, 0};
}
bool Profile::valid() const {
  if (version != 1 || current > 2 || op >= kOperators || !(operators & 1) || credits > 9999999) return false;
  for (uint8_t t : tier) if (t > 5) return false;
  for (const Preset& p : preset) { if (p.gun[0] >= kGuns || p.gun[1] >= kGuns || p.melee >= kGuns || p.meds > 5 || p.stims > 3) return false; for (uint8_t t : p.tier) if (t > 5) return false; }
  return true;
}
Loadout Profile::kit(int n) const {
  const Preset& p = preset[n % 3];
  Loadout l{};
  l.cur = 2, l.melee = owns((Gun)p.melee) ? p.melee : 0;
  for (int i = 1; i >= 0; --i)
    if (p.gun[i] && owns((Gun)p.gun[i])) {
      const GunInfo& g = kGun[p.gun[i]];
      const AmmoInfo& a = kAmmo[(int)g.ammo];
      l.gun[i] = p.gun[i], l.mag[i] = (uint8_t)g.mag, l.wear[i] = 100, l.cur = (uint8_t)i;
      l.ammo[(int)g.ammo] = (uint16_t)minF2(a.most, (float)(l.ammo[(int)g.ammo] + a.box * (i ? 2 : 4)));
    }
  for (int i = 0; i < SLOT_COUNT; ++i) { l.tier[i] = p.tier[i] <= tier[i] ? p.tier[i] : tier[i]; l.plate[i] = (uint8_t)(kPlate[l.tier[i]] / (i ? 2 : 1)); }
  l.meds = p.meds, l.stims = p.stims;
  return l;
}
bool Profile::load() {
  Profile t;
  if (safeLoad("perfil", &t, sizeof t) == (int32_t)sizeof t && t.valid()) return *this = t, true;
  return defaults(), false;
}
bool Profile::save() const { return safeSave("perfil", this, sizeof *this); }
bool Settings::load() {
  Settings t;
  if (safeLoad("ajustes", &t, sizeof t) == (int32_t)sizeof t && t.version == 2 && t.binds.valid() && t.music <= 10 && t.sfx <= 10 && t.npcs >= 50 && t.npcs <= kMaxNpc) return *this = t, true;
  return defaults(), false;
}
bool Settings::save() const { return safeSave("ajustes", this, sizeof *this); }
}  // namespace nr
