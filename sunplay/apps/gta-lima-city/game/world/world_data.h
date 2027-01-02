#pragma once
// La ciudad para la jugabilidad. Siempre en memoria, solo la raiz: la red principal, los locales de la historia y el plano general. El indice va por hojas de
// 1,9 km (calles para el GPS y el mapa, barrios, donde esta cada pagina): estan las de alrededor, las del destino y las que ensena el mapa. Calles con detalle,
// objetos y aparcamientos, los de las paginas cargadas, a unos 330 m del jugador. Se accede igual que en GTA VI TSE (`edge[e]`, `node[n]`, `prop[i]`...), pero cada
// numero lleva dentro el hueco de su pagina:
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
constexpr V3 antes(float x, float y, float z) { return {x + kCorrido, y, z}; }   // un sitio apuntado con la esquina de la 1.0 a la 2.0 (kOrigenPrimero)
class PageUser {
 public:
  virtual void pageIn(int slot) = 0;             // ya se puede usar. Los cruces del borde de las paginas vecinas pueden tener brazos nuevos
  virtual void pageOut(int slot) = 0;            // se va a soltar: que nadie se quede con nada de ella
};
struct Hoja {                                    // una parte del indice, tal como viene de la unidad
  int id = -1;
  float cx = 0, cz = 0;                          // su centro
  const WPage* page = nullptr;                   // 4 x 4 sectores
  const uint8_t *zone = nullptr, *hood = nullptr, *dist = nullptr, *mapa = nullptr;
  const WGNode* node = nullptr;                  // los suyos y, detras, los del otro lado de la raya
  const uint16_t *ghost = nullptr, *first = nullptr, *adj = nullptr, *barrio = nullptr;
  const WGEdge* edge = nullptr;
  const WCurva* curva = nullptr;
  const WGMain* main = nullptr;
  const WLugar* lugar = nullptr;
  const WPoli* poli = nullptr;
  const WPunto* punto = nullptr;
  const WCalle* calle = nullptr;
  const char* str = nullptr;
  int nnode = 0, ntodos = 0, nedge = 0, ncurva = 0, nmain = 0, nlugar = 0, npoli = 0, ncalle = 0;
  uint32_t base = 0;                             // primer numero de sus cruces en la busqueda de rutas
  bool attach(int id, const uint8_t* blob, uint32_t size);
  float X(int n) const { return cx + (float)node[n].x * (1 / 16.f); }
  float Z(int n) const { return cz + (float)node[n].z * (1 / 16.f); }
  const char* nombre(const WGEdge& e) const { return str + calle[e.name].texto; }
  int principal(int local) const;                // que cruce de la red principal es, o -1
  const WCurva* codos(int e) const;              // la curva de un tramo, o nullptr
};
struct WorldData {
  static constexpr int kSlots = 40, kNodos = 24576, kBloque = 64;   // hojas a la vez, y cruces entre todas: los numeros se reparten en bloques
  static constexpr int kPages = vi::kPages, kE = 256, kN = 256, kP = 384, kSp = 256, kPt = 768, kArms = 8;
  const uint8_t* base = nullptr;
  const WHeader* hdr = nullptr;
  template <class T>
  const T* at(WSection s) const { return (const T*)(base + hdr->sec[s].ofs); }
  int count(WSection s) const { return (int)hdr->sec[s].n; }

  // ---- Siempre ----
  const WChunk* donde = nullptr;                 // donde esta cada hoja en la unidad
  const WMNode* mnode = nullptr;                 // red principal: con ella se va a cualquier parte, este o no cargada su hoja
  const WMEdge* medge = nullptr;
  const WMPaso* mpt = nullptr;
  const uint16_t *mfirst = nullptr, *madj = nullptr;
  const WPoi* poi = nullptr;
  const WPlace* place = nullptr;
  const WRail* rail = nullptr;
  const WStation* station = nullptr;
  const WRail* via = nullptr;                    // el ramal y las vias del patio de Bayovar, seguidas: `s` vuelve a cero en cada una
  const WPoli* poli = nullptr;                   // limites de los distritos y el rio
  const WMPt* punto = nullptr;
  const WDistrito* distrito = nullptr;           // los 50, tambien los que faltan por construir
  const WBarrio* barrio = nullptr;
  const uint8_t* map = nullptr;                  // el plano general, a 96 m por punto: por filas y en tandas (mapIndex)
  const uint16_t* mapFila = nullptr;
  const WObra* obra = nullptr;                   // la de cada estacion, por el mismo orden
  int nmnode = 0, nmedge = 0, npoi = 0, nplace = 0, nrail = 0, nstation = 0, nvia = 0, npoli = 0, ndistrito = 0, nbarrio = 0, mapW = 0, mapH = 0;
  // ---- Hojas ----
  Hoja* hoja = nullptr;                          // kSlots huecos; id < 0: vacio
  uint32_t vuelta = 1;                           // cambia cuando entra o sale una hoja: lo que se recuerde de sus numeros deja de valer
  const Hoja* hojaDe(int id) const { return (unsigned)id < (unsigned)kHojas && hojaOf_[id] != 255 ? hoja + hojaOf_[id] : nullptr; }
  static int hojaId(float x, float z) { const int i = (int)(x / kHojaSize), j = (int)(z / kHojaSize); return x < 0 || z < 0 || i >= kHojasX || j >= kHojasZ ? -1 : j * kHojasX + i; }
  const Hoja* hojaAt(float x, float z) const { return hojaDe(hojaId(x, z)); }
  static int hojaDeSector(int s) { return s / kBigX / kHoja * kHojasX + s % kBigX / kHoja; }
  const WPage* pagina(int s) const {             // donde esta ese sector; nullptr si su hoja no ha llegado
    const Hoja* h = s < 0 ? nullptr : hojaDe(hojaDeSector(s));
    return h ? h->page + s / kBigX % kHoja * kHoja + s % kBigX % kHoja : nullptr;
  }
  bool ponHoja(int slot, int id, const uint8_t* blob, uint32_t size);   // false: esta danada, o no quedan numeros para sus cruces
  void quitaHoja(int slot);
  // Lo que alguien necesita ademas de lo que rodea al jugador: el cargador lo trae y lo conserva mientras se pida. quien: 0 el destino del GPS, 1 el mapa, 2 una ruta de mision
  enum { Q_GPS, Q_MAPA, Q_GUIA, Q_COUNT };
  struct Pedido { bool on = false; float x0 = 0, z0 = 0, x1 = 0, z1 = 0, r = 0; } pedido[Q_COUNT];   // r 0: el recuadro; si no, lo que queda a menos de r del segmento
  void pide(int quien, float x0, float z0, float x1, float z1) { pedido[quien] = {true, x0, z0, x1, z1, 0}; }
  void pidePasillo(int quien, float ax, float az, float bx, float bz, float r) { pedido[quien] = {true, ax, az, bx, bz, r}; }
  template <class F> void hojasDe(const Pedido& P, F f) const {   // f(hoja, metros a su centro): las que cubre un pedido
    const float cx = (P.x0 + P.x1) / 2, cz = (P.z0 + P.z1) / 2, lx = fminf(P.x0, P.x1) - P.r, hx = fmaxf(P.x0, P.x1) + P.r, lz = fminf(P.z0, P.z1) - P.r, hz = fmaxf(P.z0, P.z1) + P.r, dx = P.x1 - P.x0, dz = P.z1 - P.z0, l2 = fmaxf(dx * dx + dz * dz, 1);
    for (int j = lz < 0 ? 0 : (int)(lz / kHojaSize); j < kHojasZ && (float)j * kHojaSize <= hz; ++j)
      for (int i = lx < 0 ? 0 : (int)(lx / kHojaSize); i < kHojasX && (float)i * kHojaSize <= hx; ++i) {
        const float x = ((float)i + .5f) * kHojaSize, z = ((float)j + .5f) * kHojaSize;
        if (P.r > 0) {
          const float t = clampf(((x - P.x0) * dx + (z - P.z0) * dz) / l2, 0, 1), px = fabsf(P.x0 + dx * t - x), pz = fabsf(P.z0 + dz * t - z), ex = fmaxf(0, px - kHojaSize / 2), ez = fmaxf(0, pz - kHojaSize / 2);
          if (ex * ex + ez * ez > P.r * P.r) continue;
        }
        f(j * kHojasX + i, sqrtf((x - cx) * (x - cx) + (z - cz) * (z - cz)));
      }
  }
  bool cubierto(int quien) const { bool si = true; if (pedido[quien].on) hojasDe(pedido[quien], [&](int h, float) { si &= hojaDe(h) != nullptr; }); return si; }
  void noPide(int quien) { pedido[quien].on = false; }
  bool tengo(float x0, float z0, float x1, float z1) const;   // estan todas las hojas de ese recuadro
  // ---- Cruces para las rutas: los de las hojas cargadas, y detras los de la red principal ----
  int numCruces() const { return kNodos + nmnode; }
  const Hoja* hojaDeCruce(int id) const { return id >= kNodos || deBloque_[id / kBloque] == 255 ? nullptr : hoja + deBloque_[id / kBloque]; }
  void sitio(int id, float& x, float& z) const;
  int cruceReal(const Hoja& h, int local) const; // numero de un cruce de esa hoja, o del otro lado de la raya; -1 si aquella no esta
  int crucePrincipal(int m) const;               // el mismo cruce, con el numero de su hoja si esta cargada
  template <class F> void hojasCerca(float x0, float z0, float x1, float z1, F f) const {
    for (int k = 0; k < kSlots; ++k) if (const Hoja& h = hoja[k]; h.id >= 0 && h.cx + kHojaSize / 2 > x0 && h.cx - kHojaSize / 2 < x1 && h.cz + kHojaSize / 2 > z0 && h.cz - kHojaSize / 2 < z1) f(h);
  }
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

  // Un texto: de la raiz, o de una hoja (el byte alto es su hueco + 1)
  const char* str(uint32_t o) const { return o >> 24 ? hoja[(o >> 24) - 1].id >= 0 ? hoja[(o >> 24) - 1].str + (o & 0xFFFFFF) : "" : (const char*)base + hdr->sec[WS_STR].ofs + o; }
  int zoneAt(float x, float z) const { int k; const Hoja* h = trozo(x, z, k); return h ? h->zone[k] : (int)WZ_MOUNTAIN; }
  const char* hoodAt(float x, float z) const { int k; const Hoja* h = trozo(x, z, k); return h ? str(barrio[h->barrio[h->hood[k]]].name) : ""; }
  int distritoAt(float x, float z) const { int k; const Hoja* h = trozo(x, z, k); return h ? h->dist[k] - 1 : -1; }   // en `distrito`, o -1
  uint8_t mapIndex(int x, int y) const;          // solo desde el hilo que dibuja la interfaz: recuerda las ultimas filas abiertas
  uint16_t mapAt(float x, float z) const;         // color del plano en ese punto, con el detalle que haya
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
  int nearestNode(float x, float z) const;       // cruce mas cercano: de las hojas cargadas si las hay alli, o de la red principal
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
  const Hoja* trozo(float x, float z, int& k) const {   // hoja y numero de trozo de 117 m dentro de ella
    const Hoja* h = hojaAt(x, z);
    if (h) k = (int)((z - h->cz + kHojaSize / 2) * (1 / kSectorSize)) * kHojaSubs + (int)((x - h->cx + kHojaSize / 2) * (1 / kSectorSize)), k = k < 0 ? 0 : k > 255 ? 255 : k;
    return h;
  }
  uint8_t *hojaOf_ = nullptr, *deBloque_ = nullptr;   // hoja -> hueco, y bloque de cruces -> hueco; 255: ninguno
  float (*box_)[4] = nullptr;                    // caja envolvente de cada tramo
  Net* net_ = nullptr;
  uint16_t *propOf_ = nullptr, *spotOf_ = nullptr;
  uint8_t* far_ = nullptr;                       // cruces de los extremos cuya pagina no esta: al final de los de la suya
  PageUser* user_[8] = {};
  int nuser_ = 0;
  uint8_t* folkMem_ = nullptr;
  static constexpr int kFilas = 4, kAncho = (int)(kWorldW / kPlanoScale) + 2;
  uint8_t (*fila_)[kAncho] = nullptr;            // filas del plano ya abiertas
  mutable int16_t deFila_[kFilas] = {-1, -1, -1, -1};
};
extern const char* const kZoneName[WZ_COUNT];
// Punto del cuadro de poblacion (8 x 8 sectores que se repiten) mas cercano a `near`
inline V3 torusPoint(uint16_t code, V3 near) {
  const float x = ((float)(code & 255) + .5f) * (kTorusSize / 256), z = ((float)(code >> 8) + .5f) * (kTorusSize / 256);
  return {x + floorf((near.x - x) / kTorusSize + .5f) * kTorusSize, 0, z + floorf((near.z - z) / kTorusSize + .5f) * kTorusSize};
}
}  // namespace gp4
