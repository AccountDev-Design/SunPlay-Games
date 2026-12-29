#pragma once
// Indice del mundo de 14 km2: red de calles, edificios, objetos, lugares, parque de vehiculos y padron. Se lee entero al
// empezar (1,6 MB) y no cambia. Los sectores se cargan aparte (streaming.h).
#include "game/platform.h"
#include "gp4/city.h"
#include "gp4/world_format.h"
#include "../../src/mundo.h"
namespace gp4 {
struct WorldData {
  const uint8_t* base = nullptr;
  const WHeader* hdr = nullptr;
  template <class T>
  const T* at(WSection s) const { return (const T*)(base + hdr->sec[s].ofs); }
  int count(WSection s) const { return (int)hdr->sec[s].n; }

  const WChunk* chunk = nullptr;                 // sectores en la unidad
  const WNode* node = nullptr;
  const uint16_t* arm = nullptr;
  const WEdge* edge = nullptr;
  const WPt* pt = nullptr;
  const vi::Building* bld = nullptr;
  const uint32_t *bldOf = nullptr, *propOf = nullptr, *spotOf = nullptr;
  const WProp* prop = nullptr;
  const WSpot* spot = nullptr;
  const WPoi* poi = nullptr;
  const WPlace* place = nullptr;
  const WCar* fleet = nullptr;
  const WFolk* folk = nullptr;
  const WSocial* social = nullptr;
  const WGroup* group = nullptr;
  const uint16_t *member = nullptr, *mine = nullptr;   // vecinos de cada grupo; grupos de cada vecino
  const uint8_t *zone = nullptr, *map = nullptr;
  const uint16_t* mapPal = nullptr;
  int nnode = 0, nedge = 0, nbld = 0, nprop = 0, npoi = 0, nplace = 0, nspot = 0, nfleet = 0, nfolk = 0, nsocial = 0, ngroup = 0, nmember = 0, nmine = 0;

  // Devuelve nullptr o el motivo del fallo (en espanol, para ensenarlo al jugador).
  const char* load(FileSystem& fs, const char* path);
  const char* str(uint32_t o) const { return (const char*)base + hdr->sec[WS_STR].ofs + o; }
  int zoneAt(float x, float z) const {
    const int i = (int)(x / kZoneCell), j = (int)(z / kZoneCell);
    return x < 0 || z < 0 || i >= kZoneW || j >= kZoneW ? (int)WZ_WATER : zone[j * kZoneW + i];
  }
  uint16_t mapAt(int x, int y) const {           // color del mapa, 4 m por punto
    if ((unsigned)x >= (unsigned)kMapW || (unsigned)y >= (unsigned)kMapH) return mapPal[0];
    return mapPal[map[(y * kMapW + x) >> 1] >> (x & 1 ? 4 : 0) & 15];
  }
  // Lo mismo, para leer una fila entera: los indices ya van dentro
  uint16_t mapIn(uint32_t x, uint32_t y) const { const uint32_t k = y * (uint32_t)kMapW + x; return mapPal[map[k >> 1] >> ((k & 1) << 2) & 15]; }
  static int sectorAt(float x, float z) {
    const int i = (int)(x / kSectorSize), j = (int)(z / kSectorSize);
    return x < 0 || z < 0 || i >= kSectorsX || j >= kSectorsZ ? -1 : j * kSectorsX + i;
  }
  static V3 propPos(const WProp& q) { return {(float)q.x * kPropUnit, (float)q.y * (1 / 64.f), (float)q.z * kPropUnit}; }
  // Punto a `s` metros del inicio de un tramo; `lat` a la derecha del sentido a->b.
  V3 along(int e, float s, float lat, V3* dir = nullptr) const;
  // Tramo mas cercano. Con `y` se distingue la autopista de la calle que pasa debajo; sin ella, solo calles a ras de suelo.
  static constexpr float kAnyY = -9999;
  int nearestEdge(float x, float z, float maxD, float* s = nullptr, float* lat = nullptr, float y = kAnyY) const;
  template <class F>
  void edgesIn(float x0, float z0, float x1, float z1, F f) const {   // tramos que pueden pasar por ahi; alguno, repetido
    const int i0 = (int)fmaxf(0, floorf(x0 / kBin)), i1 = (int)fminf(kBins - 1, floorf(x1 / kBin)), j0 = (int)fmaxf(0, floorf(z0 / kBin)), j1 = (int)fminf(kBins - 1, floorf(z1 / kBin));
    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) for (uint32_t k = binOf_[j * kBins + i]; k < binOf_[j * kBins + i + 1]; ++k) f((int)bin_[k]);
  }
  int findPoi(const char* type, V3 near, int skip = -1) const;  // el mas cercano de ese tipo
  int poiNamed(const char* name) const;
  int placeNamed(const char* name) const;
  bool air(int e) const { return edge[e].cls == WC_HIGHWAY || edge[e].cls == WC_RAMP; }

 private:
  float (*box_)[4] = nullptr;                    // caja envolvente de cada tramo
  static constexpr int kBin = 52, kBins = 72;    // tramos por casilla
  uint32_t* binOf_ = nullptr;
  uint16_t* bin_ = nullptr;
};
extern const char* const kZoneName[WZ_COUNT];
}  // namespace gp4
