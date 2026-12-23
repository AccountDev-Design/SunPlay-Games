// Carga un .spx en QEMU con el cargador del sistema, en la direccion que diga el argumento.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "os/games/spx.h"
#include "sunplay/api.h"
extern "C" uint8_t spx_file[];
extern "C" uint32_t spx_file_size;
static void* mem(size_t n, uintptr_t skew) {
  char* p = (char*)malloc(n + 65536 * 4);
  return (void*)((((uintptr_t)p + SPX_PAGE - 1) & ~(uintptr_t)(SPX_PAGE - 1)) + skew * SPX_PAGE);
}
struct Mem : sp::SpxSource {
  bool read(uint32_t o, void* p, uint32_t n) override { return memcpy(p, spx_file + o, n), true; }
};
struct Block { size_t n, pad[3]; };
int main() {
  static SpApi a{};
  static const SpSystem sys = {"prueba", "id", "1", "p", "es", 800, 480, 0, {}};
  a.size = sizeof a, a.major = SP_API_MAJOR, a.minor = SP_API_MINOR, a.sys = &sys;
  a.log = [](int32_t l, const char* t) { printf("[%d] %s\n", (int)l, t); };
  a.alloc = [](uint32_t n, uint32_t, int32_t) -> void* { auto* b = (Block*)calloc(1, n + sizeof(Block)); if (!b) printf("sin memoria: %lu, desde %p\n", (unsigned long)n, __builtin_return_address(0)); return b->n = n, b + 1; };
  a.resize = [](void* p, uint32_t n) -> void* { auto* b = (Block*)realloc((Block*)p - 1, n + sizeof(Block)); return b->n = n, b + 1; };
  a.release = [](void* p) { free((Block*)p - 1); };
  a.sleep_ms = [](uint32_t) {};
  a.task_local = []() -> void** { static void* v; return &v; };
  a.sem_new = [](uint32_t, uint32_t i) -> void* { return new int((int)i); };
  a.sem_give = [](void* s) { ++*(int*)s; };
  a.sem_take = [](void* s, uint32_t) { return *(int*)s > 0; };
  a.task_start = [](void (*f)(void*), void* x, const char*, uint32_t, int32_t, int32_t, bool) -> void* { f(x); return x; };
  SpxHeader h;
  memcpy(&h, spx_file, sizeof h);
  if (const char* e = sp::spxCheck(h, spx_file_size, SPX_RV32IMAFC)) return printf("%s\n", e), 1;
  Mem f;
  for (int skew : {0, 3, 7}) {
    void *s0 = mem(h.seg[0].mem, skew), *s1 = mem(h.seg[1].mem, 2 * skew + 1);
    if (const char* e = sp::spxLoad(f, h, s0, s1)) return printf("%s\n", e), 2;
    asm volatile("fence.i");
    const int r = ((int (*)(const SpApi*))sp::spxEntry(h, s0))(&a);
    printf("cargado en %p y %p: %d\n", s0, s1, r);
    if (r != 7) return 3;
  }
  spx_file[h.seg[0].offset + 100] ^= 1;  // un bit cambiado
  if (!sp::spxLoad(f, h, mem(h.seg[0].mem, 0), mem(h.seg[1].mem, 0))) return printf("no detecta el dano\n"), 4;
  puts("OK");
  return 0;
}
