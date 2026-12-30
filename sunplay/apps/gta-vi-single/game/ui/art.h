#pragma once
// Letra con bordes suaves, iconos y rotulos (interfaz.bin). Se trabaja siempre en un lienzo de 400 x 240 unidades, sea cual sea la resolucion del juego:
// u() las lleva a puntos enteros de la imagen, que es la misma en la que esta el mundo. De cada letra e icono hay un dibujo hecho para esa resolucion:
// aqui no se encoge ni se estira nada. En las pequenas la letra es algo mayor respecto al lienzo, para que se lea: quien coloca texto pregunta width() y
// line(), o deja que fit() lo recorte.
#include <cstddef>
#include <cstdint>
#include "gp4/hud.h"
namespace gp4 {
enum FontId : uint8_t { F_TEXT, F_HEAD, F_BIG };
enum Icon : uint8_t {
  I_DOOR, I_CAR, I_TALK, I_PHONE, I_MAP, I_EXIT, I_HAND, I_SIT, I_BED, I_CART, I_FUEL, I_WRENCH, I_BUS, I_CRANE, I_FIST, I_BOX, I_SURRENDER, I_SWAP, I_CAMERA, I_STAR, I_OK, I_RETRY, I_CROSS,
  I_CLOCK, I_HEART, I_POLICE, I_TV, I_FRIDGE, I_WASH, I_CLOSET, I_BAG, I_PLAN,
  I_PGAS, I_PHOME, I_PMARKET, I_PCLOTHES, I_PCAFE, I_PFOOD, I_PGARAGE, I_PDEALER, I_PHOSPITAL, I_PPOLICE, I_PBANK, I_PGYM, I_PTAXI, I_PBAR, I_PMOTEL, I_POFFICE, I_PBOAT,
  I_FLAG, I_PIN, I_EYE, I_JASON, I_LUCIA, I_SAVE, I_USB, I_WHEEL, I_SOUND, I_ARROW, I_PARMS, I_COUNT
};
enum Picture : uint8_t { P_TITLE, P_SMARK, P_SUNPLAY, P_COUNT };   // los dos ultimos, solo en el arranque
class Art {
 public:
  // interfaz.bin: indice de las siete resoluciones y, de cada una, donde esta su juego y el de los logotipos del arranque
  struct Index {
    uint32_t magic, n, most, mostLogo;
    struct { uint16_t w, h; uint32_t at, size, logoAt, logoSize, pad; } set[7];
  };
  static_assert(sizeof(Index) == 184);
  static constexpr uint32_t kIndex = 0x4E494256;
  bool open(const uint8_t* blob, size_t size);                              // el juego de una resolucion
  void logos(const uint8_t* blob) { logo_ = blob; }                         // solo hasta que termina de arrancar
  void close() { blob_ = nullptr; }
  void begin(const Hud& h) { h_ = h, k_ = (float)h.h / 240; }
  bool ready() const { return blob_ != nullptr; }
  int u(float v) const { return (int)(v * k_ + (v < 0 ? -.5f : .5f)); }   // unidades -> puntos
  float k() const { return k_; }
  const Hud& hud() const { return h_; }
  // Todo en unidades de 400 x 240. `a`: opacidad 0..32
  float width(const char* s, FontId f = F_TEXT, int n = -1) const;
  float line(FontId f = F_TEXT) const { return ready() ? (float)fonts_[f].h / k_ : 9; }
  void text(float x, float y, const char* s, uint16_t c = 0xFFFF, FontId f = F_TEXT, int a = 32, int n = -1) const;
  void textC(float x, float y, const char* s, uint16_t c = 0xFFFF, FontId f = F_TEXT, int a = 32) const;
  void textR(float x, float y, const char* s, uint16_t c = 0xFFFF, FontId f = F_TEXT, int a = 32) const;
  void printf(float x, float y, uint16_t c, const char* fmt, ...) const __attribute__((format(printf, 5, 6)));
  float wrap(float x, float y, float w, const char* s, uint16_t c, FontId f = F_TEXT, bool center = false, int a = 32, bool measure = false) const;  // y siguiente
  // Un texto que quiza no cabe entero en `h`: dibuja la pagina `page` y devuelve cuantas hay
  int pages(float x, float y, float w, float h, const char* s, uint16_t c, int page, FontId f = F_TEXT) const;
  float fit(float x, float y, float w, const char* s, uint16_t c = 0xFFFF, FontId f = F_TEXT, int a = 32) const;   // en `w` unidades como mucho: si no cabe, acaba en puntos. Devuelve lo que ocupa
  void shade(float x, float y, const char* s, uint16_t c, FontId f = F_TEXT, int a = 32) const;  // con sombra: se lee sobre la imagen
  void icon(float x, float y, Icon i, uint16_t c = 0xFFFF, int a = 32) const;   // centrado
  void iconHalf(float x, float y, Icon i, uint16_t c = 0xFFFF, int a = 32) const;  // el pequeno: mapas
  static void (*trace)(const Art& a, float x, float y, float w, float h, const char* s, int n);   // pruebas: cada texto que se dibuja
  float iconSize() const { return 15; }
  void picture(float x, float y, Picture p, int a = 32) const;                  // centrado
  void fill(float x, float y, float w, float h, uint16_t c) const { h_.fill(u(x), u(y), u(x + w) - u(x), u(y + h) - u(y), c); }
  void blend(float x, float y, float w, float h, uint16_t c, int a) const { h_.blend(u(x), u(y), u(x + w) - u(x), u(y + h) - u(y), c, a); }
  void frame(float x, float y, float w, float h, uint16_t c) const { h_.frame(u(x), u(y), u(x + w) - u(x), u(y + h) - u(y), c); }
  void round(float x, float y, float w, float h, uint16_t c, int a) const;      // rectangulo de esquinas suaves

 private:
  struct Glyph { uint16_t cp; uint8_t w, h; int8_t x, y; uint8_t adv, pad; uint32_t ofs; };
  static_assert(sizeof(Glyph) == 12);
  struct Font { uint8_t asc, h; const Glyph* g; };
  const Glyph& glyph(const Font& f, uint32_t cp) const;
  float lines(float x, float y, float w, const char* s, uint16_t c, FontId f, bool center, int a, bool measure, int first, int last) const;
  void alpha(int x, int y, int w, int h, const uint8_t* a, uint16_t c, int k) const;
  const uint8_t *blob_ = nullptr, *logo_ = nullptr;
  Hud h_{};
  int nglyph_ = 0, nicon_ = 0;
  float k_ = 1;
  Font fonts_[3] = {};
  uint8_t iconSize_ = 0, miniSize_ = 0;
  const uint32_t *icon_ = nullptr, *mini_ = nullptr, *pic_ = nullptr;
};
}  // namespace gp4
