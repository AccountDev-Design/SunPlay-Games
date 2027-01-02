// GTA Lima City con el codigo maquina RISC-V del P4 dentro de QEMU: cuenta instrucciones por fase en varias
// situaciones. El tiempo es una ESTIMACION (instrucciones x 1,7 / 360 MHz; geometria y relleno entre dos nucleos, franja a
// franja, y un 14 % mas lentos cuando trabajan a la vez). No es una medida de la placa.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "game/game.h"
#include "game/opt/autopilot.h"
using namespace gp4;
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
#ifdef PROFILE
void profStart();
void profStop(const char*);
#else
static void profStart() {}
static void profStop(const char*) {}
#endif
struct Arg { uint32_t scene, frames, warm, mode, fixed, lento; };  // fixed: sin resolucion automatica; lento: ciclos por instruccion, en centesimas
static const Arg& arg = *(const Arg*)0x9FF00000;
#ifndef SEGUIDO
#define SEGUIDO 0                                 // 1: sin encadenar imagenes, para comparar
#endif
static double kCpi = 1.7;                        // qemu.sh, LENTO: con 235 las zonas pobladas de la 1.5.2 dan los 25 FPS que se ven en la placa
static uint32_t bigUsed = 0, fastUsed = 0;
namespace gp4 {
void* bigAlloc(size_t n) {
#ifdef MAPA                                      // quien pide cada bloque: qemu.sh SALIDA memoria
  printf("MEM;%x;%u\n", (unsigned)(uintptr_t)__builtin_return_address(0), (unsigned)n);
#endif
  bigUsed += n; char* p = (char*)calloc(1, n + 128); return (void*)(((uintptr_t)p + 127) & ~(uintptr_t)127); }
void* fastAlloc(size_t n) {
  alignas(128) static char pool[320 << 10];
  n = (n + 127) & ~(size_t)127;
  if (fastUsed + n > sizeof pool) return nullptr;
  return fastUsed += n, pool + fastUsed - n;
}
}  // namespace gp4
static const struct { const char* name; uint32_t at; } kFile[] = {{"gp4/mundo.bin", 0xA0000000}, {"gp4/coches.bin", 0x93800000}, {"gp4/comun.gp4", 0x94E00000}, {"gp4/interiores.bin", 0x95300000}, {"gp4/interfaz.bin", 0x95400000}, {"gp4/figuras.bin", 0x95500000}, {"gp4/audio.gp4", 0x95800000}, {"gp4/poblacion.bin", 0x95E00000}, {"gp4/voces.bin", 0x96000000}, {"gp4/voces_1.voz", 0x97000000}, {"gp4/voces_2.voz", 0x97600000}, {"gp4/voces_3.voz", 0x97A00000}, {"gp4/voces_4.voz", 0x97D00000}};
struct MemFs : FileSystem {  // antes de cada archivo, su tamano
  int find(const char* p) { for (int i = 0; i < (int)(sizeof kFile / sizeof *kFile); ++i) if (!strcmp(kFile[i].name, p)) return i; return -1; }
  uint32_t len(int i) { return *(const uint32_t*)(uintptr_t)kFile[i].at; }
  bool present() override { return true; }
  int open(const char* p, bool w) override { return w ? 99 : find(p); }
  int32_t read(int h, uint32_t o, void* d, uint32_t n) override { if (o >= len(h)) return 0; if (n > len(h) - o) n = len(h) - o; return memcpy(d, (const char*)(uintptr_t)kFile[h].at + 16 + o, n), (int32_t)n; }
  bool write(int, const void* d, uint32_t n) override { static uint8_t nada[8192]; memcpy(nada, d, n < 8192 ? n : 8192); return true; }
  bool close(int) override { return true; }
  int64_t size(const char* p) override { const int i = find(p); return i < 0 ? -1 : (int64_t)len(i); }
  bool rename(const char*, const char*) override { return true; }
  bool remove(const char*) override { return true; }
  bool mkdir(const char*) override { return true; }
  int list(const char*, char (*)[64], int) override { return 0; }
  bool space(uint64_t& t, uint64_t& f) override { return t = f = 1000000000, true; }
};
struct Emu : Platform {
  MemFs fs;
  uint64_t us = 0;
  FileSystem* usb() override { return &fs; }
  bool loadConfig(void*, size_t) override { return false; }
  bool saveConfig(const void*, size_t) override { return true; }
  const char* version() override { return "qemu"; }
  uint64_t micros() override { return us; }
  bool hosted() override { return true; }
} plat;
static Game g;
// Lo que cuesta rellenar cada objeto de la ultima imagen, uno a uno y con la profundidad de los demas ya puesta
#ifdef OBJETOS
static void objects() {
  Gfx& G = *g.gfx();
  struct Row { int o; uint32_t in; int tris, px; } r[1500];
  int n = 0;
  uint32_t total = 0;
  for (int i = 0; i < G.nobj_; ++i) {
    const auto& o = G.obj_[G.order_[i]];
    const int a = o.firstRun, b = a + (o.m ? (int)o.m->ncl : 1);
    int t = 0, px = 0;
    uint32_t c = 0;
    for (int s = 0; s < G.strips_; ++s) {
      const int y0 = G.cut_[s], y1 = G.cut_[s + 1];
      uint16_t* const work = G.buf_.work - y0 * Gfx::kPitch * 2;
      memset(G.hz_, 0, sizeof G.hz_);
      const uint64_t u = instret();
      for (int k = a; k < b && k < G.nrun_; ++k) if (const auto& q = G.run_[k]; q.n && q.y0 < y1 && q.y1 > y0) G.rasterRun(q, y0, q.y1 < y1 ? q.y1 : y1, work);
      c += (uint32_t)(instret() - u);
      for (int y = y0; y < y1; ++y) for (int x = 0; x < G.W_; ++x) px += work[y * Gfx::kPitch * 2 + Gfx::kPitch + x] != 0;
      memset(G.buf_.work, 0, Gfx::kPitch * 2 * GP4_TILES * 2);
    }
    for (int k = a; k < b && k < G.nrun_; ++k) t += G.run_[k].n;
    r[n++] = {G.order_[i], c, t, px}, total += c;
  }
  printf("%d objetos, %u mil instrucciones\n", n, (unsigned)(total / 1000));
  // Y lo que cuesta transformarlos
  struct Geo { int o; uint32_t in; int in3, out, ncl; bool hid; } z[1500];
  uint32_t geo = 0, shut = 0;
  for (int i = 0; i < G.nobj_; ++i) {
    const auto& o = G.obj_[i];
    G.triNext_ = 0, G.core_[0].used = G.core_[0].cap = 0, G.core_[0].st = GfxStats{};
    const uint64_t u = instret();
    const bool h = !o.spr && G.hidden(o);
    const uint64_t w = instret();
    if (o.spr && o.fig) G.processFigures(o, G.core_[0]); else if (o.spr) G.processSprites(o, G.core_[0]); else if (!h) G.processObject(o, G.core_[0], G.buf_.scratch);
    z[i] = {i, (uint32_t)(instret() - u), o.m ? (int)o.m->nidx / 3 : 0, G.core_[0].st.trisOut, o.m ? (int)o.m->ncl : 0, h}, geo += z[i].in, shut += (uint32_t)(w - u);
  }
  printf("transformar: %u mil instrucciones, de ellas %u mil para saber que esta tapado\n", (unsigned)(geo / 1000), (unsigned)(shut / 1000));
  {                                              // por clases de objeto: suelo, edificios, personas, vehiculos y ruedas, mobiliario y arboles, imagenes
    static const char* const N[7] = {"suelo", "edificios", "personas", "vehiculos", "mobiliario", "imagenes", "figuras"};
    uint32_t gi[7] = {}, ri[7] = {}, tr[7] = {}, ob[7] = {}, px[7] = {};
    auto clase = [&](const Gfx::Object& o) {
      if (o.spr) return o.fig ? 6 : 5;
      if (o.dist > 1e8f) return 0;
      const uint8_t* v = (const uint8_t*)o.m;
      const Assets& A = *g.s->common;
      const bool comun = v >= (const uint8_t*)&A.mesh(0) && v < (const uint8_t*)(&A.mesh(0) + A.meshes());
      if (!comun) { for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = g.s->cars[i]; c.mode != CarMode::None && fabsf(c.p.x - o.world.m[12]) < .5f && fabsf(c.p.z - o.world.m[14]) < .5f) return 3; return o.world.m[13] == 0 ? 1 : 3; }
      if (o.bones) return 2;
      return 4;
    };
    for (int i = 0; i < G.nobj_; ++i) { const int c = clase(G.obj_[z[i].o]); gi[c] += z[i].in, tr[c] += (uint32_t)z[i].out, ++ob[c]; }
    for (int i = 0; i < n; ++i) { const int c = clase(G.obj_[r[i].o]); ri[c] += r[i].in, px[c] += (uint32_t)r[i].px; }
    for (int c = 0; c < 7; ++c) printf("  CLASE %-11s %4u objetos  %5u triangulos  transformar %5u mil  pintar %5u mil  %6u puntos\n", N[c], (unsigned)ob[c], (unsigned)tr[c], (unsigned)(gi[c] / 1000), (unsigned)(ri[c] / 1000), (unsigned)px[c]);
  }
  for (int k = 0; k < 24; ++k) {
    int best = -1;
    for (int i = 0; i < G.nobj_; ++i) if (z[i].in && (best < 0 || z[i].in > z[best].in)) best = i;
    if (best < 0) break;
    const auto& o = G.obj_[z[best].o];
    printf("  %5u mil  %4d de %5d tri en %d grupos  a %d m  %s en %.0f %.0f%s\n", (unsigned)(z[best].in / 1000), z[best].out, z[best].in3, z[best].ncl, (int)o.dist, !o.m ? o.fig ? "figuras" : "sprite" : o.bones ? "persona" : "malla", (double)o.world.m[12], (double)o.world.m[14], z[best].hid ? " tapado" : "");
    z[best].in = 0;
  }
  for (int k = 0; k < 40; ++k) {
    int best = -1;
    for (int i = 0; i < n; ++i) if (r[i].in && (best < 0 || r[i].in > r[best].in)) best = i;
    if (best < 0) break;
    const auto& o = G.obj_[r[best].o];
    printf("  %5u mil  %6d puntos (%3u)  %4d tri de %5d  a %4d m  %-14s en %.0f %.0f %.0f\n", (unsigned)(r[best].in / 1000), r[best].px, (unsigned)(r[best].in / (uint32_t)(r[best].px + 1)), r[best].tris, o.m ? (int)o.m->nidx / 3 : 0, (int)o.dist, !o.m ? "sprite" : o.bones ? "persona" : "malla", (double)o.world.m[12], (double)o.world.m[13], (double)o.world.m[14]);
    r[best].in = 0;
  }
}
#endif
static void mark(int k) { ((volatile uint32_t*)0x9FF01000)[k] = 0; }
struct Place { const char* name; V3 p; float yaw, hour, turn; int kind; Sky sky; V3 to; int estrellas, maximo; };  // kind: 0 a pie, 1 al volante, 2 menu, 3 presentacion, 4 cinematica, 5 guardando sin parar, 6 banco
static constexpr int kBanco = 20;
static const Place L[] = {
    {"1 avenida densa, a pie", antes(5019, 304, 11384), 0, 18, 25, 0, Sky::Clear, {}},          {"1 avenida densa, al volante", antes(4423, 271, 12390), 0, 17, 0, 1, Sky::Clear, antes(3105, 213, 16650)},
    {"2 mercado Canto Grande", antes(3159, 246, 12913), 0, 11, 25, 0, Sky::Clear, {}},           {"3 pasajes del barrio", antes(3359, 285, 11409), 0, 17, 25, 0, Sky::Clear, {}},
    {"4 ladera llena de casas", antes(3500, 290, 11290), 0, 16, 25, 0, Sky::Clear, {}},          {"4 mirador de Huascar", antes(2798, 388, 10884), 0, 15, 25, 0, Sky::Clear, {}},
    {"5 persecucion, 5 estrellas", antes(4423, 271, 12390), 0, 17, 0, 1, Sky::Clear, antes(3105, 213, 16650), 5}, {"5 a pie, 5 estrellas", antes(2996, 231, 14220), 0, 12, 25, 0, Sky::Clear, {}, 5},
    {"6 cinematica", {}, 0, 0, 0, 4, Sky::Clear, {}},                                       {"7 y 8 a fondo por Proceres", antes(3105, 215, 16650), 0, 13, 0, 1, Sky::Clear, antes(2550, 193, 18974)},
    {"10 guardando sin parar", antes(4423, 271, 12390), 0, 12, 25, 5, Sky::Clear, {}},           {"noche y lluvia, San Carlos", antes(2996, 231, 14220), 0, 21, 25, 0, Sky::Rain, {}},
    {"presentacion", {}, 0, 0, 0, 3, Sky::Clear, {}},                                       {"menu principal", {}, 0, 0, 0, 2, Sky::Clear, {}},
    // Lo peor que se puede pedir: gente y trafico al maximo, y cinco estrellas
    {"maximo: avenida, 5 estrellas", antes(4423, 271, 12390), 0, 17, 0, 1, Sky::Clear, antes(3105, 213, 16650), 5, 1}, {"maximo: mercado", antes(3159, 246, 12913), 0, 11, 25, 0, Sky::Clear, {}, 0, 1},
    {"Campoy", antes(7380, 200, 18480), 0, 10, 25, 0, Sky::Clear, {}},                          {"Mangomarca", antes(5230, 200, 18200), 0, 10, 25, 0, Sky::Clear, {}},
    {"fin de la pista", antes(10540, 640, 4400), 0, 10, 25, 0, Sky::Clear, {}},                 {"-", {}, 0, 0, 0, 2, Sky::Clear, {}},
    // El banco (game/opt/banco): 20 a 27
    {"banco: avenida densa", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: mercado", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: pasajes", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: a fondo", {}, 0, 0, 0, 6, Sky::Clear, {}},
    {"banco: cerro", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: persecucion", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: en corro", {}, 0, 0, 0, 6, Sky::Clear, {}}, {"banco: choques", {}, 0, 0, 0, 6, Sky::Clear, {}},
    // Los distritos del este: 28 a 35
    {"Ovalo Santa Anita, al volante", antes(7678, 256, 21951), 0, 12, 0, 1, Sky::Clear, antes(12479, 356, 18763)},
    {"Carretera Central en Vitarte, a pie", antes(12479, 357, 18763), 0, 13, 25, 0, Sky::Clear, {}},
    {"Huaycan, a pie", antes(23325, 609, 17464), 0, 14, 25, 0, Sky::Clear, {}},
    {"Chosica, a pie", antes(37033, 855, 8576), 0, 15, 25, 0, Sky::Clear, {}},
    {"Evitamiento, a fondo", antes(4923, 228, 19906), 0, 16, 0, 1, Sky::Clear, antes(6335, 236, 22000)},
    {"Salamanca, a pie", antes(5058, 201, 24189), 0, 17, 25, 0, Sky::Clear, {}},
    {"cerro El Agustino, a pie", antes(3954, 206, 21748), 0, 12, 25, 0, Sky::Clear, {}},
    {"mercado mayorista, al volante", antes(9522, 297, 20373), 0, 13, 0, 1, Sky::Clear, antes(7041, 252, 21237)},
    // Lima centro, con las coordenadas de ahora: 36 a 45
    {"Plaza Mayor, a pie", {11691, 0, 21069}, 0, 12, 25, 0, Sky::Clear, {}},
    {"avenida Abancay, al volante", {11836, 0, 21654}, 0, 13, 0, 1, Sky::Clear, {11826, 0, 20227}},
    {"jiron de la Union, a pie", {11399, 0, 21359}, 0, 18, 25, 0, Sky::Clear, {}},
    {"Gamarra, a pie", {13416, 0, 23258}, 0, 11, 25, 0, Sky::Clear, {}},
    {"avenida Peru, al volante", {7355, 0, 19486}, 0, 17, 0, 1, Sky::Clear, {5723, 0, 19719}},
    {"Alfonso Ugarte, a fondo", {10418, 0, 21288}, 0, 16, 0, 1, Sky::Clear, {10537, 0, 22615}},
    {"Rimac antiguo, a pie", {11826, 0, 20227}, 0, 10, 25, 0, Sky::Clear, {}},
    {"bajo la estacion Miguel Grau", {13580, 0, 21925}, 0, 12, 25, 0, Sky::Clear, {}},
    {"cerro San Cristobal, a pie", {13040, 0, 19800}, 0, 15, 25, 0, Sky::Clear, {}},
    {"maximo: Abancay, 5 estrellas", {11836, 0, 21654}, 0, 17, 0, 1, Sky::Clear, {11826, 0, 20227}, 5, 1}};
static uint64_t abre;                            // cuando ha podido empezar el otro nucleo
static double fondo;
int main() {
  if (arg.lento) kCpi = arg.lento / 100.;
  g.instant = L[arg.scene].kind != 3;
  const uint64_t t0 = instret();
  if (!g.begin(&plat)) return puts("sin memoria"), 1;
  Input in;
  for (int i = 0; i < 400 && !(g.ready() && g.screen != Screen::Boot); ++i) { plat.us += 33333; g.update(1 / 30.f, in), g.overlay(1 / 30.f); while (g.io()) {} }
  if (!g.ready()) return printf("no carga: %s\n", g.error ? g.error : "?"), 2;
  const Place& q = L[arg.scene];
#ifdef MAPA
  return 0;
#endif
  printf("%s: carga %.2f s estimados sin contar la memoria USB; PSRAM %u KB, interna %u KB\n", q.name, (double)(instret() - t0) * kCpi / 360e6, (unsigned)(bigUsed >> 10), (unsigned)(fastUsed >> 10));
  g.cfg.pace = 0;
  if (q.maximo) g.cfg.people = g.cfg.traffic = 10;
  g.applySettings();
  if (arg.fixed) g.cfg.dynamic = 0;            // para comparar: el mismo detalle en todas
  double sonido = 0, sonidoPeor = 0, carga = 0, cargaPeor = 0;
  int voces = 0;
  g.gfx()->onOpen = [] { if (!abre) abre = instret(); };
  Session& s = *g.s;
  if (q.kind < 2 || q.kind == 5) {
    g.newGame(), g.mis->abort(""), g.mis->giveUp(), g.mis->reset();
    s.edad = 2, s.crece(2);
    s.start({q.p.x, vi::mundo->farTerrain(q.p.x, q.p.z) + 2, q.p.z}, q.yaw, q.hour, 5);
    s.weather.setSky(q.sky, 600), s.weather.snap();
  }
  if (q.kind == 4) g.newGame();                // la primera mision abre su cinematica
  static Escenario banco;
  if (q.kind == 6) {
    g.newGame(), g.mis->abort(""), g.mis->giveUp(), g.mis->reset(), s.edad = 2, s.crece(2), banco.begin(s, (int)arg.scene - kBanco);
    for (int i = 0; i < 900 && (i < 30 || !s.ready() || s.moving()); ++i) { plat.us += 33333, g.update(1 / 30.f, Input{}); for (int k = 0; k < 6 && g.io(); ++k) {} }
  }
  sonda.mhz = 360 / (float)kCpi, sonda.on = true;       // mismo modelo que el resto: 1,7 ciclos por instruccion
  Autopilot ap;
  const int warm = (int)arg.warm, all = warm + (int)arg.frames;
  double sum[5] = {}, worst = 0, idle = 0, robado = 0, suma = 0;
  int n = 0, tri = 0, late = 0, drop = 0;
  for (int f = 0; f < all; ++f) {
    const bool on = f >= warm;
    const float dt = 1 / 30.f;
    in.pressed = 0, in.lookX = in.lookY = 0;
    if (q.kind == 5 && f % 30 == 0) g.saveSlot(1, true);
    if (q.kind == 0 || q.kind == 5) in.lookX = q.turn * PI / 180 / 30, in.held = f % 240 < 90 ? 1u << A_FORWARD : 0;
    if (q.kind == 1 && s.ready()) {
      if (!s.player.driving()) { static int car = -1; if (car < 0) car = s.deliver(CarKind::Sedan, 2, 100, 1); if (car >= 0) s.player.p = s.cars.door(car), in.pressed = f % 30 == 0 ? 1u << A_VEHICLE : 0; }
      else { if (!s.gps.on) s.gps.set(q.to, "prueba"); ap.drive(s, in, dt, 5, arg.scene == 9 ? 28.f : 19.f); }
    }
    if (q.kind == 6) banco.drive(s, in, dt);
    if (q.estrellas && s.ready()) {          // que no baje la busqueda ni acabe en detencion: se mide lo peor
      if (s.crime.wanted.stars() < 5) s.crime.wanted.set(5, s.player.pos());
      s.crime.wanted.lost = 0, s.player.health = 100, s.crime.grab = 0;
      if (s.crime.holds()) s.crime.arrest = CrimeSystem::Arrest::None, s.player.release();
    }
    plat.us += 33333;
    const uint64_t io0 = instret();
    for (int k = 0; k < 6 && g.io(); ++k) {}
    double ajeno = (double)(instret() - io0) * kCpi / 360e3;   // lo que otras tareas le quitan al segundo nucleo: leer sectores y, abajo, el sonido
    if (on) carga += ajeno, cargaPeor = ajeno > cargaPeor ? ajeno : cargaPeor;
    if (f == warm) profStart(), sonda.clear();
    if (on) mark(0);
    abre = 0;
    const uint64_t a = instret();
    g.avanza(dt, in);
    const uint64_t tl = instret();
    g.dibuja();
    const uint64_t b = instret();
    if (on) mark(1);
    uint64_t p1 = b, c = b, d = b;
    double fill = 0, geo = 0;
    if (g.scene()) {
      Gfx& G = *g.gfx();
      G.endScene(), p1 = instret();
      if (on) mark(2);
      G.geometry(0); const uint64_t m = instret(); G.geometry(1), c = instret();
      geo = (double)((m - p1) > (c - m) ? (m - p1) : (c - m));  // el mayor de los dos repartos
      (void)geo;
      if (on) mark(3);
      double at[2] = {0, 0};
      static uint16_t other[4096];
      int nother = 0;
      { const uint64_t u = instret();
        G.collect();
        for (int i = 0; i < G.nlist_; ++i) if (G.run_[G.list_[i]].flags & (CF_BLEND | CF_SHADOW)) other[nother++] = G.list_[i];
        at[0] = at[1] = (double)(instret() - u); }
      for (int i = 0; i < G.strips_; ++i) {      // la siguiente franja, para el que antes quede libre
        const int core = at[1] <= at[0] ? 1 : 0, k = G.seq_[i];
        const uint64_t u = instret();
        G.strip(core, k, other, nother);
        const double t = (double)(instret() - u);
        at[core] += t, G.cost_[k] = (uint32_t)t;
      }
      d = instret(), fill = at[0] > at[1] ? at[0] : at[1];
      if (on) idle += fabs(at[0] - at[1]) * kCpi / 360e3;
      drop += on ? (int)G.stats().trisDropped : 0;
    }
    if (on) mark(4);
    g.overlay(dt);
    if (g.calm()) g.s->luz();
    const uint64_t e = instret();
    double sube = 0;                             // ampliar por programa, si toca: a medias entre los dos nucleos
    for (bool q = g.r.ola(true); q; q = g.r.ola(false)) { const uint64_t u = instret(); g.gfx()->amplia(0), g.gfx()->amplia(1); sube += (double)(instret() - u) / 2 + 7000; }   // y unos 30 us de avisarse
    const uint64_t e2 = instret();
    if (on) mark(5);
    uint64_t parte[3] = {};
    if (g.calm()) for (int k = 0; k < 3; ++k) { const uint64_t u = instret(); g.s->fondo(k); parte[k] = instret() - u; }
    g.reparto_ = 2;
    // El otro nucleo empieza por la gente; el trafico, quien antes acabe; y el parque, el ultimo
    const uint64_t ui = e - d, uno = ui + (ui <= parte[0] ? parte[1] : 0), dos = parte[0] + (ui <= parte[0] ? 0 : parte[1]), h = e + (uno > dos ? uno : dos) + parte[2];
    mark(7);
    {                                            // la mezcla de sonido va en su propia tarea: se cuenta aparte
      static int16_t pcm[735];
      int k = 0;
      for (const auto& v : g.audio.voz_) k += v.st.load() == 2;
      const uint64_t u = instret();
      g.audio.mix(pcm, 735);
      const double t = (double)(instret() - u) * kCpi / 360e3;
      ajeno += t;
      if (on) sonido += t, sonidoPeor = t > sonidoPeor ? t : sonidoPeor, voces = k > voces ? k : voces;
    }
    // Dos nucleos a la vez rinden por 1,75. Desde que estan puestos los edificios, uno sigue anadiendo objetos y el otro ya los transforma;
    // y mientras se pintan los indicadores, el otro hace andar la calle
    const double z = kCpi / 360e3, G2 = (double)(c - p1), add = abre ? (double)(p1 - abre) : 0;
    double p[5] = {(double)((abre ? abre : p1) - a) * z, add * z / .875, (G2 > add ? G2 - add : 0) * z / 1.75, fill * z * 2 / 1.75, (double)((e - d) > (h - e) ? e - d : h - e) * z / (h - e > 1000 ? .875 : 1) + sube * z * 2 / 1.75};
    (void)b;
    if (on) fondo += (double)(h - e) * z;
    // game/opt/bucle: mientras el primero simula, el segundo atiende lo ajeno y ya pinta la imagen anterior; los dos a la vez, al .875. Lo que quede
    // se lo reparten. Donde no se encadena (menus, escenas), lo ajeno se cuela mientras el primero va solo
    const bool encadena = g.calm() && !SEGUIDO;
    double w0 = p[0] + p[1] + p[2] + p[3] + p[4], w;
    if (encadena) {
      const double solo = (double)(tl - a) * z, resto = p[0] - solo, pinta = fill * z * 2, hueco = solo > ajeno ? solo - ajeno : 0;   // tl: fin de avanza()
      // Y despues: indicadores, calle, y lo que se dibuja antes de abrir. Cada parte de la calle, para el que antes quede libre; el coche aparcado, tras las otras dos
      double t0 = (double)(e - d), t1 = 0;
      for (int k = 0; k < 3; ++k) {
        if (t1 <= t0) t1 += (double)parte[k]; else t0 += (double)parte[k];
      }
      const double fin0 = t0 * z + resto, fin1 = t1 * z, los2 = fin0 < fin1 ? fin0 : fin1;
      p[4] = (fin0 > fin1 ? fin0 : fin1) + los2 * (1 / .875 - 1) - resto + sube * z * 2 / 1.75;
      p[0] = solo / .875 + resto, p[3] = (pinta > hueco ? pinta - hueco : 0) / 1.75 + (ajeno > solo ? (ajeno - solo) / 1.75 : 0);
      w = p[0] + p[1] + p[2] + p[3] + p[4], robado += ajeno > solo ? (ajeno - solo) / 1.75 : 0;
      (void)w0;
      if (on) printf("NUCLEOS;%.2f;%.2f;%.2f;%.2f;%.2f;%.2f;%.2f;%.2f\n", solo, resto, ajeno, pinta, add * z, G2 * z, (double)(e - d) * z, (double)(h - e) * z);   // simula, dibuja hasta abrir, sonido y carga, pinta (de un nucleo), el resto de dibujar, geometria, indicadores, calle
    } else {
      const double robo = (ajeno > p[0] ? ajeno - p[0] : 0) + (ajeno < p[0] ? ajeno : p[0]) * (1 - p[0] / w0);
      w = w0 + robo / 1.75, robado += on ? robo / 1.75 : 0;
    }
    if (on) printf("IMG;%.2f;%.2f\n", p[0] + p[1] + p[2], w - p[0] - p[1] - p[2]);   // antes y despues del punto donde se espera a la pantalla: cadencia.py
    if (on && w * 1000 > g.budget()) printf("TARDE;%d;%.1f;%.1f;%.1f;%.1f;%.1f;%.1f\n", f - warm, w, p[0], p[1], p[2], p[3], p[4]);   // imagen, total y sus fases
    if (on) { for (int i = 0; i < 5; ++i) sum[i] += p[i]; worst = w > worst ? w : worst, suma += w, ++n, tri = g.gfx()->stats().trisOut > tri ? g.gfx()->stats().trisOut : tri, late += w * 1000 > g.budget(); }
    PerfMonitor& P = g.perf;
    P.add(Phase::Logic, (uint32_t)(p[0] * 1000)), P.add(Phase::Prepare, (uint32_t)(p[1] * 1000)), P.add(Phase::Geometry, (uint32_t)(p[2] * 1000)), P.add(Phase::Raster, (uint32_t)(p[3] * 1000)), P.add(Phase::Overlay, (uint32_t)(p[4] * 1000));
    P.endFrame((uint32_t)(w * 1000), g.budget());
    if (f + 1 < all) g.r.siguiente();
  }
  profStop("prof.bin");
#ifdef OBJETOS
  objects();
#endif
  hostWrite("foto.565", g.pixels(), (size_t)(g.r.w() * g.r.h()) * 2);
  printf("sonido: %.2f ms por imagen de un nucleo, peor %.2f, hasta %d voces a la vez; %d frases dichas\n", sonido / n, sonidoPeor, voces, s.dialogo.stats.dichas);
  printf("vecinos %d, coches %d; un nucleo espera al otro %.1f ms; fondo %.1f ms; perdidos %d; multitud %d (se ven %d), caravana %d (se ven %d); detalle %.2f\n", s.crowd.stats.active, s.traffic.stats.active, idle / n, fondo / n, drop, s.multitud.stats.all, s.multitud.stats.drawn, s.caravana.stats.all, s.caravana.stats.drawn, (double)s.lod);
  printf("FILA;%s;%dx%d;%.1f;%.1f;%d de %d;%.1f;%.1f;%.1f;%.1f;%.1f;%d;%.2f\n", q.name, g.r.gfx->width(), g.r.gfx->height(), suma / n, worst, late, n, sum[0] / n, sum[1] / n, sum[2] / n, sum[3] / n, sum[4] / n, tri, (double)g.lod.value);
  printf("AJENO;%.2f\n", robado / n);
  printf("dibujados: vehiculos %d %d %d %d, personas %d %d %d %d\n", s.view.lods.cars[0], s.view.lods.cars[1], s.view.lods.cars[2], s.view.lods.cars[3], s.view.lods.people[0], s.view.lods.people[1], s.view.lods.people[2], s.view.lods.people[3]);
  printf("carga de sectores, en su tarea: %.2f ms por imagen de un nucleo, peor %.2f\n", carga / n, cargaPeor);
  const Sonda::Informe R = sonda.informe();
  printf("TRAMOS;%s;%.2f;%.2f", q.name, (double)R.p95 / 1000, (double)R.p99 / 1000);
  for (int i = 0; i < Sonda::kTramos; ++i) printf(";%.0f;%.0f", (double)R.tramo[i], (double)R.tramoMax[i]);
  printf(";%.1f;%.1f;%.1f\n", (double)R.completa, (double)R.simple, (double)R.dormidos);
  return 0;
}
