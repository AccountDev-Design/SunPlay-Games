// En el PC, la memoria de la consola es la de siempre
#include <cstdlib>
#include "game/platform.h"
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n + 64); }
void* fastAlloc(size_t n) { return calloc(1, n + 64); }
}  // namespace gp4
