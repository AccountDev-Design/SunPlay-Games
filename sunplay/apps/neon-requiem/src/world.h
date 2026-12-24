#pragma once
// Mundo simulado: hasta 900 NPC, escuadrones, vehiculos, objetos, disparos, sonidos y reglas de la partida.
// El jugador es el actor 0 y usa las mismas estructuras: los NPC no saben de el nada que no vean u oigan.
//
// Tres niveles por distancia. Cerca: percepcion con rayos, combate y animacion completos. Medio: decide a
// menor ritmo y se mueve por aceras. Lejos: avanza por la red de calles y resuelve encuentros por estadistica.
// Nadie se crea ni se destruye al cambiar de nivel: el estado es siempre el mismo registro.
#include "arsenal.h"
#include "city.h"
#include "input.h"
#include "scene.h"
namespace nr {
constexpr int kMaxNpc = 900, kMaxActors = kMaxNpc + 1, kMaxSquads = 460, kMaxCars = 150, kMaxBags = 240, kMaxShots = 40, kMaxNoises = 24, kMaxFx = 150, kFeed = 6;
constexpr float kWalk = 1.55f, kRun = 5.0f, kSprint = 6.4f, kCrouch = 1.35f, kBody = .34f;

enum class Role : uint8_t { Operator, Soldier, Boss };   // operador que compite, tropa de una faccion o jefe. No hay civiles
// La ciudad esta en guerra: todo el mundo pertenece a una de estas facciones y las demas son enemigas
enum class Faction : uint8_t { Free, Praxis, Neon, Acero, Cresta, Vidrio, Count };
constexpr int kFactions = (int)Faction::Count;
struct FactionInfo { const char* name; uint8_t home; uint8_t body[3], top[3], bottom[2], glow, paint[2]; Gun arms[3][4]; float aggro; };  // arms: por calidad
extern const FactionInfo kFaction[kFactions];
enum class Mind : uint8_t { Calm, Impulsive, Analyst, Social, Wary, Loyal, Rival, Reserved, Count };
extern const char* const kMindName[(int)Mind::Count];
enum class Level : uint8_t { Recruit, Operative, Veteran, Elite, Nightmare, Count };
extern const char* const kLevelName[(int)Level::Count];
enum class Act : uint8_t { Idle, Travel, Loot, Chase, Fight, Cover, Flee, Heal, Search, ToCar, Ride, Down, Interact, Regroup, Guard, Stun, Count };
extern const char* const kActName[(int)Act::Count];
// Que hace en un combate. Cada uno lo decide por su cuenta cada pocos segundos: caracter, vida, municion, distancia,
// cuantos son y que hacen ya sus companeros
enum class Tactic : uint8_t { None, Push, Strafe, Back, Cover, Flank, Vantage, Support, Hold, Retreat, Count };
extern const char* const kTacticName[(int)Tactic::Count];
enum class Tier : uint8_t { Far, Mid, Near };

struct Loadout {               // lo que lleva encima; es exactamente lo que deja al caer
  uint8_t gun[2], wear[2], mag[2], melee, cur;   // cur: 0 y 1 armas, 2 cuerpo a cuerpo. wear: conservacion 0..100
  uint16_t ammo[kAmmos];
  uint8_t tier[SLOT_COUNT], plate[SLOT_COUNT];   // nivel y durabilidad de cada pieza
  uint8_t meds, stims, accessory, clothes;
  uint16_t credits;
  Gun held() const { return (Gun)(cur == 2 ? melee : gun[cur & 1]); }
  bool empty() const;
};
struct Percept { int16_t who; uint8_t kind, sure; float x, y, z, t; };  // memoria corta. kind: 0 visto, 1 oido, 2 contado
struct Episode { uint8_t kind; uint8_t place; int16_t who; float t; };  // memoria episodica
enum EpisodeKind : uint8_t { EP_NONE, EP_SAW_FIGHT, EP_HURT_BY, EP_WON, EP_LOST_FRIEND, EP_HELPED, EP_TALKED, EP_FOUND, EP_EXPLOSION, EP_ESCAPED };
struct Bond { int16_t who; int8_t like; uint8_t met; };                 // memoria social: -100..100
struct Actor {
  // Cuerpo
  V3 p, v;
  float yaw, aimYaw, aimPitch, hp, phase, actT, animT, hurtT, kick, reload, cool, heal;
  float speed, wish;                       // velocidad actual y deseada
  Loadout bag;
  Outfit look;
  uint8_t alive, crouch, aiming, burst;
  Role role;
  Mind mind;
  Act act;
  Tier tier;
  uint8_t skill, boss, name, voice;        // skill 0..100
  // Donde va
  int16_t edge, node, dest;                // tramo por el que anda, cruce hacia el que va y destino final
  int8_t side; uint8_t goal;               // acera; objetivo del escuadron que cumple
  float s;                                 // recorrido en el tramo
  V3 way;                                  // punto inmediato
  int16_t path, prop;                      // hueco de ruta local, sitio con el que interactua
  float stuck, thinkAt, lookAt;
  V3 was;
  // A quien
  int16_t target, squad, car, talk;
  uint8_t seat, sureness, sawPlayer, says;
  float seen, react, sayT, shotT;          // ultima vez que vio a su objetivo
  V3 known;                                // ultima posicion conocida (con error si solo lo ha oido)
  // Quien es
  uint8_t fear, anger, stress, joy;
  uint16_t kills;
  float dealt;
  // Tactica: la actual, la anterior, hasta cuando y el puesto que tiene reservado
  Tactic tactic, before;
  int8_t slide; uint8_t phase2;            // lado al que se desplaza; fase de la cobertura (0 oculto, 1 asomado)
  float tacT, peekT;
  V3 post;
  // Avance de verdad: lo que queria andar frente a lo que ha andado
  uint8_t fails, wantPath;
  float want, probeT, loopD, loopT;
  V3 loopP;
  float stun, guardT;                      // atropello: segundos aturdido, y hasta cuando es inmune a otro
  Percept seenMem[4];
  Episode epi[6];
  Bond bond[5];
};
struct Squad {
  int16_t m[4]; uint8_t n, size, act, plan;
  int16_t lead, car, foe;
  int16_t dest;                            // cruce
  V3 rally, spot;                          // reunion y ultimo contacto
  float spotT, planT, contactT;
  uint8_t team, faction, rival;            // team: 0 guarnicion, 1 el jugador, 2 enemigos de la mision. rival: compite por ser el ultimo
  uint8_t mood;                            // 0 patrulla, 1 asalto, 2 defensa, 3 repliegue
  float moodT;
};
enum class Traffic : uint8_t { Parked, Cruise, Driven, Wreck, Free };
struct Vehicle {
  V3 p, v;
  float yaw, steer, spin, pitch, roll, bounce, bounceV, speed, slip, hp, rpm;
  Car kind;
  uint8_t paint, lights, brakes, siren, lane, used;
  Traffic state;
  int8_t dir;                              // sentido en el tramo
  int16_t edge, node, dest, seat[4];       // ocupantes: numero de actor, -1 libre
  float s, wait, fuse, fuse0, wreckT, horn, throttle, crashT, flipT;  // fuse: segundos hasta la explosion
  float tiltP, tiltR;                      // inclinacion del suelo: la llevan las ruedas; la carroceria anade la suspension
  float loose, back;                       // segundos suelto tras un golpe, y dando marcha atras para salir
  uint8_t tries;
  V3 okP; float okYaw;                     // ultima postura que cabia de verdad: si algo lo encaja, vuelve a ella
};
struct Bag { V3 p; Loadout l; float until; int16_t owner; uint8_t kind, used, seenBy; };  // kind: 0 caja de equipo, 1 bolsa de un caido
struct Shot { V3 a, b; float t, life, w; Mt mt; };
struct Noise { V3 p; float loud, t; int16_t who; uint8_t kind; };       // kind: 0 paso, 1 disparo, 2 motor, 3 explosion, 4 voz, 5 golpe
struct Puff { V3 p, v; float t, life, size, grow; Fx cell; FxPal pal; float light, fall; };
struct Feed { char text[56]; float t; uint16_t color; };
enum class Mode : uint8_t { LastSquad, Endless, Tactical, Boss, Arena, Count };
extern const char* const kModeName[(int)Mode::Count];
struct Rules {
  Mode mode = Mode::LastSquad;
  Level level = Level::Operative;
  uint8_t squad = 0;                       // companeros: 0 solo, 1 duo, 2 trio, 3 escuadra
  int16_t npcs = 800, operators = 360;
  int8_t district = -1;                    // -1: al azar
  Sky sky = Sky::Night;
  uint8_t mission = 0;                     // Tactical
  uint32_t seed = 1;
};
struct Tuning { float miss, react, range, share, flank, cover, burst, loot; };  // lo que cambia con la dificultad: conducta, no vida
extern const Tuning kTuning[(int)Level::Count];
enum class Outcome : uint8_t { Playing, Won, Lost };
// Lo que el mundo le pide al sonido; lo conecta game.cpp
struct Sounds {
  virtual ~Sounds() = default;
  virtual void shot(Gun g, V3 p, bool mine) = 0;
  virtual void at(int sfx, V3 p, float vol = 1, float pitch = 1) = 0;
  virtual void ui(int sfx, float vol = 1, float pitch = 1) = 0;
};
class World {
 public:
  const char* create();                     // reserva todo: durante la partida no se pide memoria
  void start(const Rules& r, const Loadout& kit, const Outfit& look);
  void update(float dt, const Pad& pad, float camYaw, float camPitch, V3 camEye, V3 camDir);   // lead() y rest()
  void lead(float dt, const Pad& pad, float camYaw, float camPitch, V3 camEye, V3 camDir);
  void rest();
  void draw(Scene& s, V3 eye, bool firstCar);
  // Consultas
  Actor& me() { return a_[0]; }
  const Actor& me() const { return a_[0]; }
  Actor* a_ = nullptr;
  Squad* sq_ = nullptr;
  Vehicle* car_ = nullptr;
  Bag* bag_ = nullptr;
  int nActors = 0, nSquads = 0, nCars = 0;
  Rules rules;
  Outcome outcome = Outcome::Playing;
  float now = 0, endT = 0;
  int follow = 0;                           // actor que sigue la camara: 0, o un companero en modo espectador
  bool attract = false;                     // demostracion del menu: el jugador no existe para nadie
  // Zona segura
  struct Zone { float x, z, r, tx, tz, tr, t, wait, shrink; int phase; } zone{};
  bool inZone(V3 p) const { const float x = p.x - zone.x, z = p.z - zone.z; return x * x + z * z < zone.r * zone.r; }
  // Marcador
  int teamsLeft = 0, operatorsLeft = 0, wave = 0, score = 0, streak = 0;
  float arenaT = 0, bonus = 0;
  int earned = 0;
  // Mision
  struct Objective { char text[64]; V3 p; int need, have, kind; bool active; } goal{};
  int step = 0, boss = -1, bossPhase = 0;
  // Avisos y dialogos
  Feed feed_[kFeed];
  int nfeed = 0;
  char subtitle[96] = "", subName[20] = "";
  float subT = 0;
  char prompt[64] = "";                     // que hace ahora la tecla de usar
  int nearBag = -1, nearCar = -1, nearSpot = -1;
  float hitMark = 0, hurtDir = 0, hurtFlash = 0, headMark = 0;
  Sounds* snd = nullptr;
  void say(int actor, const char* text);
  void tell(uint16_t color, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
  // Inventario del jugador
  bool take(int bag, int what);             // 0..: ver bagLine(). -1: lo util
  int bagLines(const Loadout& l, char (*out)[40], uint8_t* id) const;
  void dropGun(int slot);
  // Persistencia de la partida en marcha
  uint32_t snapshot(uint8_t* out, uint32_t room) const;
  bool restore(const uint8_t* in, uint32_t n);
  // Medidas
  struct Stats { int near = 0, mid = 0, far = 0, rays = 0, thinks = 0, paths = 0, unstuck = 0, shots = 0, shotsHit = 0, npcShots = 0, npcHits = 0, simFights = 0, loops = 0, reroutes = 0, tactics = 0, bumps = 0, recruits = 0, drivers = 0, active = 0, crowd = 0, traffic = 0; uint32_t aiUs = 0, carUs = 0; } stats;
  float cost() const { return (float)(stats.aiUs + stats.carUs) * 1e-3f; }
  static constexpr int kNear = 24;
  int16_t *mid_ = nullptr, fallen_[64]; int nMid = 0, nFallen = 0;  // intermedios y caidos recientes: evita recorrer a todos en cada imagen
  int16_t near_[64]; int nNear = 0;         // actores cercanos, de mas a menos
  void hurt(int who, float dmg, int part, int by, V3 dir, float pierce = 0);   // part: 0 cuerpo, 1 cabeza, 2 extremidades
  void explode(V3 p, float r, float dmg, int by);
  void noise(V3 p, float loud, int who, int kind);
  void puff(Fx c, FxPal pal, V3 p, V3 v, float life, float size, float grow, float light, float fall = 0);
  bool enterCar(int who, int car, int seat = -1);
  void leaveCar(int who);
  const char* nameOf(int actor) const;
  int teamOf(int a) const { return a_[a].squad; }
  Faction factionOf(int a) const { return a_[a].squad >= 0 ? (Faction)sq_[a_[a].squad].faction : Faction::Free; }
  bool friends(int a, int b) const { return a == b || (a_[a].squad >= 0 && a_[a].squad == a_[b].squad); }
  bool enemies(int a, int b) const;
  int alliesAlive() const;
  float groundY(V3 p) const { return city->ground(p.x, p.z, p.y); }

  // --- por archivos ---
  // npc.cpp
  void spawnPeople();
  void outfit(Actor& a, uint32_t seed, int faction);
  void equip(Actor& a, uint32_t seed, int quality, int faction = -1);
  void reinforce(float dt);                 // la guerra no se acaba: las tropas caidas dejan sitio a otras
  void tiers(V3 focus);
  void updateNear(int i, float dt);
  void updateMid(int i, float dt);
  void updateFar(int i, float dt);
  void think(int i);
  void perceive(int i);
  void combat(int i, float dt);
  void moveActor(int i, float dt);
  void route(int i, int destNode);
  bool walkRoute(int i, float ahead);
  void steer(int i, V3 to, float speed, float dt);
  bool localPath(int i, V3 to);
  void unstick(int i);
  void remember(int i, int who, int kind, V3 p, int sure);
  void episode(int i, int kind, int who);
  void bond(int i, int who, int delta);
  int likes(int i, int who) const;
  void chat(int i, int j);
  void separate();                          // nadie ocupa el sitio de otro
  bool freeStep(V3 p, V3 dir, float dist) const;   // se puede dar ese paso sin topar con pared, coche u objeto
  void goTo(int i, V3 to, float speed, float dt);  // en linea recta si se puede; si no, busca ruta
  // tactics.cpp
  void chooseTactic(int i, bool visible);
  bool setTactic(int i, Tactic t);
  void moveFight(int i, float dt);
  void moveCover(int i, float dt);
  bool taken(int i, V3 p) const;            // otro ya tiene ese puesto
  int mates(int i, float r) const;
  int foesKnown(int i) const;               // enemigos que recuerda haber visto u oido hace poco
  void squadPlan(int s);
  void squadFight(int s);
  void pickUp(int i, int bag);
  bool bestGun(Actor& a);
  int nearestBag(V3 p, float r, int i) const;
  int freeCar(V3 p, float r) const;
  V3 coverFrom(int i, V3 threat);
  // combat.cpp
  bool fire(int i, V3 from, V3 dir, float spread, bool tracer);
  void swing(int i);
  int aimedAt(int i, V3 from, V3 dir, float far, float& t, int& part) const;
  void kill(int who, int by, bool head);
  void drop(int who);
  void addBag(V3 p, const Loadout& l, int kind, int owner, float life);
  void playerUpdate(float dt, const Pad& pad, float yaw, float pitch, V3 eye, V3 dir);
  void useThing();
  void startReload(int i);
  void finishReload(int i);
  void healNow(int i);
  void projectiles(float dt);
  // vehicles.cpp
  void spawnCars();
  void cars(float dt, const Pad& pad, V3 focus);
  void drive(Vehicle& c, float throttle, float steer, bool hand, float dt);
  void traffic(int i, float dt, bool near);
  bool followLane(Vehicle& c, float dt, bool near);
  void burn(int i, float dt);
  void hitCar(int i, float dmg, int by);
  bool propCollide(V3& p, float r, V3* n = nullptr) const;   // farolas, contenedores, bancos...
  bool greenFor(int node, float yaw) const;
  int pickDriver();
  void populate(V3 focus);
  static void emerge(Actor& a, int edge, float s, int side);
  struct Turn { V3 a, b, c; float len, t, dodge, aim, hold; int16_t edge; int8_t dir; uint8_t on; } *turn_ = nullptr;   // curva de un cruce
  bool carHit(V3& p, float r, int skip = -1, V3* n = nullptr) const;   // saca un circulo de los coches cercanos
  float freeCar_(int i, V3* n);             // repite carWorld hasta que quepa; si no hay manera, vuelve a la ultima postura buena
  float carWorld(int i, V3* n);             // saca un coche de paredes y objetos; devuelve cuanto se metia
  bool carPair(int i, int k);               // dos coches: cajas giradas
  static bool overlap(const Vehicle& a, const Vehicle& b, float grow, V3& n, float& m);
  bool roomFor(int i, V3 p, float yaw) const;
  void rejoin(Vehicle& c);
  bool patrol(int ci, int e, float keep);
  void playerCar(int i, float gas, float steer, bool hand, float dt);
  void carPeople(int i);                    // empuja o aturde, sin dano, y nunca atraviesa
  void knock(int who, V3 push, float speed);
  int16_t nearCar_[48]; int nNearCar = 0;
  int propsNear(V3 p, float r, uint32_t* out, int most) const;
  bool propHit(V3& p, float r, const uint32_t* list, int n, V3* m = nullptr) const;
  // match.cpp
  void begin();
  void judge(float dt);
  void moveZone(float dt);
  void spawnWave();
  void objective(int kind, V3 p, int need, const char* fmt, ...) __attribute__((format(printf, 5, 6)));
  void reward(int nc, const char* why);
  void finish(bool won);
  int spawnSquad(V3 around, float r0, float r1, int size, int quality, int faction, int team = 2);
  bool freeSpot(V3& p, float r0, float r1);

  Rng rng{1};
  Shot shot_[kMaxShots]{};
  Noise noise_[kMaxNoises]{};
  int nNoise_ = 0;
  Puff* fx_ = nullptr;
  int fxAt_ = 0;
  int16_t bin_[32 * 32];                    // primer actor de cada casilla de 64 m
  int16_t* binNext_ = nullptr;
  void bins();
  template <class F> void around(V3 p, float r, F f) const {  // actores vivos a menos de r
    const int i0 = (int)clampf((p.x - r) / 64, 0, 31), i1 = (int)clampf((p.x + r) / 64, 0, 31), j0 = (int)clampf((p.z - r) / 64, 0, 31), j1 = (int)clampf((p.z + r) / 64, 0, 31);
    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) for (int k = bin_[j * 32 + i]; k >= 0; k = binNext_[k]) if (dist2(a_[k].p, p) < r * r) f(k);
  }
  struct Path { V3 p[14]; int n, at; int16_t owner; } *path_ = nullptr;   // rutas locales, solo para los cercanos
  static constexpr int kPaths = 20;
  uint8_t* open_ = nullptr;                 // mesa de A*
  uint32_t tick_ = 0;
  int rayBudget_ = 0, pathBudget_ = 0, farAt_ = 0, squadAt_ = 0;
  float tierT_ = 0, spawnT_ = 0, chatT_ = 0;
  uint8_t* anim_ = nullptr;
  struct AnimMem { Joints j; uint8_t ready; } *anims_ = nullptr;         // ultima postura de los que se dibujan: transiciones suaves
  int16_t animOwner_[48];
  bool deckWalk_ = false;
  float owed_ = 0;                          // segundos que faltan por simular en rest()
  Pad owedPad_;
  V3 owedEye_{0, 0, 0};
  bool drove_ = false;                      // los vehiculos de esta imagen ya se han movido en lead()
  // Frentes: donde ha sido el ultimo contacto que alguien de la faccion ha contado por radio
  struct Front { V3 p; float t; } front_[kFactions]{};
  int troops_[kFactions]{}, soldiers_ = 0;  // vivos por faccion y efectivos con los que empezo la guerra
  int16_t dead_[4]; int nDead_ = 0, reAt_ = 0, aimers_ = 0;   // aimers_: cuantos tienen al jugador en el punto de mira
  uint8_t aimed_[kMaxActors + 1]{};           // cuantos van a por cada uno, para repartirse los objetivos
  float* edgeBad_ = nullptr;                // hasta cuando se da por cortada cada calle
};
bool see(V3 a, V3 b);                       // linea de vision contra la ciudad
}  // namespace nr
