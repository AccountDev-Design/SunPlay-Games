#pragma once
// Subir y bajar de un vehiculo, con la misma coreografia para el protagonista, los conductores y la policia: llegar a la puerta,
// abrirla, meter una pierna, sentarse, meter la otra y cerrar. Todo se calcula en el espacio del vehiculo, asi que los pies, las
// manos y la puerta van siempre juntos aunque la calle este en cuesta.
#include "game/player/rig.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
struct Cabin {              // un asiento visto desde su puerta, como si estuviera siempre a la izquierda
  float side = 1;           // +1 izquierda, -1 derecha
  int door = -1;            // 0 y 1 delanteras (izquierda y derecha), 2 y 3 traseras; -1: no tiene
  bool moto = false, bus = false, drive = true;
  V3 stand;                 // donde se pone quien abre
  V3 seat;                  // pelvis sentada
  float hx = 0, za = 0, zb = 0, belt = 1, floor = .3f, roof = 1.4f;
};
Cabin cabin(const Vehicle& c, int seat);           // 0 conductor, 1 copiloto, 2 y 3 atras
struct Boarded {            // resultado de un instante
  V3 p;
  float yaw = 0, door = 0;
  Joints j;
};
float boardTime(const Cabin& s, bool out, bool haste);
float seatedAt(const Cabin& s, bool out, bool haste);  // segundo a partir del cual ya esta sentado (o ya esta de pie)
void board(const Vehicle& c, const Cabin& s, bool out, float t, bool haste, Boarded& r);
Joints seated(float t, float steer, bool drive, float floor);  // sentado en un coche: manos al volante, pies en el suelo de la cabina
float cabinFloor(ModelKind k);                     // suelo de la cabina respecto a la matriz del asiento
}  // namespace gp4
