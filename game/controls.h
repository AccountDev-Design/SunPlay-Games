#pragma once
// Teclado y raton (codigos USB HID) -> acciones del juego, con teclas configurables.
#include <atomic>
#include "game/platform.h"
namespace gp4 {
constexpr uint32_t kCfgMagic = 0x43345047, kCfgVersion = 4;
struct Settings {  // se guarda en la memoria interna de la placa, no en la USB
  uint32_t magic = kCfgMagic, version = kCfgVersion;
  uint8_t key[A_COUNT] = {};   // codigo HID; 0xE0..0xE7 = Ctrl, Mayus, Alt...; 0xF0..0xF2 = botones del raton
  uint8_t sens = 5;            // 1..10
  uint8_t invertY = 0, autoCenter = 1;
  uint8_t music = 7, sfx = 8;  // 0..10
  uint8_t quality = 2;         // 0 rapida, 1 equilibrada, 2 automatica, 3 alta
  uint8_t traffic = 2, people = 2;  // 0 poco, 1 medio, 2 completo
  uint8_t showFps = 0, minimap = 1;
  uint8_t autosave = 2;        // 0 no, 1 cada 2 min, 2 cada 5, 3 cada 10
  uint8_t bright = 8;          // 2..10
  uint8_t usbMode = 0;         // 0 disco y mandos cada uno en su conector, 1 todo por un concentrador
  uint8_t introSeen = 0;       // se vio entera o se salto
  uint8_t bigSpeaker = 0;      // 0 altavoz pequeno (sin graves que lo saturen), 1 altavoz grande o cascos
  uint32_t introFor = 0;       // version del contenido con la que se vio
  uint32_t crc = 0;
  void defaults();
  bool valid() const;
  bool upgrade();              // convierte los de la version anterior; false si no lo son
  void seal();
};
const char* keyName(uint8_t hid);
const char* actionName(Action a);  // nullptr si no se puede reasignar

// El objeto debe estar en memoria interna (operaciones atomicas desde dos tareas).
class Controls {
 public:
  // Informes tal como llegan del USB. Se pueden llamar desde otra tarea que no sea la del
  // juego: solo escriben acumuladores que `take` recoge una vez por frame.
  void keyboardReport(uint8_t modifiers, const uint8_t keys[6]);
  void mouseReport(uint8_t buttons, int dx, int dy, int wheel);
  void touch(float x, float y, bool down);  // en pixeles de 320x180
  void plugged(bool keyboard, bool mouse) { kb_ = keyboard, ms_ = mouse; }
  Input take(const Settings& s);
  bool any() const { return anyKey_; }

 private:
  bool down(uint8_t code) const;
  std::atomic<uint8_t> mod_{0}, keys_[6] = {}, btn_{0}, raw_{0};
  std::atomic<int> dx_{0}, dy_{0}, wh_{0};
  std::atomic<float> tx_{-1}, ty_{-1};
  std::atomic<bool> tdown_{false}, tnew_{false}, kb_{false}, ms_{false};
  std::atomic<uint32_t> pressMask_[8] = {};  // teclas pulsadas desde el ultimo take(): no se pierde un toque rapido
  uint32_t now_[8] = {}, prev_ = 0;
  uint8_t prevBtn_ = 0;
  bool anyKey_ = false;
};
}  // namespace gp4
