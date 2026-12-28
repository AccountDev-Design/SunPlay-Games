#pragma once
// HVDE · Impactos. Todo lo que choca deja aqui un aviso con lo que hace falta para oirlo, verlo y sufrirlo: que materiales se han
// tocado, donde, con que fuerza y a que accidente pertenece. La cola dura un paso y tiene sitio fijo: si se llena, entra el mas fuerte.
#include "gp4/math.h"
#include "gp4/world_format.h"
namespace gp4 {
enum class Materia : uint8_t { Metal, Cristal, Hormigon, Asfalto, Blando, Cuerpo, Plastico, Agua };
enum class Golpe : uint8_t { Coche, Muro, Objeto, Aterriza, Vuelca, Cuerpo, Cristal, Pieza };   // contra que, o que ha pasado
struct Impacto {
  Golpe que = Golpe::Coche;
  Materia mat = Materia::Metal;                   // de lo que recibe el golpe
  uint8_t clase = 0;                              // CarKind del vehiculo, si lo hay: un camion no suena como una moto
  int16_t a = -1, b = -1;                         // vehiculos; o a: numero de cuerpo (Golpe::Cuerpo)
  V3 at, n;
  float v = 0;                                    // cambio de velocidad, m/s
  uint16_t suceso = 0;                            // accidente al que pertenece
};
struct Impactos {
  static constexpr int kMax = 16;
  Impacto q[kMax];
  int n = 0;
  void add(const Impacto& i) {
    int k = n;
    if (n < kMax) ++n;
    else { k = 0; for (int j = 1; j < kMax; ++j) if (q[j].v < q[k].v) k = j; if (q[k].v >= i.v) return; }
    q[k] = i;
  }
};
inline Materia materiaDe(uint8_t suelo) {
  switch (suelo) {
    case GM_GRASS: case GM_SAND: case GM_DIRT: case GM_FOREST: case GM_FIELD: return Materia::Blando;
    case GM_WATER: return Materia::Agua;
    case GM_SIDEWALK: case GM_PAVING: case GM_CONCRETE: case GM_ROCK: case GM_PATH: return Materia::Hormigon;
    case GM_WOOD: return Materia::Plastico;
    default: return Materia::Asfalto;
  }
}
}  // namespace gp4
