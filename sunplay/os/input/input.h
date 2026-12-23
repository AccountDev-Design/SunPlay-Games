#pragma once
// SunPlay Input Manager: junta todos los teclados, ratones y la pantalla tactil, y decide a quien
// van: a la interfaz o al juego en marcha. Los controladores llaman desde su tarea.
#include <atomic>
#include <deque>
#include "os/base/events.h"
#include "os/games/host.h"
#include "os/input/hid.h"
namespace sp {
struct KeyPress {
  uint8_t code;     // USB HID
  bool down;
  bool shift, ctrl, alt, altGr;
};
// Letra que escribe una tecla (UTF-8), o "" si ninguna. Distribucion espanola o estadounidense.
const char* keyText(const KeyPress& k, bool spanish);
class InputManager {
 public:
  static constexpr int kDevices = 12;   // interfaces HID a la vez
  void begin(Events* e, GameHost* g) { ev_ = e, game_ = g; }
  // Controladores
  int attach(const uint8_t* desc, size_t n, int boot, const char* name);  // boot: 0 no, 1 teclado, 2 raton. -1: no sirve
  bool needsBoot(int dev) const { return dev >= 0 && d_[dev].boot; }      // hay que pedir el protocolo de arranque
  void report(int dev, const uint8_t* p, size_t n);
  void detach(int dev);                 // suelta lo que tuviera pulsado
  void touch(int x, int y, bool down);  // en 800 x 480
  // Interfaz
  bool key(KeyPress& k);
  struct Pointer {
    int x, y;
    bool left, right, moved, touch;
    int wheel;
  };
  Pointer pointer();
  void speed(int s) { speed_ = s; }     // 1..10
  int keyboards() const { return kb_; }
  int mice() const { return ms_; }
  uint32_t reports() const { return n_; }
  uint8_t lastKey() const { return last_; }

 private:
  struct Device {
    bool on = false, boot = false;
    HidDecoder dec;
    uint32_t key[8] = {}, buttons = 0;
    uint16_t media = 0;
    Str<40> name;
  };
  void setKeys(Device& d, const uint32_t (&k)[8]);
  void setButtons(Device& d, uint32_t b);
  void changed(uint8_t code, bool down);
  bool held(uint8_t code) const;
  bool toGame() const { return game_ && game_->state() == GameHost::State::Running; }
  mutable Mutex m_;
  Events* ev_ = nullptr;
  GameHost* game_ = nullptr;
  Device* const d_ = new Device[kDevices];  // 10 KB: fuera del objeto, que va en memoria interna
  std::deque<KeyPress> q_;
  float x_ = 400, y_ = 240;
  int wheel_ = 0, speed_ = 5;
  bool moved_ = false, touch_ = false, tdown_ = false;
  uint32_t click_ = 0;                  // botones pulsados desde la ultima lectura: no se pierde un clic rapido
  uint32_t buttons_ = 0;
  bool escEaten_ = false;
  std::atomic<int> kb_{0}, ms_{0};
  std::atomic<uint32_t> n_{0};
  std::atomic<uint8_t> last_{0};
};
}  // namespace sp
