// Cuantas tablas de luz gasta comun.gp4: enteras (con textura) y de un solo color.   paletas RAIZ
#include "host.h"
int main(int, char** v) {
  PosixFs fs(v[1]);
  const int64_t n = fs.size("gp4/comun.gp4");
  uint8_t* b = (uint8_t*)bigAlloc((size_t)n);
  const int f = fs.open("gp4/comun.gp4", false);
  for (int64_t o = 0; o < n; o += 1 << 16) fs.read(f, (uint32_t)o, b + o, (uint32_t)std::min<int64_t>(1 << 16, n - o));
  static Assets A;
  if (const char* e = A.open(b, (size_t)n)) return puts(e), 1;
  int full = 0;
  for (uint32_t i = 0; i < A.bank().npal; ++i) full += A.bank().pal[i].used != 1;
  printf("%u paletas, %d enteras y %d lisas; hacen falta %d tablas\n", A.bank().npal, full, (int)A.bank().npal - full, full + (((int)A.bank().npal - full) + kColors - 1) / kColors);
}
