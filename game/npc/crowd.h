#pragma once
// Peatones: pasean por las aceras, esperan y cruzan por los pasos, charlan, se sientan,
// entran en los locales, cogen el autobus y se apartan de los coches.
#include "game/player/people.h"
#include "game/traffic/traffic.h"
namespace gp4 {
enum class PedDo : uint8_t { Walk, Corner, WaitCross, Cross, Idle, Talk, Sit, ToDoor, BusWait, ToBus, FromBus, Dodge, Flee, Down, Scripted, Aboard };
struct Ped {
  bool on = false, talkable = true;
  PedDo st = PedDo::Walk;
  Look look;
  Body body;
  V3 p, v, goal, home;      // home: punto de su camino al que vuelve tras apartarse
  float yaw = 0, pace = 1.4f, t = 0, scare = 0;
  int16_t edge = -1, next = -1, mate = -1, stop = -1;
  int8_t side = 1, dir = 1, nside = 1, ndir = 1;  // lado de la acera (+1 derecha de a->b) y sentido
  float s = 0, u = .5f;     // avance por el tramo y posicion a lo ancho de la acera
  uint32_t id = 0;
};
class Crowd {
 public:
  static constexpr int kMax = 32;
  bool begin(const WorldData* w, const Collision* c, Vehicles* v, Traffic* t, uint32_t seed);
  void clear();
  struct Context {
    V3 focus, camera, player, playerVel;
    const Gfx* gfx;
    float hour, rain, density;
    int playerCar;      // -1 a pie
    bool horn;
    bool fill = false;  // pantalla en negro: se puede poblar a la vista
  };
  void update(float dt, const Context& c);
  void draw(Gfx& g, WorldView& w, People& p) const;
  int obstacles(Obstacle* o, int max) const;  // peatones en la calzada
  int nearest(V3 p, float maxD) const;        // alguien con quien hablar
  void talkTo(int i, V3 from, float time);
  // Personaje de una mision: no se recicla y solo hace lo que se le dice.
  int script(const Look& l, V3 p, float yaw);
  void walkTo(int i, V3 p, float pace = 1.5f);
  bool arrived(int i) const { return ped[i].t <= 0; }
  void dismiss(int i);  // vuelve a ser un peaton normal
  Ped ped[kMax];
  int limit = 20;
  int hitCount = 0;     // atropellos desde la ultima lectura (los cuenta la partida)
  struct Stats {
    int active = 0, near = 0, crossings = 0, indoors = 0, boarded = 0, dodges = 0;
  } stats;

 private:
  V3 onPath(const Ped& p, float s) const;
  float walkLat(int e, float u) const;
  void atNode(Ped& p);
  void step(int i, float dt, const Context& c, bool near);
  void go(Ped& p, V3 to, float speed, float dt, bool near);
  void danger(int i, float dt, const Context& c);
  void populate(float dt, const Context& c);
  void resume(Ped& p);
  bool hidden(const Context& c, V3 p) const;
  int alloc(uint32_t seed);
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  Vehicles* v_ = nullptr;
  Traffic* t_ = nullptr;
  Rng rng_{9};
  float spawnT_ = 0;
  uint32_t ids_ = 1;
  int frame_ = 0;
};
}  // namespace gp4
