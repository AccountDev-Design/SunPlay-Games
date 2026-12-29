#pragma once
// Crea el motor de dibujo con toda su memoria y cambia de tamano entre imagenes, sin volver a reservar nada.
//
// Lo que sale hacia la pantalla mide siempre 800x480, sea cual sea el modo, y la interfaz se dibuja a ese tamano. El mundo se calcula a una
// de siete resoluciones, todas de 5:3 como la pantalla, y el motor la amplia por igual a lo ancho y a lo alto (Gfx::kScale): llena la
// pantalla, sin bandas y sin deformar nada. La resolucion es la que se elige en Configuracion > Pantalla y nada la cambia durante la
// partida: si falta tiempo, se recorta en detalles lejanos.
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 12000  // entre los dos nucleos
#endif
namespace gp4 {
struct ScreenMode { int16_t w, h; bool pairs; const char* name; };   // pairs: por dentro de las piezas, una lectura de textura por cada 2x2 puntos
constexpr int kScreenModes = Gfx::kScales, kScreenDefault = 2, kScreenFull = kScreenModes - 1;
constexpr ScreenMode kScreenMode[kScreenModes] = {{320, 192, false, "320 x 192"}, {360, 216, false, "360 x 216"}, {400, 240, false, "400 x 240"}, {480, 288, false, "480 x 288"},
                                                  {600, 360, false, "600 x 360"}, {640, 384, false, "640 x 384"}, {800, 480, true, "800 x 480"}};
constexpr int kScreenW = 800, kScreenH = 480;     // la pantalla, y lo que se entrega
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  int mode = kScreenDefault;
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);               // usa los recursos cargados
  void setMode(int m);                            // entre dos imagenes
  // Del ajuste guardado al modo y al reves. Hasta la 1.5.0 solo habia dos: 2 era 800x480; 0 y 1, 400x240. Quien los tuviera guardados sigue igual
  static int modeOf(int res) { return res >= kResBase && res < kResBase + kScreenModes ? res - kResBase : res == 2 ? kScreenFull : kScreenDefault; }
  static uint8_t resOf(int mode) { return (uint8_t)(kResBase + mode); }
  static constexpr int kResBase = 10;
  int w() const { return kScreenW; }
  int h() const { return kScreenH; }
};
}  // namespace gp4
