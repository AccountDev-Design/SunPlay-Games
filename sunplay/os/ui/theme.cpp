#include "os/ui/theme.h"
#include <algorithm>
#include <cstring>
#include <vector>
#include "os/base/thread.h"
namespace sp::ui {
bool reducedMotion = false;
struct Action {
  Fn f;
};
static lv_obj_t* plain(lv_obj_t* o) {
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  return o;
}
lv_obj_t* box(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = plain(lv_obj_create(p));
  lv_obj_set_pos(o, x, y), lv_obj_set_size(o, w, h);
  return o;
}
lv_obj_t* stack(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = box(p, x - 10, y - 10, w + 20, h + 20);
  lv_obj_set_style_pad_all(o, 10, 0);
  return o;
}
lv_obj_t* text(lv_obj_t* p, int x, int y, const char* t, const lv_font_t* f, uint32_t col) {
  lv_obj_t* o = lv_label_create(p);
  lv_label_set_text(o, t);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_style_text_font(o, f, 0), lv_obj_set_style_text_color(o, c::hex(col), 0);
  return o;
}
lv_obj_t* wrapped(lv_obj_t* p, int x, int y, int w, const char* t, const lv_font_t* f, uint32_t col) {
  lv_obj_t* o = text(p, x, y, t, f, col);
  lv_label_set_long_mode(o, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(o, w);
  lv_obj_set_style_text_line_space(o, 3, 0);
  return o;
}
lv_obj_t* icon(lv_obj_t* p, int x, int y, const lv_image_dsc_t* i, uint32_t col) {
  lv_obj_t* o = lv_image_create(p);
  lv_image_set_src(o, i);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_style_image_recolor(o, c::hex(col), 0), lv_obj_set_style_image_recolor_opa(o, LV_OPA_COVER, 0);
  return o;
}
void gradient(lv_obj_t* o, uint32_t a, uint32_t b) {
  lv_obj_set_style_bg_color(o, c::hex(a), 0), lv_obj_set_style_bg_grad_color(o, c::hex(b), 0), lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
}
void softGradient(lv_obj_t* o, int w, int h, uint32_t a, uint32_t b, int radius) {
  auto* px = (uint16_t*)bigAlloc((size_t)(w * h) * 2 + sizeof(lv_image_dsc_t), 64);
  if (!px) return gradient(o, a, b);
  auto* d = (lv_image_dsc_t*)(px + w * h);
  static const uint8_t B[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      int t = (x * 256 / w * 7 + y * 256 / h * 3) / 10;  // sobre todo de izquierda a derecha
      t = t * (512 - t) / 256;                           // el color fuerte se queda en la esquina
      const int k = B[(y & 3) * 4 + (x & 3)];
      auto ch = [&](int s) { return ((int)(a >> s & 255) * (256 - t) + (int)(b >> s & 255) * t) / 256; };
      const int r = std::min(255, ch(16) + k / 2), g = std::min(255, ch(8) + k / 4), l = std::min(255, ch(0) + k / 2);
      px[y * w + x] = (uint16_t)(r >> 3 << 11 | g >> 2 << 5 | l >> 3);
    }
  d->header.magic = LV_IMAGE_HEADER_MAGIC, d->header.cf = LV_COLOR_FORMAT_RGB565, d->header.w = (uint32_t)w & 0xFFFF, d->header.h = (uint32_t)h & 0xFFFF, d->header.stride = (uint32_t)(w * 2) & 0xFFFF;
  d->data = (const uint8_t*)px, d->data_size = (uint32_t)(w * h * 2);
  lv_obj_t* i = lv_image_create(o);
  lv_image_set_src(i, d);
  lv_obj_set_style_radius(i, radius, 0), lv_obj_set_style_clip_corner(i, true, 0);
  lv_obj_add_event_cb(i, [](lv_event_t* e) { memFree(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, px);
}
lv_obj_t* panel(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = box(p, x, y, w, h);
  lv_obj_set_style_radius(o, 10, 0);
  lv_obj_set_style_bg_color(o, c::hex(c::Card), 0), lv_obj_set_style_bg_opa(o, 215, 0);
  lv_obj_set_style_border_width(o, 1, 0), lv_obj_set_style_border_color(o, c::hex(c::Line), 0);
  return o;
}
static const lv_style_t* focusStyle() {  // borde cian con luz azul alrededor
  static lv_style_t s;
  static bool ready = false;
  if (!ready) {
    ready = true, lv_style_init(&s);
    lv_style_set_outline_color(&s, c::hex(0x74DBFF)), lv_style_set_outline_width(&s, 2), lv_style_set_outline_pad(&s, 0), lv_style_set_outline_opa(&s, LV_OPA_COVER);  // por fuera: no mueve el contenido
    lv_style_set_shadow_color(&s, c::hex(c::Glow)), lv_style_set_shadow_width(&s, 18), lv_style_set_shadow_opa(&s, 170);
  }
  return &s;
}
lv_obj_t* control(lv_obj_t* o, Fn f) {
  auto* a = new Action{std::move(f)};
  lv_obj_add_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_USER_1 | LV_OBJ_FLAG_SCROLL_ON_FOCUS));
  lv_obj_set_user_data(o, a);
  lv_obj_add_style(o, focusStyle(), LV_STATE_FOCUS_KEY);
  lv_obj_set_style_opa(o, 95, LV_STATE_DISABLED);
  lv_obj_add_event_cb(o, [](lv_event_t* e) { delete (Action*)lv_event_get_user_data(e); }, LV_EVENT_DELETE, a);
  lv_obj_add_event_cb(o, [](lv_event_t* e) { activate((lv_obj_t*)lv_event_get_current_target(e)); }, LV_EVENT_CLICKED, nullptr);
  return o;
}
bool isControl(const lv_obj_t* o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_USER_1); }
void activate(lv_obj_t* o) {
  auto* a = (Action*)lv_obj_get_user_data(o);
  if (!isControl(o) || !a || lv_obj_has_state(o, LV_STATE_DISABLED)) return;
  const Fn f = a->f;  // la accion puede borrar el propio control
  if (f) f();
}
void enable(lv_obj_t* o, bool on) { on ? lv_obj_remove_state(o, LV_STATE_DISABLED) : lv_obj_add_state(o, LV_STATE_DISABLED); }
lv_obj_t* button(lv_obj_t* p, int x, int y, int w, const char* t, Fn f, const lv_image_dsc_t* i, bool primary) {
  lv_obj_t* o = box(p, x, y, w, 34);
  lv_obj_set_style_radius(o, 9, 0);
  if (primary) gradient(o, 0x1590FF, 0x0A56E8);
  else {
    lv_obj_set_style_bg_color(o, c::hex(0x0D1730), 0), lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 1, 0), lv_obj_set_style_border_color(o, c::hex(0x26365C), 0);
  }
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW), lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(o, 7, 0);
  if (i) icon(o, 0, 0, i);
  text(o, 0, 0, t, f13);
  return control(o, std::move(f));
}
lv_obj_t* row(lv_obj_t* p, int y, int w, const char* t, const char* v, Fn f, const lv_image_dsc_t* i) {
  lv_obj_t* o = panel(p, 0, y, w, 38);
  if (i) icon(o, 13, 9, i, 0x8FB7FF);
  lv_obj_t* l = text(o, i ? 42 : 14, 10, t, f13);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_set_width(l, v ? w * 55 / 100 : w - (i ? 56 : 28));
  lv_obj_set_height(l, 18);
  if (v) {
    lv_obj_t* r = text(o, 0, 0, v, f12, c::Dim);
    lv_obj_align(r, LV_ALIGN_RIGHT_MID, -14, 0);
  }
  return f ? control(o, std::move(f)) : o;
}
void setRowValue(lv_obj_t* r, const char* v) {
  lv_obj_t* l = lv_obj_get_child(r, -1);
  if (strcmp(lv_label_get_text(l), v)) lv_label_set_text(l, v);
}
lv_obj_t* bar(lv_obj_t* p, int x, int y, int w, int h, uint32_t col) {
  lv_obj_t* o = plain(lv_bar_create(p));
  lv_obj_set_pos(o, x, y), lv_obj_set_size(o, w, h);
  lv_bar_set_range(o, 0, 1000);
  lv_obj_set_style_radius(o, h / 2, 0), lv_obj_set_style_bg_color(o, c::hex(0x16203A), 0), lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, h / 2, LV_PART_INDICATOR), lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(o, c::hex(col), LV_PART_INDICATOR);
  return o;
}
lv_obj_t* scroller(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = box(p, x, y, w, h);
  lv_obj_add_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(o, LV_DIR_VER), lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_width(o, 3, LV_PART_SCROLLBAR), lv_obj_set_style_radius(o, 2, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_color(o, c::hex(c::Blue), LV_PART_SCROLLBAR), lv_obj_set_style_bg_opa(o, 160, LV_PART_SCROLLBAR);
  return o;
}
lv_obj_t* gradientText(lv_obj_t* p, int x, int y, const char* t, const lv_font_t* f, uint32_t from, uint32_t to) {
  // Un lienzo del tamano del texto: se escribe en blanco y se tine columna a columna.
  lv_point_t s;
  lv_text_get_size(&s, t, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  lv_obj_t* o = lv_canvas_create(p);
  auto* px = (uint32_t*)bigAlloc((size_t)(s.x * s.y) * 4, 64);
  lv_obj_set_pos(o, x, y);
  if (!px) return o;
  lv_canvas_set_buffer(o, px, s.x, s.y, LV_COLOR_FORMAT_ARGB8888);
  lv_layer_t layer;
  lv_canvas_init_layer(o, &layer);
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.color = lv_color_white(), d.font = f, d.text = t;
  const lv_area_t a = {0, 0, s.x - 1, s.y - 1};
  lv_draw_label(&layer, &d, &a);
  lv_canvas_finish_layer(o, &layer);
  for (int i = 0; i < s.x; ++i) {
    uint32_t v = 0;
    for (int k = 0; k < 24; k += 8) v |= (((from >> k & 255) * (uint32_t)(s.x - i) + (to >> k & 255) * (uint32_t)i) / (uint32_t)s.x) << k;
    for (int j = 0; j < s.y; ++j) px[j * s.x + i] = (px[j * s.x + i] & 0xFF000000) | v;
  }
  lv_obj_add_event_cb(o, [](lv_event_t* e) { memFree(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, px);
  return o;
}
void anim(lv_obj_t* o, lv_anim_exec_xcb_t f, int from, int to, int ms, int delay, lv_anim_path_cb_t path) {
  if (reducedMotion) return f(o, to);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o), lv_anim_set_exec_cb(&a, f), lv_anim_set_values(&a, from, to), lv_anim_set_duration(&a, (uint32_t)ms), lv_anim_set_delay(&a, (uint32_t)delay), lv_anim_set_path_cb(&a, path);
  lv_anim_start(&a);
}
}  // namespace sp::ui
