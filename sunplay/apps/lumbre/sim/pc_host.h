#pragma once
// Host de PC para herramientas, simulador y pruebas: dos carpetas hacen de paquete y de partidas.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <mutex>
#include <string>
#include "lb.h"
namespace lb {
class PcHost : public Host {
 public:
  std::string app = ".", save = "/tmp";
  bool quiet = false, failWrites = false;
  std::atomic<bool> unplugged{false};
  std::atomic<size_t> bigUsed{0}, fastUsed{0};
  std::atomic<uint64_t> clock{0};      // reloj simulado; 0 = el de verdad
  std::atomic<int> writes{0};
  std::atomic<size_t> live{0}, most{0};   // memoria grande en uso ahora, y lo mas que ha llegado a haber
  void* big(size_t n) override { bigUsed += n; void* p = grab(n); live += malloc_usable_size(p); if (live > most) most = live.load(); return p; }
  void* fast(size_t n) override { return fastUsed += n, grab(n); }
  std::mutex m_;
  bool lock(bool w) override { return w ? (m_.lock(), true) : m_.try_lock(); }
  void unlock() override { m_.unlock(); }
  void drop(void* p) override { if (p) live -= malloc_usable_size(p); free(p); }
  void show(const uint16_t*) override {}
  uint16_t* work() override { static uint16_t* w = (uint16_t*)grab(230400); return w; }
  uint64_t micros() override { return clock ? clock.load() : (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  MemoryInfo memory() override { return {60000, 50000, (uint32_t)((20u << 20) - bigUsed), (uint32_t)((20u << 20) - bigUsed)}; }
  void log(const char* t) override { if (!quiet) puts(t); }
  int64_t size(bool s, const char* p) override {
    FILE* f = open(s, p, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    return fclose(f), n;
  }
  bool read(bool s, const char* p, uint32_t o, void* d, uint32_t n) override {
    FILE* f = open(s, p, "rb");
    if (!f) return false;
    fseek(f, (long)o, SEEK_SET);
    const bool ok = fread(d, 1, n, f) == n;
    return fclose(f), ok;
  }
  int cutAt = -1;          // corta la corriente en la escritura numero N: esa queda a medias y no hay mas
  bool write(const char* p, const void* d, uint32_t n) override {
    if (failWrites || unplugged || dead()) return false;
    const bool cut = cutAt >= 0 && ops_++ == cutAt;
    FILE* f = fopen((save + "/" + p).c_str(), "wb");
    if (!f) return false;
    const size_t k = cut ? n / 2 : n;
    const bool ok = fwrite(d, 1, k, f) == n;
    ++writes;
    return fclose(f) == 0 && ok;
  }
  bool rename(const char* a, const char* b) override {
    if (unplugged || dead() || (cutAt >= 0 && ops_++ == cutAt) || size(true, b) >= 0) return false;
    return ::rename((save + "/" + a).c_str(), (save + "/" + b).c_str()) == 0;
  }
  bool remove(const char* p) override { return !dead() && !(cutAt >= 0 && ops_++ == cutAt) && ::remove((save + "/" + p).c_str()) == 0; }
  void revive() { cutAt = -1, ops_ = 0; }
  int ops() const { return ops_; }

 private:
  int ops_ = 0;
  bool dead() const { return cutAt >= 0 && ops_ > cutAt; }
  static void* grab(size_t n) { void* p = aligned_alloc(128, (n + 127) & ~(size_t)127); return p ? memset(p, 0, n) : p; }
  FILE* open(bool s, const char* p, const char* m) { return unplugged ? nullptr : fopen(((s ? save : app) + "/" + p).c_str(), m); }
};
}  // namespace lb
