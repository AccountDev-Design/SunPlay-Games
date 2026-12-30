#pragma once
// Criminalidad: que cuenta como infraccion, quien la ve, peleas, robos de coches con conductor,
// detencion y reacciones. Une los sistemas que ya existian; no los sustituye.
//
//   infraccion -> la ve un agente, o un testigo termina de llamar -> estrellas -> patrullas
//   sin testigos no pasa nada
//
// Vive dentro de Session (PSRAM) y no reserva memoria: todo son tablas de tamano fijo.
#include "game/crime/cases.h"
#include "game/arsenal/armory.h"
#include "game/crime/police.h"
#include "game/npc/dialogo.h"
namespace gp4 {
class Session;
struct Input;
class CrimeSystem {
 public:
  void begin(Session* s);
  void clear();                                   // partida nueva, hospital, tras una detencion
  void update(float dt, const Input& in, bool control);
  void indoors(float dt, const Input& in, bool control);  // el jugador esta dentro de un local
  void outsideCall() { ring(4); }                 // un cliente ha escapado y avisa desde la calle
  void leftShop(int poi);                         // y acaba de salir
  void draw(WorldView& w, Gfx& g) const;
  void alumbra(WorldView& w, Gfx& g) const { for (int h = 0; h < Police::kAire; ++h) police.aire[h].alumbra(w, g, h && police.aire[0].faro() && len(police.aire[0].haz - police.aire[h].haz) < 7); }   // antes que la gente

  // ---- Infracciones ----
  void commit(Crime c, V3 at, int victim = kNobody, float scale = 1);
  Wanted wanted;
  Amenaza amenaza;                                // con que fuerza se le responde: una decision para toda la policia
  Police police;
  void sabe(Crime c) { amenaza.sabe(c); }         // la policia se ha enterado de ese delito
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
  enum class Arrest : uint8_t { None, Surrender, Approach, Cuff, Taken, Ticket };  // Ticket: solo una multa
  Arrest arrest = Arrest::None;
  void beginArrest(int officer);
  bool minor() const;                             // poca cosa: se arregla con una multa
  void ticket(int officer);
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
  void collect(int k);                            // se agacha a por el equipo de esa caja
  void take(int k);
  void drop(uint8_t gear, V3 p, int ammo = -1, float time = 70);
  static constexpr int kPistolas = 4;             // de los agentes, en el suelo a la vez: la mas vieja se retira
  void soltarPistola(V3 p, int cargas);
  uint8_t gear = 0;                               // en la mano; lo demas que lleva, en arsenal
  int ammo = 0;
  static const char* gearName(int g);
  Arsenal arsenal;
  Armory armory;

  // ---- Cosas ajenas (loot.cpp) ----
  struct Pockets { int cash = 0; int8_t good = -1, item = -1; };
  Pockets pockets(int ped) const;                 // lo que lleva encima
  bool helpless(int ped) const;                   // aturdido en el suelo y con sus cosas al lado
  int lootable(V3 p) const;                       // a quien se le puede recoger algo desde aqui, o -1
  bool loot(int ped);                             // se agacha y lo recoge
  V3 spilled(int ped) const;                      // donde han caido

  // ---- Atracos (heist.cpp) y expedientes (cases.cpp) ----
  Cases cases;
  bool robbable(int poi) const;                   // hay caja, hay dependiente y no esta precintado
  bool refused();                                 // el dependiente se acuerda y no le vende
  bool robbing() const { return heist_.st != Heist::None && heist_.st != Heist::Done; }
  bool threatened() const { return heist_.st != Heist::None; }
  Seen appearance() const;                        // como se le ve ahora
  float clock() const;                            // horas del juego desde el dia 0
  float suspicion() const { return police.susp_; }
  int dues() const { return tab_; }               // multas de esta racha
  void settled() { tab_ = 0, worst_ = 0; }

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
    int crimes = 0, unseen = 0, reported = 0, seen = 0, arrests = 0, escapes = 0, jacks = 0, knocked = 0, hits = 0, blocked = 0, brawls = 0, best = 0, looted = 0, lootCash = 0, heists = 0, robberies = 0, heistCash = 0, tickets = 0, known = 0;
    int count[(int)Crime::Count] = {};
  } stats;
  int spree = 0;                                  // infracciones desde la ultima vez en calma
  void say(const char* w, const char* l) { who = w, line = l; }   // solo los protagonistas: lo demas sale del guion de la calle
  void voz(uint32_t caso, const Emisor& e, const char* who = nullptr, float delay = 0, Prio p = Prio::Suceso, Canal k = Canal::Calle);   // en voz alta, para quien este cerca
  void trato(uint32_t caso, const Emisor& e, const char* who, float delay = 0, Prio p = Prio::Suceso) { voz(caso, e, who, delay, p, Canal::Jugador); }   // cara a cara con el jugador: tambien se lee
  Emisor clerk() const;                           // quien atiende el local
  bool robado() const { return robo_.car >= 0 && robo_.stage >= 1; }   // conduce un coche que acaba de quitarle a alguien
  void tell(const char* n, bool bad = false) { note = n, alertNote = bad; }

 private:
  friend class Police;
  friend class Armory;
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
  void hands();
  void wakeUp(int ped);
  bool wasDown_[40] = {};
  void calls();
  bool los(V3 a, V3 b) const;
  bool facing(V3 p, float yaw, V3 to) const;
  Session* s_ = nullptr;
  struct Pending {                                // infraccion que alguien esta contando por telefono
    Crime c = Crime::Disorder;
    V3 at;
    int16_t caller = kNobody;
    float scale = 1, t = 0;
    Seen look;                                    // lo que alcanzo a ver
    uint8_t clues = 0;
  } pend_[6];
  struct Heist {
    enum St : uint8_t { None, Freeze, Fill, Hand, Done } st = None;
    int poi = -1, cash = 0, officers = 0, cuffer = -1;
    float t = 0, filled = 0, idle = 0, press = 0, home = 0, hold = 0;
    float alarm = -1, since = 0;                  // segundos hasta el aviso (<0: nadie ha avisado) y desde que se dio
    bool stubborn = false, ready = false, taking = false, filed = false;
    uint32_t line = 0;                            // lo que va a contestar el dependiente: caso del guion
  } heist_;
  struct Late { V3 at; float t = 0, scale = 1; bool on = false; } late_;  // el aviso del local, ya en la calle
  void heist(float dt, const Input& in, bool control);
  void enter(float dt);
  void stormIn();
  void ring(float in);
  void file(int poi);
  void leaveTill();
  V3 counter() const;
  float response(int poi) const;
  void ticketing(float dt);
  void minutes(float dt);                         // pasa el tiempo para los expedientes
  int tab_ = 0, worst_ = 0;                       // multas acumuladas y lo mas grave de esta racha
  float clueT_ = 0, ageT_ = 0;
  bool refusal_ = false;
  float again_[(int)Crime::Count] = {};           // para no contar dos veces lo mismo
  float fresh_[(int)Crime::Count] = {};           // repetir lo mismo enseguida pesa menos
  float cool_ = 0, hitT_ = 0, comboT_ = 0, safe_ = 0, hornT_ = 0, sceneT_ = 0;
  Anim hit_ = Anim::Idle;
  // Despues de quitarle el coche a alguien: se lo ve sentarse en el, arrancar y marcharse, y no se queda callado
  struct Robo { int16_t car = -1; Emisor dueno; float t = 0; uint8_t stage = 0; V3 at; } robo_;
  void stolen(float dt);
  float callT_ = 0, chocaT_ = 0;
  int jackCar_ = -1, pulled_ = -1;               // pulled_: conductor que esta saliendo
  Driver jackHow_ = Driver::Abandon;
  float jackT_ = 0, jackNeed_ = 0;
  int cop_ = -1;
  int prey_ = -1, crate_ = -1;                    // de quien, o de que caja, esta recogiendo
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
