#pragma once
// Crea el motor de dibujo con toda su memoria y cambia de resolucion entre imagenes, sin volver a reservar nada.
//
// El sistema amplia la imagen a 800x480 con la PPA, que trabaja en dieciseisavos: solo hay tres tamanos que llenan la pantalla
// sin bandas ni deformar los pixeles.
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 15000  // la mitad para cada nucleo
#endif
namespace gp4 {
struct ScreenMode { int16_t w, h; const char* name; };
constexpr int kScreenModes = 3;
constexpr ScreenMode kScreenMode[kScreenModes] = {{320, 192, "320 x 192"}, {400, 240, "400 x 240"}, {474, 284, "480 x 288"}};  // x2,5, x2, x1,6875
constexpr int kScreenW = 474, kScreenH = 284;     // el mayor: de este tamano son los tampones
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  int mode = 1;
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);               // usa los recursos cargados
  void setMode(int m);                            // entre dos imagenes
  int w() const { return kScreenMode[mode].w; }
  int h() const { return kScreenMode[mode].h; }
};
}  // namespace gp4
