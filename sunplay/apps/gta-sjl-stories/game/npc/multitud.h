#pragma once
// La multitud: cientos de vecinos en la calle a la vez. Cada uno es alguien del padron (Folk), con su aspecto, su paso y los suyos, pero
// aqui solo ocupa cien bytes: anda por la acera, dobla esquinas, espera y cruza con el semaforo, charla en corro, se sienta, mira un
// escaparate, espera el autobus, pasea por la plaza, el parque o la playa y huye si pasa algo. Se dibuja con figuras (world/figuras).
//
//   a menos de 15 m del jugador    recibe un cuerpo completo (Crowd), en el mismo sitio y con el mismo paso
//   a mas de 22                    lo devuelve y sigue su camino aqui
//   a unos 115                     aparece o se olvida: ahi mide tres puntos de alto. Mas cerca, solo donde no se ve
//
// Cuantos hay lo deciden el barrio, la hora, la lluvia y los ajustes. Nadie entra en edificios.
#include "game/npc/crowd.h"
#include "game/world/figuras.h"
namespace gp4 {
class Multitud : public PageUser {
 public:
  void pageIn(int slot) override;                // los comercios de esa pagina
  void pageOut(int slot) override;
  static constexpr int kMax = 440;
  static constexpr float kRadio = 115;
  enum class St : uint8_t { Walk, Corner, Wait, Cross, Stand, Talk, Sit, Roam, Run };
  enum Motivo : uint8_t { Nada, Escaparate, Autobus, Telefono, Fila, Publico, Artista, Suelo, Saluda };   // Suelo: el grupo entero, sentado en el cesped o la arena
  struct Gente {
    int16_t folk = -1;                           // -1: hueco libre
    int16_t edge = -1;                           // acera por la que va; -1: a su aire en un sitio abierto
    int16_t lead = -1, next = -1;                // con quien va; cruce o tramo siguiente
    int8_t side = 1, dir = 1, nside = 1, ndir = 1;
    St st = St::Walk;
    uint8_t rank = 0, n = 1;                     // su sitio en el grupo y cuantos son (quien guia)
    uint8_t sub = 0, act = FP_IDLE;              // figura; postura cuando esta parado
    uint8_t why = 0;                             // parado: Motivo
    bool jog = false, turn = false, crossed = false, fresh = true;   // turn: doblando una esquina a la carrera; fresh: sin colores
    float s = 0, u = .5f, v = 1.3f, t = 0, phase = 0, now = 0;   // now: velocidad de verdad
    V3 p, to, home;
    uint8_t each = 1;                            // cada cuantas imagenes se mueve
    float voz = 0;                               // esta hablando
    float yaw = 0, d = 1e6f;                     // d: distancia al jugador o a la camara, la menor
    uint8_t due = 0;                             // imagenes desde que dio el ultimo paso
  };
  bool begin(WorldData* w, const Collision* c, Traffic* t, const Figuras* f, const People* people, Crowd* crowd);
  void clear(Crowd& C);
  void reseed(uint32_t seed) { rng_ = Rng(seed), frame_ = 0, share_ = -1, reach_ = 15, paint_ = meet_ = 0; }   // banco de pruebas
  void update(float dt, const Crowd::Context& c, Crowd& C);   // quien hay, quien llega y quien cambia de nivel
  void think();                                  // cada uno da su paso. Puede ir en el otro nucleo mientras nadie mas toca la calle
  void draw(Gfx& g, const WorldView& w, Figurantes& f);
  // Donde esta en esta imagen: de lejos solo da un paso una de cada dos o de cada cuatro, y entre medias se le adelanta por donde iba
  V3 seen(int i) const { const Gente& q = g[i]; return q.due && q.now > .3f ? q.p + V3{sinF(q.yaw), 0, cosF(q.yaw)} * (q.now * dt_ * (float)q.due) : q.p; }
  // Un peaton completo que esta algo lejos y hace algo corriente: con su figura se ve igual y cuesta veinte veces menos. false: hace falta la malla
  bool sketch(Gfx& g, const WorldView& w, const Ped& p, int slot);
  float cerca = 14;                              // a menos de esto, con malla; se acorta cuando hay demasiados delante
  Figurantes* out = nullptr;
  void alarm(V3 at, float radius);               // algo grave: unos corren y otros miran
  int summon(Crowd& C, V3 at, float r, int max); // da cuerpo a los mas cercanos a un punto: testigos, a quien se apunta
  int summon(Crowd& C, V3 from, float yaw, float reach, float cone);   // al que este en esa direccion
  void leave(int i, Crowd& C) { drop(i, C); }    // deja la calle: su sitio lo ocupa otro (un agente de ronda)
  bool demote(int i, Crowd& C, float out = 0);   // ese peaton y los suyos vuelven aqui, si todos estan mas lejos que eso
  int crossing(Obstacle* o, int max, V3 focus) const;   // los que van por la calzada
  int limit = 400;                               // ajustes
  float density = 1;                             // ajustes: gente en la calle
  bool on = true;
  bool hola(int& a, int& b) { a = hola_, b = holaA_, hola_ = -1; return a >= 0; }   // dos que se acaban de saludar
  Gente* g = nullptr;
  struct Stats {
    int all = 0, drawn = 0, groups = 0, grouped = 0, walking = 0, talking = 0, sitting = 0, waiting = 0, crossing = 0, roaming = 0;
    int filas = 0, artistas = 0, publico = 0, suelo = 0, saludos = 0;   // gente en cada cosa ahora mismo; saludos, desde el principio
    int met = 0, arrived = 0;                    // conocidos que se han encontrado y se han parado; llegadas a la puerta de un comercio
    int promoted = 0, demoted = 0, crossings = 0, seen = 0;   // seen: aparecieron a la vista a menos de 95 m (debe ser 0)
    float want = 0;
  } stats;

 private:
  struct Street { int16_t e; float s0, s1, want[2]; uint8_t have[2], pad[2]; };
  void streets(const Crowd::Context& c);
  void populate(const Crowd::Context& c, Crowd& C, int tries);
  void step(int i, float dt, const Crowd::Context& c, Crowd& C);
  void follow(int i, float dt);
  void corner(Gente& q);
  void meet(int i, const Crowd::Context& c, Crowd& C);   // se cruza con alguien que conoce: se paran a hablar
  bool shop(Gente& q, float was, const Crowd::Context& c);   // pasa por delante de un comercio y se para. Nadie entra
  void still(Gente& q, const Crowd::Context& c);
  bool place(int k, int side, const Crowd::Context& c, Crowd& C);
  bool open(const Crowd::Context& c, Crowd& C);
  bool bench(const Crowd::Context& c, Crowd& C);
  bool stop(const Crowd::Context& c, Crowd& C);
  bool queue(const Crowd::Context& c, Crowd& C);   // fila delante de un comercio
  bool show(const Crowd::Context& c, Crowd& C);    // alguien actua en una plaza y otros se paran a mirarlo
  V3 turnoFila(int door, int k, float* yaw) const;
  int ndoor_ = 0, nnear_ = 0;
  int16_t near_[24];                             // los comercios de alrededor
  int16_t hola_ = -1, holaA_ = -1;               // los ultimos que se han saludado: Dialogo les pone voz
  int add(int who, Crowd& C);
  int bring(int i, Crowd& C, int max);
  void drop(int i, Crowd& C);                    // y los que van con el
  bool unseen(const Crowd::Context& c, V3 p) const;
  bool promote(int i, Crowd& C, const Crowd::Context& c, bool force = false);
  void exchange(const Crowd::Context& c, Crowd& C);
  float lat(int e, float u) const { const WEdge& E = w_->edge[e]; return pasoLibre(E, u); }
  V3 onPath(const Gente& q, float s) const { V3 p = w_->along(q.edge, s, (float)q.side * lat(q.edge, q.u)); p.y += .14f; return p; }
  bool reserved(const Crowd::Context& c, V3 p) const { return c.keepR > 0 && (p.x - c.keep.x) * (p.x - c.keep.x) + (p.z - c.keep.z) * (p.z - c.keep.z) < c.keepR * c.keepR; }
  const WorldData* w_ = nullptr;
  const Collision* c_ = nullptr;
  Traffic* t_ = nullptr;
  const Figuras* fig_ = nullptr;
  const People* people_ = nullptr;
  uint16_t (*lut_)[64] = nullptr;                // colores de cada uno, ya con la luz; al final, los de los peatones completos
  uint32_t pedId_[Crowd::kMax] = {}, pedAt_[Crowd::kMax] = {};
  uint8_t pedLod_[Crowd::kMax] = {};             // 1: el peaton completo de ese hueco se dibujo con su figura
  static constexpr int kStreets = 240;
  Street* st_ = nullptr;
  struct Door { int16_t poi, edge; float s; int8_t side; V3 at, out; } *door_ = nullptr;   // comercios y quioscos (poi -1), por calles; out: hacia donde esta la gente
  static constexpr int kDoorPage = 110;           // comercios por pagina, como mucho
  uint16_t* doorOf_ = nullptr;                   // por tramo: el primero de los suyos
  uint8_t* doorN_ = nullptr;                     // y cuantos son
  uint8_t* mark_ = nullptr;                      // por tramo: su sitio en st_, mas uno
  Crowd* C_ = nullptr;
  int nst_ = 0, paint_ = 0, meet_ = 0, top_ = 0, haveOpen_ = 0;   // top_: a partir de aqui, todo libre
  float streetT_ = 0, share_ = -1, wantOpen_ = 0;
  V3 streetAt_;
  float reach_ = 15;                             // a esta distancia se da cuerpo completo: menos cuanta mas gente haya encima
  uint32_t frame_ = 0;
  float owed_ = 0, dt_ = 0;                      // segundos pendientes de think(); los de la ultima vez
  Crowd::Context ctx_{};
  Rng rng_{23};
};
}  // namespace gp4
