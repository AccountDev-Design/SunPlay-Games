#pragma once
// GPS: ruta hasta un destino en cualquier punto de la ciudad, siguiente giro y distancia. La busqueda va por dos redes cosidas: calle a calle dentro de las hojas
// del indice que estan cargadas (las de alrededor y las del destino, que se piden al marcarlo) y por la red principal en lo que queda en medio. El calculo se
// reparte entre imagenes, 500 cruces cada vez: una ruta de punta a punta nunca se nota. Al acercarse, lo que era principal se vuelve a calcular con detalle.
#include "game/traffic/traffic.h"
namespace gp4 {
class Gps {
 public:
  static constexpr int kMaxLine = 500;
  struct Pt {
    float x, z;
  };
  bool begin(Traffic* t);
  void set(V3 to, const char* name);
  void clear();
  void update(float dt, V3 p, float heading, bool driving);
  bool on = false;
  V3 to;
  const char* name = "";
  Pt* line = nullptr;       // del jugador al destino
  int n = 0, first = 0;     // `first`: punto por el que va
  float meters = 0;         // lo que queda
  int turn = 0;             // -1 derecha, +1 izquierda, 0 recto, 2 llegada, 3 dar la vuelta
  float turnIn = 0;         // metros hasta el giro
  const char* turnStreet = "";
  int plans = 0, expanded = 0;
  int goalDir() const;      // sentido en que se llega a la calle del destino: 0, 1, o -1 si aun no se sabe
  bool ready() const { return n >= 2 && !busca_; }
  void para(int quien) { quien_ = quien; }        // con que nombre pide las hojas del destino (WorldData::Q_...)
  bool lejana() const { return lejana_; }         // parte de la ruta va por la red principal, sin detalle aun

 private:
  static constexpr int kHeap = 6000;
  static constexpr float kMeta = 500, kPasillo = 6500;   // alrededor del destino, calle a calle; y si no esta mas lejos que esto, todo el camino
  void suelta() { if (busca_ && turno_ == mia_) turno_ = nullptr; busca_ = false; }
  const Gps* mia_ = nullptr;
  void start(V3 p, float heading, bool driving, bool sigue = false);   // sigue: se afina la ruta que ya se lleva, desde un punto de ella algo mas adelante
  void pide(V3 p);
  bool step(int budget);    // true: ha terminado, con ruta o sin ella
  bool otraSalida();
  void finish();
  void push(int node, uint32_t f);
  int otro(int u, uint32_t e) const;              // el cruce del otro extremo de ese tramo
  int puntos(int u, uint32_t e, Pt* out, int max, uint32_t& nombre) const;   // los del medio de un tramo, yendo hacia el cruce u; y como se llama la calle
  const char* calle(uint32_t nombre) const;
  void mira(int u, int v, uint32_t e, uint32_t c, float tx, float tz);
  Traffic* t_ = nullptr;
  const WorldData* w_ = nullptr;
  // Las tablas de la busqueda son de todos: busca uno cada vez
  static inline uint16_t* cost_ = nullptr;                        // en unidades de unidad_ decimas de segundo
  uint32_t unidad_ = 1;
  static inline uint32_t* prev_ = nullptr;                        // tramo por el que se llego: hueco de hoja << 24 | tramo, o kMain | tramo de la red principal
  static inline uint8_t* done_ = nullptr;
  static inline const Gps* turno_ = nullptr;
  static constexpr uint32_t kMain = 0x80000000u, kNada = 0xFFFFFFFFu;
  uint32_t name_[kMaxLine];                         // calle de cada trozo de la linea: 0, texto de la raiz, o kMain | hoja << 16 | calle
  int quien_ = WorldData::Q_GPS;
  bool lejana_ = false;
  uint32_t vuelta_ = 0;                             // hojas con las que se empezo a buscar
  int cerca_ = -1;                                  // el cruce alcanzado mas cercano al destino, por si no hay camino entero
  float cercaD_ = 0;
  static constexpr int kCabo = 24;
  Pt cabo_[kCabo];                                  // al afinar: de donde se esta al punto del que sale la busqueda
  uint32_t caboN_[kCabo];
  int ncabo_ = 0, salidas_ = 0;
  uint32_t corte_ = 0;                              // hojas que habia cuando se hizo la ruta: si llegan las que faltaban, se rehace
  struct Item { uint16_t f, node; };
  static inline Item* heap_ = nullptr;
  int nheap_ = 0, goal_ = -1, from_ = -1;
  V3 meta_{-1, 0, -1};                           // el destino para el que se busco goal_
  bool busca_ = false, drove_ = false, recta_ = false;
  V3 at_;
  float wait_ = 0, off_ = 0, espera_ = 0;
};
}  // namespace gp4
