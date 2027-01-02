// Pantallas: arranque, menus, ajustes, telefono, tiendas, ayuda, galeria y creditos.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "game/game.h"
namespace gp4 {
using namespace theme;
namespace {
const char* const kLenta[4] = {"No", "x 0,25", "x 0,35", "x 0,5"};   // el mismo orden que Escala en Game::applySettings
template <size_t N>
const char* cash(int n, char (&b)[N]) {
  if (n >= 1000 || n <= -1000) snprintf(b, N, "S/ %d,%03d", n / 1000, abs(n) % 1000); else snprintf(b, N, "S/ %d", n);
  return b;
}
template <size_t N>
const char* span(float sec, char (&b)[N]) { return snprintf(b, N, "%d h %02d min", (int)sec / 3600, (int)sec / 60 % 60), b; }
}  // namespace
const char* Game::clock(char (&b)[16]) const { return snprintf(b, sizeof b, "%d:%02d", (int)s->weather.hour(), (int)(s->weather.hour() * 60) % 60), b; }
int Game::percent(const SaveData& d) {
  int n = 0, sp = 0, rc = 0;
  const uint64_t hechas = (uint64_t)d.missions | (uint64_t)d.missions2 << 32;
  for (int i = 0; i < kMissions; ++i) n += hechas >> i & 1;
  int fa = 0;
  for (int i = 0; i < kFavores; ++i) fa += d.favores >> i & 1;
  for (int i = 0; i < kSpots; ++i) sp += d.spots >> i & 1;
  for (int i = 0; i < kCircuits; ++i) rc += d.races >> i & 1;
  return n * 66 / kMissions + fa * 10 / kFavores + sp * 11 / kSpots + rc * 9 / kCircuits + (d.fares > 4 ? 2 : 0) + (d.parcels > 4 ? 2 : 0);
}

// ---- Arranque ------------------------------------------------------------------------------------------------
void Game::scrBoot() {
  if (!artOk_.load(std::memory_order_acquire)) return;
  const float t = t_, fin = portada_ ? smooth(2.7f, 3.1f, t) : 0, a = smooth(.5f, 1.3f, t) * (1 - fin), b = smooth(1.5f, 2.2f, t) * (1 - fin);
  if (const int k = (int)(smooth(3.1f, 4.0f, t) * 32); portada_ && k > 0) {   // la portada, desde negro
    for (int i = 0; i < h_.w * h_.h; ++i) { const uint32_t c = portada_[i], q = ((c | c << 16) & 0x07E0F81F) * (uint32_t)k >> 5 & 0x07E0F81F; h_.px[i] = (uint16_t)(q | q >> 16); }
    art.fill(100, 230, 200, 1.4f, c565(40, 30, 60)), art.fill(100, 230, 200 * clampf((float)loadPct_.load() / 100, 0, 1), 1.4f, c565(255, 190, 90));
    return;
  }
  art.picture(200, 96, P_SMARK, (int)(a * 32));
  art.picture(200, 148, P_SUNPLAY, (int)(b * 32));
  const float p = clampf((float)loadPct_.load() / 100, 0, 1);  // comprobacion y carga: una linea fina bajo el logotipo
  if (t > 1.8f && fin <= 0) art.fill(150, 178, 100, 1.2f, c565(40, 36, 60)), art.fill(150, 178, 100 * p, 1.2f, Coral);
}
// ---- Menu principal ------------------------------------------------------------------------------------------
void Game::scrMain() {
  for (int x = 0; x < 22; ++x) art.blend((float)x * 12, 0, 12, 240, Night, 22 - x);   // de grado en grado: sin escalones a la vista
  art.picture(132, 52, P_TITLE);
  ui.list(18, 106, 148, 8, 15.4f);
  const int n = saves.newest();
  char v[24] = "";
  if (n >= 0) snprintf(v, sizeof v, "%d %%", percent(saves.slot(n).data));
  if (ui.item("Continuar", v, n >= 0)) loadSlot(n);
  else if (ui.item("Nueva partida")) n >= 0 ? ask("¿Empezar una partida nueva? Las guardadas no se tocan.", "Empezar", ACT_NEW) : newGame();
  else if (ui.item("Cargar partida", nullptr, n >= 0)) saveMode_ = 0, open(Screen::Slots);
  else if (ui.item("Configuración")) open(Screen::Settings);
  else if (ui.item("Ayuda")) open(Screen::Help);
  else if (ui.item("Galería")) open(Screen::Gallery);
  else if (ui.item("Créditos")) creditsY_ = 0, open(Screen::Credits);
  else if (ui.item("Salir", nullptr, plat->hosted())) ask("¿Volver a SunPlay OS?", "Salir", ACT_EXIT);
  ui.endList();
}
// ---- Pausa -----------------------------------------------------------------------------------------------------
void Game::scrPause() {
  ui.backdrop(9);
  Session& S = *s;
  char b[16], c[24];
  if (page_ == 1) {  // partida: capitulo, tareas y cifras
    pageGame(20, 14, 360);
    if (ui.back() || ui.ok()) page_ = 0, ui.eat();
    return;
  }
  art.round(18, 14, 156, 212, Night, 25);
  art.text(28, 20, "Pausa", Sand, F_BIG);
  ui.list(24, 50, 144, 11, 15.4f);
  if (ui.item("Seguir") || ui.back()) go(Screen::Play);
  else if (ui.item("Mapa", nullptr, true, I_MAP)) mapX_ = S.where().x, mapZ_ = S.where().z, open(Screen::Map);
  else if (ui.item("Partida", nullptr, true, I_PLAN)) page_ = 1;
  else if (ui.item("Tienda", nullptr, !mis->active(), I_CART)) preview_ = -1, open(Screen::Store);
  else if (ui.item("Ayuda", nullptr, true, I_TALK)) open(Screen::Help);
  else if (ui.item("Estudio fotográfico", nullptr, S.inside() < 0 && !S.moving(), I_CAMERA)) {
    const Camera k = S.cam.camera();
    const V3 f = norm(k.at - k.eye);
    cam_ = {k.eye, atan2f(f.x, f.z), asinf(clampf(f.y, -1, 1)), k.fovY, 0, true};
    open(Screen::Photo);
  } else if (ui.item("Configuración", nullptr, true, I_WRENCH)) open(Screen::Settings);
  else if (ui.item("Guardar partida", nullptr, !mis->active() && !S.crime.wanted.stars(), I_SAVE)) saveMode_ = 1, open(Screen::Slots);
  else if (ui.item("Cargar partida", nullptr, saves.newest() >= 0)) saveMode_ = 0, open(Screen::Slots);
  else if (mis->active() && ui.item("Abandonar la misión")) ask("¿Dejar esta misión? Se puede volver a empezar cuando quieras.", "Dejarla", ACT_ABORT);
  else if (ui.item("Menú principal")) ask("¿Volver al menú principal? Se pierde lo que no esté guardado.", "Volver", ACT_MENU);
  ui.endList();
  // A la derecha, el momento de la partida
  art.round(244, 14, 138, 62, Night, 23);
  art.icon(260, 30, I_JASON, Coral), art.text(272, 22, "Mateo", White, F_HEAD);
  art.textR(374, 24, cash(S.eco.money, c), Green);
  art.fit(254, 42, 120, S.street(), Dim);
  snprintf(c, sizeof c, "Día %d, %s", S.weather.day(), clock(b)), art.text(254, 56, c, Dim);
  const char* sky = kSkyName[(int)S.weather.sky()];
  const float room = 116 - art.width(c), sw = fminf(room, art.width(sky));
  art.fit(374 - sw, 56, sw + .5f, sky, Dim);
}
void Game::pageGame(float x, float y, float w) {
  Session& S = *s;
  const Economy& e = S.eco;
  char b[32], v[24];
  art.round(x, y, w, 212, Night, 26);
  const int ch = mis->chapter();
  if (ch < 2) snprintf(b, sizeof b, "PRÓLOGO"); else if (ch == kChapters) snprintf(b, sizeof b, "CAPÍTULO FINAL"); else snprintf(b, sizeof b, "CAPÍTULO %d", ch - 1);
  art.text(x + 12, y + 8, b, Coral), art.text(x + 12, y + 19, kChapter[ch], Sand, F_HEAD);
  // Lo pendiente
  float q = y + 42;
  if (mis->active()) {
    art.text(x + 12, q, mis->index >= 0 && mis->job == JobKind::Story ? kMission[mis->index].title : mis->index >= 0 && mis->job == JobKind::Favor ? kFavor[mis->index].title : "Trabajo en marcha", White, F_HEAD), q += 16;
    if (mis->objective) q = art.wrap(x + 12, q, w * .5f - 18, mis->objective, Dim) + 4;
  } else
    if (const int o = mis->offered(); o >= 0) {
      art.icon(x + 20, q + 8, I_JASON, Gold);
      art.text(x + 32, q, kMission[o].title, White, F_HEAD);
      q = art.wrap(x + 32, q + 16, w * .5f - 38, kMission[o].brief, Dim) + 6;
    }
  if (mis->done == (1ull << kMissions) - 1) art.wrap(x + 12, q, w * .5f - 18, "La historia terminó. El barrio sigue ahí.", Dim);
  const int m = (kMissions + 7) / 8;
  for (int i = 0; i < kMissions; ++i) art.round(x + 12 + (float)(i % 8) * 18, y + 208 - (float)(m - i / 8) * 9, 15, 5, mis->done >> i & 1 ? Coral : Plum, 32);
  // Cifras
  const float X = x + w * .54f, R = x + w - 12;
  q = y + 10;
  auto row = [&](const char* k, const char* t) { art.textR(R, q, t, White), art.fit(X, q, R - X - art.width(t) - 4, k, Dim), q += 12.6f; };
  int sp = 0, rc = 0;
  for (int i = 0; i < kSpots; ++i) sp += mis->spots >> i & 1;
  for (int i = 0; i < kCircuits; ++i) rc += mis->races >> i & 1;
  row("Tiempo jugado", span(played, v));
  row("Dinero", cash(e.money, v)), row("En el banco", cash(e.bank, v)), row("Ganado", cash(e.earned, v)), row("Gastado", cash(e.spent, v));
  snprintf(v, sizeof v, "%d de %d", sp, kSpots), row("Lugares vistos", v);
  snprintf(v, sizeof v, "%d de %d", rc, kCircuits), row("Circuitos ganados", v);
  snprintf(v, sizeof v, "%d", mis->fares), row("Carreras de taxi", v);
  snprintf(v, sizeof v, "%d", mis->parcels), row("Repartos", v);
  snprintf(v, sizeof v, "%.1f km", e.km), row("En vehículo", v);
  snprintf(v, sizeof v, "%.1f km", e.walked), row("A pie", v);
  snprintf(v, sizeof v, "%d", S.crime.stats.arrests), row("Detenciones", v);
  snprintf(v, sizeof v, "%d", S.crime.stats.escapes), row("Huidas", v);
  int met = 0;
  for (int i = 0; i < Folk::kPeople; ++i) met += S.crowd.folk.memo[i].talks > 0;
  snprintf(v, sizeof v, "%d de %d", met, Folk::kPeople), row("Vecinos", v);
}
void Game::scrSlots() {
  ui.backdrop(12);
  art.round(50, 20, 300, 200, Night, 26);
  art.text(62, 26, saveMode_ ? "Guardar partida" : "Cargar partida", Sand, F_BIG);
  ui.list(58, 58, 284, 6, 24);
  char a[72], v[32], p[24];
  for (int i = saveMode_ ? 1 : 0; i < kSlots; ++i) {
    const SaveSystem::Slot& q = saves.slot(i);
    if (q.used) snprintf(a, sizeof a, "%s  %.30s", i ? "" : "Auto ", q.data.place), snprintf(v, sizeof v, "%s  %d %%  %s", "Mateo", percent(q.data), span(q.data.played, p));
    else snprintf(a, sizeof a, i ? "Ranura %d" : "Automática", i), snprintf(v, sizeof v, "%s", q.badVersion ? "de otra versión" : "vacía");
    if (!ui.item(a, v, saveMode_ ? !q.badVersion : q.used, I_SAVE)) continue;
    if (!saveMode_) {
      if (playing) ask("¿Cargar esta partida? Se pierde lo que no esté guardado.", "Cargar", ACT_LOAD0 + i); else loadSlot(i);
    } else if (q.used) ask("¿Sustituir la partida de esta ranura?", "Sustituir", ACT_SAVE0 + i);
    else answer(ACT_SAVE0 + i);
    break;
  }
  if (ui.item("Volver") || ui.back()) close();
  ui.endList();
}
void Game::scrConfirm() {
  ui.backdrop(16);
  art.round(90, 78, 220, 92, Night, 28);
  art.wrap(102, 88, 196, ask_, White, F_TEXT, true);
  ui.list(130, 128, 140, 2, 17);
  if (ui.item("Cancelar") || ui.back()) close();
  else if (ui.item(askYes_)) answer(askAct_);
  ui.endList();
}

// ---- Configuracion ------------------------------------------------------------------------------------------------
void Game::scrSettings() {
  static const struct { const char* name; Icon icon; } Tab[11] = {{"Controles", I_HAND}, {"Teclado y ratón", I_USB}, {"Jugabilidad", I_WHEEL}, {"Pantalla", I_TV}, {"Subtítulos e iconos", I_PLAN}, {"Cámara", I_CAMERA}, {"Audio", I_SOUND}, {"Gráficos", I_EYE}, {"Rendimiento", I_CLOCK}, {"Física", I_CAR}, {"Información", I_JASON}};
  static const char* const Q3[3] = {"Baja", "Media", "Alta"};
  ui.backdrop(14);
  art.round(10, 10, 136, 220, Night, 26), art.round(150, 10, 240, 220, Night, 26);
  art.text(20, 14, "Configuración", Sand, F_HEAD);
  const int tab = page_ ? page_ - 1 : ui.selected();
  if (!page_) {
    ui.list(14, 34, 128, 12, 15.6f);
    for (int i = 0; i < 11; ++i) if (ui.item(Tab[i].name, nullptr, true, Tab[i].icon)) page_ = i + 1;
    if (ui.item("Restaurar todo de fábrica")) ask("¿Volver a los ajustes de fábrica en todos los apartados?", "Restaurar", ACT_RESET);
    if (ui.back()) close();
    ui.endList();
  } else {
    for (int i = 0; i < 11; ++i) art.icon(27, 34 + 15.6f * (float)i + 7.8f, Tab[i].icon, i == tab ? Coral : Off), art.fit(39, 34 + 15.6f * (float)i + 2.5f, 105, Tab[i].name, i == tab ? White : Off);
  }
  if (tab < 11) art.text(160, 14, Tab[tab].name, Sand, F_HEAD);
  if (!page_) return;
  bool ch = false, gfx = false;
  Settings& c = cfg;
  char b[64], v[32];
  auto restore = [&](Settings::Group g) { if (ui.item("Restaurar valores")) c.reset(g), ch = true, note("Valores de fábrica restaurados"); };
  // No hay nada que elegir: todo el juego se dibuja a 400 x 240 y el chip lo amplia a la pantalla
  auto resolution = [&] {
    ui.item("Resolución", "400 x 240", false);
    return false;
  };
  ui.list(154, 34, 228, 12, 15.6f);
  switch (page_) {
    case 1: {
      static const char* const N[4] = {"Clásico (WASD)", "Flechas", "Zurdo (IJKL)", "A medida"};
      uint8_t k = c.scheme;
      if (ui.pick("Esquema", k, N, 4)) { if (k < 3) c.defaultKeys(k); else c.scheme = k; ch = true; }
      if (ui.item("Cambiar teclas", ">")) open(Screen::Keys);
      static const char* const M[4] = {"Ninguna", "Ctrl", "Mayús", "Alt"};
      uint8_t m = c.hudMod == 0xE0 ? 1 : c.hudMod == 0xE1 ? 2 : c.hudMod == 0xE2 ? 3 : 0;
      ui.label("Mostrar u ocultar los iconos de acción", Sand);
      if (ui.pick("Tecla que se mantiene", m, M, 4)) c.hudMod = m ? (uint8_t)(0xDF + m) : 0, ch = true;
      if (bindKey_ == 100) {
        ui.label("Pulsa la tecla nueva...", Teal);
        if (in_.rawKey && t_ > .2f) { if (in_.rawKey != 0x29 && in_.rawKey < 0xE0) c.hudKey = in_.rawKey, ch = true; bindKey_ = -1, in_ = Input{}; }
      } else if (ui.item("Tecla que se pulsa", keyName(c.hudKey))) bindKey_ = 100, t_ = 0;
      ch |= ui.toggle("Iconos visibles", c.hud);
      restore(Settings::G_CONTROL);
      break;
    }
    case 2:
      ui.label(in_.keyboard ? "Teclado conectado" : "No hay teclado", in_.keyboard ? Green : Coral), ui.label(in_.mouse ? "Ratón conectado" : "No hay ratón", in_.mouse ? Green : Coral);
      ch |= ui.level("Sensibilidad del ratón", c.sens, 1, 10), ch |= ui.toggle("Invertir eje vertical", c.invertY), ch |= ui.toggle("Invertir la rueda", c.invertWheel), ch |= ui.toggle("Intercambiar botones", c.swapButtons);
      ui.label("Teclado, ratón y unidad USB: juntos en un", Dim), ui.label("concentrador con alimentación propia.", Dim);
      restore(Settings::G_CONTROL);
      break;
    case 3: {
      static const char* const A[4] = {"No", "Cada 2 min", "Cada 5 min", "Cada 10 min"}, *const T[3] = {"48 minutos", "24 minutos", "12 minutos"}, *const F[3] = {"Básica", "Normal", "Completa"};
      ch |= ui.level("Densidad de tráfico", c.traffic, 0, 10), ch |= ui.level("Densidad de vecinos", c.people, 0, 10), ch |= ui.pick("Simulación lejana", c.farSim, F, 3);
      ch |= ui.pick("Guardado automático", c.autosave, A, 4), ch |= ui.pick("Duración del día", c.timeSpeed, T, 3), ch |= ui.toggle("Recordar el objetivo", c.reminder);
      ch |= ui.pick("Cámara lenta en accidentes", c.slowmo, kLenta, 4);
      restore(Settings::G_PLAY);
      break;
    }
    case 4: {
      ch |= ui.level("Brillo", c.bright, 2, 10);
      if (resolution()) return;
      ui.item("Sincronía vertical", "siempre", false);
      static const char* const S2[2] = {"30 por segundo", "20 por segundo"}, *const P[5] = {"No", "Imágenes por segundo", "Detallado", "Física", "Física y puerto serie"};
      ch |= ui.pick("Imágenes", c.pace, S2, 2), ch |= ui.pick("Medidor", c.showFps, P, 3);
      break;
    }
    case 5: {
      static const char* const S3[3] = {"Pequeño", "Mediano", "Grande"}, *const T[2] = {"Normales", "Grandes"};
      ch |= ui.toggle("Iconos de acción", c.hud), ch |= ui.level("Fondo de los iconos", c.hudAlpha, 0, 10), ch |= ui.toggle("Minimapa", c.minimap), ch |= ui.pick("Tamaño del minimapa", c.mapSize, S3, 3), ch |= ui.toggle("Norte siempre arriba", c.mapNorth);
      ch |= ui.toggle("Marcas en la calle", c.markers), ch |= ui.toggle("Subtítulos", c.subtitles), ch |= ui.pick("Letra de los subtítulos", c.subSize, T, 2), ch |= ui.toggle("Fondo de los subtítulos", c.subBack);
      restore(Settings::G_HUD);
      break;
    }
    case 6: {
      static const char* const D[3] = {"Cerca", "Normal", "Lejos"}, *const F[5] = {"Muy cerrado", "Cerrado", "Normal", "Abierto", "Muy abierto"};
      ch |= ui.pick("Distancia", c.camDist, D, 3), ch |= ui.pick("Campo de visión", c.fov, F, 5), ch |= ui.toggle("Volver sola detrás del carro", c.autoCenter);
      ch |= ui.level("Temblor", c.shake, 0, 10), ch |= ui.toggle("Plano de cine en accidentes", c.crashCam), ch |= ui.pick("Cámara lenta en accidentes", c.slowmo, kLenta, 4);
      restore(Settings::G_CAMERA);
      break;
    }
    case 7: {
      ch |= ui.level("General", c.vMaster, 0, 10), ch |= ui.level("Música", c.vMusic, 0, 10), ch |= ui.level("Efectos", c.vSfx, 0, 10), ch |= ui.level("Voces y diálogos", c.vVoice, 0, 10), ch |= ui.level("Ambiente", c.vAmbient, 0, 10);
      ch |= ui.level("Interfaz", c.vUi, 0, 10), ch |= ui.level("Vehículos", c.vCar, 0, 10), ch |= ui.level("Clima", c.vWeather, 0, 10);
      ui.item("Idioma de las voces", "Español latino", false);
      ch |= ui.toggle("Subtítulos", c.subtitles);
      static const char* const S2[2] = {"El de la consola", "Grande o auriculares"};
      ch |= ui.pick("Altavoz", c.bigSpeaker, S2, 2);
      restore(Settings::G_AUDIO);
      break;
    }
    case 8: {
      static const char* const P[4] = {"Bajo", "Medio", "Alto", "Personalizado"}, *const D[4] = {"Corta", "Media", "Larga", "Máxima"}, *const L[3] = {"Nada", "Lo cercano", "Todo"};
      uint8_t p = c.preset;
      if (ui.pick("Calidad", p, P, 4)) c.applyPreset(p), ch = true;
      if (resolution()) return;
      gfx |= ui.pick("Texturas", c.tex, Q3, 3), gfx |= ui.pick("Distancia de dibujo", c.reach, D, 4), gfx |= ui.pick("Nivel de detalle", c.lod, Q3, 3), gfx |= ui.pick("Sombras", c.shadows, L, 3), gfx |= ui.pick("Luces y faros", c.lights, L, 3);
      gfx |= ui.toggle("Reflejos en suelo mojado", c.reflect), gfx |= ui.toggle("Partículas y lluvia", c.particles), gfx |= ui.toggle("Niebla suave", c.fog), gfx |= ui.toggle("Agua en movimiento", c.water), gfx |= ui.toggle("Suavizado de bordes", c.aa);
      if (gfx) c.preset = 3, ch = true;
      restore(Settings::G_GRAPHICS);
      break;
    }
    case 9: {
      ch |= ui.toggle("Detalle lejano automático", c.dynamic);
      if (resolution()) return;
      static const char* const S2[2] = {"30 por segundo", "20 por segundo"}, *const P[3] = {"No", "Imágenes por segundo", "Detallado"};
      ch |= ui.pick("Objetivo", c.pace, S2, 2), ch |= ui.pick("Medidor", c.showFps, P, 5);
      if (ui.item("Banco de pruebas", playing ? "sal antes al menú" : "minuto y medio", !playing)) { if (ch) cfgDirty_ = true, applySettings(); ui.endList(); benchSel_ = ui.selected(); return bench(); }
      snprintf(v, sizeof v, "%.1f", perf.fps), ui.item("Ahora mismo", v, false);
      snprintf(v, sizeof v, "%.1f ms", (float)perf.avg[(int)Phase::Total] / 1000), ui.item("Por imagen", v, false);
      const MemoryInfo m = plat->memory();
      snprintf(v, sizeof v, "%u KB", (unsigned)(m.bigFree >> 10)), ui.item("Memoria libre", v, false);
      break;
    }
    case 10: {
      static const char* const D[3] = {"Leve", "Normal", "Realista"};
      ch |= ui.pick("Calidad de la física", c.physics, Q3, 3), ch |= ui.toggle("Choques precisos", c.collide), ch |= ui.pick("Daño de los vehículos", c.damage, D, 3);
      restore(Settings::G_PHYSICS);
      break;
    }
    default: {
      snprintf(v, sizeof v, "%s", plat->version()), ui.item("Versión", v, false);
      ui.item("Partidas", "por perfil de SunPlay", false);
      uint64_t t = 0, f = 0;
      if (plat->usb()->space(t, f)) snprintf(v, sizeof v, f < 10u << 20 ? "%u KB libres" : "%u MB libres", (unsigned)(f >> (f < 10u << 20 ? 10 : 20))), ui.item("Unidad de las partidas", v, false);
      snprintf(b, sizeof b, "%d vehículos, %d vecinos", Fleet::kCars, Folk::kPeople), ui.label(b);
      snprintf(b, sizeof b, "%.0f km2 y %d km de calles", 140.5, 1833), ui.label(b);
      ui.label("Juego de aficionado, hecho desde cero."), ui.label("Sin relación con Rockstar Games.");
      if (ui.item("Créditos y licencias", ">")) creditsY_ = 0, open(Screen::Credits);
      break;
    }
  }
  if (ui.item("Volver") || (ui.back() && bindKey_ < 0)) page_ = 0, restoreSel_ = tab;
  ui.endList();
  if (ch) cfgDirty_ = true, applySettings();
}
void Game::scrKeys() {
  ui.backdrop(14);
  art.round(60, 10, 280, 220, Night, 26);
  art.text(72, 14, "Cambiar teclas", Sand, F_HEAD);
  ui.list(66, 34, 264, 12, 15.6f);
  for (int i = 0; i < A_COUNT; ++i) {
    const char* n = actionName((Action)i);
    if (!n) continue;
    if (bindKey_ == i) {
      ui.label("Pulsa una tecla o un botón del ratón...", Teal);
      if (in_.rawKey && t_ > .2f) {
        const uint8_t k = in_.rawKey;
        if (k != 0x29) {  // Esc cancela
          for (int j = 0; j < A_COUNT; ++j)  // la que la tenia se queda con la antigua (salto y freno pueden compartir)
            if (j != i && cfg.key[j] == k && actionName((Action)j) && !((i == A_JUMP && j == A_BRAKE) || (i == A_BRAKE && j == A_JUMP))) cfg.key[j] = cfg.key[i];
          cfg.key[i] = k, cfg.scheme = 3, cfgDirty_ = true;
        }
        bindKey_ = -1, in_ = Input{};
      }
    } else if (ui.item(n, keyName(cfg.key[i])) && bindKey_ < 0) bindKey_ = i, t_ = 0;
  }
  if ((ui.item("Volver") || ui.back()) && bindKey_ < 0) close();
  ui.endList();
}

// ---- Telefono ----------------------------------------------------------------------------------------------------------
bool Game::useItem(Item k) {
  Economy& e = s->eco;
  if (!e.items[(int)k]) return false;
  if (k == Item::Fuel) {
    int c = s->player.car();
    if (c < 0) c = s->cars.nearest(s->player.p, 4);
    if (c < 0) return note("Acércate a un vehículo"), false;
    s->cars[c].fuel = fminf(1, s->cars[c].fuel + .45f);
  } else {
    if (s->player.health > 99) return note("Ya estás en plena forma"), false;
    s->player.health = fminf(100, s->player.health + (float)kItem[(int)k].heal);
  }
  --e.items[(int)k];
  if (k != Item::Fuel && s->player.state == PState::Foot) s->player.act(k == Item::Snack || k == Item::Meal ? Anim::Eat : k == Item::Kit ? Anim::Use : Anim::Drink);
  audio.play(Sfx::Pickup, .6f);
  return true;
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
      if (s->player.car() == i || s->player.entering() == i) return note("Ya estás en ese vehículo"), false;
      storeCar(i);
      s->cars.remove(i);
    }
  if (s->eco.money < fee) return note("No alcanza el dinero"), false;
  if (g.health < 25) g.health = 60;  // la grua lo deja funcionando
  if (g.fuel < .1f) g.fuel = .25f;
  const int i = s->deliver(g.what(), g.paint, g.health, g.fuel);
  if (i < 0) return note("Aquí no hay sitio para dejarlo"), false;
  if (fee) s->eco.pay(fee);
  s->cars[i].garage = (int8_t)k, s->cars[i].tuned = g.tuned;
  if (s->inside() < 0 && !mis->active()) s->gps.set(s->cars[i].p, "");
  return true;
}
void Game::carsPage(int fee, bool sell) {
  bool any = false;
  for (int i = 0; i < Economy::kGarage; ++i) {
    OwnedCar& g = s->eco.garage[i];
    if (!g.on) continue;
    any = true;
    char v[24];
    if (sell) {
      const int p = (int)(carTune(g.what()).price * .45f);
      if (ui.item(catalogue.name(g.what()), cash(p, v))) {
        for (int k = 0; k < Vehicles::kMax; ++k)
          if (s->cars[k].garage == i && s->cars[k].mode != CarMode::None) s->cars[k].garage = -1, s->cars[k].owned = false;
        g.on = false;
        s->eco.earn(p);
      }
    } else {
      if (fee) cash(fee, v); else snprintf(v, sizeof v, "%d %%", (int)g.health);
      if (ui.item(catalogue.name(g.what()), v) && bringCar(i, fee)) go(Screen::Play);
    }
  }
  if (!any) ui.label("Sin vehículos propios");
}
void Game::scrPhone() {
  Session& S = *s;
  Economy& e = S.eco;
  char v[24], b[16];
  const float X = 252, Y = 12;
  art.round(X, Y, 138, 216, 0, 30), art.round(X + 4, Y + 4, 130, 208, c565(30, 22, 52), 32);
  art.text(X + 12, Y + 7, clock(b), Dim), art.textR(X + 126, Y + 7, cash(e.money, v), Green);
  static const char* const T[8] = {"Teléfono", "Trabajos", "Mis vehículos", "Mochila", "Circuitos", "Expediente", "Línea 1", "Favores"};
  art.text(X + 12, Y + 20, T[page_ % 8], Sand, F_HEAD);
  ui.list(X + 6, Y + 40, 122, 11, 15.2f);
  const bool free = !mis->active() && S.inside() < 0, calm = !S.crime.wanted.stars();
  auto home = [&] { if (ui.item("Volver") || ui.back()) page_ = 0; };
  if (page_ == 0) {
    if (ui.item("Pendiente", nullptr, true, I_PLAN)) open(Screen::Pause), page_ = 1;
    else if (ui.item("Pedir un taxi", nullptr, S.inside() < 0 && !S.player.driving() && calm, I_PTAXI)) {
      if (S.taxi() >= 0) go(Screen::Play), audio.play(Sfx::Ok); else note("No hay taxis cerca");
    } else if (ui.item("Mis vehículos", nullptr, S.inside() < 0 && calm, I_CAR)) page_ = 2;
    else if (ui.item("Trabajos", nullptr, free && calm, I_BAG)) page_ = 1;
    else if (ui.item("Línea 1", nullptr, true, I_BUS)) {
      float d = 1e9f;
      for (int i = 0; i < S.tren.estaciones(); ++i) if (const float q = len(S.tren.entrada(i) - S.where()); q < d) d = q, trenDe_ = i;
      if (S.tren.dentro()) trenDe_ = S.tren.suyo().est;
      page_ = 6;
    } else if (ui.item("Mochila", nullptr, true, I_BOX)) page_ = 3;
    else if (ui.item("Expediente", nullptr, true, I_POLICE)) page_ = 5;
    else if (ui.item("Tienda", nullptr, !mis->active(), I_CART)) preview_ = -1, open(Screen::Store);
    else if (ui.item("Cámara", nullptr, S.inside() < 0 && !S.moving(), I_CAMERA)) {
      const Camera k = S.cam.camera();
      const V3 f = norm(k.at - k.eye);
      cam_ = {k.eye, atan2f(f.x, f.z), asinf(clampf(f.y, -1, 1)), k.fovY, 0, true};
      open(Screen::Photo);
    } else if (ui.back() || (in_.hit(A_PHONE) && t_ > .1f)) close();
  } else if (page_ == 1) {
    if (ui.item("Reparto", nullptr, free)) { if (mis->startDelivery()) go(Screen::Play); else note("Ahora no hay pedidos por aquí"); }
    else if (ui.item("Taxista", nullptr, free && S.player.driving() && Missions::llevaGente(S.cars[S.player.car()].kind))) { if (mis->startTaxi()) go(Screen::Play); }
    else if (ui.item("Favores del barrio", ">", free && S.edad == 2)) page_ = 7;
    else if (ui.item("Circuitos", ">", free)) page_ = 4;
    ui.label("Taxi: auto o mototaxi.");
    home();
  } else if (page_ == 2) {
    carsPage(25, false);
    if (screen == Screen::Phone) home();
  } else if (page_ == 3) {
    bool any = false;
    for (int i = 0; i < (int)Item::Count; ++i) {
      if (!e.items[i]) continue;
      any = true;
      snprintf(v, sizeof v, "x%d", e.items[i]);
      if (ui.item(kItem[i].name, v)) useItem((Item)i);
    }
    for (int i = 0; i < (int)Good::Count; ++i) {
      if (!e.goods[i]) continue;
      any = true;
      snprintf(v, sizeof v, "x%d", e.goods[i]);
      ui.item(kGood[i].name, v, false);
    }
    if (e.worth()) { char q[40]; snprintf(q, sizeof q, "Para vender: unos S/ %d", e.worth()); ui.label(q, Sand); }
    if (!any && !S.crime.arsenal.bag.count()) ui.label("Vacía");
    Arsenal& A = S.crime.arsenal;
    const Bag bag = A.stored();
    for (int i = 0; i < Bag::kSlots; ++i) {  // elegir una la pone en la mano
      if (!bag.slot[i].id) continue;
      if (packOf(bag.slot[i].id)) snprintf(v, sizeof v, i == bag.now ? "%d <" : "%d", bag.slot[i].ammo); else snprintf(v, sizeof v, i == bag.now ? "<" : " ");
      if (ui.item(armName(bag.slot[i].id), v)) A.select(i == bag.now ? -1 : i);
    }
    home();
  } else if (page_ == 5) {  // lo que la policia tiene de el
    char q[64];
    int n = 0;
    for (const Case& k : S.crime.cases.list) {
      if (!k.state || k.hero != S.hero) continue;
      ++n;
      ui.label(k.poi >= 0 ? S.poiName(k.poi) : kCrime[k.crime].name, k.state == 1 ? Coral : Dim);
      ui.item(clueText(k, q), k.state == 1 ? "abierto" : "frío", false);
    }
    if (!n) ui.label("No buscan a nadie como tú.", Green);
    if (e.debt) snprintf(q, sizeof q, "Multas sin pagar: S/ %d", e.debt), ui.label(q, Coral);
    if (n) ui.label("Cambia de ropa o de carro.", Sand);
    home();
  } else if (page_ == 6) {                       // Linea 1: los proximos trenes y donde avisar. El tren para en todas, se elija lo que se elija
    Tren& T = S.tren;
    const int fin = S.world->nstation - 1, aqui = std::clamp(trenDe_, 0, fin);
    char q[72];
    ui.label(T.nombre(aqui), Sand);
    for (int dir : {1, -1}) {
      if (dir > 0 ? aqui == fin : aqui == 0) continue;
      float t;
      T.siguiente(aqui, dir, &t);
      snprintf(q, sizeof q, "A %s", T.corto(dir > 0 ? fin : 0));
      if (t <= 0) snprintf(v, sizeof v, "en andén"); else snprintf(v, sizeof v, "%d:%02d", (int)t / 60, (int)t % 60);
      ui.item(q, v, false, I_BUS);
    }
    ui.label("Avisarme al llegar a", Dim);
    for (int i = 0; i <= fin; ++i) {
      if (i == aqui) continue;
      snprintf(v, sizeof v, "%s", i == T.destino ? "elegida" : i > aqui ? "sur" : "norte");
      if (ui.item(T.corto(i), v, true, I_BUS)) { T.destino = T.destino == i ? -1 : i, audio.play(Sfx::Ok), close(); break; }
    }
    if (screen == Screen::Phone && (ui.item("Cerrar") || ui.back())) close();
  } else if (page_ == 7) {                       // favores: los que tocan en esta etapa, y los que ya se hicieron
    int n = 0;
    for (int i = 0; i < kFavores && screen == Screen::Phone; ++i) {
      const bool hecho = mis->favores >> i & 1, abierto = mis->favorAbierto(i);
      if (!hecho && !abierto) continue;
      ++n;
      if (ui.item(kFavor[i].title, hecho ? "hecho" : nullptr, abierto && free) && mis->startFavor(i)) { note(kFavor[i].brief), go(Screen::Play); break; }
    }
    if (!n) ui.label("Nadie necesita nada ahora.");
    if (screen == Screen::Phone) home();
  } else {
    for (int i = 0; i < kCircuits; ++i) {
      if (mis->best[i] > 0) snprintf(v, sizeof v, "%d:%02d", (int)mis->best[i] / 60, (int)mis->best[i] % 60); else snprintf(v, sizeof v, "-");
      if (ui.item(kCircuit[i].name, v, free) && mis->startRace(i)) go(Screen::Play);
    }
    home();
  }
  ui.endList();
}

// ---- Locales --------------------------------------------------------------------------------------------------------------
void Game::leaveShop() {
  s->cam.forced = false;
  if (preview_ >= 0 && s->inside() >= 0) s->player.look.top = kOutfit[s->eco.wearing].top, s->player.look.bottom = kOutfit[s->eco.wearing].bottom;
  preview_ = -1;
  go(Screen::Play);
}
void Game::scrShop() {
  Session& S = *s;
  Economy& e = S.eco;
  const char* type = S.poiType(shop_);
  auto is = [&](const char* k) { return !strcmp(type, k); };
  const bool home = is("casa") || is("depto") || is("motel");
  char m[24], v[24];
  const Player& P = S.player;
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
  } else if (is("armeria")) {
    if (!page_ || page_ > kShopFamilies) S.cam.forced = false;  // en una familia manda el escaparate
  } else if (is("clothes") || (home && page_ == 1)) {
    const V3 c = P.p + V3{0, 1.f, 0}, eye = c + f * 2.9f + V3{0, .35f, 0};
    const float k = fmaxf(S.col.ray(c, eye, .1f), .5f);
    S.cam.forced = true;
    S.cam.manual = Camera{c + (eye - c) * k, c + side * .62f * k, 46, .1f, 200};
  } else
    S.cam.forced = false;
  art.round(10, 14, 186, 212, Night, 26);
  art.text(20, 19, S.poiName(shop_), Sand, F_HEAD);
  art.textR(188, 210, cash(e.money, m), Green);
  ui.list(14, 40, 176, 11, 15.2f);
  bool out = false;
  auto buy = [&](int cost) {
    if (e.pay(cost)) return moneyWas_ = e.money, audio.play(Sfx::Cash), true;
    return note("No alcanza el dinero"), false;
  };
  const float up = S.crime.cases.markup(shop_, S.weather.day());  // tras un atraco suben los precios
  auto dear = [&](int price) { return (int)ceilf((float)price * up); };
  auto stock = [&](Item k) {  // para llevar
    const ItemInfo& i = kItem[(int)k];
    char n[40];
    snprintf(n, sizeof n, e.items[(int)k] ? "%s (%d)" : "%s", i.name, e.items[(int)k]);
    if (ui.item(n, cash(dear(i.price), v)) && e.items[(int)k] < 9 && buy(dear(i.price))) ++e.items[(int)k], S.player.act(Anim::Pay);
  };
  auto serve = [&](const char* n, int price, int heal) {  // se toma alli
    if (ui.item(n, cash(dear(price), v)) && buy(dear(price))) S.player.health = fminf(100, P.health + (float)heal), S.player.act(heal > 15 ? Anim::Eat : Anim::Drink);
  };
  auto wardrobe = [&](bool own) {
    int row = -1, n = 0;
    for (int i = 0; i < kOutfits; ++i) {
      const bool have = e.outfits >> i & 1;
      if (own && !have) continue;
      if (n++ == ui.selected()) row = i;
      if (ui.item(kOutfit[i].name, e.wearing == i ? "puesto" : have ? "tuyo" : cash(kOutfit[i].price, v)) && (have || buy(kOutfit[i].price))) e.outfits |= (uint16_t)(1 << i), e.wearing = (uint8_t)i;
    }
    preview_ = row >= 0 ? row : e.wearing;
    S.player.look.top = kOutfit[preview_].top, S.player.look.bottom = kOutfit[preview_].bottom;
  };
  if (shopCar_) {  // taller, con el vehiculo dentro
    const int ci = P.car();
    if (ci < 0) return ui.endList(), leaveShop();
    Vehicle& c = S.cars[ci];
    if (page_ == 1) {
      for (int i = 0; i < S.cars.paints(c.kind); ++i)
        if (ui.item(S.cars.paintName(c.kind, i), c.paint == i ? "actual" : cash(120, v), c.paint != i) && buy(120)) c.paint = (uint8_t)i, storeCar(ci);
      if (ui.item("Volver") || ui.back()) page_ = 0;
      return ui.endList();
    }
    const int rc = repairCost(c), full = fuelCost(c);
    char t[40];
    ui.label(catalogue.name(c.kind), Teal);
    snprintf(t, sizeof t, "Reparar (%d %%)", (int)c.health);
    if (ui.item(t, rc ? cash(rc, v) : "perfecto", rc > 0) && buy(rc)) c.health = 100, storeCar(ci);
    if (ui.item("Pintar", ">", S.cars.paints(c.kind) > 1)) page_ = 1;
    if (ui.item("Mejorar motor", c.tuned ? "hecho" : c.garage < 0 ? "no es tuyo" : cash(900, v), !c.tuned && c.garage >= 0) && buy(900)) c.tuned = true, storeCar(ci);
    if (ui.item("Llenar el depósito", full ? cash(full, v) : "lleno", full > 0) && buy(full)) c.fuel = 1;
  } else if (is("market") || is("gas")) {
    stock(Item::Water), stock(Item::Snack), stock(Item::Fuel);
    if (is("market")) stock(Item::Kit);
  } else if (is("cafe")) {
    serve("Cortado", 4, 12), serve("Tostada con guayaba", 6, 20), serve("Pastel de la casa", 9, 30), stock(Item::Water);
  } else if (is("food")) {
    serve("Menú del día", 22, 60), serve("Lomo saltado", 26, 80), serve("Caldo de gallina", 14, 35), stock(Item::Snack);
  } else if (is("bar") && page_ == 2) {  // en el bar siempre hay quien compra sin preguntar de donde sale
    ui.label("Compran lo que sobra", Teal);
    bool any = false;
    for (int i = 0; i < (int)Good::Count; ++i) {
      if (!e.goods[i]) continue;
      any = true;
      char n[40];
      snprintf(n, sizeof n, "%s (%d)", kGood[i].name, e.goods[i]);
      if (ui.item(n, cash(kGood[i].price, v))) --e.goods[i], e.earn(kGood[i].price), moneyWas_ = e.money, audio.play(Sfx::Cash), S.player.act(Anim::Give);
    }
    if (!any) ui.label("No llevas nada para vender.", Sand);
    if (ui.item("Volver") || ui.back()) page_ = 0;
    return ui.endList();
  } else if (is("bar")) {
    serve("Limonada con menta", 6, 14), serve("Tacos de pescado", 16, 45), serve("Refresco", 4, 10);
    if (ui.item("Vender objetos", ">", e.worth() > 0)) page_ = 2;
    if (ui.item("Quedarse una hora", cash(10, v)) && buy(10)) return ui.endList(), S.go(Session::Go::Hours, -1, {}, 0, 1), leaveShop();
  } else if (is("clothes") || (home && page_ == 1)) {
    wardrobe(home);
    if (home) {
      if (ui.item("Volver") || ui.back()) page_ = 0, S.player.look.top = kOutfit[e.wearing].top, S.player.look.bottom = kOutfit[e.wearing].bottom;
      return ui.endList();
    }
  } else if (home) {
    const int bed = is("motel") ? 35 : 0;
    auto sleep = [&](float h) {
      if (bed && !buy(bed)) return false;
      ui.endList();
      S.go(Session::Go::Hours, -1, {}, 0, h);
      leaveShop();
      saveT_ = 2;
      return true;
    };
    if (ui.item("Dormir hasta la mañana", bed ? cash(bed, v) : nullptr) && sleep(fmodf(32 - S.weather.hour(), 24))) return;
    if (ui.item("Dormir ocho horas", bed ? cash(bed, v) : nullptr) && sleep(8)) return;
    if (ui.item("Armario", ">")) page_ = 1;
    if (ui.item("Guardar partida", nullptr, !mis->active())) return ui.endList(), leaveShop(), go(Screen::Pause), saveMode_ = 1, open(Screen::Slots);
  } else if (is("garage") || is("varadero")) {
    ui.label("Entra en carro por la puerta", Sand), ui.label("para repararlo o pintarlo.", Sand);
    stock(Item::Fuel);
    ui.label("Tus vehículos");
    carsPage(0, false);
  } else if (is("dealer")) {
    if (ui.item("Ver el catálogo", ">")) return ui.endList(), leaveShop(), open(Screen::Store);
    ui.label("Vender");
    carsPage(0, true);
  } else if (is("armeria")) {
    Arsenal& A = S.crime.arsenal;
    if (S.crime.armory.busy()) return ui.endList(), leaveShop();
    if (page_ > 0) {
      const int f = page_ - 1;
      if (f < kShopFamilies) {
        int row = 0;
        for (int k = 0; k < 10; ++k) {
          const int id = armId((Family)f, k);
          if (arm(id).from != From::Shop) continue;
          if (row++ == ui.selected()) S.crime.armory.display(id);
          const bool mine = A.bag.find(id) >= 0;
          if (!ui.item(arm(id).name, mine ? "tuya" : cash(arm(id).price, v), !mine)) continue;
          if (A.bag.count() == Bag::kSlots) note("No te cabe otra: vende una");
          else if (S.crime.armory.serve(id)) moneyWas_ = e.money, audio.play(Sfx::Cash); else note("No alcanza el dinero");
        }
      } else {
        for (int i = 0; i < Bag::kSlots; ++i)
          if (const int id = A.bag.slot[i].id; id && ui.item(armName(id), cash(priceOf(id) * 2 / 5, v))) { A.lose(i), e.earn(priceOf(id) * 2 / 5), moneyWas_ = e.money, audio.play(Sfx::Cash); break; }
        if (!A.bag.count()) ui.label("No llevas nada");
      }
      if (ui.item("Volver") || ui.back()) page_ = 0;
      return ui.endList();
    }
    for (int f = 0; f < kShopFamilies; ++f) if (ui.item(kFamily[f], ">")) page_ = f + 1;
    const int fill = A.refillCost();
    if (ui.item("Cargas para todo", fill ? cash(fill, v) : "llenas", fill > 0) && buy(fill)) A.refill();
    if (ui.item("Vender", ">", A.bag.count() > 0)) page_ = kShopFamilies + 1;
  } else if (is("hospital")) {
    snprintf(m, sizeof m, "Salud: %d %%", (int)P.health);
    ui.label(m, P.health < 50 ? Coral : Green);
    if (ui.item("Consulta médica", P.health > 99 ? "no hace falta" : cash(35, v), P.health <= 99) && buy(35)) S.player.health = 100;
    stock(Item::Kit);
  } else if (is("police")) {
    char t[40];
    snprintf(t, sizeof t, "Multas pendientes: %s", cash(e.debt, v)), ui.label(t, e.debt ? Coral : Green);
    const int n = std::min(e.debt, e.money);
    if (ui.item("Pagar las multas", nullptr, n > 0) && buy(n)) e.debt -= n;
    if (const int k = S.crime.cases.open(S.hero)) {  // reconocer lo que hay abierto y cerrarlo
      const int due = S.crime.cases.fines(S.hero);
      snprintf(t, sizeof t, "Expedientes abiertos: %d", k), ui.label(t, Coral);
      if (ui.item("Cerrarlos pagando", cash(due, v)) && buy(due)) S.crime.cases.settle(S.hero), e.fines += due;
    } else
      ui.label("Sin expedientes abiertos", Green);
  } else if (is("bank")) {
    char t[40];
    snprintf(t, sizeof t, "En la cuenta: %s", cash(e.bank, v)), ui.label(t, Teal);
    for (int n : {100, 1000}) if (snprintf(t, sizeof t, "Depositar S/ %d", n), ui.item(t, nullptr, e.money >= n)) e.money -= n, e.bank += n, moneyWas_ = e.money, audio.play(Sfx::Cash);
    if (ui.item("Depositar todo", nullptr, e.money > 0)) e.bank += e.money, e.money = 0, moneyWas_ = 0, audio.play(Sfx::Cash);
    for (int n : {100, 1000}) if (snprintf(t, sizeof t, "Retirar S/ %d", n), ui.item(t, nullptr, e.bank >= n)) e.bank -= n, e.money += n, moneyWas_ = e.money, audio.play(Sfx::Cash);
    if (ui.item("Retirar todo", nullptr, e.bank > 0)) e.money += e.bank, e.bank = 0, moneyWas_ = e.money, audio.play(Sfx::Cash);
  } else if (is("gym")) {
    if (ui.item("Entrenar una hora", cash(12, v)) && buy(12)) return ui.endList(), S.go(Session::Go::Hours, -1, {}, 0, 1), leaveShop();
    stock(Item::Water);
  } else if (is("taxi")) {
    if (ui.item("Pedir un taxi para salir", nullptr, S.taxiCar < 0)) { if (S.taxi() >= 0) out = true; else note("No hay taxis libres ahora"); }
  } else
    ui.label("Hoy no hay nada más aquí.");
  if (screen != Screen::Shop) return ui.endList();
  if (ui.item("Salir") || ui.back()) out = true;
  ui.endList();
  if (out) leaveShop();
}
// Tienda del menu de pausa: encargos a domicilio y los modelos del catalogo
void Game::scrStore() {
  Session& S = *s;
  Economy& e = S.eco;
  static const struct { const char* name; CarKind k; } C[8] = {{"Turismos", CarKind::Sedan}, {"Compactos", CarKind::Hatch}, {"Todoterrenos", CarKind::Suv}, {"Camionetas", CarKind::Pickup}, {"Cupés", CarKind::Sport}, {"Furgonetas", CarKind::Van}, {"Camiones", CarKind::Truck}, {"Motos", CarKind::Moto}};
  char v[24], m[24];
  if (!page_) ui.backdrop(12);
  art.round(10, 14, 186, 212, Night, 26);
  art.text(20, 19, page_ ? C[storeClass_].name : "Tienda", Sand, F_HEAD), art.textR(188, 210, cash(e.money, m), Green);
  auto buy = [&](int cost) {
    if (e.pay(cost)) return moneyWas_ = e.money, audio.play(Sfx::Cash), true;
    return note("No alcanza el dinero"), false;
  };
  ui.list(14, 40, 176, 11, 15.2f);
  if (page_ == 0) {
    ui.label("Encargos a domicilio", Coral);
    for (Item k : {Item::Water, Item::Snack, Item::Kit, Item::Fuel}) {
      char n[40];
      snprintf(n, sizeof n, e.items[(int)k] ? "%s (%d)" : "%s", kItem[(int)k].name, e.items[(int)k]);
      if (ui.item(n, cash(kItem[(int)k].price + 5, v)) && e.items[(int)k] < 9 && buy(kItem[(int)k].price + 5)) ++e.items[(int)k];
    }
    ui.label("Vehículos nuevos", Coral);
    for (int i = 0; i < 8; ++i) if (ui.item(C[i].name, ">")) storeClass_ = i, storeAt_ = 0, page_ = 1, preview_ = -1;
    if (ui.item("Volver") || ui.back()) close();
    return ui.endList();
  }
  if (page_ == 1) {
    int row = 0, shown = 0, last = 0;
    for (int i = 0; i < kModels; ++i) {
      if (catalogue.kind(i) != C[storeClass_].k) continue;
      ++last;
      if (row++ < shopPage_ * 40 || shown >= 40) continue;
      if (shown++ == ui.selected()) preview_ = i;
      if (ui.item(catalogue.name(catalogue.kind(i)), cash((int)carTune(catalogue.kind(i)).price, v))) preview_ = i, page_ = 2, storeAt_ = 1;
    }
    if (last > 40 && ui.item("Más modelos")) shopPage_ = (shopPage_ + 1) % ((last + 39) / 40), ui.select(0);
    if (ui.item("Volver") || ui.back()) page_ = 0, shopPage_ = 0, preview_ = -1, S.cam.forced = !playing;
    ui.endList();
  } else {
    const ModelKind k = catalogue.kind(preview_);
    const int price = (int)carTune(k).price;
    ui.label(catalogue.name(k), Teal);
    static const char* N[vi::kPaints];
    for (int i = 0; i < vi::kPaints; ++i) N[i] = S.cars.paintName(k, i);
    uint8_t p = (uint8_t)(storeAt_ & 15);
    if (ui.pick("Color", p, N, vi::kPaints)) storeAt_ = p;
    if (ui.item("Comprar", cash(price, v), playing)) {
      int g = -1;
      for (int i = 0; i < Economy::kGarage && g < 0; ++i) if (!e.garage[i].on) g = i;
      if (g < 0) note("El garaje está lleno: vende uno antes");
      else if (buy(price)) {
        e.addCar(k, p);
        const int c = S.inside() < 0 ? S.deliver(k, p, 100, 1) : -1;
        if (c >= 0) S.cars[c].garage = (int8_t)g;
        note(c >= 0 ? "Entregado: espera en la calle" : "Tuyo: pídelo con el teléfono");
        page_ = 1;
      }
    }
    if (ui.item("Volver") || ui.back()) page_ = 1;
    ui.endList();
  }
  if (preview_ >= 0 && page_) {
    const CarTune& T = carTune(catalogue.kind(preview_));
    art.round(214, 160, 176, 66, Night, 25);
    art.text(222, 164, T.name, White, F_HEAD);
    auto bar = [&](float y, const char* n, float k) { art.text(222, y, n, Dim), ui.bar(290, y + 5, 92, 3, k, Coral); };
    bar(182, "Velocidad", T.vmax / 66), bar(195, "Aceleración", T.accel / 8.2f), bar(208, "Agarre", T.grip / 1.2f);
  }
}

// ---- Ayuda: todo lo que durante la partida no se explica -----------------------------------------------------------------------
void Game::scrHelp() {
  struct Topic { const char* name; Icon icon; const char* text; };
  char k[10][16];
  auto key = [&](int i, Action a) { snprintf(k[i], sizeof k[i], "%s", keyName(cfg.key[a])); return k[i]; };
  static char body[1000];
  static const char* const N[13] = {"Moverse", "Conducir", "Iconos de acción", "Mapa y rutas", "Teléfono", "Línea 1", "Misiones", "Vecinos", "Policía", "Atracos y objetos", "La casa", "Guardar", "Fotos y cinemáticas"};
  static const Icon I[13] = {I_HAND, I_WHEEL, I_PLAN, I_MAP, I_PHONE, I_BUS, I_STAR, I_TALK, I_POLICE, I_FIST, I_PHOME, I_SAVE, I_CAMERA};
  ui.backdrop(14);
  art.round(10, 10, 136, 220, Night, 26), art.round(150, 10, 240, 220, Night, 26);
  art.text(20, 14, "Ayuda", Sand, F_HEAD);
  ui.list(14, 33, 128, 14, 13.7f);
  for (int i = 0; i < 13; ++i) ui.item(N[i], nullptr, true, I[i]);
  const bool out = ui.item("Volver") || ui.back();
  const int t = ui.selected() < 13 ? ui.selected() : 0;
  ui.endList();
  switch (t) {
    case 0: snprintf(body, sizeof body, "%s %s %s %s: caminar.\n%s: correr. %s: saltar.\nEl ratón mueve la cámara; la rueda la acerca.\n%s: cambiar de cámara. %s: mirar atrás.\n%s: cámara de cine.\n\nBotón izquierdo: golpear o usar el equipo. Botón derecho: cubrirse o apuntar.\nQuien cae se queda aturdido un rato y luego se levanta.\n\nA pie, flechas a los lados: cambiar de arma. Abajo: guardarla. 1 a 8: sacar la de ese puesto.", key(0, A_FORWARD), key(1, A_LEFT), key(2, A_BACK), key(3, A_RIGHT), key(4, A_RUN), key(5, A_JUMP), key(6, A_CAMERA), key(7, A_LOOKBACK), key(8, A_CINEMA)); break;
    case 1: snprintf(body, sizeof body, "%s: subir o bajar.\n%s y %s: acelerar y frenar.\n%s: freno de mano. %s: bocina. %s: luces.\nFlechas izquierda y derecha: cambiar de emisora.\n\nCada modelo tiene su peso, su motor y su agarre. Los golpes se acumulan: primero pierde fuerza, luego echa humo y al final no arranca. En un taller queda como nuevo, y si te atascas o vuelcas aparece el icono de la grúa. También puedes salir y empujarlo hasta ponerlo en pie.\nEl depósito se llena en las gasolineras.", key(0, A_VEHICLE), key(1, A_FORWARD), key(2, A_BACK), key(3, A_BRAKE), key(4, A_HORN), key(5, A_LIGHTS)); break;
    case 2: snprintf(body, sizeof body, "En el borde derecho aparece un icono por cada cosa que se puede hacer ahí mismo, con su tecla.\n\nPuerta y %s: entrar. Coche y %s: conducir. Bocadillo y %s: hablar. Teléfono y %s. Mapa y %s.\n\n%s + %s oculta o muestra los iconos. La combinación se cambia en Configuración, Controles, y se recuerda.", key(0, A_USE), key(1, A_VEHICLE), key(0, A_USE), key(2, A_PHONE), key(3, A_MAP), cfg.hudMod ? keyName(cfg.hudMod) : "", key(4, A_USE)), snprintf(k[5], sizeof k[5], "%s", keyName(cfg.hudKey)); break;
    case 3: snprintf(body, sizeof body, "%s abre el mapa de Lima, diecisiete distritos en 792 km2: calles, barrios, estaciones, locales, tu posición y lo pendiente.\n\nArrastra con el ratón o las flechas. La rueda acerca. Intro pone un marcador y traza la ruta; otra vez Intro sobre él lo quita. Caben ocho.\n%s: pantalla completa.\n\nEl minimapa gira contigo y se puede cambiar de tamaño o quitar en Configuración, Subtítulos e iconos.", key(0, A_MAP), key(1, A_VEHICLE)); break;
    case 4: snprintf(body, sizeof body, "%s abre el teléfono: pedir un taxi o tu coche, trabajos de reparto, de taxista y de mototaxista, favores del barrio, circuitos, la mochila, la tienda y la cámara.\n\nEn el taxi eliges el destino en el mapa. Si no quieres esperar, el icono de salir salta el viaje.", key(0, A_PHONE)); break;
    case 5: snprintf(body, sizeof body, "De Bayóvar a Villa El Salvador: 26 estaciones y un tren por minuto en cada sentido.\n\nPasa los torniquetes (S/ 2) y sube al andén. Cuando abran las puertas, entra andando. Dentro se camina, se pasa de un coche a otro y, junto a un asiento libre, %s: sentarse; muévete para levantarte. Sentado, mantén %s para que el tiempo corra más.\n\nPara en todas las estaciones: baja donde quieras. Con %s en la estación, o en el teléfono, ves el horario y eliges dónde te avisa.\n\nSe puede bajar a las vías. Los trenes no frenan.", key(0, A_USE), key(1, A_RUN), key(2, A_USE)); break;
    case 6: snprintf(body, sizeof body, "Las historias empiezan en la estrella. Los personajes te dicen qué hacer: escucha o lee los subtítulos.\n\nSi se te olvida, está en Pausa, Partida. También se puede activar un recordatorio breve en Configuración, Jugabilidad.\n\nSi algo sale mal: flecha circular para repetir, aspa para dejarlo.\nHay decisiones que cambian lo que viene después."); break;
    case 7: snprintf(body, sizeof body, "Alrededor tuyo viven 6.000 personas con casa, trabajo, horario, familia y amigos. En tu zona siempre son las mismas, y se acuerdan de cómo las tratas. Quien va acompañado va con los suyos.\n\nHablan de sus cosas y se oye al pasar. Para hablar con alguien, o con un agente de ronda, acércate y pulsa %s: solo entonces se escribe lo que te dicen.\n\nSi te pegas demasiado, les cortas el paso o las sigues, primero miran, luego se apartan, protestan y al final se van o piden ayuda.\nTambién hay 3.500 vehículos de 2.100 modelos, cada uno con su placa y su dueño: mototaxis, combis, camiones, buses.", key(0, A_USE)); break;
    case 8: snprintf(body, sizeof body, "Nadie sabe lo que nadie ve. Si alguien llama o te ve una patrulla, aparecen escudos, y el marco del minimapa late cuando la ves o la oyes cerca. Lo que se dicen por la emisora es cosa suya: fíjate en lo que hacen. Para despistarlos, sal de su vista y aléjate.\n\nPor poca cosa solo hay multa. Lo grave deja un expediente con lo que sabían: tu ropa, tu coche. Un agente que te vea igual se te queda mirando, pregunta por la emisora y acaba reconociéndote. Cambiarte o cambiar de coche despista; los días lo enfrían.\n\nEl teléfono, en Expediente, dice qué tienen. En la comisaría se paga y se cierra. Si te detienen pierdes las cargas, el botín y los objetos."); break;
    case 9: snprintf(body, sizeof body, "Quien queda aturdido suelta lo que lleva: la mano y %s para agacharte a recogerlo. El dinero va al bolsillo y lo demás a la mochila; en un bar lo compran.\n\nEn tiendas, cafés, gasolineras, bares y en el banco, mantén %s mirando a quien atiende. Sin nada en la mano muchos se niegan. No dejes de mirarlo mientras llena la bolsa y recógela en el mostrador.\n\nPuede haber un aviso silencioso: no te entretengas. El local cierra hasta la mañana siguiente, no te vende en unos días y sube los precios.", key(0, A_USE), key(1, A_BLOCK)); break;
    case 10: snprintf(body, sizeof body, "Mateo crece en la casa de sus padres, en Huáscar, y más tarde alquila un cuarto en San Carlos. Con los años, la casa cambia.\n\nDentro: la cama para dormir y guardar, la nevera, la ducha, la tele, el armario con tu ropa, la mochila y el tablero con lo pendiente.\n\nDe niño, Mateo ni pelea ni maneja: el prólogo es para caminar y mirar. Desde el capítulo 1 se pelea a mano limpia, y la policía responde: testigos, búsqueda, persecución y detención. Los carros y las armas llegan de adulto."); break;
    case 11: snprintf(body, sizeof body, "La partida se guarda sola en momentos tranquilos: el disquete de la esquina parpadea un instante. También puedes guardar en Pausa o en la cama, en cuatro ranuras.\n\nCada ranura tiene una copia. Si se corta la luz o se suelta la unidad mientras escribe, la anterior sigue bien."); break;
    default: snprintf(body, sizeof body, "Las cinemáticas y conversaciones se saltan con Esc. Las que ya viste están en Galería.\n\nEstudio fotográfico: %s %s %s %s para volar, ratón para mirar, rueda para el zoom, flechas para el filtro, %s para ocultar los datos e Intro o clic para disparar.\nLas fotos se guardan junto a tus partidas y se ven en Galería.", key(0, A_FORWARD), key(1, A_LEFT), key(2, A_BACK), key(3, A_RIGHT), key(4, A_HORN)); break;
  }
  if (t == 2) {  // la tecla de la combinacion se escribe aparte: puede ser cualquiera
    snprintf(body, sizeof body, "En el borde derecho aparece un icono por cada cosa que se puede hacer ahí mismo, con su tecla.\n\nPuerta y %s: entrar. Coche y %s: conducir. Bocadillo y %s: hablar. Teléfono y %s. Mapa y %s.\n\n%s%s%s oculta o muestra los iconos. La combinación se cambia en Configuración, Controles, y se recuerda.", k[0], k[1], k[0], k[2], k[3], cfg.hudMod ? (snprintf(k[6], sizeof k[6], "%s", keyName(cfg.hudMod)), k[6]) : "", cfg.hudMod ? " + " : "", k[5]);
  }
  art.icon(166, 26, I[t], Coral), art.text(180, 17, N[t], Sand, F_HEAD);
  // A poca resolucion la letra es mayor respecto a la pantalla y algun tema no cabe: se pasa de pagina con las flechas a los lados
  if (helpAt_ != t) helpAt_ = t, helpPage_ = 0;
  const int n = art.pages(158, 40, 226, 186, body, White, helpPage_);
  if (n > 1) {
    snprintf(k[9], sizeof k[9], "« %d/%d »", helpPage_ + 1, n), art.textR(382, 20, k[9], Teal);
    if (in_.hit(A_MRIGHT) || ui.clicked(340, 14, 46, 18)) helpPage_ = (helpPage_ + 1) % n, ui.sound = Ui::Move;
    if (in_.hit(A_MLEFT)) helpPage_ = (helpPage_ + n - 1) % n, ui.sound = Ui::Move;
  }
  helpPage_ = std::min(helpPage_, n - 1);
  if (out) close();
}

// ---- Galeria y fotos ----------------------------------------------------------------------------------------------------------------
static void photoPath(char (&b)[48], int id) { snprintf(b, sizeof b, "gp4/partidas/foto%02d.bmp", id); }
void Game::doPhoto(void* g) {  // tarea de almacenamiento: BMP de 16 bits, que abre cualquier ordenador
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  char p[48], t[48];
  photoPath(p, G.shotN_), snprintf(t, sizeof t, "gp4/partidas/foto.tmp");
  // Las fotos comparten unidad con las partidas, y en la memoria de la consola caben pocas: se deja siempre sitio para guardar
  uint64_t total = 0, libre = 0;
  const bool cabe = !fs.space(total, libre) || !total || libre > (uint64_t)(G.shotW_ * G.shotH_ * 2) * 2 + (512u << 10);
  bool ok = cabe && fs.mkdir("gp4") && fs.mkdir("gp4/partidas");
  G.shotFull_ = !cabe;
  if (fs.size(t) >= 0) fs.remove(t);
  const int W = G.shotW_, H = G.shotH_, h = ok ? fs.open(t, true) : -1;
  if (h >= 0) {
    uint8_t head[70] = {'B', 'M'};
    auto put = [&](int at, uint32_t v) { memcpy(head + at, &v, 4); };
    put(2, 70 + (uint32_t)(W * H) * 2), put(10, 70), put(14, 56), put(18, (uint32_t)W), put(22, (uint32_t)-H), put(26, 1 | 16 << 16), put(30, 3), put(34, (uint32_t)(W * H) * 2), put(38, 2835), put(42, 2835), put(54, 0xF800), put(58, 0x07E0), put(62, 0x001F);
    ok = fs.write(h, head, 70);
    for (int o = 0; ok && o < W * H; o += 8192) ok = fs.write(h, G.shot_ + o, (uint32_t)std::min<int>(8192, W * H - o) * 2);
    ok = fs.close(h) && ok;
    if (ok && fs.size(p) >= 0) ok = fs.remove(p);
    ok = ok && fs.rename(t, p);
  } else
    ok = false;
  G.photoState_.store(ok ? 2 : 3, std::memory_order_release);
}
void Game::doList(void* g) {
  auto& G = *(Game*)g;
  char p[48];
  int n = 0;
  for (int i = 0; i < 40; ++i) if (photoPath(p, i), G.plat->usb()->size(p) > 70) G.photoId_[n++] = (uint8_t)i;
  G.photos_ = n;
  G.photoState_.store(8, std::memory_order_release);
}
void Game::doView(void* g) {
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  char p[48];
  photoPath(p, G.shotN_);
  uint8_t head[70];
  const int h = fs.open(p, false);
  bool ok = h >= 0 && fs.read(h, 0, head, 70) == 70 && head[0] == 'B' && head[1] == 'M';
  int32_t W = 0, H = 0;
  if (ok) memcpy(&W, head + 18, 4), memcpy(&H, head + 22, 4), H = -H;
  ok = ok && W > 0 && H > 0 && W <= kScreenW && H <= kScreenH;
  for (int o = 0; ok && o < W * H; o += 8192) { const uint32_t n = (uint32_t)std::min<int>(8192, W * H - o) * 2; ok = fs.read(h, 70 + (uint32_t)o * 2, G.shot_ + o, n) == (int32_t)n; }
  if (h >= 0) fs.close(h);
  G.shotW_ = W, G.shotH_ = H;
  G.photoState_.store(ok ? 5 : 6, std::memory_order_release);
}
void Game::doErase(void* g) {
  auto& G = *(Game*)g;
  char p[48];
  photoPath(p, G.shotN_);
  G.plat->usb()->remove(p);
  doList(g);
}
// La resolucion de todo: mundo, letra, menus y mapa. No cambia hasta que se vuelve a elegir
void Game::scrGallery() {
  ui.backdrop(14);
  art.round(40, 10, 320, 220, Night, 26);
  static const char* const T[4] = {"Galería", "Cinemáticas", "Fotos", "Lugares"};
  art.text(52, 14, T[page_ & 3], Sand, F_HEAD);
  ui.list(46, 34, 306, 12, 15.6f);
  char b[32];
  if (page_ == 0) {
    int n = 0, q = 0;
    uint32_t seen = scenesSeen | 1;
    if (!playing) for (int i = 0; i < kSlots; ++i) if (saves.slot(i).used) seen |= saves.slot(i).data.scenes;
    scenesSeen |= seen;
    for (int i = 0; i < kScenes; ++i) n += seen >> i & 1;
    for (int i = 0; i < kSpots; ++i) q += mis->spots >> i & 1;
    snprintf(b, sizeof b, "%d de %d", n, kScenes);
    if (ui.item("Cinemáticas", b, true, I_TV)) page_ = 1;
    if (ui.item("Fotos", nullptr, photoState_ == 0 || photoState_ >= 2, I_CAMERA) && queue->post(doList, this)) photoState_ = 7, page_ = 2;
    snprintf(b, sizeof b, "%d de %d", q, kSpots);
    if (ui.item("Lugares", b, true, I_EYE)) page_ = 3;
    if (ui.item("Volver") || ui.back()) close();
  } else if (page_ == 1) {
    for (int i = 0; i < kScenes; ++i) {
      const bool on = scenesSeen >> i & 1;
      if (ui.item(on ? sceneName(i) : "Aún no vista", nullptr, on && !playing) && !playing) {
        film.start(i, *s), sceneNext_ = 2;
        audio.stopAll();
        ui.endList();
        go(Screen::Scene);
        return;
      }
    }
    if (playing) ui.label("Se ven desde el menú principal, con la partida cerrada.", Sand);
    if (ui.item("Volver") || ui.back()) page_ = 0;
  } else if (page_ == 2) {
    if (photoState_ == 7) ui.label("Leyendo la unidad...", Teal);
    else {
      if (!photos_) ui.label("Todavía no hay ninguna. Hazlas en Pausa, Estudio fotográfico.");
      for (int i = 0; i < photos_; ++i) {
        snprintf(b, sizeof b, "Foto %d", photoId_[i] + 1);
        if (!ui.item(b, nullptr, true, I_CAMERA)) continue;
        if (!shot_) shot_ = (uint16_t*)bigAlloc(kScreenW * kScreenH * 2);
        shotN_ = photoId_[i];
        if (shot_ && queue->post(doView, this)) { photoState_ = 4; ui.endList(); open(Screen::Viewer); return; }
      }
    }
    if (ui.item("Volver") || ui.back()) page_ = 0;
  } else {
    for (int i = 0; i < kSpots; ++i) ui.item(mis->spots >> i & 1 ? kSpot[i].name : "Por descubrir", nullptr, mis->spots >> i & 1, I_EYE);
    const int k = ui.selected();
    if (k < kSpots && mis->spots >> k & 1) note(kSpot[k].text);
    if (ui.item("Volver") || ui.back()) page_ = 0;
  }
  ui.endList();
}
void Game::scrViewer() {
  const int st = photoState_.load(std::memory_order_acquire);
  h_.fill(0, 0, h_.w, h_.h, 0);
  if (st == 5) {
    const float k = fminf((float)h_.w / (float)shotW_, (float)h_.h / (float)shotH_);
    const int w = (int)((float)shotW_ * k), h = (int)((float)shotH_ * k), x0 = (h_.w - w) / 2, y0 = (h_.h - h) / 2;
    const int32_t d = (int32_t)(65536 / k);
    for (int y = 0; y < h; ++y) {
      const uint16_t* q = shot_ + std::min(shotH_ - 1, (int)(y * (int64_t)d >> 16)) * shotW_;
      uint16_t* o = h_.px + (y0 + y) * h_.w + x0;
      for (int x = 0; x < w; ++x) o[x] = q[std::min(shotW_ - 1, (int)(x * (int64_t)d >> 16))];
    }
  } else
    art.textC(200, 112, st == 6 ? "Esta foto no se puede leer" : "Leyendo...", Dim);
  if (t_ < 3) art.round(110, 218, 180, 15, Night, 24), art.textC(200, 220, "Esc volver    F borrar", Dim);
  if (st == 4) return;
  if (in_.hit(A_VEHICLE)) ask("¿Borrar esta foto?", "Borrar", ACT_DELPHOTO);
  else if (ui.back() || ui.ok()) photoState_ = 8, close();
}
// Camara libre con el mundo en pausa
void Game::photoMode(float dt, const Input& in) {
  Session& S = *s;
  auto& c = cam_;
  c.yaw -= in.lookX, c.pitch = clampf(c.pitch - in.lookY, -1.5f, 1.5f);
  c.fov = clampf(c.fov - in.wheel * 3 + (in.on(A_ZOOMOUT) ? 20 * dt : 0) - (in.on(A_ZOOMIN) ? 20 * dt : 0), 14, 90);
  const V3 f{sinF(c.yaw) * cosF(c.pitch), sinF(c.pitch), cosF(c.yaw) * cosF(c.pitch)}, r2{cosF(c.yaw), 0, -sinF(c.yaw)};
  const float v = (in.on(A_RUN) ? 14.f : 5.f) * dt;
  V3 to = c.p + f * (v * ((in.on(A_FORWARD) ? 1.f : 0.f) - (in.on(A_BACK) ? 1.f : 0.f))) + r2 * (v * ((in.on(A_LEFT) ? 1.f : 0.f) - (in.on(A_RIGHT) ? 1.f : 0.f)));
  if (in.on(A_JUMP)) to.y += v;
  const V3 me = S.player.pos();
  if (len(to - me) < 60 && S.col.ray(c.p, to, .15f) > .99f) c.p = to;  // sin atravesar paredes ni irse de paseo
  GroundHit g;
  if (S.col.ground(c.p.x, c.p.z, c.p.y + 1.5f, g)) c.p.y = fmaxf(c.p.y, g.y + .25f);
  if (in.hit(A_HORN)) c.ui = !c.ui;
  if (in.hit(A_MRIGHT)) c.filter = (c.filter + 1) % 6;
  if (in.hit(A_MLEFT)) c.filter = (c.filter + 5) % 6;
  S.cam.forced = true;
  S.cam.manual = Camera{c.p, c.p + f, c.fov, .12f, 1100};
  flashT_ = fmaxf(0, flashT_ - dt * 2.2f);
  if ((in.hit(A_OK) || in.click) && t_ > .3f && photoState_ != 1 && flashT_ <= 0) wantShot_ = true;
}
void Game::filter(uint16_t* p, int n) const {
  if (!cam_.filter) return;
  for (int i = 0; i < n; ++i) {
    int r1 = p[i] >> 11, g1 = p[i] >> 5 & 63, b1 = p[i] & 31;
    const int l = (r1 * 2 * 5 + g1 * 9 + b1 * 2 * 2) >> 4;  // 0..63
    switch (cam_.filter) {
      case 1: r1 = std::min(31, r1 + 3), b1 = b1 * 13 >> 4; break;                                   // atardecer
      case 2: b1 = std::min(31, b1 + 3), r1 = r1 * 13 >> 4; break;                                   // madrugada
      case 3: r1 = l >> 1, g1 = l, b1 = l >> 1; break;                                               // blanco y negro
      case 4: r1 = std::min(31, (l >> 1) + 4), g1 = std::min(63, l + 2), b1 = l * 6 >> 4; break;     // postal antigua
      default: { auto c = [](int v, int m) { const int x = v * 2 - m; return x < 0 ? v * v / (m ? m : 1) : v + (m - v) * x / (2 * m); }; r1 = c(r1, 31), g1 = c(g1, 63), b1 = c(b1, 31); }  // neon: mas contraste
    }
    p[i] = (uint16_t)(r1 << 11 | g1 << 5 | b1);
  }
}
void Game::scrPhoto() {
  filter(h_.px, h_.w * h_.h);
  if (wantShot_) {  // la imagen limpia, antes de dibujar nada encima
    wantShot_ = false;
    if (!shot_) shot_ = (uint16_t*)bigAlloc(kScreenW * kScreenH * 2);
    if (shot_) {
      memcpy(shot_, h_.px, (size_t)(h_.w * h_.h) * 2);
      shotW_ = h_.w, shotH_ = h_.h;
      static int nextId = 0;
      bool used[40] = {};
      for (int i = 0; i < photos_; ++i) used[photoId_[i]] = true;
      while (nextId < 39 && used[nextId]) ++nextId;
      shotN_ = nextId, nextId = (nextId + 1) % 40;
      if (queue->post(doPhoto, this)) photoState_ = 1, flashT_ = 1, audio.play(Sfx::Photo);
    }
  }
  if (cam_.ui) {
    static const char* const F[6] = {"Natural", "Atardecer", "Madrugada", "Blanco y negro", "Postal", "Neón"};
    char b[48];
    art.round(10, 214, 380, 18, Night, 22);
    snprintf(b, sizeof b, "Filtro: %s", F[cam_.filter]), art.text(18, 217, b, Sand);
    snprintf(b, sizeof b, "%d mm", (int)(18 / tanf(cam_.fov * PI / 360))), art.text(140, 217, b, Dim);
    const int st = photoState_.load(std::memory_order_acquire);
    art.textR(382, 217, st == 1 ? "Guardando..." : st == 2 ? "Guardada en la Galería" : st == 3 ? shotFull_ ? "No caben más fotos" : "No se pudo guardar" : "Intro disparar   Esc salir", st == 3 ? Coral : Dim);
    const float w = 400, h = 240;  // regla de los tercios
    for (int i = 1; i < 3; ++i) art.blend(w * (float)i / 3, 10, .8f, h - 40, White, 6), art.blend(10, h * (float)i / 3, w - 20, .8f, White, 6);
  }
  if (flashT_ > 0) art.blend(0, 0, 400, 240, White, (int)(flashT_ * 32));
  if (ui.back()) {
    s->cam.forced = false;
    if (photoState_ != 1) photoState_ = 0;
    close();
  }
}

// ---- Banco de pruebas -------------------------------------------------------------------------------------------------------------------
void Game::scrBench() {
  char b[96];
  if (pasada->on) {
    snprintf(b, sizeof b, "Midiendo %d de %d: %s", std::min(pasada->hechas + 1, (int)Escenario::kN), (int)Escenario::kN, Escenario::sitio(std::min(pasada->hechas, Escenario::kN - 1)).name);
    art.round(80, 4, 240, 14, Night, 24), art.textC(200, 6, b, Sand);
    if (in_.hit(A_CANCEL) || in_.hit(A_PAUSE)) benchBack();
    return;
  }
  ui.backdrop(14);
  art.round(14, 8, 372, 224, Night, 26);
  art.text(24, 12, "Banco de pruebas", Sand, F_HEAD);
  static const float X[8] = {24, 122, 158, 192, 226, 266, 312, 348};
  static const char* const H[8] = {"", "media", "p95", "peor", "coches", "choques", "suelo", "imagen"};
  float y = 36;
  for (int i = 1; i < 8; ++i) art.text(X[i], y, H[i], Dim);
  for (int k = 0; k < pasada->hechas; ++k) {
    const Sonda::Informe& q = pasada->r[k];
    y += 15, art.text(X[0], y, Escenario::sitio(k).name, White);
    const float v[7] = {q.media / 1000, q.p95 / 1000, q.peor / 1000, q.tramo[(int)Tr::Coches] / 1000, q.tramo[(int)Tr::Contactos] / 1000, (q.tramo[(int)Tr::Suelo] + q.tramo[(int)Tr::Paredes]) / 1000, (q.fase[(int)Phase::Geometry] + q.fase[(int)Phase::Raster]) / 1000};
    for (int i = 0; i < 7; ++i) snprintf(b, sizeof b, i < 3 ? "%.1f" : "%.2f", (double)v[i]), art.text(X[i + 1], y, b, i < 3 && v[i] > 33.3f ? Coral : Green);
  }
  if (pasada->hechas) {
    const Sonda::Informe& q = pasada->r[pasada->hechas - 1];
    snprintf(b, sizeof b, "PSRAM: usa %u KB, pico %u, libre %u. Interna: pico %u, libre %u", (unsigned)(q.psramUsada >> 10), (unsigned)(q.psramPico >> 10), (unsigned)(q.psramLibre >> 10), (unsigned)(q.internaPico >> 10), (unsigned)(q.internaLibre >> 10));
    art.text(24, y + 20, b, Dim);
  }
  const int st = benchState_.load(std::memory_order_acquire);
  art.text(24, 214, st == 1 ? "Guardando banco.txt..." : st == 2 ? "Milisegundos. Guardado en banco.txt, con las partidas" : "Milisegundos. No se pudo guardar banco.txt", st == 3 ? Coral : Dim);
  if (st != 1 && (ui.back() || in_.hit(A_OK) || in_.click)) benchBack();
}
// ---- Creditos, fallos -------------------------------------------------------------------------------------------------------------------
void Game::scrCredits() {
  static const char* const T[] = {
      "*Lima City", "", "El precio de crecer", "SunPlay Games", "", "#Historia, mundo, motor, arte y música", "Hechos para esta edición", "", "#Con", "Mateo Salazar", "Carmen, Julio y Lucero", "Chato", "Doña Julia", "Don Hilario Quispe", "Valeria", "Nico y el profesor Ramírez", "Doctora Paredes", "Suboficial Rojas", "Capitana Medina", "Tío Beto", "Kike", "y los vecinos de Lima Este", "",
      "#La ciudad", "Calles, edificios y lugares: Overture Maps,", "con datos de colaboradores de", "OpenStreetMap (ODbL), Google Open Buildings", "y Microsoft (ODbL)", "Relieve: Copernicus GLO-30, © DLR e.V.", "y © Airbus Defence and Space GmbH,", "facilitado por la UE y la ESA", "Pisos, colores y lo que no estaba en", "los datos son aproximaciones", "",
      "#Voces", "Generadas por ordenador", "Supertonic 2, de Supertone (OpenRAIL-M),", "Kokoro, de hexgrad (Apache-2.0)", "y Piper «ald» (es_MX), rmcpantoja,", "dominio público", "Ninguna imita a una persona real", "", "#Letra", "Figtree, de Erik Kennedy, SIL OFL 1.1", "", "#Motor",
      "gp4, con ideas de a3d (Apache-2.0)", "Corre en ESP32-P4 sobre SunPlay OS", "", "#Aviso", "Proyecto personal de aficionado.", "Historia, personajes, comercios y diálogos", "son ficticios. Los distritos son reales;", "lo que aquí pasa, no.", "«Grand Theft Auto» y «GTA» son marcas de", "Take-Two Interactive. Este juego no está", "afiliado a Rockstar Games ni a Take-Two,", "ni cuenta con su respaldo, y no usa", "ningún material suyo.", "Tampoco tiene relación con la PNP, la", "Línea 1 ni la municipalidad.", "", "", "Gracias por jugar."};
  constexpr int N = (int)(sizeof T / sizeof *T);
  ui.backdrop(20);
  creditsY_ += (in_.on(A_DOWN) || in_.on(A_OK) ? 60.f : 20.f) / 30;
  float y = 240 - creditsY_;
  for (int i = 0; i < N; ++i) {
    const bool big = T[i][0] == '*', head = T[i][0] == '#';
    if (y > -26 && y < 240) art.textC(200, y, T[i] + (big || head), big ? Sand : head ? Coral : White, big ? F_BIG : F_TEXT);
    y += big ? 26 : 14;
  }
  if (y < 0 || ui.back()) close();
}
void Game::scrLost() {
  ui.backdrop(20);
  art.round(80, 70, 240, 100, Night, 28);
  art.icon(200, 92, I_USB, fmodf(time_, 1) < .5f ? Coral : Off);
  const bool here = plat->usb()->present();
  art.wrap(92, 108, 216, here ? "La unidad ha vuelto. Comprobando..." : "Se ha desconectado la unidad del juego. Vuelve a conectarla: la partida te espera.", White, F_TEXT, true);
  if (!here) lostStep_ = 0;
  else if (++lostStep_ > 20) {
    s->stream.clearError();
    ioOn_.store(true, std::memory_order_release);
    screen = lostBack_, t_ = 0;
  }
}
void Game::scrFatal() {
  if (!art.ready()) {  // ni siquiera hay letra: la de emergencia
    h_.textC(h_.w / 2, h_.h / 2 - 12, "No se puede iniciar el juego", 0xFFFF), h_.textC(h_.w / 2, h_.h / 2 + 4, error ? error : "", 0xFFFF);
  } else {
    art.round(70, 70, 260, 96, Night, 28), art.textC(200, 78, "No se puede iniciar el juego", Coral, F_HEAD);
    art.wrap(82, 100, 236, error ? error : "", White, F_TEXT, true), art.textC(200, 146, "Esc: volver a SunPlay OS", Dim);
  }
  if (t_ > .5f && (in_.hit(A_CANCEL) || in_.hit(A_PAUSE) || in_.hit(A_OK))) plat->leave();
}
}  // namespace gp4
