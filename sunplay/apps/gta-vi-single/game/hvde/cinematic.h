#pragma once
// HVDE · CinematicController. La secuencia de un accidente grave, de principio a fin y siempre con salida:
//
//   A  IMPACTO     se detecta y se prepara la camara
//   B  LENTA       el tiempo baja a la escala pedida, sin escalon
//   C  SEGUIR      la camara acompana a quien ha salido despedido: encuadre que cambia con el vuelo y zoom poco a poco
//   D  CAIDA       ha tocado el suelo: se queda con el un momento
//   E  FIN         el tiempo, el sonido y la camara vuelven a lo normal; despues, el personaje se recupera por su cuenta
//
// La secuencia corre con el reloj de verdad, no con el ralentizado, y tiene un tope de duracion: pase lo que pase, acaba. Cualquier cosa
// que corte la partida (un fundido, una cinematica, el menu) la corta tambien.
#include "game/player/camera.h"
namespace gp4 {
class Session;
class CinematicController {
 public:
  enum class Fase : uint8_t { Nada, Impacto, Lenta, Seguir, Caida, Fin };
  struct Ajustes {
    bool lenta = true, camara = true;             // las dos opciones de Configuracion
    float escala = .25f;                          // velocidad del tiempo en lo mas lento
    float baja = .20f, sube = .85f;               // segundos en bajar y en recuperar
    float espera = .95f;                          // lo que se queda mirando tras la caida
    float tope = 8.5f;                            // segundos como mucho, contando todo
    float descanso = 14;                          // entre dos secuencias de vecinos
  } ajustes;
  void update(float real, Session& s);            // una vez por imagen, antes de avanzar la partida
  void corta();                                   // todo a lo normal ahora mismo
  // Un vistazo a algo que pasa cerca (llega gente por el aire). No frena el tiempo ni quita el mando: la camara gira hacia alli un momento, desde donde
  // ya esta, y vuelve. No sale si hay otra secuencia, si se esta apuntando o conduciendo deprisa, ni dos veces en un minuto y medio
  void vista(Session& s, V3 a, float dura);
  bool mirando() const { return vistaT_ > 0; }
  void salta() { if (activa() && fase < Fase::Fin) pasa(Fase::Fin); }   // el jugador no quiere verla
  bool activa() const { return fase != Fase::Nada; }
  float escala() const { return escala_; }        // por cuanto hay que multiplicar el tiempo de la partida
  float apaga() const { return apaga_; }          // 0 sonido normal .. 1 amortiguado del todo
  Fase fase = Fase::Nada;
  bool jugador = false;                           // a quien sigue: al protagonista o a un vecino
  int hueco = -1;                                 // su cuerpo en Accidentes; -1: el coche
  float total = 0;
  struct { uint32_t empezadas = 0, acabadas = 0, cortadas = 0, tope = 0; float larga = 0; } stats;

 private:
  void empieza(Session& s, int hueco, bool jugador, float fuerza);
  void pasa(Fase f) { fase = f, t_ = 0; }
  void camara(float real, Session& s);
  bool objetivo(Session& s, V3& at, V3& v, float& alto) const;
  float t_ = 0, escala_ = 1, apaga_ = 0, desde_ = 1, calma_ = 0, fuerza_ = 1;
  float lado_ = 1, giro_ = 0, dist_ = 6, sube_ = 1.4f, fov_ = 50, peso_ = 0, esquiva_ = 0;
  V3 foco_, vFoco_, ojo_, vOjo_, rumbo_{0, 0, 1};
  int coche_ = -1;
  V3 vista_;
  float vistaT_ = 0, vistaDe_ = 1, vistaCalma_ = 0;
};
}  // namespace gp4
