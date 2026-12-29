#pragma once
// Teclado y raton (codigos USB HID) -> acciones del juego, con teclas configurables.
#include <atomic>
#include "game/platform.h"
namespace gp4 {
constexpr uint32_t kCfgMagic = 0x31304956, kCfgVersion = 1;  // "VI01"
struct Settings {  // se guarda por perfil en los ajustes del juego (config_save del sistema)
  uint32_t magic = kCfgMagic, version = kCfgVersion;
  // Controles
  uint8_t key[A_COUNT] = {};    // codigo HID; 0xE0..0xE7 = Ctrl, Mayus, Alt...; 0xF0..0xF2 = botones del raton
  uint8_t scheme = 0;           // 0 clasico, 1 flechas, 2 zurdo, 3 a medida
  uint8_t hudMod = 0xE0, hudKey = 0x0A;  // Ctrl + G oculta o muestra los iconos de accion
  uint8_t sens = 5;             // 1..10
  uint8_t invertY = 0, invertWheel = 0, swapButtons = 0;
  // Camara
  uint8_t autoCenter = 1, camDist = 1, fov = 2, shake = 5, slowmo = 1, crashCam = 1;
  // Jugabilidad
  uint8_t traffic = 7, people = 7;  // 0..10
  uint8_t farSim = 1;           // 0 basica, 1 normal, 2 completa
  uint8_t autosave = 2;         // 0 no, 1 cada 2 min, 2 cada 5, 3 cada 10
  uint8_t reminder = 0;         // recordar el objetivo unos segundos al cambiar
  uint8_t timeSpeed = 1;        // 0 dia de 48 min, 1 de 24, 2 de 12
  // Interfaz
  uint8_t hud = 1, minimap = 1, mapSize = 1, mapNorth = 0, hudAlpha = 6, subtitles = 1, subSize = 0, subBack = 1, markers = 1, showFps = 0;
  // Sonido, 0..10
  uint8_t vMaster = 8, vMusic = 6, vSfx = 8, vVoice = 9, vAmbient = 7, vUi = 6, vCar = 7, vWeather = 7;
  uint8_t bigSpeaker = 0;       // 0 altavoz pequeno (sin graves que lo saturen), 1 altavoz grande o cascos
  // Graficos
  uint8_t preset = 1;           // 0 bajo, 1 medio, 2 alto, 3 personalizado
  uint8_t res = 1, tex = 2, reach = 1, lod = 1, shadows = 2, lights = 2, reflect = 1, particles = 1, fog = 1, water = 1, aa = 0;
  // Rendimiento
  uint8_t dynamic = 1, resWas = 0, pace = 0;  // resWas: la resolucion anterior, para volver a ella (0: ninguna; 1, de una version vieja). pace: 0 = 30 imagenes por segundo, 1 = 20
  // Fisica
  uint8_t physics = 1, collide = 1, damage = 1;
  uint8_t bright = 8;           // 2..10
  uint8_t introSeen = 0;
  uint32_t crc = 0;
  void defaults();
  void defaultKeys(int scheme);
  void applyPreset(int p);      // graficos: bajo, medio o alto
  enum Group : uint8_t { G_CONTROL, G_PLAY, G_HUD, G_CAMERA, G_AUDIO, G_GRAPHICS, G_PHYSICS };
  void reset(Group g);          // valores de fabrica de un apartado
  bool valid() const;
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
  void touch(float x, float y, bool down);  // en puntos de la imagen
  void plugged(bool keyboard, bool mouse) { kb_ = keyboard, ms_ = mouse; }
  Input take(const Settings& s);
  bool any() const { return anyKey_; }

 private:
  bool down(uint8_t code) const;
  bool combo_ = false;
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
