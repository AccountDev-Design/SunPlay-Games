#include "gp4/math.h"
#include "game/ui/ui.h"
#include <cmath>
#include <cstring>
namespace gp4 {
using namespace theme;
void Ui::begin(const Hud& hud, const Input& in, float dt) {
  h = &hud, in_ = &in;
  t_ += dt;
  sound = None;
  moved_ = false;
  const float dx = in.mouseX * .22f, dy = in.mouseY * .22f;
  if (fabsf(dx) + fabsf(dy) > .1f) {
    px_ = fminf(fmaxf(px_ + dx, 0), hud.w - 1.f), py_ = fminf(fmaxf(py_ + dy, 0), hud.h - 1.f);
    moved_ = showPtr_ = true;
  }
  if (in.touchX >= 0) px_ = in.touchX, py_ = in.touchY, moved_ = true;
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
bool Ui::clicked(int x, int y, int w, int hh) const {
  return !fresh_ && (in_->click || in_->touchX >= 0) && px_ >= x && px_ < x + w && py_ >= y && py_ < y + hh;
}
void Ui::list(int x, int y, int w, int rows) {
  x_ = x, y_ = y, w_ = w, rows_ = rows;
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
bool Ui::row(int& y, bool en, bool& on) {
  const int i = n_++;
  if (en) enabled_ |= 1ull << i;
  y = y_ + (i - top_) * 11;
  if (i < top_ || i >= top_ + rows_) return false;
  const bool in = px_ >= x_ && px_ < x_ + w_ && py_ >= y - 1 && py_ < y + 10;
  if (en && in && moved_ && sel_ != i) sel_ = i, sound = Move;
  on = en && sel_ == i;
  if (on) {
    h->blend(x_, y - 1, w_, 11, Coral, 12 + (int)(3 * sinF(t_ * 5)));
    h->fill(x_, y - 1, 2, 11, Sand);
  }
  return true;
}
bool Ui::item(const char* s, const char* v, bool en) {
  int y;
  bool on = false;
  if (!row(y, en, on)) return false;
  h->text(x_ + 7, y + 1, s, !en ? Off : on ? White : Dim);
  if (v) h->text(x_ + w_ - 5 - textLen(v) * 6, y + 1, v, !en ? Off : on ? Sand : Dim);
  const bool hit = on && (ok_ || clicked(x_, y - 1, w_, 11));
  if (hit) sound = Ok, ok_ = false;
  return hit;
}
int Ui::choice(const char* s, const char* v, bool en) {
  int y;
  bool on = false;
  if (!row(y, en, on)) return 0;
  h->text(x_ + 7, y + 1, s, !en ? Off : on ? White : Dim);
  const int vx = x_ + w_ - 12 - textLen(v) * 6;
  h->text(vx, y + 1, v, !en ? Off : on ? Sand : Dim);
  int d = 0;
  if (on) {
    h->text(vx - 9, y + 1, "<", Teal), h->text(x_ + w_ - 10, y + 1, ">", Teal);
    if (in_->hit(A_MLEFT) || clicked(vx - 14, y - 1, 14, 11)) d = -1;
    else if (in_->hit(A_MRIGHT) || ok_ || clicked(x_, y - 1, w_, 11)) d = 1, ok_ = false;
    if (d) sound = Move;
  }
  return d;
}
bool Ui::level(const char* s, uint8_t& v, int lo, int hi) {
  int y;
  bool on = false;
  if (!row(y, true, on)) return false;
  h->text(x_ + 7, y + 1, s, on ? White : Dim);
  const int bx = x_ + w_ - 74;
  bar(bx, y + 2, 66, 5, (v - lo) / (float)(hi - lo), on ? Sand : Dim);
  if (!on) return false;
  int n = v;
  if (in_->hit(A_MLEFT)) --n;
  if (in_->hit(A_MRIGHT)) ++n;
  if (clicked(bx - 2, y - 1, 70, 11)) n = lo + (int)((px_ - bx) / 66.f * (hi - lo) + .5f);
  n = n < lo ? lo : n > hi ? hi : n;
  if (n == v) return false;
  v = (uint8_t)n;
  sound = Move;
  return true;
}
void Ui::label(const char* s, uint16_t c) {
  int y;
  bool on = false;
  if (row(y, false, on)) h->text(x_ + 3, y + 1, s, c);
}
void Ui::endList() {
  count_ = n_, last_ = enabled_;
  if (sel_ >= count_) sel_ = count_ ? count_ - 1 : 0;
  if (top_ > 0) h->text(x_ + w_ - 6, y_ - 7, "^", Teal);
  if (top_ + rows_ < count_) h->text(x_ + w_ - 6, y_ + rows_ * 11, "v", Teal);
}
void Ui::end() {
  if (back() && sound == None) sound = Back;
  if (!pointer || !showPtr_) return;
  const int x = (int)px_, y = (int)py_;
  for (int i = 0; i < 8; ++i) h->fill(x, y + i, i < 6 ? i + 1 : 2, 1, i == 0 ? Night : White);
  h->line(x - 1, y - 1, x - 1, y + 8, Night);
}
void Ui::panel(int x, int y, int w, int hh, const char* title) const {
  h->blend(x, y, w, hh, Night, 24);
  h->fill(x, y, w, 1, Plum), h->fill(x, y + hh - 1, w, 1, Plum);
  h->fill(x, y, 1, hh, Plum), h->fill(x + w - 1, y, 1, hh, Plum);
  if (title) {
    h->fill(x, y, w, 12, Plum);
    h->text(x + 5, y + 2, title, Sand);
  }
}
void Ui::bar(int x, int y, int w, int hh, float v, uint16_t c) const {
  h->fill(x - 1, y - 1, w + 2, hh + 2, Night);
  h->fill(x, y, w, hh, Plum);
  h->fill(x, y, (int)(w * (v < 0 ? 0 : v > 1 ? 1 : v) + .5f), hh, c);
}
int Ui::wrap(int x, int y, int w, const char* s, uint16_t c, bool centered) const {
  const int cols = w / 6;
  char line[128];
  while (*s) {
    int n = 0, bytes = 0, cutB = 0;
    const char* p = s;
    while (*p && *p != '\n' && n <= cols) {
      if (*p == ' ') cutB = (int)(p - s);
      utf8Next(p);
      ++n;
      if (n <= cols) bytes = (int)(p - s);
    }
    if (n > cols && cutB) bytes = cutB;
    if (bytes > 126) bytes = 126;
    memcpy(line, s, (size_t)bytes);
    line[bytes] = 0;
    if (centered) h->textC(x + w / 2, y, line, c);
    else h->text(x, y, line, c);
    y += 10;
    s += bytes;
    while (*s == ' ') ++s;
    if (*s == '\n') ++s;
  }
  return y;
}
void Ui::backdrop(int k) const {
  for (int y = 0; y < h->h; y += 2) {
    const int t = y * 32 / h->h;
    const uint16_t c = c565(30 + t * 3, 18 + t, 58 + t);
    h->blend(0, y, h->w, 2, c, k);
  }
}
void Ui::key(int x, int y, const char* k) const {
  const int w = textLen(k) * 6 + 4;
  h->fill(x, y - 1, w, 10, Sand);
  h->fill(x, y + 8, w, 1, Coral);
  h->text(x + 2, y + 1, k, Night);
}
}  // namespace gp4
