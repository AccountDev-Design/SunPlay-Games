// Runtime minimo para ejecutar el nucleo del juego, compilado con el toolchain
// real del ESP32-P4, dentro de QEMU "virt". Sirve para contar instrucciones y
// cazar cuelgues. NO modela caches, PSRAM ni la frecuencia del P4.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <errno.h>
#include <reent.h>
extern "C" {
extern char __heap_start[], __stack_top[];
typedef void (*Init)();
extern Init __init_array_start[], __init_array_end[];
int main();
static char* brk_ = nullptr;
void* _sbrk(ptrdiff_t n) {
  if (!brk_) brk_ = __heap_start;
  if (brk_ + n > __stack_top - (1 << 20)) {
    errno = ENOMEM;
    return (void*)-1;
  }
  char* p = brk_;
  brk_ += n;
  return p;
}
long semi(long op, void* arg);  // en start.S (la secuencia necesita alineación fija)
int _write(int, const char* p, int n) {
  volatile uint8_t* uart = (volatile uint8_t*)0x10000000;
  for (int i = 0; i < n; ++i) *uart = (uint8_t)p[i];
  return n;
}
void _exit(int c) {
  *(volatile uint32_t*)0x100000 = c ? ((uint32_t)c << 16 | 0x3333) : 0x5555;
  for (;;) {}
}
int _close(int) { return -1; }
int _fstat(int, struct stat* s) {
  s->st_mode = S_IFCHR;
  return 0;
}
int _isatty(int) { return 1; }
int _lseek(int, int, int) { return 0; }
int _read(int, char*, int) { return 0; }
int _kill(int, int) { return -1; }
int _getpid() { return 1; }
int _open(const char*, int, int) { return -1; }
void* _sbrk_r(struct _reent*, ptrdiff_t n) { return _sbrk(n); }
ssize_t _write_r(struct _reent*, int f, const void* p, size_t n) { return _write(f, (const char*)p, (int)n); }
int _close_r(struct _reent*, int) { return -1; }
int _fstat_r(struct _reent*, int f, struct stat* s) { return _fstat(f, s); }
int _isatty_r(struct _reent*, int) { return 1; }
off_t _lseek_r(struct _reent*, int, off_t, int) { return 0; }
ssize_t _read_r(struct _reent*, int, void*, size_t) { return 0; }
int _kill_r(struct _reent*, int, int) { return -1; }
int _getpid_r(struct _reent*) { return 1; }
int _open_r(struct _reent*, const char*, int, int) { return -1; }
static struct _reent reent_ = _REENT_INIT(reent_);
struct _reent* __getreent() { return &reent_; }
void* __dso_handle = nullptr;
int __cxa_atexit(void (*)(void*), void*, void*) { return 0; }
void qemu_trap(uint32_t c, uint32_t e, uint32_t v) {
  printf("TRAP mcause=%u mepc=%08x mtval=%08x\n", (unsigned)c, (unsigned)e, (unsigned)v);
  fflush(stdout);
  _exit(9);
}
void qemu_main() {
  for (Init* f = __init_array_start; f < __init_array_end; ++f) (*f)();
  int r = main();
  fflush(stdout);
  _exit(r);
}
}
// Contador de instrucciones retiradas (exacto con -icount shift=0).
uint64_t instret() {
  uint32_t h, l, h2;
  do {
    asm volatile("csrr %0,minstreth;csrr %1,minstret;csrr %2,minstreth" : "=r"(h), "=r"(l), "=r"(h2));
  } while (h != h2);
  return (uint64_t)h << 32 | l;
}
// Escribe un fichero en el host via semihosting (capturas de pantalla).
void hostWrite(const char* path, const void* data, size_t n) {
  long o[3] = {(long)path, 5 /*wb*/, (long)strlen(path)};
  long f = semi(0x01, o);
  if (f < 0) return;
  long w[3] = {f, (long)data, (long)n};
  semi(0x05, w);
  long c[1] = {f};
  semi(0x02, c);
}
#ifdef PROFILE
// Perfil por muestreo: una interrupcion de reloj cada ~3700 instrucciones apunta
// en que direccion estaba el programa. Con -icount es repetible.
static uint32_t* samples_;
static uint32_t nsamples_;
constexpr uint32_t kMaxSamples = 400000;
static volatile uint32_t* const mtimecmp_ = (volatile uint32_t*)0x02004000;
static volatile uint32_t* const mtime_ = (volatile uint32_t*)0x0200BFF8;
extern "C" __attribute__((interrupt("machine"), aligned(4))) void profTick() {
  uint32_t pc;
  asm volatile("csrr %0,mepc" : "=r"(pc));
  if (nsamples_ < kMaxSamples) samples_[nsamples_++] = pc;
  mtimecmp_[1] = 0xFFFFFFFF;
  mtimecmp_[0] = mtime_[0] + 37;
  mtimecmp_[1] = 0;
}
void profStart() {
  if (!samples_) samples_ = (uint32_t*)malloc(kMaxSamples * 4);
  asm volatile("csrw mtvec,%0" : : "r"(profTick));
  mtimecmp_[1] = 0xFFFFFFFF;
  mtimecmp_[0] = mtime_[0] + 37;
  mtimecmp_[1] = 0;
  asm volatile("csrs mie,%0; csrsi mstatus,8" : : "r"(1u << 7));
}
void profStop(const char* path) {
  asm volatile("csrci mstatus,8");
  hostWrite(path, samples_, nsamples_ * 4);
  printf("muestras: %u\n", (unsigned)nsamples_);
}
#endif
