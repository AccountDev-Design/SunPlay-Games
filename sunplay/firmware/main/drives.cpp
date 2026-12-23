// Unidades y mandos de la placa: dos conectores USB, tarjeta TF y almacenamiento interno.
//
//   Modo directo       conector rapido: memoria, disco o lo que sea sin concentrador, a 480 Mbit/s;
//                      conector lento: teclado y raton, si al encender no hay un PC en el
//   Modo concentrador  todo por el conector rapido a 12 Mbit/s: la unica forma de mezclar discos y
//                      mandos en un concentrador (docs/09_usb_hub.md)
// Los controladores USB son los corregidos en firmware/components, probados en esta placa con el juego.
#include <cstring>
#include "board.h"
#include "board_hal.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "hal/usb_wrap_ll.h"
#include "os/storage/fat.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#include "sdmmc_cmd.h"
#include "soc/usb_serial_jtag_struct.h"
#include "usb/hid_host.h"
#include "usb/msc_host_vfs.h"
#include "usb/msc_identify.h"
#include "usb/usb_host.h"
#include "wear_levelling.h"
namespace board_os {
namespace {
System* sys = nullptr;
UsbStatus st;
Mutex stLock;
std::atomic<int8_t> port[4] = {-1, -1, -1, -1};
std::atomic<bool> viaHub{false}, tooSlow{false};
bool swapped = false, installed = false;

struct Event {
  enum Type : uint8_t { HidIn, DiskIn, DiskOut, CardDoubt } type;
  uint8_t addr;
  void* handle;
};
QueueHandle_t events = nullptr;
struct HidSlot {
  hid_host_device_handle_t h = nullptr;
  std::atomic<int> dev{-1};
} hid[InputManager::kDevices];
struct Disk {
  msc_host_device_handle_t dev = nullptr;
  msc_host_vfs_handle_t vfs = nullptr;
  char root[8];
} disk[4] = {{nullptr, nullptr, "/usb0"}, {nullptr, nullptr, "/usb1"}, {nullptr, nullptr, "/usb2"}, {nullptr, nullptr, "/usb3"}};
std::atomic<bool> cardDoubt{false};  // ya hay un aviso de la tarjeta en la cola
Mutex diskLock;               // montar y desmontar: gestor y "expulsar" de la interfaz

template <size_t N>
void name(Str<N>& out, const wchar_t* w) {
  char t[N];
  size_t n = 0;
  for (; w[n] && n < N - 1; ++n) t[n] = w[n] >= 32 && w[n] < 127 ? (char)w[n] : '?';
  t[n] = 0, out = t;
}
// ---- Mandos --------------------------------------------------------------------------------
// Llega en la tarea del controlador HID: rapido y sin esperas.
void onReport(hid_host_device_handle_t h, const hid_host_interface_event_t e, void* arg) {
  auto& s = *(HidSlot*)arg;
  if (e == HID_HOST_INTERFACE_EVENT_INPUT_REPORT) {
    uint8_t b[64];
    size_t n = 0;
    if (hid_host_device_get_raw_input_report_data(h, b, sizeof b, &n) == ESP_OK) sys->input.report(s.dev, b, n);
  } else if (e == HID_HOST_INTERFACE_EVENT_DISCONNECTED) {
    sys->input.detach(s.dev.exchange(-1));  // que no quede una tecla pulsada
    hid_host_device_close(h);
    s.h = nullptr;
  }
}
void openHid(hid_host_device_handle_t h) {
  HidSlot* s = nullptr;
  for (HidSlot& q : hid)
    if (!q.h && !s) s = &q;
  hid_host_dev_params_t par = {};
  if (!s || hid_host_device_get_params(h, &par) != ESP_OK) return;
  const hid_host_device_config_t cfg = {onReport, s};
  if (hid_host_device_open(h, &cfg) != ESP_OK) return;
  s->h = h;
  hid_host_dev_info_t info = {};
  hid_host_get_device_info(h, &info);
  Str<40> nm;
  name(nm, info.iProduct);
  size_t n = 0;
  const uint8_t* d = hid_host_get_report_descriptor(h, &n);
  const bool bootable = par.sub_class == HID_SUBCLASS_BOOT_INTERFACE;
  const int boot = !bootable ? 0 : par.proto == HID_PROTOCOL_KEYBOARD ? 1 : par.proto == HID_PROTOCOL_MOUSE ? 2 : 0;
  const int dev = sys->input.attach(d, n, boot, nm);
  bool ok = dev >= 0;
  if (ok && bootable) {
    const bool old = sys->input.needsBoot(dev);
    const esp_err_t e = hid_class_request_set_protocol(h, old ? HID_REPORT_PROTOCOL_BOOT : HID_REPORT_PROTOCOL_REPORT);  // algunos arrancan en modo BIOS
    ok = !old || e == ESP_OK;
    if (boot == 1) hid_class_request_set_idle(h, 0, 0);
  }
  s->dev = dev;
  if (!ok || hid_host_device_start(h) != ESP_OK) {
    logf("usb: interfaz HID %d sin uso (%s)", par.iface_num, (const char*)nm);
    sys->input.detach(s->dev.exchange(-1));
    hid_host_device_close(h);
    s->h = nullptr;
    return;
  }
  logf("usb: mando %04X:%04X %s, interfaz %d", info.VID, info.PID, (const char*)nm, par.iface_num);
  HidDecoder t;
  if (!d || !t.parse(d, n)) t.boot(boot == 1);
  Lock l(stLock);
  if (t.keyboard()) st.keyboard = (const char*)nm;
  if (t.mouse()) st.mouse = (const char*)nm;
}

// ---- Discos -----------------------------------------------------------------------------------
void mountDisk(int k) {
  Disk& s = disk[k];
  msc_host_device_info_t info = {};
  msc_host_get_device_info(s.dev, &info);
  DriveInfo d;
  d.root = s.root, d.bytes = (uint64_t)info.sector_count * info.sector_size, d.slow = st.hubMode;
  name(d.name, info.iProduct);
  msc_identity_t id;
  if (msc_host_identify(s.dev, &id) == ESP_OK) {
    if (d.name.empty()) d.name.fmt("%s %s", id.vendor, id.product);
    if (id.rotation == 1) d.kind = DriveKind::Ssd;
    else if (id.rotation > 1024) d.kind = DriveKind::Hdd;
    else if (id.removable && (strstr(id.product, "SD") || strstr(id.product, "MMC") || strstr(id.product, "Card") || strstr(id.product, "CARD"))) d.kind = DriveKind::Sd;
  }
  if (d.name.empty()) d.name = kindName(d.kind);
  auto bad = [&](const std::string& w) { logf("usb: %s: %s", s.root, w.c_str()), sys->events.post(Ev::DriveBad, k, std::string(d.name) + ": " + w); };
  if (info.sector_size != 512) return bad(L("usa un tamaño de sector que no se puede leer.", "its sector size is not supported."));
  std::string why;
  uint8_t* one = (uint8_t*)heap_caps_malloc(512, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!one) return bad(L("no hay memoria.", "out of memory."));
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  const bool fat = fatIdentify([&](uint32_t n, uint8_t* o) { return n < info.sector_count && msc_host_read_sector(s.dev, n, one, 512) == ESP_OK && memcpy(o, one, 512); }, d, why);
#pragma GCC diagnostic pop
  heap_caps_free(one);
  if (!fat) return bad(why);
  esp_vfs_fat_mount_config_t mc = {};  // nunca se formatea
  mc.max_files = 12;
  const esp_err_t e = msc_host_vfs_register(s.dev, s.root, &mc, &s.vfs);
  if (e != ESP_OK) return s.vfs = nullptr, bad(format("%s (%s)", L("no se puede montar", "cannot be mounted"), esp_err_to_name(e)));
  logf("usb: %s montada en %s, %s, %s", (const char*)d.name, s.root, (const char*)d.fs, sizeText(d.bytes).c_str());
  sys->vols.attach(d);
}
void openDisk(uint8_t addr) {
  Lock l(diskLock);
  int k = 0;
  while (k < 4 && disk[k].dev) ++k;
  if (k == 4) return sys->note(2, L("Hay demasiadas unidades conectadas: como mucho, cuatro.", "Too many drives connected: four at most."));
  esp_err_t e = ESP_FAIL;
  for (int i = 0; i < 4 && e != ESP_OK; ++i) {  // los discos mecanicos tardan en estar listos
    if (i) vTaskDelay(pdMS_TO_TICKS(400 * i));
    e = msc_host_install_device(addr, &disk[k].dev);
  }
  if (e != ESP_OK) return disk[k].dev = nullptr, sys->note(3, format(L("Una unidad USB no responde (%s). Puede faltarle corriente: usa un concentrador con alimentación propia.", "A USB drive does not respond (%s). It may lack power: use a powered hub."), esp_err_to_name(e)));
  mountDisk(k);
}
void closeDisk(void* h) {
  Lock l(diskLock);
  for (Disk& s : disk) {
    if (s.dev != h) continue;
    if (s.vfs) sys->vols.detach(s.root), msc_host_vfs_unregister(s.vfs);
    msc_host_uninstall_device(s.dev);
    s.dev = nullptr, s.vfs = nullptr;
  }
}
void onDisk(const msc_host_event_t* e, void*) {
  Event v = {};
  if (e->event == msc_host_event_t::MSC_DEVICE_CONNECTED) v.type = Event::DiskIn, v.addr = e->device.address;
  else if (e->event == msc_host_event_t::MSC_DEVICE_DISCONNECTED) {
    v.type = Event::DiskOut, v.handle = e->device.handle;
    for (Disk& s : disk)
      if (s.dev == e->device.handle && s.vfs) sys->vols.lost(s.root);  // corta el paso ya, sin esperar al gestor
  } else
    return;
  xQueueSend(events, &v, 0);
}
void checkCard();
void manager(void*) {
  for (;;) {
    Event e;
    if (!xQueueReceive(events, &e, portMAX_DELAY)) continue;
    if (e.type == Event::HidIn) openHid((hid_host_device_handle_t)e.handle);
    if (e.type == Event::DiskIn) openDisk(e.addr);
    if (e.type == Event::DiskOut) closeDisk(e.handle);
    if (e.type == Event::CardDoubt) {
      cardDoubt = false;
      Lock l(diskLock);
      checkCard();
    }
  }
}
void daemon(void*) {
  for (;;) {
    uint32_t f = 0;
    usb_host_lib_handle_events(portMAX_DELAY, &f);
    if (f & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}
// Un PC manda un aviso cada milisegundo: si el contador se mueve, hay un PC en el conector lento.
bool pcConnected() {
  const int64_t end = esp_timer_get_time() + 1200000;
  while (esp_timer_get_time() < end) {
    const uint32_t a = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    vTaskDelay(pdMS_TO_TICKS(20));
    if (USB_SERIAL_JTAG.fram_num.sof_frame_index != a) return true;
  }
  return false;
}
const char* startUsb(bool hub) {
  events = xQueueCreate(24, sizeof(Event));
  if (!events) return "cola";
  st.hubMode = hub, st.console = pcConnected();
  usb_host_config_t hc = {};
  hc.intr_flags = ESP_INTR_FLAG_LOWMED;
  hc.fsls_only = hub;
  hc.peripheral_map = st.console ? BIT0 : BIT0 | BIT1;  // 0: conector rapido, 1: controlador lento
  esp_err_t e = usb_host_install(&hc);
  if (e != ESP_OK && hub) hc.fsls_only = st.hubMode = false, e = usb_host_install(&hc);  // sin modo concentrador se sigue en directo
  if (e != ESP_OK) return esp_err_to_name(e);
  installed = true;
  if (!st.console) {
    // De fabrica, el conector lento va a la consola del PC y el controlador lento a dos patillas sin
    // conector: se intercambian. Lo deshace stopUsb().
    USB_SERIAL_JTAG.conf0.usb_pad_enable = 0;
    usb_wrap_ll_phy_select(&USB_WRAP, 0);
    gpio_set_drive_capability(GPIO_NUM_24, GPIO_DRIVE_CAP_3), gpio_set_drive_capability(GPIO_NUM_25, GPIO_DRIVE_CAP_3);
    swapped = true;
  }
  // Las pilas, en PSRAM: son 17 KB de memoria interna que necesita el juego. Estas tareas solo reparten avisos.
  if (!taskStart(daemon, nullptr, {"usb", 4096, 18, 0, true}) || !taskStart(manager, nullptr, {"usb_gestor", 6144, 7, 0, true})) return "tareas";
  hid_host_driver_config_t h = {};
  h.callback = [](hid_host_device_handle_t d, const hid_host_driver_event_t ev, void*) {
    const Event v = {Event::HidIn, 0, d};
    if (ev == HID_HOST_DRIVER_EVENT_CONNECTED) xQueueSend(events, &v, 0);
  };
  if (hid_host_install(&h) != ESP_OK) return "mandos";
  msc_host_driver_config_t m = {};
  m.callback = onDisk;
  if (msc_host_install(&m) != ESP_OK) return "discos";
  auto hidLoop = [](void*) { for (;;) hid_host_handle_events(portMAX_DELAY); };
  auto mscLoop = [](void*) { for (;;) msc_host_handle_events(portMAX_DELAY); };
  if (!taskStart(hidLoop, nullptr, {"mandos", 4096, 17, 0, true}) || !taskStart(mscLoop, nullptr, {"discos", 4096, 17, 0, true})) return "tareas";
  logf("usb: modo %s; conector lento: %s", st.hubMode ? "concentrador (12 Mbit/s)" : "directo", st.console ? "consola del PC" : "teclado y raton");
  return nullptr;
}

// ---- Tarjeta TF: sin patilla que avise. Se busca al arrancar y cuando lo pide el usuario -----------------
sdmmc_card_t* card = nullptr;
constexpr char kSd[] = "/sd";
sdmmc_host_t sdHost() {
  sdmmc_host_t h = SDMMC_HOST_DEFAULT();
  h.slot = SDMMC_HOST_SLOT_0, h.max_freq_khz = SDMMC_FREQ_HIGHSPEED;
  static sd_pwr_ctrl_handle_t power = nullptr;
  if (!power) {
    sd_pwr_ctrl_ldo_config_t l = {};
    l.ldo_chan_id = 4;  // TF_VCC sale del LDO interno 4: sin encenderlo la tarjeta no contesta
    if (sd_pwr_ctrl_new_on_chip_ldo(&l, &power) != ESP_OK) power = nullptr;
  }
  h.pwr_ctrl_handle = power;
  return h;
}
void tryCard() {
  Lock l(sdmmcLock());
  static const sdmmc_host_t h = sdHost();
  sdmmc_slot_config_t s = SDMMC_SLOT_CONFIG_DEFAULT();
  s.clk = GPIO_NUM_43, s.cmd = GPIO_NUM_44, s.d0 = GPIO_NUM_39, s.d1 = GPIO_NUM_40, s.d2 = GPIO_NUM_41, s.d3 = GPIO_NUM_42, s.width = 4;
  s.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  esp_vfs_fat_mount_config_t mc = {};
  mc.max_files = 12;
  const esp_err_t e = esp_vfs_fat_sdmmc_mount(kSd, &h, &s, &mc, &card);
  static bool told = false;
  if (e != ESP_OK) {
    card = nullptr;
    // ESP_FAIL: la tarjeta contesta, pero su formato no se puede montar. Se avisa una vez.
    if (e == ESP_FAIL && !told) told = true, sys->events.post(Ev::DriveBad, 9, L("MicroSD: el formato no es compatible. Prepárala en el PC en FAT32.", "MicroSD: unsupported format. Prepare it as FAT32 on a PC."));
    if (e == ESP_ERR_TIMEOUT) told = false;
    return;
  }
  told = false;
  DriveInfo d;
  d.root = kSd, d.kind = DriveKind::Sd, d.name.fmt("MicroSD %.8s", card->cid.name), d.bytes = (uint64_t)card->csd.capacity * card->csd.sector_size;
  std::string why;
  if (uint8_t* one = (uint8_t*)heap_caps_malloc(512, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)) {
    fatIdentify([&](uint32_t n, uint8_t* o) { return sdmmc_read_sectors(card, one, n, 1) == ESP_OK && memcpy(o, one, 512); }, d, why);
    heap_caps_free(one);
  }
  if (!d.serial) d.serial = (uint32_t)card->cid.serial;
  sys->vols.attach(d);
}
// Sigue ahi? Solo se pregunta cuando algo ha fallado o el usuario busca unidades: sondearla por
// temporizador chocaba con el arranque del ESP32-C6 (docs/CONECTIVIDAD_C6.md).
void checkCard() {
  if (!card || sdmmc_get_status(card) == ESP_OK || sdmmc_get_status(card) == ESP_OK) return;
  Lock l(sdmmcLock());
  sys->vols.lost(kSd), sys->vols.detach(kSd);
  esp_vfs_fat_sdcard_unmount(kSd, card);
  card = nullptr;
}
}  // namespace

// La llama el controlador de concentradores con lo que hay en cada puerto, tambien si no puede usarlo.
extern "C" void gp4_hub_port_report(bool highSpeedHub, int p, int speed, bool rejected) {
  if (p >= 1 && p <= 4) port[p - 1] = (int8_t)speed;
  if (speed < 0) return;
  viaHub = true;
  if (rejected && !tooSlow.exchange(true) && sys) sys->events.post(Ev::NeedHubMode, 1);
  (void)highSpeedHub;
}
// ---- Almacenamiento interno ---------------------------------------------------------------------------
static constexpr char kInt[] = "/int";
static bool mountInternal(System& s, bool format) {
  static wl_handle_t wl = WL_INVALID_HANDLE;
  esp_err_t e = ESP_FAIL;
  uint8_t used = 0;
  // La primera vez la particion lleva restos de otro firmware: se prepara. Despues, solo si lo pide el usuario.
  const bool fresh = s.hal.kvGet("interno", &used, 1) != 1;
  onInternalStack([&] {
    esp_vfs_fat_mount_config_t mc = {};
    mc.format_if_mount_failed = fresh || format, mc.max_files = 12, mc.allocation_unit_size = 4096;
    if (format) esp_vfs_fat_spiflash_format_rw_wl(kInt, "interno");
    e = esp_vfs_fat_spiflash_mount_rw_wl(kInt, "interno", &mc, &wl);
  });
  if (e != ESP_OK) return logf("almacenamiento interno: %s", esp_err_to_name(e)), false;
  used = 1;
  if (fresh || format) s.hal.kvSet("interno", &used, 1);
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "interno");
  DriveInfo d;
  d.root = kInt, d.kind = DriveKind::Internal, d.name = kindName(DriveKind::Internal), d.fs = "FAT", d.bytes = p ? p->size : 0, d.serial = 1;
  s.vols.attach(d);
  return true;
}
bool BoardHal::formatInternal() { return sys && mountInternal(*sys, true); }
void startDrives(System& s, bool hub) {
  sys = &s;
  if (!mountInternal(s, false)) s.note(3, L("El almacenamiento interno no se puede leer. Prepáralo en Configuración, Sistema.", "Internal storage cannot be read. Prepare it in Settings, System."));
  {
    Lock l(diskLock);
    tryCard();
  }
  if (const char* e = startUsb(hub)) s.note(3, format(L("El USB no se ha podido iniciar: %s", "USB could not start: %s"), e));
  if (board::initTouch())
    taskStart([](void*) {
      bool was = false;
      for (;;) {
        const board::Touch t = board::readTouchScreen();
        if (t.down || was) sys->input.touch(t.x, t.y, t.down);
        was = t.down;
        vTaskDelay(pdMS_TO_TICKS(12));
      }
    }, nullptr, {"tactil", 3072, 8, 0, true});
  // Lo que ya estaba enchufado tarda alrededor de un segundo en contestar
  for (int i = 0; i < 15; ++i) {
    vTaskDelay(pdMS_TO_TICKS(100));
    bool any = false;
    for (int k = 0; k < Volumes::kMax; ++k) any |= s.vols.at(k).ready() && s.vols.at(k).info().kind != DriveKind::Internal;
    if (any && i > 6) break;
  }
  s.startDrivesDone();
}
void stopUsb() {
  if (!swapped) return;
  usb_wrap_ll_phy_select(&USB_WRAP, 1);
  USB_SERIAL_JTAG.conf0.usb_pad_enable = 1;
  swapped = false;
}
UsbStatus BoardHal::usb() {
  UsbStatus u;
  {
    Lock l(stLock);
    u = st;
  }
  if (viaHub) {
    static const char* const V[] = {"-", "1,5", "12", "480"};
    u.ports.fmt("1: %s   2: %s   3: %s   4: %s", V[port[0] + 1], V[port[1] + 1], V[port[2] + 1], V[port[3] + 1]);
  }
  return u;
}
bool BoardHal::setHubMode(bool on) {
  const uint8_t v = on;
  return kvSet("modo_usb", &v, 1);
}
Mutex& sdmmcLock() {
  static Mutex m;
  return m;
}
void BoardHal::ioError(const char* root) {  // en la tarea que leia: solo se deja el recado
  const Event e = {Event::CardDoubt, 0, nullptr};
  if (events && !strcmp(root, kSd) && !cardDoubt.exchange(true) && !xQueueSend(events, &e, 0)) cardDoubt = false;
}
void BoardHal::probeCard() {
  Lock l(diskLock);
  checkCard();
  if (!card && sys && !sys->host.active()) tryCard();
}
bool BoardHal::unmount(const char* root) {
  Lock l(diskLock);
  for (Disk& s : disk)
    if (s.vfs && !strcmp(s.root, root)) {
      const esp_err_t e = msc_host_vfs_unregister(s.vfs);
      return s.vfs = nullptr, e == ESP_OK;
    }
  if (card && !strcmp(root, kSd)) {
    Lock h(sdmmcLock());
    const esp_err_t e = esp_vfs_fat_sdcard_unmount(kSd, card);
    return card = nullptr, e == ESP_OK;
  }
  return false;
}
}  // namespace board_os
