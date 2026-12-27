#pragma once
// Formato de mundo.bin para GTA VI The Single Edition. Sustituye al de GTA Retro P4 (mismo nombre de archivo, misma
// interfaz para la jugabilidad): 3744 x 3744 m en 8 x 8 sectores independientes, cada uno con 4 x 4 trozos de 117 m.
//
//   [cabecera][indice, siempre en memoria][sector 0][sector 1]...   todo alineado a 4 KB
//
// El indice lleva calles, edificios, objetos, locales, mapa y terreno lejano. Cada sector, su suelo, sus alturas y sus
// superficies. Lo que la jugabilidad llama "sector" (propOf, parkedOf, sectorAt) son los trozos de 117 m.
#include <cstdint>
namespace gp4 {
constexpr uint32_t kWorldMagic = 0x31574956;  // "VIW1"
constexpr uint32_t kWorldVersion = 1;
constexpr int kSectorsX = 32, kSectorsZ = 32, kSectors = kSectorsX * kSectorsZ;     // trozos
constexpr float kSectorSize = 117.f, kWorldW = 3744.f, kWorldD = 3744.f;
constexpr int kBigX = 8, kBig = kBigX * kBigX;                                     // sectores que se leen de la unidad
constexpr float kBigSize = 468.f;
constexpr int kMapW = 936, kMapH = 936;                                           // mapa: 4 m por punto, 4 bits
constexpr float kMapScale = 4.f;
constexpr int kZoneW = 208;                                                       // zonas: casillas de 18 m
constexpr float kZoneCell = 18.f, kPropUnit = 1 / 16.f;

enum WSection {
  WS_SECTOR, WS_NODE, WS_ARM, WS_EDGE, WS_PT, WS_DECK, WS_BLD, WS_BLD_OF, WS_PROP, WS_PROP_OF, WS_SPOT, WS_SPOT_OF, WS_POI, WS_PLACE, WS_STR, WS_ZONE,
  WS_MAP, WS_MAPPAL, WS_FARH, WS_FARM, WS_FLEET, WS_FOLK, WS_COUNT
};
struct WSec { uint32_t ofs, n; };
struct WHeader {
  uint32_t magic, version, indexSize, indexCrc, fileSize, maxSector, nsec, reserved;
  WSec sec[WS_COUNT];
};
struct WChunk { uint32_t ofs, size, crc, pad; };
enum WNodeType : uint8_t { WN_PLAIN, WN_SIGNAL, WN_STOP, WN_RING };
struct WNode {
  float x, y, z, r;
  uint8_t type, narms;
  uint16_t firstArm;  // en WS_ARM: tramo*2 + extremo (0 = el tramo nace aqui)
};
enum WClass : uint8_t { WC_AVENUE, WC_STREET, WC_RURAL, WC_RING, WC_HIGHWAY, WC_RAMP };
struct WEdge {
  uint16_t a, b;
  uint8_t cls, oneway, lanes, zone;  // carriles por sentido
  float hw, sw, trimA, trimB, len, speed, spA, spB;
  uint8_t special, pad;  // 1 puente, 2 tunel: entre spA y spB
  uint16_t npt;
  uint32_t name, firstPt;
};
static_assert(sizeof(WEdge) == 52, "WEdge");
struct WPt { float x, y, z, s; };
#pragma pack(push, 1)
struct WProp {  // x, z: 1/16 m; y: 1/64 m
  uint16_t x, z;
  int16_t y;
  uint8_t kind, yaw, scale, variant;  // yaw: 256 = vuelta; scale: 64 = 1
};
#pragma pack(pop)
static_assert(sizeof(WProp) == 10, "WProp");
struct WSpot { float x, y, z, yaw; };                       // plaza de aparcamiento
struct WPoi {
  uint32_t name, type;  // en WS_STR
  int32_t building, interior;
  float x, y, z, yaw;  // delante de la puerta, mirando al edificio
};
struct WPlace { uint32_t name; float x, y, z; };
// Parque de vehiculos: 1000 coches con modelo, color y sitio propios.
struct WCar {
  uint16_t model;      // en coches.bin
  uint8_t paint, zone; // zone: reparto del encargo (FleetZone)
  uint16_t at;         // plaza (aparcado) o tramo (circulando)
  uint8_t moving, dir;
  float s;             // metros desde el inicio del tramo
  uint32_t plate;
};
static_assert(sizeof(WCar) == 16, "WCar");
// Padron: 2500 habitantes.
struct WFolk {
  uint32_t seed;       // aspecto, voz y caracter
  uint16_t home, work; // edificios
  uint16_t fun;        // lugar (WS_PLACE) donde pasa el tiempo libre
  uint8_t zone, job;   // zone: reparto del encargo; job: turno
  uint16_t first, last;// nombre y apellido
};
static_assert(sizeof(WFolk) == 16, "WFolk");
struct WInteriorData {
  float w, d, h;
  uint32_t nbox, nspot, oBox, oSpot;  // InteriorBox (4 float) e InteriorSpot
};
enum GroundMat : uint8_t {
  GM_ROAD4, GM_ROAD2, GM_RURAL, GM_RINGROAD, GM_CROSSWALK, GM_ASPHALT, GM_SIDEWALK, GM_GRASS, GM_DIRT, GM_ROCK, GM_SAND, GM_PAVING, GM_CONCRETE,
  GM_PARKING, GM_WATER, GM_CURB, GM_WALLROCK, GM_WALLCONC, GM_DECKSIDE, GM_TUNNELWALL, GM_TUNNELLIGHT, GM_FIELD, GM_WOOD, GM_COURT, GM_PATH,
  GM_RAIL, GM_FOREST, GM_COUNT
};
enum WZone : uint8_t { WZ_DOWNTOWN, WZ_FINANCIAL, WZ_RESIDENTIAL, WZ_SUBURB, WZ_BEACH, WZ_INDUSTRIAL, WZ_FOREST, WZ_MOUNTAIN, WZ_WATER, WZ_PARK, WZ_COUNT };
}  // namespace gp4
