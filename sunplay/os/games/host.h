#pragma once
// SunPlay Game Manager: carga un juego, le da la tabla SpApi, lo para, lo reanuda y lo cierra.
//
// No hay procesos: el juego comparte memoria con el sistema. Se apunta todo lo que pide para
// devolverlo al salir. Una tarea que no quiere terminar no se puede matar sin riesgo (podria
// tener cogido un cerrojo de la unidad): en ese caso la unica salida limpia es reiniciar la consola,
// y se le dice al usuario.
#include <atomic>
#include <deque>
#include "os/games/library.h"
#include "os/games/spx.h"
#include "os/saves/saves.h"
#include "os/screen.h"
#include "os/system/audio.h"
#include "sunplay/api.h"
namespace sp {
class GameHost {
 public:
  enum class State : uint8_t { Idle, Loading, Running, Pausing, Paused, Saving, Quitting, Ended };
  struct Services {
    Hal* hal;
    Screen* screen;
    AudioManager* audio;
    Volumes* vols;
    Events* events;
    Saves* saves;
  };
  void begin(const Services& s) { sv_ = s; }
  // Hilo de la interfaz. La interfaz ya no debe usar la arena ni la pantalla.
  std::string launch(const Game& g, const Settings& cfg, const Profile& who);  // "" si ha arrancado
  bool shortOfMemory() const { return short_; }  // el ultimo launch() fallo por falta de memoria interna
  State state() const { return state_; }
  bool active() const { return state_ != State::Idle; }
  void pause();                  // pide que se pare; mira state() hasta que sea Paused
  void resume();
  bool save();                   // solo en pausa. El resultado, en saveResult() cuando vuelva a Paused
  int saveResult() const { return saveResult_; }
  void quit();
  bool finish();                 // cuando state() es Ended: devuelve los recursos. false: queda algo sin soltar
  bool stuck() const;            // no contesta desde hace rato: ofrecer reiniciar
  int exitCode() const { return exit_; }
  std::string loadError() const { return error_; }
  const Game& game() const { return game_; }
  bool savesMoved() const { return moved_; }   // al abrirlo, las partidas han pasado de la interna, llena, a la unidad del juego
  int saveSlot() const { return saveSlot_; }  // unidad donde guarda el juego en marcha
  uint32_t playedSeconds() const { return (uint32_t)(clock() / 1000000); }
  // Imagen del juego en pausa, para el fondo del menu
  const uint16_t* frozen(int& w, int& h) const { return w = vw_, h = vh_, frozen_; }
  // De los otros servicios, desde cualquier tarea
  void input(const SpInput& e);
  void releaseInput();           // suelta teclas y botones que el juego cree pulsados
  void driveLost(int slot);
  void driveBack(int slot);
  bool uses(int slot) const { return active() && (slot == game_.slot || slot == saveSlot_); }
  struct Usage {
    uint32_t big, fast, tasks, files, frames;
  };
  Usage usage() const;

 private:
  friend struct Api;
  struct Block;
  struct Task;
  void run();
  void gate(const uint16_t* image);
  uint64_t clock() const;
  void tell(int type, int arg);
  Services sv_{};
  Game game_;
  Settings cfg_;
  int profile_ = 1, saveSlot_ = -1;
  Str<24> profileName_;
  std::string saveDir_, error_;
  std::atomic<State> state_{State::Idle};
  std::atomic<int> saveResult_{0}, tasks_{0};
  std::atomic<uint32_t> frames_{0};
  int exit_ = 0;
  bool short_ = false, moved_ = false;
  void* go_ = nullptr;           // despierta a quien espera en gate()
  void* over_ = nullptr;
  const uint16_t* volatile frozen_ = nullptr;
  int vw_ = 320, vh_ = 180;
  uint64_t t0_ = 0, stopped_ = 0, stopAt_ = 0, asked_ = 0;
  mutable Mutex m_;              // colas y listas
  std::deque<SpInput> in_;
  std::deque<SpEvent> ev_;
  uint32_t down_[8] = {};        // teclas que el juego cree pulsadas
  uint32_t buttons_ = 0;
  Block* blocks_ = nullptr;
  uint32_t big_ = 0, fast_ = 0;
  std::vector<void*> sems_;
  struct Open { int dir, h; } files_[16];
  void *seg0_ = nullptr, *seg1_ = nullptr, *entry_ = nullptr;
};
}  // namespace sp
