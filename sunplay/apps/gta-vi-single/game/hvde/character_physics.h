#pragma once
// HVDE · CharacterPhysics. El cuerpo de una persona cuando manda la fisica: 14 masas unidas por huesos de longitud fija, con topes en las
// articulaciones y musculos que tiran hacia una postura. Es el mismo para el protagonista y para cualquier vecino.
//
// Los musculos son fuerzas internas: por fuertes que sean, ni empujan el cuerpo ni lo hacen girar. En el aire la trayectoria es la de
// una piedra, y encogerse o estirarse cambia lo deprisa que gira, como en un salto de trampolin.
#include "game/hvde/impact.h"
#include "game/hvde/rigid_body.h"
#include "game/vehicles/vehicle.h"
#include "gp4/pose.h"
namespace gp4 {
enum Masa : uint8_t { M_CADERA_I, M_CADERA_D, M_CINTURA, M_HOMBRO_I, M_HOMBRO_D, M_CABEZA, M_CODO_I, M_MANO_I, M_CODO_D, M_MANO_D, M_RODILLA_I, M_PIE_I, M_RODILLA_D, M_PIE_D, M_TOTAL };
class Cuerpo {
 public:
  struct Contexto {
    const Collision* col;
    const Vehicles* cars;
    int propio = -1;                              // vehiculo del que esta saliendo: mientras tanto no choca con el
  };
  // Empieza con una postura: `m` es la matriz con la que se dibuja a la persona, y `v` la velocidad de cada punto
  void empieza(const Joints& j, const M4& m, float talla);
  void empuja(V3 v, V3 w);                        // velocidad de todo el cuerpo y giro alrededor de su centro
  void empujaMasa(int i, V3 dv) { v_[i] = v_[i] + dv; }
  // Hacia donde tiran los musculos: `fuerza` 0 muerto .. 1 en tension
  void postura(const Joints& j, float fuerza);
  void paso(float dt, const Contexto& c);         // pasos fijos de 1/120 s; lo que sobre, se interpola al dibujar
  // Para dibujar: postura y matriz, entre los dos ultimos pasos
  void dibujo(Joints& j, M4& m) const;
  V3 centro() const, velocidad() const, giro() const;
  float energia() const;                          // cinetica, por unidad de masa
  V3 masa(int i) const { return p_[i]; }
  V3 velMasa(int i) const { return v_[i]; }
  M4 pelvis() const;                              // ejes de la cadera: +X izquierda, +Y hacia la cabeza, +Z al frente
  M4 pecho() const;
  static float peso(int i);
  float talla() const { return talla_; }
  // Lo que ha tocado en esta llamada a paso()
  struct Toque {
    float v = 0;                                  // mayor cambio de velocidad del cuerpo contra algo
    V3 at, n;
    Materia mat = Materia::Asfalto;
    int masa = -1, coche = -1;
  } toque;
  float mueve = 0;                                // velocidad media de las masas: para saber si se ha parado
  bool apoya = false;                             // alguna masa toca el suelo
  bool escurre = false;                           // se ha quedado encima de un vehiculo: se deja caer por el lado que tiene mas cerca
  bool simple = false;                            // a media distancia: sin musculos, sin paredes y con el suelo plano bajo el cuerpo
  bool cuadra() const;                            // todos los huesos miden lo suyo y no hay valores imposibles
  float hundido = 0;                              // cuanto se ha metido en el suelo como mucho (para las pruebas)

 private:
  void musculos(float h);
  void huesos();
  void suelo(const Contexto& c);
  void coches(const Contexto& c, float h);
  V3 p_[M_TOTAL], a_[M_TOTAL], v_[M_TOTAL];       // sitio, sitio en el paso anterior y velocidad
  V3 meta_[M_TOTAL];                              // postura pedida: tronco y piernas en los ejes de la cadera; brazos y cabeza, en los del pecho
  float fuerza_ = 0, talla_ = 1, debe_ = 0;
  float piso_[M_TOTAL] = {};                      // cota bajo cada masa
  bool hay_[M_TOTAL] = {};
  V3 n_{0, 1, 0};
  uint8_t mat_ = 0;
  float choque_ = 0, suelo_ = 0, pared_ = 0, chapa_ = 0;   // cambio de velocidad contra coches en este paso; y en la ultima decima, contra cada cosa
  V3 muroN_, muroAt_;
  mutable V3 codo_[4];                            // hacia donde dobla cada codo y cada rodilla: cuando estan rectos no se sabe, y se recuerda
};
// Angulos de una matriz de giro en el orden en que los usa solvePose (Y, X, Z), y al reves
V3 angulos(V3 X, V3 Y, V3 Z);
void acerca(Joints& a, const Joints& b);          // el mismo giro escrito con los angulos mas parecidos a los de b, para fundir sin vueltas raras
void posado(Joints& j, const M4& m, float talla, V3 suelo, V3 n, const float* piso = nullptr);   // brazos y piernas de una postura colgada de la cadera, por encima de ese plano o de la cota de cada masa
}  // namespace gp4
