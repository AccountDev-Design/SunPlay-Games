#pragma once
// Medicion de rendimiento repetible: siempre los mismos sitios, horas y movimientos de camara.
// Los resultados se ven en pantalla y se guardan en gp4/rendimiento.txt para poder compararlos.
#include "game/intro/director.h"
#include "game/opt/perf.h"
namespace gp4 {
class Benchmark {
 public:
  static constexpr int kStations = 10;
  struct Row {
    uint32_t frames = 0, slow = 0, sumWork = 0, worst = 0, sumTotal = 0, sumGeo = 0, sumRaster = 0, sumLogic = 0, sumRest = 0;
    int tri = 0, dropped = 0, pending = 0;
    uint32_t cars = 0;
    float sumDetail = 0;
    float detail() const { return frames ? sumDetail / (float)frames : 0; }
    float work() const { return frames ? sumWork / (float)frames / 1000 : 0; }
    float fps() const { return sumTotal ? frames * 1e6f / sumTotal : 0; }
  } row[kStations];
  void start(int first = 0, int count = kStations);
  // Un frame. false al terminar. `perf` lleva los tiempos del frame anterior; `lod`, el detalle con que se dibujo.
  bool update(float dt, Session& s, const PerfMonitor& perf, float lod);
  void overlay(const Hud& h) const;
  static const char* name(int i);
  int index() const { return dir_.index() + first_; }
  bool done() const { return done_; }
  int text(char* out, int n, const char* version, int quality) const;  // informe para guardar

 private:
  Director dir_;
  bool done_ = false;
  int last_ = -1, first_ = 0;
};
}  // namespace gp4
