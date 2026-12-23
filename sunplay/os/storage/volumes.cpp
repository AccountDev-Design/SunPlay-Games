#include "os/storage/volumes.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
namespace sp {
const char* kindName(DriveKind k) {
  switch (k) {
    case DriveKind::Internal: return L("Almacenamiento interno", "Internal storage");
    case DriveKind::Usb: return L("Memoria USB", "USB drive");
    case DriveKind::Sd: return "MicroSD";
    case DriveKind::Hdd: return "HDD";
    case DriveKind::Ssd: return "SSD";
  }
  return "";
}
int Volume::open(const char* p, bool w) { return openAs(p, w ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY); }
int Volume::append(const char* p) { return openAs(p, O_WRONLY | O_CREAT | O_APPEND); }
bool Volume::sync(int h) {
  Lock l(m_);
  return valid(h) && !fsync(fd_[h & 255]);
}
int Volume::openAs(const char* p, int flags) {
  Lock l(m_);
  if (!on_) return -1;
  for (int i = 0; i < kOpen; ++i)
    if (fd_[i] < 0) {
      fd_[i] = ::open(full(p).c_str(), flags, 0644);
      return fd_[i] < 0 ? -1 : gen_ << 8 | i;
    }
  return -1;
}
int32_t Volume::read(int h, uint64_t ofs, void* p, uint32_t n) {
  Lock l(m_);
  if (!valid(h) || ofs > 0x7FFFFFFF) return -1;
  const int f = fd_[h & 255];
  if (lseek(f, (off_t)ofs, SEEK_SET) != (off_t)ofs) return -1;
  uint32_t got = 0;
  while (got < n && on_) {
    const ssize_t k = ::read(f, (char*)p + got, n - got);
    if (k < 0) return hal_->ioError(info_.root), -1;
    if (!k) break;
    got += (uint32_t)k;
  }
  return on_ ? (int32_t)got : -1;
}
bool Volume::write(int h, const void* p, uint32_t n) {
  Lock l(m_);
  if (!valid(h)) return false;
  uint32_t put = 0;
  while (put < n && on_) {
    const ssize_t k = ::write(fd_[h & 255], (const char*)p + put, n - put);
    if (k <= 0) {
      if (errno != ENOSPC) hal_->ioError(info_.root);
      return false;
    }
    put += (uint32_t)k;
  }
  return on_;
}
bool Volume::close(int h) {
  Lock l(m_);
  if (h < 0 || h >> 8 != gen_ || (h & 255) >= kOpen || fd_[h & 255] < 0) return false;
  int& f = fd_[h & 255];
  const bool ok = !on_ ? false : fsync(f) == 0 || errno == EINVAL || errno == EROFS;
  const bool shut = ::close(f) == 0;
  f = -1;
  return ok && shut;
}
int64_t Volume::size(const char* p) {
  Lock l(m_);
  struct stat s;
  return on_ && !stat(full(p).c_str(), &s) && !S_ISDIR(s.st_mode) ? (int64_t)s.st_size : -1;
}
bool Volume::isDir(const char* p) {
  Lock l(m_);
  if (!*p) return on_;
  struct stat s;
  return on_ && !stat(full(p).c_str(), &s) && S_ISDIR(s.st_mode);
}
bool Volume::rename(const char* a, const char* b) {
  Lock l(m_);
  return on_ && !::rename(full(a).c_str(), full(b).c_str());
}
bool Volume::remove(const char* p) {
  Lock l(m_);
  if (!on_ || !*p) return false;
  const std::string f = full(p);
  struct stat s;
  if (stat(f.c_str(), &s)) return false;
  return S_ISDIR(s.st_mode) ? !rmdir(f.c_str()) : !unlink(f.c_str());
}
bool Volume::mkdirs(const char* p) {
  Lock l(m_);
  if (!on_) return false;
  const std::string f = p;
  for (size_t i = 0; i != std::string::npos;) {
    i = f.find('/', i + 1);
    if (::mkdir(full(f.substr(0, i).c_str()).c_str(), 0755) && errno != EEXIST) return false;
  }
  return true;
}
bool Volume::list(const char* p, std::vector<Entry>& out, int max) {
  Lock l(m_);
  out.clear();
  if (!on_) return false;
  const std::string base = full(p);
  DIR* d = opendir(base.c_str());
  if (!d) {
    if (errno == EIO || !*p) hal_->ioError(info_.root);
    return false;
  }
  while (dirent* e = readdir(d)) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if ((int)out.size() >= max) break;
    Entry x;
    x.name = e->d_name;
    struct stat s;
    if (stat((base + "/" + e->d_name).c_str(), &s)) continue;
    x.dir = S_ISDIR(s.st_mode), x.size = x.dir ? 0 : (uint64_t)s.st_size, x.time = (int64_t)s.st_mtime;
    out.push_back(std::move(x));
  }
  closedir(d);
  return on_;
}
bool Volume::space(uint64_t& t, uint64_t& f) {
  Lock l(m_);
  t = f = 0;
  return on_ && hal_->space(info_.root, t, f);
}

void Volumes::begin(Hal* h, Events* e) {
  hal_ = h, ev_ = e;
  for (int i = 0; i < kMax; ++i) v_[i].slot_ = i, v_[i].hal_ = h;
}
Volume* Volumes::byRoot(const char* r) {
  for (Volume& v : v_)
    if (v.known_ && v.info_.root.is(r)) return &v;
  return nullptr;
}
Volume* Volumes::internal() {
  for (Volume& v : v_)
    if (v.known_ && v.info_.kind == DriveKind::Internal) return &v;
  return nullptr;
}
Volume* Volumes::bySerial(uint32_t s, uint64_t b) {
  for (Volume& v : v_)
    if (v.known_ && v.info_.serial == s && v.info_.bytes == b) return &v;
  return nullptr;
}
int Volumes::attach(const DriveInfo& d) {
  Volume* v = nullptr;
  {
    Lock l(m_);
    for (Volume& x : v_)  // la misma unidad vuelve a su sitio
      if (x.known_ && !x.on_ && x.info_.serial == d.serial && x.info_.bytes == d.bytes) v = &x;
    for (Volume& x : v_)
      if (!v && !x.known_) v = &x;
    for (Volume& x : v_)
      if (!v && !x.on_) v = &x;
    if (!v) return -1;
    Lock k(v->m_);
    v->info_ = d, v->known_ = true;
    v->gen_ = (v->gen_ + 1) & 0x7FFF;
    v->on_ = true;
    for (Volume& x : v_)  // otra unidad que uso ese punto de montaje ya no lo tiene
      if (&x != v && x.known_ && x.info_.root.is(d.root)) x.info_.root = "";
  }
  ev_->post(Ev::DriveIn, v->slot_);
  return v->slot_;
}
void Volumes::lost(const char* r) {
  Volume* v = byRoot(r);
  if (v && v->on_.exchange(false)) ev_->post(Ev::DriveOut, v->slot_);
}
void Volumes::detach(const char* r) {
  Volume* v = byRoot(r);
  if (!v) return;
  lost(r);
  Lock l(v->m_);  // espera a la operacion en curso, que ya esta fallando
  for (int& f : v->fd_)
    if (f >= 0) ::close(f), f = -1;
}
bool Volumes::eject(int s) {
  if (s < 0 || s >= kMax) return false;
  Volume& v = v_[s];
  if (!v.on_ || v.info_.kind == DriveKind::Internal) return false;
  const Str<16> root = v.info_.root;
  {
    Lock l(v.m_);
    for (int& f : v.fd_)
      if (f >= 0) fsync(f), ::close(f), f = -1;
    v.on_ = false;
  }
  return hal_->unmount(root);
}
}  // namespace sp
