#pragma once
// Personas: aspecto (cuerpo + colores), animacion con mezcla y dibujo. Lo comparten el
// protagonista, los peatones y los personajes de las misiones.
#include "game/world/view.h"
#include "gp4/pose.h"
namespace gp4 {
struct Look {
  uint8_t body = 0, top = 0, bottom = 0, hair = 0, skin = 0, shoe = 0;  // colores: 0 = original
  float height = 1;
};
Look randomLook(uint32_t seed);
Look folkLook(uint32_t seed, bool elder);  // vecino del padron: siempre el mismo
inline bool femaleBody(int body) { return body < 24 ? body & 1 : body == 25 || body == 29 || body == 31 || body == 33; }
// Cara de un personaje cercano. Ojos: 0 abiertos, 1 izquierda, 2 derecha, 3 abajo, 4 entornados, 5 cerrados, 6 sorpresa, 7 enfado.
// Boca: 0 cerrada, 1 a, 2 e, 3 o, 4 m, 5 sonrisa, 6 triste, 7 f.
struct Face {
  uint8_t eye = 0, mouth = 0;
  float turn = 0, tilt = 0;  // giro de cabeza: hacia donde mira
};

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
  static constexpr int kCivil = 24, kJason = 24, kLucia = 25, kPolice = 26, kSpecial = 27, kBodies = 34;
  bool begin(const Assets* common);
  // m: pies en el suelo, mirando a +Z. `slot` guarda los huesos hasta acabar el frame.
  void draw(Gfx& g, const WorldView& w, const Look& l, const Joints& j, const M4& m, int boost = 0, bool shadow = true, uint8_t gear = 0, const Face* face = nullptr);
  float faceRange = 9;       // hasta donde se dibujan ojos y boca (ajustes)
  void beginFrame() { n_ = 0; }

 private:
  static constexpr int kPool = 52;
  const ObjSet *set_[kBodies] = {}, *shadow_ = nullptr, *gear_[G_COUNT] = {};
  const ObjSet *eye_[8] = {}, *mouth_[8] = {};
  const vi::Extra* x_ = nullptr;
  Pose pose_[kPool];
  Recolor rc_[kPool][6];
  int n_ = 0;
};
}  // namespace gp4
