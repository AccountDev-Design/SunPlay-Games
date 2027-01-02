#pragma once
// Materiales de las mallas que construye la consola. herramientas/recursos.cpp crea la paleta de cada uno en este mismo orden y los guarda en
// comun.gp4 (struct Extra).
#include <cstdint>
namespace vi {
enum Mt : uint8_t {
  // Suelo: los 16 primeros coinciden con GroundMatV
  MT_STREET, MT_AVENUE, MT_ASPHALT, MT_CROSSWALK, MT_SIDEWALK, MT_PLAZA, MT_PARK, MT_YARD, MT_CONCRETE, MT_RURAL, MT_CURB, MT_QUAY, MT_PARAPET, MT_PITCH, MT_ONEWAY, MT_STEPS,
  MT_WATER, MT_FIELD, MT_ROCK, MT_SAND, MT_WOODS, MT_RAIL,
  // Fachadas con ventanas: cuatro modulos por cuatro plantas
  MT_CASA0, MT_CASA1, MT_CASA2, MT_CASA3, MT_CASA4, MT_CASA5, MT_CASA6, MT_CASA7,   // tarrajeada y pintada
  MT_LADR0, MT_LADR1,                                                               // ladrillo a medio terminar
  MT_MAYO0, MT_MAYO1, MT_MAYO2,                                                     // mayolica
  MT_FLAT0, MT_FLAT1, MT_FLAT2, MT_FLAT3, MT_FLAT4,
  MT_GLASS0, MT_GLASS1, MT_GLASS2, MT_GLASS3,
  MT_BAND0, MT_BAND1, MT_BAND2,
  MT_INDU0, MT_INDU1, MT_INDU2,
  MT_PREC0, MT_PREC1, MT_PREC2,                                                     // triplay, estera y calamina
  // Lisos
  MT_PINT0, MT_PINT1, MT_PINT2, MT_PINT3, MT_PINT4, MT_PINT5, MT_PINT6, MT_PINT7,    // el muro liso del color de cada MT_CASA
  MT_BRUTO, MT_BRUTO2,                                                              // medianera de ladrillo pandereta con columnas
  MT_WALL0, MT_WALL1, MT_WALL2, MT_WALL3, MT_WALL4, MT_WALL5, MT_WHITE, MT_GREY, MT_DARK, MT_BASE,
  MT_ROOF, MT_TILES, MT_CALAMINA, MT_METAL, MT_WOOD, MT_STEEL, MT_TANQUE, MT_TANQUE2,
  MT_SHOP, MT_SIGN0, MT_SIGN1, MT_SIGN2, MT_SIGN3, MT_DOOR, MT_SHUTTER, MT_PORTON, MT_REJA, MT_AWN0, MT_AWN1, MT_AWN2, MT_AWN3, MT_ROPA,
  // Luz propia de noche
  MT_NEONP, MT_NEONC, MT_NEONA, MT_NEONG, MT_LAMP, MT_REDL,
  MT_CIELO,                                                                         // cielo raso de las estaciones: siempre iluminado
  // Estaciones del sur (fotos de Wikimedia Commons: docs/25): cristal que deja ver, amarillo de Angamos y de las cerchas, cenefa naranja, boveda azul, ceramica ocre, marquesina rojiza
  MT_VIDRIO, MT_AMAR, MT_NARANJA, MT_AZUL, MT_CERAM, MT_ROJIZO,
  MT_SHADOW, MT_COUNT
};
struct MatRef { int16_t tex; uint16_t pal; uint8_t flags, alpha; uint16_t flags2; };
constexpr int kPaints = 16;
struct Extra {
  uint32_t magic;                          // "VIX1"
  MatRef mat[MT_COUNT];
  uint16_t paint[kPaints], paintBase;      // colores de carroceria y el que llevan las mallas
  uint16_t hair[12], top[24], bottom[12], shoe[6], skin[8], face[8];   // ropa y piel
  int16_t eyeTex, mouthTex;                // caras de los personajes cercanos
};
constexpr uint32_t kExtraMagic = 0x32584956;
}  // namespace vi
