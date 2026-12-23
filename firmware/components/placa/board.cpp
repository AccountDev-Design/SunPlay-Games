#include "board.h"
#include <initializer_list>
#include <cstring>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/ledc.h"
#include "driver/ppa.h"
#include "esp_cache.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
namespace board {
namespace {
const char* TAG = "placa";
constexpr gpio_num_t PIN_LCD_RST = GPIO_NUM_5, PIN_LCD_BL = GPIO_NUM_23;
constexpr gpio_num_t PIN_TP_SDA = GPIO_NUM_7, PIN_TP_SCL = GPIO_NUM_8, PIN_TP_RST = GPIO_NUM_3;
constexpr int PANEL_W = 480, PANEL_H = 800;
constexpr float ZOOM = 2.5f;                                   // 320x180: exacto para el PPA (pasos de 1/16)
constexpr int BORDER = (PANEL_W - (int)(kImageH * ZOOM)) / 2;  // franja negra de 15 px a cada lado
struct Frame {
  const uint16_t* px;
  int w, h;
};

// Arranque del ST7701 de este modelo. Tabla y tiempos tomados del sistema
// FlexOS del propietario del proyecto, que ya funciona en esta misma placa.
struct Dcs {
  uint8_t cmd, n;
  uint8_t d[16];
};
const Dcs kInit[] = {
    {0xFF, 5, {0x77, 0x01, 0x00, 0x00, 0x13}},
    {0xEF, 1, {0x08}},
    {0xFF, 5, {0x77, 0x01, 0x00, 0x00, 0x10}},
    {0xC0, 2, {0x63, 0x00}},
    {0xC1, 2, {0x0D, 0x02}},
    {0xC2, 2, {0x10, 0x08}},
    {0xCC, 1, {0x10}},
    {0xB0, 16, {0x80, 0x09, 0x53, 0x0C, 0xD0, 0x07, 0x0C, 0x09, 0x09, 0x28, 0x06, 0xD4, 0x13, 0x69, 0x2B, 0x71}},
    {0xB1, 16, {0x80, 0x94, 0x5A, 0x10, 0xD3, 0x06, 0x0A, 0x08, 0x08, 0x25, 0x03, 0xD3, 0x12, 0x66, 0x6A, 0x0D}},
    {0xFF, 5, {0x77, 0x01, 0x00, 0x00, 0x11}},
    {0xB0, 1, {0x5D}},
    {0xB1, 1, {0x58}},
    {0xB2, 1, {0x87}},
    {0xB3, 1, {0x80}},
    {0xB5, 1, {0x4E}},
    {0xB7, 1, {0x85}},
    {0xB8, 1, {0x21}},
    {0xB9, 2, {0x10, 0x1F}},
    {0xBB, 1, {0x03}},
    {0xBC, 1, {0x00}},
    {0xC1, 1, {0x78}},
    {0xC2, 1, {0x78}},
    {0xD0, 1, {0x88}},
    {0xE0, 3, {0x00, 0x3A, 0x02}},
    {0xE1, 11, {0x04, 0xA0, 0x00, 0xA0, 0x05, 0xA0, 0x00, 0xA0, 0x00, 0x40, 0x40}},
    {0xE2, 13, {0x30, 0x00, 0x40, 0x40, 0x32, 0xA0, 0x00, 0xA0, 0x00, 0xA0, 0x00, 0xA0, 0x00}},
    {0xE3, 4, {0x00, 0x00, 0x33, 0x33}},
    {0xE4, 2, {0x44, 0x44}},
    {0xE5, 16, {0x09, 0x2E, 0xA0, 0xA0, 0x0B, 0x30, 0xA0, 0xA0, 0x05, 0x2A, 0xA0, 0xA0, 0x07, 0x2C, 0xA0, 0xA0}},
    {0xE6, 4, {0x00, 0x00, 0x33, 0x33}},
    {0xE7, 2, {0x44, 0x44}},
    {0xE8, 16, {0x08, 0x2D, 0xA0, 0xA0, 0x0A, 0x2F, 0xA0, 0xA0, 0x04, 0x29, 0xA0, 0xA0, 0x06, 0x2B, 0xA0, 0xA0}},
    {0xEB, 7, {0x00, 0x00, 0x4E, 0x4E, 0x00, 0x00, 0x00}},
    {0xEC, 2, {0x08, 0x01}},
    {0xED, 16, {0xB0, 0x2B, 0x98, 0xA4, 0x56, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xF7, 0x65, 0x4A, 0x89, 0xB2, 0x0B}},
    {0xEF, 6, {0x08, 0x08, 0x08, 0x45, 0x3F, 0x54}},
    {0xFF, 5, {0x77, 0x01, 0x00, 0x00, 0x00}},
    {0x3A, 1, {0x55}},
    {0x36, 1, {0x00}},
    {0x20, 0, {}},
};

esp_lcd_panel_handle_t panel = nullptr;
ppa_client_handle_t ppa = nullptr;
uint8_t* fb[2] = {};
TaskHandle_t presenterTask = nullptr;
QueueHandle_t queue = nullptr;
SemaphoreHandle_t imageFree = nullptr;
volatile uint32_t refreshes = 0, shown = 0, errors = 0;
volatile int pace = 1;
volatile float ppaUs = 0;

// El controlador acaba de empezar un refresco con el framebuffer elegido en el
// ultimo cambio: desde aqui el anterior ya no se lee.
bool IRAM_ATTR onRefresh(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t*, void*) {
  refreshes = refreshes + 1;
  BaseType_t woken = pdFALSE;
  if (presenterTask) vTaskNotifyGiveFromISR(presenterTask, &woken);
  return woken == pdTRUE;
}

void waitRefresh(uint32_t target) {
  while ((int32_t)(refreshes - target) < 0)
    if (!ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200))) {
      errors = errors + 1;  // la pantalla dejo de refrescar: se cuenta y se sigue
      return;
    }
}

void presenter(void*) {
  int back = 1;
  uint32_t flipAt = refreshes - 1;
  int lastW = 0, lastH = 0, clean = 0;
  for (;;) {
    Frame img;
    xQueueReceive(queue, &img, portMAX_DELAY);
    // Ampliacion en pasos de 1/16, que es lo que admite el PPA; 320x180 da 2,5 y 800x480 da 1
    const int k = 16 * PANEL_H / img.w < 16 * PANEL_W / img.h ? 16 * PANEL_H / img.w : 16 * PANEL_W / img.h;
    const float zoom = (float)k / 16;
    waitRefresh(flipAt + 1);  // el framebuffer oculto queda libre
    if (img.w != lastW || img.h != lastH) lastW = img.w, lastH = img.h, clean = 2;
    if (clean) {
      --clean;
      memset(fb[back], 0, PANEL_W * PANEL_H * 2);
      esp_cache_msync(fb[back], PANEL_W * PANEL_H * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    }
    ppa_srm_oper_config_t op = {};
    op.in.buffer = img.px;
    op.in.pic_w = op.in.block_w = (uint32_t)img.w;
    op.in.pic_h = op.in.block_h = (uint32_t)img.h;
    op.in.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
    op.out.buffer = fb[back];
    op.out.buffer_size = PANEL_W * PANEL_H * 2;
    op.out.pic_w = PANEL_W;
    op.out.pic_h = PANEL_H;
    op.out.block_offset_x = (uint32_t)(PANEL_W - img.h * k / 16) / 2;
    op.out.block_offset_y = (uint32_t)(PANEL_H - img.w * k / 16) / 2;
    op.out.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
    op.rotation_angle = PPA_SRM_ROTATION_ANGLE_270;  // antihorario: arriba de la imagen = derecha del panel
    op.scale_x = op.scale_y = zoom;
    op.mode = PPA_TRANS_MODE_BLOCKING;
    const int64_t t0 = esp_timer_get_time();
    const esp_err_t e = ppa_do_scale_rotate_mirror(ppa, &op);
    const float us = (float)(esp_timer_get_time() - t0);
    xSemaphoreGive(imageFree);
    if (e != ESP_OK) {
      errors = errors + 1;
      continue;  // se conserva en pantalla la ultima imagen buena
    }
    ppaUs = ppaUs > 0 ? ppaUs * .95f + us * .05f : us;
    waitRefresh(flipAt + (uint32_t)pace);
    // Solo cambia el indice del framebuffer; el controlador lo toma en el proximo
    // refresco. Se pasa una fila para no recorrer la cache entera: el PPA ya
    // escribe directamente en la memoria.
    esp_lcd_panel_draw_bitmap(panel, 0, 0, PANEL_W, 1, fb[back]);
    flipAt = refreshes;
    shown = shown + 1;
    back ^= 1;
  }
}

void outputPin(gpio_num_t p, int level) {
  gpio_config_t c = {};
  c.pin_bit_mask = 1ull << p;
  c.mode = GPIO_MODE_OUTPUT;
  gpio_config(&c);
  gpio_set_level(p, level);
}

i2c_master_bus_handle_t i2c = nullptr;  // tactil y codec de audio comparten bus
i2c_master_dev_handle_t touchDev = nullptr;
bool openBus() {
  if (i2c) return true;
  i2c_master_bus_config_t bc = {};
  bc.i2c_port = -1;
  bc.sda_io_num = PIN_TP_SDA;
  bc.scl_io_num = PIN_TP_SCL;
  bc.clk_source = I2C_CLK_SRC_DEFAULT;
  bc.glitch_ignore_cnt = 7;
  bc.flags.enable_internal_pullup = true;
  return i2c_new_master_bus(&bc, &i2c) == ESP_OK;
}
bool readReg(uint16_t reg, uint8_t* out, size_t n) {
  const uint8_t a[2] = {(uint8_t)(reg >> 8), (uint8_t)reg};
  return i2c_master_transmit_receive(touchDev, a, 2, out, n, 20) == ESP_OK;
}
}  // namespace

#define STEP(x, msg)                                     \
  do {                                                   \
    const esp_err_t e_ = (x);                            \
    if (e_ != ESP_OK) {                                  \
      ESP_LOGE(TAG, "%s: %s", msg, esp_err_to_name(e_)); \
      return msg;                                        \
    }                                                    \
  } while (0)

const char* initDisplay() {
  outputPin(PIN_LCD_BL, 0);  // a oscuras hasta tener imagen: evita el fogonazo

  esp_ldo_channel_config_t ldo = {};
  ldo.chan_id = 3;
  ldo.voltage_mv = 2500;
  static esp_ldo_channel_handle_t ldoH;
  STEP(esp_ldo_acquire_channel(&ldo, &ldoH), "alimentacion MIPI (LDO 3)");

  esp_lcd_dsi_bus_config_t bus = {};
  bus.num_data_lanes = 2;
  bus.phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT;
  bus.lane_bit_rate_mbps = 500;
  esp_lcd_dsi_bus_handle_t dsi = nullptr;
  STEP(esp_lcd_new_dsi_bus(&bus, &dsi), "bus MIPI-DSI");

  esp_lcd_dbi_io_config_t dbi = {};
  dbi.lcd_cmd_bits = dbi.lcd_param_bits = 8;
  esp_lcd_panel_io_handle_t io = nullptr;
  STEP(esp_lcd_new_panel_io_dbi(dsi, &dbi, &io), "canal de comandos");

  esp_lcd_dpi_panel_config_t dpi = {};
  dpi.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
  dpi.dpi_clock_freq_mhz = 34;  // 576 x 976 puntos: unos 60 Hz
  dpi.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
  dpi.num_fbs = 2;
  dpi.video_timing.h_size = PANEL_W;
  dpi.video_timing.v_size = PANEL_H;
  dpi.video_timing.hsync_pulse_width = 12;
  dpi.video_timing.hsync_back_porch = 42;
  dpi.video_timing.hsync_front_porch = 42;
  dpi.video_timing.vsync_pulse_width = 2;
  dpi.video_timing.vsync_back_porch = 8;
  dpi.video_timing.vsync_front_porch = 166;
  STEP(esp_lcd_new_panel_dpi(dsi, &dpi, &panel), "framebuffers");
  void *a = nullptr, *b = nullptr;
  STEP(esp_lcd_dpi_panel_get_frame_buffer(panel, 2, &a, &b), "direccion de framebuffers");
  fb[0] = (uint8_t*)a;
  fb[1] = (uint8_t*)b;
  for (uint8_t* p : fb) {
    memset(p, 0, PANEL_W * PANEL_H * 2);
    esp_cache_msync(p, PANEL_W * PANEL_H * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
  }

  outputPin(PIN_LCD_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(5));
  gpio_set_level(PIN_LCD_RST, 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(PIN_LCD_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(120));
  STEP(esp_lcd_panel_init(panel), "arranque del panel");
  for (const Dcs& c : kInit) STEP(esp_lcd_panel_io_tx_param(io, c.cmd, c.n ? c.d : nullptr, c.n), "tabla ST7701");
  STEP(esp_lcd_panel_io_tx_param(io, 0x11, nullptr, 0), "salir de reposo");
  vTaskDelay(pdMS_TO_TICKS(120));
  STEP(esp_lcd_panel_io_tx_param(io, 0x29, nullptr, 0), "encender panel");
  vTaskDelay(pdMS_TO_TICKS(20));

  ppa_client_config_t pc = {};
  pc.oper_type = PPA_OPERATION_SRM;
  STEP(ppa_register_client(&pc, &ppa), "PPA");

  queue = xQueueCreate(1, sizeof(Frame));
  imageFree = xSemaphoreCreateBinary();
  if (!queue || !imageFree) return "memoria para la cola de imagen";
  xSemaphoreGive(imageFree);
  // Mismo nucleo que la interrupcion de refresco, y mas prioridad que el dibujo:
  // casi siempre duerme.
  if (xTaskCreatePinnedToCore(presenter, "pantalla", 4096, nullptr, 20, &presenterTask, 0) != pdPASS)
    return "tarea de pantalla";
  esp_lcd_dpi_panel_event_callbacks_t cbs = {};
  cbs.on_frame_buf_complete = onRefresh;
  STEP(esp_lcd_dpi_panel_register_event_callbacks(panel, &cbs, nullptr), "aviso de refresco");

  ledc_timer_config_t lt = {};
  lt.speed_mode = LEDC_LOW_SPEED_MODE;
  lt.duty_resolution = LEDC_TIMER_8_BIT;
  lt.timer_num = LEDC_TIMER_0;
  lt.freq_hz = 20000;
  lt.clk_cfg = LEDC_AUTO_CLK;
  STEP(ledc_timer_config(&lt), "luz de fondo");
  ledc_channel_config_t lc = {};
  lc.gpio_num = PIN_LCD_BL;
  lc.speed_mode = LEDC_LOW_SPEED_MODE;
  lc.channel = LEDC_CHANNEL_0;
  lc.timer_sel = LEDC_TIMER_0;
  STEP(ledc_channel_config(&lc), "luz de fondo");
  return nullptr;
}

void backlight(int percent) {
  const int p = percent < 0 ? 0 : percent > 100 ? 100 : percent;
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(p * 255 / 100));
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void present(const uint16_t* image) { present(image, kImageW, kImageH); }
void present(const uint16_t* image, int w, int h) {
  const Frame f = {image, w, h};
  xQueueSend(queue, &f, portMAX_DELAY);
}
void waitImage() { xSemaphoreTake(imageFree, portMAX_DELAY); }
void setPace(int r) { pace = r < 1 ? 1 : r; }
DisplayStats displayStats() { return {shown, refreshes, errors, ppaUs}; }

bool initTouch() {
  outputPin(PIN_TP_RST, 0);
  vTaskDelay(pdMS_TO_TICKS(10));
  gpio_set_level(PIN_TP_RST, 1);
  vTaskDelay(pdMS_TO_TICKS(100));
  if (!openBus()) return false;
  for (const uint8_t addr : {0x5D, 0x14}) {
    if (i2c_master_probe(i2c, addr, 50) != ESP_OK) continue;
    i2c_device_config_t dc = {};
    dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dc.device_address = addr;
    dc.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(i2c, &dc, &touchDev) != ESP_OK) return false;
    ESP_LOGI(TAG, "tactil GT911 en 0x%02X", addr);
    return true;
  }
  return false;
}

Touch readTouch() {
  Touch t = readTouchScreen();
  t.x = (int)((float)t.x / ZOOM), t.y = (int)((float)(t.y - BORDER) / ZOOM);
  return t;
}
Touch readTouchScreen() {
  static Touch last = {};
  static int64_t lastUs = 0;
  if (!touchDev) return {};
  uint8_t st = 0;
  const int64_t now = esp_timer_get_time();
  if (!readReg(0x814E, &st, 1) || !(st & 0x80)) {
    if (now - lastUs > 150000) last.down = false;  // sin datos nuevos hace rato
    return last;
  }
  uint8_t d[4];
  last.down = (st & 15) > 0 && readReg(0x8150, d, 4);
  if (last.down) {
    const int px = d[0] | d[1] << 8, py = d[2] | d[3] << 8;  // panel en vertical
    last.x = py;
    last.y = PANEL_W - 1 - px;
  }
  lastUs = now;
  const uint8_t clear[3] = {0x81, 0x4E, 0};
  i2c_master_transmit(touchDev, clear, 3, 20);
  return last;
}

// ---- Sonido: codec ES8311 (I2C 0x18) y amplificador NS4150 ------------------------------
// Pines del esquema de la placa. La secuencia de registros es la del controlador es8311 de
// Espressif (esp-bsp, Apache-2.0) para MCLK = 256 x frecuencia y 16 bits.
namespace {
constexpr gpio_num_t PIN_MCLK = GPIO_NUM_13, PIN_BCLK = GPIO_NUM_12, PIN_LRCK = GPIO_NUM_10, PIN_DOUT = GPIO_NUM_9, PIN_AMP = GPIO_NUM_11;
i2s_chan_handle_t tx = nullptr;
i2c_master_dev_handle_t codec = nullptr;
bool put(uint8_t reg, uint8_t v) {
  const uint8_t b[2] = {reg, v};
  return i2c_master_transmit(codec, b, 2, 50) == ESP_OK;
}
bool get(uint8_t reg, uint8_t& v) { return i2c_master_transmit_receive(codec, &reg, 1, &v, 1, 50) == ESP_OK; }
// La secuencia completa; false si algun registro no contesta.
bool setCodec() {
  uint8_t v = 0;
  bool ok = put(0x00, 0x1F);
  vTaskDelay(pdMS_TO_TICKS(20));
  ok = ok && put(0x00, 0x00) && put(0x00, 0x80) && put(0x01, 0x3F);
  ok = ok && get(0x06, v) && put(0x06, (uint8_t)((v & 0xC0) | 3));  // BCLK sin invertir
  ok = ok && get(0x02, v) && put(0x02, v & 7);                      // MCLK sin dividir
  ok = ok && put(0x03, 0x10) && put(0x04, 0x10) && put(0x05, 0x00);
  ok = ok && get(0x07, v) && put(0x07, v & 0xC0) && put(0x08, 0xFF);
  ok = ok && put(0x09, 3 << 2) && put(0x0A, 3 << 2);                // I2S, 16 bits
  ok = ok && put(0x0D, 0x01) && put(0x0E, 0x02) && put(0x12, 0x00) && put(0x13, 0x10) && put(0x1C, 0x6A) && put(0x37, 0x08);
  ok = ok && put(0x32, 0xBF);                                       // 0 dB: el volumen lo pone el mezclador
  return ok;
}
}  // namespace
const char* initAudio(int rate) {
  outputPin(PIN_AMP, 0);  // callado hasta que el codec este listo: evita el chasquido
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  cc.dma_desc_num = 4, cc.dma_frame_num = 256;  // 46 ms a 22 050 Hz
  cc.auto_clear = true;                         // si falta sonido, silencio en vez de zumbido
  STEP(i2s_new_channel(&cc, &tx, nullptr), "canal I2S");
  i2s_std_config_t sc = {};
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)rate);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  sc.gpio_cfg.mclk = PIN_MCLK, sc.gpio_cfg.bclk = PIN_BCLK, sc.gpio_cfg.ws = PIN_LRCK;
  sc.gpio_cfg.dout = PIN_DOUT, sc.gpio_cfg.din = I2S_GPIO_UNUSED;
  STEP(i2s_channel_init_std_mode(tx, &sc), "modo I2S");
  STEP(i2s_channel_enable(tx), "reloj I2S");
  if (!openBus()) return "bus I2C del codec";
  i2c_device_config_t dc = {};
  dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  dc.device_address = 0x18;
  dc.scl_speed_hz = 100000;
  STEP(i2c_master_bus_add_device(i2c, &dc, &codec), "codec ES8311");
  // Tras un reinicio por programa, el codec sigue encendido y puede no contestar a la primera (visto en la placa).
  bool ok = false;
  for (int i = 0; i < 4 && !ok; ++i) {
    if (i) {
      ESP_LOGW(TAG, "el codec no contesta: intento %d", i + 1);
      i2c_master_bus_reset(i2c);
      vTaskDelay(pdMS_TO_TICKS(50));
    }
    ok = setCodec();
  }
  if (!ok) return "registros del codec ES8311";
  gpio_set_level(PIN_AMP, 1);
  return nullptr;
}
bool audioRate(int rate) {
  if (!tx || i2s_channel_disable(tx) != ESP_OK) return false;
  const i2s_std_clk_config_t c = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)rate);  // MCLK sigue a 256 veces: el codec no cambia
  const bool ok = i2s_channel_reconfig_std_clock(tx, &c) == ESP_OK;
  return i2s_channel_enable(tx) == ESP_OK && ok;
}
bool playAudio(const int16_t* stereo, int frames) {
  size_t done = 0;
  return tx && i2s_channel_write(tx, stereo, (size_t)frames * 4, &done, 200) == ESP_OK;
}
}  // namespace board
