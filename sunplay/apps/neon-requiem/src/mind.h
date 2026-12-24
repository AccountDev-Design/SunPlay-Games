#pragma once
// Caracter: lo comparten la percepcion (npc.cpp) y las decisiones (tactics.cpp)
#include "gp4/pose.h"
#include "world.h"
namespace nr {
struct MindInfo { float brave, cover, talk, roam, share, miss, aggro; };   // caracter: 0,5 = normal
constexpr MindInfo kMind[(int)Mind::Count] = {{.55f, .6f, .5f, .5f, .6f, -.02f, .4f}, {.85f, .15f, .5f, .8f, .4f, .05f, .95f}, {.5f, .85f, .3f, .4f, .8f, -.04f, .45f}, {.45f, .5f, 1.f, .6f, .9f, .01f, .35f},
                                                 {.4f, .8f, .15f, .35f, .3f, 0, .5f}, {.7f, .5f, .6f, .4f, 1.f, 0, .5f}, {.8f, .3f, .4f, .75f, .5f, -.01f, .85f}, {.5f, .7f, .1f, .5f, .4f, -.02f, .4f}};
// Radianes de zancada por metro, medidos sobre la animacion para que el pie apoyado no resbale (sim/pruebas.cpp, "pies")
inline float runBlend(float v) { return clampf((v - 1.9f) / 3.2f, 0, 1); }
inline float stride(float v) { return v < 1.1f ? 3.36f / maxF2(v, .3f) : 1 / (.327f + .282f * runBlend(v)); }
// Piernas segun hacia donde se mueve de verdad. `rest` es lo que tiene que girar el cuerpo entero (el pecho ya lo compensa)
Joints gait(const Actor& a, bool aimed, const Joints& idle, float& rest);
}  // namespace nr
