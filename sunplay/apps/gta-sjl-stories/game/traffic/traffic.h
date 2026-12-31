#pragma once
// Trafico: conductores con caracter propio, semaforos, reserva de cruces y un vigilante
// que deshace los bloqueos. Nadie se atraviesa ni desaparece a la vista.
#include "game/traffic/lanes.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
class Folk;
class Caravana;
enum class Temper : uint8_t { Normal, Cautious, Impatient, Distracted, Pro, Count };
enum class Job : uint8_t { Wander, Bus, Taxi, Goto, Emergency, Police };  // Police: suelto y conducido por game/crime
struct Driver {
  bool on = false, inCurve = false, granted = false, counted = false;
  Temper temper = Temper::Normal;
  Job job = Job::Wander;
  Lane lane = -1, next = -1;
  float s = 0;                      // posicion del eje delantero en el carril o en la curva
  float v = 0;
  float dlat = 0, dlatTo = 0;       // desplazamiento lateral: cambios de carril y rodeos
  float wait = 0, blocked = 0, react = 0, honk = 0, pause = 0, laneT = 0;
  int16_t obstacle = -1;            // vehiculo que se esta rodeando
  V3 rear;                          // eje trasero: arrastrado por el delantero
  Curve curve;
  float turn = 0;
  uint16_t path[RoutePlanner::kMaxPath];  // ruta fijada (autobus, taxi, mision)
  int16_t npath = 0, ipath = 0;
  float goalS = -1;                 // detenerse aqui en el ultimo tramo
  bool arrived = false;
  int8_t busLine = -1, stop = -1;
  uint8_t tries = 0;                // veces seguidas que ha vuelto al carril y lo han vuelto a sacar
  float recover = 0;                // vuelve al carril tras un choque
  float pace = 1;                   // prisa extra que pone una mision (coche al que se sigue)
  uint32_t ticket = 0;              // orden de llegada al cruce
  float scare = 0;                  // segundos conduciendo asustado: corre y no respeta tanto
  float yield = 0;                  // se arrima para dejar pasar a una sirena
};
struct Obstacle {                   // lo que no va por carril: jugador, peatones, coches sueltos
  V3 p, v;
  float r;
  int16_t car;
  bool person;
};
struct BusStop {
  V3 p;                             // marquesina
  Lane lane;
  float s;
  uint8_t line, order;
};

class Traffic : public PageUser {
 public:
  void pageIn(int slot) override;                // carriles, semaforos y paraderos de una pagina recien puesta
  void pageOut(int slot) override;               // nadie se queda conduciendo por una que se suelta
  bool begin(WorldData* w, const Collision* c, Vehicles* v, uint32_t seed);
  void clear();
  void reseed(uint32_t seed);       // banco de pruebas: azar y semaforos como recien arrancado
  struct Context {
    V3 focus, camera, vel;
    const Gfx* gfx;                 // para no crear ni quitar coches a la vista
    float hour, wet, rain, night, density;
    int playerCar;
    bool fill = false;              // pantalla en negro: se puede poblar a la vista
    int day = 1;
  };
  void update(float dt, const Context& c, const Obstacle* obs, int nobs);
  const Fleet& fleet() const { return v_->fleet; }
  const uint8_t* signals() const { return color_; }  // [cruce*8 + brazo]
  bool walk(int node, int arm) const;                // un peaton puede cruzar ese brazo
  bool crossingClear(int node, int arm, V3 a, V3 b) const;  // no viene nadie
  // Coche con conductor que va a un punto (mision, taxi). -1 si no se pudo.
  void release(int i);                           // deja de conducir; el coche sigue donde este
  void quita(int i) { letGo(i); }                // y este, ademas, desaparece
  int spawnGoto(ModelKind k, int paint, V3 from, V3 to, Job job, Temper t = Temper::Normal);
  bool route(int car, V3 to);
  Driver& driver(int car) { return d_[car]; }
  const BusStop* stops() const { return stop_; }
  void dumpLines() const;
  int nstops() const { return nstop_; }
  int nextStop(int car, float* meters) const;  // proxima parada del autobus, -1 si no hay
  int busAt(int stop) const;        // autobus detenido en esa parada, o -1
  // Quien conduce: vecino del padron (o -1 si es de servicio). Su aspecto y su voz son siempre los mismos.
  Folk* folk = nullptr;
  Caravana* caravana = nullptr;     // el trafico ligero de alrededor: de ahi vienen los coches completos y ahi vuelven
  bool crossed(int node, const V3* pt, int n, Lane from) const;   // algun coche completo tiene reservado un paso que corta ese recorrido
  int folkOf(int car) const { return (*v_)[car].who >= 0 ? (*v_)[car].who : (*v_)[car].fleet >= 0 ? v_->fleet.driver((*v_)[car].fleet) : -1; }
  Lanes lanes;
  RoutePlanner planner;
  int limit = 26;                   // lo ajusta el medidor de rendimiento
  float ease = 1;                   // menos trafico durante los circuitos
  int guests = 0;                   // patrullas activas: por cada una circulan menos coches normales
  bool mision = false;               // en plena mision las patrullas conducen como en la 1.4.0: la dificultad no cambia
  float blame[Vehicles::kMax] = {};  // coche sin nadie que tiene a otro parado: segundos que lleva estorbando (Session::clearRoad lo quita)
  void detach(int car);             // el coche deja de ser del trafico (lo conduce otro o se queda sin nadie)
  void letGo(int i);                // deja de tener cuerpo: sigue circulando en el parque
  int hire(CarKind k, V3 near, float minD) const { return v_->fleet.find(k, near, minD); }   // un vehiculo de servicio que ya circula: taxi, autobus
  void assume(int car, int id) { embody(car, id); }   // lo mismo, para quien crea el coche por su cuenta (taxi pedido por telefono)
  void join(int car, Job j);        // un coche suelto con conductor vuelve al trafico: busca su carril conduciendo
  // Incidente: cada conductor cercano frena, se da prisa, toca la bocina o cambia de ruta segun su caracter.
  void alarm(V3 at, float radius, float seconds);
  struct Siren {
    V3 p, f;
  } siren[6];                       // sirenas en marcha en este paso; las pone game/crime
  int nsiren = 0;
  struct Stats {
    int near = 0, mid = 0, active = 0, maxWait = 0, recycled = 0, replans = 0, passes = 0, granted = 0, braked = 0, rushed = 0, avoided = 0, yielded = 0;
  } stats;

 private:
  struct Pass {  // reserva de un cruce
    int16_t car = -1, node = -1;
    Lane from, to;
    V3 pt[7];
    bool inside = false;
    float r = 1;
    float t = 0;              // segundos con paso y sin moverse
  };
  struct Light {
    uint8_t phase, nphase, arms;
    float t;
    uint8_t group[8];
  };
  void lights(float dt);
  void think(int i, float dt, const Context& c, const Obstacle* obs, int nobs);
  void move(int i, float dt, bool near);
  void chooseNext(int i);
  void enterLane(int i, Lane l, float s);
  float leaderGap(int i, float& lv, int& who) const;
  bool request(int i, float dist);
  bool exitRoom(int i) const;
  void recover(int i, float dt, const Context& ctx);
  void populate(float dt, const Context& c);
  void buses(float dt, const Context& c);
  bool hiddenFrom(const Context& c, V3 p, float r) const;
  bool spotFree(Lane l, float s, float len) const;
  void swap(const Context& c, int active);
  float reach_ = 48;                // a menos de esto, coche completo
  void embody(int i, int id);       // ese vehiculo es el numero `id` del parque: su conductor, y a veces alguien de los suyos al lado
  int create(ModelKind k, int paint, Lane l, float s, Temper t, Job j);
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  Vehicles* v_ = nullptr;
  Rng rng_{5};
  Driver d_[Vehicles::kMax];
  Pass pass_[Vehicles::kMax];
  Light* light_ = nullptr;
  uint8_t* color_ = nullptr;
  float spawnT_ = 0;
  uint32_t ticket_ = 1;
  struct Avoid {  // zonas con lio: los conductores eligen otra calle
    V3 p;
    float r = 0, t = 0;
  } avoid_[4];
  float avoided(Lane l) const;
  int frame_ = 0;
  // Autobuses y combis: cada uno lleva apuntado por donde va a seguir, siempre por avenidas, y para en los paraderos que encuentra. Los paraderos
  // son los de la realidad (202 en el distrito); solo existen los de las paginas cargadas.
  static constexpr int kLines = 6, kBuses = 6, kStops = 64;
  struct Line { uint16_t path[64]; int n = 0; } line_[kLines];
  struct Bus { int line = 0, car = -1; float t = 0; } bus_[kBuses];
  BusStop stop_[kStops];
  int seguir(Lane l, uint16_t* out, int n, int max) const;   // alarga un recorrido por la avenida
  bool enRuta(int stop, int line) const { return stop_[stop].lane >= 0 && lineAt(line, stop) >= 0; }
  bool busWaits(int i) const;
  float lineAt(int line, int k) const;  // metros desde el inicio de la linea hasta la parada k
  int nstop_ = 0;
};
}  // namespace gp4
