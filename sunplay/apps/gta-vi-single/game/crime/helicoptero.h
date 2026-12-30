#pragma once
// Helicoptero de la policia: vuela, mira, alumbra y deja agentes con cuerdas.
//
//   LLEGA     sale de fuera de la vista, por encima de los edificios
//   SIGUE     lo ve: da vueltas a su alrededor, a la altura que dejan los tejados
//   BUSCA     lo ha perdido: barre la zona con el faro, en circulos cada vez mas anchos, desde donde CREE que esta
//   COLOCA    ha encontrado un claro cerca: se queda quieto encima
//   PREPARA   abre las puertas, los agentes se asoman y caen las cuerdas
//   CUERDAS   bajan de dos en dos, cada uno a su manera
//   RECOGE    sube las cuerdas y cierra
//   VUELVE    se va por donde ha venido: se le acaba el turno o ya no hace falta
//
// No sabe donde esta el jugador: solo lo que ve con sus ojos (con edificios, tableros, tuneles y arboles por medio) y lo que le dicen por la
// red de la policia, como un agente mas. Los que bajan son agentes de verdad desde que se asoman: al tocar el suelo pasan a game/crime/police.
// Sin memoria dinamica: todo cabe en la clase.
#include "game/crime/fx.h"
namespace gp4 {
class Session;
class CrimeSystem;
class WorldView;
class People;
class Helicoptero {
 public:
  enum class St : uint8_t { Fuera, Llega, Sigue, Busca, Coloca, Prepara, Cuerdas, Recoge, Vuelve, Count };
  static constexpr int kPlazas = 4;               // agentes que lleva; bajan de dos en dos, uno por cada lado
  static constexpr float kAlcance = 135;          // hasta donde distingue a alguien a pie, de dia y despejado
  void begin(Session* s, CrimeSystem* c, int n) { s_ = s, c_ = c, n_ = n; }
  bool sale();                                    // despega fuera de la vista. false: ahora no hay por donde
  void vuelve();                                  // se acabo: termina lo que este haciendo y se va
  void update(float dt);
  void draw(WorldView& w, Gfx& g, People& q) const;
  void alumbra(WorldView& w, Gfx& g, bool repetido) const;   // antes que la gente: su luz cuenta para ellos. repetido: otro ya alumbra ahi
  bool on() const { return st != St::Fuera; }
  bool ve() const { return contacto_ > 0; }       // lo tiene a la vista
  bool faro() const { return luz_ > .05f; }
  static const char* nombre(St s);

  St st = St::Fuera;
  V3 p, v;                                        // centro de la cabina
  float yaw = 0, pitch = 0, roll = 0, giro = 0;   // giro: angulo del rotor
  float puerta = 0;                               // 0 cerrada .. 1 abierta
  V3 haz;                                         // punto del suelo al que apunta el faro
  int plazas = kPlazas;                           // agentes que aun lleva
  float percibido = 0;                            // segundos que el jugador lo recuerda desde que lo vio u oyo
  float turno = 0;                                // lo que lleva en la zona
  struct Cuerda { float larga = 0, tira = 0; int16_t ped = -1; float y = 0, vy = 0, t = 0; uint8_t modo = 0, placa = 0; } cuerda[2];   // larga: metros sueltos; y: lo que ha bajado quien cuelga
  struct Stats { int contactos = 0, perdidas = 0, recuperados = 0, bajados = 0, anulados = 0, miradas = 0; float visto = 0, ciego = 0, minSuelo = 1e9f, maxV = 0; } stats;

 private:
  void pasa(St s) { st = s, t_ = 0; }
  void mira(float dt);                            // vista: un rayo cada poco
  void vuela(float dt, V3 a, float vmax, float mira);   // hacia `a`, inclinandose segun acelera, sin tocar tejados
  void apunta(float dt);                          // el faro
  void cuerdas(float dt);
  void otea();                                    // el tejado mas alto por donde pasa, y a que velocidad da tiempo a subir por encima
  bool claro(V3 cerca, V3* sitio);                // donde pueden bajar: sin nada encima ni debajo
  void habla(float dt);
  float techo(V3 q, float r) const;               // lo mas alto que hay ahi: suelo, tablero o tejado
  V3 donde() const;                               // donde cree que esta
  M4 marco() const;
  bool hayQueBajar() const;
  Session* s_ = nullptr;
  CrimeSystem* c_ = nullptr;
  int n_ = 0;
  float t_ = 0, contacto_ = 0, miraT_ = 0, dudaT_ = 0, luz_ = 0, vozT_ = 4, radioT_ = 8, claroT_ = 6, techoT_ = 0, techo_ = 0, frena_ = 99, lado_ = 1, fase_ = 0, esperaT_ = 0, polvoT_ = 0;
  bool visto_ = false, aviso_ = false;            // lo ha llegado a ver; ya ha anunciado que baja gente
  V3 sitio_, base_, vHaz_, a_;
  Rng rng_{211};
};
}  // namespace gp4
