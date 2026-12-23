#pragma once
// SunPlay Graphics Manager: quien manda en la pantalla. Interfaz y juego se turnan; nunca hay dos
// imagenes en camino ni se toca una que se este copiando.
#include "os/base/thread.h"
#include "os/hal.h"
namespace sp {
class Screen {
 public:
  void begin(Hal* h) { hal_ = h; }
  void show(const uint16_t* image, int w, int h) {
    Lock l(m_);
    if (busy_) hal_->waitImage();
    hal_->present(image, w, h), busy_ = true;
  }
  void wait() {
    Lock l(m_);
    if (busy_) hal_->waitImage(), busy_ = false;
  }

 private:
  Hal* hal_ = nullptr;
  Mutex m_;
  bool busy_ = false;
};
}  // namespace sp
