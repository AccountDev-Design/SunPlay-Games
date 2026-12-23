#pragma once
// Efectos de combate y proyectiles de fantasia, de tamano fijo: se reutilizan siempre los mismos huecos.
#include "game/audio/audio.h"
#include "game/npc/crowd.h"
namespace gp4 {
struct Bolt {
  V3 p, v;
  float t = 0, dmg = 0;  // t: vida que le queda (0 = libre)
  int16_t from = kNobody;
  bool hot = false;      // color de la rafaga
};
class Fx {
 public:
  static constexpr int kSparks = 72, kShots = 20;
  void clear();
  void burst(V3 p, int n, float speed, float size);  // estrellas de impacto
  void puff(V3 p, float size);                       // nubecilla
  void ring(V3 p, bool hot);                         // choque de un proyectil
  bool shoot(V3 p, V3 v, float dmg, int16_t from, bool hot);
  void update(float dt);                             // solo los efectos; los proyectiles los mueve Crime
  void draw(WorldView& w, float time, const Crowd& c) const;
  Bolt shot[kShots];
  int shots() const;
  int sparks() const;

 private:
  enum Kind : uint8_t { Star, Smoke, Cold, Hot };
  struct Spark {
    V3 p, v;
    float t = 0, life = 1, size = .3f;
    Kind kind = Star;
  } sp_[kSparks];
  Spark& next() { return sp_[at_ = (uint8_t)((at_ + 1) % kSparks)]; }  // el mas viejo cede su sitio
  uint8_t at_ = 0;
  Rng rng_{31};
};
// Sonidos y frases que pide el sistema; los toca Game, que es quien tiene el audio.
struct Cues {
  struct Cue {
    Sfx s;
    V3 at;
    float vol, pitch, range;
  } q[14];
  int n = 0;
  void add(Sfx s, V3 at, float vol = 1, float pitch = 1, float range = 60) {
    if (n < 14) q[n++] = {s, at, vol, pitch, range};
  }
};
}  // namespace gp4
