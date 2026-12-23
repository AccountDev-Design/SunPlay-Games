// Nucleo de la interfaz: pantalla, mandos, navegacion, capas, avisos, arranque y juego en marcha.
#include "os/ui/ui.h"
#include <algorithm>
#include <cmath>
extern "C" {  // memoria de LVGL
void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
void* lv_malloc_core(size_t n) {
  auto* p = (size_t*)sp::bigAlloc(n + 16);
  return p ? *p = n, (char*)p + 16 : nullptr;
}
void lv_free_core(void* p) {
  if (p) sp::memFree((char*)p - 16);
}
void* lv_realloc_core(void* p, size_t n) {
  if (!p) return lv_malloc_core(n);
  void* q = lv_malloc_core(n);
  const size_t old = *(size_t*)((char*)p - 16);
  if (q) memcpy(q, p, old < n ? old : n), lv_free_core(p);
  return q;
}
void lv_mem_monitor_core(lv_mem_monitor_t*) {}
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}
namespace sp::ui {
constexpr int W = 800, H = 480;
constexpr auto kCaret = (lv_style_selector_t)LV_PART_CURSOR | (lv_style_selector_t)LV_STATE_FOCUSED;
void Ui::flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  Ui& u = *(Ui*)lv_display_get_user_data(d);
  if (!u.dirty_) u.sys.screen.wait(), u.dirty_ = true;  // la imagen anterior ya esta copiada: se puede retocar
  const int w = a->x2 - a->x1 + 1;
  for (int y = a->y1; y <= a->y2; ++y, px += w * 2) memcpy(u.canvas_ + y * W + a->x1, px, (size_t)w * 2);
  if (lv_display_flush_is_last(d)) u.sys.screen.show(u.canvas_, W, H), u.dirty_ = false, ++u.sys.frames;
  lv_display_flush_ready(d);
}
void Ui::drawBuffers(bool arena) {
  uint32_t n = 0;
  void* p = arena ? sys.hal.arena(n) : nullptr;
  if (p) lv_display_set_buffers(disp_, p, nullptr, n, LV_DISPLAY_RENDER_MODE_PARTIAL);
  else lv_display_set_buffers(disp_, small_, nullptr, W * 2 * 48, LV_DISPLAY_RENDER_MODE_PARTIAL);
}
bool Ui::begin() {
  canvas_ = (uint16_t*)bigAlloc(W * H * 2, 128), small_ = (uint8_t*)bigAlloc(W * 2 * 48, 128);
  if (!canvas_ || !small_) return false;
  lv_init();
  lv_tick_set_cb([] { return (uint32_t)(micros() / 1000); });
  sp_recursos_begin();
  disp_ = lv_display_create(W, H);
  lv_display_set_user_data(disp_, this), lv_display_set_flush_cb(disp_, flush);
  drawBuffers(true);
  root_ = lv_screen_active();
  lv_obj_remove_style_all(root_);
  lv_obj_set_style_bg_color(root_, lv_color_black(), 0), lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
  lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
  toasts_ = box(lv_layer_top(), 0, 0, W, H);
  cursor_ = box(lv_layer_top(), 400, 240, 20, 20);
  icon(cursor_, 1, 1, &img_ico_cursor_18, 0x000000), icon(cursor_, 0, 0, &img_ico_cursor_18);
  lv_obj_add_flag(cursor_, LV_OBJ_FLAG_HIDDEN);
  mouse_ = lv_indev_create();
  lv_indev_set_type(mouse_, LV_INDEV_TYPE_POINTER), lv_indev_set_mode(mouse_, LV_INDEV_MODE_EVENT), lv_indev_set_user_data(mouse_, this);
  lv_indev_set_read_cb(mouse_, [](lv_indev_t* d, lv_indev_data_t* o) {
    const Ui& u = *(Ui*)lv_indev_get_user_data(d);
    o->point = {u.px_, u.py_}, o->state = u.pressed_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
  layers_ = {root_};
  liveStack_.push_back({}), focusStack_.push_back(nullptr);
  bootScreen();
  return true;
}

// ---- Arranque: S, SUNPLAY, GAMES, luz azul y paso al menu ---------------------------------
static void opa(void* o, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)o, (lv_opa_t)v, 0); }
static void width(void* o, int32_t v) { lv_obj_set_width((lv_obj_t*)o, v); }
static void moveY(void* o, int32_t v) { lv_obj_set_y((lv_obj_t*)o, v); }
static void tint(void* o, int32_t v) { lv_obj_set_style_image_recolor_opa((lv_obj_t*)o, (lv_opa_t)v, 0); }
void Ui::bootScreen() {
  bootAt_ = micros();
  boot_ = box(root_, 0, 0, W, H);
  lv_obj_set_style_bg_color(boot_, lv_color_black(), 0), lv_obj_set_style_bg_opa(boot_, LV_OPA_COVER, 0);
  auto image = [&](lv_obj_t* p, const lv_image_dsc_t* i, int x, int y) {
    lv_obj_t* o = lv_image_create(p);
    lv_image_set_src(o, i);
    lv_obj_set_pos(o, x, y);
    return o;
  };
  lv_obj_t* halo = icon(boot_, 250, 92, &img_halo, 0x0A5BFF);  // resplandor detras del simbolo
  opa(halo, 110);
  lv_obj_t* s = image(boot_, &img_arranque_s, 316, 128);
  lv_obj_set_style_image_recolor(s, c::hex(0xBFEFFF), 0);
  lv_obj_t* clip = box(boot_, 200, 272, 400, 44);  // el rotulo se descubre de izquierda a derecha
  image(clip, &img_arranque_sunplay, 0, 0);
  lv_obj_t* g = image(boot_, &img_arranque_games, 212, 326);
  if (reducedMotion) return;
  opa(s, 0), width(clip, 0), opa(g, 0), opa(halo, 0);
  anim(s, opa, 0, 255, 650, 150), anim(s, moveY, 140, 128, 750, 150);
  anim(clip, width, 0, 400, 620, 750, lv_anim_path_ease_in_out);
  anim(g, opa, 0, 255, 450, 1300);
  anim(halo, opa, 0, 165, 750, 1400);
  anim(s, tint, 0, 110, 350, 1600);
  lv_anim_t a;  // y el destello se apaga
  lv_anim_init(&a);
  lv_anim_set_var(&a, s), lv_anim_set_exec_cb(&a, tint), lv_anim_set_values(&a, 110, 0), lv_anim_set_duration(&a, 450), lv_anim_set_delay(&a, 1950), lv_anim_set_early_apply(&a, false);
  lv_anim_start(&a);
}
void Ui::endBoot() {
  bootDone_ = true;
  back_ = lv_image_create(root_);
  lv_obj_move_to_index(back_, 0);
  head_ = box(root_, 0, 0, W, 66), body_ = box(root_, 0, 66, W, H - 66);
  go(Page::Home);
  lv_obj_move_foreground(boot_);
  if (!sys.bootReport.note.empty()) toast(sys.bootReport.gameCrashed || sys.bootReport.mode == Recovery::Mode::Safe ? 2 : 0, sys.bootReport.note);
  lv_obj_clean(boot_);
  if (sys.bootReport.mode == Recovery::Mode::Safe) {  // modo de recuperacion: sin Wi-Fi y en la pagina de sistema
    lv_obj_delete(boot_), boot_ = nullptr;
    page_ = Page::Settings, sub(L("Sistema", "System"), &Ui::systemPage);
    return inform(L("Modo de recuperación", "Recovery mode"), std::string(L("La consola ha fallado varias veces al arrancar, o lo has pedido tú. El Wi-Fi está apagado. Desde aquí puedes pasar el diagnóstico, volver a la versión anterior del sistema o restaurar los ajustes.", "The console failed to start several times, or you asked for this. Wi-Fi is off. From here you can run diagnostics, go back to the previous system version or restore the settings.")) + (sys.bootReport.note.empty() ? "" : "\n\n" + sys.bootReport.note));
  }
  // La pantalla negra se desvanece y deja ver el menu
  lv_obj_add_event_cb(boot_, [](lv_event_t* e) { ((Ui*)lv_event_get_user_data(e))->boot_ = nullptr; }, LV_EVENT_DELETE, this);
  if (const std::string id = sys.pendingGame(); !id.empty()) {  // se reinicio para dejarle memoria: directo al juego
    Game g;
    if (sys.library.find(id.c_str(), g) && g.state == Game::State::Ready) return lv_obj_delete(boot_), startGame(g);
  }
  if (reducedMotion) return lv_obj_delete(boot_);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, boot_), lv_anim_set_exec_cb(&a, [](void* o, int32_t v) { lv_obj_set_style_bg_opa((lv_obj_t*)o, (lv_opa_t)v, 0); });
  lv_anim_set_values(&a, 255, 0), lv_anim_set_duration(&a, 380);
  lv_anim_set_completed_cb(&a, [](lv_anim_t* x) { lv_obj_delete((lv_obj_t*)x->var); });
  lv_anim_start(&a);
}

// ---- Cabecera ------------------------------------------------------------------------------
void Ui::header() {
  lv_obj_clean(head_);
  lv_obj_t* logo = lv_image_create(head_);
  lv_image_set_src(logo, &img_logo), lv_obj_set_pos(logo, 27, 17);
  static const struct { Page p; const char *es, *en; const lv_image_dsc_t* i; int x, w; } T[] = {
      {Page::Home, "Inicio", "Home", &img_ico_inicio_18, 194, 78}, {Page::Library, "Biblioteca", "Library", &img_ico_mando_18, 280, 94}, {Page::Store, "Store", "Store", &img_ico_tienda_18, 381, 72},
      {Page::Storage, "Almacenamiento", "Storage", &img_ico_disco_18, 457, 131}, {Page::Settings, "Configuración", "Settings", &img_ico_ajustes_18, 591, 117}};
  for (const auto& t : T) {
    lv_obj_t* o = box(head_, t.x, 17, t.w, 30);
    const bool on = t.p == page_;
    lv_obj_set_style_radius(o, 15, 0);
    if (on) {
      gradient(o, 0x0A2A55, 0x0A2246);
      lv_obj_set_style_border_width(o, 1, 0), lv_obj_set_style_border_color(o, c::hex(0x3EA6FF), 0);
      lv_obj_set_style_shadow_color(o, c::hex(c::Blue), 0), lv_obj_set_style_shadow_width(o, 14, 0), lv_obj_set_style_shadow_opa(o, 110, 0);
      lv_obj_t* dot = box(head_, t.x + t.w / 2 - 2, 53, 5, 5);
      lv_obj_set_style_radius(dot, 3, 0), lv_obj_set_style_bg_color(dot, c::hex(c::Cyan), 0), lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    }
    icon(o, 9, 6, t.i), text(o, 31, 8, L(t.es, t.en), f12);
    control(o, [this, p = t.p] { sys.audio.play(Sound::Select), go(p); });
  }
  kbIcon_ = icon(head_, 706, 24, &img_ico_teclado_18, c::Dim), msIcon_ = icon(head_, 706, 24, &img_ico_raton_18, c::Dim), usbIcon_ = nullptr;
  wifiIcon_ = icon(head_, 734, 23, &img_ico_wifi_18), battery_ = text(head_, 700, 7, "", f12, c::Dim), clock_ = text(head_, 757, 24, "", f13);
  jobChip_ = box(head_, 650, 50, 130, 15);
  text(jobChip_, 0, 0, "", f12, c::Cyan);
  updateHeader();
}
void Ui::updateHeader() {
  const Monitor& m = sys.monitor;
  const bool kb = sys.input.keyboards() > 0, ms = sys.input.mice() > 0, net = sys.settings.wifiOn;
  const int t = sys.clockMinutes();
  auto show = [](lv_obj_t* o, bool on) { on ? lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN) : lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); };
  auto label = [](lv_obj_t* o, const char* s) {
    if (strcmp(lv_label_get_text(o), s)) lv_label_set_text(o, s);
  };
  Str<16> s;
  if (t >= 0) s.fmt("%d:%02d", t / 60, t % 60);
  label(clock_, s);
  int x = t >= 0 ? 733 : 760;  // de derecha a izquierda, solo lo que hay
  show(wifiIcon_, net);
  if (net) {
    const bool on = m.wifi.state == WifiState::Online;
    lv_image_set_src(wifiIcon_, on ? &img_ico_wifi_18 : &img_ico_sinwifi_18);
    lv_obj_set_style_image_recolor(wifiIcon_, c::hex(on ? c::Text : m.wifi.state == WifiState::Connecting ? c::Amber : c::Faint), 0);
    lv_obj_set_x(wifiIcon_, x), x -= 23;
  }
  show(msIcon_, ms), show(kbIcon_, kb && x > 704);
  if (ms) lv_obj_set_x(msIcon_, x), x -= 23;
  if (kb) lv_obj_set_x(kbIcon_, x);
  s = "";
  if (m.batteryMv > 0) s.fmt("%s %d.%02d V", L("Bat.", "Batt."), m.batteryMv / 1000, m.batteryMv / 10 % 100);
  label(battery_, s);
  Str<48> j;
  if (sys.working) j.fmt("%s %d %%", sys.job.step == JobState::Downloading ? L("Descargando", "Downloading") : L("Instalando", "Installing"), sys.job.percent());
  label(lv_obj_get_child(jobChip_, 0), j);
}

// ---- Paginas -------------------------------------------------------------------------------
void Ui::go(Page p) {
  while (layers_.size() > 1) popLayer();
  page_ = p, sub_ = nullptr;
  rebuild();
  const auto l = controls();
  // Al entrar, el primer control de la pagina; si no hay, el de la cabecera
  lv_obj_t* f = nullptr;
  for (lv_obj_t* o : l)
    if (!f && lv_obj_get_parent(o) != head_) f = o;
  setFocus(f ? f : l.empty() ? nullptr : l[0], false);
}
void Ui::sub(const char* title, void (Ui::*f)(lv_obj_t*)) {
  sub_ = f, subTitle_ = title;
  rebuild();
  const auto l = controls();  // 5 de la cabecera, el de volver y los de la pagina
  if (!l.empty()) setFocus(l[std::min<size_t>(6, l.size() - 1)], false);
}
void Ui::rebuild() {
  if (!bootDone_ || inGame_) return;
  // Se recuerda que control estaba elegido (orden dentro de la pagina) para volver a el
  int at = -1, i = 0;
  if (layers_.size() == 1 && focus_)
    for (lv_obj_t* o : controls()) {
      if (o == focus_) at = i;
      ++i;
    }
  int32_t scroll = 0;
  lv_obj_t* const s0 = lv_obj_get_child_count(body_) ? lv_obj_get_child(body_, -1) : nullptr;
  if (s0 && lv_obj_has_flag(s0, LV_OBJ_FLAG_SCROLLABLE)) scroll = lv_obj_get_scroll_y(s0);
  if (layers_.size() == 1) focus_ = nullptr;
  lv_image_set_src(back_, page_ == Page::Home ? &img_fondo_inicio : &img_fondo_menu);
  header();
  lv_obj_clean(body_);
  liveStack_[0] = {};
  if (layers_.size() == 1) live_ = {};
  Fn keep = live_;
  live_ = {};
  if (sub_) {
    lv_obj_t* b = button(body_, 28, 2, 34, "", [this] { sys.audio.play(Sound::Back), sub_ = nullptr, rebuild(), setFocus(controls().size() > 5 ? controls()[5] : nullptr); }, &img_ico_ant_18);
    lv_obj_set_style_pad_column(b, 0, 0);
    text(body_, 74, 6, subTitle_, f22);
    (this->*sub_)(body_);
  } else switch (page_) {
    case Page::Home: home(body_); break;
    case Page::Library: library(body_); break;
    case Page::Store: store(body_); break;
    case Page::Storage: storage(body_); break;
    case Page::Settings: settings(body_); break;
    case Page::None: break;
  }
  liveStack_[0] = live_;
  if (layers_.size() > 1) return (void)(live_ = keep);
  lv_obj_t* const s1 = lv_obj_get_child_count(body_) ? lv_obj_get_child(body_, -1) : nullptr;
  if (s1 && scroll && lv_obj_has_flag(s1, LV_OBJ_FLAG_SCROLLABLE)) lv_obj_update_layout(s1), lv_obj_scroll_to_y(s1, scroll, LV_ANIM_OFF);
  const auto l = controls();
  if (at >= 0 && !l.empty()) setFocus(l[(size_t)std::min(at, (int)l.size() - 1)], false);
}

// ---- Eleccion con teclado y raton ------------------------------------------------------------
std::vector<lv_obj_t*> Ui::controls() const {
  std::vector<lv_obj_t*> out;
  std::function<void(lv_obj_t*)> walk = [&](lv_obj_t* o) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    if (isControl(o) && !lv_obj_has_state(o, LV_STATE_DISABLED)) out.push_back(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i) walk(lv_obj_get_child(o, (int32_t)i));
  };
  if (layers_.size() > 1) walk(scope());
  else if (head_) walk(head_), walk(body_);
  return out;
}
void Ui::setFocus(lv_obj_t* o, bool scroll) {
  if (o == focus_) return;
  if (focus_) lv_obj_remove_state(focus_, LV_STATE_FOCUS_KEY);
  focus_ = o;
  if (!o) return;
  lv_obj_add_state(o, LV_STATE_FOCUS_KEY);
  if (scroll) lv_obj_scroll_to_view_recursive(o, reducedMotion ? LV_ANIM_OFF : LV_ANIM_ON);
}
void Ui::moveFocus(int dx, int dy) {
  const auto l = controls();
  if (l.empty()) return;
  if (!focus_) return setFocus(l[0]);
  lv_obj_update_layout(lv_obj_get_screen(focus_));
  lv_area_t a, b;
  lv_obj_get_coords(focus_, &a);
  lv_obj_t* best = nullptr;
  int score = INT32_MAX;
  for (lv_obj_t* o : l) {
    if (o == focus_) continue;
    lv_obj_get_coords(o, &b);
    // Distancia en la direccion pedida; lo que se solapa de lado gana a lo que esta en diagonal
    const int gap = dx > 0 ? b.x1 - a.x2 : dx < 0 ? a.x1 - b.x2 : dy > 0 ? b.y1 - a.y2 : a.y1 - b.y2;
    if (gap < -4) continue;
    const int side = (int)(dx ? std::max<int32_t>(0, std::max(b.y1 - a.y2, a.y1 - b.y2)) : std::max<int32_t>(0, std::max(b.x1 - a.x2, a.x1 - b.x2)));
    const int mid = dx ? abs((a.y1 + a.y2) - (b.y1 + b.y2)) / 2 : abs((a.x1 + a.x2) - (b.x1 + b.x2)) / 2;
    const int v = gap * 4 + side * 14 + mid;
    if (dx && side > 30) continue;  // en horizontal no se salta de fila
    if (v < score) score = v, best = o;
  }
  if (best) sys.audio.play(Sound::Move), setFocus(best);
}
void Ui::nextFocus(int step) {
  const auto l = controls();
  if (l.empty()) return;
  int i = 0;
  while (i < (int)l.size() && l[(size_t)i] != focus_) ++i;
  i = i == (int)l.size() ? 0 : (i + step + (int)l.size()) % (int)l.size();
  sys.audio.play(Sound::Move), setFocus(l[(size_t)i]);
}
const char* Ui::focusText() const {
  static std::string s;
  s.clear();
  std::function<void(const lv_obj_t*)> walk = [&](const lv_obj_t* o) {
    if (lv_obj_check_type(o, &lv_label_class) && s.empty()) s = lv_label_get_text(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i) walk(lv_obj_get_child(o, (int32_t)i));
  };
  if (focus_) walk(focus_);
  return s.c_str();
}
bool Ui::focusOn(const char* t) {
  lv_obj_t* const was = focus_;
  for (lv_obj_t* o : controls()) {
    setFocus(o);
    if (strstr(focusText(), t)) return true;
  }
  return setFocus(was), false;
}
void Ui::onKey(const KeyPress& k) {
  if (!k.down) {
    if (k.code == repeat_.code) repeat_.code = 0;
    return;
  }
  if (k.code < 0xE0) repeat_ = k, repeatAt_ = micros() + 420000;
  if (field_) {  // escribiendo
    switch (k.code) {
      case 0x2A: return lv_textarea_delete_char(field_);
      case 0x4C: return lv_textarea_delete_char_forward(field_);
      case 0x50: return lv_textarea_cursor_left(field_);
      case 0x4F: return lv_textarea_cursor_right(field_);
      case 0x4A: return lv_textarea_set_cursor_pos(field_, 0);
      case 0x4D: return lv_textarea_set_cursor_pos(field_, LV_TEXTAREA_CURSOR_LAST);
      case 0x28: case 0x58: lv_obj_send_event(field_, LV_EVENT_READY, nullptr); return;
      default:
        if (const char* t = keyText(k, !sys.profiles.active().english); *t) return lv_textarea_add_text(field_, t);
    }
  }
  switch (k.code) {
    case 0x52: return moveFocus(0, -1);
    case 0x51: return moveFocus(0, 1);
    case 0x50: return moveFocus(-1, 0);
    case 0x4F: return moveFocus(1, 0);
    case 0x2B: return nextFocus(k.shift ? -1 : 1);
    case 0x28: case 0x58: case 0x2C:
      repeat_.code = 0;
      if (focus_) activate(focus_);
      return;
    case 0x29: case 0x2A:
      repeat_.code = 0, sys.audio.play(Sound::Back);
      if (quick_ && layers_.size() == 2) {
        if (!lost_ && sys.host.state() == GameHost::State::Paused) leaveGame();
      } else if (layers_.size() > 1) popLayer();
      else if (sub_) sub_ = nullptr, rebuild();
      else if (page_ != Page::Home) go(Page::Home);
      return;
    case 0x4B: case 0x4E:  // Re Pag, Av Pag
      if (focus_)
        for (int i = 0; i < 5; ++i) moveFocus(0, k.code == 0x4B ? -1 : 1);
      return;
    case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E:  // F1..F5: secciones
      if (layers_.size() == 1) go((Page)(k.code - 0x3A));
      return;
  }
}
void Ui::pointer() {
  const auto p = sys.input.pointer();
  const uint64_t now = micros();
  if (p.moved && !p.touch) {
    if (lv_obj_has_flag(cursor_, LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(cursor_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(cursor_, p.x - 3, p.y - 1), cursorAt_ = now;
  } else if ((p.touch && p.moved) || now - cursorAt_ > 6000000)
    lv_obj_add_flag(cursor_, LV_OBJ_FLAG_HIDDEN);
  // Quien esta debajo: el control mas profundo de la capa superior que contiene el punto
  auto under = [&]() -> lv_obj_t* {
    lv_obj_t* hit = nullptr;
    for (lv_obj_t* o : controls()) {
      lv_area_t a, v;
      lv_obj_get_coords(o, &a);
      bool in = p.x >= a.x1 && p.x <= a.x2 && p.y >= a.y1 && p.y <= a.y2;
      for (lv_obj_t* q = lv_obj_get_parent(o); in && q; q = lv_obj_get_parent(q)) {  // recortado por la zona que se desplaza
        lv_obj_get_coords(q, &v);
        in = p.x >= v.x1 && p.x <= v.x2 && p.y >= v.y1 && p.y <= v.y2;
      }
      if (in) hit = o;
    }
    return hit;
  };
  if (p.moved) px_ = p.x, py_ = p.y;
  if (p.moved)
    if (lv_obj_t* o = under(); o && o != focus_) setFocus(o, false);
  if (p.wheel) {
    lv_obj_t* z = under();
    if (!z) z = focus_;
    while (z && !(lv_obj_has_flag(z, LV_OBJ_FLAG_SCROLLABLE) && lv_obj_get_scroll_bottom(z) + lv_obj_get_scroll_top(z) > 0)) z = lv_obj_get_parent(z);
    if (z) lv_obj_scroll_by_bounded(z, 0, p.wheel * 46, LV_ANIM_OFF);
  }
  // Pulsar, arrastrar y desplazar lo resuelve LVGL. Un clic corto dura al menos una lectura.
  pressed_ = p.left;
  lv_indev_read(mouse_);
  if (p.right && !right_) onKey({0x29, true, false, false, false, false}), repeat_.code = 0;
  right_ = p.right;
}

// ---- Capas, preguntas y avisos ---------------------------------------------------------------
lv_obj_t* Ui::pushLayer(bool dim) {
  liveStack_.back() = live_, focusStack_.back() = focus_;
  if (focus_) lv_obj_remove_state(focus_, LV_STATE_FOCUS_KEY);
  focus_ = nullptr, live_ = {}, field_ = nullptr;
  lv_obj_t* o = box(root_, 0, 0, W, H);
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);  // lo de debajo no recibe clics
  if (dim) lv_obj_set_style_bg_color(o, c::hex(0x01030A), 0), lv_obj_set_style_bg_opa(o, 185, 0);
  layers_.push_back(o), liveStack_.push_back({}), focusStack_.push_back(nullptr);
  return o;
}
void Ui::popLayer() {
  if (layers_.size() < 2) return;
  lv_obj_t* o = layers_.back();
  if (o == quick_) quick_ = nullptr;
  focus_ = nullptr, field_ = nullptr;
  lv_obj_delete(o);
  layers_.pop_back(), liveStack_.pop_back(), focusStack_.pop_back();
  live_ = liveStack_.back();
  // El control que estaba elegido puede haberse rehecho mientras tanto
  lv_obj_t* was = focusStack_.back();
  const auto l = controls();
  setFocus(std::find(l.begin(), l.end(), was) != l.end() ? was : l.empty() ? nullptr : l[layers_.size() == 1 ? std::min<size_t>(5, l.size() - 1) : 0], false);
}
lv_obj_t* Ui::dialog(int w, int h, const char* title) {
  lv_obj_t* l = pushLayer();
  lv_obj_t* o = panel(l, (W - w) / 2, (H - h) / 2, w, h);
  lv_obj_set_style_radius(o, 14, 0), lv_obj_set_style_bg_color(o, c::hex(c::Panel), 0), lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(o, c::hex(0x23407A), 0);
  lv_obj_set_style_shadow_color(o, c::hex(0x0A3E9E), 0), lv_obj_set_style_shadow_width(o, 26, 0), lv_obj_set_style_shadow_opa(o, 90, 0);
  lv_obj_t* t = text(o, 22, 18, title, f16);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT), lv_obj_set_size(t, w - 44, 22);
  return o;
}
void Ui::ask(const char* title, const char* body, const char* yes, Fn f, bool danger) {
  lv_obj_t* o = dialog(430, 190, title);
  wrapped(o, 22, 50, 386, body, f14);
  button(o, 22, 138, 186, L("Cancelar", "Cancel"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  lv_obj_t* y = button(o, 222, 138, 186, yes, [this, f] { sys.audio.play(Sound::Select), popLayer(), f(); }, nullptr, true);
  if (danger) gradient(y, 0xC93A4B, 0x8E1F33);
  setFocus(controls()[0]);
}
void Ui::inform(const char* title, const std::string& body) {
  lv_point_t s;
  lv_text_get_size(&s, body.c_str(), f14, 0, 3, 406, LV_TEXT_FLAG_NONE);
  const int h = std::clamp((int)s.y + 116, 160, 440);
  lv_obj_t* o = dialog(450, h, title);
  lv_obj_t* z = scroller(o, 22, 50, 414, h - 104);
  wrapped(z, 0, 0, 406, body.c_str(), f14);
  button(o, 150, h - 48, 150, L("Entendido", "OK"), [this] { sys.audio.play(Sound::Select), popLayer(); }, nullptr, true);
  setFocus(controls()[0]);
}
void Ui::prompt(const char* title, const char* value, bool secret, int max, std::function<void(const char*)> f) {
  const bool keys = sys.input.keyboards() == 0;  // sin teclado fisico, uno en pantalla
  lv_obj_t* o = dialog(keys ? 620 : 460, keys ? 366 : 176, title);
  const int w = keys ? 620 : 460;
  lv_obj_t* t = lv_textarea_create(o);
  lv_obj_remove_style_all(t);
  lv_obj_set_pos(t, 22, 52), lv_obj_set_size(t, w - 44, 38);
  lv_obj_set_style_radius(t, 8, 0), lv_obj_set_style_border_width(t, 1, 0), lv_obj_set_style_border_color(t, c::hex(0x3EA6FF), 0), lv_obj_set_style_bg_color(t, c::hex(0x030712), 0), lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
  lv_obj_set_style_text_font(t, f16, 0), lv_obj_set_style_text_color(t, c::hex(c::Text), 0), lv_obj_set_style_pad_hor(t, 12, 0), lv_obj_set_style_pad_top(t, 8, 0);
  lv_obj_set_style_border_width(t, 2, kCaret), lv_obj_set_style_border_side(t, LV_BORDER_SIDE_LEFT, kCaret), lv_obj_set_style_border_color(t, c::hex(c::Cyan), kCaret);
  lv_obj_set_style_anim_duration(t, 450, LV_PART_CURSOR);
  lv_textarea_set_one_line(t, true), lv_textarea_set_password_mode(t, secret), lv_textarea_set_max_length(t, (uint32_t)max), lv_textarea_set_text(t, value);
  lv_textarea_set_password_bullet(t, "*");
  lv_obj_add_state(t, LV_STATE_FOCUSED);
  auto done = [this, t, f] {
    const std::string v = lv_textarea_get_text(t);
    sys.audio.play(Sound::Select), popLayer(), f(v.c_str());
  };
  auto* ready = new Fn(done);
  lv_obj_add_event_cb(t, [](lv_event_t* e) { const Fn g = *(Fn*)lv_event_get_user_data(e); g(); }, LV_EVENT_READY, ready);
  lv_obj_add_event_cb(t, [](lv_event_t* e) { delete (Fn*)lv_event_get_user_data(e); }, LV_EVENT_DELETE, ready);
  if (keys) {
    lv_obj_t* k = lv_keyboard_create(o);
    lv_obj_set_align(k, LV_ALIGN_DEFAULT), lv_obj_set_pos(k, 14, 142), lv_obj_set_size(k, w - 28, 210);
    lv_obj_remove_style_all(k);
    lv_obj_set_style_pad_all(k, 2, 0), lv_obj_set_style_pad_gap(k, 5, 0);
    lv_obj_set_style_bg_color(k, c::hex(0x12203F), LV_PART_ITEMS), lv_obj_set_style_bg_opa(k, LV_OPA_COVER, LV_PART_ITEMS), lv_obj_set_style_radius(k, 6, LV_PART_ITEMS);
    lv_obj_set_style_text_color(k, c::hex(c::Text), LV_PART_ITEMS), lv_obj_set_style_text_font(k, &lv_font_montserrat_14, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(k, c::hex(c::Blue), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED);
    lv_keyboard_set_textarea(k, t);
  }
  button(o, w - 330, keys ? 100 : 124, 150, L("Cancelar", "Cancel"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  lv_obj_t* y = button(o, w - 172, keys ? 100 : 124, 150, L("Aceptar", "OK"), done, nullptr, true);
  setFocus(y), field_ = t;
}
void Ui::choose(const char* title, const std::vector<std::string>& op, int now, std::function<void(int)> f) {
  const int h = std::min(420, 76 + (int)op.size() * 44);
  lv_obj_t* o = dialog(400, h, title);
  lv_obj_t* z = scroller(o, 16, 52, 368, h - 64);
  lv_obj_set_style_pad_all(z, 4, 0);
  lv_obj_t* first = nullptr;
  for (size_t i = 0; i < op.size(); ++i) {
    lv_obj_t* r = row(z, (int)i * 44, 354, op[i].c_str(), (int)i == now ? L("Actual", "Current") : nullptr, [this, f, i] { sys.audio.play(Sound::Select), popLayer(), f((int)i); });
    if ((int)i == now || !first) first = r;
  }
  setFocus(first);
}
void Ui::toast(int level, const std::string& t) {
  static const uint32_t C[] = {c::Cyan, c::Green, c::Amber, c::Red};
  static const lv_image_dsc_t* const I[] = {&img_ico_info_18, &img_ico_ok_18, &img_ico_aviso_18, &img_ico_aviso_18};
  while (lv_obj_get_child_count(toasts_) > 2) lv_obj_delete(lv_obj_get_child(toasts_, 0));
  lv_obj_t* o = box(toasts_, 500, 74, 286, 44);
  lv_obj_set_style_radius(o, 10, 0), lv_obj_set_style_bg_color(o, c::hex(0x0B1530), 0), lv_obj_set_style_bg_opa(o, 245, 0);
  lv_obj_set_style_border_width(o, 1, 0), lv_obj_set_style_border_color(o, c::hex(C[level & 3]), 0), lv_obj_set_style_border_opa(o, 150, 0);
  icon(o, 12, 12, I[level & 3], C[level & 3]);
  lv_obj_t* l = wrapped(o, 40, 8, 234, t.c_str(), f12, c::Text);
  lv_obj_update_layout(o);
  const int h = std::max<int>(40, lv_obj_get_height(l) + 16);
  lv_obj_set_height(o, h), lv_obj_set_y(l, (h - lv_obj_get_height(l)) / 2);
  const int top = layers_.size() > 1 ? 8 : 74;  // con una ventana abierta, arriba del todo: no tapa sus botones
  int y = top;  // debajo del anterior
  for (uint32_t i = 0; i + 1 < lv_obj_get_child_count(toasts_); ++i) y = std::max(y, (int)(lv_obj_get_y(lv_obj_get_child(toasts_, (int32_t)i)) + lv_obj_get_height(lv_obj_get_child(toasts_, (int32_t)i)) + 8));
  if (y + h > (top == 8 ? 150 : H - 10)) y = top;
  lv_obj_set_y(o, y);
  anim(o, [](void* q, int32_t v) { lv_obj_set_x((lv_obj_t*)q, v); }, 800, 500, 260);
  lv_obj_delete_delayed(o, level >= 2 ? 6500 : 4200);
}

// ---- Avisos del sistema -----------------------------------------------------------------------
void Ui::onEvent(const Event& e) {
  switch (e.type) {
    case Ev::Note:
      if (e.a < 0) return inform(L("Diagnóstico", "Diagnostics"), e.text);
      if (bootDone_) toast(e.a, e.text);
      if (e.a) sys.audio.play(e.a == 1 ? Sound::Done : e.a == 3 ? Sound::Error : Sound::None);
      break;
    case Ev::DriveIn:
    case Ev::DriveOut:
      if (inGame_ && sys.host.uses(e.a) && e.type == Ev::DriveOut && e.a == sys.host.game().slot && !lost_) {
        lost_ = true;
        if (!quick_) quickMenu();
        else quickPage();
      }
      rebuild();
      break;
    case Ev::LibraryChanged:
    case Ev::PackagesChanged:
    case Ev::StoreChanged:
    case Ev::NetChanged:
      if (e.type == Ev::NetChanged && e.a == 1) {  // redes encontradas por la tarea de archivos
        auto* n = (std::vector<WifiNet>*)(uintptr_t)strtoull(e.text.c_str(), nullptr, 10);
        nets_ = std::move(*n), scanning_ = false;
        delete n;
      }
      reducedMotion = sys.profiles.active().reducedMotion;
      rebuild();
      break;
    case Ev::JobDone:
      if (e.a == 100) wantRestart_ = true;
      rebuild();
      break;
    case Ev::JobFailed: rebuild(); break;
    case Ev::QuickMenu:
      if (inGame_ && !quick_) quickMenu();
      break;
    case Ev::GameEnded: quitGame(); break;
    default: break;
  }
}

// ---- Una vuelta -------------------------------------------------------------------------------
void Ui::frame() {
  const uint64_t t0 = micros();
  sys.tick();
  Event e;
  while (sys.takeEvent(e)) onEvent(e);
  if (inGame_ && !quick_) {  // manda el juego: aqui no se dibuja nada
    KeyPress k;
    while (sys.input.key(k)) {}
    return sleepMs(8);
  }
  if (!bootDone_ && sys.drivesReady && t0 - bootAt_ > (reducedMotion ? 900000u : 2600000u)) endBoot();
  if (!bootDone_ && t0 - bootAt_ > 9000000) endBoot();  // una unidad que no contesta no deja la consola en el logotipo
  KeyPress k;
  while (sys.input.key(k))
    if (bootDone_) onKey(k);
  if (repeat_.code && micros() > repeatAt_ && bootDone_) {
    const KeyPress r = repeat_;
    onKey(r), repeatAt_ = micros() + 70000;
  }
  if (bootDone_) pointer();
  if (bootDone_ && t0 - liveAt_ > 250000) {
    liveAt_ = t0;
    if (!inGame_) updateHeader();
    if (live_) {
      const Fn f = live_;
      f();
    }
  }
  const uint32_t wait = lv_timer_handler();
  const uint64_t used = (micros() - t0) / 1000;
  const uint32_t rest = std::min<uint32_t>(wait, 16);
  sleepMs(used >= rest ? 1 : rest - (uint32_t)used);
}
}  // namespace sp::ui
