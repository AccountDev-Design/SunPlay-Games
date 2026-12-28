#pragma once
// Camara: orbita libre de 360 grados alrededor del personaje o del coche, independiente
// de hacia donde miren, con distancia variable y sin atravesar paredes.
#include "game/world/collision.h"
namespace gp4 {
enum class CamMode : uint8_t { Follow, Far, Cinema, Count };
class CameraRig {
 public:
  float yaw = 0, pitch = -.18f, zoom = 1;  // yaw 0 mira a +Z
  CamMode mode = CamMode::Follow;
  struct Target {
    V3 p;                     // pies del personaje o suelo del vehiculo
    float yaw = 0, speed = 0;
    float height = 1.55f, dist = 3.4f, radius = .3f;
    bool vehicle = false;
  };
  void reset(const Target& t);  // detras del objetivo, sin transicion
  void update(float dt, const Input& in, const Target& t, const Collision& c);
  Camera camera() const;
  V3 forward() const { return {sinF(yaw), 0, cosF(yaw)}; }
  float idle() const { return idle_; }
  bool autoCenter = true;
  float reach = 1, fovBase = 55, shakeK = .5f;  // ajustes: distancia, angulo y cuanto tiembla
  void jolt(float k) { shake_ = fminf(1, shake_ + k); }
  struct Cine {         // plano de un accidente (game/hvde/cinematic): se funde con el de siempre segun su peso
    V3 eye, at;
    float fov = 50, peso = 0;
  } cine;
  bool forced = false;  // la intro y los menus colocan la camara a mano
  Camera manual;

 private:
  void cinema(float dt, const Target& t, const Collision& c);
  V3 focus_, eye_, shot_;
  float dist_ = 3, free_ = 1, idle_ = 9, fov_ = 55, back_ = 0, shotT_ = 0;
  int shotN_ = 0;
  float shake_ = 0, t_ = 0;
};
}  // namespace gp4
