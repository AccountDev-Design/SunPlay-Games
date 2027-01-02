#pragma once
// Puertas de los locales: dos hojas de cristal que se abren hacia la calle cuando alguien tira de ellas y se cierran solas.
#include "game/world/view.h"
namespace gp4 {
class Doors {
 public:
  bool begin(const WorldData* w, const Collision* c, const Assets* common);
  void step(float dt, V3 focus);
  void draw(Gfx& g, WorldView& w) const;
  // Alguien la usa ahora mismo: se abre y se queda abierta `hold` segundos.
  void use(int poi, float hold);
  float open(int poi) const;
  // Centro del umbral, en el plano de la fachada. false: ahi no hay pared (un puesto al aire libre) o aun no esta cargada.
  bool sill(int poi, V3* at) const;
  V3 cue;              // la ultima que ha empezado a abrirse, para el sonido
  bool rang = false;

 private:
  struct Leaf { int16_t poi = -1; float open = 0, hold = 0; } leaf_[6];
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  const ObjSet *way_ = nullptr, *door_ = nullptr;
  static constexpr int kPuertas = 256;   // locales: 144 con Lima centro
  mutable uint8_t gap_[kPuertas] = {};  // distancia a la pared en cm / 2; 0: sin medir, 255: no hay
  int16_t near_[8];
  int nnear_ = 0;
};
}  // namespace gp4
