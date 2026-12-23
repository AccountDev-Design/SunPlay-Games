// Tareas, memoria, compresion y firmas en el PC.
#include <openssl/bn.h>
#include <openssl/ec.h>
#include <openssl/ecdsa.h>
#include <openssl/obj_mac.h>
#include <zlib.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include "os/base/sha256.h"
#include "os/base/thread.h"
#include "os/package/spg.h"
namespace sp {
Mutex::Mutex() : h_(new std::recursive_mutex) {}
Mutex::~Mutex() { delete (std::recursive_mutex*)h_; }
void Mutex::lock() { ((std::recursive_mutex*)h_)->lock(); }
void Mutex::unlock() { ((std::recursive_mutex*)h_)->unlock(); }
namespace {
struct Sem {
  std::mutex m;
  std::condition_variable c;
  uint32_t n, max;
};
}  // namespace
void* semNew(uint32_t max, uint32_t i) { return new Sem{{}, {}, i, max}; }
bool semTake(void* s, uint32_t ms) {
  auto& q = *(Sem*)s;
  std::unique_lock l(q.m);
  auto ok = [&] { return q.n > 0; };
  if (ms == kForever) q.c.wait(l, ok);
  else if (!q.c.wait_for(l, std::chrono::milliseconds(ms), ok)) return false;
  return --q.n, true;
}
void semGive(void* s) {
  auto& q = *(Sem*)s;
  std::lock_guard l(q.m);
  if (q.n < q.max) ++q.n;
  q.c.notify_one();
}
void semFree(void* s) { delete (Sem*)s; }
bool taskStart(void (*fn)(void*), void* a, const TaskSpec&) { return std::thread(fn, a).detach(), true; }
void** taskLocal() {
  static thread_local void* v;
  return &v;
}
void sleepMs(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
uint64_t micros() {
  static const auto t0 = std::chrono::steady_clock::now();
  return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count() + 1000;
}
void* bigAlloc(size_t n, size_t al) {
  n = (n + al - 1) & ~(al - 1);
  void* p = aligned_alloc(al, n ? n : al);
  return p ? memset(p, 0, n) : nullptr;
}
void* fastAlloc(size_t n, size_t al) { return bigAlloc(n, al); }
void memFree(void* p) { free(p); }
bool inflateBlock(const uint8_t* in, uint32_t size, uint8_t* out, uint32_t n) {
  z_stream z{};
  if (inflateInit2(&z, -15) != Z_OK) return false;
  z.next_in = (Bytef*)in, z.avail_in = size, z.next_out = out, z.avail_out = n;
  const int r = inflate(&z, Z_FINISH);
  inflateEnd(&z);
  return r == Z_STREAM_END && z.avail_out == 0 && z.avail_in == 0;
}
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
bool verifyP256(const uint8_t key[64], const uint8_t digest[32], const uint8_t sig[64]) {
  EC_KEY* k = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
  BIGNUM *x = BN_bin2bn(key, 32, nullptr), *y = BN_bin2bn(key + 32, 32, nullptr);
  ECDSA_SIG* s = ECDSA_SIG_new();
  ECDSA_SIG_set0(s, BN_bin2bn(sig, 32, nullptr), BN_bin2bn(sig + 32, 32, nullptr));
  const bool ok = EC_KEY_set_public_key_affine_coordinates(k, x, y) == 1 && ECDSA_do_verify(digest, 32, s, k) == 1;
  ECDSA_SIG_free(s), BN_free(x), BN_free(y), EC_KEY_free(k);
  return ok;
}
}  // namespace sp
