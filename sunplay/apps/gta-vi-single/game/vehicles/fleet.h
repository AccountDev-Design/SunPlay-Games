#pragma once
// Los 1000 vehiculos de la ciudad. Cada uno existe siempre: modelo, color, matricula, estado, combustible y sitio. Solo unos
// pocos son vehiculos completos a la vez (Vehicles); el resto vive aqui y cuesta casi nada:
//
//   Parked   en su plaza          Light    circula por la red sin fisica, a turnos
//   Active   ocupa un hueco de Vehicles     Left  donde alguien lo dejo      Workshop  siniestro total: vuelve dias despues
#include "game/traffic/lanes.h"
#include "game/vehicles/model.h"
namespace gp4 {
class Fleet {
 public:
  static constexpr int kCars = 1000;
  enum class St : uint8_t { Parked, Light, Active, Left, Workshop };
  struct Car {
    float x, y, z, yaw;           // Light: ultima posicion calculada
    float s, v;                   // Light: metros en el carril y velocidad
    int16_t lane;
    int16_t slot;                 // Active: hueco de Vehicles
    uint8_t health, fuel, used, paint;
    St st;
    uint8_t days, zone;
    uint8_t golpes;               // chapa hundida, dos bits por lado (guardarChapa)
  };
  bool begin(const WorldData* w, const Lanes* l);
  void reset();                                  // partida nueva
  void update(float dt, float hour, int day);    // avanza una parte cada vez
  ModelKind kind(int i) const { return catalogue.kind(w_->fleet[i].model); }
  uint32_t plate(int i) const { return w_->fleet[i].plate; }
  const char* plateText(int i, char (&b)[12]) const;
  int driver(int i) const;                       // numero en el padron: siempre la misma persona
  // Vehiculos aparcados cerca de un punto, del mas cercano al mas lejano. Se recalcula una vez por imagen.
  void look(V3 eye);
  static constexpr int kNear = 96;
  int16_t near[kNear];
  int nnear = 0;
  // Uno que circula, para darle cuerpo cerca de `at`. Los que no se ven pueden adelantar camino: primero el que ya esta en el
  // sitio, despues uno del mismo barrio.
  int pick(V3 at, int zone, V3 focus, float keep, uint32_t dice) const;
  void activate(int i, int slot) { car[i].st = St::Active, car[i].slot = (int16_t)slot; }
  void toLight(int i, Lane l, float s, float v);
  void leave(int i, V3 p, float yaw, float health, float fuel, uint8_t paint);
  void wreck(int i) { car[i].st = St::Workshop, car[i].days = 2; }
  Car* car = nullptr;
  int turns = 20;                                // ajustes: cada cuantas imagenes avanza cada uno de los que no se ven
  struct Stats { int light = 0, active = 0, parked = 0, shop = 0; } stats;
  void count();
  // Partida guardada: solo lo que ha cambiado respecto al reparto inicial
  struct Saved { uint16_t id; uint8_t st, health, fuel, paint; int16_t yaw; float x, y, z; };
  int save(Saved* out, int max) const;
  void restore(const Saved* in, int n);

  void home(int i);                              // vuelve a su sitio de siempre

 private:
  void drive(int i, float dt);
  const WorldData* w_ = nullptr;
  const Lanes* l_ = nullptr;
  int at_ = 0, day_ = -1;
  float owed_ = 0;
  Rng rng_{71};
};
}  // namespace gp4
