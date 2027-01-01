#pragma once
// Mobiliario del distrito: lo que en GTA VI TSE era un faro, una sombrilla de playa o un kiosco de feria. Ocupa las mismas clases de objeto (PropKind), que son
// las que entienden el motor y los vecinos; lo demas sale de core/src/props.cpp.
#include "gp4/city.h"
#include "gp4/mesh.h"
namespace gp4 {
inline Model buildSjlProp(PropKind kind, int lod) {
  Builder b;
  auto flat = [](uint16_t c) { Mat m; m.color = c; return m; };
  auto tex = [](int t, uint16_t c = 0xFFFF) { Mat m; m.tex = (int16_t)t, m.color = c; return m; };
  const uint16_t STEEL = rgb(150, 154, 160);
  switch (kind) {
    case PropKind::Lighthouse: {                 // torre de alta tension: las lineas cruzan el valle por las laderas
      const float H = 27, w0 = 2.3f, w1 = .55f;
      b.mat = flat(rgb(140, 146, 150));
      const int seg = 3, n = lod == 0 ? 6 : lod == 1 ? 3 : 1;
      auto W = [&](float y) { return y < 17 ? mix(w0, w1, y / 17) : w1; };
      auto P = [&](int k, float y) { const float w = W(y); return V3{(k == 0 || k == 3) ? w : -w, y, k < 2 ? w : -w}; };
      const float r = lod == 2 ? .10f : .07f;
      for (int k = 0; k < 4; ++k) b.tube(P(k, 0), P(k, 17), r, r, seg, false, false), b.tube(P(k, 17), P(k, H), r * .8f, r * .8f, seg, false, false);
      if (lod < 2) for (int i = 0; i < n; ++i) {
        const float y0 = 17.f * (float)i / (float)n, y1 = 17.f * (float)(i + 1) / (float)n;
        for (int k = 0; k < 4; ++k) b.tube(P(k, y0), P((k + 1) & 3, y1), .04f, .04f, 3, false, false);
        if (!lod) for (int k = 0; k < 4; ++k) b.tube(P((k + 1) & 3, y0), P(k, y1), .04f, .04f, 3, false, false);
      }
      for (float y : {18.5f, 21.8f, 25.f}) {
        const float l = y > 24 ? 2.9f : 3.8f;
        b.tube({-l, y + .5f, 0}, {l, y + .5f, 0}, .07f, .07f, seg, false, false);
        if (lod < 2) for (float s : {-1.f, 1.f}) b.tube({s * w1, y - .7f, 0}, {s * l, y + .5f, 0}, .05f, .05f, 3, false, false);
        if (!lod) for (float s : {-1.f, 1.f}) { b.mat = flat(rgb(96, 62, 48)), b.tube({s * l, y + .5f, 0}, {s * l, y - .6f, 0}, .08f, .08f, 4, false, false), b.mat = flat(rgb(140, 146, 150)); }
      }
      if (lod < 2) { b.mat = tex(T_CONCRETE); for (int k = 0; k < 4; ++k) b.box(P(k, .15f), {.7f, .5f, .7f}, 0, Builder::SKIP_NY); }
      return b.finish(30);
    }
    case PropKind::Pole: {                       // poste de concreto con su luminaria, el transformador y los atados de cable
      b.mat = tex(T_CONCRETE, rgb(214, 210, 200));
      b.tube({0, 0, 0}, {0, 8.4f, 0}, .17f, .10f, lod ? 4 : 6, true, false, 2);
      b.mat = flat(STEEL);
      b.tube({0, 7.1f, 0}, {-1.25f, 7.5f, 0}, .035f, .035f, 3, false, false);
      Mat luz = flat(rgb(255, 206, 130));
      luz.unlit = true, luz.em = EM_NIGHT, b.mat = luz;
      b.box({-1.38f, 7.47f, 0}, {.46f, .10f, .18f});
      if (lod < 2) {
        b.mat = flat(rgb(60, 62, 68));
        b.box({0, 8.0f, 0}, {.08f, .08f, 1.7f});
        for (float z : {-.7f, 0.f, .7f}) b.box({0, 8.14f, z}, {.07f, .2f, .07f});
        b.box({.16f, 5.9f, .05f}, {.22f, .46f, .34f});                              // caja y atado de cables sobrantes
        b.tube({.18f, 5.5f, -.22f}, {.18f, 5.5f, .22f}, .20f, .20f, 6, true, true);
      }
      return b.finish(30);
    }
    case PropKind::Umbrella: {                   // puesto ambulante: carretilla con vitrina y sombrilla
      for (int i = 0; i < 8; ++i) {
        const float a = 2 * PI * (float)i / 8, d = 2 * PI * (float)(i + 1) / 8;
        Mat m = flat(i & 1 ? rgb(248, 244, 232) : rgb(214, 70, 64));
        m.twoSided = true, b.mat = m;
        b.tri({0, 2.55f, 0}, {cosf(d) * 1.25f, 2.05f, sinf(d) * 1.25f}, {cosf(a) * 1.25f, 2.05f, sinf(a) * 1.25f});
      }
      b.mat = flat(STEEL), b.tube({0, 1.0f, 0}, {0, 2.5f, 0}, .025f, .025f, 4, false, false);
      b.mat = tex(T_METAL, rgb(214, 226, 236)), b.box({0, .72f, 0}, {1.35f, .52f, .70f}, 1.5f, Builder::SKIP_NY);
      b.mat = flat(rgb(236, 196, 80)), b.box({0, 1.02f, 0}, {1.45f, .06f, .80f});
      if (lod < 2) {
        b.mat = tex(T_SHELF), b.quad({-.62f, 1.05f, .20f}, {.62f, 1.05f, .20f}, {.62f, 1.42f, .16f}, {-.62f, 1.42f, .16f}, {0, .5f}, {1, .5f}, {1, 0}, {0, 0});
        b.quad({.62f, 1.05f, -.20f}, {-.62f, 1.05f, -.20f}, {-.62f, 1.42f, -.16f}, {.62f, 1.42f, -.16f}, {0, .5f}, {1, .5f}, {1, 0}, {0, 0});
        b.mat = flat(rgb(34, 34, 36));
        for (float x : {-.55f, .55f}) for (float z : {-.36f, .36f}) b.tube({x, .25f, z - .02f}, {x, .25f, z + .02f}, .25f, .25f, lod ? 5 : 8, true, true);
        b.mat = flat(STEEL), b.box({.92f, .86f, 0}, {.50f, .04f, .55f});
      }
      return b.finish(30);
    }
    case PropKind::Kiosk: {                      // kiosco metalico de periodicos y golosinas, abierto hacia +Z
      b.mat = tex(T_METAL, rgb(88, 140, 196));
      b.box({0, 1.05f, -.05f}, {1.9f, 2.1f, 1.3f}, 1.6f, Builder::SKIP_NY | Builder::SKIP_PZ);
      b.mat = flat(rgb(60, 62, 68)), b.quad({-.95f, 0, .58f}, {.95f, 0, .58f}, {.95f, 2.1f, .58f}, {-.95f, 2.1f, .58f});
      b.mat = tex(T_SHELF), b.quad({-.85f, .95f, .60f}, {.85f, .95f, .60f}, {.85f, 1.95f, .60f}, {-.85f, 1.95f, .60f}, {0, 1}, {1.3f, 1}, {1.3f, 0}, {0, 0});
      b.mat = tex(T_POSTER), b.quad({-.92f, .12f, .60f}, {.92f, .12f, .60f}, {.92f, .82f, .60f}, {-.92f, .82f, .60f}, {0, 1}, {1, 1}, {1, .5f}, {0, .5f});
      if (lod < 2) {
        b.mat = flat(rgb(230, 186, 74)), b.box({0, .90f, .74f}, {1.95f, .05f, .34f});
        Mat t = flat(rgb(214, 70, 64));
        t.twoSided = true, b.mat = t, b.quad({-1.0f, 1.98f, 1.35f}, {1.0f, 1.98f, 1.35f}, {1.0f, 2.22f, .55f}, {-1.0f, 2.22f, .55f});
      }
      b.mat = flat(rgb(214, 218, 220)), b.box({0, 2.13f, -.05f}, {2.0f, .06f, 1.4f});
      Mat luz = flat(rgb(255, 240, 206));
      luz.unlit = true, luz.em = EM_NIGHT, b.mat = luz, b.box({0, 2.04f, .64f}, {1.2f, .05f, .05f});
      return b.finish(30);
    }
    default: return buildProp(kind, lod);
  }
}
}  // namespace gp4
