#pragma once
// Vehiculos: fisica, choques y dibujo. Los del trafico normal van "sobre railes"
// (siguen su carril con exactitud) y pasan a la fisica completa si algo los golpea.
#include "game/world/view.h"
#include "gp4/models.h"
namespace gp4 {
struct CarTune {
  const char* name;
  float mass, accel, vmax, brake, grip, steer;  // kg, m/s2, m/s, m/s2, coef., radianes
  float soft, price, tank;                      // suspension (1 = turismo), precio, litros
  uint8_t seats;
};
const CarTune& carTune(CarKind k);
enum CarLight : uint8_t { CL_HEAD = 1, CL_BRAKE = 2, CL_SIREN = 4, CL_LEFT = 8, CL_RIGHT = 16, CL_REVERSE = 32 };
enum class CarMode : uint8_t { None, Parked, Rail, Loose, Player };

struct Vehicle {
  CarMode mode = CarMode::None;
  CarKind kind = CarKind::Sedan;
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
  bool used = false;             // el jugador ya se ha subido: volver a cogerlo no es otro robo
  float alarm = 0;               // segundos de alarma sonando
  bool owned = false, mission = false, flooded = false, tuned = false;
  int8_t garage = -1;            // plaza del garaje del jugador, si es suyo
  int16_t parkedId = -1;
  uint8_t mat = GM_ROAD2;

  V3 fwd() const { return {sinF(yaw), 0, cosF(yaw)}; }
  V3 side() const { return {cosF(yaw), 0, -sinF(yaw)}; }  // hacia +X local (izquierda del conductor)
  float speed() const { return v.x * sinF(yaw) + v.z * cosF(yaw); }
  float rpm() const;  // 0..1, con cambio automatico simulado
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
  bool begin(const WorldData* w, const Collision* c, const Assets* common);
  void clear();
  int spawn(CarKind k, int paint, V3 p, float yaw, CarMode m);  // -1 si no hay sitio
  void remove(int i);
  void step(float dt, V3 focus, float grip);  // fisica de Loose y Player, y choques
  void draw(Gfx& g, WorldView& w, float time, int playerCar);
  int nearest(V3 p, float maxD) const;        // vehiculo al que se puede subir
  bool pushParked(V3& p, float half, V3* v = nullptr) const;  // saca a una persona de los aparcados que aun no son vehiculos
  int takeParked(V3 p, float maxD);           // convierte un aparcado del mapa en vehiculo
  void updateParked(V3 focus);                // recupera los aparcados lejanos
  bool parkedTaken(int id) const { return taken_[id >> 3] >> (id & 7) & 1; }
  void takeId(int id, bool on) { taken_[id >> 3] = (uint8_t)(on ? taken_[id >> 3] | 1 << (id & 7) : taken_[id >> 3] & ~(1 << (id & 7))); }
  // Hueco libre para aparecer: sin otros coches a menos de `r`.
  bool clearSpot(V3 p, float r, int except = -1) const;
  Vehicle& operator[](int i) { return v_[i]; }
  const Vehicle& operator[](int i) const { return v_[i]; }
  V3 door(int i) const;  // punto junto a la puerta del conductor
  V3 seat(int i, M4* m = nullptr) const;
  static const CarDims& dims(CarKind k);
  Hit hits[8];  // choques del ultimo paso
  int nhits = 0;
  // Un vehiculo suelto que no esta en la calle: exposicion del concesionario.
  void show(Gfx& g, WorldView& w, const Vehicle& c) { drawOne(g, w, c, len(c.p - w.eye()), 0, false); }
  int paints(CarKind k) const;   // colores disponibles
  const char* paintName(CarKind k, int paint) const;

 private:
  void physics(Vehicle& c, float dt, float grip);
  void walls(int i, float dt);
  bool collide(int a, int b);
  void drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player);
  void drawParked(Gfx& g, WorldView& w);
  Vehicle v_[kMax];
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  const ObjSet *set_[(int)CarKind::Count] = {}, *shadow_[(int)CarKind::Count] = {}, *wheel_ = nullptr, *kit_ = nullptr;
  Recolor paintRc_[(int)CarKind::Count][8];  // el motor guarda el puntero hasta acabar el frame
  uint8_t* taken_ = nullptr;
  int nparked_ = 0;
};
// Caja contra caja en planta. Devuelve la separacion minima: normal de b hacia a.
bool obbHit(V3 pa, float ya, float la, float wa, V3 pb, float yb, float lb, float wb, V3& n, float& depth, V3& at);
CarKind parkedKind(int kind, uint32_t id, int zone);
int parkedPaint(uint32_t id);
}  // namespace gp4
