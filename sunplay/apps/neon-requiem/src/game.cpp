#include "game.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
namespace nr {
static constexpr uint32_t kSnapRoom = 520 << 10, kCsvRoom = 24 << 10;
static constexpr float kBenchWarm = 4, kBenchTime = 14;
Camera* gFix = nullptr;                       // simulador: camara fija para la portada y las capturas
void Game::toast(const char* f, ...) {
  va_list v;
  va_start(v, f), vsnprintf(toastText_, sizeof toastText_, f, v), va_end(v);
  toast_ = 2.6f;
}
bool Game::begin() {
  px_ = (uint16_t*)host->big(kW * kH * 2);
  if (!px_) return false;
  h_ = {px_, kW, kH};
  city = &map, world.snd = &audio, scene3d.color = px_;
  settings.defaults(), profile.defaults();
  return true;
}
// La carga va por pasos: entre uno y otro se ve el progreso
void Game::load() {
  const char* e = nullptr;
  switch (stage_++) {
    case 0: settings.load(), profile.load(), input.binds = settings.binds; break;
    case 1: e = map.load("ciudad.bin"); break;
    case 2: e = scene3d.begin(); break;
    case 3: e = audio.begin(); if (e) host->log(e), e = nullptr; applySettings(); break;   // sin sonido se puede jugar
    case 4: e = world.create(); break;
    case 5:
      snap_ = (uint8_t*)host->big(snapRoom_ = kSnapRoom), small_ = (uint8_t*)host->big(512 * 512), csv_ = (char*)host->big(kCsvRoom);
      if (!snap_ || !small_ || !csv_) { e = "no hay memoria para el mapa"; break; }
      for (int j = 0; j < 512; ++j) for (int i = 0; i < 512; ++i) small_[j * 512 + i] = map.cellAt(i * 2 + 1, j * 2 + 1);
      hasMatch_ = safeExists("partida");
      break;
    case 6: {
      Rules r;
      r.npcs = 260, r.operators = 60, r.seed = 77, r.district = 0;
      Loadout none{};
      world.start(r, none, {}), world.attract = true;
      break;
    }
    default:
      if (!scene3d.warm({850, map.terrain(850, 1010), 1010}, 6)) { if (stage_ < 60) return; }
      ready_ = true;
      open(profile.introSeen ? Screen::Main : Screen::Intro);
      return;
  }
  if (e) error = e, host->log(e), screen = Screen::Error;
}
void Game::applySettings() {
  input.binds = settings.binds;
  audio.volumes(settings.music, settings.sfx, settings.speaker);
  if (settings.detail) scene3d.detail = settings.detail == 1 ? .62f : settings.detail == 2 ? .85f : 1.1f;
}
void Game::open(Screen s) {
  focusOf_[(int)screen] = focus_;
  if (s == Screen::Main || s == Screen::Pause) focus_ = 0;
  else focus_ = focusOf_[(int)s];
  if (screen == Screen::Play && s != Screen::Play) audio.silence();
  screen = s, scroll_ = 0, t_ = 0, wait_ = -1, nrow_ = 0, sel_ = 0;
  if (s == Screen::Intro || s == Screen::Ending) shot_ = 0;
  if (s == Screen::Main || s == Screen::Results) pick_ = Rules{};
  if (s == Screen::Bench) benchAt_ = -1, benchT_ = 1e9f;
  { const int x = m_.x, y = m_.y; input.menu(), m_ = Menu{}, m_.x = x, m_.y = y; }  // una pulsacion no atraviesa dos pantallas
  if (s == Screen::Play) input.pad(), input.releaseAll();
}
void Game::startMatch(const Rules& r) {
  Rules q = r;
  q.npcs = (int16_t)settings.npcs;
  if (q.mode == Mode::LastSquad) q.operators = (int16_t)(settings.npcs * 45 / 100);
  else q.operators = 0, q.npcs = (int16_t)std::min<int>(q.npcs, kMaxNpc - 90);
  q.seed = (uint32_t)(host->micros() * 2654435761u) | 1;
  world.start(q, profile.kit(profile.current), profile.look());
  profile.lastMode = (uint8_t)q.mode, profile.lastLevel = (uint8_t)q.level, profile.lastSquad = q.squad, profile.lastDistrict = (uint8_t)(q.district + 1), profile.lastSky = (uint8_t)q.sky;
  yaw_ = world.me().yaw, pitch_ = -.06f, zoom_ = 0, saved_ = false, shake_ = recoil_ = 0, lastHp_ = 100, zoneBeep_ = 0, wasPlaying_ = true;
  safeErase("partida"), hasMatch_ = false;
  open(Screen::Play);
  scene3d.warm(world.me().p, 14);
}
bool Game::continueMatch() {
  const int32_t n = safeLoad("partida", snap_, snapRoom_);
  if (n <= 0 || !world.restore(snap_, (uint32_t)n)) { safeErase("partida"), hasMatch_ = false; return toast("La partida guardada no es válida"), false; }
  yaw_ = world.me().aimYaw, pitch_ = -.06f, saved_ = false, wasPlaying_ = true;
  open(Screen::Play);
  scene3d.warm(world.a_[world.follow].p, 14);
  return true;
}
int Game::saveNow() {
  if (!ready_) return 0;
  const bool ok = profile.save() && settings.save();
  const bool live = wasPlaying_ && world.outcome == Outcome::Playing && !world.attract;
  if (!live) return ok ? 1 : -1;
  writeCsv();
  const uint32_t n = world.snapshot(snap_, snapRoom_);
  if (!n || !safeSave("partida", snap_, n)) return -1;
  hasMatch_ = true;
  return ok ? 1 : -1;
}
void Game::systemPause() {
  input.releaseAll(), audio.silence();
  if (screen == Screen::Play && world.outcome == Outcome::Playing) open(Screen::Pause);
}
void Game::finishMatch() {
  if (saved_) return;
  saved_ = true, wasPlaying_ = false;
  Profile& p = profile;
  const Actor& me = world.me();
  const int got = world.earned + me.bag.credits;
  p.credits = std::min<uint32_t>(p.credits + (uint32_t)got, 9999999), p.earned += (uint32_t)got, ++p.matches, p.kills += me.kills, p.shots += (uint32_t)world.stats.shots, p.hits += (uint32_t)world.stats.shotsHit, p.seconds += (uint32_t)world.now;
  if (world.outcome == Outcome::Won && world.rules.mode != Mode::Arena) ++p.wins;
  if (!me.alive) ++p.deaths;
  if (world.rules.mode == Mode::Endless) p.bestWave = std::max(p.bestWave, (uint32_t)world.wave);
  if (world.rules.mode == Mode::Arena) p.bestArena = std::max(p.bestArena, (uint32_t)world.score);
  if (world.outcome == Outcome::Won && world.rules.mode == Mode::Tactical) p.missions |= (uint8_t)(1 << world.rules.mission);
  if (world.outcome == Outcome::Won && world.rules.mode == Mode::Boss) p.bossDone = 1;
  safeErase("partida"), hasMatch_ = false;
  if (!p.save()) toast("No se ha podido guardar el progreso");
  writeCsv();
}

// ---- Camara --------------------------------------------------------------------------------------------
void Game::camera(float dt) {
  World& w = world;
  const Actor& a = w.a_[w.follow];
  const bool mine = w.follow == 0 && a.alive, driving = a.car >= 0;
  // El raton se relee ahora, justo antes de fijar la camara: lo que se haya movido durante la logica ya cuenta
  if (pump_) pump_(pumpArg_);
  float dy = 0, dp = 0;
  input.look(dy, dp, a.aiming);
  const GunInfo& g = kGun[(int)a.bag.held()];
  const bool scope = mine && a.aiming && g.scope && a.reload <= 0;
  const float mag = scope ? (g.cls == GunClass::Sniper ? .32f : .62f) : 1;
  yaw_ = wrap(yaw_ + dy * mag), pitch_ = clampf(pitch_ + dp * mag, -1.25f, 1.1f);
  if (driving) {
    if (dy != 0 || dp != 0) orbitT_ = 1.6f;
    if ((orbitT_ -= dt) < 0) yaw_ = turn(yaw_, a.yaw, dt * 3.2f), pitch_ += (-.13f - pitch_) * minF2(1, dt * 2.5f);
  }
  zoom_ += ((mine && a.aiming ? 1.f : 0.f) - zoom_) * minF2(1, dt * 14);
  recoil_ *= 1 - minF2(1, dt * 9), shake_ *= 1 - minF2(1, dt * 5);
  const float p = clampf(pitch_ + recoil_, -1.3f, 1.2f), cp = cosF(p);
  const V3 f{sinF(yaw_) * cp, sinF(p), cosF(yaw_) * cp}, r = norm(cross(f, V3{0, 1, 0}));
  V3 pivot, eye;
  float fov = 54;
  if (driving) {
    const CarInfo& I = kCar[(int)w.car_[a.car].kind];
    const float v = fabsf(w.car_[a.car].speed);
    pivot = w.car_[a.car].p + V3{0, I.height * .75f + .55f, 0}, dist_ += (I.length * 1.05f + 1.6f + v * .035f - dist_) * minF2(1, dt * 6), fov = 56 + v * .22f, eye = pivot - f * dist_;
  } else {
    const float h = (a.crouch ? 1.08f : 1.55f) + (a.alive ? 0 : -1.0f), s = side_ * mix(.42f, .50f, zoom_);
    pivot = a.p + V3{0, h, 0} + r * s;
    Hit q;
    if (city->ray(a.p + V3{0, h, 0}, r * (side_ > 0 ? 1.f : -1.f), fabsf(s) + .25f, &q)) pivot = a.p + V3{0, h, 0} + r * ((side_ > 0 ? 1.f : -1.f) * maxF2(0, q.t - .25f));
    dist_ = mix(w.follow ? 3.4f : 2.7f, 1.25f, zoom_), fov = mix(54, 42, zoom_), eye = pivot - f * dist_;
  }
  if (scope && zoom_ > .8f) eye = a.p + V3{0, a.crouch ? 1.05f : 1.58f, 0} + f * .3f, fov = g.cls == GunClass::Sniper ? 13 : 26;
  else {  // no atraviesa paredes ni suelo
    Hit q;
    const float d = len(eye - pivot);
    if (d > .05f && city->ray(pivot, (eye - pivot) * (1 / d), d + .3f, &q)) eye = pivot + (eye - pivot) * (maxF2(.12f, q.t - .28f) / d);
    const float gy = city->ground(eye.x, eye.z, pivot.y) + .22f;
    if (eye.y < gy && gy < pivot.y + 1) eye.y = gy;
  }
  if (shake_ > .01f && settings.shake) eye = eye + V3{sinF(t_ * 71) * .05f, sinF(t_ * 93) * .05f, sinF(t_ * 57) * .05f} * shake_;
  cam_.eye = eye, cam_.at = eye + f * 10, cam_.fovY = fov, cam_.zNear = scope ? .3f : .22f + .1f * (float)driving, cam_.zFar = world.rules.sky == Sky::Fog ? 230 : world.rules.sky == Sky::Rain ? 450 : 640;
  dir_ = f;
}

// ---- Sonido de la partida ---------------------------------------------------------------------------------
void Game::sounds(float dt) {
  const World& w = world;
  const Actor& a = w.a_[w.follow];
  const uint8_t c = city->cell(cam_.eye.x, cam_.eye.z);
  const bool tunnel = a.p.z < 200 && a.p.x > 840 && a.p.x < 1000 && a.p.y < 90 && a.p.y > 82, indoor = tunnel || (c == G_BUILDING && a.car < 0);
  audio.listener(cam_.eye, yaw_, indoor);
  // Ambiente: ciudad, lluvia, viento en lo alto, interiores
  const float up = clampf((cam_.eye.y - 40) / 60, 0, 1), out = indoor ? .3f : 1;
  audio.loop(SFX_CITY, 1000, .30f * out * (1 - up * .7f), 1);
  if (w.rules.sky == Sky::Rain) audio.loop(SFX_RAIN, 1001, indoor ? .14f : .42f, indoor ? .7f : 1);
  if (up > .05f || a.car >= 0) audio.loop(SFX_WIND, 1002, .3f * up + (a.car >= 0 ? minF2(.4f, fabsf(w.car_[a.car].speed) * .009f) : 0), .8f + .4f * up);
  if (indoor) audio.loop(tunnel ? SFX_TUNNEL : SFX_ROOM, 1003, .35f, 1);
  if (w.follow == 0 && a.alive && (a.hp < 30 || a.speed > 5.5f)) audio.loop(SFX_BREATH, 1004, a.hp < 30 ? .5f : .25f, a.hp < 30 ? 1.1f : 1.35f);
  // Motores: el propio y los tres mas cercanos
  int best[3] = {-1, -1, -1};
  float bd[3] = {55 * 55, 55 * 55, 55 * 55};
  for (int i = 0; i < w.nCars; ++i) {
    const Vehicle& k = w.car_[i];
    if (k.seat[0] < 0 || k.state == Traffic::Wreck || k.state == Traffic::Free || i == a.car) continue;
    const float d = dist2(k.p, cam_.eye);
    for (int q = 0; q < 3; ++q) if (d < bd[q]) { for (int z = 2; z > q; --z) bd[z] = bd[z - 1], best[z] = best[z - 1]; bd[q] = d, best[q] = i; break; }
  }
  auto engine = [&](const Vehicle& k, int owner, bool mine) {
    const CarInfo& I = kCar[(int)k.kind];
    const float v = fabsf(k.speed), gear = I.engine == 0 ? v / I.top : fmodf(v, I.top / 4.6f) / (I.top / 4.6f), rpm = I.engine == 0 ? .7f + 1.4f * gear : v < 1 ? .72f + fabsf(k.throttle) * .3f : .85f + .75f * gear + .12f * fabsf(k.throttle);
    const int s = SFX_ENGINE_E + I.engine;
    if (mine) audio.loop(s, owner, .34f + .22f * fabsf(k.throttle), rpm * (1 + .02f * (float)((int)k.kind & 3)));
    else audio.loopAt(s, owner, k.p, .55f, rpm * (.95f + .02f * (float)((int)k.kind & 7)), 55);
    if (k.slip > 2.5f && v > 4) audio.loopAt(SFX_SKID, owner + 100, k.p, clampf(k.slip * .09f, .1f, .5f), .8f + v * .01f, 60);
    if (k.siren) audio.loopAt(SFX_SIREN, owner + 200, k.p, .6f, 1, 170);
  };
  if (a.car >= 0) engine(w.car_[a.car], 1100, true);
  for (int q = 0; q < 3; ++q) if (best[q] >= 0) engine(w.car_[best[q]], 2000 + best[q], false);
  for (int i = 0; i < w.nCars; ++i) if (w.car_[i].siren && w.car_[i].seat[0] < 0 && dist2(w.car_[i].p, cam_.eye) < 150 * 150) { audio.loopAt(SFX_SIREN, 2300 + i, w.car_[i].p, .5f, 1, 150); break; }
  // La musica sigue a la tension de la partida
  float heat = 0;
  for (int k = 1; k < w.nNear; ++k) { const Actor& e = w.a_[w.near_[k]]; if (e.target >= 0 && w.friends(e.target, 0) && w.now - e.seen < 3) heat += 1; }
  if (w.now - a.shotT < 4) heat += 1;
  music_ += (minF2(heat, 3) - music_) * minF2(1, dt * (heat > music_ ? .9f : .18f));
  audio.music(w.outcome != Outcome::Playing ? MUS_CALM : music_ > 1.1f || w.rules.mode == Mode::Boss || w.rules.mode == Mode::Arena ? MUS_FIGHT : music_ > .3f || (w.rules.mode == Mode::LastSquad && !w.inZone(a.p)) ? MUS_TENSE : MUS_CALM, music_ > 1.1f ? .75f : .55f);
}
// ---- Partida --------------------------------------------------------------------------------------------------
void Game::play(float dt) {
  World& w = world;
  const Pad pad = input.pad();
  const bool live = screen == Screen::Play;
  static const Pad none;
  if (live && w.outcome == Outcome::Playing) {
    if (pad.hit(Action::Pause)) return open(Screen::Pause);
    if (pad.hit(Action::Map)) return open(Screen::Map);
    if (pad.hit(Action::Bag) && w.me().alive) return open(Screen::Bag);
    if (pad.hit(Action::Shoulder)) side_ = -side_;
  }
  if (pad.hit(Action::Meter)) settings.meter = !settings.meter;
  w.lead(dt, live ? pad : none, yaw_, pitch_ + recoil_, cam_.eye, dir_);
  const Actor& a = w.me();
  if (a.kick >= .99f && a.shotT == w.now && w.follow == 0) {  // retroceso: levanta la vista y no la devuelve del todo
    const GunInfo& g = kGun[(int)a.bag.held()];
    const float k = g.recoil * PI / 180 * kGloves[a.bag.tier[SLOT_GLOVES] % 6] * (a.aiming ? .75f : 1) * (a.crouch ? .8f : 1);
    recoil_ += k * .7f, pitch_ += k * .30f, yaw_ += k * .28f * (hash01(ran, 5) - .5f);
  }
  if (a.hp < lastHp_ - .5f) shake_ = minF2(1, shake_ + (lastHp_ - a.hp) * .05f);
  lastHp_ = a.hp;
  if (w.outcome != Outcome::Playing) {
    finishMatch();
    if (w.now - w.endT > 4.5f && screen == Screen::Play) open(Screen::Results);
  }
  camera(dt);
  sounds(dt);
}
void Game::backdrop(float dt) {  // la ciudad viva detras de los menus
  if (!world.attract) {
    Rules r;
    r.npcs = 260, r.operators = 60, r.seed = 77 + ran, r.district = 0;
    Loadout none{};
    world.start(r, none, {}), world.attract = true;
  }
  shot_ += dt;
  static const struct { float x, z, h, yaw, pitch, dx, dz, turn; uint8_t sky; } V[5] = {{880, 1090, 2.2f, 200, 7, 1.0f, -.6f, 1.2f, 0}, {1240, 1180, 26, 300, -4, -1.6f, .5f, -.8f, 0}, {1580, 700, 3, 235, 5, .6f, 1.0f, 1.0f, 2}, {560, 1050, 2, 95, 9, 1.2f, .2f, -.7f, 1}, {940, 1500, 60, 185, -9, 0, -2.4f, .5f, 0}};
  const int k = (int)(shot_ / 17) % 5;
  const float t = fmodf(shot_, 17);
  const auto& s = V[k];
  const float yaw = (s.yaw + s.turn * t) * PI / 180, p = s.pitch * PI / 180;
  cam_.eye = {s.x + s.dx * t, 0, s.z + s.dz * t};
  cam_.eye.y = city->terrain(cam_.eye.x, cam_.eye.z) + s.h;
  cam_.at = cam_.eye + V3{sinF(yaw) * cosF(p), sinF(p), cosF(yaw) * cosF(p)} * 10, cam_.fovY = 50, cam_.zNear = .3f, cam_.zFar = 640;
  world.rules.sky = (Sky)s.sky;
  static const Pad none;
  world.lead(dt, none, 0, 0, cam_.eye, {0, 0, 1});
  audio.listener(cam_.eye, yaw, false);
  audio.music(MUS_MENU);
  audio.loop(SFX_CITY, 1000, .12f, 1);
}
// ---- Cinematicas: la ciudad del juego, no un video ------------------------------------------------------------------
struct Shot2 { V3 a, b; float ya, yb, pa, pb, sec; uint8_t sky; const char *t1, *t2; };
static const Shot2 INTRO[6] = {{{1010, 175, 1690}, {985, 150, 1540}, 189, 184, -9, -7, 6.5f, 0, "NEO CENTRAL, 02:47", "Diez millones de luces. Ninguna es para ti."}, {{985, 27, 1120}, {930, 30, 1090}, 300, 285, 2, 6, 6.5f, 1, "Hace un año, el Protocolo Réquiem", "convirtió a los operadores en mercancía."},
                               {{1660, 40, 590}, {1570, 34, 700}, 225, 215, -6, -4, 6, 2, "Arriba, quienes apuestan.", ""}, {{420, 3, 1262}, {380, 3, 1240}, 250, 236, 10, 14, 6, 0, "Abajo, quienes pelean.", ""},
                               {{1690, 104, 240}, {1650, 110, 262}, 190, 178, -7, -9, 6, 0, "Un solo escuadrón sale con vida.", "Los demás son estadística."}, {{850, 90, 1290}, {850, 160, 1500}, 182, 180, -2, -10, 6, 0, "", ""}};
static const Shot2 ENDING[5] = {{{860, 60, 1120}, {840, 95, 1240}, 190, 184, 4, -3, 7, 1, "REQUIEM-0 se apaga.", "Y por primera vez, la red calla."}, {{420, 3, 1300}, {470, 4, 1290}, 80, 70, 8, 10, 7, 0, "En el Distrito Rojo alguien sube el volumen.", "Nadie mira al cielo buscando drones."},
                                {{1620, 34, 720}, {1560, 38, 760}, 215, 205, -4, -5, 7, 2, "En Crystal Heights se vacían las piscinas.", "Las apuestas han terminado."}, {{1180, 104, 262}, {1140, 112, 300}, 200, 190, -8, -10, 7, 2, "Tu nombre no sale en ningún registro.", "Así lo pediste."}, {{1100, 150, 1700}, {1100, 330, 1960}, 184, 182, -6, -16, 9, 2, "NEON REQUIEM", "Gracias por jugar"}};
Shot2Text Game::cineText() const { const bool end = screen == Screen::Ending; const Shot2& s = end ? ENDING[std::clamp(sel_, 0, 4)] : INTRO[std::clamp(sel_, 0, 5)]; return {s.t1, s.t2, s.sec}; }
void Game::cinema(float dt) {
  const bool end = screen == Screen::Ending;
  const Shot2* L = end ? ENDING : INTRO;
  const int n = end ? 5 : 6;
  shot_ += dt;
  float t = shot_;
  int k = 0;
  while (k < n && t > L[k].sec) t -= L[k].sec, ++k;
  if (k >= n || ((m_.ok || m_.back || m_.click) && t_ > .6f)) {
    if (end) profile.endingSeen = 1; else profile.introSeen = 1;
    profile.save();
    return open(end ? Screen::Credits : Screen::Main);
  }
  const Shot2& s = L[k];
  const float u = smooth(0, 1, t / s.sec) * .6f + t / s.sec * .4f;
  const float yaw = mix(s.ya, s.yb, u) * PI / 180, p = mix(s.pa, s.pb, u) * PI / 180;
  cam_.eye = lerp(s.a, s.b, u);
  if (s.a.y < 60) cam_.eye.y = city->terrain(cam_.eye.x, cam_.eye.z) + cam_.eye.y;
  cam_.at = cam_.eye + V3{sinF(yaw) * cosF(p), sinF(p), cosF(yaw) * cosF(p)} * 10, cam_.fovY = 48, cam_.zNear = .4f, cam_.zFar = cam_.eye.y > 90 ? 900 : 640;
  scene3d.haze = cam_.eye.y > 90 ? 1.35f : 1;
  world.rules.sky = (Sky)s.sky;
  static const Pad none;
  world.lead(dt, none, 0, 0, cam_.eye, {0, 0, 1});
  audio.music(end ? MUS_END : MUS_MENU);
  sel_ = k, music_ = t;
}
void Game::update(float dt) {
  ++ran, t_ += dt, scene_ = false;
  if (toast_ > 0) toast_ -= dt;
  if (screen == Screen::Load) { if (ran > 1) load(); m_ = input.menu(); return; }
  if (screen == Screen::Error) { m_ = input.menu(); if (m_.back || m_.ok) quit = true; return; }
  const bool playing = screen == Screen::Play;
  if (!playing) m_ = input.menu();
  scene3d.haze = 1;
  if (playing) play(dt), input.menu();
  else if (screen == Screen::Bag || screen == Screen::Map) { play(dt); }     // el mundo no se detiene mientras miras la mochila o el mapa
  else if (screen == Screen::Pause || screen == Screen::Results) audio.music(MUS_CALM, .5f);
  else if (screen == Screen::Intro || screen == Screen::Ending) cinema(dt);
  else if (screen == Screen::Bench) bench(dt);
  else backdrop(dt);
  if (screen == Screen::Load) return;
  // Escena
  scene3d.environment(world.rules.sky, world.now, 6);
  if (gFix) cam_ = *gFix;
  scene3d.frame(cam_, dt);
  world.draw(scene3d, cam_.eye, false);
  // Vitrina: el arma o el operador, delante de la camara
  if (screen == Screen::Armory || screen == Screen::PickGun || (screen == Screen::Shop && tab_ == 0) || screen == Screen::Operators) {
    const V3 f = norm(cam_.at - cam_.eye), r = norm(cross(f, V3{0, 1, 0}));
    if (screen == Screen::Operators) {
      const Outfit& o = kOperator[std::clamp(focus_, 0, kOperators - 1)].look;
      const V3 p = cam_.eye + V3{f.x, 0, f.z} * 3.1f + r * .95f - V3{0, 1.15f - f.y * 3, 0};
      scene3d.light(p + V3{0, 1.4f, 0} - f, 4, .9f);
      scene3d.person(translate(p) * rotY(atan2f(-f.x, -f.z) + .35f + .5f * sinF(t_ * .5f)), jointsIdle(t_), o, (int)Gun::M4a1 * 0);
    } else if (sel_ > 0 && sel_ < kGuns) {
      const V3 p = cam_.eye + f * 1.5f + r * .66f + V3{0, .27f, 0};   // a la derecha y arriba, libre de texto
      scene3d.light(p - f * .5f, 3, 1);
      scene3d.gun((Gun)sel_, translate(p) * rotY(atan2f(r.x, r.z) + .45f * sinF(t_ * .8f) + PI) * rotX(.05f));
    }
  }
  scene3d.endFrame();
  scene_ = true;
  audio.frame(dt);
  // Detalle automatico: primero, los 30 FPS
  if (!settings.detail && ran > 90) {
    const float b = perf.busy();
    const float peak = perf.recent;                // la mas cara de las ultimas: baja en cuanto asoma el problema y sube despacio
    if (peak > 30.5f || b > 29) scene3d.detail = maxF2(.55f, scene3d.detail - clampf((peak - 29.5f) * .012f, .008f, .06f));
    else if (b < 25.5f && peak < 28) scene3d.detail = minF2(1.12f, scene3d.detail + .003f);
  }
  if ((logT_ += dt) > 10) logT_ = 0, logPerf();
}
// Registro cada diez segundos: por el puerto serie al momento, y en la memoria al terminar la partida
void Game::logPerf() {
  if (!wasPlaying_) return;
  const MemoryInfo m = host->memory();
  const auto& s = world.stats;
  const GfxStats g = scene3d.gfx().stats();
  char t[256];
  snprintf(t, sizeof t, "fps %.1f ms %.1f (log %.1f prep %.1f geo %.1f ras %.1f hud %.1f) ia %.2f tri %d ent %d int %lu/%lu psram %lu/%lu tex %lu son %lu lat %.0f det %.2f", (double)perf.fps, (double)perf.busy(), (double)perf.ms[0], (double)perf.ms[1], (double)perf.ms[2], (double)perf.ms[3], (double)perf.ms[4], (double)world.cost(), g.trisOut,
           s.active, (unsigned long)(m.fastFree >> 10), (unsigned long)(m.fastMin >> 10), (unsigned long)(m.bigFree >> 10), (unsigned long)(m.bigMin >> 10), (unsigned long)(scene3d.stats.textureBytes >> 10), (unsigned long)(audio.bytes >> 10), (double)input.latency.mean, (double)scene3d.detail);
  host->log(t);
  if (!csv_) return;
  if (!ncsv_) ncsv_ = (uint32_t)snprintf(csv_, kCsvRoom, "segundo;distrito;x;z;fps;cpu %%;logica ms;geometria ms;relleno ms;menus ms;ia ms;peor ms;tardias;triangulos;cerca;medio;lejos;RAM libre;RAM minima;PSRAM libre KB;texturas KB;audio KB;latencia ms;detalle\n");
  if (ncsv_ + 256 > kCsvRoom) return;
  const V3 p = world.a_[world.follow].p;
  ncsv_ += (uint32_t)snprintf(csv_ + ncsv_, 256, "%d;%s;%d;%d;%.1f;%.0f;%.1f;%.1f;%.1f;%.1f;%.2f;%.0f;%lu;%d;%d;%d;%d;%lu;%lu;%lu;%lu;%lu;%.0f;%.2f\n", (int)world.now, kDistrictName[(int)city->district(p.x, p.z)], (int)p.x, (int)p.z, (double)perf.fps, (double)(100 * perf.busy() / 33.3f), (double)perf.ms[0], (double)perf.ms[2],
                              (double)perf.ms[3], (double)perf.ms[4], (double)world.cost(), (double)perf.worst, (unsigned long)perf.late, g.trisOut, s.near, s.mid, s.far, (unsigned long)m.fastFree, (unsigned long)m.fastMin, (unsigned long)(m.bigFree >> 10), (unsigned long)(scene3d.stats.textureBytes >> 10), (unsigned long)(audio.bytes >> 10), (double)input.latency.mean, (double)scene3d.detail);
}
bool Game::writeCsv() {
  const bool ok = !ncsv_ || host->write("rendimiento.csv", csv_, ncsv_);
  return ncsv_ = 0, ok;
}
// ---- Medicion con mas y mas NPC ---------------------------------------------------------------------------------
void Game::bench(float dt) {
  if (benchAt_ >= 6) return backdrop(dt);
  benchT_ += dt;
  if (benchT_ > kBenchWarm + kBenchTime) {  // el siguiente
    if (benchAt_ >= 0) {
      const MemoryInfo m = host->memory();
      const float sec = (float)(host->micros() - benchT0_) * 1e-6f, n = (float)std::max<uint32_t>(1, perf.frames - benchF0_);
      bench_[benchAt_] = {kBenchCount(benchAt_), world.nActors - 1, n / maxF2(sec, .1f), benchSum_[0] / n, benchWorst_, benchSum_[1] / n, benchSum_[2] / n, 100 * (float)(perf.late - benchL0_) / n, m.fastMin, m.bigFree};
    }
    if (++benchAt_ >= 6) {
      ncsv_ = (uint32_t)snprintf(csv_, kCsvRoom, "NPC;activos;fps;trabajo ms;peor ms;ia ms;logica ms;imagenes tardias %%;RAM minima;PSRAM libre\n");
      for (const BenchRow& r : bench_) ncsv_ += (uint32_t)snprintf(csv_ + ncsv_, 160, "%d;%d;%.1f;%.1f;%.1f;%.2f;%.1f;%.1f;%lu;%lu\n", r.npcs, r.active, (double)r.fps, (double)r.busy, (double)r.worst, (double)r.ai, (double)r.logic, (double)r.late, (unsigned long)r.fastMin, (unsigned long)r.bigFree);
      if (!host->write("medicion.csv", csv_, ncsv_)) toast("No se ha podido guardar medicion.csv");
      ncsv_ = 0;
      return;
    }
    Rules r;
    r.npcs = (int16_t)kBenchCount(benchAt_), r.operators = (int16_t)(r.npcs * 45 / 100), r.seed = 4, r.district = 0;
    Loadout none{};
    world.start(r, none, {}), world.attract = true, benchT_ = 0;
  }
  if (benchT_ - dt <= kBenchWarm) benchF0_ = perf.frames, benchL0_ = perf.late, benchT0_ = host->micros(), benchWorst_ = benchSum_[0] = benchSum_[1] = benchSum_[2] = 0;
  else benchWorst_ = maxF2(benchWorst_, perf.last), benchSum_[0] += perf.busy(), benchSum_[1] += world.cost(), benchSum_[2] += perf.ms[0];
  const float a = benchT_ * .44f;  // una vuelta por el parque central mirando alrededor
  cam_.eye = {880 + 22 * sinF(a), 0, 1090 + 22 * cosF(a)}, cam_.eye.y = city->terrain(cam_.eye.x, cam_.eye.z) + 2;
  cam_.at = cam_.eye + V3{sinF(a * 1.3f), .06f, cosF(a * 1.3f)} * 10, cam_.fovY = 54, cam_.zNear = .3f, cam_.zFar = 640;
  static const Pad none;
  world.lead(dt, none, 0, 0, cam_.eye, {0, 0, 1});
  audio.listener(cam_.eye, a, false), audio.music(MUS_FIGHT);
}
}  // namespace nr
