#pragma once
// Conductor y caminante automaticos para las pruebas: pulsa las mismas teclas que una
// persona y sigue la linea del GPS. Asi se prueban fisica, carga de sectores y misiones.
#include "game/session.h"
namespace gp4 {
struct Autopilot {
  float stuck = 0, back = 0, maxStuck = 0;
  int unstuck = 0;
  static float wrap(float a) { return remainderf(a, 2 * PI); }
  static void key(Input& in, Action a, bool on) { in.held = on ? in.held | 1u << a : in.held & ~(1u << a); }
  void release(Input& in) { in.held = 0; }
  // Punto de la ruta a `d` metros por delante.
  static V3 ahead(const Gps& g, V3 p, float d) {
    if (g.n < 2) return g.to;
    float left = d;
    V3 q{p.x, 0, p.z};
    for (int i = g.first + 1; i < g.n; ++i) {
      const V3 t{g.line[i].x, 0, g.line[i].z};
      const float l = len(t - q);
      if (l >= left) return q + (t - q) * (left / l);
      left -= l, q = t;
    }
    return {g.to.x, 0, g.to.z};
  }
  // Conduce hacia el destino del GPS. Devuelve true al llegar a menos de `r` metros.
  bool drive(Session& s, Input& in, float dt, float r = 7, float vmax = 17) {
    const Vehicle& c = s.cars[s.player.car()];
    const V3 p = c.p;
    const float v = c.speed();
    const float dx = s.gps.to.x - p.x, dz = s.gps.to.z - p.z;
    if (sqrtf(dx * dx + dz * dz) < r || (s.gps.n > 1 && s.gps.meters < r * .7f)) {
      release(in);
      key(in, A_BRAKE, fabsf(v) > .5f);
      return fabsf(v) < 1;
    }
    // Carril derecho: el punto de mira se desplaza 1,8 m a la derecha de la linea
    const float la = 5 + fabsf(v) * .75f;
    const V3 a = ahead(s.gps, p, la), b = ahead(s.gps, p, la + 3), f = ahead(s.gps, p, la + 14);
    V3 d = norm(V3{b.x - a.x, 0, b.z - a.z} + V3{1e-5f, 0, 0});
    const float off = s.gps.meters > 14 ? 1.7f : .5f;
    const V3 t{a.x - d.z * off, 0, a.z + d.x * off};
    const float e = wrap(atan2f(t.x - p.x, t.z - p.z) - c.yaw);
    const float bend = fabsf(wrap(atan2f(f.x - b.x, f.z - b.z) - atan2f(b.x - p.x, b.z - p.z)));
    float want = clampf(vmax * (1.15f - bend * 1.1f), 5, vmax);
    want = fminf(want, 3 + s.gps.meters * .45f);
    // Obstaculos delante
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& q = s.cars[i];
      if (q.mode == CarMode::None || i == s.player.car()) continue;
      const V3 o = q.p - p;
      const float al = dot(o, c.fwd()), lt = fabsf(dot(o, c.side())), gap = al - 5;
      if (al > 0 && al < 8 + v * 2 && lt < 2.1f && fabsf(o.y) < 3) want = fminf(want, fmaxf(0, q.speed() * cosf(q.yaw - c.yaw) + gap * .5f));
    }
    for (const Ped& q : s.crowd.ped) {
      if (!q.on) continue;
      const V3 o = q.p - p;
      const float al = dot(o, c.fwd()), lt = fabsf(dot(o, c.side()));
      if (al > 0 && al < 6 + v * 1.4f && lt < 1.7f) want = fminf(want, fmaxf(0, (al - 5) * .6f));
    }
    if (fabsf(v) < .4f) stuck += dt; else if (fabsf(v) > 2) stuck = 0;
    maxStuck = fmaxf(maxStuck, stuck);
    if (stuck > 5 && back <= 0) back = 1.8f, stuck = 0, ++unstuck;
    if (back > 0) {
      back -= dt;
      key(in, A_FORWARD, false), key(in, A_BACK, true), key(in, A_BRAKE, false);
      key(in, A_LEFT, e < 0), key(in, A_RIGHT, e >= 0);
      return false;
    }
    key(in, A_LEFT, e > .05f + .5f * fmaxf(0, c.steer) * (e < .3f)), key(in, A_RIGHT, e < -.05f - .5f * fmaxf(0, -c.steer) * (e > -.3f));
    key(in, A_FORWARD, v < want), key(in, A_BACK, v > want + 2.5f && v > 1), key(in, A_BRAKE, want < .3f && v > .3f);
    return false;
  }
  // Camina: gira la camara hacia el siguiente punto y avanza.
  bool walk(Session& s, Input& in, float dt, V3 to, float r = 1.2f, bool run = true) {
    const V3 p = s.player.p;
    const float dx = to.x - p.x, dz = to.z - p.z;
    if (sqrtf(dx * dx + dz * dz) < r) {
      release(in);
      return true;
    }
    const V3 a = s.gps.on && s.gps.n > 1 && s.gps.meters > 12 ? ahead(s.gps, p, 4) : to;
    const float e = wrap(atan2f(a.x - p.x, a.z - p.z) - s.cam.yaw);
    in.lookX = -clampf(e, -dt * 6, dt * 6);
    if (len(V3{s.player.v.x, 0, s.player.v.z}) < .4f) stuck += dt; else stuck = 0;
    if (stuck > 1.2f) back = 1.1f, stuck = 0, ++unstuck;
    back -= dt;
    key(in, A_LEFT, back > 0 && (unstuck & 1)), key(in, A_RIGHT, back > 0 && !(unstuck & 1));
    key(in, A_FORWARD, fabsf(e) < 1.2f), key(in, A_RUN, run && back <= 0);
    return false;
  }
};
}  // namespace gp4
