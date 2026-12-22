// Generador de edificios de la ciudad. Cada edificio se compone de volumenes con un
// estilo de fachada propio (ritmo de vanos, ventanas, balcones, cornisas, cubierta) que
// sale de su semilla y de sus medidas: no hay dos iguales.
#include "gp4/city.h"
#include <algorithm>
#include <cstring>
#include "build_util.h"
#include "gp4/mesh.h"
namespace gp4 {
namespace {
constexpr uint16_t kWall[12] = {rgb(250, 232, 206), rgb(244, 204, 184), rgb(198, 226, 216), rgb(252, 244, 228), rgb(218, 212, 236), rgb(248, 220, 152),
                                rgb(206, 222, 238), rgb(238, 186, 160), rgb(228, 226, 214), rgb(178, 208, 190), rgb(246, 214, 220), rgb(214, 190, 160)};
constexpr uint16_t kAcc[8] = {rgb(92, 160, 156), rgb(226, 122, 104), rgb(250, 250, 246), rgb(238, 172, 92), rgb(110, 134, 176), rgb(150, 74, 66), rgb(74, 92, 88), rgb(128, 118, 108)};
constexpr uint16_t kSide[8] = {rgb(246, 244, 236), rgb(180, 206, 216), rgb(232, 214, 168), rgb(170, 192, 160), rgb(214, 170, 150), rgb(150, 164, 180), rgb(226, 206, 190), rgb(196, 188, 206)};
constexpr uint16_t kBrick[4] = {0xFFFF, rgb(226, 214, 208), rgb(255, 224, 190), rgb(206, 190, 196)};
constexpr uint16_t kRoof[3] = {0xFFFF, rgb(196, 176, 166), rgb(158, 164, 172)};
constexpr uint16_t kTile[4] = {0xFFFF, rgb(170, 160, 160), rgb(146, 170, 168), rgb(214, 170, 140)};
constexpr uint16_t kMetal[5] = {rgb(236, 238, 240), rgb(158, 186, 206), rgb(222, 206, 170), rgb(170, 196, 170), rgb(214, 128, 104)};
constexpr uint16_t kDarkRail = rgb(52, 54, 58), kGrey = rgb(178, 180, 180), kDark = rgb(46, 48, 52);

Mat signMat(int id, bool lit = true) {
  Mat m;
  m.tex = id < 16 ? T_SIGN0 : T_SIGN1;
  if (lit) m.em = EM_NIGHT;
  m.unlit = lit;
  return m;
}
Mat glassMat() {
  Mat m;
  m.tex = T_PAINT;
  m.matcap = true;
  m.color = rgb(120, 150, 162);
  m.alpha = 110;
  return m;
}
enum WinMode : uint8_t { WM_PUNCH, WM_CURTAIN, WM_RIBBON, WM_BLANK, WM_PIERS, WM_SLABS };
enum GroundMode : uint8_t { GF_SHOPS, GF_LOBBY, GF_HOME, GF_NONE, GF_ARCADE, GF_GLASS };
struct Style {
  Mat wall, trim, acc;
  float fh = 3.1f, gh = 4.2f, bw = 3.2f;  // alturas de planta y ritmo de vanos
  WinMode mode = WM_PUNCH;
  GroundMode ground = GF_SHOPS;
  float ww = .56f, wh = 1.6f, sill = .85f, rec = .16f;
  uint8_t lintel = 0, sillSlab = 1, balcony = 0, rail = 0, pil = 0, course = 0, ac = 0, win = 0, awn = 0, band = 0;
  bool sideWindows = true;
  int signId = 17;
};
struct Ctx {
  Builder& b;
  const CitySpec& s;
  int lod;
  const PhotoFrame* pf;
  Rng r;
  Style st;
  float hw, hd;
  std::vector<CityBox>* boxes = nullptr;

  Fac face(int f, float x0, float z0, float x1, float z1, float y) {
    static const V3 U[4] = {{1, 0, 0}, {0, 0, -1}, {-1, 0, 0}, {0, 0, 1}}, N[4] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}};
    const V3 O[4] = {{x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}};
    return {b, {O[f], U[f], N[f]}};
  }
  // Muro lejano: reutiliza la fotografia de la fachada en su plano real.
  void card(int f, float x0, float z0, float x1, float z1, float y0, float y1) {
    if (y1 <= y0) return;
    Mat m;
    m.tex = pf->tex[f];
    m.pal = pf->pal;
    b.mat = m;
    const Fac q = face(f, x0, z0, x1, z1, 0);
    const float w = f & 1 ? z1 - z0 : x1 - x0;
    auto uv = [&](V3 p) {
      const float a = f == 0 ? (p.x - pf->x0) / (pf->x1 - pf->x0) : f == 1 ? (pf->z1 - p.z) / (pf->z1 - pf->z0) : f == 2 ? (pf->x1 - p.x) / (pf->x1 - pf->x0) : (p.z - pf->z0) / (pf->z1 - pf->z0);
      return V2{clampf(a, .004f, .996f), clampf((pf->y1 - p.y) / pf->y1, .004f, .996f)};
    };
    const V3 a = q.at(0, y0), c = q.at(w, y0), d = q.at(w, y1), e = q.at(0, y1);
    b.quad(a, c, d, e, uv(a), uv(c), uv(d), uv(e));
  }
  // Volumen: `faces` indica que lados existen (bit 0 frente ... bit 3 izquierda).
  void mass(float x0, float z0, float x1, float z1, float y0, int floors, bool withGround, int faces = 15) {
    const float y1 = y0 + (withGround ? st.gh : 0) + floors * st.fh;
    if (boxes && y1 > y0) boxes->push_back({x0, z0, x1, z1, y0, y1});
    for (int f = 0; f < 4; ++f) {
      if (!(faces >> f & 1)) continue;
      if (lod)
        card(f, x0, z0, x1, z1, y0, y1);
      else
        facade(face(f, x0, z0, x1, z1, y0), f & 1 ? z1 - z0 : x1 - x0, floors, withGround, f);
    }
  }
  void rail(Fac& q, float a, float e, float y, float d) {
    if (st.rail == 0) {
      b.mat = st.acc;
      q.slab(a, y, e, y + .85f, d - .07f, d, true, false);
      b.quad(q.at(e, y, d - .07f), q.at(a, y, d - .07f), q.at(a, y + .85f, d - .07f), q.at(e, y + .85f, d - .07f));
    } else if (st.rail == 1) {
      b.mat = flat(kDarkRail);
      q.slab(a, y + .95f, e, y + 1.02f, d - .06f, d, false);
      const int n = std::max(3, (int)((e - a) / .5f));
      for (int j = 0; j <= n; ++j) {
        const float x = mix(a, e, (float)j / n);
        b.quad(q.at(x - .025f, y, d), q.at(x + .025f, y, d), q.at(x + .025f, y + .96f, d), q.at(x - .025f, y + .96f, d));
        b.quad(q.at(x + .025f, y, d), q.at(x - .025f, y, d), q.at(x - .025f, y + .96f, d), q.at(x + .025f, y + .96f, d));
      }
    } else {
      Mat g = glassMat();
      g.twoSided = true;
      b.mat = g;
      b.quad(q.at(a, y, d - .02f), q.at(e, y, d - .02f), q.at(e, y + .95f, d - .02f), q.at(a, y + .95f, d - .02f));
      b.mat = flat(rgb(220, 222, 222));
      q.slab(a, y + .95f, e, y + 1.01f, d - .05f, d, false);
    }
  }
  void awning(Fac& q, float x0, float x1, float y, int k) {
    const Mat A = flat(kAcc[(k * 3 + s.seed) % 8]), W = flat(rgb(244, 240, 230));
    const int n = st.awn == 2 ? 1 : std::max(2, (int)((x1 - x0) / .7f));
    const float D = 1.15f, H = st.awn == 2 ? .18f : .55f;
    for (int j = 0; j < n; ++j) {
      const float a = mix(x0, x1, (float)j / n), c = mix(x0, x1, (j + 1.f) / n);
      b.mat = j & 1 ? W : A;
      b.quad(q.at(a, y, D), q.at(c, y, D), q.at(c, y + H, 0), q.at(a, y + H, 0));
      b.quad(q.at(a, y - .22f, D), q.at(c, y - .22f, D), q.at(c, y, D), q.at(a, y, D));
    }
    b.mat = A;
    b.quad(q.at(x0, y + H - .02f, 0), q.at(x1, y + H - .02f, 0), q.at(x1, y - .02f, D), q.at(x0, y - .02f, D));
  }
  // Hueco rectangular con derrame y cristal.
  void hole(Fac& q, float x0, float x1, float y0, float y1, const Mat& in, V2 a, V2 c, float d) {
    b.mat = in;
    q.rect(x0, y0, x1, y1, -d, a, c);
    b.mat = st.trim;
    b.quad(q.at(x0, y0, 0), q.at(x0, y0, -d), q.at(x0, y1, -d), q.at(x0, y1, 0));
    b.quad(q.at(x1, y0, -d), q.at(x1, y0, 0), q.at(x1, y1, 0), q.at(x1, y1, -d));
    b.quad(q.at(x0, y1, -d), q.at(x1, y1, -d), q.at(x1, y1, 0), q.at(x0, y1, 0));
  }
  void door(Fac& q, float m, float w, float h, bool canopy) {
    hole(q, m - w / 2, m + w / 2, 0, h, tex(T_DOOR), {0, 0}, {1.f, 1}, .25f);
    if (canopy) {
      b.mat = st.acc;
      q.slab(m - w / 2 - .5f, h + .1f, m + w / 2 + .5f, h + .32f, 0, 1.3f);
    }
  }
  void ground(Fac& q, float w, int f) {
    const float H = st.gh, top = H - .55f;
    const bool front = f == 0, street = front || (f == 1 && s.zone != 1);
    const int n = std::max(1, (int)roundf(w / 3.4f)), mid = n / 2;
    const float bw = w / n;
    if (st.ground == GF_NONE || (!street && st.ground != GF_ARCADE)) {
      b.mat = st.wall;
      q.wall(0, 0, w, H);
      if (f == 2 && w > 5) hole(q, w * .3f, w * .3f + 1.1f, 0, 2.2f, tex(T_GARAGE, kGrey), {0, 0}, {.4f, 1}, .12f);
      return;
    }
    b.mat = st.trim;
    q.wall(0, top, w, H);
    q.slab(0, top - .02f, w, top + .16f, 0, .16f, true);
    for (int i = 0; i < n; ++i) {
      const float x = i * bw, a = x + .3f, c = x + bw - .3f;
      const int k = (int)((s.seed >> 3) + i * 5 + f * 3);
      b.mat = st.ground == GF_ARCADE ? st.wall : st.trim;
      if (i == 0) q.wall(0, 0, .3f, top);
      q.wall(c, 0, i == n - 1 ? w : c + .6f, top);
      if (front && i == mid && st.ground != GF_SHOPS) {
        b.mat = st.wall;
        const float m = x + bw / 2, dw = st.ground == GF_GLASS ? 2.2f : 1.5f;
        q.wall(a, 0, m - dw / 2, top);
        q.wall(m + dw / 2, 0, c, top);
        q.wall(m - dw / 2, 2.6f, m + dw / 2, top);
        if (st.ground == GF_GLASS)
          hole(q, m - dw / 2, m + dw / 2, 0, 2.6f, tex(T_SHOPS), {.755f, .02f}, {.99f, .47f}, .3f);
        else
          hole(q, m - dw / 2, m + dw / 2, 0, 2.6f, tex(T_DOOR), {0, 0}, {1, 1}, .3f);
        b.mat = st.acc;
        q.slab(m - dw / 2 - .6f, 2.75f, m + dw / 2 + .6f, 3.f, 0, 1.6f);
        continue;
      }
      if (st.ground == GF_LOBBY || st.ground == GF_ARCADE) {
        const float y0 = .7f;
        b.mat = st.wall;
        q.wall(a, 0, c, y0);
        hole(q, a, c, y0, top, tex(T_WINA), cell(k, 4, {0, 0}), cell(k, 4, {1, 1}), .14f);
        continue;
      }
      // Escaparate: la puerta va dentro de la imagen; el del centro es la entrada.
      const V2 u0{((k % 4) + .01f) / 4, ((k / 4 % 2) + .02f) / 2}, u1{((k % 4) + .99f) / 4, ((k / 4 % 2) + .97f) / 2};
      const bool ent = front && i == mid;
      b.mat = st.trim;
      if (!ent) q.wall(a, 0, c, .35f);
      if (ent) {
        const float m = x + bw / 2;
        hole(q, a, m - .55f, .0f, top, tex(T_SHOPS), u0, {mix(u0.u, u1.u, .35f), u1.v}, .15f);
        hole(q, m - .55f, m + .55f, 0, top, tex(T_DOOR, rgb(210, 220, 224)), {0, 0}, {1, 1}, .5f);
        hole(q, m + .55f, c, .0f, top, tex(T_SHOPS), {mix(u0.u, u1.u, .65f), u0.v}, u1, .15f);
      } else
        hole(q, a, c, .35f, top, tex(T_SHOPS), u0, u1, .15f);
      if (st.awn && (k * 7 + (int)s.seed) % 5 < 3) awning(q, a - .1f, c + .1f, 2.65f, k);
    }
  }
  void facade(Fac q, float w, int floors, bool withGround, int f) {
    if (withGround) {
      ground(q, w, f);
      q.f.o.y += st.gh;
    }
    if (!floors) return;
    const float H = floors * st.fh;
    const bool front = f == 0, back = f == 2;
    Rng k(s.seed * 7 + f);
    if (st.mode == WM_BLANK || (back && !st.sideWindows)) {
      b.mat = st.wall;
      q.wall(0, 0, w, H);
      return;
    }
    if (st.mode == WM_CURTAIN || st.mode == WM_RIBBON || st.mode == WM_PIERS || st.mode == WM_SLABS) {
      const bool cur = st.mode != WM_RIBBON;
      b.mat = tex(cur ? T_WINB : T_WINC, st.band ? rgb(236, 226, 206) : 0xFFFF);
      const float U = w / (cur ? 12.f : 12.8f), vf = cur ? 4.f : 2.f, off = (float)(s.seed % 7) / 7;
      const int seg = std::max(1, (int)ceilf(H / 24));
      for (int i = 0; i < seg; ++i) {
        const float a = H * i / seg, c = H * (i + 1) / seg;
        q.rect(0, a, w, c, 0, {off, -c / st.fh / vf}, {off + U, -a / st.fh / vf});
      }
      if (st.mode == WM_CURTAIN || st.mode == WM_RIBBON) {
        b.mat = st.trim;
        const int every = st.mode == WM_RIBBON ? 0 : 3 + st.course;
        for (int i = every; every && i < floors; i += every) q.slab(0, i * st.fh - .15f, w, i * st.fh + .2f, 0, .25f, false);
        for (float x : {0.f, w - .45f}) q.slab(x, 0, x + .45f, H, 0, .2f);
      } else if (st.mode == WM_PIERS) {
        b.mat = st.wall;
        const int n = std::max(2, (int)roundf(w / (2.4f + st.pil * .8f)));
        for (int i = 0; i <= n; ++i) {
          const float x = clampf(w * i / n, .28f, w - .28f);
          q.slab(x - .28f, 0, x + .28f, H, 0, .4f, true, false);
        }
      } else {
        for (int i = 0; i < floors; ++i) {  // losas corridas con baranda: torre de viviendas
          b.mat = st.wall;
          const float y = i * st.fh, m0 = front || back ? .6f : w * .2f;
          q.slab(m0, y - .1f, w - m0, y + .14f, 0, 1.3f);
          b.mat = st.rail ? glassMat() : st.acc;
          b.quad(q.at(m0, y + .14f, 1.26f), q.at(w - m0, y + .14f, 1.26f), q.at(w - m0, y + 1.05f, 1.26f), q.at(m0, y + 1.05f, 1.26f));
          if (!st.rail) b.quad(q.at(w - m0, y + .14f, 1.24f), q.at(m0, y + .14f, 1.24f), q.at(m0, y + 1.05f, 1.24f), q.at(w - m0, y + 1.05f, 1.24f));
        }
      }
      return;
    }
    // --- Ventanas sueltas: bandas corridas + machones, sin repetir muro ---
    const int n = std::max(1, (int)roundf(w / st.bw));
    const float bw = w / n, ww = bw * st.ww, m = (bw - ww) / 2;
    const bool plain = back || (f == 3 && s.floors > 3);
    if (plain && n * floors > 12) {  // medianera: pocas ventanas pequenas
      b.mat = st.wall;
      q.wall(0, 0, w, H);
      b.mat = tex(T_WINA);
      for (int j = 0; j < floors; ++j)
        for (int i = 0; i < n; i += 2) {
          const int c = k.i(16);
          q.rect(i * bw + bw * .3f, j * st.fh + 1.f, i * bw + bw * .3f + 1.f, j * st.fh + 2.2f, .02f, cell(c, 4, {0, 0}), cell(c, 4, {1, 1}));
        }
      return;
    }
    auto balc = [&](int i, int j) {
      if (!front && !(f == 1 && st.balcony == 4)) return false;
      switch (st.balcony) {
        case 1: return i % 2 == (int)(s.seed & 1);
        case 2: return n > 2 && (i == n / 2 || (n % 2 == 0 && i == n / 2 - 1));
        case 3: return (i + j) % 2 == 0;
        case 4: return true;
        case 5: return i == 0 || i == n - 1;
        default: return false;
      }
    };
    b.mat = st.wall;
    for (int j = 0; j <= floors; ++j) {  // bandas
      const float a = j ? (j - 1) * st.fh + st.sill + st.wh : 0, c = j < floors ? j * st.fh + st.sill : H;
      q.wall(0, a, w, c);
    }
    for (int j = 0; j < floors; ++j) {
      const float y = j * st.fh, y0 = y + st.sill, y1 = y0 + st.wh;
      for (int i = 0; i <= n; ++i) {
        b.mat = st.wall;
        q.wall(i ? i * bw - m : 0, y0 - .01f, i < n ? i * bw + m : w, y1 + .01f);
      }
      for (int i = 0; i < n; ++i) {
        const float x0 = i * bw + m, x1 = x0 + ww;
        const int c = st.win ? (st.win * 3 + (i * 5 + j * 7) % 4 * 2) % 16 : k.i(16);
        hole(q, x0, x1, y0, y1, tex(T_WINA), cell(c, 4, {0, 0}), cell(c, 4, {1, 1}), st.rec);
        const bool bal = balc(i, j);
        b.mat = st.trim;
        if (st.sillSlab && !bal) q.slab(x0 - .08f, y0 - .12f, x1 + .08f, y0, -st.rec, .12f, true, false);
        if (st.lintel == 1) q.slab(x0 - .1f, y1, x1 + .1f, y1 + .2f, 0, .07f, false, false);
        if (st.lintel == 2) q.slab(x0 - .25f, y1 + .06f, x1 + .25f, y1 + .2f, 0, .5f);  // ceja
        if (bal) {
          const float a = std::max(.05f, x0 - .4f), e = std::min(w - .05f, x1 + .4f), D = 1.1f;
          // Puerta de balcon: tapa el antepecho con hoja acristalada.
          b.mat = tex(T_WINA);
          q.rect(x0 + ww * .5f, y + .12f, x1, y0, .015f, cell(c, 4, {.5f, .5f}), cell(c, 4, {1, 1}));
          b.mat = tex(T_PLASTER, kAcc[2]);
          q.slab(a, y - .08f, e, y + .1f, 0, D);
          rail(q, a, e, y + .1f, D);
        } else if (st.ac && k.f() < .16f) {
          b.mat = flat(rgb(206, 206, 200));
          q.slab(x0 + .1f, y0 - .55f, x0 + .85f, y0 - .1f, 0, .35f);
        }
      }
    }
    if (st.course) {
      b.mat = st.trim;
      for (int j = 0; j < floors; j += st.course == 1 ? 1 : 2)
        if (!back) q.slab(0, j * st.fh - .1f, w, j * st.fh + .12f, 0, .09f, false, false);
    }
    if (st.pil && !back) {
      b.mat = st.pil == 1 ? st.trim : st.wall;
      const int step = st.pil == 1 ? 1 : 2;
      for (int i = 0; i <= n; i += step) {
        const float x = clampf(i * bw, .2f, w - .2f);
        q.slab(x - .2f, 0, x + .2f, H, 0, .16f, true, false);
      }
    }
    if (st.band && front) {  // franja vertical de color con la escalera
      b.mat = st.acc;
      const float x = n > 1 ? bw * (int)(s.seed % n) : 0;
      q.slab(x + .02f, 0, x + m - .06f, H + .9f, 0, .12f, true, false);
    }
  }
  // --- Cubiertas ---
  void parapet(float x0, float z0, float x1, float z1, float y, float h, int type) {
    b.mat = tex(T_ROOF, kRoof[s.seed % 3]);
    b.quad({x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, {0, (z1 - z0) / 5}, {(x1 - x0) / 5, (z1 - z0) / 5}, {(x1 - x0) / 5, 0}, {0, 0});
    if (lod >= 2 || h <= 0) return;
    for (int f = 0; f < 4; ++f) {
      Fac q = face(f, x0, z0, x1, z1, y);
      const float w = f & 1 ? z1 - z0 : x1 - x0;
      b.mat = st.wall;
      if (lod)
        card(f, x0, z0, x1, z1, y, y + h);
      else
        q.wall(0, 0, w, h);
      b.mat = st.wall;
      b.quad(q.at(w, 0, -.25f), q.at(0, 0, -.25f), q.at(0, h, -.25f), q.at(w, h, -.25f));
      b.mat = st.trim;
      if (lod) {
        b.quad(q.at(0, h, 0), q.at(w, h, 0), q.at(w, h, -.25f), q.at(0, h, -.25f));
        continue;
      }
      if (type == 0)
        q.slab(-.1f, h - .1f, w + .1f, h + .12f, -.28f, .14f);
      else if (type == 1) {  // cornisa moldurada
        q.slab(-.2f, h - .32f, w + .2f, h - .1f, -.05f, .28f);
        q.slab(-.42f, h - .1f, w + .42f, h + .16f, -.3f, .5f);
      } else {
        q.slab(-.06f, h - .02f, w + .06f, h + .1f, -.27f, .06f);
      }
      if (type == 2 && f == 0 && w > 5) {  // remate escalonado al centro
        b.mat = st.acc;
        for (int i = 0; i < 3; ++i) {
          const float a = w / 2 - w * (.32f - .09f * i), c = w - a;
          q.slab(a, h + i * .42f, c, h + (i + 1) * .42f, -.22f, .05f, true, false);
          b.quad(q.at(c, h + i * .42f, -.22f), q.at(a, h + i * .42f, -.22f), q.at(a, h + (i + 1) * .42f, -.22f), q.at(c, h + (i + 1) * .42f, -.22f));
        }
      }
    }
  }
  void roofStuff(float x0, float z0, float x1, float z1, float y, int n) {
    if (lod >= 2) return;
    Rng k(s.seed + 5);
    const float w = x1 - x0, d = z1 - z0, cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
    if (w > 6 && d > 6) {
      b.mat = st.wall;
      b.box({cx + k.r(-.28f, .28f) * w, y + 1.3f, cz - d * .2f}, {3.f, 2.6f, 2.6f}, 2.4f, Builder::SKIP_NY);
    }
    if (lod) n = std::min(n, 2);
    for (int i = 0; i < n; ++i) {
      const V3 p{cx + k.r(-.38f, .38f) * w, y, cz + k.r(-.05f, .36f) * d};
      switch (k.i(6)) {
        case 0:  // deposito de agua
          b.mat = tex(T_WOOD);
          b.tube(p + V3{0, 1.4f, 0}, p + V3{0, 3.6f, 0}, 1.1f, 1.1f, lod ? 6 : 9, true, false, 2);
          b.mat = flat(rgb(92, 84, 78));
          b.tube(p + V3{0, 3.6f, 0}, p + V3{0, 4.5f, 0}, 1.2f, .05f, lod ? 6 : 9, false, false);
          b.box(p + V3{0, .7f, 0}, {1.3f, 1.4f, 1.3f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
          break;
        case 1:  // paneles solares
          b.mat = flat(rgb(40, 56, 92));
          for (int j = 0; j < 3; ++j) {
            const V3 q = p + V3{0, .25f, -j * 1.3f};
            b.quad(q + V3{-1.3f, 0, .5f}, q + V3{1.3f, 0, .5f}, q + V3{1.3f, .55f, -.5f}, q + V3{-1.3f, .55f, -.5f});
          }
          break;
        case 2:  // antena
          b.mat = flat(kDarkRail);
          b.tube(p, p + V3{0, 4.5f, 0}, .06f, .03f, 3, false, false);
          b.box(p + V3{0, 3.8f, 0}, {1.2f, .05f, .05f});
          b.box(p + V3{0, 3.2f, 0}, {.8f, .05f, .05f});
          break;
        default:
          b.mat = flat(kGrey);
          b.box(p + V3{0, .55f, 0}, {k.r(1.2f, 2.3f), 1.1f, k.r(1.f, 1.7f)}, 0, Builder::SKIP_NY);
      }
    }
  }
  // Tejado a dos o cuatro aguas con alero. axis 0: cumbrera a lo largo de X.
  void pitched(float x0, float z0, float x1, float z1, float y, float slope, int axis, bool hip, const Mat& m) {
    const float ov = .5f;
    float hx = (x1 - x0) / 2, hz = (z1 - z0) / 2;
    const float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, run = axis ? hx : hz, len = axis ? hz : hx;
    auto P = [&](float along, float across, float yy) { return axis ? V3{cx + across, yy, cz - along} : V3{cx + along, yy, cz + across}; };
    const float R = run + ov, L = len + ov, h = R * slope, ye = y - ov * slope, in = hip ? std::min(R, L - .3f) : 0;
    b.mat = m;
    const float ul = L * 2 / 3.2f, vl = sqrtf(R * R + h * h) / 3.2f;
    for (float sd : {1.f, -1.f}) {
      const V3 a = P(-L * sd, R * sd, ye), c = P(L * sd, R * sd, ye), d = P((L - in) * sd, 0, ye + h), e = P(-(L - in) * sd, 0, ye + h);
      b.quad(a, c, d, e, {0, vl}, {ul, vl}, {ul - in / 3.2f, 0}, {in / 3.2f, 0});
      if (hip) {
        const V3 f = P(L * sd, R * sd, ye), g = P(L * sd, -R * sd, ye), t = P((L - in) * sd, 0, ye + h);
        b.tri(f, g, t, {0, vl}, {R * 2 / 3.2f, vl}, {R / 3.2f, 0});
      }
    }
    if (lod < 2) {  // cara inferior del alero y canto
      b.mat = tex(T_PLASTER, rgb(246, 244, 238));
      for (float sd : {1.f, -1.f}) {
        b.quad(P(-L * sd, R * sd, ye - .16f), P(L * sd, R * sd, ye - .16f), P(L * sd, R * sd, ye), P(-L * sd, R * sd, ye));
        if (hip)
          b.quad(P(L * sd, R * sd, ye - .16f), P(-L * sd, R * sd, ye - .16f), P(-L * sd, (run - .02f) * sd, y - .16f), P(L * sd, (run - .02f) * sd, y - .16f));
        else  // faldon visto desde abajo
          b.quad(P(L * sd, R * sd, ye - .16f), P(-L * sd, R * sd, ye - .16f), P(-L * sd, 0, ye + h - .16f), P(L * sd, 0, ye + h - .16f));
      }
    }
    if (!hip) {
      for (float sd : {1.f, -1.f}) {
        const V3 a = P(len * sd, run * sd, y), c = P(len * sd, -run * sd, y), t = P(len * sd, 0, y + run * slope);
        b.mat = st.wall;
        b.tri(a, c, t, {0, 0}, {run * 2 / 2.4f, 0}, {run / 2.4f, -run * slope / 2.4f});
        if (lod < 2) {
          b.mat = tex(T_PLASTER, rgb(246, 244, 238));
          const V3 e0 = P(L * sd, R * sd, ye), e1 = P(L * sd, 0, ye + h), e2 = P(L * sd, -R * sd, ye), dn{0, .2f, 0};
          b.quad(e0 - dn, e1 - dn, e1, e0);
          b.quad(e1 - dn, e2 - dn, e2, e1);
          b.quad(e1 - dn, e0 - dn, e0, e1);  // se ve tambien por debajo
          b.quad(e2 - dn, e1 - dn, e1, e2);
        }
      }
    }
  }
  void sign(int f, float x0, float z0, float x1, float z1, float xm, float y, float w, float h, float d, int id) {
    Fac q = face(f, x0, z0, x1, z1, 0);
    b.mat = signMat(id);
    const float r = (float)(id % 16);
    q.rect(xm - w / 2, y, xm + w / 2, y + h, d, {.004f, (r + .03f) / 16}, {.996f, (r + .97f) / 16});
    if (lod == 0 && d > .1f) {
      b.mat = flat(kDark);
      q.slab(xm - w / 2, y - .03f, xm + w / 2, y + h + .03f, 0, d - .01f, true, true);
    }
  }
  // Rotulo vertical perpendicular a la fachada, visible por los dos lados.
  void blade(float x, float z, float y, float h, int id) {
    b.mat = signMat(id);
    const float w = h / 9, a = ((id % 16) + .03f) / 16, c = ((id % 16) + .97f) / 16;
    for (float sd : {1.f, -1.f}) {
      const V3 p{x + sd * .12f, y, z}, u{0, 0, -sd};
      const V3 l = p + V3{0, 0, sd > 0 ? w + .25f : .25f};
      b.quad(l, l + u * w, l + u * w + V3{0, h, 0}, l + V3{0, h, 0}, {.996f, a}, {.996f, c}, {.004f, c}, {.004f, a});
    }
    b.mat = flat(kDark);
    b.box({x, y + h / 2, z + .25f + w / 2}, {.2f, h + .1f, w + .08f}, 0, Builder::SKIP_PX | Builder::SKIP_NX);
  }
  void plinth(float x0, float z0, float x1, float z1) {
    b.mat = tex(T_CONCRETE, rgb(214, 206, 196));
    for (int f = 0; f < 4; ++f) {
      Fac q = face(f, x0, z0, x1, z1, 0);
      q.wall(0, -s.plinth, f & 1 ? z1 - z0 : x1 - x0, .02f, .03f, 3);
    }
  }
};

void urban(Ctx& c) {  // deco, ladrillo, oficinas, hotel, comercio
  const CitySpec& s = c.s;
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd;
  const uint16_t wc = kWall[r.i(12)], ac = kAcc[r.i(8)];
  int F = std::max(0, s.floors - 1), par = 0, stuff = 1 + r.i(3);
  float ph = .9f;
  t.trim = tex(T_PLASTER, ac);
  t.acc = tex(T_PLASTER, kAcc[(r.i(7) + 1) % 8]);
  t.wall = tex(T_PLASTER, wc);
  t.awn = (uint8_t)r.i(3);
  t.signId = 17 + r.i(14);
  t.win = (uint8_t)(r.i(3) ? 1 + r.i(5) : 0);
  t.ww = r.r(.42f, .74f);
  t.wh = r.r(1.35f, 1.95f);
  t.sill = r.r(.6f, 1.f);
  t.bw = r.r(2.7f, 4.f);
  t.fh = r.r(3.0f, 3.3f);
  t.gh = r.r(4.0f, 4.6f);
  t.rail = (uint8_t)r.i(3);
  t.ac = r.f() < .5f;
  switch (s.kind) {
    case CityKind::Deco:
      t.lintel = r.f() < .6f ? 2 : 0;
      t.balcony = (uint8_t)(r.f() < .7f ? 1 + r.i(5) : 0);
      t.rail = r.f() < .7f ? 0 : 1;
      t.course = (uint8_t)r.i(3);
      t.pil = r.f() < .25f ? 2 : 0;
      t.band = r.f() < .5f;
      par = r.f() < .55f ? 2 : 0;
      ph = r.r(.7f, 1.5f);
      break;
    case CityKind::Brick:
      t.wall = r.f() < .75f ? tex(T_BRICK, kBrick[r.i(4)]) : tex(T_PLASTER, wc);
      t.trim = tex(T_CONCRETE, r.f() < .5f ? 0xFFFF : rgb(214, 206, 196));
      t.lintel = r.f() < .7f ? 1 : 0;
      t.ww = r.r(.36f, .56f);
      t.wh = r.r(1.5f, 2.f);
      t.balcony = (uint8_t)(r.f() < .35f ? 1 + r.i(5) : 0);
      t.rail = 1;
      t.course = r.f() < .3f ? 2 : 0;
      t.pil = r.f() < .35f ? 1 + r.i(2) : 0;
      par = r.f() < .7f ? 1 : 0;
      stuff += 1;
      break;
    case CityKind::Office:
      t.wall = r.f() < .5f ? tex(T_CONCRETE, rgb(236, 232, 224)) : tex(T_PLASTER, kWall[r.i(4) + 5]);
      t.trim = tex(T_CONCRETE);
      t.mode = r.f() < .35f ? WM_RIBBON : r.f() < .4f ? WM_CURTAIN : r.f() < .45f ? WM_PIERS : WM_PUNCH;
      t.ww = r.r(.7f, .86f);
      t.sill = .75f;
      t.wh = 1.9f;
      t.fh = 3.4f;
      t.pil = (uint8_t)r.i(3);
      t.ground = r.f() < .6f ? GF_GLASS : GF_LOBBY;
      t.sillSlab = 0;
      t.band = r.f() < .3f;
      ph = 1.1f;
      stuff += 2;
      break;
    case CityKind::Hotel:
      t.balcony = (uint8_t)(r.f() < .7f ? 4 : 3);
      t.rail = (uint8_t)r.i(3);
      t.mode = s.floors > 7 && r.f() < .4f ? WM_SLABS : WM_PUNCH;
      t.ground = r.f() < .5f ? GF_ARCADE : GF_GLASS;
      t.lintel = 0;
      t.ww = .66f;
      t.wh = 1.9f;
      t.sill = .55f;
      t.signId = r.f() < .5f ? 15 : 16;
      par = r.i(3);
      break;
    default:  // comercio de barrio
      t.ground = GF_SHOPS;
      t.gh = r.r(4.2f, 5.2f);
      par = r.f() < .5f ? 2 : 0;
      ph = r.r(.8f, 1.6f);
      if (r.f() < .35f) t.wall = tex(T_BRICK, kBrick[r.i(4)]);
      if (r.f() < .3f) t.wall = tex(T_SIDING, kSide[r.i(8)]);
      break;
  }
  if (s.shop >= 0) {
    t.signId = std::min(14, s.shop);
    if (s.shop != 0) t.ground = GF_SHOPS;
  }
  c.plinth(-hw, -hd, hw, hd);
  const float H = t.gh + F * t.fh;
  // Composicion: bloque, retranqueo superior, en L, patio delantero o cuerpo bajo.
  const int comp = s.kind == CityKind::Shop ? 0 : r.i(5);
  if (comp == 1 && F >= 3 && s.depth >= 4) {  // atico retranqueado
    const int up = 1 + (F > 5), lo = F - up;
    const float y = t.gh + lo * t.fh, in = r.r(1.5f, 2.6f);
    c.mass(-hw, -hd, hw, hd, 0, lo, true);
    c.parapet(-hw, -hd, hw, hd, y, .8f, par);
    const Style keep = t;
    t.balcony = 0;
    t.band = 0;
    c.mass(-hw + in, -hd + .3f, hw - in, hd - in, y, up, false);
    t = keep;
    c.parapet(-hw + in, -hd + .3f, hw - in, hd - in, y + up * t.fh, .5f, 0);
    c.roofStuff(-hw + in, -hd + .3f, hw - in, hd - in, y + up * t.fh, stuff);
  } else if (comp == 2 && s.bays >= 5 && F >= 2) {  // cuerpos de distinta altura
    const int lo = std::max(1, F - 1 - r.i(3));
    const float xm = (r.f() < .5f ? -1 : 1) * hw * r.r(.05f, .4f);
    const bool left = r.f() < .5f;
    const float a0 = left ? -hw : xm, a1 = left ? xm : hw, b0 = left ? xm : -hw, b1 = left ? hw : xm, y = t.gh + lo * t.fh;
    c.mass(a0, -hd, a1, hd, 0, F, true, left ? 13 : 7);
    c.mass(b0, -hd, b1, hd - .4f, 0, lo, true, left ? 7 : 13);
    t.balcony = 0;
    // costado visto del cuerpo alto
    const WinMode wm = t.mode;
    t.mode = WM_BLANK;
    if (F > lo) c.mass(a0, -hd, a1, hd, y, F - lo, false, left ? 2 : 8);
    t.mode = wm;
    c.b.mat = t.wall;
    if (!c.lod) {
      Fac q = c.face(left ? 1 : 3, a0, hd - .4f, a1, hd, 0);
      q.wall(0, 0, .4f, y);
    }
    c.parapet(a0, -hd, a1, hd, H, ph, par);
    c.parapet(b0, -hd, b1, hd - .4f, y, .8f, 0);
    c.roofStuff(a0, -hd, a1, hd, H, stuff);
  } else if (comp == 3 && s.bays >= 5 && F >= 2 && s.depth >= 4) {  // en U: patio de entrada
    const float e = hw * r.r(.3f, .42f), in = r.r(2.f, 3.4f);
    c.mass(-hw, -hd, -e, hd, 0, F, true);
    c.mass(e, -hd, hw, hd, 0, F, true);
    t.signId = t.signId;
    c.mass(-e, -hd, e, hd - in, 0, F, true, 5);
    c.parapet(-hw, -hd, hw, hd - in, H, ph, 0);
    c.parapet(-hw, hd - in - .25f, -e, hd, H, ph, 0);
    c.parapet(e, hd - in - .25f, hw, hd, H, ph, 0);
    c.roofStuff(-hw, -hd, hw, hd - in, H, stuff);
  } else {
    c.mass(-hw, -hd, hw, hd, 0, F, true);
    const bool pit = s.kind != CityKind::Office && s.floors <= 4 && r.f() < .22f;
    if (pit)
      c.pitched(-hw, -hd, hw, hd, H, .42f, s.depth > s.bays, r.f() < .7f, tex(T_TILES, kTile[r.i(4)]));
    else {
      c.parapet(-hw, -hd, hw, hd, H, ph, par);
      c.roofStuff(-hw, -hd, hw, hd, H, stuff);
    }
  }
  // Rotulos
  const bool shops = t.ground == GF_SHOPS;
  if (s.kind == CityKind::Hotel || (s.kind == CityKind::Deco && F >= 3 && r.f() < .45f)) {
    const float h = std::min(7.5f, F * t.fh * .75f);
    if (h > 3) c.blade((r.f() < .5f ? -1 : 1) * hw * .5f, hd, t.gh + .4f, h, s.kind == CityKind::Hotel ? t.signId : r.f() < .5f ? 25 + r.i(2) : t.signId);
  }
  if (s.shop >= 0 || shops || s.kind == CityKind::Shop) {
    const float w = std::min(hw * 1.7f, s.kind == CityKind::Shop || s.shop > 0 ? 7.f : 4.6f);
    c.sign(0, -hw, -hd, hw, hd, hw, t.gh - .62f, w, w / 9.5f, comp == 2 ? .22f : .2f, t.signId);
    if (hw > 7.5f && s.shop < 0 && comp != 3)
      for (float x : {hw * .4f, hw * 1.6f}) c.sign(0, -hw, -hd, hw, hd, x, t.gh - .55f, 3.4f, .38f, .2f, 17 + (t.signId + (int)x) % 14);
  }
  if (s.kind == CityKind::Hotel && s.floors >= 5) c.sign(0, -hw, -hd, hw, hd, hw, H + .3f, std::min(hw * 1.5f, 10.f), 1.1f, .1f, t.signId);
}

void tower(Ctx& c) {
  const CitySpec& s = c.s;
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd;
  const bool homes = r.f() < .3f;
  t.wall = r.f() < .5f ? tex(T_CONCRETE, rgb(240, 236, 228)) : tex(T_PLASTER, kWall[r.i(12)]);
  t.trim = r.f() < .5f ? tex(T_CONCRETE) : tex(T_PLASTER, kAcc[r.i(8)]);
  t.acc = tex(T_PLASTER, kAcc[r.i(8)]);
  t.fh = homes ? 3.1f : 3.6f;
  t.gh = 4.8f;
  t.mode = homes ? WM_SLABS : (WinMode[]){WM_CURTAIN, WM_CURTAIN, WM_PIERS, WM_RIBBON}[r.i(4)];
  t.ground = GF_GLASS;
  t.rail = (uint8_t)r.i(2);
  t.pil = (uint8_t)r.i(3);
  t.course = (uint8_t)r.i(4);
  t.band = r.f() < .35f;
  t.signId = 17 + r.i(14);
  c.plinth(-hw, -hd, hw, hd);
  const int F = std::max(4, s.floors), pod = 1 + r.i(3), tiers = F > 12 ? 2 + r.i(2) : 1 + r.i(2);
  const Style main = t;
  if (homes || r.f() < .5f) t.mode = WM_RIBBON;
  c.mass(-hw, -hd, hw, hd, 0, pod - 1, true);
  float y = t.gh + (pod - 1) * t.fh;
  t = main;
  c.parapet(-hw, -hd, hw, hd, y, 1.f, 0);
  float x0 = -hw + r.r(.8f, 2.4f), x1 = hw - r.r(.8f, 2.4f), z0 = -hd + r.r(.6f, 1.8f), z1 = hd - r.r(1.f, 2.4f);
  int left = F - pod;
  for (int i = 0; i < tiers; ++i) {
    const int n = i == tiers - 1 ? left : std::max(2, (int)(left * r.r(.45f, .7f)));
    c.mass(x0, z0, x1, z1, y, n, false);
    y += n * t.fh;
    left -= n;
    c.parapet(x0, z0, x1, z1, y, i == tiers - 1 ? 1.6f : .8f, i == tiers - 1 && r.f() < .5f ? 1 : 0);
    if (left <= 0) break;
    const float q = r.r(.8f, 2.2f);
    if (x1 - x0 > 9) x0 += q * r.r(.3f, 1), x1 -= q;
    if (z1 - z0 > 9) z0 += q * .5f, z1 -= q;
  }
  c.roofStuff(x0, z0, x1, z1, y, 3);
  const V3 m{(x0 + x1) / 2, y, (z0 + z1) / 2};
  const int crown = r.i(4);
  if (crown == 0) {  // aguja
    c.b.mat = flat(rgb(200, 204, 208));
    c.b.tube(m, m + V3{0, 13, 0}, .5f, .06f, c.lod ? 4 : 6, false, false);
  } else if (crown == 1) {  // caja de instalaciones con luz
    c.b.mat = t.wall;
    c.b.box(m + V3{0, 2.f, 0}, {(x1 - x0) * .6f, 4.f, (z1 - z0) * .6f}, 2.4f, Builder::SKIP_NY);
    Mat g;
    g.color = rgb(120, 220, 230);
    g.unlit = true;
    g.em = EM_NIGHT;
    c.b.mat = g;
    c.b.box(m + V3{0, 4.15f, 0}, {(x1 - x0) * .62f, .3f, (z1 - z0) * .62f});
  } else if (crown == 2) {  // coronacion inclinada
    c.b.mat = t.trim;
    const float a = x0 + .4f, e = x1 - .4f, f = z0 + .4f, g = z1 - .4f, h = 5;
    c.b.quad({a, y, g}, {e, y, g}, {e, y + h, f}, {a, y + h, f});
    c.b.quad({e, y, f}, {a, y, f}, {a, y + h, f}, {e, y + h, f});
    c.b.tri({e, y, g}, {e, y, f}, {e, y + h, f});
    c.b.tri({a, y, f}, {a, y, g}, {a, y + h, f});
  }
  c.sign(0, -hw, -hd, hw, hd, hw, 3.6f, 5.f, .55f, .2f, s.shop >= 0 ? s.shop : t.signId);
}

void house(Ctx& c) {
  const CitySpec& s = c.s;
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd;
  const float k = r.f();
  t.wall = k < .55f ? tex(T_SIDING, kSide[r.i(8)]) : k < .85f ? tex(T_PLASTER, kWall[r.i(12)]) : tex(T_BRICK, kBrick[r.i(4)]);
  t.trim = tex(T_PLASTER, rgb(246, 244, 238));
  t.acc = tex(T_PLASTER, kAcc[r.i(8)]);
  t.fh = r.r(2.75f, 3.f);
  t.gh = 0;
  t.bw = r.r(2.4f, 3.4f);
  t.ww = r.r(.36f, .56f);
  t.wh = r.r(1.15f, 1.5f);
  t.sill = .95f;
  t.rec = .08f;
  t.lintel = r.f() < .5f ? 1 : 0;
  t.win = (uint8_t)(1 + r.i(5));
  const Mat roof = tex(T_TILES, kTile[r.i(4)]);
  const float slope = r.r(.4f, .75f), porch = r.f() < .7f ? r.r(1.4f, 2.f) : 0.f;
  const bool hip = r.f() < .4f, garage = s.bays >= 4 && r.f() < .65f;
  const int F = std::min(2, std::max(1, s.floors)), side = r.f() < .5f ? 1 : -1;
  const float zf = hd - porch - .3f;                                       // fachada principal
  const float gx = garage ? (side > 0 ? hw - 3.3f : -hw + 3.3f) : hw * side;  // separa el garaje
  const float x0 = side > 0 ? -hw + .3f : (garage ? gx : -hw + .3f), x1 = side > 0 ? (garage ? gx : hw - .3f) : hw - .3f;
  c.plinth(x0, -hd + .3f, x1, zf);
  c.mass(x0, -hd + .3f, x1, zf, 0, F, false);
  const int axis = (zf + hd) > (x1 - x0) ? 1 : 0;
  c.pitched(x0, -hd + .3f, x1, zf, F * t.fh, slope, axis, hip, roof);
  const float xc = (x0 + x1) / 2;
  {
    Fac q = c.face(0, x0, -hd, x1, zf, 0);
    if (c.lod == 0) {  // puerta sobre la ventana central
      const float w = x1 - x0, m = w / 2;
      Builder& b = c.b;
      b.mat = t.trim;
      q.slab(m - .75f, 0, m + .75f, 2.45f, 0, .06f, true, false);
      b.mat = tex(T_DOOR, r.f() < .5f ? 0xFFFF : rgb(150, 190, 200));
      q.rect(m - .5f, .05f, m + .5f, 2.25f, .08f, {0, 0}, {1, 1});
    }
  }
  if (garage) {
    const float a = side > 0 ? gx : -hw + .1f, e = side > 0 ? hw - .1f : gx, z1 = hd - r.r(.3f, 1.8f), z0 = std::max(-hd + 1.f, z1 - 6.2f), h = 2.7f;
    const Style keep = t;
    t.mode = WM_BLANK;
    t.fh = h;
    c.plinth(a, z0, e, z1);
    c.mass(a, z0, e, z1, 0, 1, false, side > 0 ? 7 : 13);
    c.pitched(a, z0, e, z1, h, slope * .6f, 1, r.f() < .3f, roof);
    t = keep;
    if (!c.lod) {
      Fac q = c.face(0, a, z0, e, z1, 0);
      c.b.mat = tex(T_GARAGE);
      q.rect(.35f, .02f, e - a - .35f, 2.25f, .03f, {0, 0}, {1, 1});
    }
  }
  if (porch > 0) {
    Builder& b = c.b;
    const float w = std::min(x1 - x0, r.f() < .5f ? 3.6f : 99.f), a = xc - w / 2, e = xc + w / 2;
    b.mat = tex(T_WOOD);
    b.box({xc, .12f - s.plinth / 2, zf + porch / 2}, {w, .24f + s.plinth, porch}, 1.6f, Builder::SKIP_NZ | Builder::SKIP_NY);
    b.mat = roof;
    b.quad({a - .2f, 2.5f, zf + porch + .25f}, {e + .2f, 2.5f, zf + porch + .25f}, {e + .2f, 2.95f, zf}, {a - .2f, 2.95f, zf}, {0, .7f}, {w / 3.2f, .7f}, {w / 3.2f, 0}, {0, 0});
    if (c.lod < 2) {
      b.mat = t.trim;
      b.quad({e + .2f, 2.5f, zf + porch + .25f}, {a - .2f, 2.5f, zf + porch + .25f}, {a - .2f, 2.9f, zf}, {e + .2f, 2.9f, zf});
      const int n = w > 5 ? 4 : 2;
      for (int i = 0; i < n; ++i) b.box({mix(a + .12f, e - .12f, i / (n - 1.f)), 1.35f, zf + porch - .1f}, {.14f, 2.4f, .14f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
      b.mat = tex(T_CONCRETE);
      b.box({xc, .0f - s.plinth / 2, zf + porch + .2f}, {1.4f, .16f + s.plinth, .4f}, 0, Builder::SKIP_NY);
    }
  }
  if (c.lod < 2 && r.f() < .6f) {  // chimenea
    c.b.mat = tex(T_BRICK, kBrick[r.i(4)]);
    const float h = F * t.fh + (std::min(x1 - x0, zf + hd) / 2) * slope + .7f;
    c.b.box({x0 + (x1 - x0) * .22f, h - 1.1f, -hd * .35f}, {.8f, 2.4f, .7f}, 2.4f, Builder::SKIP_NY);
  }
}

void villa(Ctx& c) {
  const CitySpec& s = c.s;
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd;
  t.wall = r.f() < .75f ? tex(T_PLASTER, kWall[(int[]){0, 3, 8, 6}[r.i(4)]]) : tex(T_CONCRETE, rgb(236, 232, 224));
  t.trim = tex(T_PLASTER, rgb(246, 244, 238));
  t.acc = r.f() < .6f ? tex(T_WOOD) : tex(T_CONCRETE);
  t.fh = 3.2f;
  t.gh = 0;
  t.bw = r.r(3.6f, 5.f);
  t.ww = r.r(.66f, .84f);
  t.wh = 2.2f;
  t.sill = .3f;
  t.sillSlab = 0;
  t.win = (uint8_t)(1 + r.i(5));
  const int F = std::max(1, std::min(3, s.floors));
  const float sd = r.f() < .5f ? 1.f : -1.f, off = hw * r.r(.12f, .4f), zc = r.r(.8f, 2.f);
  c.plinth(-hw, -hd, hw, hd - zc);
  c.mass(-hw, -hd, hw, hd - zc, 0, 1, false);
  auto slab = [&](float x0, float z0, float x1, float z1, float y, float ov) {
    c.b.mat = t.trim;
    c.b.box({(x0 + x1) / 2, y + .16f, (z0 + z1) / 2}, {x1 - x0 + ov * 2, .32f, z1 - z0 + ov * 2}, 0, c.lod ? (unsigned)Builder::SKIP_NY : 0u);
  };
  slab(-hw, -hd, hw, hd - zc, t.fh, .35f);
  if (F > 1) {  // cuerpo superior desplazado: vuela sobre la entrada
    const float x0 = sd > 0 ? -hw + off * 1.6f : -hw, x1 = sd > 0 ? hw : hw - off * 1.6f, z0 = -hd + r.r(0, 2), z1 = hd;
    c.mass(x0, z0, x1, z1, t.fh + .32f, F - 1, false);
    slab(x0, z0, x1, z1, t.fh * F + .32f, r.r(.2f, .7f));
    c.b.mat = t.trim;
    c.b.quad({x0, t.fh + .32f, z0}, {x1, t.fh + .32f, z0}, {x1, t.fh + .32f, z1}, {x0, t.fh + .32f, z1});
    if (c.lod < 2) {
      for (float x : {x0 + .5f, x1 - .5f}) c.b.box({x, t.fh / 2 + .1f, z1 - .4f}, {.28f, t.fh + .3f, .28f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
      Mat g = glassMat();
      g.twoSided = true;
      c.b.mat = g;  // terraza sobre el cuerpo bajo
      const float a = sd > 0 ? -hw : x1, e = sd > 0 ? x0 : hw;
      c.b.quad({a, t.fh + .32f, hd - zc + .2f}, {e, t.fh + .32f, hd - zc + .2f}, {e, t.fh + 1.3f, hd - zc + .2f}, {a, t.fh + 1.3f, hd - zc + .2f});
    }
  }
  if (c.lod == 0) {
    Fac q = c.face(0, -hw, -hd, hw, hd - zc, 0);
    c.b.mat = t.acc;
    q.slab(hw - 1.6f, 0, hw + 1.6f, 3.f, 0, .12f, true, false);
    c.b.mat = tex(T_DOOR);
    q.rect(hw - .6f, .05f, hw + .6f, 2.4f, .14f, {0, 0}, {1, 1});
  }
}

void warehouse(Ctx& c) {
  const CitySpec& s = c.s;
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd, H = r.r(6.f, 8.5f) + s.floors * .8f;
  const bool brick = r.f() < .28f;
  t.wall = brick ? tex(T_BRICK, kBrick[r.i(4)]) : tex(T_METAL, kMetal[r.i(5)]);
  t.trim = tex(T_CONCRETE);
  t.acc = tex(T_METAL, kMetal[r.i(5)]);
  t.fh = H;
  t.gh = 0;
  t.mode = WM_BLANK;
  c.plinth(-hw, -hd, hw, hd);
  c.mass(-hw, -hd, hw, hd, 0, 1, false);
  const int roof = r.i(3);
  Builder& b = c.b;
  if (roof == 0) {
    c.pitched(-hw, -hd, hw, hd, H, .2f, hd > hw, false, tex(T_METAL, rgb(214, 216, 220)));
  } else if (roof == 1) {  // dientes de sierra
    const int n = std::max(2, (int)(hd * 2 / 7));
    for (int i = 0; i < n; ++i) {
      const float z0 = -hd + 2 * hd * i / n, z1 = -hd + 2 * hd * (i + 1) / n, h = 2.2f;
      b.mat = tex(T_METAL, rgb(214, 216, 220));
      b.quad({-hw, H, z1}, {hw, H, z1}, {hw, H + h, z0 + .4f}, {-hw, H + h, z0 + .4f}, {0, 2}, {hw / 2, 2}, {hw / 2, 0}, {0, 0});
      b.mat = tex(T_WINB, rgb(210, 214, 210));
      b.quad({hw, H, z0}, {-hw, H, z0}, {-hw, H + h, z0 + .4f}, {hw, H + h, z0 + .4f}, {0, .25f}, {hw / 6, .25f}, {hw / 6, 0}, {0, 0});
      b.mat = t.wall;
      b.tri({hw, H, z1}, {hw, H, z0}, {hw, H + h, z0 + .4f}, {0, 0}, {2, 0}, {2, -1});
      b.tri({-hw, H, z0}, {-hw, H, z1}, {-hw, H + h, z0 + .4f}, {0, 0}, {2, 0}, {0, -1});
    }
  } else {
    c.parapet(-hw, -hd, hw, hd, H, 1.f, 0);
    c.roofStuff(-hw, -hd, hw, hd, H, 4);
  }
  if (!c.lod) {
    for (int f : {0, 1, 3}) {
      Fac q = c.face(f, -hw, -hd, hw, hd, 0);
      const float w = (f ? hd : hw) * 2;
      b.mat = t.trim;
      q.slab(0, 0, w, 1.f, 0, .08f, false, false);
      const int n = std::max(1, (int)(w / 6.5f));
      for (int i = 0; i < n; ++i) {
        const float m = w * (i + .5f) / n;
        const bool gate = f == 0 || (i % 2 == 0 && r.f() < .5f);
        if (gate) {
          const float gw = f == 0 && i == n / 2 ? 2.3f : 1.7f, gh = f == 0 && i == n / 2 ? 4.4f : 3.6f;
          b.mat = t.trim;
          q.slab(m - gw - .25f, 0, m + gw + .25f, gh + .3f, 0, .14f, true, false);
          b.mat = tex(T_GARAGE, kMetal[(i + f) % 5]);
          q.rect(m - gw, .02f, m + gw, gh, .16f, {0, 0}, {1, 1});
          b.mat = t.acc;
          q.slab(m - gw - .5f, gh + .5f, m + gw + .5f, gh + .7f, 0, 1.5f);
        }
        b.mat = tex(T_WINC);
        q.rect(m - 2.2f, H - 2.1f, m + 2.2f, H - .8f, .04f, {0, .1f}, {.5f, .45f});
      }
    }
  }
  c.sign(0, -hw, -hd, hw, hd, hw, 4.95f + (H > 8 ? .5f : 0), std::min(hw * 1.5f, 9.f), .95f, .3f, s.shop >= 0 ? std::min(14, s.shop) : 31 - (int)(s.seed % 2));
}

void gas(Ctx& c) {  // gasolinera: tienda al fondo y marquesina delante
  Style& t = c.st;
  Rng& r = c.r;
  const float hw = c.hw, hd = c.hd, zs = -hd + 5.5f, top = 5.2f;
  t.wall = tex(T_PLASTER, rgb(250, 244, 230));
  t.trim = tex(T_PLASTER, kAcc[r.i(2) + 0]);
  t.acc = tex(T_PLASTER, rgb(214, 70, 60));
  t.gh = 4.f;
  t.ground = GF_SHOPS;
  c.plinth(-hw, -hd, hw, zs);
  c.mass(-hw, -hd, hw, zs, 0, 0, true);
  c.parapet(-hw, -hd, hw, zs, t.gh, .7f, 0);
  c.sign(0, -hw, -hd, hw, zs, hw, 3.42f, 5, .52f, .2f, 14);
  Builder& b = c.b;
  const float zc = (zs + hd) / 2 + 1.2f, dz = (hd - zs) / 2 - .6f;
  b.mat = t.wall;
  b.box({0, top + .4f, zc}, {hw * 1.9f, .8f, dz * 2}, 2.4f);
  b.mat = t.acc;
  b.box({0, top + .4f, zc}, {hw * 1.9f + .06f, .3f, dz * 2 + .06f}, 0, Builder::SKIP_PY | Builder::SKIP_NY);
  Mat l;
  l.color = rgb(255, 246, 220);
  l.unlit = true;
  l.em = EM_NIGHT;
  b.mat = l;
  for (float x : {-hw * .5f, hw * .5f}) b.quad({x - 1.2f, top - .02f, zc - .4f}, {x + 1.2f, top - .02f, zc - .4f}, {x + 1.2f, top - .02f, zc + .4f}, {x - 1.2f, top - .02f, zc + .4f});
  c.sign(0, -hw * .95f, zc - dz, hw * .95f, zc + dz, hw * .95f, top + .12f, 4.4f, .56f, .06f, 14);
  for (float x : {-hw * .5f, hw * .5f}) {
    b.mat = flat(rgb(226, 226, 222));
    b.box({x, top / 2, zc}, {.4f, top, .4f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
    b.mat = tex(T_CONCRETE);
    b.box({x, .08f, zc}, {1.2f, .2f, 4.4f}, 0, Builder::SKIP_NY);
    if (c.lod == 0)
      for (float z : {-1.4f, 1.4f}) {
        b.mat = t.acc;
        b.box({x, .95f, zc + z}, {.55f, 1.6f, .8f}, 0, Builder::SKIP_NY);
        b.mat = flat(rgb(60, 66, 72));
        for (float sd : {-1.f, 1.f}) b.box({x + sd * .285f, 1.3f, zc + z}, {.02f, .5f, .5f});
      }
  }
}

void landmark(Ctx& c) {  // torre del reloj
  Style& t = c.st;
  const float hw = c.hw, hd = c.hd;
  t.wall = tex(T_BRICK);
  t.trim = tex(T_CONCRETE, rgb(214, 206, 196));
  t.acc = tex(T_PLASTER, kAcc[0]);
  t.ground = GF_ARCADE;
  t.ww = .4f;
  c.plinth(-hw, -hd, hw, hd);
  c.mass(-hw, -hd, hw, hd, 0, 1, true);
  float y = t.gh + t.fh;
  c.parapet(-hw, -hd, hw, hd, y, .9f, 1);
  const float q = std::min(hw, hd) * .45f;
  c.mass(-q, -q, q, q, y, 6, false);
  y += 6 * t.fh;
  c.parapet(-q, -q, q, q, y, .8f, 1);
  c.pitched(-q, -q, q, q, y + .8f, 1.6f, 0, true, tex(T_TILES, kTile[2]));
}
}  // namespace

Model buildCity(const CitySpec& s, int lod, const PhotoFrame* pf, std::vector<CityBox>* boxes) {
  Builder b;
  Ctx c{b, s, lod, pf, Rng(s.seed), {}, s.bays * kCityBay / 2, s.depth * kCityBay / 2, boxes};
  switch (s.kind) {
    case CityKind::Tower: tower(c); break;
    case CityKind::House: house(c); break;
    case CityKind::Villa: villa(c); break;
    case CityKind::Warehouse: warehouse(c); break;
    case CityKind::Gas: gas(c); break;
    case CityKind::Landmark: landmark(c); break;
    default: urban(c);
  }
  return b.finish(24);
}
PhotoFrame photoFrame(const Model& m) {
  PhotoFrame f{1e9f, -1e9f, 1e9f, -1e9f, 0, {}, -1};
  for (auto& p : m.parts)
    for (auto& v : p.v) {
      f.x0 = fminf(f.x0, v.p.x);
      f.x1 = fmaxf(f.x1, v.p.x);
      f.z0 = fminf(f.z0, v.p.z);
      f.z1 = fmaxf(f.z1, v.p.z);
      f.y1 = fmaxf(f.y1, v.p.y);
    }
  return f;
}
}  // namespace gp4
