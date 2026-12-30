#pragma once
// Policia: patrullas (coches, motos y unidades especiales) y agentes a pie.
//
// Las patrullas usan lo que ya habia: de lejos van por el carril con el trafico (Job::Emergency) y
// solo al llegar pasan a la fisica completa, conducidas con los mismos mandos que tiene el jugador.
// Los agentes son peatones dirigidos (PedDo::Agent). Todo se decide por turnos: en cada paso piensan
// uno o dos, nunca todos a la vez.
//
// Que puede usar cada uno no lo decide el: lo decide Amenaza, para todos a la vez, y tools() lo convierte en lo que lleva en la mano.
// Todos llevan pistola, enfundada. Lo que hace cada agente tiene nombre (Deber): sale de una sola funcion, officerThink().
#include "game/crime/amenaza.h"
#include "game/crime/fx.h"
#include "game/crime/helicoptero.h"
#include "game/crime/radio.h"
#include "game/crime/wanted.h"
namespace gp4 {
class Session;
class CrimeSystem;
struct Unit {
  enum class St : uint8_t {
    Free,
    Rail,   // acude por las calles, dentro del trafico
    Drive,  // persigue con fisica completa
    Stop,   // frena para que bajen
    Out,    // agentes a pie
    Block   // cruzada en la calle: control
  } st = St::Free;
  enum class Kind : uint8_t { Car, Moto, Special } kind = Kind::Car;
  int16_t car = -1;
  int16_t crew[2] = {-1, -1};
  uint8_t seats = 0;       // agentes dentro
  bool sees = false;       // ve al jugador (ultima comprobacion)
  float t = 0, plan = 0, look = 0, stuck = 0, back = 0, away = 0;
  float flank = 0, dodge = 0;
  int crumb = -1;          // rastro que sigue
  int8_t post = -1;        // expediente que investiga en el lugar de los hechos; -1: patrulla normal
  V3 aim;
};
// Lo que esta haciendo un agente a pie
enum class Deber : uint8_t { Patrulla, Investiga, Advierte, Persigue, Arresta, Inmoviliza, Refuerzos, Flanquea, Registra, Combate, Vigila, Vuelve, Count };
class Police {
 public:
  static constexpr int kUnits = 6, kOfficers = 8, kTrail = 48;
  void begin(Session* s, CrimeSystem* c) { s_ = s, c_ = c; }
  void clear();
  void update(float dt);
  bool seen() const { return seenT_ > 0; }          // algun agente ve al jugador
  bool witness(V3 at);                              // comprobacion inmediata: hay un agente que vea ese punto?
  int nearest(V3 p, float maxD, bool standing = true) const;  // agente a pie mas cercano, o -1
  bool officer(int ped) const;
  void provoked(V3 at);                             // han agredido a un agente: refuerzos y respuesta
  bool hostile() const { return angry_ > 0; }
  // ---- Equipo y comportamiento ----
  static constexpr int kAire = 2;                   // helicopteros: uno con cuatro estrellas, otro con cinco
  Helicoptero aire[kAire];
  int enAire() const { int n = 0; for (const Helicoptero& h : aire) n += h.on(); return n; }
  Deber deber(int ped) const { return ped >= 0 && ped < 40 && officer(ped) ? mente_[ped].d : Deber::Patrulla; }
  static const char* nombre(Deber d);
  uint8_t tool(const Ped& p) const;                 // lo que toca llevar en la mano ahora: nada, baston, pistola o arma larga
  void outfit(Ped& p);                              // su equipo completo, al empezar el turno
  int leave(Ped& p);                                // lo que deja en el suelo al caer: numero de arma, o 0. Solo una vez
  int land(Role r, uint32_t badge, V3 p, float yaw, int heli);   // un agente que baja del helicoptero: aun colgado de la cuerda
  bool room() const { return nOut_ < kOfficers; }
  void hurry() { sendT_ = 0; }                      // sale ya la siguiente patrulla
  void await(int poi, int cars);                    // ya estaban en la puerta cuando ha salido
  float closest() const;                            // distancia del agente o patrulla que esta mas cerca
  void standDown();                                 // se acabo: vuelven a la patrulla normal
  void thrown(int car, int seat, int ped);  // uno de la patrulla ha salido despedido en un choque
  bool isUnit(int car) const;
  Unit unit[kUnits];
  RedPolicial red;                                  // lo que se cuentan entre ellos y lo que sabe cada uno. No es para la pantalla
  // Lo que el jugador puede percibir: un agente o una patrulla a la vista, o una sirena que se oye. Es lo unico que ensena el minimapa
  bool percibido(int ped) const { return ped >= 0 && ped < 40 && pie_[ped] > 0; }
  bool percibida(int u) const { return patrulla_[u] > 0; }
  bool percibidoAire(int h) const { return aire[h].on() && aire[h].percibido > 0; }
  bool cerca() const { for (float t : pie_) if (t > 0) return true; for (float t : patrulla_) if (t > 0) return true; for (int h = 0; h < kAire; ++h) if (percibidoAire(h)) return true; return false; }
  struct Stats {
    int units = 0, officers = 0, dispatched = 0, adopted = 0, blocks = 0, boarded = 0, chases = 0, radios = 0, looks = 0;
    int flights = 0, roped = 0, tackles = 0, warnings = 0, dropped = 0, deber[(int)Deber::Count] = {};   // salidas de helicoptero, agentes bajados por cuerda, placajes, avisos, pistolas en el suelo y cambios de estado
  } stats;

 private:
  friend class CrimeSystem;
  friend class Helicoptero;
  void sky(float dt);                               // cuando sale y cuando vuelve cada helicoptero
  void tools(float dt);                             // sacan, cambian y enfundan: todos segun Amenaza, cada uno a su tiempo
  void pasa(int i, Deber d);
  bool gesto(int i, std::initializer_list<Anim> de);   // uno que ni el ni el de al lado acaben de hacer
  void dispatch(int want);
  bool send(Unit::Kind k);
  bool adopt();
  bool route(Lane l, float s, V3 to, float* meters);  // cuanto hay por las calles
  void roadblock();
  void drive(Unit& u, int i, float dt);
  void think(Unit& u, int i);
  void deploy(Unit& u);
  bool recall(Unit& u, float dt);                   // true cuando todos estan dentro
  void retire(Unit& u);
  void orders(float dt);
  void officerThink(int i, int slot);
  void beat(float dt);                              // agentes que pasean por el centro
  void eyes(float dt);
  void recognize(float dt);                         // la descripcion de un expediente abierto
  void scenes(float dt);                            // agentes investigando donde ocurrio
  int park(V3 near, float reach);                   // patrulla vacia junto a la acera, o -1
  void perceive(float dt);
  void walkie(float vol, float pitch);              // el chasquido de la emisora de quien este al lado; si no hay nadie, no se oye nada
  struct Mente {                                    // lo que cada agente recuerda de lo que esta haciendo
    Deber d = Deber::Patrulla;
    Anim ultimo = Anim::Idle;                       // el ultimo gesto: no lo repite
    float t = 0, pausa = 0, saca = 0, cansa = 0;    // en este estado; hasta el siguiente gesto; hasta cambiar de arma; hasta otro placaje
    uint32_t id = 0;
  } mente_[40];
  float cielo_[kAire] = {}, radioN_ = 0, tapa_ = 0;   // tapa_: segundos que un agente lleva cortandole el paso hacia su coche            // hasta que pueda salir cada helicoptero; hasta que otro agente pida refuerzos
  float pie_[40] = {}, patrulla_[kUnits] = {};      // segundos que el jugador lo recuerda desde que lo vio u oyo
  int mira_ = 0;
  int16_t cual_[kUnits] = {-1, -1, -1, -1, -1, -1};  // de que coche es ese recuerdo
  bool buscan_ = false;
  float susp_ = 0, suspT_ = 0, sceneT_ = 3;
  bool radioed_ = false;
  bool canSee(V3 eye, float yaw, float range, V3 at, bool alert) const;
  bool hidden(V3 p, float r) const;
  Look look(Unit::Kind k);
  void equip(Ped& p, int unit);
  int newOfficer(Role r, V3 p, float yaw, int unit);
  Session* s_ = nullptr;
  CrimeSystem* c_ = nullptr;
  float seenT_ = 0, sendT_ = 0, angry_ = 0, blockT_ = 0, beatT_ = 2, radioT_ = 0, pitoT_ = 0, stillT_ = 0, doorT_ = 0;
  int turn_ = 0, eye_ = 0, nOut_ = 0;
  V3 trail_[kTrail];                                // por donde ha pasado el coche del jugador
  int ntrail_ = 0;
  Rng rng_{57};
};
}  // namespace gp4
