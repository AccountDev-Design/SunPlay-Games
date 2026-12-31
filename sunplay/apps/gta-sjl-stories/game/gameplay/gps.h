#pragma once
// GPS: ruta por toda la red del distrito (17.000 cruces) hasta un destino, siguiente giro y distancia. Las calles con detalle solo estan cargadas a 300 m
// del jugador, asi que las rutas se calculan sobre el grafo del indice: cruces, largos, nombres y sentidos. El calculo se reparte entre imagenes, 500
// cruces cada vez: una ruta de punta a punta tarda menos de un segundo y nunca se nota.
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
  void clear() { on = false, n = 0, name = "", suelta(); }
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

 private:
  static constexpr int kHeap = 6000;
  void suelta() { if (busca_ && turno_ == mia_) turno_ = nullptr; busca_ = false; }
  const Gps* mia_ = nullptr;
  void start(V3 p, float heading, bool driving);
  bool step(int budget);    // true: ha terminado, con ruta o sin ella
  void finish();
  void push(int node, uint32_t f);
  int codos(int e, bool vuelta, Pt out[2]) const;   // los codos de un tramo curvo, en el sentido en que se recorre: 0, 1 o 2
  Traffic* t_ = nullptr;
  const WorldData* w_ = nullptr;
  // Las tablas de la busqueda son de todos: busca uno cada vez
  static inline uint16_t *first_ = nullptr, *adj_ = nullptr;      // tramos de cada cruce
  static inline uint16_t *cost_ = nullptr, *prev_ = nullptr;      // decimas de segundo; tramo por el que se llego
  static inline uint8_t* done_ = nullptr;
  static inline const Gps* turno_ = nullptr;
  uint16_t name_[kMaxLine];                         // calle de cada trozo de la linea
  struct Item { uint16_t f, node; };
  static inline Item* heap_ = nullptr;
  int nheap_ = 0, goal_ = -1, from_ = -1;
  V3 meta_{-1, 0, -1};                           // el destino para el que se busco goal_
  bool busca_ = false, drove_ = false, recta_ = false;
  V3 at_;
  float wait_ = 0, off_ = 0;
};
}  // namespace gp4
