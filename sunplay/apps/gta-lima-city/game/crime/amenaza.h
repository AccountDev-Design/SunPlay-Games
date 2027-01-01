#pragma once
// Cuanta fuerza puede usar la policia, y por que. Es una sola decision para todos: ningun agente elige por su cuenta si saca el arma.
//
//   PALABRA    un aviso: se acercan, le hablan y le dan ocasion de pararse
//   MANOS      lo persiguen y lo sujetan. Sin nada en la mano
//   CONTENER   bastones: ha agredido a alguien, el delito es grave o va armado. Sigue sin haber armas de fuego
//   FUEGO      pistolas: ha disparado, ha tumbado a dos agentes o la busqueda es maxima
//
// La gravedad de cada delito esta en una sola tabla (kCrime, en wanted.cpp). Agredir a un agente con las manos no lleva a FUEGO: responden con
// bastones. Y se puede bajar: quien guarda el arma y se queda quieto deja de estar encanonado.
// En el capitulo 1 Mateo tiene dieciseis anos: hay delitos, busqueda, persecucion y detencion, pero el tope es CONTENER. Nadie le apunta con un arma.
// Es el de GTA VI The Single Edition mas ese tope. Logica pura, sin mundo ni dibujo: se prueba sola (sim/prueba_policia).
#include "game/crime/wanted.h"
namespace gp4 {
enum class Fuerza : uint8_t { Palabra, Manos, Contener, Fuego, Count };
class Amenaza {
 public:
  struct Hechos {                                // lo que la policia tiene delante en este paso
    int stars = 0;
    bool seen = false;                           // algun agente lo ve
    bool arma = false;                           // lleva en la mano un arma que dispara
    bool agrede = false;                         // acaba de pegar, disparar o embestir
    bool huye = false;                           // corre o conduce
  };
  void clear() { const Fuerza t = tope; *this = Amenaza{}, tope = t; }
  Fuerza tope = Fuerza::Fuego;                  // hasta donde puede llegar: lo pone la edad del protagonista
  void sabe(Crime c);                            // la policia se entera de un delito: lo ha visto o alguien ha llamado
  void update(float dt, const Hechos& h);
  Fuerza fuerza() const { return f_; }
  Delito peor() const { return peor_; }        // lo mas grave que se sabe de esta busqueda
  bool letal() const { return f_ == Fuerza::Fuego; }
  int caidos() const { return caidos_; }         // agentes derribados que aun pesan en la decision
  static const char* nombre(Fuerza f);
  struct Stats { int subidas = 0, bajadas = 0; float t[(int)Fuerza::Count] = {}; } stats;

 private:
  Fuerza manda(const Hechos& h) const;
  Fuerza f_ = Fuerza::Palabra;
  Delito peor_ = Delito::Leve;
  int caidos_ = 0;
  float disparos_ = 0, caidoT_ = 0;              // segundos que se sigue contando con que dispara; hasta olvidar a un agente derribado
  float agrede_ = 0, aviso_ = 0, resiste_ = 0, manso_ = 0;   // desde la ultima agresion; avisado; plantando cara con mucha busqueda; quieto y sin arma
  float fijo_ = 0;                               // lo que lleva en este nivel: no va y viene
};
}  // namespace gp4
