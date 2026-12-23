#include "usb.h"
#include <cstdio>
#include <cstring>
#include <iterator>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "game/input_hid.h"
#include "hal/usb_wrap_ll.h"
#include "soc/usb_serial_jtag_struct.h"
#include "usb/hid_host.h"
#include "usb/msc_host_vfs.h"
#include "usb/usb_host.h"
// La llama hub.c desde la tarea "usb" con lo que hay en cada puerto del concentrador, tambien si no puede usarlo.
static gp4::UsbStatus* hubStatus = nullptr;
extern "C" void gp4_hub_port_report(bool highSpeedHub, int port, int speed, bool rejected) {
  gp4::UsbStatus* s = hubStatus;
  if (!s) return;
  if (port >= 1 && port <= 4 && !(speed < 0 && !s->hub && s->tooSlow)) s->port[port - 1] = (int8_t)speed;
  if (speed < 0) return;
  s->viaHub = true;
  if (rejected) s->tooSlow = true;
  ESP_LOGI("usb", "concentrador a %d Mbit/s, puerto %d: aparato a %s Mbit/s%s", highSpeedHub ? 480 : 12, port, speed == 0 ? "1,5" : speed == 1 ? "12" : "480", rejected ? ". Necesita el modo hub" : "");
}
namespace gp4 {
static const char* TAG = "usb";
void UsbStatus::ports(char* o, size_t n) const {
  static const char* const V[] = {"-", "1,5", "12", "480"};
  snprintf(o, n, "1:%s 2:%s 3:%s 4:%s", V[port[0] + 1], V[port[1] + 1], V[port[2] + 1], V[port[3] + 1]);
}

// ---- Archivos ---------------------------------------------------------------------------
struct UsbFs::Lock {
  explicit Lock(SemaphoreHandle_t s) : s_(s) { xSemaphoreTake(s_, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(s_); }
  SemaphoreHandle_t s_;
};
void UsbFs::mounted(const char* fmt) {
  Lock l(lock_);
  gen_ = (gen_ + 1) & 0x7FFF;
  fmt_ = fmt;
  on_ = true;
}
void UsbFs::release() {
  Lock l(lock_);
  on_ = false;
  for (int& f : fd_)
    if (f >= 0) PosixFs::close(f), f = -1;
}
int UsbFs::open(const char* path, bool write) {
  Lock l(lock_);
  if (!on_) return -1;
  for (int i = 0; i < (int)std::size(fd_); ++i)
    if (fd_[i] < 0) {
      fd_[i] = PosixFs::open(path, write);
      return fd_[i] < 0 ? -1 : gen_ << 8 | i;
    }
  return -1;
}
int32_t UsbFs::read(int h, uint32_t o, void* p, uint32_t n) {
  Lock l(lock_);
  return valid(h) ? PosixFs::read(fd_[h & 7], o, p, n) : -1;
}
bool UsbFs::write(int h, const void* p, uint32_t n) {
  Lock l(lock_);
  return valid(h) && PosixFs::write(fd_[h & 7], p, n);
}
bool UsbFs::close(int h) {
  Lock l(lock_);
  if (!valid(h) || fd_[h & 7] < 0) return false;
  const bool ok = PosixFs::close(fd_[h & 7]);
  fd_[h & 7] = -1;
  return ok;
}
int64_t UsbFs::size(const char* p) {
  Lock l(lock_);
  return on_ ? PosixFs::size(p) : -1;
}
bool UsbFs::rename(const char* a, const char* b) {
  Lock l(lock_);
  return on_ && PosixFs::rename(a, b);
}
bool UsbFs::remove(const char* p) {
  Lock l(lock_);
  return on_ && PosixFs::remove(p);
}
bool UsbFs::mkdir(const char* p) {
  Lock l(lock_);
  return on_ && PosixFs::mkdir(p);
}
int UsbFs::list(const char* d, char (*n)[64], int max) {
  Lock l(lock_);
  return on_ ? PosixFs::list(d, n, max) : -1;
}
bool UsbFs::space(uint64_t& t, uint64_t& f) {
  Lock l(lock_);
  return on_ && esp_vfs_fat_info(root_, &t, &f) == ESP_OK;
}

// ---- Controladores ----------------------------------------------------------------------
namespace {
struct Event {
  enum Type : uint8_t { HidIn, DiskIn, DiskOut } type;
  uint8_t addr;
  void* handle;
};
QueueHandle_t events = nullptr;
Controls* ctl = nullptr;
UsbStatus* st = nullptr;
UsbFs* const* drives = nullptr;
int nDrives = 0;

struct HidSlot {
  hid_host_device_handle_t h = nullptr;
  HidDecoder dec;
} hid[8];
struct DiskSlot {
  msc_host_device_handle_t dev = nullptr;
  msc_host_vfs_handle_t vfs = nullptr;
} disk[2];

void copyName(char (&out)[40], const wchar_t* w) {
  int n = 0;
  for (; w[n] && n < 39; ++n) out[n] = w[n] < 128 ? (char)w[n] : '?';
  out[n] = 0;
}

// Llega en la tarea del controlador HID: rapido y sin esperas.
void onReport(hid_host_device_handle_t h, const hid_host_interface_event_t e, void* arg) {
  HidSlot& s = *(HidSlot*)arg;
  if (e == HID_HOST_INTERFACE_EVENT_INPUT_REPORT) {
    uint8_t b[64];
    size_t n = 0;
    if (hid_host_device_get_raw_input_report_data(h, b, sizeof b, &n) == ESP_OK && s.dec.decode(b, n, *ctl)) st->reports = st->reports + 1;
  } else if (e == HID_HOST_INTERFACE_EVENT_DISCONNECTED) {
    static const uint8_t none[6] = {};
    if (s.dec.keyboard()) --st->keyboards, ctl->keyboardReport(0, none);  // que no quede una tecla pulsada
    if (s.dec.mouse()) --st->mice, ctl->mouseReport(0, 0, 0, 0);
    ctl->plugged(st->keyboards > 0, st->mice > 0);
    hid_host_device_close(h);
    s.h = nullptr;
  }
}
void onHid(hid_host_device_handle_t h, const hid_host_driver_event_t e, void*) {
  const Event v = {Event::HidIn, 0, h};
  if (e == HID_HOST_DRIVER_EVENT_CONNECTED) xQueueSend(events, &v, 0);
}
void onDisk(const msc_host_event_t* e, void*) {
  Event v = {};
  if (e->event == msc_host_event_t::MSC_DEVICE_CONNECTED) v.type = Event::DiskIn, v.addr = e->device.address;
  else if (e->event == msc_host_event_t::MSC_DEVICE_DISCONNECTED) {
    v.type = Event::DiskOut, v.handle = e->device.handle;
    for (int i = 0; i < nDrives; ++i)
      if (disk[i].dev == e->device.handle) drives[i]->lost();
  } else
    return;
  xQueueSend(events, &v, 0);
}
void openHid(hid_host_device_handle_t h) {
  HidSlot* s = nullptr;
  for (HidSlot& q : hid)
    if (!q.h && !s) s = &q;
  if (!s) return;
  hid_host_dev_params_t par = {};
  if (hid_host_device_get_params(h, &par) != ESP_OK) return;
  const hid_host_device_config_t cfg = {onReport, s};
  if (hid_host_device_open(h, &cfg) != ESP_OK) return;
  s->h = h;
  size_t n = 0;
  const uint8_t* d = hid_host_get_report_descriptor(h, &n);
  const bool bootable = par.sub_class == HID_SUBCLASS_BOOT_INTERFACE;
  bool ok = d && s->dec.parse(d, n);
  if (bootable) {
    if (!ok && (par.proto == HID_PROTOCOL_KEYBOARD || par.proto == HID_PROTOCOL_MOUSE)) {
      s->dec.boot(par.proto == HID_PROTOCOL_KEYBOARD);
      ok = hid_class_request_set_protocol(h, HID_REPORT_PROTOCOL_BOOT) == ESP_OK;
    } else if (ok)
      hid_class_request_set_protocol(h, HID_REPORT_PROTOCOL_REPORT);  // algunos arrancan en modo BIOS
    if (par.proto == HID_PROTOCOL_KEYBOARD) hid_class_request_set_idle(h, 0, 0);
  }
  if (!ok || hid_host_device_start(h) != ESP_OK) {
    ESP_LOGI(TAG, "interfaz %d de tipo %d sin uso en el juego", par.iface_num, par.proto);
    hid_host_device_close(h);
    s->h = nullptr;
    return;
  }
  hid_host_dev_info_t info = {};
  hid_host_get_device_info(h, &info);
  if (s->dec.keyboard()) ++st->keyboards, copyName(st->keyboardName, info.iProduct);
  if (s->dec.mouse()) ++st->mice, copyName(st->mouseName, info.iProduct);
  ctl->plugged(st->keyboards > 0, st->mice > 0);
  ESP_LOGI(TAG, "mandos: %04X:%04X %s%s, %d campos", info.VID, info.PID, s->dec.keyboard() ? "teclado " : "", s->dec.mouse() ? "raton" : "", s->dec.fields());
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
bool sector(msc_host_device_handle_t d, uint32_t n, uint8_t* b) { return msc_host_read_sector(d, n, b, 512) == ESP_OK; }
#pragma GCC diagnostic pop
// Nombre del formato de una unidad que FATFS no ha podido montar.
const char* why(msc_host_device_handle_t d, uint32_t sectorSize) {
  if (sectorSize != 512) return "La unidad usa un tamaño de sector que no se puede leer. Prueba con otra memoria.";
  static uint8_t b[512];
  if (!sector(d, 0, b)) return "La unidad no responde al leerla.";
  if (b[510] == 0x55 && b[511] == 0xAA && memcmp(b + 3, "NTFS", 4) && memcmp(b + 3, "EXFAT", 5)) {
    const uint32_t first = b[454] | b[455] << 8 | b[456] << 16 | (uint32_t)b[457] << 24;  // primera particion del MBR
    if (first && !sector(d, first, b)) return "La unidad no responde al leerla.";
  }
  if (!memcmp(b + 3, "NTFS", 4)) return "La unidad está en NTFS, que no se puede usar. Prepara en el PC una en FAT32.";
  if (!memcmp(b + 3, "EXFAT", 5)) return "La unidad está en exFAT, que no se puede usar. Prepara en el PC una en FAT32.";
  if (!memcmp(b, "EFI PART", 8)) return "La unidad usa particiones GPT. Prepara en el PC una en FAT32 con tabla MBR.";
  return "No se reconoce el formato de la unidad. Prepara en el PC una en FAT32.";
}
void openDisk(uint8_t addr) {
  int k = 0;
  while (k < nDrives && disk[k].dev) ++k;
  if (k == nDrives) return;
  DiskSlot& s = disk[k];
  esp_err_t e = ESP_FAIL;
  for (int i = 0; i < 3 && e != ESP_OK; ++i) {  // algunas memorias tardan en estar listas
    if (i) vTaskDelay(pdMS_TO_TICKS(500));
    e = msc_host_install_device(addr, &s.dev);
  }
  if (e != ESP_OK) {
    s.dev = nullptr;
    if (!k) st->note = "La unidad no responde. Desconéctala y vuelve a conectarla.";
    ESP_LOGE(TAG, "disco %d: %s", addr, esp_err_to_name(e));
    return;
  }
  msc_host_device_info_t info = {};
  msc_host_get_device_info(s.dev, &info);
  // Nunca se formatea: si no se puede montar, se explica por que y no se toca nada.
  esp_vfs_fat_mount_config_t mc = {};
  mc.format_if_mount_failed = false;
  mc.max_files = 8;
  e = msc_host_vfs_register(s.dev, drives[k]->root(), &mc, &s.vfs);
  if (e != ESP_OK) {
    s.vfs = nullptr;
    const char* w = why(s.dev, info.sector_size);
    if (!k) st->note = w;
    ESP_LOGE(TAG, "disco sin montar (%s): %s", esp_err_to_name(e), w);
    return;  // el controlador sigue abierto para detectar que se desconecta
  }
  if (!k) {
    st->note = nullptr;
    copyName(st->driveName, info.iProduct);
    st->driveMB = (uint32_t)((uint64_t)info.sector_count * info.sector_size >> 20);
  }
  drives[k]->mounted("FAT32");
  ++st->drives;
  ESP_LOGI(TAG, "disco %d montado en %s: %lu MB", k, drives[k]->root(), (unsigned long)((uint64_t)info.sector_count * info.sector_size >> 20));
}
void closeDisk(void* h) {
  for (int k = 0; k < nDrives; ++k) {
    DiskSlot& s = disk[k];
    if (s.dev != h) continue;
    if (s.vfs) {
      drives[k]->release();  // espera a que termine la operacion en curso, que ya esta fallando
      msc_host_vfs_unregister(s.vfs);
      --st->drives;
    }
    msc_host_uninstall_device(s.dev);
    s = {};
    if (!k) st->note = nullptr;
    ESP_LOGI(TAG, "disco %d desconectado", k);
  }
}
void manager(void*) {
  for (;;) {
    Event e;
    xQueueReceive(events, &e, portMAX_DELAY);
    if (e.type == Event::HidIn) openHid((hid_host_device_handle_t)e.handle);
    if (e.type == Event::DiskIn) openDisk(e.addr);
    if (e.type == Event::DiskOut) closeDisk(e.handle);
  }
}
void daemon(void*) {
  for (;;) {
    uint32_t f = 0;
    usb_host_lib_handle_events(portMAX_DELAY, &f);
    if (f & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) usb_host_device_free_all();
  }
}
// Un PC manda un aviso cada milisegundo (SOF): si el contador se mueve, hay un PC en el conector lento.
bool pcConnected() {
  const int64_t end = esp_timer_get_time() + 1200000;
  while (esp_timer_get_time() < end) {
    const uint32_t a = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    vTaskDelay(pdMS_TO_TICKS(20));
    if (USB_SERIAL_JTAG.fram_num.sof_frame_index != a) return true;
  }
  return false;
}
bool swapped = false;
}  // namespace

const char* UsbSystem::begin(int mode, Controls* c, UsbFs* const* d, int n) {
  hubStatus = &status;
  ctl = c, st = &status, drives = d, nDrives = n < 2 ? n : 2;
  events = xQueueCreate(16, sizeof(Event));
  if (!events) return "memoria para USB";
  status.hub = mode == 1;
  status.console = pcConnected();
  usb_host_config_t hc = {};
  hc.intr_flags = ESP_INTR_FLAG_LOWMED;
  hc.fsls_only = status.hub;
  const bool both = !status.console;
  hc.peripheral_map = both ? BIT0 | BIT1 : BIT0;  // 0: conector rapido, 1: controlador lento
  esp_err_t e = usb_host_install(&hc);
  if (e != ESP_OK && hc.fsls_only) {  // sin modo concentrador se sigue pudiendo jugar y cambiar de modo
    ESP_LOGE(TAG, "modo concentrador: %s. Se sigue en modo directo.", esp_err_to_name(e));
    hc.fsls_only = status.hub = false;
    e = usb_host_install(&hc);
  }
  if (e != ESP_OK) {
    ESP_LOGE(TAG, "controlador USB: %s", esp_err_to_name(e));
    return "controlador USB";
  }
  if (both) {
    // De fabrica, el conector lento va a la consola (USB Serial/JTAG) y el controlador lento a dos
    // patillas sin conector. Se intercambian; un reinicio electrico (boton RESET) lo deshace.
    USB_SERIAL_JTAG.conf0.usb_pad_enable = 0;
    usb_wrap_ll_phy_select(&USB_WRAP, 0);
    gpio_set_drive_capability(GPIO_NUM_24, GPIO_DRIVE_CAP_3);
    gpio_set_drive_capability(GPIO_NUM_25, GPIO_DRIVE_CAP_3);
    swapped = true;
  }
  if (xTaskCreatePinnedToCore(daemon, "usb", 4096, nullptr, 18, nullptr, 0) != pdPASS) return "tarea USB";
  if (xTaskCreatePinnedToCore(manager, "usb_gestor", 5120, nullptr, 6, nullptr, 0) != pdPASS) return "tarea USB";
  hid_host_driver_config_t h = {};
  h.create_background_task = true;
  h.task_priority = 17, h.stack_size = 4096, h.core_id = 0;
  h.callback = onHid;
  if ((e = hid_host_install(&h)) != ESP_OK) return "controlador de teclados";
  msc_host_driver_config_t m = {};
  m.create_backround_task = true;
  m.task_priority = 17, m.stack_size = 4096, m.core_id = 0;
  m.callback = onDisk;
  if ((e = msc_host_install(&m)) != ESP_OK) return "controlador de discos";
  ESP_LOGI(TAG, "modo %s; conector lento: %s", status.hub ? "concentrador (12 Mbit/s)" : "directo", status.console ? "consola del PC" : "teclado y raton");
  return nullptr;
}
void UsbSystem::stop() {
  if (!swapped) return;
  usb_wrap_ll_phy_select(&USB_WRAP, 1);
  USB_SERIAL_JTAG.conf0.usb_pad_enable = 1;
}
}  // namespace gp4
