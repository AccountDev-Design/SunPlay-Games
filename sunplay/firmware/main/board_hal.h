#pragma once
// SunPlay OS en la placa GUITION JC4880P443C_I_W_Y. Reparto:
//   hal.cpp     pantalla, sonido, memoria, ajustes, energia, actualizaciones
//   drives.cpp  USB (mandos y discos), tarjeta TF y almacenamiento interno
//   wifi.cpp    ESP32-C6, HTTP y hora
#include "os/system/system.h"
namespace board_os {
using namespace sp;
class BoardHal : public Hal {
 public:
  const char* begin();                         // pantalla: nullptr, o el paso que fallo
  void present(const uint16_t* p, int w, int h) override;
  void waitImage() override;
  void setPace(int r) override;
  void backlight(int percent) override;
  DisplayStats displayStats() override;
  bool audioOpen(uint32_t rate) override;
  bool audioWrite(const int16_t* p, uint32_t n) override;
  void codeReady(void* p, size_t n) override;
  uint16_t moduleMachine() override;
  void* arena(uint32_t& n) override;
  Memory memory() override;
  void tasks(std::vector<TaskInfo>& o) override;
  int cpuLoad(int core) override;
  const Machine& machine() override;
  int kvGet(const char* k, void* p, size_t n) override;
  bool kvSet(const char* k, const void* p, size_t n) override;
  void kvErase(const char* k) override;
  bool space(const char* root, uint64_t& t, uint64_t& f) override;
  bool unmount(const char* root) override;
  void ioError(const char* root) override;
  void probeCard() override;
  bool formatInternal() override;
  UsbStatus usb() override;
  bool setHubMode(bool on) override;
  BootReason bootReason() override;
  std::string crashReport() override;
  void restart() override;
  void sleep() override;
  int batteryMillivolts() override;
  int64_t now() override;
  void setTime(int64_t t) override;
  Radio& radio() override;
  HttpBody* httpGet(const char* url, uint64_t offset, std::string& e) override;
  uint32_t updateRoom() override;
  bool updateBegin(uint32_t n) override;
  bool updateWrite(const void* p, uint32_t n) override;
  bool updateFinish(std::string& e) override;
  void updateAbort() override;
  bool pendingConfirm() override;
  void confirm() override;
  bool canRollback() override;
  bool rollback() override;
};
// Arranca unidades y mandos y, cuando ya se ha visto lo que habia conectado, avisa al sistema.
void startDrives(System& s, bool hubMode);
// Arrancar o cerrar el controlador SDMMC, que comparten la MicroSD y el ESP32-C6. No hace falta para leer.
Mutex& sdmmcLock();
void stopUsb();                                // antes de reiniciar: devuelve el conector lento al PC
// Ejecuta algo en una tarea con pila interna y espera: hay operaciones de Flash que no admiten pila en PSRAM.
void onInternalStack(const std::function<void()>& f);
}  // namespace board_os
