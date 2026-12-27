#pragma once
// Padron: los 2500 vecinos de la ciudad. Todos existen a la vez en tres planos:
//
//   ficha     siempre, 16 bytes en mundo.bin + 8 de memoria aqui: nombre, aspecto, voz, caracter, casa, trabajo, amistades,
//             lo que recuerda de los protagonistas
//   rutina    se calcula con la hora: donde esta ahora y que hace. No cuesta nada hasta que se pregunta
//   cuerpo    solo los que rodean al jugador (Crowd): animacion, cara, choques, conversacion
//
// La misma persona vuelve siempre con la misma cara, la misma ropa y los mismos recuerdos.
#include "game/player/people.h"
#include "game/world/world_data.h"
namespace gp4 {
enum class FolkJob : uint8_t { Office, Shop, Industry, Hotel, Leisure, Retired, Student, Country, Airport, Split };
enum class Doing : uint8_t { Sleep, Home, Commute, Work, Lunch, Stroll, Fun };
enum class Memory : uint8_t { Met, Talked, Bothered, Hurt, Saved, Robbed, SawCrime };  // lo que se le queda grabado
class Folk {
 public:
  static constexpr int kPeople = 2500;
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
  void update(float hour, int day, V3 focus);    // un grupo cada vez: quien anda cerca
  Look look(int i) const { return folkLook(w_->folk[i].seed, elder(i)); }
  bool female(int i) const { return femaleBody(look(i).body); }
  bool elder(int i) const { return job(i) == FolkJob::Retired; }
  FolkJob job(int i) const { return (FolkJob)(w_->folk[i].job % 10); }
  const char* name(int i, char (&b)[40]) const;
  const char* jobName(int i) const;
  int voice(int i) const;                         // 0..2 hombre, 3..5 mujer
  float pitch(int i) const { return .95f + .11f * vi::hash01(w_->folk[i].seed, 0x90); }
  float temper(int i, int k) const { return vi::hash01(w_->folk[i].seed, 0xA0u + (uint32_t)k); }  // 0 paciencia, 1 valor, 2 sociable, 3 alegria
  Doing doing(int i, float hour, int day) const;
  V3 where(int i, float hour, int day, bool* outside) const;  // sitio de su rutina a esta hora
  int friendOf(int i, int k) const;               // familia y companeros: los de su misma casa o trabajo. -1: no tiene mas
  void remember(int i, Memory m, int day);
  // Vecinos que ahora mismo estarian en la calle cerca del jugador
  struct Near { int16_t id; float x, z; };
  static constexpr int kNear = 64;
  Near near[kNear];
  int nnear = 0;
  int pick(V3 at, uint32_t dice, int zone) const; // quien toca aqui: el mas cercano por rutina; si no hay, uno del barrio
  Memo* memo = nullptr;
  struct Saved { uint16_t id; uint8_t mood, fear, met, last, day, talks; };
  int save(Saved* o, int max) const;
  void restore(const Saved* in, int n);

 private:
  const WorldData* w_ = nullptr;
  int at_ = 0;
  Near fresh_[kNear];
  int nfresh_ = 0;
  uint16_t *homeOf_ = nullptr, *homeIdx_ = nullptr;  // vecinos por casa
};
}  // namespace gp4
