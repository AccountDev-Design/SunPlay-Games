#include "os/input/input.h"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace sp {
const char* keyText(const KeyPress& k, bool es) {
  static char b[2];
  if (k.ctrl && !k.altGr) return "";
  if (k.code >= 0x04 && k.code <= 0x1D && !k.altGr) return b[0] = (char)((k.shift ? 'A' : 'a') + k.code - 4), b;
  if (k.code >= 0x54 && k.code <= 0x57) return b[0] = "/*-+"[k.code - 0x54], b;
  if (k.code >= 0x59 && k.code <= 0x62) return b[0] = k.code == 0x62 ? '0' : (char)('1' + k.code - 0x59), b;
  if (k.code == 0x2C) return " ";
  static const char* const U[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "!", "@", "#", "$", "%", "^", "&", "*", "(", ")"};
  static const char* const S[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "!", "\"", "·", "$", "%", "&", "/", "(", ")", "="};
  if (k.code >= 0x1E && k.code <= 0x27) {
    if (es && k.altGr) {
      static const char* const G[] = {"|", "@", "#", "~", "€", "¬", "", "", "", ""};
      return G[k.code - 0x1E];
    }
    return (es ? S : U)[k.code - 0x1E + (k.shift ? 10 : 0)];
  }
  struct Row { uint8_t code; const char *n, *s, *g; };
  static const Row R[] = {{0x2D, "'", "?", ""}, {0x2E, "¡", "¿", ""}, {0x2F, "`", "^", "["}, {0x30, "+", "*", "]"}, {0x31, "ç", "Ç", "}"}, {0x32, "ç", "Ç", "}"}, {0x33, "ñ", "Ñ", ""}, {0x34, "´", "¨", "{"}, {0x35, "º", "ª", "\\"}, {0x36, ",", ";", ""}, {0x37, ".", ":", ""}, {0x38, "-", "_", ""}, {0x64, "<", ">", ""}, {0x63, ".", ".", ""}},
                   Q[] = {{0x2D, "-", "_", ""}, {0x2E, "=", "+", ""}, {0x2F, "[", "{", ""}, {0x30, "]", "}", ""}, {0x31, "\\", "|", ""}, {0x32, "#", "~", ""}, {0x33, ";", ":", ""}, {0x34, "'", "\"", ""}, {0x35, "`", "~", ""}, {0x36, ",", "<", ""}, {0x37, ".", ">", ""}, {0x38, "/", "?", ""}, {0x64, "\\", "|", ""}, {0x63, ".", ".", ""}};
  for (int i = 0; i < 14; ++i) {
    const Row& r = es ? R[i] : Q[i];
    if (r.code == k.code) return k.altGr ? r.g : k.shift ? r.s : r.n;
  }
  return "";
}
int InputManager::attach(const uint8_t* desc, size_t n, int boot, const char* name) {
  Lock l(m_);
  int i = 0;
  while (i < kDevices && d_[i].on) ++i;
  if (i == kDevices) return -1;
  Device& d = d_[i];
  d = Device{};
  if (!desc || !d.dec.parse(desc, n)) {
    if (!boot) return -1;
    d.dec.boot(boot == 1), d.boot = true;  // sin descriptor util: formato fijo
  }
  d.on = true, d.name = name;
  kb_ += d.dec.keyboard(), ms_ += d.dec.mouse();
  if (game_) game_->input({SP_IN_DEVICES, 0, (uint8_t)((kb_ > 0) | (ms_ > 0) << 1), 0, 0, 0});
  ev_->post(Ev::Input, d.dec.mouse() ? 2 : 1, name ? name : "");
  return i;
}
void InputManager::detach(int i) {
  if (i < 0 || i >= kDevices) return;
  Lock l(m_);
  Device& d = d_[i];
  if (!d.on) return;
  static const uint32_t none[8] = {};
  setKeys(d, none), setButtons(d, 0);
  d.on = false;
  kb_ -= d.dec.keyboard(), ms_ -= d.dec.mouse();
  if (game_) game_->input({SP_IN_DEVICES, 0, (uint8_t)((kb_ > 0) | (ms_ > 0) << 1), 0, 0, 0});
  ev_->post(Ev::Input, 0, (const char*)d.name);
}
bool InputManager::held(uint8_t c) const {
  for (int i = 0; i < kDevices; ++i)
    if (const Device& d = d_[i]; d.on && d.key[c >> 5] >> (c & 31) & 1) return true;
  return false;
}
void InputManager::changed(uint8_t c, bool down) {
  const bool shift = held(0xE1) || held(0xE5), ctrl = held(0xE0) || held(0xE4), alt = held(0xE2), gr = held(0xE6);
  if (down) last_ = c;
  if (c == 0x29) {  // Ctrl + Mayus + Esc: menu del sistema, este quien este en pantalla
    if (down && ctrl && shift) return escEaten_ = true, ev_->post(Ev::QuickMenu);
    if (!down && escEaten_) return (void)(escEaten_ = false);
  }
  if (toGame()) return game_->input({SP_IN_KEY, c, down, 0, 0, 0});
  if (q_.size() < 64) q_.push_back({c, down, shift, ctrl, alt, gr});
}
void InputManager::setKeys(Device& d, const uint32_t (&k)[8]) {
  // Primero los modificadores, para que un informe con Mayus y una letra a la vez de la mayuscula
  for (int pass = 0; pass < 2; ++pass)
    for (int w = pass ? 0 : 7; w < (pass ? 7 : 8); ++w) {
      uint32_t diff = d.key[w] ^ k[w];
      while (diff) {
        const int b = __builtin_ctz(diff);
        diff &= diff - 1;
        const auto c = (uint8_t)(w * 32 + b);
        const bool before = held(c);
        d.key[w] ^= 1u << b;
        if (held(c) != before) changed(c, !before);  // la misma tecla en dos teclados cuenta una vez
      }
    }
}
void InputManager::setButtons(Device& d, uint32_t b) {
  d.buttons = b;
  uint32_t all = 0;
  for (int i = 0; i < kDevices; ++i)
    if (d_[i].on) all |= d_[i].buttons;
  const uint32_t diff = all ^ buttons_;
  buttons_ = all, click_ |= diff & all;
  if (toGame())
    for (int i = 0; i < 16; ++i)
      if (diff >> i & 1) game_->input({SP_IN_BUTTON, (uint8_t)i, (uint8_t)(all >> i & 1), 0, 0, 0});
}
void InputManager::report(int i, const uint8_t* p, size_t n) {
  if (i < 0 || i >= kDevices) return;
  Lock l(m_);
  Device& d = d_[i];
  HidReport r;
  if (!d.on || !d.dec.decode(p, n, r)) return;
  ++n_;
  if (r.keys && !r.overflow) setKeys(d, r.key);
  if (r.pointer) {
    setButtons(d, r.buttons);
    if (r.absolute) x_ = std::clamp(r.ax, 0.f, 1.f) * 799, y_ = std::clamp(r.ay, 0.f, 1.f) * 479, moved_ = true, touch_ = false;
    else if (r.dx || r.dy) {
      if (toGame()) game_->input({SP_IN_MOVE, 0, 0, 0, (int16_t)std::clamp(r.dx, -32000, 32000), (int16_t)std::clamp(r.dy, -32000, 32000)});
      else {
        // Preciso despacio y rapido al lanzarlo
        const float v = sqrtf((float)(r.dx * r.dx + r.dy * r.dy)), k = (.22f + .11f * (float)speed_) * (v > 6 ? std::min(1 + (v - 6) * .03f, 2.2f) : 1);
        x_ = std::clamp(x_ + (float)r.dx * k, 0.f, 799.f), y_ = std::clamp(y_ + (float)r.dy * k, 0.f, 479.f);
        moved_ = true, touch_ = false;
      }
    }
    if (r.wheel) {
      if (toGame()) game_->input({SP_IN_WHEEL, 0, 0, 0, 0, (int16_t)std::clamp(r.wheel, -1000, 1000)});
      else wheel_ += r.wheel;
    }
  }
  if (r.media && r.mediaKey != d.media) {
    d.media = r.mediaKey;
    if (r.mediaKey == 0x223) ev_->post(Ev::QuickMenu);                                    // tecla de inicio
    if (r.mediaKey == 0xE9 || r.mediaKey == 0xEA || r.mediaKey == 0xE2) ev_->post(Ev::Input, r.mediaKey == 0xE9 ? 10 : r.mediaKey == 0xEA ? 11 : 12);
  }
}
void InputManager::touch(int x, int y, bool down) {
  Lock l(m_);
  if (toGame()) {
    int w, h;
    game_->frozen(w, h);
    const float z = std::min(800.f / (float)w, 480.f / (float)h);
    if (down != tdown_ || down) game_->input({SP_IN_TOUCH, 0, down, 0, (int16_t)(((float)x - (800 - (float)w * z) / 2) / z), (int16_t)(((float)y - (480 - (float)h * z) / 2) / z)});
  } else if (down || tdown_)
    x_ = (float)std::clamp(x, 0, 799), y_ = (float)std::clamp(y, 0, 479), moved_ = touch_ = true;
  if (down && !tdown_) click_ |= 1;
  tdown_ = down;
}
bool InputManager::key(KeyPress& k) {
  Lock l(m_);
  if (q_.empty()) return false;
  k = q_.front();
  return q_.pop_front(), true;
}
InputManager::Pointer InputManager::pointer() {
  Lock l(m_);
  const uint32_t b = buttons_ | click_ | (tdown_ ? 1u : 0);
  const Pointer p = {(int)x_, (int)y_, (b & 1) != 0, (b & 2) != 0, moved_, touch_, wheel_};
  click_ = 0, wheel_ = 0, moved_ = false;
  return p;
}
}  // namespace sp
