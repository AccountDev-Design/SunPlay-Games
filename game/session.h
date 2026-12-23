#pragma once
// La partida en marcha: mundo, protagonista, trafico, peatones, interiores y lo que se puede
// hacer en cada sitio. No sabe nada de menus ni de archivos: eso es de Game.
#include "game/crime/crime.h"
#include "game/gameplay/economy.h"
#include "game/gameplay/gps.h"
#include "game/npc/crowd.h"
#include "game/player/player.h"
#include "game/render.h"
#include "gp4/hud.h"
namespace gp4 {
enum class Do : uint8_t { None, EnterCar, LeaveCar, Door, Leave, Counter, Clerk, Seat, Bed, Talk, Bench, Fuel, Garage, Bus, Rescue, Mission, Jack, Gear, Surrender, Count };
struct Prompt {  // lo que ofrece el sitio donde esta el jugador
  Do what = Do::None;
  int id = -1;
  char text[56] = "";
};
class Session {
 public:
  // `common` y el indice del mundo ya estan en memoria. Reserva todo lo demas.
  const char* begin(FileSystem* fs, const char* worldPath, const Assets* common, const WorldData* w, Renderer* r, uint32_t arenaBytes);
  void start(V3 p, float yaw, float hour, uint32_t seed);  // deja el mundo listo alrededor de un punto
  void step(float dt, const Input& in, bool control, bool live = true);  // live=false: solo carga y luz
  void draw(const Camera& c);              // prepara el frame: despues, endScene/geometry/raster
  void drawPlay() { draw(cam.camera()); }
  void overlay(const Hud& h, float dt);    // lluvia, relampagos y fundido
  Prompt prompt() const { return prompt_; }
  bool act(const Prompt& p);               // ejecuta lo propio de la partida; false = lo resuelve Game (tiendas...)

  // Fundido a negro, cambio de sitio y vuelta cuando el destino esta cargado.
  enum class Go : uint8_t { None, Enter, Leave, Place, Hours };
  void go(Go g, int id, V3 p = {}, float yaw = 0, float hours = 0);
  bool moving() const { return go_ != Go::None || black_ > .02f; }
  bool ready() const { return stream.settled(); }
  int inside() const { return poi_; }      // local en el que esta, o -1
  const WPoi& poi(int i) const { return world->poi[i]; }
  const char* poiType(int i) const { return world->str(world->poi[i].type); }
  const char* poiName(int i) const { return world->str(world->poi[i].name); }
  const char* street() const;              // calle o lugar donde esta el jugador
  V3 where() const { return poi_ >= 0 ? V3{poi(poi_).x, poi(poi_).y, poi(poi_).z} : player.pos(); }
  int deliver(CarKind k, int paint, float health, float fuel);  // coche propio, aparcado cerca
  bool rescue();                           // devuelve el coche atascado a la calzada mas cercana
  int taxi();                              // llama a un taxi: acude por la calle
  V3 outside(const WPoi& q) const;         // unos pasos por delante de la puerta de un local
  int eject(int car);                      // el conductor se baja y queda junto a su puerta: su numero de peaton, o -1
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
  Crowd crowd;
  People people;
  Player player;
  CameraRig cam;
  Economy eco;
  Gps gps;
  CrimeSystem crime;
  float time = 0, dt = 0;
  float lod = 1;                           // lo ajusta el medidor de rendimiento
  bool intro = false;                      // la camara manda: sin protagonista
  bool hero = false;                       // en la intro, mostrar tambien al protagonista
  bool fill = false;                       // poblar la calle a la vista (pantalla en negro)
  int taxiCar = -1;
  struct Events {                          // lo ocurrido en este paso, para sonido y misiones
    bool horn = false, thunder = false, stepped = false, splash = false, rescued = false, door = false;
    float crash = 0;
    V3 crashAt;
    int hitPeds = 0;
  } ev;
  struct RoomPed {
    Look look;
    Body body;
    V3 p;
    float yaw;
    bool sit;
  } room[8];
  int nroom = 0;
  Vehicle showcase[3];                     // coches expuestos en el concesionario o en el taller
  int nshow = 0;

 private:
  void drivers(Gfx& g);
  void findPrompt();
  void rescue(const char* why);
  void arrive();
  Prompt prompt_;
  int poi_ = -1;
  Go go_ = Go::None;
  int goId_ = -1;
  V3 goP_;
  float goYaw_ = 0, goHours_ = 0, black_ = 1, wait_ = 0;
  bool wantBlack_ = false, atBlack_ = false;
  float stuck_ = 0, flipT_ = 0;
  Obstacle obs_[Vehicles::kMax + Crowd::kMax + 2];
  Rng rng_{3};
  bool curb(V3 p, float half, bool onLane, V3* out, float* yaw) const;
  float relightT_ = 0;
  bool lampOn_ = false;
  V3 rain_[110];
  bool rainInit_ = false;
};
}  // namespace gp4
