// Escribe todas las frases de la historia, una por linea: "voz<TAB>texto". Las lee herramientas/voces.py, asi que el guion solo se escribe una vez, en el
// propio juego. Mateo cambia de voz con los anos: se sigue la edad mision a mision.
#include <cstdio>
#include <cstring>
#include "game/gameplay/missions.h"
#include "game/intro/scene.h"
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n); }
void* fastAlloc(size_t n) { return calloc(1, n); }
}  // namespace gp4
using namespace gp4;
int main() {
  int edad = 0;
  static const char* const Yo[3] = {"Mateo niño", "Mateo joven", "Mateo"};
  for (int m = 0; m < kMissions; ++m)
    for (const Step* q = kMission[m].step; q->op != Op::End; ++q) {
      if (q->op == Op::Edad) edad = q->k;
      if (q->op == Op::Say) printf("%d\t%s\n", character(strcmp(q->a, "Mateo") ? q->a : Yo[edad]).voice, q->b);
    }
  for (int f = 0; f < kFavores; ++f)
    for (const Step* q = kFavor[f].step; q->op != Op::End; ++q) if (q->op == Op::Say) printf("%d\t%s\n", character(q->a).voice, q->b);
  for (int s = 0; s < kScenes; ++s)
    for (int t = 0; t < kScene[s].ntake; ++t)
      if (const Take& k = kScene[s].take[t]; k.line) printf("%d\t%s\n", character(kScene[s].actor[k.actor].who).voice, k.line);
  printf("%d\tEstá bien. Me rindo.\n", character("Mateo").voice);   // al entregarse (game/crime/crime.cpp)
}
