#pragma once
// HVDE · HealthDamageController. Cuanto dano hace cada golpe a una persona, y que un mismo golpe no se cobre dos veces.
//
// Lo que cuenta es el cambio de velocidad del cuerpo en una decima de segundo: ahi ya van la velocidad relativa, la masa de los dos, el
// angulo y la frenada. Despues pesan la direccion, contra que ha dado y lo que lo protegia. No toca la salud: devuelve cuanto hay que
// quitar, y la quita quien la tiene (Player::health, Ped::hp o la del conductor), con sus reglas de siempre: el protagonista no baja de 5.
#include "game/hvde/impact.h"
#include "game/vehicles/model.h"
namespace gp4 {
enum class Gravedad : uint8_t { Ninguna, Light, Moderate, Severe, Extreme, Count };   // IMPACT_LIGHT .. IMPACT_EXTREME
const char* nombre(Gravedad g);
struct TablaSalud {                               // configurable: desde que golpe empieza cada categoria y cuanto quita ahi
  float desde[(int)Gravedad::Count] = {0, 2.5f, 5, 8.5f, 13};      // m/s
  float quita[(int)Gravedad::Count] = {0, 0, 7, 24, 52};           // puntos de salud sobre 100, al empezar la categoria; entre dos, en proporcion
  float tope = 85, extremo = 6;                   // lo mas que quita un golpe, y puntos por m/s en la ultima categoria
  float cabina = .58f, moto = .9f;                // parte del golpe que llega a quien va dentro
  float frente = 1, costado = 1.25f, detras = .7f, arriba = 1.1f;
};
class HealthDamage {
 public:
  TablaSalud tabla;
  Gravedad gravedad(float dv) const;
  float dano(float dv) const;                     // sin direccion ni proteccion
  // Quien va sentado. `l`: hacia donde se va el cuerpo, en los ejes del vehiculo
  float ocupante(V3 l, CarKind k, Gravedad* g = nullptr) const;
  // Un cuerpo que da contra algo. `roza`: velocidad a la que resbala por el suelo
  float cuerpo(float dv, float roza, Materia m, bool cabeza, Gravedad* g = nullptr) const;
  // Lo que falta por quitar de este golpe: el mismo accidente y la misma fase solo cobran la diferencia si el golpe ha ido a mas
  enum Fase : uint8_t { Cabina, Aire, Suelo, Atropello };
  float cobra(int quien, uint16_t suceso, Fase f, float dano, Gravedad g = Gravedad::Ninguna);
  void update(float dt);
  void clear() { for (Cuenta& c : q_) c = Cuenta{}; }
  struct { uint32_t golpes = 0, repetidos = 0; float total = 0; uint32_t por[(int)Gravedad::Count] = {}; } stats;

 private:
  struct Cuenta { int32_t quien = -1; uint16_t suceso = 0; uint8_t fase = 0; float hecho = 0, t = 0; } q_[24];
};
}  // namespace gp4
