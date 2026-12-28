#pragma once
// Terreno, edificios y choques del mundo de 14 km2. Los datos llegan en dos partes: el indice, que siempre esta en
// memoria, y los sectores de 468 m, que la tarea de archivos lee y suelta (game/world/streaming). Las mallas no viajan:
// las construye la consola (fachadas.cpp). Con el sector sin cargar se responde con el terreno lejano.
#include <atomic>
#include <cstring>
#include "gp4/gfx.h"
#include "gp4/world_format.h"
namespace vi {
using namespace gp4;
constexpr float kCell = 2.25f, kHc = 9.f, kHeightUnit = 1 / 64.f, kCurb = .16f, kSea = -1.1f;
constexpr int kSecCells = 208, kSecH = 53;       // celdas y vertices de altura por lado de sector

enum Ground : uint8_t {  // superficie de cada celda
  G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_SAND, G_FOREST, G_MARSH, G_RUNWAY, G_COUNT
};
inline bool raised(uint8_t g) { return g >= G_SIDEWALK && g <= G_CONCRETE; }   // sobre el bordillo
inline bool wild(uint8_t g) { return g == G_WILD || g == G_ROCK || g == G_SAND || g == G_FOREST || g == G_MARSH; }
enum class Style : uint8_t {
  Tower, Twin, Octagon, Fins, Cross, Slab, Corner, Deco, Motel, Walkup, Row, House, Bungalow, Villa, Court, Mall, Shops, Hotel, Hospital, Civic, Warehouse, Factory, Tanks,
  Garage, Office, Church, Hangar, Terminal, Control, Stilt, Gas, Lookout, Kiosk, Boatyard, Count
};
struct Building {              // 32 bytes
  float x, z, y;               // centro de la planta y cota de la planta baja
  float c, s;                  // coseno y seno del giro: la fachada principal mira hacia (s, c)
  uint8_t w2, d2, floors;      // ancho de fachada y fondo, en medios metros
  Style style;
  uint8_t zone, sign;          // sign: local abierto al publico, numero + 1
  uint16_t pad;
  uint32_t seed;
  float w() const { return (float)w2 * .5f; }
  float d() const { return (float)d2 * .5f; }
  V3 local(V3 p) const { const float a = p.x - x, b = p.z - z; return {c * a - s * b, p.y, s * a + c * b}; }  // +Z = hacia la calle
  V3 world(V3 p) const { return {x + c * p.x + s * p.z, p.y, z - s * p.x + c * p.z}; }
  V3 turnIn(V3 v) const { return {c * v.x - s * v.z, v.y, s * v.x + c * v.z}; }
  V3 turnOut(V3 v) const { return {c * v.x + s * v.z, v.y, c * v.z - s * v.x}; }
  float radius() const { return sqrtf(w() * w() + d() * d()) * .5f; }
};
static_assert(sizeof(Building) == 32, "Building");
enum GroundMatV : uint8_t { M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_RUNWAY, M_COUNT };
inline bool liftedMat(uint8_t m) { return m >= M_SIDEWALK && m <= M_CONCRETE; }
struct GroundVtx { int16_t x, z, u, v; };        // desde la esquina del sector, 1/64 m; UV * 1024
struct GroundPart {
  uint32_t vofs, iofs;
  uint16_t nv, nt;
  uint8_t mat, wall;                             // wall: muro vertical, vertices por parejas (abajo, arriba)
  uint16_t pad;
};
struct Deck {                                    // tramo recto de autopista, rampa, puente o tunel
  float x0, z0, x1, z1, y0, y1, half;
  uint8_t kind, flags;                           // kind: 0 autopista, 1 tunel, 2 rampa, 3 puente. flags: 1 pilar, 2 sin peto a la izquierda, 4 a la derecha
  uint16_t pad;
};
static_assert(sizeof(Deck) == 32, "Deck");
struct Box { float x0, z0, x1, z1, y0, y1; };    // volumen macizo en los ejes del edificio (la cota, absoluta)
constexpr int kMaxBoxes = 12;
int layout(const Building& b, Box out[kMaxBoxes]);
float floorHeight(Style s);
inline float buildingHeight(const Building& b) { return (float)b.floors * floorHeight(b.style); }

struct Sector {                                  // sector leido de la unidad
  const uint8_t* cell = nullptr;
  const int16_t* height = nullptr;
  const GroundVtx* gv = nullptr;
  const GroundPart* part = nullptr;
  const uint32_t* partOf = nullptr;              // por trozo
  const uint8_t* idx = nullptr;
  bool attach(const uint8_t* blob, uint32_t size);
};
struct Hit { float t; V3 n; int building; };     // building -1: suelo o tablero
struct Tree { float x, y, z, yaw, scale; uint8_t kind; };

class Mundo {
 public:
  // Tras cargar el indice: reparte edificios y tableros en casillas y calcula volumenes. false: falta memoria
  bool prepare(const WHeader* h);
  // Sectores presentes: los pone y quita el cargador, desde el hilo del juego
  void put(int id, const Sector& s) { sec_[id] = s, ++epoca; }
  void drop(int id) { sec_[id] = Sector{}, ++epoca; }
  uint32_t epoca = 1;                            // cambia cuando cambia el suelo cargado: lo que se recuerde de el deja de valer
  const Sector* sector(int id) const { return sec_[id].cell ? sec_ + id : nullptr; }
  static int sectorId(float x, float z) { const int i = (int)(x / kBigSize), j = (int)(z / kBigSize); return x < 0 || z < 0 || i >= kBigX || j >= kBigX ? -1 : j * kBigX + i; }
  bool loaded(float x, float z) const { const int s = sectorId(x, z); return s >= 0 && sec_[s].cell; }

  uint8_t cell(float x, float z) const {
    const int s = sectorId(x, z);
    if (s < 0) return G_ROCK;
    if (!sec_[s].cell) return farm_[(int)(z / kFar) * kFarN + (int)(x / kFar)];
    const int i = (int)((x - (float)(s % kBigX) * kBigSize) * (1 / kCell)), j = (int)((z - (float)(s / kBigX) * kBigSize) * (1 / kCell));
    return sec_[s].cell[(j * kSecCells + i) >> 1] >> ((i & 1) * 4) & 15;
  }
  float terrain(float x, float z) const;         // sin bordillos ni tableros
  float farTerrain(float x, float z) const;
  float raw(int i, int j) const;                 // vertice de altura global; el bit bajo dice si va hundido bajo una carretera
  bool sunk(int i, int j) const;
  float ground(float x, float z, float y, int* deck = nullptr) const;   // superficie pisable mas alta por debajo de y + 1
  V3 normal(float x, float z) const;
  bool collide(V3& p, float r, float h, V3* n = nullptr, float* depth = nullptr) const;
  bool algoCerca(V3 p, float r) const;           // puede haber algo que empuje a menos de r (edificio, muro, roca o bosque); ante la duda, si
  bool ray(V3 o, V3 d, float far, Hit* h = nullptr) const;
  // Arboles del bosque: salen de la posicion, no ocupan sitio en el archivo
  static constexpr float kTreeCell = 7.5f;
  bool treeAt(int i, int j, Tree& t) const;      // casilla de 7,5 m; false: claro
  const Box* boxes(int b, int& n) const { return n = (int)(boxOf_[b + 1] - boxOf_[b]), box_ + boxOf_[b]; }
  static constexpr int kBin = 39, kBins = 96;    // casillas para choques y vision
  const uint16_t* bin(int i, int j, int& n) const { return pick(binOf_, bin_, i, j, n); }
  const uint16_t* decks(float x, float z, int& n) const { return pick(deckOf_, deckBin_, (int)floorf(x / kBin), (int)floorf(z / kBin), n); }
  static bool onDeck(const Deck& d, float x, float z, float& t, float& side);

  const Building* bld = nullptr;
  const uint32_t* bldOf = nullptr;               // por trozo
  const Deck* deck = nullptr;
  int nbld = 0, ndeck = 0;
  static constexpr int kFarN = 96;
  static constexpr float kFar = 39.f;
  const int16_t* farh_ = nullptr;
  const uint8_t* farm_ = nullptr;
  uint32_t bytes = 0;

 private:
  static const uint16_t* pick(const uint32_t* of, const uint16_t* list, int i, int j, int& n) {
    if ((unsigned)i >= kBins || (unsigned)j >= kBins) return n = 0, list;
    const int k = j * kBins + i;
    return n = (int)(of[k + 1] - of[k]), list + of[k];
  }
  Sector sec_[kBig];
  uint32_t* boxOf_ = nullptr;
  Box* box_ = nullptr;
  uint32_t *binOf_ = nullptr, *deckOf_ = nullptr;
  uint16_t *bin_ = nullptr, *deckBin_ = nullptr;
};
extern Mundo* mundo;
inline float minF2(float a, float b) { return a < b ? a : b; }
inline float maxF2(float a, float b) { return a > b ? a : b; }
inline uint32_t hash(uint32_t a, uint32_t b = 0) {
  uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u;
  h = (h ^ h >> 15) * 2246822519u;
  return h ^ h >> 13;
}
inline float hash01(uint32_t a, uint32_t b = 0) { return (float)(hash(a, b) >> 8) * (1.f / 16777216.f); }
}  // namespace vi
