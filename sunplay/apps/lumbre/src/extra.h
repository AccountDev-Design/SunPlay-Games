#pragma once
// Datos fijos que el generador deja al final de comun.gp4: materiales del terreno, imagenes sueltas y tintes.
#include "cast.h"
#include "props.h"
namespace lb {
constexpr uint32_t kExtraMagic = 0x3158424C;   // "LBX1"
enum Ground : uint8_t { G_GRASS, G_NEEDLES, G_DIRT, G_ROCK, G_MUD, G_GRAVEL, G_COBBLE, G_FIELD, G_ROAD, G_CONCRETE, G_COUNT };
struct MatRef { int16_t tex; uint16_t pal; uint8_t flags, alpha; uint16_t flags2; };
enum Fx : uint8_t { FX_GLOW, FX_SMOKE, FX_SPARK, FX_BEAM, FX_DROP, FX_MOTH, FX_FLAME, FX_MIST };   // celdas de L_FX
enum FxPal : uint8_t { FP_WARM, FP_WHITE, FP_COLD, FP_RED, FP_DARK, FP_MIST, FP_RAIN, FP_MOTH, FP_COUNT };
struct Extra {
  uint32_t magic;
  MatRef ground[G_COUNT], water;
  int16_t fxTex, treeTex;
  uint16_t fxPal[FP_COUNT], treePal[2], shadowPal;
};
}  // namespace lb
