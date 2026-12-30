#pragma once
// Matematica 3D minima en coma flotante simple (la FPU del P4 es de 32 bits).
// Convenio: metros, diestro, Y arriba, matrices por columnas, caras CCW.
#include <cmath>
#include <cstdint>
namespace gp4 {
constexpr float PI = 3.14159265f;
struct V2 {
  float u = 0, v = 0;
};
struct V3 {
  float x = 0, y = 0, z = 0;
  V3() = default;
  constexpr V3(float a, float b, float c) : x(a), y(b), z(c) {}
  V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
  V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
  V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return sqrtf(dot(a, a)); }
inline V3 norm(V3 a) {
  float l = len(a);
  return l > 1e-9f ? a * (1.f / l) : V3{0, 1, 0};
}
inline V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
// Por los bits: con -ffinite-math-only el compilador da por hecho que un numero siempre es valido, y std::isfinite no sirve
inline bool finito(float f) {
  uint32_t u;
  __builtin_memcpy(&u, &f, 4);
  return (u & 0x7F800000u) != 0x7F800000u;
}
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float a, float b, float x) {
  x = clampf((x - a) / (b - a), 0, 1);
  return x * x * (3 - 2 * x);
}

struct Sphere {
  V3 c;
  float r = 0;
};
struct M4 {
  float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  V3 point(V3 p) const {
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
  }
  V3 dir(V3 p) const {
    return {m[0] * p.x + m[4] * p.y + m[8] * p.z, m[1] * p.x + m[5] * p.y + m[9] * p.z,
            m[2] * p.x + m[6] * p.y + m[10] * p.z};
  }
  V3 pos() const { return {m[12], m[13], m[14]}; }
};
inline M4 operator*(const M4& a, const M4& b) {
  M4 r;
  for (int c = 0; c < 4; ++c)
    for (int i = 0; i < 4; ++i)
      r.m[c * 4 + i] = a.m[i] * b.m[c * 4] + a.m[4 + i] * b.m[c * 4 + 1] + a.m[8 + i] * b.m[c * 4 + 2] +
                       a.m[12 + i] * b.m[c * 4 + 3];
  return r;
}
inline M4 translate(V3 t) {
  M4 r;
  r.m[12] = t.x;
  r.m[13] = t.y;
  r.m[14] = t.z;
  return r;
}
inline M4 scale(V3 s) {
  M4 r;
  r.m[0] = s.x;
  r.m[5] = s.y;
  r.m[10] = s.z;
  return r;
}
// Seno y coseno a la vez, por polinomio (error < 4e-7 y sin tablas). Los de la libreria cuestan
// diez veces mas en cuanto el angulo pasa de unas decenas de vueltas, como el de una rueda.
struct SinCos {
  float s, c;
};
inline SinCos sinCos(float a) {
  const float q = a * .636619772f;
  const int k = (int)(q + (q < 0 ? -.5f : .5f));
  const float r = (a - (float)k * 1.57079601f) - (float)k * 3.13916473e-7f, r2 = r * r;
  const float s = r + r * r2 * (-.166666547f + r2 * (.0083321608f - r2 * .000195152959f));
  const float c = 1 - r2 * .5f + r2 * r2 * (.0416666456f + r2 * (-.00138873162f + r2 * .0000244331571f));
  switch (k & 3) {
    case 0: return {s, c};
    case 1: return {c, -s};
    case 2: return {-s, -c};
    default: return {-c, s};
  }
}
inline float sinF(float a) { return sinCos(a).s; }
inline float cosF(float a) { return sinCos(a).c; }
inline M4 rotX(float a) {
  M4 r;
  const auto [s, c] = sinCos(a);
  r.m[5] = c;
  r.m[6] = s;
  r.m[9] = -s;
  r.m[10] = c;
  return r;
}
inline M4 rotY(float a) {
  M4 r;
  const auto [s, c] = sinCos(a);
  r.m[0] = c;
  r.m[2] = -s;
  r.m[8] = s;
  r.m[10] = c;
  return r;
}
inline M4 rotZ(float a) {
  M4 r;
  const auto [s, c] = sinCos(a);
  r.m[0] = c;
  r.m[1] = s;
  r.m[4] = -s;
  r.m[5] = c;
  return r;
}
// Inversa de una transformacion rigida (rotacion + traslacion, sin escala).
inline M4 rigidInverse(const M4& a) {
  M4 r;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.m[i * 4 + j] = a.m[j * 4 + i];
  V3 t = a.pos();
  V3 q = r.dir(t);
  r.m[12] = -q.x;
  r.m[13] = -q.y;
  r.m[14] = -q.z;
  return r;
}
// Matriz de vista: ojo en `eye`, mirando a `at` (la camara mira por -Z).
inline M4 lookAt(V3 eye, V3 at, V3 up = {0, 1, 0}) {
  V3 z = norm(eye - at), x = norm(cross(up, z)), y = cross(z, x);
  M4 r;
  r.m[0] = x.x;
  r.m[4] = x.y;
  r.m[8] = x.z;
  r.m[1] = y.x;
  r.m[5] = y.y;
  r.m[9] = y.z;
  r.m[2] = z.x;
  r.m[6] = z.y;
  r.m[10] = z.z;
  r.m[12] = -dot(x, eye);
  r.m[13] = -dot(y, eye);
  r.m[14] = -dot(z, eye);
  return r;
}
// Generador determinista: la misma semilla produce la misma ciudad siempre.
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed) : s(seed * 2654435761u ^ 0x9E3779B9u) {
    if (!s) s = 1;
  }
  uint32_t u() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  float f() { return (u() >> 8) * (1.f / 16777216.f); }
  float r(float a, float b) { return a + (b - a) * f(); }
  int i(int n) { return (int)(u() % (uint32_t)n); }
};
constexpr uint16_t rgb(int r, int g, int b) { return (uint16_t)((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }
}  // namespace gp4
