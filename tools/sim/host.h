#pragma once
// Plataforma del PC para simular la placa: una carpeta hace de unidad USB (y otra, opcional,
// de unidad de origen) y un archivo hace de memoria interna.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "game/game.h"
#include "game/storage/posix_fs.h"
namespace gp4 {
// Unidad que se puede "desconectar" en marcha y que limita la lectura por frame.
class SimFs : public PosixFs {
 public:
  using PosixFs::PosixFs;
  std::atomic<bool> plugged{true};
  std::atomic<int64_t> budget{1ll << 60};  // bytes que quedan por leer
  bool present() override { return plugged && PosixFs::present(); }
  int open(const char* p, bool w) override { return plugged ? PosixFs::open(p, w) : -1; }
  int32_t read(int h, uint32_t o, void* p, uint32_t n) override {
    budget -= n;
    return plugged ? PosixFs::read(h, o, p, n) : -1;
  }
  bool write(int h, const void* p, uint32_t n) override { return plugged && PosixFs::write(h, p, n); }
  int64_t size(const char* p) override { return plugged ? PosixFs::size(p) : -1; }
  bool rename(const char* a, const char* b) override { return plugged && PosixFs::rename(a, b); }
  bool remove(const char* p) override { return plugged && PosixFs::remove(p); }
  bool mkdir(const char* p) override { return plugged && PosixFs::mkdir(p); }
  bool space(uint64_t& t, uint64_t& f) override { return plugged && PosixFs::space(t, f); }
  const char* format() override { return "simulada"; }
};
class HostPlatform : public Platform {
 public:
  HostPlatform(const char* usb, const char* src, const char* cfg) : usb_(usb), src_(src ? src : "/nonexistent"), has_(src != nullptr), cfg_(cfg) {}
  FileSystem* usb() override { return &usb_; }
  SimFs& drive() { return usb_; }
  FileSystem* source(int i) override { return has_ && i == 0 ? &src_ : nullptr; }
  bool loadConfig(void* p, size_t n) override {
    FILE* f = fopen(cfg_.c_str(), "rb");
    if (!f) return false;
    const bool ok = fread(p, 1, n, f) == n;
    fclose(f);
    return ok;
  }
  bool saveConfig(const void* p, size_t n) override {
    if (noSave) return false;
    FILE* f = fopen(cfg_.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(p, 1, n, f) == n;
    fclose(f);
    return ok;
  }
  const char* version() override { return "simulador"; }
  uint64_t micros() override {
    return fixed ? clock : (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  }
  bool fixed = true;       // reloj simulado: las pruebas salen siempre igual
  uint64_t clock = 0;
  int restarts = 0, advice = 0;
  bool noSave = false;     // la memoria interna no deja guardar
  int usbAdvice() override { return advice; }
  const char* driveNote() override { return getenv("NOTE"); }
  const char* crash() override { return getenv("CRASH"); }
  void diagnose(char* o, size_t n) override {  // mismo formato que la placa, con datos inventados para ver la pantalla
    snprintf(o, n, "USB: directo\nConector lento: mandos\nTeclado: Logitech K400 Plus\nRatón: Logitech K400 Plus\nUnidad: simulada, 30000 MB\nTáctil: sí\nSonido: sí\n"
                   "Imágenes: 1234, errores: 0\nPPA: 3200 us por imagen\nCPU: 360 MHz\nInterna: 60 KB (mín. 52)\nPSRAM: 27684 KB (mín. 27684)");
  }
  void restart() override { ++restarts; }

 private:
  SimFs usb_;
  PosixFs src_;
  bool has_;
  std::string cfg_;
};
}  // namespace gp4
