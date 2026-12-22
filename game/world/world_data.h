#pragma once
// Indice del mundo: red de calles, edificios, objetos y lugares. Se lee entero al
// empezar (unos 530 KB) y no cambia. Los sectores se cargan aparte (streaming.h).
#include "game/platform.h"
#include "gp4/city.h"
#include "gp4/world_format.h"
namespace gp4 {
struct WorldData {
  const uint8_t* base = nullptr;
  const WHeader* hdr = nullptr;
  template <class T>
  const T* at(WSection s) const { return (const T*)(base + hdr->sec[s].ofs); }
  int count(WSection s) const { return (int)hdr->sec[s].n; }

  const WChunk* chunk = nullptr;
  const WNode* node = nullptr;
  const uint16_t* arm = nullptr;
  const WEdge* edge = nullptr;
  const WPt* pt = nullptr;
  const WBuilding* bld = nullptr;
  const uint32_t *bldOf = nullptr, *propOf = nullptr, *parkedOf = nullptr;
  const WProp* prop = nullptr;
  const WParked* parked = nullptr;
  const WPoi* poi = nullptr;
  const WPlace* place = nullptr;
  const uint8_t *zone = nullptr, *map = nullptr;
  const uint16_t* mapPal = nullptr;
  int nchunk = 0, nnode = 0, nedge = 0, nbld = 0, nprop = 0, npoi = 0, nplace = 0;

  // Devuelve nullptr o el motivo del fallo (en espanol, para ensenarlo al jugador).
  const char* load(FileSystem& fs, const char* path);
  const char* str(uint32_t o) const { return (const char*)base + hdr->sec[WS_STR].ofs + o; }
  int zoneAt(float x, float z) const {
    const int i = (int)(x / 10), j = (int)(z / 10);
    return x < 0 || z < 0 || i >= 200 || j >= 100 ? 5 : zone[j * 200 + i];
  }
  uint16_t mapAt(int x, int y) const {  // color del minimapa, 2 m por pixel
    if ((unsigned)x >= (unsigned)kMapW || (unsigned)y >= (unsigned)kMapH) return mapPal[y > 470 ? 1 : 3];
    return mapPal[map[(y * kMapW + x) >> 1] >> (x & 1 ? 4 : 0) & 15];
  }
  static int sectorAt(float x, float z) {
    const int i = (int)(x / kSectorSize), j = (int)(z / kSectorSize);
    return x < 0 || z < 0 || i >= kSectorsX || j >= kSectorsZ ? -1 : j * kSectorsX + i;
  }
  // Punto a `s` metros del inicio de un tramo; `lat` a la derecha del sentido a->b.
  V3 along(int e, float s, float lat, V3* dir = nullptr) const;
  // Tramo mas cercano a un punto. Devuelve -1 si no hay ninguno a menos de `maxD`.
  int nearestEdge(float x, float z, float maxD, float* s = nullptr, float* lat = nullptr) const;
  int findPoi(const char* type, V3 near, int skip = -1) const;  // el mas cercano de ese tipo
  int poiNamed(const char* name) const;

 private:
  float (*box_)[4] = nullptr;  // caja envolvente de cada tramo
};
extern const char* const kZoneName[6];
}  // namespace gp4
