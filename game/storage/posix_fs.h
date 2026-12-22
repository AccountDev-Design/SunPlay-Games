#pragma once
// Archivos con la biblioteca estandar de C: sirve igual en el PC y en la placa
// (FATFS montado en /usb a traves del VFS de ESP-IDF).
#include "game/platform.h"
namespace gp4 {
class PosixFs : public FileSystem {
 public:
  explicit PosixFs(const char* root);
  bool present() override;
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

 protected:
  const char* full(const char* p, char (&b)[192]) const;
  char root_[96];
};
}  // namespace gp4
