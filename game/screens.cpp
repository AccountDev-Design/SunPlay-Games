// Pantallas: launcher, instalador, carga, menus, tiendas y telefono.
#include <cstdio>
#include <cstring>
#include "game/game.h"
namespace gp4 {
using namespace theme;
using St = Content::State;
static const char* cash(int n, char (&b)[16]) {  // 12.350 $
  const char* sg = n < 0 ? "-" : "";
  const int a = n < 0 ? -n : n;
  if (a >= 1000000) snprintf(b, sizeof b, "%s%d.%03d.%03d $", sg, a / 1000000, a / 1000 % 1000, a % 1000);
  else if (a >= 1000) snprintf(b, sizeof b, "%s%d.%03d $", sg, a / 1000, a % 1000);
  else snprintf(b, sizeof b, "%s%d $", sg, a);
  return b;
}
const char* Game::clock(char (&b)[16]) const {
  const int m = (int)(s->weather.hour() * 60);
  snprintf(b, sizeof b, "%02d:%02d", m / 60 % 24, m % 60);
  return b;
}
int Game::percent(const SaveData& d) {
  int k = 0;
  for (int i = 0; i < kMissions; ++i) k += (d.missions >> i & 1) * 8;
  for (int i = 0; i < kSpots; ++i) k += (d.spots >> i & 1) * 2;
  for (int i = 0; i < kCircuits; ++i) k += (d.races >> i & 1) * 4;
  return k > 100 ? 100 : k;
}

// ---- Launcher --------------------------------------------------------------------------
void Game::scrLauncher() {
  FileSystem& fs = *plat->usb();
  const bool here = fs.present();
  if (here != usbHere_) usbHere_ = here, checked_ = false, usbT_ = time_;
  if (here && !checked_ && time_ - usbT_ > .3f && queue->idle()) {
    checked_ = true;
    found_ = -2;
    content.prog.state = (uint8_t)St::Working;
    queue->post(doCheck, this), queue->post(doFind, this);
  }
  const char* crash = plat->crash();  // el arranque anterior no termino bien
  drawTitle(h_, 160, crash ? 2 : 12, fminf(1, time_ / 1.2f));
  if (crash) h_.textC(160, 64, crash, Coral);
  const St st = !here ? St::NoDrive : content.state();
  const int found = found_.load(std::memory_order_acquire);
  const bool wait = here && (!checked_ || st == St::Working || st == St::Unknown || found == -2);

  page_ = wait || !here ? 0 : st == St::Ready ? 1 : 2;  // al cambiar la lista, la seleccion vuelve arriba

  // Estado de la unidad
  ui.panel(170, 74, 142, 92, plat->hosted() ? "Archivos del juego" : "Unidad USB");
  char a[24], b[24];
  if (!here) {
    if (const char* n = plat->driveNote()) h_.text(176, 90, "No se puede usar", Coral), ui.wrap(176, 101, 132, n, Dim);
    else ui.wrap(176, 90, 130, "No hay ninguna unidad conectada.\nConecta la memoria USB con el juego.", Dim);
  } else {
    h_.text(176, 90, "Conectada", Green);
    if (!wait && spTotal_) {
      h_.printf(176, 101, Dim, "%s %s", fs.format(), sizeText(spTotal_, a, sizeof a));
      h_.printf(176, 111, Dim, "Libres: %s", sizeText(spFree_, b, sizeof b));
    }
    const char* t = wait ? "Comprobando..." : content.prog.text;
    ui.wrap(176, 125, 132, t, wait ? Sand : st == St::Ready ? Green : Coral);
  }
  h_.printf(6, h_.h - 9, Off, plat->hosted() ? "Versión %s   Contenido %u" : "Firmware %s   Contenido %u", plat->version(), (unsigned)kContentVersion);

  ui.list(8, 80, 154, 8);
  if (wait || !here) {
    ui.item(here ? "Comprobando la unidad" : "Esperando la unidad USB", nullptr, false);
  } else if (st == St::Ready) {
    if (ui.item("Jugar")) loaded_ ? toMenu() : startLoading();
    if (ui.item("Ver la introducción")) {
      cfg.introSeen = 0;
      replay_ = true;
      if (!loaded_) startLoading();
      else toMenu();
    }
    if (ui.item("Comprobar los archivos")) {
      content.prog.state = (uint8_t)St::Working;
      queue->post(doDeep, this);
      go(Screen::Install);
      page_ = 1;
    }
    if (!plat->hosted() && ui.item("Reinstalar", nullptr, found >= 0)) ask("", "Reinstalar", ACT_INSTALL);
    if (ui.item("Medir rendimiento")) startBench();
  } else if (!plat->hosted() && ui.item("Instalar el juego", nullptr, found >= 0))
    ask("", "Instalar", ACT_INSTALL);
  if (here && !wait && ui.item("Volver a comprobar")) checked_ = false;
  if (plat->hosted()) {
    if (ui.item("Salir a SunPlay OS") || ui.back()) plat->leave();
  } else if (ui.item("Prueba de la placa")) go(Screen::Board);
  ui.endList();
  if (here && !wait && st != St::Ready && plat->hosted())
    ui.wrap(8, 118, 156, "Vuelve a instalar el juego desde la biblioteca de SunPlay OS. Tus partidas se conservan.", Dim);
  else if (here && !wait && found < 0 && st != St::Ready)
    ui.wrap(8, 118, 156, "No hay ningún paquete GTARETRO.PKG en la unidad. Prepárala en el PC con \"preparar_usb.py\" y vuelve a conectarla.", Dim);
}
void Game::scrInstall() {
  const Content::Progress& p = content.prog;
  const St st = content.state();
  const bool verify = page_ == 1;
  drawTitle(h_, 160, 12, 1);
  ui.panel(30, 72, 260, 84, verify ? "Comprobación completa" : "Instalación");
  const uint32_t done = p.done, total = p.total ? p.total.load() : 1;
  if (st == St::Working) {
    static const char* const P[] = {"Comprobando", "Copiando", "Verificando", "Terminando"};
    const int f = p.file, n = p.files;
    h_.printf(40, 90, White, "%s archivo %d de %d", P[p.phase & 3], f + 1 < 1 ? 1 : f + 1, n < 1 ? 1 : n);
    const Manifest& m = verify ? content.man : content.pkg;
    if (f >= 0 && f < (int)m.files) h_.text(40, 101, m.file[f].name, Dim);
    ui.bar(41, 114, 238, 7, (float)done / (float)total, Coral);
    char a[16], b[16];
    h_.printf(40, 125, Dim, "%s de %s", sizeText(done, a, sizeof a), sizeText(total, b, sizeof b));
    h_.printf(246, 125, Sand, "%3d %%", (int)(done * 100ull / total));
    h_.text(40, 137, "No desconectes la unidad", Coral);
    ui.list(180, 142, 104, 1);
    if (ui.item("Cancelar", nullptr, p.phase != 3) || ui.back()) content.prog.cancel = true;
    ui.endList();
    return;
  }
  ui.wrap(40, 92, 240, p.text, st == St::Ready ? Green : Coral);
  if (st == St::Error || st == St::Cancelled) ui.wrap(40, 114, 240, "La unidad queda como estaba: no se ha borrado ningún archivo tuyo.", Dim);
  ui.list(160, 142, 124, 1);
  if (ui.item("Continuar") || ui.back()) {
    if (loaded_ && !verify && st == St::Ready) plat->restart();
    checked_ = false;
    go(Screen::Launcher);
  }
  ui.endList();
}
void Game::scrLoading() {
  static const char* const T[] = {"El ratón gira la cámara sin cambiar hacia dónde caminas.", "Los autobuses paran en las marquesinas de las avenidas.", "Con lluvia el asfalto agarra menos: frena antes.",
                                  "La tecla P abre el teléfono: taxis, coches propios y trabajos.", "En el mapa (M) puedes marcar un destino para el GPS.", "Dormir en el apartamento guarda la partida.",
                                  "Los semáforos importan: los demás no siempre te verán."};
  drawTitle(h_, 160, 46, 1);
  ui.bar(71, 116, 178, 5, content.prog.total ? (float)content.prog.done / (float)content.prog.total : 0, Coral);
  h_.textC(160, 127, "Cargando la ciudad", Sand);
  ui.wrap(30, 146, 260, T[((int)(time_ / 4) + (int)(plat->micros() >> 24)) % 7], Dim, true);
}
void Game::scrFatal() {
  ui.panel(30, 50, 260, 80, "No se puede continuar");
  ui.wrap(40, 68, 240, error ? error : "Error desconocido", Coral);
  ui.wrap(40, 90, 240, "Comprueba o reinstala el juego desde el launcher.", Dim);
  ui.list(150, 114, 134, 1);
  if (ui.item("Volver al launcher")) {
    plat->restart();
    checked_ = false, loadStep_ = 0;
    go(Screen::Launcher);
  }
  ui.endList();
}
void Game::scrLost() {
  ui.panel(30, 44, 260, 96, readErr_ ? "Error al leer la unidad USB" : "Unidad USB desconectada");
  FileSystem& fs = *plat->usb();
  const St st = content.state();
  if (!fs.present()) lostStep_ = 0, readErr_ = false;
  else if (lostStep_ == 0 && queue->idle()) {
    lostStep_ = 1;
    content.prog.state = (uint8_t)St::Working;
    queue->post(readErr_ ? doDeep : doCheck, this);  // si no se ha desconectado, hay que buscar que archivo falla
  } else if (lostStep_ == 1 && st != St::Working) {
    if (st == St::Ready && content.man.crc == manCrc_) {
      s->stream.clearError();
      ioOn_ = true;
      if (lostIntro_ || !playing) toMenu();
      else go(Screen::Pause);
      toast(readErr_ ? "La unidad vuelve a responder" : "Unidad reconectada", Green);
      return;
    }
    lostStep_ = st == St::Ready ? 2 : 3;
  }
  if (lostStep_ == 3) {
    ui.wrap(40, 62, 240, content.prog.text, Coral);
    ui.wrap(40, 84, 240, "Reinstala el juego desde el launcher. Tus partidas guardadas se conservan.", White);
  } else {
    ui.wrap(40, 62, 240, playing ? "La partida está en pausa y no se ha perdido nada. Vuelve a conectar la misma unidad para seguir." : "Vuelve a conectar la unidad para seguir.", White);
    const uint32_t all = content.prog.total;
    if (lostStep_ == 1 && readErr_) h_.printf(40, 96, Sand, "Comprobando los archivos: %d %%", all ? (int)(content.prog.done * 100ull / all) : 0);
    else h_.text(40, 96, lostStep_ == 0 ? "Esperando la unidad..." : lostStep_ == 1 ? "Comprobando la unidad..." : "Esta unidad no contiene la misma instalación.", lostStep_ == 2 ? Coral : Sand);
  }
  ui.list(150, 122, 134, 1);
  if (ui.item("Salir al launcher")) {
    content.prog.cancel = true;
    answer(ACT_LAUNCHER);
  }
  ui.endList();
}
void Game::scrConfirm() {
  const bool inst = askAct_ == ACT_INSTALL;
  ui.panel(26, inst ? 22 : 54, 268, inst ? 136 : 74, inst ? "Instalar en la unidad USB" : "Confirmar");
  if (inst) {  // antes de escribir: que unidad es, que se va a hacer y que no
    char a[16], b[16], c[16];
    h_.printf(34, 38, White, "Unidad: %s de %s", plat->usb()->format(), sizeText(spTotal_, a, sizeof a));
    h_.printf(34, 48, White, "Libres: %s   Hacen falta: %s", sizeText(spFree_, b, sizeof b), sizeText((uint64_t)content.bytes(content.pkg) + 4000000, c, sizeof c));
    h_.printf(34, 58, White, "Origen: %s", found_.load() == 100 ? "GTARETRO.PKG de esta misma unidad" : "GTARETRO.PKG de otra unidad");
    int y = ui.wrap(34, 74, 250, "Se crearán archivos solo dentro de la carpeta \"gp4\". La unidad no se formatea y tus demás archivos no se tocan.", Sand);
    if (content.state() != St::Missing) ui.wrap(34, y + 3, 250, "Se sustituirán los archivos de la instalación anterior. Las partidas guardadas se conservan.", Coral);
  } else
    ui.wrap(34, 72, 250, ask_, White);
  ui.list(150, inst ? 134 : 106, 138, 2);
  const bool no = ui.item("Cancelar"), yes = ui.item(askYes_);
  ui.endList();
  if (no || ui.back()) close();
  else if (yes) {
    const int a = askAct_;
    close();
    answer(a);
  }
}

// ---- Menus -----------------------------------------------------------------------------
void Game::scrMain() {
  h_.blend(0, 0, 148, h_.h, Night, 17);
  h_.fill(148, 0, 1, h_.h, Plum);
  // Titulo pequeno en la columna del menu
  h_.text(13, 14, "GTA RETRO", Night, 2), h_.text(12, 13, "GTA RETRO", Sand, 2);
  h_.fill(12, 31, 130, 1, Teal);
  h_.text(124, 13, "P4", Coral, 2);
  h_.text(12, 37, "Bahía Aurora", Dim);
  const int last = saves.newest();
  bool any = false;
  for (auto& q : saves.slot) any |= q.used;
  ui.list(6, 58, 138, 8);
  if (ui.item("Continuar", nullptr, last >= 0)) loadSlot(last);
  if (ui.item("Nueva partida")) {
    if (any) ask("¿Empezar una partida nueva? Las partidas guardadas no se borran, pero la automática se irá sustituyendo.", "Empezar", ACT_NEW);
    else newGame();
  }
  if (ui.item("Cargar partida", nullptr, any)) saveMode_ = 0, open(Screen::Slots);
  if (ui.item("Opciones")) open(Screen::Options);
  if (ui.item("Configuración gráfica")) open(Screen::Graphics);
  if (ui.item("Controles")) open(Screen::Keys);
  if (ui.item("Créditos")) open(Screen::Credits);
  if (ui.item("Salir al launcher")) ask("¿Volver al launcher?", "Salir", ACT_LAUNCHER);
  ui.endList();
  if (last >= 0 && ui.selected() == 0) {
    const SaveData& d = saves.slot[last].data;
    char m[16];
    h_.blend(156, 146, 158, 28, Night, 22);
    h_.text(161, 150, d.place[0] ? d.place : "Bahía Aurora", White);
    h_.printf(161, 161, Sand, "%s  %d %%", cash(d.money, m), percent(d));
  }
  h_.printf(12, h_.h - 11, Off, "Versión %s", plat->version());
}
void Game::scrPause() {
  ui.panel(8, 14, 150, 152, "Pausa");
  char b[16], c[16];
  ui.list(12, 32, 142, 12);
  if (ui.item("Continuar") || ui.back()) go(Screen::Play);
  if (ui.item("Guardar partida", mis->active() ? "en misión" : nullptr, !mis->active() && !saves.busy())) saveMode_ = 1, open(Screen::Slots);
  if (ui.item("Cargar partida")) saveMode_ = 0, open(Screen::Slots);
  if (ui.item("Mapa")) mapX_ = s->where().x, mapZ_ = s->where().z, mapPick_ = false, open(Screen::Map);
  if (ui.item("Estadísticas")) open(Screen::Stats);
  if (ui.item("Opciones")) open(Screen::Options);
  if (ui.item("Configuración gráfica")) open(Screen::Graphics);
  if (ui.item("Controles")) open(Screen::Keys);
  if (mis->active() && ui.item(mis->job == JobKind::Story ? "Cancelar misión" : "Cancelar trabajo")) ask("¿Cancelar lo que estás haciendo? Podrás volver a empezarlo.", "Cancelarlo", ACT_ABORT);
  if (ui.item("Salir al menú")) ask("¿Salir al menú principal? Lo que no hayas guardado se perderá.", "Salir", ACT_MENU);
  ui.endList();
  if (screen != Screen::Pause) return;
  ui.panel(166, 14, 146, 92, "Dani");
  h_.text(172, 32, s->street(), White);
  h_.printf(172, 43, Dim, "Día %d, %s", s->weather.day(), clock(b));
  h_.printf(172, 53, Dim, "%s", kSkyName[(int)s->weather.sky()]);
  h_.printf(172, 67, Sand, "%s", cash(s->eco.money, c));
  if (s->eco.debt) h_.printf(172, 77, Coral, "Multas: %s", cash(s->eco.debt, c));
  SaveData d;
  d.missions = mis->done, d.spots = mis->spots, d.races = mis->races;
  h_.printf(172, 91, Teal, "Completado: %d %%", percent(d));
  if (mis->objective) {
    ui.panel(166, 112, 146, 54, "Objetivo");
    ui.wrap(172, 128, 136, mis->objective, White);
  }
}
void Game::scrSlots() {
  const bool save = saveMode_ == 1;
  page_ = saveMode_;
  ui.panel(8, 14, 304, 152, save ? "Guardar partida" : "Cargar partida");
  static const char* const N[kSlots] = {"Automática", "Ranura 1", "Ranura 2", "Ranura 3"};
  int pick = -1;
  ui.list(12, 32, 146, 5);
  for (int i = 0; i < kSlots; ++i) {
    const auto& q = saves.slot[i];
    char t[16] = "vacía";
    if (q.used) snprintf(t, sizeof t, "%d %%", percent(q.data));
    else if (q.badVersion) snprintf(t, sizeof t, "otra versión");
    if (ui.item(N[i], t, save ? i > 0 : q.used)) pick = i;
  }
  const bool out = ui.item("Volver");
  ui.endList();
  const int k = ui.selected();
  if (k < kSlots && saves.slot[k].used) {
    const SaveData& d = saves.slot[k].data;
    char m[16];
    const int min = (int)(d.played / 60);
    h_.text(170, 34, d.place[0] ? d.place : "Bahía Aurora", White);
    h_.printf(170, 46, Sand, "%s", cash(d.money, m));
    h_.printf(170, 58, Dim, "Día %d, %02d:%02d", (int)d.day, (int)d.hour, (int)(d.hour * 60) % 60);
    h_.printf(170, 70, Dim, "Jugado: %d h %02d min", min / 60, min % 60);
    int n = 0;
    for (int i = 0; i < kMissions; ++i) n += d.missions >> i & 1;
    h_.printf(170, 82, Dim, "Misiones: %d de %d", n, kMissions);
    h_.printf(170, 94, Dim, "Recorrido: %.1f km", d.km);
    if (saves.slot[k].recovered) ui.wrap(170, 110, 136, "Recuperada de la copia de seguridad.", Gold);
  }
  if (out || ui.back()) close();
  else if (pick >= 0) {
    if (!save) {
      if (playing) ask("¿Cargar esta partida? Lo que no hayas guardado se perderá.", "Cargar", ACT_LOAD0 + pick);
      else loadSlot(pick);
    } else if (saves.slot[pick].used)
      ask("Esa ranura ya tiene una partida. ¿Sustituirla?", "Sustituir", ACT_SAVE0 + pick);
    else
      go(Screen::Pause), saveSlot(pick, false);
  }
}
void Game::scrOptions() {
  ui.panel(8, 10, 210, 164, "Opciones");
  static const char* const A[4] = {"no", "cada 2 min", "cada 5 min", "cada 10 min"};
  bool ch = false;
  ui.list(12, 28, 202, 12);
  ch |= ui.level("Música", cfg.music, 0, 10);
  ch |= ui.level("Efectos", cfg.sfx, 0, 10);
  if (ui.choice("Altavoz", cfg.bigSpeaker ? "grande" : "pequeño")) cfg.bigSpeaker ^= 1, ch = true;
  ch |= ui.level("Brillo", cfg.bright, 2, 10);
  ch |= ui.level("Sensibilidad", cfg.sens, 1, 10);
  if (ui.choice("Invertir eje vertical", cfg.invertY ? "sí" : "no")) cfg.invertY ^= 1, ch = true;
  if (ui.choice("Centrar cámara al conducir", cfg.autoCenter ? "sí" : "no")) cfg.autoCenter ^= 1, ch = true;
  if (ui.choice("Minimapa", cfg.minimap ? "sí" : "no")) cfg.minimap ^= 1, ch = true;
  if (const int d = ui.choice("Guardado automático", A[cfg.autosave & 3])) cfg.autosave = (uint8_t)((cfg.autosave + d + 4) & 3), ch = true;
  if (ui.item("Volver a ver la introducción", nullptr, !playing)) {
    s->start({1180, 5, 880}, 0, 7, 3);
    menuCam_.stop(*s);
    intro_.start();
    audio.music(Track::Intro, .1f);
    if (cfgDirty_) saveSettings();
    go(Screen::Intro);
    ui.endList();
    return;
  }
  const bool out = ui.item("Volver");
  ui.endList();
  if (ch) cfgDirty_ = true, applySettings();
  if (out || ui.back()) {
    if (cfgDirty_) saveSettings();
    close();
  }
}
void Game::scrGraphics() {
  ui.panel(8, 14, 210, 128, "Configuración gráfica");
  static const char* const Q[4] = {"rápida", "equilibrada", "automática", "alta"};
  static const char* const T[3] = {"poco", "medio", "completo"};
  static const char* const P[3] = {"poca", "media", "completa"};
  static const char* const F[3] = {"no", "imágenes/s", "detallado"};
  bool ch = false;
  int d;
  ui.list(12, 32, 202, 6);
  if ((d = ui.choice("Calidad", Q[cfg.quality & 3]))) cfg.quality = (uint8_t)((cfg.quality + d + 4) & 3), ch = true;
  if ((d = ui.choice("Tráfico", T[cfg.traffic % 3]))) cfg.traffic = (uint8_t)((cfg.traffic + d + 3) % 3), ch = true;
  if ((d = ui.choice("Gente", P[cfg.people % 3]))) cfg.people = (uint8_t)((cfg.people + d + 3) % 3), ch = true;
  if ((d = ui.choice("Medidor de rendimiento", F[cfg.showFps % 3]))) cfg.showFps = (uint8_t)((cfg.showFps + d + 3) % 3), ch = true;
  if (ui.item("Medir rendimiento (90 s)", nullptr, !playing)) {
    if (cfgDirty_) saveSettings();
    ui.endList();
    startBench();
    return;
  }
  const bool out = ui.item("Volver");
  ui.endList();
  static const char* const E[4] = {"Dibuja menos lejos: la más fluida.", "Distancia intermedia fija.", "Ajusta la distancia de dibujo según el tiempo de cada imagen.", "Máxima distancia: puede bajar de velocidad en zonas densas."};
  ui.wrap(16, 104, 196, E[cfg.quality & 3], Dim);
  if (ch) cfgDirty_ = true, applySettings();
  if (out || ui.back()) {
    if (cfgDirty_) saveSettings();
    close();
  }
}
void Game::scrKeys() {
  ui.panel(8, 8, 304, 164, "Controles");
  if (bindKey_ >= 0) {  // espera una tecla
    h_.textC(160, 70, actionName((Action)bindKey_), Sand);
    h_.textC(160, 86, "Pulsa la tecla o el botón nuevo", White);
    h_.textC(160, 102, "Esc para dejarlo como está", Dim);
    const uint8_t k = in_.rawKey;
    if (!k) return;
    if (k != 0x29) {
      // Si otra accion usaba esa tecla, se intercambian; saltar y freno de mano pueden compartirla.
      for (int i = 0; i < A_COUNT; ++i) {
        const bool share = (i == A_JUMP && bindKey_ == A_BRAKE) || (i == A_BRAKE && bindKey_ == A_JUMP);
        if (i != bindKey_ && cfg.key[i] == k && !share && actionName((Action)i)) cfg.key[i] = cfg.key[bindKey_];
      }
      cfg.key[bindKey_] = k;
      cfgDirty_ = true;
      ui.sound = Ui::Ok;
    }
    bindKey_ = -1;
    return;
  }
  ui.list(12, 26, 292, 13);
  for (int i = 0; i < A_COUNT; ++i) {
    const char* n = actionName((Action)i);
    if (!n) continue;
    char k[24];
    snprintf(k, sizeof k, "%s", keyName(cfg.key[i]));
    if (ui.item(n, k)) bindKey_ = i;
  }
  if (ui.item("Restaurar los controles")) {
    Settings d;
    d.defaults();
    memcpy(cfg.key, d.key, sizeof cfg.key);
    cfgDirty_ = true;
  }
  const bool out = ui.item("Volver");
  ui.endList();
  if (out || ui.back()) {
    if (cfgDirty_) saveSettings();
    close();
  }
}
void Game::scrCredits() {
  static const char* const L[] = {"*GTA RETRO P4", "Un juego de mundo abierto para ESP32-P4", "", "*Idea y dirección", "AccountDev Design", "", "*Motor, mundo, juego y música", "Hechos para este proyecto,", "sin recursos de otros juegos", "",
                                  "*Estudio ficticio", "Faro Nueve", "", "*Con la voz de", "Dani, Inés, Toño, Clara,", "Salina y la Doctora Vega", "", "*Herramientas", "ESP-IDF, Python, NumPy, Shapely", "", "*Aviso",
                                  "Homenaje independiente, sin relación", "con Rockstar Games ni Take-Two.", "", "*Gracias por jugar", "Nos vemos en la bahía"};
  constexpr int N = (int)(sizeof L / sizeof L[0]);
  h_.blend(40, 0, 240, h_.h, Night, 22);
  const float y0 = 170 - t_ * 14;
  for (int i = 0; i < N; ++i) {
    const int y = (int)y0 + i * 12;
    if (y < 4 || y > 160) continue;
    const bool t = L[i][0] == '*';
    h_.textC(160, y, L[i] + t, t ? Coral : White);
  }
  h_.text(46, 168, "Esc: volver", Off);
  if (ui.back() || ui.any() || y0 + N * 12 < -10) close();
}
void Game::scrStats() {
  ui.panel(8, 14, 304, 152, "Estadísticas");
  const Economy& e = s->eco;
  char b[16];
  int y = 32, n = 0, sp = 0, rc = 0;
  for (int i = 0; i < kMissions; ++i) n += mis->done >> i & 1;
  for (int i = 0; i < kSpots; ++i) sp += mis->spots >> i & 1;
  for (int i = 0; i < kCircuits; ++i) rc += mis->races >> i & 1;
  auto row = [&](const char* k, const char* v) {
    h_.text(16, y, k, Dim), h_.text(150 - textLen(v) * 6, y, v, White);
    y += 11;
  };
  char v[24];
  snprintf(v, sizeof v, "%d/%d", n, kMissions), row("Misiones", v);
  snprintf(v, sizeof v, "%d/%d", sp, kSpots), row("Lugares", v);
  snprintf(v, sizeof v, "%d/%d", rc, kCircuits), row("Circuitos", v);
  snprintf(v, sizeof v, "%d", mis->fares), row("Viajes de taxi", v);
  snprintf(v, sizeof v, "%d", mis->parcels), row("Repartos", v);
  snprintf(v, sizeof v, "%.1f km", e.km), row("En coche", v);
  snprintf(v, sizeof v, "%.1f km", e.walked), row("A pie", v);
  row("Ganado", cash(e.earned, b));
  row("Gastado", cash(e.spent, b));
  snprintf(v, sizeof v, "%d", s->crime.stats.arrests), row("Detenciones", v);
  snprintf(v, sizeof v, "%d", s->crime.stats.escapes), row("Huidas", v);
  h_.text(170, 32, "Lugares por descubrir", Sand);
  for (int i = 0; i < kSpots; ++i) h_.text(170, 44 + i * 11, mis->spots >> i & 1 ? kSpot[i].name : "???", mis->spots >> i & 1 ? White : Off);
  if (ui.back() || ui.ok()) close();
}

// ---- Tiendas ---------------------------------------------------------------------------
void Game::leaveShop() {
  s->cam.forced = false;
  if (preview_ >= 0 && s->inside() >= 0) s->player.look.top = kOutfit[s->eco.wearing].top, s->player.look.bottom = kOutfit[s->eco.wearing].bottom;
  preview_ = -1;
  go(Screen::Play);
}
void Game::storeCar(int i) {
  Vehicle& c = s->cars[i];
  if (c.garage < 0) return;
  OwnedCar& g = s->eco.garage[c.garage];
  g.health = c.health, g.fuel = c.fuel, g.paint = c.paint, g.tuned = c.tuned;
}
bool Game::bringCar(int k, int fee) {
  OwnedCar& g = s->eco.garage[k];
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (s->cars[i].mode != CarMode::None && s->cars[i].garage == k) {
      if (s->player.car() == i || s->player.entering() == i) {
        toast("Ya estás en ese vehículo");
        return false;
      }
      storeCar(i);
      s->cars.remove(i);
    }
  if (s->eco.money < fee) {
    toast("No te alcanza el dinero", Red);
    return false;
  }
  if (g.health < 25) g.health = 60;  // la grua lo deja funcionando
  if (g.fuel < .1f) g.fuel = .25f;
  const int i = s->deliver((CarKind)g.kind, g.paint, g.health, g.fuel);
  if (i < 0) {
    toast("Aquí no hay sitio para dejarlo", Red);
    return false;
  }
  if (fee) s->eco.pay(fee);
  s->cars[i].garage = (int8_t)k, s->cars[i].tuned = g.tuned;
  if (s->inside() < 0) s->gps.set(s->cars[i].p, "Tu vehículo");
  toast("Tu vehículo te espera en la calle", Green);
  return true;
}
void Game::carsPage(int fee, bool sell) {
  bool any = false;
  for (int i = 0; i < Economy::kGarage; ++i) {
    OwnedCar& g = s->eco.garage[i];
    if (!g.on) continue;
    any = true;
    char t[40], v[16];
    snprintf(t, sizeof t, "%s %s", carTune((CarKind)g.kind).name, s->cars.paintName((CarKind)g.kind, g.paint));
    if (sell) {
      const int p = (int)(carTune((CarKind)g.kind).price * .45f);
      if (ui.item(t, cash(p, v))) {
        for (int k = 0; k < Vehicles::kMax; ++k)
          if (s->cars[k].garage == i && s->cars[k].mode != CarMode::None) s->cars[k].garage = -1, s->cars[k].owned = false;
        g.on = false;
        s->eco.earn(p);
      }
    } else {
      if (fee) cash(fee, v);
      else snprintf(v, sizeof v, "%d %%", (int)g.health);
      if (ui.item(t, v) && bringCar(i, fee)) go(Screen::Play);
    }
  }
  if (!any) ui.label("No tienes vehículos propios");
}
void Game::useItem(Item k) {
  Economy& e = s->eco;
  if (!e.items[(int)k]) return;
  if (k == Item::Fuel) {
    int c = s->player.car();
    if (c < 0) c = s->cars.nearest(s->player.p, 4);
    if (c < 0) {
      toast("Acércate a un vehículo");
      return;
    }
    s->cars[c].fuel = fminf(1, s->cars[c].fuel + .45f);
    toast("Depósito rellenado", Green);
  } else {
    if (s->player.health > 99) {
      toast("Estás en plena forma");
      return;
    }
    s->player.health = fminf(100, s->player.health + kItem[(int)k].heal);
    toast("Te sientes mejor", Green);
  }
  --e.items[(int)k];
}
void Game::scrShop() {
  Session& S = *s;
  Economy& e = S.eco;
  const char* type = S.poiType(shop_);
  auto is = [&](const char* k) { return !strcmp(type, k); };
  char m[16], v[16];
  const Player& P = S.player;
  // Camara: de frente a la persona o girando alrededor del coche expuesto
  const V3 f{sinF(P.yaw), 0, cosF(P.yaw)}, side{-cosF(P.yaw), 0, sinF(P.yaw)};
  if (is("dealer") && S.nshow) {
    const float a = .6f + .5f * sinF(t_ * .25f);
    const V3 c = S.showcase[0].p + V3{0, .7f, 0};
    S.cam.forced = true;
    S.cam.manual = Camera{c + V3{sinF(a) * 5.6f, 1.2f, cosF(a) * 5.6f}, c + V3{-cosF(a), 0, sinF(a)} * 1.35f, 50, .1f, 200};
  } else if (shopCar_ && P.car() >= 0) {  // el coche propio, a la derecha del panel
    const Vehicle& q = S.cars[P.car()];
    const V3 c = q.p + V3{0, .8f, 0}, b = q.fwd() * -4.4f + q.side() * -2.6f + V3{0, 1.5f, 0}, eye = c + b;
    const float k = fmaxf(S.col.ray(c, eye, .15f), .45f);
    S.cam.forced = true;
    S.cam.manual = Camera{c + b * k, c + norm(V3{b.z, 0, -b.x}) * -1.5f, 54, .1f, 300};
  } else if (is("clothes") || (is("home") && page_ == 1)) {
    const V3 c = P.p + V3{0, 1.f, 0};
    const V3 eye = c + f * 2.9f + V3{0, .35f, 0};
    const float k = fmaxf(S.col.ray(c, eye, .1f), .5f);
    S.cam.forced = true;
    S.cam.manual = Camera{c + (eye - c) * k, c + side * .62f * k, 46, .1f, 200};
  } else
    S.cam.forced = false;

  ui.panel(8, 14, 164, 152, S.poiName(shop_));
  h_.printf(172 - 6 - textLen(cash(e.money, m)) * 6, 154, Sand, "%s", m);
  ui.list(12, 32, 156, 11);
  bool out = false;
  auto buy = [&](int cost) {
    if (e.pay(cost)) {
      audio.play(Sfx::Cash);
      return true;
    }
    toast("No te alcanza el dinero", Red);
    return false;
  };
  auto stock = [&](Item k) {  // para llevar
    const ItemInfo& i = kItem[(int)k];
    char n[40];
    snprintf(n, sizeof n, e.items[(int)k] ? "%s (%d)" : "%s", i.name, e.items[(int)k]);
    if (ui.item(n, cash(i.price, v)) && e.items[(int)k] < 9 && buy(i.price)) ++e.items[(int)k];
  };
  auto serve = [&](const char* n, int price, int heal) {  // se toma alli
    if (ui.item(n, cash(price, v)) && buy(price)) {
      S.player.health = fminf(100, P.health + heal);
      S.player.gesture(Anim::Use, 1.2f);
      toast("Te sientes mejor", Green);
    }
  };
  if (shopCar_) {  // taller, con el vehiculo dentro
    const int ci = P.car();
    if (ci < 0) {
      leaveShop();
      ui.endList();
      return;
    }
    Vehicle& c = S.cars[ci];
    if (page_ == 1) {
      for (int i = 0; i < S.cars.paints(c.kind); ++i)
        if (ui.item(S.cars.paintName(c.kind, i), c.paint == i ? "actual" : cash(120, v), c.paint != i) && buy(120)) c.paint = (uint8_t)i, storeCar(ci), toast("Pintura nueva", Green);
      if (ui.item("Volver") || ui.back()) page_ = 0;
      ui.endList();
      return;
    }
    const int r = repairCost(c);
    char t[40];
    snprintf(t, sizeof t, "Reparar (%d %%)", (int)c.health);
    if (ui.item(t, r ? cash(r, v) : "perfecto", r > 0) && buy(r)) c.health = 100, storeCar(ci), toast("Como nuevo", Green);
    if (ui.item("Pintar", ">", S.cars.paints(c.kind) > 1)) page_ = 1;
    if (ui.item("Mejorar motor", c.tuned ? "hecho" : c.garage < 0 ? "no es tuyo" : cash(900, v), !c.tuned && c.garage >= 0) && buy(900)) c.tuned = true, storeCar(ci), toast("Más potencia", Green);
    const int full = fuelCost(c);
    if (ui.item("Llenar el depósito", full ? cash(full, v) : "lleno", full > 0) && buy(full)) c.fuel = 1;
    if (ui.item("Tu garaje", c.garage >= 0 ? "es tuyo" : "prestado", false)) {}
  } else if (is("market") || is("gas")) {
    stock(Item::Water), stock(Item::Snack), stock(Item::Fuel);
    if (is("market")) stock(Item::Kit);
  } else if (is("cafe")) {
    serve("Café", 4, 12), serve("Tostada con tomate", 6, 20), serve("Tarta de la casa", 9, 30);
    stock(Item::Water);
  } else if (is("food")) {
    serve("Menú del día", 22, 60), serve("Arroz marinero", 28, 80), serve("Ensalada", 14, 35);
    stock(Item::Snack);
  } else if (is("clothes") || (is("home") && page_ == 1)) {
    const bool own = is("home");
    int row = -1, n = 0;
    for (int i = 0; i < kOutfits; ++i) {
      const bool have = e.outfits >> i & 1;
      if (own && !have) continue;
      if (n++ == ui.selected()) row = i;
      if (ui.item(kOutfit[i].name, e.wearing == i ? "puesto" : have ? "tuyo" : cash(kOutfit[i].price, v)) && (have || buy(kOutfit[i].price))) e.outfits |= (uint16_t)(1 << i), e.wearing = (uint8_t)i;
    }
    preview_ = row >= 0 ? row : e.wearing;
    S.player.look.top = kOutfit[preview_].top, S.player.look.bottom = kOutfit[preview_].bottom;
    if (own) {
      if (ui.item("Volver") || ui.back()) page_ = 0, S.player.look.top = kOutfit[e.wearing].top, S.player.look.bottom = kOutfit[e.wearing].bottom;
      ui.endList();
      return;
    }
  } else if (is("home")) {
    if (ui.item("Dormir hasta la mañana")) {
      const float hr = S.weather.hour();
      S.go(Session::Go::Hours, -1, {}, 0, fmodf(32 - hr, 24));
      leaveShop();
      autosave("dormir");
      toast("Has dormido bien", Teal);
      ui.endList();
      return;
    }
    if (ui.item("Dormir ocho horas")) {
      S.go(Session::Go::Hours, -1, {}, 0, 8);
      leaveShop();
      autosave("dormir");
      ui.endList();
      return;
    }
    if (ui.item("Armario", ">")) page_ = 1;
    if (ui.item("Guardar partida", nullptr, !mis->active())) {
      leaveShop();
      go(Screen::Pause), saveMode_ = 1, open(Screen::Slots);
      ui.endList();
      return;
    }
  } else if (is("garage")) {
    ui.label("Trae el coche a la puerta", Sand);
    ui.label("y te lo reparan o pintan.", Sand);
    stock(Item::Fuel);
    ui.label("Tus vehículos:");
    carsPage(0, false);
  } else if (is("dealer")) {
    static const CarKind K[] = {CarKind::Moto, CarKind::Hatch, CarKind::Sedan, CarKind::Pickup, CarKind::Van, CarKind::Suv, CarKind::Truck, CarKind::Sport};
    constexpr int N = 8;
    if (page_ == 0) {
      for (int i = 0; i < N; ++i)
        if (ui.item(carTune(K[i]).name, cash((int)carTune(K[i]).price, v))) preview_ = i, page_ = 1;
      if (ui.selected() < N && S.nshow) S.showcase[0].kind = K[ui.selected()];
      if (ui.item("Vender un vehículo", ">")) page_ = 2;
    } else if (page_ == 1) {
      const CarKind k = K[preview_ & 7];
      const int price = (int)carTune(k).price;
      for (int i = 0; i < S.cars.paints(k); ++i) {
        if (!ui.item(S.cars.paintName(k, i), cash(price, v), e.money >= price)) continue;
        const int g = e.addCar(k, i);
        if (g < 0) {
          toast("Tu garaje está lleno: vende uno", Red);
          continue;
        }
        buy(price);
        const int c = S.deliver(k, i, 100, 1);
        if (c >= 0) S.cars[c].garage = (int8_t)g;
        toast(c >= 0 ? "¡Tuyo! Te espera en la calle" : "¡Tuyo! Pídelo con el teléfono", Green);
        page_ = 0;
        break;
      }
      if (S.nshow && ui.selected() < S.cars.paints(k)) S.showcase[0].paint = (uint8_t)ui.selected();
      if (e.money < price) ui.label("Aún no te alcanza", Coral);
      if (ui.item("Volver") || ui.back()) page_ = 0;
      ui.endList();
      const CarTune& T = carTune(k);
      ui.panel(180, 112, 132, 54, T.name);
      h_.text(186, 128, "Velocidad", Dim), ui.bar(246, 130, 58, 4, T.vmax / 62, Coral);
      h_.text(186, 139, "Potencia", Dim), ui.bar(246, 141, 58, 4, T.accel / 9, Coral);
      h_.text(186, 150, "Agarre", Dim), ui.bar(246, 152, 58, 4, T.grip / 1.2f, Coral);
      return;
    } else {
      carsPage(0, true);
      if (ui.item("Volver") || ui.back()) page_ = 0;
      ui.endList();
      return;
    }
  } else if (is("hospital")) {
    char t[24];
    snprintf(t, sizeof t, "Tu salud: %d %%", (int)P.health);
    ui.label(t, P.health < 50 ? Coral : Green);
    if (ui.item("Consulta médica", P.health > 99 ? "sano" : cash(35, v), P.health <= 99) && buy(35)) S.player.health = 100, toast("Como nuevo", Green);
    stock(Item::Kit);
  } else if (is("police")) {
    char t[40];
    snprintf(t, sizeof t, "Multas pendientes: %s", cash(e.debt, v));
    ui.label(t, e.debt ? Coral : Green);
    const int n = e.debt < e.money ? e.debt : e.money;
    if (ui.item("Pagar las multas", nullptr, n > 0) && buy(n)) e.debt -= n, toast("Gracias por su colaboración", Teal);
    if (ui.item("Preguntar por el barrio")) toast("\"Todo tranquilo. Respete los semáforos.\"");
  } else if (is("bank")) {
    char t[40];
    snprintf(t, sizeof t, "En la cuenta: %s", cash(e.bank, v));
    ui.label(t, Teal);
    for (int n : {100, 1000}) {
      snprintf(t, sizeof t, "Ingresar %d $", n);
      if (ui.item(t, nullptr, e.money >= n)) e.money -= n, e.bank += n, audio.play(Sfx::Cash);
    }
    if (ui.item("Ingresar todo", nullptr, e.money > 0)) e.bank += e.money, e.money = 0, audio.play(Sfx::Cash);
    for (int n : {100, 1000}) {
      snprintf(t, sizeof t, "Sacar %d $", n);
      if (ui.item(t, nullptr, e.bank >= n)) e.bank -= n, e.money += n, audio.play(Sfx::Cash);
    }
    if (ui.item("Sacar todo", nullptr, e.bank > 0)) e.money += e.bank, e.bank = 0, audio.play(Sfx::Cash);
  } else if (is("gym")) {
    if (ui.item("Entrenar una hora", cash(12, v)) && buy(12)) {
      S.go(Session::Go::Hours, -1, {}, 0, 1);
      leaveShop();
      toast("Una hora de ejercicio: salud al máximo", Green);
      ui.endList();
      return;
    }
    stock(Item::Water);
  } else if (is("taxi")) {
    ui.label("Se buscan conductores.", Sand);
    ui.label("Sube a un taxi y abre el", Dim), ui.label("teléfono (P) y a trabajar.", Dim);
    if (ui.item("Pedir un taxi")) {
      const int c = S.taxi();
      toast(c >= 0 ? "Un taxi viene de camino" : "Ahora no hay taxis libres", c >= 0 ? Teal : Red);
    }
  }
  out = ui.item("Salir") || ui.back();
  ui.endList();
  if (out) leaveShop();
}

// ---- Telefono --------------------------------------------------------------------------
void Game::scrPhone() {
  Session& S = *s;
  // Un telefono a la derecha: la calle sigue viendose
  const int x = 176, w = 136;
  h_.blend(x - 4, 6, w + 8, 170, Night, 28);
  h_.frame(x - 4, 6, w + 8, 170, Plum);
  char b[16];
  h_.text(x + 2, 11, clock(b), White);
  h_.text(x + w - 2 - 6 * 5, 11, "Marea", Teal);
  h_.fill(x, 22, w, 1, Plum);
  ui.list(x, 28, w, 12);
  bool out = false;
  const bool busy = mis->active();
  if (page_ == 0) {
    if (ui.item("Llamar a un taxi", nullptr, S.inside() < 0 && S.player.car() < 0)) {
      const int c = S.taxi();
      toast(c >= 0 ? "Un taxi viene de camino" : "Ahora no hay taxis libres", c >= 0 ? Teal : Red);
      out = true;
    }
    if (ui.item("Mis vehículos", ">")) page_ = 1;
    if (ui.item("Mochila", ">")) page_ = 2;
    const int o = mis->offered();
    if (ui.item("Siguiente misión", nullptr, o >= 0 && !busy)) {
      S.gps.set(mis->startOf(o), kMission[o].title);
      toast(kMission[o].title, Gold);
      out = true;
    }
    const bool taxi = S.player.driving() && S.cars[S.player.car()].kind == CarKind::Taxi;
    if (ui.item("Ser taxista", taxi ? nullptr : "en un taxi", taxi && !busy)) {
      if (!mis->startTaxi()) toast("Ahora no hay clientes cerca");
      out = true;
    }
    if (ui.item("Hacer repartos", nullptr, !busy && S.inside() < 0)) {
      if (!mis->startDelivery()) toast("Ahora no hay pedidos");
      out = true;
    }
    if (ui.item("Carreras", ">", !busy)) page_ = 3;
    if (ui.item("Quitar el destino", nullptr, S.gps.on && !busy)) S.gps.clear(), out = true;
    out |= ui.item("Guardar el teléfono") || ui.back();
  } else {
    if (page_ == 1) ui.label("Traerlo hasta aquí:", Sand), carsPage(25, false);
    else if (page_ == 2) {
      ui.label("Usar:", Sand);
      bool any = false;
      for (int i = 0; i < (int)Item::Count; ++i) {
        if (!S.eco.items[i]) continue;
        any = true;
        snprintf(b, sizeof b, "x%d", S.eco.items[i]);
        if (ui.item(kItem[i].name, b)) useItem((Item)i);
      }
      if (!any) ui.label("Está vacía");
    } else
      for (int i = 0; i < kCircuits; ++i) {
        if (mis->best[i] > 0) snprintf(b, sizeof b, "%.1f s", mis->best[i]);
        else snprintf(b, sizeof b, "nueva");
        if (ui.item(kCircuit[i].name, b)) mis->startRace(i), go(Screen::Play);
      }
    if (screen == Screen::Phone && (ui.item("Volver") || ui.back())) page_ = 0;
  }
  ui.endList();
  if (out && screen == Screen::Phone) go(Screen::Play);
}
}  // namespace gp4
