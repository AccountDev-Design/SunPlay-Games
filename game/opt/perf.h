#pragma once
// Medidor de rendimiento y control automatico de detalle.
#include <cstdint>
namespace gp4 {
enum class Phase : uint8_t { Logic, Prepare, Geometry, Raster, Overlay, Present, Total, Count };
class PerfMonitor {
 public:
  void add(Phase p, uint32_t us) { cur_[(int)p] += us; }
  void endFrame(uint32_t totalUs, uint32_t budgetUs = 33333);
  // Medias y maximos del ultimo segundo, en microsegundos.
  uint32_t avg[(int)Phase::Count] = {}, peak[(int)Phase::Count] = {};
  uint32_t last[(int)Phase::Count] = {};  // el ultimo frame completo
  float fps = 0;
  uint32_t frames = 0, lost = 0;       // perdidos: por encima del presupuesto
  uint32_t work = 0;                   // ultimo frame sin contar la espera de pantalla
  uint32_t worst = 0;                  // peor frame desde el arranque de la partida
  uint64_t late[(int)Phase::Count] = {};  // suma de cada fase solo en los perdidos: dice que los retrasa

 private:
  uint32_t cur_[(int)Phase::Count] = {}, sum_[(int)Phase::Count] = {}, max_[(int)Phase::Count] = {}, n_ = 0, t_ = 0;
};
// Ajusta la distancia de dibujo para no pasar del tiempo disponible: baja rapido, sube despacio.
class LodManager {
 public:
  // quality: 0 rapida, 1 equilibrada, 2 automatica, 3 alta
  float update(uint32_t workUs, int quality, uint32_t budgetUs = 33333);
  float value = 1;

 private:
  float smooth_ = 0;
  int calm_ = 0;
};
}  // namespace gp4
