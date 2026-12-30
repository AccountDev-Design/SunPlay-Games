#include "game/opt/sonda.h"
#include <cmath>
#include <cstdio>
#include <cstring>
namespace gp4 {
Sonda sonda;
const char* Sonda::nombre(int t) {
  static const char* const N[kTramos] = {"trafico", "coches", "dinamica", "suelo", "paredes", "contactos", "vecinos", "efectos", "solidos", "cuerpos", "aire"};
  return t >= 0 && t < kTramos ? N[t] : "?";
}
void Sonda::clear() {
  memset(cur_, 0, sizeof cur_), memset(n_, 0, sizeof n_), memset(sum_, 0, sizeof sum_), memset(veces_, 0, sizeof veces_), memset(fase_, 0, sizeof fase_);
  memset(max_, 0, sizeof max_), memset(faseMax_, 0, sizeof faseMax_), memset(cubo_, 0, sizeof cubo_), memset(seg_, 0, sizeof seg_), memset(segMax_, 0, sizeof segMax_);
  trabajo_ = total_ = completa_ = simple_ = dormidos_ = 0;
  ayud_ = esp_ = segAyud_ = segEsp_ = 0, ayudMax_ = 0;
  peor_ = im_ = tarde_ = segN_ = segUs_ = 0, completaMax_ = 0;
}
void Sonda::imagen(const PerfMonitor& p, uint32_t presupuesto, Platform& plat) {
  const uint32_t otro = ayudante, falta = esperando;
  ayudante = esperando = 0;
  if (!on) return;
  // Frecuencia real del nucleo: ciclos contra el reloj de microsegundos. Solo vale si los dos corren (en QEMU y en las pruebas, no)
  const uint64_t t = plat.micros();
  const uint32_t c = ciclos();
  if (mhz <= 0 || medido_) {
    if (us0_ && t > us0_ && t - us0_ < 1000000) {
      const float f = (float)(c - cy0_) / (float)(t - us0_);
      if (f > 40 && f < 1200) mhz = medido_ ? mhz + (f - mhz) * .05f : f, medido_ = true;
    }
    us0_ = t, cy0_ = c;
  }
  ++im_, trabajo_ += p.work, total_ += p.last[(int)Phase::Total], tarde_ += p.work > presupuesto;
  if (p.work > peor_) peor_ = p.work;
  const uint32_t q = p.work / 500;
  ++cubo_[q < kCubos ? q : kCubos - 1];
  for (int i = 0; i < (int)Phase::Count; ++i) { fase_[i] += p.last[i]; if (p.last[i] > faseMax_[i]) faseMax_[i] = p.last[i]; }
  for (int i = 0; i < kTramos; ++i) {
    sum_[i] += cur_[i], seg_[i] += cur_[i], veces_[i] += n_[i];
    if (cur_[i] > max_[i]) max_[i] = cur_[i];
    if (cur_[i] > segMax_[i]) segMax_[i] = cur_[i];
    cur_[i] = n_[i] = 0;
  }
  ayud_ += otro, esp_ += falta, segAyud_ += otro, segEsp_ += falta;
  if (otro > ayudMax_) ayudMax_ = otro;
  completa_ += (uint64_t)nCompleta, simple_ += (uint64_t)nSimple, dormidos_ += (uint64_t)nDormidos;
  if (nCompleta > completaMax_) completaMax_ = nCompleta;
  ++segN_, segUs_ += p.last[(int)Phase::Total];
  if (segUs_ < 1000000) return;
  for (int i = 0; i < kTramos; ++i) ahora[i] = us(seg_[i]) / (float)segN_, pico[i] = us(segMax_[i]), seg_[i] = segMax_[i] = 0;
  nucleo1 = (float)segAyud_ / (float)segN_, espera = (float)segEsp_ / (float)segN_, segAyud_ = segEsp_ = 0;
  tSerie_ += (float)segUs_ * 1e-6f;
  segN_ = segUs_ = 0, p95 = percentil(.95f), p99 = percentil(.99f), mem = plat.memory();
  if (!serie || tSerie_ < cada) return;
  tSerie_ = 0;
  char b[320];
  linea(b, sizeof b), plat.log(b);
}
float Sonda::percentil(float f) const {
  uint32_t n = 0;
  const uint32_t k = (uint32_t)((float)im_ * f);
  for (int i = 0; i < kCubos; ++i) if ((n += cubo_[i]) > k) return fminf((float)(i + 1) * 500, (float)peor_);
  return (float)peor_;
}
Sonda::Informe Sonda::informe() const {
  Informe r;
  if (!im_) return r;
  const float k = 1 / (float)im_;
  r.imagenes = im_, r.tarde = tarde_, r.media = (float)trabajo_ * k, r.peor = (float)peor_, r.p50 = percentil(.5f), r.p95 = percentil(.95f), r.p99 = percentil(.99f);
  r.fps = total_ ? (float)im_ * 1e6f / (float)total_ : 0;
  for (int i = 0; i < (int)Phase::Count; ++i) r.fase[i] = (float)fase_[i] * k, r.faseMax[i] = (float)faseMax_[i];
  for (int i = 0; i < kTramos; ++i) r.tramo[i] = us(sum_[i]) * k, r.tramoMax[i] = us(max_[i]), r.veces[i] = (float)veces_[i] * k;
  r.nucleo1 = (float)ayud_ * k, r.nucleo1Max = (float)ayudMax_, r.espera = (float)esp_ * k;
  r.psramLibre = mem.bigFree, r.internaLibre = mem.fastFree;
  if (base_ && mem.bigFree) r.psramUsada = big0_ - mem.bigFree, r.psramPico = big0_ - mem.bigMin, r.internaUsada = fast0_ - mem.fastFree, r.internaPico = fast0_ - mem.fastMin;
  r.completa = (float)completa_ * k, r.simple = (float)simple_ * k, r.dormidos = (float)dormidos_ * k, r.completaMax = completaMax_;
  return r;
}
void Sonda::linea(char* out, size_t n) const {
  const Informe r = informe();
  int o = snprintf(out, n, "SONDA %.1f IPS media %.1f p95 %.1f p99 %.1f peor %.1f ms;", (double)r.fps, (double)r.media / 1000, (double)r.p95 / 1000, (double)r.p99 / 1000, (double)r.peor / 1000);
  for (int i = 0; i < kTramos && o < (int)n; ++i) o += snprintf(out + o, n - (size_t)o, " %s %.0f", nombre(i), (double)ahora[i]);
  if (o < (int)n) snprintf(out + o, n - (size_t)o, " us; nucleo 1 %.1f ms; PSRAM %u K interna %u K", (double)nucleo1 / 1000, (unsigned)(r.psramLibre >> 10), (unsigned)(r.internaLibre >> 10));
}
}  // namespace gp4
