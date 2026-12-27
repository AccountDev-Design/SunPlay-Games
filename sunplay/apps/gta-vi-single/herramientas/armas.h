#pragma once
#include "game/arsenal/catalog.h"
#include "gp4/model.h"
namespace gp4 {
void emitArm(Builder& b, const ArmDef& d, const M4& at, int lod);  // anade las piezas de un arma; at: su sitio
Model colorModel();                                                // muestrario de colores
Model shutterModel();                                              // persiana echada: la armeria, cerrada
}  // namespace gp4
