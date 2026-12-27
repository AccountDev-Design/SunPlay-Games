#pragma once
// Vehiculos: fisica, choques y dibujo. Los del trafico normal van "sobre railes"
// (siguen su carril con exactitud) y pasan a la fisica completa si algo los golpea.
#include "game/vehicles/fleet.h"
#include "game/world/view.h"
namespace gp4 {
enum CarLight : uint8_t { CL_HEAD = 1, CL_BRAKE = 2, CL_SIREN = 4, CL_LEFT = 8, CL_RIGHT = 16, CL_REVERSE = 32 };
enum class CarMode : uint8_t { None, Parked, Rail, Loose, Player };
enum class Damage : uint8_t { Normal, Damaged, Severe, Disabled, Destroyed };  // de intacto a siniestro total

struct Vehicle {
  CarMode mode = CarMode::None;
  ModelKind kind;
  uint8_t paint = 0, lights = 0;
  V3 p, v, n{0, 1, 0};  // punto del suelo bajo el centro, velocidad, normal del suelo
  float yaw = 0, yawRate = 0, vy = 0;
  float steer = 0, throttle = 0, brake = 0;  // mandos: -1..1, -1..1, 0..1
  bool handbrake = false, air = false, horn = false;
  float bodyPitch = 0, bodyRoll = 0, bodyY = 0, vPitch = 0, vRoll = 0, vY = 0, lean = 0;  // suspension
  float spin = 0, wheelY[4] = {};
  float health = 100, fuel = 1;  // 0..1 del deposito
  float slip = 0, impact = 0;    // para sonido y dano: derrape y ultimo golpe (m/s)
  float still = 0;               // segundos detenido
  uint8_t driver = 0;            // 0 vacio; 1..: aspecto del conductor (persona visible)
  uint8_t police = 0;            // 1 patrulla o moto policial, 2 unidad especial
  float door[4] = {};            // 0 cerrada .. 1 abierta: delanteras (izquierda, derecha) y traseras
  uint8_t held = 0, ajar = 0;    // puertas que alguien esta moviendo en este paso; y las que estaban abiertas en el anterior
  uint8_t mate = 0;              // copiloto visible: 0 nadie; 1..: su aspecto
  int16_t who = -1;              // vecino que lo conduce, si no es el de siempre
  void setDoor(int k, float open) { if (k >= 0) door[k] = open, held |= (uint8_t)(1 << k); }
  bool used = false;             // el jugador ya se ha subido: volver a cogerlo no es otro robo
  float alarm = 0;               // segundos de alarma sonando
  bool owned = false, mission = false, flooded = false, tuned = false;
  int8_t garage = -1;            // plaza del garaje del jugador, si es suyo
  int16_t fleet = -1;            // numero en el parque de 1000 vehiculos; -1: de servicio o de una mision
  uint8_t mat = GM_ROAD2;

  V3 fwd() const { return {sinF(yaw), 0, cosF(yaw)}; }
  V3 side() const { return {cosF(yaw), 0, -sinF(yaw)}; }  // hacia +X local (izquierda del conductor)
  float speed() const { return v.x * sinF(yaw) + v.z * cosF(yaw); }
  float rpm() const;  // 0..1, con cambio automatico simulado
  Damage damage() const { return health <= 0 ? Damage::Destroyed : health < 14 ? Damage::Disabled : health < 40 ? Damage::Severe : health < 72 ? Damage::Damaged : Damage::Normal; }
  bool dead() const { return health < 14; }  // el motor ya no arranca
  M4 frame() const { return onSlope(p, n, yaw); }
};
struct Hit {  // choque entre dos vehiculos o contra el mundo
  int a = -1, b = -1;
  V3 at;
  float speed = 0;
};

class Vehicles {
 public:
  static constexpr int kMax = 48;
  int full = 8, fine = 2;                     // ajustes: cuantos sueltos con fisica completa y pasos por imagen
  float harm = 1, ease = 1;                   // cuanto dano hacen los golpes; ease: al empezar una huida de la historia, menos
  bool begin(const WorldData* w, const Collision* c, const Assets* common);
  void clear();
  int spawn(ModelKind k, int paint, V3 p, float yaw, CarMode m);  // -1 si no hay sitio
  void remove(int i);                         // si es del parque, su ficha sigue adelante con lo que le haya pasado
  int bring(int fleetId, V3 p, float yaw, CarMode m);  // da cuerpo a uno del parque
  void step(float dt, V3 focus, float grip);  // fisica de Loose y Player, y choques
  void draw(Gfx& g, WorldView& w, float time, int playerCar);
  int nearest(V3 p, float maxD) const;        // vehiculo al que se puede subir
  bool pushParked(V3& p, float half, V3* v = nullptr) const;  // saca a una persona de los aparcados que aun no son vehiculos
  int takeParked(V3 p, float maxD);           // convierte un aparcado del mapa en vehiculo
  void updateParked(V3 focus);                // los que se quedan lejos vuelven a su ficha
  bool parkedNear(V3 p, float r) const;       // hay un aparcado sin cuerpo a menos de r
  Fleet fleet;
  // Hueco libre para aparecer: sin otros coches a menos de `r`.
  bool clearSpot(V3 p, float r, int except = -1) const;
  Vehicle& operator[](int i) { return v_[i]; }
  const Vehicle& operator[](int i) const { return v_[i]; }
  V3 door(int i) const;  // punto junto a la puerta del conductor
  V3 seat(int i, M4* m = nullptr, int which = 0) const;  // which: 0 conductor, 1 copiloto, 2 y 3 atras
  V3 around(int i, V3 from, V3 to) const;  // siguiente punto para ir de `from` a `to` sin atravesar el vehiculo
  static V3 seatAt(ModelKind k);  // origen de la persona sentada al volante, en el espacio del vehiculo
  static const CarDims& dims(ModelKind k);
  Hit hits[8];  // choques del ultimo paso
  int nhits = 0;
  struct DoorCue { V3 at; bool shut; } cue[6];  // puertas que se acaban de abrir o cerrar, para el sonido
  int ncue = 0;
  // Un vehiculo suelto que no esta en la calle: exposicion del concesionario.
  void show(Gfx& g, WorldView& w, const Vehicle& c) { drawOne(g, w, c, len(c.p - w.eye()), 0, false); }
  int paints(ModelKind k) const;   // colores disponibles
  const char* paintName(ModelKind k, int paint) const;
  bool ownPaint(CarKind k) const { return k != CarKind::Taxi && k != CarKind::Police && k != CarKind::Ambulance; }

 private:
  void physics(Vehicle& c, float dt, float grip);
  void walls(int i, float dt);
  bool collide(int a, int b);
  void drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player);
  void drawParked(Gfx& g, WorldView& w);
  const M4* doorBones(const Vehicle& c);
  M4 hinge_[6][16];                           // coches con alguna puerta abierta en esta imagen
  int nhinge_ = 0;
  Vehicle v_[kMax];
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  const ObjSet *set_[(int)CarKind::Count] = {}, *shadow_[(int)CarKind::Count] = {}, *wheel_ = nullptr, *kit_ = nullptr;
  Recolor paintRc_[(int)CarKind::Count][vi::kPaints];  // el motor guarda el puntero hasta acabar el frame
};
// Caja contra caja en planta. Devuelve la separacion minima: normal de b hacia a.
bool obbHit(V3 pa, float ya, float la, float wa, V3 pb, float yb, float lb, float wb, V3& n, float& depth, V3& at);
}  // namespace gp4
