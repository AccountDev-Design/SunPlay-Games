// Ajustes y sus subpaginas.
#include <algorithm>
#include <ctime>
#include "os/ui/ui.h"
namespace sp::ui {
static const char* trustText(Trust t) { return t == Trust::Official ? L("Oficial", "Official") : t == Trust::Unknown ? L("Firmado por otro autor", "Signed by another author") : L("Sin firmar", "Unsigned"); }
#define CLICK sys.audio.play(Sound::Select)
void Ui::stepper(lv_obj_t* p, int y, const char* title, std::function<std::string()> value, std::function<void(int)> change) {
  lv_obj_t* o = panel(p, 8, y, 736, 44);
  text(o, 14, 13, title, f13);
  lv_obj_t* v = text(o, 520, 13, value().c_str(), f13, 0x9CC2FF);
  lv_obj_set_width(v, 130), lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
  auto key = [&](int x, const char* t, int d) {
    lv_obj_t* k = box(o, x, 5, 40, 32);
    lv_obj_set_style_radius(k, 8, 0), lv_obj_set_style_bg_color(k, c::hex(0x12203F), 0), lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
    lv_obj_center(text(k, 0, 0, t, f16));
    control(k, [this, v, value, change, d] { sys.audio.play(Sound::Move), change(d), lv_label_set_text(v, value().c_str()); });
  };
  key(474, "-", -1), key(656, "+", 1);
}
void Ui::toggle(lv_obj_t* p, int y, const char* title, bool on, std::function<void(bool)> change) {
  lv_obj_t* o = panel(p, 8, y, 736, 44);
  text(o, 14, 13, title, f13);
  lv_obj_t* s = box(o, 676, 11, 40, 20);
  lv_obj_set_style_radius(s, 10, 0), lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_t* d = box(s, 0, 2, 16, 16);
  lv_obj_set_style_radius(d, 8, 0), lv_obj_set_style_bg_color(d, lv_color_white(), 0), lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  auto paint = [s, d](bool v) { lv_obj_set_style_bg_color(s, c::hex(v ? c::Blue : 0x2A3552), 0), lv_obj_set_x(d, v ? 22 : 2); };
  paint(on);
  auto* now = new bool(on);
  lv_obj_add_event_cb(o, [](lv_event_t* e) { delete (bool*)lv_event_get_user_data(e); }, LV_EVENT_DELETE, now);
  control(o, [this, now, paint, change] { CLICK, *now = !*now, paint(*now), change(*now); });
}
void Ui::settings(lv_obj_t* b) {
  text(b, 28, 4, L("Configuración", "Settings"), f22);
  const Profile& p = sys.profiles.active();
  const Monitor& m = sys.monitor;
  const std::string net = !sys.settings.wifiOn ? L("Wi-Fi apagado", "Wi-Fi off") : m.wifi.state == WifiState::Online ? (const char*)m.wifi.ssid : L("Sin conexión", "Not connected");
  const int t = sys.clockMinutes();
  struct Tile { const lv_image_dsc_t* i; const char* title; std::string sub; void (Ui::*page)(lv_obj_t*); };
  const Tile T[] = {
      {&img_ico_pantalla_34, L("Pantalla", "Display"), "800 x 480", &Ui::displayPage},
      {&img_ico_volumen_34, L("Sonido", "Sound"), format(L("Volumen %d %%", "Volume %d %%"), p.volume), &Ui::soundPage},
      {&img_ico_teclado_34, L("Teclado y ratón", "Keyboard & mouse"), sys.input.keyboards() + sys.input.mice() ? L("Conectados", "Connected") : L("Sin conectar", "Not connected"), &Ui::inputPage},
      {&img_ico_wifi_34, L("Red", "Network"), net, &Ui::wifiPage},
      {&img_ico_perfil_34, L("Perfiles", "Profiles"), (const char*)p.name, &Ui::profilesPage},
      {&img_ico_mando_34, L("Juegos", "Games"), L("Resolución y partidas", "Resolution and saves"), &Ui::gamesPage},
      {&img_ico_reloj_34, L("Fecha y hora", "Date & time"), t < 0 ? std::string(L("Sin ajustar", "Not set")) : format("%d:%02d", t / 60, t % 60), &Ui::timePage},
      {&img_ico_idioma_34, L("Idioma", "Language"), L("Español", "English"), nullptr},
      {&img_ico_girar_34, L("Actualizaciones", "Updates"), std::string("SunPlay OS ") + kOsVersion, &Ui::updatePage},
      {&img_ico_info_34, L("Sistema", "System"), L("Información y estado", "Information and status"), &Ui::systemPage},
      {&img_ico_aviso_34, L("Avisos", "Notifications"), format(L("%d recientes", "%d recent"), (int)sys.notices().size()), &Ui::noticesPage},
      {&img_ico_energia_34, L("Energía", "Power"), L("Reiniciar o apagar", "Restart or shut down"), &Ui::powerPage}};
  int i = 0;
  for (const Tile& q : T) {
    lv_obj_t* o = panel(b, 28 + i % 4 * 188, 46 + i / 4 * 120, 180, 110);
    icon(o, 15, 14, q.i, 0x7DB6FF);
    text(o, 15, 58, q.title, f14);
    lv_obj_t* l = text(o, 15, 79, q.sub.c_str(), f12, c::Dim);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT), lv_obj_set_size(l, 152, 17);
    control(o, [this, page = q.page, title = std::string(q.title)] {
      CLICK;
      if (page) return sub(title.c_str(), page);
      choose("Idioma / Language", {"Español", "English"}, sys.profiles.active().english, [this](int k) { sys.profiles.active().english = k == 1, sys.profileChanged(), rebuild(); });
    });
    ++i;
  }
}
void Ui::displayPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  stepper(z, 6, L("Brillo", "Brightness"), [this] { return format("%d %%", sys.settings.brightness); }, [this](int d) { sys.settings.brightness = std::clamp(sys.settings.brightness + d * 10, 10, 100), sys.settingsChanged(); });
  toggle(z, 56, L("Reducir animaciones", "Reduce motion"), sys.profiles.active().reducedMotion, [this](bool v) { sys.profiles.active().reducedMotion = reducedMotion = v, sys.profileChanged(); });
  lv_obj_set_x(row(z, 106, 736, L("Resolución de SunPlay OS", "SunPlay OS resolution"), "800 x 480", nullptr), 8);
  wrapped(z, 14, 156, 720, L("El panel es de 480 x 800 en vertical; el sistema lo gira por hardware. Cada juego conserva su propia resolución y el sistema la amplía a la pantalla (se elige en Juegos).", "The panel is a 480 x 800 portrait one; the system rotates it in hardware. Each game keeps its own resolution and the system scales it up (see Games)."), f12, c::Faint);
}
void Ui::soundPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  stepper(z, 6, L("Volumen general", "Master volume"), [this] { return format("%d %%", sys.profiles.active().volume); }, [this](int d) { sys.profiles.active().volume = std::clamp(sys.profiles.active().volume + d * 5, 0, 100), sys.profileChanged(), sys.audio.play(Sound::Select); });
  toggle(z, 56, L("Sonidos de la interfaz", "Interface sounds"), sys.profiles.active().sounds, [this](bool v) { sys.profiles.active().sounds = v, sys.profileChanged(); });
  lv_obj_set_x(row(z, 106, 736, L("Probar el altavoz", "Test the speaker"), nullptr, [this] { sys.audio.play(Sound::Boot); }, &img_ico_volumen_18), 8);
}
void Ui::inputPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  lv_obj_t *k = row(z, 6, 736, L("Teclado", "Keyboard"), "", nullptr, &img_ico_teclado_18), *m = row(z, 50, 736, L("Ratón", "Mouse"), "", nullptr, &img_ico_raton_18), *t = row(z, 94, 736, L("Última tecla", "Last key"), "", nullptr), *h = row(z, 138, 736, L("Puertos del concentrador", "Hub ports"), "", nullptr, &img_ico_usb_18);
  for (lv_obj_t* o : {k, m, t, h}) lv_obj_set_x(o, 8);
  live_ = [this, k, m, t, h] {
    const UsbStatus& u = sys.monitor.usb;
    setRowValue(k, sys.input.keyboards() ? u.keyboard.empty() ? L("Conectado", "Connected") : (const char*)u.keyboard : L("Sin conectar", "Not connected"));
    setRowValue(m, sys.input.mice() ? u.mouse.empty() ? L("Conectado", "Connected") : (const char*)u.mouse : L("Sin conectar", "Not connected"));
    setRowValue(t, format("0x%02X  ·  %u %s", sys.input.lastKey(), (unsigned)sys.input.reports(), L("informes", "reports")).c_str());
    setRowValue(h, u.ports.empty() ? L("Sin concentrador", "No hub") : (const char*)u.ports);
  };
  live_();
  stepper(z, 182, L("Velocidad del puntero", "Pointer speed"), [this] { return format("%d", sys.profiles.active().mouseSpeed); }, [this](int d) { sys.profiles.active().mouseSpeed = std::clamp(sys.profiles.active().mouseSpeed + d, 1, 10), sys.profileChanged(); });
  toggle(z, 232, L("Modo concentrador (mandos y discos juntos, a 12 Mbit/s)", "Hub mode (controllers and drives together, at 12 Mbit/s)"), sys.monitor.usb.hubMode, [this](bool v) {
    ask(L("Modo USB", "USB mode"), L("La consola se reiniciará para aplicar el cambio.", "The console will restart to apply the change."), L("Reiniciar", "Restart"), [this, v] { sys.hal.setHubMode(v), sys.restart(); });
  });
  wrapped(z, 14, 284, 720, L("Con un concentrador rápido, el controlador USB de la placa no ve teclados ni ratones. El modo concentrador lo resuelve, a cambio de que las unidades vayan a 1 MB/s. Se activa solo cuando hace falta.", "Behind a high-speed hub, the board's USB controller cannot see keyboards or mice. Hub mode fixes it, but drives run at 1 MB/s. It turns on by itself when needed."), f12, c::Faint);
}
void Ui::wifiPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  toggle(z, 6, "Wi-Fi", sys.settings.wifiOn, [this](bool v) { sys.wifi(v), rebuild(); });
  const WifiStatus w = sys.net.status();
  int y = 56;
  if (sys.settings.wifiOn) {
    const char* s = w.state == WifiState::Online ? L("Conectado", "Connected") : w.state == WifiState::Connecting ? L("Conectando...", "Connecting...") : w.state == WifiState::Absent ? L("El módulo no responde", "The module does not answer") : w.state == WifiState::Failed ? L("No se ha podido conectar", "Could not connect") : L("Sin conexión", "Not connected");
    lv_obj_set_x(row(z, y, 736, !w.ssid.empty() ? (const char*)w.ssid : sys.settings.ssid.empty() ? L("Red", "Network") : (const char*)sys.settings.ssid, (std::string(s) + (w.state == WifiState::Online ? "  ·  " + std::string(w.ip) + "  ·  " + std::to_string(w.rssi) + " dBm" : "")).c_str(), nullptr, &img_ico_wifi_18), 8), y += 44;
    if (!w.note.empty() && w.state != WifiState::Online) wrapped(z, 14, y, 720, w.note, f12, c::Amber), y += 40;
    if (!sys.settings.ssid.empty()) lv_obj_set_x(row(z, y, 736, L("Olvidar esta red", "Forget this network"), nullptr, [this] { CLICK, sys.wifiForget(), rebuild(); }, &img_ico_cerrar_18), 8), y += 44;
    lv_obj_set_x(row(z, y, 736, sys.net.scanning() ? L("Buscando redes...", "Scanning...") : L("Buscar redes", "Scan for networks"), nullptr, [this] { CLICK, sys.net.scan(), rebuild(); }, &img_ico_girar_18), 8), y += 50;
    for (const WifiNet& n : sys.net.networks()) {
      lv_obj_set_x(row(z, y, 736, n.ssid, format("%s  ·  %d dBm", n.open ? L("Abierta", "Open") : L("Protegida", "Secured"), n.rssi).c_str(), [this, n] {
        CLICK;
        if (n.open) return sys.wifiJoin(n.ssid, "");
        prompt((std::string(L("Contraseña de ", "Password for ")) + (const char*)n.ssid).c_str(), "", true, 64, [this, n](const char* p) { sys.wifiJoin(n.ssid, p); });
      }, &img_ico_wifi_18), 8), y += 44;
    }
  }
  if (!w.module.empty()) lv_obj_set_x(row(z, y, 736, L("Módulo Wi-Fi (ESP32-C6)", "Wi-Fi module (ESP32-C6)"), format("%s %s%s", L("firmware", "firmware"), (const char*)w.module, w.moduleOld ? L("  ·  conviene actualizarlo", "  ·  update recommended") : "").c_str(), nullptr), 8), y += 44;
  lv_obj_set_x(row(z, y, 736, L("Servidor de la tienda", "Store server"), sys.storeUrl().empty() ? L("Sin configurar", "Not set") : sys.storeUrl().substr(0, 48).c_str(), [this] {
    CLICK, prompt(L("Dirección del catálogo (vacía: la de fábrica)", "Catalog address (empty: factory one)"), sys.settings.storeUrl.empty() ? "https://" : (const char*)sys.settings.storeUrl, false, 199, [this](const char* v) {
      if (!*v || !strcmp(v, "https://")) sys.settings.storeUrl = "";
      else if (Store::resolve("", v).empty()) return inform(L("Servidor de la tienda", "Store server"), L("La dirección debe empezar por https://", "The address must start with https://"));
      else sys.settings.storeUrl = v;
      sys.settingsChanged(), sys.later([this, u = sys.storeUrl(), on = sys.monitor.wifi.state == WifiState::Online] { sys.store.refresh(u, on); }), rebuild();
    });
  }, &img_ico_tienda_18), 8), y += 50;
  wrapped(z, 14, y, 720, L("La contraseña se guarda sin cifrar en la memoria de la consola. El Wi-Fi se apaga mientras juegas para dejar memoria al juego.", "The password is stored unencrypted in the console. Wi-Fi turns off while you play to leave memory for the game."), f12, c::Faint);
}
void Ui::timePage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  auto shift = [this](int64_t s) { sys.hal.setTime((sys.hal.now() ? sys.hal.now() : 1767225600) + s); };
  auto part = [this](const char* f) {
    const int64_t t = sys.hal.now();
    if (!t) return std::string("--");
    const time_t u = (time_t)(t + sys.settings.utcOffset * 900);
    struct tm m;
    gmtime_r(&u, &m);
    char s[32];
    strftime(s, sizeof s, f, &m);
    return std::string(s);
  };
  stepper(z, 6, L("Zona horaria", "Time zone"), [this] { const int o = sys.settings.utcOffset; return format("UTC%c%d:%02d", o < 0 ? '-' : '+', abs(o) / 4, abs(o) % 4 * 15); }, [this](int d) { sys.settings.utcOffset = std::clamp(sys.settings.utcOffset + d * 2, -48, 56), sys.settingsChanged(); });
  stepper(z, 56, L("Fecha", "Date"), [part] { return part("%d/%m/%Y"); }, [shift](int d) { shift(d * 86400); });
  stepper(z, 106, L("Hora", "Hour"), [part] { return part("%H:%M"); }, [shift](int d) { shift(d * 3600); });
  stepper(z, 156, L("Minutos", "Minutes"), [part] { return part("%H:%M"); }, [shift](int d) { shift(d * 60); });
  wrapped(z, 14, 210, 720, L("Con Wi-Fi la hora se ajusta sola. La placa no tiene pila de reloj: sin red, hay que ponerla cada vez que se queda sin corriente.", "With Wi-Fi the time sets itself. The board has no clock battery: without a network it must be set after every power loss."), f12, c::Faint);
}
void Ui::profilesPage(lv_obj_t* b) {
  static const uint32_t C[] = {0x1677FF, 0x7A4DF3, 0x12A77E, 0xE5484D, 0xF5A524, 0x35C9FF};
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  int y = 6;
  for (const Profile& p : sys.profiles.all()) {
    uint32_t s = 0;
    for (const auto& h : p.history) s += h.seconds;
    lv_obj_t* o = panel(z, 8, y, 736, 54);
    lv_obj_t* d = box(o, 12, 9, 34, 34);
    lv_obj_set_style_radius(d, 17, 0), lv_obj_set_style_bg_color(d, c::hex(C[p.icon % 6]), 0), lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0), lv_obj_center(icon(d, 0, 0, &img_ico_perfil_18));
    const bool on = p.id == sys.profiles.active().id;
    text(o, 60, 9, p.name, f14), text(o, 60, 29, format(L("%s%u h %u min jugados", "%s%u h %u min played"), on ? L("Activo  ·  ", "Active  ·  ") : "", (unsigned)(s / 3600), (unsigned)(s / 60 % 60)).c_str(), f12, on ? c::Cyan : c::Dim);
    control(o, [this, p, on] {
      CLICK;
      std::vector<std::string> n = {L("Usar este perfil", "Use this profile"), L("Cambiar el nombre", "Rename"), L("Cambiar el color", "Change color")};
      if (sys.profiles.all().size() > 1) n.push_back(L("Borrar", "Delete"));
      choose(p.name, n, -1, [this, p](int k) {
        if (k == 0) sys.profiles.select(p.id), sys.profileChanged(), reducedMotion = sys.profiles.active().reducedMotion, rebuild();
        if (k == 1) prompt(L("Nombre del perfil", "Profile name"), p.name, false, 20, [this, p](const char* v) { sys.profiles.rename(p.id, v), sys.profileChanged(), rebuild(); });
        if (k == 2) sys.profiles.recolor(p.id), sys.profileChanged(), rebuild();
        if (k == 3) ask(L("Borrar perfil", "Delete profile"), format(L("Se borrará %s. Sus partidas se conservan en Almacenamiento.", "%s will be deleted. The saves stay in Storage."), (const char*)p.name).c_str(), L("Borrar", "Delete"), [this, p] { sys.profiles.remove(p.id), sys.profileChanged(), rebuild(); }, true);
      });
    });
    y += 60;
  }
  if ((int)sys.profiles.all().size() < Profiles::kMax)
    lv_obj_set_x(row(z, y, 736, L("Añadir perfil", "Add profile"), nullptr, [this] { CLICK, prompt(L("Nombre del perfil", "Profile name"), "", false, 20, [this](const char* v) { if (sys.profiles.add(v)) sys.profileChanged(); rebuild(); }); }, &img_ico_mas_18), 8);
}
void Ui::gamesPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  toggle(z, 6, L("Ofrecer la resolución del sistema a los juegos (experimental)", "Offer the system resolution to games (experimental)"), sys.settings.resolutionSync, [this](bool v) {
    if (!v) return sys.settings.resolutionSync = false, sys.settingsChanged();
    ask(L("Resolución del sistema", "System resolution"), L("Los juegos compatibles dibujarán a 800 x 480. Pueden ir más lentos o verse mal. Los demás no cambian.", "Compatible games will draw at 800 x 480. They may run slower or look wrong. Others do not change."), L("Activar", "Turn on"), [this] { sys.settings.resolutionSync = true, sys.settingsChanged(), rebuild(); });
    rebuild();
  });
  toggle(z, 56, L("Guardar las partidas en la unidad de cada juego", "Keep saves on each game's drive"), sys.settings.savesOn == 1, [this](bool v) { sys.settings.savesOn = v, sys.settingsChanged(); });
  wrapped(z, 14, 110, 720, L("Lo normal es guardarlas en la memoria de la consola: así puedes guardar aunque se desconecte la unidad del juego. Al cambiar esta opción, las partidas que ya tienes no se mueven; cópialas desde Almacenamiento, Partidas.", "By default they stay in the console's memory, so you can save even if the game's drive is unplugged. Changing this does not move existing saves; copy them from Storage, Saves."), f12, c::Faint);
}
void Ui::updatePage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  lv_obj_set_x(row(z, 6, 736, L("Versión instalada", "Installed version"), (std::string("SunPlay OS ") + kOsVersion).c_str(), nullptr, &img_ico_info_18), 8);
  int y = 50;
  if (wantRestart_) lv_obj_set_x(row(z, y, 736, L("Reiniciar para usar la versión nueva", "Restart to use the new version"), nullptr, [this] { CLICK, sys.restart(); }, &img_ico_girar_18), 8), y += 44;
  const Catalog k = sys.store.catalog();
  if (!k.system.url.empty()) {
    const bool newer = compareVersions(k.system.man.version, kOsVersion) > 0;
    lv_obj_set_x(row(z, y, 736, newer ? format(L("Descargar SunPlay OS %s", "Download SunPlay OS %s"), (const char*)k.system.man.version).c_str() : L("Ya tienes la última versión", "You have the latest version"), newer ? sizeText(k.system.size).c_str() : "", newer ? Fn([this] {
      CLICK;
      // Un sitio donde dejar el paquete mientras se instala: el primero con espacio
      const uint64_t need = sys.store.catalog().system.size + (4 << 20);
      for (int i = Volumes::kMax; i--;) {
        uint64_t t, f;
        if (sys.vols.at(i).ready() && sys.vols.at(i).space(t, f) && f > need) return sys.startSystemDownload(i) ? jobDialog() : void();
      }
      inform(L("Actualizar", "Update"), L("No hay espacio en ninguna unidad para la descarga.", "No drive has room for the download."));
    }) : Fn{}, &img_ico_bajar_18), 8), y += 44;
  } else
    lv_obj_set_x(row(z, y, 736, L("Buscar por Wi-Fi", "Check over Wi-Fi"), sys.storeUrl().empty() ? L("Sin servidor configurado", "No server set") : k.state == Catalog::State::Ready ? L("Sin novedades", "Nothing new") : "", [this] {
      CLICK;
      if (sys.storeUrl().empty()) return inform(L("Actualizaciones", "Updates"), L("Las actualizaciones vienen del mismo servidor que la tienda, y aún no hay ninguno configurado (Red, Servidor de la tienda). También puedes actualizar desde USB.", "Updates come from the store server, and none is set yet (Network, Store server). You can also update from USB."));
      sys.later([this, u = sys.storeUrl(), on = sys.monitor.wifi.state == WifiState::Online] { sys.store.refresh(u, on); });
    }, &img_ico_wifi_18), 8), y += 44;
  bool any = false;
  for (const Package& p : sys.library.packages()) {
    if (!p.man.system) continue;
    any = true;
    lv_obj_set_x(row(z, y, 736, format(L("Instalar %s %s", "Install %s %s"), (const char*)p.man.name, (const char*)p.man.version).c_str(), format("%s  ·  %s", (const char*)sys.vols.at(p.slot).info().name, trustText(p.trust)).c_str(), [this, p] {
      CLICK;
      if (!p.problem.empty()) return inform(L("Actualizar", "Update"), p.problem);
      if (p.man.id.is("sunplay-c6")) return ask(L("Actualizar el módulo Wi-Fi", "Update the Wi-Fi module"), L("Cambia el firmware del ESP32-C6. Hazlo solo si el Wi-Fi falla: si saliera mal, habría que abrir la consola para arreglarlo. No quites la corriente.", "This changes the ESP32-C6 firmware. Do it only if Wi-Fi fails: if it went wrong, the console would have to be opened to fix it. Keep the power on."), L("Actualizar", "Update"), [this, p] { if (sys.startModuleUpdate(p.slot, p.path)) jobDialog(); }, true);
      ask(L("Actualizar el sistema", "Update the system"), format(L("Se instalará SunPlay OS %s. No quites la corriente. Si algo falla, se vuelve solo a la versión actual.", "SunPlay OS %s will be installed. Keep the power on. If anything fails, the current version comes back by itself."), (const char*)p.man.version).c_str(), L("Instalar", "Install"), [this, p] { if (sys.startUpdate(p.slot, p.path)) jobDialog(); });
    }, &img_ico_usb_18), 8), y += 44;
  }
  if (!any) lv_obj_set_x(row(z, y, 736, L("Desde USB", "From USB"), L("Copia el paquete .spg del sistema en la raíz de una memoria", "Copy the system .spg to the root of a drive"), nullptr, &img_ico_usb_18), 8), y += 44;
  if (sys.hal.canRollback()) lv_obj_set_x(row(z, y, 736, L("Volver a la versión anterior", "Go back to the previous version"), nullptr, [this] { CLICK, ask(L("Versión anterior", "Previous version"), L("La consola se reiniciará con la versión anterior del sistema. Tus juegos y partidas no cambian.", "The console will restart with the previous system version. Your games and saves do not change."), L("Volver", "Go back"), [this] { sys.hal.rollback(); }); }, &img_ico_ant_18), 8);
}
void Ui::systemPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  const Machine& m = sys.hal.machine();
  int y = 6;
  auto line = [&](const char* t, const std::string& v) { lv_obj_set_x(row(z, y, 736, t, v.empty() ? L("Sin datos", "No data") : v.c_str(), nullptr), 8), y += 43; };
  lv_obj_set_x(row(z, y, 736, L("Monitor del sistema", "System monitor"), "", [this] { CLICK, sub(L("Monitor", "Monitor"), &Ui::monitorPage); }, &img_ico_chip_18), 8), y += 43;
  lv_obj_set_x(row(z, y, 736, L("Diagnóstico", "Diagnostics"), "", [this] { CLICK, diagnosis(); }, &img_ico_escudo_18), 8), y += 43;
  line("SunPlay OS", std::string(m.firmware)), line(L("Placa", "Board"), std::string(m.board)), line(L("Procesador", "Processor"), std::string(m.chip) + (m.mhz ? format(", %u MHz", (unsigned)m.mhz) : ""));
  line("Flash", m.flashBytes ? format("%u MB", (unsigned)(m.flashBytes >> 20)) : ""), line("ESP-IDF", std::string(m.idf));
  if (!sys.vols.internal()) lv_obj_set_x(row(z, y, 736, L("Preparar el almacenamiento interno", "Prepare internal storage"), "", [this] { CLICK, ask(L("Almacenamiento interno", "Internal storage"), L("No se puede leer. Al prepararlo se borran las partidas y los juegos guardados dentro de la consola; los de otras unidades no cambian.", "It cannot be read. Preparing it erases the saves and games stored inside the console; other drives do not change."), L("Borrar y preparar", "Erase and prepare"), [this] { sys.later([this] { const bool ok = sys.hal.formatInternal(); sys.note(ok ? 1 : 3, ok ? L("Almacenamiento interno preparado.", "Internal storage ready.") : L("No se ha podido preparar.", "It could not be prepared.")); }); }, true); }, &img_ico_chip_18), 8), y += 43;
  toggle(z, y, L("Esta consola tiene batería conectada", "This console has a battery fitted"), sys.settings.batteryFitted, [this](bool v) { sys.settings.batteryFitted = v, sys.settingsChanged(); }), y += 50;
  lv_obj_set_x(row(z, y, 736, L("Reiniciar en modo de recuperación", "Restart in recovery mode"), "", [this] { CLICK, ask(L("Modo de recuperación", "Recovery mode"), L("La consola se reiniciará sin Wi-Fi para que puedas revisar el sistema.", "The console will restart without Wi-Fi so you can check the system."), L("Reiniciar", "Restart"), [this] { sys.recovery.clear(sys.hal), Recovery::forceSafe(sys.hal), sys.restart(); }); }, &img_ico_aviso_18), 8), y += 43;
  lv_obj_set_x(row(z, y, 736, L("Restaurar los ajustes de fábrica", "Restore factory settings"), "", [this] { CLICK, ask(L("Ajustes de fábrica", "Factory settings"), L("Se borran los ajustes y la red Wi-Fi. Los juegos, perfiles y partidas se conservan.", "Settings and the Wi-Fi network are cleared. Games, profiles and saves are kept."), L("Restaurar", "Restore"), [this] { sys.settings = Settings{}, sys.settingsChanged(), sys.restart(); }, true); }, &img_ico_girar_18), 8);
}
void Ui::monitorPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  struct Gauge { lv_obj_t *bar, *text; };
  auto gauge = [&](int k, const char* t) {
    lv_obj_t* o = panel(z, 8 + k % 2 * 372, 6 + k / 2 * 64, 364, 56);
    text(o, 14, 9, t, f13);
    lv_obj_t* v = text(o, 160, 9, "", f12, c::Dim);
    lv_obj_set_width(v, 188), lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
    return Gauge{bar(o, 14, 36, 334, 6), v};
  };
  const Gauge g[] = {gauge(0, "CPU 0"), gauge(1, "CPU 1"), gauge(2, L("Memoria interna", "Internal RAM")), gauge(3, "PSRAM"), gauge(4, L("Almacenamiento interno", "Internal storage")), gauge(5, L("Imágenes por segundo", "Frames per second"))};
  lv_obj_t* r[] = {row(z, 204, 736, "USB", "", nullptr, &img_ico_usb_18), row(z, 247, 736, "Wi-Fi", "", nullptr, &img_ico_wifi_18), row(z, 290, 736, L("Pantalla", "Display"), "", nullptr, &img_ico_pantalla_18), row(z, 333, 736, L("Encendida desde hace", "Uptime"), "", nullptr, &img_ico_reloj_18)};
  for (lv_obj_t* o : r) lv_obj_set_x(o, 8);
  lv_obj_t* t = wrapped(z, 14, 382, 720, "", f12, c::Dim);
  live_ = [=, this] {
    const Monitor& m = sys.monitor;
    auto put = [](const Gauge& q, int v, const std::string& s) { lv_bar_set_value(q.bar, std::clamp(v, 0, 1000), LV_ANIM_OFF), lv_label_set_text(q.text, s.c_str()); };
    for (int i = 0; i < 2; ++i) put(g[i], std::max(0, m.cpu[i]) * 10, m.cpu[i] < 0 ? L("Sin datos", "No data") : format("%d %%", m.cpu[i]));
    auto mem = [&](const Gauge& q, uint32_t f, uint32_t lo, uint32_t all) { put(q, all ? (int)((uint64_t)(all - f) * 1000 / all) : 0, format(L("%u KB libres (mín. %u)", "%u KB free (min. %u)"), (unsigned)(f >> 10), (unsigned)(lo >> 10))); };
    mem(g[2], m.mem.fastFree, m.mem.fastMin, m.mem.fastTotal), mem(g[3], m.mem.bigFree, m.mem.bigMin, m.mem.bigTotal);
    uint64_t total = 0, f = 0;
    Volume* v = sys.vols.internal();
    if (v) v->space(total, f);
    put(g[4], total ? (int)((total - f) * 1000 / total) : 0, total ? format(L("%s libres", "%s free"), sizeText(f).c_str()) : L("Sin datos", "No data"));
    put(g[5], m.uiFps * 1000 / 60, format("%d", m.uiFps));
    setRowValue(r[0], format(L("%d teclados, %d ratones, %s", "%d keyboards, %d mice, %s"), sys.input.keyboards(), sys.input.mice(), m.usb.hubMode ? L("modo concentrador", "hub mode") : L("modo directo", "direct mode")).c_str());
    setRowValue(r[1], m.wifi.state == WifiState::Online ? format("%s, %d dBm", (const char*)m.wifi.ssid, m.wifi.rssi).c_str() : L("Sin conexión", "Not connected"));
    setRowValue(r[2], format(L("%u imágenes, %u errores, copia %u us", "%u frames, %u errors, copy %u us"), (unsigned)m.display.shown, (unsigned)m.display.errors, (unsigned)m.display.copyUs).c_str());
    setRowValue(r[3], format("%u:%02u:%02u", (unsigned)(m.uptime / 3600), (unsigned)(m.uptime / 60 % 60), (unsigned)(m.uptime % 60)).c_str());
    std::vector<TaskInfo> l;
    sys.hal.tasks(l);
    std::sort(l.begin(), l.end(), [](const TaskInfo& x, const TaskInfo& y) { return x.cpu > y.cpu; });
    std::string s = l.empty() ? "" : L("Tareas (núcleo, uso, pila libre): ", "Tasks (core, load, free stack): ");
    for (const TaskInfo& k : l) s += format("%s [%s, %s, %u]  ", (const char*)k.name, k.core < 0 ? "-" : k.core ? "1" : "0", k.cpu < 0 ? "?" : format("%d,%d %%", k.cpu / 10, k.cpu % 10).c_str(), (unsigned)k.stackFree);
    lv_label_set_text(t, s.c_str());
  };
  live_();
}
void Ui::diagnosis() {
  toast(0, L("Revisando el sistema...", "Checking the system..."));
  sys.later([this] {
    std::string s;
    auto add = [&](bool ok, const std::string& t) { s += (ok ? L("Bien: ", "OK: ") : L("Atención: ", "Warning: ")) + t + "\n"; };
    Volume* v = sys.vols.internal();
    add(v && v->ready(), L("almacenamiento interno", "internal storage"));
    if (v) {
      const char k[] = "prueba";
      std::string r;
      v->mkdirs("SunPlay");
      add(safeWrite(*v, "SunPlay/prueba", k, 6) && safeRead(*v, "SunPlay/prueba", r) && r == k, L("escritura y lectura", "write and read"));
      safeRemove(*v, "SunPlay/prueba");
    }
    for (const Game& g : sys.library.games()) {
      if (g.state == Game::State::Unavailable) continue;
      const std::string w = sys.library.verify(g, false);
      add(w.empty(), std::string(g.man.name) + (w.empty() ? "" : " (" + w + ")"));
    }
    for (const SaveSet& p : sys.saves.list()) {
      const auto h = sys.saves.check(sys.vols.at(p.slot), p.profile, p.game);
      add(h != Saves::Health::Damaged, std::string(L("partidas de ", "saves of ")) + (const char*)p.game);
    }
    add(sys.input.keyboards() + sys.input.mice() > 0, L("teclado o ratón", "keyboard or mouse"));
    const DisplayStats d = sys.hal.displayStats();
    add(d.errors == 0, format(L("pantalla, %u errores", "display, %u errors"), (unsigned)d.errors));
    if (!sys.bootReport.note.empty()) add(false, sys.bootReport.note);
    sys.events.post(Ev::Note, -1, s);
  });
}
void Ui::noticesPage(lv_obj_t* b) {
  static const uint32_t C[] = {c::Cyan, c::Green, c::Amber, c::Red};
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  int y = 6;
  const auto& n = sys.notices();
  for (size_t i = n.size(); i--;) {
    lv_obj_t* o = panel(z, 8, y, 736, 40);
    icon(o, 12, 10, n[i].level == 1 ? &img_ico_ok_18 : n[i].level ? &img_ico_aviso_18 : &img_ico_info_18, C[n[i].level & 3]);
    lv_obj_t* l = wrapped(o, 42, 11, 676, n[i].text.c_str(), f12, c::Text);
    lv_obj_update_layout(l);
    const int h = lv_obj_get_height(l) + 22;
    lv_obj_set_height(o, h), y += h + 5;
  }
  if (n.empty()) text(z, 14, 12, L("No hay avisos.", "No notifications."), f14, c::Faint);
}
void Ui::powerPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  auto item = [&](int y, const char* t, const lv_image_dsc_t* i, const char* body, Fn f) { lv_obj_set_x(row(z, y, 736, t, "", [this, t = std::string(t), body = std::string(body), f] { CLICK, ask(t.c_str(), body.c_str(), t.c_str(), f); }, i), 8); };
  item(6, L("Reiniciar", "Restart"), &img_ico_girar_18, L("Se terminará lo pendiente y se expulsarán las unidades antes de reiniciar.", "Pending work will finish and drives will be ejected before restarting."), [this] { sys.restart(); });
  item(50, L("Apagar", "Shut down"), &img_ico_energia_18, L("Se cierra todo y la consola queda en reposo con la pantalla apagada. El botón BOOT la despierta.", "Everything closes and the console sleeps with the screen off. The BOOT button wakes it."), [this] { sys.powerOff(); });
  wrapped(z, 14, 102, 720, L("Esta placa no puede cortar su propia corriente desde el sistema: su botón de encendido actúa sobre el cargador. Después de apagar puedes desenchufarla sin riesgo.", "This board cannot cut its own power from software: its power button acts on the charger chip. After shutting down you can safely unplug it."), f12, c::Faint);
}
}  // namespace sp::ui
