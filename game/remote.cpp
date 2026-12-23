#include "game/remote.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gp4/pack.h"
namespace gp4 {
static constexpr int kOut = 40000, kPx = 320 * 180, kBig = 12000;
static const char* const kScreen[] = {"Launcher", "Install", "Loading", "Intro", "Main", "Play", "Pause", "Slots", "Options", "Graphics", "Keys", "Credits", "Map", "Shop", "Phone", "Confirm", "Lost", "Stats", "Fatal", "Board", "Bench", "Busted"};
bool Remote::begin(Game* g, Controls* c, Write w) {
  out_ = (char*)bigAlloc(kOut), img_ = (uint16_t*)bigAlloc(kPx * 2);
  big_ = (char*)bigAlloc(kBig);
  if (!out_ || !img_ || !big_) return false;
  g_ = g, c_ = c, w_ = w;
  return true;
}

// ---- Tarea del cable --------------------------------------------------------------------
void Remote::feed(const char* s, int n) {
  for (; n > 0; ++s, --n) {
    if (*s == '\r') continue;
    if (*s != '\n') {
      if (nin_ < (int)sizeof in_ - 1) in_[nin_++] = *s;
      continue;
    }
    in_[nin_] = 0;
    if (nin_ && st_.load(std::memory_order_acquire) == Idle) {
      memcpy(cmd_, in_, sizeof cmd_);
      st_.store(Ready, std::memory_order_release);
    } else if (nin_) {
      char b[48];
      w_(b, snprintf(b, sizeof b, "\n@%d error ocupada\n", atoi(in_)));
    }
    nin_ = 0;
  }
}
bool Remote::send() {
  if (st_.load(std::memory_order_acquire) != Reply) return false;
  if (haveImg_) {
    static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const uint8_t* p = (const uint8_t*)img_;
    constexpr int kRow = 240;
    char b[24 + kRow / 3 * 4];
    for (int i = 0; i < kPx * 2 / kRow; ++i, p += kRow) {
      int n = snprintf(b, 24, "\n@%d# %d ", id_, i);
      for (int k = 0; k < kRow; k += 3) {
        const uint32_t v = (uint32_t)p[k] << 16 | (uint32_t)p[k + 1] << 8 | p[k + 2];
        b[n++] = A[v >> 18], b[n++] = A[v >> 12 & 63], b[n++] = A[v >> 6 & 63], b[n++] = A[v & 63];
      }
      w_(b, n);
    }
  }
  // Linea a linea: entre dos se puede colar un mensaje de otra tarea, pero nunca en medio de una.
  for (int i = 0; i < nout_;) {
    int k = i + 1;
    while (k < nout_ && out_[k - 1] != '\n') ++k;
    w_(out_ + i, k - i);
    i = k;
  }
  haveImg_ = false;
  st_.store(Idle, std::memory_order_release);
  return true;
}

// ---- Hilo del juego ---------------------------------------------------------------------
void Remote::line(const char* f, ...) {
  if (nout_ > kOut - 400) return;
  nout_ += snprintf(out_ + nout_, 24, "\n@%d| ", id_);
  va_list a;
  va_start(a, f);
  const int n = vsnprintf(out_ + nout_, 340, f, a);
  va_end(a);
  nout_ += n < 339 ? n : 339;
  out_[nout_++] = '\n';
}
void Remote::reply(bool ok, const char* f, ...) {
  nout_ += snprintf(out_ + nout_, 24, "\n@%d %s ", id_, ok ? "ok" : "error");
  va_list a;
  va_start(a, f);
  const int n = vsnprintf(out_ + nout_, 200, f, a);
  va_end(a);
  nout_ += n < 199 ? n : 199;
  out_[nout_++] = '\n';
  wait_ = None;
  st_.store(Reply, std::memory_order_release);
}
void Remote::press(const uint8_t* k, int n) {
  uint8_t mod = 0, keys[6] = {};
  int j = 0;
  for (int i = 0; i < n; ++i)
    if (k[i] >= 0xE0 && k[i] < 0xE8) mod |= (uint8_t)(1 << (k[i] - 0xE0));
    else if (k[i] && j < 6) keys[j++] = k[i];
  c_->keyboardReport(mod, keys);
}
void Remote::stat() {
  Game& g = *g_;
  const PerfMonitor& p = g.perf;
  const MemoryInfo m = g.plat->memory();
  auto ms = [&](Phase k) { return (double)p.avg[(int)k] / 1000; };
  line("version=%s", g.plat->version());
  line("pantalla=%s", kScreen[(int)g.screen]);
  line("fps=%.2f", (double)p.fps);
  line("ms_logica=%.2f", ms(Phase::Logic)), line("ms_preparar=%.2f", ms(Phase::Prepare)), line("ms_geometria=%.2f", ms(Phase::Geometry));
  line("ms_relleno=%.2f", ms(Phase::Raster)), line("ms_menus=%.2f", ms(Phase::Overlay)), line("ms_espera=%.2f", ms(Phase::Present));
  line("ms_total=%.2f", ms(Phase::Total)), line("ms_pico=%.2f", p.peak[(int)Phase::Total] / 1000.0);
  line("imagenes=%lu", (unsigned long)p.frames), line("perdidas=%lu", (unsigned long)p.lost);
  line("detalle=%.2f", (double)g.lod.value), line("triangulos=%d", g.gfx()->stats().trisOut);
  line("interna_libre=%lu", (unsigned long)m.fastFree), line("interna_minima=%lu", (unsigned long)m.fastMin);
  line("psram_libre=%lu", (unsigned long)m.bigFree), line("psram_minima=%lu", (unsigned long)m.bigMin);
  line("unidad=%d", g.plat->usb()->present()), line("contenido=%s", g.content.prog.text);
  line("musica_cortes=%lu", (unsigned long)g.audio.stats.underruns.load());
  line("guardado=%s", g.saves.busy() ? "en marcha" : g.saves.lastOk() ? "bien" : "fallo");
  if (const char* c = g.plat->crash()) line("error_anterior=%s", c);
  if (const char* n = g.plat->driveNote()) line("aviso_unidad=%s", n);
  if (g.playing) {
    const V3 q = g.s->where();
    line("posicion=%.1f %.1f %.1f", (double)q.x, (double)q.y, (double)q.z);
    line("hora=%.2f", (double)g.s->weather.hour()), line("conduciendo=%d", g.s->player.driving());
    const CrimeSystem& c = g.s->crime;
    line("estrellas=%d", c.wanted.stars()), line("patrullas=%d", c.police.stats.units), line("agentes=%d", c.police.stats.officers), line("detenciones=%d", c.stats.arrests);
  }
  if (ran_ > 0) {
    line("auto_queda=%.0f", (double)fmaxf(auto_, 0)), line("auto_hecho=%.0f", (double)ran_), line("auto_viajes=%d", trips_), line("auto_gruas=%d", calls_);
    line("auto_imagenes=%lu", (unsigned long)(p.frames - frames0_)), line("auto_perdidas=%lu", (unsigned long)(p.lost - lost0_));
    static const char* const F[] = {"logica", "preparar", "geometria", "relleno", "menus"};
    if (const uint32_t n = p.lost - lost0_)  // de que se componen las imagenes tardias, en ms
      for (int i = 0; i < 5; ++i) line("tarde_%s=%.2f", F[i], (double)(p.late[i] - late0_[i]) / 1000 / n);
    line("auto_fps_min=%.2f", (double)minFps_), line("auto_peor_ms=%.2f", worst_ / 1000.0);
  }
}
void Remote::run(float) {
  char c[24] = "", a[5][32] = {};
  nout_ = 0, wantImg_ = haveImg_ = false;
  id_ = 0;
  const int n = sscanf(cmd_, "%d %23s %31s %31s %31s %31s %31s", &id_, c, a[0], a[1], a[2], a[3], a[4]) - 2;
  Game& g = *g_;
  auto is = [&](const char* s) { return !strcmp(c, s); };
  auto f = [&](int i) { return i < n ? strtof(a[i], nullptr) : 0.f; };
  const bool world = g.playing && g.s && !g.s->moving();
  if (n < 0) return reply(false, "formato: ID ORDEN argumentos");
  if (is("hola")) return reply(true, "GTA Retro P4 %s", g.plat->version());
  if (is("estado")) return stat(), reply(true, "%s", kScreen[(int)g.screen]);
  if (is("placa") || is("memoria")) {
    is("placa") ? g.plat->diagnose(big_, kBig) : g.plat->inspect(big_, kBig);
    for (char *p = big_, *q; *p; p = q) {
      q = p + strcspn(p, "\n");
      if (*q) *q++ = 0;
      line("%s", p);
    }
    return reply(true, "%s", c);
  }
  if (is("tecla")) {  // tecla 1A+E1 [ms]   codigos USB HID en hexadecimal
    uint8_t k[7] = {};
    int m = 0;
    for (char* p = a[0]; *p && m < 7;) {
      k[m++] = (uint8_t)strtoul(p, &p, 16);
      if (*p && *p++ != '+') return reply(false, "tecla: codigos en hexadecimal unidos con +");
    }
    press(k, m);
    wait_ = Key, t_ = fmaxf(f(1) / 1000, .07f);
    return;
  }
  if (is("raton")) return c_->mouseReport((uint8_t)f(3), (int)f(0), (int)f(1), (int)f(2)), reply(true, "raton");
  if (is("toque")) {
    c_->touch(f(0), f(1), true);
    wait_ = Touch, t_ = .1f;
    return;
  }
  if (is("foto")) return (void)(wantImg_ = true, wait_ = Image);
  if (is("sonido")) return g.audio.test(), reply(true, "un segundo de tono");
  if (is("usb")) {
    if (!g.plat->usb()->present()) return reply(false, "no hay unidad");
    if (!g.queue->idle() || !g.needText()) return reply(false, "ocupada");
    g.speed_ = -1, g.queue->post(Game::doSpeed, &g);
    return (void)(wait_ = Speed, t_ = 60);
  }
  if (is("cargar")) {
    if (g.loaded_) return reply(true, "ya estaba");
    if (g.screen != Screen::Launcher || g.content.state() != Content::State::Ready) return reply(false, "%s", g.content.prog.text);
    return g.startLoading(), reply(true, "cargando");
  }
  if (is("medir")) {
    if (g.screen == Screen::Bench) return reply(false, "ya esta midiendo");
    if (!g.loaded_ && g.content.state() != Content::State::Ready) return reply(false, "%s", g.content.prog.text);
    auto_ = 0, g.textLen_ = 0;
    return g.startBench(), reply(true, "midiendo");
  }
  if (is("medida")) {
    if (g.screen == Screen::Bench && !g.bench_.done()) return reply(false, "midiendo");
    if (!g.text_ || !g.textLen_) return reply(false, "sin medida");
    for (const char *p = g.text_, *e = p + g.textLen_; p < e;) {
      const int k = (int)strcspn(p, "\r\n");
      line("%.*s", k, p);
      p += k;
      p += strspn(p, "\r") ? 1 : 0;
      if (p < e && *p == '\n') ++p;
    }
    return reply(true, "archivo: %s", g.reportState_ == 2 ? "guardado" : g.reportState_ == 3 ? "fallo" : "guardando");
  }
  if (is("reinicio")) return auto_ = 0, restart_ = true, reply(true, "reiniciando");
  if (is("modo_usb")) return g.cfg.usbMode = f(0) != 0, g.saveSettings(), restart_ = true, reply(true, "reiniciando");
  if (!g.loaded_) return reply(false, "el juego no esta cargado");
  if (is("nueva")) return auto_ = 0, g.newGame(), reply(true, "partida nueva");
  if (is("abrir")) return auto_ = 0, g.loadSlot((int)f(0)) ? reply(true, "partida %d", (int)f(0)) : reply(false, "ranura vacia");
  if (!world) return reply(false, "no hay partida en marcha");
  if (is("guardar")) {
    if (!g.saveSlot((int)f(0), true)) return reply(false, "no se puede guardar ahora");
    return (void)(wait_ = Save, t_ = 15);
  }
  if (is("ir")) {  // ir X Z [grados]
    V3 p{f(0), 0, f(1)};
    float q, l;
    const int e = g.s->world->nearestEdge(p.x, p.z, 200, &q, &l);
    if (e >= 0) p.y = g.s->world->along(e, q, 0).y + 1;
    g.s->go(Session::Go::Place, -1, p, f(2) * PI / 180);
    return (void)(wait_ = Place, t_ = 20);
  }
  if (is("hora")) return g.s->weather.setHour(f(0)), reply(true, "hora %.1f", (double)f(0));
  if (is("clima")) return g.s->weather.setSky((Sky)((int)f(0) & 7)), g.s->weather.snap(), reply(true, "clima %d", (int)f(0));
  if (is("buscado")) {  // buscado ESTRELLAS [fijo]   con "fijo" se mantienen: prueba de aguante de las persecuciones
    const int k = (int)f(0) < 0 ? 0 : (int)f(0) > Wanted::kMax ? Wanted::kMax : (int)f(0);
    hunt_ = n > 1 ? k : 0;
    k ? g.s->crime.wanted.set(k, g.s->player.pos()) : g.s->crime.clear();
    return reply(true, "%d estrellas", k);
  }
  if (is("conducir")) {  // conducir MINUTOS   0 = parar
    auto_ = f(0) * 60, step_ = 0, ran_ = 0, trips_ = calls_ = turn_ = 0, minFps_ = 999, worst_ = 0, spin_ = 0;
    frames0_ = g.perf.frames, lost0_ = g.perf.lost;
    memcpy(late0_, g.perf.late, sizeof late0_);
    g.s->gps.clear();
    if (auto_ <= 0) press(nullptr, 0);
    return reply(true, "conduccion automatica: %.0f minutos", (double)f(0));
  }
  reply(false, "orden desconocida: %s", c);
}
// Un conductor automatico recorre la ciudad: la prueba de aguante con todo funcionando a la vez.
void Remote::drive(float dt) {
  Game& g = *g_;
  Session& s = *g.s;
  if (g.screen == Screen::Busted) {  // detenido en plena prueba: sigue
    const uint8_t enter = 0x28;
    press(&enter, (g.perf.frames >> 3) & 1);
    return;
  }
  if (g.screen != Screen::Play || !g.playing || s.moving()) return;  // pausa, unidad desconectada...
  auto_ -= dt, ran_ += dt;
  if (hunt_) {
    if (s.crime.wanted.stars() < hunt_) s.crime.wanted.set(hunt_, s.player.pos());
    s.player.health = 100;
    if (s.player.driving()) s.cars[s.player.car()].health = fmaxf(60, s.cars[s.player.car()].health);
  }
  if (ran_ > 3) {
    if (g.perf.fps > 0) minFps_ = fminf(minFps_, g.perf.fps);
    if (g.perf.last[(int)Phase::Total] > worst_) worst_ = g.perf.last[(int)Phase::Total];
  }
  if (auto_ <= 0) return press(nullptr, 0);
  const uint8_t* K = g.cfg.key;
  if (!s.player.driving() || s.cars[s.player.car()].health < 1) {
    if ((step_ -= dt) > 0) return;
    if (s.player.driving() || turn_ == 1) {  // sube al coche recien traido, o baja del averiado
      press(&K[A_VEHICLE], 1);
      turn_ = 2, step_ = .1f;
    } else if (turn_ == 2) {
      press(nullptr, 0);
      turn_ = 0, step_ = 4;
    } else {
      const int c = s.deliver((CarKind)(rng_.u() % 4), (int)(rng_.u() % 8), 100, 1);
      if (c >= 0) s.player.place(s.cars.door(c), s.cars[c].yaw), turn_ = 1;
      step_ = .6f;
    }
    return;
  }
  Vehicle& c = s.cars[s.player.car()];
  c.fuel = 1;
  turn_ = 0;
  step_ -= dt;
  bool there = step_ <= 0;
  if (!there) there = ap_.drive(s, keys_, dt, 14, 17);
  if (there) {
    if (step_ > 0) ++trips_;
    const WPoi& p = s.poi((int)(rng_.u() % (uint32_t)s.world->npoi));
    s.gps.set({p.x, p.y, p.z}, "destino");
    step_ = 240;  // si no llega en 4 minutos, a otro sitio
  }
  uint8_t k[7];
  int n = 0;
  for (Action a : {A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_BRAKE})
    if (keys_.on(a)) k[n++] = K[a];
  if (s.player.stuck > 14 && !(g.perf.frames & 1)) k[n++] = K[A_USE], ++calls_, s.player.stuck = 6;
  press(k, n);
  if ((spin_ += dt) > 20) {  // cada 20 s, una vuelta completa de camara en 2 s
    c_->mouseReport(0, (int)(dt * 1400), 0, 0);
    if (spin_ > 22) spin_ = 0;
  }
}
void Remote::before(float dt) {
  if (!g_) return;
  Game& g = *g_;
  const int st = st_.load(std::memory_order_acquire);
  if (st == Idle && restart_) restart_ = false, g.plat->restart();
  if (st == Ready) {
    st_.store(Running, std::memory_order_relaxed);
    run(dt);
  } else if (st == Running) {
    t_ -= dt;
    if (wait_ == Key && t_ <= 0) press(nullptr, 0), reply(true, "%s", kScreen[(int)g.screen]);
    else if (wait_ == Touch && t_ <= 0) c_->touch(-1, -1, false), reply(true, "%s", kScreen[(int)g.screen]);
    else if (wait_ == Save && !g.saves.busy()) g.saves.lastOk() ? reply(true, "guardada") : reply(false, "no se pudo guardar");
    else if (wait_ == Place && !g.s->moving()) reply(true, "en el sitio");
    else if (wait_ == Speed && g.speed_ != -1) {
      const int v = g.speed_;
      if (v > 0) line("kb_por_s=%d", v), line("ms_32k=%.2f", (double)g.seekMs_.load()), line("ms_32k_peor=%.2f", (double)g.seekMax_.load());
      reply(v > 0, v > 0 ? "medido" : "no se pudo leer");
    } else if (wait_ != Image && wait_ != Key && wait_ != Touch && t_ <= 0)
      reply(false, "tarda demasiado");
  }
  if (auto_ > 0) drive(dt);
}
void Remote::after() {
  if (!g_ || !wantImg_ || st_.load(std::memory_order_acquire) != Running) return;
  memcpy(img_, g_->pixels(), kPx * 2);
  wantImg_ = false, haveImg_ = true;
  reply(true, "320 180 %08lX", (unsigned long)crc32(img_, kPx * 2));
}
}  // namespace gp4
