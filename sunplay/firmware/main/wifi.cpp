// Red por el ESP32-C6 (ESP-Hosted sobre SDIO), HTTP y hora.
#include <algorithm>
#include <cstring>
#include <sys/time.h>
#include "board_hal.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_http_client.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
// ESP-Hosted se inicia en un constructor, antes de app_main. Se intercepta para no gastar memoria ni
// tocar el C6 hasta que el usuario enciende el Wi-Fi.
static bool hostedAllowed = false;
extern "C" int __real_esp_hosted_init(void);
extern "C" int __wrap_esp_hosted_init(void) { return hostedAllowed ? __real_esp_hosted_init() : 0; }
namespace board_os {
namespace {
Mutex m;
WifiStatus st;
bool on = false, stackReady = false, netifReady = false;
int tries = 0;
void set(WifiState s, const char* note = nullptr) {
  Lock l(m);
  st.state = s;
  if (note) st.note = note;
}
const char* why(int r) {
  switch (r) {
    case WIFI_REASON_AUTH_FAIL: case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: case WIFI_REASON_HANDSHAKE_TIMEOUT: case WIFI_REASON_AUTH_EXPIRE: return L("Contraseña incorrecta, o la red no responde.", "Wrong password, or the network does not answer.");
    case WIFI_REASON_NO_AP_FOUND: return L("No se encuentra la red. La consola solo usa la banda de 2,4 GHz.", "Network not found. The console only uses the 2.4 GHz band.");
  }
  return L("La red ha rechazado la conexión.", "The network refused the connection.");
}
void onEvent(void*, esp_event_base_t b, int32_t id, void* data) {
  if (b == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    const int r = ((wifi_event_sta_disconnected_t*)data)->reason;
    bool again;
    {
      Lock l(m);
      again = on && st.state != WifiState::Idle && ++tries < 4;
      st.ip = "";
    }
    if (again) esp_wifi_connect();
    else if (st.state != WifiState::Idle) set(WifiState::Failed, why(r));
  } else if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    const auto* e = (ip_event_got_ip_t*)data;
    Lock l(m);
    tries = 0, st.ip.fmt(IPSTR, IP2STR(&e->ip_info.ip)), st.state = WifiState::Online, st.note = "";
  }
}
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
bool BoardHal::wifiPower(bool want) {
  if (want == on) return true;
  if (!want) {
    set(WifiState::Off), on = false;
    esp_wifi_disconnect(), esp_wifi_stop(), esp_wifi_deinit();
    hostedAllowed = false;
    esp_hosted_deinit();
    return true;
  }
  if (!netifReady) {
    netifReady = esp_netif_init() == ESP_OK;
    const esp_err_t e = esp_event_loop_create_default();
    if (!netifReady || (e != ESP_OK && e != ESP_ERR_INVALID_STATE)) return false;
    esp_netif_create_default_wifi_sta();
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr), esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr);
  }
  hostedAllowed = true;
  esp_hosted_coprocessor_fwver_t v = {};
  const wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
  // Si el C6 no contesta, ninguna de estas llamadas debe tumbar la consola: se informa y se sigue sin red
  if (esp_hosted_init() != ESP_OK || esp_hosted_connect_to_slave() != ESP_OK) return hostedAllowed = false, set(WifiState::Absent), false;
  const bool known = esp_hosted_get_coprocessor_fwversion(&v) == ESP_OK;
  if (esp_wifi_init(&c) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_start() != ESP_OK) return set(WifiState::Absent), false;
  on = true, stackReady = true;
  Str<64> n;
  if (known) {
    logf("ESP32-C6: firmware %lu.%lu.%lu", (unsigned long)v.major1, (unsigned long)v.minor1, (unsigned long)v.patch1);
    if (v.major1 < 2 || (v.major1 == 2 && v.minor1 < 12)) n.fmt(L("El C6 lleva la versión %lu.%lu; actualízalo a 2.12 o más.", "The C6 has version %lu.%lu; update it to 2.12 or later."), (unsigned long)v.major1, (unsigned long)v.minor1);
  }
  set(WifiState::Idle, n);
  static bool clock = false;
  if (!clock) {
    clock = true;
    esp_sntp_config_t s = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&s);
  }
  return true;
}
WifiStatus BoardHal::wifi() {
  WifiStatus s;
  {
    Lock l(m);
    s = st;
  }
  if (s.state == WifiState::Online) {
    wifi_ap_record_t a;
    if (esp_wifi_sta_get_ap_info(&a) == ESP_OK) s.rssi = a.rssi;
  }
  return s;
}
bool BoardHal::wifiScan(std::vector<WifiNet>& o) {
  o.clear();
  if (!on) return false;
  wifi_scan_config_t c = {};
  uint16_t n = 0;
  if (esp_wifi_scan_start(&c, true) != ESP_OK || esp_wifi_scan_get_ap_num(&n) != ESP_OK) return false;
  std::vector<wifi_ap_record_t> l(std::min<uint16_t>(n, 30));
  n = (uint16_t)l.size();
  if (!n || esp_wifi_scan_get_ap_records(&n, l.data()) != ESP_OK) return false;
  for (int i = 0; i < n; ++i) {
    const char* s = (const char*)l[(size_t)i].ssid;
    bool have = !*s;
    for (const WifiNet& w : o) have |= w.ssid.is(s);  // la misma red en varios puntos de acceso
    if (!have) o.push_back({s, l[(size_t)i].rssi, l[(size_t)i].authmode == WIFI_AUTH_OPEN});
  }
  return true;
}
bool BoardHal::wifiConnect(const char* ssid, const char* pass) {
  if (!on) return false;
  wifi_config_t c = {};
  memcpy(c.sta.ssid, ssid, strnlen(ssid, sizeof c.sta.ssid)), memcpy(c.sta.password, pass, strnlen(pass, sizeof c.sta.password));
  c.sta.threshold.authmode = *pass ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
  c.sta.pmf_cfg.capable = true;
  set(WifiState::Idle);
  esp_wifi_disconnect();
  {
    Lock l(m);
    tries = 0, st.ssid = ssid, st.state = WifiState::Connecting, st.note = "";
  }
  return esp_wifi_set_config(WIFI_IF_STA, &c) == ESP_OK && esp_wifi_connect() == ESP_OK;
}
void BoardHal::wifiDisconnect() {
  set(WifiState::Idle);
  if (on) esp_wifi_disconnect();
}
HttpBody* BoardHal::httpGet(const char* url, uint64_t offset, std::string& e) {
  if (wifi().state != WifiState::Online) return e = L("No hay conexión.", "No connection."), nullptr;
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
