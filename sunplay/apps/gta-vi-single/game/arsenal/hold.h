#pragma once
// Como se lleva un arma con las dos manos. No es otro sistema de animacion: Body::update (game/player/people) llama a apply() con la
// postura ya hecha y aqui solo se recolocan los brazos con la cinematica inversa de game/player/rig. Las piernas siguen a lo suyo,
// asi que se puede sacar o guardar un arma andando.
#include "game/player/gestures.h"
namespace gp4 {
constexpr float kSwapTime = .62f, kSwapAt = .28f;  // cambiar de arma: la mano llega a la espalda en kSwapAt
struct Hold {
  uint8_t kind = 0;        // 0 nada; 1 arma larga; 2 compacta; 3 pistola, con las dos manos juntas
  float reach = 0;         // 0..1: la mano derecha busca el arma a la espalda
  float grip = 0;          // 0..1, resultado: cuanto la sujetan las dos manos
  float kick = 0;          // retroceso, se apaga solo
  void apply(Joints& j, Anim a, float t, float dt);
};
// Donde va el arma. `right`, `left`: palmas; `hand`: hueso de la mano derecha, para cuando cuelga del brazo
M4 armInHands(const M4& hand, V3 right, V3 left, float grip);
M4 armOnBack(const M4& chest);
M4 pistolInHand(const M4& hand, V3 right, float grip);
M4 pistolOnHip(const M4& pelvis);          // en su funda, en la cadera derecha
constexpr V3 kPalm{-.226f, .845f, .02f};   // palma derecha en reposo
}  // namespace gp4
