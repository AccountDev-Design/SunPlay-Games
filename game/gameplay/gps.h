#pragma once
// GPS: ruta por la red de calles hasta un destino, siguiente giro y distancia.
#include "game/traffic/traffic.h"
namespace gp4 {
class Gps {
 public:
  static constexpr int kMaxLine = 700;
  struct Pt {
    float x, z;
  };
  bool begin(Traffic* t);
  void set(V3 to, const char* name);
  void clear() { on = false, n = 0, name = ""; }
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
  int plans = 0;
  int goalDir() const { return npath_ ? path_[npath_ - 1] & 1 : -1; }  // sentido en que se llega

 private:
  void plan(V3 p, float heading, bool driving);
  Traffic* t_ = nullptr;
  uint16_t path_[RoutePlanner::kMaxPath], alt_[RoutePlanner::kMaxPath];
  int npath_ = 0;
  bool drove_ = false;
  float wait_ = 0, off_ = 0;
};
}  // namespace gp4
