// Tareas, memoria, compresion y firmas en el ESP32-P4.
#include <cstring>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/ecdsa.h"
#include "miniz.h"
#include "os/base/sha256.h"
#include "os/base/text.h"
#include "os/base/thread.h"
#include "os/package/spg.h"
namespace sp {
Mutex::Mutex() : h_(xSemaphoreCreateRecursiveMutex()) {}
Mutex::~Mutex() { vSemaphoreDelete((SemaphoreHandle_t)h_); }
void Mutex::lock() { xSemaphoreTakeRecursive((SemaphoreHandle_t)h_, portMAX_DELAY); }
void Mutex::unlock() { xSemaphoreGiveRecursive((SemaphoreHandle_t)h_); }
void* semNew(uint32_t max, uint32_t i) { return xSemaphoreCreateCounting(max, i); }
bool semTake(void* s, uint32_t ms) { return xSemaphoreTake((SemaphoreHandle_t)s, ms == kForever ? portMAX_DELAY : pdMS_TO_TICKS(ms)) == pdTRUE; }
void semGive(void* s) { xSemaphoreGive((SemaphoreHandle_t)s); }
void semFree(void* s) { vSemaphoreDelete((SemaphoreHandle_t)s); }
void sleepMs(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
uint64_t micros() { return (uint64_t)esp_timer_get_time(); }
void** taskLocal() {
  static void* spare[2];
  // FreeRTOS guarda un puntero por tarea; se devuelve donde escribirlo
  struct Slot {
    void* v;
  };
  auto* s = (Slot*)pvTaskGetThreadLocalStoragePointer(nullptr, 1);
  if (!s) {
    s = (Slot*)heap_caps_calloc(1, sizeof(Slot), MALLOC_CAP_SPIRAM);
    if (!s) return &spare[xPortGetCoreID()];
    vTaskSetThreadLocalStoragePointer(nullptr, 1, s);
  }
  return &s->v;
}
namespace {
struct Start {
  void (*fn)(void*);
  void* arg;
  bool psram;
};
void entry(void* a) {
  const Start s = *(Start*)a;
  heap_caps_free(a);
  s.fn(s.arg);
  heap_caps_free(pvTaskGetThreadLocalStoragePointer(nullptr, 1));
  vTaskSetThreadLocalStoragePointer(nullptr, 1, nullptr);
  s.psram ? vTaskDeleteWithCaps(nullptr) : vTaskDelete(nullptr);
}
}  // namespace
bool taskStart(void (*fn)(void*), void* arg, const TaskSpec& t) {
  auto* s = (Start*)heap_caps_malloc(sizeof(Start), MALLOC_CAP_SPIRAM);
  if (!s) return false;
  *s = {fn, arg, t.psram};
  const BaseType_t core = t.core < 0 ? tskNO_AFFINITY : t.core;
  const BaseType_t ok = t.psram ? xTaskCreatePinnedToCoreWithCaps(entry, t.name, t.stack, s, (UBaseType_t)t.prio, nullptr, core, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
                                : xTaskCreatePinnedToCore(entry, t.name, t.stack, s, (UBaseType_t)t.prio, nullptr, core);
  if (ok != pdPASS) heap_caps_free(s), logf("sin memoria para la tarea %s", t.name);
  return ok == pdPASS;
}
static void* zeroed(size_t n, size_t al, uint32_t caps) {
  return heap_caps_aligned_calloc(al < 16 ? 16 : al, 1, (n + 15) & ~(size_t)15, caps | MALLOC_CAP_8BIT);
}
void* bigAlloc(size_t n, size_t al) { return zeroed(n, al, MALLOC_CAP_SPIRAM); }
void* fastAlloc(size_t n, size_t al) { return zeroed(n, al, MALLOC_CAP_INTERNAL); }
void memFree(void* p) { heap_caps_free(p); }
bool inflateBlock(const uint8_t* in, uint32_t size, uint8_t* out, uint32_t n) {
  static Mutex m;  // el descompresor ocupa 11 KB: uno para todos, en PSRAM
  static tinfl_decompressor* d = nullptr;
  Lock l(m);
  if (!d) d = (tinfl_decompressor*)heap_caps_malloc(sizeof *d, MALLOC_CAP_SPIRAM);
  if (!d) return false;
  tinfl_init(d);
  size_t ni = size, no = n;
  const tinfl_status r = tinfl_decompress(d, in, &ni, out, out, &no, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  return r == TINFL_STATUS_DONE && no == n && ni == size;
}
bool verifyP256(const uint8_t key[64], const uint8_t digest[32], const uint8_t sig[64]) {
  mbedtls_ecp_group g;
  mbedtls_ecp_point q;
  mbedtls_mpi r, s;
  mbedtls_ecp_group_init(&g), mbedtls_ecp_point_init(&q), mbedtls_mpi_init(&r), mbedtls_mpi_init(&s);
  uint8_t p[65] = {4};
  memcpy(p + 1, key, 64);
  const bool ok = !mbedtls_ecp_group_load(&g, MBEDTLS_ECP_DP_SECP256R1) && !mbedtls_ecp_point_read_binary(&g, &q, p, 65) && !mbedtls_ecp_check_pubkey(&g, &q) && !mbedtls_mpi_read_binary(&r, sig, 32) &&
                  !mbedtls_mpi_read_binary(&s, sig + 32, 32) && !mbedtls_ecdsa_verify(&g, digest, 32, &q, &r, &s);
  mbedtls_mpi_free(&s), mbedtls_mpi_free(&r), mbedtls_ecp_point_free(&q), mbedtls_ecp_group_free(&g);
  return ok;
}
}  // namespace sp
