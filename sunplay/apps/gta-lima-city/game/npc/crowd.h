#pragma once
// Peatones: van a algun sitio por las aceras, esperan y cruzan por los pasos, charlan, se sientan, entran en los locales, cogen el
// autobus o su coche y se apartan de los demas. Van solos o con los suyos: familia y amigos caminan juntos, se esperan, se reconocen al
// cruzarse y reaccionan a la vez. Quien es de quien lo dice el padron (Folk), nunca la casualidad de estar cerca.
#include "game/npc/folk.h"
#include "game/npc/speech.h"
#include "game/player/people.h"
#include "game/traffic/traffic.h"
#include "game/world/doors.h"
namespace gp4 {
class Accidentes;
class Multitud;
class Dialogo;
enum class PedDo : uint8_t { Walk, Corner, WaitCross, Cross, Idle, Talk, Sit, ToDoor, BusWait, ToBus, FromBus, Roam,
                             With,                                         // acompana a otro: camina a su lado, lo espera, charla con el
                             Dodge, Flee, Down, Scripted, Aboard,
                             Startle, Panic, Watch, Cower, Call, Shelter,  // reacciones a un incidente
                             Agent,                                        // lo dirige game/crime: policias y quien pelea
                             ToSeat, Perch, ToCar,                         // va a un banco; se sienta o se levanta; va a su coche
                             Board, Alight,                                // sube a un vehiculo; se baja de el
                             Through, Emerge,                              // cruza la puerta de un local: entra; sale
                             Rope };                                       // colgado de la cuerda de un helicoptero: lo mueve game/crime/helicoptero
enum class Role : uint8_t { Civil, Police, Special, Crew };  // Crew: pandilla que no quiere visitas
constexpr int16_t kNobody = -1, kPlayer = -2;                // contra quien va: nadie, el jugador o el numero de un peaton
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
  // Incidentes y peleas
  Role role = Role::Civil;
  uint8_t gear = 0;         // lo que lleva en la mano (Gear)
  uint8_t funda = 0, larga = 0, cargas = 0;   // equipo de un agente: pistola enfundada (0: ya no la tiene), arma larga de las unidades especiales y cargas que le quedan
  int16_t foe = kNobody, unit = -1;  // unit: patrulla a la que pertenece
  float hp = 60;            // a cero queda aturdido un rato; nadie muere
  V3 scene;                 // de donde huye o adonde mira
  V3 kick;                  // empujon de un golpe
  Anim act = Anim::Idle, pose = Anim::Idle;  // gesto en marcha y postura en reposo
  float actT = 0, cool = 0, hitT = 0, halt = .3f;  // hitT: cuando conecta el golpe; halt: a que distancia de `goal` se para
  float jam = 0, side2 = 0; // atascado contra algo: rodeo hacia un lado
  uint8_t burst = 0;        // disparos que lleva de la tanda
  PedDo then = PedDo::Walk; // que hara al reaccionar
  // Vecino del padron y trato con el protagonista
  int16_t folk = -1;        // -1: agente o personaje de mision
  Face face;
  float gaze = 0;           // segundos que seguira mirando al jugador
  float close = 0, tail = 0, block = 0;  // paciencia gastada: demasiado cerca, siguiendolo, cortandole el paso
  uint8_t stage = 0;        // 0 tranquilo, 1 mira, 2 se aparta, 3 protesta, 4 se va o pide ayuda
  bool extra = false;       // figurante de una cinematica
  bool told = false;        // ya ha saludado o reprochado en este encuentro
  float mute = 0;           // segundos hasta poder hablar otra vez
  int16_t vit = -1;         // escaparate que esta mirando
  uint8_t why = 0;          // que hace ahi parado: Multitud::Motivo (fila, publico, artista, sentado en el suelo)
  float voz = 0;            // esta hablando: segundos que seguira moviendo las manos
  V3 n{0, 1, 0};            // normal del suelo que pisa
  int16_t ride = -1;        // vehiculo al que sube o del que baja; o local por cuya puerta pasa
  uint8_t place = 0;        // asiento
  uint8_t badge = 0;        // agente: de aqui sale su aspecto
  bool empty = false;       // ya le han quitado lo que llevaba
  bool mine = false;        // lo ha dejado aturdido el protagonista
  bool stay = false;        // acompanante: al sentarse o al bajar sigue siendo el mismo peaton
  bool haste = false, queued = false;  // con prisa; al bajar ya sabe como va a reaccionar
  // Compania y destino
  int16_t lead = -1;        // peaton al que acompana; -1: va solo o es quien guia
  uint8_t rank = 0;         // su sitio en el grupo: 1 al lado, 2 y 3 detras
  uint8_t hops = 0;         // pasos de peatones seguidos en el mismo cruce
  uint32_t party = 0;       // grupo con el que va (0: nadie)
  Folk::Goal dest;          // adonde se dirige
  float seenT = 0;          // segundos hasta volver a pararse con un conocido
  bool jog = false;         // sale a correr
  bool waited = false;      // ya ha esperado a los suyos en el punto de encuentro
  int8_t caido = -1;        // en el suelo o por el aire con la fisica de personajes: su hueco en Accidentes
  bool calm() const { return st < PedDo::Down || st == PedDo::ToSeat || st == PedDo::Perch || st == PedDo::ToCar; }
  bool up() const { return on && st != PedDo::Down && st != PedDo::Aboard && st < PedDo::Board; }
  bool passing() const { return on && (st == PedDo::Through || st == PedDo::Emerge); }
  bool riding() const { return on && (st == PedDo::Board || st == PedDo::Alight); }
};
// Por donde se anda junto a una calle: `u` de 0 a 1 entre el bordillo y las fachadas. Aqui hay veredas de menos de un metro
inline float pasoLibre(const WEdge& E, float u) { return E.sw > 2.2f ? E.hw + 1.25f + (fminf(E.sw, 4.f) - 1.85f) * u : E.hw + .28f + fmaxf(0, E.sw - .62f) * u; }
class Crowd : public PageUser {
 public:
  static constexpr int kMax = 40;
  void pageIn(int) override {}
  void pageOut(int slot) override;
  bool begin(WorldData* w, const Collision* c, Vehicles* v, Traffic* t, uint32_t seed);
  void clear();
  void reseed(uint32_t seed) { rng_ = Rng(seed), frame_ = 0; }
  struct Context {
    V3 focus, camera, player, playerVel;
    const Gfx* gfx;
    float hour, rain, density;
    int playerCar;      // -1 a pie
    bool horn;
    bool fill = false;  // pantalla en negro: se puede poblar a la vista
    int day = 1;
    float playerYaw = 0;
    bool threat = false; // el jugador va armado o acaba de pegar
    bool quiet = false;  // en plena mision: la calle, como antes de haber grupos
    bool huida = false;                          // en mision y con la policia detras: la gente se quita de en medio
    bool ahorro = false; // no se llega a 30 imagenes por segundo ni con el detalle al minimo
    V3 keep;             // sitio de un objetivo de la mision: aqui nadie se queda parado ni aparece
    float keepR = 0;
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
  // Personaje dirigido por el sistema de criminalidad. Si no hay hueco, cede el suyo el civil mas lejano.
  int agent(Role r, const Look& l, V3 p, float yaw);
  // Vehiculos. Nadie aparece ni desaparece: se baja por su puerta (el peaton ya existe, sentado) y sube por ella.
  int alight(Role r, const Look& l, int car, int seat, bool haste);  // numero de peaton, o -1
  int dropOff(int car, int seat);                                    // un vecino que iba de pasajero se baja aqui
  void getOff(int i, int car, int seat, bool haste);  // un acompanante que ya iba dentro
  bool board(int i, int car, int seat, bool haste);  // ya esta junto a la puerta; al sentarse sale en `boarded`
  bool atDoor(int i, int car, int seat, V3* at = nullptr) const;     // esta donde hay que estar para abrirla
  struct Seated { int16_t car; uint8_t seat, badge; Role role; int16_t folk, unit; Look look; } boarded[6];
  int nboarded = 0;
  // Algo grave ocurre en `at`: cada civil reacciona segun su caracter. `except`: quien ya tiene lo suyo.
  void alarm(V3 at, float radius, int except = -1);
  void react(int i, PedDo how, V3 at, float delay);
  void act(int i, Anim a, float time) { ped[i].body.restart(a), ped[i].act = a, ped[i].actT = time; }
  struct RunOver {
    int16_t ped;
    float speed;
    V3 v;
  } run[4];                   // atropellos del jugador en este paso
  int nrun = 0;
  int16_t called[4];          // quienes han terminado de llamar a la policia en este paso
  int ncalled = 0;
  Ped ped[kMax];
  Folk folk;
  Doors* doors = nullptr;    // las de los locales; las mueve la partida
  Accidentes* acc = nullptr; // quien sale despedido o es atropellado
  Multitud* multitud = nullptr;   // los cientos que no tienen cuerpo completo: de ahi vienen y ahi vuelven
  bool supplied() const;     // hay multitud: aqui no hace falta crear paseantes
  void alzado(int i);        // ya se ha levantado: sigue con lo suyo
  bool sceneOnly = false;    // cinematica: el reparto de la mision no se ve, solo sus figurantes
  int limit = 24;
  Dialogo* boca = nullptr;   // por donde habla todo el mundo
  void say(int i, Say s, float delay = 0);
  void drop(Ped& p);          // deja de tener cuerpo: su ficha lo recuerda todo
  bool incarnate(int i, int who);   // ese cuerpo es ese vecino. false: ya tiene otro
  bool boarding(int car) const;     // viene alguien a subirse de acompanante
  bool fetch(int car, const Context& c);   // su dueno viene andando a quitarlo de en medio. false: no puede
  void join(int leader, int i);     // desde ahora van juntos
  int party(int i) const;           // cuantos van con el, contandolo
  static constexpr int kInside = 10;
  int16_t inside[kInside];          // vecinos que estan en el local donde ha entrado el jugador
  int ninside = 0;
  void enter(int who);              // y los que se apuntan o se van
  void leaveRoom();
  int hitCount = 0;     // atropellos desde la ultima lectura (los cuenta la partida)
  struct Stats {
    int active = 0, near = 0, fled = 0, watched = 0, sheltered = 0, cowered = 0, calls = 0, crossings = 0, windows = 0, boarded = 0, drivenOff = 0, dropped = 0, dodges = 0, bothered = 0, helped = 0, greeted = 0, folk = 0;
    int known = 0, joined = 0, waits = 0, arrived = 0, together = 0;   // conocidos que se saludan, grupos formados, esperas, llegadas al destino; acompanados ahora
  } stats;

 private:
  friend class Multitud;
  V3 onPath(const Ped& p, float s) const;
  float walkLat(int e, float u) const;
  void atNode(Ped& p);
  bool turnToTalk(const Context& c, int i) const;
  void follow(int i, float dt, const Context& c, bool near, Anim& rest);
  void regroup(int i);        // se ha quedado sin quien guiaba
  void meet(int i, const Context& c);   // mira si hay algun conocido cerca
  void arrive(int i, const Context& c);
  bool window(Ped& p, int poi);
  int bring(int first, const Context& c, int max);   // hace venir a los suyos junto a quien acaba de aparecer
  void verify();              // repaso por turnos: nadie sigue "al volante" de un coche que ya no lleva
  void step(int i, float dt, const Context& c, bool near);
  void go(Ped& p, V3 to, float speed, float dt, bool near);
  void danger(int i, float dt, const Context& c);
  // Vehiculos que hay en la calle en esta imagen: lo que mira cada persona, sin recorrer los huecos vacios
  struct Cerca { float x, y, z; int16_t id; bool parked; };
  Cerca rueda_[Vehicles::kMax];
  int nrueda_ = 0;
  void populate(float dt, const Context& c);
  void resume(Ped& p);
  void runFrom(Ped& p, float dt, bool near);
  void ride(Ped& p, float dt);
  void pass(Ped& p, float dt);  // cruza una puerta
  void offSeat(Ped& p);       // se levanta: el cuerpo pasa a estar sobre sus pies
  int benchNear(V3 p, float maxD, V3* at, float* yaw) const;
  bool hidden(const Context& c, V3 p) const;
  int alloc(int folk);        // -1: persona de fuera del padron
  void social(int i, float dt, const Context& c);
  void faces(int i, float dt, const Context& c);
  bool open(V3 p, uint8_t& mat) const;  // sitio despejado para pasear: parque, playa, plaza o monte
  int evict(V3 from);
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  Vehicles* v_ = nullptr;
  Traffic* t_ = nullptr;
  Rng rng_{9};
  float spawnT_ = 0, leaveT_ = 6, guestT_ = 4;   // hasta que aparezca alguien; hasta que alguien venga a por su coche; hasta que llegue un conocido
  uint32_t ids_ = 1, parties_ = 0;
  int frame_ = 0, day_ = 1;
  float hour_ = 12;
  V3 eye_, keep_;
  float keepR_ = 0;
  bool quiet_ = false;
};
}  // namespace gp4
