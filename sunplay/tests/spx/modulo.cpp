// Modulo de prueba: usa todo lo que un juego puede necesitar de C++ y de los dos segmentos.
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "sunplay/api.h"
static const SpApi* A;
struct Base {
  virtual ~Base() = default;
  virtual int f(int) const = 0;
};
struct Twice : Base { int f(int x) const override { return 2 * x; } };
struct Square : Base { int f(int x) const override { return x * x; } };
static Twice twice;
static Square square;
static const Base* const table[] = {&twice, &square};      // constantes (PSRAM) que apuntan a datos (interna)
static int counter = 40;
static int* pointer = &counter;                            // datos que apuntan a datos
static const char* const words[] = {"uno", "dos", "tres"};
struct Ctor { int v; Ctor() : v(counter + 2) {} } ctor;    // constructor estatico
static std::atomic<int> hits{0};
__attribute__((section(".iram1.0"), noinline)) int fast(int x) { return counter + (int)strlen(words[x]); }  // codigo rapido que llama al lento
extern "C" __attribute__((weak)) int missing(int);
static uint8_t big[70000];
static int fail(const char* w) { return A->log(SP_LOG_ERROR, w), 1; }
int sp_main(const SpApi* a) {
  A = a;
  if (ctor.v != 42 || *pointer != 40) return fail("estaticos");
  if (table[0]->f(21) != 42 || table[1]->f(7) != 49) return fail("tablas virtuales");
  if (fast(2) != 44) return fail("codigo rapido");
  if (missing) return fail("simbolo debil");
  for (uint8_t b : big) if (b) return fail("bss");
  std::map<std::string, std::vector<int>> m;
  for (int i = 0; i < 100; ++i) m[words[i % 3]].push_back(i);
  if (m["dos"].size() != 33) return fail("contenedores");
  char t[64];
  snprintf(t, sizeof t, "pi=%.4f raiz=%.3f %s", (double)std::atan2(0.f, -1.f), (double)std::sqrt(2.f), words[1]);
  if (strcmp(t, "pi=3.1416 raiz=1.414 dos")) return fail(t);
  void* sem = a->sem_new(1, 0);
  a->task_start([](void* s) { hits += 5; A->sem_give(s); }, sem, "hijo", 4096, SP_PRIO_IO, 1, false);
  a->sem_take(sem, 1000);
  if (hits != 5) return fail("tareas");
  static const std::string once = [] { return std::string(words[0]) + "!"; }();
  if (once != "uno!") return fail("estatico local");
  printf("modulo correcto: %s\n", t);
  return 7;
}
