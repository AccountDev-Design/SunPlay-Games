#pragma once
// Sonda de rendimiento: cuanto tarda cada subsistema, con el contador de ciclos del ESP32-P4 (CSR `cycle`, el mismo que lee
// esp_cpu_get_cycle_count). Completa a PerfMonitor, que mide las fases de la imagen: aqui se ve que parte de la logica pesa.
//
//   { Sonda::Tramo t(Tr::Contactos); ... }     suma al tramo lo que dure el bloque; con la sonda apagada cuesta una comparacion
//
// Los tramos se anidan: Suelo, Paredes y Contactos van dentro de Coches. Todo se mide en el nucleo del juego. En el PC los
// ciclos son nanosegundos y en QEMU, instrucciones: ninguno de los dos es una medida de la placa.
#include "game/opt/perf.h"
#include "game/platform.h"
#if !defined(__riscv)
#include <chrono>
#endif
namespace gp4 {
enum class Tr : uint8_t { Trafico, Coches, Dinamica, Suelo, Paredes, Contactos, Vecinos, Efectos, Solidos, Cuerpos, Aire, Count };   // Solidos y Cuerpos: game/hvde. Aire: helicopteros
class Sonda {
 public:
  static constexpr int kTramos = (int)Tr::Count, kCubos = 160;      // cubos de medio milisegundo: hasta 80 ms
  static uint32_t ciclos() {
#if defined(__riscv)
    uint32_t c;
    __asm__ volatile("csrr %0, cycle" : "=r"(c));
    return c;
#else
    return (uint32_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
  }
  struct Tramo {
    explicit Tramo(Tr t);
    ~Tramo();
    const uint8_t k;
    const bool on;
    const uint32_t t0;
  };
  // Lo acumulado desde el ultimo clear(). Los tiempos, en microsegundos.
  struct Informe {
    uint32_t imagenes = 0, tarde = 0;
    float media = 0, peor = 0, p50 = 0, p95 = 0, p99 = 0, fps = 0;    // trabajo por imagen, sin la espera de la pantalla
    float fase[(int)Phase::Count] = {}, faseMax[(int)Phase::Count] = {};
    float nucleo1 = 0, nucleo1Max = 0, espera = 0;                    // trabajo del segundo nucleo, y lo que el primero lo espera al acabar su parte
    float tramo[kTramos] = {}, tramoMax[kTramos] = {}, veces[kTramos] = {};
    uint32_t psramLibre = 0, psramUsada = 0, psramPico = 0, internaLibre = 0, internaUsada = 0, internaPico = 0;
    float completa = 0, simple = 0, dormidos = 0;                     // vehiculos de cada nivel, de media
    int completaMax = 0;
  };
  bool on = false;                               // medir los tramos
  bool serie = false;                            // ademas, una linea por el puerto serie cada `cada` segundos
  float cada = 5;
  float mhz = 0;                                 // ciclos por microsegundo; 0: se calcula contra micros()
  // Segundo nucleo, en microsegundos de esta imagen. Los apunta puerto.cpp entre un semaforo y el siguiente: nunca los dos a la vez
  uint32_t ayudante = 0, esperando = 0;
  float nucleo1 = 0, espera = 0;                 // de media en el ultimo segundo
  int nCompleta = 0, nSimple = 0, nDormidos = 0; // los apunta Vehicles en cada imagen
  void memoria(const MemoryInfo& m) { if (!base_) base_ = true, big0_ = m.bigFree, fast0_ = m.fastFree; }   // antes de pedir nada
  void clear();
  void imagen(const PerfMonitor& p, uint32_t presupuesto, Platform& plat);  // una vez por imagen, tras PerfMonitor::endFrame
  Informe informe() const;
  void linea(char* out, size_t n) const;         // resumen de una linea para el puerto serie
  float ahora[kTramos] = {}, pico[kTramos] = {}; // microsegundos por imagen y maximo, del ultimo segundo: para la pantalla
  float p95 = 0, p99 = 0;                        // del ultimo tramo de clear() a ahora, al dia una vez por segundo
  MemoryInfo mem;
  static const char* nombre(int t);

 private:
  friend struct Tramo;
  float us(uint64_t c) const { return mhz > 0 ? (float)c / mhz : (float)c / 360; }
  float percentil(float f) const;
  uint32_t cur_[kTramos] = {}, n_[kTramos] = {};  // la imagen en curso
  uint64_t sum_[kTramos] = {}, veces_[kTramos] = {}, fase_[(int)Phase::Count] = {}, trabajo_ = 0, total_ = 0;
  uint32_t max_[kTramos] = {}, faseMax_[(int)Phase::Count] = {}, peor_ = 0, im_ = 0, tarde_ = 0;
  uint32_t cubo_[kCubos] = {};
  uint64_t seg_[kTramos] = {}, us0_ = 0;          // ventana de un segundo
  uint32_t segMax_[kTramos] = {}, segN_ = 0, segUs_ = 0, cy0_ = 0, big0_ = 0, fast0_ = 0;
  uint64_t ayud_ = 0, esp_ = 0, segAyud_ = 0, segEsp_ = 0;
  uint32_t ayudMax_ = 0;
  uint64_t completa_ = 0, simple_ = 0, dormidos_ = 0;
  int completaMax_ = 0;
  float tSerie_ = 0;
  bool base_ = false, medido_ = false;
};
extern Sonda sonda;
inline Sonda::Tramo::Tramo(Tr t) : k((uint8_t)t), on(sonda.on), t0(on ? ciclos() : 0) {}
inline Sonda::Tramo::~Tramo() { if (on) sonda.cur_[k] += ciclos() - t0, ++sonda.n_[k]; }
}  // namespace gp4
