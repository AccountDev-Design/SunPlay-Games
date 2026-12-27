#pragma once
// Animacion. Los pies se apoyan en puntos fijos del mundo y las piernas se resuelven hacia ellos: por construccion no
// resbalan y siguen escalones y cuestas. Encima van la inercia del cuerpo, los gestos, la mirada y la cara.
#include "cast.h"
#include "lb.h"
namespace lb {
// Altura del suelo en (x, z) para quien esta a la altura y. La da el mundo; el visor pone la suya
extern float (*floorAt)(float x, float z, float y);

enum class Gest : uint8_t {
  None, Talk, TalkHands, TalkFirm, Point, Shrug, Nod, Shake, Crossed, Hips, Think, Grieve, Scared, Around, Wave, Read, Radio, Wipe, Sweep, Use, Pull, Crank, Lift, Shield, Lean,   // de cintura para arriba
  Sit, SitTalk, Kneel, Cower, Fall, Lying, GetUp, Stumble, Wash, Pray,                                                                                                          // de cuerpo entero
  Count
};
constexpr int kGests = (int)Gest::Count;
extern const char* const kGestName[kGests];         // nombres en los guiones
float gestLength(Gest g);                           // segundos; 0: se mantiene hasta que se cambie
inline bool gestWhole(Gest g) { return g >= Gest::Sit; }

struct Foot { V3 at, from; float yaw = 0, fromYaw = 0, s = 1, roll = 0; bool down = true; };   // s: avance del vuelo
struct Face { float jaw = 0, blink = 0, brow = 0, frown = 0, smile = 0, lookX = 0, lookY = 0; };
struct Rig {
  Foot foot[2];
  float phase = 0, speed = 0, run = 0, lean = 0, bank = 0, drop = 0, breath = 0, t = 0, seed = 0;
  float lastYaw = 0, turnRate = 0, crouch = 0, quake = 0;
  V3 lastVel;
  float weight = 0;                                 // hacia que pie se carga el peso, -1..1
  Gest gest = Gest::None, prev = Gest::None;
  float gt = 0, pt = 0, mixG = 1;                   // reloj del gesto, del anterior, y mezcla entre los dos
  float headYaw = 0, headPitch = 0, wantYaw = 0, wantPitch = 0, lookK = 0;   // mirada, respecto al cuerpo
  float aim = 0, aimYaw = 0, aimPitch = 0;          // linterna levantada
  Face face;
  float blinkT = 2, mood = 0, talk = 0;             // mood: -1 miedo, 0, 1 alegria; talk: volumen de la voz
  int steps = 0;                                    // pisadas dadas: el sonido las cuenta
  V3 stepAt;
  bool dog = false;
};
struct RigIn { V3 p, vel; float yaw, scale; const Style* style; const Skeleton* sk; };
void rigReset(Rig& r, const RigIn& in);
void rigStep(Rig& r, const RigIn& in, float dt);
void rigGesture(Rig& r, Gest g);
void rigPose(const Rig& r, const RigIn& in, Pose& out);
void headPose(const M4& head, const Face& f, M4 out[16]);
M4 bodyMatrix(V3 p, float yaw, float scale);
// Entidades: misma marcha, otra manera de llevar el cuerpo. `alarm` 0..1 persecucion; `burn` 0..1 cuanto la hiere la luz
struct FoeLook { Foe kind; float alarm, burn, attack, rise; };
void foePose(const Rig& r, const RigIn& in, const FoeLook& l, Pose& out);
struct DogRig { Foot foot[4]; float phase = 0, speed = 0, t = 0, head = 0, jaw = 0, lastYaw = 0, turn = 0; int steps = 0; };
void dogReset(DogRig& d, const RigIn& in);
void dogStep(DogRig& d, const RigIn& in, float dt);
void dogPose(const DogRig& d, const RigIn& in, const FoeLook& l, Pose& out);
Pose solve(const Skeleton& s, const Joints& j);
// Mano (0 izquierda, 1 derecha) en espacio del modelo
inline V3 handAt(const Pose& p, const Skeleton& s, int side) { const int b = side ? B_HAND_R : B_HAND_L; return p.bone[b].point(s.j[b] + V3{0, -.06f, .02f}); }
}  // namespace lb
