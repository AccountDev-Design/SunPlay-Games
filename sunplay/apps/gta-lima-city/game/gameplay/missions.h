#pragma once
// Campana y trabajos: guiones hechos de pasos sencillos (hablar, ir, subir, seguir, defenderse, despistar...).
//
// Lo que el jugador tiene que saber se lo dicen los personajes: aqui no hay rotulos. `objective` solo se ensena en el menu de
// pausa y en el telefono (o como recordatorio breve, si se activa en Ajustes).
#include "game/session.h"
namespace gp4 {
enum class Op : uint8_t {
  End, Say, Cast, Talk, Go, Car, Board, Pick, Drop, Timer, NoTimer, Fragile, Tail, Checks, Photo, Weather, Hour, Pay, Leave, Gift,
  Scene,    // k: cinematica
  Cut,      // k 1: empieza una conversacion con planos de camara; 0: termina
  Heat,     // k: estrellas de busqueda
  Lose,     // despistar a la policia
  Fight,    // a: sitio; b: texto; k: cuantos; x: resistencia
  Choice,   // a, b: opciones; k: numero de la decision
  If,       // k: decision; x: valor; salta y pasos si no se cumple
  Join,     // k: papel que acompana al jugador
  Enter,    // a: local al que hay que entrar; b: texto
  Use,      // k: uso del interior (InteriorSpot); b: texto
  Home,     // k: etapa de la vivienda
  Edad,     // k: 0 nino, 1 adolescente, 2 adulto; a: sitio donde sigue; x: hora
  Dentro,   // a: local. Aparece dentro, sin pasar por la calle
  Tren,     // a: estacion de llegada. Viaje en la Linea 1 desde la que se tiene al lado
  Wait      // x: segundos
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
  uint8_t chapter;                    // cada una se abre al terminar la anterior
};
extern const Mission kMission[];
extern const int kMissions;
constexpr int kChapters = 10;         // prologo, ocho capitulos y final
extern const char* const kChapter[kChapters + 1];
struct Circuit {
  const char* name;
  const char* const* pt;              // sitios por los que pasa
  int n;
  int prize;
};
extern const Circuit kCircuit[];
extern const int kCircuits;
struct Spot {  // lugares por descubrir
  const char *name, *text, *place;    // place: "#Lugar" o "@x,z"
};
extern const Spot kSpot[];
extern const int kSpots;
struct Character {
  const char* name;
  Look look;
  int8_t voice;                       // perfil de voz (audio/voice.h)
};
const Character& character(const char* name);
// Decisiones de la historia: cambian escenas, encuentros y el final
enum StoryChoice : uint8_t { SC_CASACA, SC_TESTIGO, SC_CHATO, SC_FUTURO, SC_COUNT };

enum class JobKind : uint8_t { None, Story, Taxi, Delivery, Race, Favor };
// Favores del barrio: ayudar a un vecino, un encargo, una visita, la historia de alguien mas. Cada etapa de la vida de Mateo tiene los suyos
struct Favor {
  const char *title, *brief;
  const Step* step;
  int reward;
  uint8_t desde, hasta;                 // misiones que hay que llevar; a partir de `hasta` ya paso el momento
};
extern const Favor kFavor[];
extern const int kFavores;
class Missions {
 public:
  bool begin(Session* s) { return s_ = s, guia_.para(WorldData::Q_GUIA), guia_.begin(&s->traffic); }
  void reset();
  void update(float dt, const Input& in);   // con la partida en marcha
  bool startStory(int i);
  bool startTaxi();
  static bool llevaGente(const ModelKind& k) { return k == CarKind::Taxi || catalogue.trimovil(k); }   // taxi o mototaxi
  bool startDelivery();
  bool startRace(int circuit);
  bool startFavor(int i);
  bool favorAbierto(int i) const { return llevadas() >= kFavor[i].desde && llevadas() < kFavor[i].hasta && !(favores >> i & 1); }
  bool favorPasado(int i) const { return llevadas() >= kFavor[i].hasta && !(favores >> i & 1); }
  int llevadas() const { int n = 0; while (n < kMissions && done >> n & 1) ++n; return n; }   // misiones seguidas que lleva la historia
  void abort(const char* why);              // cancelar o fallar
  void retry();                             // tras un fallo
  void giveUp() { failed_ = false; }
  bool active() const { return job != JobKind::None; }
  bool failed() const { return failed_; }
  bool available(int i) const { return !(done >> i & 1) && (!i || (done >> (i - 1) & 1)); }
  int offered() const;                      // siguiente mision para el protagonista actual, o -1
  int offeredTo(int hero) const;
  int chapter() const;                      // 1..5
  bool canSwap() const;                     // la historia permite cambiar de protagonista
  V3 startOf(int i) const;
  bool act(const Prompt& p);                // el jugador usa E cerca de alguien del reparto
  bool prompt(Prompt& p) const;             // sustituye a la accion normal si procede
  void drawWorld(Gfx& g, WorldView& w) const;
  V3 anchor(const char* a, float* yaw = nullptr) const;
  V3 kerb(V3 p) const;
  void freeTail(float pause);
  void stageTail(const Step& q);            // el coche al que se seguira espera ya en la calle
  V3 control(int circuit, int i) const;     // punto de control, siempre sobre la calzada
  void circuitTimes(int circuit, float& gold, float& limit) const;
  bool talking() const { return cut_; }     // conversacion con camara propia: el jugador no se mueve
  void skipTalk() { skip_ = true; }

  const Step* step() const { return st_; }  // para las pruebas automaticas
  int vehicle() const { return car_; }
  int cast(int k) const { return cast_[k]; }
  int foes() const;                         // cuantos quedan en pie
  int foe(int k) const { return foe_[k]; }

  JobKind job = JobKind::None;
  int index = -1;                           // mision o circuito
  uint64_t done = 0;
  uint32_t spots = 0;             // superadas y lugares vistos
  uint16_t races = 0;                       // circuitos ganados
  uint32_t favores = 0;                     // favores hechos
  uint8_t choice[SC_COUNT] = {};            // 0 sin decidir, 1 primera opcion, 2 segunda
  float best[8] = {};                       // mejores tiempos
  int fares = 0, parcels = 0;
  // Para la interfaz
  const char* objective = nullptr;
  const char *speaker = nullptr, *line = nullptr;
  int usado = 0;                            // lo que acaba de usar en una sala (InteriorSpot::use): lo apunta Game
  int speakerSala = -1;                     // o alguien de la sala, dentro de un local
  int speakerPed = -1;                      // -1: el protagonista o alguien al telefono
  float lineT = 0;
  bool lineNew = false;                     // frase recien empezada: la voz la recoge
  float timer = -1;
  int count = 0, total = 0;
  bool hasTarget = false;
  V3 target;
  float targetR = 3;
  const char *optA = nullptr, *optB = nullptr;  // decision abierta
  int scene = -1;                           // cinematica pedida: Game la reproduce y avisa con sceneDone()
  void sceneDone() { scene = -1; }
  const char* why = nullptr;                // motivo del fallo (menu de pausa)
  bool good = true;
  bool finished = false;                    // para el guardado automatico; lo borra Game
  bool found = false;                       // acaba de descubrir un lugar
  int camCar = -1;                          // coche que se sigue
  int reward = 0;                           // lo ultimo ganado

 private:
  void next();
  void enter();                             // prepara el paso actual
  void setTarget(V3 p, float r, const char* name);
  void clearTarget();
  void fail(const char* why);
  void finish();
  void cleanup();
  bool curb(float dmin, float dmax, V3& p, V3 from);  // acera al azar
  void camera(float dt);
  void buddies(float dt);
  bool embark(int k, float pace, float dt);
  float roadTo(V3 from, V3 to) const;
  float limitFor(const Step* q, float speed) const;
  int pedOf(const char* who) const;
  int salaOf(const char* who) const;
  bool inOwnCar() const { return s_->player.driving() && car_ >= 0 && s_->player.car() == car_; }
  Session* s_ = nullptr;
  const Step* st_ = nullptr;
  Step dyn_[40];
  char text_[8][56];
  static constexpr int kCast = 6;
  int cast_[kCast] = {-1, -1, -1, -1, -1, -1};
  V3 rastro_[36];                          // por donde ha ido el jugador dentro de una estacion: quien lo acompana pasa por el mismo torniquete y la misma escalera
  int nrastro_ = 0;
  bool aboard_[kCast] = {}, join_[kCast] = {};
  uint8_t seat_[kCast] = {};
  bool alight_[kCast] = {};                // se baja en cuanto pare el coche, y va a alightAt_
  V3 alightAt_[kCast];
  float late_[kCast] = {};
  int carWas_ = -1;                        // coche del que se esta bajando el grupo
  const char* castName_[kCast] = {};
  int foe_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
  int car_ = -1, tail_ = -1, check_ = 0;
  float t_ = 0, fragile_ = 0, tailT_ = 0, raceT_ = 0, raceLimit_ = 0, raceGold_ = 0;
  const char* timeout_ = nullptr;
  bool failed_ = false, cut_ = false, skip_ = false;
  int shot_ = 0;                            // plano de la conversacion
  float shotT_ = 0;
  JobKind lastJob_ = JobKind::None;
  int lastIndex_ = -1;
  int reward_ = 0;
  Rng rng_{77};
  V3 dynP_[8];
  // En un distrito que se carga por partes, el destino puede estar a kilometros: se apunta donde queda y se ajusta a la calle al llegar cerca
  V3 lejos_;
  bool lejosOn_ = false, lejosCalle_ = false, espera_ = false;
  float esperaT_ = 0;
  Gps guia_;                                // ruta del coche al que se sigue: va de tramo en tramo por lo que esta cargado
  float guiaT_ = 0;
  bool cerca(const char* a) const;          // ese sitio ya se puede usar
};
}  // namespace gp4
