#pragma once
// Catalogo de vehiculos: 2.100 modelos con medidas, nombre y caracter de conduccion propios. Un vehiculo se identifica con su
// clase (turismo, furgoneta...) y su modelo; sin modelo vale el generico de la clase, que siempre esta en memoria.
#include "gp4/models.h"
#include "gp4/pack.h"
namespace gp4 {
constexpr uint16_t kNoModel = 0xFFFF;
constexpr int kModels = 2100;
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
struct DoorCard {                               // puertas, en milimetros: bisagra y borde de la delantera y de la trasera (0 y 0: no hay)
  int16_t za, zb, zc, zd, hx, sill, belt, roof;
  bool front() const { return za > zb; }
  bool rear() const { return zc > zd; }
};
struct Catalogue {
 public:
  struct Card {                                 // tal como lo escribe herramientas/recursos.cpp
    uint8_t kind, spare;
    uint16_t name;
    CarDims dims;
    int16_t seat[3];                            // de quien conduce, en milimetros
    uint16_t flags;                             // 1 descubierto, 2 cristales oscuros detras, 4 mototaxi: tres ruedas
  };
  bool begin(const Assets* common);
  ModelKind kind(int model) const { return {(CarKind)card[model].kind, (uint16_t)model}; }
  const char* name(ModelKind k) const;
  bool open(ModelKind k) const { return k.model < kModels ? card[k.model].flags & 1 : k == CarKind::Moto; }
  bool trimovil(ModelKind k) const { return k.model < kModels && card[k.model].flags & 4; }
  int count() const { return kModels; }
  const DoorCard& doors(ModelKind k) const { return door[k.model < kModels ? (int)CarKind::Count + k.model : (int)k.k]; }
  const Card* card = nullptr;
  const DoorCard* door = nullptr;               // las 12 clases y despues los modelos
  const char* names = nullptr;
  const CarTune& tune(int model);               // vale mientras no se pidan otros 159 modelos: no guardar la referencia. Solo el hilo del juego
 private:
  static constexpr int kTunes = 160;
  CarTune* pool_ = nullptr;
  int16_t* owner_ = nullptr;
  uint8_t* where_ = nullptr;
  int next_ = 0;
};
extern Catalogue catalogue;
const CarTune& carTune(ModelKind k);
}  // namespace gp4
