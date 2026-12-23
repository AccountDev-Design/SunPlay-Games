#pragma once
// Conversiones rapidas. En RISC-V el redondeo va dentro de la propia instruccion.
#include <cstdint>
#include <cstring>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define GP4_HOT IRAM_ATTR
#elif defined(SUNPLAY) && defined(__riscv)
#define GP4_HOT __attribute__((section(".iram1.gp4")))  // segmento rapido del modulo .spx
#else
#define GP4_HOT
#endif
#define GP4_INLINE __attribute__((always_inline)) inline
namespace gp4 {
inline float absF(float f) { return __builtin_fabsf(f); }
#if defined(__riscv_flen)
inline int roundI(float f) {
  int r;
  asm("fcvt.w.s %0,%1,rne" : "=r"(r) : "f"(f));
  return r;
}
inline int ceilI(float f) {
  int r;
  asm("fcvt.w.s %0,%1,rup" : "=r"(r) : "f"(f));
  return r;
}
inline int floorI(float f) {
  int r;
  asm("fcvt.w.s %0,%1,rdn" : "=r"(r) : "f"(f));
  return r;
}
inline float minF(float a, float b) {
  float r;
  asm("fmin.s %0,%1,%2" : "=f"(r) : "f"(a), "f"(b));
  return r;
}
inline float maxF(float a, float b) {
  float r;
  asm("fmax.s %0,%1,%2" : "=f"(r) : "f"(a), "f"(b));
  return r;
}
#else
inline int satI(double d) { return d >= 2147483647.0 ? 2147483647 : d <= -2147483648.0 ? (int)0x80000000 : (int)d; }
inline int roundI(float f) { return satI(__builtin_rint((double)f)); }
inline int ceilI(float f) { return satI(__builtin_ceil((double)f)); }
inline int floorI(float f) { return satI(__builtin_floor((double)f)); }
inline float minF(float a, float b) { return a < b ? a : b; }
inline float maxF(float a, float b) { return a > b ? a : b; }
#endif
inline int floatBits(float f) {
  int i;
  memcpy(&i, &f, 4);
  return i;
}
}  // namespace gp4
