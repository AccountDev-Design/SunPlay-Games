#include "os/storage/fat.h"
#include <memory>
namespace sp {
static uint32_t le(const uint8_t* p, int n) {
  uint32_t v = 0;
  while (n--) v = v << 8 | p[n];
  return v;
}
static void label(const uint8_t* p, Str<32>& out) {
  int n = 11;
  while (n && (p[n - 1] == ' ' || !p[n - 1])) --n;
  if (!n || (n == 7 && !memcmp(p, "NO NAME", 7))) return;
  char t[12];
  for (int i = 0; i < n; ++i) t[i] = p[i] >= 32 && p[i] < 127 ? (char)p[i] : '_';
  t[n] = 0, out = t;
}
bool fatIdentify(const ReadSector& read, DriveInfo& d, std::string& why) {
  const std::unique_ptr<uint8_t[]> b(new uint8_t[512]);
  uint8_t* s = b.get();
  const char* const dead = L("La unidad no responde al leerla.", "The drive does not respond.");
  if (!read(0, s)) return why = dead, false;
  auto boot = [&] { return s[510] == 0x55 && s[511] == 0xAA && (s[0] == 0xEB || s[0] == 0xE9) && le(s + 11, 2) >= 512 && s[13]; };
  auto other = [&]() -> const char* {
    if (!memcmp(s + 3, "NTFS", 4)) return L("La unidad está en NTFS, que esta consola no puede leer. Prepárala en el PC en FAT32.", "The drive is NTFS, which this console cannot read. Prepare it as FAT32 on a PC.");
    if (!memcmp(s + 3, "EXFAT", 5)) return L("La unidad está en exFAT, que esta consola no puede leer. Prepárala en el PC en FAT32.", "The drive is exFAT, which this console cannot read. Prepare it as FAT32 on a PC.");
    return nullptr;
  };
  uint32_t first = 0;
  if (const char* w = other()) return why = w, false;
  if (!boot()) {
    if (s[510] != 0x55 || s[511] != 0xAA) return why = L("La unidad no tiene un formato conocido. Prepárala en el PC en FAT32.", "The drive has no known format. Prepare it as FAT32 on a PC."), false;
    if (s[450] == 0xEE) return why = L("La unidad usa particiones GPT. Prepárala en el PC en FAT32 con tabla MBR.", "The drive uses GPT partitions. Prepare it as FAT32 with an MBR table on a PC."), false;
    for (int i = 0; i < 4 && !first; ++i)
      if (s[446 + 16 * i + 4]) first = le(s + 446 + 16 * i + 8, 4);
    if (!first) return why = L("La unidad no tiene ninguna partición.", "The drive has no partitions."), false;
    if (!read(first, s)) return why = dead, false;
    if (const char* w = other()) return why = w, false;
    if (!boot()) return why = L("El formato de la unidad no es compatible. Prepárala en el PC en FAT32.", "The drive format is not supported. Prepare it as FAT32 on a PC."), false;
  }
  const uint32_t reserved = le(s + 14, 2), fats = s[16], root = le(s + 17, 2), size16 = le(s + 22, 2), spc = s[13];
  const bool f32 = !size16;
  d.fs = f32 ? "FAT32" : !memcmp(s + 54, "FAT12", 5) ? "FAT12" : "FAT16";
  d.serial = le(s + (f32 ? 67 : 39), 4);
  Str<32> name;
  label(s + (f32 ? 71 : 43), name);
  // La etiqueta que ensena Windows esta en la carpeta raiz; la del sector de arranque puede ser antigua
  const uint32_t fat = f32 ? le(s + 36, 4) : size16, cluster = f32 ? le(s + 44, 4) : 2;
  const uint32_t dir = first + reserved + fats * fat + (f32 ? (cluster - 2) * spc : 0), n = f32 ? spc : (root * 32 + 511) / 512;
  for (uint32_t k = 0; k < n && k < 16 && read(dir + k, s); ++k) {
    bool end = false;
    for (int i = 0; i < 512 && !end; i += 32) {
      end = !s[i];
      if (!end && s[i] != 0xE5 && (s[i + 11] & 0x3F) == 0x08) label(s + i, name), end = true;
    }
    if (end) break;
  }
  if (!name.empty()) d.name = (const char*)name;
  return true;
}
}  // namespace sp
