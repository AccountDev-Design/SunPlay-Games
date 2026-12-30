#pragma once
// La red interna de la policia: lo que se dicen los agentes, las patrullas y la central, y lo que sabe cada uno.
//
//   Lo que un agente ve, lo sabe el al momento. Los demas se enteran cuando lo cuenta por la emisora: el mensaje tarda, y para entonces quien
//   huye ya no esta ahi. Quien no lo ve corre hacia donde CREE que esta: el ultimo sitio que le han dicho, mas lo que haya podido avanzar.
//   Si lo pierden, se reparten la zona por sectores y se dicen cuales han mirado, para no registrar todos el mismo.
//
// Nada de esto se ensena. La pantalla no lee esta clase: ni subtitulos, ni avisos, ni el minimapa. Si un agente que habla por la emisora esta al
// lado, se le oye la voz (game/npc/dialogo), y eso es todo lo que el jugador puede sacar en claro. Sin memoria dinamica: tablas de tamano fijo.
#include "gp4/math.h"
namespace gp4 {
struct Parte {                                   // un mensaje
  enum Que : uint8_t { Nada, Aviso, Visto, Perdido, Apoyo, Sospecha, Registrado, Detenido, Count } que = Nada;
  int16_t de = -1;                               // quien lo da: agente a pie (su hueco en Crowd), patrulla (kPatrulla + numero), helicoptero (kAire + numero) o -1, la central
  V3 at, v;                                      // donde y hacia donde
  float t = 0;                                   // lo que falta para que llegue
  bool coche = false;                            // va en un vehiculo
  uint8_t sector = 0;
};
class RedPolicial {
 public:
  static constexpr int kPies = 48, kPatrulla = kPies, kAire = kPies + 6, kTodos = kPies + 8, kCola = 12, kSectores = 8;
  struct Sabe { V3 at, v; float edad = 1e6f, propio = 1e6f; bool coche = false; };   // edad: desde la ultima noticia; propio: desde que lo vio con sus ojos
  void clear() { *this = RedPolicial{}; }
  void update(float dt);                         // envejece lo que se sabe y reparte lo que llega
  void ve(int quien, V3 at, V3 v, bool coche);   // con sus ojos: lo sabe ya, y cada poco lo cuenta
  void emite(Parte::Que q, int de, V3 at, V3 v = {}, bool coche = false, int sector = 0);
  void entra(int quien, V3 at);                  // un agente nuevo: la central lo pone al corriente
  bool loVe(int quien) const { return quien >= 0 && quien < kTodos && sabe_[quien].propio < .9f; }
  V3 cree(int quien, V3 si) const;               // donde cree ese que esta el jugador ahora; `si`: lo que diga la central si a el no le ha llegado nada
  int reparte(int quien, V3 centro, V3 desde);   // sector que le toca registrar: el que lleva mas tiempo sin mirarse, y mejor si le pilla cerca
  void registrado(int quien, int sector, V3 at) { emite(Parte::Registrado, quien, at, {}, false, sector); }
  // Lo ultimo que se ha dicho y aun no ha sonado: para que lo que se oye en la calle sea lo que de verdad se estan diciendo
  bool porDecir(Parte& p) { if (voz_.que == Parte::Nada) return false; p = voz_, voz_ = Parte{}; return true; }
  struct Stats { int partes = 0, recibidos = 0, porTipo[Parte::Count] = {}; } stats;

 private:
  void recibe(const Parte& p);
  Sabe sabe_[kTodos];
  Parte cola_[kCola], voz_;
  float callaT_ = 0;                             // para no repetir "lo veo" en cada paso
  float mirado_[kSectores] = {};                 // segundos desde que se miro cada sector
  int8_t suyo_[kTodos];
  uint32_t n_ = 7;
 public:
  RedPolicial() { for (int8_t& k : suyo_) k = -1; for (float& m : mirado_) m = 99; }
};
}  // namespace gp4
