#pragma once
// HVDE · ImpactAudioSystem. Convierte lo que ha chocado (impact.h) en sonido. Que suena lo deciden los materiales, la fuerza, la clase de
// vehiculo, el lado y como estaba ya; el azar solo elige entre tres grabaciones del mismo golpe y mueve el tono un poco.
//
// Cada golpe son hasta cuatro capas: la de lo que golpea, la de contra que, y si es fuerte, cristal y trozos que caen. Nunca se repite la
// misma grabacion dos veces seguidas, y en un monton de choques a la vez solo se oyen los mas importantes.
#include "game/audio/audio.h"
#include "game/hvde/impact.h"
namespace gp4 {
class Vehicles;
enum class ImpactSound : uint8_t { Metal, Body, Glass, Concrete, Asphalt, Vehicle, Rollover, Landing, Debris, Count };   // IMPACT_METAL .. IMPACT_DEBRIS
const char* nombre(ImpactSound s);
class ImpactAudio {
 public:
  static constexpr int kVariantes = 3, kCapas = 4;
  int maximo = 7;                                 // golpes sonando a la vez; el resto de canales es para motores, voces y ambiente
  struct Capa {
    ImpactSound tipo = ImpactSound::Metal;
    uint8_t variante = 0;
    V3 at;
    float vol = 0, tono = 1, alcance = 80;
    Sfx sfx() const { return (Sfx)((int)Sfx::ImpMetal + (int)tipo * kVariantes + variante); }
  };
  int plan(const Impacto& i, const Vehicles& v, Capa out[kCapas]);   // que capas lleva este golpe, sin tocarlas
  void update(float dt, const Vehicles& v, Audio& a, V3 oido);       // una vez por imagen
  void clear();
  struct { uint32_t tocados[(int)ImpactSound::Count] = {}, callados = 0; int alavez = 0; } stats;
  Capa ultima;                                    // la ultima tocada (pruebas)

 private:
  int suenan() const;
  int variante(ImpactSound s);
  uint8_t antes_[(int)ImpactSound::Count] = {};
  float espera_[(int)ImpactSound::Count] = {}, fin_[12] = {};
  Rng rng_{91};
};
}  // namespace gp4
