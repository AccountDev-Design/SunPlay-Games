#include "game/controls.h"
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include "gp4/pack.h"
namespace gp4 {
void Settings::defaults() {
  *this = Settings{};
  static const uint8_t K[A_COUNT] = {
      0x1A, 0x16, 0x04, 0x07,  // W S A D
      0xE1, 0x2C, 0x08, 0x09,  // Mayus, espacio, E, F
      0x2C, 0x0B, 0x0F, 0x19,  // espacio (freno de mano), H, L, V
      0x06, 0x2E, 0x2D, 0x10,  // C mirar atras, + -, M
      0x29, 0x28, 0x2A, 0x52, 0x51, 0x50, 0x4F,  // Esc, Intro, Retroceso, flechas
      0x05, 0x13, 0x3C, 0x15,  // B cine, P telefono, F3 rendimiento, R centrar
      0xF0, 0xF1};  // atacar y defender: botones del raton
  memcpy(key, K, sizeof key);
}
static uint32_t sum(const Settings& s) { return crc32(&s, offsetof(Settings, crc)); }
bool Settings::valid() const { return magic == kCfgMagic && version == kCfgVersion && crc == sum(*this); }
void Settings::seal() { crc = sum(*this); }
// La version 3 era igual, pero con dos teclas menos: al actualizar no se pierden los ajustes.
bool Settings::upgrade() {
  constexpr int kOld = A_ATTACK, kRest = offsetof(Settings, introSeen) + 2 - offsetof(Settings, sens);
  constexpr size_t kFor = (offsetof(Settings, key) + kOld + kRest + 3) & ~(size_t)3;
  uint8_t b[kFor + 8];
  static_assert(sizeof b <= sizeof(Settings));
  memcpy(b, this, sizeof b);
  uint32_t was;
  memcpy(&was, b + kFor + 4, 4);
  if (magic != kCfgMagic || version != 3 || crc32(b, kFor + 4) != was) return false;
  Settings n;
  n.defaults();
  memcpy(n.key, b + offsetof(Settings, key), kOld);
  memcpy(&n.sens, b + offsetof(Settings, key) + kOld, kRest);
  memcpy(&n.introFor, b + kFor, 4);
  for (int i = 0; i < kOld; ++i)  // si el raton ya hacia otra cosa, eso manda
    for (int k : {(int)A_ATTACK, (int)A_BLOCK})
      if (n.key[i] == n.key[k]) n.key[k] = 0;
  *this = n;
  return true;
}

const char* actionName(Action a) {
  static const char* const N[A_COUNT] = {"Adelante / acelerar", "Atrás / frenar", "Izquierda", "Derecha", "Correr", "Saltar", "Usar / hablar", "Subir / bajar del coche",
                                         "Freno de mano", "Bocina", "Luces", "Cambiar cámara", "Mirar atrás", "Acercar", "Alejar", "Mapa", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                         "Cámara de cine", "Teléfono", "Rendimiento", "Centrar cámara", "Atacar", "Defenderse"};
  return N[a];
}
const char* keyName(uint8_t k) {
  static char b[8];
  if (k >= 0x04 && k <= 0x1D) return b[0] = (char)('A' + k - 4), b[1] = 0, b;
  if (k >= 0x1E && k <= 0x27) return b[0] = (char)(k == 0x27 ? '0' : '1' + k - 0x1E), b[1] = 0, b;
  if (k >= 0x3A && k <= 0x45) return snprintf(b, sizeof b, "F%d", k - 0x39), b;
  switch (k) {
    case 0: return "-";
    case 0x28: return "Intro";
    case 0x29: return "Esc";
    case 0x2A: return "Retroceso";
    case 0x2B: return "Tab";
    case 0x2C: return "Espacio";
    case 0x2D: return "-";
    case 0x2E: return "+";
    case 0x36: return ",";
    case 0x37: return ".";
    case 0x4F: return "Flecha der";
    case 0x50: return "Flecha izq";
    case 0x51: return "Flecha abajo";
    case 0x52: return "Flecha arriba";
    case 0xE0: return "Ctrl";
    case 0xE1: return "Mayús";
    case 0xE2: return "Alt";
    case 0xE3: return "Win";
    case 0xE4: return "Ctrl der";
    case 0xE5: return "Mayús der";
    case 0xE6: return "Alt Gr";
    case 0xF0: return "Ratón izq";
    case 0xF1: return "Ratón der";
    case 0xF2: return "Ratón centro";
  }
  snprintf(b, sizeof b, "0x%02X", k);
  return b;
}
void Controls::keyboardReport(uint8_t m, const uint8_t k[6]) {
  if (k[0] == 1) return;  // demasiadas teclas a la vez: informe sin datos
  const uint8_t nm = (uint8_t)(m & ~mod_);
  for (int i = 0; i < 8; ++i)
    if (nm >> i & 1) pressMask_[(0xE0 + i) >> 5] |= 1u << ((0xE0 + i) & 31), raw_ = (uint8_t)(0xE0 + i);
  for (int i = 0; i < 6; ++i) {
    if (k[i] < 4) continue;
    bool was = false;
    for (int j = 0; j < 6; ++j) was |= keys_[j] == k[i];
    if (!was) pressMask_[k[i] >> 5] |= 1u << (k[i] & 31), raw_ = k[i];
  }
  mod_ = m;
  for (int i = 0; i < 6; ++i) keys_[i] = k[i];
  kb_ = true;
}
void Controls::mouseReport(uint8_t b, int dx, int dy, int w) {
  const uint8_t n = (uint8_t)(b & ~btn_);
  for (int i = 0; i < 3; ++i)
    if (n >> i & 1) pressMask_[(0xF0 + i) >> 5] |= 1u << ((0xF0 + i) & 31), raw_ = (uint8_t)(0xF0 + i);
  btn_ = b;
  dx_ += dx, dy_ += dy, wh_ += w;
  ms_ = true;
}
void Controls::touch(float x, float y, bool d) {
  if (d && !tdown_) {
    tx_ = x, ty_ = y;
    tnew_ = true;
  }
  tdown_ = d;
}
bool Controls::down(uint8_t c) const {
  if (!c) return false;
  if (now_[c >> 5] >> (c & 31) & 1) return true;
  if (c >= 0xF0) return btn_ >> (c - 0xF0) & 1;
  if (c >= 0xE0) return mod_ >> (c - 0xE0) & 1;
  for (int i = 0; i < 6; ++i)
    if (keys_[i] == c) return true;
  return false;
}
Input Controls::take(const Settings& s) {
  Input in;
  for (int i = 0; i < 8; ++i) now_[i] = pressMask_[i].exchange(0);
  for (int a = 0; a < A_COUNT; ++a)
    if (down(s.key[a])) in.held |= 1u << a;
  // Fijas, para poder arreglar una mala asignacion: flechas, Intro, Esc y clic.
  static const struct {
    uint8_t k, a;
  } F[] = {{0x52, A_UP}, {0x51, A_DOWN}, {0x50, A_MLEFT}, {0x4F, A_MRIGHT}, {0x28, A_OK}, {0x58, A_OK}, {0x29, A_PAUSE}, {0x2A, A_CANCEL}, {0x29, A_CANCEL}};
  for (auto& f : F)
    if (down(f.k)) in.held |= 1u << f.a;
  in.pressed = in.held & ~prev_;
  prev_ = in.held;
  in.click = down(0xF0) && !(prevBtn_ & 1);
  prevBtn_ = btn_;
  const float k = .0011f * (.35f + s.sens * .13f);
  const int dx = dx_.exchange(0), dy = dy_.exchange(0), w = wh_.exchange(0);
  in.mouseX = (float)dx, in.mouseY = (float)dy;
  in.lookX = dx * k, in.lookY = dy * k * (s.invertY ? -1 : 1);
  in.wheel = (float)w;
  if (tnew_.exchange(false)) in.touchX = tx_, in.touchY = ty_;
  in.rawKey = raw_.exchange(0);
  in.keyboard = kb_, in.mouse = ms_;
  anyKey_ = in.rawKey || in.click || in.touchX >= 0;
  return in;
}
}  // namespace gp4
