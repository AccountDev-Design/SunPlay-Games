#pragma once
// La armeria: vende, y se acuerda. Si alguien agrede al vendedor, el vigilante lleva al jugador hasta la puerta y lo echa de un
// empujon; suena la alarma, la tienda cierra unas horas y despues el vendedor no quiere tratos con quien lo hizo.
// Aqui no hay botin: el genero no se toca y con la persiana echada no se compra.
#include "game/arsenal/arsenal.h"
namespace gp4 {
enum class Crime : uint8_t;
class Armory {
 public:
  struct Memo {                                   // lo que se guarda; horas desde el dia 0
    float closed = 0, grudge[2] = {0, 0};
    int32_t incidents = 0;
  } memo;
  void begin(Session* s, CrimeSystem* c);
  void reset();                                   // corta la escena en marcha; no olvida
  int poi() const { return poi_; }
  bool here(int poi) const { return poi >= 0 && poi == poi_; }
  bool closed() const { return clock() < memo.closed; }
  bool refuses() const;                           // no atiende al protagonista de ahora
  bool busy() const { return scene_ != Scene::Calm; }  // incidente en marcha: no hay mostrador ni puerta
  bool serve(int id);                             // cobra y entrega; false si no hay dinero o no cabe
  void refuse();                                  // senala la puerta y se lo dice
  void rattle();                                  // la puerta no se abre
  void display(int id);                           // ensena un modelo sobre el mostrador en esta imagen
  bool indoors(float dt, const Input& in, bool control);  // dentro del local
  void update(float dt);                          // en la calle
  void draw(WorldView& w, Gfx& g, bool inside) const;
  static constexpr float kClosed = 12, kGrudge = 36, kUpset = 12;   // horas de juego
  enum class Scene : uint8_t { Calm, Alarm, Grab, Push, Shove, Leave, Street, Lying } scene_ = Scene::Calm;
  struct Stats { int sold = 0, refused = 0, thrown = 0, knocked = 0; } stats;

 private:
  float clock() const;
  void staff();
  void attack(float dt, const Input& in, bool control);
  void hit(float dmg);
  void alarm();
  void report(Crime c, float scale);
  void film(V3 eye, V3 at);
  bool go(int who, V3 to, float speed, float dt);
  void next(Scene s) { scene_ = s, t_ = 0; }
  V3 door(V3* out) const;
  Session* s_ = nullptr;
  CrimeSystem* c_ = nullptr;
  int poi_ = -1, clerk_ = -1, guard_ = -1, ped_ = -1;
  bool staffed_ = false;
  float t_ = 0, hp_ = 0, cool_ = 0, hitT_ = 0, aimT_ = 0, clerkT_ = 0, angle_ = 0, showT_ = 0, dmg_ = 0;
  int show_ = 0, combo_ = 0;
  V3 eye_;
};
}  // namespace gp4
