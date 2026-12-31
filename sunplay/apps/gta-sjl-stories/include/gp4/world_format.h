#pragma once
// Formato de mundo.bin para GTA: San Juan de Lurigancho Stories. Sustituye al de GTA VI TSE: mismos nombres para la jugabilidad, otra forma de guardarlo.
//
//   distrito   15,4 x 20,6 km a escala 1:1, en 33 x 44 sectores de 468 m, y cada uno en 4 x 4 trozos de 117 m. x: este, z: sur
//   indice     siempre en memoria: tabla de sectores, red de rutas del GPS, locales, lugares, textos, zonas, barrios y plano
//   paginas    lo demas viaja con su sector: suelo, alturas, calles, casas, mobiliario, aparcamiento y viaducto. Se leen y se sueltan al andar
//   lejos      de cada sector, 2 KB: relieve cada 39 m, que hay y las masas de casas. Es lo que se ve a mas de 200 m
//
// Con 279.000 edificios y 24.000 tramos de calle no cabe todo a la vez: fuera de las paginas cargadas no hay calles. Los numeros de cruce, tramo,
// objeto y casa llevan dentro el hueco de su pagina y no cambian mientras esta cargada (world_data.h).
// Lo escribe herramientas/geo/mundo.py.
#include <cstdint>
namespace gp4 {
constexpr uint32_t kWorldMagic = 0x314C4A53;  // "SJL1"
constexpr uint32_t kWorldVersion = 1;
constexpr int kBigX = 33, kBigZ = 44, kBig = kBigX * kBigZ;                        // sectores que se leen de la unidad
constexpr float kBigSize = 468.f;
constexpr int kSectorsX = kBigX * 4, kSectorsZ = kBigZ * 4, kSectors = kSectorsX * kSectorsZ;   // trozos
constexpr float kSectorSize = 117.f, kWorldW = kBigX * kBigSize, kWorldD = kBigZ * kBigSize;
static_assert(kSectors < 32767, "el numero de trozo cabe en 16 bits");
constexpr float kMapScale = 24.f;                                                 // plano del distrito: 24 m por punto, 4 bits

// ---- Indice ----
enum WSection { WS_SECTOR, WS_GNODE, WS_GEDGE, WS_POI, WS_PLACE, WS_STR, WS_STREET, WS_HOODNAME, WS_ZONE, WS_HOOD, WS_MAP, WS_RAIL, WS_STATION, WS_COUNT };
struct WSec { uint32_t ofs, n; };
struct WHeader {
  uint32_t magic, version, indexSize, indexCrc, fileSize, maxSector, nsec, maxFar;
  WSec sec[WS_COUNT];
};
struct WChunk { uint32_t ofs, size, crc; };
struct WPage {
  WChunk near;                     // size 0: fuera del distrito, no hay
  uint32_t farOfs, farSize;        // farSize: bytes | masas << 16
  uint16_t farCrc; int16_t baseY;  // cota de referencia del sector, en metros
};
static_assert(sizeof(WPage) == 24, "WPage");
struct WGNode { uint16_t x, z; };  // medios metros
struct WGEdge { uint16_t a, b, len, name; uint8_t flags, speed; };   // len, speed: octavos. flags: 1 sentido unico de a hacia b, 2 avenida, 4 colectora
static_assert(sizeof(WGEdge) == 10, "WGEdge");
struct WPoi {
  uint32_t name, type;             // en WS_STR
  int32_t building, interior;      // building: sector * 4096 + numero dentro de su pagina
  float x, y, z, yaw;              // delante de la puerta, mirando al edificio
};
struct WPlace { uint32_t name; float x, y, z; };
struct WRail { float x, z, y, s; };                                                // eje del viaducto de la Linea 1, cada 24 m
struct WStation { uint32_t name; float x, y, z, s; };

// ---- Pagina de un sector: posiciones desde su esquina y alturas desde su cota ----
enum WPart { WP_CELL, WP_HEIGHT, WP_GV, WP_GPART, WP_GPARTOF, WP_IDX, WP_NODE, WP_ARM, WP_EDGE, WP_PT, WP_PROP, WP_PROPOF, WP_SPOT, WP_SPOTOF, WP_CASA, WP_CASAOF, WP_BIN, WP_BINOF, WP_DECK, WP_COUNT };
#pragma pack(push, 1)
struct PNode { int16_t x, z, y; uint8_t r8, type, narms, pad; uint16_t firstArm; };  // x, z, y: 1/32 m
struct PEdge {
  uint8_t a, cls;
  uint16_t b;                      // sector vecino (0..8, 4 el mismo) << 12 | cruce
  uint8_t oneway, lanes, zone, hw16, sw16, kerb, trimA8, trimB8;
  uint16_t name, firstPt;
  uint8_t npt, speed8, dirt, pad;
};
struct PPt { int16_t x, z, y; };
struct PProp { int16_t x, z, y; uint8_t kind, yaw, scale, variant; };              // 1/64 m
struct PSpot { int16_t x, z, y; uint16_t yaw; };
struct PCasa {
  int16_t x, z, y;                 // 1/64 m: centro de la planta y cota de la planta baja
  uint16_t yaw;                    // 65536 = vuelta: la fachada mira hacia (sen, cos)
  uint8_t w, d, floors, style;     // w, d: cuartos de metro; con el bit 7 de floors, metros
  uint8_t look, sign;              // look: acabado | planta baja << 3; sign: local, numero + 1
  uint16_t seed;
};
#pragma pack(pop)
static_assert(sizeof(PNode) == 12 && sizeof(PEdge) == 20 && sizeof(PPt) == 6 && sizeof(PProp) == 10 && sizeof(PSpot) == 8 && sizeof(PCasa) == 16);
// Pagina lejana: 13 x 13 alturas (1/8 m), 12 x 12 clases de suelo y las masas
struct PMasa { uint16_t x, z; int16_t y; uint16_t yaw; uint8_t w2, d2, h4, look; };   // x, z: 1/64 m; y: 1/8 m; w2, d2: medios metros; h4: cuartos
static_assert(sizeof(PMasa) == 12, "PMasa");
constexpr int kFarH = 13, kFarG = 12, kFarHead = kFarH * kFarH * 2 + kFarG * kFarG;

// ---- Como lo ve la jugabilidad ----
enum WNodeType : uint8_t { WN_PLAIN, WN_SIGNAL, WN_STOP, WN_RING };
struct WNode {
  float x, y, z, r;
  uint8_t type, narms;             // narms: brazos cuya calle esta cargada
  uint16_t firstArm;               // en `arm`: tramo*2 + extremo (0 = el tramo nace aqui)
};
enum WClass : uint8_t { WC_AVENUE, WC_STREET, WC_RURAL, WC_RING, WC_HIGHWAY, WC_RAMP };
struct WEdge {
  uint16_t a, b;
  uint8_t cls, oneway, lanes, zone;  // carriles por sentido
  float hw, sw, trimA, trimB, len, speed, spA, spB;
  uint8_t special, kerb;             // kerb: con vereda levantada
  uint16_t npt;                      // 0: hueco sin tramo
  uint32_t name, firstPt;
};
struct WPt { float x, y, z, s; };
struct WProp { float x, y, z; uint8_t kind, yaw, scale, variant; };   // yaw: 256 = vuelta; scale: 64 = 1
struct WSpot { float x, y, z, yaw; };
constexpr float kPropUnit = 1;

// Parque de vehiculos y padron: gente y coches de "los alrededores". Cada uno tiene su sitio en un cuadro de 8 x 8 sectores que se repite por todo el
// distrito: al alejarse 1,9 km, su lugar lo toma otra persona, con otra semilla (game/npc/folk). Vienen en poblacion.bin
constexpr int kTorus = 8;
constexpr float kTorusSize = kTorus * kBigSize;
struct WCar {
  uint16_t model;      // en coches.bin
  uint8_t paint, zone;
  uint16_t at;         // casilla del cuadro (6 bits) << 10 | sitio dentro de ella
  uint8_t moving, dir; // 0 tiene plaza en la calle, 1 trabaja en la calle, 2 duerme en un garaje
  uint16_t s;
  uint16_t driver;     // vecino: siempre el mismo, y de nadie mas
  uint32_t plate;
};
static_assert(sizeof(WCar) == 16, "WCar");
struct WFolk {
  uint32_t seed;       // aspecto, voz y caracter
  uint16_t home, work; // puntos del cuadro: x en 8 bits, z en 8 (14,6 m). work 0xFFFF: no trabaja en un sitio fijo
  uint16_t fun;        // punto del cuadro donde pasa el tiempo libre
  uint8_t zone, job;
  uint16_t first, last;
};
static_assert(sizeof(WFolk) == 16, "WFolk");
enum class HouseRole : uint8_t { Alone, Parent, Child, Partner, Sibling, Grandparent, Flatmate };
enum class GroupKind : uint8_t { Family, Kin, Friends, Work, Study, Neighbours, Regulars, Count };
struct WSocial {
  uint16_t car, house;
  uint16_t bond;
  uint8_t age, role;
  uint8_t flat, last2;
  uint8_t nbond, habits;
};
static_assert(sizeof(WSocial) == 12, "WSocial");
struct WGroup {
  uint8_t kind, n;
  uint16_t first;
  uint16_t spot;       // punto del cuadro donde se ven
  uint8_t type, days;  // type: 0 al aire libre, 1 en un local, 2 en casa o en el trabajo
  uint8_t hour, len;
  uint16_t elders;
};
static_assert(sizeof(WGroup) == 12, "WGroup");
struct WInteriorData {
  float w, d, h;
  uint32_t nbox, nspot, oBox, oSpot;  // InteriorBox (4 float) e InteriorSpot
};
enum GroundMat : uint8_t {
  GM_ROAD4, GM_ROAD2, GM_RURAL, GM_RINGROAD, GM_CROSSWALK, GM_ASPHALT, GM_SIDEWALK, GM_GRASS, GM_DIRT, GM_ROCK, GM_SAND, GM_PAVING, GM_CONCRETE,
  GM_PARKING, GM_WATER, GM_CURB, GM_WALLROCK, GM_WALLCONC, GM_DECKSIDE, GM_TUNNELWALL, GM_TUNNELLIGHT, GM_FIELD, GM_WOOD, GM_COURT, GM_PATH,
  GM_RAIL, GM_FOREST, GM_COUNT
};
// Las mismas diez zonas que usa la simulacion de GTA VI TSE, con otro significado:
//   DOWNTOWN centro comercial y mercados   FINANCIAL ejes mas llenos (Proceres, Wiesse, Canto Grande)   RESIDENTIAL urbanizaciones
//   SUBURB laderas y asentamientos         INDUSTRIAL Zarate y talleres      MOUNTAIN cerro     WATER ribera del Rimac     PARK parques
enum WZone : uint8_t { WZ_DOWNTOWN, WZ_FINANCIAL, WZ_RESIDENTIAL, WZ_SUBURB, WZ_BEACH, WZ_INDUSTRIAL, WZ_FOREST, WZ_MOUNTAIN, WZ_WATER, WZ_PARK, WZ_COUNT };
}  // namespace gp4
