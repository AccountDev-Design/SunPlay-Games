#pragma once
// Crea el motor de dibujo con toda su memoria.
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 14000  // la mitad para cada nucleo
#endif
namespace gp4 {
constexpr int kScreenW = 320, kScreenH = 180;
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);                   // usa los recursos cargados
};
}  // namespace gp4
