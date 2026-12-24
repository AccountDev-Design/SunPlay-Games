#pragma once
#include "arsenal.h"
#include "gp4/models.h"
#include "props.h"
namespace nr {
gp4::Model carModel(Car k, int lod);
gp4::Model wheelModel(int kind, int lod);        // eje en X, cara exterior hacia +X. kind 0 coche, 1 pesado, 2 moto
gp4::Model gunModel(Gun g, int lod);             // empunadura en el origen, canon hacia +Z, arriba +Y
gp4::Model personModel(int variant, int lod);    // ocho combatientes: infiltrado, asaltante, pesado, explorador, mercenario, guardia y dos de asalto
gp4::Model farPersonModel();                       // a mas de 28 m
gp4::Model propModel(PropKind k, int lod, int variant);
gp4::Model itemModel(int kind);                  // 0 caja de equipo, 1 bolsa, 2 botiquin, 3 terminal, 4 baliza, 5 dron
constexpr int kPeople = 8, kItems = 6;
constexpr uint16_t kPaint = 0xC986, kSkin = 0xE5B2, kHair = 0x20E4, kTop = 0x3A8C, kBottom = 0x2967, kShoe = 0x2946;  // colores que el juego cambia al dibujar
}  // namespace nr
