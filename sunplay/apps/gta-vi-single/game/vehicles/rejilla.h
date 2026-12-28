#pragma once
// Indice espacial de los vehiculos: casillas de 8 m en una tabla fija, sin memoria dinamica. Cada uno se apunta en la casilla de su
// centro, y al preguntar se ensancha la busqueda con el tamano del que pregunta y con el del mayor apuntado: un autobus que
// cruza varias casillas se encuentra igual que un compacto. La casilla real se guarda, asi que dos lejanas que caen en el mismo
// hueco de la tabla no se confunden ni se visitan dos veces.
#include <cmath>
#include <cstdint>
#include <cstring>
namespace gp4 {
class Rejilla {
 public:
  static constexpr int kHuecos = 64, kMax = 48;
  static constexpr float kLado = 8;
  void clear() { memset(head_, -1, sizeof head_), mayor_ = 0; }
  void put(int i, float x, float z, float medio) {
    const int16_t a = casilla(x), b = casilla(z);
    const int h = hueco(a, b);
    x_[i] = x, z_[i] = z, cx_[i] = a, cz_[i] = b, next_[i] = head_[h], head_[h] = (int8_t)i;
    if (medio > mayor_) mayor_ = medio;
  }
  bool lejos(int i, float x, float z, float d) const { return fabsf(x - x_[i]) > d || fabsf(z - z_[i]) > d; }   // se ha movido desde que se apunto
  // Llama a f(j) con todos los que pueden estar a menos de medio + (medio de j) de ese punto; tambien con alguno mas lejano
  template <class F>
  void cerca(float x, float z, float medio, F f) const {
    const float r = medio + mayor_;
    const int a0 = casilla(x - r), a1 = casilla(x + r), b0 = casilla(z - r), b1 = casilla(z + r);
    for (int b = b0; b <= b1; ++b)
      for (int a = a0; a <= a1; ++a)
        for (int j = head_[hueco(a, b)]; j >= 0; j = next_[j]) if (cx_[j] == a && cz_[j] == b) f(j);
  }

 private:
  static int16_t casilla(float v) { return (int16_t)floorf(v * (1 / kLado)); }
  static int hueco(int a, int b) { return (a * 7 + b * 37) & (kHuecos - 1); }
  int8_t head_[kHuecos], next_[kMax];
  int16_t cx_[kMax], cz_[kMax];
  float x_[kMax], z_[kMax], mayor_ = 0;
};
}  // namespace gp4
