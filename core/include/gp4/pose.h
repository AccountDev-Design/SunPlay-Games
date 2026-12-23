#pragma once
// Esqueleto y animaciones procedurales. Una postura se describe con angulos por
// articulacion (Joints): asi se pueden mezclar dos animaciones sin saltos.
#include "gp4/math.h"
namespace gp4 {
enum Bone : uint8_t {
  B_PELVIS,
  B_SPINE,
  B_CHEST,
  B_HEAD,
  B_ARM_L,
  B_FORE_L,
  B_HAND_L,
  B_ARM_R,
  B_FORE_R,
  B_HAND_R,
  B_THIGH_L,
  B_SHIN_L,
  B_FOOT_L,
  B_THIGH_R,
  B_SHIN_R,
  B_FOOT_R,
  B_COUNT
};
struct Pose {
  M4 bone[B_COUNT];
};  // reposo -> pose, en espacio del modelo
struct Joints {
  V3 r[B_COUNT];
  V3 move;
};
Joints jointsIdle(float t);
Joints jointsWalk(float phase, float run);  // fase en radianes; run 0..1
Joints jointsJump(float t);                 // 0 despegue .. 1 caida
Joints jointsSeat(float t, float steer, bool drive);  // sentado; drive = manos al volante
Joints jointsMoto(float lean);
Joints jointsTalk(float t);
Joints jointsWave(float t);                 // levanta el brazo (parar un taxi, saludar)
Joints jointsUse(float t);                  // extiende la mano: puertas, mostradores
Joints jointsFall(float t);                 // 0 de pie .. 1 en el suelo
// Combate y detencion (arcade: gestos exagerados, sin tecnica real)
Joints jointsGuard(float t);
Joints jointsPunch(float t, int side);      // t 0..1; side 0 derecha, 1 izquierda
Joints jointsKick(float t);
Joints jointsSwing(float t);                // golpe con el baston de luz
Joints jointsHurt(float t);
Joints jointsAim(float kick);               // kick 0..1: retroceso
Joints jointsHandsUp(float t);
Joints jointsCuffed(float t);               // manos a la espalda
Joints jointsCuffing(float t);              // quien pone las esposas
Joints jointsCower(float t);                // agachado, protegiendose
Joints jointsPhone(float t);
Joints jointsPull(float t);                 // tira de alguien; t 0..1
Joints blend(const Joints& a, const Joints& b, float t);
Pose solvePose(const Joints& j);
inline Pose poseIdle(float t) { return solvePose(jointsIdle(t)); }
inline Pose poseWalk(float phase, float run) { return solvePose(jointsWalk(phase, run)); }
}  // namespace gp4
