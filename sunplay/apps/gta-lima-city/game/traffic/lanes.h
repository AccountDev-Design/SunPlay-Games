#pragma once
// Carriles y rutas sobre la red de calles. Un carril se identifica con un entero:
//   tramo*4 + sentido*2 + indice   (sentido 0: de a hacia b; indice 0: junto al eje)
#include "game/world/world_data.h"
namespace gp4 {
using Lane = int16_t;
struct Curve {  // recorrido dentro de un cruce
  V3 p[4];
  float len = 0;
  V3 at(float s, V3* dir = nullptr) const;
  void set(V3 a, V3 da, V3 b, V3 db);
};
class Lanes {
 public:
  bool begin(const WorldData* w);
  void refresh();                                  // tras poner o quitar una pagina
  static Lane make(int e, int dir, int i) { return (Lane)(e * 4 + dir * 2 + i); }
  static int edge(Lane l) { return l >> 2; }
  static int dir(Lane l) { return l >> 1 & 1; }
  static int idx(Lane l) { return l & 1; }
  const WEdge& E(Lane l) const { return w->edge[edge(l)]; }
  int endNode(Lane l) const { return dir(l) ? E(l).a : E(l).b; }
  int startNode(Lane l) const { return dir(l) ? E(l).b : E(l).a; }
  float length(Lane l) const { return len_[edge(l)]; }      // entre los dos cruces
  float stopAt(Lane l) const { return stop_[edge(l) * 2 + dir(l)]; }  // linea de detencion
  float offset(Lane l) const { return offset(E(l), idx(l)); }
  static float offset(const WEdge& e, int i);
  V3 at(Lane l, float s, float lat, V3* dir = nullptr) const;  // s desde el inicio del carril
  void curve(Lane from, Lane to, Curve& c) const;
  int armOf(int node, int e, int end) const;       // posicion del tramo entre los brazos del cruce
  // La calle que sigue doblando la esquina por ese lado, sin pisar la calzada. `out`: 1 o -1, lado de la acera visto saliendo del cruce.
  // Los brazos de un cruce no estan guardados en orden de giro: hay que mirar hacia donde sale cada uno
  int around(int node, int arm, int out) const;
  int outgoing(Lane l, Lane* out, int max) const;  // carriles a los que se puede seguir
  float turn(Lane from, Lane to) const;            // giro en radianes: + izquierda, - derecha
  // Punto mas cercano de la red. Devuelve el carril de ese lado, o -1. La altura decide entre la autopista y la calle de debajo.
  Lane nearest(V3 p, float maxD, float* s = nullptr) const;
  const WorldData* w = nullptr;

 private:
  float *len_ = nullptr, *stop_ = nullptr;
};
// Busqueda de camino (A*) por la red. Memoria fija; una consulta cada vez.
class RoutePlanner {
 public:
  static constexpr int kMaxPath = 220;
  bool begin(const Lanes* l);
  void refresh() { for (int u = 0; u < n_; ++u) link_[u].to[0] = kStale; }   // las salidas se vuelven a calcular la primera vez que hacen falta
  // De un carril a un punto de otro tramo. Rellena `out` con tramo*2+sentido, incluido el inicial.
  // `freeStart`: se puede salir en cualquiera de los dos sentidos (GPS a pie o parado).
  // `toDir`: sentido obligado de llegada (-1 = cualquiera).
  int find(Lane from, float s, int toEdge, float toS, bool freeStart, uint16_t* out, int max, float* meters = nullptr, int toDir = -1);
  void penalize(int edge, float seconds);  // atasco: las rutas nuevas lo evitan un rato
  void decay(float dt);

 private:
  const Lanes* l_ = nullptr;
  float *cost_ = nullptr, *jam_ = nullptr, (*end_)[2] = nullptr;
  int16_t* prev_ = nullptr;
  uint8_t* done_ = nullptr;
  static constexpr int kOut = 7, kHeap = 5000;   // cruces de hasta ocho calles
  static constexpr int16_t kStale = -2;
  void link(int u);
  struct Link {
    int16_t to[kOut];
    int8_t turn[kOut];  // giro * 40
  }* link_ = nullptr;    // salidas de cada tramo+sentido, calculadas al empezar
  struct Item {
    float c;
    int16_t u;
  }* heap_ = nullptr;
  int n_ = 0;
};
}  // namespace gp4
