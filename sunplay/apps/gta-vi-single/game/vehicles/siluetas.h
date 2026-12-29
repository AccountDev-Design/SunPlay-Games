#pragma once
// Vehiculos de lejos: a partir de unos 45 m se pintan con las figuras de world/figuras, del color y la medida de cada uno. Cuestan
// diez veces menos que la malla mas sencilla y no hay que cargar nada.
#include "game/vehicles/model.h"
#include "game/world/figuras.h"
#include "game/world/view.h"
namespace gp4 {
class Siluetas {
 public:
  bool begin(const Figuras* f, Figurantes* out, const vi::Extra* x);
  bool ready() const { return lut_; }
  void frame() { ++frame_; }                     // al empezar cada imagen
  // `p`: centro del vehiculo a ras de suelo. false: no tiene figura
  bool draw(const Gfx& g, const WorldView& w, ModelKind k, int paint, V3 p, float yaw, float d);
  int subject(ModelKind k) const { return of_[k.model < kModels ? k.model : kModels + (int)k.k]; }
  static constexpr float kFrom = 46;             // desde esta distancia, si el detalle esta al maximo

 private:
  static constexpr int kSub = 24, kPaint = 17, kLife = 45;
  const Figuras* fig_ = nullptr;
  Figurantes* out_ = nullptr;
  const vi::Extra* x_ = nullptr;
  uint8_t* of_ = nullptr;                        // retrato de cada modelo
  uint16_t (*lut_)[64] = nullptr;                // [retrato * kPaint + color], con la luz de ahora
  uint32_t* when_ = nullptr;
  uint32_t frame_ = kLife * 2;
};
}  // namespace gp4
