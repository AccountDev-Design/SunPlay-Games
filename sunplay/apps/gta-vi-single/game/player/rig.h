#pragma once
// Cinematica inversa y marcha. Las posturas de core/src/pose.cpp dan angulos; aqui se decide DONDE van los pies y las manos
// y se calculan los angulos que llevan hasta alli. Asi el pie de apoyo se queda clavado en el suelo mientras el cuerpo avanza.
//
// Espacio del cuerpo: metros, origen en el suelo entre los pies, +X izquierda, +Y arriba, +Z al frente.
#include "gp4/pose.h"
namespace gp4 {
namespace rig {
V3 rest(int bone);                       // articulacion en reposo
float atan2Q(float y, float x);          // aproximaciones: error < 1e-4 rad, sin llamar a la libreria
float acosQ(float x);

// Un pie: `at` es el punto del suelo bajo el tobillo con la planta apoyada. pitch > 0 levanta la punta (apoya el talon);
// pitch < 0 levanta el talon (apoya la bola). El punto que apoya no se mueve al cambiar el cabeceo.
struct Foot {
  V3 at;
  float pitch = 0, yaw = 0;
};
constexpr float kFootX = .102f, kHeel = -.075f, kBall = .095f;  // respecto al tobillo, a lo largo del pie
V3 ankle(const Foot& f);
void leg(Joints& j, int side, const Foot& f);             // side 0 izquierda, 1 derecha. Respeta la pelvis que ya tenga `j`
float hipRoom(const Joints& j, int side, const Foot& f);  // cuanto puede subir (+) o debe bajar (-) la pelvis para llegar
M4 chest(const Joints& j);                                // pecho en el espacio del cuerpo
void arm(Joints& j, const M4& chest, int side, V3 wrist, float swivel, float weight);  // lleva la muneca a un punto
Joints mirror(const Joints& j);                           // izquierda <-> derecha

// Marcha. `cyc` 0..1 es un ciclo completo (dos pasos); el pie izquierdo toca el suelo en 0 y lo deja en `duty`.
struct Gait {
  float stride, duty, travel, run;  // metros por ciclo, fraccion apoyada, recorrido del pie apoyado, 0 andar .. 1 correr
};
Gait gait(float speed, float lateral, float legs);
struct Style {                      // manera de andar de cada persona
  float arms = 1, sway = 1, legs = 1, stoop = 0;
};
Foot step(const Gait& g, float cyc, V3 dir, float side);  // donde esta el pie en este punto del ciclo
bool grounded(const Gait& g, float cyc);
Joints walkUpper(const Gait& g, float cyc, float fwd, const Style& s);  // tronco, brazos y pelvis
}  // namespace rig
}  // namespace gp4
