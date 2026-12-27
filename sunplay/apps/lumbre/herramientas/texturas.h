#pragma once
// Texturas de LUMBRE. Reutilizan los huecos de gp4::Tex con otro contenido; los nombres L_ son los que usa el juego.
#include "gp4/model.h"
namespace lb {
using namespace gp4;
enum LTex : int16_t {
  L_NONE = -1,
  // Suelo
  L_GRASS, L_NEEDLES, L_DIRT, L_ROCK, L_MUD, L_GRAVEL, L_COBBLE, L_FIELD, L_ROAD, L_CONCRETE,
  // Muros y cubiertas
  L_STONE, L_PLASTER, L_LIME, L_SLATE, L_CARBODY /* mismo hueco que T_PAINT: lleva barniz */, L_TILES, L_PLANKS, L_BEAM, L_WALLPAPER, L_TILEWALL, L_BRICKOLD, L_RUST, L_PANEL,
  // Suelos interiores y piezas
  L_FLOORWOOD, L_FLOORTILE, L_CEMENT, L_DOOR, L_DOOR2, L_METALDOOR, L_WINDOW, L_WINDOW2, L_SHUTTER, L_BARS,
  // Vegetacion
  L_BARK, L_PINE, L_LEAVES, L_BUSH, L_TREES,
  // Objetos
  L_CLOTH, L_KNIT, L_FACE, L_HAIR, L_EYE, L_PAPER, L_POSTER, L_BOTTLES, L_BOOKS, L_SIGNS, L_DIALS, L_WATER, L_SHADE, L_FX, L_QUILT,
  L_COUNT
};
static_assert((int)L_CARBODY == (int)T_PAINT, "la chapa debe usar el hueco con barniz");
static_assert(L_COUNT <= (int)T_COUNT, "no caben mas texturas base");
void buildLumbreTextures(Texture t[T_COUNT]);
}  // namespace lb
