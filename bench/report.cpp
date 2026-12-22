#include "report.h"
#include <cstdio>
namespace gp4 {
namespace {
constexpr uint16_t kWhite = 0xFFFF, kGrey = 0xAD55, kGood = 0x47E8, kWarn = 0xFE60, kBad = 0xF9A6, kTitle = 0x5E9F;
uint16_t grade(float us) { return us <= 0 ? kGrey : us <= 33333 ? kGood : us <= 45000 ? kWarn : kBad; }
const char* const kD[] = {"pequena", "media", "densa"};
const char* const kS[] = {"coche", "orbita", "giro", "calle", "vista"};
}  // namespace

bool Report::allSame() const {
  for (auto& d : row)
    for (auto& r : d)
      if (!r.same) return false;
  return true;
}
bool Report::allStable() const {
  for (auto& d : row)
    for (auto& r : d)
      if (!r.stable) return false;
  return true;
}
int Report::dropped() const {
  int n = 0;
  for (auto& d : row)
    for (auto& r : d) n += r.dropped;
  return n;
}
float Report::worst() const {
  float m = 0;
  for (auto& d : row)
    for (auto& r : d)
      if (r.max > m) m = r.max;
  return m;
}

void Report::drawResults(const Hud& h) const {
  h.fill(0, 0, h.w, h.h, 0x0862);
  h.text(6, 5, "GTA RETRO P4 - BENCHMARK FASE 2", kTitle);
  h.text(6, 17, "Milisegundos por imagen (menos de 33.3 = 30 FPS)", kGrey);
  h.text(6, 31, "TOMA", kGrey);
  for (int d = 0; d < kNumDensity; ++d) h.text(62 + d * 86, 31, kD[d], kGrey);
  for (int d = 0; d < kNumDensity; ++d) h.text(62 + d * 86, 40, "media  peor", kGrey);
  for (int s = 0; s < kNumShot; ++s) {
    const int y = 52 + s * 13;
    h.text(6, y, kS[s], kWhite);
    for (int d = 0; d < kNumDensity; ++d) {
      const Row& r = row[d][s];
      if (!r.done) {
        h.text(62 + d * 86, y, "  -", kGrey);
        continue;
      }
      h.printf(62 + d * 86, y, grade(r.avg), "%5.1f", (double)(r.avg / 1000));
      h.printf(62 + d * 86 + 36, y, grade(r.max), "%5.1f", (double)(r.max / 1000));
    }
  }
  h.text(6, 120, "FPS medios posibles:", kGrey);
  for (int d = 0; d < kNumDensity; ++d) {
    float t = 0;
    for (auto& r : row[d]) t += r.avg / kNumShot;
    h.printf(6 + d * 104, 131, grade(t), "%s %.1f", kD[d], (double)(t > 0 ? 1e6f / t : 0));
  }
  const bool ok = allSame() && allStable() && !dropped();
  h.text(6, 146, ok ? "Imagen: identica a la simulada, sin parpadeo" : "Imagen: revisar pagina 2",
         ok ? kGood : kWarn);
  h.text(6, 158, "Haz una foto de esta pantalla (1 de 2)", kWhite);
  h.printf(6, 169, kGrey, "%s  rev %d.%d  %d MHz", sys.build, sys.rev / 100, sys.rev % 100, sys.mhz);
}

void Report::drawDetails(const Hud& h) const {
  h.fill(0, 0, h.w, h.h, 0x0862);
  h.text(6, 5, "DETALLE (escena / geometria / relleno, en ms)", kTitle);
  for (int s = 0; s < kNumShot; ++s) {
    const int y = 18 + s * 10;
    h.text(6, y, kS[s], kWhite);
    for (int d = 0; d < kNumDensity; ++d) {
      const Row& r = row[d][s];
      h.printf(50 + d * 90, y, r.done ? kWhite : kGrey, "%3.1f %4.1f %4.1f", (double)(r.scene / 1000),
               (double)(r.geom / 1000), (double)(r.raster / 1000));
    }
  }
  int y = 72;
  auto line = [&](uint16_t c, const char* k, const char* v) {
    h.text(6, y, k, kGrey);
    h.text(126, y, v, c);
    y += 11;
  };
  char b[64];
  const Row& m = row[1][(int)Shot::Street];
  snprintf(b, sizeof b, "x%.2f (con uno solo %.1f ms)", (double)(m.avg > 0 ? m.one / m.avg : 0),
           (double)(m.one / 1000));
  line(kWhite, "Segundo nucleo", b);
  snprintf(b, sizeof b, "%.1f imagenes/s en calle media", (double)m.shown);
  line(kWhite, "Mostradas", b);
  snprintf(b, sizeof b, "%.1f ms por imagen", (double)(sys.ppaUs / 1000));
  line(kWhite, "Escalado PPA", b);
  snprintf(b, sizeof b, "leer %.0f escribir %.0f MB/s, %.0f ns", (double)sys.psRead, (double)sys.psWrite,
           (double)sys.psRandom);
  line(kWhite, "PSRAM", b);
  snprintf(b, sizeof b, "interna %d KB, PSRAM %d KB", sys.freeInternal, sys.freePsram);
  line(kWhite, "Memoria libre", b);
  snprintf(b, sizeof b, "trabajo %s, imagen %s", sys.workInternal ? "interna" : "PSRAM",
           sys.colorInternal ? "interna" : "PSRAM");
  line(sys.workInternal ? kWhite : kWarn, "Bufferes", b);
  int same = 0, stable = 0;
  for (auto& d : row)
    for (auto& r : d) same += r.same, stable += r.stable;
  const int all = kNumDensity * kNumShot;
  int k = snprintf(b, sizeof b, "%d/%d iguales, %d/%d estables", same, all, stable, all);
  if (dropped()) snprintf(b + k, sizeof b - k, " (!%d)", dropped());
  line(same == all && stable == all && !dropped() ? kGood : kWarn, "Imagenes", b);
  h.text(6, 158, "Haz una foto de esta pantalla (2 de 2)", kWhite);
  h.printf(6, 169, kGrey, "%s  tactil %s", sys.build,
           sys.touch ? "si: toca para jugar con la camara" : "no detectado");
}

void Report::print(void (*line)(const char*)) const {
  char b[200];
  snprintf(b, sizeof b, "# build=%s rev=%d mhz=%d interna_libre_kb=%d psram_libre_kb=%d trabajo=%s color=%s",
           sys.build, sys.rev, sys.mhz, sys.freeInternal, sys.freePsram, sys.workInternal ? "interna" : "psram",
           sys.colorInternal ? "interna" : "psram");
  line(b);
  snprintf(b, sizeof b, "# ppa_us=%.0f psram_leer_mbs=%.0f psram_escribir_mbs=%.0f psram_dispersa_ns=%.0f",
           (double)sys.ppaUs, (double)sys.psRead, (double)sys.psWrite, (double)sys.psRandom);
  line(b);
  line(
      "densidad,toma,media_us,peor_us,escena_us,geometria_us,relleno_us,un_nucleo_us,mostradas_fps,lentos_pct,"
      "objetos,"
      "triangulos,perdidos,igual,estable");
  for (int d = 0; d < kNumDensity; ++d)
    for (int s = 0; s < kNumShot; ++s) {
      const Row& r = row[d][s];
      if (!r.done) continue;
      snprintf(b, sizeof b, "%s,%s,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.1f,%.1f,%d,%d,%d,%d,%d", kDensityName[d],
               kShotName[s], (double)r.avg, (double)r.max, (double)r.scene, (double)r.geom, (double)r.raster,
               (double)r.one, (double)r.shown, (double)r.slow, r.objects, r.tris, r.dropped, r.same, r.stable);
      line(b);
    }
}
}  // namespace gp4
