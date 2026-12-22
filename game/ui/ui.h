#pragma once
// Menus "inmediatos": cada pantalla se describe con una funcion que dibuja y responde a la vez.
// Se manejan con flechas e Intro, con el raton o con el dedo.
#include "game/platform.h"
#include "gp4/hud.h"
namespace gp4 {
constexpr uint16_t c565(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
namespace theme {
constexpr uint16_t Night = c565(24, 16, 44), Plum = c565(66, 32, 92), Coral = c565(255, 112, 92), Sand = c565(255, 214, 150), Teal = c565(70, 214, 200),
                   White = 0xFFFF, Dim = c565(176, 168, 196), Off = c565(112, 104, 132), Red = c565(240, 72, 72), Green = c565(110, 224, 120), Gold = c565(255, 206, 64);
}
class Ui {
 public:
  enum Sound : uint8_t { None, Move, Ok, Back };
  void begin(const Hud& h, const Input& in, float dt);   // cada frame, antes de la pantalla
  void screen(int id);                                    // al cambiar de id, la seleccion vuelve arriba
  void end();                                             // puntero y sonido
  // Lista vertical en una columna.
  void list(int x, int y, int w, int rows);
  bool item(const char* label, const char* value = nullptr, bool enabled = true);  // elegido
  int choice(const char* label, const char* value, bool enabled = true);            // -1, 0, +1
  bool level(const char* label, uint8_t& v, int lo, int hi);                        // barra
  void label(const char* text, uint16_t color = theme::Dim);                        // fila sin accion
  void endList();
  int selected() const { return sel_; }
  void select(int i) { sel_ = i; }
  bool back() const;                                      // Esc o Retroceso
  bool ok() const { return ok_; }
  bool any() const { return !fresh_ && (ok_ || in_->rawKey || in_->touchX >= 0); }
  // Piezas de dibujo
  void panel(int x, int y, int w, int h, const char* title = nullptr) const;
  void bar(int x, int y, int w, int h, float v, uint16_t c) const;
  int wrap(int x, int y, int w, const char* s, uint16_t c, bool centered = false) const;  // devuelve la y siguiente
  void backdrop(int strength) const;                      // degradado del juego sobre la imagen
  void key(int x, int y, const char* k) const;            // tecla dibujada
  bool hover(int x, int y, int w, int h) const { return showPtr_ && px_ >= x && px_ < x + w && py_ >= y && py_ < y + h; }
  bool clicked(int x, int y, int w, int h) const;
  float px() const { return px_; }
  float py() const { return py_; }
  const Hud* h = nullptr;
  Sound sound = None;
  bool pointer = true;                                    // dibuja el puntero

 private:
  bool row(int& y, bool enabled, bool& on);
  const Input* in_ = nullptr;
  int id_ = -1, sel_ = 0, n_ = 0, count_ = 0, top_ = 0, rows_ = 10;
  int x_ = 0, y_ = 0, w_ = 0;
  bool ok_ = false, fresh_ = false, moved_ = false, showPtr_ = false, firstOn_ = false;
  float px_ = 160, py_ = 90, t_ = 0, hold_ = 0;
  uint64_t enabled_ = 0, last_ = ~0ull;
};
}  // namespace gp4
