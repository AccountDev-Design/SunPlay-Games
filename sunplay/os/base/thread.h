#pragma once
// Tareas, cerrojos y reloj. Dos versiones: port/esp (FreeRTOS) y port/host (hilos del PC).
#include <cstddef>
#include <cstdint>
namespace sp {
constexpr uint32_t kForever = UINT32_MAX;
class Mutex {
 public:
  Mutex();
  ~Mutex();
  Mutex(const Mutex&) = delete;
  void lock();
  void unlock();

 private:
  void* h_;
};
class Lock {
 public:
  explicit Lock(Mutex& m) : m_(m) { m_.lock(); }
  ~Lock() { m_.unlock(); }

 private:
  Mutex& m_;
};
void* semNew(uint32_t max, uint32_t initial);
bool semTake(void* s, uint32_t ms);
void semGive(void* s);
void semFree(void* s);
struct TaskSpec {
  const char* name;
  uint32_t stack;
  int prio;        // 1..20, como en FreeRTOS
  int core;        // 0, 1 o -1
  bool psram;      // pila en PSRAM: para tareas que casi siempre esperan
};
// La tarea termina cuando la funcion vuelve. false si no hay memoria.
bool taskStart(void (*fn)(void*), void* arg, const TaskSpec& s);
void** taskLocal();                 // un puntero propio de cada tarea
void sleepMs(uint32_t ms);
uint64_t micros();
void* bigAlloc(size_t n, size_t align = 16);    // PSRAM, a cero; nullptr si no hay
void* fastAlloc(size_t n, size_t align = 16);   // interna, a cero
void memFree(void* p);
}  // namespace sp
