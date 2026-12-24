#include "input.h"
#include <cstdio>
namespace nr {
const char* const kActionName[kActions] = {"Avanzar", "Retroceder", "Izquierda", "Derecha", "Correr", "Agacharse", "Saltar", "Disparar", "Apuntar", "Recargar", "Usar / recoger", "Subir o bajar del vehículo", "Inventario", "Mapa", "Arma principal", "Arma secundaria", "Cuerpo a cuerpo", "Curarse", "Orden al escuadrón", "Cambiar de hombro", "Bocina", "Luces", "Pausa", "Medidor"};
void Binds::defaults() {
  static const uint8_t D[kActions][2] = {{0x1A, 0x52}, {0x16, 0x51}, {0x04, 0x50}, {0x07, 0x4F}, {K_SHIFT, 0}, {0x06, K_CTRL}, {K_SPACE, 0}, {KEY_MOUSE, 0}, {KEY_MOUSE + 1, 0}, {0x15, 0}, {0x08, K_ENTER}, {0x09, 0}, {K_TAB, 0x0C}, {0x10, 0},
                                         {0x1E, 0}, {0x1F, 0}, {0x20, 0x19}, {0x0B, 0}, {0x0A, 0}, {0x14, KEY_MOUSE + 2}, {0x05, 0}, {0x0F, 0}, {K_ESC, 0x13}, {K_F3, 0}};
  memcpy(key, D, sizeof key);
  sensitivity = 12, aimSensitivity = 8, invertX = invertY = toggleAim = toggleSprint = pad = 0, toggleCrouch = 1;
}
bool Binds::valid() const { return sensitivity >= 1 && sensitivity <= 40 && aimSensitivity >= 1 && aimSensitivity <= 40 && invertX < 2 && invertY < 2 && toggleAim < 2 && toggleCrouch < 2 && toggleSprint < 2 && key[(int)Action::Pause][0] != 0; }
const char* keyName(uint8_t k) {
  static char b[8];
  if (k >= 4 && k < 30) return b[0] = (char)('A' + k - 4), b[1] = 0, b;
  if (k >= 30 && k < 40) return b[0] = k == 39 ? '0' : (char)('1' + k - 30), b[1] = 0, b;
  if (k >= 0x3A && k <= 0x45) return snprintf(b, sizeof b, "F%d", k - 0x39), b;
  switch (k) {
    case 0: return "-";
    case K_ENTER: return "Intro"; case K_ESC: return "Esc"; case K_BACK: return "Borrar"; case K_TAB: return "Tab"; case K_SPACE: return "Espacio";
    case 0x39: return "Bloq May"; case K_RIGHT: return "Der"; case K_LEFT: return "Izq"; case K_DOWN: return "Abajo"; case K_UP: return "Arriba";
    case 0xE0: return "Ctrl"; case 0xE1: return "Mayús"; case 0xE2: return "Alt"; case 0xE4: return "Ctrl der"; case 0xE5: return "Mayús der"; case 0xE6: return "Alt Gr";
    case KEY_MOUSE: return "Ratón izq"; case KEY_MOUSE + 1: return "Ratón der"; case KEY_MOUSE + 2: return "Ratón centro"; case KEY_MOUSE + 3: return "Ratón 4"; case KEY_MOUSE + 4: return "Ratón 5";
    case 0x36: return ","; case 0x37: return "."; case 0x38: return "-"; case 0x33: return "Ñ"; case 0x35: return "º"; case 0x64: return "<";
    default: return snprintf(b, sizeof b, "#%02X", k), b;
  }
}
void Input::key(uint8_t c, bool d, uint64_t t) {
  const uint32_t bit = 1u << (c & 31);
  uint32_t& w = down_[c >> 5];
  if (((w & bit) != 0) == d) return;               // repetido: no cuenta dos veces
  ++latency.events;
  if (d) w |= bit, hits_[c >> 5] |= bit, menuHits_[c >> 5] |= bit, last_ = c;
  else w &= ~bit, ups_[c >> 5] |= bit;
  if (!oldest_) oldest_ = t;
}
void Input::move(int x, int y, uint64_t t) {
  dx_ += x, dy_ += y, ++latency.moves;
  mx_ = clampf(mx_ + (float)x * .45f, 0, kW - 1), my_ = clampf(my_ + (float)y * .45f, 0, kH - 1), moved_ = true;
  if (!oldest_) oldest_ = t;
}
void Input::touch(int x, int y, bool d) {
  mx_ = clampf((float)x, 0, kW - 1), my_ = clampf((float)y, 0, kH - 1), moved_ = true;
  if (d && !tdown_) click_ = true;
  tdown_ = d;
}
void Input::devices(bool kb, bool ms) {
  if (hasKeyboard && !kb) for (int i = 0; i < 8; ++i) { const uint32_t keep = i == 7 ? 0x001F0000u : 0; ups_[i] |= down_[i] & ~keep, down_[i] &= keep; }
  if (hasMouse && !ms) ups_[7] |= down_[7] & 0x001F0000u, down_[7] &= ~0x001F0000u, dx_ = dy_ = 0;
  hasKeyboard = kb, hasMouse = ms;
}
void Input::releaseAll() { for (int i = 0; i < 8; ++i) down_[i] = hits_[i] = ups_[i] = menuHits_[i] = 0; dx_ = dy_ = wheel_ = 0, click_ = aim_ = crouch_ = sprint_ = false, last_ = 0; }
Pad Input::pad() {
  Pad p;
  auto bit = [](const uint32_t (&w)[8], uint8_t k) { return k && (w[k >> 5] >> (k & 31) & 1); };
  for (int a = 0; a < kActions; ++a)
    for (const uint8_t k : binds.key[a]) {
      if (bit(down_, k) || bit(hits_, k)) p.held |= 1u << a;  // pulsada y soltada entre dos imagenes: se ve una imagen entera
      if (bit(hits_, k)) p.pressed |= 1u << a;
      if (bit(ups_, k)) p.released |= 1u << a;
    }
  auto toggle = [&](uint8_t on, Action a, bool& s) {
    if (!on) return void(s = false);
    if (p.hit(a)) s = !s;
    p.held = s ? p.held | 1u << (int)a : p.held & ~(1u << (int)a);
  };
  toggle(binds.toggleAim, Action::Aim, aim_), toggle(binds.toggleCrouch, Action::Crouch, crouch_), toggle(binds.toggleSprint, Action::Sprint, sprint_);
  p.wheel = wheel_, wheel_ = 0;
  for (int i = 0; i < 8; ++i) hits_[i] = ups_[i] = 0;
  return p;
}
Menu Input::menu() {
  Menu m{};
  auto hit = [&](uint8_t k) { return (menuHits_[k >> 5] >> (k & 31) & 1) != 0; };
  m.up = hit(K_UP) || hit(0x1A), m.down = hit(K_DOWN) || hit(0x16), m.left = hit(K_LEFT) || hit(0x04), m.right = hit(K_RIGHT) || hit(0x07);
  const uint8_t D[4][2] = {{K_UP, 0x1A}, {K_DOWN, 0x16}, {K_LEFT, 0x04}, {K_RIGHT, 0x07}};  // repeticion al mantener
  bool* const o[4] = {&m.up, &m.down, &m.left, &m.right};
  for (int i = 0; i < 4; ++i) {
    if (!down(D[i][0]) && !down(D[i][1])) { repeat_[i] = 0; continue; }
    repeat_[i] += kFrame;
    if (repeat_[i] > .42f) repeat_[i] -= .10f, *o[i] = true;
  }
  m.ok = hit(K_ENTER) || hit(K_SPACE) || hit(0x58), m.back = hit(K_ESC) || hit(K_BACK) || hit(KEY_MOUSE + 1), m.tab = hit(K_TAB);
  m.click = click_ || hit(KEY_MOUSE), m.moved = moved_, m.x = (int)mx_, m.y = (int)my_, m.wheel = wheel_, m.raw = last_;
  click_ = moved_ = false, wheel_ = 0, last_ = 0;
  for (uint32_t& w : menuHits_) w = 0;
  return m;
}
void Input::look(float& yaw, float& pitch, bool aiming) {
  const float k = (aiming ? binds.aimSensitivity : binds.sensitivity) * .00017f;  // radianes por cuenta: lineal, sin aceleracion ni suavizado
  yaw -= (float)dx_ * k * (binds.invertX ? -1.f : 1.f), pitch -= (float)dy_ * k * (binds.invertY ? -1.f : 1.f);
  dx_ = dy_ = 0;
  if (oldest_ && !inFlight_) inFlight_ = oldest_;
  oldest_ = 0;
}
void Input::shown(uint64_t now) {
  if (!inFlight_) return;
  const float ms = (float)(now - inFlight_) * 1e-3f;
  inFlight_ = 0;
  if (ms > 500) return;                            // pausa del sistema: no es latencia
  latency.last = ms, latency.mean += (ms - latency.mean) * (latency.samples < 60 ? 1.f / (float)(latency.samples + 1) : .016f), ++latency.samples;
  if (ms > latency.worst) latency.worst = ms;
}
}  // namespace nr
