#pragma once
// La ciudad: 2048 x 2048 m, 2000 x 2000 jugables. Trazado organico: calles curvas, manzanas de forma libre
// y edificios girados segun su calle. Aqui solo hay datos compactos: las mallas se construyen en la
// consola al acercarse (architecture.cpp, scene.cpp), asi que recorrer el mapa no lee la unidad USB.
// La escribe herramientas/gen_ciudad.py y la revisa herramientas/auditar.cpp con este mismo codigo.
#include "nr.h"
namespace nr {
constexpr int kCell = 2, kGrid = 1024, kSector = 128, kSectors = 16, kNumSectors = kSectors * kSectors;
constexpr float kWorld = 2048, kEdge = 24;     // el borde jugable empieza a 24 m
constexpr int kHeightGrid = 257;               // un vertice cada 8 m
constexpr float kHeightUnit = 1 / 64.f, kCurb = .16f;

enum class District : uint8_t { NeoCentral, CrystalHeights, RedDistrict, Industrial, BlackMountains, Corporate, Count };
extern const char* const kDistrictName[(int)District::Count];

enum Ground : uint8_t {  // superficie de cada celda
  G_WILD, G_ROCK, G_ROAD, G_CROSS, G_SIDEWALK, G_PLAZA, G_PARK, G_YARD, G_CONCRETE, G_WATER, G_BUILDING, G_RURAL, G_COUNT
};
inline bool raised(uint8_t g) { return g >= G_SIDEWALK && g <= G_CONCRETE; }           // sobre el bordillo
inline bool walkable(uint8_t g) { return g != G_WATER && g != G_BUILDING && g != G_ROCK; }
inline bool drivable(uint8_t g) { return g == G_ROAD || g == G_CROSS || g == G_RURAL; }

enum class Style : uint8_t {
  Setback, Twin, Ziggurat, Octagon, Fins, Cross, Arcology,            // rascacielos
  Slab, Corner, Capsule, Tenement,                                    // viviendas
  Row, House, Villa, Court, Classic,                                  // casas y mansiones
  Mall, Shops, Hotel, Hospital, Civic,                                // servicios
  Warehouse, Factory, Tanks, Garage, Campus, DataCenter, Observatory, Kiosk, Count
};
struct Building {              // 32 bytes
  float x, z, y;               // centro de la planta y cota de la planta baja
  float c, s;                  // coseno y seno del giro: la fachada principal mira hacia (s, c)
  uint8_t w2, d2, floors;      // ancho de fachada y fondo, en medios metros
  Style style;
  uint8_t district, room;      // room: Room
  uint16_t name;
  uint32_t seed;
  float w() const { return w2 * .5f; }
  float d() const { return d2 * .5f; }
  V3 local(V3 p) const { const float a = p.x - x, b = p.z - z; return {c * a - s * b, p.y, s * a + c * b}; }  // +Z = hacia la calle
  V3 world(V3 p) const { return {x + c * p.x + s * p.z, p.y, z - s * p.x + c * p.z}; }
  V3 turnIn(V3 v) const { return {c * v.x - s * v.z, v.y, s * v.x + c * v.z}; }
  V3 turnOut(V3 v) const { return {c * v.x + s * v.z, v.y, c * v.z - s * v.x}; }
  float yaw() const { return atan2f(s, c); }
  float radius() const { return sqrtf(w() * w() + d() * d()) * .5f; }
};
enum Room : uint8_t { ROOM_NONE, ROOM_STORE, ROOM_ARMORY, ROOM_GARAGE, ROOM_WAREHOUSE, ROOM_LOBBY, ROOM_CLINIC, ROOM_BAR };
extern const char* const kRoomName[8];
enum GroundMat : uint8_t { M_STREET, M_AVENUE, M_ASPHALT, M_CROSSWALK, M_SIDEWALK, M_PLAZA, M_PARK, M_YARD, M_CONCRETE, M_RURAL, M_CURB, M_QUAY, M_PARAPET, M_COUNT };
inline bool liftedMat(uint8_t m) { return m >= M_SIDEWALK && m <= M_CONCRETE; }
struct GroundVtx { uint16_t x, z; int16_t u, v; };  // 1/32 m; UV * 1024
struct GroundPart {            // grupo de triangulos de suelo con un material, dentro de un sector
  uint32_t vofs, iofs;
  uint16_t nv, nt;
  uint8_t mat, wall;           // wall: muro vertical, vertices por parejas (abajo, arriba)
  uint16_t pad;
};
struct Node { float x, y, z; uint16_t firstArm; uint8_t narms, signal; float r; };
struct Edge {                  // tramo de calle entre dos cruces; firstPt en puntos
  uint16_t a, b, firstPt, npt;
  float len, half;             // longitud y media calzada
  uint8_t lanes, cls;          // carriles por sentido; Road
  uint16_t name;
};
enum Road : uint8_t { R_STREET, R_AVENUE, R_HIGHWAY, R_RURAL, R_TUNNEL };
// Centro del carril `l` (0 = el de dentro), medido desde el eje. El trafico va por la derecha de la marcha.
inline float laneOffset(const Edge& e, int l) { return e.half > 12 ? e.half - 5.6f + l * 3.4f : e.cls == R_HIGHWAY ? 1.7f + l * 2.9f : e.lanes > 1 ? 1.9f + l * 3.3f : e.cls == R_RURAL || e.cls == R_TUNNEL ? 1.9f : 1.7f; }
struct Point { float x, y, z, s; };
struct Deck {                  // tramo recto de tablero elevado o de tunel; encadenados hacen la curva
  float x0, z0, x1, z1, y0, y1, half;
  uint8_t kind, pillar;        // kind: 0 viaducto, 1 tunel. pillar: hay un pilar en (x0, z0)
  uint16_t pad;
};
struct Prop { uint16_t x, z; uint8_t kind, yaw, scale, variant; };  // 1/32 m; yaw 256 = vuelta; scale 64 = 1
struct Spot { float x, y, z, yaw; uint16_t kind, arg; };            // aparcamiento, puerta, caja de equipo...
enum SpotKind : uint16_t { SPOT_PARK, SPOT_DOOR, SPOT_CRATE, SPOT_POI, SPOT_TERMINAL };
enum CitySection { CS_CELL, CS_HEIGHT, CS_BLD, CS_GVTX, CS_GIDX, CS_GPART, CS_GPARTOF, CS_NODE, CS_ARM, CS_EDGE, CS_PT, CS_NEXT, CS_DECK, CS_PROP, CS_PROPOF, CS_SPOT, CS_DISTRICT, CS_TEXT, CS_COUNT };
struct CityHeader {
  uint32_t magic, version, size, crc;
  struct { uint32_t ofs, n; } sec[CS_COUNT];
};
constexpr uint32_t kCityMagic = 0x3143524E, kCityVersion = 4;  // "NRC1"

struct Box { float x0, z0, x1, z1, y0, y1; };  // volumen macizo, en el espacio del edificio (la cota, absoluta)
struct Hit { float t; V3 n; int building; };   // t: metros; building -1 = suelo o tablero

class City {
 public:
  const char* load(const char* path);          // nullptr si todo esta bien
  const char* attach(uint8_t* blob, size_t n); // la herramienta de PC comprueba lo que acaba de escribir
  // Consultas
  uint8_t cellAt(int i, int j) const { return (unsigned)i < kGrid && (unsigned)j < kGrid ? cell_[(j * kGrid + i) >> 1] >> ((i & 1) * 4) & 15 : (uint8_t)G_ROCK; }
  uint8_t cell(float x, float z) const { return cellAt((int)x >> 1, (int)z >> 1); }
  float terrain(float x, float z) const;       // terreno, sin bordillos ni tableros
  float ground(float x, float z, float y) const;                 // superficie pisable mas alta por debajo de y + 1
  float ground(V3 p) const { return ground(p.x, p.z, p.y); }
  V3 normal(float x, float z) const;
  District district(float x, float z) const { const int i = (int)x >> 5, j = (int)z >> 5; return (unsigned)i < 64 && (unsigned)j < 64 ? (District)dist_[j * 64 + i] : District::BlackMountains; }
  bool inside(float x, float z) const { return x > kEdge && z > kEdge && x < kWorld - kEdge && z < kWorld - kEdge; }
  // Choque de un cilindro vertical con edificios, pilares y tuneles. Corrige p y devuelve si ha tocado algo.
  bool collide(V3& p, float r, float h, V3* n = nullptr) const;
  bool blocked(float x, float z, float y, float r) const;
  // Rayo contra edificios, suelo y tableros. `far` en metros.
  bool ray(V3 o, V3 d, float far, Hit* h = nullptr) const;
  bool sees(V3 a, V3 b) const { const V3 d = b - a; const float l = len(d); return l < .1f || !ray(a, d * (1 / l), l - .05f); }
  // Red de calles
  int nextHop(int from, int to) const { return next_[from * nNode + to]; }  // brazo que hay que tomar, 255 = nada
  int nearestNode(float x, float z) const;
  int nearestEdge(V3 p, float* s = nullptr, float* d = nullptr) const;       // tramo mas cercano y a que altura de el
  Point at(const Edge& e, float s, float* yaw = nullptr) const;              // punto a `s` metros del inicio
  struct Arm { uint16_t edge; uint8_t end, pad; };                           // end 0: el tramo nace en este cruce
  const Arm& arm(const Node& n, int i) const { return arm_[n.firstArm + i]; }
  int other(int edge, int node) const { return edge_[edge].a == node ? edge_[edge].b : edge_[edge].a; }
  const char* text(uint32_t o) const { return text_ + o; }
  // Volumenes de cada edificio (compartidos por mallas, choques, vision y ocultacion)
  const Box* boxes(int b, int& n) const { n = boxOf_[b + 1] - boxOf_[b]; return box_ + boxOf_[b]; }
  // Edificios que tocan una casilla de 32 m
  static constexpr int kBin = 32, kBins = 64;
  const uint16_t* bin(int i, int j, int& n) const {
    if ((unsigned)i >= kBins || (unsigned)j >= kBins) return n = 0, bin_;
    const int k = j * kBins + i;
    return n = binOf_[k + 1] - binOf_[k], bin_ + binOf_[k];
  }

  const uint16_t* decks(float x, float z, int& n) const {  // tableros que pasan por la casilla de 32 m
    const int i = (int)x >> 5, j = (int)z >> 5, k = j * kBins + i;
    if ((unsigned)i >= kBins || (unsigned)j >= kBins) return n = 0, deckBin_;
    return n = deckOf_[k + 1] - deckOf_[k], deckBin_ + deckOf_[k];
  }
  static bool onDeck(const Deck& d, float x, float z, float& t, float& side);  // t 0..1 a lo largo; side: distancia lateral

  int nBld = 0, nNode = 0, nEdge = 0, nDeck = 0, nSpot = 0, nPart = 0, nProp = 0;
  uint8_t *cell_ = nullptr, *dist_ = nullptr;  // superficies, dos celdas por byte; distritos, casillas de 32 m
  int16_t* height_ = nullptr;
  Building* bld_ = nullptr;
  GroundVtx* gv_ = nullptr;
  uint8_t* gi_ = nullptr;
  GroundPart* part_ = nullptr;
  uint32_t* partOf_ = nullptr;   // por sector
  Node* node_ = nullptr;
  Arm* arm_ = nullptr;
  Edge* edge_ = nullptr;
  Point* pt_ = nullptr;
  uint8_t* next_ = nullptr;
  Deck* deck_ = nullptr;
  Prop* prop_ = nullptr;
  uint32_t* propOf_ = nullptr;
  Spot* spot_ = nullptr;
  char* text_ = nullptr;
  uint32_t bytes = 0;

 private:
  bool prepare();
  uint32_t* boxOf_ = nullptr;
  Box* box_ = nullptr;
  uint32_t *binOf_ = nullptr, *deckOf_ = nullptr;
  uint16_t *bin_ = nullptr, *deckBin_ = nullptr;
};
extern City* city;
// Volumenes macizos de un edificio en su propio espacio (x a lo ancho, +z hacia la calle). Como mucho kMaxBoxes.
constexpr int kMaxBoxes = 14;
int layout(const Building& b, Box out[kMaxBoxes]);
float buildingHeight(const Building& b);
}  // namespace nr
