// Plano de choques de un sitio: que empuja a un coche y a que cota esta el suelo. Para entender por que alguien se atasca.
//   choques RAIZ X Y Z [RADIO]      # empuja   ^ el suelo sube   v el suelo baja   . libre
#include <cstdio>
#include <cstdlib>
#include "game/storage/posix_fs.h"
#include "game/world/streaming.h"
#include "gp4/models.h"
using namespace gp4;
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n + 64); }
void* fastAlloc(size_t n) { return calloc(1, n + 64); }
}  // namespace gp4
int main(int c, char** v) {
  if (c < 5) return puts("choques RAIZ X Y Z [RADIO]"), 2;
  PosixFs fs(v[1]);
  static WorldData w;
  if (const char* e = w.load(fs, "gp4/mundo.bin")) return puts(e), 1;
  const int64_t n = fs.size("gp4/comun.gp4");
  uint8_t* blob = (uint8_t*)bigAlloc((size_t)n);
  const int f = fs.open("gp4/comun.gp4", false);
  for (int64_t o = 0; o < n; o += 1 << 16) fs.read(f, (uint32_t)o, blob + o, (uint32_t)std::min<int64_t>(1 << 16, n - o));
  static Assets A;
  if (const char* e = A.open(blob, (size_t)n)) return puts(e), 1;
  static Gfx g;
  static Streamer s;
  if (!s.begin(&fs, &w, &A)) return puts("carga"), 1;
  const V3 q{(float)atof(v[2]), (float)atof(v[3]), (float)atof(v[4])};
  const int R = c > 5 ? atoi(v[5]) : 16;
  for (int i = 0; i < 400; ++i) { s.update(q, {}, {0, 0, 1}, g, 0); for (int k = 0; k < 40 && s.step(); ++k) {} }
  for (float z = q.z - (float)R; z <= q.z + (float)R; z += 1) {
    for (float x = q.x - (float)R; x <= q.x + (float)R; x += 1) {
      const float y = vi::mundo->ground(x, z, q.y);
      V3 p{x, y, z};
      putchar(vi::mundo->collide(p, .9f, 1.4f) ? '#' : y > q.y + .4f ? '^' : y < q.y - .4f ? 'v' : '.');
    }
    printf("  z %.0f  suelo en el centro %.2f\n", z, vi::mundo->ground(q.x, z, q.y));
  }
  return 0;
}
