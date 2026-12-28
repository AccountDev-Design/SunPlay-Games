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
  // Lo mismo sin la normal, que cuesta cuatro alturas mas: para las ruedas basta con la cota y la superficie.
  bool height(float x, float z, float yMax, float& y, uint8_t& mat) const;
  bool loaded(float x, float z) const { return room.d || vi::mundo->loaded(x, z); }
  // Saca un circulo de los obstaculos (edificios, muros, troncos). Devuelve true si toco algo; `n`: normal de lo mas profundo.
  bool push(V3& p, float r, float height, V3* n = nullptr, bool props = true) const;
  // Lo que hay alrededor de un vehiculo. Se mira una vez y sirve mientras no se aleje `kAndar` metros de donde se miro ni cambie
  // el mundo cargado. `libre`: ni paredes, ni muros, ni arboles, ni objetos: no hace falta empujar nada.
  struct Cerca {
    static constexpr float kAndar = 1.2f;
    static constexpr int kProps = 12;
    V3 at;
    uint32_t epoca = 0;                         // 0: sin mirar
    float r = 0;
    bool libre = false;
    int8_t n = 0;                               // objetos con bulto; -1: no caben, hay que mirarlos todos
    int32_t prop[kProps];
    bool vale(V3 p, float radio) const;
  };
  void look(Cerca& c, V3 p, float r) const;      // `r`: lo que ocupa el vehiculo desde su centro
  bool push(V3& p, float r, float height, V3* n, const Cerca& c) const;   // como push(), con los objetos ya elegidos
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
  bool pushAll(V3& p, float r, float height, V3* n, bool props, const Cerca* c) const;
  const WorldData* w_ = nullptr;
  const Streamer* s_ = nullptr;
};
float propRadius(int kind);                     // obstaculo: 0 = se atraviesa
}  // namespace gp4
