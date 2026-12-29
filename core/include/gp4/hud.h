#pragma once
// Texto y paneles sobre la imagen final (RGB565). Letra de 5x7 en celdas de 6x8:
// en 320x180 caben 53 columnas y 22 filas. Admite UTF-8 con tildes, enie y signos de apertura.
#include <cstdint>
namespace gp4 {
// Siguiente letra de un texto UTF-8. Devuelve 0 al final.
uint32_t utf8Next(const char*& s);
int textLen(const char* s);  // numero de letras
// Cinco columnas; bit 0 = fila -2 (tildes de mayuscula), bit 2 = primera fila de la letra.
void glyph(uint32_t cp, uint16_t out[5]);
struct Hud {
  uint16_t* px;
  int w, h;
#ifdef GP4_TILES
  static void (*whole)(uint16_t color, int a);   // un velo sobre toda la imagen: a 800x480 lo pone el relleno, no un repaso punto a punto
#endif
  void text(int x, int y, const char* s, uint16_t color = 0xFFFF, int scale = 1) const;
  void textC(int xc, int y, const char* s, uint16_t color = 0xFFFF, int scale = 1) const;  // centrado
  void printf(int x, int y, uint16_t color, const char* fmt, ...) const __attribute__((format(printf, 5, 6)));
  void dim(int x, int y, int ww, int hh) const;  // oscurece un rectangulo al 25 %
  void fill(int x, int y, int ww, int hh, uint16_t color) const;
  void frame(int x, int y, int ww, int hh, uint16_t color) const;
  void blend(int x, int y, int ww, int hh, uint16_t color, int a) const;  // a: 0..32
  void line(int x0, int y0, int x1, int y1, uint16_t color) const;
};
}  // namespace gp4
