// Vehiculos por lofting: secciones transversales a lo largo del eje Z (frente = +Z).
#include "gp4/models.h"
#include <algorithm>
namespace gp4 {
namespace {
struct Prof {  // todo en metros
  float L, W, wheelR, frontZ, rearZ;
  float hoodF, hoodR, belt, deck, sill;              // alturas
  float wsBase, wsTop, roofR, rwBase, roofH, roofW;  // cabina: z de parabrisas/luneta, techo
  bool bed;                                          // pickup: caja abierta
};
Prof prof(CarKind k) {
  switch (k) {
    case CarKind::Hatch:
      return {4.05f, 1.76f, .31f, 1.28f,  -1.27f, .74f,  .92f, .94f, .98f,
              .22f,  .98f,  .22f, -1.42f, -1.88f, 1.50f, .57f, false};
    case CarKind::Suv:
      return {4.65f, 1.90f, .37f, 1.42f,  -1.40f, .90f,  1.06f, 1.08f, 1.12f,
              .30f,  .98f,  .34f, -1.78f, -2.12f, 1.74f, .64f,  false};
    case CarKind::Pickup:
      return {5.40f, 1.96f, .39f, 1.72f, -1.62f, .98f,  1.12f, 1.12f, 1.10f,
              .36f,  1.22f, .62f, -.62f, -.86f,  1.80f, .65f,  true};
    default:
      return {4.72f, 1.83f, .33f, 1.43f, -1.38f, .72f,  .93f, .95f, 1.02f,
              .21f,  1.00f, .24f, -.98f, -1.72f, 1.43f, .57f, false};
  }
}
}  // namespace
CarDims carDims(CarKind k) {
  Prof p = prof(k);
  return {p.wheelR, p.W * .5f - .125f, p.frontZ, p.rearZ, p.L, p.W, p.roofH};
}

Model buildCar(const CarSpec& s, int lod) {
  const Prof P = prof(s.kind);
  Builder b;
  const float H = P.L * .5f, W = P.W * .5f;
  Mat paint;
  paint.tex = T_PAINT;
  paint.color = s.paint;
  paint.matcap = true;
  Mat dark;
  dark.color = rgb(26, 27, 30);
  Mat trim;
  trim.color = rgb(58, 60, 64);
  Mat chrome;
  chrome.tex = T_PAINT;
  chrome.color = rgb(196, 200, 206);
  chrome.matcap = true;
  Mat lamp;
  lamp.color = rgb(236, 240, 244);
  lamp.unlit = true;
  Mat tail;
  tail.color = rgb(196, 26, 28);
  tail.unlit = true;
  Mat amber;
  amber.color = rgb(236, 138, 28);
  amber.unlit = true;
  Mat glass;
  glass.tex = T_PAINT;
  glass.matcap = true;
  glass.color = lod == 0 ? rgb(108, 134, 148) : rgb(58, 74, 84);
  glass.alpha = lod == 0 ? 120 : 255;
  Mat seat;
  seat.tex = T_CLOTH;
  seat.color = rgb(92, 78, 68);
  Mat plate;
  plate.tex = T_PLATE;

  // Estaciones Z: densas alrededor de los pasos de rueda para que el arco sea redondo.
  std::vector<float> z;
  const float ar = P.wheelR + .075f;
  if (lod == 0) {
    z = {H, H - .07f, H - .22f, H - .45f};
    for (float wz : {P.frontZ, P.rearZ})
      for (float k : {1.02f, .92f, .6f, .0f, -.6f, -.92f, -1.02f}) z.push_back(wz + k * ar);
    for (float e : {P.wsBase, .45f, -.35f, P.roofR, P.rwBase, -H + .32f, -H + .1f, -H}) z.push_back(e);
  } else if (lod == 1) {
    z = {H, H - .2f, -H + .22f, -H, P.wsBase, P.rwBase};
    for (float wz : {P.frontZ, P.rearZ})
      for (float k : {1.f, .55f, -.55f, -1.f}) z.push_back(wz + k * ar);
  } else
    z = {H, H - .25f, P.wsBase, P.rwBase, -H + .2f, -H};
  std::sort(z.begin(), z.end(), [](float a, float c) { return a > c; });
  z.erase(std::unique(z.begin(), z.end(), [](float a, float c) { return fabsf(a - c) < .045f; }), z.end());

  auto halfW = [&](float q) {
    float e = H - fabsf(q);
    float t = smooth(0, .62f, e);
    return W * (.80f + .20f * t);
  };
  auto topY = [&](float q) {
    if (q > P.wsBase) {
      float t = (q - P.wsBase) / (H - P.wsBase);
      float y = mix(P.hoodR, P.hoodF, powf(t, 1.6f));
      return y - .16f * smooth(.9f, 1.f, t);
    }
    if (q > P.rwBase) return mix(P.belt, P.deck, (P.wsBase - q) / (P.wsBase - P.rwBase));
    float t = (P.rwBase - q) / (P.rwBase + H);
    return P.deck - .03f * t - .10f * smooth(.88f, 1.f, t);
  };
  auto botY = [&](float q) {
    float y = P.sill + .06f * smooth(H - .5f, H, fabsf(q));
    if (lod < 2)
      for (float wz : {P.frontZ, P.rearZ}) {
        float d = fabsf(q - wz);
        if (d < ar) y = fmaxf(y, P.wheelR + sqrtf(ar * ar - d * d));
      }
    return y;
  };
  const int NP = 7;
  auto section = [&](float q, V3* o) {
    float w = halfW(q), t = topY(q), y0 = botY(q);
    float hip = mix(P.sill, t, .56f), sh = t - .075f;
    float y1 = fmaxf(y0 + .015f, mix(P.sill, t, .24f)), y2 = fmaxf(y1 + .015f, hip);
    sh = fmaxf(sh, y2 + .02f);
    o[0] = {w * .955f, y0, q};
    o[1] = {w * .995f, y1, q};
    o[2] = {w, y2, q};
    o[3] = {w * .955f, sh, q};
    o[4] = {w * .83f, t - .008f, q};
    o[5] = {w * .42f, t + .012f, q};
    o[6] = {0, t + .02f, q};
  };
  auto flip = [](V3 a) { return V3{-a.x, a.y, a.z}; };
  std::vector<V3> S(z.size() * NP);
  for (size_t i = 0; i < z.size(); ++i) section(z[i], &S[i * NP]);
  for (size_t i = 0; i + 1 < z.size(); ++i) {
    float zm = (z[i] + z[i + 1]) * .5f;
    bool cabin = zm < P.wsBase && zm > P.rwBase, bed = P.bed && zm < P.rwBase && zm > -H + .12f;
    for (int k = 0; k + 1 < NP; ++k) {
      if ((cabin || bed) && k >= 4) continue;
      b.mat = paint;
      if (k == 0) b.mat = lod < 2 && !cabin ? paint : trim;
      if (k == 2 && lod < 2) {
        if (i <= 1 && zm > H - .24f)
          b.mat = lamp;
        else if (i == 2 && lod == 0 && zm > H - .5f)
          b.mat = amber;
        else if (zm < -H + .34f)
          b.mat = tail;
      }
      V3 a = S[i * NP + k], c = S[i * NP + k + 1], d = S[(i + 1) * NP + k + 1], e = S[(i + 1) * NP + k];
      b.quad(a, e, d, c);
      b.quad(flip(e), flip(a), flip(c), flip(d));
    }
  }
  // Frontal y trasera: franjas horizontales con faros, parrilla, tomas y matricula.
  const float X[7] = {-1, -.62f, -.3f, 0, .3f, .62f, 1};
  int cols = lod == 0 ? 6 : lod == 1 ? 2 : 1;
  for (int side = 0; side < 2; ++side) {
    const V3* q = side ? &S[(z.size() - 1) * NP] : &S[0];
    float bulge = side ? -.05f : .06f;
    for (int k = 0; k < 4; ++k)
      for (int c = 0; c < cols; ++c) {
        float x0 = cols == 6 ? X[c] : -1 + 2.f * c / cols, x1 = cols == 6 ? X[c + 1] : -1 + 2.f * (c + 1) / cols;
        float mid = fabsf(x0 + x1) * .5f;
        auto pt = [&](float x, int r) {
          return V3{q[r].x * x, q[r].y, q[r].z + bulge * (1 - x * x) * (r > 0 && r < 4 ? 1.f : .4f)};
        };
        b.mat = paint;
        if (k == 0) b.mat = mid < .5f ? dark : trim;
        if (k == 1 && !side) b.mat = mid < .5f ? dark : paint;
        if (k == 2)
          b.mat = cols < 6    ? (side ? tail : lamp)
                  : mid > .4f ? (side ? tail : lamp)
                  : side      ? paint
                              : (mid < .2f ? chrome : dark);
        V3 p0 = pt(x0, k), p1 = pt(x1, k), p2 = pt(x1, k + 1), p3 = pt(x0, k + 1);
        if (side)
          b.quad(p1, p0, p3, p2);
        else
          b.quad(p0, p1, p2, p3);
      }
    V3 c{0, q[4].y + .01f, q[4].z};
    b.mat = paint;
    b.tri(flip(q[4]), q[4], c, {}, {}, {});
    if (side) {
      b.tri(q[4], flip(q[4]), c);
    }
    if (lod == 0) {
      b.mat = plate;
      float y = side ? mix(q[1].y, q[2].y, .5f) : q[1].y - .02f, zz = q[1].z + bulge * 1.25f;
      V3 a{-.26f, y - .06f, zz}, d{.26f, y - .06f, zz}, e{.26f, y + .06f, zz}, f{-.26f, y + .06f, zz};
      if (side)
        b.quad(d, a, f, e);
      else
        b.quad(a, d, e, f);
    }
  }
  // Bajos y pasos de rueda oscuros.
  b.mat = dark;
  if (lod < 2) {
    b.box({0, P.sill + .06f, 0}, {P.W * .84f, .1f, P.L * .92f}, 0, lod ? (unsigned)Builder::SKIP_PY : 0u);
    for (float wz : {P.frontZ, P.rearZ})
      for (float sx : {-1.f, 1.f}) {
        float xi = sx * (W - .34f);
        V3 a{xi, P.sill, wz - ar}, c{xi, P.sill, wz + ar}, d{xi, P.wheelR + ar, wz + ar},
            e{xi, P.wheelR + ar, wz - ar};
        if (sx > 0)
          b.quad(c, a, e, d);
        else
          b.quad(a, c, d, e);
        V3 t0{sx * W * .95f, P.wheelR + ar * .99f, wz - ar}, t1{sx * W * .95f, P.wheelR + ar * .99f, wz + ar};
        if (sx > 0)
          b.quad(e, t0, t1, d);
        else
          b.quad(t0, e, d, t1);
      }
  }
  // Cabina: montantes en color carroceria y cristales entre ellos.
  const float bw = W * .83f, rw = P.roofW, yb = P.belt - .005f, ydk = P.deck - .008f, yr = P.roofH - .045f;
  auto belt = [&](float q) { return V3{bw, mix(yb, ydk, clampf((P.wsBase - q) / (P.wsBase - P.rwBase), 0, 1)), q}; };
  auto roof = [&](float q) { return V3{rw, yr - .02f * smooth(-.2f, P.roofR, -q + -.0f), q}; };
  {
    float zb0 = P.wsBase, zb1 = P.rwBase, zt0 = P.wsTop, zt1 = P.roofR;
    bool two = s.kind == CarKind::Pickup;
    float cut[8] = {0, .055f, two ? .60f : .43f, two ? .66f : .475f, two ? .94f : .83f, 1, 0, 0};
    const bool isGlass[5] = {false, true, false, !two || true, false};
    for (int k = 0; k < 5; ++k) {
      if (lod == 2 && k != 1) continue;
      float a = lod == 2 ? 0 : cut[k], c = lod == 2 ? 1 : cut[k + 1];
      V3 b0 = belt(mix(zb0, zb1, a)), b1 = belt(mix(zb0, zb1, c)), t0 = roof(mix(zt0, zt1, a)),
         t1 = roof(mix(zt0, zt1, c));
      b.mat = isGlass[k] ? glass : paint;
      b.quad(b0, b1, t1, t0);
      b.quad(flip(b1), flip(b0), flip(t0), flip(t1));
    }
    auto arch = [&](V3 l, V3 m, int n, float bow, float dz) {
      std::vector<V3> v;
      (void)m;
      for (int i = 0; i <= n; ++i) {
        float t = -1 + 2.f * i / n;
        v.push_back({l.x * t, l.y + bow * (1 - t * t), l.z + dz * (1 - t * t)});
      }
      return v;
    };
    int n = lod == 0 ? 4 : 2;
    auto wb = arch(belt(zb0), {}, n, .02f, .10f), wt = arch(roof(zt0), {}, n, .035f, .05f),
         rt = arch(roof(zt1), {}, n, .035f, -.05f), rb = arch(belt(zb1), {}, n, .02f, -.08f),
         mt = arch(roof(mix(zt0, zt1, .45f)), {}, n, .06f, 0);
    for (int i = 0; i < n; ++i) {
      b.mat = glass;
      b.quad(wb[i], wb[i + 1], wt[i + 1], wt[i]);
      b.quad(rb[i + 1], rb[i], rt[i], rt[i + 1]);
      b.mat = paint;
      b.quad(wt[i], wt[i + 1], mt[i + 1], mt[i]);
      b.quad(mt[i], mt[i + 1], rt[i + 1], rt[i]);
    }
    if (lod < 2) {
      b.mat = dark;
      for (int i = 0; i < n; ++i) {
        V3 up{0, .012f, .06f};
        b.quad(wb[i] + up, wb[i + 1] + up, wb[i + 1], wb[i]);
      }
    }
  }
  if (P.bed) {
    b.mat = trim;
    float z0 = P.rwBase - .02f, z1 = -H + .12f, y = P.sill + .34f, x = W * .8f, yt = P.deck - .02f;
    b.quad({-x, y, z0}, {x, y, z0}, {x, y, z1}, {-x, y, z1});
    b.quad({x, y, z1}, {x, y, z0}, {x, yt, z0}, {x, yt, z1});
    b.quad({-x, y, z0}, {-x, y, z1}, {-x, yt, z1}, {-x, yt, z0});
    b.quad({-x, y, z1}, {x, y, z1}, {x, yt, z1}, {-x, yt, z1});
    b.mat = paint;
    b.quad({x, y, z0}, {-x, y, z0}, {-x, yt, z0}, {x, yt, z0});
  }
  if (lod < 2)
    for (float sx : {-1.f, 1.f}) {
      b.mat = paint;
      b.box({sx * (bw + .13f), P.belt + .07f, P.wsBase - .30f}, {.17f, .12f, .09f}, 0);
    }
  if (lod == 0) {
    // Tiradores, interior: suelo, salpicadero, volante, asientos con reposacabezas.
    b.mat = chrome;
    for (float sx : {-1.f, 1.f})
      for (float q : {-.12f, -.98f})
        if (q > P.rwBase + .25f) b.box({sx * W * .985f, P.belt - .13f, q}, {.025f, .025f, .16f});
    b.mat = trim;
    float fl = P.sill + .13f, zi0 = P.wsBase - .05f, zi1 = P.rwBase + .06f, xi = W * .82f;
    b.quad({-xi, fl, zi0}, {xi, fl, zi0}, {xi, fl, zi1}, {-xi, fl, zi1});
    b.quad({xi, fl, zi1}, {xi, fl, zi0}, {xi, P.belt, zi0}, {xi, P.belt, zi1});
    b.quad({-xi, fl, zi0}, {-xi, fl, zi1}, {-xi, P.belt, zi1}, {-xi, P.belt, zi0});
    b.quad({-xi, fl, zi1}, {xi, fl, zi1}, {xi, P.deck, zi1}, {-xi, P.deck, zi1});
    b.mat = dark;
    b.box({0, P.belt - .13f, P.wsBase - .24f}, {W * 1.62f, .24f, .36f}, 0, Builder::SKIP_NY | Builder::SKIP_PZ);
    b.mat = trim;
    b.box({.36f, P.belt + .02f, P.wsBase - .36f}, {.34f, .08f, .1f});
    V3 wc{.36f, P.belt - .06f, P.wsBase - .56f};
    b.mat = dark;
    for (int i = 0; i < 8; ++i) {
      float a = 2 * PI * i / 8, c = 2 * PI * (i + 1) / 8;
      auto R = [&](float t, float r) { return wc + V3{cosf(t) * r, sinf(t) * r * .92f, sinf(t) * r * .38f}; };
      b.quad(R(c, .185f), R(a, .185f), R(a, .150f), R(c, .150f));
    }
    b.quad(wc + V3{.15f, .02f, 0}, wc + V3{-.15f, .02f, 0}, wc + V3{-.05f, -.05f, 0}, wc + V3{.05f, -.05f, 0});
    b.mat = seat;
    auto seatAt = [&](float x, float q, float w) {
      float y = fl + .16f;
      b.box({x, y, q}, {w, .18f, .5f}, .6f, Builder::SKIP_NY);
      V3 a{x - w / 2, y + .04f, q - .2f}, c{x + w / 2, y + .04f, q - .2f};
      V3 up{0, .56f, -.16f}, t{0, 0, -.13f};
      b.quad(a, c, c + up, a + up, {0, 1}, {1, 1}, {1, 0}, {0, 0});
      b.quad(c + t, a + t, a + up + t, c + up + t);
      b.quad(c, c + t, c + up + t, c + up);
      b.quad(a + t, a, a + up, a + up + t);
      b.quad(a + up, c + up, c + up + t, a + up + t);
    };
    float zs = mix(P.wsTop, P.roofR, P.bed ? .5f : .18f);
    for (float x : {-.37f, .37f}) {
      seatAt(x, zs, .5f);
      b.box({x, fl + .16f + .7f, zs - .43f}, {.26f, .17f, .1f});
    }
    if (!P.bed) seatAt(0, mix(P.wsTop, P.roofR, .82f), 1.25f);
  }
  if (s.kind == CarKind::Taxi) {
    Mat t;
    t.color = rgb(250, 236, 168);
    t.unlit = true;
    b.mat = t;
    b.box({0, P.roofH + .09f, -.25f}, {.52f, .15f, .2f}, 0, Builder::SKIP_NY);
  }
  return b.finish(lod == 0 ? 34.f : 40.f);
}

Model buildWheel(int lod) {
  Builder b;
  const int n = lod == 0 ? 14 : lod == 1 ? 8 : 6;
  const float w = .105f;
  Mat tyre;
  tyre.color = rgb(34, 34, 36);
  Mat face;
  face.tex = T_WHEEL;
  for (int i = 0; i < n; ++i) {
    float a = 2 * PI * i / n, c = 2 * PI * (i + 1) / n;
    auto P = [&](float t, float r, float x) { return V3{x, sinf(t) * r, cosf(t) * r}; };
    auto U = [&](float t, float r) { return V2{.5f + .5f * r * cosf(t), .5f - .5f * r * sinf(t)}; };
    b.mat = tyre;
    b.quad(P(a, 1, -w), P(a, 1, w), P(c, 1, w), P(c, 1, -w));
    b.mat = face;
    if (lod == 0) {
      b.quad(P(a, 1, w), P(a, .74f, w + .012f), P(c, .74f, w + .012f), P(c, 1, w), U(a, 1), U(a, .74f), U(c, .74f),
             U(c, 1));
      b.tri(P(a, .74f, w + .012f), {w - .03f, 0, 0}, P(c, .74f, w + .012f), U(a, .74f), {.5f, .5f}, U(c, .74f));
    } else
      b.tri(P(a, 1, w), {w, 0, 0}, P(c, 1, w), U(a, 1), {.5f, .5f}, U(c, 1));
  }
  return b.finish(30);
}
}  // namespace gp4
