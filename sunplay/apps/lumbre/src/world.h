#pragma once
// El valle en memoria: lo que siempre esta (relieve, paso, luces, puertas, sitios) y los sectores que se leen de la
// unidad al acercarse. Tambien responde a las preguntas de los demas: donde esta el suelo, que estorba, que se ve, por
// donde se va y cuanta luz hay.
#include "extra.h"
#include "lb.h"
#include "mapdata.h"
namespace lb {
struct Door { DoorDef def; float open = 0, want = 0; uint8_t state = 0; bool moving = false; V3 c; };   // open 0..1
struct LampState { LampDef def; bool on; float glow; float flicker; };
struct SectorData {                                // un sector leido
  uint8_t* mem = nullptr;
  const SectorHead* h = nullptr;
  const SMesh* mesh = nullptr;
  const Inst* inst = nullptr;
  const Collider* col = nullptr;
  Mesh* m = nullptr;                               // una por SMesh
  Mesh ground[2];                                  // relieve de 2 y de 4 m
};
struct Path {                                      // camino en uso, y el siguiente mientras se calcula
  V3 p[48];
  int n = 0, at = 0;
  bool ok = false;
  std::atomic<uint8_t> state{0};                   // 0 nada, 1 pedido, 2 listo para recoger
  V3 from, to, next[48];
  int nextN = 0;
  Path() = default;
  Path(const Path& o) { *this = o; }
  Path& operator=(const Path& o) { n = o.n, at = o.at, ok = o.ok; memcpy(p, o.p, sizeof p); return *this; }   // no copia peticiones
  bool take() { if (state.load(std::memory_order_acquire) != 2) return false; n = nextN, at = 0, ok = n > 0; memcpy(p, next, sizeof p); state.store(0, std::memory_order_release); return true; }
};
class World {
 public:
  const char* begin();
  // Tarea de fondo: lee o suelta un sector. false: nada pendiente
  bool stream();
  void focus(V3 eye, V3 at, float radius);          // desde donde se mira: que sectores hacen falta
  bool ready(V3 p, float r) const;                 // estan cargados los sectores a esa distancia?
  bool loaded(V3 p) const { const int i = (int)(p.x / kSecM), j = (int)(p.z / kSecM); return i >= 0 && j >= 0 && i < kSec && j < kSec && sector(j * kSec + i); }
  bool failed() const { return fail_; }             // la unidad no responde
  void retry() { fail_ = false; }
  // ---- Suelo y choques ----
  float terrain(float x, float z) const;
  float floor(float x, float z, float y) const;     // el piso mas alto que se puede pisar desde la altura y
  bool slide(V3& p, float r, float h, float step = .45f) const;     // saca un cilindro de lo que toque; devuelve si toco algo
  float ray(V3 a, V3 b, float r, bool ceilings = true) const;       // fraccion libre 0..1 de a hacia b
  bool sees(V3 a, V3 b) const { return ray(a, b, .02f, false) > .99f; }
  // ---- Paso ----
  bool walkable(float x, float z) const { const int i = (int)(x * 2), j = (int)(z * 2); return i >= 0 && j >= 0 && i < kNav && j < kNav && (nav_[(j * kNav + i) >> 3] >> (i & 7) & 1); }
  bool nearest(V3& p, float r) const;               // lleva p a la casilla de paso mas cercana
  void ask(Path& p, V3 a, V3 b);                    // pide un camino; se recoge con Path::take()
  bool solve();                                    // tarea de fondo: resuelve una peticion
  bool route(V3 a, V3 b, Path& out);                // el calculo (hasta 190 m). Solo desde la tarea de fondo, o en pruebas
  // ---- Luz ----
  float lightAt(V3 p) const;                        // de las lamparas encendidas, 0..1
  bool safeAt(V3 p, float* how = nullptr) const { const float l = lightAt(p); if (how) *how = l; return l > .30f; }
  void group(int g, bool on) { for (int i = 0; i < nlamp; ++i) if (lamp[i].def.group == g) lamp[i].on = on; }
  // ---- Sitios por nombre ----
  const Place* place(uint32_t hash) const;
  const Place* place(const char* n) const { return place(nameHash(n)); }
  int doorOf(uint32_t hash) const;
  int lampOf(uint32_t hash) const;
  int buildingAt(V3 p, float grow = 0) const;       // edificio con interior en que se esta, o -1
  void setDoor(int i, int state, bool now = false);  // 0 cerrada, 1 abierta, 2 con llave
  void frame(float dt);
  void tick() { ++tick_; }                          // empieza una imagen: lo soltado hace tres ya no lo dibuja nadie
  // Datos
  MapHead* head = nullptr;
  uint8_t* res = nullptr;
  const int16_t* height = nullptr;
  const uint8_t *ground = nullptr, *light = nullptr;
  const Place* places = nullptr;
  const BuildingDef* building = nullptr;
  const SMesh* farMesh = nullptr;
  const uint32_t* treeAt = nullptr;
  const FarTree* tree = nullptr;
  Mesh* far = nullptr;
  Mesh *hills = nullptr, *hillsFar = nullptr;       // relieve de 8 y de 16 m de todos los sectores
  int nplace = 0, nbuilding = 0, nfar = 0, ndoor = 0, nlamp = 0;
  Door* door = nullptr;
  LampState* lamp = nullptr;
  const SectorData* sector(int s) const { const int k = slot_[s]; return k >= 0 && pool_[k].state.load(std::memory_order_acquire) == 2 ? &pool_[k].d : nullptr; }
  struct Stats { Shared<int> loaded, wanted, reads; Shared<uint32_t> bytes, ram; Shared<float> worstMs; } stats;   // las escribe la tarea de fondo
  const MatRef* mats = nullptr;                     // materiales del suelo, del paquete comun

 private:
  struct Hold { std::atomic<uint8_t> state{0}; int16_t s = -1; uint32_t left = 0; SectorData d; };   // 0 libre, 1 leyendo, 2 listo, 3 soltando; left: imagen en que se solto
  static constexpr int kPool = 100;
  Hold* pool_ = nullptr;
  Shared<int16_t> slot_[kSectors];
  Shared<uint32_t> tick_;                           // imagenes empezadas
  float dist_[kSectors];
  std::atomic<bool> fail_{false};
  uint8_t* nav_ = nullptr;
  uint8_t* pack_ = nullptr;
  uint32_t maxPack_ = 0;
  Shared<float> eyeX_, eyeZ_, atX_, atZ_;           // los escribe el juego y los lee la tarea de fondo
  Shared<float> radius_ = 100;
  bool load(Hold& h, int s);
  void buildGround(SectorData& d, int s);
  void navDoor(const Door& d, bool pass);
  template <class F> void near(float x, float z, float r, F f) const;
  // Busqueda de camino
  struct Node { uint16_t g; uint8_t from, state; };
  Node* node_ = nullptr;
  V3* raw_ = nullptr;
  uint32_t* heap_ = nullptr;
  std::atomic<Path*> queue_[12] = {};
  Path found_;
};
extern World* world;
Mesh makeMesh(const SMesh& s, const PVtx* v, const uint8_t* idx, const Cluster* cl);
}  // namespace lb
