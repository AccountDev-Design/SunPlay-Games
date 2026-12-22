#pragma once
// Consultas fisicas contra los sectores cargados: suelo, paredes y linea de vision.
#include "game/world/streaming.h"
namespace gp4 {
struct GroundHit {
  float y = 0;
  V3 n{0, 1, 0};
  uint8_t mat = GM_ASPHALT;
};
class Collision {
 public:
  void begin(const WorldData* w, const Streamer* s) { w_ = w, s_ = s; }
  // Suelo mas alto que no supere yMax. false: sin suelo o sector aun sin cargar.
  bool ground(float x, float z, float yMax, GroundHit& h) const;
  bool loaded(float x, float z) const;
  // Saca un circulo de los obstaculos (edificios, muros, troncos). Devuelve true si toco algo;
  // `n` es la normal de la pared mas profunda.
  bool push(V3& p, float r, float height, V3* n = nullptr, bool props = true) const;
  // Fraccion libre del segmento a->b (1 = despejado). Para la camara y la vista de los conductores.
  float ray(V3 a, V3 b, float pad = 0) const;
  bool water(float x, float z, float y) const;  // el agua mas cercana cubre ese punto

  // Interior activo: sustituye al mundo mientras se esta dentro.
  struct Room {
    const WInteriorData* d = nullptr;
    const InteriorBox* box = nullptr;
    const InteriorSpot* spot = nullptr;
  } room;
  void setRoom(const Assets* a);  // nullptr = volver al exterior

 private:
  struct Sec {
    const WSectorData* d;
    const uint8_t* b;
    float x0, z0;
    int id;
  };
  bool sec(int s, Sec& o) const;
  template <class F>
  void around(float x, float z, F f) const;  // hasta 4 sectores vecinos
  const WorldData* w_ = nullptr;
  const Streamer* s_ = nullptr;
};
float propRadius(int kind);  // obstaculo: 0 = se atraviesa
}  // namespace gp4
