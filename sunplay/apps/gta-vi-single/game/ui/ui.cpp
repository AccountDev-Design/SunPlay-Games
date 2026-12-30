#include "game/ui/ui.h"
#include <cmath>
#include <cstring>
#include "gp4/math.h"
namespace gp4 {
using namespace theme;
void Ui::begin(const Art& art, const Input& in, float dt) {
  a = &art, in_ = &in;
  t_ += dt;
  sound = None;
  moved_ = false;
  const float dx = in.mouseX * .27f, dy = in.mouseY * .27f;
  if (fabsf(dx) + fabsf(dy) > .1f) px_ = fminf(fmaxf(px_ + dx, 0), 399), py_ = fminf(fmaxf(py_ + dy, 0), 239), moved_ = showPtr_ = true;
  if (in.touchX >= 0) px_ = in.touchX / art.k(), py_ = in.touchY / art.k(), moved_ = true;
  if (in.pressed & (1u << A_UP | 1u << A_DOWN)) showPtr_ = false;
  ok_ = in.hit(A_OK) || in.hit(A_USE);
  fresh_ = false;
}
void Ui::screen(int id) {
  if (id == id_) return;
  id_ = id, sel_ = 0, top_ = 0, count_ = 0, last_ = ~0ull;
  firstOn_ = true;
  ok_ = false, fresh_ = true;  // la tecla que abrio esta pantalla no debe contestar en ella
}
bool Ui::back() const { return !fresh_ && (in_->hit(A_CANCEL) || in_->hit(A_PAUSE)); }
bool Ui::clicked(float x, float y, float w, float h) const { return !fresh_ && (in_->click || in_->touchX >= 0) && px_ >= x && px_ < x + w && py_ >= y && py_ < y + h; }
void Ui::list(float x, float y, float w, int rows, float pitch) {
  x_ = x, y_ = y, w_ = w, rows_ = rows, pitch_ = pitch;
  n_ = 0, enabled_ = 0;
  if (count_ > 0 && !fresh_) {
    int d = in_->hit(A_DOWN) ? 1 : in_->hit(A_UP) ? -1 : 0;
    if (in_->wheel != 0) d = in_->wheel < 0 ? 1 : -1;
    if (in_->on(A_DOWN) || in_->on(A_UP)) {  // repeticion al mantener
      hold_ += 1 / 30.f;
      if (hold_ > .4f) hold_ -= .1f, d = in_->on(A_DOWN) ? 1 : -1;
    } else
      hold_ = 0;
    if (firstOn_ && last_) {  // la primera fila activa
      while (sel_ < count_ - 1 && !(last_ >> sel_ & 1)) ++sel_;
      firstOn_ = false;
    }
    if (d && last_) {
      const int s0 = sel_;
      do sel_ = (sel_ + d + count_) % count_;
      while (!(last_ >> sel_ & 1) && sel_ != s0);
      if (sel_ != s0) sound = Move;
    }
  }
  if (sel_ < top_) top_ = sel_;
  if (sel_ >= top_ + rows_) top_ = sel_ - rows_ + 1;
  if (top_ > 0 && sel_ <= top_ && !(last_ & ((1ull << sel_) - 1))) top_ = 0;  // deja ver los rotulos de arriba
}
bool Ui::row(float& y, bool en, bool& on) {
  const int i = n_++;
  if (en) enabled_ |= 1ull << i;
  y = y_ + (float)(i - top_) * pitch_;
  if (i < top_ || i >= top_ + rows_) return false;
  const bool in = px_ >= x_ && px_ < x_ + w_ && py_ >= y && py_ < y + pitch_;
  if (en && in && moved_ && sel_ != i) sel_ = i, sound = Move;
  on = en && sel_ == i;
  if (on) a->round(x_, y + .5f, w_, pitch_ - 1, Coral, 14 + (int)(3 * sinF(t_ * 5))), a->fill(x_, y + 3, 1.6f, pitch_ - 6, Sand);
  return true;
}
bool Ui::item(const char* s, const char* v, bool en, int icon) {
  float y;
  bool on = false;
  if (!row(y, en, on)) return false;
  const float ty = y + (pitch_ - a->line()) / 2;
  if (icon >= 0) a->icon(x_ + 13, y + pitch_ / 2, (Icon)icon, !en ? Off : on ? White : Dim);
  const float lx = icon >= 0 ? 25 : 8, vw = v ? fminf(a->width(v), w_ * .55f) : 0;   // lo que ocupe el valor no lo pisa el nombre
  a->fit(x_ + lx, ty, w_ - lx - 7 - (v ? vw + 5 : 0), s, !en ? Off : on ? White : Dim);
  if (v) a->fit(x_ + w_ - 7 - vw, ty, vw + .5f, v, !en ? Off : on ? Sand : Dim);
  const bool hit = on && (ok_ || clicked(x_, y, w_, pitch_));
  if (hit) sound = Ok, ok_ = false;
  return hit;
}
int Ui::choice(const char* s, const char* v, bool en) {
  float y;
  bool on = false;
  if (!row(y, en, on)) return 0;
  const float ty = y + (pitch_ - a->line()) / 2, vx = x_ + w_ - 15 - a->width(v);
  a->fit(x_ + 8, ty, vx - 14 - x_ - 8, s, !en ? Off : on ? White : Dim);
  a->text(vx, ty, v, !en ? Off : on ? Sand : Dim);
  int d = 0;
  if (on) {
    a->text(vx - 10, ty, "«", Teal), a->text(x_ + w_ - 11, ty, "»", Teal);
    if (in_->hit(A_MLEFT) || clicked(vx - 16, y, 15, pitch_)) d = -1;
    else if (in_->hit(A_MRIGHT) || ok_ || clicked(x_, y, w_, pitch_)) d = 1, ok_ = false;
    if (d) sound = Move;
  }
  return d;
}
bool Ui::toggle(const char* s, uint8_t& v, bool en) { return choice(s, v ? "Sí" : "No", en) ? (v ^= 1, true) : false; }
bool Ui::pick(const char* s, uint8_t& v, const char* const* names, int n, bool en) {
  const int d = choice(s, names[v < n ? v : 0], en);
  if (d) v = (uint8_t)((v + d + n) % n);
  return d != 0;
}
bool Ui::level(const char* s, uint8_t& v, int lo, int hi) {
  float y;
  bool on = false;
  if (!row(y, true, on)) return false;
  const float ty = y + (pitch_ - a->line()) / 2, bx = x_ + w_ - 92;
  a->fit(x_ + 8, ty, w_ - 104, s, on ? White : Dim);
  bar(bx, y + pitch_ / 2 - 2, 70, 4, (float)(v - lo) / (float)(hi - lo), on ? Sand : Dim);
  char b[8];
  b[0] = (char)(v >= 10 ? '0' + v / 10 : ' '), b[1] = (char)('0' + v % 10), b[2] = 0;
  a->textR(x_ + w_ - 6, ty, b, on ? Sand : Dim);
  if (!on) return false;
  int n = v;
  if (in_->hit(A_MLEFT)) --n;
  if (in_->hit(A_MRIGHT)) ++n;
  if (clicked(bx - 3, y, 76, pitch_)) n = lo + (int)((px_ - bx) / 70 * (float)(hi - lo) + .5f);
  n = n < lo ? lo : n > hi ? hi : n;
  if (n == v) return false;
  v = (uint8_t)n, sound = Move;
  return true;
}
void Ui::label(const char* s, uint16_t c) {
  float y;
  bool on = false;
  if (row(y, false, on)) a->fit(x_ + 8, y + (pitch_ - a->line()) / 2, w_ - 12, s, c);
}
void Ui::endList() {
  count_ = n_, last_ = enabled_;
  if (sel_ >= count_) sel_ = count_ ? count_ - 1 : 0;
  if (count_ > rows_) {  // barra de desplazamiento
    const float H = (float)rows_ * pitch_, h = H * (float)rows_ / (float)count_;
    a->fill(x_ + w_ + 2, y_, 1.5f, H, Plum), a->fill(x_ + w_ + 2, y_ + (H - h) * (float)top_ / (float)(count_ - rows_), 1.5f, h, Sand);
  }
}
void Ui::panel(float x, float y, float w, float h, const char* title) const {
  a->round(x, y, w, h, Night, 25);
  if (title) a->text(x + 9, y + 5, title, Sand, F_HEAD), a->fill(x + 9, y + 22, w - 18, .8f, Plum);
}
void Ui::bar(float x, float y, float w, float h, float v, uint16_t c) const {
  v = clampf(v, 0, 1);
  a->fill(x, y, w, h, Plum);
  if (v > 0) a->fill(x, y, w * v, h, c);
}
void Ui::backdrop(int k) const {
  const Hud& h = a->hud();
  h.blend(0, 0, h.w, h.h, c565(33, 12, 55), k);
}
float Ui::key(float x, float y, const char* k, int al) const {
  const float w = fmaxf(12, a->width(k) + 7);
  a->round(x, y, w, 12, White, al * 26 / 32), a->textC(x + w / 2, y + (12 - a->line()) / 2 - .2f, k, Night, F_TEXT, al);
  return w;
}
void Ui::end() {
  if (sound == None && back()) sound = Back;
  if (!pointer || !showPtr_) return;
  const Hud& h = a->hud();
  const int X = a->u(px_), Y = a->u(py_), n = a->u(9);
  for (int j = 0; j < n; ++j) {  // flecha
    const int w = j < n * 7 / 10 ? j : (n - j) * 2;
    h.fill(X - 1, Y + j, w + 3, 1, Night), h.fill(X, Y + j, w + 1, 1, White);
  }
}
}  // namespace gp4
