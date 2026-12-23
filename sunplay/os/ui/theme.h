#pragma once
// Colores, fuentes y piezas comunes de la interfaz. Los valores salen de la referencia
// (assets/ref/launcher.png), pasados a 800 x 480.
#include <functional>
#include <string>
#include "lvgl.h"
#include "os/ui/gen/recursos.h"
namespace sp::ui {
namespace c {
inline lv_color_t hex(uint32_t v) { return lv_color_hex(v); }
constexpr uint32_t Text = 0xF4F7FF, Dim = 0xA7B0C4, Faint = 0x5C6680, Blue = 0x1677FF, Cyan = 0x35C9FF, Glow = 0x1E9BFF, Line = 0x1C2740, Panel = 0x070D1C, Card = 0x060B18, Green = 0x2BD4A0, Red = 0xFF5D6C, Amber = 0xFFC24D;
}  // namespace c
inline const lv_font_t* const f11 = &font_500_11;
inline const lv_font_t* const f12 = &font_500_12;
inline const lv_font_t* const f13 = &font_600_13;
inline const lv_font_t* const f14 = &font_500_14;
inline const lv_font_t* const f16 = &font_600_16;
inline const lv_font_t* const f22 = &font_600_22;
inline const lv_font_t* const f42 = &font_700_42;
using Fn = std::function<void()>;

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h);              // rectangulo transparente
lv_obj_t* stack(lv_obj_t* parent, int x, int y, int w, int h);            // lo mismo con margen por fuera, para el borde luminoso de sus controles
lv_obj_t* text(lv_obj_t* parent, int x, int y, const char* t, const lv_font_t* f = f14, uint32_t color = c::Text);
lv_obj_t* wrapped(lv_obj_t* parent, int x, int y, int w, const char* t, const lv_font_t* f = f14, uint32_t color = c::Dim);
lv_obj_t* icon(lv_obj_t* parent, int x, int y, const lv_image_dsc_t* i, uint32_t color = c::Text);
lv_obj_t* panel(lv_obj_t* parent, int x, int y, int w, int h);            // tarjeta apagada con borde fino
void gradient(lv_obj_t* o, uint32_t left, uint32_t right);
// Fondo en diagonal con tramado: en 16 bits, un degradado grande sin el se ve a franjas
void softGradient(lv_obj_t* o, int w, int h, uint32_t from, uint32_t to, int radius);
// Un control: se elige con flechas, Tab o el raton y se activa con Intro o clic.
lv_obj_t* control(lv_obj_t* o, Fn f);
lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, const char* t, Fn f, const lv_image_dsc_t* i = nullptr, bool primary = false);
lv_obj_t* row(lv_obj_t* parent, int y, int w, const char* title, const char* value, Fn f, const lv_image_dsc_t* i = nullptr);  // fila de lista
void setRowValue(lv_obj_t* row, const char* value);
void enable(lv_obj_t* o, bool on);
lv_obj_t* bar(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color = c::Blue);  // valor de 0 a 1000
lv_obj_t* scroller(lv_obj_t* parent, int x, int y, int w, int h);         // zona con desplazamiento vertical
// Texto con degradado horizontal, como el titulo de la referencia
lv_obj_t* gradientText(lv_obj_t* parent, int x, int y, const char* t, const lv_font_t* f, uint32_t from, uint32_t to);
void activate(lv_obj_t* o);                                               // ejecuta la accion de un control
bool isControl(const lv_obj_t* o);
extern bool reducedMotion;
void anim(lv_obj_t* o, lv_anim_exec_xcb_t f, int from, int to, int ms, int delay = 0, lv_anim_path_cb_t path = lv_anim_path_ease_out);
}  // namespace sp::ui
