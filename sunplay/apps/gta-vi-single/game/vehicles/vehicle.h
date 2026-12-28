#pragma once
// Vehiculos: fisica, choques y dibujo. Los del trafico normal van "sobre railes"
// (siguen su carril con exactitud) y pasan a la fisica completa si algo los golpea.
#include "game/vehicles/destrozos.h"
#include "game/vehicles/fleet.h"
#include "game/vehicles/rejilla.h"
#include "game/world/view.h"
namespace gp4 {
enum CarLight : uint8_t { CL_HEAD = 1, CL_BRAKE = 2, CL_SIREN = 4, CL_LEFT = 8, CL_RIGHT = 16, CL_REVERSE = 32 };
enum class CarMode : uint8_t { None, Parked, Rail, Loose, Player };
enum class Damage : uint8_t { Normal, Damaged, Severe, Disabled, Destroyed };  // de intacto a siniestro total

// Cuanto se calcula de cada uno. Los que van por su carril (Rail) y los 1000 del parque no gastan fisica: los lleva el trafico.
enum class Nivel : uint8_t {
  Completa,   // jugador, implicados en un choque y los sueltos mas cercanos: cuatro neumaticos, 60 pasos por segundo
  Simple,     // los demas sueltos a la vista: modelo de bicicleta, 30 pasos por segundo
  Lejana,     // a mas de 260 m: su sitio y nada mas
  Dormida     // parado: no se calcula hasta que algo lo toque, lo conduzcan o cambie el suelo
};
struct Rueda {
  float v = 0;                   // velocidad de la banda de rodadura, m/s
  float giro = 0;                // angulo, para dibujarla
  float largo = 0, lado = 0;     // deslizamiento longitudinal y lateral; 1 = maximo agarre
  float peso = 0;                // carga, por unidad de masa del vehiculo
};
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
  Nivel nivel = Nivel::Simple;
  Rueda rueda[4];                // delante izquierda, delante derecha, detras izquierda, detras derecha
  float ax = 0, ay = 0;          // aceleracion a lo largo y hacia la izquierda, suavizada: reparto de peso y balanceo
  float calor = 0, cambio = 9;   // segundos que le quedan de fisica completa por un choque; segundos en su nivel
  float debe = 0;                // tiempo por simular (negativo: va adelantado y se dibuja entre dos pasos)
  V3 antes, atras;               // sitio antes del ultimo paso, y lo que hay que retrasarlo al dibujar
  float yawAntes = 0, yawAtras = 0;
  float chapa[4] = {};           // cuanto se ha hundido cada lado (Zona), 0..1
  uint8_t roto = 0;              // piezas que ha perdido (Roto)
  float arde = 0;                // segundos que le quedan de fuego tras quedar siniestro
  float saludVista = 100;        // para notar que lo han reparado
  V3 visto() const { return p + atras; }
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
  M4 frame() const { return onSlope(p + atras, n, yaw + yawAtras); }
};
// Lo que un vehiculo recuerda del suelo y de lo que tiene alrededor, para no preguntarlo dos veces
struct Terreno {
  V3 at{0, -1e9f, 0};            // donde estaba cuando se midio
  float yaw = 0, h[4] = {};      // cota bajo cada rueda
  uint8_t mat[4] = {}, hay = 0;  // superficie, y bit por rueda con suelo cargado
  uint32_t epoca = 0;
  Collision::Cerca cerca;
};
struct Hit {  // choque entre dos vehiculos o contra el mundo
  int a = -1, b = -1;
  V3 at;
  float speed = 0;
};

class Vehicles {
 public:
  static constexpr int kMax = 48;
  int full = 8, fine = 2;                     // ajustes: cuantos sueltos con fisica completa, ademas del jugador, y pasos por cada 1/30 s
  int techo = 99;                             // recorte de `full` si la placa no llega; lo mueve govern()
  void govern(bool late, float us);           // tras cada imagen: si ha llegado tarde y lo que han costado los vehiculos
  uint32_t ciclos = 0;                        // lo que ha costado step()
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
  Destrozos destrozos;                        // piezas sueltas, humo y chispas
  // Hueco libre para aparecer: sin otros coches a menos de `r`.
  bool clearSpot(V3 p, float r, int except = -1) const;
  Vehicle& operator[](int i) { return v_[i]; }
  const Vehicle& operator[](int i) const { return v_[i]; }
  V3 door(int i) const;  // punto junto a la puerta del conductor
  V3 seat(int i, M4* m = nullptr, int which = 0) const;  // which: 0 conductor, 1 copiloto, 2 y 3 atras
  V3 around(int i, V3 from, V3 to) const;  // siguiente punto para ir de `from` a `to` sin atravesar el vehiculo
  static V3 seatAt(ModelKind k);  // origen de la persona sentada al volante, en el espacio del vehiculo
  static const CarDims& dims(ModelKind k);
  // Referencia para depurar: `bruta` compara todos con todos, como antes; `comprobar` cuenta los contactos que el indice se deja
  bool bruta = false, comprobar = false, sinCache = false, despierto = false;   // despierto: nadie se duerme
  struct Cuenta { uint32_t pares = 0, contactos = 0, perdidos = 0, suelo = 0, sueloVisto = 0, paredes = 0, libres = 0, enteras = 0; } cuenta;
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
  void levels(float dt, V3 focus);
  void tick(float h, float grip);
  void physics(int i, float dt, float grip);  // modelo de bicicleta: nivel Simple
  void tyres(int i, float dt, float grip);    // cuatro neumaticos: nivel Completa
  void settle(Vehicle& c, float dt, const float* h, float avg, float ax, float ay, bool soft, bool feel);  // altura, normal y muelles
  bool quiet(const Vehicle& c) const { return c.mode == CarMode::Parked || (c.mode == CarMode::Loose && c.nivel == Nivel::Dormida); }
  bool matters(const Vehicle& a, const Vehicle& b) const {  // entre dos de carril manda el trafico, y entre dos quietos no pasa nada
    const bool fa = a.mode == CarMode::Loose || a.mode == CarMode::Player, fb = b.mode == CarMode::Loose || b.mode == CarMode::Player;
    return a.mode != CarMode::None && b.mode != CarMode::None && (fa || fb) && !(quiet(a) && quiet(b));
  }
  void shove(Vehicle& c, V3 at, V3 dv);       // golpe en un punto: cabeceo y balanceo de la carroceria
  float debe_ = 0;
  int calma_ = 0;
  void walls(int i, float dt);
  bool collide(int a, int b);
  void contacts();
  void all(int i, int j);
  int pairs(uint16_t* out, int max);          // parejas que podrian tocarse, en el orden de siempre; -1 si no caben
  bool touching(int a, int b) const;
  bool heights(const Vehicle& a, const Vehicle& b, float& lo, float& hi) const;
  void feel(int i, float yMax);               // mide el suelo bajo las cuatro ruedas, o lo recuerda
  Terreno terreno_[kMax];
  Rejilla rejilla_;
  void drawOne(Gfx& g, WorldView& w, const Vehicle& c, float d, float time, bool player);
  void drawParked(Gfx& g, WorldView& w);
  const M4* bones(const Vehicle& c, ModelKind mesh);   // puertas abiertas y chapa hundida; nulo si no hace falta
  void golpear(Vehicle& c, V3 at, float dv);  // hunde la chapa y, si es para tanto, salta una pieza
  void consecuencias(float dt, V3 eye);       // humo, fuego, reparaciones
  static constexpr int kBones = 10;
  M4 hinge_[kBones][16];                      // coches con alguna puerta abierta o golpeados en esta imagen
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
