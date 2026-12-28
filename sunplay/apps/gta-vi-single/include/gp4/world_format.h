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
constexpr uint32_t kWorldVersion = 2;                                             // 2: 3.500 vehiculos con dueno, 6.000 vecinos y sus grupos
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
  WS_MAP, WS_MAPPAL, WS_FARH, WS_FARM, WS_FLEET, WS_FOLK, WS_SOCIAL, WS_GROUP, WS_MEMBER, WS_MINE, WS_COUNT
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
// Parque de vehiculos: 3.500, cada uno con modelo, color, sitio y dueno propios.
struct WCar {
  uint16_t model;      // en coches.bin
  uint8_t paint, zone; // zone: reparto del encargo (FleetZone)
  uint16_t at;         // plaza de aparcamiento, o tramo donde trabaja o donde da su garaje
  uint8_t moving, dir; // moving: 0 tiene plaza en la calle, 1 trabaja en la calle, 2 duerme en un garaje
  uint16_t s;          // decimetros desde el inicio del tramo
  uint16_t driver;     // vecino: siempre el mismo, y de nadie mas
  uint32_t plate;
};
static_assert(sizeof(WCar) == 16, "WCar");
// Padron: 6.000 habitantes.
struct WFolk {
  uint32_t seed;       // aspecto, voz y caracter
  uint16_t home, work; // edificios
  uint16_t fun;        // lugar (WS_PLACE) donde pasa el tiempo libre
  uint8_t zone, job;   // zone: reparto del encargo; job: turno
  uint16_t first, last;// nombre y apellido
};
static_assert(sizeof(WFolk) == 16, "WFolk");
// Lo que cada vecino es para los demas
enum class HouseRole : uint8_t { Alone, Parent, Child, Partner, Sibling, Grandparent, Flatmate };
enum class GroupKind : uint8_t { Family, Kin, Friends, Work, Study, Neighbours, Regulars, Count };   // en este orden van numerados: de mas a menos cercanos
struct WSocial {
  uint16_t car, house; // su vehiculo (0xFFFF: no tiene) y el grupo con quien vive
  uint16_t bond;       // primero de sus grupos en WS_MINE
  uint8_t age, role;   // role: HouseRole
  uint8_t flat, last2; // vivienda dentro del edificio; segundo apellido
  uint8_t nbond, habits;
};
static_assert(sizeof(WSocial) == 12, "WSocial");
struct WGroup {        // familia, amigos, companeros...: quienes son y donde y cuando se ven
  uint8_t kind, n;
  uint16_t first;      // en WS_MEMBER
  uint16_t spot;       // lugar, local o edificio, segun `type`
  uint8_t type, days;  // days: un bit por dia de la semana
  uint8_t hour, len;   // en medias horas
  uint16_t elders;     // parentela: los primeros son los mayores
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
enum WZone : uint8_t { WZ_DOWNTOWN, WZ_FINANCIAL, WZ_RESIDENTIAL, WZ_SUBURB, WZ_BEACH, WZ_INDUSTRIAL, WZ_FOREST, WZ_MOUNTAIN, WZ_WATER, WZ_PARK, WZ_COUNT };
}  // namespace gp4
