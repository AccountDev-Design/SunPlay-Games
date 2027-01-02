#pragma once
// La partida en marcha: mundo, protagonista, trafico, peatones, interiores y lo que se puede
// hacer en cada sitio. No sabe nada de menus ni de archivos: eso es de Game.
#include "game/crime/crime.h"
#include "game/gameplay/economy.h"
#include "game/gameplay/gps.h"
#include "game/hvde/cinematic.h"
#include "game/hvde/npc_bridge.h"
#include "game/npc/dialogo.h"
#include "game/npc/multitud.h"
#include "game/traffic/caravana.h"
#include "game/traffic/tren.h"
#include "game/world/letreros.h"
#include "game/player/player.h"
#include "game/render.h"
#include "gp4/hud.h"
namespace gp4 {
enum class Do : uint8_t { None, EnterCar, LeaveCar, Door, Leave, Counter, Clerk, Seat, Bed, Talk, Bench, Fuel, Garage, Bus, Rescue, Mission, Jack, Gear, Surrender, Use, Swap, Loot, Rob, Closed, Tren, Ascensor, Asiento, Count };
struct Prompt {  // lo que ofrece el sitio donde esta el jugador
  Do what = Do::None;
  int id = -1;
  char text[56] = "";
};
class Session {
 public:
  // `common` y el indice del mundo ya estan en memoria. Reserva todo lo demas.
  const char* begin(FileSystem* fs, const Assets* common, WorldData* w, Renderer* r);
  void start(V3 p, float yaw, float hour, uint32_t seed);  // deja el mundo listo alrededor de un punto
  void step(float dt, const Input& in, bool control, bool live = true);  // live=false: solo carga y luz
  void draw(const Camera& c);              // prepara el frame: despues, endScene/geometry/raster
  void drawPlay() { draw(cam.camera()); }
  void overlay(const Hud& h, float dt);    // lluvia, relampagos y fundido
  void luz();                              // y las paletas, a la hora que es: unas pocas en cada imagen
  // Lo de abajo, en tres partes: 0, la gente, y 1, el trafico, no se tocan entre si y pueden ir a la vez; 2, el parque de coches, despues de las dos
  void fondo() { fondo(0), fondo(1), fondo(2); }
  void fondo(int parte);                            // lo que no corre prisa: la multitud da su paso, la caravana conduce, el padron repasa agendas y la
                                           // luz se recalcula. La placa lo hace en el otro nucleo mientras se pintan los indicadores; si nadie
                                           // lo llama, lo hace el siguiente step()
  int addRoom(const Look& l, V3 p, float yaw, bool sit, const char* name);  // alguien dentro del local actual
  Prompt prompt() const { return prompt_; }
  bool act(const Prompt& p);               // ejecuta lo propio de la partida; false = lo resuelve Game (tiendas...)

  // Fundido a negro, cambio de sitio y vuelta cuando el destino esta cargado.
  enum class Go : uint8_t { None, Enter, Leave, Place, Hours };
  void go(Go g, int id, V3 p = {}, float yaw = 0, float hours = 0);
  bool moving() const { return go_ != Go::None || black_ > .02f || player.state == PState::Pass; }
  bool ready() const { return stream.settled(); }
  bool arriving() const { return go_ != Go::None; }  // aun en negro, cambiando de sitio
  int inside() const { return poi_; }      // local en el que esta, o -1
  const WPoi& poi(int i) const { return world->poi[i]; }
  const char* poiType(int i) const { return world->str(world->poi[i].type); }
  const char* poiName(int i) const { return world->str(world->poi[i].name); }
  const char* street() const;              // calle o lugar donde esta el jugador
  V3 where() const { return poi_ >= 0 ? V3{poi(poi_).x, poi(poi_).y, poi(poi_).z} : player.pos(); }
  int deliver(ModelKind k, int paint, float health, float fuel);  // coche propio, aparcado cerca
  void sitio(V3 p, ModelKind k, bool ya);  // hueco junto a la acera para el coche de una mision
  bool curb(V3 p, float half, bool onLane, V3* out, float* yaw) const;  // sitio libre junto a la acera
  bool rescue();                           // devuelve el coche atascado a la calzada mas cercana
  int taxi();                              // llama a un taxi: acude por la calle
  V3 outside(const WPoi& q) const;         // unos pasos por delante de la puerta de un local
  int eject(int car, bool haste);          // el conductor se baja por su puerta: su numero de peaton, o -1
  Look driverLook(int car) const;          // el mismo dentro y fuera
  Look mateLook(int car) const;
  float trafficDensity() const;
  float crowdDensity() const;
  void light(int budget);                  // reparte el recalculo de luces

  const WorldData* world = nullptr;
  const Assets* common = nullptr;
  Renderer* r = nullptr;
  Streamer stream;
  Collision col;
  WorldView view;
  Weather weather;
  Vehicles cars;
  Traffic traffic;
  Letreros letreros;                       // nombres de negocios, calles y estaciones
  Tren tren;                               // la Linea 1
  Caravana caravana;                       // el resto del trafico que se ve
  Siluetas siluetas;
  Crowd crowd;
  Multitud multitud;                       // el resto de la gente que se ve: cientos
  Dialogo dialogo;                         // todo lo que se dice
  Figuras figuras;                         // gente y coches de lejos
  Figurantes figurantes;
  Accidentes accidentes;                   // quien sale despedido o cae: jugador y vecinos, con la misma fisica
  Doors doors;
  People people;
  Player player;
  CameraRig cam;
  CinematicController cine;                // secuencia de los accidentes: la avanza Game con el tiempo de verdad
  Economy eco;
  Gps gps;
  CrimeSystem crime;
  float time = 0, dt = 0;
  float lod = 1;                           // lo ajusta el medidor de rendimiento
  bool intro = false;                      // la camara manda: sin protagonista
  float grace = 0;                     // segundos en los que la policia aun no puede echarle mano: al empezar una huida de la historia
  bool onMission = false;                  // en plena mision nadie lo reconoce por lo de otro dia
  int missionCars = 22, missionPeople = 21;   // y como mucho hay los coches y la gente de antes de ampliar la poblacion (ajustes)
  V3 keep;                                 // objetivo de la mision: ningun vecino se queda parado encima
  float keepR = 0;
  bool brawl = false;                      // pelea de la historia: nadie llama a la policia por ella
  bool heroHidden = false;                 // cinematica dentro de un local: el protagonista es un figurante mas
  bool heroShown = false;                  // en la intro, mostrar tambien al protagonista
  static constexpr int hero = 0;           // un solo protagonista
  // La edad de Mateo, que cambia con la historia: 0 nino, 1 adolescente, 2 adulto. Cada una tiene su cuerpo y su voz
  int edad = 2;
  Look heroLook(int) const { Look l; l.body = (uint8_t)(edad == 0 ? People::kNino : edad == 1 ? People::kJoven : People::kMateo); return l; }
  void crece(int e);                       // cambia de edad; la ropa, la que lleve puesta
  // Lo que es de cada protagonista. El que no se maneja conserva lo suyo y sigue en la ciudad, donde se le dejo.
  struct HeroState {
    Economy eco;
    V3 p;
    float yaw = 0, health = 100;
    Bag bag;
    bool placed = false;
  } other;
  int otherPed = -1;                       // su cuerpo, cuando esta cerca
  struct Rider { Look look; Face face; uint8_t seat = 1; } rider[3];  // acompanantes en el coche del jugador
  int nrider = 0, riderCar = -1;                 // y en cual van: el suyo, o el que acaba de dejar por el parabrisas
  // El coche en el que van ahora. riderCar no se borra al bajarse: ese numero acababa siendo el de otro coche, que ya nadie podia quitar de en medio
  int conAcompanantes() const { return nrider ? riderCar : -1; }
  int homeStage = 0;                       // decorado de la vivienda: avanza con la historia
  int roomOf(int poi) const;               // interior que corresponde a un local
  float traffic01 = 1, people01 = 1;       // ajustes de densidad
  float reach = 780;                       // distancia de dibujo
  bool effects = true;                     // particulas y lluvia
  bool reflect = true, haze = true, water = true;  // ajustes graficos
  Environment environment() const;         // la del clima, con los ajustes aplicados
  // Quien acompana en la misma casa o escena (el otro protagonista, sus padres...)
  bool fill = false;                       // poblar la calle a la vista (pantalla en negro)
  int taxiCar = -1;
  struct Events {                          // lo ocurrido en este paso, para sonido y misiones
    bool horn = false, thunder = false, stepped = false, splash = false, rescued = false, door = false;
    float crash = 0;
    V3 crashAt;
    int hitPeds = 0;
    int use = -1;                          // uso del interior que se acaba de activar
    bool wreck = false;                    // el coche del jugador ha quedado inservible
  } ev;
  struct RoomPed {
    Look look;
    Body body;
    V3 p;
    float yaw;
    bool sit;
    int16_t folk = -1;
    int8_t anim = -1;                      // gesto fijo; -1: a su aire
    float pace = 0;                        // con el gesto Move, a que velocidad va
    Face face;
    const char* name = nullptr;
    bool clerk = false, cop = false;       // atiende; agente que ha entrado
    bool runs = false, gone = false;       // corre a la puerta; ya ha salido
    uint8_t hand = 0;
  } room[10];
  int nroom = 0;
  Look chofer;                             // quien conduce el coche de una cinematica
  int choferDe = -1;
  Vehicle showcase[3];                     // coches expuestos en el concesionario o en el taller
  int nshow = 0;

 private:
  void drivers(Gfx& g);
  void boarders();                         // quien acaba de sentarse en un vehiculo pasa a conducirlo o a acompanar
  void riders(Gfx& g);
  void clearRoad(const Crowd::Context& c);  // un coche abandonado en la calzada no puede dejar la calle parada para siempre
  void curbside(float dt);                 // un coche para junto a la acera y deja a alguien
  struct { int car = -1, ped = -1; float t = 0, next = 9; } drop_;
  void findPrompt();
  void rescue(const char* why);
  void arrive();
  Prompt prompt_;
  int poi_ = -1;
  Go go_ = Go::None;
  int passId_ = -1;                        // local por cuya puerta esta pasando el protagonista
  bool passOut_ = false;
  int goId_ = -1;
  V3 goP_;
  float goYaw_ = 0, goHours_ = 0, black_ = 1, wait_ = 0;
  bool wantBlack_ = false, atBlack_ = false;
  float stuck_ = 0, flipT_ = 0;
  Obstacle obs_[Vehicles::kMax + Crowd::kMax + 14];
  Rng rng_{3};
  float relightT_ = 0, far_ = 1, fondo_ = 0;
  bool luz_ = false;
  V3 fondoAt_;
  bool lampOn_ = false;
  V3 rain_[110];
  bool rainInit_ = false;
};
}  // namespace gp4
