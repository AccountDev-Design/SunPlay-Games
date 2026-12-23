// SunPlay OS en la placa GUITION JC4880P443C_I_W_Y.
//
//   Nucleo 0  interfaz (o el juego), pantalla, USB
//   Nucleo 1  archivos, instalaciones y red; la otra mitad del juego
#include "board_hal.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "nvs_flash.h"
#include "os/base/sha256.h"
#include "os/ui/ui.h"
using namespace board_os;
namespace {
BoardHal hal;
// Contiene variables atomicas: en memoria interna, no en la PSRAM.
alignas(System) uint8_t systemMem[sizeof(System)];
[[noreturn]] void halt(const char* what, const char* why) {
  for (;;) {
    ESP_LOGE("sunplay", "%s: %s", what, why);
    sleepMs(5000);
  }
}
}  // namespace
extern "C" void app_main() {
  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) nvs_flash_erase(), nvs_flash_init();  // solo ajustes: nunca partidas
  if (const char* why = hal.begin()) halt("pantalla", why);
#ifdef SUNPLAY_PUBLIC_KEY
  static uint8_t key[64];
  if (unhex(SUNPLAY_PUBLIC_KEY, key, 64)) officialKey = key;
#endif
  auto& sys = *new (systemMem) System(hal);
  sys.begin();
  static auto* ui = new ui::Ui(sys);
  if (!ui->begin()) halt("interfaz", "sin memoria");
  hal.backlight(sys.settings.brightness);
  ESP_LOGI("sunplay", "SunPlay OS %s, %s", kOsVersion, (const char*)hal.machine().chip);
  // La interfaz ya anima el logotipo mientras se buscan unidades y mandos
  taskStart([](void*) {
    esp_task_wdt_add(nullptr);
    for (;;) {
      ui->frame();
      if (esp_task_wdt_reset() == ESP_ERR_NOT_FOUND) esp_task_wdt_add(nullptr);  // por si otra pieza reinicia el vigilante
    }
  }, nullptr, {"interfaz", 16384, 6, 0, true});
  uint8_t hub = 0;
  hal.kvGet("modo_usb", &hub, 1);
  startDrives(sys, hub == 1);
}
