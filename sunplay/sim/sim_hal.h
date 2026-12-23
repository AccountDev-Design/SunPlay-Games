#pragma once
// Hardware simulado para el PC: carpetas que hacen de unidades, un servidor web en memoria y una
// pantalla que guarda la ultima imagen. Permite provocar averias.
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <deque>
#include <mutex>
#include <thread>
#include "os/system/system.h"
#include "sunplay/spx.h"
namespace sim {
using namespace sp;
namespace fs = std::filesystem;
struct WebFile {
  std::string body;
  int status = 200;
  int64_t cutAfter = -1;       // corta la conexion tras estos bytes, una vez
  bool ranges = true;          // sabe continuar una descarga
};
class SimHal : public Hal {
 public:
  // Pantalla. Como en la placa: tras present() la imagen queda ocupada hasta waitImage().
  std::vector<uint16_t> shown = std::vector<uint16_t>(800 * 480);
  std::atomic<uint32_t> frames{0};
  int light = 100, pace = 1;
  std::atomic<bool> inFlight{false};
  std::atomic<int> misuse{0};  // dos imagenes en camino a la vez
  std::mutex screenLock;
  void present(const uint16_t* p, int w, int h) override {
    if (inFlight.exchange(true)) ++misuse;
    std::lock_guard l(screenLock);
    const float z = std::min(800.f / (float)w, 480.f / (float)h);
    const int W = (int)((float)w * z), H = (int)((float)h * z), ox = (800 - W) / 2, oy = (480 - H) / 2;
    if (w != 800 || h != 480) std::fill(shown.begin(), shown.end(), 0);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) shown[(size_t)((y + oy) * 800 + x + ox)] = p[(int)((float)y / z) * w + (int)((float)x / z)];
    ++frames;
  }
  void waitImage() override { inFlight = false; }
  void setPace(int p) override { pace = p; }
  void backlight(int p) override { light = p; }
  DisplayStats displayStats() override { return {frames, frames, 0, 0}; }
  // Sonido
  uint32_t rate = 0;
  std::atomic<uint64_t> audioFrames{0};
  std::atomic<int> peak{0};
  bool audioOpen(uint32_t r) override { return rate = r, true; }
  bool audioWrite(const int16_t* p, uint32_t n) override {
    for (uint32_t i = 0; i < 2 * n; ++i) peak = std::max<int>(peak, std::abs(p[i]));
    audioFrames += n;
    return true;
  }
  // Memoria
  std::vector<uint8_t> block = std::vector<uint8_t>(230400 + 128);
  void* arena(uint32_t& n) override { return n = 230400, (void*)(((uintptr_t)block.data() + 127) & ~(uintptr_t)127); }
  void codeReady(void*, size_t) override {}
  uint16_t moduleMachine() override { return SPX_HOST; }
  std::map<std::string, void*> native;
  void* nativeEntry(const char* id) override { return native.count(id) ? native[id] : nullptr; }
  Memory mem = {300u << 10, 200u << 10, 512u << 10, 24u << 20, 20u << 20, 32u << 20};
  Memory memory() override { return mem; }
  void tasks(std::vector<TaskInfo>& o) override { o.clear(); }
  int cpuLoad(int) override { return -1; }
  Machine mach = {"Simulador del PC", "x86-64", 0, 0, kOsVersion, ""};
  const Machine& machine() override { return mach; }
  // Memoria del chip: sobrevive a crear otro System con el mismo SimHal
  std::map<std::string, std::string> kv;
  std::mutex kvLock;
  int kvGet(const char* k, void* p, size_t n) override {
    std::lock_guard l(kvLock);
    auto i = kv.find(k);
    if (i == kv.end() || i->second.size() > n) return -1;
    return memcpy(p, i->second.data(), i->second.size()), (int)i->second.size();
  }
  bool kvSet(const char* k, const void* p, size_t n) override {
    std::lock_guard l(kvLock);
    return kv[k].assign((const char*)p, n), true;
  }
  void kvErase(const char* k) override {
    std::lock_guard l(kvLock);
    kv.erase(k);
  }
  // Unidades: carpetas. `room` limita el espacio libre.
  std::map<std::string, uint64_t> room;
  bool space(const char* r, uint64_t& t, uint64_t& f) override {
    uint64_t used = 0;
    std::error_code e;
    for (auto i = fs::recursive_directory_iterator(r, e); i != fs::recursive_directory_iterator(); i.increment(e))
      if (i->is_regular_file(e)) used += i->file_size(e);
    t = room.count(r) ? room[r] : 8000000000ull;
    return f = t > used ? t - used : 0, fs::exists(r);
  }
  std::vector<std::string> unmounted;
  bool unmount(const char* r) override { return unmounted.push_back(r), true; }
  UsbStatus usbNow;
  UsbStatus usb() override { return usbNow; }
  bool setHubMode(bool on) override { return usbNow.hubMode = on, true; }
  // Energia y reloj
  BootReason why = BootReason::Power;
  BootReason bootReason() override { return why; }
  int restarts = 0, sleeps = 0;
  void restart() override { ++restarts; }
  void sleep() override { ++sleeps; }
  int battery = -1;
  int batteryMillivolts() override { return battery; }
  int64_t time = 0;
  int64_t now() override { return time; }
  void setTime(int64_t t) override { time = t; }
  // Red
  class SimRadio : public Radio {  // un C6 con todas las averias que se quiera
   public:
    std::map<std::string, std::string> aps = {{"Casa", "secreta123"}, {"Cafe", ""}};
    std::atomic<bool> present{true}, answers{true}, resetsOnJoin{false};  // answers: la red contesta
    std::atomic<int> upMs{5}, ups{0}, downs{0}, calls{0}, wrongThread{0};
    std::atomic<bool> linked{false}, awake{false}, joined{false};
    std::string version = "2.13.1", flashed;
    std::mutex m;
    std::deque<Event> q;
    std::thread::id owner;
    void own() {  // todas las llamadas, desde la misma tarea
      ++calls;
      std::lock_guard l(m);
      if (owner == std::thread::id()) owner = std::this_thread::get_id();
      if (owner != std::this_thread::get_id()) ++wrongThread;
    }
    void push(Event e) {
      std::lock_guard l(m);
      q.push_back(e);
    }
    bool up(std::string& why) override {
      own(), sleepMs((uint32_t)upMs);
      if (!present) return why = L("El módulo Wi-Fi no contesta.", "The Wi-Fi module does not answer."), false;
      return ++ups, linked = awake = true;
    }
    void down() override { own(), ++downs, linked = awake = joined = false; }
    bool sleep() override { return own(), awake = joined = false, true; }
    bool wake() override { return own(), awake = true; }
    bool join(const char* s, const char* p) override {
      own();
      if (!awake) return false;
      if (resetsOnJoin) return push({Event::ModuleReset}), true;
      if (!answers) return true;
      auto i = aps.find(s);
      if (i == aps.end()) push({Event::Disconnected, false, true});
      else if (i->second != p) push({Event::Disconnected, true, false});
      else joined = true, push({Event::GotIp, false, false, "192.168.1.40"});
      return true;
    }
    void leave() override { own(), joined = false; }
    bool scan(std::vector<WifiNet>& o) override {
      own(), sleepMs(20);
      int r = -48;
      for (auto& a : aps) o.push_back({a.first.c_str(), r, a.second.empty()}), o.push_back({a.first.c_str(), r - 20, false}), r -= 14;
      return o.push_back({"", -40, true}), true;
    }
    std::atomic<bool> mute{false};
    int rssi() override { return own(), mute ? 0 : -52; }
    bool event(Event& e) override {
      std::lock_guard l(m);
      if (q.empty()) return false;
      return e = q.front(), q.pop_front(), true;
    }
    std::atomic<bool> old{false};
    Str<24> moduleVersion() override { return version.c_str(); }
    bool moduleOld() override { return old; }
    bool flashBegin() override { return own(), flashed.clear(), true; }
    bool flashWrite(const void* p, uint32_t n) override { return flashed.append((const char*)p, n), true; }
    bool flashEnd() override { return true; }
  } wifi;
  Radio& radio() override { return wifi; }
  std::map<std::string, WebFile> web;
  std::atomic<int> requests{0};
  std::atomic<uint64_t> served{0};
  uint32_t webDelayMs = 0;
  HttpBody* httpGet(const char* url, uint64_t ofs, std::string& e) override {
    ++requests;
    if (!wifi.joined) return e = L("No hay conexión.", "No connection."), nullptr;
    struct Body : HttpBody {
      SimHal* h;
      WebFile* f;
      uint64_t at = 0;
      int read(void* p, int n) override {
        if (h->webDelayMs) sleepMs(h->webDelayMs);
        if (status >= 400) return 0;
        if (f->cutAfter >= 0 && (int64_t)at >= f->cutAfter) return f->cutAfter = -1, -1;
        const uint64_t left = f->body.size() - at;
        const int k = (int)std::min<uint64_t>(left, (uint64_t)n);
        memcpy(p, f->body.data() + at, (size_t)k);
        return at += (uint64_t)k, h->served += (uint64_t)k, k;
      }
    };
    auto* b = new Body;
    b->h = this;
    auto i = web.find(url);
    if (i == web.end()) return b->status = 404, b;
    b->f = &i->second, b->status = i->second.status;
    if (ofs && i->second.ranges && b->status == 200) b->status = 206, b->at = ofs;
    return b->length = (int64_t)(i->second.body.size() - b->at), b;
  }
  // Actualizacion
  std::string slotB;
  uint32_t updSize = 0;
  bool updOpen = false, chosen = false, confirmed = false, pending = false;
  uint32_t updateRoom() override { return 5u << 20; }
  bool updateBegin(uint32_t n) override { return slotB.clear(), chosen = false, updSize = n, updOpen = true; }
  bool updateWrite(const void* p, uint32_t n) override { return slotB.append((const char*)p, n), true; }
  bool updateFinish(std::string& e) override {
    updOpen = false;
    if (slotB.size() != updSize || slotB[0] != (char)0xE9) return e = L("El firmware no es válido.", "Invalid firmware."), false;
    return chosen = true;
  }
  void updateAbort() override { updOpen = false; }
  bool pendingConfirm() override { return pending && !confirmed; }
  void confirm() override { confirmed = true; }
  bool canRollback() override { return false; }
  bool rollback() override { return false; }
};
inline DriveInfo drive(const char* root, DriveKind k, const char* name, uint32_t serial, uint64_t bytes = 8000000000ull) {
  DriveInfo d;
  d.root = root, d.kind = k, d.name = name, d.fs = "FAT32", d.bytes = bytes, d.serial = serial;
  return d;
}
}  // namespace sim
