#include "os/games/spx.h"
#include <cstring>
#include "os/base/crc.h"
#include "os/base/text.h"
#include "sunplay/api.h"
namespace sp {
const char* spxCheck(const SpxHeader& h, uint32_t size, uint16_t machine) {
  if (h.magic != SPX_MAGIC || h.header != sizeof(SpxHeader)) return L("El ejecutable no es un módulo de SunPlay.", "The executable is not a SunPlay module.");
  if (h.machine != machine) return L("El ejecutable es para otro procesador.", "The executable is for another processor.");
  if (h.api_major != SP_API_MAJOR) return h.api_major > SP_API_MAJOR ? L("El juego necesita una versión más nueva de SunPlay OS.", "The game needs a newer SunPlay OS.") : L("El juego es para una versión antigua de SunPlay OS.", "The game was made for an older SunPlay OS.");
  if (h.api_minor > SP_API_MINOR) return L("El juego necesita una versión más nueva de SunPlay OS.", "The game needs a newer SunPlay OS.");
  if (h.total != size || size < sizeof(SpxHeader)) return L("El ejecutable está incompleto.", "The executable is incomplete.");
  uint32_t at = sizeof(SpxHeader);
  for (const SpxSegment& s : h.seg) {
    if (s.link % SPX_PAGE || s.file > s.mem || s.mem > (16u << 20) || s.offset != at || s.file > size - at) return L("El ejecutable está dañado.", "The executable is damaged.");
    at += (s.file + 15) & ~15u;
    if (at > size) return L("El ejecutable está dañado.", "The executable is damaged.");
  }
  if (h.reloc != at || h.relocs > (size - at) / 4 || at + h.relocs * 4 != size) return L("El ejecutable está dañado.", "The executable is damaged.");
  if (h.entry < h.seg[0].link || h.entry - h.seg[0].link >= h.seg[0].file || h.entry & 1) return L("El ejecutable está dañado.", "The executable is damaged.");
  if (h.stack < 2048 || h.stack > (1u << 20)) return L("El ejecutable está dañado.", "The executable is damaged.");
  return nullptr;
}
const char* spxLoad(SpxSource& f, const SpxHeader& h, void* seg0, void* seg1) {
  uint8_t* const to[2] = {(uint8_t*)seg0, (uint8_t*)seg1};
  if ((uintptr_t)seg0 % SPX_PAGE || (uintptr_t)seg1 % SPX_PAGE) return "Memoria sin alinear.";
  static uint32_t part[256];
  uint32_t crc = 0;
  for (int k = 0; k < 2; ++k) {
    const SpxSegment& s = h.seg[k];
    for (uint32_t o = 0; o < s.file; o += 65536) {
      const uint32_t n = s.file - o < 65536 ? s.file - o : 65536;
      if (!f.read(s.offset + o, to[k] + o, n)) return L("No se puede leer el ejecutable.", "The executable cannot be read.");
    }
    crc = crc32(to[k], s.file, crc);
    if (const uint32_t pad = (0u - s.file) & 15) memset(part, 0, 16), crc = crc32(part, pad, crc);
    memset(to[k] + s.file, 0, s.mem - s.file);
  }
  // Con el desplazamiento multiplo de 4096 solo cambian los 20 bits altos.
  const uint32_t d[3] = {(uint32_t)(uintptr_t)seg0 - h.seg[0].link, (uint32_t)(uintptr_t)seg1 - h.seg[1].link, 0};
  for (uint32_t i = 0; i < h.relocs;) {
    const uint32_t n = h.relocs - i < 256 ? h.relocs - i : 256;
    if (!f.read(h.reloc + i * 4, part, n * 4)) return L("No se puede leer el ejecutable.", "The executable cannot be read.");
    crc = crc32(part, n * 4, crc);
    for (uint32_t j = 0; j < n; ++j) {
      const uint32_t r = part[j], site = r >> 31, kind = r >> 29 & 3, target = r >> 27 & 3, ofs = r & 0x07FFFFFF;
      if (target > 2 || kind > 2 || ofs + 4 > h.seg[site].file) return L("El ejecutable está dañado.", "The executable is damaged.");
      uint32_t w;
      memcpy(&w, to[site] + ofs, 4);
      w += kind == SPX_PCREL_HI20 ? d[target] - d[site] : d[target];
      memcpy(to[site] + ofs, &w, 4);
    }
    i += n;
  }
  return crc == h.crc ? nullptr : L("El ejecutable está dañado: la suma no coincide.", "The executable is damaged: checksum mismatch.");
}
}  // namespace sp
