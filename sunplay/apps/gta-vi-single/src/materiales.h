#pragma once
// Materiales de las mallas que construye la consola. recursos.cpp crea la paleta de cada uno en este mismo orden y los
// guarda en comun.gp4 (struct Extra).
#include <cstdint>
namespace vi {
enum Mt : uint8_t {
  // Suelo: los 14 primeros coinciden con GroundMatV
  MT_STREET, MT_AVENUE, MT_ASPHALT, MT_CROSSWALK, MT_SIDEWALK, MT_PLAZA, MT_PARK, MT_YARD, MT_CONCRETE, MT_RURAL, MT_CURB, MT_QUAY, MT_PARAPET, MT_RUNWAY,
  MT_WATER, MT_FIELD, MT_WOODS, MT_ROCK, MT_SAND, MT_MARSH, MT_HIGHWAY, MT_RAMP,
  // Fachadas con ventanas: textura x tono
  MT_DECO0, MT_DECO1, MT_DECO2, MT_DECO3, MT_DECO4, MT_DECO5,
  MT_FLAT0, MT_FLAT1, MT_FLAT2, MT_FLAT3, MT_FLAT4,
  MT_BALC0, MT_BALC1, MT_BALC2, MT_BALC3,
  MT_HOUSE0, MT_HOUSE1, MT_HOUSE2, MT_HOUSE3, MT_HOUSE4, MT_HOUSE5,
  MT_GLASS0, MT_GLASS1, MT_GLASS2, MT_GLASS3,
  MT_BAND0, MT_BAND1, MT_BAND2,
  MT_FINS0, MT_FINS1, MT_FINS2,
  MT_BRICK0, MT_BRICK1,
  MT_INDU0, MT_INDU1, MT_INDU2,
  MT_PARKING,
  // Lisos
  MT_WALL0, MT_WALL1, MT_WALL2, MT_WALL3, MT_WALL4, MT_WALL5, MT_WHITE, MT_GREY, MT_DARK, MT_BASE,
  MT_ROOF, MT_TILES, MT_TILES2, MT_SHINGLE, MT_METAL, MT_WOOD, MT_STEEL,
  MT_SHOP, MT_SIGN0, MT_SIGN1, MT_SIGN2, MT_SIGN3, MT_DOOR, MT_SHUTTER, MT_FENCE, MT_AWN0, MT_AWN1, MT_AWN2, MT_AWN3, MT_POOL, MT_POSTER,
  // Luz propia de noche
  MT_NEONP, MT_NEONC, MT_NEONA, MT_NEONG, MT_LAMP, MT_REDL,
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
constexpr uint32_t kExtraMagic = 0x31584956;
}  // namespace vi
