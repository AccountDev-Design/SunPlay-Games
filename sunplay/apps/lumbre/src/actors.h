#pragma once
// Personas (protagonista incluida), entidades, camara y linterna. Quien manda aqui es la simulacion; el guion da ordenes.
#include "input.h"
#include "scene.h"
#include "sfx.h"
namespace lb {
enum class Npc : uint8_t { Idle, Walking, Running, Talking, Observing, Investigating, Waiting, Following, Reacting, Returning };
extern const char* const kNpcName[10];
struct Stop { uint32_t place; Gest gest; float secs; };        // parada de una rutina
struct Person {
  Who who = W_INES;
  bool on = false, seated = false, run = false, arrived = true, scripted = false, hidden = false;
  V3 p, vel, goal, scare;
  float yaw = 0, wantYaw = 0, speed = 0, nextT = 0, waitT = 0, stuckT = 0, lod = 0, owed = 0, reactT = 0, talkT = 0, calmT = 0, lastD = 1e9f, seatY = 0;
  Npc state = Npc::Idle, before = Npc::Idle;
  Rig rig;
  Path path;
  Gest hold = Gest::None;                                     // gesto al que vuelve
  int lookWho = -1;                                           // persona a la que mira; -2: un punto
  V3 lookAt;
  int follow = -1;
  Stop stop[8];
  int nstop = 0, at = 0;
  int8_t chat = -1;                                           // con quien charla
};
enum class FoeState : uint8_t { Hidden, Rise, Wander, Hunt, Chase, Circle, Attack, Flinch, Kneel, Flee, Dissolve, Still };
struct FoeInst {
  bool on = false, named = false, sight = true;               // sight: ve a la protagonista, comprobado cada poco
  uint8_t id = 0, tries = 0;
  Foe kind = F_CALLADO;
  FoeState state = FoeState::Hidden;
  V3 p, vel, home, goal, heard;
  float yaw = 0, t = 0, burn = 0, alarm = 0, attack = 0, rise = 0, fade = 1, cool = 0, pathT = 0, side = 1, lit = 0, hp = 1, stuck = 0, voiceT = 0, lampT = 0;
  Rig rig;
  DogRig dog;
  Path path;
};
struct Flare { bool on = false; V3 p; float t = 0; };
struct Pack { float battery = 100; int spares = 1, flares = 0; bool torch = false; };
struct Shot { V3 eye, at; float fov = 50; };
class Sounds {                                                // lo cumple Audio
 public:
  virtual ~Sounds() = default;
  virtual void at(int sfx, V3 p, float vol = 1, float pitch = 1) = 0;
  virtual void ui(int sfx, float vol = 1, float pitch = 1) = 0;
};
struct StepIn { float dt; const Pad* pad; bool control; };
class Cast {
 public:
  void begin(Scene* s, Sounds* a) { sc = s, snd = a; }
  void reset();
  void step(const StepIn& in);                                // un paso de simulacion
  void draw();                                                // personas, entidades, linterna, bengalas
  Shot camera(float dt);                                      // camara de juego
  void look(float dyaw, float dpitch) { camYaw = wrap(camYaw + dyaw), camPitch = clampf(camPitch + dpitch, -1.05f, .85f); }
  // ---- Ordenes del guion ----
  Person* find(Who w) { for (Person& q : who) if (q.on && q.who == w) return &q; return nullptr; }
  int indexOf(Who w) const { for (int i = 0; i < kPeople; ++i) if (who[i].on && who[i].who == w) return i; return -1; }
  Person& spawn(Who w, V3 p, float yaw);
  V3 beside(V3 p, float yaw, const Person* me) const;
  void remove(Who w);
  void walkTo(Person& q, V3 to, bool run, float faceYaw = 99);
  void warp(Person& q, V3 p, float yaw);
  FoeInst* foe(int id) { for (FoeInst& f : foes) if (f.on && f.id == id) return &f; return nullptr; }
  FoeInst& spawnFoe(int id, Foe k, V3 p, float yaw, FoeState s);
  void hurt(float amount, V3 from);
  void scare(V3 p, float r, float secs);                      // las personas de alrededor reaccionan
  int threats() const { int n = 0; for (const FoeInst& f : foes) n += f.on && f.state != FoeState::Hidden && f.state != FoeState::Dissolve && f.state != FoeState::Still; return n; }
  float torchOn(V3 p, float r) const;                         // cuanta luz de la linterna le da: 0..1
  V3 headOf(const Person& q) const;
  Person& me() { return who[0]; }
  const Person& me() const { return who[0]; }

  static constexpr int kPeople = 14, kFoes = 10;
  Scene* sc = nullptr;
  Sounds* snd = nullptr;
  Person who[kPeople];
  FoeInst foes[kFoes];
  Flare flare[2];
  Pack pack;
  float calm = 100, stamina = 1, safe = 0, hitT = 9, dodgeT = 9, camYaw = 0, camPitch = -.1f, shoulder = 1, shoulderK = 1, focus = 0, danger = 0, shake = 0, swarm = 0, swarmWant = 0, grace = 0;
  bool lit = false, dead = false, quiet = false, running = false, invincible = false;
  int calls = 0;                                              // entidades nombradas en esta partida
  bool locked = false;                                        // acaba de empujar una puerta cerrada con llave
  bool canName = false;                                       // ya tiene el cuaderno de nombres
  FoeInst* nameable = nullptr;                                // entidad de rodillas al alcance
  int dissolved = 0;                                          // entidades deshechas desde que empezo el encuentro
  float level = 1;                                            // dificultad: 0,65 historia, 1 normal, 1,35 dificil
  V3 swarmAt, camEye, camDir{0, 0, 1};                       // camara de la imagen en curso, para dibujar y apuntar
  bool camControl = false;

 private:
  void player(const StepIn& in);
  void npc(int i, float dt);
  void foeStep(FoeInst& f, float dt);
  void dogStepAi(FoeInst& f, float dt);
  bool follow(V3& p, float& yaw, V3& vel, Path& path, V3 goal, float speed, float dt, float r, float& pathT, float turnK);
  int push(V3 p, V3 vel);
  void endFoe(FoeInst& f);
  void noise(int sfx, V3 p, float vol, float pitch = 1) { if (snd) snd->at(sfx, p, vol, pitch); }
  void walkSound(int steps, int& last, V3 p, bool run, bool soft);
  V3 dodgeDir_, eyeNow_{0, 0, 0}, handAt_, beamDir_{0, 0, 1};
  float camDist_ = 2.4f, bob_ = 0, now_ = 0, swayT_ = 0, regenT_ = 0;
  int lastSteps_[kPeople] = {};
  Pose pose_;
  int foeSteps_[kFoes] = {};
  float swapT_ = 0, lockT_ = 0;
  bool camInit_ = false;
};
}  // namespace lb
