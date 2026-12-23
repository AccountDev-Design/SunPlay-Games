// Las paginas: inicio, biblioteca, tienda, almacenamiento y ajustes.
#include <algorithm>
#include <strings.h>
#include "os/ui/ui.h"
extern "C" unsigned lodepng_decode32(unsigned char** out, unsigned* w, unsigned* h, const unsigned char* in, size_t n);
namespace sp::ui {
constexpr int W = 800, BH = 414;  // cuerpo: 800 x 414
#define CLICK sys.audio.play(Sound::Select)
static const char* stateText(const Game& g) {
  switch (g.state) {
    case Game::State::Ready: return L("Listo para jugar", "Ready to play");
    case Game::State::Damaged: return L("Dañado: vuelve a instalarlo", "Damaged: install it again");
    case Game::State::Unavailable: return L("Unidad desconectada", "Drive disconnected");
    case Game::State::TooNew: return L("Necesita otra versión del sistema", "Needs another system version");
  }
  return "";
}
static const lv_image_dsc_t* driveIcon(DriveKind k, bool big = false) {
  switch (k) {
    case DriveKind::Internal: return big ? &img_ico_chip_34 : &img_ico_chip_18;
    case DriveKind::Usb: return big ? &img_ico_usb_34 : &img_ico_usb_18;
    case DriveKind::Sd: return big ? &img_ico_sd_34 : &img_ico_sd_18;
    case DriveKind::Hdd: return big ? &img_ico_hdd_34 : &img_ico_hdd_18;
    case DriveKind::Ssd: return big ? &img_ico_ssd_34 : &img_ico_ssd_18;
  }
  return &img_ico_disco_18;
}
static const char* trustText(Trust t) { return t == Trust::Official ? L("Oficial de SunPlay", "Official SunPlay") : t == Trust::Unknown ? L("Firmado por otro autor", "Signed by another author") : L("Sin firmar", "Unsigned"); }

// ---- Portadas --------------------------------------------------------------------------------
// PNG -> RGB565 al tamano justo: media de los pixeles que cubre cada uno, recorte centrado y tramado.
static bool fit(const std::string& png, int w, int h, lv_image_dsc_t& o) {
  unsigned char* raw = nullptr;  // la version de LVGL devuelve un lv_draw_buf_t con RGBA
  unsigned iw = 0, ih = 0;
  if (png.size() < 33 || memcmp(png.data(), "\x89PNG", 4)) return false;
  const auto* p = (const uint8_t*)png.data();  // el tamano, antes de reservar nada
  const unsigned pw = (unsigned)(p[16] << 24 | p[17] << 16 | p[18] << 8 | p[19]), ph = (unsigned)(p[20] << 24 | p[21] << 16 | p[22] << 8 | p[23]);
  if (!pw || !ph || pw > 1280 || ph > 1280) return false;
  const bool bad = lodepng_decode32(&raw, &iw, &ih, p, png.size()) != 0;
  auto* buf = (lv_draw_buf_t*)raw;
  if (bad || !buf) return buf ? lv_draw_buf_destroy(buf) : (void)0, false;
  const uint8_t* px = buf->data;
  auto* out = (uint16_t*)bigAlloc((size_t)(w * h) * 2, 64);
  if (!out) return lv_draw_buf_destroy(buf), false;
  const float z = std::min((float)iw / (float)w, (float)ih / (float)h), ox = ((float)iw - (float)w * z) / 2, oy = ((float)ih - (float)h * z) / 2;
  static const uint8_t B[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int x0 = (int)(ox + (float)x * z), x1 = std::min((int)iw, std::max(x0 + 1, (int)(ox + (float)(x + 1) * z))), y0 = (int)(oy + (float)y * z), y1 = std::min((int)ih, std::max(y0 + 1, (int)(oy + (float)(y + 1) * z)));
      uint32_t s[3] = {}, n = 0;
      for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i, ++n)
          for (int k = 0; k < 3; ++k) s[k] += px[(j * (int)iw + i) * 4 + k];
      const uint32_t d = B[(y & 3) * 4 + (x & 3)];
      const uint32_t r = std::min<uint32_t>(255, s[0] / n + d / 2), g = std::min<uint32_t>(255, s[1] / n + d / 4), b = std::min<uint32_t>(255, s[2] / n + d / 2);
      out[y * w + x] = (uint16_t)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
    }
  lv_draw_buf_destroy(buf);
  o.header.magic = LV_IMAGE_HEADER_MAGIC, o.header.cf = LV_COLOR_FORMAT_RGB565, o.header.w = (uint32_t)w & 0xFFFF, o.header.h = (uint32_t)h & 0xFFFF, o.header.stride = (uint32_t)(w * 2) & 0xFFFF;
  o.data_size = (uint32_t)(w * h * 2), o.data = (const uint8_t*)out;
  return true;
}
Art* Ui::artOf(int slot, const std::string& key, const std::string& cover, const std::string& ic, const std::string& pkg) {
  if (auto i = art_.find(key); i != art_.end()) return i->second->ready ? i->second : nullptr;
  auto* a = art_[key] = new Art;
  if (slot < 0) return nullptr;
  sys.later([this, a, slot, cover, ic, pkg] {  // en la tarea de archivos
    Volume& v = sys.vols.at(slot);
    auto load = [&](const std::string& p, std::string& out) {
      if (!pkg.empty()) {
        SpgReader r;
        const SpgEntry* e = r.open(v, pkg) ? nullptr : r.find(p.c_str());
        return e && r.extractTo(*e, out, 2 << 20);
      }
      const int64_t n = v.size(p.c_str());
      const int f = n > 0 && n < (2 << 20) ? v.open(p.c_str(), false) : -1;
      if (f < 0) return false;
      out.resize((size_t)n);
      const bool ok = v.read(f, 0, &out[0], (uint32_t)n) == n;
      return v.close(f), ok;
    };
    std::string t;
    if (load(cover, t) && fit(t, 300, 168, a->cover) && fit(t, 137, 72, a->card)) {
      if (load(ic, t)) fit(t, 56, 56, a->icon);
      sys.events.post(Ev::LibraryChanged, -3, "arte");
      a->ready = true;
    }
  });
  return nullptr;
}
Art* Ui::art(const Game& g) {
  const std::string key = std::string(g.man.id) + "/" + (const char*)g.man.version;
  if (g.state != Game::State::Ready && art_.count(key)) return art_[key]->ready ? art_[key] : nullptr;
  if (g.state != Game::State::Ready) return nullptr;
  return artOf(g.slot, key, g.dir() + "/" + (const char*)g.man.cover, g.dir() + "/" + (const char*)g.man.icon, "");
}
lv_obj_t* Ui::picture(lv_obj_t* p, int x, int y, int w, int h, const lv_image_dsc_t* i, int radius) {
  lv_obj_t* o = box(p, x, y, w, h);
  lv_obj_set_style_radius(o, radius, 0), lv_obj_set_style_bg_color(o, c::hex(0x0A1226), 0), lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (i && i->data) {
    lv_obj_t* m = lv_image_create(o);
    lv_image_set_src(m, i);
    lv_obj_set_size(m, w, h), lv_image_set_inner_align(m, (int)i->header.w == w ? LV_IMAGE_ALIGN_CENTER : LV_IMAGE_ALIGN_STRETCH);
    lv_obj_set_style_radius(m, radius, 0), lv_obj_set_style_clip_corner(m, true, 0);
  } else
    lv_obj_center(icon(o, 0, 0, &img_ico_mando_34, 0x3A4B75));
  return o;
}
lv_obj_t* Ui::gameCard(lv_obj_t* p, int x, int y, int w, int h, const Game& g, Fn f) {
  lv_obj_t* o = panel(p, x, y, w, h);
  const Art* a = art(g);
  if (a) {
    lv_obj_t* i = picture(o, 0, 0, w - 2, h - 2, &a->card, 9);
    lv_obj_t* shade = box(i, 0, h - 26, w - 2, 24);  // el nombre se lee sobre cualquier portada
    lv_obj_set_style_bg_color(shade, lv_color_black(), 0), lv_obj_set_style_bg_opa(shade, 165, 0);
    if (g.state != Game::State::Ready) lv_obj_set_style_image_opa(lv_obj_get_child(i, 0), 90, 0);
  } else
    lv_obj_align(icon(o, 0, 0, &img_ico_mando_34, 0x6B7899), LV_ALIGN_CENTER, 0, -8);
  lv_obj_t* t = text(o, 9, h - 23, g.man.name, f12);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT), lv_obj_set_size(t, w - 18, 17);
  return control(o, std::move(f));
}

// ---- Inicio ------------------------------------------------------------------------------------
void Ui::home(lv_obj_t* b) {
  text(b, 51, 29, L("Bienvenido a", "Welcome to"), f22);
  lv_obj_t* a = gradientText(b, 50, 54, "SunPlay", f42, 0xD9E8FF, 0xA9CBFF);
  lv_obj_update_layout(a);
  gradientText(b, 50 + lv_obj_get_width(a) + 11, 54, "OS", f42, 0x2AA4FF, 0x6CE4FF);
  text(b, 52, 108, L("Tu plataforma de juegos.", "Your gaming platform."), f16, 0x8D98B3);
  text(b, 29, 181, L("Juegos recientes", "Recent games"), f16);
  lv_obj_t* add = box(b, 26, 214, 169, 78);
  lv_obj_set_style_radius(add, 11, 0), lv_obj_set_style_border_width(add, 1, 0), lv_obj_set_style_border_color(add, c::hex(0x2B6FC4), 0);
  lv_obj_set_style_bg_color(add, c::hex(0x052347), 0), lv_obj_set_style_bg_grad_color(add, c::hex(0x050B1E), 0), lv_obj_set_style_bg_grad_dir(add, LV_GRAD_DIR_VER, 0), lv_obj_set_style_bg_opa(add, LV_OPA_COVER, 0);
  lv_obj_align(icon(add, 0, 0, &img_ico_mas_34, 0xDDF3FF), LV_ALIGN_TOP_MID, 0, 9);
  lv_obj_align(text(add, 0, 0, L("Instalar o agregar juego", "Install or add a game"), f12), LV_ALIGN_BOTTOM_MID, 0, -11);
  control(add, [this] { CLICK, installFlow(); });
  // Los jugados hace menos, primero
  auto games = sys.library.games();
  const auto& hist = sys.profiles.active().history;
  auto order = [&](const Game& g) -> uint32_t {
    for (const auto& h : hist)
      if (h.game.is(g.man.id)) return h.order;
    return 0;
  };
  std::stable_sort(games.begin(), games.end(), [&](const Game& x, const Game& y) { return order(x) > order(y); });
  for (int i = 0; i < 4; ++i) {
    const int x = 203 + i * 147;
    if (i < (int)games.size()) gameCard(b, x, 216, 139, 74, games[(size_t)i], [this, g = games[(size_t)i]] { CLICK, chosen_ = g.man.id, g.state == Game::State::Ready ? startGame(g) : go(Page::Library); });
    else lv_obj_center(icon(panel(b, x, 216, 139, 74), 0, 0, &img_ico_mando_34, 0x47557A));
  }
  lv_obj_t* all = box(b, 672, 178, 108, 24);
  lv_obj_set_style_radius(all, 6, 0);
  text(all, 4, 3, L("Ver biblioteca", "Open library"), f13), icon(all, 87, 3, &img_ico_flecha_18);
  control(all, [this] { CLICK, go(Page::Library); });
  auto action = [&](int x, int w, uint32_t from, uint32_t to, const lv_image_dsc_t* i, const char* t, const char* s, Fn f) {
    lv_obj_t* o = box(b, x, 316, w, 72);
    lv_obj_set_style_radius(o, 11, 0), softGradient(o, w, 72, from, to, 11);
    lv_obj_set_style_border_width(o, 1, 0), lv_obj_set_style_border_color(o, lv_color_white(), 0), lv_obj_set_style_border_opa(o, 32, 0);
    icon(o, 15, 18, i);
    lv_obj_t *n = text(o, 59, 0, t, f13), *l = wrapped(o, 59, 0, w - 81, s, f11, 0xB9C3D9);
    lv_obj_set_style_text_line_space(l, 0, 0), lv_obj_update_layout(l);
    const int y = (72 - 19 - lv_obj_get_height(l)) / 2;
    lv_obj_set_y(n, y - 1), lv_obj_set_y(l, y + 18);
    lv_obj_align(icon(o, 0, 0, &img_ico_sig_18), LV_ALIGN_RIGHT_MID, -9, 0);
    control(o, std::move(f));
  };
  action(26, 240, 0x0B63DC, 0x0A1330, &img_ico_tienda_34, "SunPlay Store", L("Descarga nuevos juegos", "Download new games"), [this] { CLICK, go(Page::Store); });
  action(277, 242, 0x5739BE, 0x111231, &img_ico_usb_34, L("Instalar desde USB", "Install from USB"), L("Instala juegos desde una memoria externa", "Install games from an external drive"), [this] { CLICK, installFlow(); });
  action(530, 252, 0x0B8665, 0x0A1A2B, &img_ico_disco_34, L("Administrar almacenamiento", "Manage storage"), L("Interno, USB, MicroSD, HDD y SSD", "Internal, USB, MicroSD, HDD, SSD"), [this] { CLICK, go(Page::Storage); });
}

// ---- Biblioteca -----------------------------------------------------------------------------------
void Ui::library(lv_obj_t* b) {
  text(b, 28, 4, L("Biblioteca", "Library"), f22);
  const auto games = sys.library.games();
  if (games.empty()) {
    lv_obj_t* o = panel(b, 200, 90, 400, 200);
    lv_obj_align(icon(o, 0, 0, &img_ico_mando_34, 0x6B7899), LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_align(text(o, 0, 0, L("Todavía no hay juegos instalados", "No games installed yet"), f16), LV_ALIGN_TOP_MID, 0, 74);
    lv_obj_align(text(o, 0, 0, L("Conecta una memoria con un archivo .spg.", "Connect a drive with a .spg file."), f12, c::Dim), LV_ALIGN_TOP_MID, 0, 102);
    button(o, 110, 140, 180, L("Instalar juego", "Install game"), [this] { CLICK, installFlow(); }, &img_ico_mas_18, true);
    return;
  }
  const Game* sel = &games[0];
  for (const Game& g : games)
    if (g.man.id.is(chosen_)) sel = &g;
  // Ficha del elegido
  const Game g = *sel;
  lv_obj_t* o = panel(b, 28, 42, 744, 224);
  const Art* a = art(g);
  picture(o, 14, 14, 300, 168, a ? &a->cover : nullptr, 9);
  text(o, 332, 14, g.man.name, f22);
  const bool ok = g.state == Game::State::Ready;
  icon(o, 332, 46, ok ? &img_ico_ok_18 : &img_ico_aviso_18, ok ? c::Green : c::Amber), text(o, 355, 47, stateText(g), f12, ok ? c::Green : c::Amber);
  Str<160> t;
  t.fmt(L("Versión %s  ·  %s", "Version %s  ·  %s"), (const char*)g.man.version, (const char*)g.man.developer);
  text(o, 332, 71, t, f12, c::Dim);
  if (g.slot >= 0) t.fmt("%s: %s  ·  %s", kindName(sys.vols.at(g.slot).info().kind), (const char*)g.drive, sizeText(g.bytes).c_str());
  else t.fmt(L("En %s  ·  %s", "On %s  ·  %s"), (const char*)g.drive, sizeText(g.bytes).c_str());
  text(o, 332, 90, t, f12, c::Dim);
  lv_obj_t* d = wrapped(o, 332, 114, 396, g.man.description.c_str(), f12, 0xC4CCDE);
  lv_label_set_long_mode(d, LV_LABEL_LONG_DOT), lv_obj_set_height(d, 54);
  lv_obj_t* play = button(o, 332, 177, 180, L("Jugar", "Play"), [this, g] { CLICK, startGame(g); }, &img_ico_jugar_18, true);
  enable(play, ok);
  button(o, 524, 177, 204, L("Opciones", "Options"), [this, g] { CLICK, gameOptions(g); }, &img_ico_ajustes_18);
  text(o, 14, 193, trustText(g.trust), f12, c::Faint);
  // Todos
  t.fmt(L("Instalados: %d", "Installed: %d"), (int)games.size());
  text(b, 29, 278, t, f13, c::Dim);
  lv_obj_t* z = scroller(b, 20, 298, 760, 112);
  int i = 0;
  for (const Game& q : games) {
    lv_obj_t* k = gameCard(z, 8 + i % 5 * 148, 8 + i / 5 * 84, 139, 74, q, [this, id = q.man.id] { CLICK, chosen_ = id, rebuild(); });
    if (&q == sel) lv_obj_set_style_border_color(k, c::hex(c::Blue), 0);
    ++i;
  }
  lv_obj_t* add = panel(z, 8 + i % 5 * 148, 8 + i / 5 * 84, 139, 74);
  lv_obj_center(icon(add, 0, 0, &img_ico_mas_34, 0x8FB7FF));
  control(add, [this] { CLICK, installFlow(); });
}
void Ui::gameOptions(const Game& g) {
  lv_obj_t* o = dialog(420, 268, g.man.name);
  lv_obj_t* z = stack(o, 22, 52, 376, 200);
  const bool here = g.slot >= 0 && g.state != Game::State::Unavailable;
  enable(row(z, 0, 376, L("Comprobar archivos", "Check files"), nullptr, [this, g] {
    CLICK, popLayer();
    toast(0, L("Comprobando los archivos del juego...", "Checking the game files..."));
    sys.later([this, g] {
      const std::string w = sys.library.verify(g, true);
      sys.note(w.empty() ? 1 : 3, w.empty() ? L("Todos los archivos están bien.", "All files are correct.") : format(L("Archivo dañado: %s. Vuelve a instalar el juego.", "Damaged file: %s. Install the game again."), w.c_str()));
    });
  }, &img_ico_escudo_18), here);
  row(z, 46, 376, L("Partidas guardadas", "Saved games"), nullptr, [this] { CLICK, popLayer(), page_ = Page::Storage, sub(L("Partidas", "Saves"), &Ui::savesPage); }, &img_ico_guardar_18);
  row(z, 92, 376, here ? L("Desinstalar", "Uninstall") : L("Quitar de la biblioteca", "Remove from library"), nullptr, [this, g, here] {
    CLICK, popLayer();
    if (!here) return sys.library.forget(g.man.id, g.serial);
    ask(L("Desinstalar", "Uninstall"), format(L("Se borrará %s de %s. Tus partidas se conservan.", "%s will be deleted from %s. Your saves are kept."), (const char*)g.man.name, (const char*)g.drive).c_str(), L("Desinstalar", "Uninstall"), [this, g] {
      sys.later([this, g] {
        std::string e;
        const bool ok = sys.library.uninstall(g, e);
        sys.note(ok ? 1 : 3, ok ? format(L("%s se ha desinstalado.", "%s was uninstalled."), (const char*)g.man.name) : e);
      });
    }, true);
  }, &img_ico_papelera_18);
  button(o, 248, 216, 150, L("Cerrar", "Close"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  setFocus(controls()[0]);
}

// ---- Instalar ---------------------------------------------------------------------------------------
void Ui::installFlow() {
  if (sys.working) return jobDialog();
  std::vector<Package> l;
  for (const Package& p : sys.library.packages())
    if (!p.man.system) l.push_back(p);
  if (l.empty()) return inform(L("Instalar desde USB", "Install from USB"), L("No se ha encontrado ningún paquete .spg.\n\nCopia el archivo .spg del juego en una memoria con formato FAT32 y conéctala: aparecerá aquí sola.", "No .spg package was found.\n\nCopy the game's .spg file to a FAT32 drive and connect it: it will show up here."));
  if (l.size() == 1) return installPackage(l[0]);
  lv_obj_t* o = dialog(520, 340, L("Paquetes encontrados", "Packages found"));
  lv_obj_t* z = scroller(o, 16, 52, 488, 234);
  lv_obj_set_style_pad_all(z, 5, 0);
  int y = 0;
  for (const Package& p : l) {
    row(z, y, 474, p.man.name, (std::string(p.man.version) + "  ·  " + (const char*)sys.vols.at(p.slot).info().name).c_str(), [this, p] { CLICK, popLayer(), installPackage(p); }, &img_ico_mando_18);
    y += 44;
  }
  button(o, 348, 292, 150, L("Cancelar", "Cancel"), [this] { popLayer(); });
  setFocus(controls()[0]);
}
void Ui::installPackage(const Package& p) {
  if (!p.problem.empty()) return inform(p.man.name, p.problem);
  lv_obj_t* o = dialog(560, 280, L("Instalar juego", "Install game"));
  const std::string key = std::string("paquete/") + (const char*)p.man.id + "/" + (const char*)p.man.version;
  auto pic = [this, o, key, p](bool make) {
    const Art* a = artOf(p.slot, key, (const char*)p.man.cover, (const char*)p.man.icon, p.path);
    if (a || make) picture(o, 22, 54, 232, 130, a ? &a->cover : nullptr, 9);
    return a != nullptr;
  };
  const bool have = pic(true);
  text(o, 272, 52, p.man.name, f16);
  const Volume& v = sys.vols.at(p.slot);
  Str<200> t;
  t.fmt(L("Versión %s\n%s\nOcupa %s\nOrigen: %s\n%s", "Version %s\n%s\nSize: %s\nSource: %s\n%s"), (const char*)p.man.version, (const char*)p.man.developer, sizeText(p.unpacked).c_str(), (const char*)v.info().name, trustText(p.trust));
  wrapped(o, 272, 78, 270, t, f12);
  button(o, 212, 226, 150, L("Cancelar", "Cancel"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  lv_obj_t* y = button(o, 376, 226, 162, L("Elegir destino", "Choose where"), [this, p] {
    CLICK, popLayer();
    destination(p.man.name, p.unpacked, [this, p](int s) { return sys.installer.check(p, s); }, [this, p](int s) {
      if (sys.startInstall(p, s)) jobDialog();
    });
  }, nullptr, true);
  setFocus(y);
  if (!have) live_ = [this, pic] { if (pic(false)) live_ = {}; };
}
void Ui::destination(const char* name, uint64_t need, const std::function<DestinationCheck(int)>& check, std::function<void(int)> f) {
  lv_obj_t* o = dialog(600, 372, L("¿Dónde quieres instalar este juego?", "Where do you want to install this game?"));
  text(o, 22, 42, format(L("%s ocupa %s.", "%s takes %s."), name, sizeText(need).c_str()).c_str(), f12, c::Dim);
  lv_obj_t* z = scroller(o, 16, 64, 568, 250);
  lv_obj_set_style_pad_all(z, 5, 0);
  int y = 0;
  for (int i = 0; i < Volumes::kMax; ++i) {
    Volume& v = sys.vols.at(i);
    if (!v.ready()) continue;
    const DestinationCheck k = check(i);
    lv_obj_t* r = panel(z, 0, y, 554, 54);
    icon(r, 12, 10, driveIcon(v.info().kind, true), k.ok ? 0x9CC2FF : c::Faint);
    text(r, 60, 9, v.info().kind == DriveKind::Internal ? kindName(DriveKind::Internal) : (const char*)v.info().name, f14);
    text(r, 60, 29, k.ok ? format(L("%s  ·  %s libres", "%s  ·  %s free"), kindName(v.info().kind), sizeText(k.free).c_str()).c_str() : k.why.c_str(), f12, k.ok ? c::Dim : c::Amber);
    if (k.ok) lv_obj_align(icon(r, 0, 0, &img_ico_sig_18), LV_ALIGN_RIGHT_MID, -10, 0);
    control(r, [this, f, i] { CLICK, popLayer(), f(i); });
    enable(r, k.ok);
    y += 60;
  }
  button(o, 430, 322, 150, L("Cancelar", "Cancel"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  setFocus(controls()[0]);
}
void Ui::jobDialog() {
  lv_obj_t* o = dialog(480, 216, sys.jobTitle);
  lv_obj_t *what = text(o, 22, 52, "", f14, c::Dim), *b = bar(o, 22, 82, 436, 8), *n = text(o, 22, 100, "", f12, c::Dim);
  lv_obj_t* pause = button(o, 22, 160, 136, L("Pausar", "Pause"), [this] { CLICK, sys.job.pause = !sys.job.pause; }, &img_ico_pausa_18);
  lv_obj_t* cancel = button(o, 170, 160, 136, L("Cancelar", "Cancel"), [this] { CLICK, sys.job.cancel = true; });
  button(o, 318, 160, 140, L("Segundo plano", "Background"), [this] { CLICK, popLayer(); }, nullptr, true);
  auto up = [this, what, b, n, pause, cancel, o] {
    const JobState& j = sys.job;
    static const char* const E[] = {"", "Comprobando el paquete...", "Descargando...", "Copiando...", "Comprobando la copia...", "Terminando..."}, *const I[] = {"", "Checking the package...", "Downloading...", "Copying...", "Verifying the copy...", "Finishing..."};
    if (!sys.working) {  // resultado en la misma ventana
      lv_obj_clean(o);
      const bool ok = sys.jobError.empty(), upd = sys.jobTitle.is("SunPlay OS"), mod = sys.jobTitle.is("ESP32-C6");
      text(o, 22, 18, sys.jobTitle, f16);
      icon(o, 22, 56, ok ? &img_ico_ok_34 : &img_ico_aviso_34, ok ? c::Green : c::Red);
      wrapped(o, 70, 58, 388, ok ? upd ? L("Actualización lista. Al reiniciar arrancará la versión nueva.", "Update ready. The new version starts after a restart.") : mod ? L("Módulo Wi-Fi actualizado. Vuelve a conectarte a tu red.", "Wi-Fi module updated. Connect to your network again.") : L("Instalado y listo para jugar.", "Installed and ready to play.") : sys.jobError.c_str(), f14, c::Text);
      if (ok && upd) button(o, 158, 160, 146, L("Reiniciar ahora", "Restart now"), [this] { CLICK, sys.restart(); });
      lv_obj_t* k = button(o, 318, 160, 140, L("Aceptar", "OK"), [this, ok, upd, mod] {
        CLICK, popLayer();
        if (ok && !upd && !mod && page_ == Page::Home) go(Page::Library);
      }, nullptr, true);
      focus_ = nullptr, live_ = {}, setFocus(k);
      return;
    }
    const int s = j.step;
    lv_label_set_text(what, j.cancel ? L("Cancelando...", "Cancelling...") : j.pause ? L("En pausa", "Paused") : (englishUi ? I : E)[s < 6 ? s : 0]);
    lv_bar_set_value(b, j.percent() * 10, LV_ANIM_ON);
    const uint32_t r = j.rateKb;
    std::string t = format("%d %%  ·  %s / %s", j.percent(), sizeText((uint64_t)j.doneKb << 10).c_str(), sizeText((uint64_t)j.totalKb << 10).c_str());
    if (r && !j.pause) {
      const uint32_t left = (j.totalKb > j.doneKb ? j.totalKb - j.doneKb : 0) / r;
      t += format("  ·  %u,%u MB/s  ·  %u:%02u", (unsigned)(r / 1024), (unsigned)(r % 1024 * 10 / 1024), (unsigned)(left / 60), (unsigned)(left % 60));
    }
    lv_label_set_text(n, t.c_str());
    enable(pause, s >= JobState::Downloading && s <= JobState::Verifying), enable(cancel, s != JobState::Finishing && !j.cancel);
  };
  setFocus(controls().back());
  up();
  live_ = up;
}

// ---- Tienda -------------------------------------------------------------------------------------------
void Ui::store(lv_obj_t* b) {
  text(b, 28, 4, "SunPlay Store", f22);
  const Catalog k = sys.store.catalog();
  auto empty = [&](const lv_image_dsc_t* i, const char* t, const char* s, const char* act, Fn f) {
    lv_obj_t* o = panel(b, 170, 76, 460, 230);
    lv_obj_align(icon(o, 0, 0, i, 0x8FB7FF), LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_align(text(o, 0, 0, t, f16), LV_ALIGN_TOP_MID, 0, 72);
    lv_obj_t* w = wrapped(o, 40, 100, 380, s, f12);
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
    if (act) button(o, 130, 176, 200, act, std::move(f), nullptr, true);
  };
  auto refresh = [this] { sys.later([this, u = sys.storeUrl(), on = sys.monitor.wifi.state == WifiState::Online] { sys.store.refresh(u, on); }); };
  if (sys.storeUrl().empty())
    return empty(&img_ico_tienda_34, L("La tienda aún no tiene servidor", "The store has no server yet"), L("Escribe la dirección del catálogo cuando esté publicado. Mientras tanto, instala GTA Retro P4 desde una memoria USB.", "Enter the catalog address once it is published. Meanwhile, install GTA Retro P4 from a USB drive."),
                 L("Configurar servidor", "Set up server"), [this, refresh] {
                   CLICK, prompt(L("Dirección del catálogo (https://...)", "Catalog address (https://...)"), "https://", false, 199, [this, refresh](const char* v) {
                     if (Store::resolve("", v).empty()) return inform("SunPlay Store", L("La dirección debe empezar por https://", "The address must start with https://"));
                     sys.settings.storeUrl = v, sys.settingsChanged(), refresh(), rebuild();
                   });
                 });
  if (sys.monitor.wifi.state != WifiState::Online)
    return empty(&img_ico_sinwifi_34, L("Sin conexión", "Not connected"), L("Conéctate a una red Wi-Fi para ver el catálogo.", "Connect to a Wi-Fi network to see the catalog."), L("Conectar", "Connect"), [this] { CLICK, page_ = Page::Settings, sub(L("Red", "Network"), &Ui::wifiPage); });
  if (k.state == Catalog::State::Loading) return empty(&img_ico_bajar_34, L("Cargando el catálogo...", "Loading the catalog..."), "", nullptr, {});
  if (k.state != Catalog::State::Ready) return empty(&img_ico_aviso_34, L("No se puede abrir la tienda", "The store cannot be opened"), k.error.c_str(), L("Reintentar", "Retry"), [this, refresh] { CLICK, refresh(); });
  if (k.games.empty()) return empty(&img_ico_tienda_34, L("El catálogo está vacío", "The catalog is empty"), "", nullptr, {});
  lv_obj_t* z = scroller(b, 20, 40, 760, 368);
  int y = 6;
  for (const StoreItem& i : k.games) {
    lv_obj_t* o = panel(z, 8, y, 736, 196);
    Game mine;
    const bool have = sys.library.find(i.man.id, mine);
    picture(o, 14, 13, 300, 168, have && art(mine) ? &art(mine)->cover : nullptr, 9);
    text(o, 332, 12, i.man.name, f22);
    text(o, 332, 44, format(L("Versión %s  ·  %s", "Version %s  ·  %s"), (const char*)i.man.version, (const char*)i.man.developer).c_str(), f12, c::Dim);
    text(o, 332, 62, format(L("Descarga %s  ·  Instalado %s", "Download %s  ·  Installed %s"), sizeText(i.size).c_str(), sizeText(i.unpacked).c_str()).c_str(), f12, c::Dim);
    lv_obj_t* d = wrapped(o, 332, 84, 388, i.man.description.c_str(), f12, 0xC4CCDE);
    lv_label_set_long_mode(d, LV_LABEL_LONG_DOT), lv_obj_set_height(d, 54);
    const bool newer = have && compareVersions(i.man.version, mine.man.version) > 0;
    if (have && !newer && mine.state == Game::State::Ready) {
      icon(o, 334, 155, &img_ico_ok_18, c::Green), text(o, 358, 156, L("Ya está instalado", "Already installed"), f13, c::Green);
      button(o, 540, 147, 180, L("Descargar otra vez", "Download again"), [this, i] { CLICK, destination(i.man.name, i.unpacked + i.size, [this, i](int s) { DestinationCheck c; Volume& v = sys.vols.at(s); uint64_t t; c.need = i.size + i.unpacked + (4 << 20); c.ok = v.space(t, c.free) && c.free >= c.need; if (!c.ok) c.why = format(L("Hacen falta %s y hay %s.", "It needs %s and there is %s."), sizeText(c.need).c_str(), sizeText(c.free).c_str()); return c; }, [this, i](int s) { if (sys.startDownload(i, s)) jobDialog(); }); });
    } else
      button(o, 332, 147, 180, newer ? L("Actualizar", "Update") : L("Descargar", "Download"), [this, i] {
        CLICK;
        if (sys.working) return jobDialog();
        if (const char* w = compatible(i.man)) return inform(i.man.name, w);
        // Mientras se instala conviven el paquete descargado y el juego
        destination(i.man.name, i.unpacked + i.size, [this, i](int s) {
          DestinationCheck c;
          Volume& v = sys.vols.at(s);
          uint64_t t;
          c.need = i.size + i.unpacked + (4 << 20) - Downloader::partial(v, i), c.ok = v.space(t, c.free) && c.free >= c.need;
          if (!c.ok) c.why = format(L("Hacen falta %s y hay %s.", "It needs %s and there is %s."), sizeText(c.need).c_str(), sizeText(c.free).c_str());
          return c;
        }, [this, i](int s) { if (sys.startDownload(i, s)) jobDialog(); });
      }, &img_ico_bajar_18, true);
    y += 204;
  }
}

// ---- Almacenamiento --------------------------------------------------------------------------------------
void Ui::storage(lv_obj_t* b) {
  text(b, 28, 4, L("Almacenamiento", "Storage"), f22);
  button(b, 502, 3, 130, L("Partidas", "Saves"), [this] { CLICK, sub(L("Partidas", "Saves"), &Ui::savesPage); }, &img_ico_guardar_18);
  button(b, 642, 3, 130, L("Buscar", "Rescan"), [this] { CLICK, toast(0, L("Buscando juegos y paquetes...", "Looking for games and packages...")), sys.later([this] { sys.hal.probeCard(), sys.library.rescan(); }); }, &img_ico_girar_18);
  lv_obj_t* z = scroller(b, 20, 40, 760, 370);
  int y = 6, n = 0;
  for (int i = 0; i < Volumes::kMax; ++i) {
    Volume& v = sys.vols.at(i);
    if (!v.known() || (!v.ready() && !sys.host.uses(i))) continue;
    const DriveInfo& d = v.info();
    uint64_t total = 0, free = 0;
    v.space(total, free);
    lv_obj_t* o = panel(z, 8, y, 736, 82);
    icon(o, 18, 23, driveIcon(d.kind, true), 0x9CC2FF);
    text(o, 70, 11, d.kind == DriveKind::Internal ? kindName(d.kind) : (const char*)d.name, f16);
    text(o, 70, 33, format("%s  ·  %s  ·  %s%s", kindName(d.kind), (const char*)d.fs, v.ready() ? L("Conectada", "Connected") : L("Desconectada", "Disconnected"), d.slow ? L("  ·  USB a 12 Mbit/s", "  ·  USB at 12 Mbit/s") : "").c_str(), f12, c::Dim);
    lv_bar_set_value(bar(o, 70, 58, 220, 6, total && free < total / 10 ? c::Amber : c::Blue), total ? (int)((total - free) * 1000 / total) : 0, LV_ANIM_OFF);
    text(o, 302, 53, format(L("%s libres de %s", "%s free of %s"), sizeText(free).c_str(), sizeText(total).c_str()).c_str(), f12, c::Dim);
    button(o, 484, 23, 116, L("Archivos", "Files"), [this, i] { CLICK, dirSlot_ = i, dir_ = "", sub(L("Archivos", "Files"), &Ui::filesPage); }, &img_ico_carpeta_18);
    if (d.kind != DriveKind::Internal)
      button(o, 610, 23, 112, L("Expulsar", "Eject"), [this, i] {
        CLICK;
        if (sys.working) return inform(L("Expulsar", "Eject"), L("Espera a que termine la instalación en curso.", "Wait for the current install to finish."));
        const bool ok = sys.vols.eject(i);
        sys.library.driveLost(i);
        toast(ok ? 1 : 3, ok ? L("Ya puedes desconectar la unidad.", "You can now unplug the drive.") : L("No se ha podido expulsar.", "It could not be ejected.")), rebuild();
      });
    y += 90, ++n;
  }
  wrapped(z, 12, y, 720, L("Se admiten FAT16 y FAT32 con tabla de particiones MBR. exFAT, NTFS y GPT no son compatibles con esta placa. Nada se formatea ni se copia por su cuenta.", "FAT16 and FAT32 with an MBR partition table are supported. exFAT, NTFS and GPT are not. Nothing is ever formatted or copied on its own."), f12, c::Faint);
}
void Ui::filesPage(lv_obj_t* b) {
  Volume& v = sys.vols.at(dirSlot_);
  std::vector<Entry> l;
  if (!v.list(dir_.c_str(), l, 300)) dir_ = "", v.list("", l, 300);
  std::sort(l.begin(), l.end(), [](const Entry& x, const Entry& y) { return x.dir != y.dir ? x.dir : strcasecmp(x.name.c_str(), y.name.c_str()) < 0; });
  text(b, 190, 11, (std::string(v.info().name) + (dir_.empty() ? "" : " / " + dir_)).c_str(), f12, c::Dim);
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  int y = 6;
  if (!dir_.empty()) lv_obj_set_x(row(z, y, 736, L("Carpeta anterior", "Parent folder"), nullptr, [this] { CLICK, dir_ = dir_.rfind('/') == std::string::npos ? "" : dir_.substr(0, dir_.rfind('/')), focus_ = nullptr, rebuild(); }, &img_ico_ant_18), 8), y += 43;
  for (const Entry& e : l) {
    lv_obj_t* r = row(z, y, 736, e.name.c_str(), e.dir ? "" : sizeText(e.size).c_str(), [this, e] {
      CLICK;
      const std::string p = dir_.empty() ? e.name : dir_ + "/" + e.name;
      if (e.dir) dir_ = p, focus_ = nullptr, rebuild();
      else fileMenu(dirSlot_, p, e);
    }, e.dir ? &img_ico_carpeta_18 : &img_ico_archivo_18);
    lv_obj_set_x(r, 8);
    y += 43;
  }
  if (l.empty()) text(z, 14, y + 6, L("Carpeta vacía", "Empty folder"), f13, c::Faint);
}
void Ui::fileMenu(int slot, const std::string& path, const Entry& e) {
  // Lo que administra el sistema se cambia desde su sitio (biblioteca, partidas), no aqui
  const bool ours = !strncasecmp(path.c_str(), "SunPlay/", 8) && strncasecmp(path.c_str(), "SunPlay/paquetes/", 17), pkg = path.size() > 4 && !strcasecmp(path.c_str() + path.size() - 4, ".spg");
  lv_obj_t* o = dialog(420, 262, e.name.c_str());
  lv_obj_t* z = stack(o, 22, 52, 376, 150);
  enable(row(z, 0, 376, L("Instalar", "Install"), nullptr, [this, slot, path] {
    CLICK, popLayer();
    for (const Package& p : sys.library.packages())
      if (p.slot == slot && p.path == path) return p.man.system ? (void)(page_ = Page::Settings, sub(L("Actualizaciones", "Updates"), &Ui::updatePage)) : installPackage(p);
    inform(L("Instalar", "Install"), L("Mueve el paquete a la raíz de la unidad y pulsa Buscar en Almacenamiento.", "Move the package to the drive's root folder and press Rescan in Storage."));
  }, &img_ico_mando_18), pkg);
  row(z, 46, 376, L("Copiar a otra unidad", "Copy to another drive"), nullptr, [this, slot, path, e] {
    CLICK, popLayer();
    std::vector<std::string> n;
    std::vector<int> s;
    for (int i = 0; i < Volumes::kMax; ++i)
      if (sys.vols.at(i).ready() && i != slot) n.push_back(std::string(sys.vols.at(i).info().name)), s.push_back(i);
    if (n.empty()) return inform(L("Copiar", "Copy"), L("Conecta otra unidad.", "Connect another drive."));
    choose(L("Copiar a", "Copy to"), n, -1, [this, slot, path, e, s](int k) {
      const int to = s[(size_t)k];
      if (sys.vols.at(to).size(e.name.c_str()) >= 0) return inform(L("Copiar", "Copy"), L("Ya hay un archivo con ese nombre.", "A file with that name already exists."));
      toast(0, L("Copiando...", "Copying..."));
      sys.later([this, slot, path, e, to] {
        uint64_t t, f;
        const bool room = sys.vols.at(to).space(t, f) && f > e.size + (1 << 20);
        const bool ok = room && copyFile(sys.vols.at(slot), path, sys.vols.at(to), e.name);
        sys.note(ok ? 1 : 3, ok ? format(L("%s copiado y comprobado.", "%s copied and verified."), e.name.c_str()) : room ? L("No se ha podido copiar.", "Copy failed.") : L("No hay sitio en la unidad.", "Not enough space on the drive."));
      });
    });
  }, &img_ico_archivo_18);
  enable(row(z, 92, 376, L("Borrar", "Delete"), nullptr, [this, slot, path, e] {
    CLICK, popLayer();
    ask(L("Borrar archivo", "Delete file"), format(L("%s se borrará para siempre.", "%s will be deleted forever."), e.name.c_str()).c_str(), L("Borrar", "Delete"), [this, slot, path] {
      const bool ok = sys.vols.at(slot).remove(path.c_str());
      toast(ok ? 1 : 3, ok ? L("Archivo borrado.", "File deleted.") : L("No se ha podido borrar.", "It could not be deleted.")), rebuild();
      if (ok) sys.later([this, slot] { sys.library.scan(slot); });
    }, true);
  }, &img_ico_papelera_18), !ours);
  button(o, 248, 214, 150, L("Cerrar", "Close"), [this] { sys.audio.play(Sound::Back), popLayer(); });
  setFocus(controls()[0]);
}
void Ui::savesPage(lv_obj_t* b) {
  lv_obj_t* z = scroller(b, 20, 44, 760, 366);
  int y = 6;
  for (const SaveSet& s : sys.saves.list()) {
    Game g;
    const std::string name = sys.library.find(s.game, g) ? (const char*)g.man.name : (const char*)s.game;
    std::string who = format(L("Perfil %d", "Profile %d"), s.profile);
    for (const Profile& p : sys.profiles.all())
      if (p.id == s.profile) who = (const char*)p.name;
    lv_obj_t* r = row(z, y, 736, name.c_str(), format("%s  ·  %s  ·  %s", who.c_str(), kindName(sys.vols.at(s.slot).info().kind), sizeText(s.bytes).c_str()).c_str(), [this, s, name] {
      CLICK;
      lv_obj_t* o = dialog(430, 306, name.c_str());
      lv_obj_t* q = stack(o, 22, 52, 386, 190);
      row(q, 0, 386, L("Comprobar la copia", "Check the backup"), nullptr, [this, s] {
        CLICK, popLayer(), sys.later([this, s] {
          const auto h = sys.saves.check(sys.vols.at(s.slot), s.profile, s.game);
          sys.note(h == Saves::Health::Damaged ? 3 : h == Saves::Health::NoBackup ? 2 : 1, h == Saves::Health::Good ? L("Partidas y copia coinciden.", "Saves and backup match.") : h == Saves::Health::Changed ? L("La copia está bien; hay partidas más recientes.", "The backup is fine; there are newer saves.") : h == Saves::Health::Damaged ? L("La copia está dañada.", "The backup is damaged.") : L("Aún no hay copia: se hace al salir del juego.", "No backup yet: it is made when you quit the game."));
        });
      }, &img_ico_escudo_18);
      row(q, 46, 386, L("Recuperar la última copia", "Restore the last backup"), nullptr, [this, s] {
        CLICK, popLayer(), ask(L("Recuperar partidas", "Restore saves"), L("Las partidas actuales se cambiarán por las de la última copia comprobada.", "Current saves will be replaced by the last verified backup."), L("Recuperar", "Restore"), [this, s] {
          sys.later([this, s] {
            std::string e;
            const bool ok = sys.saves.restore(sys.vols.at(s.slot), s.profile, s.game, e);
            sys.note(ok ? 1 : 3, ok ? L("Partidas recuperadas.", "Saves restored.") : e);
          });
        });
      }, &img_ico_girar_18);
      row(q, 92, 386, L("Copiar a otra unidad", "Copy to another drive"), nullptr, [this, s] {
        CLICK, popLayer();
        std::vector<std::string> n;
        std::vector<int> d;
        for (int i = 0; i < Volumes::kMax; ++i)
          if (sys.vols.at(i).ready() && i != s.slot) n.push_back(std::string(sys.vols.at(i).info().name)), d.push_back(i);
        if (n.empty()) return inform(L("Copiar", "Copy"), L("Conecta otra unidad.", "Connect another drive."));
        choose(L("Copiar a", "Copy to"), n, -1, [this, s, d](int k) {
          sys.later([this, s, to = d[(size_t)k]] {
            std::string e;
            const bool ok = sys.saves.exportTo(s, to, e);
            sys.note(ok ? 1 : 3, ok ? L("Partidas copiadas y comprobadas.", "Saves copied and verified.") : e);
          });
        });
      }, &img_ico_usb_18);
      row(q, 138, 386, L("Borrar", "Delete"), nullptr, [this, s, name] {
        CLICK, popLayer(), ask(L("Borrar partidas", "Delete saves"), format(L("Se borrarán las partidas de %s y su copia. No se pueden recuperar.", "The saves of %s and their backup will be deleted for good."), name.c_str()).c_str(), L("Borrar", "Delete"), [this, s] { toast(sys.saves.remove(s) ? 1 : 3, L("Partidas borradas.", "Saves deleted.")), rebuild(); }, true);
      }, &img_ico_papelera_18);
      button(o, 258, 256, 150, L("Cerrar", "Close"), [this] { sys.audio.play(Sound::Back), popLayer(); });
      setFocus(controls()[0]);
    }, &img_ico_guardar_18);
    lv_obj_set_x(r, 8), y += 43;
  }
  if (y == 6) text(z, 14, 12, L("Todavía no hay partidas guardadas.", "No saved games yet."), f14, c::Faint);
}
}  // namespace sp::ui
