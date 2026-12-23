// Radio por el ESP32-C6 (ESP-Hosted sobre SDIO), HTTP y hora.
//
// Todo lo de la clase C6 lo llama la tarea "red" (os/net/connect), salvo los avisos, que llegan en las
// tareas de ESP-IDF y solo dejan una nota en la cola. Lo que se corrige aqui de ESP-Hosted, y por que,
// esta en docs/CONECTIVIDAD_C6.md.
#include <atomic>
#include <cstring>
#include <sys/time.h>
#include <type_traits>
#include "board_hal.h"
#include "driver/gpio.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_hosted.h"
#include "esp_hosted_os_abstraction.h"
#include "esp_hosted_ota.h"
#include "esp_http_client.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "esp_wifi_remote.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"
// ESP-Hosted se inicia en un constructor, antes de app_main. Se intercepta para no gastar memoria ni
// tocar el C6 hasta que el usuario enciende el Wi-Fi.
static bool hostedAllowed = false;
extern "C" int __real_esp_hosted_init(void);
extern "C" int __wrap_esp_hosted_init(void) { return hostedAllowed ? __real_esp_hosted_init() : 0; }
namespace board_os {
namespace {
constexpr gpio_num_t kReset = GPIO_NUM_54;  // a 0, el C6 esta parado
QueueHandle_t notes = nullptr;
std::atomic<bool> linkUp{false}, failed{false}, ready{false}, online{false}, assoc{false}, leaving{false};
void push(const Radio::Event& e) {
  static_assert(std::is_trivially_copyable_v<Radio::Event>);
  if (notes) xQueueSend(notes, &e, 0);
}
// El controlador repite el mismo fallo en cada intento: se avisa una vez por enlace
void broken() {
  online = false;
  if (!failed.exchange(true) && ready) push({Radio::Event::LinkLost});
}
void onEvent(void*, esp_event_base_t b, int32_t id, void* data) {
  if (b == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) assoc = true;
  if (b == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    const int r = ((wifi_event_sta_disconnected_t*)data)->reason;
    assoc = online = false;
    if (leaving.exchange(false) && r == WIFI_REASON_ASSOC_LEAVE) return;  // lo hemos pedido nosotros
    push({Radio::Event::Disconnected, r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT, r == WIFI_REASON_NO_AP_FOUND});
    logf("red: desconexion, motivo %d", r);
  }
  if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    Radio::Event e = {Radio::Event::GotIp};
    e.ip.fmt(IPSTR, IP2STR(&((ip_event_got_ip_t*)data)->ip_info.ip));
    online = true, push(e);
  }
  if (b == ESP_HOSTED_EVENT) {
    if (id == ESP_HOSTED_EVENT_TRANSPORT_UP) linkUp = true;
    if (id == ESP_HOSTED_EVENT_TRANSPORT_FAILURE) broken();
    // El C6 avisa cada vez que arranca. La primera es la nuestra; despues, es que se ha reiniciado solo
    if (id == ESP_HOSTED_EVENT_CP_INIT && ready && !failed.exchange(true)) online = false, push({Radio::Event::ModuleReset});
  }
}
// ESP-Hosted pide sus servicios al sistema por una tabla. Se cambian tres:
//   crear tarea     pilas en PSRAM: son 24 KB de memoria interna que necesita el juego
//   cancelar tarea  la suya no devuelve la pila si estaba en PSRAM
//   reiniciar       ante un fallo reiniciaba la consola entera; aqui solo se avisa y se rehace el enlace
void* makeTask(const char* name, uint32_t prio, uint32_t stack, void (*fn)(void const*), void* arg) {
  TaskHandle_t t = nullptr;
  return xTaskCreatePinnedToCoreWithCaps((TaskFunction_t)fn, name, stack, arg, prio, &t, tskNO_AFFINITY, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS ? t : nullptr;
}
int dropTask(void* t) {
  if (t) vTaskDeleteWithCaps((TaskHandle_t)t);
  return t ? 0 : -1;
}
int noRestart() { return broken(), 0; }

class C6 : public Radio {
 public:
  bool up(std::string& why) override {
    if (!prepare()) return why = L("La red no se ha podido iniciar.", "The network could not start."), false;
    linkUp = failed = ready = online = assoc = leaving = false;
    version_ = "", number_ = 0;
    {
      // ESP-IDF no protege el arranque y el cierre del controlador SDMMC, que la MicroSD y el C6
      // comparten: montar una tarjeta a la vez lo cerraba debajo de ESP-Hosted, que acababa en assert().
      Lock l(sdmmcLock());
      hostedAllowed = true;
      inited_ = esp_hosted_init() == ESP_OK;
      hostedAllowed = false;
      if (inited_) esp_hosted_connect_to_slave();  // siempre dice que si: lo que vale es el aviso
    }
    // Tras un primer fallo, sus reintentos quedan agotados para siempre: se espera aqui
    for (int i = 0; i < 250 && inited_ && !linkUp && !failed; ++i) vTaskDelay(pdMS_TO_TICKS(20));
    if (!linkUp || failed) return down(), why = L("El módulo Wi-Fi (ESP32-C6) no contesta.", "The Wi-Fi module (ESP32-C6) does not answer."), false;
    esp_hosted_coprocessor_fwver_t v = {};
    if (esp_hosted_get_coprocessor_fwversion(&v) == ESP_OK) {
      version_.fmt("%lu.%lu.%lu", (unsigned long)v.major1, (unsigned long)v.minor1, (unsigned long)v.patch1), number_ = v.major1 * 1000 + v.minor1;
      logf("ESP32-C6: firmware %s", (const char*)version_);
    }
    const wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&c) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || !wake())
      return down(), why = L("El módulo Wi-Fi no acepta órdenes. Puede necesitar una actualización.", "The Wi-Fi module rejects commands. It may need an update."), false;
    vTaskDelay(pdMS_TO_TICKS(100));  // que llegue el aviso de su propio arranque
    ready = true;
    if (failed) return down(), why = L("El módulo Wi-Fi se ha caído al encenderse.", "The Wi-Fi module failed while turning on."), false;
    return true;
  }
  void down() override {
    ready = online = assoc = false;
    // lwIP tiene que soltar la interfaz antes: lo que enviase despues acabaria en memoria liberada
    if (sta_) esp_netif_action_disconnected(sta_, nullptr, 0, nullptr), esp_netif_action_stop(sta_, nullptr, 0, nullptr);
    if (!inited_) return;
    // Con el C6 parado, las ordenes a medias caducan y nadie se queda con el cerrojo del SDMMC
    gpio_set_level(kReset, 0);
    vTaskDelay(pdMS_TO_TICKS(400));
    Lock l(sdmmcLock());
    esp_wifi_remote_channel_set(WIFI_IF_STA, nullptr, nullptr), esp_wifi_remote_channel_set(WIFI_IF_AP, nullptr, nullptr);
    esp_hosted_deinit();
    inited_ = false;
  }
  bool sleep() override { return esp_wifi_stop() == ESP_OK; }
  bool wake() override {
    if (esp_wifi_start() != ESP_OK) return false;
    esp_wifi_set_ps(WIFI_PS_NONE);  // con ahorro de energia, las conexiones parecen vivas y no contestan
    return true;
  }
  bool join(const char* ssid, const char* pass) override {
    wifi_config_t c = {};
    memcpy(c.sta.ssid, ssid, strnlen(ssid, sizeof c.sta.ssid)), memcpy(c.sta.password, pass, strnlen(pass, sizeof c.sta.password));
    c.sta.threshold.authmode = *pass ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    c.sta.pmf_cfg.capable = true;
    leaving = false;
    return esp_wifi_set_config(WIFI_IF_STA, &c) == ESP_OK && esp_wifi_connect() == ESP_OK;
  }
  void leave() override {
    online = false, leaving = true;
    esp_wifi_disconnect();
    for (int i = 0; i < 50 && assoc; ++i) vTaskDelay(pdMS_TO_TICKS(10));
  }
  bool scan(std::vector<WifiNet>& o) override {
    wifi_scan_config_t c = {};
    uint16_t n = 0;
    if (esp_wifi_scan_start(&c, true) != ESP_OK || esp_wifi_scan_get_ap_num(&n) != ESP_OK) return false;
    std::vector<wifi_ap_record_t> l(n < 30 ? n : 30);
    n = (uint16_t)l.size();
    if (n && esp_wifi_scan_get_ap_records(&n, l.data()) != ESP_OK) return false;
    for (int i = 0; i < n; ++i) o.push_back({(const char*)l[(size_t)i].ssid, l[(size_t)i].rssi, l[(size_t)i].authmode == WIFI_AUTH_OPEN});
    return true;
  }
  int rssi() override {
    wifi_ap_record_t a;
    return esp_wifi_sta_get_ap_info(&a) == ESP_OK ? a.rssi : 0;
  }
  bool event(Event& e) override {
    if (!notes || !xQueueReceive(notes, &e, 0)) return false;
    static bool clock = false;
    if (e.type == Event::GotIp && !clock) {  // la hora, cuando ya hay red
      const esp_sntp_config_t s = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
      clock = esp_netif_sntp_init(&s) == ESP_OK;
    }
    return true;
  }
  Str<24> moduleVersion() override { return version_; }
  bool moduleOld() override { return number_ && number_ < 2012; }
  bool flashBegin() override { return esp_hosted_slave_ota_begin() == ESP_OK; }
  bool flashWrite(const void* p, uint32_t n) override { return esp_hosted_slave_ota_write((uint8_t*)p, n) == ESP_OK; }
  bool flashEnd() override {
    if (esp_hosted_slave_ota_end() != ESP_OK) return false;
    // Los firmwares anteriores al 2.6 se activan solos al terminar y no conocen esta orden
    return esp_hosted_slave_ota_activate() == ESP_OK || !number_ || number_ < 2006;
  }

 private:
  bool prepare() {  // una vez por arranque: esto no se deshace
    if (sta_) return true;
    if (!notes) notes = xQueueCreate(16, sizeof(Event));
    const esp_err_t e = esp_netif_init(), f = esp_event_loop_create_default();
    if (!notes || e != ESP_OK || (f != ESP_OK && f != ESP_ERR_INVALID_STATE)) return false;
    static hosted_osi_funcs_t own = g_hosted_osi_funcs;
    own._h_thread_create = makeTask, own._h_thread_cancel = dropTask, own._h_restart_host = noRestart;
    g_h.funcs = &own;
    if (esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr) != ESP_OK || esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr) != ESP_OK ||
        esp_event_handler_register(ESP_HOSTED_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr) != ESP_OK) return false;
    return (sta_ = esp_netif_create_default_wifi_sta()) != nullptr;
  }
  esp_netif_t* sta_ = nullptr;
  bool inited_ = false;
  Str<24> version_;
  uint32_t number_ = 0;  // 2.13 -> 2013
} c6;
class Body : public HttpBody {
 public:
  explicit Body(esp_http_client_handle_t c) : c_(c) {}
  ~Body() override { esp_http_client_close(c_), esp_http_client_cleanup(c_); }
  int read(void* p, int n) override {
    const int r = esp_http_client_read(c_, (char*)p, n);
    return r < 0 ? -1 : r == 0 && !esp_http_client_is_complete_data_received(c_) ? -1 : r;
  }

 private:
  esp_http_client_handle_t c_;
};
}  // namespace
Radio& BoardHal::radio() { return c6; }
HttpBody* BoardHal::httpGet(const char* url, uint64_t offset, std::string& e) {
  if (!online) return e = L("No hay conexión.", "No connection."), nullptr;
  esp_http_client_config_t c = {};
  c.url = url, c.timeout_ms = 12000, c.buffer_size = 4096, c.buffer_size_tx = 1024, c.crt_bundle_attach = esp_crt_bundle_attach, c.user_agent = "SunPlayOS/1.0", c.keep_alive_enable = true;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  if (!h) return e = L("No hay memoria.", "Out of memory."), nullptr;
  if (offset) {
    char r[40];
    snprintf(r, sizeof r, "bytes=%llu-", (unsigned long long)offset);
    esp_http_client_set_header(h, "Range", r);
  }
  auto* b = new Body(h);
  for (int hop = 0; hop < 5; ++hop) {
    esp_err_t r = esp_http_client_open(h, 0);
    if (r != ESP_OK) {
      e = r == ESP_ERR_HTTP_CONNECT ? L("No se puede conectar con el servidor.", "Cannot connect to the server.") : format("%s (%s)", L("Error de conexión", "Connection error"), esp_err_to_name(r));
      return delete b, nullptr;
    }
    b->length = esp_http_client_fetch_headers(h), b->status = esp_http_client_get_status_code(h);
    if (b->status != 301 && b->status != 302 && b->status != 303 && b->status != 307 && b->status != 308) return b;
    if (esp_http_client_set_redirection(h) != ESP_OK) break;
    esp_http_client_close(h);
  }
  return e = L("Demasiadas redirecciones.", "Too many redirects."), delete b, nullptr;
}
int64_t BoardHal::now() {
  timeval t;
  gettimeofday(&t, nullptr);
  return t.tv_sec > 1700000000 ? (int64_t)t.tv_sec : 0;  // al encender, el reloj empieza en 1970
}
void BoardHal::setTime(int64_t s) {
  const timeval t = {(time_t)s, 0};
  settimeofday(&t, nullptr);
}
}  // namespace board_os
