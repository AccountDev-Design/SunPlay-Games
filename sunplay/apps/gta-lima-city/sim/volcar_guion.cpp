// Escribe todas las frases de la historia, una por linea: "voz<TAB>texto". Las lee herramientas/voces.py, asi que el guion solo se escribe una vez, en el
// propio juego. Mateo cambia de voz con los anos: se sigue la edad mision a mision.
#include <cstdio>
#include <cstring>
#include "game/gameplay/missions.h"
#include "game/intro/scene.h"
#include "game/storage/posix_fs.h"
#include "game/traffic/tren.h"
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n); }
void* fastAlloc(size_t n) { return calloc(1, n); }
}  // namespace gp4
using namespace gp4;
int main(int c, char** v) {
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
  { static Tren T; char t[112]; const char* E[kEstaciones]; PosixFs fs(c > 1 ? v[1] : "."); static WorldData W;   // la megafonia de la Linea 1 (game/traffic/tren), con los nombres que trae el mapa
    if (c > 1 && !W.load(fs, "gp4/mundo.bin")) { for (int i = 0; i < W.nstation; ++i) { const char* q = W.str(W.station[i].name); E[i] = strncmp(q, "Estación ", 10) ? q : q + 10; } for (int i = 0; Tren::frase(i, E, W.nstation, t, sizeof t); ++i) printf("%d\t%s\n", Tren::kMegafono, t); } }
  printf("%d\tEstá bien. Me rindo.\n", character("Mateo").voice);   // al entregarse (game/crime/crime.cpp)
}
