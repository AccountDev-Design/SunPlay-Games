#pragma once
// SunPlay Audio Manager: un solo altavoz para todos. Aplica el volumen y hace sonar la interfaz
// cuando no suena un juego.
#include <atomic>
#include "os/base/thread.h"
#include "os/hal.h"
namespace sp {
enum class Sound : uint8_t { None, Move, Select, Back, Error, Done, Boot };
class AudioManager {
 public:
  bool begin(Hal* h);
  void volume(int percent) { gain_ = percent * percent * 256 / 10000; }
  void enable(bool on) { on_ = on; }
  void play(Sound s) {
    if (on_ && s != Sound::None) want_ = (uint8_t)s, semGive(wake_);
  }
  // Juego
  bool gameOpen(uint32_t rate);
  bool gameWrite(const int16_t* stereo, uint32_t frames);
  void gameClose();
  void gamePaused(bool p) { paused_ = p; }

 private:
  void run();
  void synth(Sound s);
  Hal* hal_ = nullptr;
  Mutex m_;
  void* wake_ = nullptr;
  std::atomic<int> gain_{125};
  std::atomic<uint8_t> want_{0};
  std::atomic<bool> on_{true}, game_{false}, paused_{false};
  uint32_t rate_ = 0;
};
}  // namespace sp
