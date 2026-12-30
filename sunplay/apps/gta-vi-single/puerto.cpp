// GTA VI The Single Edition como juego de SunPlay OS: da al juego memoria, archivos, mandos, pantalla y
// sonido a traves de la tabla SpApi. Con este archivo se construye el modulo .spx del paquete.
// Parte del puerto de GTA Retro P4; cambian la resolucion variable, el ritmo y el guardado.
#include <cmath>
#include <cstdio>
#include <cstring>
#include "game/game.h"
#include "sunplay/api.h"
#ifndef GP4_VERSION
#define GP4_VERSION "?"
#endif
using namespace gp4;
static const SpApi* A;
static constexpr size_t kWork = (size_t)Gfx::workSize(kScreenH) * 2;
namespace gp4 {
void* bigAlloc(size_t n) { return A->alloc((uint32_t)n, 128, SP_MEM_BIG); }
void* fastAlloc(size_t n) {
  uint32_t have = 0;
  if (n != kWork) return A->alloc((uint32_t)n, 128, SP_MEM_FAST);
  void* p = A->arena(&have);  // el tampon de color y profundidad ocupa el unico bloque interno grande
  return have >= kWork ? p : nullptr;
}
}  // namespace gp4
namespace {
// Las rutas del juego ("gp4/...") repartidas: los recursos, en la carpeta de instalacion; lo que
// escribe, en la de partidas. Si la unidad se va y vuelve, los archivos se reabren solos.
class PackageFs : public FileSystem {
 public:
  std::atomic<bool> lost{false};
  bool present() override { return !lost && A->dir_ready(SP_DIR_APP); }
  int open(const char* p, bool write) override {
    for (int i = 0; i < kOpen; ++i)
      if (!f_[i].used) {
        const char* q;
        const int d = where(p, q, write);
        const int h = A->file_open(d, q, write);
        if (h < 0) return -1;
        f_[i] = {true, write, d, h, {}};
        snprintf(f_[i].path, sizeof f_[i].path, "%s", q);
        return i;
      }
    return -1;
  }
  int32_t read(int i, uint32_t o, void* p, uint32_t n) override {
    if (!ok(i)) return -1;
    File& f = f_[i];
    int32_t r = f.h < 0 ? -1 : A->file_read(f.h, o, p, n);
    if (r >= 0 || f.write || !A->dir_ready(f.dir)) return r;
    if (f.h >= 0) A->file_close(f.h);  // la unidad ha vuelto: el asa antigua ya no vale
    f.h = A->file_open(f.dir, f.path, false);
    return f.h < 0 ? -1 : A->file_read(f.h, o, p, n);
  }
  bool write(int i, const void* p, uint32_t n) override { return ok(i) && A->file_write(f_[i].h, p, n); }
  bool close(int i) override {
    if (!ok(i)) return false;
    const bool r = f_[i].h >= 0 && A->file_close(f_[i].h);
    return f_[i].used = false, r;
  }
  int64_t size(const char* p) override {
    const char* q;
    const int d = where(p, q, false);
    return A->file_size(d, q);
  }
  bool rename(const char* a, const char* b) override {
    const char *x, *y;
    return where(a, x, true) == SP_DIR_SAVE && where(b, y, true) == SP_DIR_SAVE && A->file_rename(SP_DIR_SAVE, x, y);
  }
  bool remove(const char* p) override {
    const char* q;
    return where(p, q, true) == SP_DIR_SAVE && A->file_remove(SP_DIR_SAVE, q);
  }
  bool mkdir(const char* p) override { return !strcmp(p, "gp4") || A->make_dir(SP_DIR_SAVE, p + 4); }
  int list(const char* d, char (*n)[64], int max) override {
    const char* q;
    const int w = where(d, q, false);
    return A->list(w, q, n, max);
  }
  bool space(uint64_t& t, uint64_t& f) override { return A->space(SP_DIR_APP, &t, &f); }
  const char* format() override { return "Unidad de"; }

 private:
  static constexpr int kOpen = 10;
  struct File {
    bool used, write;
    int dir, h;
    char path[64];
  } f_[kOpen] = {};
  bool ok(int i) const { return i >= 0 && i < kOpen && f_[i].used; }
  static int where(const char* p, const char*& q, bool write) {
    const bool own = !strncmp(p, "gp4/", 4);
    if (own && (write || !strncmp(p + 4, "partidas", 8))) return q = p + 4, SP_DIR_SAVE;
    return q = p, SP_DIR_APP;
  }
};
class SunPlayPlatform : public Platform {
 public:
  PackageFs fs;
  std::atomic<bool> out{false};
  FileSystem* usb() override { return &fs; }
  bool loadConfig(void* p, size_t n) override { return A->config_load("juego", p, (uint32_t)n) == (int32_t)n; }
  bool saveConfig(const void* p, size_t n) override { return A->config_save("juego", p, (uint32_t)n); }
  const char* version() override { return GP4_VERSION; }
  MemoryInfo memory() override {
    SpMemInfo m;
    A->mem_info(&m);
    return {m.fast_free, m.fast_min, m.big_free, m.big_min};
  }
  void log(const char* t) override { A->log(SP_LOG_INFO, t); }
  uint64_t micros() override { return A->micros(); }
  bool hosted() override { return true; }
  void leave() override { out = true; }
};
Game game;          // en el segmento rapido: contienen operaciones atomicas
Controls controls;
SunPlayPlatform plat;
std::atomic<bool> stop{false};

// ---- Segundo nucleo, como en firmware/main/main.cpp ----
enum Job : int { JOB_GEOMETRY = 1, JOB_RASTER, JOB_BACK, JOB_SCALE, JOB_END };   // JOB_BACK: la vida de la calle, mientras se pintan los indicadores; JOB_SCALE: ampliar a la pantalla
std::atomic<int> job{0};
float backDt = 0;
bool ahead = false;  // el otro nucleo ya esta con la geometria: ha empezado mientras aun se anadian objetos
void *go = nullptr, *done = nullptr;
void helper(void*) {
  for (;;) {
    A->sem_take(go, UINT32_MAX);
    const int j = job;
    const uint64_t t = sonda.on ? A->micros() : 0;
    if (j == JOB_GEOMETRY) game.gfx()->geometry(1);
    if (j == JOB_RASTER) game.gfx()->raster(1);
    if (j == JOB_BACK) game.back();
    if (j == JOB_SCALE) game.gfx()->amplia(1);
    if (t) sonda.ayudante += (uint32_t)(A->micros() - t);
    A->sem_give(done);
    if (j == JOB_END) return;
  }
}
void start(Job j) { job = j, A->sem_give(go); }
void early() { if (!ahead) ahead = true, start(JOB_GEOMETRY); }
void both(Job j) {
  if (j != JOB_GEOMETRY || !ahead) start(j);
  ahead = false;
  if (j == JOB_GEOMETRY) game.gfx()->geometry(0);
  if (j == JOB_RASTER) game.gfx()->raster(0);
  if (j == JOB_BACK) game.overlay(backDt), game.luz();
  if (j == JOB_SCALE) game.gfx()->amplia(0);
  const uint64_t t = sonda.on ? A->micros() : 0;
  A->sem_take(done, UINT32_MAX);
  if (t) sonda.esperando += (uint32_t)(A->micros() - t);
}
void storageTask(void*) {
  while (!stop)
    if (!game.io()) A->sleep_ms(2);
  while (game.saves.busy() && game.io()) {}  // una partida a medio escribir se termina
}
void audioTask(void*) {
  static int16_t mono[128], out[256];
  while (!stop) {
    game.audio.mix(mono, 128);
    for (int i = 0; i < 128; ++i) out[2 * i] = out[2 * i + 1] = mono[i];
    if (!A->audio_write(out, 128)) A->sleep_ms(6);
  }
}
void readInput() {
  static uint8_t keys[6], mods, buttons;
  SpInput e[32];
  int n;
  while ((n = A->input(e, 32)) > 0)
    for (int i = 0; i < n; ++i) switch (e[i].type) {
        case SP_IN_KEY:
          if (e[i].code >= 0xE0) mods = (uint8_t)(e[i].down ? mods | 1 << (e[i].code - 0xE0) : mods & ~(1 << (e[i].code - 0xE0)));
          else {
            int at = -1, free = -1;
            for (int k = 5; k >= 0; --k) keys[k] == e[i].code ? (void)(at = k) : keys[k] ? (void)0 : (void)(free = k);
            if (!e[i].down && at >= 0) keys[at] = 0;
            if (e[i].down && at < 0 && free >= 0) keys[free] = e[i].code;
          }
          controls.keyboardReport(mods, keys);
          break;
        case SP_IN_BUTTON:
          if (e[i].code < 3) buttons = (uint8_t)(e[i].down ? buttons | 1 << e[i].code : buttons & ~(1 << e[i].code)), controls.mouseReport(buttons, 0, 0, 0);
          break;
        case SP_IN_MOVE: controls.mouseReport(buttons, e[i].x, e[i].y, 0); break;
        case SP_IN_WHEEL: controls.mouseReport(buttons, 0, 0, e[i].y); break;
        case SP_IN_TOUCH: controls.touch(e[i].x, e[i].y, e[i].down); break;
        case SP_IN_DEVICES: controls.plugged(e[i].down & 1, e[i].down & 2); break;
      }
}
// El juego entrega la imagen a su resolucion y el sistema la amplia con el PPA en el mismo paso en que la gira; o ya ampliada a 800x480, si es nitida
void videoMode() {
  static int w = 0, h = 0, pace = -1;
  const int p = game.cfg.pace ? 3 : 2;  // cada 2 refrescos de 60 Hz, 30 imagenes por segundo; cada 3, 20
  if (w == game.r.outW() && h == game.r.outH() && pace == p) return;
  w = game.r.outW(), h = game.r.outH(), pace = p;
  const SpVideoMode v = {(uint16_t)w, (uint16_t)h, (uint8_t)p, {}};
  A->video_mode(&v);
}
}  // namespace

int sp_main(const SpApi* api) {
  A = api;
  if (!game.begin(&plat)) return A->log(SP_LOG_ERROR, "no hay sitio para el motor"), 2;
  videoMode();
  go = A->sem_new(1, 0), done = A->sem_new(1, 0);
  if (!go || !done || !A->task_start(helper, nullptr, "dibujo1", 8192, SP_PRIO_GAME, 1, false)) return 3;
  if (A->audio_open(kAudioRate) == SP_OK) A->task_start(audioTask, nullptr, "sonido", 4096, SP_PRIO_AUDIO, 1, false);
  if (!A->task_start(storageTask, nullptr, "sectores", 16384, SP_PRIO_IO, 1, true)) return stop = true, both(JOB_END), 4;

  game.gfx()->onOpen = early;
  uint64_t last = A->micros();
  float owed = 0;
  bool saving = false, quit = false, asked = false;
  const uint16_t* ultima = game.r.salida();
  while (!quit && !plat.out) {
    SpEvent e;
    while (A->poll(&e)) {
      if (e.type == SP_EV_QUIT) quit = true;
      if (e.type == SP_EV_SAVE) asked = true;
      if (e.type == SP_EV_STORAGE_LOST && e.arg == SP_DIR_APP) plat.fs.lost = true;
      if (e.type == SP_EV_STORAGE_BACK && e.arg == SP_DIR_APP) plat.fs.lost = false;
      if (e.type == SP_EV_RESUME) last = A->micros();
    }
    if (asked && !game.saves.busy()) {
      asked = false;
      if (!game.playing) A->ack(SP_EV_SAVE, SP_ERR_NOTHING);
      else if (game.mis->active() || !game.saveSlot(0, true)) A->ack(SP_EV_SAVE, SP_ERR_BUSY);  // en mision o con la policia detras
      else saving = true;
    }
    if (saving || asked) {  // el mundo no avanza mientras se guarda desde el menu del sistema
      game.saves.poll();
      if (saving && !game.saves.busy()) saving = false, A->ack(SP_EV_SAVE, game.saves.lastOk() ? SP_OK : SP_ERR), last = A->micros();
      A->video_wait(), A->present(ultima);   // sigue entera
      continue;
    }
    readInput();
    // El tiempo avanza en pasos exactos de 1/60 s, como la pantalla: el movimiento no tiembla.
    const uint64_t t0 = A->micros();
    owed += (float)(t0 - last) * 1e-6f;
    const uint64_t frameStart = last;
    last = t0;
    int steps = (int)lroundf(owed * 60);
    steps = steps < 1 ? 1 : steps > 6 ? 6 : steps;
    const float dt = (float)steps / 60;
    owed = fminf(fmaxf(owed - dt, -.02f), .02f);
    PerfMonitor& perf = game.perf;
    if (frameStart != t0) perf.endFrame((uint32_t)(t0 - frameStart), game.budget());
    game.update(dt, controls.take(game.cfg));
    const uint64_t t1 = A->micros();
    perf.add(Phase::Logic, (uint32_t)(t1 - t0));
    uint64_t t4, wait;
    if (game.scene() || ahead) {
      game.gfx()->endScene();
      const uint64_t t2 = A->micros();
      both(JOB_GEOMETRY);
      const uint64_t t3 = A->micros();
      if (game.r.espera()) A->video_wait();  // la imagen anterior ya esta copiada a la pantalla. Con dos en el bloque no hace falta: esta es la otra
      wait = A->micros() - t3;
      both(JOB_RASTER);
      t4 = A->micros();
      perf.add(Phase::Prepare, (uint32_t)(t2 - t1)), perf.add(Phase::Geometry, (uint32_t)(t3 - t2)), perf.add(Phase::Raster, (uint32_t)(t4 - t3 - wait));
    } else {
      if (game.r.espera()) A->video_wait();
      t4 = A->micros(), wait = t4 - t1;
    }
    if (game.calm()) backDt = dt, both(JOB_BACK); else game.overlay(dt);
    for (bool q = game.r.ola(true); q; q = game.r.ola(false)) both(JOB_SCALE);
    const uint64_t t5 = A->micros();
    videoMode();
    A->present(ultima = game.r.salida());  // si se abre el menu rapido, el juego se queda aqui
    game.r.siguiente();
    const uint64_t t6 = A->micros();
    perf.add(Phase::Overlay, (uint32_t)(t5 - t4)), perf.add(Phase::Present, (uint32_t)(t6 - t5 + wait));
    if (t6 - t0 < 1000) A->sleep_ms(1);
  }
  stop = true;
  both(JOB_END);
  A->video_wait();
  return 0;
}
