#pragma once
// SunPlay Connect: la unica tarea que habla con la radio (ESP32-C6 por SDIO).
//
// Reglas aprendidas en Flex OS, en esta misma placa (docs/CONECTIVIDAD_C6.md):
//   - la interfaz nunca llama a la radio: deja un pedido y lee una copia del estado;
//   - al arrancar solo se conecta sola si antes funciono una conexion hecha a mano, y con un fusible
//     en NVS: si el intento reinicia la consola, no se repite;
//   - sin memoria interna suficiente no se empieza;
//   - una red se guarda cuando ha funcionado.
// Anade lo que alli faltaba: tratar los reinicios del C6 y las caidas del enlace.
#include <atomic>
#include <deque>
#include <functional>
#include "os/base/events.h"
#include "os/hal.h"
namespace sp {
class Connect {
 public:
  static constexpr uint32_t kMinFast = 48 << 10;      // memoria interna libre para encender (Flex OS)
  static constexpr uint32_t kJoinMs = 15000;
  void begin(Hal* h, Events* e);
  bool tripped() const { return tripped_; }           // el intento anterior acabo en reinicio
  // Pedidos: vuelven en el acto. El resultado llega como Ev::NetChanged.
  void autoStart(const char* ssid, const char* pass); // al arrancar; respeta el fusible
  void power(bool on);                                // encender deja la radio lista; no conecta
  void join(const char* ssid, const char* pass);
  void leave();                                       // olvidar la red actual
  void scan();
  void suspend();                                     // va a empezar un juego: calla la radio
  void resume();
  bool idle() const { return !busy_; }                // no queda ningun pedido a medias
  // Copias
  WifiStatus status() const;
  std::vector<WifiNet> networks() const;
  bool scanning() const { return scanning_; }
  bool used() const { return used_; }                 // la pila de red se ha iniciado en este arranque
  // Red que acaba de demostrar que funciona, para guardarla. Una vez.
  bool takeProven(Str<33>& ssid, Str<65>& pass);
  struct Stats {
    uint32_t joins = 0, drops = 0, resets = 0, linkFailures = 0;
  };
  Stats stats() const;
  void updateCoprocessor(std::function<bool(Radio&)> f);  // con la radio para uno mismo; f en la tarea de red

 private:
  enum class Cmd : uint8_t { AutoStart, PowerOn, PowerOff, Join, Leave, Scan, Suspend, Resume, Update };
  struct Request {
    Cmd cmd;
    Str<33> ssid;
    Str<65> pass;
    std::function<bool(Radio&)> f;
  };
  void post(Request r);
  void run();
  void handle(Request& r);
  void onRadio(const Radio::Event& e);
  void tick();
  bool bring();                                       // enlace con el C6, si hace falta
  void dial();
  void lost(const char* why);                         // enlace caido o C6 reiniciado
  void hush();                                        // calla la radio sin soltar el enlace
  void retry(uint32_t ms, const char* why);
  void set(WifiState s, const char* note = "");
  enum Fuse : uint8_t { Untrusted, Trusted, Trying };
  void fuse(Fuse f);
  Hal* hal_ = nullptr;
  Radio* radio_ = nullptr;
  Events* ev_ = nullptr;
  mutable Mutex m_;
  void* wake_ = nullptr;
  std::deque<Request> q_;
  WifiStatus st_;
  std::vector<WifiNet> nets_;
  Str<33> provenSsid_;
  Str<65> provenPass_;
  Stats stats_;
  std::atomic<int> busy_{0};
  std::atomic<bool> tripped_{false}, scanning_{false}, used_{false};
  // Solo de la tarea
  bool survived_ = false;                             // el primer intento de este arranque ya ha terminado sin reinicios
  bool link_ = false, want_ = false, asleep_ = false, quiet_ = false, wasOnline_ = false, manual_ = false;
  Str<33> ssid_;
  Str<65> pass_;
  int tries_ = 0, badAuth_ = 0, silent_ = 0;
  uint8_t fuse_ = Untrusted;
  uint64_t deadline_ = 0, retryAt_ = 0, rssiAt_ = 0, faults_[3] = {};
};
}  // namespace sp
