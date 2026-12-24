#pragma once
// Host de PC para herramientas, simulador y pruebas: dos carpetas hacen de paquete y de partidas.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "nr.h"
namespace nr {
class PcHost : public Host {
 public:
  std::string app = ".", save = "/tmp";
  bool quiet = false, failWrites = false, unplugged = false;
  size_t bigUsed = 0, fastUsed = 0;
  uint64_t clock = 0;      // reloj simulado; 0 = el de verdad
  int writes = 0;
  void* big(size_t n) override { return bigUsed += n, grab(n); }
  void* fast(size_t n) override { return fastUsed += n, grab(n); }
  uint16_t* work() override { static uint16_t* w = (uint16_t*)grab(230400); return w; }
  uint64_t micros() override { return clock ? clock : (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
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
  bool write(const char* p, const void* d, uint32_t n) override {
    if (failWrites || unplugged) return false;
    ++writes;
    const std::string a = save + "/" + p, t = a + ".tmp";
    FILE* f = fopen(t.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(d, 1, n, f) == n;
    return fclose(f) == 0 && ok && rename(t.c_str(), a.c_str()) == 0;
  }
  bool remove(const char* p) override { return ::remove((save + "/" + p).c_str()) == 0; }

 private:
  static void* grab(size_t n) { void* p = aligned_alloc(128, (n + 127) & ~(size_t)127); return p ? memset(p, 0, n) : p; }
  FILE* open(bool s, const char* p, const char* m) { return unplugged ? nullptr : fopen(((s ? save : app) + "/" + p).c_str(), m); }
};
}  // namespace nr
