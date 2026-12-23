#pragma once
// Personas: aspecto (cuerpo + colores), animacion con mezcla y dibujo. Lo comparten el
// protagonista, los peatones y los personajes de las misiones.
#include "game/world/view.h"
#include "gp4/pose.h"
namespace gp4 {
struct Look {
  uint8_t body = 0, top = 0, bottom = 0, hair = 0, skin = 0;  // colores: 0 = original
  float height = 1;
};
Look randomLook(uint32_t seed);

enum class Anim : uint8_t { Idle, Move, Jump, Sit, Drive, Ride, Talk, Wave, Use, Fall, Rise, Guard, PunchR, PunchL, Kick, Swing, Hurt, Aim, Pull, HandsUp, Cuffed, Cuffing, Cower, Phone, Count_ };
enum Gear : uint8_t { G_NONE, G_BATON, G_PULSE, G_BURST, G_PHONE, G_CUFFS, G_COUNT };  // lo que se ve en las manos: equipo de fantasia
struct Body {  // estado de animacion: un cambio de gesto se funde en 0,2 s
  Joints cur, from;
  float phase = 0, t = 0, fade = 1;
  Anim anim = Anim::Idle;
  void set(Anim a) {
    if (a == anim) return;
    from = cur;
    anim = a;
    fade = t = 0;
  }
  void restart(Anim a) { anim = Anim::Count_, set(a); }  // el mismo gesto otra vez, desde el principio
  void update(float dt, float speed, float steer = 0);  // speed: m/s en Move
};
class People {
 public:
  static constexpr int kCivil = 12, kBodies = 14, kPolice = 12, kSpecial = 13;  // los dos ultimos, de uniforme
  bool begin(const Assets* common);
  // m: pies en el suelo, mirando a +Z. `slot` guarda los huesos hasta acabar el frame.
  void draw(Gfx& g, const WorldView& w, const Look& l, const Joints& j, const M4& m, int boost = 0, bool shadow = true, uint8_t gear = 0);
  void beginFrame() { n_ = 0; }

 private:
  static constexpr int kPool = 40;
  const ObjSet *set_[kBodies] = {}, *shadow_ = nullptr, *gear_[G_COUNT] = {};
  const PackSet *cloth_[3] = {}, *skin_ = nullptr, *face_ = nullptr;
  Pose pose_[kPool];
  Recolor rc_[kPool][5];
  int n_ = 0;
};
}  // namespace gp4
