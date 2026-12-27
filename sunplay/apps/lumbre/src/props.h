#pragma once
// Objetos del mundo. Lo comparten el generador (PC) y el juego. Origen en el centro de la base; frente hacia +Z.
#include <cstdint>
namespace lb {
//  id           nombre        choque: medio ancho, medio fondo, alto   detalle hasta (m)   sombra de linterna (radio)
#define LB_PROPS(X) \
  X(PINE0, "pino0", .28f, 0, 9, 26, .22f) X(PINE1, "pino1", .24f, 0, 7, 26, .19f) X(PINE2, "pino2", .34f, 0, 12, 28, .28f) X(DEADTREE, "seco", .22f, 0, 6, 26, .18f) X(OAK, "roble", .34f, 0, 7, 30, .28f) \
  X(BUSH, "zarza", 0, 0, 1, 20, 0) X(ROCK0, "roca0", .8f, 0, 1.0f, 40, .6f) X(ROCK1, "roca1", 1.5f, 0, 1.9f, 60, 1.2f) X(LOG, "tronco", 1.7f, .3f, .55f, 30, 0) X(STUMP, "tocon", .38f, 0, .55f, 24, .3f) \
  X(POLE, "poste", .18f, 0, 9, 60, .14f) X(LAMPPOST, "farola", .14f, 0, 4.4f, 50, .09f) X(BENCH, "banco", .85f, .28f, .8f, 26, 0) X(WELL, "pozo", 1.0f, 0, 1.0f, 40, .9f) X(CROSS, "cruz", .55f, 0, 3.2f, 50, .2f) \
  X(FENCE, "valla", 1.5f, .08f, 1.2f, 30, 0) X(WALL3, "tapia", 1.5f, .28f, 1.15f, 50, 0) X(SIGNPOST, "cartel", .1f, 0, 2.2f, 40, .06f) X(BARREL, "barril", .32f, 0, .95f, 26, .3f) X(CRATE, "caja", .42f, .42f, .8f, 26, 0) \
  X(WOODPILE, "lena", 1.1f, .4f, 1.1f, 30, 0) X(VAN, "furgoneta", .95f, 2.1f, 1.9f, 60, 0) X(JEEP, "todoterreno", .9f, 2.0f, 1.8f, 60, 0) X(BOAT, "barca", .75f, 2.0f, .8f, 50, 0) X(HAY, "paca", .7f, 0, 1.3f, 30, .6f) \
  X(TABLE, "mesa", .62f, .42f, .78f, 18, 0) X(RTABLE, "velador", .40f, 0, .78f, 18, 0) X(CHAIR, "silla", .22f, 0, .9f, 14, 0) X(STOOL, "taburete", .18f, 0, .72f, 12, 0) X(COUNTER, "barra", .5f, .32f, 1.08f, 24, 0) \
  X(BOTTLES, "botellero", .5f, .16f, 2.1f, 18, 0) X(STOVE, "estufa", .34f, 0, 1.0f, 20, .25f) X(SINK, "fregadero", .6f, .3f, .92f, 18, 0) X(BED, "cama", .55f, 1.0f, .62f, 20, 0) X(WARDROBE, "armario", .6f, .3f, 2.1f, 24, 0) \
  X(DRESSER, "comoda", .5f, .25f, .95f, 18, 0) X(SOFA, "sofa", .95f, .42f, .85f, 20, 0) X(ARMCHAIR, "sillon", .42f, .42f, .95f, 18, 0) X(BOOKCASE, "libreria", .5f, .17f, 2.0f, 20, 0) X(DESK, "escritorio", .7f, .36f, .78f, 18, 0) \
  X(PICTURE0, "cuadro0", 0, 0, 0, 14, 0) X(PICTURE1, "cuadro1", 0, 0, 0, 14, 0) X(PICTURE2, "calendario", 0, 0, 0, 14, 0) X(PICTURE3, "plano", 0, 0, 0, 14, 0) X(CLOCK, "reloj", .24f, .18f, 2.0f, 18, 0) \
  X(RADIO, "radio", 0, 0, 0, 12, 0) X(PHONE, "telefono", 0, 0, 0, 12, 0) X(TLAMP, "lampara", 0, 0, 0, 14, 0) X(CLAMP, "plafon", 0, 0, 0, 24, 0) X(CANDIL, "candil", 0, 0, 0, 24, 0) X(RUG, "alfombra", 0, 0, 0, 20, 0) \
  X(MIRROR, "espejo", 0, 0, 0, 14, 0) X(TV, "televisor", .32f, .24f, 1.0f, 16, 0) X(COFFEE, "cafetera", 0, 0, 0, 14, 0) X(FIREPLACE, "chimenea", .85f, .35f, 1.3f, 26, 0) X(TUB, "tina", .42f, 0, .6f, 18, 0) \
  X(TURBINE, "turbina", 1.9f, 0, 2.2f, 60, 1.6f) X(GENSET, "generador", .55f, .36f, .8f, 26, 0) X(PANEL, "panel", .8f, .3f, 1.9f, 30, 0) X(VALVE, "valvula", .3f, 0, 1.2f, 24, 0) X(CABINET, "cuadro_luz", .45f, .25f, 1.9f, 30, 0) \
  X(TRAFO, "transformador", .9f, .7f, 1.9f, 40, 0) X(FLOOD, "foco", .3f, 0, 3.6f, 50, .08f) X(LEVER, "palanca", .16f, 0, 1.0f, 20, 0) X(RAIL, "barandilla", 1.0f, .05f, 1.05f, 26, 0) X(PIPE, "tuberia", 0, 0, 0, 40, 0) \
  X(PEW, "reclinatorio", 1.1f, .3f, .95f, 24, 0) X(ALTAR, "altar", 1.1f, .5f, 1.1f, 40, 0) X(BELL, "campana", 0, 0, 0, 40, 0) X(GRAVE, "lapida", .3f, .1f, .95f, 30, .25f) X(CANDLES, "velas", .3f, .15f, 1.0f, 24, 0) \
  X(BATTERY, "pilas", 0, 0, 0, 16, 0) X(FLAREBOX, "bengalas", 0, 0, 0, 16, 0) X(DOC, "documento", 0, 0, 0, 14, 0) X(PAGE, "pagina", 0, 0, 0, 14, 0) X(KEY, "llave", 0, 0, 0, 14, 0) X(PLATE, "placa", 0, 0, 0, 14, 0) X(FUSE, "fusible", 0, 0, 0, 14, 0) X(PHOTO, "foto", 0, 0, 0, 14, 0) X(PACK, "mochila", 0, 0, 0, 14, 0) \
  X(DOOR0, "puerta", 0, 0, 2.05f, 30, 0) X(DOOR1, "porton", 0, 0, 2.05f, 30, 0) X(DOOR2, "puerta_metal", 0, 0, 2.05f, 30, 0) X(REED, "junco", 0, 0, 1, 18, 0) X(CART, "carro", .8f, 1.3f, 1.1f, 40, 0) X(TOWER, "torreta", 1.2f, 0, 14, 200, 0)
enum class Prop : uint8_t {
#define X(a, n, hx, hz, h, d, s) a,
  LB_PROPS(X)
#undef X
  Count
};
struct PropInfo { const char* name; float hx, hz, h, detail, shadow; };   // hz = 0: circulo de radio hx; hx = 0: no choca
constexpr int kProps = (int)Prop::Count;
constexpr PropInfo kProp[kProps] = {
#define X(a, n, hx, hz, h, d, s) {n, hx, hz, h, d, s},
    LB_PROPS(X)
#undef X
};
constexpr float kDoorW = 1.0f, kDoorH = 2.05f;
}  // namespace lb
