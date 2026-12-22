#include "game/opt/perf.h"
#include <cstring>
namespace gp4 {
void PerfMonitor::endFrame(uint32_t total, uint32_t budget) {
  cur_[(int)Phase::Total] = total;
  work = total > cur_[(int)Phase::Present] ? total - cur_[(int)Phase::Present] : total;
  for (int i = 0; i < (int)Phase::Count; ++i) {
    sum_[i] += last[i] = cur_[i];
    if (cur_[i] > max_[i]) max_[i] = cur_[i];
    cur_[i] = 0;
  }
  ++n_, ++frames;
  t_ += total;
  if (work > budget) {
    ++lost;
    for (int i = 0; i < (int)Phase::Count; ++i) late[i] += last[i];
  }
  if (work > worst) worst = work;
  if (t_ < 1000000) return;
  fps = n_ * 1e6f / (float)t_;
  for (int i = 0; i < (int)Phase::Count; ++i) avg[i] = sum_[i] / n_, peak[i] = max_[i], sum_[i] = max_[i] = 0;
  n_ = t_ = 0;
}
float LodManager::update(uint32_t us, int q, uint32_t budget) {
  if (q == 0) return value = .68f;
  if (q == 1) return value = .85f;
  if (q == 3) return value = 1.1f;
  smooth_ += ((float)us - smooth_) * .12f;
  const float b = (float)budget;
  // Conduciendo, una imagen puede costar un 30 % mas que la anterior: se deja ese margen en la media,
  // y una sola imagen tardia ya baja el detalle.
  if (smooth_ > b * .86f || (float)us > b) value -= .03f, calm_ = 0;
  else if (smooth_ > b * .78f || (float)us > b * .92f) calm_ = 0;
  else if (++calm_ > 45) value += .01f, calm_ = 40;
  if (value < .5f) value = .5f;
  if (value > 1.12f) value = 1.12f;
  return value;
}
}  // namespace gp4
