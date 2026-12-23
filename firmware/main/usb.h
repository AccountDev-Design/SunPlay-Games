#pragma once
// USB de la placa: teclado, raton y memorias, por los dos conectores.
//
//   Modo 0 (directo)       conector rapido (HS): memoria USB, o cualquier otra cosa sin concentrador.
//                          conector lento (FS): teclado/raton, si al encender no hay un PC en el.
//   Modo 1 (concentrador)  todo por un concentrador en el conector rapido, trabajando a 12 Mbit/s.
//                          Es la unica forma de mezclar disco y teclado en un concentrador: el
//                          controlador no sabe traducir velocidades (no tiene Transaction Translator).
#include <atomic>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "game/controls.h"
#include "game/storage/posix_fs.h"
namespace gp4 {
// Unidad USB montada con FATFS. Aguanta que se la quite en cualquier momento: las operaciones
// pendientes fallan y los archivos abiertos de la unidad anterior quedan invalidados.
class UsbFs : public PosixFs {
 public:
  explicit UsbFs(const char* root) : PosixFs(root) { lock_ = xSemaphoreCreateMutex(); }
  bool present() override { return on_; }
  int open(const char* path, bool write) override;
  int32_t read(int h, uint32_t ofs, void* p, uint32_t n) override;
  bool write(int h, const void* p, uint32_t n) override;
  bool close(int h) override;
  int64_t size(const char* path) override;
  bool rename(const char* from, const char* to) override;
  bool remove(const char* path) override;
  bool mkdir(const char* path) override;
  int list(const char* dir, char (*names)[64], int max) override;
  bool space(uint64_t& total, uint64_t& free) override;
  const char* format() override { return fmt_; }

  const char* root() const { return root_; }
  void mounted(const char* fmt);
  void lost() { on_ = false; }  // desde el aviso del controlador: corta el paso sin esperar
  void release();               // cierra lo abierto; despues se puede desmontar

 private:
  struct Lock;
  bool valid(int h) const { return on_ && h >= 0 && (h >> 8) == gen_; }
  SemaphoreHandle_t lock_;
  std::atomic<bool> on_{false};
  const char* fmt_ = "FAT";
  int gen_ = 0;
  int fd_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
};
struct UsbStatus {
  std::atomic<int> keyboards{0}, mice{0}, drives{0};
  std::atomic<uint32_t> reports{0};
  bool console = false;           // el conector lento se queda como consola para el PC
  bool hub = false;               // modo concentrador
  // Lo que hay en cada puerto del concentrador: -1 nada, 0 a 1,5, 1 a 12 y 2 a 480 Mbit/s
  std::atomic<int8_t> port[4] = {-1, -1, -1, -1};
  std::atomic<bool> viaHub{false};    // ha aparecido algo detras de un concentrador
  std::atomic<bool> tooSlow{false};   // y era un mando, rechazado por ir el concentrador a 480
  int advice() const { return !hub && tooSlow ? 1 : hub && drives > 0 && !viaHub ? -1 : 0; }
  void ports(char* out, size_t n) const;  // "1:12 2:480 3:-"
  const char* note = nullptr;     // por que no sirve la unidad conectada
  char keyboardName[40] = "", mouseName[40] = "", driveName[40] = "";
  uint32_t driveMB = 0;
};
class UsbSystem {
 public:
  // drives[0] es la unidad del juego; las demas solo sirven de origen para instalar.
  const char* begin(int mode, Controls* c, UsbFs* const* drives, int n);
  void stop();                    // devuelve el conector lento al PC: antes de reiniciar
  UsbStatus status;
};
}  // namespace gp4
