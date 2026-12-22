#pragma once
// Formato de mundo.gp4: indice residente + bloques que se cargan al acercarse.
//
//   [WHeader][indice ...........][bloque 0][bloque 1]...  (todo alineado a 4 KB)
//
// Bloques 0..199: sectores de 100x100 m (suelo, colisiones y edificios a media y larga
// distancia). 200: horizonte (malla lejana de todo el mundo, siempre en memoria).
// 201..400: detalle cercano de los edificios de cada sector. 401...: interiores.
#include <cstdint>
namespace gp4 {
constexpr uint32_t kWorldMagic = 0x31575047;  // "GPW1"
constexpr uint32_t kWorldVersion = 3;
constexpr int kSectorsX = 20, kSectorsZ = 10, kSectors = kSectorsX * kSectorsZ;
constexpr float kSectorSize = 100.f, kWorldW = 2000.f, kWorldD = 1000.f;
constexpr int kFarChunk = kSectors, kFirstDetail = kSectors + 1, kFirstInterior = kFirstDetail + kSectors;
constexpr uint32_t kWorldAlign = 4096;
constexpr int kMapW = 1000, kMapH = 500;  // minimapa: 2 m por pixel, 4 bits

enum WSection {
  WS_CHUNK, WS_NODE, WS_ARM, WS_EDGE, WS_PT, WS_BLD, WS_BLD_OF, WS_PROP, WS_PROP_OF, WS_PARKED, WS_PARKED_OF, WS_POI, WS_PLACE,
  WS_STR, WS_ZONE, WS_MAP, WS_MAPPAL, WS_COUNT
};
struct WSec {
  uint32_t ofs, n;  // n = elementos
};
struct WHeader {
  uint32_t magic, version, indexSize, indexCrc, fileSize, maxChunk, maxPal, maxDetail;
  WSec sec[WS_COUNT];
};
struct WChunk {
  uint32_t ofs, size, crc;
  uint16_t npal, pad;
};
enum WNodeType : uint8_t { WN_PLAIN, WN_SIGNAL, WN_STOP, WN_RING };
struct WNode {
  float x, y, z, r;  // r: radio aproximado del cruce
  uint8_t type, narms;
  uint16_t firstArm;  // en WS_ARM: tramo*2 + extremo (0 = el tramo nace aqui)
};
enum WClass : uint8_t { WC_AVENUE, WC_STREET, WC_RURAL, WC_RING, WC_VIADUCT };
struct WEdge {
  uint16_t a, b;
  uint8_t cls, oneway, lanes, zone;  // carriles por sentido
  float hw, sw, trimA, trimB, len, speed, spA, spB;
  uint8_t special, pad;  // 1 puente, 2 tunel: entre spA y spB
  uint16_t npt;
  uint32_t name, firstPt;
};
struct WPt {
  float x, y, z, s;
};
struct WBuilding {
  float x, y, z, ux, uz;             // centro de la planta; u: hacia la derecha mirando desde dentro
  float hw, hd, h;                   // semiejes de la planta y altura total
  float ox, oz, ohw, ohd, oh;        // volumen macizo que oculta lo que hay detras (local)
  uint8_t kind, zone, floors, bays;  // CityKind
  int16_t shop, sector;
};
struct WProp {  // x,z: 1/32 m; y: 1/64 m
  uint16_t x, z;
  int16_t y;
  uint8_t kind, yaw, scale, variant;  // yaw: 256 = vuelta; scale: 64 = 1
};
struct WParked {
  float x, y, z, yaw;
  int32_t kind;
};
struct WPoi {
  uint32_t name, type;  // en WS_STR
  int32_t building, interior;
  float x, y, z, yaw;  // delante de la puerta, mirando al edificio
};
struct WPlace {
  uint32_t name;
  float x, y, z;
};
// Datos propios de un sector (Assets::extra).
struct CTri {  // suelo pisable: x,z 1/256 m desde la esquina del sector; y 1/128 m
  int16_t x[3], y[3], z[3];
  uint8_t mat, pad;
};
struct CSeg {  // muro vertical; mismas unidades
  int16_t x0, z0, x1, z1, y0, y1;
};
struct CBox {  // volumen de edificio (mundo)
  float cx, cz, ux, uz, hx, hz, y0, y1;
};
constexpr int kCells = 10;  // rejilla de colisiones: 10x10 m por celda
struct WSectorData {
  float yBase;
  uint32_t nbld, ntri, nseg, nbox, nlist;
  uint32_t oTri, oCell, oList, oSeg, oBox;  // desde el inicio de esta cabecera; oCell: uint16_t[101]
};
struct WInteriorData {
  float w, d, h;
  uint32_t nbox, nspot, oBox, oSpot;  // InteriorBox (4 float) e InteriorSpot
};
enum GroundMat : uint8_t {
  GM_ROAD4, GM_ROAD2, GM_RURAL, GM_RINGROAD, GM_CROSSWALK, GM_ASPHALT, GM_SIDEWALK, GM_GRASS, GM_DIRT, GM_ROCK, GM_SAND, GM_PAVING, GM_CONCRETE,
  GM_PARKING, GM_WATER, GM_CURB, GM_WALLROCK, GM_WALLCONC, GM_DECKSIDE, GM_TUNNELWALL, GM_TUNNELLIGHT, GM_FIELD, GM_WOOD, GM_COURT, GM_PATH,
  GM_RAIL, GM_FOREST, GM_COUNT
};
}  // namespace gp4
