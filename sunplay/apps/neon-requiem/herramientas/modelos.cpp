// Modelos originales de Neon Requiem. Se fabrican en el PC (recursos.cpp) y viajan en comun.gp4.
#include "modelos.h"
#include <algorithm>
#include "gp4/mesh.h"
#include "texturas.h"
namespace nr {
using namespace gp4;
namespace {
Mat flat(uint16_t c) { Mat m; m.color = c; return m; }
Mat lit(uint16_t c) { Mat m = flat(c); m.unlit = true, m.em = EM_ALWAYS; return m; }
Mat tex(Tex t, uint16_t c = 0xFFFF, bool on = false) { Mat m; m.tex = t, m.color = c; if (on) m.unlit = true, m.em = EM_ALWAYS; return m; }
Mat gloss(uint16_t c) { Mat m; m.tex = T_PAINT, m.matcap = true, m.color = c; return m; }
Mat add(uint16_t c) { Mat m = flat(c); m.em = EM_ADD, m.alpha = 200, m.unlit = true; return m; }
const uint16_t DARK = rgb(30, 32, 42), GUNMETAL = rgb(62, 66, 78), STEEL = rgb(134, 142, 156), CYAN = rgb(60, 230, 250), PINK = rgb(255, 60, 180), VIOLET = rgb(150, 80, 255), AMBER = rgb(255, 180, 60), RED = rgb(255, 44, 56), WHITE = rgb(236, 244, 255), WOOD = rgb(122, 78, 50);
void merge(Model& a, const Model& b) {
  for (auto& p : b.parts) a.parts.push_back(p);
  std::vector<Vtx> all;
  for (auto& p : a.parts) all.insert(all.end(), p.v.begin(), p.v.end());
  a.bound = computeBound(all);
}
void quad2(Builder& b, V3 p, V3 q, V3 r, V3 s, V2 ta = {0, 1}, V2 tb = {1, 1}, V2 tc = {1, 0}, V2 td = {0, 0}) { b.quad(p, q, r, s, ta, tb, tc, td), b.quad(q, p, s, r, tb, ta, td, tc); }
}  // namespace

// ---- Vehiculos: secciones transversales angulosas a lo largo de Z -----------------------------------------
Model carModel(Car k, int lod) {
  const CarInfo& I = kCar[(int)k];
  Builder b;
  const Mat paint = gloss(kPaint), dark = flat(DARK), trim = flat(rgb(48, 50, 62)), glass = gloss(rgb(38, 56, 84));
  const float H = I.length / 2, W = I.width / 2, T = I.height;
  if (k == Car::Moto) {
    const int g = lod == 0 ? 6 : 4;
    auto body = [&](const float (*s)[4], int n) {  // z, y, ancho, alto
      for (int i = 0; i + 1 < n; ++i)
        for (int j = 0; j < g; ++j) {
          const float a = 2 * PI * j / g + .5f, c = 2 * PI * (j + 1) / g + .5f;
          auto P = [&](int q, float t) { return V3{cosf(t) * s[q][2], s[q][1] + sinf(t) * s[q][3], s[q][0]}; };
          b.quad(P(i, c), P(i, a), P(i + 1, a), P(i + 1, c));
        }
      for (int e = 0; e < 2; ++e)  // tapas del morro y del colin
        for (int j = 1; j + 1 < g; ++j) {
          const int q = e ? n - 1 : 0;
          auto P = [&](int k) { const float t = 2 * PI * k / g + .5f; return V3{cosf(t) * s[q][2], s[q][1] + sinf(t) * s[q][3], s[q][0]}; };
          e ? b.tri(P(0), P(j + 1), P(j)) : b.tri(P(0), P(j), P(j + 1));
        }
    };
    b.mat = paint;
    const float A[6][4] = {{.98f, .78f, .02f, .02f}, {.72f, .84f, .15f, .15f}, {.34f, .86f, .19f, .17f}, {-.02f, .78f, .15f, .12f}, {-.46f, .80f, .13f, .07f}, {-1.02f, .98f, .05f, .03f}};
    body(A, 6);
    b.mat = dark;
    b.box({0, .46f, .02f}, {.28f, .40f, .62f});
    b.box({0, .85f, -.34f}, {.26f, .07f, .52f});
    b.tube({-.32f, 1.02f, .42f}, {.32f, 1.02f, .42f}, .02f, .02f, 4, false, false);
    for (float x : {-.09f, .09f}) b.tube({x, .33f, .76f}, {x, .92f, .46f}, .03f, .03f, 4, false, false), b.tube({x, .33f, -.74f}, {x, .52f, -.2f}, .03f, .03f, 4, false, false);
    b.mat = lit(WHITE), b.box({0, .80f, .92f}, {.16f, .05f, .06f});
    b.mat = lit(RED), b.box({0, .97f, -1.02f}, {.14f, .04f, .04f});
    b.mat = lit(CYAN), b.box({0, .30f, .02f}, {.30f, .03f, .5f});
    return b.finish(46);
  }
  // Perfil: morro, capo, cristal, techo, luneta, zaga (z de delante a atras)
  struct P { float nose, hoodF, hoodR, wsB, wsT, rfR, rwB, deck, tail, sill, belt, in; bool open; };
  P p;
  switch (k) {
    case Car::Sport: p = {.52f, .60f, .76f, .95f, .05f, -.85f, -1.85f, .90f, .84f, .16f, .78f, .66f, false}; break;
    case Car::Suv: p = {.92f, 1.04f, 1.14f, 1.05f, .55f, -1.85f, -2.25f, 1.14f, 1.08f, .34f, 1.14f, .80f, false}; break;
    case Car::Luxury: p = {.74f, .84f, .96f, .95f, .25f, -1.45f, -2.0f, 1.0f, .92f, .22f, .96f, .74f, false}; break;
    case Car::Van: p = {.96f, 1.08f, 1.24f, 2.05f, 1.35f, -2.45f, -2.55f, 1.26f, 1.2f, .30f, 1.24f, .90f, false}; break;
    case Car::Patrol: p = {.76f, .86f, .98f, 1.0f, .25f, -1.15f, -1.75f, 1.0f, .94f, .24f, .98f, .74f, false}; break;
    case Car::Futur: p = {.40f, .56f, .74f, 1.25f, .05f, -.95f, -2.1f, .88f, .72f, .20f, .72f, .62f, false}; break;
    case Car::Pickup: p = {.96f, 1.08f, 1.16f, 1.25f, .75f, -.45f, -.62f, 1.12f, 1.08f, .36f, 1.16f, .80f, true}; break;
    case Car::Truck: p = {1.2f, 1.36f, 1.42f, 3.5f, 3.0f, 1.75f, 1.65f, 1.0f, 1.0f, .5f, 1.42f, .92f, true}; break;
    default: p = {.68f, .80f, .92f, 1.0f, .30f, -1.0f, -1.65f, .96f, .90f, .22f, .92f, .72f, false}; break;
  }
  const float ar = I.wheel + .07f;
  std::vector<float> z = lod == 0 ? std::vector<float>{H, H - .22f, I.frontZ + ar, I.frontZ + ar * .6f, I.frontZ - ar * .6f, I.frontZ - ar, p.wsB - .2f, I.rearZ + ar, I.rearZ + ar * .6f, I.rearZ - ar * .6f, I.rearZ - ar, -H + .16f, -H}
                         : lod == 1 ? std::vector<float>{H, H - .25f, p.wsB, p.rwB, -H + .2f, -H} : std::vector<float>{H, p.wsB, p.rwB, -H};
  std::sort(z.begin(), z.end(), [](float a, float c) { return a > c; });
  z.erase(std::unique(z.begin(), z.end(), [](float a, float c) { return fabsf(a - c) < .07f; }), z.end());
  auto top = [&](float q) {
    if (q > p.wsB) { const float t = (q - p.wsB) / (H - p.wsB); return t > .9f ? mix(mix(p.hoodR, p.hoodF, .9f), p.nose, (t - .9f) * 10) : mix(p.hoodR, p.hoodF, t); }
    if (q > p.rwB) return mix(p.deck, p.belt, (q - p.rwB) / (p.wsB - p.rwB));
    return mix(p.tail, p.deck, (q + H) / (p.rwB + H));
  };
  auto half = [&](float q) { const float e = H - fabsf(q); return W * (.80f + .20f * smooth(0, .75f, e)); };
  auto low = [&](float q) {
    float y = p.sill + .08f * smooth(H - .5f, H, fabsf(q));
    if (lod == 0)
      for (float w : {I.frontZ, I.rearZ}) if (fabsf(q - w) < ar * .7f) y = I.wheel + ar * .92f;
    return y;
  };
  auto ring = [&](float q, V3* o) {
    const float w = half(q), y0 = low(q), t = fmaxf(top(q), y0 + .16f),  // la aleta sube por encima de la rueda en los coches bajos
                hip = fmaxf(y0 + .02f, mix(p.sill, t, .55f)), sh = fmaxf(hip + .02f, t - .10f);
    o[0] = {w * .94f, y0, q}, o[1] = {w, hip, q}, o[2] = {w * .93f, sh, q}, o[3] = {w * .72f, t, q};
  };
  for (size_t i = 0; i + 1 < z.size(); ++i) {
    V3 a[4], c[4];
    ring(z[i], a), ring(z[i + 1], c);
    const bool bed = p.open && z[i] <= p.rwB + .01f;
    for (int j = 0; j < 3; ++j) {
      b.mat = j == 0 ? (lod ? paint : trim) : paint;
      if (j == 0 && k == Car::Futur) b.mat = gloss(rgb(70, 76, 96));
      // Antihorario visto desde fuera: al reves, el motor lo toma por el dorso y el costado no se dibuja
      b.quad(a[j], c[j], c[j + 1], a[j + 1]);
      auto m = [](V3 v) { return V3{-v.x, v.y, v.z}; };
      b.quad(m(c[j]), m(a[j]), m(a[j + 1]), m(c[j + 1]));
    }
    b.mat = bed ? dark : paint;
    const float dy = bed && lod < 2 ? -.38f : 0;  // de lejos, la caja va tapada
    const V3 l{-a[3].x, a[3].y + dy, a[3].z}, r{a[3].x, a[3].y + dy, a[3].z}, l2{-c[3].x, c[3].y + dy, c[3].z}, r2{c[3].x, c[3].y + dy, c[3].z};
    b.quad(l, r, r2, l2);
    if (bed && lod < 2) for (float s : {1.f, -1.f}) quad2(b, {s * a[3].x, a[3].y, a[3].z}, {s * c[3].x, c[3].y, c[3].z}, {s * c[3].x, c[3].y + dy, c[3].z}, {s * a[3].x, a[3].y + dy, a[3].z});
  }
  // Tapas delantera y trasera
  for (int e = 0; e < 2; ++e) {
    V3 a[4];
    ring(e ? -H : H, a);
    const float s = e ? -1.f : 1.f;
    b.mat = e ? paint : dark;
    for (int j = 0; j < 3; ++j) b.quad({-a[j].x * s, a[j].y, a[j].z}, {a[j].x * s, a[j].y, a[j].z}, {a[j + 1].x * s, a[j + 1].y, a[j + 1].z}, {-a[j + 1].x * s, a[j + 1].y, a[j + 1].z});
  }
  // Cabina
  {
    const float yb = top(p.wsB) - .02f, yr = top(p.rwB + .01f) - .02f, wb = W * .80f, wt = W * p.in * .92f;
    const V3 f0{wb, yb, p.wsB}, f1{wt, T - .05f, p.wsT}, r1{wt, T - .05f, p.rfR}, r0{wb, yr, p.rwB};
    auto m = [](V3 v) { return V3{-v.x, v.y, v.z}; };
    const bool box = k == Car::Van;
    b.mat = glass;
    b.quad(m(f0), f0, f1, m(f1));                       // parabrisas
    if (box) b.mat = paint;
    b.quad(r0, m(r0), m(r1), r1);                       // luneta
    const float cut = box ? .22f : 1;
    const V3 fc = lerp(f0, r0, cut), tc = lerp(f1, r1, cut);
    b.mat = glass;
    b.quad(f0, fc, tc, f1), b.quad(m(fc), m(f0), m(f1), m(tc));
    if (box) { b.mat = paint; b.quad(fc, r0, r1, tc), b.quad(m(r0), m(fc), m(tc), m(r1)); }
    b.mat = k == Car::Futur || k == Car::Sport ? glass : paint;
    b.quad(m(f1), f1, r1, m(r1));                       // techo
    if (lod == 0 && !box) {                             // montante central
      b.mat = paint;
      for (float s : {1.f, -1.f}) { const V3 u = lerp(f0, r0, .52f), v = lerp(f1, r1, .50f), o{s * .012f, 0, 0}; auto q = [&](V3 w) { return V3{w.x * s, w.y, w.z} + o; }; quad2(b, q(u), q(u + V3{0, 0, -.09f}), q(v + V3{0, 0, -.09f}), q(v)); }
    }
  }
  // Luces: barra delantera y trasera de lado a lado, y resplandor bajo la carroceria
  const float wf = half(H) * 1.0f, yf = mix(p.sill, p.nose, .72f), yt = mix(p.sill, p.tail, .72f);
  b.mat = lit(WHITE);
  if (k == Car::Futur || k == Car::Luxury || lod == 2) b.box({0, yf, H + .01f}, {wf * 1.8f, .05f, .03f});
  else for (float s : {-1.f, 1.f}) b.box({s * wf * .70f, yf, H + .01f}, {wf * .52f, .08f, .03f});
  b.mat = lit(RED);
  b.box({0, yt, -H - .01f}, {wf * 1.75f, k == Car::Futur ? .04f : .07f, .03f});
  if (lod < 2 && (k == Car::Sport || k == Car::Futur || k == Car::Luxury || k == Car::Patrol)) {
    b.mat = lit(k == Car::Sport ? PINK : k == Car::Patrol ? rgb(70, 110, 255) : CYAN);
    for (float s : {-1.f, 1.f}) b.box({s * W * .95f, p.sill + .03f, 0}, {.03f, .035f, I.frontZ - I.rearZ - ar * 2.3f});
  }
  if (k == Car::Patrol) {  // rojo y azul exactos: el juego los apaga y enciende
    b.mat = lit(rgb(255, 32, 40)), b.box({-.36f, T + .02f, -.35f}, {.62f, .10f, .22f});
    b.mat = lit(rgb(40, 80, 255)), b.box({.36f, T + .02f, -.35f}, {.62f, .10f, .22f});
    if (lod < 2) { b.mat = flat(rgb(226, 232, 242)); for (float s : {-1.f, 1.f}) b.box({s * (W + .002f), .72f, -.05f}, {.012f, .22f, 1.5f}); }
  }
  if (k == Car::Sport && lod < 2) { b.mat = dark; b.box({0, 1.10f, -H + .28f}, {W * 1.75f, .035f, .30f}); for (float s : {-.6f, .6f}) b.box({s, 1.0f, -H + .30f}, {.05f, .2f, .12f}); }
  if (k == Car::Futur && lod < 2) { b.mat = gloss(rgb(70, 76, 96)); for (float s : {-1.f, 1.f}) for (float zz : {I.frontZ, I.rearZ}) b.box({s * (W - .03f), .55f, zz}, {.05f, .34f, .72f}); }
  if (k == Car::Suv && lod < 2) { b.mat = dark; for (float s : {-.62f, .62f}) b.box({s, T + .01f, -.65f}, {.05f, .05f, 2.1f}); b.mat = lit(AMBER), b.box({0, T + .02f, .52f}, {.9f, .06f, .06f}); }
  if (k == Car::Van) { b.mat = lit(CYAN); for (float s : {-1.f, 1.f}) b.box({s * W * .885f, 1.62f, -1.1f}, {.03f, .10f, 1.9f}); b.mat = dark; if (lod < 2) b.box({0, T + .05f, -1.3f}, {1.1f, .18f, 1.3f}); }
  if (k == Car::Truck) {
    b.mat = tex(T_METAL, rgb(206, 212, 226));
    b.box({0, 2.05f, -1.05f}, {W * 2, 2.1f, 5.2f}, 2.6f);
    b.mat = lit(PINK); for (float s : {-1.f, 1.f}) b.box({s * (W + .012f), 1.35f, -1.05f}, {.02f, .06f, 5.0f});
    b.mat = tex(T_POSTER, 0xFFFF, true);
    for (float s : {-1.f, 1.f}) { const float x = s * (W + .02f); const V3 a{x, 1.6f, s > 0 ? 0.6f : -2.6f}, c{x, 1.6f, s > 0 ? -2.6f : 0.6f}, u{0, 1.2f, 0}; b.quad(a, c, c + u, a + u, {.25f, .5f}, {.5f, .5f}, {.5f, 0}, {.25f, 0}); }
  }
  if (lod < 2) {  // bajos y pasos de rueda
    b.mat = flat(rgb(12, 12, 18));
    b.box({0, p.sill + .16f, 0}, {W * 1.6f, .26f, I.length * .9f}, 0, Builder::SKIP_PY);
  } else {  // de lejos las ruedas van en la misma malla
    b.mat = flat(rgb(16, 16, 22));
    for (float s : {-1.f, 1.f}) for (float zz : {I.frontZ, I.rearZ}) b.box({s * I.wheelX, I.wheel, zz}, {.24f, I.wheel * 1.7f, I.wheel * 1.7f}, 0, Builder::SKIP_PY | Builder::SKIP_NY);
  }
  return b.finish(34);
}
Model wheelModel(int kind, int lod) {
  Builder b;
  const float r = 1, w = kind == 2 ? .18f : .34f;  // radio 1: se escala al dibujar
  const int n = lod ? 7 : 12;
  for (int i = 0; i < n; ++i) {
    const float a = 2 * PI * i / n, c = 2 * PI * (i + 1) / n;
    const V3 p{0, cosf(a) * r, sinf(a) * r}, q{0, cosf(c) * r, sinf(c) * r}, x{w, 0, 0};
    b.mat = flat(rgb(20, 20, 26));
    b.quad(p - x, q - x, q + x, p + x);
    b.mat = tex(T_WHEEL, kind == 1 ? rgb(150, 150, 160) : rgb(226, 236, 255));
    b.tri(x, p + x, q + x, {.5f, .5f}, {.5f + .5f * sinf(a), .5f - .5f * cosf(a)}, {.5f + .5f * sinf(c), .5f - .5f * cosf(c)});
    if (lod == 0 || kind == 2) b.tri(x * -1, q - x, p - x, {.5f, .5f}, {.5f + .5f * sinf(c), .5f - .5f * cosf(c)}, {.5f + .5f * sinf(a), .5f - .5f * cosf(a)});
  }
  if (lod == 0 && kind == 0) { b.mat = lit(CYAN); b.tube({w + .01f, 0, 0}, {w + .03f, 0, 0}, .16f, .16f, 6, false, true); }
  return b.finish(40);
}

// Persona a mas de 28 m: cajas de cuatro caras sobre los mismos huesos y colores
Model farPersonModel() {
  Builder b;
  auto limb = [&](int bone, Mat m, V3 c, V3 s, unsigned skip = Builder::SKIP_PY | Builder::SKIP_NY) { b.boneA = (uint8_t)bone, b.mat = m, b.box(c, s, 0, skip); };
  const Mat top = tex(T_CLOTH, kTop), low = tex(T_CLOTH, kBottom), skin = flat(kSkin), hair = tex(T_CLOTH, kHair);
  limb(B_CHEST, top, {0, 1.24f, 0}, {.38f, .52f, .21f}, Builder::SKIP_NY);
  limb(B_CHEST, flat(rgb(46, 52, 64)), {0, 1.25f, 0}, {.40f, .30f, .27f}, Builder::SKIP_NY);
  limb(B_HEAD, flat(rgb(78, 86, 102)), {0, 1.71f, -.01f}, {.20f, .13f, .22f}, Builder::SKIP_NY);
  limb(B_HEAD, skin, {0, 1.60f, .02f}, {.15f, .20f, .15f}, Builder::SKIP_NY | Builder::SKIP_PY | Builder::SKIP_NZ);
  limb(B_HEAD, hair, {0, 1.66f, -.02f}, {.18f, .18f, .17f}, Builder::SKIP_NY);
  for (int k = 0; k < 2; ++k) {
    const float x = k ? -1.f : 1.f;
    limb(k ? B_ARM_R : B_ARM_L, top, {x * .235f, 1.27f, 0}, {.09f, .32f, .10f}), limb(k ? B_FORE_R : B_FORE_L, top, {x * .235f, .98f, 0}, {.08f, .34f, .08f});
    limb(k ? B_THIGH_R : B_THIGH_L, low, {x * .10f, .75f, 0}, {.16f, .50f, .17f}), limb(k ? B_SHIN_R : B_SHIN_L, low, {x * .10f, .27f, 0}, {.12f, .54f, .13f});
  }
  return b.finish(40);
}

// ---- Armas: piezas de caja y tubo. Cada una con su silueta ------------------------------------------------------
Model gunModel(Gun g, int lod) {
  if (lod == 2) {  // a mas de 12 m: el cuerpo y el cargador, con los dos colores que mas pesan
    const Model m = gunModel(g, 1);
    float z0 = 1e9f, z1 = -1e9f;
    size_t a = 0, c = 0;
    for (size_t i = 0; i < m.parts.size(); ++i) { for (const Vtx& v : m.parts[i].v) z0 = fminf(z0, v.p.z), z1 = fmaxf(z1, v.p.z); if (m.parts[i].v.size() > m.parts[a].v.size()) a = i; }
    c = a ? 0 : m.parts.size() - 1;
    for (size_t i = 0; i < m.parts.size(); ++i) if (i != a && m.parts[i].v.size() > m.parts[c].v.size()) c = i;
    Builder f;
    f.mat = m.parts[a].mat, f.box({0, .045f, (z0 + z1) / 2}, {.05f, .065f, z1 - z0});
    f.mat = m.parts[c].mat, f.box({0, -.05f, kGun[(int)g].mag > 10 ? .10f : 0}, {.035f, .13f, .06f}, 0, Builder::SKIP_PY);
    return f.finish(40);
  }
  Builder b;
  const uint16_t blk = rgb(34, 36, 46), tan_ = rgb(150, 126, 92), poly = rgb(48, 52, 64);
  auto B = [&](uint16_t c, float x, float y, float z, float w, float h, float d) { b.mat = flat(c), b.box({x, y, z}, {w, h, d}); };
  auto L = [&](uint16_t c, float x, float y, float z, float w, float h, float d) { b.mat = lit(c), b.box({x, y, z}, {w, h, d}); };
  auto Tb = [&](uint16_t c, float y, float z0, float z1, float r, float r2 = 0) { b.mat = flat(c), b.tube({0, y, z0}, {0, y, z1}, r, r2 > 0 ? r2 : r, lod ? 4 : 6, true, true); };
  auto grip = [&](uint16_t c, float z = 0, float tilt = .03f) { b.mat = flat(c); b.xf = translate({0, -.045f, z}) * rotX(tilt * 6); b.box({0, 0, 0}, {.034f, .11f, .05f}); b.xf = M4{}; };
  // Cargador recto o curvo: cada tramo empieza donde acaba el anterior
  auto mag = [&](uint16_t c, float y, float z, float h, float d, float tilt, int seg = 1) {
    b.mat = flat(c);
    const float L = h / (float)seg;
    for (int i = 0; i < seg; ++i) {
      const float a = seg > 1 ? tilt * (.35f + .65f * (float)i / (float)(seg - 1)) : tilt;
      b.xf = translate({0, y, z}) * rotX(-a), b.box({0, -L / 2, 0}, {.026f, L * 1.12f, d});
      y -= L * cosf(a), z += L * sinf(a);
    }
    b.xf = M4{};
  };
  switch (g) {
    case Gun::Fists: B(DARK, 0, 0, 0, .001f, .001f, .001f); break;
    case Gun::Knife: B(blk, 0, 0, -.02f, .026f, .034f, .12f), B(rgb(180, 190, 206), 0, .004f, .13f, .008f, .034f, .18f), L(CYAN, 0, .020f, .13f, .009f, .005f, .17f); break;
    case Gun::Baton: B(blk, 0, 0, 0, .036f, .036f, .18f), L(VIOLET, 0, 0, .36f, .026f, .026f, .54f), B(STEEL, 0, 0, .10f, .05f, .05f, .03f), B(STEEL, 0, 0, .62f, .034f, .034f, .02f); break;
    case Gun::Glock17: B(blk, 0, .038f, .06f, .030f, .040f, .19f), grip(poly), B(poly, 0, .008f, .06f, .024f, .022f, .12f); break;
    case Gun::Usp: B(GUNMETAL, 0, .042f, .065f, .032f, .048f, .20f), grip(poly), B(poly, 0, .008f, .07f, .026f, .024f, .14f), Tb(blk, .042f, .16f, .24f, .016f); break;
    case Gun::M1911: B(rgb(150, 154, 164), 0, .040f, .06f, .026f, .040f, .22f), grip(WOOD, -.004f), B(rgb(130, 134, 144), 0, .010f, .06f, .024f, .022f, .13f), Tb(blk, .040f, .17f, .185f, .011f); break;
    case Gun::P250: B(rgb(90, 84, 74), 0, .040f, .05f, .032f, .046f, .175f), grip(tan_), B(tan_, 0, .008f, .06f, .026f, .026f, .11f); break;
    case Gun::Revolver: Tb(STEEL, .046f, .06f, .24f, .013f), B(GUNMETAL, 0, .034f, .02f, .024f, .052f, .10f), Tb(rgb(160, 166, 180), .030f, -.004f, .058f, .026f), grip(WOOD, -.03f, .05f); break;
    case Gun::Magnum: Tb(rgb(190, 196, 210), .052f, .06f, .34f, .017f), B(rgb(170, 176, 190), 0, .032f, .20f, .018f, .020f, .26f), B(rgb(150, 156, 170), 0, .038f, .02f, .028f, .062f, .11f), Tb(rgb(200, 206, 218), .032f, -.006f, .064f, .030f), grip(rgb(40, 30, 34), -.03f, .05f), L(RED, 0, .072f, .33f, .006f, .012f, .012f); break;
    case Gun::Mp40: Tb(blk, .045f, -.05f, .24f, .022f), Tb(blk, .045f, .24f, .42f, .010f), grip(poly), mag(GUNMETAL, .03f, .19f, .22f, .034f, 0), B(GUNMETAL, .018f, .02f, -.17f, .008f, .012f, .24f), B(GUNMETAL, -.018f, .02f, -.17f, .008f, .012f, .24f), B(blk, 0, .0f, -.29f, .05f, .09f, .012f); break;
    case Gun::Mp5: Tb(blk, .05f, -.06f, .20f, .024f), B(blk, 0, .02f, .06f, .036f, .05f, .22f), Tb(poly, .038f, .20f, .36f, .026f), Tb(blk, .045f, .36f, .43f, .011f), grip(poly), mag(GUNMETAL, .0f, .13f, .19f, .03f, .35f, 3), B(poly, 0, .035f, -.20f, .03f, .07f, .24f); break;
    case Gun::Ump45: B(poly, 0, .045f, .06f, .046f, .078f, .34f), Tb(blk, .05f, .23f, .32f, .014f), grip(poly), mag(poly, .01f, .12f, .20f, .046f, 0), B(blk, 0, .095f, .05f, .02f, .014f, .30f), B(poly, 0, .055f, -.22f, .02f, .02f, .24f), B(poly, 0, .02f, -.33f, .026f, .11f, .02f); break;
    case Gun::Vector: B(blk, 0, .05f, .08f, .044f, .07f, .30f), B(blk, 0, -.01f, .15f, .042f, .09f, .10f), mag(poly, -.03f, .14f, .16f, .034f, 0), grip(poly), Tb(blk, .02f, .22f, .34f, .017f), B(poly, 0, .06f, -.17f, .02f, .02f, .22f), B(poly, 0, .03f, -.27f, .026f, .10f, .02f), L(CYAN, 0, .092f, .08f, .012f, .010f, .10f); break;
    case Gun::P90: B(poly, 0, .02f, -.02f, .056f, .12f, .40f), B(rgb(110, 90, 60), 0, .092f, -.02f, .044f, .026f, .32f), Tb(blk, .045f, .18f, .28f, .013f), B(blk, 0, .13f, .08f, .03f, .03f, .10f), B(poly, 0, -.05f, .10f, .04f, .06f, .05f); break;
    case Gun::Ak47: B(GUNMETAL, 0, .045f, .06f, .040f, .060f, .30f), B(WOOD, 0, .045f, .31f, .044f, .046f, .20f), Tb(blk, .040f, .40f, .66f, .010f), Tb(WOOD, .072f, .22f, .42f, .014f), B(blk, 0, .075f, .62f, .008f, .05f, .012f), grip(WOOD), mag(rgb(70, 54, 46), .015f, .17f, .23f, .046f, .55f, 4), b.mat = flat(WOOD), b.xf = translate({0, .015f, -.24f}) * rotX(-.12f), b.box({0, 0, 0}, {.034f, .085f, .30f}), b.xf = M4{}; break;
    case Gun::M4a1: B(blk, 0, .045f, .05f, .040f, .062f, .26f), B(poly, 0, .048f, .30f, .046f, .052f, .24f), Tb(blk, .050f, .42f, .60f, .010f), B(blk, 0, .094f, .10f, .022f, .018f, .32f), B(blk, 0, .10f, .44f, .010f, .05f, .02f), grip(poly), mag(GUNMETAL, .012f, .13f, .19f, .058f, .22f, 2), Tb(blk, .045f, -.24f, -.08f, .015f), B(poly, 0, .03f, -.25f, .034f, .10f, .16f); break;
    case Gun::ScarL: B(tan_, 0, .055f, .12f, .048f, .068f, .44f), B(poly, 0, .012f, .05f, .036f, .04f, .22f), Tb(blk, .050f, .34f, .56f, .012f), B(blk, 0, .096f, .12f, .024f, .014f, .44f), Tb(blk, .125f, .0f, .16f, .022f), grip(poly), mag(tan_, .0f, .14f, .19f, .058f, .15f, 2), B(tan_, 0, .035f, -.22f, .040f, .11f, .24f), B(poly, 0, .035f, -.35f, .044f, .13f, .02f); break;
    case Gun::Famas: B(poly, 0, .045f, -.08f, .046f, .080f, .48f), B(poly, 0, .05f, .26f, .044f, .054f, .22f), Tb(blk, .05f, .36f, .54f, .012f), b.mat = flat(blk), b.xf = translate({0, .135f, .06f}), b.box({0, 0, 0}, {.016f, .018f, .44f}), b.xf = M4{}, B(blk, 0, .11f, -.15f, .016f, .06f, .02f), B(blk, 0, .11f, .27f, .016f, .06f, .02f), grip(poly, .04f), mag(GUNMETAL, .01f, -.14f, .18f, .055f, 0); break;
    case Gun::G36: B(poly, 0, .045f, .05f, .044f, .070f, .32f), B(poly, 0, .042f, .32f, .048f, .056f, .24f), Tb(blk, .048f, .43f, .62f, .011f), B(blk, 0, .135f, .10f, .030f, .034f, .30f), B(blk, 0, .10f, -.02f, .02f, .05f, .03f), B(blk, 0, .10f, .22f, .02f, .05f, .03f), grip(poly), mag(rgb(96, 104, 124), .01f, .15f, .21f, .056f, .4f, 3), B(poly, 0, .06f, -.22f, .022f, .024f, .24f), B(poly, 0, .025f, -.34f, .032f, .12f, .03f), L(RED, 0, .135f, .255f, .018f, .018f, .006f); break;
    case Gun::Awp: B(rgb(86, 108, 78), 0, .02f, -.02f, .050f, .085f, .56f), B(rgb(86, 108, 78), 0, .01f, -.36f, .044f, .13f, .24f), Tb(blk, .062f, .10f, .86f, .013f), B(blk, 0, .062f, .88f, .034f, .026f, .07f), Tb(blk, .125f, -.12f, .20f, .024f), Tb(blk, .125f, .20f, .27f, .034f), L(CYAN, 0, .125f, .272f, .040f, .040f, .004f), mag(blk, -.02f, .12f, .10f, .07f, 0); break;
    case Gun::M24: B(rgb(96, 70, 50), 0, .015f, .0f, .042f, .055f, .62f), b.mat = flat(rgb(96, 70, 50)), b.xf = translate({0, -.02f, -.38f}) * rotX(-.12f), b.box({0, 0, 0}, {.038f, .10f, .26f}), b.xf = M4{}, Tb(blk, .052f, .06f, .82f, .011f), Tb(blk, .115f, -.10f, .18f, .020f), Tb(blk, .115f, .18f, .24f, .028f), B(STEEL, .035f, .045f, -.04f, .05f, .012f, .012f); break;
    case Gun::Dmr: B(rgb(206, 214, 226), 0, .05f, .06f, .050f, .075f, .40f), B(blk, 0, .045f, .36f, .040f, .045f, .24f), Tb(blk, .05f, .46f, .76f, .012f), B(blk, 0, .05f, .78f, .03f, .03f, .06f), Tb(blk, .125f, -.04f, .20f, .022f), L(PINK, 0, .125f, .204f, .036f, .036f, .004f), grip(poly), mag(blk, .01f, .16f, .15f, .066f, .1f), B(rgb(206, 214, 226), 0, .03f, -.24f, .036f, .12f, .24f), L(PINK, .026f, .05f, .06f, .004f, .010f, .30f), L(PINK, -.026f, .05f, .06f, .004f, .010f, .30f); break;
    case Gun::Pump: Tb(blk, .058f, .10f, .68f, .014f), Tb(blk, .026f, .10f, .58f, .013f), B(GUNMETAL, 0, .04f, .02f, .042f, .066f, .22f), b.mat = flat(poly), b.tube({0, .026f, .30f}, {0, .026f, .47f}, .028f, .028f, lod ? 4 : 6, true, true), grip(poly, -.02f, .05f), b.mat = flat(poly), b.xf = translate({0, .005f, -.24f}) * rotX(-.14f), b.box({0, 0, 0}, {.036f, .09f, .28f}), b.xf = M4{}; break;
    case Gun::Double:
      b.mat = flat(rgb(90, 96, 110));
      for (float x : {-.018f, .018f}) b.tube({x, .05f, .06f}, {x, .05f, .62f}, .017f, .017f, lod ? 4 : 6, true, true);
      B(STEEL, 0, .035f, .02f, .048f, .06f, .12f), B(WOOD, 0, .022f, .24f, .046f, .032f, .24f);
      b.mat = flat(WOOD), b.xf = translate({0, .0f, -.19f}) * rotX(-.18f), b.box({0, 0, 0}, {.036f, .08f, .32f}), b.xf = M4{};
      break;
    case Gun::Plasma: B(rgb(70, 74, 92), 0, .05f, .02f, .060f, .095f, .40f), B(rgb(206, 214, 230), 0, .075f, .10f, .070f, .030f, .50f), Tb(blk, .045f, .22f, .56f, .024f), L(CYAN, 0, .04f, .32f, .064f, .03f, .20f), b.mat = lit(CYAN), b.tube({0, .045f, .56f}, {0, .045f, .60f}, .032f, .020f, 6, true, true), grip(poly), B(rgb(70, 74, 92), 0, .02f, -.26f, .042f, .13f, .20f), L(CYAN, 0, .095f, -.06f, .03f, .012f, .12f), mag(rgb(206, 214, 230), .0f, .12f, .12f, .08f, 0); break;
    case Gun::Pulse: B(rgb(206, 214, 230), 0, .045f, .06f, .052f, .075f, .30f), Tb(rgb(70, 74, 92), .045f, .20f, .36f, .030f), grip(poly), mag(rgb(70, 74, 92), .0f, .13f, .14f, .05f, .1f), b.mat = lit(VIOLET);
      for (int i = 0; i < 3; ++i) b.tube({0, .045f, .22f + i * .05f}, {0, .045f, .235f + i * .05f}, .036f, .036f, 6, true, true);
      B(poly, 0, .04f, -.16f, .03f, .05f, .16f); break;
    case Gun::Blaster: B(rgb(206, 214, 230), 0, .045f, .06f, .044f, .060f, .22f), Tb(rgb(70, 74, 92), .045f, .17f, .27f, .020f, .028f), L(AMBER, 0, .045f, .10f, .048f, .016f, .12f), b.mat = lit(AMBER), b.tube({0, .045f, .27f}, {0, .045f, .285f}, .026f, .018f, 6, true, true), grip(poly); break;
    default: break;
  }
  return b.finish(40);
}

// ---- Combatientes -------------------------------------------------------------------------------------------------------
// En esta ciudad no hay civiles: los ocho cuerpos llevan chaleco, portacargadores, cinturon con pistolera, rodilleras y
// algo en la cabeza. Lo luminoso es siempre CYAN: al dibujar se cambia por el color de la faccion.
Model personModel(int v, int lod) {
  static const struct { float build; uint8_t hair; bool sleeve, cap; uint8_t uniform; } S[kPeople] = {{1.02f, 0, true, false, 0}, {.92f, 1, false, false, 0}, {1.16f, 0, true, false, 0}, {.96f, 0, true, false, 0}, {1.06f, 0, true, true, 0}, {.95f, 0, true, false, 0}, {1.05f, 0, true, false, 2}, {.97f, 0, true, false, 2}};
  HumanSpec s{kSkin, kHair, kTop, kBottom, kShoe, S[v].build, S[v].hair, S[v].sleeve, S[v].cap, S[v].uniform};
  Model m = buildHuman(s, lod);
  Builder b;
  const float f = s.build;
  static const uint16_t VEST[kPeople] = {rgb(46, 52, 64), rgb(66, 44, 52), rgb(92, 84, 66), rgb(38, 40, 56), rgb(70, 78, 58), rgb(214, 220, 232), rgb(46, 52, 64), rgb(60, 48, 70)};
  const Mat vest = flat(VEST[v]), dark = flat(rgb(26, 28, 36)), plate = flat(v == 5 ? rgb(230, 236, 246) : rgb(78, 86, 102)), glow = lit(CYAN);
  auto box = [&](int bone, Mat q, V3 c, V3 z) { b.boneA = (uint8_t)bone, b.mat = q, b.box(c, z); };
  // Chaleco: es lo que se reconoce de lejos
  if (v < 6 || lod == 2) box(B_CHEST, vest, {0, 1.27f, .006f}, {.345f * f, lod == 2 ? .34f : .30f, .262f * f});
  else box(B_CHEST, vest, {0, 1.25f, -.15f * f}, {.24f, .30f, .09f});
  if (lod == 2) {
    if (v < 6) box(B_HEAD, v == 1 ? dark : v == 4 ? vest : plate, {0, v == 3 ? 1.60f : 1.70f, v == 3 ? .07f : -.01f}, {.19f, v == 3 ? .06f : .13f, v == 3 ? .09f : .22f});
    for (int k = 0; k < 2; ++k) box(k ? B_SHIN_R : B_SHIN_L, plate, {(k ? -1.f : 1.f) * .101f, .485f, .058f}, {.115f, .14f, .045f});
    merge(m, b.finish(40));
    return m;
  }
  // Portacargadores, hombreras del arnes, cinturon, pistolera y rodilleras
  box(B_CHEST, dark, {0, 1.165f, .150f * f}, {.25f, .10f, .055f});
  if (lod == 0) for (float x : {-.082f, 0.f, .082f}) box(B_CHEST, vest, {x, 1.215f, .158f * f}, {.055f, .05f, .045f});
  box(B_CHEST, glow, {.095f, 1.375f, .137f * f}, {.075f, .022f, .012f});
  box(B_PELVIS, dark, {0, .955f, 0}, {.345f * f, .055f, .245f * f});
  box(B_THIGH_R, dark, {-.185f * f, .80f, .01f}, {.055f, .17f, .10f});
  for (int k = 0; k < 2; ++k) { const float x = k ? -1.f : 1.f; box(k ? B_SHIN_R : B_SHIN_L, plate, {x * .101f, .485f, .058f}, {.115f, .14f, .045f}); }
  switch (v) {
    case 0:  // infiltrado: pasamontanas y auriculares
      box(B_HEAD, dark, {0, 1.578f, .052f}, {.135f, .085f, .105f}), box(B_HEAD, plate, {.093f, 1.645f, 0}, {.030f, .07f, .06f}), box(B_HEAD, glow, {.110f, 1.645f, 0}, {.006f, .03f, .03f});
      box(B_CHEST, plate, {0, 1.29f, -.155f * f}, {.22f, .24f, .06f});
      break;
    case 1:  // asaltante: cresta, mascara de gas, hombrera de chapa, brazo protesico y bandolera
      for (int i = 0; i < 4; ++i) box(B_HEAD, glow, {0, 1.795f - (float)(i * i) * .008f, .05f - (float)i * .05f}, {.022f, .075f, .055f});
      box(B_HEAD, dark, {0, 1.572f, .070f}, {.105f, .075f, .085f});
      for (float x : {-.05f, .05f}) box(B_HEAD, plate, {x, 1.556f, .118f}, {.045f, .045f, .035f});
      box(B_ARM_L, plate, {.222f, 1.41f, -.01f}, {.13f, .11f, .16f}), box(B_FORE_R, plate, {-.220f, 1.04f, -.002f}, {.084f, .20f, .084f}), box(B_FORE_R, glow, {-.264f, 1.06f, 0}, {.006f, .12f, .02f});
      b.boneA = B_CHEST, b.mat = flat(rgb(150, 120, 70)), b.xf = translate({0, 1.28f, .148f * f}) * rotZ(.78f), b.box({0, 0, 0}, {.40f, .045f, .02f}), b.xf = M4{};
      break;
    case 2:  // pesado: casco de obra blindado, mochila de municion y hombreras
      box(B_HEAD, plate, {0, 1.715f, -.008f}, {.195f, .105f, .235f}), box(B_HEAD, plate, {0, 1.672f, .118f}, {.175f, .018f, .06f}), box(B_HEAD, glow, {0, 1.742f, .112f}, {.05f, .035f, .02f});
      box(B_CHEST, dark, {0, 1.26f, -.195f * f}, {.29f, .40f, .14f}), box(B_CHEST, glow, {0, 1.40f, -.268f * f}, {.16f, .02f, .01f});
      for (int k = 0; k < 2; ++k) { const float x = k ? -1.f : 1.f; box(k ? B_ARM_R : B_ARM_L, plate, {x * .235f, 1.41f, -.01f}, {.13f, .13f, .17f}); }
      break;
    case 3:  // explorador: visor de lado a lado y capucha
      box(B_HEAD, glow, {0, 1.655f, .092f}, {.150f, .034f, .026f}), box(B_HEAD, dark, {0, 1.69f, -.045f}, {.205f, .17f, .17f});
      b.boneA = B_CHEST, b.mat = tex(T_CLOTH, kTop);
      for (int i = 0; i < 6; ++i) { const float a = .9f + i * .72f, c = a + .72f; const V3 p{sinf(a) * .098f, 1.47f, cosf(a) * .094f}, q{sinf(c) * .098f, 1.47f, cosf(c) * .094f}, u{0, .085f, 0}; quad2(b, p, q, q + u, p + u); }
      box(B_CHEST, dark, {-.10f, 1.30f, -.16f * f}, {.07f, .34f, .06f});
      break;
    case 4:  // mercenario: gorra, panuelo, gafas y radio con antena
      box(B_HEAD, vest, {0, 1.560f, .040f}, {.145f, .06f, .120f}), box(B_HEAD, dark, {0, 1.655f, .092f}, {.142f, .036f, .024f});
      box(B_CHEST, plate, {.13f, 1.30f, -.150f * f}, {.07f, .16f, .05f}), box(B_CHEST, dark, {.15f, 1.50f, -.150f * f}, {.010f, .30f, .010f}), box(B_ARM_L, glow, {.206f, 1.30f, 0}, {.118f * sqrtf(f), .028f, .125f});
      break;
    case 5:  // guardia: casco liso con visor y armadura clara
      box(B_HEAD, plate, {0, 1.695f, -.012f}, {.190f, .150f, .230f}), box(B_HEAD, glow, {0, 1.655f, .100f}, {.155f, .040f, .020f}), box(B_HEAD, plate, {0, 1.575f, .060f}, {.130f, .070f, .095f});
      for (int k = 0; k < 2; ++k) { const float x = k ? -1.f : 1.f; box(k ? B_ARM_R : B_ARM_L, plate, {x * .222f, 1.40f, -.01f}, {.11f, .12f, .15f}), box(k ? B_FORE_R : B_FORE_L, plate, {x * .222f, 1.04f, 0}, {.088f, .17f, .088f}); }
      break;
    default:  // asalto: casco y placas de hombro
      for (int k = 0; k < 2; ++k) { const float x = k ? -1.f : 1.f; box(k ? B_ARM_R : B_ARM_L, plate, {x * .215f, 1.40f, -.01f}, {.11f, .13f, .15f}); }
      box(B_CHEST, glow, {0, 1.36f, -.20f * f}, {.14f, .02f, .012f});
      if (v == 7) box(B_HEAD, glow, {0, 1.655f, .108f}, {.13f, .030f, .020f});
      break;
  }
  merge(m, b.finish(40));
  return m;
}

// ---- Mobiliario --------------------------------------------------------------------------------------------------------------
Model propModel(PropKind k, int lod, int variant) {
  Builder b;
  const uint16_t N[4] = {CYAN, PINK, AMBER, VIOLET}, n = N[variant & 3];
  auto B = [&](Mat m, float x, float y, float z, float w, float h, float d, unsigned skip = 0) { b.mat = m, b.box({x, y, z}, {w, h, d}, m.tex >= 0 ? fmaxf(w, h) : 0, skip); };
  const Mat metal = flat(rgb(58, 62, 78)), light = flat(rgb(120, 126, 144));
  constexpr unsigned NY = Builder::SKIP_NY;
  switch (k) {
    case PropKind::Lamp:  // farola en arco con tira de luz; el brazo sale hacia +Z
      b.mat = metal;
      b.tube({0, 0, 0}, {0, 5.4f, 0}, .10f, .06f, lod ? 3 : 5, false, false);
      b.box({0, 5.45f, .75f}, {.10f, .10f, 1.7f});
      b.mat = lit(variant == 0 ? CYAN : variant == 1 ? WHITE : variant == 2 ? PINK : AMBER);
      b.box({0, 5.38f, .95f}, {.18f, .05f, 1.1f});
      if (!lod) b.box({.0f, 1.6f, .075f}, {.03f, 1.6f, .02f});
      break;
    case PropKind::Signal:
      b.mat = metal;
      b.tube({0, 0, 0}, {0, 4.4f, 0}, .08f, .06f, 4, false, false), b.box({0, 4.3f, 1.2f}, {.08f, .08f, 2.4f}), b.box({0, 4.1f, 2.3f}, {.30f, .80f, .16f}), b.box({0, 2.6f, .14f}, {.24f, .56f, .14f});
      // rojo, ambar y verde exactos: el juego apaga los que no tocan
      for (int i = 0; i < 3; ++i) { b.mat = lit(i == 0 ? rgb(255, 40, 40) : i == 1 ? rgb(255, 180, 40) : rgb(40, 255, 140)); b.box({0, 4.36f - i * .25f, 2.39f}, {.17f, .17f, .02f}); if (i != 1) b.box({0, 2.72f - i * .12f, .22f}, {.13f, .13f, .02f}); }
      break;
    case PropKind::HoloAd: {  // columna con holograma que flota
      B(metal, 0, .35f, 0, 1.1f, .7f, 1.1f, NY), B(lit(CYAN), 0, .72f, 0, .9f, .05f, .9f);
      const float u = (variant % 4) * .25f, v = (variant / 4 % 2) * .5f;
      Mat m = tex(T_POSTER, 0xFFFF, true);
      m.alpha = 190, m.twoSided = true;
      b.mat = m;
      b.quad({-1.5f, 1.3f, 0}, {1.5f, 1.3f, 0}, {1.5f, 6.1f, 0}, {-1.5f, 6.1f, 0}, {u + .004f, v + .49f}, {u + .246f, v + .49f}, {u + .246f, v + .01f}, {u + .004f, v + .01f});
      break;
    }
    case PropKind::Billboard: {
      b.mat = metal;
      b.tube({0, 0, 0}, {0, 5.2f, 0}, .16f, .13f, lod ? 4 : 6, false, false);
      b.box({0, 7.2f, 0}, {6.2f, 3.4f, .3f});
      const float u = (variant % 4) * .25f, v = (variant / 4 % 2) * .5f;
      b.mat = tex(T_POSTER, 0xFFFF, true);
      for (float s : {1.f, -1.f}) b.quad({-2.95f * s, 5.65f, .16f * s}, {2.95f * s, 5.65f, .16f * s}, {2.95f * s, 8.75f, .16f * s}, {-2.95f * s, 8.75f, .16f * s}, {u + .004f, v + .49f}, {u + .246f, v + .49f}, {u + .246f, v + .01f}, {u + .004f, v + .01f});
      break;
    }
    case PropKind::Vending: B(flat(rgb(34, 36, 52)), 0, .95f, 0, .95f, 1.9f, .75f, NY), B(lit(n), 0, 1.78f, .38f, .85f, .14f, .02f), B(lit(rgb(200, 230, 255)), -.12f, 1.12f, .38f, .56f, .95f, .02f), B(lit(n), .32f, 1.1f, .38f, .12f, .3f, .02f); break;
    case PropKind::Bench: B(light, 0, .44f, 0, 1.7f, .07f, .45f), B(metal, -.65f, .2f, 0, .08f, .4f, .4f, NY), B(metal, .65f, .2f, 0, .08f, .4f, .4f, NY), B(light, 0, .76f, -.22f, 1.7f, .3f, .05f), B(lit(CYAN), 0, .39f, .2f, 1.6f, .03f, .03f); break;
    case PropKind::Bin: b.mat = metal; b.tube({0, 0, 0}, {0, .95f, 0}, .24f, .28f, lod ? 4 : 6, false, true); B(lit(rgb(90, 255, 170)), 0, .84f, .27f, .2f, .05f, .02f); break;
    case PropKind::Planter: B(flat(rgb(74, 78, 96)), 0, .3f, 0, 1.6f, .6f, .9f, NY), B(lit(variant == 1 ? PINK : CYAN), 0, .08f, 0, 1.64f, .05f, .94f), B(tex(T_LEAF, rgb(120, 220, 190)), 0, .85f, 0, 1.4f, .6f, .7f, NY); break;
    case PropKind::Tree:
    case PropKind::Palm: {
      const bool palm = k == PropKind::Palm;
      const float h = palm ? 6.4f : 3.0f;
      b.mat = tex(T_BARK, rgb(150, 130, 150));
      b.tube({0, 0, 0}, {palm ? .35f : 0, h, 0}, .19f, .10f, lod ? 3 : 5, false, false);
      Mat leaf = tex(T_LEAF, variant == 1 ? rgb(255, 120, 210) : variant == 2 ? rgb(110, 210, 255) : rgb(120, 230, 170));
      leaf.twoSided = true;
      if (palm) leaf.tex = T_SAND;
      b.mat = leaf;
      if (palm)
        for (int i = 0; i < (lod ? 5 : 8); ++i) { const float a = i * 2 * PI / (lod ? 5 : 8); const V3 o{.35f, h, 0}, d{sinf(a), 0, cosf(a)}, s{cosf(a) * .42f, 0, -sinf(a) * .42f}, m = o + d * 1.2f + V3{0, .35f, 0}, e = o + d * 2.3f + V3{0, -.7f, 0}; b.quad(o - s * .5f, o + s * .5f, m + s, m - s, {0, 0}, {1, 0}, {1, .5f}, {0, .5f}), b.quad(m - s, m + s, e + s * .4f, e - s * .4f, {0, .5f}, {1, .5f}, {1, 1}, {0, 1}); }
      else
        for (int i = 0; i < (lod == 2 ? 2 : lod ? 3 : 5); ++i) { const float a = i * 1.2f, r = 1.7f - (i > 2 ? .4f : 0), y = h + .5f + (i > 2 ? 1.1f : 0); const V3 s{sinf(a) * r, 0, cosf(a) * r}; b.quad(V3{0, y - 1.2f, 0} - s, V3{0, y - 1.2f, 0} + s, V3{0, y + 1.5f, 0} + s, V3{0, y + 1.5f, 0} - s); }
      break;
    }
    case PropKind::Pine: {
      b.mat = tex(T_BARK, rgb(120, 110, 120));
      b.tube({0, -.5f, 0}, {0, 2, 0}, .2f, .16f, lod ? 3 : 5, false, false);
      const uint16_t c = variant == 1 ? rgb(40, 74, 70) : rgb(34, 62, 56);
      for (int i = 0; i < (lod == 2 ? 1 : lod ? 2 : 3); ++i) { b.mat = tex(T_GRASS, c == 0 ? c : rgb(150 + i * 25, 190 + i * 20, 180 + i * 20)); const float y = lod == 2 ? 1.2f : 1.4f + i * 2.1f, r = lod == 2 ? 2.0f : 2.2f - i * .55f; b.tube({0, y, 0}, {0, y + (lod == 2 ? 7.4f : 3.4f), 0}, r, .02f, lod == 2 ? 4 : lod ? 5 : 7, false, false); }
      break;
    }
    case PropKind::Shelter: B(metal, 0, 2.6f, -.2f, 4.2f, .12f, 1.8f), B(lit(CYAN), 0, 2.52f, .68f, 4.0f, .05f, .05f), B(light, 0, .5f, -.7f, 3.0f, .07f, .45f);
      for (float x : {-2.f, 2.f}) B(metal, x, 1.3f, -.95f, .1f, 2.6f, .1f, NY);
      { Mat g = gloss(rgb(80, 120, 160)); g.alpha = 110, g.twoSided = true; b.mat = g; b.quad({-2, .3f, -.98f}, {2, .3f, -.98f}, {2, 2.4f, -.98f}, {-2, 2.4f, -.98f}); }
      { Mat m = tex(T_POSTER, 0xFFFF, true); m.twoSided = true; b.mat = m; b.quad({2.02f, .5f, .5f}, {2.02f, .5f, -.8f}, {2.02f, 2.3f, -.8f}, {2.02f, 2.3f, .5f}, {.5f, .49f}, {.75f, .49f}, {.75f, .01f}, {.5f, .01f}); }
      break;
    case PropKind::Barrier: B(flat(rgb(150, 152, 164)), 0, .45f, 0, 1.9f, .9f, .4f, NY), B(lit(AMBER), 0, .72f, .21f, 1.7f, .12f, .02f), B(lit(AMBER), 0, .72f, -.21f, 1.7f, .12f, .02f); break;
    case PropKind::Container: { const uint16_t c[4] = {rgb(60, 120, 160), rgb(170, 60, 80), rgb(150, 130, 70), rgb(90, 80, 130)}; B(tex(T_METAL, c[variant & 3]), 0, 1.3f, 0, 2.44f, 2.6f, 6.06f, NY); B(lit(n), 0, 2.45f, 3.04f, 1.2f, .06f, .02f); break; }
    case PropKind::Dumpster: B(flat(variant & 1 ? rgb(50, 90, 96) : rgb(76, 62, 90)), 0, .62f, 0, 1.7f, 1.15f, .95f, NY), B(flat(rgb(36, 38, 50)), 0, 1.24f, -.06f, 1.74f, .1f, 1.05f); break;
    case PropKind::Antenna: b.mat = metal; b.tube({0, 0, 0}, {0, 13, 0}, .3f, .06f, 4, false, false); B(lit(RED), 0, 13.1f, 0, .3f, .3f, .3f); break;
    case PropKind::Pipes: b.mat = tex(T_METAL, rgb(150, 156, 176)); for (int i = 0; i < 3; ++i) b.tube({-1.6f, .25f + i * .5f, 0}, {1.6f, .25f + i * .5f, 0}, .19f, .19f, lod ? 4 : 6, true, true); B(metal, 0, .8f, 0, .14f, 1.6f, .5f, NY); break;
    case PropKind::Crates: B(tex(T_TILES, rgb(150, 160, 190)), 0, .45f, 0, .9f, .9f, .9f, NY), B(tex(T_TILES, rgb(190, 160, 130)), .3f, 1.2f, .05f, .62f, .6f, .62f, NY), B(tex(T_TILES, rgb(120, 140, 170)), -.75f, .3f, .35f, .6f, .6f, .6f, NY); break;
    case PropKind::Bollard: b.mat = metal; b.tube({0, 0, 0}, {0, .85f, 0}, .11f, .11f, lod ? 3 : 5, false, true); B(lit(AMBER), 0, .74f, 0, .24f, .06f, .24f); break;
    case PropKind::Rock: b.mat = tex(T_ROCK, rgb(120, 112, 134)); b.tube({0, -.5f, 0}, {.2f, .7f, .1f}, 1.5f, 1.0f, lod ? 4 : 6, false, false), b.tube({.2f, .7f, .1f}, {.1f, 1.4f, 0}, 1.0f, .35f, lod ? 4 : 6, false, true); break;
    case PropKind::Fountain: b.mat = flat(rgb(110, 114, 136)); b.mat.twoSided = true; b.tube({0, 0, 0}, {0, .55f, 0}, 2.5f, 2.5f, lod ? 6 : 10, false, false); b.mat = lit(rgb(40, 150, 210)); b.tube({0, .40f, 0}, {0, .42f, 0}, 2.3f, 2.3f, lod ? 6 : 10, false, true); B(light, 0, 1.0f, 0, .4f, 2.0f, .4f); { Mat m = add(CYAN); m.twoSided = true; b.mat = m; for (int i = 0; i < 2; ++i) { const V3 s = i ? V3{.9f, 0, 0} : V3{0, 0, .9f}; b.quad(V3{0, 1.6f, 0} - s, V3{0, 1.6f, 0} + s, V3{0, 4.2f, 0} + s * .4f, V3{0, 4.2f, 0} - s * .4f, {.7f, 1}, {.7f, 1}, {.05f, 0}, {.05f, 0}); } } break;
    case PropKind::Dish: b.mat = metal; b.tube({0, -.3f, 0}, {0, 2.4f, 0}, .22f, .16f, 4, false, false); b.mat = flat(rgb(170, 176, 196)); b.mat.twoSided = true; b.tube({0, 2.5f, .1f}, {0, 3.0f, .8f}, .3f, 1.6f, lod ? 6 : 9, true, false); B(lit(RED), 0, 3.2f, 1.2f, .12f, .12f, .12f); break;
    case PropKind::Drum: { const uint16_t c[4] = {rgb(60, 110, 150), rgb(170, 90, 50), rgb(90, 130, 70), rgb(120, 60, 110)}; b.mat = tex(T_METAL, c[variant & 3]); b.tube({0, 0, 0}, {0, 1, 0}, .36f, .36f, lod ? 5 : 8, false, true); b.tube({.75f, 0, .2f}, {.75f, 1, .2f}, .36f, .36f, lod ? 5 : 8, false, true); break; }
    case PropKind::Sign: { b.mat = metal; b.tube({0, 0, 0}, {0, 2.9f, 0}, .05f, .05f, 3, false, false); const float v = (3 + (variant & 3) * 4) / 16.f; Mat m = tex(variant & 1 ? T_SIGN1 : T_SIGN0, 0xFFFF, true); m.twoSided = true; b.mat = m; b.quad({-.75f, 2.4f, .06f}, {.75f, 2.4f, .06f}, {.75f, 2.9f, .06f}, {-.75f, 2.9f, .06f}, {0, v + .06f}, {1, v + .06f}, {1, v}, {0, v}); break; }
    default: break;
  }
  return b.finish(k == PropKind::Rock ? 60 : 40);
}
Model itemModel(int kind) {
  Builder b;
  auto B = [&](Mat m, float x, float y, float z, float w, float h, float d) { b.mat = m, b.box({x, y, z}, {w, h, d}); };
  switch (kind) {
    case 0: B(flat(rgb(44, 48, 62)), 0, .24f, 0, .9f, .44f, .55f), B(flat(rgb(84, 90, 110)), 0, .47f, 0, .94f, .06f, .59f), B(lit(CYAN), 0, .28f, .28f, .6f, .06f, .02f), B(lit(CYAN), 0, .28f, -.28f, .6f, .06f, .02f), B(lit(AMBER), 0, .51f, 0, .3f, .02f, .3f); break;
    case 1: B(flat(rgb(58, 54, 66)), 0, .13f, 0, .56f, .24f, .32f), B(flat(rgb(40, 38, 50)), 0, .27f, 0, .3f, .06f, .06f), B(lit(PINK), 0, .15f, .165f, .4f, .03f, .01f), B(lit(PINK), 0, .15f, -.165f, .4f, .03f, .01f); break;
    case 2: B(flat(rgb(226, 234, 244)), 0, .12f, 0, .34f, .2f, .22f), B(lit(rgb(90, 255, 170)), 0, .225f, 0, .16f, .012f, .05f), B(lit(rgb(90, 255, 170)), 0, .225f, 0, .05f, .012f, .16f); break;
    case 3: B(flat(rgb(50, 54, 72)), 0, .55f, 0, .8f, 1.1f, .5f), B(lit(rgb(40, 160, 220)), 0, 1.35f, .02f, .74f, .46f, .04f), B(flat(rgb(30, 32, 44)), 0, 1.35f, -.02f, .84f, .56f, .05f), B(lit(CYAN), 0, .75f, .26f, .6f, .03f, .02f); break;
    case 4: { Mat m = add(CYAN); m.twoSided = true; b.mat = m; for (int i = 0; i < 3; ++i) { const float a = i * PI / 3; const V3 s{sinf(a) * .5f, 0, cosf(a) * .5f}; b.quad(s * -1, s, s + V3{0, 26, 0}, s * -1 + V3{0, 26, 0}, {.75f, 1}, {.75f, 1}, {.0f, 0}, {.0f, 0}); } break; }
    default: B(flat(rgb(60, 64, 82)), 0, 0, 0, .7f, .18f, .7f), B(lit(RED), 0, -.03f, .36f, .2f, .06f, .02f); for (int i = 0; i < 4; ++i) B(flat(rgb(120, 126, 146)), i & 1 ? .5f : -.5f, .1f, i & 2 ? .5f : -.5f, .5f, .02f, .5f); break;
  }
  return b.finish(40);
}
}  // namespace nr
