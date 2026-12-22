#include "memoria.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
namespace {
constexpr int kMax = 2048;  // reservas vivas a la vez; potencia de 2
struct Alloc {
  void* p;
  uint32_t size, ms;
  char task[12];
};
Alloc* live = nullptr;  // tabla dispersa en PSRAM
int lost = 0;
struct Group {
  char task[12];
  uint32_t size, count, first, last;
};
Group* g = nullptr;  // tambien en PSRAM: esta herramienta no debe gastar lo que mide
TaskStatus_t* t = nullptr;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
int slot(const void* p) { return (int)(((uint32_t)p >> 3) * 2654435761u >> 21) & (kMax - 1); }
}  // namespace
extern "C" void esp_heap_trace_alloc_hook(void* p, size_t size, uint32_t) {
  if (!live || !p || !esp_ptr_internal(p)) return;
  const char* t = xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED ? "arranque" : pcTaskGetName(nullptr);
  const uint32_t ms = (uint32_t)(esp_timer_get_time() / 1000);
  portENTER_CRITICAL_SAFE(&mux);
  int i = slot(p), k = 0;
  while (k < 64 && live[i].p && live[i].p != p) i = (i + 1) & (kMax - 1), ++k;
  if (k < 64) {
    live[i].p = p, live[i].size = (uint32_t)size, live[i].ms = ms;
    strncpy(live[i].task, t, sizeof live[i].task - 1);
  } else
    ++lost;
  portEXIT_CRITICAL_SAFE(&mux);
}
extern "C" void esp_heap_trace_free_hook(void* p) {
  if (!live || !p || !esp_ptr_internal(p)) return;
  portENTER_CRITICAL_SAFE(&mux);
  int i = slot(p);
  for (int k = 0; k < 64; ++k, i = (i + 1) & (kMax - 1))
    if (live[i].p == p) {
      live[i].p = (void*)1;  // hueco reutilizable que no corta la busqueda
      break;
    } else if (!live[i].p)
      break;
  portEXIT_CRITICAL_SAFE(&mux);
}
namespace memoria {
void begin() {
  g = (Group*)heap_caps_calloc(160, sizeof(Group), MALLOC_CAP_SPIRAM);
  t = (TaskStatus_t*)heap_caps_calloc(32, sizeof(TaskStatus_t), MALLOC_CAP_SPIRAM);
  if (g && t) live = (Alloc*)heap_caps_calloc(kMax, sizeof(Alloc), MALLOC_CAP_SPIRAM);
}
void inspect(char* out, size_t cap) {
  size_t n = 0;
  auto say = [&](const char* f, ...) {
    va_list a;
    va_start(a, f);
    if (n < cap) n += (size_t)std::max(0, vsnprintf(out + n, cap - n, f, a));
    va_end(a);
  };
  out[0] = 0;
  static const struct {
    const char* name;
    uint32_t caps;
  } K[] = {{"interna", MALLOC_CAP_INTERNAL}, {"interna con DMA", MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA}, {"LP", MALLOC_CAP_RTCRAM}, {"SPM", MALLOC_CAP_SPM}, {"PSRAM", MALLOC_CAP_SPIRAM}};
  for (const auto& k : K) {
    multi_heap_info_t h;
    heap_caps_get_info(&h, k.caps);
    say("%s: libres %u, bloque mayor %u, minimo %u, reservas %u\n", k.name, (unsigned)h.total_free_bytes, (unsigned)h.largest_free_block, (unsigned)h.minimum_free_bytes, (unsigned)h.allocated_blocks);
  }
  int ng = 0;
  uint32_t total = 0;
  for (int i = 0; live && i < kMax; ++i) {
    Alloc a;
    portENTER_CRITICAL(&mux);
    a = live[i];
    portEXIT_CRITICAL(&mux);
    if ((uintptr_t)a.p <= 1) continue;
    total += a.size;
    int k = 0;
    while (k < ng && (g[k].size != a.size || strcmp(g[k].task, a.task))) ++k;
    if (k == ng) {
      if (ng == 160) continue;
      memcpy(g[ng].task, a.task, sizeof a.task);
      g[ng].size = a.size, g[ng].count = 0, g[ng].first = a.ms, g[ng].last = a.ms, ++ng;
    }
    ++g[k].count, g[k].first = std::min(g[k].first, a.ms), g[k].last = std::max(g[k].last, a.ms);
  }
  std::sort(g, g + ng, [](const Group& a, const Group& b) { return a.size * a.count > b.size * b.count; });
  say("reservas apuntadas: %u bytes; sin apuntar: %d\n", (unsigned)total, lost);
  for (int k = 0; k < ng && k < 40; ++k)
    say("%-11s %4u x %5u = %6u  entre %u y %u ms\n", g[k].task, (unsigned)g[k].count, (unsigned)g[k].size, (unsigned)(g[k].size * g[k].count), (unsigned)g[k].first, (unsigned)g[k].last);
  if (!live) return;
  const int nt = (int)uxTaskGetSystemState(t, 32, nullptr);
  for (int k = 0; k < nt; ++k)
    say("pila %-12s sobran %5u  prioridad %u  %s\n", t[k].pcTaskName, (unsigned)t[k].usStackHighWaterMark, (unsigned)t[k].uxCurrentPriority, esp_ptr_external_ram(t[k].pxStackBase) ? "PSRAM" : "interna");
}
}  // namespace memoria
