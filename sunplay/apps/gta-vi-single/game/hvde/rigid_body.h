#pragma once
// HVDE · RigidBodySolver. Solido rigido de seis grados de libertad: orientacion en cuaternion, inercia de caja e impulsos en un punto.
// Lo usan los vehiculos que se han despegado del suelo (airborne.cpp) y los choques en tres dimensiones. Los impulsos sobre un
// solo cuerpo van por unidad de masa, como en el resto de la fisica; la masa cuenta al repartir un golpe entre dos.
#include "gp4/math.h"
namespace gp4 {
struct Giro {                                     // cuaternion unidad
  float x = 0, y = 0, z = 0, w = 1;
  Giro operator*(const Giro& b) const { return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x, w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z}; }
};
inline Giro unidad(Giro q) {
  const float l = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
  if (!(l > 1e-12f)) return {};
  const float k = 1 / sqrtf(l);
  return {q.x * k, q.y * k, q.z * k, q.w * k};
}
inline M4 matriz(const Giro& q, V3 p) {
  M4 r;
  const float x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z, xx = q.x * x2, yy = q.y * y2, zz = q.z * z2, xy = q.x * y2, xz = q.x * z2, yz = q.y * z2, wx = q.w * x2, wy = q.w * y2, wz = q.w * z2;
  r.m[0] = 1 - yy - zz, r.m[1] = xy + wz, r.m[2] = xz - wy;
  r.m[4] = xy - wz, r.m[5] = 1 - xx - zz, r.m[6] = yz + wx;
  r.m[8] = xz + wy, r.m[9] = yz - wx, r.m[10] = 1 - xx - yy;
  r.m[12] = p.x, r.m[13] = p.y, r.m[14] = p.z;
  return r;
}
Giro deMatriz(const M4& m);                       // solo la parte de giro, sin escala
// Avanza la orientacion con una velocidad de giro en ejes del mundo. Con dt negativo, vuelve atras: asi se dibuja entre dos pasos
inline Giro gira(const Giro& q, V3 w, float dt) {
  const float h = dt * .5f;
  const Giro d = Giro{w.x * h, w.y * h, w.z * h, 0} * q;
  return unidad({q.x + d.x, q.y + d.y, q.z + d.z, q.w + d.w});
}
Giro entre(const Giro& a, const Giro& b, float t);  // de a hacia b por el camino corto
inline V3 columna(const M4& m, int c) { return {m.m[c * 4], m.m[c * 4 + 1], m.m[c * 4 + 2]}; }
inline V3 alReves(const M4& m, V3 d) { return {m.m[0] * d.x + m.m[1] * d.y + m.m[2] * d.z, m.m[4] * d.x + m.m[5] * d.y + m.m[6] * d.z, m.m[8] * d.x + m.m[9] * d.y + m.m[10] * d.z}; }  // del mundo a los ejes del cuerpo

struct Solido {
  V3 x, v, w;                                     // centro de gravedad, velocidad y giro, en ejes del mundo
  M4 R;                                           // ejes del cuerpo
  V3 inv;                                         // inversa de la inercia por unidad de masa, en los ejes del cuerpo
  float im = 1;                                   // inversa de la masa, 1/kg: solo entre dos cuerpos. 0: no se mueve
  void caja(float ancho, float alto, float largo) {
    inv = {12 / (alto * alto + largo * largo), 12.8f / (ancho * ancho + largo * largo), 12 / (alto * alto + ancho * ancho)};
  }
  V3 frena(V3 t) const { const V3 l = alReves(R, t); return R.dir({l.x * inv.x, l.y * inv.y, l.z * inv.z}); }   // I^-1 t
  V3 en(V3 r) const { return v + cross(w, r); }  // velocidad del punto que esta a `r` del centro de gravedad
  float cede(V3 r, V3 n) const { return 1 + dot(cross(frena(cross(r, n)), r), n); }                             // lo que se mueve ese punto con un impulso unidad
  void golpe(V3 r, V3 j) { v = v + j, w = w + frena(cross(r, j)); }
  float energia() const { const V3 l = alReves(R, w); return .5f * (dot(v, v) + l.x * l.x / inv.x + l.y * l.y / inv.y + l.z * l.z / inv.z); }   // por unidad de masa
};
// Un apoyo contra algo que no se mueve. Se resuelve varias veces acumulando: el rozamiento nunca pasa de mu por lo que aprieta
struct Apoyo {
  V3 r, n;
  float mu = .4f, rebote = 0, jn = 0, vn0 = 0;
  V3 jt;
  void empieza(const Solido& s, float e);
  void resuelve(Solido& s);
};
struct Caja {                                     // caja orientada, para los choques entre dos cuerpos sueltos
  V3 c, h;                                        // centro y medias medidas
  V3 e[3];                                        // ejes
};
// Caja contra caja en el espacio, por ejes separadores. `n` va de b hacia a. Devuelve cuantos puntos de contacto deja en `p` (hasta 8).
// `vr`: velocidad de a respecto a b. Deprisa, el contacto es por la cara por la que han entrado, que no siempre es la menos hundida
int cajaCaja(const Caja& a, const Caja& b, V3 vr, V3& n, float& hondo, V3 p[8], bool llano = false);   // llano: solo separa de lado, nunca hacia arriba
}  // namespace gp4
