// Vehiculos por lofting: secciones transversales a lo largo del eje Z (frente = +Z).
#include "gp4/models.h"
#include "gp4/mesh.h"
#include <algorithm>
namespace gp4 {
namespace {
struct Prof {  // todo en metros
  float L, W, wheelR, frontZ, rearZ;
  float hoodF, hoodR, belt, deck, sill;              // alturas
  float wsBase, wsTop, roofR, rwBase, roofH, roofW;  // cabina: z de parabrisas/luneta, techo
  bool bed;                                          // pickup: caja abierta
  float glassTop = 1;                                // fraccion acristalada del lateral
  int windows = 0;                                   // 0: turismo; 1: solo puertas delanteras; >1: hilera de ventanas
  bool opaque = false;                               // cristales tintados: sin interior
};
#ifdef GP4_CAR_VARIANTS  // catalogo de GTA VI The Single Edition: el mismo torneado con medidas y rasgos de cada modelo
struct CarTrait {
  float lamp = .4f, tail = .4f;       // desde que fraccion del ancho hay faro y piloto
  int grille = 0;                     // 0 cromo al centro, 1 oscura entera, 2 cerrada, 3 cromada entera, 4 doble
  int tailBar = 0;                    // 1: piloto corrido de lado a lado
  int spoiler = 0, rack = 0, spare = 0, scoop = 0, steps = 0, stripe = 0, ladder = 0;
  uint16_t roof = 0;                  // techo de otro color (0 = el de la carroceria)
  bool open = false;                  // descapotable
  uint16_t seat = 0x4A49;
};
const Prof* gProf = nullptr;
CarTrait gTrait;
// Puertas que se abren: en la malla cercana sus piezas llevan hueso (1 y 2 delanteras, 3 y 4 traseras; izquierda y derecha). Sin
// matrices de hueso la malla es la de siempre, con todo cerrado.
struct CarDoors {
  float za = 0, zb = 0, zc = 0, zd = 0;  // delantera: bisagra y borde trasero; trasera: lo mismo. za = zb: no hay
  float hx = 0, sill = 0, belt = 0, roof = 0;
};
CarDoors carDoors(CarKind k);
#endif
Prof prof(CarKind k) {
#ifdef GP4_CAR_VARIANTS
  if (gProf) return *gProf;
#endif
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
    case CarKind::Sport:
      return {4.40f, 1.90f, .34f, 1.32f,  -1.30f, .62f,  .82f, .84f, .92f,
              .16f,  .72f,  -.10f, -.95f, -1.75f, 1.20f, .56f, false};
    case CarKind::Van:
    case CarKind::Ambulance:
      return {5.70f, 2.02f, .36f, 1.85f,  -1.75f, .98f,  1.18f, 1.22f, 1.24f,
              .30f,  2.05f, 1.15f, -2.66f, -2.74f, 2.42f, .86f, false, .72f, 1, true};
    case CarKind::Bus:
      return {11.6f, 2.50f, .50f, 3.55f,  -3.20f, 1.12f, 1.16f, 1.18f, 1.18f,
              .34f,  5.68f, 5.46f, -5.60f, -5.70f, 3.10f, 1.12f, false, .66f, 8, true};
    case CarKind::Truck:
      return {7.80f, 2.35f, .48f, 2.65f,  -2.25f, 1.20f, 1.34f, 1.36f, 1.02f,
              .50f,  3.78f, 3.45f, 2.05f, 1.92f,  2.62f, .98f, true, .80f, 1, true};
    default:
      return {4.72f, 1.83f, .33f, 1.43f, -1.38f, .72f,  .93f, .95f, 1.02f,
              .21f,  1.00f, .24f, -.98f, -1.72f, 1.43f, .57f, false};
  }
}
#ifdef GP4_CAR_VARIANTS
CarDoors carDoors(CarKind k) {
  CarDoors d;
  if (k == CarKind::Moto) return d;
  const Prof P = prof(k);
  const float zb0 = P.wsBase, zb1 = P.rwBase;
  d.hx = P.W * .48f, d.sill = P.sill, d.belt = P.belt, d.roof = P.roofH;
  if (k == CarKind::Bus) {  // la de los pasajeros, a la derecha
    d.za = P.L * .5f - .75f, d.zb = P.L * .5f - 1.95f, d.zc = .2f, d.zd = -1.f;
    return d;
  }
  const bool two = k == CarKind::Pickup;
  d.za = zb0 - .02f;
  d.zb = mix(zb0, zb1, P.windows == 1 ? clampf(1.05f / (zb0 - zb1), 0, .85f) : two ? .60f : .43f) - .03f;
  if (P.windows == 0 && !two && k != CarKind::Sport && !(gProf && gTrait.open)) d.zc = mix(zb0, zb1, .475f) - .01f, d.zd = mix(zb0, zb1, .83f);
  return d;
}
#endif
}  // namespace
CarDims carDims(CarKind k) {
  if (k == CarKind::Moto) return {.31f, 0, .72f, -.70f, 2.10f, .76f, 1.18f};
  Prof p = prof(k);
  return {p.wheelR, p.W * .5f - .125f, p.frontZ, p.rearZ, p.L, p.W, p.roofH};
}

// Motocicleta: horquilla, deposito, asiento, motor y escape.
static Model buildMoto(const CarSpec& s, int lod) {
  Builder b;
  Mat paint, dark, chrome, lamp, tail, seat;
  paint.tex = chrome.tex = T_PAINT;
  paint.matcap = chrome.matcap = true;
  paint.color = s.paint;
  chrome.color = rgb(196, 200, 206);
  dark.color = rgb(34, 35, 38);
  lamp.color = rgb(236, 240, 244);
  tail.color = rgb(196, 26, 28);
  lamp.unlit = tail.unlit = true;
  seat.tex = T_CLOTH;
  seat.color = rgb(62, 54, 50);
  const int g = lod == 0 ? 8 : lod == 1 ? 5 : 4;
  auto tube = [&](V3 a, V3 c, float r0, float r1) { b.tube(a, c, r0, r1, lod ? 4 : 6, false, false); };
  b.mat = chrome;
  for (float x : {-.09f, .09f}) {
    tube({x, .31f, .72f}, {x, .92f, .46f}, .025f, .03f);
    if (lod < 2) tube({x, .31f, -.70f}, {x, .60f, -.30f}, .025f, .025f);
  }
  tube({.13f, .36f, .05f}, {.14f, .40f, -.80f}, .035f, .05f);
  b.mat = dark;
  tube({-.34f, .98f, .36f}, {.34f, .98f, .36f}, .018f, .018f);
  if (lod < 2)
    for (float x : {-.34f, .34f}) tube({x * .8f, .98f, .36f}, {x * 1.05f, .985f, .32f}, .024f, .024f);
  b.box({0, .47f, .05f}, {.26f, .34f, .46f});
  if (lod < 2) b.box({0, .28f, .02f}, {.18f, .10f, .5f});
  // Carroceria: secciones elipticas a lo largo de Z.
  const float z[6] = {.44f, .30f, .06f, -.14f, -.40f, -.84f}, y[6] = {.84f, .86f, .82f, .70f, .72f, .84f}, w[6] = {.10f, .17f, .18f, .14f, .14f, .06f},
              h[6] = {.08f, .13f, .15f, .09f, .07f, .04f};
  for (int i = 0; i < 5; ++i) {
    b.mat = i < 2 || i == 4 ? paint : i == 2 ? paint : seat;
    for (int k = 0; k < g; ++k) {
      const float a = 2 * PI * k / g, c = 2 * PI * (k + 1) / g;
      auto P = [&](int j, float t) { return V3{cosf(t) * w[j], y[j] + sinf(t) * h[j], z[j]}; };
      b.quad(P(i, a), P(i, c), P(i + 1, c), P(i + 1, a));
    }
  }
  b.mat = seat;
  b.box({0, .80f, -.30f}, {.27f, .07f, .56f});
  b.mat = paint;
  for (int i = 0; i < (lod < 2 ? 4 : 1); ++i) {  // guardabarros delantero
    const float a = .5f + i * .5f, c = a + .5f, r = .355f;
    b.quad({-.07f, .31f + sinf(a) * r, .72f + cosf(a) * r}, {.07f, .31f + sinf(a) * r, .72f + cosf(a) * r}, {.07f, .31f + sinf(c) * r, .72f + cosf(c) * r},
           {-.07f, .31f + sinf(c) * r, .72f + cosf(c) * r});
  }
  b.mat = lamp;
  b.box({0, .86f, .56f}, {.16f, .15f, .08f});
  b.mat = tail;
  b.box({0, .82f, -.86f}, {.14f, .06f, .04f});
  return b.finish(48);
}
// Piezas propias de furgonetas, autobuses, camiones y emergencias.
#ifdef GP4_CAR_VARIANTS
// Una tira a lo largo del costado, cortada donde empiezan y acaban las puertas
template <class F>
static void alongSide(Builder& b, const CarDoors& D, bool doors, float z0, float z1, F&& piece) {
  if (z0 > z1) std::swap(z0, z1);
  const float cut[6] = {z0, clampf(D.zd, z0, z1), clampf(D.zc, z0, z1), clampf(D.zb, z0, z1), clampf(D.za, z0, z1), z1};
  static const uint8_t B[5] = {0, 3, 0, 1, 0};
  if (!doors) return piece(z0, z1, 0);
  for (int i = 0; i < 5; ++i)
    if (cut[i + 1] - cut[i] > .004f) piece(cut[i], cut[i + 1], B[i]);
  b.boneA = 0;
}
#endif
static void carExtras(Builder& b, const CarSpec& s, const CarDims& d, int lod, float W, float yTop) {
  const float H = d.length / 2;
  Mat m;
  auto lit = [&](uint16_t c, uint8_t em) {
    Mat q;
    q.color = c;
    q.unlit = true;
    q.em = em;
    return q;
  };
  auto stripe = [&](uint16_t c, float y0, float y1, float z0, float z1, float o) {
    Mat q;
    q.color = c;
    b.mat = q;
#ifdef GP4_CAR_VARIANTS
    const bool bus = s.kind == CarKind::Bus;
    return alongSide(b, carDoors(s.kind), lod == 0, z0, z1, [&](float p0, float p1, int bone) {
      if (bus && bone) {  // la franja no cruza los huecos de las puertas, que estan solo a la derecha
        const V3 a{W + o, y0, p0}, e{W + o, y0, p1}, u{0, y1 - y0, 0};
        return b.quad(e, a, a + u, e + u);
      }
      for (float x : {1.f, -1.f}) {
        const V3 a{x * (W + o), y0, x > 0 ? p0 : p1}, e{x * (W + o), y0, x > 0 ? p1 : p0}, u{0, y1 - y0, 0};
        b.boneA = (uint8_t)(bone ? bone + (x < 0) : 0);
        b.quad(e, a, a + u, e + u);
      }
      b.boneA = 0;
    });
#endif
    for (float x : {1.f, -1.f}) {
      const V3 a{x * (W + o), y0, x > 0 ? z0 : z1}, e{x * (W + o), y0, x > 0 ? z1 : z0}, u{0, y1 - y0, 0};
      b.quad(e, a, a + u, e + u);
    }
  };
  if (s.kind == CarKind::Police || s.kind == CarKind::Ambulance) {
    const bool amb = s.kind == CarKind::Ambulance;
    const float y = yTop + .07f, z = amb ? .95f : -.15f, w = amb ? .75f : .58f;
    // Rojo y azul exactos: el juego los sustituye por apagado/encendido para destellar.
    b.mat = lit(rgb(255, 32, 40), EM_ALWAYS);
    b.box({-w * .55f, y, z}, {w * .9f, .13f, .24f}, 0, Builder::SKIP_NY);
    b.mat = lit(rgb(40, 80, 255), EM_ALWAYS);
    b.box({w * .55f, y, z}, {w * .9f, .13f, .24f}, 0, Builder::SKIP_NY);
    if (amb) {
      stripe(rgb(214, 44, 48), 1.02f, 1.20f, -H + .3f, H - .9f, .012f);
      if (lod < 2) {
        stripe(rgb(214, 44, 48), 1.62f, 1.78f, -1.55f, -.85f, -.075f);
        stripe(rgb(214, 44, 48), 1.40f, 2.00f, -1.28f, -1.12f, -.070f);
      }
    } else
      stripe(rgb(28, 62, 140), .58f, .76f, -1.0f, 1.0f, .012f);
  }
  if (s.kind == CarKind::Truck) {  // caja de carga
    m.tex = T_METAL;
    m.color = rgb(236, 238, 240);
    b.mat = m;
    const float z0 = 1.72f, z1 = -H + .02f;
    b.box({0, 2.12f, (z0 + z1) / 2}, {W * 2.06f, 2.2f, z0 - z1}, 2.6f, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
    b.mat = Mat{};
    b.mat.tex = T_GARAGE;
    b.quad({W * .9f, 1.06f, z1 - .015f}, {-W * .9f, 1.06f, z1 - .015f}, {-W * .9f, 3.1f, z1 - .015f}, {W * .9f, 3.1f, z1 - .015f});
    stripe(s.paint, 1.5f, 1.95f, z1 + .3f, z0 - .3f, W * .03f + .015f);
  }
  if (s.kind == CarKind::Bus) {
    m = lit(rgb(255, 176, 60), EM_NIGHT);
    b.mat = lit(rgb(30, 30, 34), EM_NONE);
    b.quad({-.8f, 2.66f, H - .085f}, {.8f, 2.66f, H - .085f}, {.8f, 2.95f, H - .20f}, {-.8f, 2.95f, H - .20f});
    b.mat = m;
    if (lod < 2)
      for (int i = 0; i < 5; ++i) b.quad({-.62f + i * .26f, 2.74f, H - .10f}, {-.45f + i * .26f, 2.74f, H - .10f}, {-.45f + i * .26f, 2.88f, H - .15f}, {-.62f + i * .26f, 2.88f, H - .15f});
    stripe(rgb(250, 246, 236), .82f, .94f, -H + .3f, H - .3f, .012f);
    if (lod < 2) {  // puertas (lado derecho = -X) y caja de aire
      Mat g;
      g.color = rgb(48, 58, 66);
      b.mat = g;
#ifdef GP4_CAR_VARIANTS
      if (lod == 0) {  // detras de cada puerta, el hueco oscuro con sus escalones
        Mat in;
        in.color = rgb(26, 27, 30);
        for (int i = 0; i < 2; ++i) {
          const float z = i ? -.4f : H - 1.35f;
          b.mat = in;
          b.quad({-W - .008f, .42f, z - .56f}, {-W - .008f, .42f, z + .56f}, {-W * .965f + .010f, 2.52f, z + .56f}, {-W * .965f + .010f, 2.52f, z - .56f});
          Mat step;
          step.color = rgb(58, 60, 64);
          b.mat = step;
          b.box({-W - .015f, .46f, z}, {.05f, .05f, 1.08f}), b.box({-W + .005f, .78f, z}, {.04f, .05f, 1.08f});
          b.mat = g;
          b.boneA = (uint8_t)(1 + i * 2);  // una sola hoja, corredera, por fuera del costado
          const float o = -W - .035f, t = -W * .965f - .018f;
          b.quad({o, .42f, z - .6f}, {o, .42f, z + .6f}, {t, 2.55f, z + .6f}, {t, 2.55f, z - .6f});
          Mat rim;
          rim.color = rgb(58, 60, 64);
          b.mat = rim;  // marco de la hoja, para que se lea como una puerta
          for (float e : {z - .57f, z + .57f}) b.box({(o + t) * .5f - .004f, 1.48f, e}, {.03f, 2.12f, .06f}, 0, Builder::SKIP_PX);
          b.boneA = 0;
        }
      } else
#endif
      for (float z : {H - 1.35f, -.4f}) b.quad({-W - .02f, .42f, z - .6f}, {-W - .02f, .42f, z + .6f}, {-W * .965f, 2.55f, z + .6f}, {-W * .965f, 2.55f, z - .6f});
      g.color = rgb(214, 216, 216);
      b.mat = g;
      b.box({0, 3.18f, -1.4f}, {1.6f, .22f, 2.4f}, 0, Builder::SKIP_NY);
    }
  }
}

Model buildCar(const CarSpec& s, int lod) {
  if (s.kind == CarKind::Moto) return buildMoto(s, lod);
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
  const bool see = lod == 0 && !P.opaque;
  glass.color = see ? rgb(108, 134, 148) : rgb(58, 74, 84);
  glass.alpha = see ? 120 : 255;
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
#ifdef GP4_CAR_VARIANTS
  const CarDoors DR = carDoors(s.kind);
  const bool doors = lod == 0 && s.kind != CarKind::Bus && DR.za > DR.zb, rear = doors && DR.zc > DR.zd;
  if (doors) {  // la carroceria tiene que cortarse justo en los bordes de las puertas
    for (float e : {DR.za, DR.zb, DR.zc, DR.zd}) {
      if (!rear && (e == DR.zc || e == DR.zd)) continue;
      auto it = std::min_element(z.begin(), z.end(), [&](float a, float c) { return fabsf(a - e) < fabsf(c - e); });
      if (fabsf(*it - e) < .06f && it != z.begin() && it + 1 != z.end()) *it = e; else z.push_back(e);
    }
    std::sort(z.begin(), z.end(), [](float a, float c) { return a > c; });
    z.erase(std::unique(z.begin(), z.end(), [](float a, float c) { return fabsf(a - c) < .002f; }), z.end());
  }
  auto doorOf = [&](float q) { return !doors ? 0 : q < DR.za && q > DR.zb ? 1 : rear && q < DR.zc && q > DR.zd ? 3 : 0; };
#endif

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
#ifdef GP4_CAR_VARIANTS
      if (const int o = k >= 1 && k <= 3 ? doorOf(zm) : 0) {
        b.boneA = (uint8_t)o, b.quad(a, e, d, c);
        b.boneA = (uint8_t)(o + 1), b.quad(flip(e), flip(a), flip(c), flip(d));
        b.boneA = 0;
        continue;
      }
#endif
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
#ifdef GP4_CAR_VARIANTS
        if (gProf && k >= 1 && k <= 2) {
          const CarTrait& T = gTrait;
          const bool centre = mid < .5f;
          if (!side && k == 1) b.mat = centre && T.grille != 2 ? (T.grille == 3 ? chrome : dark) : paint;
          if (k == 2) {
            if (cols < 6) b.mat = side ? tail : lamp;
            else if (side) b.mat = mid > T.tail || T.tailBar ? tail : paint;
            else b.mat = mid > T.lamp ? lamp : T.grille == 2 ? paint : T.grille == 3 ? chrome : T.grille == 1 ? dark : T.grille == 4 ? (mid > .1f && mid < .2f ? chrome : dark) : mid < .2f ? chrome : dark;
          }
        } else
#endif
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
    const bool two = s.kind == CarKind::Pickup;
    std::vector<float> cut;  // limites de paneles; los impares son cristal
    if (P.windows > 1) {
      cut = {0};
      for (int i = 0; i < P.windows; ++i) {
        cut.push_back((i + .06f) / P.windows);
        cut.push_back((i + .94f) / P.windows);
      }
      cut.push_back(1);
    } else if (P.windows == 1)
      cut = {0, .04f, clampf(1.05f / (zb0 - zb1), 0, .85f), 1};
    else
      cut = {0, .055f, two ? .60f : .43f, two ? .66f : .475f, two ? .94f : .83f, 1};
    if (lod == 2 && P.windows != 1) cut = {0, 0, 1};
#ifdef GP4_CAR_VARIANTS
    const bool openTop = gProf && gTrait.open;
    if (openTop) cut = {0, .055f, .30f};
#endif
    for (size_t k = 0; k + 1 < cut.size(); ++k) {
      const float a = cut[k], c = cut[k + 1];
      if (c - a < .001f) continue;
#ifdef GP4_CAR_VARIANTS
      // Furgonetas: el techo es tan largo que la ventanilla se iba hacia atras mucho mas que su puerta. Acaba casi en vertical.
      auto top = [&](size_t i) { const float q = mix(zt0, zt1, cut[i]); return P.windows == 1 && i == 2 ? fmaxf(q, mix(zb0, zb1, cut[i]) - .20f) : q; };
      const V3 b0 = belt(mix(zb0, zb1, a)), b1 = belt(mix(zb0, zb1, c)), t0 = roof(top(k)), t1 = roof(top(k + 1));
#else
      const V3 b0 = belt(mix(zb0, zb1, a)), b1 = belt(mix(zb0, zb1, c)), t0 = roof(mix(zt0, zt1, a)),
               t1 = roof(mix(zt0, zt1, c));
#endif
      const bool gl = k & 1;
      const float q = gl ? P.glassTop : 1;
      const V3 m0 = lerp(b0, t0, q), m1 = lerp(b1, t1, q);
      b.mat = gl ? glass : paint;
#ifdef GP4_CAR_VARIANTS
      if (const int o = doors && P.windows < 2 ? (k == 1 ? 1 : k == 3 && rear ? 3 : 0) : 0) {
        for (int h = 0; h < 2; ++h) {
          b.boneA = (uint8_t)(o + h), b.mat = glass;
          if (h) b.quad(flip(b1), flip(b0), flip(m0), flip(m1)); else b.quad(b0, b1, m1, m0);
          if (q >= 1) continue;
          b.mat = paint;
          if (h) b.quad(flip(m1), flip(m0), flip(t0), flip(t1)); else b.quad(m0, m1, t1, t0);
        }
        b.boneA = 0;
        continue;
      }
#endif
      b.quad(b0, b1, m1, m0);
      b.quad(flip(b1), flip(b0), flip(m0), flip(m1));
      if (q < 1) {
        b.mat = paint;
        b.quad(m0, m1, t1, t0);
        b.quad(flip(m1), flip(m0), flip(t0), flip(t1));
      }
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
#ifdef GP4_CAR_VARIANTS
      if (openTop) {
        b.quad(wb[i + 1], wb[i], wt[i], wt[i + 1]);
        continue;
      }
#endif
      if (P.windows == 1) b.mat = paint;
      b.quad(rb[i + 1], rb[i], rt[i], rt[i + 1]);
      b.mat = paint;
#ifdef GP4_CAR_VARIANTS
      if (gProf && gTrait.roof) b.mat.color = gTrait.roof;
#endif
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
#ifdef GP4_CAR_VARIANTS
      b.boneA = (uint8_t)(doors ? (sx > 0 ? 1 : 2) : 0);
#endif
      b.box({sx * (bw + .13f), P.belt + .07f, P.wsBase - .30f}, {.17f, .12f, .09f}, 0);
#ifdef GP4_CAR_VARIANTS
      b.boneA = 0;
#endif
    }
#ifdef GP4_CAR_VARIANTS
  if (doors) {
    const float xi = W * .82f, fl = P.sill + .13f;
    // Cuadrilatero que mira hacia `n`, se den como se den sus esquinas
    auto face = [&](V3 a, V3 c, V3 d, V3 e, V3 n) { if (dot(cross(c - a, d - a), n) >= 0) b.quad(a, c, d, e); else b.quad(e, d, c, a); };
    auto lip = [&](float q, float sx, float nz, int bone, const Mat& m) {  // canto de la puerta o marco de la carroceria en z = q
      V3 o[NP];
      section(q, o);
      b.mat = m, b.boneA = (uint8_t)bone;
      for (int k = 1; k < 4; ++k) face({sx * o[k].x, o[k].y, q}, {sx * o[k + 1].x, o[k + 1].y, q}, {sx * fminf(xi, o[k + 1].x), o[k + 1].y, q}, {sx * xi, o[k].y, q}, {0, 0, nz});
      b.boneA = 0;
    };
    for (int h = 0; h < 2; ++h) {
      const float sx = h ? -1.f : 1.f;
      for (int r = 0; r < (rear ? 2 : 1); ++r) {
        const float z0 = r ? DR.zc : DR.za, z1 = r ? DR.zd : DR.zb;
        const int bone = 1 + 2 * r + h;
        lip(z1, sx, -1, bone, paint), lip(z1, sx, 1, 0, dark), lip(z0, sx, -1, 0, dark);
        b.mat = trim, b.boneA = (uint8_t)bone;  // forro
        face({sx * xi, P.sill + .10f, z0}, {sx * xi, P.sill + .10f, z1}, {sx * xi, P.belt + .02f, z1}, {sx * xi, P.belt + .02f, z0}, {-sx, 0, 0});
        b.mat = chrome;
        b.box({sx * W * .985f, P.belt - .13f, z1 + .17f}, {.025f, .025f, .16f});
        b.boneA = 0, b.mat = dark;  // umbral
        face({sx * W * .985f, fl - .02f, z0}, {sx * W * .985f, fl - .02f, z1}, {sx * xi, fl, z1}, {sx * xi, fl, z0}, {0, 1, 0});
      }
    }
    if (!see && s.kind != CarKind::Bus) {  // cristales tintados: dentro solo hay lo que se ve con la puerta abierta
      const float zi0 = P.wsBase - .05f, zi1 = DR.zb - .55f, zs = (s.kind == CarKind::Truck ? P.frontZ - .1f : P.frontZ - .55f), y1 = P.roofH - .08f;
      b.mat = trim;
      face({-xi, fl, zi0}, {xi, fl, zi0}, {xi, fl, zi1}, {-xi, fl, zi1}, {0, 1, 0});
      face({-xi, fl, zi1}, {xi, fl, zi1}, {xi * .9f, y1, zi1}, {-xi * .9f, y1, zi1}, {0, 0, 1});
      b.mat = dark;
      b.box({0, P.belt - .13f, P.wsBase - .24f}, {W * 1.62f, .24f, .36f}, 0, Builder::SKIP_NY | Builder::SKIP_PZ);
      b.mat = seat;
      const float ys = s.kind == CarKind::Truck ? 1.24f : .84f;
      for (float x : {-.50f, .50f}) b.box({x, (ys + fl) / 2, zs}, {.52f, ys - fl, .5f}, .6f, Builder::SKIP_NY), b.box({x, ys + .32f, zs - .28f}, {.50f, .66f, .12f}, .6f, Builder::SKIP_NY);
    }
  }
#endif
  if (see) {
    // Tiradores, interior: suelo, salpicadero, volante, asientos con reposacabezas.
    b.mat = chrome;
#ifdef GP4_CAR_VARIANTS
    if (!doors)
#endif
    for (float sx : {-1.f, 1.f})
      for (float q : {-.12f, -.98f})
        if (q > P.rwBase + .25f) b.box({sx * W * .985f, P.belt - .13f, q}, {.025f, .025f, .16f});
    b.mat = trim;
    float fl = P.sill + .13f, zi0 = P.wsBase - .05f, zi1 = P.rwBase + .06f, xi = W * .82f;
    b.quad({-xi, fl, zi0}, {xi, fl, zi0}, {xi, fl, zi1}, {-xi, fl, zi1});
#ifdef GP4_CAR_VARIANTS
    if (doors) alongSide(b, DR, true, zi1, zi0, [&](float p1, float p0, int bone) {  // las puertas ya llevan su forro
      if (bone) return;
      b.quad({xi, fl, p1}, {xi, fl, p0}, {xi, P.belt, p0}, {xi, P.belt, p1});
      b.quad({-xi, fl, p0}, {-xi, fl, p1}, {-xi, P.belt, p1}, {-xi, P.belt, p0});
    });
    else
#endif
    {
    b.quad({xi, fl, zi1}, {xi, fl, zi0}, {xi, P.belt, zi0}, {xi, P.belt, zi1});
    b.quad({-xi, fl, zi0}, {-xi, fl, zi1}, {-xi, P.belt, zi1}, {-xi, P.belt, zi0});
    }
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
  carExtras(b, s, carDims(s.kind), lod, W, P.roofH);
#ifdef GP4_CAR_VARIANTS
  if (gProf) {
    const CarTrait& T = gTrait;
    const float zr = (P.wsTop + P.roofR) / 2, lr = P.wsTop - P.roofR;
    if (T.spoiler) {
      b.mat = T.spoiler == 2 ? dark : paint;
      const float y = P.deck + (T.spoiler == 3 ? .05f : .22f), zz = -H + .22f;
      b.box({0, y, zz}, {P.W * .84f, .035f, .24f});
      if (T.spoiler < 3 && lod < 2) for (float sx : {-1.f, 1.f}) b.box({sx * W * .62f, y - .11f, zz}, {.05f, .2f, .12f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
    }
    if (T.rack && lod < 2) {
      b.mat = T.rack == 2 ? chrome : dark;
      for (float sx : {-1.f, 1.f}) b.box({sx * P.roofW * .86f, P.roofH + .045f, zr}, {.045f, .05f, lr * .86f}, 0, Builder::SKIP_NY);
      if (lod == 0) for (float k : {-.3f, .3f}) b.box({0, P.roofH + .06f, zr + k * lr}, {P.roofW * 1.7f, .035f, .06f}, 0, Builder::SKIP_NY);
    }
    if (T.spare && lod < 2) {
      b.mat = dark;
      b.tube({0, P.sill + .62f, -H - .20f}, {0, P.sill + .62f, -H - .02f}, P.wheelR * .92f, P.wheelR * .92f, lod ? 7 : 11, true, false);
      b.mat = T.spare == 2 ? paint : trim;
      b.tube({0, P.sill + .62f, -H - .215f}, {0, P.sill + .62f, -H - .19f}, P.wheelR * .5f, P.wheelR * .5f, lod ? 5 : 8, true, false);
    }
    if (T.scoop && lod < 2) b.mat = T.scoop == 2 ? dark : paint, b.box({0, mix(P.hoodR, P.hoodF, .4f) + .05f, mix(P.wsBase, H, .42f)}, {.46f, .09f, .5f}, 0, Builder::SKIP_NY);
    if (T.steps && lod < 2) { b.mat = T.steps == 2 ? chrome : dark; for (float sx : {-1.f, 1.f}) b.box({sx * (W + .02f), P.sill + .03f, (P.frontZ + P.rearZ) / 2}, {.16f, .05f, (P.frontZ - P.rearZ) - 2.4f * P.wheelR}); }
    if (T.stripe) {  // franja lateral, por encima del paso de rueda
      Mat q;
      q.color = T.stripe == 1 ? rgb(236, 236, 230) : T.stripe == 2 ? rgb(30, 32, 36) : T.stripe == 3 ? rgb(150, 104, 62) : rgb(206, 60, 48);
      b.mat = q;
      const float y0 = P.belt - .22f, y1 = P.belt - (T.stripe == 3 ? .02f : .13f), x = W + .012f;
      alongSide(b, DR, doors, P.rearZ, P.frontZ, [&](float p0, float p1, int bone) {
        for (float sx : {1.f, -1.f}) {
          const V3 a{sx * x, y0, sx > 0 ? p1 : p0}, e{sx * x, y0, sx > 0 ? p0 : p1}, u{0, y1 - y0, 0};
          b.boneA = (uint8_t)(bone ? bone + (sx < 0) : 0);
          b.quad(a, e, e + u, a + u);
        }
        b.boneA = 0;
      });
    }
    if (T.ladder && lod < 2) { b.mat = chrome; for (float sx : {-1.f, 1.f}) b.box({sx * W * .70f, P.roofH + .13f, zr - .1f}, {.05f, .05f, lr * .95f}); b.box({0, P.roofH + .13f, zr + lr * .3f}, {W * 1.4f, .05f, .05f}), b.box({0, P.roofH + .13f, zr - lr * .4f}, {W * 1.4f, .05f, .05f}); }
  }
#endif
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
