#pragma once
// Terreno, casas y choques de la ciudad. Todo sale de las paginas de sector que el cargador (game/world/streaming) pone y quita: lo que no esta
// cargado no existe para nadie, y se responde con el relieve lejano. Las mallas no viajan: las construye la consola (fachadas.cpp).
//
//   casa      numero = hueco de pagina << 12 | numero dentro de ella. PCasa (16 bytes) se abre en Building al vuelo
//   grupo     las casas de una casilla de 39 m: es lo que se dibuja, se descarta y se pide de una vez
#include <atomic>
#include <cstring>
#include "gp4/gfx.h"
#include "gp4/world_format.h"
namespace vi {
using namespace gp4;
constexpr float kCell = 2.25f, kHc = 9.f, kHeightUnit = 1 / 32.f, kCurb = .16f, kSea = -1e4f;   // no hay mar: el Rimac es una superficie mas
constexpr int kSecCells = 208, kSecH = 53;       // celdas y vertices de altura por lado de sector
constexpr int kPages = 10, kLejos = 48;          // sectores enteros y paginas lejanas a la vez
constexpr int kGrupos = 12;                      // casillas de 39 m por lado de sector
constexpr float kGrupo = 39.f;

enum Ground : uint8_t {  // superficie de cada celda
  G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_LIMIT, G_PITCH, G_COUNT
};
constexpr uint8_t G_MARSH = 200, G_RUNWAY = 201;  // los de GTA VI TSE que aqui no hay
inline bool raised(uint8_t g) { return (g >= G_SIDEWALK && g <= G_CONCRETE) || g == G_PITCH; }   // sobre el bordillo
inline bool wild(uint8_t g) { return g == G_WILD || g == G_ROCK || g == G_SAND || g == G_FOREST || g == G_LIMIT; }
enum class Style : uint8_t {
  Tower, Twin, Octagon, Fins, Cross, Slab, Corner, Deco, Motel, Walkup, Row, House, Bungalow, Villa, Court, Mall, Shops, Hotel, Hospital, Civic, Warehouse, Factory, Tanks,
  Garage, Office, Church, Hangar, Terminal, Control, Stilt, Gas, Lookout, Kiosk, Boatyard, Casa, Precaria, Colegio, Estacion, Mercado, Muro, Templo,
  Casona, Republicano, Catedral, Palacio, Acho, Galeria, Monumento, Count   // Lima centro
};
struct Building {
  float x, z, y;               // centro de la planta y cota de la planta baja
  float c, s;                  // coseno y seno del giro: la fachada principal mira hacia (s, c)
  float w_, d_;
  uint8_t floors;
  Style style;
  uint8_t zone, sign;          // sign: local abierto al publico, numero + 1
  uint8_t look;                // acabado (0 ladrillo, 1 pintada, 2 pintada solo la fachada, 3 mayolica) | planta baja << 3 (0 puerta, 1 cochera, 2 negocio, 3 reja)
  uint32_t seed;
  float w() const { return w_; }
  float d() const { return d_; }
  float radius() const { return .5f * sqrtf(w_ * w_ + d_ * d_); }
  V3 local(V3 p) const { const float a = p.x - x, b = p.z - z; return {a * c - b * s, p.y, a * s + b * c}; }
  V3 world(V3 p) const { return {x + p.x * c + p.z * s, p.y, z - p.x * s + p.z * c}; }
  V3 turnIn(V3 v) const { return {v.x * c - v.z * s, v.y, v.x * s + v.z * c}; }
  V3 turnOut(V3 v) const { return {v.x * c + v.z * s, v.y, -v.x * s + v.z * c}; }
};
enum GroundMatV : uint8_t { M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_PITCH, M_ONEWAY, M_STEPS, M_COUNT };
inline bool liftedMat(uint8_t m) { return (m >= M_SIDEWALK && m <= M_CONCRETE) || m == M_PITCH; }
float planar(uint8_t m);                         // metros por vuelta de la textura si va pegada al plano; 0: sus coordenadas vienen en el archivo
struct GroundPos { int16_t x, z; };              // desde la esquina del sector, 1/64 m
struct GroundUv { int16_t u, v; };               // vueltas * 1024
struct GroundPart {
  uint32_t vofs, iofs;                           // en GroundPos y en los indices
  uint16_t nv, nt;
  uint8_t mat, wall;                             // wall: muro vertical, vertices por parejas (abajo, arriba)
  uint16_t uvofs;                                // en GroundUv / 4; 0xFFFF: plana
};
static_assert(sizeof(GroundPart) == 16, "GroundPart");
struct Deck {                                    // tramo recto del viaducto, de un puente o de una pasarela
  float x0, z0, x1, z1, y0, y1, half;
  uint8_t kind, flags;                           // kind: 3 viaducto de dos vias en un puente en voladizo, 4 viaducto de dos vias, 5 de una, 6 via a ras de suelo, 7 puente de carretera, 8 su rampa, con muros hasta el suelo, 9 pasarela de peatones. flags: 1 pilar, y en <<1 a que decimo del tramo; 32 poste de catenaria; 64 y 128, sin peto a la izquierda y a la derecha
  uint16_t at;                                   // de 7 y 8, el firme (GroundMatV); de 9, 1 si es la escalera; de los demas, numero de tramo desde el final de la cola de via; con el bit 15, ramal y patio
};
static_assert(sizeof(Deck) == 32, "Deck");
enum : uint8_t { DK_CAJON = 3, DK_VIADUCTO = 4, DK_UNA, DK_RAS, DK_CARRETERA, DK_RAMPA, DK_PASARELA };
inline V3 pilar(const Deck& d) { const float t = (float)(d.flags >> 1 & 15) * .1f; return {d.x0 + (d.x1 - d.x0) * t, d.y0 + (d.y1 - d.y0) * t, d.z0 + (d.z1 - d.z0) * t}; }
struct Box { float x0, z0, x1, z1, y0, y1; };    // volumen macizo en los ejes del edificio (la cota, absoluta)
constexpr int kMaxBoxes = 12;
int cajas(const Building& b, Box* o, int max);   // las de una estacion (metro.cpp)
constexpr float kPilarDoble = 2.1f;              // de los dos fustes de un pilar de puente en voladizo, a su centro
struct Hit;
void rayoMetro(V3 o, V3 d, float& far, Hit& h);  // la obra de la estacion en la que se esta: acorta `far` si algo se cruza
bool suelaMetro(float x, float z, float y, float& h);
bool bajoAnden(float x, float z, float y);       // en la via, entre los andenes
bool entreAndenes(float x, float z);             // a la altura de los andenes, donde el viaducto no lleva peto
bool chocaMetro(V3& p, float r, float alto, V3* n, float* dep);
int estacionDe(float x, float z, float margen);
int layout(const Building& b, Box out[kMaxBoxes]);
float floorHeight(Style s);
inline float buildingHeight(const Building& b) { return (float)b.floors * floorHeight(b.style); }
inline bool vivienda(Style s) { return s == Style::Casa || s == Style::Precaria; }

struct Page {                                    // pagina leida de la unidad
  int sector = -1;
  float X = 0, Z = 0, Y = 0;                     // esquina y cota de referencia
  const uint8_t* cell = nullptr;
  const int16_t* height = nullptr;
  const GroundPos* gv = nullptr;
  const GroundUv* uv = nullptr;
  const GroundPart* part = nullptr;
  const uint32_t* partOf = nullptr;              // por trozo
  const uint8_t* idx = nullptr;
  const PNode* node = nullptr;
  const uint16_t* arm = nullptr;
  const PEdge* edge = nullptr;
  const PPt* pt = nullptr;
  const PProp* prop = nullptr;
  const uint16_t* propOf = nullptr;
  const PSpot* spot = nullptr;
  const uint16_t* spotOf = nullptr;
  const PCasa* casa = nullptr;
  const uint16_t *casaOf = nullptr, *bin = nullptr, *binOf = nullptr;   // casaOf: por trozo; bin: por casilla de 39 m, con las que asoman de al lado
  const Deck* deck = nullptr;
  const PLetrero* letrero = nullptr;
  const char* texto = nullptr;
  int nletrero = 0;
  uint16_t conDeck[12] = {};                     // por casilla de 39 m, si hay algun tablero cerca: casi nunca lo hay y se pregunta a cada paso
  int nnode = 0, nedge = 0, npt = 0, nprop = 0, nspot = 0, ncasa = 0, ntodas = 0, ndeck = 0;   // ntodas: con las copias de los sectores vecinos
  bool attach(int sector, int baseY, const uint8_t* blob, uint32_t size);
};
struct Lejana {                                  // lo que se sabe de un sector lejano
  int sector = -1;
  const int16_t* h = nullptr;
  const uint8_t* g = nullptr;
  const PMasa* masa = nullptr;
  const PVia* via = nullptr;                     // avenidas
  int nmasa = 0, nvia = 0;
};
struct Grupo { float x, z, r, y0, y1; uint16_t n; uint16_t muro[3]; };   // las casas de una casilla: donde estan y las que mas tapan (0xFFFF: ninguna)
struct Hit { float t; V3 n; int building; };     // building -1: suelo o tablero
struct Tree { float x, y, z, yaw, scale; uint8_t kind; };

// Lo que se mueve y se pisa: los trenes de la Linea 1 (game/traffic/tren). Responde por los que estan cerca del jugador; los demas no los toca nadie
struct Movil {
  virtual bool suela(float x, float z, float y, float& h) const = 0;               // suelo mas alto por debajo de y + 1
  virtual bool choca(V3& p, float r, float alto, V3* n, float* dep) const = 0;
  virtual void rayo(V3 o, V3 d, float& far, Hit& h) const = 0;
};
extern Movil* movil;                             // nullptr: nada cerca
class Mundo {
 public:
  bool prepare();                                // memoria de las tablas; una vez
  // Paginas presentes: las pone y quita el cargador, desde el hilo del juego
  void put(int slot, const Page& p);
  void drop(int slot);
  void putFar(int slot, const Lejana& l) { far_[slot] = l, farOf_[l.sector] = (int8_t)slot; }
  void dropFar(int slot) { if (far_[slot].sector >= 0) farOf_[far_[slot].sector] = -1; far_[slot] = Lejana{}; }
  uint32_t epoca = 1;                            // cambia cuando cambia el suelo cargado: lo que se recuerde de el deja de valer
  static int sectorId(float x, float z) { const int i = (int)(x / kBigSize), j = (int)(z / kBigSize); return x < 0 || z < 0 || i >= kBigX || j >= kBigZ ? -1 : j * kBigX + i; }
  static int bigOf(int sub) { return (sub / kSectorsX / 4) * kBigX + sub % kSectorsX / 4; }
  static int inBig(int sub) { return (sub / kSectorsX % 4) * 4 + sub % kSectorsX % 4; }
  int pageOf(int sector) const { return sector < 0 ? -1 : pageOf_[sector]; }
  const Page* page(int sector) const { const int p = pageOf(sector); return p < 0 ? nullptr : page_ + p; }
  const Page* sector(int id) const { return page(id); }
  const Page* pageAt(float x, float z) const { return page(sectorId(x, z)); }
  const Page& slot(int p) const { return page_[p]; }
  const Lejana* lejana(int sector) const { return sector < 0 || farOf_[sector] < 0 ? nullptr : far_ + farOf_[sector]; }
  bool loaded(float x, float z) const { return pageOf(sectorId(x, z)) >= 0; }

  uint8_t cell(float x, float z) const {
    const int s = sectorId(x, z);
    if (s < 0) return G_LIMIT;
    const int p = pageOf_[s];
    if (p < 0) return farCell(s, x, z);
    const Page& P = page_[p];
    const int i = (int)((x - P.X) * (1 / kCell)), j = (int)((z - P.Z) * (1 / kCell));
    return P.cell[(j * kSecCells + i) >> 1] >> ((i & 1) * 4) & 15;
  }
  float terrain(float x, float z) const;         // sin bordillos ni tableros
  float farTerrain(float x, float z) const;
  float terrainIn(const Page& p, float x, float z) const;   // con las alturas de esa pagina, aunque el punto quede en su borde o algo fuera
  float raw(int i, int j) const;                 // vertice de altura global, cada 9 m
  float ground(float x, float z, float y, int* deck = nullptr) const;   // superficie pisable mas alta por debajo de y + 1
  V3 normal(float x, float z) const;
  bool collide(V3& p, float r, float h, V3* n = nullptr, float* depth = nullptr) const;
  float tejado(float x, float z, float r) const; // lo mas alto que hay a menos de r, casa por casa; sin nada, el suelo
  bool algoCerca(V3 p, float r) const;           // puede haber algo que empuje a menos de r; ante la duda, si
  bool ray(V3 o, V3 d, float far, Hit* h = nullptr) const;
  static constexpr float kTreeCell = 7.5f;
  bool treeAt(int, int, Tree&) const { return false; }   // en el cerro pelado no crece nada; los arboles de los parques son mobiliario
  static int casaId(int slot, int k) { return slot << 12 | k; }
  Building casa(int id) const;                   // la de ese numero, abierta
  bool hay(int id) const { return id >= 0 && page_[id >> 12].sector >= 0 && (id & 4095) < page_[id >> 12].ntodas; }
  const Grupo* grupo(int slot) const { return grupo_ + slot * kGrupos * kGrupos; }
  static bool onDeck(const Deck& d, float x, float z, float& t, float& side);
  const Deck& deck(int id) const { return page_[id >> 8].deck[id & 255]; }
  template <class F> void decksNear(float x, float z, F f) const {   // f(numero, tablero)
    for (int p = 0; p < kPages; ++p) {
      const Page& P = page_[p];
      if (P.sector < 0 || !P.ndeck || x < P.X - 40 || z < P.Z - 40 || x > P.X + kBigSize + 40 || z > P.Z + kBigSize + 40) continue;
      const int i = (int)clampf((x - P.X) * (1 / 39.f), 0, 11), j = (int)clampf((z - P.Z) * (1 / 39.f), 0, 11);
      if (!(P.conDeck[j] >> i & 1)) continue;
      for (int k = 0; k < P.ndeck; ++k) f(p << 8 | k, P.deck[k]);
    }
  }
  static constexpr float kFar = 39.f;

 private:
  uint8_t farCell(int s, float x, float z) const;
  template <class F> bool cerca(float x0, float z0, float x1, float z1, F f) const;   // f(numero, casa) para las casas de esas casillas, hasta que diga true
  Page page_[kPages];
  Lejana far_[kLejos];
  int8_t *pageOf_ = nullptr, *farOf_ = nullptr;
  Grupo* grupo_ = nullptr;
};
extern Mundo* mundo;
extern const WStation* estaciones;              // las del indice, para las medidas de cada una
extern int numEstaciones;
constexpr uint8_t kPropio = 255;               // Building::sign de un edificio que lleva el letrero de un negocio de verdad (game/world/letreros)
inline float minF2(float a, float b) { return a < b ? a : b; }
inline float maxF2(float a, float b) { return a > b ? a : b; }
inline uint32_t hash(uint32_t a, uint32_t b = 0) {
  uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u;
  h = (h ^ h >> 15) * 2246822519u;
  return h ^ h >> 13;
}
inline float hash01(uint32_t a, uint32_t b = 0) { return (float)(hash(a, b) >> 8) * (1.f / 16777216.f); }
}  // namespace vi
