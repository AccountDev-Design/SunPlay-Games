#pragma once
// Manejo del juego por el cable, para las pruebas desde el PC (tools/placa.py): teclas, capturas,
// medidas y conduccion automatica. En la placa solo existe si hay un PC en el conector lento.
//
//   PC -> placa    ID ORDEN argumentos\n
//   placa -> PC    \n@ID| linea de datos\n ...   \n@ID# N base64\n ...   \n@ID ok texto\n   o   \n@ID error texto\n
//
// Una orden cada vez: hasta que no llega su "ok" o su "error" no se manda la siguiente.
#include "game/game.h"
#include "game/opt/autopilot.h"
namespace gp4 {
class Remote {
 public:
  using Write = void (*)(const char* s, int n);  // debe escribir el trozo entero, sin mezclarlo con otros
  bool begin(Game* g, Controls* c, Write w);
  // Tarea del cable
  void feed(const char* s, int n);
  bool send();                   // manda lo que haya pendiente; true si hizo algo
  // Hilo del juego
  void before(float dt);         // antes de leer los mandos
  void after();                  // con la imagen terminada

 private:
  enum St : int { Idle, Ready, Running, Reply };
  void run(float dt);
  void reply(bool ok, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
  void line(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
  void press(const uint8_t* k, int n);
  void drive(float dt);
  void stat();
  Game* g_ = nullptr;
  Controls* c_ = nullptr;
  Write w_ = nullptr;
  std::atomic<int> st_{Idle};
  char in_[96] = "", cmd_[96] = "";
  int nin_ = 0, id_ = 0;
  char* out_ = nullptr;          // respuesta: lineas ya terminadas
  int nout_ = 0;
  uint16_t* img_ = nullptr;
  char* big_ = nullptr;          // textos largos
  bool wantImg_ = false, haveImg_ = false;
  enum Wait : uint8_t { None, Key, Touch, Image, Speed, Save, Place } wait_ = None;
  float t_ = 0;                  // lo que queda de la espera
  bool restart_ = false;         // reiniciar en cuanto haya salido la respuesta
  // Conduccion automatica
  Autopilot ap_;
  Input keys_;
  float auto_ = 0, step_ = 0, ran_ = 0, minFps_ = 0, spin_ = 0;
  int trips_ = 0, calls_ = 0, turn_ = 0, hunt_ = 0;
  uint32_t frames0_ = 0, lost0_ = 0, worst_ = 0;
  uint64_t late0_[(int)Phase::Count] = {};
  Rng rng_{77};
};
}  // namespace gp4
