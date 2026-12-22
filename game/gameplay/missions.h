#pragma once
// Misiones: guiones hechos de pasos sencillos (hablar, ir, subir, seguir, fotografiar...).
// Los trabajos (taxi, repartos, carreras) usan los mismos pasos, generados al momento.
#include "game/session.h"
namespace gp4 {
enum class Op : uint8_t {
  End, Say, Cast, Talk, Go, Car, Board, Pick, Drop, Timer, NoTimer, Fragile, Tail, Checks, Photo, Weather, Hour, Pay, Leave, Gift, Buy
};
enum GoFlag : uint8_t { GF_CAR = 1, GF_FOOT = 2, GF_OWN = 4, GF_STOP = 8 };  // en coche, a pie, con el coche de la mision, detenido
struct Step {
  Op op = Op::End;
  const char* a = nullptr;
  const char* b = nullptr;
  float x = 0, y = 0;
  int k = 0;
};
struct Mission {
  const char *title, *start, *brief;  // `start`: donde empieza
  const Step* step;
  int reward;
  uint32_t needs;                     // misiones que hay que tener superadas
};
extern const Mission kMission[];
extern const int kMissions;
struct Circuit {
  const char* name;
  const float (*pt)[2];
  int n;
  float gold, seconds;                // tiempo de oro y limite
  int prize;
};
extern const Circuit kCircuit[];
extern const int kCircuits;
struct Spot {  // lugares por descubrir
  const char *name, *text;
  float x, z;
};
extern const Spot kSpot[];
extern const int kSpots;
struct Character {
  const char* name;
  Look look;
};
const Character& character(const char* name);

enum class JobKind : uint8_t { None, Story, Taxi, Delivery, Race };
class Missions {
 public:
  void begin(Session* s) { s_ = s; }
  void reset();
  void update(float dt, const Input& in);   // con la partida en marcha
  bool startStory(int i);
  bool startTaxi();
  bool startDelivery();
  bool startRace(int circuit);
  void abort(const char* why);              // cancelar o fallar
  void retry();                             // tras un fallo
  void giveUp() { failed_ = false; }
  bool active() const { return job != JobKind::None; }
  bool failed() const { return failed_; }
  bool available(int i) const { return !(done >> i & 1) && (kMission[i].needs & done) == kMission[i].needs; }
  int offered() const;                      // siguiente mision de la historia, o -1
  V3 startOf(int i) const;
  bool act(const Prompt& p);                // el jugador usa E cerca de alguien del reparto
  bool prompt(Prompt& p) const;             // sustituye al aviso normal si procede
  void drawWorld(Gfx& g, WorldView& w) const;
  V3 anchor(const char* a, float* yaw = nullptr) const;
  V3 kerb(V3 p) const;
  void stageTail(const Step& q);                      // la calle delante de un sitio: donde para un coche
  V3 control(int circuit, int i) const;     // punto de control, siempre sobre la calzada

  const Step* step() const { return st_; }  // para las pruebas automaticas
  int vehicle() const { return car_; }
  int cast(int k) const { return cast_[k]; }

  JobKind job = JobKind::None;
  int index = -1;                           // mision o circuito
  uint32_t done = 0, spots = 0;             // superadas y lugares vistos
  uint16_t races = 0;                       // circuitos ganados
  float best[8] = {};                       // mejores tiempos
  int fares = 0, parcels = 0;
  // Lo que hay que ensenar en pantalla
  const char* objective = nullptr;
  const char *speaker = nullptr, *line = nullptr;
  float lineT = 0;
  float timer = -1;
  int count = 0, total = 0;
  bool hasTarget = false;
  V3 target;
  float targetR = 3;
  char banner[64] = "", sub[72] = "";       // rotulo grande: superada, fallida, lugar...
  float bannerT = 0;
  bool good = true;
  bool finished = false;                    // para el guardado automatico; lo borra Game
  int camCar = -1;                          // coche que se sigue

 private:
  void next();
  void enter();                             // prepara el paso actual
  void setTarget(V3 p, float r, const char* name);
  void clearTarget();
  void fail(const char* why);
  void finish();
  void cleanup();
  bool curb(float dmin, float dmax, V3& p, V3 from);  // acera al azar
  void show(const char* t, const char* s, bool ok);
  bool inOwnCar() const { return s_->player.driving() && car_ >= 0 && s_->player.car() == car_; }
  Session* s_ = nullptr;
  const Step* st_ = nullptr;
  Step dyn_[40];
  char text_[8][56];
  int ntext_ = 0;
  int cast_[6] = {-1, -1, -1, -1, -1, -1};
  bool aboard_[6] = {};
  int car_ = -1, tail_ = -1, check_ = 0;
  float t_ = 0, fragile_ = 0, tailT_ = 0, raceT_ = 0;
  const char* timeout_ = nullptr;
  bool failed_ = false;
  JobKind lastJob_ = JobKind::None;
  int lastIndex_ = -1;
  int reward_ = 0;
  Rng rng_{77};
  V3 dynP_[8];
};
}  // namespace gp4
