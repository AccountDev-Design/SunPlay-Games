// Pruebas automaticas de LUMBRE en el PC. Cada grupo es independiente: se pueden lanzar a la vez (sim/probar.sh).
//   pruebas DATOS CARPETA [grupo...]      sin grupos: todos
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <thread>
#include <vector>
#include "sim/pc_host.h"
#include "sim/robot.h"
using namespace lb;
static int bad = 0, done_ = 0;
static bool ok(bool c, const char* f, ...) {
  char t[400];
  va_list v;
  va_start(v, f), vsnprintf(t, sizeof t, f, v), va_end(v);
  printf("  %s %s\n", c ? "ok   " : "FALLO", t), bad += !c, ++done_;
  return c;
}
// Unidad USB lenta: cada lectura ocupa la tarea de fondo lo que tardaria a `rate` bytes por segundo, mas 4 ms de espera
struct SlowHost : PcHost {
  float rate = 0;
  uint64_t busy = 0;
  std::atomic<uint32_t> reads{0}, bytes{0};
  bool read(bool s, const char* p, uint32_t o, void* d, uint32_t n) override { ++reads, bytes += n; if (rate > 0) busy = std::max(busy, clock.load()) + 4000 + (uint64_t)((float)n / rate * 1e6f); return PcHost::read(s, p, o, d, n); }
};
static SlowHost pc;
struct Bench {                                       // el juego con su reloj, sin consola
  std::unique_ptr<Game> gp = std::make_unique<Game>();
  Game& g = *gp;
  Robot bot{g};
  bool draw = false, play = false, sound = true, tasks = true;   // tasks: la tarea de fondo se hace aqui mismo
  float owed = 0;
  int peak = 0;
  std::function<void()> each;
  Bench() { if (pc.clock < 1000000) pc.clock = 1000000; if (!g.begin()) printf("sin memoria\n"), exit(2); while (g.screen == Screen::Load) frame(); if (g.screen == Screen::Error) printf("%s\n", g.error), exit(2); }
  void frame() {
    if (play) bot.step();
    g.update(kFrame);
    if (draw && g.scene()) { Gfx& G = g.sc.gfx(); G.geometry(0), G.geometry(1), G.raster(0); }
    if (draw) g.overlay();
    for (int k = 0; k < 8 && tasks; ++k) if (pc.rate > 0 && pc.busy > pc.clock) break; else if (!g.background()) break;
    pc.clock += 33333;
    if (sound) { static int16_t b[256]; owed += kAudioRate / 30.f; while (owed >= 128) { g.audio.mix(b, 128), owed -= 128; for (int16_t x : b) peak = std::max(peak, abs(x)); } }
    if (each) each();
  }
  void run(float s) { for (int i = 0, n = std::max(1, (int)(s * 30 + .5f)); i < n; ++i) frame(); }
  bool until(const std::function<bool()>& f, float s) { for (int i = 0; i < (int)(s * 30); ++i) { if (f()) return true; frame(); } return f(); }
  void at(int ep, int pt) { g.prog = Progress{}, g.prog.unlocked = 6, g.prog.torch = ep > 1, g.prog.spares = 2, g.prog.flares = 2, g.prog.canName = ep > 2 || (ep == 2 && pt > 3), g.loadPoint(ep - 1, pt, pt == 0); frame(); }
  void tap(uint8_t k) { g.input.key(k, true, pc.micros()), g.input.key(k, false, pc.micros()), frame(); }
  Person& me() { return g.cast.me(); }
  // Zona tranquila y despejada para probar movimiento: sin guion
  void calm(const char* where, int ep = 3) { at(ep, 1); g.script.reset(), g.script.stage.fade = g.script.stage.fadeTo = 0; for (Person& q : g.cast.who) if (&q != &me()) q.on = false; for (FoeInst& f : g.cast.foes) f.on = false; const Place* p = world->place(where); g.cast.warp(me(), {p->x, p->y, p->z}, p->yaw); g.cast.camYaw = p->yaw; until([&] { return world->ready(me().p, 20); }, 20); run(1); }
};
static bool fin(V3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
static const char* sane(Game& g) {                   // lo que tiene que cumplirse siempre
  static char t[200];
  for (const Person& q : g.cast.who) if (q.on) {
    if (!fin(q.p) || !std::isfinite(q.yaw)) return snprintf(t, sizeof t, "%s con numeros rotos", kCast[q.who].id), t;
    if (!q.hidden && q.p.y < world->terrain(q.p.x, q.p.z) - 9) return snprintf(t, sizeof t, "%s bajo tierra en %.1f %.1f %.1f", kCast[q.who].id, (double)q.p.x, (double)q.p.y, (double)q.p.z), t;
  }
  for (const FoeInst& f : g.cast.foes) if (f.on && (!fin(f.p) || !std::isfinite(f.yaw))) return "entidad con numeros rotos";
  if (!fin(g.cast.camEye) || !std::isfinite(g.cast.calm) || g.cast.calm > 100.01f || g.cast.pack.battery < -.01f || g.cast.pack.battery > 100.01f || g.cast.pack.spares < 0 || g.cast.pack.flares < 0) return "camara, temple o pilas fuera de sitio";
  if (g.script.errors) return "el guion nombra algo que no existe";
  return nullptr;
}
static std::vector<uint8_t> get(const std::string& p) { std::vector<uint8_t> d; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END), d.resize((size_t)ftell(f)), fseek(f, 0, SEEK_SET); if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); fclose(f); } return d; }
static void put(const std::string& p, const std::vector<uint8_t>& d) { FILE* f = fopen(p.c_str(), "wb"); fwrite(d.data(), 1, d.size(), f), fclose(f); }

// ---- Grupos -------------------------------------------------------------------------------------------------------------------
static void recursos() {
  const std::string app = pc.app, tmp = pc.save + "/rec";
  std::filesystem::create_directories(tmp);
  uint32_t n = 0;
  std::vector<uint8_t> z = get(app + "/../paquete/comun.gp4");      // lo deja construir.sh
  if (z.empty()) z = get(app + "/comun.lbz");
  if (ok(z.size() > 1000 && !memcmp(z.data(), "LBZ1", 4), "hay un recurso comprimido que probar")) {
    pc.app = tmp, put(tmp + "/x", z);
    uint8_t* p = loadFile("x", n);
    const auto raw = get(app + "/comun.gp4");
    ok(p && n == raw.size() && !memcmp(p, raw.data(), n), "descomprimido, es identico al original (%u bytes)", n);
    free(p);
    int caught = 0;
    for (int k = 0; k < 40; ++k) { auto q = z; q[12 + (size_t)k * (q.size() - 13) / 40] ^= 0x10, put(tmp + "/x", q); caught += loadFile("x", n) == nullptr; }
    ok(caught == 40, "un bit cambiado en 40 sitios: se detectan los 40 (%d)", caught);
    caught = 0;
    for (int k = 1; k < 20; ++k) { auto q = z; q.resize(z.size() * (size_t)k / 20), put(tmp + "/x", q); caught += loadFile("x", n) == nullptr; }
    ok(caught == 19, "archivo cortado a medias: siempre se detecta (%d de 19)", caught);
    pc.app = app;
  }
  Bench b;
  // Todos los sectores se leen; uno danado no tira el juego
  int good = 0, seen = 0;
  for (int s = 0; s < kSectors; ++s) { const V3 p{((float)(s % kSec) + .5f) * kSecM, 0, ((float)(s / kSec) + .5f) * kSecM}; world->focus(p, p, 8); for (int k = 0; k < 40 && !world->sector(s); ++k) world->tick(), world->stream(); ++seen, good += world->sector(s) != nullptr; }
  ok(good == seen, "los %d sectores del valle se leen y se comprueban (%d)", seen, good);
  // Guiones: cada orden dentro de su sitio y ningun nombre sin definir
  int scenes = 0;
  for (int e = 0; e < kEpisodes; ++e) { const char* er = b.g.script.load(e); ok(!er, "episodio %d: %s", e + 1, er ? er : b.g.script.epTitle(e)); scenes += (int)b.g.script.eh_->nscene; }
  ok(b.g.script.docs == 20 && b.g.script.names == 24, "%d escenas, %d documentos y %d nombres", scenes, b.g.script.docs, b.g.script.names);
  // Todo lo escrito tiene letra que lo pinte
  std::set<unsigned> odd;
  uint16_t none[5] = {};
  glyph(0x2603, none);
  auto check = [&](const char* s) { for (const uint8_t* p = (const uint8_t*)s; *p;) { unsigned c = *p++; if (c >= 0xE0) c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63), p += 2; else if (c >= 0xC0) c = (c & 31) << 6 | (*p++ & 63); uint16_t w[5] = {}; glyph(c, w); if (c > 32 && !memcmp(w, none, sizeof w)) odd.insert(c); } };
  for (int i = 0; i < b.g.script.docs; ++i) check(b.g.script.docTitle(i)), check(b.g.script.docText(i));
  for (int e = 0; e < kEpisodes; ++e) { b.g.script.load(e); const EpHead* h = b.g.script.eh_; const char* t = (const char*)b.g.script.ep_ + h->oText; for (uint32_t o = 0; o < h->ntext; o += (uint32_t)strlen(t + o) + 1) check(t + o); }
  odd.erase('?');
  for (unsigned c : odd) printf("    sin dibujo: U+%04X\n", c);
  ok(odd.empty(), "todas las letras de los textos tienen dibujo (faltan %d)", (int)odd.size());
}
static void guardado() {
  Progress a, b, r;
  a.episode = 1, a.point = 2, a.names = 7, snprintf(a.where, sizeof a.where, "antes"), b = a, b.point = 3, b.names = 15, snprintf(b.where, sizeof b.where, "despues");
  ok(saveProgress(a) && loadProgress(r) && !memcmp(&a, &r, sizeof a), "guardar y leer: identico");
  // Corte de corriente en cada operacion de disco
  int cuts = 0, was = 0, now = 0, lost = 0;
  for (int k = 0; k < 40; ++k) {
    pc.revive(), saveProgress(a), saveProgress(a);
    pc.cutAt = k;
    const bool said = saveProgress(b);
    const bool cut = pc.ops() > k;
    pc.revive();
    Progress q;
    if (!loadProgress(q)) ++lost; else if (!memcmp(&q, &a, sizeof a)) ++was, lost += said; else if (!memcmp(&q, &b, sizeof b)) ++now; else ++lost;
    if (!cut) break;
    ++cuts;
  }
  ok(!lost && cuts >= 4, "corte en cada una de las %d operaciones: siempre queda la partida nueva (%d) o la anterior (%d); perdidas %d", cuts, now, was, lost);
  // Dos cortes seguidos
  lost = 0;
  int pairs = 0;
  for (int k = 0; k < cuts; ++k) for (int j = 0; j < cuts; ++j) { pc.revive(), saveProgress(a), saveProgress(a), pc.cutAt = k, saveProgress(b), pc.revive(), pc.cutAt = j, saveProgress(b), pc.revive(); Progress q; ++pairs; lost += !loadProgress(q) || (memcmp(&q, &a, sizeof a) && memcmp(&q, &b, sizeof b)); }
  ok(!lost, "dos cortes seguidos, %d combinaciones: ninguna partida perdida", pairs);
  // Archivos danados
  saveProgress(a), saveProgress(b);
  auto f = get(pc.save + "/partida0.sav");
  int caught = 0, n = 0;
  for (size_t i = 0; i < f.size(); i += 7) { auto q = f; q[i] ^= 0x41, put(pc.save + "/partida0.sav", q); Progress x; const bool got = loadProgress(x); ++n, caught += got && (!memcmp(&x, &a, sizeof a) || !memcmp(&x, &b, sizeof b)); }
  ok(caught == n, "un byte cambiado en %d sitios: se usa la copia (%d)", n, caught);
  put(pc.save + "/partida0.sav", f);
  Settings s;
  s.defaults(), s.binds.sensitivity = 31, s.crisp = 1;
  ok(s.save(), "ajustes guardados");
  Settings t;
  ok(t.load() && t.binds.sensitivity == 31 && t.crisp == 1, "ajustes leidos");
  // Jugando: sin unidad, el punto de control se reintenta y acaba guardado
  safeErase("partida0");
  Bench g;
  g.play = true;
  g.at(1, 0);
  g.until([&] { return g.g.prog.point >= 1; }, 60), g.run(2);
  Progress x;
  const bool got = loadProgress(x);
  ok(got && x.point == 1, "al llegar a un punto de control se guarda solo (punto %d)", x.point);
  pc.unplugged = true, g.g.driveLost(true);
  g.g.script.stage.savePoint = 2, g.g.script.stage.saveText = "Prueba";
  g.play = false, g.run(3);
  const bool warned = g.g.saveFailed;
  pc.unplugged = false, g.g.driveLost(false), g.run(8);
  const bool again = loadProgress(x);
  ok(warned && again && x.point == 2 && !g.g.saveFailed, "sin unidad avisa; al volver, guarda sin perder nada (punto %d)", x.point);
  ok(g.g.saveNow() == 1, "el boton Guardar de SunPlay OS funciona a mitad de un tramo");
  Bench h;
  ok(h.g.hasSave && h.g.resume() && h.g.prog.point == 2 && h.g.script.episode == 0, "al volver a abrir el juego, Continuar sigue en el punto guardado");
  h.run(3);
  ok(h.g.screen == Screen::Play && !sane(h.g), "y se puede jugar");
}
static void mandos() {
  Bench b;
  b.calm("plaza");
  Input& in = b.g.input;
  const Binds& k = b.g.settings.binds;
  auto K = [&](Action a) { return k.key[(int)a][0]; };
  // Las tres cosas a la vez: teclas, raton y lectura continua de la unidad
  pc.rate = 1e6f;
  world->focus({900, 0, 900}, {900, 0, 900}, 200);
  const V3 p0 = b.me().p;
  const float y0 = b.g.cast.camYaw;
  int stalls = 0;
  in.key(K(Action::Forward), true, pc.micros()), in.key(K(Action::Run), true, pc.micros());
  for (int i = 0; i < 60; ++i) { in.move(12, 0, pc.micros()); const float y = b.g.cast.camYaw; const V3 p = b.me().p; b.frame(); stalls += i > 6 && (b.g.cast.camYaw == y || dist2(p, b.me().p) < 1e-6f); }
  ok(stalls == 0, "W + Mayus + raton mientras se lee la unidad a 1 MB/s: en 2 s ninguna imagen sin responder (%d)", stalls);
  ok(dist2(p0, b.me().p) > 4 && fabsf(wrap(b.g.cast.camYaw - y0)) > .5f, "avanza %.1f m y gira %.0f grados a la vez", (double)sqrtf(dist2(p0, b.me().p)), (double)(fabsf(wrap(b.g.cast.camYaw - y0)) * 57.3f));
  // Desconectar el teclado con teclas pulsadas
  in.devices(false, true), b.run(.8f);
  V3 p = b.me().p;
  b.run(.5f);
  ok(dist2(p, b.me().p) < 1e-4f, "teclado fuera con W pulsada: se para, no queda pegada");
  const float y1 = b.g.cast.camYaw;
  in.move(200, 0, pc.micros()), b.frame();
  ok(b.g.cast.camYaw != y1, "el raton sigue vivo sin teclado");
  in.devices(true, true), b.run(.2f);
  in.key(K(Action::Forward), true, pc.micros()), p = b.me().p, b.run(.5f);
  ok(dist2(p, b.me().p) > .01f, "teclado de vuelta: funciona sin reiniciar");
  in.devices(true, false);
  p = b.me().p, b.run(.3f);
  ok(dist2(p, b.me().p) > .01f && in.down(K(Action::Forward)), "raton fuera: las teclas del teclado no se sueltan");
  in.key(K(Action::Forward), false, pc.micros()), in.devices(true, true), b.run(1);
  // Diez reconexiones al azar con todo pulsado
  int stuck = 0;
  for (int i = 0; i < 10; ++i) { for (int a = 0; a < 8; ++a) in.key(K((Action)a), true, pc.micros()); in.button(0, true, pc.micros()), in.button(1, true, pc.micros()), b.frame(), in.devices(i & 1, i & 2), b.frame(), in.devices(true, true), b.frame(); if (i & 1) in.devices(false, false), in.devices(true, true); else in.releaseAll(); for (uint32_t w : in.down_) stuck += __builtin_popcount(w); }
  ok(stuck == 0, "diez desconexiones con todo pulsado: ninguna tecla pegada (%d)", stuck);
  b.run(1);
  // Un toque mas corto que una imagen cuenta
  int toggles = 0;
  b.g.cast.pack.torch = true, b.g.cast.pack.battery = 100;
  for (int i = 0; i < 20; ++i) { const bool l = b.g.cast.lit; b.tap(K(Action::Torch)), b.run(.3f), toggles += l != b.g.cast.lit; }
  ok(toggles == 20, "20 toques de linterna mas cortos que una imagen: cuentan los 20 (%d)", toggles);
  // El raton no pierde cuentas
  b.g.cast.camYaw = 0;
  float total = 0;
  for (int i = 0; i < 50; ++i) { const float y = b.g.cast.camYaw; for (int j = 0; j < 8; ++j) in.move(-3, 0, pc.micros()); b.frame(), total += wrap(b.g.cast.camYaw - y); }
  ok(fabsf(total - 1200 * k.sensitivity * .00017f) < .02f, "1200 cuentas de raton en 400 paquetes: %.3f rad, sin perder ninguna", (double)total);
  // Reasignar
  b.g.settings.binds.key[(int)Action::Forward][0] = 4 + 'i' - 'a', b.run(.1f), p = b.me().p;
  in.key(4 + 'i' - 'a', true, pc.micros()), b.run(.6f), in.key(4 + 'i' - 'a', false, pc.micros());
  ok(dist2(p, b.me().p) > .02f, "una tecla cambiada en Controles funciona en el juego");
  // Todas las teclas a la vez, en todas las pantallas
  b.g.settings.binds.defaults();
  for (Screen s : {Screen::Title, Screen::Options, Screen::Controls, Screen::Sound, Screen::Episodes, Screen::Test, Screen::Pause, Screen::Journal}) { b.g.open(s); for (int c = 4; c < 0x68; ++c) if (c != K_ENTER && c != K_SPACE) in.key((uint8_t)c, true, pc.micros()); b.run(.3f); in.releaseAll(); b.draw = true, b.run(.1f), b.draw = false; }
  ok(!sane(b.g), "aporrear el teclado en todos los menus no rompe nada");
}
static void puntos() {
  Bench b;
  b.draw = true;
  int n = 0;
  for (int e = 1; e <= kEpisodes; ++e) {
    b.g.script.load(e - 1);
    const int pts = b.g.script.points();
    for (int i = 0; i <= pts; ++i) {
      b.at(e, i), b.run(4), ++n;
      const char* w = sane(b.g);
      if (w || b.g.screen == Screen::Error || !b.g.script.stage.goal) if (w || !b.g.script.stage.cine) ok(false, "episodio %d, punto %d: %s", e, i, w ? w : b.g.error ? b.g.error : "sin objetivo");
    }
  }
  ok(n >= 30 && !bad, "los %d comienzos (episodios y puntos de control) cargan, tienen objetivo y siguen vivos 4 s", n);
}
// Estado del mundo que deja una escena
static std::string world_(Game& g) {
  std::string t;
  char s[160];
  auto add = [&](const char* f, auto... a) { if constexpr (sizeof...(a)) snprintf(s, sizeof s, f, a...), t += s; else t += f; };
  for (uint32_t f : g.prog.flags) add("%x ", f);
  for (int16_t v : g.prog.vars) add("%d ", v);
  add("| nombres %x docs %x cosas %x pilas %d bengalas %d linterna %d | ", g.prog.names, g.prog.docs, g.prog.items, g.cast.pack.spares, g.cast.pack.flares, g.cast.pack.torch);
  for (int w = 0; w < W_COUNT; ++w) if (g.cast.find((Who)w)) add("%s ", kCast[w].id);
  add("| ");
  for (const Thing& k : g.script.thing) if (k.on) add("%x%s ", k.name, k.used ? "u" : "");
  add("| ");
  for (const Zone& z : g.script.zone) if (z.on) add("%x ", z.name);
  add("| ");
  for (int i = 0; i < world->ndoor; ++i) add("%d", world->door[i].state);
  add(" | ");
  for (int i = 0; i < world->nlamp; ++i) add("%d", world->lamp[i].on);
  add(" | cielo %d | objetivo %s | siguiente %d | punto %d", (int)g.sc.moodNow(), g.script.stage.goal ? g.script.stage.goal : "-", g.script.stage.nextEpisode, g.script.stage.savePoint);
  return t;
}
static void saltar() {   // cada cinematica, vista entera y saltada al empezar: el mundo tiene que quedar igual
  Bench b;
  b.sound = false;
  int n = 0, same = 0, moved = 0;
  for (int e = 1; e <= kEpisodes; ++e) {
    b.g.script.load(e - 1);
    std::vector<uint32_t> scenes;
    for (uint32_t i = 0; i < b.g.script.eh_->nscene; ++i) scenes.push_back(((const EpScene*)(b.g.script.ep_ + b.g.script.eh_->oScene))[i].name);
    for (uint32_t sc : scenes) {
      std::string end[2];
      V3 at[2];
      bool cine = false;
      for (int v = 0; v < 2; ++v) {
        b.g.prog = Progress{}, b.g.prog.torch = true, b.g.prog.canName = 1, b.g.script.load(e - 1), b.g.startWorld();
        const Place* p = world->place("entrada");
        Person& me = b.me();
        me.who = W_INES, me.on = true, b.g.cast.warp(me, {p->x, p->y, p->z}, 0);
        b.g.script.reset(), b.g.screen = Screen::Play, b.g.pendingSave_ = false, b.g.cast.invincible = true;
        Thread* t = b.g.script.spawn(sc);
        if (!t) break;
        for (int k = 0; k < 3; ++k) b.g.script.step(kFrame);
        if (!b.g.script.stage.cine) break;
        cine = true;
        if (v) while (b.g.script.stage.cine) { b.g.script.skip(); if (!b.g.script.canSkip()) break; }
        // Solo el guion y las personas: sin jugador que dispare zonas
        for (int k = 0; k < 30 * 150 && b.g.script.stage.cine; ++k) { if (b.g.script.stage.board.on) for (int i = 0; i < 6; ++i) b.g.script.stage.board.sw[i] = true; b.g.script.step(kFrame), b.g.cast.step({kFrame, nullptr, false}), b.g.sc.update(kFrame), world->frame(kFrame); while (b.g.background()) {} if (b.g.script.stage.readDoc >= 0) b.g.script.stage.readDoc = -1; }
        for (int k = 0; k < 90 || (k < 30 * 150 && b.g.script.stage.cine); ++k) { b.g.script.step(kFrame), b.g.cast.step({kFrame, nullptr, false}), b.g.sc.update(kFrame), world->frame(kFrame); while (b.g.background()) {} b.g.script.stage.readDoc = -1; }   // lo que venga detras
        end[v] = b.g.script.stage.cine ? "NO ACABA" : world_(b.g), at[v] = b.me().p;
      }
      if (!cine) continue;
      ++n;
      if (end[0] == end[1]) ++same; else { size_t i = 0; while (i < end[0].size() && i < end[1].size() && end[0][i] == end[1][i]) ++i; printf("    episodio %d, escena %08x: vista  ...%s\n                                  saltada ...%s\n", e, sc, end[0].substr(i > 20 ? i - 20 : 0, 120).c_str(), end[1].substr(i > 20 ? i - 20 : 0, 120).c_str()); }
      if (sqrtf(dist2(at[0], at[1])) > 3.5f) ++moved, printf("    episodio %d, escena %08x: Ines acaba a %.1f m\n", e, sc, (double)sqrtf(dist2(at[0], at[1])));
    }
  }
  ok(n >= 20 && same == n, "%d cinematicas: el mundo queda igual viendola que saltandola (%d)", n, same);
  ok(moved == 0, "y la protagonista acaba en el mismo sitio (%d distintas)", moved);
}
static void campana() {   // de principio a fin, sin parar, con el jugador automatico
  Bench b;
  b.bot.tellStuck = true, b.play = true;
  b.at(1, 0);
  int ep = 0;
  const char* w = nullptr;
  float from = b.bot.t;
  for (int f = 0; f < 30 * 60 * 60 && b.g.screen != Screen::Credits && b.g.screen != Screen::Error && !w && b.bot.t - from < 1500; ++f) { b.frame(); if (f % 30 == 0) w = sane(b.g); if (b.g.script.episode != ep) printf("    episodio %d en %.1f min\n", ep + 1, (double)(b.bot.t - from) / 60), ep = b.g.script.episode, from = b.bot.t; }
  ok(b.g.screen == Screen::Credits && !w, "la campana se termina de una vez: %.0f min de juego saltando escenas; %d escenas, %d usos, %d muertes, %d atascos%s%s", (double)b.bot.t / 60, b.bot.skipped, b.bot.talks, b.bot.deaths, b.bot.warps, w ? "; " : "", w ? w : "");
  ok(b.g.prog.finished && b.g.prog.unlocked == kEpisodes, "queda terminada y con los seis episodios abiertos");
  ok(b.bot.warps == 0, "sin atascos: ningun objetivo ha necesitado ayuda");
}
static void vista(int e) {   // un episodio entero viendo todas las escenas y buscando papeles
  Bench b;
  b.play = b.draw = true, b.bot.tellStuck = true, b.bot.skip = false, b.bot.explore = true;
  b.at(e, 0);
  const char* w = nullptr;
  int cine = 0;
  for (int f = 0; f < 30 * 60 * 40 && b.g.screen != Screen::Credits && b.g.screen != Screen::Error && !w && b.g.script.episode == e - 1; ++f) { b.frame(), cine += b.g.script.stage.cine; if (f % 30 == 0) w = sane(b.g); }
  ok(b.g.clipped() == 0, "episodio %d: ningun texto se sale de la pantalla (%d)", e, b.g.clipped());
  ok(!w && (b.g.script.episode == e || b.g.screen == Screen::Credits), "episodio %d entero sin saltar nada: %.1f min (%.1f de escenas), %d papeles, %d nombres, %d muertes, %d atascos%s%s", e, (double)b.bot.t / 60, (double)cine / 1800, __builtin_popcount(b.g.prog.docs), __builtin_popcount(b.g.prog.names), b.bot.deaths, b.bot.warps, w ? "; " : "", w ? w : "");
}
static void pies() {   // el pie apoyado no patina
  Bench b;
  b.calm("carretera");
  struct Foot { V3 p, toe, heel; bool down = false; } last[2];
  auto walk = [&](const char* name, std::initializer_list<Action> keys, float turn, float limit) {
    for (Action a : keys) b.g.input.key(b.g.settings.binds.key[(int)a][0], true, pc.micros());
    b.run(1);
    float worst = 0, sum = 0;
    int n = 0;
    last[0].down = last[1].down = false;
    for (int i = 0; i < 90; ++i) {
      if (turn != 0) b.g.input.move((int)turn, 0, pc.micros());
      b.frame();
      const Rig& r = b.me().rig;
      const Person& q = b.me();
      const float scale = kCast[q.who].height / kHumanHeight;
      Pose pose;
      rigPose(r, {q.p, q.vel, q.yaw, scale, &kCast[q.who].style, &kHuman}, pose);
      const M4 body = bodyMatrix(q.p, q.yaw, scale);
      for (int s = 0; s < 2; ++s) {
        // Donde se dibuja el pie: la punta y el talon del hueso, no lo que pretende la marcha
        const V3 a = kHuman.j[s ? B_FOOT_R : B_FOOT_L];
        const M4& k = pose.bone[s ? B_FOOT_R : B_FOOT_L];
        const Foot now{r.foot[s].at, body.point(k.point(a + V3{0, -a.y, .13f})), body.point(k.point(a + V3{0, -a.y, -.06f})), r.foot[s].down};
        if (now.down && last[s].down) { const float d = std::max(sqrtf(dist2(now.p, last[s].p)), std::min(sqrtf(dist2(now.toe, last[s].toe)), sqrtf(dist2(now.heel, last[s].heel)))) * 100; worst = std::max(worst, d), sum += d, ++n; } last[s] = now; }
    }
    for (Action a : keys) b.g.input.key(b.g.settings.binds.key[(int)a][0], false, pc.micros());
    const float v = sqrtf(b.me().vel.x * b.me().vel.x + b.me().vel.z * b.me().vel.z);
    if (b.g.cast.quiet) b.tap(b.g.settings.binds.key[(int)Action::Quiet][0]);
    b.run(1);
    ok(n > 25 && worst < limit, "%s (%.1f m/s): el pie apoyado se mueve %.2f cm por imagen de media y %.2f como mucho", name, (double)v, (double)(sum / (float)std::max(n, 1)), (double)worst);
  };
  walk("andar", {Action::Forward}, 0, 1.5f);
  walk("correr", {Action::Forward, Action::Run}, 0, 2.5f);
  walk("sigilo", {Action::Forward, Action::Quiet}, 0, 1.5f);
  walk("de lado", {Action::Left}, 0, 2.5f);
  walk("hacia atras", {Action::Back}, 0, 2);
  walk("andar girando", {Action::Forward}, 25, 2.5f);
}
static void movimiento() {
  Bench b;
  b.calm("carretera");      // campo abierto: chocar tambien frena de golpe
  // Arranque y parada graduales, sin saltos de posicion, giro ni camara
  auto K = [&](Action a) { return b.g.settings.binds.key[(int)a][0]; };
  float dv = 0, jump = 0, dyaw = 0, cam = 0, top = 0;
  V3 p = b.me().p, v = b.me().vel, e = b.g.cast.camEye;
  float y = b.me().yaw;
  uint32_t r = 7;
  for (int i = 0; i < 30 * 40; ++i) {
    if (i % 15 == 0) { r = hash(r, (uint32_t)i); for (int a = 0; a < 5; ++a) b.g.input.key(K((Action)a), r >> a & 1, pc.micros()); }
    b.g.input.move((int)(40 * sinf((float)i * .07f)), 0, pc.micros());
    b.frame();
    const Person& q = b.me();
    jump = std::max(jump, sqrtf(dist2(p, q.p))), dv = std::max(dv, sqrtf(dist2(v, q.vel))), dyaw = std::max(dyaw, fabsf(wrap(q.yaw - y))), cam = std::max(cam, len(b.g.cast.camEye - e)), top = std::max(top, sqrtf(q.vel.x * q.vel.x + q.vel.z * q.vel.z));
    if (getenv("VER") && sqrtf(dist2(v, q.vel)) > 1) printf("      %d: de %.2f %.2f a %.2f %.2f; esquiva %.2f, golpe %.2f, paso %.3f, lugar %.1f %.1f\n", i, (double)v.x, (double)v.z, (double)q.vel.x, (double)q.vel.z, (double)b.g.cast.dodgeT, (double)b.g.cast.hitT, (double)sqrtf(dist2(p, q.p)), (double)q.p.x, (double)q.p.z);
    p = q.p, v = q.vel, y = q.yaw, e = b.g.cast.camEye;
  }
  ok(jump < .20f && top < 4.8f, "40 s de teclas al azar: ningun paso de mas de %.0f cm en una imagen; tope %.1f m/s", (double)jump * 100, (double)top);
  ok(dv < 1.4f && dyaw < .7f, "cambios de velocidad (%.2f m/s) y de giro (%.0f grados) por imagen, graduales", (double)dv, (double)(dyaw * 57.3f));
  ok(cam < .8f, "la camara no da saltos (%.0f cm por imagen como mucho)", (double)cam * 100);
  b.g.input.releaseAll();
  b.calm("plaza");
  // Contra las paredes de 12 edificios, corriendo y girando: ni atraviesa ni mete la camara dentro
  int through = 0, clipped = 0, n = 0;
  for (int i = 0; i < world->nbuilding && n < 14; ++i) {
    const BuildingDef& d = world->building[i];
    for (int s = 0; s < 4; ++s) {
      const float a = (float)s * PI / 2 + .3f;
      V3 q{d.x + sinf(a) * 14, 0, d.z + cosf(a) * 14};
      if (!world->nearest(q, 5)) continue;
      b.g.cast.warp(b.me(), {q.x, world->terrain(q.x, q.z), q.z}, 0), b.until([&] { return world->ready(b.me().p, 20); }, 10);
      if (world->buildingAt(b.me().p) >= 0) continue;
      b.g.input.key(K(Action::Forward), true, pc.micros()), b.g.input.key(K(Action::Run), true, pc.micros());
      ++n;
      V3 last = b.me().p;
      for (int f = 0; f < 100; ++f) { b.g.cast.camYaw = yawTo(b.me().p, {d.x, 0, d.z}) + .2f * sinf((float)f * .1f), b.frame(); const V3 o = b.me().p + V3{0, 1.2f, 0}; through += world->ray(last + V3{0, .9f, 0}, b.me().p + V3{0, .9f, 0}, .02f, false) < .99f; clipped += world->ray(o, b.g.cast.camEye, .01f, false) < .97f; last = b.me().p; }
      b.g.input.releaseAll();
    }
  }
  ok(n >= 12 && through == 0, "corriendo contra %d fachadas: ninguna pared atravesada (%d)", n, through);
  ok(clipped <= n * 2, "la camara no se mete en los muros (%d imagenes de %d)", clipped, n * 100);
}
static void vecinos() {
  Bench b;
  std::set<int> seen;
  b.each = [&] { for (const Person& q : b.g.cast.who) if (q.on && &q != &b.me()) seen.insert((int)q.state); };
  b.play = true;
  b.at(1, 1), b.run(40);
  int alive = 0;
  for (const Person& q : b.g.cast.who) alive += q.on && &q != &b.me();
  ok(alive >= 5, "en la plaza hay %d vecinos con rutina", alive);
  b.play = false, b.at(1, 1), b.run(150);      // parada en la plaza, viendo pasar la tarde
  // Susto: reaccionan, se apartan, miran y vuelven
  b.play = false, b.calm("plaza");
  Person& q = b.g.cast.spawn(W_BRUNO, b.me().p + V3{4, 0, 3}, 0);
  q.stop[0] = {nameHash("plaza"), Gest::None, 2}, q.stop[1] = {nameHash("plaza_sur"), Gest::None, 2}, q.nstop = 2;
  V3 run = b.me().p + V3{-9, 0, 2};
  world->nearest(run, 3), b.g.cast.walkTo(q, run, true), b.run(3);
  b.run(14), b.g.cast.scare(q.p + V3{1, 0, 0}, 12, 4), b.run(20);
  q.nstop = 0, q.follow = 0, b.run(1);
  const V3 far = b.me().p + V3{0, 0, 14};
  V3 to = far;
  world->nearest(to, 4), to.y = world->floor(to.x, to.z, b.me().p.y + 1), b.g.cast.warp(b.me(), to, 0), b.run(12);
  ok(dist2(q.p, b.me().p) < 25, "quien te sigue te alcanza (a %.1f m)", (double)sqrtf(dist2(q.p, b.me().p)));
  for (int i = 0; i < 10; ++i) printf("    %s%s\n", kNpcName[i], seen.count(i) ? "" : "  (no se ha dado)");
  ok(seen.size() == 10, "se han visto %d de los 10 estados", (int)seen.size());
  // Lejos se actualizan menos
  b.calm("plaza");
  Person &c = b.g.cast.spawn(W_BRUNO, b.me().p + V3{3, 0, 0}, 0), &d = b.g.cast.spawn(W_ELADIO, b.me().p + V3{0, 0, 95}, 0);
  (void)c;
  int moved = 0;
  float lod = 0;
  for (int i = 0; i < 60; ++i) { b.frame(), lod = std::max(lod, d.owed); moved += d.owed == 0; }
  ok(moved < 45, "un vecino a 95 m se actualiza %d veces de 60", moved);
}
static void entes() {
  Bench b;
  static const char* const N[5] = {"callado", "zahori", "lavandera", "can", "capataz"};
  b.calm("carretera", 3);
  b.g.sc.mood(Mood::Night, 0);
  auto clear = [&] { for (FoeInst& f : b.g.cast.foes) f.on = false; b.g.cast.calm = 100, b.g.cast.dead = false, b.g.cast.pack = {100, 3, 3, true}, b.g.cast.hitT = 9; };
  auto lead = [&](float d) { V3 p = b.me().p + fwd(b.g.cast.camYaw) * d; world->nearest(p, 3), p.y = world->floor(p.x, p.z, b.me().p.y + 2); return p; };
  // Sin luz, todos menos los que no buscan pelea llegan y hacen dano
  for (int k = 0; k < F_COUNT; ++k) {
    clear(), b.g.cast.canName = true;
    b.g.cast.lit = false;
    FoeInst& f = b.g.cast.spawnFoe(50, (Foe)k, lead(9), 0, FoeState::Hunt);
    const float c0 = b.g.cast.calm;
    float near = 99;
    b.until([&] { near = std::min(near, sqrtf(dist2(f.p, b.me().p))); return b.g.cast.calm < c0 - 5; }, 20);
    const float hurt = c0 - b.g.cast.calm;
    // Con el haz concentrado
    clear(), b.g.cast.lit = true;
    FoeInst& g = b.g.cast.spawnFoe(51, (Foe)k, lead(5), 0, FoeState::Hunt);
    std::set<int> st;
    b.g.input.key(b.g.settings.binds.key[(int)Action::Focus][0], true, pc.micros());
    for (int i = 0; i < 30 * 25 && g.on; ++i) { b.g.cast.calm = 100, b.g.cast.pack.battery = 100; b.bot.aim(g.p + V3{0, k == F_CAN ? .6f : 1.25f, 0}, .8f), g.state == FoeState::Kneel ? b.g.input.key(b.g.settings.binds.key[(int)Action::Focus][0], false, pc.micros()) : (void)0, b.g.input.key(b.g.settings.binds.key[(int)Action::Forward][0], g.state == FoeState::Kneel && dist2(g.p, b.me().p) > 6, pc.micros()), b.frame(), st.insert((int)g.state); if (getenv("VER") && i % 15 == 0) printf("      %s %.1f s estado %d a %.1f m quema %.2f luz %.2f foco %.2f\n", N[k], i / 30., (int)g.state, (double)sqrtf(dist2(g.p, b.me().p)), (double)g.burn, (double)g.lit, (double)b.g.cast.focus); if (b.g.cast.nameable) break; }
    b.g.input.key(b.g.settings.binds.key[(int)Action::Forward][0], false, pc.micros());
    b.g.input.key(b.g.settings.binds.key[(int)Action::Focus][0], false, pc.micros());
    const bool kneel = b.g.cast.nameable != nullptr;
    int names = b.g.cast.calls;
    if (kneel) b.tap(b.g.settings.binds.key[(int)Action::Use][0]), b.run(3);
    names = b.g.cast.calls - names;
    const bool flees = st.count((int)FoeState::Flinch) || st.count((int)FoeState::Flee) || st.count((int)FoeState::Kneel);
    ok(hurt > 4 || near > 0, "%s: a oscuras se acerca a %.1f m y quita %.0f de temple; con el haz pasa por %d estados%s%s", N[k], (double)near, (double)hurt, (int)st.size(), flees ? ", retrocede" : "", kneel ? names ? ", cae de rodillas y se deshace al decir su nombre" : ", cae de rodillas" : "");
    if (k == F_CALLADO) ok(kneel && names == 1, "%s: la luz lo pone de rodillas y su nombre lo deshace", N[k]);
    if (k == F_LAVANDERA) { for (int i = 0; i < 90 && g.on; ++i) b.frame(); ok(!g.on, "%s: la luz concentrada la deshace", N[k]); }
    if (k == F_CAN) ok(flees || !g.on, "can: la luz lo espanta");
    if (k == F_ZAHORI || k == F_CAPATAZ) ok(!kneel, "%s: la linterna no basta, hace falta otra luz", N[k]);
  }
  // Una luz fija protege
  clear();
  const LampState* l = nullptr;
  for (int i = 0; i < world->nlamp; ++i) if (world->lamp[i].def.power >= .8f && world->buildingAt({world->lamp[i].def.x, 41, world->lamp[i].def.z}) < 0) { const Place* p = world->place("plaza"); if (dist2({world->lamp[i].def.x, 0, world->lamp[i].def.z}, {p->x, 0, p->z}) < 900) { l = &world->lamp[i]; break; } }
  if (ok(l != nullptr, "hay una farola en la plaza")) {
    const_cast<LampState*>(l)->on = true;
    V3 q{l->def.x + 1, 0, l->def.z};
    world->nearest(q, 2), q.y = world->floor(q.x, q.z, l->def.y), b.g.cast.warp(b.me(), q, 0), b.until([&] { return world->ready(b.me().p, 20); }, 10), b.run(1);
    b.g.cast.calm = 60, b.g.cast.lit = false;
    for (int i = 0; i < 3; ++i) { V3 p = q + V3{9 * sinf((float)i * 2), 0, 9 * cosf((float)i * 2)}; world->nearest(p, 3), p.y = world->floor(p.x, p.z, q.y + 2), b.g.cast.spawnFoe(60 + i, F_CALLADO, p, 0, FoeState::Hunt); }
    b.run(15);
    ok(b.g.cast.calm >= 60, "bajo una farola encendida, tres callados no llegan en 15 s y el temple se recupera (60 -> %.0f)", (double)b.g.cast.calm);
  }
  // Recarga y bateria
  clear(), b.g.cast.lit = true, b.g.cast.pack.battery = 60;
  b.run(10);
  const float used = 60 - b.g.cast.pack.battery;
  ok(used > 2 && used < 12, "la pila gasta %.1f %% en 10 s encendida", (double)used);
  b.g.cast.pack.battery = 8, b.g.cast.pack.spares = 1;
  b.g.input.key(b.g.settings.binds.key[(int)Action::Focus][0], true, pc.micros()), b.run(6), b.g.input.releaseAll();
  const float swapped = b.g.cast.pack.battery;
  const int left = b.g.cast.pack.spares;
  b.g.cast.pack.battery = 0, b.g.cast.lit = true, b.run(10);
  ok(b.g.cast.pack.battery > 5, "agotada del todo y sin repuesto, con la linterna encendida vuelve poco a poco (%.0f %% en 10 s)", (double)b.g.cast.pack.battery);
  b.g.cast.pack.battery = swapped, b.g.cast.pack.spares = left;
  ok(b.g.cast.pack.battery > 50 && b.g.cast.pack.spares == 0, "al agotarse concentrando el haz, se cambia sola por la de repuesto (%.0f %%)", (double)b.g.cast.pack.battery);
}
static void valle() {   // carrera por todo el valle con la unidad lenta del modo hub
  Bench b;
  b.calm("carretera");
  pc.rate = 1e6f, pc.busy = 0;
  const size_t big0 = pc.live;
  static const char* const W[] = {"plaza", "camino_vidal", "camino_presa", "presa_centro", "presa_oeste", "bajada", "orilla", "carretera", "cementerio", "aserradero_fuera", "cabana_fuera", "mirador"};
  int waits = 0, holes = 0, frames = 0, fell = 0, legs = 0, most = 0;
  float worst = 0;
  for (const char* n : W) {
    const Place* p = world->place(n);
    if (!p) { ok(false, "no existe %s", n); continue; }
    ++legs;
    V3 q = b.me().p;
    // A 4,5 m/s por tierra: se mueve el foco, que es lo que decide que se lee
    for (float left = sqrtf(dist2(q, {p->x, 0, p->z})); left > 5; left = sqrtf(dist2(q, {p->x, 0, p->z}))) {
      q = q + norm(V3{p->x - q.x, 0, p->z - q.z}) * (4.5f * kFrame), q.y = world->terrain(q.x, q.z);
      b.me().p = q, b.me().vel = {}, b.g.cast.camYaw = yawTo(q, {p->x, 0, p->z});
      b.frame(), ++frames;
      waits += !world->loaded(q), holes += !world->ready(q, 24), fell += b.me().p.y < world->terrain(q.x, q.z) - 1;
      most = std::max(most, (int)world->stats.loaded), worst = std::max(worst, b.g.gapT);
      if (b.me().p.x != q.x) q = b.me().p;
      if (frames > 30 * 60 * 25) break;
    }
  }
  ok(legs == 12 && !waits && !fell, "%d min corriendo por el valle con la unidad a 1 MB/s: el sector que se pisa siempre esta (%d faltas)", frames / 1800, waits);
  ok(holes < frames / 100, "y lo que hay a 24 m, tambien (%d imagenes de %d)", holes, frames);
  ok(most <= World::kPool, "nunca mas de %d sectores en memoria (caben %d); %.1f MB leidos", most, World::kPool, pc.bytes / 1e6);
  ok(pc.most < 11000u << 10, "memoria grande: %zu KB en la plaza y %zu KB como mucho corriendo por todo el valle (el paquete pide 11500)", big0 >> 10, pc.most >> 10);
}
static void unidad() {   // quitar la memoria jugando
  Bench b;
  b.draw = true, b.play = true;
  b.at(1, 0), b.run(6);
  pc.unplugged = true, b.g.driveLost(true);
  b.run(5);
  ok(b.g.screen == Screen::Play || b.g.screen == Screen::Read, "sin unidad 5 s: el juego sigue vivo (pantalla %d)", (int)b.g.screen);
  const float y = b.g.cast.camYaw;
  pc.unplugged = false, b.g.driveLost(false);
  b.run(4);
  (void)y;
  ok(!sane(b.g) && !world->failed(), "vuelve la unidad: se sigue sin reiniciar");
  // Quitar y poner 12 veces en momentos distintos, sin avisar al juego (solo fallan las lecturas)
  for (int i = 0; i < 12; ++i) { pc.unplugged = true, b.run(.1f + .15f * (float)i), pc.unplugged = false, b.g.driveLost(false), b.run(1.5f); }
  ok(!sane(b.g) && !world->failed(), "12 cortes de 0,1 a 1,8 s: sin errores");
  b.until([&] { return b.g.prog.point >= 1; }, 60);
  ok(b.g.prog.point >= 1, "y la historia avanza hasta el siguiente punto");
  // Teletransporte a una zona no cargada sin unidad: pantalla de espera, no una caida
  b.play = false, b.calm("plaza");
  pc.unplugged = true, b.g.driveLost(true);
  const Place* p = world->place("aserradero_fuera");
  b.g.cast.warp(b.me(), {p->x, p->y, p->z}, 0), b.run(3);
  const bool waited = b.g.gapT > 1;
  pc.unplugged = false, b.g.driveLost(false), b.run(5);
  ok(waited && b.g.gapT == 0 && fabsf(b.me().p.y - p->y) < 1.5f, "zona sin cargar y sin unidad: espera, y al volver aparece en su sitio");
}
static void sonido() {
  Bench b;
  pc.rate = 1e6f;
  Audio& a = b.g.audio;
  b.at(1, 1), b.g.script.reset(), a.music(1);
  b.run(3);
  // Todas las frases, seguidas, con musica, a 1 MB/s
  int silent = 0;
  const uint32_t st0 = a.starved;
  b.sound = false;
  float longest = 0;
  static int16_t m[256];
  for (int i = 0; i < a.nvoz_; ++i) {
    const float secs = a.say(i);
    longest = std::max(longest, secs);
    double e = 0;
    float o = 0;
    for (int f = 0; f < (int)(std::min(secs, 1.6f) * 30); ++f) { b.frame(); o += kAudioRate / 30.f; while (o >= 128) { a.mix(m, 128), o -= 128; for (int16_t x : m) e += (double)x * x; } }
    silent += e < 1e6;
  }
  ok(a.nvoz_ == 293 && silent == 0, "las %d frases suenan (%d mudas); la mas larga dura %.1f s", a.nvoz_, silent, (double)longest);
  ok(a.starved == st0, "con musica y voz a la vez desde una unidad de 1 MB/s, ningun corte (%u)", a.starved - st0);
  // Muchos efectos a la vez no saturan
  int peak = 0;
  for (int f = 0; f < 90; ++f) { for (int k = 0; k < 3; ++k) a.at((f * 3 + k) % SFX_COUNT, b.me().p + V3{1, 0, 1}, 1, 1); b.frame(); for (int k = 0; k < 6; ++k) { a.mix(m, 128); for (int16_t x : m) peak = std::max(peak, abs(x)); } }
  ok(peak < 32700, "270 efectos en 3 s: pico %d, sin recortar", peak);
  // Sin unidad: la voz calla y el juego sigue
  pc.unplugged = true, a.say(3), b.run(1), pc.unplugged = false, b.g.driveLost(false), b.run(1);
  ok(a.say(4) > 0, "tras un corte se vuelve a hablar");
}
static void dibujo() {   // los dos nucleos dan la misma imagen que uno, y nada se cae de la lista de triangulos
  Bench b;
  b.at(3, 2), b.run(3);
  int dropped = 0, n = 0, diff = 0, most = 0;
  std::vector<uint16_t> one(kW * kH);
  for (int e = 1; e <= kEpisodes; ++e) for (int p = 1; p <= 4; ++p) {
    b.at(e, p), b.run(2);
    for (int k = 0; k < 8; ++k) {
      b.g.cast.camYaw += PI / 4, b.g.cast.pack.torch = b.g.cast.lit = true;
      b.g.update(kFrame), pc.clock += 33333;
      if (!b.g.scene()) continue;
      Gfx& G = b.g.sc.gfx();
      G.geometry(0), G.geometry(1), G.raster(0);
      memcpy(one.data(), b.g.pixels(), kW * kH * 2);
      const GfxStats s = G.stats();
      dropped += s.trisDropped, most = std::max(most, s.trisOut), ++n;
      b.g.update(0);
      if (!b.g.scene()) continue;
      std::thread t([&] { G.geometry(1); });
      G.geometry(0), t.join();
      std::thread u([&] { G.raster(1); });
      G.raster(0), u.join();
      int d = 0;
      for (int i = 0; i < kW * kH; ++i) d += one[(size_t)i] != b.g.pixels()[i];
      diff += d > 60;
    }
  }
  ok(n > 150 && dropped == 0, "%d imagenes en 24 lugares mirando alrededor: ningun triangulo perdido (como mucho %d)", n, most);
  for (Screen s : {Screen::Title, Screen::NewGame, Screen::Options, Screen::Controls, Screen::Sound, Screen::Episodes, Screen::Test, Screen::Pause, Screen::Journal, Screen::Dead, Screen::Credits}) for (int lost = 0; lost < 2; ++lost) { b.at(2, 1), b.draw = true, b.g.pendingSave_ = b.g.saveFailed = lost, b.run(.2f), b.g.open(s); for (int k = 0; k < 14; ++k) b.tap(K_DOWN); b.run(.2f); b.draw = false; }
  for (int i = 0; i < b.g.script.docs; ++i) { b.g.readId_ = i, b.g.screen = Screen::Read, b.draw = true, b.run(.1f), b.draw = false; }
  ok(b.g.clipped() == 0, "ningun texto se sale de la pantalla en los menus, los papeles y los avisos (%d)", b.g.clipped());
  ok(diff == 0, "dibujar entre dos nucleos da la misma imagen que con uno (%d distintas)", diff);
}
static void hilos() {   // las cuatro tareas de la consola, de verdad a la vez. Pensada para TSAN=1
  Bench b;
  b.sound = b.tasks = false;
  std::atomic<bool> stop{false};
  std::atomic<int> job{0}, done{0};
  Game& g = b.g;
  std::thread back([&] { while (!stop) if (!g.background()) std::this_thread::sleep_for(std::chrono::microseconds(300)); });
  std::thread snd([&] { static int16_t m[256]; while (!stop) g.audio.mix(m, 128), std::this_thread::sleep_for(std::chrono::microseconds(400)); });
  std::thread two([&] { for (int last = 0;;) { const int j = job.load(); if (j == last) { if (stop) return; std::this_thread::yield(); continue; } last = j; if (j & 1) g.sc.gfx().geometry(1); else g.sc.gfx().raster(1); done = j; } });
  int f = 0, n = 0;
  const char* w = nullptr;
  auto both = [&] { ++job; if (job & 1) g.sc.gfx().geometry(0); else g.sc.gfx().raster(0); while (done != job) std::this_thread::yield(); };
  const auto t0 = std::chrono::steady_clock::now();
  const double most = getenv("SEGUNDOS") ? atof(getenv("SEGUNDOS")) : 40;
  b.at(1, 0);
  for (; !w && g.screen != Screen::Credits && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < most; ++f) {
    b.bot.step(), g.update(kFrame);
    if (g.scene()) both(), both(), ++n;
    g.overlay(), pc.clock += 33333;
    if (f % 700 == 350) pc.unplugged = true, g.driveLost(true);           // y de vez en cuando se quita la unidad
    if (f % 700 == 420) pc.unplugged = false, g.driveLost(false);
    if (f % 1500 == 1499) b.at(1 + (f / 1500) % 6, 1 + (f / 9000) % 3);
    if (f % 30 == 0) w = sane(g);
    std::this_thread::sleep_for(std::chrono::microseconds(1500));         // sin esto el PC simula cien veces mas deprisa de lo que lee
  }
  stop = true, back.join(), snd.join(), two.join();
  ok(!w && n > 200, "%d imagenes con dibujo en dos nucleos, sonido y lectura a la vez, y la unidad entrando y saliendo%s%s", n, w ? ": " : "", w ? w : "");
}
static void largo() {   // media hora de juego: ni memoria que crece ni numeros que se rompen
  Bench b;
  b.play = true, b.bot.explore = true;
  b.at(3, 1), b.run(30);
  const size_t m0 = pc.most;
  const char* w = nullptr;
  int f = 0;
  for (; f < 30 * 60 * 30 && !w; ++f) { b.frame(); if (f % 30 == 0) w = sane(b.g); if (b.g.screen == Screen::Credits || f % (30 * 200) == 0) b.at(1 + (f / 6000) % 6, 1 + (f / 36000) % 3); }
  ok(!w, "%d min de juego seguidos, cambiando de episodio: %s", f / 1800, w ? w : "todo en su sitio");
  ok(pc.most < 11000u << 10, "memoria grande: %zu KB como mucho (%zu a los 30 s)", pc.most >> 10, m0 >> 10);
}
int main(int c, char** v) {
  if (c < 3) return puts("uso: pruebas DATOS CARPETA [grupo...]"), 2;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  host = &pc, pc.app = v[1], pc.save = v[2], pc.quiet = true;
  static const std::vector<std::pair<const char*, std::function<void()>>> G = {
      {"recursos", recursos}, {"guardado", guardado}, {"mandos", mandos}, {"puntos", puntos}, {"saltar", saltar}, {"campana", campana}, {"vista1", [] { vista(1); }}, {"vista2", [] { vista(2); }}, {"vista3", [] { vista(3); }}, {"vista4", [] { vista(4); }}, {"vista5", [] { vista(5); }}, {"vista6", [] { vista(6); }},
      {"pies", pies}, {"movimiento", movimiento}, {"vecinos", vecinos}, {"entes", entes}, {"valle", valle}, {"unidad", unidad}, {"sonido", sonido}, {"dibujo", dibujo}, {"largo", largo}, {"hilos", hilos}};
  for (auto& [n, f] : G) { bool want = c == 3; for (int i = 3; i < c; ++i) want |= !strcmp(v[i], n); if (want) { printf("%s\n", n); f(); } }
  printf("%d comprobaciones, %d fallos\n", done_, bad);
  return bad != 0;
}
