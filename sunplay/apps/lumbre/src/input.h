#pragma once
// Mandos. Cada evento USB se aplica en cuanto se lee: sin colas propias, sin filtros y sin aceleracion.
//   - teclas: estado de las 256 y contador de pulsaciones, asi un toque mas corto que una imagen cuenta igual;
//   - raton: movimiento relativo tal cual. La camara vuelve a leerlo justo antes de dibujar (late());
//   - teclado y raton no comparten nada: ninguno puede bloquear al otro.
#include "lb.h"
namespace lb {
enum class Action : uint8_t { Forward, Back, Left, Right, Run, Dodge, Use, Torch, Focus, Flare, Goals, Journal, Quiet, Shoulder, Pause, Meter, Count };
constexpr int kActions = (int)Action::Count;
extern const char* const kActionName[kActions];
enum : uint8_t { KEY_MOUSE = 0xF0 };              // 0xF0..0xF4: botones del raton, en el mismo espacio que las teclas
enum : uint8_t { K_A = 4, K_ENTER = 0x28, K_ESC = 0x29, K_BACK = 0x2A, K_TAB = 0x2B, K_SPACE = 0x2C, K_RIGHT = 0x4F, K_LEFT = 0x50, K_DOWN = 0x51, K_UP = 0x52, K_F3 = 0x3C, K_CTRL = 0xE0, K_SHIFT = 0xE1 };
const char* keyName(uint8_t k);
struct Binds {
  uint8_t key[kActions][2];
  uint8_t sensitivity, aimSensitivity;            // 1..40; la segunda, con el haz concentrado
  uint8_t invertX, invertY;
  uint8_t toggleAim, toggleCrouch, toggleSprint, pad;  // concentrar, sigilo y correr: alternar en vez de mantener
  void defaults();
  bool valid() const;
};
// Resumen de una imagen
struct Pad {
  uint32_t held = 0, pressed = 0, released = 0;   // un bit por Action
  int wheel = 0;
  bool is(Action a) const { return held >> (int)a & 1; }
  bool hit(Action a) const { return pressed >> (int)a & 1; }
  bool up(Action a) const { return released >> (int)a & 1; }
};
struct Menu { bool up, down, left, right, ok, back, moved, click, tab; int x, y, wheel; uint8_t raw; };
class Input {
 public:
  Binds binds;
  // Llegada de eventos, desde el hilo del juego. `t`: microsegundos al leerlos
  void key(uint8_t code, bool down, uint64_t t);
  void button(int b, bool down, uint64_t t) { if (b >= 0 && b < 5) key((uint8_t)(KEY_MOUSE + b), down, t); }
  void move(int dx, int dy, uint64_t t);
  void wheel(int d) { wheel_ += d; }
  void touch(int x, int y, bool down);
  void devices(bool kb, bool mouse);              // al desconectar uno se sueltan solo sus teclas
  void releaseAll();
  Pad pad();                                      // una vez por imagen
  Menu menu();
  void look(float& yaw, float& pitch, bool aiming);  // giro pendiente, en radianes; vacia lo acumulado
  uint8_t anyKey() { const uint8_t k = last_; return last_ = 0, k; }  // para reasignar
  bool down(uint8_t k) const { return down_[k >> 5] >> (k & 31) & 1; }
  bool hasKeyboard = true, hasMouse = true;
  // Medida de la latencia: desde que se lee el evento mas antiguo pendiente hasta que su imagen sale a pantalla
  void shown(uint64_t now);
  struct Latency { float last = 0, mean = 0, worst = 0; uint32_t samples = 0, events = 0, moves = 0; } latency;

 private:
  uint32_t down_[8] = {}, hits_[8] = {}, ups_[8] = {};
  int dx_ = 0, dy_ = 0, wheel_ = 0;
  float mx_ = 160, my_ = 90;
  bool moved_ = false, tdown_ = false, click_ = false;
  uint8_t last_ = 0;
  uint32_t menuHits_[8] = {};
  float repeat_[4] = {};
  uint64_t oldest_ = 0, inFlight_ = 0;
  bool aim_ = false, crouch_ = false, sprint_ = false;
};
}  // namespace lb
