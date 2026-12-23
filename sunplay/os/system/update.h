#pragma once
// SunPlay Update Center y SunPlay Recovery System.
#include "os/games/installer.h"
namespace sp {
class Updater {
 public:
  Updater(Hal& h, Volumes& v) : hal_(h), vols_(v) {}
  // Escribe el firmware del paquete en la copia inactiva y lo elige para el proximo arranque. Si se
  // corta en cualquier momento, sigue arrancando la version actual.
  std::string install(int slot, const std::string& path, JobState& s, bool allowOlder);
  // Firmware del ESP32-C6, por el propio enlace SDIO. En la tarea de red. El C6 lo escribe en su copia
  // inactiva y la comprueba antes de usarla; si algo falla, sigue con la que tenia.
  std::string installModule(int slot, const std::string& path, JobState& s, Radio& radio);

 private:
  Hal& hal_;
  Volumes& vols_;
};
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
