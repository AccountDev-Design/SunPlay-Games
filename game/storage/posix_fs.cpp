#include "game/storage/posix_fs.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef ESP_PLATFORM
#include <sys/statvfs.h>
#endif
namespace gp4 {
PosixFs::PosixFs(const char* root) { snprintf(root_, sizeof root_, "%s", root); }
const char* PosixFs::full(const char* p, char (&b)[192]) const {
  snprintf(b, sizeof b, "%s/%s", root_, p);
  return b;
}
bool PosixFs::present() {
#ifdef ESP_PLATFORM
  return true;  // la version de la placa lo sustituye por el estado del controlador USB
#else
  struct stat st;
  return stat(root_, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}
int PosixFs::open(const char* path, bool write) {
  char b[192];
  return ::open(full(path, b), write ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0644);
}
int32_t PosixFs::read(int h, uint32_t ofs, void* p, uint32_t n) {
  if (lseek(h, (off_t)ofs, SEEK_SET) != (off_t)ofs) return -1;
  uint32_t got = 0;
  while (got < n) {
    const ssize_t k = ::read(h, (char*)p + got, n - got);
    if (k < 0) return -1;
    if (!k) break;
    got += (uint32_t)k;
  }
  return (int32_t)got;
}
bool PosixFs::write(int h, const void* p, uint32_t n) {
  uint32_t put = 0;
  while (put < n) {
    const ssize_t k = ::write(h, (const char*)p + put, n - put);
    if (k <= 0) return false;
    put += (uint32_t)k;
  }
  return true;
}
bool PosixFs::close(int h) {
  const bool ok = fsync(h) == 0 || errno == EINVAL;  // EINVAL: abierto solo para leer
  return ::close(h) == 0 && ok;
}
int64_t PosixFs::size(const char* path) {
  char b[192];
  struct stat st;
  return stat(full(path, b), &st) == 0 ? (int64_t)st.st_size : -1;
}
bool PosixFs::rename(const char* a, const char* c) {
  char x[192], y[192];
  return ::rename(full(a, x), full(c, y)) == 0;
}
bool PosixFs::remove(const char* p) {
  char b[192];
  return ::unlink(full(p, b)) == 0;
}
bool PosixFs::mkdir(const char* p) {
  char b[192];
  return ::mkdir(full(p, b), 0755) == 0 || errno == EEXIST;
}
int PosixFs::list(const char* dir, char (*names)[64], int max) {
  char b[192];
  DIR* d = opendir(full(dir, b));
  if (!d) return -1;
  int n = 0;
  while (dirent* e = readdir(d)) {
    if (e->d_name[0] == '.' || n >= max || strlen(e->d_name) > 63) continue;
    strcpy(names[n++], e->d_name);
  }
  closedir(d);
  return n;
}
bool PosixFs::space(uint64_t& total, uint64_t& free) {
#ifdef ESP_PLATFORM
  (void)total, (void)free;
  return false;
#else
  struct statvfs v;
  if (statvfs(root_, &v)) return false;
  total = (uint64_t)v.f_blocks * v.f_frsize, free = (uint64_t)v.f_bavail * v.f_frsize;
  return true;
#endif
}
}  // namespace gp4
