#pragma once
// El distrito para la jugabilidad. El indice (0,7 MB) esta siempre en memoria; calles, objetos y aparcamientos, solo los de las paginas cargadas, a
// unos 330 m del jugador. Se accede igual que en GTA VI TSE (`edge[e]`, `node[n]`, `prop[i]`...), pero cada numero lleva dentro el hueco de su pagina:
//
//   tramo   hueco * 256 + n      cruce   hueco * 256 + n      objeto   hueco * 384 + n      plaza   hueco * 256 + n
//
// Mientras la pagina siga cargada el numero no cambia. Los huecos sin usar tienen npt = 0 (tramos), narms = 0 (cruces) y kind = 255 (objetos). Quien guarde
// numeros de estos tiene que apuntarse como PageUser: se le avisa antes de soltar una pagina y despues de poner otra.
#include "game/platform.h"
#include "gp4/city.h"
#include "gp4/world_format.h"
#include "../../src/mundo.h"
namespace gp4 {
class PageUser {
 public:
  virtual void pageIn(int slot) = 0;             // ya se puede usar. Los cruces del borde de las paginas vecinas pueden tener brazos nuevos
  virtual void pageOut(int slot) = 0;            // se va a soltar: que nadie se quede con nada de ella
};
struct WorldData {
  static constexpr int kPages = vi::kPages, kE = 256, kN = 256, kP = 384, kSp = 256, kPt = 768, kArms = 8;
  const uint8_t* base = nullptr;
  const WHeader* hdr = nullptr;
  template <class T>
  const T* at(WSection s) const { return (const T*)(base + hdr->sec[s].ofs); }
  int count(WSection s) const { return (int)hdr->sec[s].n; }

  // ---- Siempre ----
  const WPage* page = nullptr;                   // donde esta cada sector en la unidad
  const WGNode* gnode = nullptr;                 // toda la red, solo para calcular rutas (gps.h)
  const WGEdge* gedge = nullptr;
  const WPoi* poi = nullptr;
  const WPlace* place = nullptr;
  const WRail* rail = nullptr;
  const WStation* station = nullptr;
  const WRail* via = nullptr;                    // el ramal y las vias del patio de Bayovar, seguidas: `s` vuelve a cero en cada una
  const WLugar* lugar = nullptr;                 // lo que sirve para orientarse: colegios, templos, mercados, hospitales
  const WCurva* curva = nullptr;                 // por tramo, en orden
  const WPoli* poli = nullptr;
  const WPunto* punto = nullptr;
  const uint32_t *street = nullptr, *hoodName = nullptr;
  const uint8_t *zone = nullptr, *hood = nullptr, *map = nullptr;   // por trozo de 117 m; el plano, a 24 m por punto
  int ngnode = 0, ngedge = 0, npoi = 0, nplace = 0, nrail = 0, nstation = 0, nvia = 0, nlugar = 0, ncurva = 0, npoli = 0, mapW = 0, mapH = 0;
  // ---- Lo cargado ----
  static constexpr int nedge = kPages * kE, nnode = kPages * kN, nprop = kPages * kP, nspot = kPages * kSp;   // tamano de las tablas, con huecos
  WNode* node = nullptr;
  uint16_t* arm = nullptr;
  WEdge* edge = nullptr;
  WPt* pt = nullptr;
  WProp* prop = nullptr;
  WSpot* spot = nullptr;
  // ---- Padron y parque (poblacion.bin): gente de los alrededores, vaya uno donde vaya ----
  const WCar* fleet = nullptr;
  const WFolk* folk = nullptr;
  const WSocial* social = nullptr;
  const WGroup* group = nullptr;
  const uint16_t *member = nullptr, *mine = nullptr;
  int nfleet = 0, nfolk = 0, nsocial = 0, ngroup = 0, nmember = 0, nmine = 0;

  // Devuelve nullptr o el motivo del fallo (en espanol, para ensenarlo al jugador).
  const char* load(FileSystem& fs, const char* path);
  const char* loadFolk(FileSystem& fs, const char* path);
  void use(PageUser* u) { for (PageUser* q : user_) if (q == u) return; if (nuser_ < 8) user_[nuser_++] = u; }
  void mount(int slot, const vi::Page& p);       // desde el cargador, con la puerta de la obra
  void unmount(int slot);

  const char* str(uint32_t o) const { return (const char*)base + hdr->sec[WS_STR].ofs + o; }
  int zoneAt(float x, float z) const { const int s = sectorAt(x, z); return s < 0 ? (int)WZ_MOUNTAIN : zone[s]; }
  const char* hoodAt(float x, float z) const { const int s = sectorAt(x, z); return s < 0 ? "" : str(hoodName[hood[s]]); }
  uint8_t mapIndex(int x, int y) const { if ((unsigned)x >= (unsigned)mapW || (unsigned)y >= (unsigned)mapH) return 0; const uint32_t k = (uint32_t)(y * mapW + x); return map[k >> 1] >> ((k & 1) << 2) & 15; }
  uint16_t mapAt(int x, int y) const { return kMapColor[mapIndex(x, y)]; }
  static const uint16_t kMapColor[16];
  static int sectorAt(float x, float z) {
    const int i = (int)(x / kSectorSize), j = (int)(z / kSectorSize);
    return x < 0 || z < 0 || i >= kSectorsX || j >= kSectorsZ ? -1 : j * kSectorsX + i;
  }
  static V3 propPos(const WProp& q) { return {q.x, q.y, q.z}; }
  struct Range { uint32_t a, b; };
  Range props(int chunk) const { return range(propOf_, chunk, kP); }
  Range spots(int chunk) const { return range(spotOf_, chunk, kSp); }
  // Punto a `s` metros del inicio de un tramo; `lat` a la derecha del sentido a->b.
  V3 along(int e, float s, float lat, V3* dir = nullptr) const;
  static constexpr float kAnyY = -9999;
  int nearestEdge(float x, float z, float maxD, float* s = nullptr, float* lat = nullptr, float y = kAnyY) const;   // solo entre lo cargado
  int nearestNode(float x, float z) const;       // cruce mas cercano de toda la red
  template <class F>
  void edgesIn(float x0, float z0, float x1, float z1, F f) const {   // tramos que pueden pasar por ahi; alguno, repetido
    for (int p = 0; p < kPages; ++p) {
      const Net& n = net_[p];
      if (!n.on || x1 < n.x0 || z1 < n.z0 || x0 > n.x1 || z0 > n.z1) continue;
      const int i0 = bin((x0 - n.X)), i1 = bin((x1 - n.X)), j0 = bin((z0 - n.Z)), j1 = bin((z1 - n.Z));
      for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) for (int k = n.of[j * kBins + i]; k < n.of[j * kBins + i + 1]; ++k) f(p * kE + n.list[k]);
    }
  }
  int findPoi(const char* type, V3 near, int skip = -1) const;  // el mas cercano de ese tipo
  int poiNamed(const char* name) const;
  int placeNamed(const char* name) const;
  bool air(int e) const { return edge[e].cls == WC_HIGHWAY || edge[e].cls == WC_RAMP; }
  int poiCasa(int i) const {                     // numero de la casa de un local, si su pagina esta cargada; si no, -1
    const int b = poi[i].building, p = b < 0 ? -1 : vi::mundo->pageOf(b >> 12);
    return p < 0 ? -1 : vi::Mundo::casaId(p, b & 4095);
  }

 private:
  static constexpr int kBin = 58, kBins = 16, kList = 2600;   // cada pagina reparte sus tramos en 16 x 16 casillas de 58,5 m: su sector y medio mas por cada lado
  static int bin(float d) { const int k = (int)((d + kBigSize * .5f) * (1 / 58.5f)); return k < 0 ? 0 : k > kBins - 1 ? kBins - 1 : k; }
  struct Net { bool on = false; int sector = -1; float X, Z, x0, z0, x1, z1; uint16_t of[kBins * kBins + 1]; uint8_t* list; };
  Range range(const uint16_t* of, int chunk, int stride) const {
    const int p = chunk < 0 ? -1 : vi::mundo->pageOf(vi::Mundo::bigOf(chunk));
    if (p < 0) return {0, 0};
    const uint16_t* o = of + p * 17 + vi::Mundo::inBig(chunk);
    return {(uint32_t)(p * stride + o[0]), (uint32_t)(p * stride + o[1])};
  }
  void relink(int slot);                         // brazos de los cruces y extremos de los tramos, con las paginas que haya
  float (*box_)[4] = nullptr;                    // caja envolvente de cada tramo
  Net* net_ = nullptr;
  uint16_t *propOf_ = nullptr, *spotOf_ = nullptr;
  uint8_t* far_ = nullptr;                       // cruces de los extremos cuya pagina no esta: al final de los de la suya
  PageUser* user_[8] = {};
  int nuser_ = 0;
  uint8_t* folkMem_ = nullptr;
};
extern const char* const kZoneName[WZ_COUNT];
// Punto del cuadro de poblacion (8 x 8 sectores que se repiten) mas cercano a `near`
inline V3 torusPoint(uint16_t code, V3 near) {
  const float x = ((float)(code & 255) + .5f) * (kTorusSize / 256), z = ((float)(code >> 8) + .5f) * (kTorusSize / 256);
  return {x + floorf((near.x - x) / kTorusSize + .5f) * kTorusSize, 0, z + floorf((near.z - z) / kTorusSize + .5f) * kTorusSize};
}
}  // namespace gp4
