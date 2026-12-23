#pragma once
// SunPlay Storage Manager: unidades montadas y acceso a sus archivos.
//
// Ningun otro modulo abre archivos por su cuenta. Cada unidad ocupa una ranura fija: si se va y
// vuelve la misma (numero de serie y tamano), recupera su ranura. Cuando desaparece, las
// operaciones en curso fallan, las nuevas ni empiezan y las asas antiguas quedan invalidadas.
#include <atomic>
#include "os/base/events.h"
#include "os/hal.h"
namespace sp {
struct Entry {
  std::string name;
  bool dir = false;
  uint64_t size = 0;
  int64_t time = 0;
};
class Volume {
 public:
  bool ready() const { return on_; }
  bool known() const { return known_; }       // ha estado conectada en esta sesion
  const DriveInfo& info() const { return info_; }
  int slot() const { return slot_; }

  int open(const char* path, bool write);                     // asa, o -1
  int append(const char* path);                               // sigue al final de lo que haya
  bool sync(int h);                                           // asegura lo escrito sin cerrar
  int32_t read(int h, uint64_t ofs, void* p, uint32_t n);     // bytes o -1
  bool write(int h, const void* p, uint32_t n);               // al final
  bool close(int h);                                          // false: no se pudo asegurar en disco
  int64_t size(const char* path);                             // -1 si no existe o es carpeta
  bool isDir(const char* path);
  bool rename(const char* from, const char* to);              // `to` no debe existir
  bool remove(const char* path);                              // archivo o carpeta vacia
  bool mkdirs(const char* path);
  bool list(const char* path, std::vector<Entry>& out, int max = 2000);
  bool space(uint64_t& total, uint64_t& free);

 private:
  int openAs(const char* path, int flags);
  friend class Volumes;
  static constexpr int kOpen = 12;
  std::string full(const char* p) const { return std::string(info_.root) + (*p ? "/" : "") + p; }
  bool valid(int h) const { return on_ && h >= 0 && h >> 8 == gen_ && (h & 255) < kOpen && fd_[h & 255] >= 0; }
  mutable Mutex m_;
  Hal* hal_ = nullptr;
  DriveInfo info_;
  int slot_ = 0;
  std::atomic<bool> on_{false};
  bool known_ = false;
  int gen_ = 0;
  int fd_[kOpen] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
};
class Volumes {
 public:
  static constexpr int kMax = 8;
  void begin(Hal* h, Events* e);
  // Las llama el controlador de cada tipo de unidad, desde su tarea.
  int attach(const DriveInfo& d);      // ranura, o -1 si no hay sitio
  void lost(const char* root);         // ya no esta: corta el paso sin esperar
  void detach(const char* root);       // cierra lo abierto; despues se puede desmontar
  // Interfaz
  bool eject(int slot);                // expulsar con seguridad
  Volume& at(int i) { return v_[i]; }
  Volume* internal();                  // la memoria del chip
  Volume* bySerial(uint32_t serial, uint64_t bytes);

 private:
  Volume* byRoot(const char* root);
  Volume v_[kMax];
  Hal* hal_ = nullptr;
  Events* ev_ = nullptr;
  Mutex m_;
};
const char* kindName(DriveKind k);
}  // namespace sp
