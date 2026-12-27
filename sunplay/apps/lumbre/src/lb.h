#pragma once
// LUMBRE: tipos comunes. El juego no sabe en que maquina esta: la memoria, los archivos, el reloj
// y los mandos le llegan por Host (puerto.cpp en la consola, sim/ en el PC). Motor: core/ (gp4::Gfx).
#include <atomic>
#include <cstdint>
#include <cstring>
#include "gp4/gfx.h"
#include "gp4/hud.h"
#include "gp4/pack.h"
namespace lb {
using namespace gp4;
constexpr int kW = 320, kH = 180;          // resolucion fija del proyecto
constexpr float kFrame = 1.f / 30;
struct MemoryInfo { uint32_t fastFree, fastMin, bigFree, bigMin; };
class Host {
 public:
  virtual ~Host() = default;
  virtual void* big(size_t n) = 0;         // PSRAM, a cero
  virtual void* fast(size_t n) = 0;        // interna: poca, y la unica con operaciones atomicas compuestas
  virtual bool lock(bool wait) = 0;        // una sola tarea carga sectores a la vez
  virtual void unlock() = 0;
  virtual void drop(void* p) = 0;          // devuelve un bloque grande (solo al cargar)
  virtual uint16_t* work() = 0;            // bloque interno unico de 230 400 bytes: color y profundidad
  virtual uint64_t micros() = 0;
  virtual MemoryInfo memory() = 0;
  virtual void log(const char* t) = 0;
  virtual void show(const uint16_t* image) = 0;  // solo pantallas de carga: fuera del ciclo normal
  // Archivos: `save` false = recursos del paquete (solo lectura); true = carpeta de partidas del perfil
  virtual int64_t size(bool save, const char* path) = 0;
  virtual bool read(bool save, const char* path, uint32_t ofs, void* p, uint32_t n) = 0;
  virtual bool write(const char* path, const void* p, uint32_t n) = 0;  // archivo nuevo entero; false si no se pudo asegurar
  virtual bool rename(const char* from, const char* to) = 0;            // el destino no debe existir
  virtual bool remove(const char* path) = 0;
};
extern Host* host;
// Archivo del paquete entero en memoria. Si va comprimido (cabecera LBZ1), lo descomprime. nullptr si falla
uint8_t* loadFile(const char* path, uint32_t& size);
// Bloque comprimido (deflate) a memoria ya reservada; false si esta danado o no mide `size`
bool inflate(const uint8_t* in, uint32_t n, uint8_t* out, uint32_t size);
// Valor que escribe una sola tarea y otra mira. No usa operaciones atomicas compuestas: en la PSRAM no funcionan
template <class T> struct Shared {
  std::atomic<T> v;
  Shared(T x = T()) : v(x) {}
  Shared(const Shared& o) : v((T)o) {}
  Shared& operator=(const Shared& o) { return *this = (T)o; }
  Shared& operator=(T x) { return v.store(x, std::memory_order_relaxed), *this; }
  operator T() const { return v.load(std::memory_order_relaxed); }
  Shared& operator+=(T x) { return *this = (T)((T)*this + x); }
  Shared& operator-=(T x) { return *this = (T)((T)*this - x); }
  Shared& operator++() { return *this += (T)1; }
  Shared& operator--() { return *this -= (T)1; }
};
template <class T> T* bigNew(size_t n = 1) { return (T*)host->big(sizeof(T) * n); }  // solo tipos sin constructor propio
template <class T> T* fastNew(size_t n = 1) { return (T*)host->fast(sizeof(T) * n); }

inline float minF2(float a, float b) { return a < b ? a : b; }
inline float maxF2(float a, float b) { return a > b ? a : b; }
// ---- Azar rapido y repetible ----
inline uint32_t hash(uint32_t a, uint32_t b = 0) {
  uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u;
  h = (h ^ h >> 15) * 2246822519u;
  return h ^ h >> 13;
}
inline float hash01(uint32_t a, uint32_t b = 0) { return (float)(hash(a, b) >> 8) * (1.f / 16777216.f); }
inline float wrap(float a) {  // angulo a -PI..PI
  a = a * (1 / (2 * PI));
  return (a - floorf(a + .5f)) * (2 * PI);
}
inline float dist2(V3 a, V3 b) { const float x = a.x - b.x, z = a.z - b.z; return x * x + z * z; }
inline float approach(float v, float to, float step) { return v < to ? (v + step > to ? to : v + step) : (v - step < to ? to : v - step); }
inline float turn(float a, float to, float step) { const float d = wrap(to - a); return wrap(a + (d > step ? step : d < -step ? -step : d)); }
// Ejes: Y arriba, +Z norte, +X oeste. yaw 0 mira al norte; positivo gira a la izquierda (hacia +X)
inline V3 fwd(float yaw) { const auto [s, c] = sinCos(yaw); return {s, 0, c}; }
inline V3 rgt(float yaw) { const auto [s, c] = sinCos(yaw); return {-c, 0, s}; }  // mano derecha
inline float ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }
inline uint32_t nameHash(const char* s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h ? h : 1; }
inline float yawTo(V3 a, V3 b) { return atan2f(b.x - a.x, b.z - a.z); }
}  // namespace lb
