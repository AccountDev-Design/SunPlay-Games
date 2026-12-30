#pragma once
// La resolucion del juego: una sola, para todo. Crea el motor de dibujo con toda su memoria y cambia de tamano entre imagenes sin volver a pedir nada.
//
//   Settings::res  ->  Renderer::set()  ->  W x H  ->  el mundo (Gfx) y la interfaz (Hud, Art) dibujan en la MISMA imagen de W x H
//                                                  ->  salida(): esa imagen, ampliada a los 800 x 480 de la pantalla
//
// No hay otra medida: quien dibuja algo pregunta w() y h(), y lo que se guarda en los ajustes es solo Settings::res. Las siete resoluciones son de 5:3,
// como la pantalla: la llenan sin bandas y sin deformar nada. La elige quien juega y nada la cambia sola; si falta tiempo, baja el detalle lejano.
//
// Ampliar es lo ultimo, con la interfaz ya puesta. De dos maneras (Settings::res lleva cual):
//   por el chip   el PPA del P4 amplia en el mismo paso en que gira la imagen: no gasta procesador y lee y escribe menos memoria. Suaviza un poco. Trabaja
//                 en pasos de 1/16, asi que solo vale para 320, 400, 640 y 800 de ancho; con las otras tres dejaria bandas y se usa la otra manera
//   nitida        la hace el programa, punto a punto, entre los dos nucleos (Gfx::amplia)
#include "game/platform.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
#ifndef GP4_MAX_TRIS
#define GP4_MAX_TRIS 12000  // entre los dos nucleos
#endif
namespace gp4 {
struct ScreenMode {
  int16_t w, h;
  bool pairs;                                     // por dentro de las piezas, una lectura de textura por cada 2x2 puntos
  bool chip;                                      // el PPA la amplia exacta
  const char* name;
};
constexpr int kScreenModes = Gfx::kScales, kScreenDefault = 2, kScreenFull = kScreenModes - 1;
constexpr ScreenMode kScreenMode[kScreenModes] = {{320, 192, false, true, "320 x 192"}, {360, 216, false, false, "360 x 216"}, {400, 240, false, true, "400 x 240"}, {480, 288, false, false, "480 x 288"},
                                                  {600, 360, false, false, "600 x 360"}, {640, 384, false, true, "640 x 384"}, {800, 480, true, true, "800 x 480"}};
constexpr int kScreenW = 800, kScreenH = 480;     // la pantalla
struct Renderer {
  Gfx* gfx = nullptr;
  GfxBuffers buf;
  int mode = kScreenDefault;
  bool nitida = false;                            // lo pedido; lo que se hace de verdad, porChip()
  bool create(uint32_t maxPal, int maxTris = GP4_MAX_TRIS);  // reserva toda la memoria; una sola vez
  bool attach(const TexBank& bank);               // usa los recursos cargados
  void set(int res);                              // entre dos imagenes: un valor de Settings::res
  void setMode(int m) { set(resOf(m, nitida)); }
  // Del ajuste guardado al modo y al reves. Hasta la 1.5.0 solo habia dos: 2 era 800x480; 0 y 1, 400x240. Quien los tuviera guardados sigue igual
  static constexpr int kResBase = 10, kResNitida = 20;
  static int modeOf(int res) { return res >= kResBase && res < kResBase + kScreenModes ? res - kResBase : res >= kResNitida && res < kResNitida + kScreenModes ? res - kResNitida : res == 2 ? kScreenFull : kScreenDefault; }
  static bool nitidaOf(int res) { return res >= kResNitida && res < kResNitida + kScreenModes; }
  static uint8_t resOf(int mode, bool nitida = false) { return (uint8_t)((nitida ? kResNitida : kResBase) + mode); }
  bool porChip() const { return kScreenMode[mode].chip && (!nitida || mode == kScreenFull); }
  int w() const { return kScreenMode[mode].w; }   // la resolucion de todo lo que se dibuja
  int h() const { return kScreenMode[mode].h; }
  // Lo que se entrega a la pantalla una vez dibujada la imagen. Si no es por el chip, antes hay que ampliar: for (bool q = ola(true); q; q = ola(false)) ...
  int outW() const { return porChip() ? w() : kScreenW; }
  int outH() const { return porChip() ? h() : kScreenH; }
  const uint16_t* salida() const { return porChip() ? gfx->pixels() : buf.color; }
  bool ola(bool primera) { return !porChip() && gfx->ola(primera ? buf.color : nullptr); }
  void ampliaSolo() { for (bool q = ola(true); q; q = ola(false)) gfx->amplia(0), gfx->amplia(1); }   // un solo nucleo: pruebas
  // Cuando caben dos imagenes en el bloque se alternan: mientras el chip se lleva una, se dibuja la otra sin esperar
  bool doble() const { return porChip() && w() * h() * 2 <= kScreenW * kScreenH; }
  bool espera() const { return !doble() || recien_; }   // antes de dibujar hay que esperar a que la pantalla suelte la anterior
  void siguiente();                               // tras entregar una imagen
 private:
  void lienzo();                                  // donde se dibuja la proxima
  int turno_ = 0;
  bool recien_ = true;                            // aun puede haber en camino una imagen de otra medida
};
}  // namespace gp4
