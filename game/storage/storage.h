#pragma once
// Cola de trabajos de la tarea de almacenamiento. Es la UNICA que toca la unidad USB:
// el juego deja pedidos y sigue dibujando; el resultado se consulta en los frames siguientes.
#include <atomic>
#include "game/platform.h"
namespace gp4 {
class Storage {
 public:
  using Fn = void (*)(void*);
  bool post(Fn fn, void* arg) {  // hilo principal
    const uint32_t h = head_.load(std::memory_order_relaxed);
    if (h - tail_.load(std::memory_order_acquire) == kMax) return false;
    job_[h % kMax] = {fn, arg};
    head_.store(h + 1, std::memory_order_release);
    return true;
  }
  bool step() {  // tarea de almacenamiento: un trabajo, o false si no hay
    const uint32_t t = tail_.load(std::memory_order_relaxed);
    if (t == head_.load(std::memory_order_acquire)) return false;
    const Job j = job_[t % kMax];
    j.fn(j.arg);
    tail_.store(t + 1, std::memory_order_release);
    return true;
  }
  bool idle() const { return tail_.load(std::memory_order_acquire) == head_.load(std::memory_order_acquire); }

 private:
  static constexpr uint32_t kMax = 8;
  struct Job {
    Fn fn;
    void* arg;
  } job_[kMax] = {};
  std::atomic<uint32_t> head_{0}, tail_{0};
};
}  // namespace gp4
