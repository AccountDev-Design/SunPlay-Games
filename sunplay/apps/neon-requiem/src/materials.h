#pragma once
// Materiales que usan las mallas construidas en la consola. recursos.cpp crea la paleta de cada uno en
// este mismo orden y los guarda al final de comun.gp4 (struct Extra).
#include <cstdint>
namespace nr {
enum Mt : uint8_t {
  // Suelo: los 10 primeros coinciden con GroundMat
  MT_STREET, MT_AVENUE, MT_ASPHALT, MT_CROSSWALK, MT_SIDEWALK, MT_PLAZA, MT_PARK, MT_YARD, MT_CONCRETE, MT_RURAL, MT_CURB, MT_QUAY, MT_PARAPET, MT_WATER, MT_TERRAIN,
  // Fachadas: textura x tono
  MT_FLAT0, MT_FLAT1, MT_FLAT2,          // viviendas
  MT_GLASS0, MT_GLASS1, MT_GLASS2,       // muro cortina
  MT_BAND0, MT_BAND1, MT_BAND2,          // ventana corrida
  MT_OLD0, MT_OLD1, MT_OLD2,             // bloque viejo
  MT_BARS0, MT_BARS1,                    // barras de luz verticales
  MT_PANEL0, MT_PANEL1,                  // chapa industrial con pilotos
  MT_VILLA0, MT_VILLA1,                  // piedra clara y ventanales
  MT_WALL0, MT_WALL1, MT_WALL2, MT_STEEL, MT_ROOF, MT_ROOF2,
  MT_SHOP, MT_SIGN0, MT_SIGN1, MT_HOLO, MT_DOOR, MT_SHUTTER, MT_GRILLE, MT_FLOOR, MT_SHELF, MT_POOL, MT_CRATE,
  // Luz propia
  MT_CYAN, MT_MAGENTA, MT_VIOLET, MT_BLUE, MT_AMBER, MT_RED, MT_WHITE, MT_GREEN,
  // Luz que se suma
  MT_GLOWC, MT_GLOWM, MT_GLOWA, MT_GLOWB, MT_SHADOW,
  MT_COUNT
};
struct MatRef { int16_t tex; uint16_t pal; uint8_t flags, alpha; uint16_t flags2; };
constexpr int kIconW = 48, kIconH = 14;
// Colores con los que se viste a la gente y se pintan los coches: numeros de paleta
struct Extra {
  uint32_t magic;                          // "NRX1"
  MatRef mat[MT_COUNT];
  uint16_t skin[6], face[6], hair[8], top[14], bottom[8], shoe[4], paint[12];  // paletas alternativas; la 0 es la del modelo
  uint16_t sig[3], sigOff, cop[2];         // luces de semaforo y de patrulla, para apagarlas y encenderlas
  uint16_t dead, scorched;                 // restos de vehiculo y chapa quemada
  int16_t fxTex, pad;
  uint16_t fxPal[8];                       // paletas del atlas de efectos: FxPal
  uint8_t icon[32][kIconH][kIconW / 8];    // silueta de cada arma, un bit por punto
};
constexpr uint32_t kExtraMagic = 0x3158524E;
enum FxPal : uint8_t { FP_SMOKE, FP_DARK, FP_FIRE, FP_SPARK, FP_CYAN, FP_PINK, FP_WHITE, FP_AMBER };  // las dos primeras tapan; el resto suma luz
enum Fx : uint8_t { FX_SMOKE, FX_FIRE, FX_SPARK, FX_FLASH, FX_BLAST, FX_GLOW, FX_DUST, FX_RING, FX_COUNT };  // celdas del atlas
}  // namespace nr
