// LUMBRE como juego de SunPlay OS. Aqui solo se conecta el juego (src/) con la tabla SpApi: memoria, archivos,
// mandos, pantalla, sonido y tareas. El juego no sabe nada de la consola.
//
//   Nucleo 0: logica y la mitad del dibujo. Nucleo 1: la otra mitad, el sonido (prioritario) y, en los huecos, la
//   tarea de fondo: sectores del valle, voces, musica, caminos y guardado. Leer de la unidad USB espera solo a esa
//   tarea: teclado, raton e imagen siguen a su ritmo.
#include <cmath>
#include <cstdio>
#include <new>
#include "src/game.h"
#include "sunplay/api.h"
using namespace lb;
static const SpApi* A;
namespace {
Game* game = nullptr;
// Interna: contienen operaciones atomicas compuestas
std::atomic<bool> stop{false}, lost{false};
std::atomic<int> job{0};
uint64_t ended = 0;                   // cuando acabo de dibujar el nucleo 1; se lee despues de su semaforo
void *go = nullptr, *done = nullptr, *mesh = nullptr, *files = nullptr;

class Console : public Host {
 public:
  void* big(size_t n) override { return A->alloc((uint32_t)n, 128, SP_MEM_BIG); }
  void* fast(size_t n) override { return A->alloc((uint32_t)n, 128, SP_MEM_FAST); }
  void drop(void* p) override { A->release(p); }
  bool lock(bool wait) override { return A->sem_take(mesh, wait ? UINT32_MAX : 0); }
  void unlock() override { A->sem_give(mesh); }
  uint16_t* work() override {
    uint32_t n = 0;
    void* p = A->arena(&n);
    return n >= Gfx::workSize(kH) * 2u ? (uint16_t*)p : nullptr;
  }
  uint64_t micros() override { return A->micros(); }
  MemoryInfo memory() override {
    SpMemInfo m;
    A->mem_info(&m);
    return {m.fast_free, m.fast_min, m.big_free, m.big_min};
  }
  void log(const char* t) override { A->log(SP_LOG_INFO, t); }
  void show(const uint16_t* p) override { A->video_wait(), A->present(p); }
  static int32_t dir(bool save) { return save ? SP_DIR_SAVE : SP_DIR_APP; }
  int64_t size(bool s, const char* p) override { return A->file_size(dir(s), p); }
  // Valle, voces y musica se leen a trozos y a la vez: sus archivos se quedan abiertos (abrir cuesta mas que leer)
  bool read(bool s, const char* p, uint32_t o, void* d, uint32_t n) override {
    A->sem_take(files, UINT32_MAX);
    int k = -1, old = 0;
    if (!s) for (int i = 0; i < kOpen; ++i) if (open_[i].h >= 0 && !strcmp(p, open_[i].name)) k = i;
    if (k < 0) {
      for (int i = 0; i < kOpen; ++i) if (open_[i].h < 0 || open_[i].used < open_[old].used) { old = i; if (open_[i].h < 0) break; }
      if (open_[old].h >= 0) A->file_close(open_[old].h);
      open_[old].h = A->file_open(dir(s), p, false), snprintf(open_[old].name, sizeof open_[old].name, "%s", s ? "" : p), k = old;
    }
    open_[k].used = ++turn_;
    const bool ok = open_[k].h >= 0 && A->file_read(open_[k].h, o, d, n) == (int32_t)n;
    if (open_[k].h >= 0 && (!ok || s)) A->file_close(open_[k].h), open_[k].h = -1;
    A->sem_give(files);
    return ok;
  }
  bool write(const char* p, const void* d, uint32_t n) override {
    const int32_t h = A->file_open(SP_DIR_SAVE, p, true);
    if (h < 0) return false;
    bool ok = true;
    for (uint32_t o = 0; ok && o < n; o += 32768) ok = A->file_write(h, (const uint8_t*)d + o, n - o < 32768 ? n - o : 32768);
    return A->file_close(h) && ok;
  }
  bool rename(const char* a, const char* b) override { return A->file_rename(SP_DIR_SAVE, a, b); }
  bool remove(const char* p) override { return A->file_remove(SP_DIR_SAVE, p); }
  void shut() {   // la unidad se ha ido o ha vuelto: los archivos abiertos ya no sirven
    A->sem_take(files, UINT32_MAX);
    for (Open& q : open_) { if (q.h >= 0) A->file_close(q.h); q.h = -1; }
    A->sem_give(files);
  }

 private:
  static constexpr int kOpen = 4;
  struct Open { int32_t h = -1; uint32_t used = 0; char name[24] = ""; } open_[kOpen];
  uint32_t turn_ = 0;
} console;

// El conversor a .spx espera al menos un constructor global; el juego no necesita ninguno
__attribute__((constructor)) void boot() { asm volatile(""); }

// ---- Segundo nucleo ----
enum { JOB_GEOMETRY = 1, JOB_RASTER, JOB_END };
void helper(void*) {
  for (;;) {
    A->sem_take(go, UINT32_MAX);
    const int j = job;
    if (j == JOB_GEOMETRY) game->sc.gfx().geometry(1);
    if (j == JOB_RASTER) game->sc.gfx().raster(1), ended = A->micros();
    A->sem_give(done);
    if (j == JOB_END) return;
  }
}
void both(int j) {
  const uint64_t began = A->micros();
  job = j, A->sem_give(go);
  if (j == JOB_GEOMETRY) game->sc.gfx().geometry(0);
  if (j == JOB_RASTER) game->sc.gfx().raster(0);
  const uint64_t mine = A->micros();
  A->sem_take(done, UINT32_MAX);
  if (j == JOB_RASTER) { const float late = (float)(int64_t)(mine - ended), all = (float)((mine > ended ? mine : ended) - began); game->sc.gfx().balance(all > 1 ? late / all : 0); }
}
void builder(void*) { while (!stop) if (!game->background()) A->sleep_ms(4); }
void sound(void*) {
  static int16_t b[256];
  while (!stop) {
    game->audio.mix(b, 128);
    if (!A->audio_write(b, 128)) A->sleep_ms(6);
  }
}
// Imagen: 320 x 180 ampliada a 800 x 450, o centrada en un lienzo de 400 x 240, que el sistema amplia justo al doble
void present() {
  static uint16_t* wide = nullptr;
  static bool crisp = false;
  const bool want = game->settings.crisp;
  if (want && !wide) wide = (uint16_t*)A->alloc(400 * 240 * 2, 128, SP_MEM_BIG);
  if (want != crisp && (!want || wide)) {
    A->video_wait();
    const SpVideoMode m = {(uint16_t)(want ? 400 : kW), (uint16_t)(want ? 240 : kH), 2, {}};
    if (A->video_mode(&m) == SP_OK) crisp = want;
  }
  if (!crisp) return A->present(game->pixels());
  for (int y = 0; y < kH; ++y) memcpy(wide + (y + 30) * 400 + 40, game->pixels() + y * kW, kW * 2);
  A->present(wide);
}
// ---- Mandos: cada evento entra en el juego en cuanto se lee ----
void pump(void*) {
  SpInput e[24];
  int n;
  Input& in = game->input;
  while ((n = A->input(e, 24)) > 0) {
    const uint64_t t = A->micros();
    for (int i = 0; i < n; ++i) switch (e[i].type) {
        case SP_IN_KEY: in.key(e[i].code, e[i].down, t); break;
        case SP_IN_BUTTON: in.button(e[i].code, e[i].down, t); break;
        case SP_IN_MOVE: in.move(e[i].x, e[i].y, t); break;
        case SP_IN_WHEEL: in.wheel(e[i].y); break;
        case SP_IN_TOUCH: in.touch(e[i].x, e[i].y, e[i].down); break;
        case SP_IN_DEVICES: in.devices(e[i].down & 1, e[i].down & 2); break;
        default: break;
      }
    if (n < 24) break;
  }
}
}  // namespace

int sp_main(const SpApi* api) {
  A = api, host = &console;
  const SpVideoMode mode = {kW, kH, 2, {}};  // 30 imagenes por segundo, al compas de la pantalla
  if (A->video_mode(&mode) != SP_OK) return 1;
  go = A->sem_new(1, 0), done = A->sem_new(1, 0), mesh = A->sem_new(1, 1), files = A->sem_new(1, 1);
  void* m = A->alloc(sizeof(Game), 128, SP_MEM_BIG);  // en PSRAM: las atomicas compuestas estan en Gfx y en el sonido, que van en la interna
  if (!go || !done || !mesh || !files || !m) return 2;
  game = new (m) Game;
  if (!game->begin()) return A->log(SP_LOG_ERROR, "no hay memoria para la pantalla"), 2;
  game->lateInput(pump, nullptr);
  if (!A->task_start(helper, nullptr, "dibujo1", 6144, SP_PRIO_GAME, 1, false)) return 3;
  if (!A->task_start(builder, nullptr, "fondo", 16384, SP_PRIO_IO, 1, true)) return stop = true, both(JOB_END), 4;
  if (A->audio_open(kAudioRate) == SP_OK) A->task_start(sound, nullptr, "sonido", 4096, SP_PRIO_AUDIO, 1, false);

  uint64_t last = A->micros();
  float owed = 0;
  bool out = false, save = false;
  Perf& perf = game->perf;
  while (!out && !game->quit) {
    SpEvent e;
    while (A->poll(&e)) switch (e.type) {
        case SP_EV_QUIT: out = true; break;
        case SP_EV_SAVE: save = true; break;
        case SP_EV_PAUSE: game->systemPause(); break;
        case SP_EV_RESUME: last = A->micros(), game->systemResume(); break;
        case SP_EV_STORAGE_LOST: console.shut(), game->driveLost(true); if (e.arg == SP_DIR_SAVE) lost = true; break;   // el sistema pausa; al volver, se sigue leyendo donde estaba
        case SP_EV_STORAGE_BACK: console.shut(), game->driveLost(false); if (e.arg == SP_DIR_SAVE) lost = false; break;
        default: break;
      }
    if (save) {
      save = false;
      const int r = lost ? -2 : game->saveNow();
      A->ack(SP_EV_SAVE, r > 0 ? SP_OK : r == 0 ? SP_ERR_NOTHING : r == -2 ? SP_ERR_NODRIVE : SP_ERR);
      last = A->micros();
    }
    pump(nullptr);
    // Pasos exactos de 1/60 s, como la pantalla: el movimiento no tiembla
    const uint64_t t0 = A->micros();
    owed += (float)(t0 - last) * 1e-6f;
    const uint32_t whole = (uint32_t)(t0 - last);
    last = t0;
    int steps = (int)lroundf(owed * 60);
    steps = steps < 1 ? 1 : steps > 5 ? 5 : steps;
    const float dt = (float)steps / 60;
    owed = fminf(fmaxf(owed - dt, -.02f), .02f);
    if (whole) perf.last = (float)whole * 1e-3f, perf.frame += ((float)whole * 1e-3f - perf.frame) * .06f, perf.fps = 1000 / fmaxf(perf.frame, 1), perf.worst = fmaxf(perf.worst * .995f, (float)whole * 1e-3f), ++perf.frames, perf.late += whole > 36000;
    game->update(dt);
    const uint64_t t1 = A->micros();
    perf.add(Phase::Logic, (uint32_t)(t1 - t0));
    uint64_t t4 = t1, wait = 0;
    if (game->scene()) {
      both(JOB_GEOMETRY);
      const uint64_t t2 = A->micros();
      A->video_wait();  // la imagen anterior ya esta copiada a la pantalla
      const uint64_t t3 = A->micros();
      wait = t3 - t2;
      both(JOB_RASTER);
      t4 = A->micros();
      perf.add(Phase::Geometry, (uint32_t)(t2 - t1)), perf.add(Phase::Raster, (uint32_t)(t4 - t3));
    } else {
      A->video_wait();
      t4 = A->micros(), wait = t4 - t1;
    }
    game->overlay();
    const uint64_t t5 = A->micros();
    present();  // si se abre el menu rapido, el juego se queda aqui
    const uint64_t t6 = A->micros();
    game->presented(t6);
    perf.add(Phase::Overlay, (uint32_t)(t5 - t4)), perf.add(Phase::Wait, (uint32_t)(t6 - t5 + wait));
    if (game->scene()) game->tune((float)(t5 - t0 - wait) * 1e-3f);
    if (t6 - t0 < 1000) A->sleep_ms(1);
  }
  if (!lost) game->saveNow();
  stop = true;
  both(JOB_END);
  A->video_wait();
  console.shut();
  return 0;
}
