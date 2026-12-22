#pragma once
// Contenido del juego en la unidad: comprobacion, carga e instalacion.
//
//   gp4/contenido.man   lista de archivos con tamano y suma (se escribe lo ultimo)
//   gp4/*.gp4           recursos
//   GTARETRO.PKG        paquete de instalacion: la misma lista seguida de los archivos
//
// El instalador solo crea archivos dentro de gp4/. No formatea ni toca nada mas, y si hay una
// instalacion anterior pide permiso antes de sustituirla (eso lo decide la interfaz).
#include <atomic>
#include "game/platform.h"
namespace gp4 {
constexpr uint32_t kManMagic = 0x4D475047, kContentVersion = 1;  // "GPGM"
constexpr int kMaxFiles = 12;
struct ManFile {
  char name[40];
  uint32_t size, crc;
};
struct Manifest {
  uint32_t magic, version, files, crc;  // crc: de toda la lista con este campo a cero
  ManFile file[kMaxFiles];
};
extern const char kDir[], kManifest[], kPackage[];

class Content {
 public:
  enum class State : uint8_t { Unknown, Working, Ready, Missing, Damaged, WrongVersion, NoDrive, Error, Cancelled };
  struct Progress {  // lo escribe la tarea de almacenamiento, lo lee la pantalla
    std::atomic<uint8_t> state{(uint8_t)State::Unknown};
    std::atomic<uint32_t> done{0}, total{1};
    std::atomic<int> file{-1}, files{0};
    std::atomic<uint8_t> phase{0};  // 0 comprobar, 1 copiar, 2 verificar, 3 terminar
    std::atomic<bool> cancel{false};
    char text[80] = "";             // motivo; valido cuando state ya no es Working
  } prog;
  State state() const { return (State)prog.state.load(std::memory_order_acquire); }

  // Todas se ejecutan en la tarea de almacenamiento.
  void check(FileSystem& fs, bool deep);                 // instalacion existente
  bool findPackage(FileSystem& fs, uint32_t* bytes = nullptr);  // hay un paquete valido?
  void install(FileSystem& from, FileSystem& to);        // copia, verifica y activa
  bool load(FileSystem& fs, const char* name, uint8_t* to, uint32_t n);  // con comprobacion
  Manifest man{};                                        // de la ultima instalacion comprobada
  Manifest pkg{};
  uint32_t sizeOf(const char* name) const;
  uint32_t bytes(const Manifest& m) const;

 private:
  bool readMan(FileSystem& fs, const char* path, Manifest& m);
  bool sum(FileSystem& fs, const char* path, uint32_t ofs, uint32_t size, uint32_t& crc);
  void end(State s, const char* why);
  uint8_t* buf_ = nullptr;
};
const char* sizeText(uint64_t bytes, char* out, size_t n);
}  // namespace gp4
