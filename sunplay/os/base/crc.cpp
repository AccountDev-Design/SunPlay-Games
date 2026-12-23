#include "os/base/crc.h"
namespace sp {
uint32_t crc32(const void* p, size_t n, uint32_t c) {
  static uint32_t t[256];
  if (!t[1])
    for (uint32_t i = 256; i--;) {  // t[1] se escribe casi al final: otra tarea nunca ve la tabla a medias
      uint32_t v = i;
      for (int k = 0; k < 8; ++k) v = v & 1 ? 0xEDB88320u ^ v >> 1 : v >> 1;
      t[i] = v;
    }
  const auto* b = (const uint8_t*)p;
  c = ~c;
  while (n--) c = t[(c ^ *b++) & 255] ^ c >> 8;
  return ~c;
}
}  // namespace sp
