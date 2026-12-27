#pragma once
// Menus "inmediatos": cada pantalla se describe con una funcion que dibuja y responde a la vez. Se manejan con flechas e Intro,
// con el raton o con el dedo. Todo en unidades de 400 x 240 (ui/art.h).
#include "game/platform.h"
#include "game/ui/art.h"
namespace gp4 {
constexpr uint16_t c565(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
namespace theme {
constexpr uint16_t Night = c565(16, 12, 30), Plum = c565(58, 28, 86), Coral = c565(255, 96, 112), Sand = c565(255, 214, 150), Teal = c565(74, 214, 204), White = 0xFFFF, Dim = c565(186, 180, 204),
                   Off = c565(112, 106, 132), Red = c565(240, 72, 72), Green = c565(118, 224, 130), Gold = c565(255, 206, 64);
}
class Ui {
 public:
  enum Sound : uint8_t { None, Move, Ok, Back };
  void begin(const Art& a, const Input& in, float dt);   // cada frame, antes de la pantalla
  void screen(int id);                                    // al cambiar de id, la seleccion vuelve arriba
  void end();                                             // puntero y sonido
  // Lista vertical en una columna.
  void list(float x, float y, float w, int rows, float pitch = 15);
  bool item(const char* label, const char* value = nullptr, bool enabled = true, int icon = -1);  // elegido
  int choice(const char* label, const char* value, bool enabled = true);            // -1, 0, +1
  bool toggle(const char* label, uint8_t& v, bool enabled = true);                  // si / no
  bool pick(const char* label, uint8_t& v, const char* const* names, int n, bool enabled = true);  // una de varias
  bool level(const char* label, uint8_t& v, int lo, int hi);                        // barra
  void label(const char* text, uint16_t color = theme::Dim);                        // fila sin accion
  void endList();
  int selected() const { return sel_; }
  void select(int i) { sel_ = i, firstOn_ = false; }
  bool back() const;                                      // Esc o Retroceso
  bool ok() const { return ok_; }
  void eat() { ok_ = false; }
  bool any() const { return !fresh_ && (ok_ || in_->rawKey || in_->click || in_->touchX >= 0); }
  // Piezas de dibujo
  void panel(float x, float y, float w, float h, const char* title = nullptr) const;
  void bar(float x, float y, float w, float h, float v, uint16_t c) const;
  void backdrop(int strength) const;                      // degradado del juego sobre la imagen
  float key(float x, float y, const char* k, int a = 32) const;  // tecla dibujada; devuelve su anchura
  bool hover(float x, float y, float w, float h) const { return showPtr_ && px_ >= x && px_ < x + w && py_ >= y && py_ < y + h; }
  bool clicked(float x, float y, float w, float h) const;
  bool dragging() const { return in_->on(A_ATTACK); }
  float px() const { return px_; }
  float py() const { return py_; }
  float listTop() const { return y_; }
  const Art* a = nullptr;
  Sound sound = None;
  bool pointer = true;                                    // dibuja el puntero

 private:
  bool row(float& y, bool enabled, bool& on);
  const Input* in_ = nullptr;
  int id_ = -1, sel_ = 0, n_ = 0, count_ = 0, top_ = 0, rows_ = 10;
  float x_ = 0, y_ = 0, w_ = 0, pitch_ = 15;
  bool ok_ = false, fresh_ = false, moved_ = false, showPtr_ = false, firstOn_ = false;
  float px_ = 200, py_ = 120, t_ = 0, hold_ = 0;
  uint64_t enabled_ = 0, last_ = ~0ull;
};
}  // namespace gp4
