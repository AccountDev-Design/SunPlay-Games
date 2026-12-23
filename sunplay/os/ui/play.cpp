// El juego en marcha: lanzarlo, SunPlay Quick Menu, unidad desconectada y vuelta al menu.
#include <algorithm>
#include "os/ui/ui.h"
namespace sp::ui {
constexpr int W = 800, H = 480;
#define CLICK sys.audio.play(Sound::Select)
void Ui::startGame(const Game& g) {
  if (sys.working) return inform(g.man.name, L("Espera a que termine la instalación en curso.", "Wait for the current install to finish."));
  // Pantalla de carga con la portada; se dibuja antes de ceder la memoria al juego
  lv_obj_t* l = pushLayer(false);
  lv_obj_set_style_bg_color(l, lv_color_black(), 0), lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  const Art* a = art(g);
  if (a) picture(l, 250, 110, 300, 168, &a->cover, 12);
  lv_obj_align(text(l, 0, 0, g.man.name, f22), LV_ALIGN_TOP_MID, 0, 300);
  lv_obj_align(text(l, 0, 0, L("Preparando el juego...", "Getting the game ready..."), f13, c::Dim), LV_ALIGN_TOP_MID, 0, 334);
  lv_obj_align(text(l, 0, 0, L("Ctrl + Mayús + Esc abre el menú de SunPlay", "Ctrl + Shift + Esc opens the SunPlay menu"), f12, c::Faint), LV_ALIGN_BOTTOM_MID, 0, -18);
  lv_obj_add_flag(cursor_, LV_OBJ_FLAG_HIDDEN), lv_obj_clean(toasts_);
  lv_refr_now(disp_);
  sys.screen.wait();
  drawBuffers(false);
  const std::string e = sys.play(g);
  if (!e.empty()) {
    drawBuffers(true), popLayer(), sys.audio.play(Sound::Error);
    return inform(L("No se puede abrir el juego", "The game cannot be opened"), e);
  }
  inGame_ = true, lost_ = false, warned_ = 0;
}
void Ui::leaveGame() {  // cierra el menu rapido y sigue jugando
  CLICK;
  while (layers_.size() > 1 && quick_) popLayer();
  lv_obj_add_flag(cursor_, LV_OBJ_FLAG_HIDDEN), lv_obj_clean(toasts_);
  lost_ = false;
  sys.screen.wait();
  sys.host.resume();
}
void Ui::quickMenu() {
  sys.host.pause();
  // El juego se para al terminar su imagen. Si tarda (esta cargando), el menu sale igual, sin fondo.
  for (int i = 0; i < 90 && sys.host.state() == GameHost::State::Pausing; ++i) sleepMs(10);
  if (!sys.host.active() || sys.host.state() == GameHost::State::Ended) return;
  while (layers_.size() > 1) popLayer();
  lv_obj_t* l = pushLayer(false);
  quick_ = l;
  lv_obj_set_style_bg_color(l, lv_color_black(), 0), lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  int w, h;
  const uint16_t* f = sys.host.frozen(w, h);
  if (!backdrop_) backdrop_ = (uint16_t*)bigAlloc((size_t)(W * H) * 2, 64);
  if (f && backdrop_) {  // la ultima imagen del juego, ampliada y oscurecida
    const int z = std::min(W * 256 / w, H * 256 / h), iw = w * z / 256, ih = h * z / 256, ox = (W - iw) / 2, oy = (H - ih) / 2;
    memset(backdrop_, 0, (size_t)(W * H) * 2);
    for (int y = 0; y < ih; ++y) {
      const uint16_t* s = f + y * 256 / z * w;
      uint16_t* d = backdrop_ + (y + oy) * W + ox;
      for (int x = 0; x < iw; ++x) d[x] = (uint16_t)(s[x * 256 / z] >> 2 & 0x39E7);
    }
    backImg_.header.magic = LV_IMAGE_HEADER_MAGIC, backImg_.header.cf = LV_COLOR_FORMAT_RGB565, backImg_.header.w = W, backImg_.header.h = H, backImg_.header.stride = W * 2;
    backImg_.data = (const uint8_t*)backdrop_, backImg_.data_size = W * H * 2;
    lv_obj_t* i = lv_image_create(l);
    lv_image_set_src(i, &backImg_);
  }
  sys.audio.play(Sound::Select);
  quickPage();
}
void Ui::quickPage() {
  if (!quick_) return;
  while (layers_.size() > 2) popLayer();
  focus_ = nullptr;
  if (lv_obj_get_child_count(quick_) && lv_obj_check_type(lv_obj_get_child(quick_, 0), &lv_image_class))
    while (lv_obj_get_child_count(quick_) > 1) lv_obj_delete(lv_obj_get_child(quick_, -1));
  else lv_obj_clean(quick_);
  if (lost_) return driveLostPage();
  const Game& g = sys.host.game();
  lv_obj_t* o = panel(quick_, 26, 26, 330, 428);
  lv_obj_set_style_bg_color(o, c::hex(c::Panel), 0), lv_obj_set_style_bg_opa(o, 240, 0), lv_obj_set_style_radius(o, 16, 0);
  lv_obj_t* logo = lv_image_create(o);
  lv_image_set_src(logo, &img_logo), lv_obj_set_pos(logo, 20, 16);
  text(o, 20, 60, g.man.name, f16);
  lv_obj_t* st = text(o, 20, 82, "", f12, c::Dim);
  lv_obj_t* z = stack(o, 16, 104, 298, 318);
  row(z, 0, 298, L("Continuar jugando", "Continue"), nullptr, [this] { leaveGame(); }, &img_ico_jugar_18);
  lv_obj_t* sv = row(z, 43, 298, L("Guardar partida", "Save game"), nullptr, [this] { CLICK, saveGame({}); }, &img_ico_guardar_18);
  lv_obj_t* v = panel(z, 0, 86, 298, 38);
  icon(v, 13, 9, &img_ico_volumen_18, 0x8FB7FF), text(v, 42, 10, L("Volumen", "Volume"), f13);
  lv_obj_t* vt = text(v, 176, 10, "", f12, c::Dim);
  lv_obj_set_width(vt, 50), lv_obj_set_style_text_align(vt, LV_TEXT_ALIGN_CENTER, 0);
  auto vol = [this, vt](int d) {
    Profile& p = sys.profiles.active();
    p.volume = std::clamp(p.volume + d, 0, 100);
    if (d) sys.profileChanged(), sys.audio.play(Sound::Move);
    lv_label_set_text(vt, format("%d %%", p.volume).c_str());
  };
  for (int k = 0; k < 2; ++k) {
    lv_obj_t* q = box(v, k ? 234 : 140, 4, 34, 28);
    lv_obj_set_style_radius(q, 7, 0), lv_obj_set_style_bg_color(q, c::hex(0x12203F), 0), lv_obj_set_style_bg_opa(q, LV_OPA_COVER, 0);
    lv_obj_center(text(q, 0, 0, k ? "+" : "-", f16)), control(q, [vol, k] { vol(k ? 5 : -5); });
  }
  vol(0);
  lv_obj_t* br = panel(z, 0, 129, 298, 38);
  icon(br, 13, 9, &img_ico_brillo_18, 0x8FB7FF), text(br, 42, 10, L("Brillo", "Brightness"), f13);
  lv_obj_t* bt = text(br, 176, 10, format("%d %%", sys.settings.brightness).c_str(), f12, c::Dim);
  lv_obj_set_width(bt, 50), lv_obj_set_style_text_align(bt, LV_TEXT_ALIGN_CENTER, 0);
  for (int k = 0; k < 2; ++k) {
    lv_obj_t* q = box(br, k ? 234 : 140, 4, 34, 28);
    lv_obj_set_style_radius(q, 7, 0), lv_obj_set_style_bg_color(q, c::hex(0x12203F), 0), lv_obj_set_style_bg_opa(q, LV_OPA_COVER, 0);
    lv_obj_center(text(q, 0, 0, k ? "+" : "-", f16));
    control(q, [this, bt, k] { sys.audio.play(Sound::Move), sys.settings.brightness = std::clamp(sys.settings.brightness + (k ? 10 : -10), 10, 100), sys.settingsChanged(), lv_label_set_text(bt, format("%d %%", sys.settings.brightness).c_str()); });
  }
  row(z, 172, 298, L("Configuración", "Settings"), nullptr, [this] {
    CLICK;
    std::vector<std::string> n = {format(L("Sonidos de la interfaz: %s", "Interface sounds: %s"), sys.profiles.active().sounds ? L("sí", "on") : "no"), format(L("Reducir animaciones: %s", "Reduce motion: %s"), sys.profiles.active().reducedMotion ? L("sí", "on") : "no"), format(L("Velocidad del puntero: %d", "Pointer speed: %d"), sys.profiles.active().mouseSpeed)};
    choose(L("Configuración", "Settings"), n, -1, [this](int k) {
      Profile& p = sys.profiles.active();
      if (k == 0) p.sounds = !p.sounds;
      if (k == 1) p.reducedMotion = reducedMotion = !p.reducedMotion;
      if (k == 2) p.mouseSpeed = p.mouseSpeed % 10 + 1;
      sys.profileChanged();
    });
  }, &img_ico_ajustes_18);
  row(z, 215, 298, L("Información del juego", "Game information"), nullptr, [this] {
    CLICK;
    const Game& q = sys.host.game();
    const auto u = sys.host.usage();
    int vw, vh;
    sys.host.frozen(vw, vh);
    const uint32_t s = sys.host.playedSeconds();
    inform(q.man.name, format(L("Versión %s, de %s\nInstalado en %s (%s)\nImagen: %d x %d, ampliada a la pantalla\nTiempo de esta partida: %u:%02u\nMemoria del juego: %u MB y %u KB internos\n\nWi-Fi en pausa mientras juegas.", "Version %s, by %s\nInstalled on %s (%s)\nImage: %d x %d, scaled to the screen\nTime this session: %u:%02u\nGame memory: %u MB and %u KB internal\n\nWi-Fi is paused while you play."),
                                (const char*)q.man.version, (const char*)q.man.developer, (const char*)q.drive, sizeText(q.bytes).c_str(), vw, vh, (unsigned)(s / 60), (unsigned)(s % 60), (unsigned)(u.big >> 20), (unsigned)(u.fast >> 10)));
  }, &img_ico_info_18);
  row(z, 258, 298, L("Salir al menú principal", "Quit to main menu"), nullptr, [this] {
    CLICK;
    lv_obj_t* d = dialog(450, 190, L("Salir del juego", "Quit game"));
    wrapped(d, 22, 50, 406, L("¿Quieres guardar la partida antes de salir?", "Do you want to save before you quit?"), f14);
    button(d, 22, 138, 126, L("Cancelar", "Cancel"), [this] { sys.audio.play(Sound::Back), popLayer(); });
    button(d, 158, 138, 126, L("No guardar", "Don't save"), [this] { CLICK, popLayer(), sys.host.quit(); });
    lv_obj_t* y = button(d, 294, 138, 134, L("Guardar y salir", "Save and quit"), [this] { CLICK, popLayer(), saveGame([this] { sys.host.quit(); }); }, nullptr, true);
    setFocus(y);
  }, &img_ico_energia_18);
  live_ = [this, st, sv] {
    const auto s = sys.host.state();
    lv_label_set_text(st, s == GameHost::State::Paused ? L("En pausa", "Paused") : s == GameHost::State::Saving ? L("Guardando...", "Saving...") : s == GameHost::State::Quitting ? L("Cerrando el juego...", "Closing the game...") : L("Esperando al juego...", "Waiting for the game..."));
    enable(sv, s == GameHost::State::Paused);
    if (sys.host.stuck() && !warned_) {
      warned_ = 1;
      ask(L("El juego no responde", "The game is not responding"), L("La única forma segura de cerrarlo es reiniciar la consola. Lo que no se haya guardado se perderá.", "The only safe way to close it is to restart the console. Anything not saved will be lost."), L("Reiniciar", "Restart"), [this] { Recovery::gameEnded(sys.hal), sys.restart(); }, true);
    }
  };
  setFocus(controls()[0], false);
}
void Ui::saveGame(Fn then) {
  if (!sys.host.save()) return toast(2, L("El juego todavía no está en pausa.", "The game is not paused yet."));
  const Fn before = live_;
  live_ = [this, before, then] {
    if (before) before();
    if (sys.host.state() != GameHost::State::Paused) return;
    live_ = before;
    const int r = sys.host.saveResult();
    if (r == SP_OK) toast(1, L("Partida guardada.", "Game saved.")), sys.audio.play(Sound::Done);
    else if (r == SP_ERR_BUSY) toast(2, L("El juego no deja guardar en este momento.", "The game does not allow saving right now."));
    else if (r == SP_ERR_NOTHING) toast(0, L("Ahora mismo no hay nada que guardar.", "There is nothing to save right now."));
    else toast(3, L("No se ha podido guardar la partida.", "The game could not be saved.")), sys.audio.play(Sound::Error);
    if (then && (r == SP_OK || r == SP_ERR_NOTHING)) then();
  };
}
void Ui::driveLostPage() {
  const Game& g = sys.host.game();
  lv_obj_t* o = panel(quick_, 150, 78, 500, 324);
  lv_obj_set_style_bg_color(o, c::hex(c::Panel), 0), lv_obj_set_style_bg_opa(o, 245, 0), lv_obj_set_style_radius(o, 16, 0), lv_obj_set_style_border_color(o, c::hex(c::Amber), 0);
  icon(o, 24, 22, &img_ico_aviso_34, c::Amber);
  text(o, 74, 20, L("Se ha desconectado la unidad", "The drive was disconnected"), f16);
  wrapped(o, 74, 44, 400, format(L("%s está en %s. Vuelve a conectarla para seguir.", "%s is on %s. Connect it again to continue."), (const char*)g.man.name, (const char*)g.drive).c_str(), f12);
  lv_obj_t* st = text(o, 74, 82, "", f13, c::Amber);
  lv_obj_t* z = stack(o, 24, 108, 452, 210);
  auto retry = [this, st] {
    const Game& q = sys.host.game();
    if (!sys.vols.at(q.slot).ready()) return lv_label_set_text(st, L("Todavía no se detecta la unidad.", "The drive is not detected yet."));
    const std::string w = sys.library.verify(q, false);
    if (!w.empty()) return lv_label_set_text(st, format(L("Faltan archivos en la unidad: %s", "Files are missing on the drive: %s"), w.c_str()).c_str());
    lost_ = false, quickPage(), toast(1, L("Unidad recuperada. Ya puedes continuar.", "Drive is back. You can continue."));
  };
  row(z, 0, 452, L("Reconectar la unidad e intentarlo otra vez", "Reconnect the drive and try again"), nullptr, [this, retry] { CLICK, retry(); }, &img_ico_girar_18);
  lv_obj_t* sv = row(z, 44, 452, L("Guardar el progreso", "Save progress"), "", [this] { CLICK, saveGame({}); }, &img_ico_guardar_18);
  row(z, 88, 452, L("Salir al menú principal", "Quit to main menu"), nullptr, [this] { CLICK, sys.host.quit(); }, &img_ico_energia_18);
  wrapped(z, 2, 140, 440, L("Lo que ya estaba guardado sigue en su sitio. Lo que no se llegó a guardar antes de desconectarla no se puede recuperar.", "What was already saved is safe. Anything that was not saved before unplugging cannot be recovered."), f12, c::Faint);
  live_ = [this, st, sv, retry] {
    const bool canSave = sys.host.state() == GameHost::State::Paused && (sys.settings.savesOn == 0 || sys.vols.at(sys.host.game().slot).ready());
    enable(sv, canSave);
    if (sys.host.state() == GameHost::State::Quitting) return lv_label_set_text(st, L("Cerrando el juego...", "Closing the game..."));
    if (sys.vols.at(sys.host.game().slot).ready()) return retry();  // la misma unidad ha vuelto: se comprueba sola
    lv_label_set_text(st, L("Esperando la unidad...", "Waiting for the drive..."));
    if (sys.host.stuck() && !warned_) {
      warned_ = 1;
      ask(L("El juego no responde", "The game is not responding"), L("Reinicia la consola para volver al menú. Tus partidas guardadas no se tocan.", "Restart the console to get back to the menu. Your saves are safe."), L("Reiniciar", "Restart"), [this] { Recovery::gameEnded(sys.hal), sys.restart(); }, true);
    }
  };
  setFocus(controls()[0], false);
}
void Ui::quitGame() {  // el juego ya ha terminado: recoger y volver al menu
  if (!inGame_) return;
  while (layers_.size() > 1) popLayer();
  quick_ = nullptr;
  const bool ok = sys.gameClosed();
  inGame_ = false, lost_ = false;
  drawBuffers(ok);
  memFree(backdrop_), backdrop_ = nullptr;
  bootDone_ = true;
  go(Page::Home);
  lv_obj_invalidate(root_);
  if (!ok) ask(L("Hay que reiniciar", "A restart is needed"), L("El juego ha dejado tareas abiertas. Reinicia la consola antes de abrir otro.", "The game left tasks running. Restart the console before opening another one."), L("Reiniciar", "Restart"), [this] { Recovery::gameEnded(sys.hal), sys.restart(); });
}
}  // namespace sp::ui
