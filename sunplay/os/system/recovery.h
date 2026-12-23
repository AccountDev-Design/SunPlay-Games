#pragma once
// SunPlay Recovery System.
#include "os/hal.h"
namespace sp {
// Cuenta arranques que no llegan a buen puerto. Al tercero seguido, modo de recuperacion.
class Recovery {
 public:
  enum class Mode : uint8_t { Normal, Safe };
  struct Report {
    Mode mode = Mode::Normal;
    std::string note;            // que paso la ultima vez, para ensenarlo; vacio si nada
    bool gameCrashed = false;
    Str<41> game;
  };
  Report boot(Hal& h);           // lo primero al arrancar
  void stable(Hal& h);           // el sistema lleva un rato bien
  static void gameStarted(Hal& h, const char* id);  // si la consola cae, la culpa es del juego
  static void gameEnded(Hal& h);
  static void forceSafe(Hal& h); // pedido desde Ajustes
  void clear(Hal& h);
  static constexpr int kLimit = 3;

 private:
  bool done_ = false;
};
}  // namespace sp
