#pragma once
// Caracter: lo comparten la percepcion (npc.cpp) y las decisiones (tactics.cpp)
#include "world.h"
namespace nr {
struct MindInfo { float brave, cover, talk, roam, share, miss, aggro; };   // caracter: 0,5 = normal
constexpr MindInfo kMind[(int)Mind::Count] = {{.55f, .6f, .5f, .5f, .6f, -.02f, .4f}, {.85f, .15f, .5f, .8f, .4f, .05f, .95f}, {.5f, .85f, .3f, .4f, .8f, -.04f, .45f}, {.45f, .5f, 1.f, .6f, .9f, .01f, .35f},
                                                 {.4f, .8f, .15f, .35f, .3f, 0, .5f}, {.7f, .5f, .6f, .4f, 1.f, 0, .5f}, {.8f, .3f, .4f, .75f, .5f, -.01f, .85f}, {.5f, .7f, .1f, .5f, .4f, -.02f, .4f}};
// Radianes de zancada por metro, para que el pie apoyado no resbale
inline float stride(float v) { return v < 2 ? 2.55f : v > 5 ? 1.62f : 2.55f - (v - 2) * .31f; }
}  // namespace nr
