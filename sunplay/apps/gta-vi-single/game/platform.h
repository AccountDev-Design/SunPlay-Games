#pragma once
// Lo unico que el juego pide al sistema. El mismo codigo corre en la placa, en el
// simulador del PC y en las pruebas: cada uno aporta su version de estas piezas.
#include <cstddef>
#include <cstdint>
namespace gp4 {
void* bigAlloc(size_t n);   // memoria grande (PSRAM en la placa), a cero. Solo al arrancar.
void* fastAlloc(size_t n);  // memoria rapida (interna en la placa), a cero. Solo al arrancar.

// Archivos de la unidad USB. Todas las operaciones pueden fallar en cualquier momento
// (el usuario puede tirar del cable): ninguna aborta y todas informan.
class FileSystem {
 public:
  virtual ~FileSystem() = default;
  virtual bool present() = 0;                                              // hay unidad montada
  virtual int open(const char* path, bool write) = 0;                      // -1 si falla
  virtual int32_t read(int h, uint32_t ofs, void* p, uint32_t n) = 0;      // bytes leidos o -1
  virtual bool write(int h, const void* p, uint32_t n) = 0;                // al final del archivo
  virtual bool close(int h) = 0;                                           // false si no se pudo asegurar en disco
  virtual int64_t size(const char* path) = 0;                              // -1 si no existe
  virtual bool rename(const char* from, const char* to) = 0;               // `to` no debe existir
  virtual bool remove(const char* path) = 0;
  virtual bool mkdir(const char* path) = 0;                                // true tambien si ya existia
  virtual int list(const char* dir, char (*names)[64], int max) = 0;       // archivos; -1 si falla
  virtual bool space(uint64_t& total, uint64_t& free) = 0;
  virtual const char* format() { return "?"; }                             // FAT32, exFAT...
};

// Estado de mandos de un frame. Lo rellena el teclado/raton USB, la pantalla tactil o una prueba.
enum Action : uint8_t {
  A_FORWARD, A_BACK, A_LEFT, A_RIGHT, A_RUN, A_JUMP, A_USE, A_VEHICLE, A_BRAKE, A_HORN, A_LIGHTS, A_CAMERA, A_LOOKBACK, A_ZOOMIN, A_ZOOMOUT,
  A_MAP, A_PAUSE, A_OK, A_CANCEL, A_UP, A_DOWN, A_MLEFT, A_MRIGHT, A_CINEMA, A_PHONE, A_PERF, A_RESETCAM, A_ATTACK, A_BLOCK, A_SWAP, A_COUNT
};
struct Input {
  uint32_t held = 0, pressed = 0;    // un bit por Action
  float lookX = 0, lookY = 0;        // giro de camara pedido en este frame, en radianes
  float mouseX = 0, mouseY = 0;      // movimiento bruto del raton: puntero de los menus
  bool click = false;                // boton izquierdo recien pulsado
  float wheel = 0;                   // rueda: zoom
  float touchX = -1, touchY = -1;    // toque nuevo, en puntos de la imagen (-1 = ninguno)
  uint8_t rawKey = 0;                // ultima tecla (codigo USB HID): para reasignar controles
  bool keyboard = false, mouse = false;
  bool toggleHud = false;            // combinacion para ocultar o ver los iconos de accion
  bool on(Action a) const { return held >> a & 1; }
  bool hit(Action a) const { return pressed >> a & 1; }
};

// Lo que cambia entre la placa, el simulador y las pruebas.
struct MemoryInfo {
  uint32_t fastFree = 0, fastMin = 0, bigFree = 0, bigMin = 0;  // libres ahora y minimo historico
};
class Platform {
 public:
  virtual ~Platform() = default;
  virtual FileSystem* usb() = 0;                      // unidad donde vive el juego
  virtual FileSystem* source(int) { return nullptr; } // otras unidades de las que instalar
  virtual bool loadConfig(void* p, size_t n) = 0;     // memoria interna
  virtual bool saveConfig(const void* p, size_t n) = 0;
  virtual const char* version() = 0;                  // version del firmware
  virtual MemoryInfo memory() { return {}; }
  virtual uint64_t micros() = 0;
  virtual void brightness(int) {}                     // 0..10
  virtual void restart() {}                           // volver al launcher
  virtual bool hosted() { return false; }             // el juego corre dentro de SunPlay OS: instalar y USB son cosa suya
  virtual void leave() {}                             // solo si hosted(): cerrar el juego y volver al sistema
  virtual const char* driveNote() { return nullptr; } // por que no se puede usar la unidad conectada
  virtual int usbAdvice() { return 0; }               // 1: hay mandos que solo funcionan en modo hub; -1: el modo hub sobra
  virtual const char* crash() { return nullptr; }     // motivo si el ultimo arranque acabo en error (hasta 52 letras)
  virtual void log(const char*) {}                    // una linea por el puerto serie
  virtual void inspect(char* out, size_t n) { if (n) *out = 0; }   // inventario de memoria, para el PC
  virtual void diagnose(char* out, size_t n) { if (n) *out = 0; }  // lineas para la pantalla de prueba de la placa
};
}  // namespace gp4
