#pragma once
// El trafico que no esta encima del jugador: mas de cien vehiculos del parque (Fleet) rodando a la vez. Cada uno es el que es -modelo,
// color, matricula y conductor-, sigue al que lleva delante, frena, hace cola en el semaforo, no entra en un cruce ocupado ni se queda en
// medio, y elige su camino. Sin fisica, sin peatones sueltos y sin adelantamientos: eso solo hace falta cerca.
//
//   a menos de 48 m   pasa a Traffic y Vehicles, con cuerpo completo, en el mismo punto y a la misma velocidad
//   a mas de 62       vuelve aqui
//   a unos 175        aparece o sigue su viaje como un numero mas (Fleet::drive)
#include "game/traffic/lanes.h"
#include "game/vehicles/siluetas.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
class Traffic;
class Caravana : public PageUser {
 public:
  void pageIn(int) override { streetT_ = 0; }
  void pageOut(int slot) override;
  static constexpr int kMax = 150;
  static constexpr float kRadio = 175;
  struct Coche {
    int16_t id = -1;                             // numero en el parque; -1: hueco
    Lane lane = -1, next = -1;
    bool curve = false;
    uint8_t brake = 0;
    float s = 0, v = 0;                          // eje delantero: metros en el carril, o en la curva
    float len = 4.5f, front = 1.3f;              // largo, y del centro al eje delantero
    uint8_t each = 1;
    float side = 0, yield = 0;                   // se arrima; segundos que le quedan dejando pasar a una sirena
    float turn = 0, wait = 0, brio = 1, d = 1e6f;
    ModelKind kind;
    Curve c;
    V3 p, rear;                                  // rear: eje trasero. Va a rastras del delantero, como en un coche de verdad: al girar no se desliza
    float yaw = 0, base = 2.6f;                  // base: entre ejes
    bool placed = false;
    uint8_t due = 0;                             // imagenes desde que se movio
  };
  struct Context { V3 focus, camera, vel; const Gfx* gfx; float hour, night, rain, density; bool fill, driving; V3 keep; float keepR; };
  bool begin(WorldData* w, Traffic* t, Vehicles* v);
  void clear();
  void reseed(uint32_t seed) { rng_ = Rng(seed), frame_ = 0; }                // banco de pruebas
  void update(float dt, const Context& c);
  void think();                                  // cada uno conduce un poco. Puede ir en el otro nucleo mientras nadie mas toca la calle
  void draw(Gfx& g, WorldView& w, Siluetas& s);
  // Donde esta en esta imagen: de lejos solo conduce una de cada dos, y entre medias se le adelanta por donde iba
  V3 seen(int i) const { const Coche& q = v[i]; return q.due ? q.p + V3{sinF(q.yaw), 0, cosF(q.yaw)} * (q.v * dt_ * (float)q.due) : q.p; }
  // Lo que Traffic necesita saber de ellos
  float gap(Lane l, float from, float& v, bool siren = false) const; // siren: no cuentan los que se han arrimado. de `from` a la trasera del siguiente en ese carril; los que ya vienen por el cruce, con metros negativos
  bool busy(int node, const V3* pt, int n, float r, Lane from) const;   // alguno cruzando por ahi
  bool close(V3 p, float r) const;
  void sweep(V3 p, float r) { if (v) for (int i = 0; i < kMax; ++i) if (v[i].id >= 0) { const float x = v[i].p.x - p.x, z = v[i].p.z - p.z; if (x * x + z * z < (r + v[i].len * .5f) * (r + v[i].len * .5f)) drop(i); } }   // los de ahi siguen su viaje sin verse
  bool adopt(int fleetId, ModelKind k, Lane l, Lane next, float s, float v, const Curve* c, const V3* rear = nullptr);   // uno que deja de tener cuerpo
  bool room() const { return free() >= 0; }
  int limit = 120;                               // ajustes
  bool on = true, visits = true;                 // visits: se ven coches de visita junto a la acera
  // En plena mision el trafico es el de siempre, el de Traffic por su cuenta: la calzada no puede ponerselo mas dificil a quien juega la
  // historia. Los de aqui se van retirando donde no se ven, y no llegan mas
  bool calm = false;
  Coche* v = nullptr;
  struct Stats {
    int all = 0, drawn = 0, stopped = 0, promoted = 0, demoted = 0, recycled = 0, maxWait = 0;
    float want = 0;
  } stats;

 private:
  float wayX_ = 0, wayZ_ = 1;                    // hacia donde va el jugador al volante
  struct Tramo { int16_t e; float want[2]; uint8_t have[2], pad[2]; };
  void index();                                  // quien hay en cada carril
  void streets(const Context& c);
  void populate(const Context& c, int tries);
  void park(const Context& c, int tries);        // coches aparcados junto a la acera y en los aparcamientos
  void step(int i, float dt, const Context& c);
  void choose(Coche& q);
  bool enter(int i, float left);                 // puede pasar el cruce?
  bool unseen(const Context& c, V3 p, float r) const;
  void place(Coche& q);
  void drop(int i);
  int free() const { for (int i = 0; i < kMax; ++i) if (v[i].id < 0) return i; return -1; }
  const WorldData* w_ = nullptr;
  Traffic* t_ = nullptr;
  Vehicles* cars_ = nullptr;
  static constexpr int kHash = 256, kAll = kMax + Vehicles::kMax, kTramos = 250;
  struct Slot { float s, v, len; int16_t next; Lane lane; int16_t who; } *slot_ = nullptr;   // len: del eje delantero a la trasera
  int16_t head_[kHash];
  int nslot_ = 0, ntr_ = 0, nin_ = 0;
  int16_t in_[kMax];                             // los que ahora estan dentro de un cruce
  Tramo* tr_ = nullptr;
  uint8_t* mark_ = nullptr;
  float streetT_ = 0;
  V3 streetAt_;
  uint32_t frame_ = 0;
  float owed_ = 0, dt_ = 0;
  Context ctx_{};
  Rng rng_{41};
};
}  // namespace gp4
