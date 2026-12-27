#include "game.h"
#include <cstdio>
namespace lb {
bool usbTestRead();                                  // ui.cpp
bool Game::begin() {
  sc.color = (uint16_t*)host->big((size_t)(kW * kH) * 2);
  h_.px = sc.color, world = &world_;
  return sc.color != nullptr;
}
void Game::open(Screen s) {
  if (s == Screen::Title) audio.music(MUS_TITLE), menuT_ = 0;
  if (s == Screen::Pause || s == Screen::Title) back_ = s;
  screen = s, focus_ = top_ = 0, bind_ = -1, t_ = 0, page_ = 0;
  input.menu();
}
// ---- Partida ---------------------------------------------------------------------------------------------------------
int Game::saveNow() {
  if (screen == Screen::Load || screen == Screen::Error || !hasSave) return 0;
  // Se conserva el ultimo punto de control con el equipo de ahora
  Progress p;
  host->lock(true);
  bool ok = saveReq_.load(std::memory_order_acquire) != 1 || saveProgress(toSave_);   // si habia uno pendiente, primero ese
  if (ok) saveReq_.store(0, std::memory_order_release), ok = loadProgress(p);
  if (ok) p.docs |= prog.docs, p.names |= prog.names, p.seconds = prog.seconds, ok = saveProgress(p);
  host->unlock();
  return ok ? 1 : -1;
}
void Game::commit(const char* where) {
  prog.battery = cast.pack.battery, prog.calm = maxF2(60, cast.calm), prog.spares = (int16_t)cast.pack.spares, prog.flares = (int16_t)cast.pack.flares, prog.torch = cast.pack.torch;
  if (where) snprintf(prog.where, sizeof prog.where, "%s", where);
  ++prog.saves, note();
  toSave_ = prog, saveReq_.store(1, std::memory_order_release);
}
bool Game::store() {
  host->lock(true);
  const bool ok = !lost_ && saveProgress(toSave_);
  if (ok && csvN_) host->write("medicion.csv", csv_, csvN_);   // solo informa: si se pierde, no pasa nada
  host->unlock();
  return ok;
}
void Game::note() {
  if (!csv_) {
    if (!(csv_ = (char*)host->big(kCsv))) return;
    const int64_t n = host->size(true, "medicion.csv");
    if (n > 0 && n < (int64_t)kCsv && host->read(true, "medicion.csv", 0, csv_, (uint32_t)n)) csvN_ = (uint32_t)n;
    else csvN_ = (uint32_t)snprintf(csv_, kCsv, "episodio;punto;imagenes;media ms;peor ms;tardias;trabajo ms;detalle;logica;geometria;relleno;menus;RAM libre;RAM minima;PSRAM libre;peor sector ms;voz sin datos\n");
  }
  const Tally t = tally;
  tally = Tally{};
  if (t.n < 60) return;
  if (csvN_ > kCsv - 256) {   // lleno: fuera la mitad vieja, menos la cabecera
    char* const head = strchr(csv_, '\n') + 1, *cut = strchr(csv_ + kCsv / 2, '\n');
    if (!cut) return;
    ++cut, memmove(head, cut, (size_t)(csv_ + csvN_ - cut)), csvN_ -= (uint32_t)(cut - head);
  }
  const MemoryInfo m = host->memory();
  const float k = 1.f / (float)t.n;
  csvN_ += (uint32_t)snprintf(csv_ + csvN_, kCsv - csvN_, "%d;%d;%u;%.1f;%.1f;%u;%.1f;%.2f;%.1f;%.1f;%.1f;%.1f;%u;%u;%u;%.0f;%u\n", prog.episode + 1, prog.point, (unsigned)t.n, (double)(t.ms * k), (double)t.worst, (unsigned)t.late, (double)(t.work * k), (double)sc.detail, (double)perf.ms[0], (double)perf.ms[1],
                             (double)perf.ms[2], (double)perf.ms[3], (unsigned)m.fastFree, (unsigned)m.fastMin, (unsigned)m.bigFree, (double)world_.stats.worstMs, (unsigned)audio.starved);
}
void Game::tune(float ms) {
  if (screen == Screen::Play) ++tally.n, tally.ms += perf.last, tally.work += ms, tally.late += perf.last > 36, tally.worst = maxF2(tally.worst, perf.last);
  if (settings.detail) { static const float D[4] = {1, .68f, .88f, 1.1f}; sc.detail = D[settings.detail & 3]; return; }
  if (ms > 31.0f) sc.detail = maxF2(.60f, sc.detail - (ms > 36 ? .05f : .02f)); else if (ms < 27.5f) sc.detail = minF2(1.08f, sc.detail + .004f);
}
void Game::newGame(int level) { const uint32_t docs = 0; prog = Progress{}, prog.level = (uint8_t)level, prog.docs = docs; loadPoint(0, 0, true); }
bool Game::resume() { if (!loadProgress(prog)) return hasSave = false; loadPoint(prog.episode, prog.point, false); return true; }
void Game::startWorld() {   // el valle, como al principio de un episodio
  cast.reset(), script.reset(), sc.clearFx();
  for (int i = 0; i < world_.ndoor; ++i) world_.setDoor(i, world_.door[i].def.state, true);
  for (int i = 0; i < world_.nlamp; ++i) world_.lamp[i].on = world_.lamp[i].def.on, world_.lamp[i].glow = world_.lamp[i].on;
  sc.power = 1, sc.rain = sc.rainWant = 0, sc.fogK = sc.fogWant = 1, sc.wind = .3f;
  static const float L[3] = {.65f, 1, 1.35f};
  cast.level = L[prog.level % 3];
  audio.music(0), audio.silence();
}
void Game::loadPoint(int ep, int point, bool fresh) {
  if (const char* e = script.load(ep)) { error = e, screen = Screen::Error; return; }
  startWorld();
  if (fresh) { prog.episode = (uint8_t)ep, prog.point = 0; atStart = prog; }
  Person& me = cast.who[0];
  me.who = W_INES, me.on = true, me.rig.seed = .2f;
  const Place* p = world_.place("entrada");
  if (p) cast.warp(me, {p->x, p->y, p->z}, p->yaw);
  cast.pack.battery = prog.battery, cast.pack.spares = prog.spares, cast.pack.flares = prog.flares, cast.pack.torch = prog.torch, cast.calm = prog.calm, cast.canName = prog.canName;
  if (point <= 0 || !script.startPoint(point)) script.startEpisode();
  screen = Screen::Play, wasControl_ = false, pendingSave_ = false, deadT_ = 0, gapT = 0, near_ = nullptr, t_ = 0;
  input.releaseAll();
  script.step(0);                                   // coloca a todos antes de la primera imagen
  world_.focus(cast.me().p, cast.me().p, sc.drawRange());
}
void Game::play(float dt) {
  Stage& s = script.stage;
  // Sin el suelo bajo los pies no se avanza: se espera a la unidad en negro, sin parar el sonido ni los mandos
  if (!world_.ready(cast.me().p, 6)) { gapT += dt; if (gapT > .1f) { const Menu m = input.menu(); if (m.back) open(Screen::Pause); input.pad(); return; } } else gapT = 0;
  if (s.board.on) { script.boardInput(input.menu()); input.pad(); script.step(dt); return; }
  Pad pad = input.pad();
  const Menu m = input.menu();
  const bool space = pad.hit(Action::Dodge) || (m.ok && s.cine);
  if (s.cine && s.skipHint <= 0 && (m.raw || m.click)) s.skipHint = 2.5f;
  if (space && script.canSkip() && settings.cineSkip && s.cineT > .35f) { script.skip(); input.releaseAll(); pad = Pad{}; }
  if (pad.hit(Action::Pause)) { open(Screen::Pause); return; }
  if (pad.hit(Action::Meter)) settings.meter = !settings.meter;
  if (pad.hit(Action::Goals)) goalShow_ = 5;
  if (pad.hit(Action::Journal) && !s.cine) { open(Screen::Journal); return; }
  prog.seconds = (uint32_t)(prog.seconds + (uint32_t)(fmodf(ran, 1.f) < dt));
  const bool control = s.control && !s.cine;
  if (control && !wasControl_) input.look(cast.camYaw, cast.camPitch, false), cast.camPitch = clampf(cast.camPitch, -.35f, .2f);
  wasControl_ = control;
  // Usar: lo que hay al alcance, o decir el nombre de quien se ha arrodillado
  near_ = control ? script.reachable(cast.me().p, cast.camYaw) : nullptr;
  if (control && pad.hit(Action::Use)) {
    if (cast.nameable) {
      FoeInst& f = *cast.nameable;
      f.named = true, ++cast.calls, ++prog.called, cast.calm = minF2(100, cast.calm + 22), cast.pack.battery = minF2(100, cast.pack.battery + 18);
      audio.ui(SFX_NAME, 1), sc.puff(Puff::Motes, f.p + V3{0, 1.2f, 0}, 18);
      static const char* const N[12] = {"Aurelia. Costurera.", "Benigno. Tocaba la dulzaina.", "Casto y su mula Parda.", "Dolores, la del horno.", "Eutimio. Le debían tres jornales.", "Fermina. Nunca aprendió a nadar.", "Gumersindo, el sacristán.", "Herminia. Dejó la luz puesta.", "Isidro. Volvió a por las gallinas.", "Leandra. Tenía dos meses.", "Nicanor. No quiso firmar.", "Obdulia, que cantaba."};
      s.hint = N[(uint32_t)(prog.called * 7 + cast.calls) % 12], s.hintT = 4;
      f.burn = 1, f.hp = 0;                          // se deshace en paz en el siguiente paso
    } else if (near_) script.use(*near_);
  }
  StepIn in{dt, &pad, control};
  if (!settings.shake) cast.shake = minF2(cast.shake, .04f);
  cast.step(in);
  script.step(dt);
  if (cast.locked) { cast.locked = false; if (!s.hint) s.hint = "Está cerrada con llave.", s.hintT = 2; }
  if (cast.nameable == nullptr) nearFoeId_ = -1;
  if (s.readDoc >= 0) { readId_ = s.readDoc, s.readDoc = -1, readFrom_ = 0, open(Screen::Read), back_ = Screen::Play; return; }
  // Punto de control: no se da por hecho hasta que esta escrito y releido
  if (s.savePoint >= 0) { prog.episode = (uint8_t)script.episode, prog.point = (uint8_t)s.savePoint, s.savePoint = -1, pendingSave_ = true, saveTry_ = 0; }
  const uint8_t sr = saveReq_.load(std::memory_order_acquire);
  if (sr >= 2) { saveReq_.store(0, std::memory_order_release), saveFailed = sr == 3, saveT_ = 0; if (sr == 2) pendingSave_ = false, hasSave = true, audio.ui(SFX_SAVE, .4f); else saveTry_ = 4; }   // sin unidad: se reintenta
  else if (pendingSave_ && !sr && (saveTry_ -= dt) <= 0) commit(s.saveText);
  saveT_ += dt;
  if (s.nextEpisode >= 0 && s.fade >= .99f) {
    endTo_ = s.nextEpisode, s.nextEpisode = -1;
    prog.unlocked = (uint8_t)(endTo_ < kEpisodes ? (prog.unlocked > endTo_ + 1 ? prog.unlocked : endTo_ + 1) : kEpisodes);
    if (endTo_ >= kEpisodes) prog.finished = 1;
    open(Screen::Closing);
    return;
  }
  if (s.credits) { s.credits = false, prog.finished = 1, prog.unlocked = kEpisodes, prog.episode = 5; commit("Fin"), open(Screen::Credits), creditsY_ = 0; return; }
  if (cast.dead && (deadT_ += dt) > 1.6f) { ++prog.deaths; open(Screen::Dead); }
}
void Game::ambience(float dt) {
  Stage& s = script.stage;
  const bool in = world_.buildingAt(cast.me().p) >= 0;
  audio.listener(cast.camEye, cast.camYaw, in);
  if (s.ambience != s.ambCur) { s.ambNow = approach(s.ambNow, 0, dt * .7f); if (s.ambNow <= 0) s.ambCur = s.ambience; } else s.ambNow = approach(s.ambNow, s.ambienceVol, dt * .5f);
  if (s.ambCur) audio.loop(s.ambCur, 900, s.ambNow * (in && s.ambCur != AMB_INDOOR && s.ambCur != AMB_HALL && s.ambCur != AMB_SHADE ? .35f : 1));
  if (sc.rain > .05f) audio.loop(AMB_RAIN, 901, .7f * sc.rain * (in ? .4f : 1));
  if (in && s.ambCur != AMB_INDOOR) audio.loop(AMB_INDOOR, 902, .25f);
  int n = 0;
  for (int i = 0; i < world_.nlamp && n < 3; ++i) { const LampState& l = world_.lamp[i]; if (l.def.kind == LK_FIRE && l.glow > .3f && dist2({l.def.x, 0, l.def.z}, cast.camEye) < 100) audio.loopAt(AMB_FIRE, 300 + i, {l.def.x, l.def.y, l.def.z}, .8f, 9), ++n; else if ((l.def.kind == LK_STREET || l.def.kind == LK_TUBE) && l.glow > .3f && dist2({l.def.x, 0, l.def.z}, cast.camEye) < 36) audio.loopAt(SFX_HUM, 300 + i, {l.def.x, l.def.y, l.def.z}, .28f, 7), ++n; }
  for (int i = 0; i < 2; ++i) if (cast.flare[i].on) audio.loopAt(SFX_FLARE_LOOP, 500 + i, cast.flare[i].p, .9f, 20);
  if (cast.swarm > .1f) audio.loop(SFX_MOTHS, 510, .6f * cast.swarm);
  // El pulso: con peligro cerca o poco temple
  const float beat = maxF2(cast.danger * .6f, cast.calm < 45 ? 1 - cast.calm / 60 : 0);
  if (beat > .12f && !s.cine) audio.loop(SFX_HEART, 511, .8f * beat, .85f + .5f * beat);
  audio.frame();
}
// ---- Imagen 3D --------------------------------------------------------------------------------------------------------
void Game::render3d(float dt) {
  Stage& s = script.stage;
  Camera c;
  Shot shot;
  const bool cine = script.camera(shot, dt);
  if (!cine) shot = cast.camera(dt);
  if (!s.cine && s.control && screen == Screen::Play) {   // el raton que haya llegado mientras tanto cuenta ya
    if (late_) late_(lateArg_);
    float y = 0, p = 0;
    input.look(y, p, cast.focus > .5f);
    if (y != 0 || p != 0) cast.look(y, p), shot = cast.camera(0);
  }
  c.eye = shot.eye, c.at = shot.at, c.fovY = shot.fov, c.zNear = cine ? .16f : .2f, c.zFar = 700;
  cast.camEye = c.eye, cast.camDir = norm(c.at - c.eye), cast.camControl = !cine && s.control;
  world_.focus(c.eye, cast.me().p, sc.drawRange());
  const int in = world_.buildingAt(c.eye);
  const int bar = (int)(20 * ease(s.bars));
  sc.gfx().crop(bar, kH - bar);
  sc.frame(c, cast.me().p, in);
  cast.draw();
  // Luz de relleno: en las escenas de noche, la cara de quien habla; jugando, el rebote de la linterna
  if (sc.night() > .4f) { if (cine) sc.lamp(c.eye + rgt(atan2f(cast.camDir.x, cast.camDir.z)) * .7f + V3{0, .5f, 0}, 5.4f, world_.buildingAt(c.eye) >= 0 ? .32f : .74f); else sc.lamp(cast.me().p + V3{0, 1.9f, 0} - cast.camDir * .8f, 3.4f, cast.lit ? .17f : .10f); }
  for (const Thing& t : script.thing) if (t.on && t.kind != 5 && t.prop != Prop::Count) { if (t.kind || kProp[(int)t.prop].hx <= 0) sc.item(t.prop, t.p, ran + t.p.x); else { const float d = len(t.p - c.eye); if (d < 60) sc.prop(t.prop, bodyMatrix(t.p, t.yaw, 1), d); } }
  sc.endFrame();
  scene_ = true;
}
void Game::update(float dt) {
  ran += dt, t_ += dt, scene_ = false;
  bg_.store(screen == Screen::Load || screen == Screen::Error ? 0 : screen == Screen::Test ? 2 : 1, std::memory_order_release), world_.tick();
  input.binds = settings.binds, sc.bright = settings.bright;
  if (goalShow_ > 0) goalShow_ -= dt;
  switch (screen) {
    case Screen::Load: {   // un paso por imagen, para que la barra avance
      const char* e = nullptr;
      switch (loadStep_++) {
        case 0: settings.load(); break;
        case 1: e = sc.begin(); break;
        case 2: e = world_.begin(); break;
        case 3: e = audio.begin(); if (e) host->log(e), e = nullptr; break;       // sin sonido se puede jugar
        case 4: e = script.openBook(); break;
        case 5: cast.begin(&sc, &audio), script.link(&cast, &sc, &audio, &prog); hasSave = loadProgress(prog); break;
        case 6: audio.volumes(settings.music, settings.sfx, settings.voice, settings.speaker); startWorld(); sc.mood(Mood::Dusk, 0); open(Screen::Title); break;
      }
      if (e) error = e, screen = Screen::Error, host->log(e);
      return;
    }
    case Screen::Error: return;
    case Screen::Play: play(dt); break;
    default: menus(dt); break;
  }
  world_.frame(dt);
  sc.update(dt, screen == Screen::Pause || screen == Screen::Journal || screen == Screen::Read);
  if (screen == Screen::Title || ((screen == Screen::Options || screen == Screen::Controls || screen == Screen::Sound || screen == Screen::Episodes || screen == Screen::NewGame) && back_ == Screen::Title)) titleScene(dt);
  else if (screen == Screen::Play || screen == Screen::Pause || screen == Screen::Options || screen == Screen::Sound || screen == Screen::Controls || screen == Screen::Read || screen == Screen::Journal) { ambience(dt); if (gapT < .1f && script.stage.fade < .995f) render3d(screen == Screen::Play ? dt : 0); }
  else audio.frame();
}
void Game::titleScene(float dt) {   // el embalse al caer la tarde: la torre que siempre asomo del agua
  menuT_ += dt;
  Camera c;
  const float a = menuT_ * .022f;
  c.eye = {462 + 74 * sinF(a + 3.6f), 27 + 2 * sinF(menuT_ * .05f), 446 + 74 * cosF(a + 3.6f)};
  c.at = {474, 28, 432}, c.fovY = 48, c.zNear = .4f, c.zFar = 700;
  cast.camEye = c.eye;
  world_.focus(c.eye, {470, 14, 436}, 90);
  sc.gfx().crop(0, kH);
  sc.frame(c, c.eye, -1);
  sc.endFrame();
  audio.listener(c.eye, 0, false), audio.loop(AMB_WIND, 900, .35f), audio.frame();
  scene_ = true;
}
bool Game::background() {
  const int job = bg_.load(std::memory_order_acquire);
  if (!job) return false;
  if (job == 2) return audio.feed(), usbTestRead();
  const bool a = audio.feed();                       // el sonido, antes: si se queda sin datos se oye
  if (saveReq_.load(std::memory_order_acquire) == 1) { saveReq_.store(store() ? 2 : 3, std::memory_order_release); return true; }
  const bool b = world_.solve();
  return world_.stream() || a || b;
}
}  // namespace lb
