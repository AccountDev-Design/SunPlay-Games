#pragma once
// La resolucion del juego: 400 x 240, una sola y para todo. El mundo, los indicadores, los menus, la letra, los subtitulos y el mapa se dibujan en el mismo
// lienzo de 400 x 240; no hay otra capa ni otro lienzo. Al final, el PPA del ESP32-P4 amplia la imagen entera al doble en el mismo paso en que la gira para
// la pantalla de 800 x 480: no gasta procesador ni pide otra memoria.
//
// Hay dos lienzos iguales que se alternan: mientras el chip se lleva uno, se dibuja en el otro.
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 12000  // entre los dos nucleos
#endif
namespace gp4 {
struct ScreenMode {
  int16_t w, h;
  const char* name;
};
constexpr int kScreenModes = 1, kScreenDefault = 0, kScreenFull = 0;
constexpr ScreenMode kScreenMode[kScreenModes] = {{400, 240, "400 x 240"}};
constexpr int kScreenW = 400, kScreenH = 240;     // el lienzo; tambien es el tope: no existe nada mayor
constexpr int kMaxPal = 332;   // tablas de luz enteras; las paletas de un solo color, unas cien, comparten dos
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  static constexpr int mode = 0;
  static constexpr bool nitida = false;           // de GTA VI TSE: aqui siempre amplia el chip
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);               // usa los recursos cargados
  static constexpr uint8_t resOf(int, bool = false) { return 0; }
  int w() const { return kScreenW; }
  int h() const { return kScreenH; }
  int outW() const { return kScreenW; }           // lo que se entrega al sistema, que lo amplia
  int outH() const { return kScreenH; }
  const uint16_t* salida() const { return gfx->pixels(); }
  bool porChip() const { return true; }
  bool ola(bool) { return false; }                // nada que ampliar por programa
  void ampliaSolo() {}
  bool doble() const { return true; }
  bool espera() const { return recien_; }         // antes de dibujar hay que esperar a que la pantalla suelte la anterior
  void siguiente();                               // tras entregar una imagen
  // Con las franjas negras de cine, lo que tapan ni se pinta: 56 filas menos de 240. Entre dos imagenes. Quien dibuja los indicadores pone las franjas si enCine()
  static constexpr int kFranja = 28;              // filas arriba y otras tantas abajo: dos trozos justos de los que reparte Gfx
  void cine(bool si);
  bool enCine() const { return cine_; }
 private:
  bool cine_ = false;
  int turno_ = 0;
  bool recien_ = true;
};
}  // namespace gp4
