// Arranque de los modulos: lo que la biblioteca de C necesita del sistema, resuelto con la tabla
// SpApi. Cada juego lleva su propia copia de la biblioteca; no comparte nada con el firmware.
#include <errno.h>
#include <reent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <new>
#include "sunplay/api.h"
static const SpApi* api;
extern "C" {
typedef void (*Init)();
extern Init __init_array_start[], __init_array_end[];
void* __dso_handle = nullptr;

int _sp_start(const SpApi* a) {
  api = a;
  for (Init* f = __init_array_start; f < __init_array_end; ++f) (*f)();
  return sp_main(a);
}

// ---- Estado de la biblioteca, uno por tarea ----
struct _reent* __getreent(void) {
  static struct _reent fallback = _REENT_INIT(fallback);
  void** slot = api->task_local();
  if (!slot) return &fallback;
  if (!*slot) {
    auto* r = (struct _reent*)api->alloc(sizeof(struct _reent), 16, SP_MEM_BIG);
    if (!r) return &fallback;
    _REENT_INIT_PTR(r);
    *slot = r;
  }
  return (struct _reent*)*slot;
}

// ---- Memoria: malloc va a la PSRAM ----
void* malloc(size_t n) { return api->alloc(n ? n : 1, 16, SP_MEM_BIG); }
void* calloc(size_t a, size_t b) { return b && a > SIZE_MAX / b ? nullptr : malloc(a * b); }  // alloc ya entrega ceros
void* realloc(void* p, size_t n) { return p ? api->resize(p, n) : malloc(n); }
void free(void* p) {
  if (p) api->release(p);
}
void* memalign(size_t al, size_t n) { return api->alloc(n, al, SP_MEM_BIG); }
void* aligned_alloc(size_t al, size_t n) { return memalign(al, n); }
void* _malloc_r(struct _reent*, size_t n) { return malloc(n); }
void* _calloc_r(struct _reent*, size_t a, size_t b) { return calloc(a, b); }
void* _realloc_r(struct _reent*, void* p, size_t n) { return realloc(p, n); }
void _free_r(struct _reent*, void* p) { free(p); }

// ---- Salida: printf acaba en el registro del sistema, linea a linea ----
static ssize_t put(const char* p, size_t n) {
  char b[128];
  for (size_t i = 0; i < n;) {
    size_t k = 0;
    while (i < n && k < sizeof b - 1 && p[i] != '\n') b[k++] = p[i++];
    if (i < n && p[i] == '\n') ++i;
    b[k] = 0;
    if (k) api->log(SP_LOG_INFO, b);
  }
  return (ssize_t)n;
}
ssize_t _write_r(struct _reent*, int, const void* p, size_t n) { return put((const char*)p, n); }
int _fstat_r(struct _reent*, int, struct stat* s) { return memset(s, 0, sizeof *s), s->st_mode = S_IFCHR, s->st_blksize = 128, 0; }
int _isatty_r(struct _reent*, int) { return 1; }
int _close_r(struct _reent* r, int) { return r->_errno = ENOSYS, -1; }
int _open_r(struct _reent* r, const char*, int, int) { return r->_errno = ENOSYS, -1; }
off_t _lseek_r(struct _reent* r, int, off_t, int) { return r->_errno = ENOSYS, -1; }
ssize_t _read_r(struct _reent* r, int, void*, size_t) { return r->_errno = ENOSYS, -1; }
void* _sbrk_r(struct _reent* r, ptrdiff_t) { return r->_errno = ENOMEM, (void*)-1; }
int _getpid_r(struct _reent*) { return 1; }
int _kill_r(struct _reent* r, int, int) { return r->_errno = ENOSYS, -1; }

// ---- Final ----
[[noreturn]] void _exit(int) {  // abort() y assert(): no hay a donde volver; el sistema lo ve como bloqueo
  api->log(SP_LOG_ERROR, "el juego ha llamado a abort()");
  for (;;) api->ack(SP_EV_QUIT, SP_ERR), api->sleep_ms(1000);
}
int __cxa_atexit(void (*)(void*), void*, void*) { return 0; }  // la memoria se devuelve entera al salir
[[noreturn]] void __cxa_pure_virtual() { _exit(1); }

// ---- Objetos estaticos dentro de funciones, con varias tareas ----
// byte 0: hecho; byte 1: en construccion. La variable esta en memoria interna: admite atomicas.
int __cxa_guard_acquire(int64_t* g) {
  auto* b = (uint8_t*)g;
  auto* w = (uint32_t*)g + 1;
  for (;;) {
    if (__atomic_load_n(b, __ATOMIC_ACQUIRE)) return 0;
    uint32_t zero = 0;
    if (__atomic_compare_exchange_n(w, &zero, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
      if (!__atomic_load_n(b, __ATOMIC_ACQUIRE)) return 1;
      __atomic_store_n(w, 0u, __ATOMIC_RELEASE);
      return 0;
    }
    api->sleep_ms(1);
  }
}
void __cxa_guard_release(int64_t* g) {
  __atomic_store_n((uint8_t*)g, 1, __ATOMIC_RELEASE);
  __atomic_store_n((uint32_t*)g + 1, 0u, __ATOMIC_RELEASE);
}
void __cxa_guard_abort(int64_t* g) { __atomic_store_n((uint32_t*)g + 1, 0u, __ATOMIC_RELEASE); }
}

// ---- C++ sin excepciones: los errores de la biblioteca paran el juego con un mensaje ----
[[noreturn]] static void stop(const char* w) { api->log(SP_LOG_ERROR, w), _exit(1); }
void* operator new(size_t n) {
  if (void* p = malloc(n)) return p;
  stop("sin memoria");
}
void* operator new[](size_t n) { return operator new(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return malloc(n); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return malloc(n); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }
namespace std {
void __throw_length_error(const char* w) { stop(w); }
void __throw_logic_error(const char* w) { stop(w); }
void __throw_out_of_range(const char* w) { stop(w); }
void __throw_out_of_range_fmt(const char* w, ...) { stop(w); }
void __throw_invalid_argument(const char* w) { stop(w); }
void __throw_bad_alloc() { stop("sin memoria"); }
void __throw_bad_array_new_length() { stop("sin memoria"); }
void __throw_bad_function_call() { stop("funcion vacia"); }
void __throw_system_error(int) { stop("error del sistema"); }
}  // namespace std
