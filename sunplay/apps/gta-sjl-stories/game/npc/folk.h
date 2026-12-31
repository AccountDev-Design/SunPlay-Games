#pragma once
// Padron: 6.000 vecinos de los alrededores. Viven en un cuadro de 3,7 km que se repite por el distrito (world_format.h): al irse a otro barrio, son otros
// los que andan cerca, y si vuelve el mismo numero en otra parte no se acuerda de nada, porque es otra persona. Cada uno, al nivel que hace falta:
//
//   ficha     siempre: en mundo.bin, nombre, aspecto, edad, casa, trabajo, coche, costumbres y a quien conoce; aqui, lo que recuerda
//   agenda    que hace ahora y con quien ha quedado. Se repasa por turnos, 125 por imagen: una vuelta al padron, segundo y medio
//   lista     quien estaria en la calle a menos de 190 m del jugador
//   cuerpo    solo los que lo rodean (Crowd): animacion, cara, choques, conversacion
//
// La misma persona vuelve siempre con la misma cara, la misma familia y los mismos recuerdos. Nadie esta en dos sitios: quien conduce,
// acompana o esta dentro de un local no pasea a la vez (Vida::busy). Los datos los fabrica herramientas/poblacion.py.
#include "game/player/people.h"
#include "game/vehicles/fleet.h"
#include "game/world/world_data.h"
namespace gp4 {
enum class FolkJob : uint8_t { Office, Shop, Industry, Hotel, Leisure, Retired, Student, Country, Airport, Split, Driver, Police, Medic, Count };
enum class Doing : uint8_t { Sleep, Home, Commute, Work, Lunch, Stroll, Fun, Meet, Count };
enum class Memory : uint8_t { Met, Talked, Bothered, Hurt, Saved, Robbed, SawCrime };  // lo que se le queda grabado
// Que es uno para otro. Del vinculo mas fuerte al mas debil
enum class Bond : uint8_t { None, Partner, Parent, Child, Sibling, Grandparent, Grandchild, Relative, Flatmate, Friend, Coworker, Classmate, Neighbour, Regular, Count };
enum Habit : uint8_t { H_EARLY = 1, H_SPORTY = 2, H_READER = 4, H_CHATTY = 8, H_HOMEBODY = 16, H_NIGHTOWL = 32, H_PHONE = 64, H_WINDOW = 128 };
class Folk {
 public:
  static constexpr int kPeople = 6000, kFirst = 2500;   // kFirst: los que ya vivian aqui en la 1.0, con el mismo numero
  struct Memo {              // 8 bytes: lo que ha vivido
    uint8_t mood = 128;      // 0 furioso .. 128 neutro .. 255 encantado con el protagonista
    uint8_t fear = 0;
    uint8_t met = 0;         // veces que se han cruzado de cerca
    uint8_t last = 0;        // ultimo suceso (Memory)
    int16_t slot = -1;       // cuerpo en Crowd, o -1
    uint8_t day = 0, talks = 0;
  };
  bool begin(const WorldData* w);
  void reset();
  void plan(float hour, int day, V3 here);       // la agenda de todos, de golpe: al empezar
  void update(float hour, int day, V3 focus);    // un grupo cada vez: agenda y quien anda cerca
  int turn() const { return at_; }               // por donde va el repaso
  static constexpr int kSlice = 125;
  // ---- Quien es ----
  Look look(int i) const { return folkLook(w_->folk[i].seed, elder(i)); }
  bool female(int i) const { return femaleBody(look(i).body); }
  bool elder(int i) const { return job(i) == FolkJob::Retired; }
  int age(int i) const { return w_->social[i].age; }
  FolkJob job(int i) const { return (FolkJob)(w_->folk[i].job % (int)FolkJob::Count); }
  const char* name(int i, char (&b)[56]) const;   // nombre y dos apellidos: los hijos llevan los de sus padres
  const char* jobName(int i) const;
  int perfil(int i) const;                        // voz del guion de la calle (herramientas/voces2.py): 0..5 mujer, 6..11 hombre, segun su edad
  float pitch(int i) const { return .95f + .11f * vi::hash01(w_->folk[i].seed, 0x90); }
  float temper(int i, int k) const { return vi::hash01(w_->folk[i].seed, 0xA0u + (uint32_t)k); }  // 0 paciencia, 1 valor, 2 sociable, 3 alegria, 4 paso
  bool has(int i, Habit h) const { return w_->social[i].habits & h; }
  int car(int i) const { return w_->social[i].car == 0xFFFF ? -1 : w_->social[i].car; }   // su vehiculo en el parque
  // ---- A quien conoce ----
  int groups(int i) const { return w_->social[i].nbond; }
  int group(int i, int k) const { return w_->mine[w_->social[i].bond + k]; }
  const WGroup& G(int g) const { return w_->group[g]; }
  int member(int g, int k) const { return w_->member[w_->group[g].first + k]; }
  Bond relation(int a, int b) const;              // que es b para a
  static const char* bondName(Bond b);
  int friendOf(int i, int k) const;               // los suyos, de mas a menos cercanos: familia, amigos, companeros. -1: no tiene mas
  int company(int i, int* out, int max, uint32_t dice) const;   // con quien saldria ahora mismo: los de su cita o alguien de casa que este libre
  // ---- Que hace ----
  Doing doing(int i, float hour, int day, uint16_t* cita = nullptr) const;   // cita: grupo con el que ha quedado, o 0xFFFF
  V3 where(int i, float hour, int day, bool* outside) const;  // sitio de su rutina a esta hora
  V3 spot(int g) const;                           // donde se ve ese grupo
  struct Goal { V3 p; int8_t type = -1; int16_t id = -1; };   // type: 0 lugar, 1 local, 2 casa o trabajo; -1, a ninguna parte en concreto
  Goal goal(int i, float hour, int day) const;    // adonde va si esta en la calle
  Vida* vida = nullptr;                           // agenda en marcha: tambien la lee el parque de vehiculos
  bool free(int i) const { return vida[i].busy == (uint8_t)Busy::Free && !vida[i].cuerpo && memo[i].slot < 0; }
  void remember(int i, Memory m, int day);
  // Vecinos que ahora mismo estarian en la calle cerca del jugador
  struct Near { int16_t id; float x, z; };
  static constexpr int kNear = 96;
  Near near[kNear];
  int nnear = 0;
  int pick(V3 at, uint32_t dice, int zone) const; // quien toca aqui: el mas cercano por rutina; si no hay, uno del barrio
  int patron(int poi, uint32_t dice) const;       // un parroquiano de ese local, o -1
  Memo* memo = nullptr;
  struct Saved { uint16_t id; uint8_t mood, fear, met, last, day, talks; };
  int save(Saved* o, int max) const;
  void restore(const Saved* in, int n, V3 donde);   // donde: el sitio de la partida, que decide quien es cada numero

 private:
  void agenda(int i, float hour, int day);
  int meeting(int i, float hour, int day, bool lunch) const;
  const WorldData* w_ = nullptr;
  int at_ = 0;
  V3 here_;                                      // por donde anda el jugador
  uint8_t* vuelta_ = nullptr;                    // en que repeticion del cuadro se vio por ultima vez a cada uno
  Near fresh_[kNear];
  int nfresh_ = 0;
};
}  // namespace gp4
