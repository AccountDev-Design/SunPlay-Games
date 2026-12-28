#include "game/hvde/rigid_body.h"
namespace gp4 {
Giro deMatriz(const M4& m) {
  const float a = m.m[0], b = m.m[5], c = m.m[10], t = a + b + c;
  if (t > 0) { const float s = sqrtf(t + 1) * 2; return unidad({(m.m[6] - m.m[9]) / s, (m.m[8] - m.m[2]) / s, (m.m[1] - m.m[4]) / s, s * .25f}); }
  if (a > b && a > c) { const float s = sqrtf(1 + a - b - c) * 2; return unidad({s * .25f, (m.m[4] + m.m[1]) / s, (m.m[8] + m.m[2]) / s, (m.m[6] - m.m[9]) / s}); }
  if (b > c) { const float s = sqrtf(1 + b - a - c) * 2; return unidad({(m.m[4] + m.m[1]) / s, s * .25f, (m.m[9] + m.m[6]) / s, (m.m[8] - m.m[2]) / s}); }
  const float s = sqrtf(1 + c - a - b) * 2;
  return unidad({(m.m[8] + m.m[2]) / s, (m.m[9] + m.m[6]) / s, s * .25f, (m.m[1] - m.m[4]) / s});
}
Giro entre(const Giro& a, const Giro& b, float t) {
  const float k = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -t : t, u = 1 - t;
  return unidad({a.x * u + b.x * k, a.y * u + b.y * k, a.z * u + b.z * k, a.w * u + b.w * k});
}
void Apoyo::empieza(const Solido& s, float e) {
  vn0 = dot(s.en(r), n), jn = 0, jt = {};
  rebote = vn0 < -1 ? e * vn0 : 0;               // despacio no rebota: se queda apoyado
}
void Apoyo::resuelve(Solido& s) {
  const V3 u = s.en(r);
  const float was = jn;
  jn = fmaxf(0, was - (dot(u, n) + rebote) / s.cede(r, n));
  if (jn != was) s.golpe(r, n * (jn - was));
  const V3 q = s.en(r), t = q - n * dot(q, n);
  const float l = len(t);
  if (l < 1e-4f) return;
  const V3 d = t * (1 / l), old = jt;
  jt = jt - d * (l / s.cede(r, d));
  if (const float m = len(jt), most = jn * mu; m > most) jt = jt * (most / fmaxf(m, 1e-9f));
  s.golpe(r, jt - old);
}
int cajaCaja(const Caja& a, const Caja& b, V3 vr, V3& n, float& hondo, V3 out[8], bool llano) {
  const V3 d = a.c - b.c;
  float mejor = 1e9f;
  auto mide = [](const Caja& q, const V3& u) { return q.h.x * fabsf(dot(q.e[0], u)) + q.h.y * fabsf(dot(q.e[1], u)) + q.h.z * fabsf(dot(q.e[2], u)); };
  auto prueba = [&](V3 u, float peso) {           // false: ese eje los separa
    const float l2 = dot(u, u);
    if (l2 < 1e-5f) return true;                  // aristas paralelas: ya lo dicen las caras
    u = u * (1 / sqrtf(l2));
    const float s = dot(d, u), o = mide(a, u) + mide(b, u) - fabsf(s);
    if (o <= 0) return false;
    if (llano && fabsf(u.y) > .5f) return true;
    const V3 fuera = s < 0 ? u * -1.f : u;
    if (const float t = o * peso / (1.2f + fmaxf(0, -dot(vr, fuera))); t < mejor) mejor = t, hondo = o, n = fuera;   // cuanto hace que se tocan por ahi
    return true;
  };
  for (int i = 0; i < 3; ++i) if (!prueba(a.e[i], 1) || !prueba(b.e[i], 1)) return 0;
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (!prueba(cross(a.e[i], b.e[j]), 1.05f)) return 0;   // a igualdad, una cara
  if (mejor > 1e8f) return 0;
  if (llano) n.y = 0, n = norm(n);
  int k = 0;
  auto esquinas = [&](const Caja& p, const Caja& q) {   // las de p que estan dentro de q
    for (int i = 0; i < 8 && k < 8; ++i) {
      const V3 c = p.c + p.e[0] * (i & 1 ? p.h.x : -p.h.x) + p.e[1] * (i & 2 ? p.h.y : -p.h.y) + p.e[2] * (i & 4 ? p.h.z : -p.h.z), r = c - q.c;
      if (fabsf(dot(r, q.e[0])) <= q.h.x + .03f && fabsf(dot(r, q.e[1])) <= q.h.y + .03f && fabsf(dot(r, q.e[2])) <= q.h.z + .03f) out[k++] = c;
    }
  };
  esquinas(a, b), esquinas(b, a);
  if (k) return k;
  // Se cruzan por dos aristas: el punto medio de lo que mas entra de cada una
  auto punta = [](const Caja& q, V3 u) { V3 p = q.c; const float h[3] = {q.h.x, q.h.y, q.h.z}; for (int i = 0; i < 3; ++i) { const float s = dot(q.e[i], u); p = p + q.e[i] * (s > .05f ? h[i] : s < -.05f ? -h[i] : 0.f); } return p; };
  out[0] = (punta(a, n * -1.f) + punta(b, n)) * .5f;
  return 1;
}
}  // namespace gp4
