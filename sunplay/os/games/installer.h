#pragma once
// SunPlay Game Installer: de un .spg en cualquier unidad a la unidad que elija el usuario.
// Nunca elige por su cuenta ni deja copias en otra parte.
#include <atomic>
#include "os/games/library.h"
namespace sp {
struct JobState {                 // lo escribe la tarea de trabajo, lo lee la interfaz
  enum Step : uint8_t { Idle, Checking, Downloading, Copying, Verifying, Finishing, Done, Failed, Cancelled };
  std::atomic<uint8_t> step{Idle};
  std::atomic<uint32_t> doneKb{0}, totalKb{1}, rateKb{0};
  std::atomic<bool> cancel{false}, pause{false};
  bool busy() const { return step > Idle && step < Done; }
  int percent() const { return (int)std::min<uint64_t>(100, (uint64_t)doneKb * 100 / (totalKb ? (uint32_t)totalKb : 1)); }
  void start(Step s, uint64_t total) { doneKb = 0, totalKb = (uint32_t)(total >> 10) + 1, step = s; }
};
struct DestinationCheck {
  bool ok = false;
  uint64_t need = 0, free = 0;
  std::string why;                // si no vale, el motivo
};
class Installer {
 public:
  Installer(Volumes& v, Library& l) : vols_(v), lib_(l) {}
  DestinationCheck check(const Package& p, int slot);
  // En la tarea de trabajo. Devuelve "" o el motivo del fallo; el destino queda como estaba.
  std::string install(const Package& p, int slot, JobState& s);

 private:
  Volumes& vols_;
  Library& lib_;
};
}  // namespace sp
