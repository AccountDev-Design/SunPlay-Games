#pragma once
// Gestos por accion: cada cosa que hace una persona tiene el suyo. Se describen con pocas posturas clave: altura y giro del
// cuerpo, y a que punto va cada muneca. La cinematica inversa pone los angulos.
#include "game/player/rig.h"
namespace gp4 {
enum class Anim : uint8_t {
  Idle, Move, Jump, Sit, Drive, Ride, Talk, Wave, Use, Fall, Rise, Guard, PunchR, PunchL, Kick, Swing, Hurt, Aim, Pull, HandsUp, Cuffed, Cuffing, Cower, Phone,
  SitDown, StandUp,                                 // con los pies quietos delante del asiento
  PickUp, Check,                                    // agacharse: recoger algo, atender a alguien en el suelo
  DoorPull, DoorPush,                               // puerta de un local: tirar al entrar, empujar al salir
  Fridge, Drink, Eat, Remote, Wardrobe, Rummage, Pin, Wash,  // vivienda
  Pay, Give, Bag, Threat, Write, Radio, Point, Beckon,       // mostrador, atraco y policia
  Board,                                            // subir o bajar de un vehiculo: la postura la pone game/vehicles/boarding
  Shove, Push, Stumble,                             // empujon; llevar a alguien a empellones; trastabillar de espaldas
  Halt, Draw, Holster, Scan, Tackle,                // policia: alto con la palma; sacar y enfundar; otear; echarse encima
  AimLow,                                           // apuntar rodilla en tierra
  Count_
};
float gestureTime(Anim a);                          // duracion natural; 0 = postura que se mantiene
Joints gesture(Anim a, float t, uint32_t seed, float& kneel);  // kneel 0..1: el pie de atras apoya solo la bola
Joints idlePose(float t, uint32_t seed, bool lively);          // en reposo: respira, cambia el peso, mira, se cruza de brazos...
Joints talkPose(float t, uint32_t seed);            // habla con las manos: varios gestos que se encadenan
Joints jumpPose(float t);                           // t en segundos desde el despegue
Joints sitPose(float k);                            // 0 de pie .. 1 sentado, con los pies en el origen
constexpr float kSeatBack = .42f;                   // lo que queda el asiento por detras de los pies
Joints risePose(float k, V3 foot[2]);               // 0 tumbado boca arriba .. 1 de pie
}  // namespace gp4
