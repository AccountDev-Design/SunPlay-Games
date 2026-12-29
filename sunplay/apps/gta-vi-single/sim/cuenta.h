#pragma once
// Cuanta gente y cuantos vehiculos se ven de verdad: dentro del encuadre, a menos de 130 m (260 los vehiculos) y sin un edificio delante.
#include "host.h"
struct Cuenta {
  int gente = 0, coches = 0, aparcados = 0, peorGente = 1 << 20, peorCoches = 1 << 20;
  void suma(const Cuenta& c) { gente += c.gente, coches += c.coches, aparcados += c.aparcados, peorGente = c.gente < peorGente ? c.gente : peorGente, peorCoches = c.coches + c.aparcados < peorCoches ? c.coches + c.aparcados : peorCoches; }
};
inline bool seVe(Partida& P, V3 p, float far, float r) {
  const Gfx& g = *P.r.gfx;
  const V3 e = P.s.view.eye(), d = p - e;
  if (d.x * d.x + d.z * d.z > far * far || !g.visible(p, 0)) return false;
  (void)r;
  return P.s.col.ray(e, p) > .985f || P.s.col.ray(e, p + V3{0, .6f, 0}) > .985f;
}
inline Cuenta cuenta(Partida& P) {
  Session& s = P.s;
  Cuenta c;
  for (const Ped& p : s.crowd.ped) c.gente += p.on && p.st != PedDo::Aboard && seVe(P, p.p + V3{0, 1, 0}, 130, .5f);
#ifdef GP4_TILES
#if __has_include("game/npc/multitud.h")
  if (s.caravana.v) for (int i = 0; i < Caravana::kMax; ++i) c.coches += s.caravana.v[i].id >= 0 && seVe(P, s.caravana.v[i].p + V3{0, .9f, 0}, 260, 1.5f);
  if (s.crowd.supplied()) for (int i = 0; i < Multitud::kMax; ++i) c.gente += s.multitud.g[i].folk >= 0 && seVe(P, s.multitud.g[i].p + V3{0, 1, 0}, 130, .5f);
#endif
#endif
  for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& k = s.cars[i]; k.mode != CarMode::None) (k.driver ? c.coches : c.aparcados) += seVe(P, k.p + V3{0, .9f, 0}, 260, 1.5f);
  for (int k = 0; k < s.cars.fleet.nnear; ++k) if (const Fleet::Car& q = s.cars.fleet.car[s.cars.fleet.near[k]]; q.st != Fleet::St::Active) c.aparcados += seVe(P, V3{q.x, q.y + .9f, q.z}, 150, 1.5f);
  return c;
}
inline void detalle(Partida& P) {
#if defined(GP4_TILES) && __has_include("game/npc/multitud.h")
  const auto& S = P.s.multitud.stats;
  int full = 0;
  for (const Ped& p : P.s.crowd.ped) full += p.on;
  const auto& C = P.s.caravana.stats;
  int cars = 0;
  for (int i = 0; i < Vehicles::kMax; ++i) cars += P.s.cars[i].mode != CarMode::None;
  printf("  caravana %d (querria %.0f), dibujados %d, coches completos %d; parados %d, espera mayor %d s; suben %d bajan %d, retirados %d\n", C.all, C.want, C.drawn, cars, C.stopped, C.maxWait, C.promoted, C.demoted, C.recycled);
  printf("  en la calle: %d en filas, %d artistas con %d mirando, %d sentados en el suelo; %d saludos, %d encuentros\n", S.filas, S.artistas, S.publico, S.suelo, S.saludos, S.met);
  printf("  multitud %d (querria %.0f), dibujados %d, cuerpos completos %d; andan %d, charlan %d, sentados %d, esperan %d, cruzan %d, pasean %d; en grupo %d; suben %d bajan %d\n", S.all, S.want, S.drawn, full, S.walking, S.talking, S.sitting, S.waiting, S.crossing, S.roaming, S.grouped, S.promoted, S.demoted);
#else
  (void)P;
#endif
}
