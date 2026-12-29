#include "game/controls.h"
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include "gp4/pack.h"
namespace gp4 {
// Tres esquemas de fabrica; "a medida" conserva lo que haya asignado el jugador
void Settings::defaultKeys(int k) {
  static const uint8_t K[A_COUNT] = {
      0x1A, 0x16, 0x04, 0x07,  // W S A D
      0xE1, 0x2C, 0x08, 0x09,  // Mayus, espacio, E, F
      0x2C, 0x0B, 0x0F, 0x19,  // espacio (freno de mano), H, L, V
      0x06, 0x2E, 0x2D, 0x10,  // C mirar atras, + -, M
      0x29, 0x28, 0x2A, 0x52, 0x51, 0x50, 0x4F,  // Esc, Intro, Retroceso, flechas
      0x05, 0x2B, 0x3C, 0x15,  // B cine, TAB telefono, F3 rendimiento, R centrar
      0xF0, 0xF1, 0x17};       // atacar y defender: botones del raton; T: cambiar de protagonista
  memcpy(key, K, sizeof key);
  if (k == 1) key[A_FORWARD] = 0x52, key[A_BACK] = 0x51, key[A_LEFT] = 0x50, key[A_RIGHT] = 0x4F, key[A_RUN] = 0xE5, key[A_JUMP] = key[A_BRAKE] = 0xE4;
  if (k == 2) key[A_FORWARD] = 0x0C, key[A_BACK] = 0x0E, key[A_LEFT] = 0x0D, key[A_RIGHT] = 0x0F, key[A_RUN] = 0xE5, key[A_USE] = 0x12, key[A_VEHICLE] = 0x18, key[A_LIGHTS] = 0x11, key[A_HORN] = 0x0B;
  scheme = (uint8_t)k;
}
void Settings::defaults() {
  *this = Settings{};
  defaultKeys(0);
  applyPreset(1);
}
void Settings::applyPreset(int p) {
  static const struct { uint8_t tex, reach, lod, shadows, lights, reflect, particles, fog, water; } P[3] = {{1, 0, 0, 1, 1, 0, 0, 1, 0}, {2, 1, 1, 2, 2, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 1, 1, 1, 1}};   // la resolucion no: esa solo la cambia quien juega
  preset = (uint8_t)p;
  if (p > 2) return;
  tex = P[p].tex, reach = P[p].reach, lod = P[p].lod, shadows = P[p].shadows, lights = P[p].lights, reflect = P[p].reflect, particles = P[p].particles, fog = P[p].fog, water = P[p].water, aa = 0;
}
void Settings::reset(Group g) {
  Settings d;
  d.defaults();
  auto copy = [&](uint8_t Settings::*from, uint8_t Settings::*to) {
    const size_t a = (size_t)((uint8_t*)&(this->*from) - (uint8_t*)this), b = (size_t)((uint8_t*)&(this->*to) - (uint8_t*)this);
    memcpy((uint8_t*)this + a, (const uint8_t*)&d + a, b - a + 1);
  };
  switch (g) {
    case G_CONTROL: memcpy(key, d.key, sizeof key), copy(&Settings::scheme, &Settings::swapButtons); break;
    case G_CAMERA: copy(&Settings::autoCenter, &Settings::crashCam); break;
    case G_PLAY: copy(&Settings::traffic, &Settings::timeSpeed); break;
    case G_HUD: copy(&Settings::hud, &Settings::showFps); break;
    case G_AUDIO: copy(&Settings::vMaster, &Settings::bigSpeaker); break;
    case G_GRAPHICS: { const uint8_t r = res, w = resWas; copy(&Settings::preset, &Settings::pace), res = r, resWas = w; break; }   // la resolucion no: esa solo la cambia quien juega
    case G_PHYSICS: copy(&Settings::physics, &Settings::damage); break;
  }
}
static uint32_t sum(const Settings& s) { return crc32(&s, offsetof(Settings, crc)); }
bool Settings::valid() const { return magic == kCfgMagic && version == kCfgVersion && crc == sum(*this); }
void Settings::seal() { crc = sum(*this); }
const char* actionName(Action a) {
  static const char* const N[A_COUNT] = {"Adelante / acelerar", "Atrás / frenar", "Izquierda", "Derecha", "Correr", "Saltar", "Usar / hablar", "Subir / bajar del vehículo",
                                         "Freno de mano", "Bocina", "Luces", "Cambiar cámara", "Mirar atrás", "Acercar", "Alejar", "Mapa", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                         "Cámara de cine", "Teléfono", "Rendimiento", "Centrar cámara", "Golpear", "Cubrirse", "Cambiar de protagonista"};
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
    if (uint8_t k = s.key[a]; down(s.swapButtons && (k == 0xF0 || k == 0xF1) ? (uint8_t)(k ^ 1) : k)) in.held |= 1u << a;
  const bool combo = s.hudKey && down(s.hudKey) && (!s.hudMod || down(s.hudMod));
  in.toggleHud = combo && !combo_, combo_ = combo;
  if (combo) for (int a = 0; a < A_PAUSE; ++a) if (s.key[a] == s.hudKey) in.held &= ~(1u << a);  // la combinacion no toca la bocina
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
  in.wheel = (float)(s.invertWheel ? -w : w);
  if (tnew_.exchange(false)) in.touchX = tx_, in.touchY = ty_;
  in.rawKey = raw_.exchange(0);
  in.keyboard = kb_, in.mouse = ms_;
  anyKey_ = in.rawKey || in.click || in.touchX >= 0;
  return in;
}
}  // namespace gp4
