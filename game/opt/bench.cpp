#include "game/opt/bench.h"
#include <cstdio>
#include <cmath>
namespace gp4 {
// flags 4: gira 360 grados sin moverse. El resto recorre la calle de eye0 a eye1.
static const struct {
  const char* name;
  Shot shot;
} kStation[Benchmark::kStations] = {
    {"Centro, giro", {{1154, 2.2f, 545}, {1154, 2.f, 500}, {1154, 2.2f, 545}, {1154, 2.f, 500}, 8, 12, 62, Sky::Clear, nullptr, 4}},
    {"Centro, noche y lluvia", {{1154, 2.2f, 545}, {1154, 2.f, 500}, {1154, 2.2f, 545}, {1154, 2.f, 500}, 8, 22, 62, Sky::Rain, nullptr, 4}},
    {"Comercial, giro", {{892, 2.2f, 600}, {892, 2.f, 560}, {892, 2.2f, 600}, {892, 2.f, 560}, 8, 17, 62, Sky::Clear, nullptr, 4}},
    {"Paseo del Mar a 50 km/h", {{1563, 2.6f, 905.6f}, {1592.5f, 2.f, 911}, {1689, 2.6f, 912}, {1718.7f, 2.f, 907.5f}, 9, 12, 66, Sky::Clear, nullptr, 0}},
    {"Av. del Puente a 90", {{563.8f, 2.6f, 475}, {593.9f, 2.f, 475.7f}, {796, 2.6f, 505.3f}, {826, 2.f, 505}, 9, 16, 70, Sky::Cloudy, nullptr, 0}},
    {"Residencial, giro", {{1101, 2.2f, 300}, {1101, 2.f, 260}, {1101, 2.2f, 300}, {1101, 2.f, 260}, 8, 9, 62, Sky::Clear, nullptr, 4}},
    {"Puerto, giro", {{1745, 2.2f, 690}, {1745, 2.f, 650}, {1745, 2.2f, 690}, {1745, 2.f, 650}, 8, 15, 62, Sky::Fog, nullptr, 4}},
    {"Tormenta en el centro", {{1290, 2.2f, 575}, {1250, 2.f, 575}, {1290, 2.2f, 575}, {1250, 2.f, 575}, 8, 20, 62, Sky::Storm, nullptr, 4}},
    {"Montaña, giro", {{430, 3.f, 500}, {470, 2.f, 500}, {430, 3.f, 500}, {470, 2.f, 500}, 8, 18.3f, 62, Sky::Clear, nullptr, 4}},
    {"Vista aérea", {{1240, 60, 985}, {1120, 20, 700}, {1040, 70, 960}, {1160, 20, 700}, 8, 18.5f, 55, Sky::Clear, nullptr, 0}},
};
static Shot plan[Benchmark::kStations];
const char* Benchmark::name(int i) { return kStation[i].name; }
void Benchmark::start(int first, int count) {
  for (int i = 0; i < kStations; ++i) plan[i] = kStation[i].shot, row[i] = {};
  dir_.bars = false;
  first_ = first;
  dir_.play(plan + first, count, false);
  done_ = false, last_ = -1;
}
bool Benchmark::update(float dt, Session& s, const PerfMonitor& p, float lod) {
  if (done_) return false;
  // Los tiempos que trae `perf` son del frame anterior: solo valen si aquel ya mostraba este sitio.
  if (last_ >= 0) {
    Row& r = row[last_];
    const GfxStats g = s.r->gfx->stats();
    ++r.frames;
    r.sumWork += p.work, r.sumTotal += p.last[(int)Phase::Total];
    r.sumLogic += p.last[(int)Phase::Logic], r.sumGeo += p.last[(int)Phase::Geometry], r.sumRaster += p.last[(int)Phase::Raster];
    r.sumRest += p.last[(int)Phase::Prepare] + p.last[(int)Phase::Overlay];
    if (p.work > r.worst) r.worst = p.work;
    if (p.work > 33333) ++r.slow;
    if (g.trisOut > r.tri) r.tri = g.trisOut;
    r.dropped += g.trisDropped;
    if (s.stream.stats.pending > r.pending) r.pending = s.stream.stats.pending;
    r.cars += (uint32_t)s.traffic.stats.active, r.sumDetail += lod;
  }
  if (!dir_.update(dt, s)) {
    dir_.stop(s);
    done_ = true, last_ = -1;
    return false;
  }
  const int i = index();
  if (dir_.showing() && plan[i].flags & 4) {
    Camera& c = s.cam.manual;
    const float a = dir_.shotTime() / plan[i].time * 6.2832f + atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z);
    c.at = c.eye + V3{sinF(a) * 30, -.6f, cosF(a) * 30};
    s.cam.yaw = a;
  }
  last_ = dir_.showing() && dir_.shotTime() > .2f ? i : -1;
  return true;
}
void Benchmark::overlay(const Hud& h) const {
  dir_.overlay(h);
  h.blend(0, 0, h.w, 11, 0, 20);
  const int i = index() < kStations ? index() : kStations - 1;
  h.printf(4, 2, 0xFFFF, "Prueba %d de %d: %s", i + 1, kStations, name(i));
  if (row[i].frames) h.printf(236, 2, row[i].work() < 33.3f ? 0x6F2F : 0xFB8B, "%5.1f ms", (double)row[i].work());
}
int Benchmark::text(char* o, int n, const char* ver, int quality) const {
  static const char* const Q[4] = {"rapida", "equilibrada", "automatica", "alta"};
  int k = snprintf(o, (size_t)n, "GTA Retro P4 - rendimiento\r\nFirmware: %s   Calidad: %s\r\nTiempos de trabajo por imagen en ms (sin la espera de pantalla). Limite para 30 IPS: 33.3\r\n\r\n"
                                 "sitio;IPS;media;peor;%% lentas;logica;geometria;relleno;resto;triangulos;descartados;pendientes;coches;detalle\r\n", ver, Q[quality & 3]);
  for (int i = 0; i < kStations && k < n; ++i) {
    const Row& r = row[i];
    const float f = r.frames ? (float)r.frames : 1;
    k += snprintf(o + k, (size_t)(n - k), "%s;%.1f;%.1f;%.1f;%.1f;%.1f;%.1f;%.1f;%.1f;%d;%d;%d;%.1f;%.2f\r\n", name(i), (double)r.fps(), (double)r.work(), r.worst / 1000.0, 100.0 * r.slow / (double)f,
                  r.sumLogic / 1000.0 / (double)f, r.sumGeo / 1000.0 / (double)f, r.sumRaster / 1000.0 / (double)f, r.sumRest / 1000.0 / (double)f, r.tri, r.dropped, r.pending, r.cars / (double)f, (double)r.detail());
  }
  return k < n ? k : n - 1;
}
}  // namespace gp4
