#pragma once
// Consultas fisicas de la jugabilidad: suelo, paredes y linea de vision. Las del mundo las responde vi::Mundo; dentro de
// un local manda la sala.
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
  // Suelo mas alto que no supere yMax. false: sector aun sin cargar.
  bool ground(float x, float z, float yMax, GroundHit& h) const;
  bool loaded(float x, float z) const { return room.d || vi::mundo->loaded(x, z); }
  // Saca un circulo de los obstaculos (edificios, muros, troncos). Devuelve true si toco algo; `n`: normal de lo mas profundo.
  bool push(V3& p, float r, float height, V3* n = nullptr, bool props = true) const;
  // Fraccion libre del segmento a->b (1 = despejado).
  float ray(V3 a, V3 b, float pad = 0) const;
  bool water(float x, float z, float y) const;  // ese punto queda bajo el agua

  struct Room {                                 // interior activo: sustituye al mundo
    const WInteriorData* d = nullptr;
    const InteriorBox* box = nullptr;
    const InteriorSpot* spot = nullptr;
  } room;
  void setRoom(const Assets* a);                // nullptr = volver al exterior

 private:
  const WorldData* w_ = nullptr;
  const Streamer* s_ = nullptr;
};
float propRadius(int kind);                     // obstaculo: 0 = se atraviesa
}  // namespace gp4
