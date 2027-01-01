#pragma once
// Investigacion basica. Cada delito grave del que la policia se entera deja un expediente con lo que se sabe: que ropa llevaba, en
// que vehiculo iba, si lo grabo una camara. Mientras esta abierto, un agente que lo vea con esa ropa o en ese coche lo reconoce.
// Cambiarse o cambiar de coche despista; con los dias se enfria; pagar la multa lo cierra. Logica pura: no sabe del mundo.
#include "game/crime/wanted.h"
#include "game/vehicles/model.h"
namespace gp4 {
enum Clue : uint8_t { CLUE_CLOTHES = 1, CLUE_CAR = 2, CLUE_PLATE = 4, CLUE_CAMERA = 8 };
struct Seen {               // lo que se puede ver del protagonista en un instante
  uint8_t hero = 0, outfit = 0;
  bool inCar = false, owned = false;
  uint8_t kind = 0, paint = 0;
  uint16_t model = kNoModel;
  int8_t garage = -1;
};
struct Case {               // 32 bytes, tal cual en la partida guardada
  uint8_t state = 0;        // 0 libre, 1 abierto, 2 frio
  uint8_t crime = 0, hero = 0, clues = 0;
  uint8_t outfit = 0, kind = 0, paint = 0, heat = 0;   // heat: interes de la policia, 0..100
  uint16_t model = kNoModel;
  int16_t poi = -1;         // local, si fue en uno
  float x = 0, z = 0;
  float opened = 0;         // hora del juego en que se abrio, contada desde el dia 0
  int16_t fine = 0;
  int8_t garage = -1;
  uint8_t acts = 1;         // delitos que reune
  float cited = 0;          // hora en que llega la multa por el coche a su nombre; 0: no la hay
};
static_assert(sizeof(Case) == 32, "Case");
struct Shop {               // como quedo un local despues de un atraco
  int16_t day = -99;        // ultimo atraco
  uint8_t times = 0, till = 0;  // till: porcentaje de caja que habia entonces
};
class Cases {
 public:
  static constexpr int kMax = 6, kShops = 128;      // locales con memoria de atracos. En la partida van en dos trozos: los 64 primeros, donde siempre (save.h)
  Case list[kMax];
  Shop shop[kShops];
  void clear() { *this = Cases{}; }
  // Un delito denunciado o visto. `clues`: que alcanzaron a ver. Si es de la misma racha, amplia el expediente.
  int report(Crime c, float x, float z, int poi, const Seen& s, uint8_t clues, float now, float scale);
  void addClue(int hero, const Seen& s, uint8_t clues, float now);  // lo han visto huir
  // Avanza el tiempo del juego. Devuelve la multa que acaba de llegar por correo (coche a su nombre), o 0.
  int age(float now);
  float match(const Seen& s) const;        // 0..1: cuanto encaja lo que se ve ahora con lo que se busca
  int open(int hero) const;                // expedientes abiertos
  int fines(int hero) const;               // lo que costaria cerrarlos
  int settle(int hero);                    // se cierran todos: devuelve el total
  // Locales
  void robbed(int poi, int day) { if (poi >= 0 && poi < kShops) shop[poi].day = (int16_t)day, shop[poi].times = (uint8_t)(shop[poi].times < 250 ? shop[poi].times + 1 : 250); }
  bool closed(int poi, int day, float hour) const;   // precintado hasta la manana siguiente
  bool grudge(int poi, int day) const;               // aun no le quieren vender
  float markup(int poi, int day) const;              // sube los precios un tiempo
  float till(int poi, int day) const;                // cuanto hay en la caja, 0..1
};
const char* clueText(const Case& c, char (&b)[64]);
}  // namespace gp4
