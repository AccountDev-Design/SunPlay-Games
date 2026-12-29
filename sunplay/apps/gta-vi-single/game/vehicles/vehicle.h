#pragma once
// Vehiculos: fisica, choques y dibujo. Los del trafico normal van "sobre railes"
// (siguen su carril con exactitud) y pasan a la fisica completa si algo los golpea.
#include "game/hvde/impact.h"
#include "game/hvde/rigid_body.h"
#include "game/vehicles/destrozos.h"
#include "game/vehicles/fleet.h"
#include "game/vehicles/rejilla.h"
#include "game/world/view.h"
namespace gp4 {
enum CarLight : uint8_t { CL_HEAD = 1, CL_BRAKE = 2, CL_SIREN = 4, CL_LEFT = 8, CL_RIGHT = 16, CL_REVERSE = 32 };
enum class CarMode : uint8_t { None, Parked, Rail, Loose, Player };
enum class Damage : uint8_t { Normal, Damaged, Severe, Disabled, Destroyed };  // de intacto a siniestro total

// Cuanto se calcula de cada uno. Los que van por su carril (Rail) y los 3.500 del parque no gastan fisica: los lleva el trafico.
enum class Nivel : uint8_t {
  Completa,   // jugador, implicados en un choque y los sueltos mas cercanos: cuatro neumaticos, 60 pasos por segundo
  Simple,     // los demas sueltos a la vista: modelo de bicicleta, 30 pasos por segundo
  Lejana,     // a mas de 260 m: su sitio y nada mas
  Dormida     // parado: no se calcula hasta que algo lo toque, lo conduzcan o cambie el suelo
};
enum class Postura : uint8_t { Ruedas, Costado, Techo, Morro };   // como ha quedado: lo mira game/hvde, no lo decide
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
  float empuje = 0;              // cuanto llevan empujandolo despacio: si insisten, acaba cediendo
  float pasa = 0;                // llevaba demasiado parado por un coche sin nadie: durante unos segundos se cuela por su lado sin tocarlo
  uint8_t driver = 0;            // 0 vacio; 1..: aspecto del conductor (persona visible)
  uint8_t police = 0;            // 1 patrulla o moto policial, 2 unidad especial
  float door[4] = {};            // 0 cerrada .. 1 abierta: delanteras (izquierda, derecha) y traseras
  uint8_t held = 0, ajar = 0;    // puertas que alguien esta moviendo en este paso; y las que estaban abiertas en el anterior
  uint8_t mate = 0;              // copiloto visible: 0 nadie; 1..: su aspecto
  int16_t who = -1;              // vecino que lo conduce: su numero en el padron
  int16_t con = -1;              // vecino que va a su lado: alguien de su familia o de sus amigos
  Nivel nivel = Nivel::Simple;
  Rueda rueda[4];                // delante izquierda, delante derecha, detras izquierda, detras derecha
  float ax = 0, ay = 0;          // aceleracion a lo largo y hacia la izquierda, suavizada: reparto de peso y balanceo
  float calor = 0, cambio = 9;   // segundos que le quedan de fisica completa por un choque; segundos en su nivel
  float debe = 0;                // tiempo por simular (negativo: va adelantado y se dibuja entre dos pasos)
  V3 antes, atras;               // sitio antes del ultimo paso, y lo que hay que retrasarlo al dibujar
  float yawAntes = 0, yawAtras = 0;
  float chapa[4] = {};           // cuanto se ha hundido cada lado (Zona), 0..1
  uint16_t roto = 0;             // piezas que ha perdido (Roto)
  uint8_t luces = 0;             // faros y pilotos rotos: 1 delante izquierda, 2 delante derecha, 4 y 8 detras
  uint8_t nmarca = 0;
  Marca marca[4];                // aranazos y golpes en la pintura; el quinto pisa al primero
  uint8_t cristales = 0;         // parabrisas: 0 entero, 1 rajado, 2 sin el
  float arde = 0;                // segundos que le quedan de fuego tras quedar siniestro
  float saludVista = 100;        // para notar que lo han reparado
  // Solido suelto (game/hvde): se ha despegado del plano por un golpe, un salto o un bordillo, hasta que vuelve a sus ruedas
  bool libre = false;
  Postura postura = Postura::Ruedas;
  uint8_t toca = 0;              // ruedas que apoyan (bits 0 a 3) y chapa contra el suelo (16)
  Giro q;                        // orientacion, y velocidad de giro en ejes del mundo
  V3 w;
  float adelanto = 0;            // lo que va por delante de la imagen: se dibuja girado hacia atras ese rato
  float firme = 0, vuelo = 0, quieta = 0, ayuda = 0, roce = 0;   // segundos posado, en el aire, inmovil y empujado para ponerlo en pie; chapa que rasca
  // Lo que siente quien va dentro (game/hvde/collision_response)
  V3 inercia, vAsiento, tironD, tironV;   // sacudida ahora; velocidad del asiento; la mayor desde la ultima lectura, y la velocidad que llevaba el cuerpo entonces
  float tiron = 0;
  uint16_t suceso = 0;           // accidente en curso
  float sucesoT = 0;
  bool conoce = false;
  uint8_t vida = 100, vidaCopiloto = 100;   // salud de quien va delante, si no es el jugador
  float aturdido = 0;            // segundos que le quedan al conductor sin reaccionar
  bool volcado() const { return libre && postura != Postura::Ruedas && toca; }
  V3 centro() const;             // centro de gravedad
  V3 visto() const { return p + atras; }
  void setDoor(int k, float open) { if (k >= 0) door[k] = open, held |= (uint8_t)(1 << k); }
  bool used = false;             // el jugador ya se ha subido: volver a cogerlo no es otro robo
  float alarm = 0;               // segundos de alarma sonando
  bool owned = false, mission = false, flooded = false, tuned = false;
  int8_t garage = -1;            // plaza del garaje del jugador, si es suyo
  int16_t fleet = -1;            // numero en el parque de 3.500 vehiculos; -1: de servicio o de una mision
  uint8_t mat = GM_ROAD2;
  mutable uint8_t lod = LOD_NEW, mesh = LOD_NEW;   // con que nivel de detalle y con que malla se dibujo la ultima vez (world/detalle.h)

  V3 fwd() const { return {sinF(yaw), 0, cosF(yaw)}; }
  V3 side() const { return {cosF(yaw), 0, -sinF(yaw)}; }  // hacia +X local (izquierda del conductor)
  float speed() const { return v.x * sinF(yaw) + v.z * cosF(yaw); }
  float rpm() const;  // 0..1, con cambio automatico simulado
  Damage damage() const { return health <= 0 ? Damage::Destroyed : health < 14 ? Damage::Disabled : health < 40 ? Damage::Severe : health < 72 ? Damage::Damaged : Damage::Normal; }
  bool dead() const { return health < 14; }  // el motor ya no arranca
  M4 frame() const { return libre ? matriz(adelanto > 0 ? gira(q, w, -adelanto) : q, p + atras) : onSlope(p + atras, n, yaw + yawAtras); }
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
  bool suave = false;            // fuera de las misiones, un roce en una cola no saca a nadie de su carril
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
  bool gente(Gfx& g, WorldView& w, int i, uint16_t skin0, uint16_t skin, uint16_t top0, uint16_t top, int boost);   // despues de draw()
  int nearest(V3 p, float maxD) const;        // vehiculo al que se puede subir
  bool pushParked(V3& p, float half, V3* v = nullptr) const;  // saca a una persona de los aparcados que aun no son vehiculos
  int takeParked(V3 p, float maxD);           // convierte un aparcado del mapa en vehiculo
  int takeOwn(int id, V3 p, float maxD);      // lo mismo con uno concreto: el de quien va a cogerlo
  void updateParked(V3 focus);                // los que se quedan lejos vuelven a su ficha
  // Hay un aparcado sin cuerpo a menos de r. Los que estan de paso no cuentan si no se piden: dejan sitio a quien lo necesite (spawn)
  bool parkedNear(V3 p, float r, bool todos = false) const;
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
  static bool ownPaint(CarKind k) { return k != CarKind::Taxi && k != CarKind::Police && k != CarKind::Ambulance; }   // se pinta del color de cada uno
  class Siluetas* siluetas = nullptr;         // de lejos
  // Referencia para depurar: `bruta` compara todos con todos, como antes; `comprobar` cuenta los contactos que el indice se deja
  bool bruta = false, comprobar = false, sinCache = false, despierto = false;   // despierto: nadie se duerme
  struct Cuenta { uint32_t pares = 0, contactos = 0, perdidos = 0, suelo = 0, sueloVisto = 0, paredes = 0, libres = 0, enteras = 0;
                  uint32_t despegues = 0, vuelcos = 0, vueltas = 0, aterrizajes = 0, bordillos = 0; } cuenta;
  // HVDE: vehiculos que se comportan como solidos (game/hvde/airborne.cpp y collision_response.cpp)
  int maxSueltos = 4;                         // ajustes: cuantos a la vez, ademas del jugador
  Impactos impactos;                          // lo que ha chocado en este paso: sonido, salud y camara
  static V3 cdg(ModelKind k);                 // centro de gravedad, en los ejes del vehiculo
  static int casco(ModelKind k, V3 out[12]);  // puntos de la carroceria que pueden tocar el suelo
  bool enderezar(int i);                      // empuja uno volcado hasta ponerlo en pie; false si no lo esta
  int sueltos() const;
  int cajas(const Vehicle& c, Caja out[2]) const;   // carroceria y cabina
  bool dentro(const Vehicle& c, V3 p, float aire) const;    // ese punto esta dentro del vehiculo, con ese margen
  uint16_t nuevoSuceso(Vehicle& c) { return suceso(c); }   // a que accidente pertenece lo que le pase ahora
  uint16_t nuevoSuceso() { return ++sucesos_ ? sucesos_ : ++sucesos_; }
  void rompeCristal(Vehicle& c, V3 at, int estado);         // 1 rajado, 2 sin el
  Hit hits[8];  // choques del ultimo paso
  int nhits = 0;
  struct DoorCue { V3 at; bool shut; } cue[6];  // puertas que se acaban de abrir o cerrar, para el sonido
  int ncue = 0;
  // Un vehiculo suelto que no esta en la calle: exposicion del concesionario.
  void show(Gfx& g, WorldView& w, const Vehicle& c) { drawOne(g, w, c, len(c.p - w.eye()), 0, false); }
  int paints(ModelKind k) const;   // colores disponibles
  const char* paintName(ModelKind k, int paint) const;

 private:
  Solido solido(const Vehicle& c) const;
  void volver(Vehicle& c, const Solido& s);
  bool despegar(Vehicle& c);                  // de sus ruedas a solido, tal como va; false si ya hay demasiados
  void posar(Vehicle& c);                     // y al reves
  void volar(int i, float dt, float grip);    // un paso de solido: aire, muelles, goma y chapa contra el suelo
  bool sePierde(const Vehicle& c, const Terreno& g) const;   // el calculo en planta ya no vale
  void levanta(Vehicle& c, V3 at, V3 dv, float sube);        // lo que un golpe en planta hace fuera del plano
  float defensa(const Vehicle& c, V3 hacia) const;
  bool solidos(int a, int b);
  void murosSuelto(int i, float dt);
  uint16_t suceso(Vehicle& c);
  V3 velAsiento(const Vehicle& c) const;
  void sacudidas(float dt);
  uint16_t sucesos_ = 0;
  void levels(float dt, V3 focus);
  void tick(float h, float grip);
  void physics(int i, float dt, float grip);  // modelo de bicicleta: nivel Simple
  void tyres(int i, float dt, float grip);    // cuatro neumaticos: nivel Completa
  void settle(Vehicle& c, float dt, const float* h, float avg, float ax, float ay, bool soft, bool feel);  // altura, normal y muelles
  bool quiet(const Vehicle& c) const { return c.mode == CarMode::Parked || (c.mode == CarMode::Loose && c.nivel == Nivel::Dormida); }
  bool matters(const Vehicle& a, const Vehicle& b) const {  // entre dos de carril manda el trafico, y entre dos quietos no pasa nada
    const bool fa = a.mode == CarMode::Loose || a.mode == CarMode::Player, fb = b.mode == CarMode::Loose || b.mode == CarMode::Player;
    if ((a.pasa > 0 && b.mode == CarMode::Loose && !b.driver) || (b.pasa > 0 && a.mode == CarMode::Loose && !a.driver)) return false;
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
  void luces(Gfx& g, WorldView& w, const Vehicle& c, const M4& F, const M4& B, float d, float time, bool player) const;
  void drawParked(Gfx& g, WorldView& w);
  const Mesh* malla(WorldView& w, ModelKind k, float d, bool open, int& nivel, uint8_t& was);   // la de su modelo; nivel: que detalle ha salido; was: el que tocaba en la imagen anterior
  void heridas(Gfx& g, const Vehicle& c, const Mesh& m, const M4& K, const M4* hinge, float d, int boost);   // grietas y aranazos
  const M4* bones(const Vehicle& c, ModelKind mesh);   // puertas abiertas y chapa hundida; nulo si no hace falta
  void golpear(Vehicle& c, V3 at, float dv, bool rasca = false);  // hunde la chapa, marca la pintura y, si es para tanto, rompe faros y saltan piezas
  void consecuencias(float dt, V3 eye);       // humo, fuego, reparaciones
  static constexpr int kBones = 10;
  M4 hinge_[kBones][16];                      // coches con alguna puerta abierta o golpeados en esta imagen
  int nhinge_ = 0;
  Vehicle v_[kMax];
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  const ObjSet *set_[(int)CarKind::Count] = {}, *shadow_[(int)CarKind::Count] = {}, *wheel_ = nullptr, *kit_ = nullptr;
  Recolor paintRc_[(int)CarKind::Count][vi::kPaints];  // el motor guarda el puntero hasta acabar el frame
  Recolor sinCristal_[kBones][3];             // pintura y cristales apagados de los que los han perdido, en esta imagen
  int nsin_ = 0;
  static constexpr int kGente = 16;
  Recolor gente_[kGente][2];                  // piel y camisa de quien se ve tras los cristales
  int ngente_ = 0;
};
inline V3 Vehicle::centro() const { return p + (libre ? matriz(q, {}) : onSlope({}, n, yaw)).dir(Vehicles::cdg(kind)); }
// Caja contra caja en planta. Devuelve la separacion minima: normal de b hacia a.
bool obbHit(V3 pa, float ya, float la, float wa, V3 pb, float yb, float lb, float wb, V3& n, float& depth, V3& at);
}  // namespace gp4
