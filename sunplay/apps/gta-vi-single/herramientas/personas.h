#pragma once
#include "gp4/models.h"
namespace gp4 {
struct PersonSpec {
  bool female = false;
  float build = 1;           // corpulencia
  uint8_t hair = 0;          // 0 corto, 1 media melena, 2 larga, 3 coleta, 4 mono, 5 afro, 6 rapado, 7 rizado
  uint8_t top = 0;           // 0 camiseta, 1 manga larga, 2 tirantes, 3 chaqueta abierta, 4 camisa con cuello, 5 vestido
  uint8_t bottom = 0;        // 0 pantalon, 1 corto, 2 falda
  uint8_t shoe = 0;          // 0 deportiva, 1 sandalia, 2 bota
  uint8_t hat = 0;           // 1 gorra, 2 sombrero, 3 gorro
  uint8_t glasses = 0, bag = 0, beard = 0;
  uint8_t uniform = 0;       // 1 policia, 2 unidad especial
  uint16_t cTop, cBottom, cHair, cSkin, cShoe, cInner = 0xDEFB;
};
Model buildPerson(const PersonSpec& s, int lod);
Model buildFaceQuad(int16_t tex, int cell, bool mouth);    // rasgo suelto: ojos o boca, delante de la cara
}  // namespace gp4
