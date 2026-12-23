#pragma once
// Todo lo que SunPlay OS pide a la maquina. Lo cumplen firmware/main (la placa) y sim/ (el PC):
// el resto del sistema no sabe en cual de las dos esta.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "os/base/text.h"
namespace sp {
enum class DriveKind : uint8_t { Internal, Usb, Sd, Hdd, Ssd };
struct DriveInfo {
  Str<16> root;            // donde esta montada: "/usb0"
  DriveKind kind = DriveKind::Usb;
  Str<32> name;            // etiqueta de la unidad, o el modelo
  Str<8> fs;               // FAT16, FAT32
  uint64_t bytes = 0;
  uint32_t serial = 0;     // numero de serie del volumen: reconoce la misma unidad al volver
  bool slow = false;       // 12 Mbit/s
};
struct Memory {
  uint32_t fastFree = 0, fastMin = 0, fastTotal = 0, bigFree = 0, bigMin = 0, bigTotal = 0;
};
struct TaskInfo {
  Str<16> name;
  int core = -1, prio = 0;
  int cpu = -1;            // tanto por mil de un nucleo desde la lectura anterior; -1 si no se sabe
  uint32_t stackFree = 0;
};
struct Machine {           // datos fijos; vacio o 0 si no se conocen
  Str<48> board, chip;
  uint32_t mhz = 0, flashBytes = 0;
  Str<32> firmware, idf;
};
struct DisplayStats {
  uint32_t shown = 0, refreshes = 0, errors = 0, copyUs = 0;
};
struct UsbStatus {
  bool hubMode = false;    // todo a 12 Mbit/s, para mezclar mandos y discos en un concentrador
  bool console = false;    // hay un PC en el conector lento
  int keyboards = 0, mice = 0;
  Str<40> keyboard, mouse;
  Str<48> ports;           // lo que hay en cada puerto del concentrador
};
struct WifiNet {
  Str<33> ssid;
  int rssi = 0;
  bool open = false;
};
enum class WifiState : uint8_t { Absent, Off, Idle, Connecting, Online, Failed };
struct WifiStatus {
  WifiState state = WifiState::Off;
  Str<33> ssid;
  Str<16> ip;
  int rssi = 0;
  Str<176> note;           // motivo del fallo
  Str<24> module;       // firmware del ESP32-C6; vacio si aun no se sabe
  bool moduleOld = false;
};
// La radio (ESP32-C6). Todas las funciones pueden tardar segundos: solo las llama la tarea de
// SunPlay Connect (os/net/connect.*). event() no espera nunca.
class Radio {
 public:
  struct Event {
    enum Type : uint8_t { GotIp, Disconnected, ModuleReset, LinkLost } type;
    bool badPassword = false, noNetwork = false;
    Str<16> ip;
  };
  virtual ~Radio() = default;
  virtual bool up(std::string& why) = 0;       // enlace y radio en marcha. false: el C6 no contesta
  virtual void down() = 0;                     // deshace up() aunque el enlace ya no responda
  virtual bool sleep() = 0;                    // apaga la radio y conserva el enlace
  virtual bool wake() = 0;
  virtual bool join(const char* ssid, const char* pass) = 0;
  virtual void leave() = 0;                    // el corte que provoca no se avisa
  virtual bool scan(std::vector<WifiNet>& out) = 0;
  virtual int rssi() = 0;                      // 0 si no se sabe
  virtual bool event(Event& e) = 0;
  virtual Str<24> moduleVersion() = 0;         // firmware del C6, o "" si no se conoce
  virtual bool moduleOld() { return false; }   // anterior a lo recomendado para esta version del sistema
  virtual bool flashBegin() { return false; }  // actualizar el C6 por el propio enlace
  virtual bool flashWrite(const void*, uint32_t) { return false; }
  virtual bool flashEnd() { return false; }    // comprueba y activa
};
// Una descarga en marcha.
class HttpBody {
 public:
  virtual ~HttpBody() = default;
  int status = 0;
  int64_t length = -1;     // lo que falta por llegar; -1 si el servidor no lo dice
  std::string etag;
  virtual int read(void* p, int n) = 0;  // 0: fin; -1: se corto
};
enum class BootReason : uint8_t { Power, Restart, Crash, Watchdog, Brownout };
class Hal {
 public:
  virtual ~Hal() = default;
  // Pantalla: imagen RGB565 horizontal, que se amplia y centra en 800 x 480.
  virtual void present(const uint16_t* image, int w, int h) = 0;
  virtual void waitImage() = 0;                 // vuelve cuando la imagen anterior ya se puede tocar
  virtual void setPace(int refreshes) = 0;
  virtual void backlight(int percent) = 0;
  virtual DisplayStats displayStats() = 0;
  // Sonido
  virtual bool audioOpen(uint32_t rate) = 0;
  virtual bool audioWrite(const int16_t* stereo, uint32_t frames) = 0;
  // Memoria
  virtual void codeReady(void* p, size_t n) = 0;  // lo recien escrito se va a ejecutar
  virtual uint16_t moduleMachine() = 0;           // SPX_RV32IMAFC o SPX_HOST
  virtual void* nativeEntry(const char*) { return nullptr; }  // simulador: el juego compilado para el PC
  virtual void* arena(uint32_t& size) = 0;        // el bloque interno grande: de la interfaz, o del juego en marcha
  virtual Memory memory() = 0;
  virtual void tasks(std::vector<TaskInfo>& out) = 0;
  virtual int cpuLoad(int core) = 0;              // tanto por ciento, -1 si no se sabe
  virtual const Machine& machine() = 0;
  // Ajustes en la memoria del chip
  virtual int kvGet(const char* key, void* p, size_t n) = 0;  // bytes, -1 si no existe
  virtual bool kvSet(const char* key, const void* p, size_t n) = 0;
  virtual void kvErase(const char* key) = 0;
  // Unidades
  virtual bool space(const char* root, uint64_t& total, uint64_t& free) = 0;
  virtual void ioError(const char*) {}            // una lectura o escritura ha fallado: comprobar si la unidad sigue ahi
  virtual void probeCard() {}                     // buscar tarjeta, solo cuando el usuario mira el almacenamiento
  virtual bool unmount(const char* root) = 0;     // expulsar: vacia lo pendiente y desmonta
  virtual bool formatInternal() { return false; }  // borra y vuelve a montar la memoria del chip; lo pide el usuario
  virtual UsbStatus usb() = 0;
  virtual bool setHubMode(bool on) = 0;           // se aplica al reiniciar
  // Energia
  virtual BootReason bootReason() = 0;
  virtual std::string crashReport() { return ""; }
  virtual void restart() = 0;
  virtual void sleep() = 0;                       // pantalla apagada y en reposo hasta pulsar BOOT
  virtual int batteryMillivolts() { return -1; }
  // Reloj
  virtual int64_t now() = 0;                      // segundos Unix; 0 si no esta en hora
  virtual void setTime(int64_t unixSeconds) = 0;
  // Red
  virtual Radio& radio() = 0;
  virtual HttpBody* httpGet(const char* url, uint64_t offset, std::string& error) = 0;  // nullptr si falla
  // Actualizacion del sistema: siempre en la copia que no esta en marcha.
  virtual uint32_t updateRoom() = 0;                          // tamano maximo; 0 si no se puede
  virtual bool updateBegin(uint32_t size) = 0;
  virtual bool updateWrite(const void* p, uint32_t n) = 0;
  virtual bool updateFinish(std::string& error) = 0;          // comprueba la imagen y la deja elegida
  virtual void updateAbort() = 0;
  virtual bool pendingConfirm() = 0;                          // primer arranque de una version recien instalada
  virtual void confirm() = 0;                                 // funciona: no volver a la anterior
  virtual bool canRollback() = 0;
  virtual bool rollback() = 0;                                // volver a la anterior y reiniciar
};
}  // namespace sp
