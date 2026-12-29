#pragma once
// Crea el motor de dibujo con toda su memoria y cambia de tamano entre imagenes, sin volver a reservar nada.
//
// Lo que sale hacia la pantalla mide siempre 800x480, sea cual sea el modo, y la interfaz se dibuja a ese tamano. El mundo se calcula a
// 800x480 o a la mitad exacta; en ese caso cada punto se convierte en cuatro iguales, sin filtro. El tamano es el que se elige en los
// ajustes y nada lo cambia durante la partida: si falta tiempo, se recorta en detalles lejanos.
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 11000  // la mitad para cada nucleo
#endif
namespace gp4 {
struct ScreenMode { int16_t w, h; uint8_t zoom; const char* name; };
constexpr int kScreenModes = 2;
constexpr ScreenMode kScreenMode[kScreenModes] = {{400, 240, 2, "Fluida"}, {800, 480, 1, "Nativa"}};
constexpr int kScreenW = 800, kScreenH = 480;     // la pantalla, y lo que se entrega
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  int mode = 0;
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);               // usa los recursos cargados
  void setMode(int m);                            // entre dos imagenes
  static int modeOf(int res) { return res >= 2 ? 1 : 0; }   // del ajuste guardado: 2 es la nativa; 0 y 1, de versiones anteriores, la fluida
  int w() const { return kScreenW; }
  int h() const { return kScreenH; }
};
}  // namespace gp4
