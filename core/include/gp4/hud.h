#pragma once
// Texto y paneles sobre la imagen final (RGB565). Letra de 5x7 en celdas de 6x8:
// en 320x180 caben 53 columnas y 22 filas. Solo ASCII, sin tildes.
#include <cstdint>
namespace gp4 {
struct Hud {
  uint16_t* px;
  int w, h;
  void text(int x, int y, const char* s, uint16_t color = 0xFFFF, int scale = 1) const;
  void printf(int x, int y, uint16_t color, const char* fmt, ...) const __attribute__((format(printf, 5, 6)));
  void dim(int x, int y, int ww, int hh) const;  // oscurece un rectangulo al 25 %
  void fill(int x, int y, int ww, int hh, uint16_t color) const;
};
}  // namespace gp4
