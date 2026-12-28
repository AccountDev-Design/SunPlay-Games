#pragma once
// HVDE · CharacterAnimationController. Lo que hace una persona desde que recibe un golpe hasta que vuelve a andar:
//
//   NORMAL > IMPACT_REACTION > EJECTION > AIRBORNE > FALLING > GROUND_CONTACT > DOWNED > RECOVERY > STANDING > NORMAL
//
// En el aire y por el suelo manda la fisica (character_physics); la animacion solo dice a que postura tiran los musculos y con cuanta
// fuerza. Esa postura se elige por lo que esta pasando: hacia donde sale, como de deprisa gira, cuanto le queda para el suelo y como
// va orientado. Al levantarse manda la animacion, y empieza en la postura exacta en que lo ha dejado la fisica.
#include "game/hvde/character_physics.h"
#include "game/player/gestures.h"
namespace gp4 {
enum class CharState : uint8_t { Normal, ImpactReaction, Ejection, Airborne, Falling, GroundContact, Downed, Recovery, Standing, Count };
const char* nombre(CharState s);
enum class Vuelo : uint8_t { Estirado, Molinete, Ovillo, Protegido, DeLado, DeEspaldas, Count };   // como va por el aire
enum class Alza : uint8_t { DeEspaldas, DeBruces, PorLaIzquierda, PorLaDerecha, Count };            // como se levanta
struct Salida {                                   // de donde viene y como
  V3 v;                                           // velocidad del cuerpo
  V3 dir;                                         // hacia donde lo ha lanzado el golpe
  float fuerza = 0;                               // 1: lo justo para salir; 2: el doble
  int coche = -1;                                 // el que deja; -1 si iba a pie
  float retiene = 0;                              // cuanto le frenan las piernas al salir: de ahi sale la voltereta
  uint32_t semilla = 0;
  uint16_t suceso = 0;
};
class Accidentado {
 public:
  bool on = false;
  CharState st = CharState::Normal;
  float t = 0, total = 0;                         // segundos en este estado y desde el principio
  Cuerpo cuerpo;
  Vuelo vuelo = Vuelo::Estirado;
  Alza alza = Alza::DeEspaldas;
  float reposo = 1.2f;                            // segundos que se queda en el suelo; lo alarga quien le quita salud
  int coche = -1;
  uint16_t suceso = 0;
  bool simple = false;                            // a media distancia: menos calculo
  // Resultado: postura, matriz para dibujarla, y donde esta para el resto del juego
  Joints j;
  M4 m;
  V3 p;                                           // punto del suelo bajo el cuerpo
  float yaw = 0;
  Joints pie;                                     // al levantarse, la misma postura apoyada en `p` y `yaw`: la hereda Body
  void lanza(const Joints& j, const M4& m, float talla, const Salida& s);
  void update(float dt, const Cuerpo::Contexto& c);
  bool acabado() const { return on && st == CharState::Standing && t > .35f; }
  bool enElAire() const { return st == CharState::ImpactReaction || st == CharState::Ejection || st == CharState::Airborne || st == CharState::Falling; }
  bool haCaido() const { return st >= CharState::GroundContact; }
  uint32_t pasado = 0;                            // estados por los que ha pasado, un bit por cada uno (pruebas)
  static Vuelo ultimo;                            // el que se uso la ultima vez: no se repite seguido

 private:
  void pasa(CharState s);
  void elige(const Cuerpo::Contexto& c);
  Joints enVuelo() const;
  void levanta(float dt, const Cuerpo::Contexto& c);
  V3 dir_;
  float fuerza_ = 0, fase_ = 0, ritmo_ = 1, lado_ = 1, quieto_ = 0, dura_ = 1.8f, corre_ = 0;
  bool fuera_ = true;
  uint32_t semilla_ = 0;
  Joints desde_;                                  // postura y matriz con las que empieza a levantarse
  Giro qDesde_;
  V3 oDesde_;
};
Joints vueloPose(Vuelo v, float fase, float amplitud, float lado);   // en el espacio de la cadera
Joints caidaPose(float frente, float costado);                      // antes de tocar: frente 1 boca abajo .. -1 de espaldas
Joints alzaPose(Alza a, float k, bool piernas = true);              // k 0 en el suelo .. 1 de pie
float alzaTiempo(Alza a);
// Quien va sentado se vence hacia donde lo lleva la inercia. `l`: sacudida en los ejes del vehiculo, m/s
Joints sacudido(Joints j, V3 l, bool aturdido);
Joints apoyada(const Joints& j, const M4& m, V3 p, float yaw, float talla);   // una postura colgada de la cadera, escrita como las demas: con los pies en `p`
}  // namespace gp4
