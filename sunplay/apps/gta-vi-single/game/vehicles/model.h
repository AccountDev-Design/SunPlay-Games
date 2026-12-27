#pragma once
// Catalogo de vehiculos: 500 modelos con medidas, nombre y caracter de conduccion propios. Un vehiculo se identifica con su
// clase (turismo, furgoneta...) y su modelo; sin modelo vale el generico de la clase, que siempre esta en memoria.
#include "gp4/models.h"
#include "gp4/pack.h"
namespace gp4 {
constexpr uint16_t kNoModel = 0xFFFF;
constexpr int kModels = 500;
struct ModelKind {
  CarKind k = CarKind::Sedan;
  uint16_t model = kNoModel;
  constexpr ModelKind() = default;
  constexpr ModelKind(CarKind c, uint16_t m = kNoModel) : k(c), model(m) {}
  constexpr operator CarKind() const { return k; }
  constexpr explicit operator int() const { return (int)k; }
  constexpr explicit operator uint8_t() const { return (uint8_t)k; }
};
struct CarTune {
  const char* name;
  float mass, accel, vmax, brake, grip, steer;  // kg, m/s2, m/s, m/s2, coef., radianes
  float soft, price, tank;                      // suspension (1 = turismo), precio, litros
  uint8_t seats;
};
struct Catalogue {
  struct Card { uint8_t kind, old; uint16_t name; CarDims dims; };  // tal como lo escribe herramientas/recursos.cpp
  bool begin(const Assets* common);
  ModelKind kind(int model) const { return {(CarKind)card[model].kind, (uint16_t)model}; }
  const char* name(ModelKind k) const;
  int count() const { return kModels; }
  const Card* card = nullptr;
  const char* names = nullptr;
  CarTune* tune = nullptr;                      // calculado al empezar a partir de la clase y las medidas
};
extern Catalogue catalogue;
const CarTune& carTune(ModelKind k);
}  // namespace gp4
