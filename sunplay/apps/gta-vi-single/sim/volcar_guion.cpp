// Escribe todas las frases con voz del juego, una por linea: "voz<TAB>texto". Las lee herramientas/voces.py, asi que el guion solo
// se escribe una vez, en el propio juego.
#include <cstdio>
#include <cstring>
#include "game/gameplay/missions.h"
#include "game/intro/scene.h"
#include "game/npc/speech.h"
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n); }
void* fastAlloc(size_t n) { return calloc(1, n); }
}  // namespace gp4
using namespace gp4;
int main() {
  for (int m = 0; m < kMissions; ++m)
    for (const Step* q = kMission[m].step; q->op != Op::End; ++q)
      if (q->op == Op::Say) printf("%d\t%s\n", character(q->a).voice, q->b);
  for (int s = 0; s < kScenes; ++s)
    for (int t = 0; t < kScene[s].ntake; ++t)
      if (const Take& k = kScene[s].take[t]; k.line) printf("%d\t%s\n", character(kScene[s].actor[k.actor].who).voice, k.line);
  for (int g = 0; g < (int)Say::Count; ++g)
    for (int i = 0; i < kSay[g].n; ++i)
      for (int v = 0; v < 6; ++v)
        if (g < (int)Say::Halt || v == 1) printf("%d\t%s\n", v, kSay[g].line[i]);
}
