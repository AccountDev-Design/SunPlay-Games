#pragma once
// Protagonista: caminar, correr, saltar, entrar y salir de vehiculos, sentarse y conducir.
#include "game/player/camera.h"
#include "game/player/people.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
enum class PState : uint8_t { Foot, Enter, Drive, Exit, Seat, Down, Ride };  // Ride: pasajero (taxi, autobus)
class Player {
 public:
  void begin(const Collision* c, Vehicles* v) { c_ = c, v_ = v; }
  void place(V3 p, float yaw);                   // aparece a pie
  void update(float dt, const Input& in, float camYaw, bool control);
  bool tryEnter();                               // sube al vehiculo cercano; false si no hay
  bool tryExit();
  void ejectAt(V3 p, float yaw);                 // sale sin animacion (rescate, avisos)
  void sit(V3 p, float yaw);
  void stand();
  void ride(int car) { state = PState::Ride, car_ = car; }
  void knock(V3 v);                              // atropello
  void gesture(Anim a, float time) { gest_ = a, gestT_ = time; }
  void draw(Gfx& g, WorldView& w, People& p) const;
  CameraRig::Target target() const;
  int car() const { return state == PState::Drive || state == PState::Exit || state == PState::Ride ? car_ : -1; }
  int entering() const { return state == PState::Enter ? car_ : -1; }
  bool driving() const { return state == PState::Drive; }
  V3 pos() const;  // donde esta, a pie o en coche
  float heading() const;
  float speed() const;
  PState state = PState::Foot;
  V3 p, v;
  float yaw = 0;
  bool ground = true;
  uint8_t mat = 0;
  float health = 100;
  Look look;
  Body body;
  bool stepped = false;     // un pie acaba de tocar el suelo (sonido)
  float carImpact = 0;      // ultimo golpe del coche propio
  float stuck = 0;          // segundos acelerando sin salir del sitio
  const char* hint = nullptr;

 private:
  void foot(float dt, const Input& in, float camYaw, bool control);
  void drive(float dt, const Input& in, bool control);
  const Collision* c_ = nullptr;
  Vehicles* v_ = nullptr;
  int car_ = -1;
  float t_ = 0, vy_ = 0, gestT_ = 0, air_ = 0;
  Anim gest_ = Anim::Idle;
  V3 a_, b_, stuckAt_;
  float ya_ = 0, yb_ = 0;
};
}  // namespace gp4
