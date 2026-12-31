#pragma once
// Conductor y caminante automaticos para las pruebas: pulsa las mismas teclas que una
// persona y sigue la linea del GPS. (El de GTA Retro P4, con el carril a la medida de las calles estrechas.) Asi se prueban fisica, carga de sectores y misiones.
#include <queue>
#include <vector>
#include "game/session.h"
namespace gp4 {
struct Autopilot {
  bool patient = false;              // de paseo guarda cola; con prisa o huyendo, no
  float stuck = 0, back = 0, maxStuck = 0;
  float slowT = 0;      // tiempo detras de alguien lento
  bool passing = false;  // adelantando por la izquierda
  int unstuck = 0;
  bool chase = false;  // sigue a otro coche: siempre por la calzada
  static float wrap(float a) { return remainderf(a, 2 * PI); }
  static void key(Input& in, Action a, bool on) { in.held = on ? in.held | 1u << a : in.held & ~(1u << a); }
  void release(Input& in) { in.held = 0; }
  // Punto de la ruta a `d` metros por delante.
  // La linea del GPS va de cruce en cruce: se parte de donde el coche queda respecto a ella, y el punto se lleva al eje de la calle de verdad
  static inline const WorldData* calles = nullptr;
  static V3 ahead(const Gps& g, V3 p, float d) {
    if (g.n < 2) return g.to;
    float left = d;
    bool fin = true;                             // no quedan tantos metros: el destino, este donde este
    V3 q{p.x, 0, p.z}, r{g.to.x, 0, g.to.z};
    int i = g.first + 1;
    if (g.first >= 0 && i < g.n) {
      const V3 a{g.line[g.first].x, 0, g.line[g.first].z}, u = V3{g.line[i].x, 0, g.line[i].z} - a;
      const float k = clampf(dot(q - a, u) / fmaxf(dot(u, u), .01f), 0, 1);
      q = a + u * k;
    }
    for (; i < g.n; ++i) {
      const V3 t{g.line[i].x, 0, g.line[i].z};
      const float l = len(t - q);
      if (l >= left) { r = q + (t - q) * (left / l), fin = false; break; }
      left -= l, q = t;
    }
    float s, lat;
    if (const int e = calles && !fin ? calles->nearestEdge(r.x, r.z, 12, &s, &lat) : -1; e >= 0 && fabsf(lat) > .4f) {
      V3 u;
      const V3 z = calles->along(e, s, 0, &u), v = norm(r - q + V3{1e-4f, 0, 0});
      // Solo si es la misma calle: ni una que cruza, ni un punto que haga volver
      if (fabsf(u.x * v.x + u.z * v.z) > .8f && hypotf(z.x - p.x, z.z - p.z) > hypotf(r.x - p.x, r.z - p.z) * .7f) r.x = z.x, r.z = z.z;
    }
    return r;
  }
  // Conduce hacia el destino del GPS. Devuelve true al llegar a menos de `r` metros.
  bool drive(Session& s, Input& in, float dt, float r = 7, float vmax = 17) {
    calles = s.world;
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
    // En un pasaje de 4,6 m el carril derecho no son 1,7 m: se va casi por el centro
    float hw = 3.6f, at_ = 0, lat_ = 0;
    float tope = 99;                             // como una persona: por un pasaje no se va a sesenta, y antes de entrar se frena
    if (const int e = s.world->nearestEdge(a.x, a.z, 12, &at_, &lat_); e >= 0) hw = s.world->edge[e].oneway ? 2.2f : s.world->edge[e].hw, tope = s.world->edge[e].speed * 1.15f + 1;
    if (const V3 z = ahead(s.gps, p, la + 12); true) if (const int e = s.world->nearestEdge(z.x, z.z, 12, &at_, &lat_); e >= 0) tope = fminf(tope, s.world->edge[e].speed * 1.15f + 4);
    const float mio = clampf(hw * .48f, .4f, 1.7f);
    const float off = (s.gps.meters > 14 ? mio : .5f) - (stuck > 2 || passing ? mio * 2 : 0);  // detras de algo lento: lo rodea por la izquierda
    const V3 t{a.x - d.z * off, 0, a.z + d.x * off};
    // Ultimos metros fuera de la calzada (patios, aparcamientos): directo si no hay nada en medio
    const float direct = sqrtf(dx * dx + dz * dz);
    const V3 h{0, .8f, 0};
    const bool yard = !chase && direct < 45 && s.gps.meters < direct * 1.6f + 12 && s.col.ray(p + h, V3{s.gps.to.x, p.y, s.gps.to.z} + h, 1.f) > 1 - r / fmaxf(direct, r);
    const float e = wrap((yard ? atan2f(dx, dz) : atan2f(t.x - p.x, t.z - p.z)) - c.yaw);
    const float bend = yard ? fabsf(e) * .8f : fabsf(wrap(atan2f(f.x - b.x, f.z - b.z) - atan2f(b.x - p.x, b.z - p.z)));
    float want = clampf(vmax * (1.15f - bend * 1.1f), yard ? 3 : 5, vmax);
    if (yard) want = fminf(want, 2.5f + direct * .3f);
    // Frena con tiempo para las curvas que vienen, no solo para la inmediata
    for (float k = 8; !yard && k < 60; k += 8) {
      const V3 u = ahead(s.gps, p, k), w = ahead(s.gps, p, k + 5), z = ahead(s.gps, p, k + 14);
      const float turn = fabsf(wrap(atan2f(z.x - w.x, z.z - w.z) - atan2f(w.x - u.x, w.z - u.z)));
      const float slow = turn > .9f ? 6.5f : turn > .5f ? 9 : turn > .28f ? 14 : turn > .15f ? 20 : 99;
      want = fminf(want, sqrtf(slow * slow + 2 * 4.5f * k));
    }
    want = fminf(fminf(want, tope), 3 + s.gps.meters * .45f);
    // Adelanta a un vehiculo lento si el carril de al lado esta libre, como haria una persona
    bool behind = false, clear = true, beside = false, queue = false;
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& q = s.cars[i];
      if (q.mode == CarMode::None || i == s.player.car()) continue;
      const V3 o = q.p - p;
      if (fabsf(o.y) > 3) continue;
      const float al = dot(o, c.fwd()), lt = dot(o, c.side()), oncoming = cosf(q.yaw - c.yaw) < 0 ? 60.f : 24.f;
      if (al > 0 && al < 16 && fabsf(lt) < 2.1f && q.speed() * cosf(q.yaw - c.yaw) < 5) behind = true;
#ifdef GP4_VI
      // Quien va delante, por su carril y en el mismo sentido, espera un semaforo o a otro: se guarda cola, ni se empuja ni se da marcha atras
      if (patient && al > 0 && al < 16 && fabsf(lt) < 2.1f && q.mode == CarMode::Rail && cosf(q.yaw - c.yaw) > .7f && s.traffic.driver(i).wait < (al < 5.5f ? 9 : 40)) queue = true;   // pegado a el y sin moverse, quiza es quien le estorba
#endif
      if (al > -9 && al < oncoming && lt > 1.6f && lt < 5.4f) clear = false;
      if (al > -9 && al < 16 && lt < -.8f && lt > -5.4f) beside = true;
    }
    slowT = behind && v < 6 ? slowT + dt : 0;
    if (chase || yard || (queue && !passing)) passing = false;
    else if (!passing) passing = slowT > 2 && clear && s.gps.meters > 30;
    else if (!behind && !beside) passing = false;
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
#ifdef GP4_VI
      if (al > 0 && al < 6 + v * 1.4f && lt < 1.7f) {   // quien esta en la acera no obliga a parar: solo quien pisa la calzada
        float at, side;
        const int e = s.world->nearestEdge(q.p.x, q.p.z, 30, &at, &side);
        if (e >= 0 && s.world->edge[e].sw > 0 && fabsf(side) > s.world->edge[e].hw + .1f) continue;
      }
#endif
      if (al > 0 && al < 6 + v * 1.4f && lt < 1.7f) want = fminf(want, fmaxf(0, (al - 5) * .6f));
    }
    bool waiting = false;
    if (chase) {  // detras del coche seguido, sin adelantarlo
      const float keep = (sqrtf(dx * dx + dz * dz) - 20) * .55f;
      want = fminf(want, fmaxf(0, keep)), waiting = keep < 1;
    }
    if (waiting || queue) stuck = 0;
    if (stuck > 2) want = fmaxf(want, 3);
    if (fabsf(v) < .4f) stuck += dt; else if (fabsf(v) > 2) stuck = 0;
    maxStuck = fmaxf(maxStuck, stuck);
    if (stuck > 5 && back <= 0) back = 1.6f + .7f * (unstuck % 4), stuck = 0, ++unstuck;
    if (back > 0) {
      back -= dt;
      key(in, A_FORWARD, false), key(in, A_BACK, true), key(in, A_BRAKE, false);
      {
        const bool l = (e < 0) != (unstuck % 3 == 0);  // a veces al reves, para salir de detras de un arbol
        key(in, A_LEFT, l), key(in, A_RIGHT, !l);
      }
      return false;
    }
    key(in, A_LEFT, e > .05f + .5f * fmaxf(0, c.steer) * (e < .3f)), key(in, A_RIGHT, e < -.05f - .5f * fmaxf(0, -c.steer) * (e > -.3f));
    key(in, A_FORWARD, v < want), key(in, A_BACK, v > want + 2.5f && v > 1), key(in, A_BRAKE, want < .3f && v > .3f);
    return false;
  }
  // ---- A pie: A* en una rejilla de medio metro alrededor de la persona ----
  static constexpr int kN = 97;
  std::vector<V3> way;
  size_t at = 0;
  float plan = 0;
  static bool clear(Session& s, V3 q, float r = .3f) {
    V3 t = q;
    if (s.col.push(t, r, 1.7f)) return false;
    t = q;
    if (s.cars.pushParked(t, r)) return false;
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& c = s.cars[i];
      if (c.mode == CarMode::None) continue;
      V3 n, w;
      float dep;
      const V3 o = c.p - q;
      if (o.x * o.x + o.z * o.z < 60 && fabsf(o.y) < 2.2f && obbHit(q, c.yaw, r * 2, r * 2, c.p, c.yaw, Vehicles::dims(c.kind).length, Vehicles::dims(c.kind).width, n, dep, w)) return false;
    }
    return true;
  }
  void route(Session& s, V3 from, V3 to) {
    struct Node {
      float g = 1e9f, y = 0;
      int from = -1;
      int8_t open = -1;
    };
    static std::vector<Node> n;
    n.assign(kN * kN, {});
    const float c = .5f, ox = from.x - kN / 2 * c, oz = from.z - kN / 2 * c;
    auto h = [&](int i) { return hypotf(ox + i % kN * c - to.x, oz + i / kN * c - to.z); };
    using Q = std::pair<float, int>;
    std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    const int start = kN / 2 * kN + kN / 2;
    n[start] = {0, from.y, -1, 1};
    q.push({h(start), start});
    int best = start;
    for (int steps = 0; !q.empty() && steps < 9000; ++steps) {
      const int i = q.top().second;
      const float f = q.top().first;
      q.pop();
      if (f > n[i].g + h(i) + 1e-3f) continue;
      if (h(i) < h(best)) best = i;
      if (h(i) < .45f) break;
      const int x = i % kN, z = i / kN;
      for (int k = 0; k < 8; ++k) {
        const int dx = (k < 3 ? 1 : k < 5 ? 0 : -1), dz = (k < 3 ? k - 1 : k < 5 ? (k - 3) * 2 - 1 : k - 6), u = x + dx, w = z + dz;
        if (u < 1 || w < 1 || u >= kN - 1 || w >= kN - 1) continue;
        const int j = w * kN + u;
        if (n[j].open == 0) continue;
        if (n[j].open < 0) {
          const V3 p{ox + u * c, n[i].y, oz + w * c};
          GroundHit g;
          const bool ok = s.col.ground(p.x, p.z, p.y + .55f, g) && fabsf(g.y - p.y) < .5f && g.n.y > .65f && (g.mat != GM_WATER || s.col.room.d) && clear(s, {p.x, g.y, p.z});
          n[j].open = ok, n[j].y = g.y;
          if (!ok) continue;
        }
        const float g = n[i].g + c * (dx && dz ? 1.414f : 1);
        if (g < n[j].g - 1e-4f) n[j].g = g, n[j].from = i, q.push({g + h(j), j});
      }
    }
    way.clear(), at = 0;
    for (int i = best; i >= 0; i = n[i].from) way.insert(way.begin(), V3{ox + i % kN * c, n[i].y, oz + i / kN * c});
  }
  bool straight(Session& s, V3 a, V3 b) {
    const V3 d = b - a;
    const float l = sqrtf(d.x * d.x + d.z * d.z);
    for (float k = .3f; k < l; k += .4f)
      if (!clear(s, a + d * (k / l))) return false;
    return true;
  }
  // Camina: gira la camara hacia el siguiente punto del camino y avanza.
  bool walk(Session& s, Input& in, float dt, V3 to, float r = 1.2f, bool run = true) {
    const V3 p = s.player.p;
    const float dx = to.x - p.x, dz = to.z - p.z;
    if (sqrtf(dx * dx + dz * dz) < r) {
      release(in);
      return true;
    }
    V3 goal = s.gps.on && s.gps.n > 2 && hypotf(s.gps.to.x - to.x, s.gps.to.z - to.z) < 6 ? ahead(s.gps, p, 18) : to;
    const float far = hypotf(goal.x - p.x, goal.z - p.z);
    if (far > 22) goal = p + (goal - p) * (22 / far);
    if ((plan -= dt) <= 0) route(s, p, goal), plan = .7f;
    while (at + 1 < way.size() && (hypotf(way[at].x - p.x, way[at].z - p.z) < .5f || (at + 2 < way.size() && straight(s, p, way[at + 2])))) ++at;
    const V3 a = at < way.size() ? way[at] : goal;
    const float e = wrap(atan2f(a.x - p.x, a.z - p.z) - s.cam.yaw);
    in.lookX = -clampf(e, -dt * 7, dt * 7);
    if (len(V3{s.player.v.x, 0, s.player.v.z}) < .4f) stuck += dt; else stuck = 0;
    if (stuck > 1.5f) back = .7f, stuck = 0, plan = 0, ++unstuck;
    back -= dt;
    key(in, A_LEFT, back > 0 && (unstuck & 1)), key(in, A_RIGHT, back > 0 && !(unstuck & 1));
    key(in, A_FORWARD, fabsf(e) < .9f), key(in, A_RUN, run && back <= 0 && fabsf(e) < .4f);
    return false;
  }
};
}  // namespace gp4
