#pragma once
// Neumatico: la curva de Pacejka ("formula magica") en una tabla de 97 valores. Se calcula una vez al arrancar; en cada paso solo
// hay una lectura interpolada, sin senos ni arcotangentes.
//
// El deslizamiento combinado `r` va normalizado: 1 es donde el neumatico da lo maximo; por debajo agarra, por encima patina y da
// cada vez menos, hasta un 75 % poco mas o menos. La tabla guarda fuerza / r, asi las dos componentes salen de una multiplicacion.
#include "game/vehicles/model.h"
namespace gp4 {
class Goma {
 public:
  static constexpr int kN = 96;
  static constexpr float kPaso = 16;              // muestras por unidad: la tabla llega a r = 6
  void begin();
  float q(float r) const {                        // agarre(r) / r
    const float x = r * kPaso;
    if (x >= kN - 1) return t_[kN - 1] * ((kN - 1) / x);
    const int i = (int)x;
    return t_[i] + (t_[i + 1] - t_[i]) * (x - (float)i);
  }
  float agarre(float r) const { return q(r) * r; }  // 0..1

 private:
  float t_[kN + 1] = {};
};
extern Goma goma;
// Reparto de pesos y traccion de cada clase. La potencia, el freno, el agarre y la dureza son los de CarTune, de siempre.
struct Chasis {
  float delante;    // parte del peso que llevan las ruedas de delante
  float alto;       // altura del centro de gravedad, en metros
  float traccion;   // parte de la fuerza del motor que va delante: 1 delantera, 0 trasera
  float vuelve;     // cuanto ayuda la direccion a no cruzarse: 1 turismo, 0 nada
  bool controla;    // control de traccion
};
const Chasis& chasis(CarKind k);
struct Suelo { float agarre, blando; };           // respecto al asfalto, y cuanto mas hay que deslizar para el maximo agarre
Suelo sueloDe(uint8_t mat, bool campo);           // `campo`: todoterreno o camioneta
}  // namespace gp4
