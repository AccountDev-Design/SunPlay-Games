// De planta a edificio: muros con grosor, huecos, suelos, techos, cubierta y choques.
#include <cmath>
#include "mundo.h"
namespace lb {
static float wrap2(float a) { a = a / (2 * PI); return (a - floorf(a + .5f)) * (2 * PI); }
static float h2(int x, int z, uint32_t s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + s * 1274126177u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65535.f; }
namespace {
constexpr float C = .5f;                          // lado de la casilla
Mat mt(LTex t, uint16_t c = 0xFFFF, bool two = false) { Mat m; m.tex = t, m.color = c, m.twoSided = two; return m; }
struct Wall { V3 a, u, n; };                      // origen abajo a la izquierda visto de frente, direccion y normal
// Rectangulo vertical, troceado para que las lamparas lo modelen
void sheet(Builder& b, const Mat& m, V3 o, V3 u, float w, float y0, float y1, float uv, float step = 2, float u0 = 0) {
  if (y1 - y0 < .01f || w < .01f) return;
  b.mat = m;
  const int nx = std::max(1, (int)ceilf(w / step)), ny = std::max(1, (int)ceilf((y1 - y0) / (step * 1.25f)));
  for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) {
    const float x0 = w * i / nx, x1 = w * (i + 1) / nx, a = mix(y0, y1, (float)j / ny), c = mix(y0, y1, (j + 1.f) / ny);
    b.quad(o + u * x0 + V3{0, a, 0}, o + u * x1 + V3{0, a, 0}, o + u * x1 + V3{0, c, 0}, o + u * x0 + V3{0, c, 0}, {(u0 + x0) / uv, -a / uv}, {(u0 + x1) / uv, -a / uv}, {(u0 + x1) / uv, -c / uv}, {(u0 + x0) / uv, -c / uv});
  }
}
void pane(Builder& b, const Mat& m, V3 o, V3 u, float w, float y0, float y1) { b.mat = m; b.quad(o + V3{0, y0, 0}, o + u * w + V3{0, y0, 0}, o + u * w + V3{0, y1, 0}, o + V3{0, y1, 0}, {0, 1}, {1, 1}, {1, 0}, {0, 0}); }
void level(Builder& b, const Mat& m, float x0, float z0, float x1, float z1, float y, bool up, float uv) {
  b.mat = m;
  const V3 p[4] = {{x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}};
  const V2 t[4] = {{x0 / uv, z1 / uv}, {x1 / uv, z1 / uv}, {x1 / uv, z0 / uv}, {x0 / uv, z0 / uv}};
  if (up) b.quad(p[0], p[1], p[2], p[3], t[0], t[1], t[2], t[3]); else b.quad(p[3], p[2], p[1], p[0], t[3], t[2], t[1], t[0]);
}
template <class F, class G> void greedy(int w, int d, int most, F is, G emit) {   // cubre las casillas con rectangulos
  std::vector<char> used((size_t)(w * d));
  for (int z = 0; z < d; ++z) for (int x = 0; x < w; ++x) {
    if (used[(size_t)(z * w + x)] || !is(x, z)) continue;
    int a = 1, b = 1;
    while (a < most && x + a < w && !used[(size_t)(z * w + x + a)] && is(x + a, z)) ++a;
    for (bool ok = true; ok && b < most && z + b < d;) { for (int i = 0; i < a; ++i) if (used[(size_t)((z + b) * w + x + i)] || !is(x + i, z + b)) ok = false; if (ok) ++b; }
    for (int j = 0; j < b; ++j) for (int i = 0; i < a; ++i) used[(size_t)((z + j) * w + x + i)] = 1;
    emit(x, z, a, b);
  }
}
}  // namespace
int Map::house(const char* name, float x, float z, float yawDeg, const Plan& p, const Look& l, const std::vector<DoorSpec>& doors, const std::vector<Put>& in, const std::vector<LampSpec>& lamps, const std::vector<Put>& sites, const std::vector<const char*>& names, float y) {
  const float yaw = yawDeg * PI / 180, W = p.w * C, D = p.d * C, cs = cosf(yaw), sn = sinf(yaw), y0 = y > -900 ? y : height(x, z);
  const int sector = (int)(z / kSecM) * kSec + (int)(x / kSecM), id = (int)building.size();
  const V3 org{floorf(x / kSecM) * kSecM, 0, floorf(z / kSecM) * kSecM};
  auto world = [&](float lx, float lz) { return V3{x + cs * lx + sn * lz, y0, z - sn * lx + cs * lz}; };
  Builder ext, inn;
  ext.xf = inn.xf = translate({x - org.x, y0, z - org.z}) * rotY(yaw);
  const Mat wall = mt(l.wall, l.tint, l.ruin), base = mt(l.base, 0xFFFF, l.ruin), wi = mt(l.in, l.inTint, l.ruin), beam = mt(L_BEAM), win = mt(l.height > 7 ? L_WINDOW2 : L_WINDOW), sill = mt(L_CONCRETE, rgb(230, 224, 210)), shut = mt(L_SHUTTER, h2((int)x, (int)z, 3) > .5f ? 0xFFFF : rgb(255, 190, 150));
  auto solidAt = [&](int i, int j) { const char c = p.at(i, j); return c == '#' || c == 'W'; };
  auto lx = [&](float i) { return i * C - W / 2; };
  auto lz = [&](float j) { return j * C - D / 2; };
  const float F = .06f, dh = kDoorH + .03f;
  bool inside = false;
  for (char c : p.c) inside |= c == '.';
  // Caras de los muros, por tramos rectos
  struct Side { int dx, dz; } S[4] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  for (int s = 0; s < 4; ++s) {
    const int dx = S[s].dx, dz = S[s].dz;
    const V3 n{(float)dx, 0, (float)dz}, u{(float)dz, 0, (float)-dx};      // mirando la cara de frente, hacia la derecha
    const int lines = dz ? p.d : p.w, run = dz ? p.w : p.d;
    for (int q = 0; q < lines; ++q) {
      auto kind = [&](int t) -> int {  // 0 nada; bit 1 cara de fuera, 2 de dentro, 3 jamba; +4 ventana; +8 dintel
        const int i = dz ? (dz > 0 ? t : run - 1 - t) : q, j = dz ? q : (dx > 0 ? run - 1 - t : t);
        const char c = p.at(i, j), e = p.at(i + dx, j + dz);
        const bool open = c == 'D' || c == 'O';
        if (e == '#' || e == 'W') return 0;
        if (open) return e == c ? 0 : 8 | (e == ' ' ? 1 : 2);
        if (c != '#' && c != 'W') return 0;
        if (e == 'D' || e == 'O') return 3;
        return (e == ' ' ? 1 : 2) | (c == 'W' ? 4 : 0);
      };
      for (int t = 0; t < run;) {
        const int k = kind(t);
        int e = t + 1;
        while (e < run && kind(e) == k) ++e;
        const int a = t, len = e - t;
        t = e;
        if (!k) continue;
        const int i0 = dz ? (dz > 0 ? a : run - a) : q + (dx > 0), j0 = dz ? q + (dz > 0) : (dx > 0 ? run - a : a);
        const V3 o{lx((float)i0), 0, lz((float)j0)};
        const float w = len * C;
        const bool out = (k & 3) == 1;
        Builder& b = out ? ext : inn;
        const float top = out ? l.height : l.room;
        const Mat& m = out ? wall : wi;
        const float uv = out ? 2.6f : 2;
        if (k & 8) { sheet(b, m, o, u, w, dh, top, uv); continue; }        // sobre la puerta
        if ((k & 3) == 3) { sheet(inn, beam, o, u, w, 0, dh, 1); continue; }
        if (l.ruin) {                                                       // muros comidos: cada metro, su altura
          for (int g = 0; g < len; g += 2) {
            const float ww = std::min(2, len - g) * C;
            const V3 oo = o + u * (g * C);
            const float hh = l.height * (.30f + .70f * h2((int)((oo.x + n.x * .1f) * 2 + 90), (int)((oo.z + n.z * .1f) * 2 + 90), (uint32_t)id + 5));
            sheet(ext, base, oo, u, ww, -.3f, hh, 2.6f, 2, g * C), sheet(ext, base, oo + V3{0, 0, 0}, u, .001f, 0, 0, 1);
            level(ext, base, 0, 0, 0, 0, 0, true, 1);
            const V3 back = n * -C, A = oo + V3{0, hh, 0}, B2 = A + u * ww;   // remate
            ext.mat = base, ext.quad(A, B2, B2 + back, A + back, {0, 0}, {ww / 2.6f, 0}, {ww / 2.6f, .2f}, {0, .2f});
          }
          continue;
        }
        if (k & 4) {
          const float a0 = .95f, a1 = 2.10f;
          if (out) sheet(b, base, o, u, w, -.4f, a0, 2.6f), sheet(b, m, o, u, w, a1, top, uv); else sheet(b, m, o, u, w, 0, a0, uv), sheet(b, m, o, u, w, a1, top, uv);
          pane(b, win, o - n * .10f, u, w, a0, a1);                         // hundida 10 cm, con sus cantos
          b.mat = out ? sill : beam;
          b.quad(o + V3{0, a0, 0}, o + u * w + V3{0, a0, 0}, o + u * w + V3{0, a0, 0} - n * .1f, o + V3{0, a0, 0} - n * .1f), b.quad(o + V3{0, a1, 0} - n * .1f, o + u * w + V3{0, a1, 0} - n * .1f, o + u * w + V3{0, a1, 0}, o + V3{0, a1, 0});
          if (out && l.windows) for (int e2 = 0; e2 < 2; ++e2) { const V3 q0 = o + n * .03f + (e2 ? u * w : u * -.46f); pane(b, shut, q0, u, .46f, a0, a1); }
          continue;
        }
        if (out) sheet(b, base, o, u, w, -.4f, .9f, 2.6f), sheet(b, m, o, u, w, .9f, top, uv); else sheet(b, m, o, u, w, 0, top, uv);
        if (out && l.windows && w > 1.9f) {   // ventanas pintadas: planta alta y, en las casas cerradas, tambien la baja
          const int nw = (int)(w / 2.5f) + (w < 2.5f);
          for (int g = 0; g < nw; ++g)
            for (int fl = inside ? 1 : 0; fl < (int)(l.height / 2.7f); ++fl) {
              const float cx = w * (g + .5f) / nw, by = .95f + fl * 2.75f;
              if (by + 1.2f > l.height - .15f || h2(g + (int)x, fl * 7 + s + (int)z, 9) < .16f) continue;
              const bool door = !inside && fl == 0 && dz > 0 && g == nw / 2;
              if (door) { pane(b, mt(h2((int)x, (int)z, 4) > .5f ? L_DOOR : L_DOOR2), o + u * (cx - .55f) + n * .03f, u, 1.1f, .0f, 2.15f); continue; }
              pane(b, win, o + u * (cx - .42f) + n * .02f, u, .84f, by, by + 1.12f);
              const V3 q = o + u * (cx - .5f) + n * .02f;
              b.mat = sill, b.quad(q + V3{0, by - .08f, 0} + n * .10f, q + u * 1.f + V3{0, by - .08f, 0} + n * .10f, q + u * 1.f + V3{0, by, 0}, q + V3{0, by, 0});
              if (h2(g, fl + s, (uint32_t)id) > .25f) for (int e2 = 0; e2 < 2; ++e2) pane(b, shut, o + n * .035f + u * (cx + (e2 ? .42f : -.84f)), u, .42f, by, by + 1.12f);
              if (dz > 0 && fl == 1 && g == nw / 2 && l.height > 5) {       // balcon
                const V3 r = o + u * (cx - .8f) + V3{0, by - .05f, 0};
                b.mat = mt(L_PLANKS), b.quad(r + n * .8f, r + n * .8f + u * 1.6f, r + u * 1.6f, r), b.quad(r + V3{0, -.12f, 0}, r + V3{0, -.12f, 0} + u * 1.6f, r + V3{0, -.12f, 0} + u * 1.6f + n * .8f, r + V3{0, -.12f, 0} + n * .8f);
                const Mat bar = mt(L_BARS, 0xFFFF, true);
                pane(b, bar, r + n * .8f, u, 1.6f, -.1f, .95f), pane(b, bar, r, n, .8f, -.1f, .95f), pane(b, bar, r + u * 1.6f, n, .8f, -.1f, .95f);
              }
            }
        }
      }
    }
  }
  // Suelos y techos
  if (inside && !l.ruin) {
    greedy(p.w, p.d, 4, [&](int i, int j) { const char c = p.at(i, j); return c == '.' || c == 'D' || c == 'O'; }, [&](int i, int j, int a, int b) { level(inn, mt(l.floor), lx((float)i), lz((float)j), lx((float)(i + a)), lz((float)(j + b)), F, true, 2); });
    if (!l.flat) greedy(p.w, p.d, 6, [&](int i, int j) { return p.at(i, j) == '.'; }, [&](int i, int j, int a, int b) { level(inn, mt(l.ceil, rgb(200, 196, 190)), lx((float)i), lz((float)j), lx((float)(i + a)), lz((float)(j + b)), l.room, false, 2.4f); });
    for (int j = 0; j < p.d; ++j) for (int i = 0; i < p.w; ++i) { const char c = p.at(i, j); if (c == 'D' || c == 'O') level(inn, beam, lx((float)i), lz((float)j), lx(i + 1.f), lz(j + 1.f), dh, false, 1); }
  }
  // Cubierta a dos aguas, con hastiales, alero y chimenea
  if (!l.ruin && l.gable) {
    const bool alongX = W >= D;
    const float ov = .5f, half = (alongX ? D : W) / 2, L = (alongX ? W : D) / 2, rise = half * .72f, hy = l.height;
    auto P = [&](float a, float h, float s2) { return alongX ? V3{a, h, s2} : V3{s2, h, -a}; };
    for (float s2 : {-1.f, 1.f}) {
      const float e = half + ov, ye = hy - rise * ov / half;
      ext.mat = mt(l.roof);
      const int nx = std::max(1, (int)(L / 2));
      for (int i = 0; i < nx; ++i) {
        const float a0 = mix(-L - ov, L + ov, (float)i / nx), a1 = mix(-L - ov, L + ov, (i + 1.f) / nx), sl = sqrtf(e * e + (rise + hy - ye) * (rise + hy - ye)) / 3;
        V3 q[4] = {P(a0, ye, e * s2), P(a1, ye, e * s2), P(a1, hy + rise, 0), P(a0, hy + rise, 0)};
        const V2 t2[4] = {{a0 / 3, sl}, {a1 / 3, sl}, {a1 / 3, 0}, {a0 / 3, 0}};
        const bool flip = (s2 < 0);
        ext.mat = mt(l.roof);
        if (!flip) ext.quad(q[0], q[1], q[2], q[3], t2[0], t2[1], t2[2], t2[3]); else ext.quad(q[1], q[0], q[3], q[2], t2[1], t2[0], t2[3], t2[2]);
        ext.mat = mt(L_PLANKS, rgb(150, 140, 130));                         // por debajo del alero
        const V3 dn{0, -.08f, 0}, in0 = P(a0, hy, half * s2), in1 = P(a1, hy, half * s2);
        if (!flip) ext.quad(in0 + dn, in1 + dn, q[1] + dn, q[0] + dn); else ext.quad(in1 + dn, in0 + dn, q[0] + dn, q[1] + dn);
        ext.mat = beam;
        if (!flip) ext.quad(q[0] + dn, q[1] + dn, q[1], q[0]); else ext.quad(q[1] + dn, q[0] + dn, q[0], q[1]);
      }
    }
    for (float g : {-1.f, 1.f}) {
      ext.mat = wall;
      const V3 a = P(g * L, hy, -half), b = P(g * L, hy, half), c = P(g * L, hy + rise, 0);
      const V2 ta{0, 0}, tb{half * 2 / 2.6f, 0}, tc{half / 2.6f, -rise / 2.6f};
      if ((g > 0) == alongX || (!alongX && g > 0)) ext.tri(b, a, c, tb, ta, tc); else ext.tri(a, b, c, ta, tb, tc);
      if ((g > 0) == alongX || (!alongX && g > 0)) ext.tri(a, b, c, ta, tb, tc); else ext.tri(b, a, c, tb, ta, tc);
    }
    ext.mat = mt(L_STONE), ext.box(P(L * .5f, hy + rise + .1f, half * .35f), {.8f, 1.9f, .8f}, 2);
  } else if (!l.ruin && !l.flat) {                                          // azotea de hormigon
    ext.mat = mt(L_CONCRETE), ext.box({0, l.height + .1f, 0}, {W + .5f, .35f, D + .5f}, 4);
  }
  // Choques
  auto collide = [&](float ax, float az, float w, float d, float a, float b, uint32_t kd) { const V3 q = world(ax + w / 2, az + d / 2); col.push_back({q.x, q.z, cs, sn, w / 2, d / 2, y0 + a, y0 + b, kd}); };
  greedy(p.w, p.d, 99, solidAt, [&](int i, int j, int a, int b) { collide(lx((float)i), lz((float)j), a * C, b * C, -1, l.ruin ? l.height * .5f + 1 : l.height, CK_WALL); });
  if (inside && !l.ruin) collide(-W / 2, -D / 2, W, D, -1, F, CK_FLOOR), collide(-W / 2, -D / 2, W, D, l.room, l.room + .3f, CK_WALL);   // la segunda, el techo: solo frena a la camara
  for (int j = 0; j < p.d; ++j) for (int i = 0; i < p.w; ++i) {   // huecos, con o sin puerta
    const char k = p.at(i, j);
    if ((k != 'D' && k != 'O') || p.at(i - 1, j) == k || p.at(i, j - 1) == k) continue;
    int a = 1, b = 1;
    while (p.at(i + a, j) == k) ++a;
    while (p.at(i, j + b) == k) ++b;
    const V3 o = world(0, 0);
    gap.push_back({world(lx(i + a * .5f), lz(j + b * .5f)), a > b ? world(0, 1) - o : world(1, 0) - o, a > b ? world(1, 0) - o : world(0, 1) - o});
  }
  // Puertas, en el orden en que se recorren las casillas
  size_t nd = 0;
  for (int j = 0; j < p.d; ++j) for (int i = 0; i < p.w; ++i) {
    if (p.at(i, j) != 'D' || p.at(i - 1, j) == 'D' || p.at(i, j - 1) == 'D') continue;
    const bool h = p.at(i + 1, j) == 'D';                                   // hueco a lo ancho (X) o a lo hondo (Z)
    if (nd >= doors.size()) { fprintf(stderr, "%s: faltan puertas\n", name); abort(); }
    const DoorSpec& ds = doors[nd++];
    const V3 q = h ? world(lx((float)i), lz(j + .5f)) : world(lx(i + .5f), lz(j + 2.f));
    DoorDef o{};
    snprintf(o.name, sizeof o.name, "%s", ds.name);
    o.x = q.x, o.y = y0 + F, o.z = q.z, o.yaw = wrap2(yaw + (h ? 0 : PI / 2)), o.kind = (uint8_t)ds.kind, o.state = (uint8_t)ds.state, o.swing = 0;
    door.push_back(o);
  }
  if (nd != doors.size()) { fprintf(stderr, "%s: sobran puertas (%zu de %zu)\n", name, nd, doors.size()); abort(); }
  for (const Put& q : in) { const V3 w = world(q.x, q.z); put(q.p, w.x, w.z, yawDeg + q.yaw, y0 + (inside && !l.ruin ? F : 0) + q.y, q.s); }
  for (const LampSpec& q : lamps) { const V3 w = world(q.x, q.z); light(q.name, w.x, y0 + q.y, w.z, q.r, q.power, q.kind, q.group, q.on); }
  for (size_t i = 0; i < sites.size(); ++i) { const V3 w = world(sites[i].x, sites[i].z); site(names[i], w.x, w.z, yawDeg + sites[i].yaw, y0 + (inside ? F : 0) + sites[i].y); }
  BuildingDef bd{};
  snprintf(bd.name, sizeof bd.name, "%s", name);
  bd.x = x, bd.z = z, bd.c = cs, bd.s = sn, bd.hx = W / 2, bd.hz = D / 2, bd.y0 = y0, bd.y1 = y0 + l.height, bd.interior = inside && !l.ruin, bd.far = 0xFFFF;
  if (!l.ruin && y0 > 0) {   // silueta para verla desde lejos, cuando su sector no esta cargado
    Builder f;
    const bool ax = W >= D;
    const float hw = W / 2, hd = D / 2, H = l.height, r = l.gable ? (ax ? hd : hw) * .72f : 0;
    f.xf = scale({.125f, .125f, .125f}) * translate({x, y0, z}) * rotY(yaw);
    f.mat = mt(l.wall, l.tint), f.box({0, H / 2 - .5f, 0}, {W, H + 1, D}, 5, Builder::SKIP_NY | Builder::SKIP_PY);
    f.mat = mt(l.roof);
    if (ax) { const float o = .4f; f.quad({-hw - o, H - .2f, hd + o}, {hw + o, H - .2f, hd + o}, {hw + o, H + r, 0}, {-hw - o, H + r, 0}), f.quad({hw + o, H - .2f, -hd - o}, {-hw - o, H - .2f, -hd - o}, {-hw - o, H + r, 0}, {hw + o, H + r, 0}); f.mat = mt(l.wall, l.tint), f.tri({hw, H, hd}, {hw, H, -hd}, {hw, H + r, 0}), f.tri({-hw, H, -hd}, {-hw, H, hd}, {-hw, H + r, 0}); }
    else { const float o = .4f; f.quad({hw + o, H - .2f, hd + o}, {hw + o, H - .2f, -hd - o}, {0, H + r, -hd - o}, {0, H + r, hd + o}), f.quad({-hw - o, H - .2f, -hd - o}, {-hw - o, H - .2f, hd + o}, {0, H + r, hd + o}, {0, H + r, -hd - o}); f.mat = mt(l.wall, l.tint), f.tri({-hw, H, hd}, {hw, H, hd}, {0, H + r, hd}), f.tri({hw, H, -hd}, {-hw, H, -hd}, {0, H + r, -hd}); }
    bd.far = (uint16_t)farModel.size(), farModel.push_back(f.finish(30));
  }
  building.push_back(bd);
  piece.push_back({ext.finish(35), inn.count() ? inn.finish(35) : Model{}, org, sector, id, (uint8_t)(l.always ? MK_ALWAYS : MK_OUT)});
  return id;
}
int Map::solid(const char* name, float x, float z, float yawDeg, float w, float d, const Look& l) { return house(name, x, z, yawDeg, Plan((int)(w * 2), (int)(d * 2)), l, {}, {}, {}); }
}  // namespace lb
