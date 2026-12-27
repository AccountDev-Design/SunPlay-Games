// Interfaz: menus, subtitulos, cuaderno y pantallas entre episodios. Todo a 320 x 180 y sin tapar la accion.
#include <cstdio>
#include "game.h"
namespace lb {
namespace {
constexpr uint16_t INK = rgb(226, 220, 204), DIM = rgb(140, 136, 128), FAINT = rgb(84, 82, 80), AMBER = rgb(255, 190, 92), PAPER = rgb(212, 198, 164), RED = rgb(214, 84, 66), COLD = rgb(140, 170, 214);
enum Id { I_CONTINUE = 1, I_NEW, I_EPISODES, I_OPTIONS, I_CREDITS, I_QUIT, I_EASY, I_NORMAL, I_HARD, I_BACK, I_SUBS, I_SKIP, I_DETAIL, I_CRISP, I_BRIGHT, I_LEVEL, I_METER, I_CONTROLS, I_SOUND, I_TEST, I_MUSIC, I_SFX, I_VOICE, I_SPEAKER, I_SENS, I_SENS2, I_INVX, I_INVY, I_TOG1, I_TOG2, I_TOG3, I_RESET, I_JOURNAL, I_RETRY, I_TITLE, I_SHAKE, I_EP0 = 60, I_BIND0 = 80 };
const char* const ONOFF[2] = {"No", "Sí"};
}  // namespace

// ---- Piezas -------------------------------------------------------------------------------------------------------------
void Game::label(int x, int y, const char* s, uint16_t c, bool center) {
  if (center) x -= textLen(s) * 3;
  h_.text(x + 1, y + 1, s, 0), h_.text(x, y, s, c);
}
static const char* nextLine(const char* s, int cols, const char*& end) {   // corta por palabras; devuelve donde sigue
  const char *p = s, *space = nullptr;
  int n = 0;
  while (*p && *p != '\n') { const char* q = p; utf8Next(q); if (++n > cols) { end = space ? space : p; return space ? space + 1 : p; } if (*p == ' ') space = p; p = q; }
  end = p;
  return *p ? p + 1 : p;
}
int Game::lines(const char* s, int w) const { int n = 0; const char* e; while (*s) s = nextLine(s, w / 6, e), ++n; return n; }
void Game::wrap(const char* s, int x, int y, int w, uint16_t c, int most, int from, bool center, bool shadow) {
  char b[80];
  for (int n = 0; *s && n < from + most; ++n) {
    const char *e, *q = nextLine(s, w / 6, e);
    if (n >= from) {
      const size_t k = (size_t)(e - s) < sizeof b - 1 ? (size_t)(e - s) : sizeof b - 1;
      memcpy(b, s, k), b[k] = 0;
      const int xx = center ? x + (w - textLen(b) * 6) / 2 : x;
      if (shadow) h_.text(xx + 1, y + 1, b, 0);
      h_.text(xx, y, b, c), y += 10;
    }
    s = q;
  }
  if (*s && !from && most < 11) ++h_.clipped;   // no ha cabido entero
}
void Game::fade(float k, bool white) {   // de 0 (nada) a 1 (todo). Dos pixeles por vuelta
  const int a = (int)(clampf(k, 0, 1) * 32);
  if (a <= 0) return;
  uint32_t* p = (uint32_t*)h_.px;
  const uint32_t n = kW * kH / 2;
  if (a >= 32) { for (uint32_t i = 0; i < n; ++i) p[i] = white ? 0xFFFFFFFF : 0; return; }
  const uint32_t m = (uint32_t)(32 - a);
  auto one = [&](uint32_t c) { c = (c | c << 16) & 0x07E0F81Fu; c = (uint32_t)(((uint64_t)c * m + (white ? (uint64_t)0x07E0F81Fu * (uint32_t)a : 0)) >> 5) & 0x07E0F81Fu; return (c | c >> 16) & 0xFFFF; };
  uint32_t last = ~p[0], out = 0;
  for (uint32_t i = 0; i < n; ++i) { const uint32_t c = p[i]; if (c != last) last = c, out = one(c & 0xFFFF) | one(c >> 16) << 16; p[i] = out; }
}
void Game::add(int id, const char* l, const char* v, bool on) { if (nrow_ < 24) { Row& r = rows_[nrow_++]; r.label = l, r.id = id, r.on = on; snprintf(r.value, sizeof r.value, "%s", v); } }
bool Game::list(const Menu& m, int x, int y, int w, int vis) {
  if (focus_ >= nrow_) focus_ = nrow_ ? nrow_ - 1 : 0;
  int go = m.down - m.up;
  if (go) { int k = focus_; for (int i = 0; i < nrow_; ++i) { k = (k + go + nrow_) % nrow_; if (rows_[k].on) break; } if (k != focus_) focus_ = k, audio.ui(SFX_UI_MOVE, .5f); }
  if (m.wheel) top_ = (int)clampf((float)(top_ - m.wheel), 0, maxF2(0, (float)(nrow_ - vis)));
  bool over = false;
  for (int i = 0; i < vis && top_ + i < nrow_; ++i) if (m.x >= x - 4 && m.x < x + w && m.y >= y + i * 12 - 2 && m.y < y + i * 12 + 10) { over = rows_[top_ + i].on; if (m.moved && over && focus_ != top_ + i) focus_ = top_ + i, audio.ui(SFX_UI_MOVE, .4f); }
  if (go) { if (focus_ < top_) top_ = focus_; if (focus_ >= top_ + vis) top_ = focus_ - vis + 1; }
  if (nrow_ && !rows_[focus_].on) for (int i = 0; i < nrow_; ++i) if (rows_[i].on) { focus_ = i; break; }
  return nrow_ && rows_[focus_].on && (m.ok || (m.click && over));
}
static const char* detailName(int d) { static const char* const N[4] = {"Automático", "Bajo", "Medio", "Alto"}; return N[d & 3]; }
static const char* levelName(int l) { static const char* const N[3] = {"Historia", "Normal", "Pesadilla"}; return N[l % 3]; }

// ---- Logica de los menus ------------------------------------------------------------------------------------------------------
void Game::menus(float dt) {
  const Menu m = input.menu();
  if (screen == Screen::Controls && bind_ >= 0) {   // esperando una tecla nueva
    if (m.raw == K_ESC) bind_ = -1;
    else if (m.raw) {
      for (auto& k : settings.binds.key) for (uint8_t& b : k) if (b == m.raw) b = 0;
      settings.binds.key[bind_][0] = m.raw, bind_ = -1, audio.ui(SFX_UI_OK, .7f);
      static const uint8_t DEF[3][2] = {{(uint8_t)Action::Use, 0x08}, {(uint8_t)Action::Pause, K_ESC}, {(uint8_t)Action::Forward, 0x1A}};   // lo imprescindible nunca queda sin tecla
      for (auto& d : DEF) if (!settings.binds.key[d[0]][0] && !settings.binds.key[d[0]][1]) settings.binds.key[d[0]][0] = d[1];
    }
    return;
  }
  nrow_ = 0;
  char v[20];
  auto num = [&](int n) { snprintf(v, sizeof v, "%d", n); return v; };
  int x = 28, y = 84, w = 150, vis = 8;
  switch (screen) {
    case Screen::Title: x = 24, y = 92, vis = 6; if (hasSave) add(I_CONTINUE, "Continuar"); add(I_NEW, "Nueva partida"), add(I_EPISODES, "Episodios", "", hasSave), add(I_OPTIONS, "Opciones"), add(I_CREDITS, "Créditos"), add(I_QUIT, "Salir"); break;
    case Screen::NewGame: y = 70, w = 260; add(I_EASY, "Historia"), add(I_NORMAL, "Normal"), add(I_HARD, "Pesadilla"), add(I_BACK, "Volver"); break;
    case Screen::Episodes: { y = 56, w = 270; Progress p = prog; if (!loadProgress(p)) p = Progress{}; for (int i = 0; i < kEpisodes; ++i) add(I_EP0 + i, script.epTitle(i), "", i < p.unlocked); add(I_BACK, "Volver"); break; }
    case Screen::Options:
      y = 40, w = 264, vis = 11;
      add(I_CONTROLS, "Controles..."), add(I_SOUND, "Sonido..."), add(I_SUBS, "Subtítulos", ONOFF[settings.subtitles]), add(I_SKIP, "Saltar escenas con Espacio", ONOFF[settings.cineSkip]), add(I_LEVEL, "Dificultad", levelName(prog.level)), add(I_DETAIL, "Detalle", detailName(settings.detail)), add(I_CRISP, "Imagen", settings.crisp ? "640x360 nítida" : "800x450"), add(I_BRIGHT, "Brillo de la noche", settings.bright == 0 ? "Oscuro" : settings.bright == 1 ? "Normal" : "Claro"), add(I_SHAKE, "Temblor de cámara", ONOFF[settings.shake]), add(I_METER, "Medidor de rendimiento", ONOFF[settings.meter]), add(I_TEST, "Prueba de los tres USB..."), add(I_BACK, "Volver");
      break;
    case Screen::Sound: y = 56, w = 250; add(I_MUSIC, "Música", num(settings.music)), add(I_SFX, "Efectos", num(settings.sfx)), add(I_VOICE, "Voces", num(settings.voice)), add(I_SPEAKER, "Altavoz de la consola", ONOFF[settings.speaker]), add(I_BACK, "Volver"); break;
    case Screen::Controls: {
      y = 40, w = 270, vis = 11;
      const Binds& b = settings.binds;
      add(I_SENS, "Sensibilidad del ratón", num(b.sensitivity)), add(I_SENS2, "Sensibilidad al concentrar", num(b.aimSensitivity)), add(I_INVX, "Invertir eje X", ONOFF[b.invertX]), add(I_INVY, "Invertir eje Y", ONOFF[b.invertY]), add(I_TOG1, "Concentrar: alternar", ONOFF[b.toggleAim]), add(I_TOG2, "Sigilo: alternar", ONOFF[b.toggleCrouch]), add(I_TOG3, "Correr: alternar", ONOFF[b.toggleSprint]);
      for (int i = 0; i < kActions; ++i) if (nrow_ < 23) { char q[20]; snprintf(q, sizeof q, "%s", keyName(b.key[i][0])); if (b.key[i][1]) { const size_t n = strlen(q); snprintf(q + n, sizeof q - n, " / %s", keyName(b.key[i][1])); } add(I_BIND0 + i, kActionName[i], q); }
      add(I_BACK, "Volver");
      break;
    }
    case Screen::Pause: y = 62, w = 200; add(I_CONTINUE, "Continuar"), add(I_JOURNAL, "Cuaderno"), add(I_RETRY, "Volver al punto de control", "", hasSave), add(I_OPTIONS, "Opciones"), add(I_TITLE, "Salir al menú principal"); break;
    case Screen::Dead: x = 92, y = 108, w = 160; if (t_ > 1.2f) add(I_RETRY, "Volver a intentarlo"), add(I_TITLE, "Menú principal"); break;
    case Screen::Closing:
      if (t_ > 1 && (m.ok || m.click || t_ > 30)) {
        if (endTo_ < kEpisodes) loadPoint(endTo_, 0, true); else open(Screen::Credits), creditsY_ = 0;
      }
      return;
    case Screen::Credits: creditsY_ += dt * (input.down(K_SPACE) || input.down(K_DOWN) ? 60.f : 13.f); if (m.back || creditsY_ > 760) audio.music(MUS_TITLE), startWorld(), sc.mood(Mood::Dusk, 0), open(Screen::Title); return;
    case Screen::Test: if (m.back) open(Screen::Options); return;
    case Screen::Read:
      if (m.down) ++readFrom_;
      if (m.up && readFrom_ > 0) --readFrom_;
      { const int most = lines(script.docText(readId_), 214) - 11; if (readFrom_ > most) readFrom_ = most < 0 ? 0 : most; }
      if ((m.ok || m.back || m.click) && t_ > .25f) { audio.ui(SFX_PAGE, .6f); if (back_ == Screen::Play) screen = Screen::Play, input.releaseAll(); else open(Screen::Journal), tab_ = 1; }
      return;
    case Screen::Journal: {
      if (m.back || input.down(K_ESC) || m.tab) { screen = Screen::Play, input.releaseAll(); return; }
      if (m.left || m.right) tab_ = (tab_ + (m.right ? 1 : 3)) % 4, sel_ = 0, audio.ui(SFX_PAGE, .5f);
      if (m.click && m.y < 34 && m.y > 16) tab_ = (int)clampf((float)(m.x - 22) / 70, 0, 3), sel_ = 0;
      if (tab_ == 1) {
        int n = 0, ids[kDocs];
        for (int i = 0; i < script.docs; ++i) if (prog.docs >> i & 1) ids[n++] = i;
        if (n) { sel_ = (sel_ + m.down - m.up + n) % n; if (m.ok || (m.click && m.y > 44)) { if (m.click) { const int k = (m.y - 44) / 11; if (k < n) sel_ = k; } readId_ = ids[sel_], readFrom_ = 0, open(Screen::Read), back_ = Screen::Journal, audio.ui(SFX_PAGE, .7f); } }
      }
      return;
    }
    default: return;
  }
  const bool go = list(m, x, y, w, vis);
  if (m.back) {
    if (screen == Screen::Pause) { screen = Screen::Play, input.releaseAll(); return; }
    if (screen == Screen::Controls || screen == Screen::Sound) { settings.save(); const Screen b = back_; open(Screen::Options), back_ = b, audio.ui(SFX_UI_BACK, .6f); return; }
    if (screen == Screen::Options) { settings.save(); const Screen b = back_; open(b), audio.ui(SFX_UI_BACK, .6f); return; }
    if (screen == Screen::NewGame || screen == Screen::Episodes) { open(Screen::Title), audio.ui(SFX_UI_BACK, .6f); return; }
  }
  if (!nrow_) return;
  const int id = rows_[focus_].id, dir = m.right - m.left;
  if (go || (dir && id >= I_SUBS && id <= I_TOG3) || (dir && id == I_SHAKE)) choose(id, go ? 0 : dir);
}
void Game::choose(int id, int dir) {
  audio.ui(dir ? SFX_UI_MOVE : SFX_UI_OK, .7f);
  Binds& b = settings.binds;
  auto bump = [&](uint8_t& v, int lo, int hi) { int n = v + (dir ? dir : 1); if (n > hi) n = dir ? hi : lo; if (n < lo) n = lo; v = (uint8_t)n; };
  const Screen back = back_;
  auto sub = [&](Screen s) { open(s), back_ = back; };
  switch (id) {
    case I_CONTINUE: if (screen == Screen::Pause) screen = Screen::Play, input.releaseAll(); else if (!resume()) open(Screen::Title); break;
    case I_NEW: sub(Screen::NewGame), focus_ = 1; break;
    case I_EASY: case I_NORMAL: case I_HARD: settings.level = (uint8_t)(id - I_EASY), settings.save(), newGame(id - I_EASY); break;
    case I_EPISODES: sub(Screen::Episodes); break;
    case I_OPTIONS: sub(Screen::Options); break;
    case I_CREDITS: open(Screen::Credits), creditsY_ = 0, audio.music(MUS_DAWN); break;
    case I_QUIT: quit = true; break;
    case I_BACK: { if (screen == Screen::Controls || screen == Screen::Sound) settings.save(), sub(Screen::Options); else if (screen == Screen::Options) settings.save(), open(back); else open(Screen::Title); break; }
    case I_JOURNAL: open(Screen::Journal); break;
    case I_RETRY: if (!resume()) loadPoint(prog.episode, 0, true); break;
    case I_TITLE: startWorld(), sc.mood(Mood::Dusk, 0), hasSave = loadProgress(prog), open(Screen::Title); break;
    case I_CONTROLS: sub(Screen::Controls); break;
    case I_SOUND: sub(Screen::Sound); break;
    case I_TEST: sub(Screen::Test); break;
    case I_SUBS: settings.subtitles ^= 1; break;
    case I_SKIP: settings.cineSkip ^= 1; break;
    case I_METER: settings.meter ^= 1; break;
    case I_SHAKE: settings.shake ^= 1; break;
    case I_CRISP: settings.crisp ^= 1; break;
    case I_BRIGHT: settings.bright = (uint8_t)((settings.bright + (dir < 0 ? 2 : 1)) % 3); break;
    case I_DETAIL: settings.detail = (uint8_t)((settings.detail + (dir < 0 ? 3 : 1)) & 3); break;
    case I_LEVEL: prog.level = (uint8_t)((prog.level + (dir < 0 ? 2 : 1)) % 3), settings.level = prog.level; { static const float L[3] = {.65f, 1, 1.35f}; cast.level = L[prog.level]; } break;
    case I_MUSIC: bump(settings.music, 0, 10); break;
    case I_SFX: bump(settings.sfx, 0, 10); break;
    case I_VOICE: bump(settings.voice, 0, 10); break;
    case I_SPEAKER: settings.speaker ^= 1; break;
    case I_SENS: bump(b.sensitivity, 1, 40); break;
    case I_SENS2: bump(b.aimSensitivity, 1, 40); break;
    case I_INVX: b.invertX ^= 1; break;
    case I_INVY: b.invertY ^= 1; break;
    case I_TOG1: b.toggleAim ^= 1; break;
    case I_TOG2: b.toggleCrouch ^= 1; break;
    case I_TOG3: b.toggleSprint ^= 1; break;
    default:
      if (id >= I_EP0 && id < I_EP0 + kEpisodes) { Progress p; if (loadProgress(p)) prog = p; loadPoint(id - I_EP0, 0, true); }
      if (id >= I_BIND0 && !dir) bind_ = id - I_BIND0;
      break;
  }
  audio.volumes(settings.music, settings.sfx, settings.voice, settings.speaker);
}

// ---- Dibujo ------------------------------------------------------------------------------------------------------------------------
void Game::drawMenu(const char* title) {
  int x = 28, y = 84, w = 150, vis = 8;
  if (screen == Screen::Title) x = 24, y = 92, vis = 6; else if (screen == Screen::NewGame) y = 70, w = 260; else if (screen == Screen::Episodes) y = 56, w = 270; else if (screen == Screen::Options) y = 40, w = 264, vis = 11; else if (screen == Screen::Sound) y = 56, w = 250; else if (screen == Screen::Controls) y = 40, w = 270, vis = 11; else if (screen == Screen::Pause) y = 62, w = 200; else if (screen == Screen::Dead) x = 92, y = 108, w = 160;
  if (title) { h_.text(x + 1, 19, title, 0, 2), h_.text(x, 18, title, INK, 2); h_.fill(x, 35, 34, 1, AMBER); }
  for (int i = 0; i < vis && top_ + i < nrow_; ++i) {
    const Row& r = rows_[top_ + i];
    const bool f = top_ + i == focus_;
    const int yy = y + i * 12;
    if (f) h_.blend(x - 6, yy - 2, w + 8, 11, rgb(90, 60, 26), 14), h_.fill(x - 6, yy - 2, 2, 11, AMBER);
    label(x, yy, r.label, !r.on ? FAINT : f ? rgb(255, 236, 200) : INK);
    if (r.value[0]) { const char* v = bind_ >= 0 && r.id == I_BIND0 + bind_ ? "pulsa..." : r.value; label(x + w - textLen(v) * 6, yy, v, f ? AMBER : DIM); }
  }
  if (nrow_ > vis) { const int H = vis * 12 - 2, k = H * vis / nrow_; h_.fill(x + w + 6, y + (H - k) * top_ / (nrow_ - vis), 2, k, FAINT); }
}
void Game::drawPlay() {
  Stage& s = script.stage;
  if (s.title) {   // rotulo de episodio
    const float k = clampf(s.titleT * .8f, 0, 1) * clampf(6.5f - s.titleT, 0, 1);
    if (k > .05f) { const int g = (int)(k * 255); const uint16_t c = rgb(g * 235 / 255, g * 226 / 255, g * 208 / 255); h_.textC(161, 73, s.title, 0, 2), h_.textC(160, 72, s.title, c, 2); if (s.sub) h_.textC(160, 94, s.sub, rgb(g * 220 / 255, g * 160 / 255, g * 80 / 255)); h_.fill(160 - (int)(60 * k), 90, (int)(120 * k), 1, rgb(g * 150 / 255, g * 110 / 255, g * 60 / 255)); }
  }
  if (s.sign) { const float k = minF2(clampf(s.signT * 2, 0, 1), clampf(s.signMax - s.signT, 0, 1)); if (k > .3f) label(16, s.cine ? 146 : 158, s.sign, k > .7f ? INK : DIM); }
  // Subtitulos
  if (s.line && settings.subtitles) {
    const int n = lines(s.line, 288), y = (s.cine ? 176 : 160) - n * 10;
    if (!s.cine) h_.blend(10, y - 3, 300, n * 10 + 4, 0, 13);
    wrap(s.line, 16, y, 288, s.speaker < 0 ? rgb(196, 206, 226) : kCast[s.speaker].color, 4, 0, true);
  }
  if (s.cine) {
    if (script.canSkip() && settings.cineSkip && s.skipHint > 0) label(318 - 6 * 28, 6, "PRESIONA SPACE PARA SALTAR", s.skipHint > .5f ? INK : DIM);
    return;
  }
  const Pack& p = cast.pack;
  const bool threat = cast.danger > .1f || cast.calm < 99 || cast.hitT < 6;
  // Temple: una linea fina abajo a la izquierda, solo cuando importa
  if (threat) { const int w = (int)(64 * cast.calm / 100); h_.blend(14, 168, 66, 4, 0, 18), h_.fill(15, 169, w, 2, cast.calm < 35 ? RED : cast.safe > .3f ? AMBER : INK); }
  if (p.torch) {
    const int k = (int)(p.battery / 100 * 18 + .5f);
    h_.blend(284, 165, 22, 8, 0, 18), h_.frame(284, 165, 21, 8, cast.lit ? INK : FAINT), h_.fill(305, 167, 1, 4, cast.lit ? INK : FAINT), h_.fill(286, 167, k > 17 ? 17 : k, 4, p.battery < 15 ? RED : cast.focus > .5f ? rgb(255, 250, 230) : AMBER);
    if (p.spares) { char t[8]; snprintf(t, sizeof t, "+%d", p.spares); label(270 - (p.spares > 9 ? 6 : 0), 165, t, DIM); }
    for (int i = 0; i < p.flares; ++i) h_.fill(300 - i * 5, 156, 2, 7, RED);
  }
  if (cast.quiet) label(14, 156, "sigilo", COLD);
  // Que se puede hacer aqui
  const char* act = cast.nameable ? "Decir su nombre" : near_ ? near_->prompt : nullptr;
  if (act) { char t[56]; snprintf(t, sizeof t, "%s  %s", keyName(settings.binds.key[(int)Action::Use][0]), act); const int w = textLen(t) * 6; h_.blend(160 - w / 2 - 5, 118, w + 10, 12, 0, 16), h_.text(160 - w / 2, 120, t, cast.nameable ? AMBER : INK); }
  // Objetivo: aparece al cambiar o con TAB, con una marca que indica donde queda
  const bool show = s.goal && (s.goalT < 7 || goalShow_ > 0);
  if (show) { const int n = lines(s.goal, 210); h_.blend(10, 9, 226, n * 10 + 5, 0, 15), h_.fill(10, 9, 2, n * 10 + 5, s.goalDone ? rgb(120, 200, 120) : AMBER), wrap(s.goal, 17, 12, 210, s.goalDone ? rgb(150, 210, 150) : INK, 3); }
  if (s.goal && s.hasGoalAt && (goalShow_ > 0 || s.goalT < 7)) {
    const V3 d = s.goalAt - cast.me().p;
    const float far = sqrtf(d.x * d.x + d.z * d.z), a = lb::wrap(atan2f(d.x, d.z) - cast.camYaw);
    const int x = (int)(160 - clampf(a / .62f, -1, 1) * 140);
    char t[12]; snprintf(t, sizeof t, "%d m", (int)far);
    h_.fill(x - 1, 34, 3, 3, AMBER), h_.fill(x, 38, 1, 3, AMBER), label(x, 43, t, DIM, true);
  }
  if (s.hint) { const int n = lines(s.hint, 250); h_.blend(30, 138 - n * 10, 260, n * 10 + 4, 0, 15), wrap(s.hint, 35, 140 - n * 10, 250, rgb(214, 226, 240), 3, 0, true); }
  if (saveT_ < 1.8f && !pendingSave_ && prog.saves) label(306 - 6 * 9, 6, "Guardado", DIM);
  if (pendingSave_ && saveFailed) h_.fill(0, 0, 320, 9, 0), label(160, 1, "No se puede guardar: conecta la memoria USB", RED, true);
  if (s.gotName >= 0 && s.gotNameT < 5) { h_.blend(60, 56, 200, 26, 0, 20), h_.textC(160, 60, script.nameText(s.gotName), AMBER); char t[40]; snprintf(t, sizeof t, "Nombre %d de %d", __builtin_popcount(prog.names), script.names); h_.textC(160, 71, t, DIM); } else if (s.gotName >= 0) s.gotName = -1;
  // Golpe: los bordes se oscurecen en rojo, solo el marco
  const float r = maxF2(1 - cast.hitT * 1.6f, cast.calm < 35 ? .35f + .15f * sinF(ran * 5) : 0);
  if (r > .05f) { const int a = (int)(r * 22); for (int i = 0; i < 3; ++i) { const int k = a * (3 - i) / 3, e = 6; h_.blend(i * e, i * e, 320 - 2 * i * e, e, rgb(120, 10, 14), k), h_.blend(i * e, 180 - (i + 1) * e, 320 - 2 * i * e, e, rgb(120, 10, 14), k), h_.blend(i * e, (i + 1) * e, e, 180 - 2 * (i + 1) * e, rgb(120, 10, 14), k), h_.blend(320 - (i + 1) * e, (i + 1) * e, e, 180 - 2 * (i + 1) * e, rgb(120, 10, 14), k); } }
}
void Game::drawBoard() {
  const Board& b = script.stage.board;
  h_.blend(0, 0, 320, 180, 0, 20);
  h_.fill(40, 34, 240, 118, rgb(58, 70, 66)), h_.frame(40, 34, 240, 118, rgb(104, 120, 112)), h_.fill(40, 34, 240, 13, rgb(196, 164, 52)), h_.textC(160, 37, "CUADRO ELÉCTRICO", rgb(30, 28, 24));
  float sum = 0;
  for (int i = 0; i < 6; ++i) {
    const int x = 52 + i * 36, on = b.sw[i];
    sum += on ? b.load[i] : 0;
    if (i == b.pick) h_.frame(x - 2, 62, 34, 64, AMBER);
    h_.fill(x + 6, 68, 18, 38, rgb(24, 26, 28)), h_.fill(x + 8, on ? 70 : 88, 14, 16, on ? rgb(220, 90, 52) : rgb(130, 130, 126)), h_.fill(x + 12, 56, 6, 4, on ? rgb(255, 210, 90) : rgb(70, 40, 30));
    char t[8]; snprintf(t, sizeof t, "%dA", (int)b.load[i]); h_.textC(x + 15, 112, t, INK);
  }
  char t[48]; snprintf(t, sizeof t, "Carga: %d A de %d A", (int)sum, (int)b.want);
  h_.textC(160, 131, t, sum > 0 ? AMBER : INK), h_.fill(70, 142, 180, 4, rgb(24, 26, 28)), h_.fill(70, 142, (int)(180 * minF2(1, sum / b.want)), 4, AMBER);
  label(160, 154, "Suma la carga exacta. Si te pasas, salta.", DIM, true), label(160, 166, "Flechas y Espacio. Esc: dejarlo", FAINT, true);
  if (b.shake > 0) script.stage.board.shake -= .08f, h_.blend(0, 0, 320, 180, 0xFFFF, (int)(b.shake * 16));
}
void Game::drawRead() {
  h_.blend(0, 0, 320, 180, 0, 22);
  h_.fill(44, 8, 232, 164, PAPER), h_.fill(44, 8, 232, 2, rgb(170, 152, 116)), h_.fill(274, 8, 2, 164, rgb(170, 152, 116));
  h_.text(54, 16, script.docTitle(readId_), rgb(110, 44, 30)), h_.fill(54, 27, 120, 1, rgb(150, 130, 96));
  const char* t = script.docText(readId_);
  wrap(t, 54, 34, 214, rgb(52, 44, 40), 11, readFrom_, false, false);
  const int n = lines(t, 214);
  if (n > 11) { h_.fill(270, 34 + 100 * readFrom_ / n, 2, 100 * 11 / n, rgb(140, 110, 70)); h_.text(54, 160, readFrom_ + 11 < n ? "Flecha abajo: seguir" : "Espacio: cerrar", rgb(140, 116, 84)); } else h_.text(54, 160, "Espacio: cerrar", rgb(140, 116, 84));
}
void Game::drawJournal() {
  h_.blend(0, 0, 320, 180, rgb(14, 12, 14), 26);
  static const char* const T[4] = {"OBJETIVO", "PAPELES", "NOMBRES", "EQUIPO"};
  for (int i = 0; i < 4; ++i) { label(22 + i * 70, 20, T[i], i == tab_ ? AMBER : DIM); if (i == tab_) h_.fill(22 + i * 70, 31, textLen(T[i]) * 6 - 1, 1, AMBER); }
  label(22, 166, "Izquierda / derecha: página   Esc: cerrar", FAINT);
  char t[64];
  if (tab_ == 0) {
    label(22, 44, script.epTitle(script.episode < 0 ? 0 : script.episode), INK);
    wrap(script.stage.goal ? script.stage.goal : "Sigue adelante.", 22, 60, 276, AMBER, 4);
    snprintf(t, sizeof t, "Tiempo de juego: %u h %02u min", (unsigned)(prog.seconds / 3600), (unsigned)(prog.seconds / 60 % 60)), label(22, 120, t, DIM);
    snprintf(t, sizeof t, "Llamados por su nombre: %d", prog.called), label(22, 132, t, DIM);
  } else if (tab_ == 1) {
    int n = 0;
    for (int i = 0; i < script.docs; ++i) if (prog.docs >> i & 1) { if (n < 11) label(26, 44 + n * 11, script.docTitle(i), n == sel_ ? rgb(255, 236, 200) : INK), n == sel_ ? h_.fill(20, 43 + n * 11, 2, 9, AMBER) : void(); ++n; }
    snprintf(t, sizeof t, "%d de %d", n, script.docs), label(262, 44, t, DIM);
    if (!n) label(22, 44, "Todavía no has encontrado nada.", DIM);
  } else if (tab_ == 2) {
    for (int i = 0; i < script.names; ++i) { const bool on = prog.names >> i & 1; label(22 + (i / 12) * 146, 42 + (i % 12) * 9, on ? script.nameText(i) : "· · · · · ·", on ? INK : FAINT); }
  } else {
    snprintf(t, sizeof t, "Linterna: %s", cast.pack.torch ? "sí" : "no"), label(22, 44, t, INK);
    snprintf(t, sizeof t, "Pila puesta: %d %%", (int)cast.pack.battery), label(22, 58, t, INK);
    snprintf(t, sizeof t, "Pilas de repuesto: %d", cast.pack.spares), label(22, 72, t, INK);
    snprintf(t, sizeof t, "Bengalas: %d", cast.pack.flares), label(22, 86, t, INK);
    snprintf(t, sizeof t, "Cuaderno de nombres: %s", cast.canName ? "sí" : "no"), label(22, 100, t, INK);
    wrap("F enciende la linterna. El botón derecho concentra el haz: quema más y gasta más. Las farolas y los candiles te protegen.", 22, 120, 276, DIM, 3);
  }
}
static const char* const kCredits[] = {"LUMBRE", "", "Una historia original para SunPlay OS", "", "", "REPARTO", "", "Inés Vidal", "Amparo", "Eladio, el velador", "Tasio", "Bruno", "Marisa", "Mateo Vidal", "Casilda, la abuela", "", "", "GUION, MOTOR, MODELOS,", "ANIMACIÓN, MÚSICA Y SONIDO", "", "SunPlay Games", "", "", "VOCES", "", "Sintetizadas con SVOX Pico", "y tratadas para cada personaje", "", "", "Valdehondo no existe.", "Los pueblos bajo el agua, sí.", "", "", "Gracias por dejar una luz encendida."};
void Game::drawCredits() {
  h_.fill(0, 0, 320, 180, 0);
  int y = 190 - (int)creditsY_;
  for (const char* s : kCredits) { const bool head = s == kCredits[0]; if (y > -20 && y < 184 && *s) h_.textC(160, y, s, head ? AMBER : INK, head ? 3 : 1); y += head ? 30 : 16; }
}
void Game::drawMeter() {
  char t[72];
  const MemoryInfo m = host->memory();
  h_.blend(196, 0, 124, 72, 0, 20);
  snprintf(t, sizeof t, "%.1f FPS  %.1f ms", (double)perf.fps, (double)perf.frame), h_.text(200, 3, t, perf.frame < 36 ? rgb(140, 230, 140) : perf.frame < 51 ? AMBER : RED);
  snprintf(t, sizeof t, "log %.1f geo %.1f", (double)perf.ms[0], (double)perf.ms[1]), h_.text(200, 13, t, INK);
  snprintf(t, sizeof t, "rel %.1f 2D %.1f", (double)perf.ms[2], (double)perf.ms[3]), h_.text(200, 23, t, INK);
  snprintf(t, sizeof t, "tri %d det %.2f", sc.gfx().stats().trisOut, (double)sc.detail), h_.text(200, 33, t, INK);
  snprintf(t, sizeof t, "sec %d/%d %.0fms", (int)world_.stats.loaded, (int)world_.stats.wanted, (double)world_.stats.worstMs), h_.text(200, 43, t, INK);
  snprintf(t, sizeof t, "RAM %uK min %uK", (unsigned)(m.fastFree >> 10), (unsigned)(m.fastMin >> 10)), h_.text(200, 53, t, INK);
  snprintf(t, sizeof t, "PSRAM %uK voz%u", (unsigned)(m.bigFree >> 10), (unsigned)audio.starved), h_.text(200, 63, t, INK);
}
// Prueba de los tres aparatos a la vez: teclado y raton en vivo mientras se lee la memoria sin parar
struct UsbTest { Shared<uint32_t> kb, errors; uint32_t ofs = 0; Shared<float> ms, worst, rate; bool on = false; uint8_t* buf = nullptr; } g_usb;
bool usbTestRead() {
  UsbTest& u = g_usb;
  if (!u.buf && !(u.buf = (uint8_t*)host->big(32768))) return false;
  const int64_t size = host->size(false, "voces.bin");
  if (size < 65536) { ++u.errors; return false; }
  if ((int64_t)u.ofs + 32768 > size) u.ofs = 0;
  const uint64_t t = host->micros();
  if (!host->read(false, "voces.bin", u.ofs, u.buf, 32768)) { ++u.errors; return false; }
  const float ms = (float)(host->micros() - t) * 1e-3f;
  u.ofs += 32768, u.kb += 32, u.ms += (ms - u.ms) * .1f, u.worst = maxF2(u.worst, ms), u.rate = 32000 / maxF2(u.ms, .01f);
  return true;
}
void Game::overlay() {
  switch (screen) {
    case Screen::Load: h_.fill(0, 0, 320, 180, 0), h_.textC(160, 78, "LUMBRE", AMBER, 2), h_.fill(110, 104, 100, 1, FAINT), h_.fill(110, 104, 100 * loadStep_ / 7, 1, AMBER); return;
    case Screen::Error: h_.fill(0, 0, 320, 180, 0), h_.textC(160, 60, "No se puede abrir LUMBRE", RED), wrap(error ? error : "", 40, 80, 240, INK, 4, 0, true), h_.textC(160, 140, "Ctrl + Mayús + Esc: menú de SunPlay", DIM); return;
    case Screen::Credits: drawCredits(); return;
    case Screen::Closing: {
      h_.fill(0, 0, 320, 180, 0);
      char t[64];
      snprintf(t, sizeof t, "FIN DEL EPISODIO %d", endTo_), h_.textC(160, 34, t, DIM), h_.textC(160, 50, script.epTitle(endTo_ - 1), AMBER, 2);
      snprintf(t, sizeof t, "Papeles %d de %d", __builtin_popcount(prog.docs), script.docs), h_.textC(160, 86, t, INK);
      snprintf(t, sizeof t, "Nombres %d de %d", __builtin_popcount(prog.names), script.names), h_.textC(160, 98, t, INK);
      snprintf(t, sizeof t, "Tiempo %u:%02u:%02u", (unsigned)(prog.seconds / 3600), (unsigned)(prog.seconds / 60 % 60), (unsigned)(prog.seconds % 60)), h_.textC(160, 110, t, INK);
      if (endTo_ < kEpisodes) h_.textC(160, 134, "En el próximo episodio", DIM), h_.textC(160, 146, script.epTitle(endTo_), INK);
      if (t_ > 1 && fmodf(t_, 1.2f) < .8f) h_.textC(160, 166, "Espacio: continuar", AMBER);
      return;
    }
    case Screen::Test: {
      h_.fill(0, 0, 320, 180, rgb(12, 14, 18)), h_.text(28, 14, "PRUEBA DE LOS TRES USB", AMBER, 1);
      wrap("Mantén una tecla, mueve el ratón y mira los tres contadores: avanzan a la vez.", 28, 28, 264, DIM, 2);
      char t[80];
      snprintf(t, sizeof t, "Teclado  %s   pulsaciones y sueltas: %u", input.hasKeyboard ? "conectado" : "NO", (unsigned)input.latency.events), h_.text(28, 58, t, input.hasKeyboard ? INK : RED);
      int x = 28; for (int k = 1; k < 256 && x < 270; ++k) if (input.down((uint8_t)k)) { const char* n = keyName((uint8_t)k); h_.fill(x - 2, 69, textLen(n) * 6 + 3, 11, rgb(90, 66, 30)), h_.text(x, 71, n, INK), x += textLen(n) * 6 + 8; }
      snprintf(t, sizeof t, "Ratón    %s   movimientos: %u", input.hasMouse ? "conectado" : "NO", (unsigned)input.latency.moves), h_.text(28, 88, t, input.hasMouse ? INK : RED);
      snprintf(t, sizeof t, "Memoria  %u KB leídos   errores: %u", (unsigned)g_usb.kb, (unsigned)g_usb.errors), h_.text(28, 106, t, g_usb.errors ? RED : INK);
      snprintf(t, sizeof t, "         %.0f KB/s; 32 KB: %.0f ms (peor %.0f)", (double)g_usb.rate, (double)g_usb.ms, (double)g_usb.worst), h_.text(28, 118, t, DIM);
      snprintf(t, sizeof t, "Tecla o ratón -> pantalla: %.0f ms (media %.0f)", (double)input.latency.last, (double)input.latency.mean), h_.text(28, 136, t, DIM);
      h_.text(28, 156, "Desenchufa y vuelve a poner cada uno.", FAINT), h_.text(28, 167, "Esc: volver", FAINT);
      return;
    }
    default: break;
  }
  if (!scene_) h_.fill(0, 0, 320, 180, 0);
  const Stage& s = script.stage;
  if (screen == Screen::Play || screen == Screen::Pause || screen == Screen::Journal || screen == Screen::Read) {
    if (s.white > .02f) fade(s.white * s.white, true);
    fade(s.fade);
  }
  switch (screen) {
    case Screen::Title: {
      fade(maxF2(0, 1 - menuT_ * .7f));
      for (int i = 0; i < 15; ++i) h_.blend(i * 14, 0, 14, 180, 0, 15 - i);
      h_.text(25, 35, "LUMBRE", 0, 5), h_.text(23, 33, "LUMBRE", rgb(110, 62, 20), 5), h_.text(24, 34, "LUMBRE", rgb(255, 206, 122), 5), label(26, 74, "Deja una luz encendida", DIM);
      drawMenu(nullptr);
      if (hasSave) { char t[64]; snprintf(t, sizeof t, "%s · %s", script.epTitle(prog.episode < kEpisodes ? prog.episode : 0), prog.where); label(12, 169, t, FAINT); }
      break;
    }
    case Screen::NewGame: {
      h_.blend(0, 0, 320, 180, 0, 20), drawMenu("NUEVA PARTIDA");
      static const char* const D[4] = {"Para vivir la historia: la umbría golpea poco y las pilas duran más.", "Como está pensada.", "Menos luz, más hambre al otro lado.", ""};
      wrap(D[focus_ & 3], 28, 128, 260, DIM, 2);
      if (hasSave) wrap("Se sustituirá la partida guardada.", 28, 154, 260, AMBER, 1);
      break;
    }
    case Screen::Episodes: h_.blend(0, 0, 320, 180, 0, 20), drawMenu("EPISODIOS"); if (focus_ < kEpisodes) wrap(script.epSub(focus_), 28, 150, 264, DIM, 2); break;
    case Screen::Options: h_.blend(0, 0, 320, 180, 0, 22), drawMenu("OPCIONES"); break;
    case Screen::Sound: h_.blend(0, 0, 320, 180, 0, 22), drawMenu("SONIDO"); break;
    case Screen::Controls: h_.blend(0, 0, 320, 180, 0, 22), drawMenu("CONTROLES"); break;
    case Screen::Pause: h_.blend(0, 0, 320, 180, 0, 19), drawMenu("PAUSA"); if (s.goal) wrap(s.goal, 28, 140, 264, AMBER, 3); break;
    case Screen::Dead: h_.fill(0, 0, 320, 180, 0), h_.textC(160, 62, "La umbría te ha alcanzado", INK), h_.textC(160, 78, "Pero alguien ha dejado una luz.", DIM), drawMenu(nullptr); break;
    case Screen::Journal: drawJournal(); break;
    case Screen::Read: drawRead(); break;
    case Screen::Play:
      if (gapT > .4f) { h_.fill(0, 0, 320, 180, 0), h_.textC(160, 80, lost_ || world_.failed() ? "Esperando la memoria USB..." : "Cargando...", INK); if (lost_ || world_.failed()) h_.textC(160, 96, "Vuelve a conectarla: la partida sigue aquí.", DIM); }
      else if (s.board.on) drawBoard();
      else drawPlay();
      break;
    default: break;
  }
  if (settings.meter && screen != Screen::Load) drawMeter();
}
}  // namespace lb
