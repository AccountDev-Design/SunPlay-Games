#pragma once
// Criminalidad: que cuenta como infraccion, quien la ve, peleas, robos de coches con conductor,
// detencion y reacciones. Une los sistemas que ya existian; no los sustituye.
//
//   infraccion -> la ve un agente, o un testigo termina de llamar -> estrellas -> patrullas
//   sin testigos no pasa nada
//
// Vive dentro de Session (PSRAM) y no reserva memoria: todo son tablas de tamano fijo.
#include "game/arsenal/armory.h"
#include "game/crime/police.h"
namespace gp4 {
class Session;
struct Input;
class CrimeSystem {
 public:
  void begin(Session* s);
  void clear();                                   // partida nueva, hospital, tras una detencion
  void update(float dt, const Input& in, bool control);
  void indoors(float dt, const Input& in, bool control);  // el jugador esta dentro de un local
  void draw(WorldView& w, Gfx& g) const;

  // ---- Infracciones ----
  void commit(Crime c, V3 at, int victim = kNobody, float scale = 1);
  Wanted wanted;
  Police police;
  bool on = true;                                 // apagado en la intro y en la medicion

  // ---- Combate ----
  void hurtPed(int i, float dmg, V3 push, int16_t from);
  void hurtPlayer(float dmg, V3 push, V3 from);
  void hitCar(int car, float dmg, V3 at, int16_t from);
  void fight(int a, int16_t foe);                 // el peaton `a` va contra `foe`
  bool fire(V3 from, V3 at, float dmg, int16_t who, bool hot, float spread, float pitch = 1);
  float provoke = 0;                              // el jugador ha pegado hace poco

  // ---- Robo con conductor ----
  enum class Driver : uint8_t { Resist, Keep, Abandon, Fear, Anger, Help, Count };
  int jackable(V3 p) const;                       // coche ocupado al alcance, o -1
  bool startJack(int car);
  Driver mood(int car) const;                     // como reaccionara: fijo para cada conductor

  // ---- Detencion ----
  enum class Arrest : uint8_t { None, Surrender, Approach, Cuff, Taken };
  Arrest arrest = Arrest::None;
  void beginArrest(int officer);
  bool canSurrender() const;
  void surrender();
  bool holds() const { return arrest != Arrest::None; }
  float grab = 0;                                 // 0..1: lo tienen agarrado
  bool busted = false;                            // detencion terminada: Game ensena el resultado
  bool canHide() const { return !wanted.stars() || (!police.seen() && wanted.lost > 2.5f); }

  // ---- Equipo ----
  struct Box {
    V3 p;
    float t = 0;                                  // segundos que le quedan; <0: fija, esperando a reaparecer
    uint8_t gear = 0;                             // 0 = hueco libre
    bool fixed = false;
    int16_t ammo = -1;                            // cargas; -1: una caja
    int8_t stash = -1;                            // escondite al que pertenece
  };
  static constexpr int kFixed = 4, kBoxes = kFixed + Arsenal::kStashes + 10;  // de siempre, escondites y caidas
  Box box[kBoxes];
  int boxNear(V3 p) const;
  void take(int k);
  void drop(uint8_t gear, V3 p, int ammo = -1, float time = 70);
  uint8_t gear = 0;                               // en la mano; lo demas que lleva, en arsenal
  int ammo = 0;
  static const char* gearName(int g);
  Arsenal arsenal;
  Armory armory;

  // ---- Pandilla y altercados ajenos al jugador ----
  bool brawl();                                   // dos vecinos se enzarzan; false si no hay candidatos
  int crewAlive() const;

  // ---- Para la pantalla ----
  Cues cue;
  Fx fx;
  const char *line = nullptr, *who = nullptr;     // frase nueva en este paso
  const char* note = nullptr;                     // aviso nuevo en este paso
  bool alertNote = false;                         // el aviso es malo
  float flash = 0;                                // golpe recibido: borde rojo
  int combo = 0;
  int lock = -1;                                  // a quien se apunta
  struct Stats {
    int crimes = 0, unseen = 0, reported = 0, seen = 0, arrests = 0, escapes = 0, jacks = 0, knocked = 0, hits = 0, blocked = 0, brawls = 0, best = 0;
    int count[(int)Crime::Count] = {};
  } stats;
  int spree = 0;                                  // infracciones desde la ultima vez en calma
  void say(const char* w, const char* l) { who = w, line = l; }
  void tell(const char* n, bool bad = false) { note = n, alertNote = bad; }

 private:
  friend class Police;
  void playerFight(float dt, const Input& in, bool control);
  int target(float reach, float cone, float yaw) const;
  void strikeNow();
  void fighters(float dt);
  void shots(float dt);
  void jack(float dt, const Input& in);
  void arresting(float dt);
  void cars(float dt);
  void crew(float dt);
  void boxes(float dt);
  void calls();
  bool los(V3 a, V3 b) const;
  bool facing(V3 p, float yaw, V3 to) const;
  Session* s_ = nullptr;
  struct Pending {                                // infraccion que alguien esta contando por telefono
    Crime c = Crime::Disorder;
    V3 at;
    int16_t caller = kNobody;
    float scale = 1, t = 0;
  } pend_[6];
  float again_[(int)Crime::Count] = {};           // para no contar dos veces lo mismo
  float fresh_[(int)Crime::Count] = {};           // repetir lo mismo enseguida pesa menos
  float cool_ = 0, hitT_ = 0, comboT_ = 0, safe_ = 0, hornT_ = 0, sceneT_ = 0;
  Anim hit_ = Anim::Idle;
  int jackCar_ = -1, pulled_ = -1;               // pulled_: conductor que esta saliendo
  Driver jackHow_ = Driver::Abandon;
  float jackT_ = 0, jackNeed_ = 0;
  int cop_ = -1;
  float arrestT_ = 0;
  uint8_t step_ = 0;
  int lastEnter_ = -1;
  bool wasJack_ = false;
  // Pandilla
  V3 home_[4];
  int nhome_ = 0, at_ = -1;
  int16_t gang_[3] = {-1, -1, -1};
  float gangT_ = 0, stareT_ = 0, brawlT_ = 95;
  char text_[72] = "";
  Rng rng_{101};
};
}  // namespace gp4
