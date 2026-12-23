#include <algorithm>
#include <cstring>
#include "board.h"
#include "board_hal.h"
#include "driver/gpio.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_app_desc.h"
#include "esp_cache.h"
#include "esp_chip_info.h"
#include "esp_core_dump.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_private/esp_clk.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "sunplay/spx.h"
// El unico bloque interno grande (en 0x4FF40000). Estatico, como en el firmware del juego: pedido al
// arrancar no cabe. Es de la interfaz, o del juego en marcha.
alignas(128) static uint8_t arenaBlock[230400];
namespace board_os {
void onInternalStack(const std::function<void()>& f) {
  struct Call {
    const std::function<void()>* f;
    void* done;
  } c = {&f, semNew(1, 0)};
  if (taskStart([](void* a) { auto& k = *(Call*)a; (*k.f)(), semGive(k.done); }, &c, {"flash", 6144, 5, 0, false})) semTake(c.done, kForever);
  else logf("sin memoria interna para una operacion de Flash");
  semFree(c.done);
}
const char* BoardHal::begin() {
  if (const char* e = board::initDisplay()) return e;
  board::waitImage();  // el primer turno: a partir de aqui, un present() por cada waitImage()
  return nullptr;
}
void BoardHal::present(const uint16_t* p, int w, int h) { board::present(p, w, h); }
void BoardHal::waitImage() { board::waitImage(); }
void BoardHal::setPace(int r) { board::setPace(r); }
void BoardHal::backlight(int p) { board::backlight(p); }
DisplayStats BoardHal::displayStats() {
  const board::DisplayStats d = board::displayStats();
  return {d.shown, d.refreshes, d.errors, (uint32_t)d.ppaUs};
}
bool BoardHal::audioOpen(uint32_t rate) {
  static int state = 0;  // 0 sin iniciar, 1 bien, -1 no hay
  if (!state) {
    const char* e = board::initAudio((int)rate);
    state = e ? -1 : 1;
    if (e) logf("sonido: %s", e);
    return !e;
  }
  return state > 0 && board::audioRate((int)rate);
}
bool BoardHal::audioWrite(const int16_t* p, uint32_t n) { return board::playAudio(p, (int)n); }
void BoardHal::codeReady(void* p, size_t n) {
  // Lo escrito pasa de la cache de datos a la memoria, y la de instrucciones olvida lo que tuviera
  n = (n + 127) & ~(size_t)127;
  esp_cache_msync(p, n, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
  esp_cache_msync(p, n, ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST);
  asm volatile("fence.i");
}
uint16_t BoardHal::moduleMachine() { return SPX_RV32IMAFC; }
void* BoardHal::arena(uint32_t& n) { return n = sizeof arenaBlock, arenaBlock; }
Memory BoardHal::memory() {
  Memory m;
  m.fastFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL), m.fastMin = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), m.fastTotal = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
  m.bigFree = heap_caps_get_free_size(MALLOC_CAP_SPIRAM), m.bigMin = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM), m.bigTotal = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  return m;
}
void BoardHal::tasks(std::vector<TaskInfo>& out) {
  static std::vector<std::pair<uint32_t, uint32_t>> before;  // numero de tarea y tiempo de la lectura anterior
  static uint32_t totalBefore = 0;
  std::vector<TaskStatus_t> l(uxTaskGetNumberOfTasks() + 4);
  uint32_t total = 0;
  l.resize(uxTaskGetSystemState(l.data(), l.size(), &total));
  const uint32_t dt = total - totalBefore;
  std::vector<std::pair<uint32_t, uint32_t>> now;
  out.clear();
  for (const TaskStatus_t& t : l) {
    TaskInfo i;
    i.name = t.pcTaskName, i.prio = (int)t.uxCurrentPriority, i.core = xTaskGetCoreID(t.xHandle) == tskNO_AFFINITY ? -1 : (int)xTaskGetCoreID(t.xHandle), i.stackFree = t.usStackHighWaterMark;
    for (const auto& b : before)
      if (b.first == t.xTaskNumber && dt) i.cpu = (int)((uint64_t)(t.ulRunTimeCounter - b.second) * 1000 / dt);
    now.emplace_back(t.xTaskNumber, t.ulRunTimeCounter);
    out.push_back(i);
  }
  before = std::move(now), totalBefore = total;
}
int BoardHal::cpuLoad(int core) {
  static uint32_t idle[2];
  static int64_t at[2];
  const uint32_t r = ulTaskGetIdleRunTimeCounterForCore(core);
  const int64_t t = esp_timer_get_time(), dt = t - at[core];
  const int v = at[core] && dt > 0 ? 100 - (int)std::min<int64_t>(100, (int64_t)(r - idle[core]) * 100 / dt) : -1;
  idle[core] = r, at[core] = t;
  return v;
}
const Machine& BoardHal::machine() {
  static Machine m;
  if (m.mhz) return m;
  esp_chip_info_t c;
  esp_chip_info(&c);
  m.board = "GUITION JC4880P443C_I_W_Y";
  m.chip.fmt("ESP32-P4 rev. %d.%d", c.revision / 100, c.revision % 100);
  m.mhz = (uint32_t)esp_clk_cpu_freq() / 1000000;
  esp_flash_get_size(nullptr, &m.flashBytes);
  m.firmware.fmt("%s (%.8s)", kOsVersion, esp_app_get_description()->version), m.idf = esp_get_idf_version();
  return m;
}

// ---- Ajustes en NVS -------------------------------------------------------------------------
int BoardHal::kvGet(const char* k, void* p, size_t n) {
  nvs_handle_t h;
  if (nvs_open("sunplay", NVS_READONLY, &h) != ESP_OK) return -1;
  const bool ok = nvs_get_blob(h, k, p, &n) == ESP_OK;
  return nvs_close(h), ok ? (int)n : -1;
}
bool BoardHal::kvSet(const char* k, const void* p, size_t n) {
  nvs_handle_t h;
  if (nvs_open("sunplay", NVS_READWRITE, &h) != ESP_OK) return false;
  const bool ok = nvs_set_blob(h, k, p, n) == ESP_OK && nvs_commit(h) == ESP_OK;
  return nvs_close(h), ok;
}
void BoardHal::kvErase(const char* k) {
  nvs_handle_t h;
  if (nvs_open("sunplay", NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_erase_key(h, k) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}
bool BoardHal::space(const char* root, uint64_t& t, uint64_t& f) { return esp_vfs_fat_info(root, &t, &f) == ESP_OK; }

// ---- Energia ----------------------------------------------------------------------------------
BootReason BoardHal::bootReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_PANIC: return BootReason::Crash;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return BootReason::Watchdog;
    case ESP_RST_BROWNOUT: return BootReason::Brownout;
    case ESP_RST_SW: return BootReason::Restart;
    default: return BootReason::Power;
  }
}
std::string BoardHal::crashReport() {
  std::string s;
  onInternalStack([&] {
    static esp_core_dump_summary_t c;
    if (esp_core_dump_image_check() == ESP_OK && esp_core_dump_get_summary(&c) == ESP_OK) s = format("%s: %.15s, %08lX", L("Detalle", "Details"), c.exc_task, (unsigned long)c.exc_pc);
  });
  return s;
}
void BoardHal::restart() {
  stopUsb();
  board::backlight(0);
  esp_restart();
}
void BoardHal::sleep() {
  // La placa no puede cortarse la corriente: pantalla y amplificador apagados y a esperar.
  board::backlight(0);
  gpio_set_level(GPIO_NUM_11, 0);
  constexpr gpio_num_t kBoot = GPIO_NUM_35;
  gpio_config_t g = {};
  g.pin_bit_mask = 1ull << kBoot, g.mode = GPIO_MODE_INPUT, g.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&g);
  vTaskDelay(pdMS_TO_TICKS(300));
  // Sin nada que hacer, los nucleos paran entre interrupciones. El reposo profundo del chip gastaria
  // menos, pero su codigo ocupa 15 KB de memoria interna que hacen falta para jugar.
  while (gpio_get_level(kBoot)) vTaskDelay(pdMS_TO_TICKS(50));
  stopUsb();
  esp_restart();
}
int BoardHal::batteryMillivolts() {
  static adc_oneshot_unit_handle_t u;
  static adc_cali_handle_t cal;
  static int state = 0;
  constexpr adc_channel_t kCh = ADC_CHANNEL_4;  // GPIO 53, divisor 68 k / 100 k del esquema
  if (!state) {
    adc_oneshot_unit_init_cfg_t c = {};
    c.unit_id = ADC_UNIT_2;
    adc_oneshot_chan_cfg_t ch = {};
    ch.atten = ADC_ATTEN_DB_12, ch.bitwidth = ADC_BITWIDTH_DEFAULT;
    state = adc_oneshot_new_unit(&c, &u) == ESP_OK && adc_oneshot_config_channel(u, kCh, &ch) == ESP_OK ? 1 : -1;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t f = {};
    f.unit_id = ADC_UNIT_2, f.chan = kCh, f.atten = ADC_ATTEN_DB_12, f.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (state > 0 && adc_cali_create_scheme_curve_fitting(&f, &cal) != ESP_OK) state = -1;
#else
    state = -1;
#endif
  }
  int mv = 0;
  if (state < 0 || adc_oneshot_get_calibrated_result(u, cal, kCh, &mv) != ESP_OK) return -1;
  return mv * 168 / 100;
}

// ---- Actualizaciones: siempre en la particion que no esta en marcha ------------------------------
static esp_ota_handle_t ota = 0;
static const esp_partition_t* target = nullptr;
uint32_t BoardHal::updateRoom() {
  target = esp_ota_get_next_update_partition(nullptr);
  return target ? target->size : 0;
}
bool BoardHal::updateBegin(uint32_t n) { return updateRoom() >= n && esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &ota) == ESP_OK; }
bool BoardHal::updateWrite(const void* p, uint32_t n) { return esp_ota_write(ota, p, n) == ESP_OK; }
bool BoardHal::updateFinish(std::string& e) {
  esp_err_t r = ESP_FAIL;
  onInternalStack([&] {
    r = esp_ota_end(ota);  // comprueba la imagen entera
    esp_app_desc_t d;
    if (r == ESP_OK) r = esp_ota_get_partition_description(target, &d);
    if (r == ESP_OK && strcmp(d.project_name, "sunplay_os")) r = ESP_ERR_INVALID_VERSION;
    if (r == ESP_OK) r = esp_ota_set_boot_partition(target);
  });
  ota = 0;
  if (r != ESP_OK) e = format(L("El firmware no es válido (%s). Sigue la versión actual.", "Invalid firmware (%s). The current version stays."), esp_err_to_name(r));
  return r == ESP_OK;
}
void BoardHal::updateAbort() {
  if (ota) esp_ota_abort(ota);
  ota = 0;
}
bool BoardHal::pendingConfirm() {
  esp_ota_img_states_t s;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY;
}
void BoardHal::confirm() {
  onInternalStack([] { esp_ota_mark_app_valid_cancel_rollback(); });
}
bool BoardHal::canRollback() {
  const esp_partition_t* o = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t d;
  esp_ota_img_states_t s;
  return o && esp_ota_get_partition_description(o, &d) == ESP_OK && !strcmp(d.project_name, "sunplay_os") && (esp_ota_get_state_partition(o, &s) != ESP_OK || (s != ESP_OTA_IMG_INVALID && s != ESP_OTA_IMG_ABORTED));
}
bool BoardHal::rollback() {
  esp_err_t r = ESP_FAIL;
  onInternalStack([&] { r = esp_ota_set_boot_partition(esp_ota_get_next_update_partition(nullptr)); });
  if (r == ESP_OK) restart();
  return false;
}
}  // namespace board_os
