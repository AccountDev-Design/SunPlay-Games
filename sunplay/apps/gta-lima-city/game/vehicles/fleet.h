#pragma once
// Los 3.500 vehiculos de los alrededores. Cada uno tiene modelo, color, matricula, dueno y sitio en un cuadro de 3,7 km que se repite por el distrito
// (world_format.h): vaya uno donde vaya, siempre hay alrededor los suyos. Solo unos pocos son vehiculos completos a la vez (Vehicles); el resto vive aqui:
//
//   Parked   en su plaza          Light    circula por la red sin fisica, a turnos: mas a menudo cuanto mas cerca
//   Garage   guardado             Active   ocupa un hueco de Vehicles
//   Left     donde alguien lo dejo      Workshop  siniestro total: vuelve dias despues
//
// Un coche solo sale si quien lo conduce quiere ir a algun sitio y esta libre: la agenda es del padron (Vida, que rellena game/npc/folk).
#include "game/traffic/lanes.h"
#include "game/vehicles/model.h"
namespace gp4 {
enum class Busy : uint8_t { Free, Wheel, Passenger, Inside };   // al volante, de acompanante, dentro de un local
struct Vida {                                    // en que anda cada vecino. Lo comparten el padron, el parque y el trafico
  uint8_t doing = 0, busy = 0;                   // Doing y Busy
  uint8_t quiere = 0;                            // le hace falta el coche ahora
  uint8_t cuerpo = 0;                            // tiene cuerpo: va a pie cerca del jugador
  uint16_t cita = 0xFFFF;                        // grupo con el que ha quedado
};
inline bool menudo(const ModelKind& k) { return k == CarKind::Moto || catalogue.trimovil(k); }   // cabe por cualquier pasaje
class Fleet : public PageUser {
 public:
  static constexpr int kCars = 3500;
  enum class St : uint8_t { Parked, Light, Active, Left, Workshop, Garage };   // las partidas guardan Left y Workshop: lo nuevo, detras
  struct Car {
    float x, y, z, yaw;           // Light: ultima posicion calculada
    float s, v;                   // Light: metros en el carril y velocidad
    int16_t lane;
    int16_t slot;                 // Active: hueco de Vehicles
    uint8_t health, fuel, used, paint;
    St st;
    uint8_t days, zone;
    uint8_t golpes;               // chapa hundida, dos bits por lado (guardarChapa)
    uint8_t guia;                 // Light: lo lleva la caravana (game/traffic/caravana), a la vista
    uint8_t lod;                  // aparcado: con que se dibujo la ultima vez, malla * 16 + nivel de detalle
    uint16_t tick;                // Light: cuando se movio por ultima vez, en 1/16 s
  };
  void pageIn(int slot) override;                // los que tienen plaza en ese sector, a su sitio
  void pageOut(int slot) override;
  bool begin(WorldData* w, const Lanes* l);
  void reset();                                  // partida nueva
  void settle(V3 here) { here_ = here, settle(); }
  void settle();                                 // cada uno donde toca segun la agenda, de golpe
  void update(float dt, float hour, int day, V3 focus);    // avanza una parte cada vez
  ModelKind kind(int i) const { return catalogue.kind(w_->fleet[i].model); }
  uint32_t plate(int i) const { return w_->fleet[i].plate; }
  const char* plateText(int i, char (&b)[12]) const;
  int driver(int i) const { return w_->fleet[i].driver; }   // numero en el padron: siempre la misma persona, que no lleva otro
  bool works(int i) const { return w_->fleet[i].moving == 1; }    // taxi, reparto, autobus...
  Vida* vida = nullptr;                          // agenda del padron
  // Vehiculos aparcados cerca de un punto, del mas cercano al mas lejano. Se recalcula una vez por imagen.
  void look(V3 eye);
  static constexpr int kNear = 144;
  int16_t near[kNear];
  int nnear = 0;
  // Uno que circula, para darle cuerpo cerca de `at`: el que ya anda por ahi. Si no hay ninguno, uno del mismo barrio de los que no se ven.
  int pick(V3 at, int zone, V3 focus, float keep, uint32_t dice);
  // Aparcados de visita: junto a la acera se ven tambien coches que duermen en un garaje. Son los de siempre, con su dueno, y se pueden coger
  static constexpr int kVisit = 130;
  bool visit(uint32_t key, V3 p, float yaw, int zone, uint32_t dice);   // false: esa plaza ya la tiene alguien o no queda nadie que venga
  void leaveFar(V3 focus, float r);              // los que quedan lejos vuelven a su garaje
  int visits() const { return nvisit_; }
  bool visiting(int i) const { for (int k = 0; k < nvisit_; ++k) if (visit_[k].id == i) return car[i].st == St::Parked; return false; }   // aparcado de paso
  void makeRoom(V3 p, float r) { for (int k = 0; k < nvisit_; ++k) if (Car& c = car[visit_[k].id]; c.st == St::Parked && (c.x - p.x) * (c.x - p.x) + (c.z - p.z) * (c.z - p.z) < r * r) home(visit_[k].id); }
  int find(CarKind k, V3 at, float minD);  // el mas cercano de esa clase que circula a mas de minD; si no hay, uno de la cochera; o -1
  void activate(int i, int slot) { car[i].st = St::Active, car[i].slot = (int16_t)slot, car[i].guia = 0; }
  void toLight(int i, Lane l, float s, float v); // con su conductor al volante
  void leave(int i, V3 p, float yaw, float health, float fuel, uint8_t paint);
  void wreck(int i) { release(i), car[i].st = St::Workshop, car[i].days = 2; }
  Car* car = nullptr;
  int turns = 20;                                // ajustes: cada cuantas imagenes avanza cada uno de los que no se ven
  struct Stats { int light = 0, active = 0, parked = 0, shop = 0, garage = 0; } stats;
  void count();
  // Partida guardada: solo lo que ha cambiado respecto al reparto inicial
  struct Saved { uint16_t id; uint8_t st, health, fuel, paint; int16_t yaw; float x, y, z; };
  int save(Saved* out, int max) const;
  void restore(const Saved* in, int n);

  void home(int i);                              // vuelve a su plaza o a su garaje

 private:
  void drive(int i, float dt);
  bool outing(int i, V3 focus, bool all);        // sale o se recoge, si le toca
  void release(int i) { if (vida && car[i].st == St::Light && vida[driver(i)].busy == (uint8_t)Busy::Wheel) vida[driver(i)].busy = (uint8_t)Busy::Free; }
  V3 base(int i) const;
  const WorldData* w_ = nullptr;
  const Lanes* l_ = nullptr;
  int at_ = 0, day_ = -1, round_ = 0, plan_ = 0;
  float clock_ = 0;
  Rng rng_{71};
  uint16_t *parkOf_ = nullptr, *parkIdx_ = nullptr;   // los que tienen plaza en la calle, por casillas del cuadro
  static int cellOf(int sector) { return (sector / kBigX % kTorus) * kTorus + sector % kBigX % kTorus; }
  V3 here_;                                      // por donde anda el jugador
  static constexpr int kLeft = 160;
  int16_t left_[kLeft];                          // los que alguien dejo por ahi
  int nleft_ = 0;
  struct Visit { uint32_t key; int16_t id; } visit_[kVisit];
  int nvisit_ = 0;
  V3 lookAt_{-1e6f, 0, 0};
  uint32_t lookN_ = 0;
};
}  // namespace gp4
