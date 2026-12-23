// GTA Retro P4 en la placa GUITION JC4880P443C.
//
//   Nucleo 0  bucle del juego (logica, menus, mitad del dibujo), pantalla, USB
//   Nucleo 1  otra mitad del dibujo, sonido y lectura de la unidad en los huecos
//
// El juego (carpetas core/ y game/) no sabe nada de esta placa: aqui se le da memoria, archivos,
// mandos, pantalla y altavoz.
#include <cmath>
#include <cstdio>
#include <cstring>
#include "board.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_core_dump.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/esp_clk.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "game/game.h"
#include "game/remote.h"
#include "gp4/hud.h"
#include "gp4/pack.h"
#include "memoria.h"
#include "nvs_flash.h"
#include "usb.h"
using namespace gp4;
static const char* TAG = "gp4";

// El tampon de color y profundidad (225 KB) ocupa casi todo el unico bloque interno grande (256 KB
// en 0x4FF40000). Estatico, el enlazador lo pone alli. Pedirlo al arrancar fallaba en la placa:
// antes de app_main, ESP-IDF ya ha apartado 32 KB de ese bloque.
static constexpr size_t kWork = (size_t)Gfx::workSize(kScreenH) * 2;
alignas(128) static uint8_t workBlock[kWork];
namespace gp4 {
void* bigAlloc(size_t n) {
  void* p = heap_caps_aligned_calloc(128, 1, (n + 127) & ~(size_t)127, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) ESP_LOGE(TAG, "sin PSRAM para %u bytes (libres %u)", (unsigned)n, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  return p;
}
void* fastAlloc(size_t n) {  // sin alternativa en PSRAM: alli no funcionan las operaciones atomicas
  if (n == kWork) return memset(workBlock, 0, kWork);
  void* p = heap_caps_aligned_calloc(128, 1, (n + 127) & ~(size_t)127, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!p) ESP_LOGE(TAG, "sin memoria interna para %u bytes (bloque mayor %u)", (unsigned)n, (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
  return p;
}
}  // namespace gp4

namespace {
UsbSystem usb;

class BoardPlatform : public Platform {
 public:
  BoardPlatform(UsbFs* a, UsbFs* b) : main_(a), extra_(b) {}
  FileSystem* usb() override { return main_; }
  FileSystem* source(int i) override { return i == 0 && extra_->present() ? extra_ : nullptr; }
  bool loadConfig(void* p, size_t n) override {
    nvs_handle_t h;
    if (nvs_open("gp4", NVS_READONLY, &h) != ESP_OK) return false;
    size_t k = n;
    const bool ok = nvs_get_blob(h, "ajustes", p, &k) == ESP_OK && k == n;
    nvs_close(h);
    return ok;
  }
  bool saveConfig(const void* p, size_t n) override {
    nvs_handle_t h;
    if (nvs_open("gp4", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, "ajustes", p, n) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  const char* version() override { return GP4_BUILD; }
  MemoryInfo memory() override {
    MemoryInfo m;
    m.fastFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL), m.fastMin = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    m.bigFree = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), m.bigMin = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
    return m;
  }
  uint64_t micros() override { return (uint64_t)esp_timer_get_time(); }
  void brightness(int v) override { board::backlight(v < 1 ? 5 : v * 10); }
  void restart() override {
    ::usb.stop();
    esp_restart();
  }
  int usbAdvice() override { return ::usb.status.advice(); }
  const char* driveNote() override { return ::usb.status.note; }
  const char* crash() override { return crash_[0] ? crash_ : nullptr; }
  void diagnose(char* out, size_t n) override {
    const UsbStatus& s = ::usb.status;
    const board::DisplayStats d = board::displayStats();
    const MemoryInfo m = memory();
    char ports[40] = "directo";
    if (s.viaHub) s.ports(ports, sizeof ports);
    snprintf(out, n,
             "USB %s: %s\nConector lento: %s\nTeclado: %s\nRatón: %s\nUnidad: %s, %lu MB\nTáctil: %s\nSonido: %s\n"
             "Imágenes: %lu, errores: %lu\nPPA: %d us por imagen\nCPU: %d MHz\n"
             "Interna: %lu KB (mín. %lu)\nPSRAM: %lu KB (mín. %lu)",
             s.hub ? "hub" : "480", s.viaHub ? ports : s.hub ? "sin concentrador" : ports, s.console ? "consola del PC" : "mandos", s.keyboards ? s.keyboardName : "no",
             s.mice ? s.mouseName : "no", s.drives ? s.driveName : "no", (unsigned long)s.driveMB, touch ? "sí" : "no", sound ? sound : "sí", (unsigned long)d.shown,
             (unsigned long)d.errors, (int)d.ppaUs, esp_clk_cpu_freq() / 1000000, (unsigned long)(m.fastFree >> 10),
             (unsigned long)(m.fastMin >> 10), (unsigned long)(m.bigFree >> 10), (unsigned long)(m.bigMin >> 10));
  }
  void readCrash() {
    // Lo que dejo ahi otro firmware no es un volcado nuestro: se limpia para que no avise en cada arranque.
    const esp_err_t dump = esp_core_dump_image_check();
    if (dump != ESP_OK && dump != ESP_ERR_NOT_FOUND) esp_core_dump_image_erase();
    const esp_reset_reason_t r = esp_reset_reason();
    if (r != ESP_RST_PANIC && r != ESP_RST_INT_WDT && r != ESP_RST_TASK_WDT && r != ESP_RST_WDT && r != ESP_RST_BROWNOUT) return;
    if (r == ESP_RST_BROWNOUT) {
      snprintf(crash_, sizeof crash_, "Se apagó por falta de corriente: usa 5 V y 2 A");
      return;
    }
    static esp_core_dump_summary_t c;
    if (esp_core_dump_get_summary(&c) == ESP_OK) snprintf(crash_, sizeof crash_, "Último arranque: error %d en %.12s (%08lX)", (int)r, c.exc_task, (unsigned long)c.exc_pc);
    else snprintf(crash_, sizeof crash_, "El último arranque acabó en error %d", (int)r);
    ESP_LOGE(TAG, "%s", crash_);
  }
  void inspect(char* out, size_t n) override { memoria::inspect(out, n); }
  bool touch = false;
  const char* sound = nullptr;  // paso que fallo

 private:
  UsbFs *main_, *extra_;
  char crash_[112] = "";
};

Game game;          // en memoria interna: contienen operaciones atomicas
Controls controls;
Remote cable;       // ordenes desde el PC (tools/placa.py)

// ---- Segundo nucleo ----------------------------------------------------------------------
enum Job : uint32_t { JOB_GEOMETRY = 1, JOB_RASTER = 2 };
TaskHandle_t helperTask = nullptr;
SemaphoreHandle_t helperDone = nullptr;
void helper(void*) {
  for (;;) {
    uint32_t job = 0;
    xTaskNotifyWait(0, UINT32_MAX, &job, portMAX_DELAY);
    if (job == JOB_GEOMETRY) game.gfx()->geometry(1);
    if (job == JOB_RASTER) game.gfx()->raster(1);
    xSemaphoreGive(helperDone);
  }
}
void both(Job j) {
  xTaskNotify(helperTask, j, eSetValueWithOverwrite);
  if (j == JOB_GEOMETRY) game.gfx()->geometry(0);
  else game.gfx()->raster(0);
  xSemaphoreTake(helperDone, portMAX_DELAY);
}
void report();
std::atomic<bool> reportDue{false};
// Lee sectores, musica y partidas cuando el dibujo deja libre el nucleo 1. Tambien escribe el
// informe del puerto serie, que tarda unos 20 ms y no debe frenar una imagen.
void storageTask(void*) {
  for (;;) {
    if (reportDue.exchange(false)) report();
    if (!game.io()) vTaskDelay(pdMS_TO_TICKS(2));
  }
}
void audioTask(void*) {
  static int16_t mono[128], out[256];
  for (;;) {
    game.audio.mix(mono, 128);
    for (int i = 0; i < 128; ++i) out[2 * i] = out[2 * i + 1] = mono[i];
    if (!board::playAudio(out, 128)) vTaskDelay(pdMS_TO_TICKS(6));
  }
}
void touchTask(void*) {
  for (;;) {
    const board::Touch t = board::readTouch();
    controls.touch((float)t.x, (float)t.y, t.down);
    vTaskDelay(pdMS_TO_TICKS(16));
  }
}
// La pila va a la PSRAM: tareas que esperan casi siempre y no tocan pixeles. Ahorra memoria interna.
bool spawn(TaskFunction_t f, const char* name, uint32_t stack, int prio, int core) {
  return xTaskCreatePinnedToCoreWithCaps(f, name, stack, nullptr, (UBaseType_t)prio, nullptr, core, MALLOC_CAP_SPIRAM) == pdPASS;
}
// Solo si al encender hay un PC en el conector lento.
void cableTask(void*) {
  char b[64];
  for (;;) {
    const int n = usb_serial_jtag_read_bytes(b, sizeof b, pdMS_TO_TICKS(10));
    if (n > 0) cable.feed(b, n);
    cable.send();
  }
}
void startCable() {
  usb_serial_jtag_driver_config_t c = {};
  c.tx_buffer_size = 4096, c.rx_buffer_size = 512;
  if (usb_serial_jtag_driver_install(&c) != ESP_OK) return;
  usb_serial_jtag_vfs_use_driver();  // los mensajes pasan por la misma cola: no parten las lineas de las respuestas
  const bool ok = cable.begin(&game, &controls, [](const char* s, int n) {
    for (int i = 0; i < 40 && usb_serial_jtag_write_bytes(s, (size_t)n, pdMS_TO_TICKS(50)) == 0; ++i) {}
  });
  if (ok) spawn(cableTask, "cable", 4096, 2, 1);
}
[[noreturn]] void fail(const char* what, const char* why) {
  static uint16_t* px = nullptr;
  if (!px) px = (uint16_t*)bigAlloc(board::kImageW * board::kImageH * 2);
  if (px) {
    const Hud h{px, board::kImageW, board::kImageH};
    h.fill(0, 0, h.w, h.h, 0x0862);
    h.text(12, 40, "GTA RETRO P4", 0xFD8C, 2);
    h.text(12, 74, what);
    h.text(12, 88, why, 0xAD55);
    board::waitImage();
    board::present(px);
    board::backlight(80);
  }
  for (;;) {
    ESP_LOGE(TAG, "%s: %s", what, why);
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
}
void report() {  // una linea cada 5 s por el puerto serie
  const PerfMonitor& p = game.perf;
  const MemoryInfo m = game.plat->memory();
  auto ms = [&](Phase k) { return (double)p.avg[(int)k] / 1000; };
  ESP_LOGI(TAG, "%.1f FPS | logica %.1f prep %.1f geo %.1f dibujo %.1f menus %.1f espera %.1f total %.1f pico %.1f ms | detalle %.2f tri %d | perdidos %lu | interna %lu/%lu KB, PSRAM %lu/%lu KB | audio sin datos %lu",
           (double)p.fps, ms(Phase::Logic), ms(Phase::Prepare), ms(Phase::Geometry), ms(Phase::Raster), ms(Phase::Overlay), ms(Phase::Present), ms(Phase::Total),
           (double)p.peak[(int)Phase::Total] / 1000, (double)game.lod.value, game.gfx()->stats().trisOut, (unsigned long)p.lost, (unsigned long)(m.fastFree >> 10), (unsigned long)(m.fastMin >> 10),
           (unsigned long)(m.bigFree >> 10), (unsigned long)(m.bigMin >> 10), (unsigned long)game.audio.stats.underruns.load());
}
}  // namespace

extern "C" void app_main() {
  memoria::begin();
  packAlloc = [](size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); };
  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) nvs_flash_erase(), nvs_flash_init();  // solo ajustes: nunca partidas
  static UsbFs drive("/usb"), extra("/usb2");
  static UsbFs* const drives[] = {&drive, &extra};
  static BoardPlatform plat(&drive, &extra);
  ESP_LOGI(TAG, "GTA Retro P4, version %s", GP4_BUILD);
  plat.readCrash();
  if (const char* s = board::initDisplay()) fail("Pantalla", s);  // al menos queda el aviso por serie
  if (!game.begin(&plat)) fail("Memoria", "No hay sitio para el motor. Mira el puerto serie.");
  board::setPace(2);  // 60 Hz / 2 = 30 imagenes por segundo, siempre al compas de la pantalla

  helperDone = xSemaphoreCreateBinary();
  if (!helperDone || xTaskCreatePinnedToCore(helper, "dibujo1", 8192, nullptr, 5, &helperTask, 1) != pdPASS) fail("Memoria", "tarea del segundo nucleo");
  if ((plat.sound = board::initAudio(kAudioRate))) ESP_LOGE(TAG, "sonido: %s. El juego sigue sin sonido.", plat.sound);
  xTaskCreatePinnedToCore(audioTask, "sonido", 4096, nullptr, 12, nullptr, 1);
  if ((plat.touch = board::initTouch())) spawn(touchTask, "tactil", 3072, 7, 0);
  if (const char* s = ::usb.begin(game.cfg.usbMode, &controls, drives, 2)) fail("USB", s);
  if (!spawn(storageTask, "archivos", 8192, 3, 1)) fail("Memoria", "tarea de archivos");
  if (::usb.status.console) startCable();
  vTaskPrioritySet(nullptr, 5);
  esp_task_wdt_add(nullptr);
  ESP_LOGI(TAG, "libre: interna %lu KB, PSRAM %lu KB", (unsigned long)(plat.memory().fastFree >> 10), (unsigned long)(plat.memory().bigFree >> 10));

  int64_t last = esp_timer_get_time(), said = last;
  float owed = 0;
  for (;;) {
    // El tiempo avanza en pasos exactos de 1/60 s, como la pantalla: el movimiento no tiembla.
    const int64_t t0 = esp_timer_get_time();
    owed += (float)(t0 - last) * 1e-6f;
    const int64_t frameStart = last;
    last = t0;
    int steps = (int)lroundf(owed * 60);
    steps = steps < 1 ? 1 : steps > 6 ? 6 : steps;
    const float dt = (float)steps / 60;
    owed = fminf(fmaxf(owed - dt, -.02f), .02f);
    PerfMonitor& perf = game.perf;
    if (frameStart != t0) perf.endFrame((uint32_t)(t0 - frameStart));

    cable.before(dt);
    game.update(dt, controls.take(game.cfg));
    const int64_t t1 = esp_timer_get_time();
    perf.add(Phase::Logic, (uint32_t)(t1 - t0));
    int64_t t4 = t1, wait = 0;
    if (game.scene()) {
      game.gfx()->endScene();
      const int64_t t2 = esp_timer_get_time();
      both(JOB_GEOMETRY);
      const int64_t t3 = esp_timer_get_time();
      board::waitImage();  // la imagen anterior ya esta copiada a la pantalla
      wait = esp_timer_get_time() - t3;
      both(JOB_RASTER);
      t4 = esp_timer_get_time();
      perf.add(Phase::Prepare, (uint32_t)(t2 - t1)), perf.add(Phase::Geometry, (uint32_t)(t3 - t2)), perf.add(Phase::Raster, (uint32_t)(t4 - t3 - wait));
    } else {
      board::waitImage();
      t4 = esp_timer_get_time();
      wait = t4 - t1;
    }
    game.overlay(dt);
    const int64_t t5 = esp_timer_get_time();
    cable.after();
    board::present(game.pixels());
    const int64_t t6 = esp_timer_get_time();
    perf.add(Phase::Overlay, (uint32_t)(t5 - t4)), perf.add(Phase::Present, (uint32_t)(t6 - t5 + wait));
    if (t6 - t0 < 1000) vTaskDelay(1);
    static bool lit = false;
    if (!lit) lit = true, plat.brightness(game.cfg.bright);  // la luz se enciende con la primera imagen
    esp_task_wdt_reset();
    if (t6 - said > 5000000) said = t6, reportDue = true;
  }
}
