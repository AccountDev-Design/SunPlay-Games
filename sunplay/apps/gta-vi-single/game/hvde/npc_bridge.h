#pragma once
// HVDE · NPCPhysicsBridge. Une la fisica de personajes con quien la sufre: el protagonista, los conductores, sus acompanantes, la policia
// y la gente de la calle. Todos pasan por aqui y con las mismas reglas; no hay una fisica para el jugador y otra para los demas.
//
//   ocupantes()  tras mover los vehiculos: mira la sacudida de cada asiento, quita salud y decide quien sale despedido y por donde
//   update()     mueve los cuerpos sueltos, cobra las caidas y devuelve el mando a cada uno cuando ya esta de pie
//
// Niveles: cerca, el cuerpo entero a 120 pasos por segundo; a media distancia, sin musculos ni paredes; lejos, una caida sencilla con la
// misma velocidad. Al cambiar de nivel se conservan sitio, velocidad y postura.
#include "game/hvde/character_animation.h"
#include "game/hvde/health_damage.h"
namespace gp4 {
class Session;
struct Ped;
struct UmbralSalida {                             // m/s de sacudida que aguanta el asiento, por direccion; configurable
  float frente = 11.5f, costado = 10, detras = 16, arriba = 13, moto = 4.8f, pesado = 1.25f;
  float hueco = .55f;                             // si la puerta o el parabrisas de ese lado ya no estan
  float cristal = 5.5f;                           // velocidad que se deja al romper lo que tenga delante
};
class Accidentes {
 public:
  static constexpr int kMax = 6;                  // cuerpos a la vez; uno siempre queda para el protagonista
  void begin(Session* s) { s_ = s; }
  void clear();
  void ocupantes(float dt);
  void update(float dt);
  Accidentado cuerpo[kMax];
  int16_t dueno[kMax] = {-1, -1, -1, -1, -1, -1};  // numero de peaton, o kPlayer
  UmbralSalida umbral;
  HealthDamage salud;
  int cerca = 6;                                  // ajustes: cuantos con todo el calculo
  const Accidentado* de(int hueco) const { return hueco >= 0 && hueco < kMax && cuerpo[hueco].on ? &cuerpo[hueco] : nullptr; }
  const Accidentado* jugador() const;
  // Aguanta el asiento? 1 es lo justo. `l`: sacudida en los ejes del vehiculo; `asiento`: 0 conductor, 1 copiloto
  float exige(const Vehicle& c, V3 l, int asiento) const;
  bool expulsa(int coche, int asiento, V3 rel, V3 abs, float fuerza);   // sale despedido; false si no hay sitio
  bool atropella(int ped, int coche);             // alguien a pie, golpeado por un vehiculo
  struct Aviso {                                  // lo ultimo que ha pasado, para la camara y el sonido
    bool salida = false, suelo = false;           // en este paso alguien ha salido despedido, o ha tocado el suelo
    int hueco = -1;
    bool jugador = false;
    float fuerza = 0;
  } aviso;
  struct { uint32_t expulsados = 0, jugador = 0, vecinos = 0, atropellos = 0, sinSitio = 0, levantados = 0; int activos = 0; } stats;
  float ultimoGolpe = 0;                          // salud que ha perdido el protagonista en este paso

 private:
  int libre(bool jugador);
  void suelta(int i);                             // el hueco queda libre; si era de un peaton que sigue en el suelo, sigue con la caida sencilla
  void quita(int quien, float dano);
  void acaba(int i);
  float contacto_[kMax] = {};
  Session* s_ = nullptr;
};
}  // namespace gp4
