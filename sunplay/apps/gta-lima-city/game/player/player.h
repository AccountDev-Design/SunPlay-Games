#pragma once
// Protagonista: caminar, correr, saltar, entrar y salir de vehiculos, sentarse y conducir. El de GTA VI TSE, mas lo que hace falta para ir en tren (carga, asienta): el
// programa es el suyo (gta-vi-single/game/player/player.cpp), que se compila con esta cabecera.
#include "game/player/camera.h"
#include "game/player/people.h"
#include "game/vehicles/boarding.h"
namespace gp4 {
class Accidentes;
enum class PState : uint8_t { Foot, Enter, Drive, Exit, Seat, Down, Ride, Held, Pass, Stoop };  // Ride: pasajero (taxi, autobus); Held: detenido; Pass: cruza una puerta; Stoop: se agacha a recoger algo
class Player {
 public:
  void begin(const Collision* c, Vehicles* v) { c_ = c, v_ = v; }
  void place(V3 p, float yaw);                   // aparece a pie
  void update(float dt, const Input& in, float camYaw, bool control);
  bool tryEnter();                               // sube al vehiculo cercano; false si no hay
  bool tryExit();
  // Robo de un vehiculo ocupado: va hasta la puerta y espera alli hasta que game/crime diga que hacer.
  void tryJack(int car);
  bool jacking() const { return state == PState::Enter && jack_; }
  bool atDoor() const { return jacking() && door_; }
  bool walkingToCar() const { return state == PState::Enter && !door_; }   // aun no ha llegado a la puerta
  void finishJack() { jack_ = door_ = false, jackDone_ = true, step_ = 2, t_ = .42f, a_ = p, ya_ = yaw; }  // el sitio esta libre: entra
  void cancelEnter() { state = PState::Foot, car_ = -1, jack_ = door_ = jackDone_ = false, body.settle(); }
  bool hurry = false;                            // lo persiguen: sube y baja deprisa y no se entretiene en cerrar
  // Combate
  void strike(Anim a, float time, float toYaw, float lunge);
  void hurt(float dmg, V3 push);                 // golpe recibido; no baja de 5
  void hold(Anim a, float toYaw);                // rendido o esposado: no obedece a los mandos
  void release();
  bool busy() const { return gestT_ > 0; }
  void gestT(float t) { gestT_ = t; }              // alarga o acorta el gesto en marcha
  bool guard = false;                            // se cubre o apunta
  bool menace = false;                           // exige con el brazo por delante (atraco)
  bool bag = false;                              // lleva la bolsa del botin en la mano izquierda
  float actTime() const { return gestT_ > 0 ? body.t : 0; }
  uint8_t gear = 0;                              // lo que lleva en la mano (Gear)
  uint8_t back = 0;                              // arma guardada a la espalda
  void ejectAt(V3 p, float yaw);                 // sale sin animacion (rescate, avisos)
  void sit(V3 p, float yaw);                     // va hasta el asiento, se da la vuelta y se sienta
  void stand();
  bool seated() const { return state == PState::Seat && seat_ == 2; }
  // El suelo se ha movido con el encima: de `antes` a `ahora` (giro alrededor de un punto y traslado). Los pies no dan ni un paso
  void carga(V3 q, float giro) {
    const V3 d = q - p;
    p = q, yaw += giro, body.carga(d, giro);
    const auto [s, c] = sinCos(giro);
    v = {v.x * c + v.z * s, v.y, v.z * c - v.x * s};
  }
  void asienta(V3 q, float y) {                  // su asiento, donde esta ahora
    if (state != PState::Seat) return;
    b_ = q, yb_ = y;
    const float h = a_.y;
    a_ = q + V3{sinF(y), 0, cosF(y)} * kSeatBack, a_.y = h;
    if (seat_ == 2) p = q, yaw = y;
  }
  void pisoAsiento(float h) { a_.y = h; }
  void ride(int car, int seat);                  // sube de pasajero (taxi, autobus)
  bool getOut();                                 // y se baja
  void pass(V3 from, V3 to, float yaw, bool in);  // cruza la puerta de un local
  bool stoop(V3 at);                             // se acerca, se agacha y recoge lo que hay en `at`
  bool took = false;                             // la mano acaba de cogerlo (dura un paso)
  bool pulling() const { return state == PState::Pass && step_ == 1 && t_ > .22f; }
  bool through() const { return state == PState::Pass && step_ == 2 && t_ > .30f; }
  void knock(V3 v);                              // atropello o golpe que lo tira
  // Sale despedido o rueda por el suelo: mientras, lo mueve game/hvde/npc_bridge
  void lanzado(int hueco);
  void alzado(V3 p, float yaw, const Joints& j); // ya esta de pie: vuelve a obedecer
  int8_t caido = -1;                             // su hueco en Accidentes
  bool pideCaer = false;                         // acaban de tirarlo
  float yawCaida = 0;
  const Accidentes* acc = nullptr;
  void gesture(Anim a, float time) { gest_ = a, gestT_ = time; }
  void act(Anim a) { gest_ = a, gestT_ = gestureTime(a), body.restart(a), v = {}; }  // un gesto entero, desde el principio
  Anim acting() const { return gestT_ > 0 ? gest_ : Anim::Idle; }
  void draw(Gfx& g, WorldView& w, People& p) const;
  CameraRig::Target target() const;
  int car() const { return state == PState::Drive || state == PState::Exit || state == PState::Ride ? car_ : -1; }
  int entering() const { return state == PState::Enter && !guest_ ? car_ : -1; }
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
  Face face;                // la mueve Game: mirada, parpadeo y habla
  bool stepped = false;     // un pie acaba de tocar el suelo (sonido)
  float carImpact = 0;      // ultimo golpe del coche propio
  float stuck = 0;          // segundos acelerando sin salir del sitio
  const char* hint = nullptr;

 private:
  void foot(float dt, const Input& in, float camYaw, bool control);
  void drive(float dt, const Input& in, bool control);
  void seat(float dt, bool leave);
  void enter(float dt, const Input& in, bool control);
  void leave(float dt, const Input& in, bool control);
  void approach(int car);
  bool roomAt(int car, int seat, V3* at) const;  // hay sitio para abrir esa puerta
  const Collision* c_ = nullptr;
  Vehicles* v_ = nullptr;
  int car_ = -1;
  float t_ = 0, vy_ = 0, gestT_ = 0, air_ = 0, holdYaw_ = 0;
  uint8_t step_ = 0, side_ = 0;  // subir: 0 llega a la puerta, 1 fuerza la puerta, 2 entra, 3 se corre al volante
  bool fast_ = false, jackDone_ = false, guest_ = false, in_ = false;
  uint8_t seat_ = 0;        // 0 camino del asiento, 1 sentandose, 2 sentado, 3 levantandose
  bool jack_ = false, door_ = false;
  Anim gest_ = Anim::Idle;
  V3 a_, b_, stuckAt_;
  float ya_ = 0, yb_ = 0, vista_ = 0;
};
}  // namespace gp4
