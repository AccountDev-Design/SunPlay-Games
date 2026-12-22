// Edificios por componentes: cada vano combina muro, hueco, ventana, alfeizar, balcon...
#include "gp4/models.h"
namespace gp4 {
namespace {
constexpr float BAY = 3.2f, FLOOR = 3.1f, GROUND = 4.2f;
// Sistema de coordenadas de fachada: o = esquina inferior izquierda vista desde fuera.
struct Face {
  V3 o, u, n;
};
struct Fac {
  Builder& b;
  Face f;
  V3 at(float x, float y, float d = 0) const { return f.o + f.u * x + V3{0, y, 0} + f.n * d; }
  void rect(float x0, float y0, float x1, float y1, float d, V2 a, V2 c) {
    b.quad(at(x0, y0, d), at(x1, y0, d), at(x1, y1, d), at(x0, y1, d), {a.u, c.v}, {c.u, c.v}, {c.u, a.v},
           {a.u, a.v});
  }
  void wall(float x0, float y0, float x1, float y1, float d = 0, float m = 2.4f) {
    rect(x0, y0, x1, y1, d, {x0 / m, -y1 / m}, {x1 / m, -y0 / m});
  }
  // Prisma saliente (cornisas, alfeizares, losas): frente, arriba, abajo y lados.
  void slab(float x0, float y0, float x1, float y1, float d0, float d1, bool ends = true, bool under = true) {
    b.quad(at(x0, y0, d1), at(x1, y0, d1), at(x1, y1, d1), at(x0, y1, d1), {0, (y1 - y0) / 2},
           {(x1 - x0) / 2, (y1 - y0) / 2}, {(x1 - x0) / 2, 0}, {0, 0});
    b.quad(at(x0, y1, d1), at(x1, y1, d1), at(x1, y1, d0), at(x0, y1, d0));
    if (under) b.quad(at(x0, y0, d0), at(x1, y0, d0), at(x1, y0, d1), at(x0, y0, d1));
    if (ends) {
      b.quad(at(x1, y0, d1), at(x1, y0, d0), at(x1, y1, d0), at(x1, y1, d1));
      b.quad(at(x0, y0, d0), at(x0, y0, d1), at(x0, y1, d1), at(x0, y1, d0));
    }
  }
};
V2 cell(int i, int n, V2 k) { return {((i % n) + mix(.02f, .98f, k.u)) / n, ((i / n) + mix(.02f, .98f, k.v)) / n}; }
Mat tex(Tex t, uint16_t c = 0xFFFF) {
  Mat m;
  m.tex = t;
  m.color = c;
  return m;
}
Mat flat(uint16_t c) {
  Mat m;
  m.color = c;
  return m;
}
}  // namespace
BuildingSize buildingSize(const BuildingSpec& s) {
  float fh = s.kind == BuildingKind::Tower ? 3.6f : FLOOR;
  return {s.bays * BAY, GROUND + s.floors * fh, s.depthBays * BAY};
}

Model buildBuilding(const BuildingSpec& s, int lod, const FacadeCards* cards) {
  Builder b;
  Rng r(s.seed);
  const BuildingSize Z = buildingSize(s);
  const float hw = Z.w / 2, hd = Z.d / 2;
  const float FH = s.kind == BuildingKind::Tower ? 3.6f : FLOOR;
  static const uint16_t PAL[] = {rgb(246, 226, 200), rgb(238, 196, 178), rgb(196, 222, 214),
                                 rgb(250, 240, 222), rgb(214, 206, 230), rgb(244, 214, 142)};
  static const uint16_t ACC[] = {rgb(92, 160, 156), rgb(226, 122, 104), rgb(250, 250, 246), rgb(238, 172, 92),
                                 rgb(110, 134, 176)};
  uint16_t wallC = PAL[r.i(6)], acc = ACC[r.i(5)];
  Mat wall =
      s.kind == BuildingKind::Brick ? tex(T_BRICK, r.f() < .5f ? 0xFFFF : rgb(226, 214, 208)) : tex(T_PLASTER, wallC);
  Mat trim = s.kind == BuildingKind::Brick ? tex(T_CONCRETE) : tex(T_PLASTER, acc);
  Mat rail = flat(rgb(52, 54, 58)), white = tex(T_PLASTER, rgb(246, 244, 238));
  Face F[4] = {{{-hw, 0, hd}, {1, 0, 0}, {0, 0, 1}},
               {{hw, 0, hd}, {0, 0, -1}, {1, 0, 0}},
               {{hw, 0, -hd}, {-1, 0, 0}, {0, 0, -1}},
               {{-hw, 0, -hd}, {0, 0, 1}, {-1, 0, 0}}};
  int doorBay = s.bays / 2, shopStyle = r.i(4), balcony = r.i(3), vent = r.i(1000);
  for (int fi = 0; fi < 4; ++fi) {
    Fac q{b, F[fi]};
    bool front = fi == 0, back = fi == 2;
    int nb = fi & 1 ? s.depthBays : s.bays;
    float w = nb * BAY;
    bool shops = front || (fi == 1);
    if (cards && lod >= 1) {
      Mat m;
      m.tex = cards->tex[fi];
      b.mat = m;
      q.rect(-cards->margin, 0, w + cards->margin, cards->height, 0, {.002f, .002f}, {.998f, .998f});
      continue;
    }
    if (lod >= 1) {  // media distancia: un quad por planta baja y otro por cuerpo
      b.mat = s.kind == BuildingKind::Tower   ? tex(T_CURTAIN)
              : s.kind == BuildingKind::Brick ? tex(T_FACADE_B)
                                              : tex(T_FACADE_A, wallC);
      float y0 = GROUND;
      int steps = lod == 1 ? (s.floors + 3) / 4 : 1;
      for (int k = 0; k < steps; ++k) {
        float a = s.floors * k / (float)steps, c = s.floors * (k + 1) / (float)steps;
        float m = s.kind == BuildingKind::Tower ? .75f : 1.f;
        q.rect(0, y0 + a * FH, w, y0 + c * FH, 0, {0, -c * m}, {nb * m, -a * m});
      }
      if (shops && lod == 1) {
        b.mat = tex(T_SHOP);
        for (int i = 0; i < nb; ++i)
          q.rect(i * BAY, 0, (i + 1) * BAY, GROUND, 0, cell(shopStyle + i, 2, {0, 0}),
                 cell(shopStyle + i, 2, {1, 1}));
      } else {
        b.mat = wall;
        q.wall(0, 0, w, GROUND);
      }
      if (lod == 1) {
        b.mat = trim;
        q.slab(0, GROUND - .2f, w, GROUND + .15f, 0, .18f, false, false);
      }
      continue;
    }
    // --- Planta baja ---
    for (int i = 0; i < nb; ++i) {
      float x = i * BAY;
      if (shops && !(front && i == doorBay)) {
        int k = shopStyle + i + fi;
        b.mat = trim;
        q.wall(x, 0, x + .28f, 3.6f);
        q.wall(x + BAY - .28f, 0, x + BAY, 3.6f);
        b.mat = tex(T_SHOP);
        q.rect(x + .28f, 0, x + BAY - .28f, 3.6f, -.18f, cell(k, 2, {0, 0}), cell(k, 2, {1, 1}));
        b.mat = trim;
        b.quad(q.at(x + .28f, 0, 0), q.at(x + .28f, 0, -.18f), q.at(x + .28f, 3.6f, -.18f), q.at(x + .28f, 3.6f, 0));
        b.quad(q.at(x + BAY - .28f, 0, -.18f), q.at(x + BAY - .28f, 0, 0), q.at(x + BAY - .28f, 3.6f, 0),
               q.at(x + BAY - .28f, 3.6f, -.18f));
        if ((k * 7 + vent) % 3 != 0) {
          Mat aw = flat((k & 1) ? acc : rgb(196, 70, 66));
          Mat a2 = flat(rgb(244, 240, 230));
          for (int j = 0; j < 4; ++j) {
            float x0 = x + .2f + j * (BAY - .4f) / 4, x1 = x0 + (BAY - .4f) / 4;
            b.mat = j & 1 ? a2 : aw;
            b.quad(q.at(x0, 2.62f, 1.15f), q.at(x1, 2.62f, 1.15f), q.at(x1, 3.15f, 0), q.at(x0, 3.15f, 0));
            b.quad(q.at(x0, 2.42f, 1.15f), q.at(x1, 2.42f, 1.15f), q.at(x1, 2.62f, 1.15f), q.at(x0, 2.62f, 1.15f));
            b.quad(q.at(x0, 3.13f, 0), q.at(x1, 3.13f, 0), q.at(x1, 2.60f, 1.15f), q.at(x0, 2.60f, 1.15f));
          }
        }
      } else if (front && i == doorBay) {
        b.mat = wall;
        q.wall(x, 0, x + .9f, 3.6f);
        q.wall(x + BAY - .9f, 0, x + BAY, 3.6f);
        q.wall(x + .9f, 2.7f, x + BAY - .9f, 3.6f);
        b.mat = tex(T_DOOR);
        float m = x + BAY / 2;
        q.rect(m - .7f, .3f, m, 2.7f, -.3f, {0, 0}, {1, 1});
        q.rect(m, .3f, m + .7f, 2.7f, -.3f, {1, 0}, {0, 1});
        b.mat = trim;
        for (float sx : {-.7f, .7f}) {
          V3 a = q.at(m + sx, 0, 0), c = q.at(m + sx, 0, -.3f), u{0, 2.7f, 0};
          if (sx < 0)
            b.quad(a, c, c + u, a + u);
          else
            b.quad(c, a, a + u, c + u);
        }
        b.mat = tex(T_CONCRETE);
        q.slab(x + .7f, 0, x + BAY - .7f, .15f, -.3f, .7f, true, false);
        q.slab(x + .8f, .15f, x + BAY - .8f, .3f, -.3f, .35f, true, false);
        b.mat = trim;
        q.slab(x + .5f, 2.8f, x + BAY - .5f, 3.0f, 0, 1.1f);
      } else {
        b.mat = wall;
        q.wall(x, 0, x + BAY, 3.6f);
      }
    }
    b.mat = trim;
    q.slab(0, 3.6f, w, GROUND, 0, .14f, false);
    if (front && s.kind != BuildingKind::Brick) {
      b.mat = tex(T_SIGN);
      float m = (doorBay > 1 ? 1 : 0) * BAY + BAY * .5f;
      q.rect(m - 1.5f, 3.52f, m + 1.5f, 4.27f, .2f, {0, 0}, {1, 1});
    }
    // --- Plantas ---
    if (s.kind == BuildingKind::Tower) {
      for (int k = 0; k < s.floors; k += 2) {
        int c = std::min(2, s.floors - k);
        b.mat = tex(T_CURTAIN);
        for (int i = 0; i < nb; i += 2) {
          int e = std::min(2, nb - i);
          q.rect(i * BAY, GROUND + k * FH, (i + e) * BAY, GROUND + (k + c) * FH, 0, {i * .75f, -(k + c) * .5f},
                 {(i + e) * .75f, -k * .5f});
        }
        if (k % 4 == 0 && k) {
          b.mat = trim;
          q.slab(0, GROUND + k * FH - .15f, w, GROUND + k * FH + .15f, 0, .22f, false);
        }
      }
      b.mat = trim;
      for (int i = 0; i <= nb; i += 2) {
        float x = clampf(i * BAY, .15f, w - .15f);
        q.slab(x - .15f, GROUND, x + .15f, GROUND + s.floors * FH, 0, .3f, true, false);
      }
    } else
      for (int k = 0; k < s.floors; ++k) {
        float y = GROUND + k * FH;
        if (back) {
          b.mat = wall;
          if (k == 0) q.wall(0, y, w, y + s.floors * FH);
          continue;
        }
        for (int i = 0; i < nb; ++i) {
          float x = i * BAY, x0 = x + .75f, x1 = x + BAY - .75f, y0 = y + .85f, y1 = y + 2.55f;
          bool bal = front && balcony != 2 &&
                     ((i % 2 == balcony) || (s.kind == BuildingKind::Deco && i == doorBay)) && i != 0;
          if (bal) y0 = y + .1f;
          if (s.kind == BuildingKind::Deco) {
            x0 = x + .55f;
            x1 = x + BAY - .55f;
          }
          b.mat = wall;
          q.wall(x, y, x0, y + FH);
          q.wall(x1, y, x + BAY, y + FH);
          q.wall(x0, y, x1, y0);
          q.wall(x0, y1, x1, y + FH);
          int c = r.i(16);
          b.mat = tex(T_WINDOWS);
          q.rect(x0, y0, x1, y1, -.16f, cell(c, 4, {0, 0}), cell(c, 4, {1, 1}));
          const float d = -.16f;
          b.mat = trim;
          b.quad(q.at(x0, y0, 0), q.at(x0, y0, d), q.at(x0, y1, d), q.at(x0, y1, 0));
          b.quad(q.at(x1, y0, d), q.at(x1, y0, 0), q.at(x1, y1, 0), q.at(x1, y1, d));
          b.quad(q.at(x0, y1, d), q.at(x1, y1, d), q.at(x1, y1, 0), q.at(x0, y1, 0));
          if (!bal) q.slab(x0 - .1f, y0 - .12f, x1 + .1f, y0, d, .12f, true, false);
          if (s.kind == BuildingKind::Brick) {
            b.mat = trim;
            q.slab(x0 - .1f, y1, x1 + .1f, y1 + .22f, 0, .06f, false, false);
          }
          if (bal) {
            b.mat = white;
            q.slab(x0 - .35f, y - .08f, x1 + .35f, y + .1f, 0, 1.15f);
            b.mat = s.kind == BuildingKind::Deco ? tex(T_PLASTER, acc) : rail;
            float a = x0 - .32f, e = x1 + .32f;
            if (s.kind == BuildingKind::Deco) {
              q.slab(a, y + .1f, e, y + .85f, 1.05f, 1.12f, true, false);
              b.quad(q.at(e, y + .1f, 1.05f), q.at(a, y + .1f, 1.05f), q.at(a, y + .85f, 1.05f),
                     q.at(e, y + .85f, 1.05f));
            } else {
              q.slab(a, y + 1.0f, e, y + 1.06f, 1.05f, 1.1f, false);
              for (int j = 0; j <= 6; ++j) {
                float px = mix(a, e, j / 6.f);
                q.slab(px - .02f, y + .1f, px + .02f, y + 1.f, 1.05f, 1.09f, true, false);
              }
            }
          } else if (fi == 1 && r.f() < .3f) {
            b.mat = flat(rgb(206, 206, 200));
            q.slab(x0 + .3f, y0 - .02f, x0 + 1.f, y0 + .42f, d, .34f);
          }
        }
      }
    if (s.kind == BuildingKind::Deco) {
      b.mat = white;
      for (int k = 1; k <= s.floors; k += 1)
        if (!back) q.slab(0, GROUND + k * FH - .2f, w, GROUND + k * FH - .06f, 0, .07f, false, false);
      if (front) {
        b.mat = tex(T_PLASTER, acc);
        float x = doorBay * BAY;
        for (float e : {x + .08f, x + BAY - .36f}) q.slab(e, GROUND, e + .28f, Z.h + 1.7f, -.02f, .34f);
      }
    }
  }
  // --- Cubierta: peto, casetones, climatizadoras y deposito ---
  float top = Z.h, par = lod < 2 ? .9f : .0f;
  b.mat = tex(T_ROOF);
  b.quad({-hw, top, hd}, {hw, top, hd}, {hw, top, -hd}, {-hw, top, -hd}, {0, Z.d / 5}, {Z.w / 5, Z.d / 5},
         {Z.w / 5, 0}, {0, 0});
  if (par > 0) {
    for (int fi = 0; fi < 4; ++fi) {
      Fac q{b, F[fi]};
      float w = (fi & 1 ? s.depthBays : s.bays) * BAY;
      b.mat = wall;
      if (!cards) q.wall(0, top, w, top + par);
      b.quad(q.at(w, top, -.25f), q.at(0, top, -.25f), q.at(0, top + par, -.25f), q.at(w, top + par, -.25f));
      b.mat = trim;
      if (lod == 0)
        q.slab(-.12f, top + par - .1f, w + .12f, top + par + .15f, -.28f, .16f);
      else
        b.quad(q.at(0, top + par, 0), q.at(w, top + par, 0), q.at(w, top + par, -.25f), q.at(0, top + par, -.25f));
    }
  }
  if (lod < 2) {
    Rng k(s.seed + 5);
    b.mat = wall;
    b.box({k.r(-.3f, .3f) * Z.w, top + 1.3f, -hd * .35f}, {3.f, 2.6f, 2.6f}, 2.4f, Builder::SKIP_NY);
    int n = lod == 0 ? 2 + k.i(3) : 1;
    for (int i = 0; i < n; ++i) {
      b.mat = flat(rgb(178, 180, 180));
      b.box({k.r(-.4f, .4f) * Z.w, top + .55f, k.r(0, .35f) * Z.d}, {k.r(1.2f, 2.2f), 1.1f, k.r(1.f, 1.6f)}, 0,
            Builder::SKIP_NY);
    }
    if (s.kind == BuildingKind::Brick) {
      V3 c{hw * .5f, top, -hd * .3f};
      b.mat = tex(T_BARK, rgb(224, 190, 160));
      int g = lod ? 6 : 10;
      b.tube(c + V3{0, 1.6f, 0}, c + V3{0, 4.f, 0}, 1.2f, 1.2f, g, true, false, 2);
      b.mat = flat(rgb(92, 84, 78));
      b.tube(c + V3{0, 4.f, 0}, c + V3{0, 5.f, 0}, 1.3f, .05f, g, false, false);
      if (!lod)
        for (float x : {-.8f, .8f})
          for (float z : {-.8f, .8f}) b.tube(c + V3{x, 0, z}, c + V3{x, 1.6f, z}, .08f, .08f, 4, false, false);
    }
  }
  return b.finish(24);
}

Model buildShadow(float hw, float hl, float dark) {
  // Anillo central oscuro y borde que se desvanece; UV.u lleva la oscuridad.
  Builder b;
  Mat m;
  m.shadow = true;
  b.mat = m;
  const int n = 12;
  auto ring = [&](int i, float k) {
    float a = 2 * PI * i / n, c = cosf(a), s = sinf(a), sq = 1.f / powf(powf(fabsf(c), 4) + powf(fabsf(s), 4), .25f);
    return V3{c * sq * hw * k, 0, s * sq * hl * k};
  };
  for (int i = 0; i < n; ++i) {
    V3 a = ring(i, .72f), c = ring(i + 1, .72f), d = ring(i + 1, 1.25f), e = ring(i, 1.25f);
    b.tri({0, 0, 0}, c, a, {dark, 0}, {dark, 0}, {dark, 0});
    b.quad(a, c, d, e, {dark, 0}, {dark, 0}, {0, 0}, {0, 0});
  }
  return b.finish(20);
}
Model buildPalm(uint32_t seed, int lod) {
  Builder b;
  Rng r(seed);
  float h = r.r(6.5f, 9.f), lean = r.r(-.7f, .7f);
  int n = lod == 0 ? 6 : lod == 1 ? 3 : 1, sg = lod == 0 ? 7 : lod == 1 ? 5 : 3;
  auto P = [&](float t) { return V3{lean * t * t, h * t, .3f * lean * t}; };
  b.mat = tex(T_BARK);
  for (int i = 0; i < n; ++i) {
    float a = (float)i / n, c = (float)(i + 1) / n;
    b.tube(P(a), P(c), mix(.24f, .13f, a), mix(.24f, .13f, c), sg, false, false, .8f);
  }
  int fr = lod == 0 ? 13 : lod == 1 ? 8 : 5, sn = lod == 0 ? 4 : lod == 1 ? 2 : 2;
  V3 top = P(1);
  b.mat = tex(T_LEAF, rgb(214, 236, 190));
  for (int i = 0; i < fr; ++i) {
    float a = 2 * PI * i / fr + r.r(-.15f, .15f), el = (i & 1) ? .75f : .2f, L = r.r(2.4f, 3.1f);
    V3 d{cosf(a), 0, sinf(a)}, s{-d.z, 0, d.x};
    auto Q = [&](float t) {
      return top + d * (L * t * cosf(el * .6f)) + V3{0, L * (sinf(el) * t - 1.05f * t * t) * .8f, 0};
    };
    for (int k = 0; k < sn; ++k) {
      float t0 = (float)k / sn, t1 = (float)(k + 1) / sn;
      auto W = [&](float t) { return .42f * sinf(PI * mix(.12f, 1.f, t)) + .02f; };
      for (float e : {-1.f, 1.f}) {
        V3 m0 = Q(t0), m1 = Q(t1), o0 = m0 + s * (e * W(t0)) - V3{0, W(t0) * .55f, 0},
           o1 = m1 + s * (e * W(t1)) - V3{0, W(t1) * .55f, 0};
        V2 u0{0, t0 * 2}, u1{0, t1 * 2}, v0{.5f, t0 * 2 + .3f}, v1{.5f, t1 * 2 + .3f};
        if (e > 0) {
          b.quad(m0, o0, o1, m1, u0, v0, v1, u1);
          b.quad(o0, m0, m1, o1, v0, u0, u1, v1);
        } else {
          b.quad(o0, m0, m1, o1, v0, u0, u1, v1);
          b.quad(m0, o0, o1, m1, u0, v0, v1, u1);
        }
      }
    }
  }
  return b.finish(80);
}
Model buildTree(uint32_t seed, int lod) {
  Builder b;
  Rng r(seed);
  float h = r.r(2.3f, 3.f);
  b.mat = tex(T_BARK);
  b.tube({0, 0, 0}, {0, h, 0}, .17f, .11f, lod == 0 ? 7 : 4, false, false, .8f);
  if (lod == 0)
    for (int i = 0; i < 3; ++i) {
      float a = r.r(0, 6.28f);
      b.tube({0, h - .3f, 0}, {cosf(a) * .8f, h + .8f, sinf(a) * .8f}, .07f, .03f, 4, false, false);
    }
  b.mat = tex(T_LEAF);
  int cl = lod == 0 ? 5 : lod == 1 ? 3 : 1, la = lod == 0 ? 4 : 3, lo = lod == 0 ? 8 : 6;
  for (int c = 0; c < cl; ++c) {
    V3 o = lod == 2 ? V3{0, h + 1.1f, 0} : V3{r.r(-.95f, .95f), h + r.r(.5f, 1.9f), r.r(-.95f, .95f)};
    float R = lod == 2 ? 1.9f : r.r(1.05f, 1.45f);
    std::vector<V3> g((size_t)(la + 1) * lo);
    for (int i = 0; i <= la; ++i)
      for (int j = 0; j < lo; ++j) {
        float p = PI * i / la, t = 2 * PI * j / lo, k = R * (i == 0 || i == la ? 1.f : r.r(.82f, 1.14f));
        g[i * lo + j] = o + V3{sinf(p) * cosf(t) * k, -cosf(p) * k * .82f, sinf(p) * sinf(t) * k};
      }
    for (int i = 0; i < la; ++i)
      for (int j = 0; j < lo; ++j) {
        int k = (j + 1) % lo;
        b.quad(g[i * lo + k], g[i * lo + j], g[(i + 1) * lo + j], g[(i + 1) * lo + k], {(j + 1) * 3.f / lo, i + 1.f},
               {j * 3.f / lo, i + 1.f}, {j * 3.f / lo, (float)i}, {(j + 1) * 3.f / lo, (float)i});
      }
  }
  return b.finish(60);
}
Model buildLamp(int lod) {
  Builder b;
  Mat m = flat(rgb(70, 78, 82));
  b.mat = m;
  int s = lod ? 4 : 7;
  b.tube({0, 0, 0}, {0, .6f, 0}, .14f, .10f, s, false, false);
  b.tube({0, .6f, 0}, {0, 6.6f, 0}, .075f, .05f, s, false, false);
  b.tube({0, 6.55f, 0}, {1.7f, 7.f, 0}, .045f, .04f, lod ? 3 : 5, false, false);
  b.box({2.05f, 7.02f, 0}, {.8f, .12f, .3f}, 0, Builder::SKIP_NY);
  Mat l;
  l.color = rgb(255, 238, 196);
  l.unlit = true;
  b.mat = l;
  b.quad({1.65f, 6.96f, -.15f}, {2.45f, 6.96f, -.15f}, {2.45f, 6.96f, .15f}, {1.65f, 6.96f, .15f});
  return b.finish(50);
}
Model buildTrafficLight() {
  Builder b;
  b.mat = flat(rgb(58, 62, 64));
  b.tube({0, 0, 0}, {0, 5.6f, 0}, .11f, .08f, 7, false, false);
  b.tube({0, 5.4f, 0}, {4.6f, 5.7f, 0}, .06f, .05f, 5, false, true);
  for (float x : {2.2f, 4.2f}) {
    b.mat = flat(rgb(214, 160, 40));
    b.box({x, 5.15f, 0}, {.36f, 1.05f, .26f});
    for (int i = 0; i < 3; ++i) {
      Mat m;
      m.unlit = true;
      m.color = i == 0 ? rgb(230, 48, 40) : i == 1 ? rgb(84, 64, 20) : rgb(20, 66, 40);
      b.mat = m;
      V3 c{x, 5.48f - i * .33f, .14f};
      for (int k = 0; k < 8; ++k) {
        float a = 2 * PI * k / 8, d = 2 * PI * (k + 1) / 8;
        b.tri(c, c + V3{cosf(a) * .12f, sinf(a) * .12f, 0}, c + V3{cosf(d) * .12f, sinf(d) * .12f, 0});
      }
    }
  }
  return b.finish(40);
}
Model buildBench() {
  Builder b;
  b.mat = tex(T_BARK, rgb(236, 206, 170));
  for (int i = 0; i < 3; ++i) b.box({0, .45f, -.16f + i * .16f}, {1.7f, .04f, .13f});
  for (int i = 0; i < 2; ++i) b.box({0, .66f + i * .17f, -.27f}, {1.7f, .13f, .04f});
  b.mat = flat(rgb(50, 52, 54));
  for (float x : {-.7f, .7f}) {
    b.box({x, .22f, .1f}, {.05f, .44f, .05f});
    b.box({x, .45f, -.25f}, {.05f, .9f, .05f});
  }
  return b.finish(20);
}
Model buildStreet(float L) {
  Builder b;
  const float rw = 7.f, sw = 4.f, ch = .15f;
  const float step = 8;  // calzada 14 m, aceras 4 m
  for (float z = -L; z < L - .01f; z += step) {
    b.mat = tex(T_ROAD);
    float bomb = .10f;
    auto q = [&](float x0, float y0, float x1, float y1) {
      float z1 = z + step;
      b.quad({x0, y0, z1}, {x1, y1, z1}, {x1, y1, z}, {x0, y0, z}, {.5f + x0 / (2 * rw), -z1 / 8},
             {.5f + x1 / (2 * rw), -z1 / 8}, {.5f + x1 / (2 * rw), -z / 8}, {.5f + x0 / (2 * rw), -z / 8});
    };
    q(-rw, 0, 0, bomb);
    q(0, bomb, rw, 0);
    for (float s : {-1.f, 1.f}) {
      b.mat = tex(T_CONCRETE);
      V3 a{s * rw, 0, z}, c{s * rw, 0, z + step}, u{0, ch, 0}, o{s * .18f, 0, 0};
      if (s > 0) {
        b.quad(a, c, c + u, a + u, {0, .1f}, {4, .1f}, {4, 0}, {0, 0});
        b.quad(a + u, c + u, c + u + o, a + u + o, {0, .1f}, {4, .1f}, {4, 0}, {0, 0});
      } else {
        b.quad(c, a, a + u, c + u, {0, .1f}, {4, .1f}, {4, 0}, {0, 0});
        b.quad(c + u, a + u, a + u + o, c + u + o, {0, .1f}, {4, .1f}, {4, 0}, {0, 0});
      }
      b.mat = tex(T_SIDEWALK);
      float x0 = s > 0 ? rw + .18f : -rw - sw, x1 = s > 0 ? rw + sw : -rw - .18f, z1 = z + step;
      b.quad({x0, ch, z1}, {x1, ch, z1}, {x1, ch, z}, {x0, ch, z}, {x0 / 3, z1 / 3}, {x1 / 3, z1 / 3},
             {x1 / 3, z / 3}, {x0 / 3, z / 3});
    }
  }
  b.mat = flat(rgb(214, 214, 208));
  for (int i = 0; i < 12; ++i) {
    float x = -6.4f + i * 1.165f, y = .112f - .1f * fabsf(x) / rw;
    b.quad({x - .28f, y, 3.2f}, {x + .28f, y, 3.2f}, {x + .28f, y, .2f}, {x - .28f, y, .2f});
  }  // paso de peatones
  return b.finish(20);
}
Model buildGround(float H) {
  Builder b;
  b.mat = tex(T_GRASS);
  auto hy = [&](float x, float z) {
    float d = fmaxf(fabsf(x) - 70, fabsf(z) - 120);
    float k = smooth(0, 90, d);
    return -.04f + k * (13 + 9 * sinf(x * .021f + 1) * cosf(z * .017f) + 7 * sinf(x * .045f + z * .03f));
  };
  const int n = 14;
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < n; ++j) {
      float x0 = -H + 2 * H * i / n, x1 = -H + 2 * H * (i + 1) / n, z0 = -H + 2 * H * j / n,
            z1 = -H + 2 * H * (j + 1) / n;
      auto p = [&](float x, float z) { return V3{x, hy(x, z), z}; };
      auto u = [&](float x, float z) { return V2{x / 9, z / 9}; };
      b.quad(p(x0, z1), p(x1, z1), p(x1, z0), p(x0, z0), u(x0, z1), u(x1, z1), u(x1, z0), u(x0, z0));
    }
  return b.finish(70);
}
}  // namespace gp4
