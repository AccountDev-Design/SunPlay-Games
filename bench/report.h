#pragma once
// Resultados del benchmark: se guardan aqui y se muestran en pantalla y por serie.
#include "bench_scene.h"
#include "gp4/hud.h"
namespace gp4 {
constexpr int kNumDensity = (int)Density::Count, kNumShot = (int)Shot::Count;
struct Row {
  float avg = 0, max = 0;                 // microsegundos de trabajo por frame (sin esperas)
  float scene = 0, geom = 0, raster = 0;  // reparto medio
  float one = 0;                          // frame medio usando un solo nucleo
  float shown = 0;                        // imagenes por segundo que llegaron de verdad al panel
  float slow = 0;                         // % de frames por encima de 33,3 ms
  int objects = 0, tris = 0, dropped = 0;
  bool done = false, same = false, stable = false;  // imagen igual a la simulada / sin parpadeo
};
struct SysInfo {
  const char* build = "?";
  int mhz = 0, rev = 0;
  int freeInternal = 0, freePsram = 0;               // KB tras reservar todo
  bool workInternal = false, colorInternal = false;  // donde quedaron los bufferes
  float ppaUs = 0;                                   // escalado y giro por PPA
  float psRead = 0, psWrite = 0, psRandom = 0;       // MB/s, MB/s, ns por lectura dispersa
  bool touch = false;
};
struct Report {
  Row row[kNumDensity][kNumShot];
  SysInfo sys;
  bool allSame() const, allStable() const;
  int dropped() const;
  float worst() const;                          // peor frame de toda la prueba, en us
  void drawResults(const Hud& h) const;         // pagina 1: tabla de tiempos
  void drawDetails(const Hud& h) const;         // pagina 2: reparto, memoria y comprobaciones
  void print(void (*line)(const char*)) const;  // CSV por el puerto serie
};
}  // namespace gp4
