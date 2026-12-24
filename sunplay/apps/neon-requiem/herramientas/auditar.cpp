// Revisa ciudad.bin con el mismo codigo que usa la consola: lo que aqui choca, choca jugando.
//   auditar CARPETA_CON_ciudad.bin        sale con 1 si algo no cuadra
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include "../sim/pc_host.h"
#include "city.h"
#include "props.h"
using namespace nr;
static int bad = 0;
static void check(bool ok, const char* what) { printf("  %-4s %s\n", ok ? "ok" : "MAL", what), bad += !ok; }
int main(int c, char** v) {
  static PcHost pc;
  host = &pc;
  pc.app = c > 1 ? v[1] : ".";
  static City t;
  city = &t;
  const char* err = t.load("ciudad.bin");
  check(!err, err ? err : "ciudad.bin se abre");
  if (err) return 1;
  printf("  %d edificios, %d cruces, %d tramos, %d objetos, %d sitios; %u KB en marcha\n", t.nBld, t.nNode, t.nEdge, t.nProp, t.nSpot, t.bytes / 1024);
  // ---- Rutas ----
  int cut = 0, longest = 0, most = 0;
  for (int a = 0; a < t.nNode; ++a) {
    most = std::max(most, (int)t.node_[a].narms);
    for (int b = 0; b < t.nNode; b += 7) {
      int n = a, k = 0;
      while (n != b && k < 200) {
        const int s = t.nextHop(n, b);
        if (s >= t.node_[n].narms) break;
        n = t.other(t.arm(t.node_[n], s).edge, n), ++k;
      }
      cut += n != b, longest = std::max(longest, k);
    }
  }
  printf("  ruta mas larga: %d cruces; brazos por cruce: hasta %d\n", longest, most);
  check(!cut, "desde cada cruce se llega a todos los demas siguiendo la tabla");
  // ---- Edificios ----
  auto corners = [&](const Building& b, V3 q[4], float m) { const float w = b.w() / 2 - m, d = b.d() / 2 - m; q[0] = b.world({-w, 0, -d}), q[1] = b.world({w, 0, -d}), q[2] = b.world({w, 0, d}), q[3] = b.world({-w, 0, d}); };
  auto apart = [&](const Building& a, const Building& b) {  // ejes separadores
    V3 p[4], q[4];
    corners(a, p, .05f), corners(b, q, .05f);
    for (const Building* e : {&a, &b})
      for (V3 ax : {V3{e->c, 0, -e->s}, V3{e->s, 0, e->c}}) {
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
        for (int i = 0; i < 4; ++i) { const float u = dot(p[i], ax), w = dot(q[i], ax); a0 = std::min(a0, u), a1 = std::max(a1, u), b0 = std::min(b0, w), b1 = std::max(b1, w); }
        if (a1 < b0 || b1 < a0) return true;
      }
    return false;
  };
  int overlap = 0, onRoad = 0, tall = 0, rooms = 0, styles[(int)Style::Count] = {}, dist[(int)District::Count] = {}, floating = 0, tilted = 0;
  float top = 0;
  std::set<std::string> geo;
  std::vector<float> gaps;
  for (int i = 0; i < t.nBld; ++i) {
    const Building& b = t.bld_[i];
    float near = 1e9f;
    for (int k = 0; k < t.nBld; ++k) {
      if (k == i) continue;
      const Building& o = t.bld_[k];
      const float d = hypotf(b.x - o.x, b.z - o.z);
      near = std::min(near, d);
      if (k > i && d < b.radius() + o.radius()) overlap += !apart(b, o);
    }
    gaps.push_back(near);
    float lo = 1e9f, hi = -1e9f;
    for (float u = -.5f; u <= .5f; u += .1f)
      for (float w = -.5f; w <= .5f; w += .1f) {
        const V3 p = b.world({u * b.w(), 0, w * b.d()});
        const uint8_t g = t.cell(p.x, p.z);
        if ((drivable(g) || g == G_WATER) && onRoad++ < 5) printf("    edificio %d (estilo %d) sobre %d en %.0f %.0f\n", i, (int)b.style, g, p.x, p.z);
        lo = std::min(lo, t.terrain(p.x, p.z)), hi = std::max(hi, t.terrain(p.x, p.z));
      }
    if (b.room) tilted += hi - lo > .3f || fabsf(lo - b.y) > .3f;
    int n;
    const Box* q = t.boxes(i, n);
    float base = 1e9f;
    for (int k = 0; k < n; ++k) base = std::min(base, q[k].y0);
    floating += base > lo + .05f;  // el zocalo baja 2 m: tiene que llegar al suelo en la esquina mas honda
    tall += buildingHeight(b) > 80, top = std::max(top, buildingHeight(b)), rooms += b.room != 0, ++styles[(int)b.style], ++dist[b.district];
    std::string k = std::to_string((int)b.style);
    for (int j = 0; j < n; ++j) { char s[96]; snprintf(s, sizeof s, "|%.1f %.1f %.1f %.1f %.1f", q[j].x0, q[j].z0, q[j].x1, q[j].z1, q[j].y1 - b.y); k += s; }
    geo.insert(k + "#" + std::to_string(b.seed % 100003));
  }
  std::sort(gaps.begin(), gaps.end());
  printf("  %d de mas de 80 m (el mayor, %.0f m), %d con interior; distancia al vecino: %.0f a %.0f m\n", tall, top, rooms, gaps[gaps.size() / 20], gaps[gaps.size() * 19 / 20]);
  check(!overlap, "ningun edificio se solapa con otro");
  check(!onRoad, "ningun edificio pisa calzada ni agua");
  check(!floating, "ningun edificio flota: todos los zocalos llegan al suelo");
  check(!tilted, "los interiores tienen el suelo llano y a ras de calle");
  check((int)geo.size() == t.nBld, "no hay dos edificios iguales");
  int missing = 0;
  for (int s = 0; s < (int)Style::Count; ++s) if (!styles[s]) ++missing, printf("    falta el estilo %d\n", s);
  check(!missing, "se usan los 29 estilos");
  // ---- Calles ----
  int off = 0, block = 0, steep = 0;
  float grade = 0;
  for (int i = 0; i < t.nEdge; ++i) {
    const Edge& e = t.edge_[i];
    const float r0 = e.cls == R_HIGHWAY ? 0 : t.node_[e.a].r, r1 = e.cls == R_HIGHWAY ? 0 : t.node_[e.b].r;
    Point last = t.at(e, r0);
    for (float s = r0; s <= e.len - r1; s += 2) {
      float yaw;
      const Point p = t.at(e, s, &yaw);
      const float g = t.ground(p.x, p.z, p.y + .5f);
      if (e.half < 12 && fabsf(g - p.y) > .45f && off++ < 5) printf("    suelo %.1f, calle %.1f en %.0f %.0f (clase %d)\n", g, p.y, p.x, p.z, e.cls);
      if (s - r0 > 7.9f && fmodf(s - r0, 8) < 1.9f) { const float k = fabsf(p.y - last.y) / 8; if (k > (e.cls == R_STREET ? .2f : .16f) && steep++ < 5) printf("    pendiente %.0f %% en %.0f %.0f (clase %d)\n", k * 100, p.x, p.z, e.cls); grade = std::max(grade, k), last = p; }
      for (int l = 0; l < e.lanes; ++l)
        for (float side : {-1.f, 1.f}) {  // por donde de verdad pasan los coches
          const V3 q = V3{p.x, p.y, p.z} + fwd(yaw + PI / 2 * side) * laneOffset(e, l);
          if (t.blocked(q.x, q.z, t.ground(q.x, q.z, p.y + .5f), .95f) && block++ < 5) printf("    obstaculo en el carril: %.0f %.0f (clase %d, %s, carril %d)\n", q.x, q.z, e.cls, t.text(e.name), l);
        }
    }
  }
  printf("  pendiente maxima %.0f %%; %d puntos separados del suelo; %d con obstaculo\n", grade * 100, off, block);
  check(!off, "las calles van pegadas al suelo");
  check(!steep, "ninguna avenida pasa del 16 % ni ninguna calle del 20 %");
  check(!block, "todos los carriles estan libres");
  // ---- A pie ----
  const int S = 1024;
  std::vector<uint8_t> seen((size_t)(S * S), 0);
  std::vector<int> st;
  auto go = [&](int x, int z) {
    if ((unsigned)x >= (unsigned)S || (unsigned)z >= (unsigned)S || seen[(size_t)(z * S + x)]) return;
    const float px = x * 2 + 1.f, pz = z * 2 + 1.f;
    if (!t.inside(px, pz) || t.blocked(px, pz, t.terrain(px, pz) + .1f, .35f)) return;
    seen[(size_t)(z * S + x)] = 1, st.push_back(z * S + x);
  };
  const Node& n0 = t.node_[0];
  go((int)n0.x / 2, (int)n0.z / 2);
  while (!st.empty()) { const int k = st.back(); st.pop_back(); go(k % S + 1, k / S), go(k % S - 1, k / S), go(k % S, k / S + 1), go(k % S, k / S - 1); }
  int lost = 0, nsp[5] = {}, cars = 0;
  for (int i = 0; i < t.nSpot; ++i) {
    const Spot& s = t.spot_[i];
    ++nsp[s.kind];
    if (s.kind == SPOT_PARK) {
      const V3 f = fwd(s.yaw);
      for (float k : {-1.4f, 0.f, 1.4f}) if (t.blocked(s.x + f.x * k, s.z + f.z * k, t.ground(s.x, s.z, s.y + .5f), .8f)) { if (cars++ < 5) printf("    aparcamiento obstruido en %.0f %.0f\n", s.x, s.z); break; }
      continue;
    }
    bool ok = false;
    for (int dz = -2; dz <= 2; ++dz) for (int dx = -2; dx <= 2; ++dx) ok |= seen[(size_t)(((int)s.z / 2 + dz) * S + (int)s.x / 2 + dx)] != 0;
    if (!ok && lost++ < 5) printf("    sin acceso: tipo %d en %.0f %.0f\n", s.kind, s.x, s.z);
  }
  long reach = 0;
  for (uint8_t k : seen) reach += k;
  printf("  %.2f km2 pisables; aparcamientos %d, puertas %d, lugares %d, terminales %d\n", (double)reach * 4e-6, nsp[SPOT_PARK], nsp[SPOT_DOOR], nsp[SPOT_POI], nsp[SPOT_TERMINAL]);
  check(!lost, "se llega andando a todas las puertas, cajas y terminales");
  check(cars * 50 < nsp[SPOT_PARK], "los aparcamientos estan libres");
  check(nsp[SPOT_DOOR] >= 40 && nsp[SPOT_TERMINAL] >= 10 && nsp[SPOT_PARK] >= 200, "hay puertas, terminales y aparcamientos de sobra");
  // ---- Vision y choques: coherentes entre si ----
  Rng r(5);
  int wrong = 0, rays = 0;
  for (int i = 0; i < 20000; ++i) {
    const float x = r.r(40, 2008), z = r.r(40, 1700);
    const V3 o{x, t.terrain(x, z) + 1.6f, z};
    if (t.blocked(x, z, o.y - 1.5f, .3f)) continue;
    const V3 d = norm({r.r(-1, 1), r.r(-.05f, .3f), r.r(-1, 1)});
    Hit h;
    if (!t.ray(o, d, 90, &h) || h.building < 0) continue;
    ++rays;
    const V3 before = o + d * (h.t - .4f), after = o + d * (h.t + .1f);
    int n;
    const Box* q = t.boxes(h.building, n);
    const V3 a = t.bld_[h.building].local(after);
    bool in = false;
    for (int k = 0; k < n; ++k) in |= a.x > q[k].x0 - .2f && a.x < q[k].x1 + .2f && a.z > q[k].z0 - .2f && a.z < q[k].z1 + .2f && a.y > q[k].y0 - .2f && a.y < q[k].y1 + .2f;
    wrong += !in || !t.sees(o, before) || t.sees(o, o + d * (h.t + 1));
  }
  printf("  %d rayos contra edificios, %d incoherentes\n", rays, wrong);
  check(wrong * 200 < rays, "lo que tapa la vista es lo mismo que se dibuja y con lo que se choca");
  for (int i = 0; i < (int)District::Count; ++i) printf("  %-16s %4d edificios\n", kDistrictName[i], dist[i]);
  printf(bad ? "auditoria: %d fallos\n" : "auditoria: correcta\n", bad);
  return bad != 0;
}
