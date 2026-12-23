#include "os/system/audio.h"
#include <cmath>
namespace sp {
static constexpr uint32_t kUiRate = 22050;
bool AudioManager::begin(Hal* h) {
  hal_ = h, wake_ = semNew(1, 0);
  rate_ = hal_->audioOpen(kUiRate) ? kUiRate : 0;
  return rate_ && taskStart([](void* a) { ((AudioManager*)a)->run(); }, this, {"sonido_ui", 3072, 8, 0, true});
}
void AudioManager::run() {
  for (;;) {
    semTake(wake_, kForever);
    if (const auto s = (Sound)want_.exchange(0); s != Sound::None && (!game_ || paused_)) synth(s);
  }
}
void AudioManager::synth(Sound s) {
  struct Note { float hz; int ms; float vol; };
  static const Note kMove[] = {{1320, 22, .16f}}, kSel[] = {{880, 35, .22f}, {1320, 60, .22f}}, kBack[] = {{880, 35, .2f}, {587, 55, .2f}}, kErr[] = {{220, 90, .28f}, {196, 130, .28f}},
                    kDone[] = {{784, 70, .22f}, {988, 70, .22f}, {1318, 160, .22f}}, kBoot[] = {{196, 260, .2f}, {294, 260, .22f}, {392, 260, .24f}, {587, 900, .26f}};
  const Note* n = nullptr;
  int k = 0;
  switch (s) {
    case Sound::Move: n = kMove, k = 1; break;
    case Sound::Select: n = kSel, k = 2; break;
    case Sound::Back: n = kBack, k = 2; break;
    case Sound::Error: n = kErr, k = 2; break;
    case Sound::Done: n = kDone, k = 3; break;
    case Sound::Boot: n = kBoot, k = 4; break;
    default: return;
  }
  int16_t b[128];
  for (; k--; ++n) {
    Lock l(m_);
    if (!rate_ || (game_ && !paused_)) return;
    const int total = (int)(rate_ * (uint32_t)n->ms / 1000);
    float ph = 0;
    const float step = 6.2831853f * n->hz / (float)rate_;
    for (int i = 0; i < total;) {
      int c = 0;
      for (; c < 64 && i < total; ++c, ++i) {
        const float x = (float)i / (float)total, env = fminf(x * 12, 1.f) * (1 - x) * (1 - x);  // ataque suave: sin chasquidos
        const auto v = (int16_t)((sinf(ph) + .25f * sinf(2 * ph)) * env * n->vol * 32767 * (float)gain_ / 256);
        b[2 * c] = b[2 * c + 1] = v;
        ph += step;
        if (ph > 6.2831853f) ph -= 6.2831853f;
      }
      if (!hal_->audioWrite(b, (uint32_t)c)) return;
    }
  }
}
bool AudioManager::gameOpen(uint32_t rate) {
  if (rate < 8000 || rate > 48000) return false;
  Lock l(m_);
  if (rate != rate_ && !hal_->audioOpen(rate)) return false;
  return rate_ = rate, game_ = true;
}
bool AudioManager::gameWrite(const int16_t* p, uint32_t n) {
  int16_t b[256];
  const int g = gain_;
  while (n) {
    const uint32_t k = n < 128 ? n : 128;
    for (uint32_t i = 0; i < 2 * k; ++i) b[i] = (int16_t)(p[i] * g >> 8);
    if (!hal_->audioWrite(b, k)) return false;
    p += 2 * k, n -= k;
  }
  return true;
}
void AudioManager::gameClose() {
  Lock l(m_);
  game_ = false, paused_ = false;
  if (rate_ != kUiRate) rate_ = hal_->audioOpen(kUiRate) ? kUiRate : 0;
}
}  // namespace sp
