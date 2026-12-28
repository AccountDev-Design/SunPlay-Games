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
  // Desde la 1.4. Con estos valores el torneado sale igual que antes
  float nose = .80f, stern = .80f, noseL = .62f, sternL = .62f;   // cuanto se estrechan morro y cola, y en cuantos metros
  float drop = .16f, tailDrop = .10f, hoodPow = 1.6f;             // caida del capo y del maletero, y su curva
  float hip = .56f, edge = .075f, low = .955f, side = .955f, belt = .83f, flare = 0;   // costado: altura de la cadera, canto, bajos, hombro, cintura y aletas
  float bulgeF = .06f, bulgeR = .05f; // abombado del frontal y de la trasera
  float cutB = .43f, cutC = .83f;     // montantes, en fraccion de la cabina
  bool third = false, two = false;    // tercera ventanilla; dos puertas
  int lampKind = 0;                   // 0 en la franja, 1 redondos, 2 dobles, 3 verticales, 4 tira fina, 5 cuadrados con marco
  int tailKind = 0;                   // 0 en la franja, 1 redondos, 2 verticales, 3 tira fina, 4 cuadrados
  int bumper = 0;                     // 1 cromado, 2 negro, 3 cromado con topes, 4 defensa de tubo
  int sides = 0;                      // 1 bajos negros, 2 junquillo cromado, 3 branquias, 4 escapes laterales, 5 aletas negras
  int kit = 0;                        // techo: 1 baul, 2 barra de focos, 3 techo solar, 4 antena, 5 maletas, 6 aire acondicionado, 7 visera, 8 tablas, 9 capota plegada, 10 arco
  int exhaust = 0;                    // salidas de escape
  int cargo = 0;                      // caja, carga o clase de moto: ver carCargo() y buildMotoStyle()
  uint16_t load = 0;                  // color de la carga (0: el de la carroceria)
  bool fit = false;                   // el asiento va en sx, sy, sz; si no, donde siempre segun la clase
  float sx = 0, sy = 0, sz = 0;
};
const Prof* gProf = nullptr;
CarTrait gTrait;
static const CarTrait kPlain;
static const CarTrait& trait() { return gProf ? gTrait : kPlain; }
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
    if (gProf && P.L * .5f - P.frontZ < P.wheelR + 2.1f) d.za = P.frontZ - P.wheelR - .22f, d.zb = d.za - 1.f, d.zc = d.zb - .35f, d.zd = d.zc - 1.f;   // poco voladizo: detras de la rueda
    return d;
  }
  const bool two = k == CarKind::Pickup;
  const CarTrait& T = trait();
  d.za = zb0 - .02f;
  d.zb = mix(zb0, zb1, P.windows == 1 ? clampf(1.05f / (zb0 - zb1), 0, .85f) : gProf && P.windows > 1 ? .94f / (float)P.windows : two ? .60f : T.cutB) - .03f;
  if (P.windows == 0 && !two && !T.two && k != CarKind::Sport && !(gProf && gTrait.open)) d.zc = mix(zb0, zb1, T.cutB + .045f) - .01f, d.zd = mix(zb0, zb1, T.cutC);
  return d;
}
#endif
}  // namespace
CarDims carDims(CarKind k) {
#ifdef GP4_CAR_VARIANTS
  if (k == CarKind::Moto && gProf) return {gProf->wheelR, 0, gProf->frontZ, gProf->rearZ, gProf->L, gProf->W, gProf->roofH};
#endif
  if (k == CarKind::Moto) return {.31f, 0, .72f, -.70f, 2.10f, .76f, 1.18f};
  Prof p = prof(k);
  return {p.wheelR, p.W * .5f - .125f, p.frontZ, p.rearZ, p.L, p.W, p.roofH};
}

#ifdef GP4_CAR_VARIANTS
V3 carSeat(CarKind k) {  // origen de la persona sentada al volante, en el espacio del vehiculo
  if (gProf && gTrait.fit) return {gTrait.sx, gTrait.sy, gTrait.sz};
  const CarDims d = carDims(k);
  switch (k) {
    case CarKind::Moto: return {0, .06f, -.2f};
    case CarKind::Van: case CarKind::Ambulance: return {.48f, .45f, d.frontZ - .55f};
    case CarKind::Bus: return {.7f, .75f, d.frontZ + .9f};
    case CarKind::Truck: return {.55f, .85f, d.frontZ - .1f};
    case CarKind::Suv: case CarKind::Pickup: return {.42f, fminf(.32f, d.height - 1.35f), .15f};  // que la cabeza quepa bajo el techo
    case CarKind::Sport: return {.38f, fminf(-.02f, d.height - 1.35f), -.25f};
    default: return {.38f, fminf(.10f, d.height - 1.35f), -.1f};
  }
}
#endif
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
#ifdef GP4_CAR_VARIANTS
    const float y = yTop + .07f, z = gProf ? (amb ? gProf->wsTop - .2f : (gProf->wsTop + gProf->roofR) * .5f) : amb ? .95f : -.15f, w = amb ? .75f : gProf ? gProf->roofW : .58f;
#else
    const float y = yTop + .07f, z = amb ? .95f : -.15f, w = amb ? .75f : .58f;
#endif
    // Rojo y azul exactos: el juego los sustituye por apagado/encendido para destellar.
    b.mat = lit(rgb(255, 32, 40), EM_ALWAYS);
    b.box({-w * .55f, y, z}, {w * .9f, .13f, .24f}, 0, Builder::SKIP_NY);
    b.mat = lit(rgb(40, 80, 255), EM_ALWAYS);
    b.box({w * .55f, y, z}, {w * .9f, .13f, .24f}, 0, Builder::SKIP_NY);
#ifdef GP4_CAR_VARIANTS
    if (amb && gProf) {
      if (gTrait.cargo != 16) {
        const float h = gProf->roofH / 2.42f;
        stripe(rgb(214, 44, 48), gProf->belt - .20f, gProf->belt - .03f, -H + .3f, H - .9f, .012f);
        if (lod < 2) stripe(rgb(214, 44, 48), 1.62f * h, 1.78f * h, -1.45f, -.75f, W * gTrait.belt - W + .045f), stripe(rgb(214, 44, 48), 1.42f * h, 1.98f * h, -1.18f, -1.02f, W * gTrait.belt - W + .050f);
      }
    } else
#endif
    if (amb) {
      stripe(rgb(214, 44, 48), 1.02f, 1.20f, -H + .3f, H - .9f, .012f);
      if (lod < 2) {
        stripe(rgb(214, 44, 48), 1.62f, 1.78f, -1.55f, -.85f, -.075f);
        stripe(rgb(214, 44, 48), 1.40f, 2.00f, -1.28f, -1.12f, -.070f);
      }
    } else
      stripe(rgb(28, 62, 140), .58f, .76f, -1.0f, 1.0f, .012f);
  }
#ifdef GP4_CAR_VARIANTS
  if (gProf) return;                  // con perfil propio, carStyle()
#endif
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

#ifdef GP4_CAR_VARIANTS
// ---- Lo propio de cada modelo: faros, defensas, techo, cajas y cargas. Solo con gProf; los colores salen de los que ya hay ----
static Mat flatMat(uint16_t c, bool lit = false) { Mat m; m.color = c, m.unlit = lit; return m; }
static Mat paintMat(uint16_t c) { Mat m; m.tex = T_PAINT, m.color = c, m.matcap = true; return m; }
static Mat texMat(Tex t, uint16_t c = 0xFFFF) { Mat m; m.tex = t, m.color = c; return m; }
static const uint16_t kDark = rgb(26, 27, 30), kTrim = rgb(58, 60, 64), kChrome = rgb(196, 200, 206), kLamp = rgb(236, 240, 244), kTail = rgb(196, 26, 28), kPale = rgb(236, 236, 230), kWood = rgb(150, 104, 62), kGlassD = rgb(58, 74, 84);
// Tubo por varios puntos
static void pipe(Builder& b, std::initializer_list<V3> p, float r, int seg) {
  for (auto i = p.begin(); i + 1 != p.end(); ++i) b.tube(*i, *(i + 1), r, r, seg, false, false);
}
static void lampRow(Builder& b, float x, float y, float z, float dir, float r, int kind, int lod, const Mat& lens) {  // kind: 1 disco, 3 vertical, 5 cuadro
  const Mat rim = paintMat(kChrome);
  if (kind == 1 && lod == 0) {
    b.mat = rim, b.tube({x, y, z - dir * .05f}, {x, y, z + dir * .022f}, r, r, 9, false, false);
    b.mat = lens, b.tube({x, y, z}, {x, y, z + dir * .018f}, r * .97f, r * .86f, 9, false, true);
    return;
  }
  const V3 s = kind == 1 ? V3{r * 1.7f, r * 1.7f, .05f} : kind == 3 ? V3{r * .95f, r * 2.7f, .05f} : V3{r * 2.3f, r * 1.5f, .05f};
  const unsigned skip = dir > 0 ? (unsigned)Builder::SKIP_NZ : (unsigned)Builder::SKIP_PZ;
  if (kind == 5 && lod == 0) b.mat = rim, b.box({x, y, z - dir * .004f}, s + V3{.03f, .03f, 0}, 0, skip);
  b.mat = lens, b.box({x, y, z + dir * .004f}, s, 0, skip);
}
static void cargoBox(Builder& b, const CarSpec& s, float W, float z0, float z1, float y0, float y1, const Mat& skin, int lod, bool door) {
  b.mat = skin;
  b.box({0, (y0 + y1) / 2, (z0 + z1) / 2}, {W * 2.06f, y1 - y0, z0 - z1}, 2.6f, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
  if (door && lod < 2) b.mat = texMat(T_GARAGE), b.quad({W * .9f, y0 + .06f, z1 - .015f}, {-W * .9f, y0 + .06f, z1 - .015f}, {-W * .9f, y1 - .12f, z1 - .015f}, {W * .9f, y1 - .12f, z1 - .015f});
  (void)s;
}
static void sideQuad(Builder& b, float x, float y0, float y1, float z0, float z1) {  // z0 > z1; en los dos costados
  for (float sx : {1.f, -1.f}) {
    const V3 a{sx * x, y0, sx > 0 ? z0 : z1}, e{sx * x, y0, sx > 0 ? z1 : z0}, u{0, y1 - y0, 0};
    b.quad(a, e, e + u, a + u);
  }
}
static void carCargo(Builder& b, const CarSpec& s, const Prof& P, const CarTrait& T, int lod) {
  const float H = P.L * .5f, W = P.W * .5f, z0 = P.rwBase - .14f, z1 = -H + .02f, zm = (z0 + z1) / 2, len = z0 - z1, yd = P.deck;
  const Mat dark = flatMat(kDark), trim = flatMat(kTrim), chrome = paintMat(kChrome), paint = paintMat(T.load ? T.load : s.paint), white = texMat(T_METAL, rgb(236, 238, 240)), wood = flatMat(kWood);
  const int g = lod == 0 ? 10 : lod == 1 ? 7 : 5;
  if (s.kind == CarKind::Pickup) {
    const float x = W * .8f;
    switch (T.cargo) {
      case 1: b.mat = dark, b.box({0, yd + .03f, zm - .04f}, {x * 2.04f, .05f, len - .12f}, 0, Builder::SKIP_NY); break;
      case 2:
        b.mat = paint, b.box({0, (yd + P.roofH) / 2 - .03f, zm - .03f}, {P.roofW * 2.08f, P.roofH - yd - .02f, len - .1f}, 0, Builder::SKIP_NY);
        if (lod < 2) b.mat = flatMat(kGlassD), sideQuad(b, P.roofW * 1.04f + .012f, yd + .16f, P.roofH - .14f, zm + len * .36f, zm - len * .40f), b.box({0, (yd + P.roofH) / 2, z1 + .03f}, {P.roofW * 1.6f, (P.roofH - yd) * .5f, .03f}, 0, Builder::SKIP_PZ);
        break;
      case 3: {
        b.mat = lod ? trim : chrome;
        const float y = P.roofH + .09f, zz = z1 + .16f;
        for (float sx : {-1.f, 1.f}) {
          for (float q : {z0 - .1f, zz}) b.box({sx * x, (yd + y) / 2, q}, {.045f, y - yd, .045f}, 0, Builder::SKIP_NY);
          b.box({sx * x, y, (P.wsTop + zz) / 2}, {.045f, .045f, P.wsTop - zz});
        }
        if (lod < 2) for (float q : {z0 - .1f, zz, P.wsTop - .1f}) b.box({0, y, q}, {x * 2, .04f, .04f});
        if (lod == 0) { b.mat = paintMat(rgb(236, 200, 80)); for (float e : {-.36f, -.06f}) b.box({e, y + .06f, zm + .3f}, {.05f, .05f, len + .6f}); for (int i = 0; i < 6; ++i) b.box({-.21f, y + .06f, zz + .2f + (float)i * .4f}, {.3f, .03f, .03f}); }
        break;
      }
      case 4: b.mat = chrome, b.box({0, yd + .07f, z0 - .24f}, {x * 2.1f, .24f, .44f}); if (lod < 2) b.mat = dark, b.box({0, yd + .11f, z0 - .24f}, {x * 2.12f, .02f, .45f}); break;
      case 5:
        b.mat = wood;
        for (int i = 0; i < (lod < 2 ? 3 : 1); ++i) {
          const float y = yd + .10f + (float)i * .17f, h = lod < 2 ? .10f : .46f, yy = lod < 2 ? y : yd + .27f;
          for (float sx : {-1.f, 1.f}) b.box({sx * (x + .03f), yy, zm - .03f}, {.03f, h, len - .14f});
          b.box({0, yy, z1 + .10f}, {x * 2, h, .03f});
        }
        break;
      case 6: b.mat = white, b.tube({0, yd + .22f, z0 - .16f}, {0, yd + .22f, z1 + .18f}, .44f, .44f, g, true, true); if (lod == 0) b.mat = trim, b.tube({0, yd + .64f, zm}, {0, yd + .72f, zm}, .12f, .12f, 7, false, true); break;
      case 7: {
        b.mat = lod ? dark : chrome;
        const float y = P.roofH - .10f, q = z0 - .16f;
        if (lod == 0) pipe(b, {{x, yd - .04f, q}, {x * .82f, y, q + .04f}, {-x * .82f, y, q + .04f}, {-x, yd - .04f, q}}, .035f, 5), pipe(b, {{x * .8f, y - .06f, q}, {x * .95f, yd - .02f, q - .6f}}, .03f, 5), pipe(b, {{-x * .8f, y - .06f, q}, {-x * .95f, yd - .02f, q - .6f}}, .03f, 5);
        else b.box({0, y, q}, {x * 1.7f, .06f, .06f}), b.box({x * .9f, (yd + y) / 2, q}, {.06f, y - yd, .06f}), b.box({-x * .9f, (yd + y) / 2, q}, {.06f, y - yd, .06f});
        break;
      }
      case 8:
        b.mat = wood, b.box({-.32f, yd + .10f, z0 - .42f}, {.62f, .52f, .6f}), b.box({.36f, yd + .02f, z0 - .40f}, {.56f, .36f, .56f});
        b.mat = trim, b.box({.10f, yd + .06f, z1 + .55f}, {.9f, .44f, .5f});
        if (lod < 2) b.mat = flatMat(kPale), b.box({-.30f, yd + .47f, z0 - .44f}, {.4f, .22f, .4f});
        break;
      case 9:
        b.mat = dark, b.tube({-.22f, yd + .20f, z0 - .30f}, {-.02f, yd + .20f, z0 - .30f}, P.wheelR, P.wheelR, g + 1, true, true);
        b.mat = flatMat(rgb(206, 60, 48)), b.box({.42f, yd + .02f, z0 - .34f}, {.34f, .40f, .18f}), b.box({.42f, yd + .02f, z0 - .58f}, {.34f, .40f, .18f});
        break;
      case 10: cargoBox(b, s, W * .97f, z0 + .02f, z1, yd - .06f, P.roofH + .24f, white, lod, true); break;
      default: break;
    }
    return;
  }
  // Camiones y furgonetas con caja aparte
  const float top = s.kind == CarKind::Truck ? yd + 2.2f : fmaxf(P.roofH + .22f, yd + 1.65f), yb = yd - .04f;
  switch (T.cargo) {
    case 1: case 9: case 11:
      cargoBox(b, s, W, z0, z1, yb, top, T.cargo == 1 ? white : T.cargo == 9 ? texMat(T_METAL, T.load) : paintMat(T.load ? T.load : rgb(238, 238, 236)), lod, true);
      if (T.cargo == 1 && lod < 2) b.mat = flatMat(s.paint == rgb(238, 238, 236) ? kWood : kPale), b.mat.color = T.stripe & 1 ? rgb(206, 60, 48) : rgb(30, 32, 36), sideQuad(b, W * 1.03f + .012f, yb + .5f, yb + .9f, z0 - .3f, z1 + .3f);
      if (T.cargo == 11 && lod < 2) { b.mat = trim; const int n = (int)(len / .8f); for (int i = 1; i < n; ++i) sideQuad(b, W * 1.03f + .010f, yb + .05f, top - .05f, z0 - (float)i * len / (float)n + .02f, z0 - (float)i * len / (float)n - .02f); }
      break;
    case 2: {
      const float r = fminf(W * .86f, 1.0f), y = yb + r + .06f;
      b.mat = T.stripe & 1 ? chrome : white, b.tube({0, y, z0 - .12f}, {0, y, z1 + .1f}, r, r, g + 2, true, true);
      b.mat = trim, b.box({0, yb + .05f, zm}, {W * 1.7f, .14f, len}, 0, lod ? (unsigned)Builder::SKIP_NY : 0u);
      if (lod < 2) { b.mat = flatMat(T.stripe & 2 ? rgb(206, 60, 48) : kDark); for (float q : {.25f, .5f, .75f}) b.tube({0, y, z0 - .12f - len * q + .05f}, {0, y, z0 - .12f - len * q - .05f}, r + .012f, r + .012f, g + 2, false, false); b.mat = chrome; for (float q : {.33f, .66f}) b.tube({0, y + r - .02f, z0 - len * q}, {0, y + r + .10f, z0 - len * q}, .2f, .2f, 7, false, true); }
      break;
    }
    case 3: case 12: {
      b.mat = trim, b.box({0, yb + .06f, zm}, {W * 2.04f, .12f, len}, 0, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
      b.box({0, yb + .6f, z0 - .05f}, {W * 1.9f, 1.f, .06f});
      const float r = T.cargo == 3 ? .21f : .27f;
      const Mat a = T.cargo == 3 ? texMat(T_METAL, rgb(236, 238, 240)) : wood;
      if (lod == 2) { b.mat = a, b.box({0, yb + .5f, zm - .05f}, {r * 7, .75f, len - .5f}, 0, Builder::SKIP_NY); break; }
      for (int j = 0, n = 4; j < 3; ++j, --n)
        for (int i = 0; i < n; ++i) b.mat = a, b.tube({((float)i - (float)(n - 1) * .5f) * r * 2.02f, yb + .12f + r + (float)j * r * 1.75f, z0 - .2f}, {((float)i - (float)(n - 1) * .5f) * r * 2.02f, yb + .12f + r + (float)j * r * 1.75f, z1 + .15f}, r, r * .96f, lod ? 5 : 7, false, true);
      if (lod == 0) { b.mat = dark; for (float sx : {-1.f, 1.f}) for (float q : {.2f, .5f, .8f}) b.box({sx * W * .98f, yb + .6f, z0 - len * q}, {.06f, 1.0f, .08f}); }
      break;
    }
    case 4: {
      const float y1 = yb + 1.25f, x = W * 1.02f, xb = W * .72f, zf = z0 - .05f, zr = z1 - .02f;
      b.mat = paint;
      for (float sx : {1.f, -1.f}) {
        const V3 a{sx * xb, yb, zf}, c{sx * xb, yb, zr + .1f}, d{sx * x, y1, zr}, e{sx * x, y1, zf};
        if (sx > 0) b.quad(a, c, d, e), b.mat = dark, b.quad(c - V3{.05f, 0, 0}, a - V3{.05f, 0, 0}, e - V3{.05f, 0, 0}, d - V3{.05f, 0, 0}), b.mat = paint;
        else b.quad(c, a, e, d), b.mat = dark, b.quad(a + V3{.05f, 0, 0}, c + V3{.05f, 0, 0}, d + V3{.05f, 0, 0}, e + V3{.05f, 0, 0}), b.mat = paint;
      }
      b.quad({-xb, yb, zr + .1f}, {-x, y1, zr}, {x, y1, zr}, {xb, yb, zr + .1f}), b.quad({xb, yb, zf}, {x, y1, zf}, {-x, y1, zf}, {-xb, yb, zf});
      b.box({0, y1 + .05f, zf + .18f}, {W * 2.02f, .06f, .5f});
      b.mat = T.stripe & 1 ? texMat(T_SAND) : trim, b.quad({-W * .94f, y1 - .16f, zf}, {W * .94f, y1 - .16f, zf}, {W * .94f, y1 - .16f, zr}, {-W * .94f, y1 - .16f, zr});
      if (lod < 2) { b.mat = trim; for (float q : {.2f, .5f, .8f}) for (float sx : {-1.f, 1.f}) b.box({sx * W * .93f, yb + .6f, zf - (zf - zr) * q}, {.14f, 1.1f, .08f}); }
      break;
    }
    case 5: {
      const float y1 = yb + 1.75f;
      b.mat = paint, b.box({0, (yb + y1) / 2, zm + len * .10f}, {W * 2.02f, y1 - yb, len * .74f}, 0, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
      const float q = zm - len * .27f;   // la tolva, inclinada
      b.mat = trim;
      for (float sx : {1.f, -1.f}) { const V3 a{sx * W * .98f, yb - .25f, z1 - .1f}, c{sx * W * .98f, yb - .25f, q}, d{sx * W * .98f, y1, q}, e{sx * W * .98f, y1 - .35f, z1 + .25f}; if (sx > 0) b.quad(c, a, e, d); else b.quad(a, c, d, e); }
      b.quad({W * .98f, y1, q}, {W * .98f, y1 - .35f, z1 + .25f}, {-W * .98f, y1 - .35f, z1 + .25f}, {-W * .98f, y1, q});
      b.mat = dark, b.quad({W * .98f, y1 - .35f, z1 + .25f}, {W * .98f, yb - .25f, z1 - .1f}, {-W * .98f, yb - .25f, z1 - .1f}, {-W * .98f, y1 - .35f, z1 + .25f});
      if (lod < 2) b.mat = flatMat(rgb(206, 60, 48)), b.box({0, yb + .1f, z1 - .10f}, {W * 1.9f, .12f, .08f});
      break;
    }
    case 6: {
      const V3 a{0, yb + .95f, z0 - .15f}, c{0, yb + 1.35f, zm - .1f}, d{0, yb + 1.75f, z1 + .15f};
      b.mat = white, b.tube(a, c, .62f, fminf(W * .98f, 1.12f), g + 1, true, false);
      b.mat = T.stripe & 1 ? paint : white, b.tube(c, d, fminf(W * .98f, 1.12f), .42f, g + 1, false, true);
      b.mat = trim, b.box({0, yb + .12f, zm}, {W * 1.7f, .24f, len}, 0, lod ? (unsigned)Builder::SKIP_NY : 0u), b.box({0, yb + .6f, z1 + .3f}, {.5f, 1.1f, .3f});
      if (lod < 2) b.mat = paint, b.box({0, yb + .7f, z1 - .05f}, {.4f, .1f, .8f}), b.box({0, yb + 1.95f, z1 + .05f}, {.8f, .3f, .4f});
      break;
    }
    case 7: {
      b.mat = trim, b.box({0, yb + .10f, zm}, {W * 2.0f, .20f, len}, 0, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
      b.mat = paint, b.box({0, yb + .75f, zm - .5f}, {1.2f, 1.1f, 1.2f});
      b.mat = paintMat(rgb(236, 200, 80));
      const V3 a{0, yb + 1.35f, zm - .8f}, c{0, P.roofH + .55f, H - .1f};
      b.tube(a, c, .20f, .14f, 4, true, true);
      if (lod < 2) b.mat = dark, b.box({0, P.roofH + .2f, H - .12f}, {.05f, .6f, .05f}), b.box({0, P.roofH - .12f, H - .12f}, {.2f, .16f, .2f}), b.box({W * .9f, yb + .1f, z1 + .3f}, {.3f, .5f, .3f}), b.box({-W * .9f, yb + .1f, z1 + .3f}, {.3f, .5f, .3f});
      break;
    }
    case 8: {
      b.mat = trim, b.box({0, yb + .05f, zm}, {W * 2.0f, .10f, len}, 0, lod == 2 ? (unsigned)Builder::SKIP_NY : 0u);
      b.mat = wood;
      for (int i = 0; i < (lod < 2 ? 4 : 1); ++i) {
        const float y = lod < 2 ? yb + .26f + (float)i * .28f : yb + .66f, h = lod < 2 ? .16f : 1.1f;
        for (float sx : {-1.f, 1.f}) b.box({sx * W * .99f, y, zm}, {.04f, h, len - .06f});
        b.box({0, y, z1 + .03f}, {W * 1.95f, h, .04f});
      }
      b.mat = flatMat(T.stripe & 1 ? kPale : kTrim), b.box({-W * .4f, yb + .55f, z0 - len * .28f}, {W * .9f, .9f, len * .4f}), b.box({W * .42f, yb + .45f, z0 - len * .32f}, {W * .85f, .7f, len * .45f});
      if (lod < 2) b.mat = wood, b.box({0, yb + .5f, z1 + len * .24f}, {W * 1.6f, .8f, len * .34f});
      break;
    }
    case 10: {
      b.mat = trim;
      for (float y : {yb + .05f, yb + 1.75f}) b.box({0, y, zm}, {W * 2.0f, .08f, len}, 0);
      b.mat = paint;
      for (float sx : {-1.f, 1.f}) for (float q : {.04f, .5f, .96f}) b.box({sx * W * .98f, yb + .9f, z0 - len * q}, {.08f, 1.7f, .1f});
      b.box({0, yb + 2.0f, z0 + .3f}, {W * 1.6f, .06f, .9f});
      break;
    }
    case 13: {   // autocaravana: cama sobre la cabina, ventanas y puerta
      const Mat q = paintMat(T.load ? T.load : rgb(238, 238, 236));
      cargoBox(b, s, W, z0, z1, yb, top, q, lod, false);
      b.mat = q, b.box({0, top - .32f, z0 + .55f}, {W * 2.0f, .62f, 1.1f});
      if (lod < 2) b.mat = flatMat(kGlassD), sideQuad(b, W * 1.03f + .012f, yb + .85f, yb + 1.3f, z0 - len * .12f, z0 - len * .40f), sideQuad(b, W * 1.03f + .012f, yb + .85f, yb + 1.3f, z0 - len * .62f, z0 - len * .88f), b.box({0, top - .28f, z0 + 1.10f}, {W * 1.2f, .26f, .03f}), b.mat = flatMat(T.stripe & 1 ? kWood : rgb(206, 60, 48)), sideQuad(b, W * 1.03f + .010f, yb + .45f, yb + .58f, z0 - .05f, z1 + .05f);
      break;
    }
    case 14: {   // puesto de comida: toldo y mostrador
      cargoBox(b, s, W, z0, z1, yb, top, paintMat(T.load ? T.load : s.paint), lod, true);
      const float x = W * 1.03f;
      b.mat = dark, b.quad({-x - .012f, yb + .75f, z0 - len * .75f}, {-x - .012f, yb + .75f, z0 - len * .2f}, {-x - .012f, yb + 1.45f, z0 - len * .2f}, {-x - .012f, yb + 1.45f, z0 - len * .75f});
      b.mat = flatMat(rgb(206, 60, 48)), b.box({-x - .12f, yb + 1.5f, z0 - len * .475f}, {.24f, .05f, len * .6f});
      if (lod < 2) b.mat = chrome, b.box({-x - .07f, yb + .72f, z0 - len * .475f}, {.14f, .04f, len * .56f}), b.mat = trim, b.box({0, top + .12f, zm}, {.5f, .24f, .5f}, 0, Builder::SKIP_NY);
      break;
    }
    case 15: {   // frigorifico
      cargoBox(b, s, W, z0, z1, yb, top, paintMat(T.load ? T.load : rgb(238, 238, 236)), lod, true);
      b.mat = trim, b.box({0, top - .22f, z0 + .20f}, {W * 1.2f, .42f, .40f});
      if (lod < 2) b.mat = flatMat(T.stripe & 1 ? rgb(28, 62, 140) : rgb(206, 60, 48)), sideQuad(b, W * 1.03f + .012f, yb + .7f, yb + 1.1f, z0 - len * .3f, z0 - len * .7f);
      break;
    }
    case 16: {   // modulo sanitario
      const Mat q = paintMat(rgb(238, 238, 236)), red = flatMat(rgb(214, 44, 48));
      cargoBox(b, s, W, z0, z1, yb, top, q, lod, true);
      b.mat = red, sideQuad(b, W * 1.03f + .012f, yb + .18f, yb + .38f, z0 - .05f, z1 + .05f);
      if (lod < 2) sideQuad(b, W * 1.03f + .012f, yb + .85f, yb + 1.02f, zm + .42f, zm - .42f), sideQuad(b, W * 1.03f + .014f, yb + .60f, yb + 1.27f, zm + .09f, zm - .09f);
      break;
    }
    default: break;
  }
}
static void busExtras(Builder& b, const CarSpec& s, const Prof& P, const CarTrait& T, const CarDoors& D, int lod) {
  const float H = P.L * .5f, W = P.W * .5f, top = P.roofH;
  auto lit = [](uint16_t c, uint8_t em) { Mat q; q.color = c, q.unlit = true, q.em = em; return q; };
  auto wz = [&](float y) { const float u = clampf((y - P.belt) / (P.roofH - P.belt), 0, 1); return mix(P.wsBase, P.wsTop, u) + .13f; };   // justo delante del parabrisas
  if (T.cargo != 5) {
    const float y0 = top - .44f, y1 = top - .15f;
    b.mat = lit(rgb(30, 30, 34), EM_NONE), b.quad({-.8f, y0, wz(y0)}, {.8f, y0, wz(y0)}, {.8f, y1, wz(y1)}, {-.8f, y1, wz(y1)});
    b.mat = lit(rgb(255, 176, 60), EM_NIGHT);
    if (lod < 2) for (int i = 0; i < 5; ++i) { const float x = -.62f + (float)i * .26f, a = y0 + .08f, c = y0 + .22f; b.quad({x, a, wz(a) + .012f}, {x + .17f, a, wz(a) + .012f}, {x + .17f, c, wz(c) + .012f}, {x, c, wz(c) + .012f}); }
  }
  b.mat = flatMat(T.stripe == 2 ? rgb(30, 32, 36) : T.stripe == 1 ? rgb(206, 60, 48) : rgb(250, 246, 236));
  const float ys = P.sill + (P.belt - P.sill) * .55f;
  alongSide(b, D, lod == 0, -H + .3f, H - .3f, [&](float p0, float p1, int bone) {
    const V3 a{W + .012f, ys, p1}, e{W + .012f, ys, p0}, u{0, T.stripe == 3 ? .26f : .12f, 0};
    b.boneA = 0, b.quad(a, e, e + u, a + u);
    if (!bone) b.quad({-e.x, e.y, e.z}, {-a.x, a.y, a.z}, V3{-a.x, a.y, a.z} + u, V3{-e.x, e.y, e.z} + u);
  });
  if (lod < 2) {
    const float yt = fminf(2.55f, top - .5f), xt = W * .965f;
    for (int i = 0; i < 2; ++i) {
      const float z0 = i ? D.zc : D.za, z1 = i ? D.zd : D.zb, z = (z0 + z1) / 2, h = (z0 - z1) / 2;
      const Mat leaf = flatMat(rgb(48, 58, 66));
      if (lod) { b.mat = leaf, b.quad({-W - .02f, .42f, z - h}, {-W - .02f, .42f, z + h}, {-xt, yt, z + h}, {-xt, yt, z - h}); continue; }
      b.mat = flatMat(kDark), b.quad({-W - .008f, .42f, z - h + .04f}, {-W - .008f, .42f, z + h - .04f}, {-xt + .010f, yt - .03f, z + h - .04f}, {-xt + .010f, yt - .03f, z - h + .04f});
      b.mat = flatMat(kTrim), b.box({-W - .015f, .46f, z}, {.05f, .05f, h * 1.8f}), b.box({-W + .005f, .78f, z}, {.04f, .05f, h * 1.8f});
      b.boneA = (uint8_t)(1 + i * 2);
      const float o = -W - .035f, t = -xt - .018f;
      b.mat = leaf, b.quad({o, .42f, z - h}, {o, .42f, z + h}, {t, yt, z + h}, {t, yt, z - h});
      b.mat = flatMat(kTrim);
      for (float e : {z - h + .03f, z + h - .03f}) b.box({(o + t) * .5f - .004f, (.42f + yt) / 2, e}, {.03f, yt - .43f, .06f}, 0, Builder::SKIP_PX);
      b.boneA = 0;
    }
    b.mat = flatMat(kTrim);     // retrovisores de brazo
    for (float sx : {-1.f, 1.f}) b.box({sx * (W - .05f), P.belt + (top - P.belt) * .45f, P.wsBase + .10f}, {.11f, .34f, .08f});
  }
  const Mat paint = paintMat(s.paint), pale = flatMat(rgb(214, 216, 216));
  switch (T.cargo) {
    case 4: {                    // dos pisos
      const float y1 = top + 1.72f, zf = P.wsTop - .02f, zr = -H + .08f, x = P.roofW * 1.0f;
      b.mat = paint, b.box({0, (top + y1) / 2 - .02f, (zf + zr) / 2}, {x * 2.04f, y1 - top + .04f, zf - zr}, 0, Builder::SKIP_NY);
      b.mat = flatMat(kGlassD);
      const int n = lod == 2 ? 1 : P.windows;
      for (int i = 0; i < n; ++i) { const float a = zf - .15f - (zf - zr - .3f) * ((float)i + (n > 1 ? .05f : 0)) / (float)n, c = zf - .15f - (zf - zr - .3f) * ((float)i + (n > 1 ? .95f : 1)) / (float)n; sideQuad(b, x * 1.02f + .012f, top + .55f, y1 - .28f, a, c); }
      b.box({0, top + .95f, zf + .01f}, {x * 1.8f, .85f, .03f}, 0, Builder::SKIP_NZ), b.box({0, top + .95f, zr - .01f}, {x * 1.7f, .75f, .03f}, 0, Builder::SKIP_PZ);
      break;
    }
    case 5: {                    // turistico, descubierto arriba
      const float zf = P.wsTop - .05f, zr = -H + .10f, x = P.roofW;
      b.mat = paint;
      for (float sx : {-1.f, 1.f}) b.box({sx * x, top + .35f, (zf + zr) / 2}, {.05f, .74f, zf - zr});
      b.box({0, top + .35f, zf}, {x * 2, .74f, .05f}), b.box({0, top + .35f, zr}, {x * 2, .74f, .05f});
      if (lod < 2) { b.mat = flatMat(rgb(206, 60, 48)); const int n = (int)((zf - zr) / 1.3f); for (int i = 0; i < n; ++i) for (float e : {-.62f, .62f}) b.box({x * e, top + .5f, zf - .8f - (float)i * 1.25f}, {.8f, .7f, .14f}, 0, Builder::SKIP_NY); }
      break;
    }
    case 3: if (lod < 2) { b.mat = flatMat(rgb(206, 60, 48), true); for (float sx : {-1.f, 1.f}) b.box({sx * P.roofW * .7f, top + .05f, P.wsTop - .1f}, {.2f, .14f, .1f}), b.box({sx * P.roofW * .7f, top - .05f, -H + .1f}, {.2f, .14f, .1f}); b.mat = flatMat(kDark), sideQuad(b, W + .010f, P.belt - .18f, P.belt - .10f, P.wsBase, -H + .4f); } break;
    case 6: if (lod < 2) { b.mat = flatMat(kTrim); for (float sx : {-1.f, 1.f}) b.box({sx * P.roofW * .8f, top + .16f, -.6f}, {.05f, .05f, P.L * .5f}); b.mat = flatMat(kWood), b.box({0, top + .22f, -.9f}, {P.roofW * 1.2f, .34f, 1.2f}), b.mat = flatMat(kPale), b.box({.1f, top + .16f, .5f}, {P.roofW * .9f, .24f, .8f}); } break;
    default: if (lod < 2) b.mat = pale, b.box({0, top + .08f, -P.L * .12f}, {1.6f, .22f, P.L * .2f}, 0, Builder::SKIP_NY); break;
  }
}
static void carStyle(Builder& b, const CarSpec& s, const Prof& P, const CarDoors& DR, bool doors, int lod) {
  const CarTrait& T = gTrait;
  const float H = P.L * .5f, W = P.W * .5f, ar = P.wheelR + .075f;
  const Mat dark = flatMat(kDark), trim = flatMat(kTrim), chrome = paintMat(kChrome), lamp = flatMat(kLamp, true), tail = flatMat(kTail, true), paint = paintMat(s.paint);
  if (P.bed || (s.kind == CarKind::Van && T.cargo)) carCargo(b, s, P, T, lod);
  if (s.kind == CarKind::Bus) busExtras(b, s, P, T, DR, lod);
  const float zr = (P.wsTop + P.roofR) / 2, lr = P.wsTop - P.roofR, yR = P.roofH;
  if (lod < 2) {
    for (int e = 0; e < 2; ++e) {    // delante y detras
      const float dir = e ? -1.f : 1.f, t = e ? P.deck - .03f - T.tailDrop : P.hoodF - T.drop, y0 = P.sill + .06f, hip = mix(y0, t, T.hip), sh = fmaxf(t - T.edge, hip + .02f), yl = (hip + sh) / 2, xw = W * (e ? T.stern : T.nose), bulge = e ? T.bulgeR : T.bulgeF;
      auto z = [&](float x) { return dir * (H + bulge * (1 - (x / xw) * (x / xw))); };
      const float r = clampf((sh - hip) * .5f + .035f, .06f, .115f);
      const Mat& lens = e ? tail : lamp;
      const int k = e ? T.tailKind : T.lampKind;
      const float xo = xw * .97f - r * 1.15f;
      for (float sx : {-1.f, 1.f}) {
        if (e ? k == 1 : k == 1 || k == 2) lampRow(b, sx * xo, yl, z(xo), dir, r, 1, lod, lens);
        if (e ? k == 1 : k == 2) lampRow(b, sx * (xo - r * 2.2f), yl, z(xo - r * 2.2f), dir, r * .86f, 1, lod, lens);
        if (e ? k == 2 : k == 3) lampRow(b, sx * (xw * .97f - .05f), yl + (e ? .04f : 0), z(xw * .97f - .05f), dir, r, 3, lod, lens);
        if (e ? k == 4 : k == 5) lampRow(b, sx * (xo - .03f), yl, z(xo - .03f), dir, r, 5, lod, lens);
      }
      if (e ? k == 3 : k == 4) { b.mat = lens; const int n = lod ? 2 : 4; for (int i = 0; i < n; ++i) { const float a = xw * .94f * (-1 + 2.f * (float)i / (float)n), c = xw * .94f * (-1 + 2.f * (float)(i + 1) / (float)n); const V3 p{a, yl, z(a) + dir * .012f}, q{c, yl, z(c) + dir * .012f}, u{0, .036f, 0}; if (e) b.quad(q, p, p + u, q + u); else b.quad(p, q, q + u, p + u); } }
      if (T.bumper) {
        const float y = P.sill + .19f, zz = dir * (H + bulge * .55f + .03f);
        if (T.bumper == 4 && !e) {
          b.mat = lod ? dark : chrome;
          const float y1 = P.hoodF - .05f, x = xw * .52f;
          if (lod == 0) pipe(b, {{x, y - .08f, zz}, {x, y1, zz + .07f}, {-x, y1, zz + .07f}, {-x, y - .08f, zz}}, .032f, 5), pipe(b, {{xw * .9f, (y + y1) / 2, zz - .06f}, {x, (y + y1) / 2, zz + .05f}, {-x, (y + y1) / 2, zz + .05f}, {-xw * .9f, (y + y1) / 2, zz - .06f}}, .026f, 5);
          else b.box({0, y1, zz + .05f}, {x * 2, .06f, .06f}), b.box({0, (y + y1) / 2, zz + .03f}, {xw * 1.7f, .05f, .05f});
          b.mat = dark;
        } else b.mat = T.bumper == 2 || T.bumper == 4 ? dark : chrome;
        b.box({0, y, zz}, {xw * 2 + .05f, .125f, .12f}, 0, e ? (unsigned)Builder::SKIP_PZ : (unsigned)Builder::SKIP_NZ);
        if (T.bumper == 3) for (float sx : {-1.f, 1.f}) b.box({sx * xw * .45f, y + .05f, zz + dir * .05f}, {.06f, .20f, .07f});
      }
      if (!e && T.grille >= 5) {
        const float yg = yl - .03f, zz = H + T.bulgeF;
        if (T.grille == 5) b.mat = chrome, b.box({0, yg, zz}, {.46f, .31f, .05f}, 0, Builder::SKIP_NZ), b.mat = dark, b.box({0, yg, zz + .012f}, {.38f, .24f, .05f}, 0, Builder::SKIP_NZ);
        if (T.grille == 6) { b.mat = chrome; for (int i = 0; i < (lod ? 3 : 7); ++i) { const float x = xw * .5f * (-1 + 2.f * (float)i / (lod ? 2.f : 6.f)); b.box({x, yl, z(x) + .01f}, {.035f, sh - hip, .04f}, 0, Builder::SKIP_NZ); } }
        if (T.grille == 7) b.mat = dark, b.box({0, P.sill + .24f, H + T.bulgeF * .8f}, {xw * 1.15f, .17f, .05f}, 0, Builder::SKIP_NZ), b.mat = chrome, b.box({0, P.sill + .33f, H + T.bulgeF * .8f + .005f}, {xw * 1.15f, .02f, .05f}, 0, Builder::SKIP_NZ);
        if (T.grille == 8) { b.mat = chrome; for (int i = 0; i < (lod ? 2 : 3); ++i) b.box({0, hip + (sh - hip) * (.2f + .3f * (float)i), H + T.bulgeF * .9f}, {xw * 1.0f, .02f, .05f}, 0, Builder::SKIP_NZ); }
        if (T.grille == 9) for (float sx : {-1.f, 1.f}) b.mat = chrome, b.box({sx * .13f, yg, zz}, {.22f, .24f, .05f}, 0, Builder::SKIP_NZ), b.mat = dark, b.box({sx * .13f, yg, zz + .012f}, {.17f, .19f, .05f}, 0, Builder::SKIP_NZ);
      }
    }
    // Costados
    auto along = [&](float y0, float y1, float x, float za, float zb) {
      alongSide(b, DR, doors, zb, za, [&](float p0, float p1, int bone) {
        for (float sx : {1.f, -1.f}) {
          const V3 a{sx * x, y0, sx > 0 ? p1 : p0}, e{sx * x, y0, sx > 0 ? p0 : p1}, u{0, y1 - y0, 0};
          b.boneA = (uint8_t)(bone ? bone + (sx < 0) : 0), b.quad(a, e, e + u, a + u);
        }
        b.boneA = 0;
      });
    };
    if (T.sides == 1) b.mat = dark, along(P.sill, P.sill + .16f, W + .010f, P.frontZ - ar, P.rearZ + ar);
    if (T.sides == 2) b.mat = chrome, along(P.belt - .115f, P.belt - .085f, W * 1.0f + .006f, H - .5f, -H + .5f);
    if (T.sides == 3) { b.mat = dark; for (int i = 0; i < 3; ++i) { const float z = P.frontZ - ar - .10f - (float)i * .08f; along(mix(P.sill, P.belt, .45f), mix(P.sill, P.belt, .72f), W + .008f, z, z - .045f); } }
    if (T.sides == 4) { b.mat = chrome; for (float sx : {-1.f, 1.f}) if (s.kind == CarKind::Truck) b.tube({sx * W * .86f, P.sill + .3f, P.roofR - .06f}, {sx * W * .86f, yR + .45f, P.roofR - .06f}, .075f, .075f, lod ? 5 : 7, false, true); else b.tube({sx * (W + .015f), P.sill + .03f, P.frontZ - ar}, {sx * (W + .015f), P.sill + .03f, P.rearZ + ar}, .05f, .05f, lod ? 4 : 6, true, true); }
    if (T.sides == 5) {
      b.mat = dark;
      const int n = lod ? 4 : 8;
      for (float wz : {P.frontZ, P.rearZ}) {
      std::vector<float> cut;                    // el arco se parte donde lo cruza el borde de una puerta
      for (int i = 0; i <= n; ++i) cut.push_back(PI * (float)i / (float)n);
      if (doors) for (float e : {DR.za, DR.zb, DR.zc, DR.zd}) if (fabsf(e - wz) < ar - .01f && !(DR.zc <= DR.zd && (e == DR.zc || e == DR.zd))) cut.push_back(acosf((e - wz) / ar));
      std::sort(cut.begin(), cut.end());
      for (size_t i = 0; i + 1 < cut.size(); ++i) {
        const float a = cut[i], c = cut[i + 1], r0 = ar - .005f, r1 = ar + .065f, zm = wz + cosf((a + c) / 2) * ar, x = W + T.flare + .008f;
        const int o = !doors ? 0 : zm < DR.za && zm > DR.zb ? 1 : DR.zc > DR.zd && zm < DR.zc && zm > DR.zd ? 3 : 0;
        for (float sx : {1.f, -1.f}) {
          auto q = [&](float t, float r) { return V3{sx * x, P.wheelR + sinf(t) * r, wz + cosf(t) * r}; };
          b.boneA = (uint8_t)(o ? o + (sx < 0) : 0);
          if (sx > 0) b.quad(q(a, r0), q(a, r1), q(c, r1), q(c, r0)); else b.quad(q(c, r0), q(c, r1), q(a, r1), q(a, r0));
        }
        b.boneA = 0;
      }
      }
    }
    if (T.exhaust && lod == 0) { b.mat = chrome; for (int i = 0; i < T.exhaust; ++i) { const float x = T.exhaust == 1 ? .5f : T.exhaust == 2 ? (i ? .55f : -.55f) : T.exhaust == 3 ? .10f * (float)(i - 1) / W : (i & 1 ? 1.f : -1.f) * (i < 2 ? .62f : .48f); b.tube({x * W, P.sill + .05f, -H + .1f}, {x * W, P.sill + .05f, -H - .07f}, .036f, .036f, 6, false, false); } }
    if (T.scoop == 3) { b.mat = dark; for (float sx : {-1.f, 1.f}) b.box({sx * W * .42f, mix(P.hoodR, P.hoodF, .4f) + .03f, mix(P.wsBase, H, .45f)}, {.22f, .025f, .34f}, 0, Builder::SKIP_NY); }
    if (T.scoop == 4) b.mat = paint, b.box({0, mix(P.hoodR, P.hoodF, .35f) + .03f, mix(P.wsBase, H, .42f)}, {.62f, .06f, (H - P.wsBase) * .62f}, 0, Builder::SKIP_NY);
    if (T.scoop == 5) b.mat = chrome, b.box({0, mix(P.hoodR, P.hoodF, .35f) + .045f, mix(P.wsBase, H, .45f)}, {.03f, .03f, (H - P.wsBase) * .7f}, 0, Builder::SKIP_NY);
  }
  if (T.spoiler == 4) {
    b.mat = dark;
    b.box({0, P.deck + .34f, -H + .16f}, {P.W * .9f, .035f, .30f});
    if (lod < 2) for (float sx : {-1.f, 1.f}) b.box({sx * W * .9f, P.deck + .34f, -H + .16f}, {.025f, .16f, .32f}), b.box({sx * W * .5f, P.deck + .16f, -H + .2f}, {.04f, .34f, .12f}, 0, Builder::SKIP_NY | Builder::SKIP_PY);
  }
  if (T.spoiler == 5) b.mat = paint, b.box({0, yR - .02f, P.roofR - .06f}, {P.roofW * 1.8f, .04f, .26f});
  switch (T.kit) {
    case 1: b.mat = s.kind == CarKind::Truck ? paint : dark; if (s.kind == CarKind::Truck) { const float x = P.roofW * .85f, y = yR + .5f; b.quad({-x, yR - .02f, P.wsTop}, {x, yR - .02f, P.wsTop}, {x, y, P.roofR}, {-x, y, P.roofR}), b.tri({x, yR - .02f, P.wsTop}, {x, yR - .02f, P.roofR}, {x, y, P.roofR}), b.tri({-x, yR - .02f, P.roofR}, {-x, yR - .02f, P.wsTop}, {-x, y, P.roofR}), b.quad({x, yR, P.roofR}, {-x, yR, P.roofR}, {-x, y, P.roofR}, {x, y, P.roofR}); } else b.box({0, yR + .15f, zr}, {P.roofW * 1.25f, .24f, lr * .66f}); break;
    case 2: b.mat = dark, b.box({0, yR + .06f, P.wsTop - .08f}, {P.roofW * 1.8f, .06f, .08f}); if (lod < 2) for (int i = 0; i < 4; ++i) lampRow(b, P.roofW * (-.72f + .48f * (float)i), yR + .11f, P.wsTop - .03f, 1, .075f, lod ? 5 : 1, lod, lamp); break;
    case 3: if (lod < 2) b.mat = dark, b.box({0, yR + .012f, P.wsTop - lr * .32f}, {P.roofW * 1.15f, .02f, fminf(lr * .42f, .9f)}, 0, Builder::SKIP_NY); break;
    case 4: if (lod == 0) b.mat = dark, b.tube({P.roofW * .6f, yR - .03f, P.roofR + .1f}, {P.roofW * .6f, yR + .42f, P.roofR - .22f}, .009f, .004f, 3, false, false); break;
    case 5: b.mat = flatMat(kWood), b.box({-.12f, yR + .17f, zr + lr * .16f}, {P.roofW * 1.1f, .26f, lr * .34f}), b.mat = trim, b.box({.08f, yR + .13f, zr - lr * .24f}, {P.roofW * 1.0f, .20f, lr * .30f}); if (lod < 2) b.mat = flatMat(rgb(206, 60, 48)), b.box({.05f, yR + .36f, zr + lr * .14f}, {P.roofW * .7f, .14f, lr * .22f}); break;
    case 6: b.mat = flatMat(kPale), b.box({0, yR + .10f, zr - lr * .1f}, {.82f, .20f, .72f}, 0, Builder::SKIP_NY); break;
    case 7: b.mat = dark, b.box({0, yR + .0f, P.wsTop + .10f}, {P.roofW * 1.85f, .05f, .26f}); break;
    case 8: b.mat = flatMat(kPale), b.box({-.16f, yR + .09f, zr}, {.42f, .05f, fminf(lr * 1.25f, 2.6f)}); b.mat = flatMat(rgb(206, 60, 48)), b.box({.26f, yR + .09f, zr - .1f}, {.36f, .05f, fminf(lr * 1.1f, 2.3f)}); break;
    case 9: b.mat = dark, b.box({0, P.deck + .06f, P.rwBase + .16f}, {W * 1.5f, .16f, .34f}, 0, Builder::SKIP_NY); break;
    case 10: {
      b.mat = lod ? dark : chrome;
      const float x = W * .72f, y = P.roofH - .04f, z = mix(P.wsTop, P.roofR, .52f);
      if (lod == 0) pipe(b, {{x, P.belt - .1f, z}, {x * .86f, y, z}, {-x * .86f, y, z}, {-x, P.belt - .1f, z}}, .03f, 5);
      else b.box({0, y, z}, {x * 1.8f, .05f, .05f}), b.box({x * .95f, (P.belt + y) / 2, z}, {.05f, y - P.belt, .05f}), b.box({-x * .95f, (P.belt + y) / 2, z}, {.05f, y - P.belt, .05f});
      break;
    }
    default: break;
  }
}
// Motos: ocho clases. Asiento, manillar y estribos quedan donde los espera quien la lleva
static Model buildMotoStyle(const CarSpec& s, const Prof& P, const CarTrait& T, int lod) {
  Builder b;
  const Mat paint = paintMat(s.paint), dark = flatMat(rgb(34, 35, 38)), chrome = paintMat(kChrome), lamp = flatMat(kLamp, true), tail = flatMat(kTail, true), seat = texMat(T_CLOTH, rgb(62, 54, 50)), trim = flatMat(kTrim);
  const int g = lod == 0 ? 8 : lod == 1 ? 5 : 4, k = T.cargo;
  const float zf = P.frontZ, zr = P.rearZ, R = P.wheelR, bar = P.hoodF, tank = P.hoodR;
  auto tube = [&](V3 a, V3 c, float r0, float r1) { b.tube(a, c, r0, r1, lod ? 4 : 6, false, false); };
  const bool scooter = k == 4, sport = k == 2, cruiser = k == 3, trail = k == 6, tour = k == 5, box = k == 7, cafe = k == 8;
  // Lo que se le pone encima, a medida de cada modelo: cajon, baul, cupula y alforjas
  const float u = T.fit ? clampf((T.noseL - .4f) * 2, 0, 1) : .5f, v = T.fit ? clampf((T.sternL - .4f) * 2, 0, 1) : .5f, w = T.fit ? clampf((T.hip - .44f) * 4, 0, 1) : .5f, e = T.fit ? clampf((T.nose - .68f) * 5, 0, 1) - .5f : 0, h = T.fit ? clampf((T.stern - .68f) * 5, 0, 1) - .5f : 0;   // e y h, de -0,5 a 0,5
  b.mat = chrome;
  for (float x : {-.09f, .09f}) {
    tube({x, R, zf}, {x, bar - .06f, .46f}, .026f, .03f);
    if (lod < 2) tube({x, R, zr}, {x, .60f, -.30f}, .025f, .025f);
  }
  if (!scooter) {   // escape: bajo a un lado, doble, o alto
    const float up = trail || T.exhaust == 3 ? .36f : .09f;
    tube({.13f, R + .05f, .05f}, {.14f, R + up + .10f * e, zr - .10f + .34f * h}, .035f, .05f + .03f * e);
    if (T.exhaust == 2) tube({-.13f, R + .05f, .05f}, {-.14f, R + up + .10f * e, zr - .10f + .34f * h}, .035f, .05f + .03f * e);
  } else if (T.exhaust > 1 && lod < 2) tube({-.17f, .30f, -.20f}, {-.18f, .36f, zr - .14f}, .035f, .045f);
  b.mat = dark;
  tube({-.34f, bar, .36f}, {.34f, bar, .36f}, .018f, .018f);
  if (lod < 2) for (float x : {-.34f, .34f}) tube({x * .8f, bar, .36f}, {x * 1.05f, bar + .005f, .32f}, .024f, .024f);
  if (T.sides == 1 && lod < 2 && !scooter) b.mat = chrome, b.tube({-.13f, .48f, .12f}, {.13f, .48f, .12f}, .13f, .13f, 7, true, true), b.tube({-.13f, .46f, -.12f}, {.13f, .46f, -.12f}, .13f, .13f, 7, true, true), b.mat = dark;
  if (T.sides == 2 && lod < 2 && !scooter) { b.mat = chrome; for (float sx : {-1.f, 1.f}) for (float q : {-.10f, .12f}) b.box({sx * .17f, .50f, q}, {.10f, .16f, .12f}); b.mat = dark; }   // cilindros a los lados
  if (T.sides == 3 && lod < 2 && !scooter) { b.mat = paint; for (float sx : {-1.f, 1.f}) b.box({sx * .13f, .33f, .10f}, {.05f, .20f, .62f}); b.mat = dark; }                                                              // quilla
  if (!scooter) b.box({0, .47f - .04f * h, .05f}, {.26f + .08f * e, .34f + .08f * h, .46f + .14f * e});
  if (lod < 2 && !scooter) b.box({0, .28f, .02f}, {.18f, .10f + .06f * e, .5f});
  // Cuerpo por secciones a lo largo de Z: deposito, colin
  const float zz[6] = {.44f, .30f, .06f, -.14f, -.40f, zr - .14f - .22f * e}, dy = tank - .86f;
  const float y[6] = {.84f + dy, .86f + dy, .82f + dy * .8f, .70f, .72f, (sport || cafe ? .90f : cruiser ? .66f : trail ? .88f : .84f) + .14f * h}, wd[6] = {.10f, cruiser ? .20f : trail ? .13f : .17f, cruiser ? .21f : .18f, .14f, cruiser ? .19f : .14f, sport ? .05f : cruiser ? .11f : .06f}, hh[6] = {.08f, sport ? .15f : .13f, .15f, .09f, .07f, .04f};
  if (!scooter)
    for (int i = 0; i < 5; ++i) {
      b.mat = i == 3 ? seat : paint;
      for (int q = 0; q < g; ++q) {
        const float a = 2 * PI * (float)q / (float)g, c = 2 * PI * (float)(q + 1) / (float)g;
        auto V = [&](int j, float t) { return V3{cosf(t) * wd[j], y[j] + sinf(t) * hh[j], zz[j]}; };
        b.quad(V(i, a), V(i, c), V(i + 1, c), V(i + 1, a));
      }
    }
  b.mat = seat, b.box({0, .80f, cafe ? -.24f : -.30f}, {cruiser ? .32f : .27f, .07f, cafe ? .42f : .56f});
  if (T.scoop == 1) b.box({0, .86f, -.62f}, {.24f, .07f, .26f});                                                     // plaza de atras, mas alta
  if (T.scoop == 2 && lod < 2) { b.box({0, 1.10f, -.80f}, {.24f + .08f * h, .26f + .14f * e, .05f}); b.mat = chrome; for (float x : {-.11f, .11f}) tube({x, .74f, -.72f}, {x, 1.18f, -.84f}, .012f, .012f); }  // respaldo
  if (T.kit == 1) { b.mat = flatMat(kGlassD); const float h = bar + .20f + .32f * u, z = .36f - .12f * v; b.quad({-.17f, bar + .02f, .44f}, {.17f, bar + .02f, .44f}, {.14f, h, z}, {-.14f, h, z}), b.quad({.17f, bar + .02f, .43f}, {-.17f, bar + .02f, .43f}, {-.14f, h, z - .01f}, {.14f, h, z - .01f}); }
  if (T.kit == 2) { b.mat = seat; for (float sx : {-1.f, 1.f}) b.box({sx * .23f, .62f, zr + .06f}, {.10f + .08f * w, .20f + .12f * u, .26f + .20f * v}, .6f); }
  if (T.kit == 3) b.mat = dark, b.box({0, .87f + .09f + .08f * u, zr - .10f}, {.30f + .12f * w, .18f + .16f * u, .24f + .16f * v});
  if (T.kit == 4 && lod < 2) { b.mat = chrome; for (float sx : {-1.f, 1.f}) tube({sx * .10f, .70f, .30f}, {sx * .30f, .46f, .26f}, .016f, .016f), tube({sx * .30f, .46f, .26f}, {sx * .10f, .26f, .28f}, .016f, .016f); }
  if (cafe) b.mat = paint, b.box({0, .86f, -.56f}, {.22f, .13f, .20f});
  b.mat = paint;
  for (int i = 0; i < (lod < 2 ? 4 : 1); ++i) {
    const float a = .5f + (float)i * .5f, c = a + .5f, r = (trail ? R + .13f : R + .045f) + .05f * (T.fit ? u : 0), w = (scooter ? .09f : .07f) + .03f * e;
    b.quad({-w, R + sinf(a) * r, zf + cosf(a) * r}, {w, R + sinf(a) * r, zf + cosf(a) * r}, {w, R + sinf(c) * r, zf + cosf(c) * r}, {-w, R + sinf(c) * r, zf + cosf(c) * r});
    if (cruiser || scooter || tour) b.quad({-w, R + sinf(a) * r, zr + cosf(a) * r}, {w, R + sinf(a) * r, zr + cosf(a) * r}, {w, R + sinf(c) * r, zr + cosf(c) * r}, {-w, R + sinf(c) * r, zr + cosf(c) * r});
  }
  if (scooter) {   // escudo, piso y carenado trasero
    const float a = .21f + .08f * e, c = .17f + .08f * h, y1 = .92f + (T.fit ? .10f * u - .07f : 0);
    b.quad({-a, .36f, .50f}, {a, .36f, .50f}, {c, y1, .40f}, {-c, y1, .40f}), b.quad({a, .36f, .48f}, {-a, .36f, .48f}, {-c, y1, .38f}, {c, y1, .38f});
    b.box({0, .33f, .16f}, {.38f + .10f * e, .07f + .04f * h, .66f}), b.box({0, .58f - .03f * h, -.44f - .10f * e}, {.32f + .10f * h, .40f + .06f * h, .72f + .20f * e}), b.box({0, bar - .02f, .37f}, {.30f + .10f * h, .13f + .06f * e, .14f});
  }
  if (sport || tour) {   // carenado y cupula
    const float x = tour ? .25f : .19f;
    b.quad({-x, .52f, .56f}, {x, .52f, .56f}, {x * .8f, bar + .02f, .62f}, {-x * .8f, bar + .02f, .62f});
    for (float sx : {1.f, -1.f}) { const V3 a{sx * x, .42f, .50f}, c{sx * x * 1.02f, .42f, .10f}, d{sx * x, .80f, .16f}, e{sx * x * .85f, bar, .60f}; if (sx > 0) b.quad(a, c, d, e); else b.quad(c, a, e, d); }
    b.mat = flatMat(kGlassD);
    const float t = tour ? .34f : .17f;
    b.quad({-x * .8f, bar + .02f, .62f}, {x * .8f, bar + .02f, .62f}, {x * .6f, bar + t, .44f}, {-x * .6f, bar + t, .44f}), b.quad({x * .8f, bar + .02f, .61f}, {-x * .8f, bar + .02f, .61f}, {-x * .6f, bar + t, .43f}, {x * .6f, bar + t, .43f});
  }
  if (tour) { b.mat = paint; for (float sx : {-1.f, 1.f}) b.box({sx * .30f, .60f, zr + .02f}, {.18f, .30f, .46f}); b.box({0, .98f, zr - .06f}, {.38f, .24f, .30f}); }
  if (box) b.mat = flatMat(T.stripe & 1 ? rgb(206, 60, 48) : kPale), b.box({0, .85f + .14f + .14f * u, zr + .05f - .06f * w}, {.36f + .20f * w, .28f + .28f * u, .34f + .20f * v}), b.mat = dark, b.box({0, .84f, zr + .02f}, {.40f, .03f, .46f});
  if (trail && lod < 2) b.mat = trim, b.box({0, .96f, zr + .02f}, {.24f, .03f, .34f});
  b.mat = lamp;
  if (!scooter && !sport && T.lampKind == 1) lampRow(b, 0, .86f, .56f + (tour ? .07f : 0), 1, .095f, 1, lod, lamp); else if (sport || T.lampKind == 2) for (float x : {-.09f, .09f}) b.box({x, .84f, .60f}, {.10f, .06f, .06f}); else b.box({0, scooter ? bar - .10f : .86f, scooter ? .45f : .56f + (tour ? .06f : 0)}, {.16f, .15f, .08f});
  b.mat = tail, b.box({0, scooter ? .62f : y[5] - .02f, zr - (scooter ? .12f + .20f * e : .16f + .22f * e)}, {.14f, .06f, .04f});
  return b.finish(48);
}
// Quien va dentro, pintado sobre los cristales: es lo que se ve desde unos metros, cuando la malla ya no tiene interior. Usa los colores
// de base de piel y camisa, que el juego cambia por los de esa persona. Sin conductor, no se dibuja.
Model buildOccupants(CarKind k, uint16_t skin, uint16_t shirt) {
  Builder b;
  if (k == CarKind::Moto) return b.finish(30);
  const Prof P = prof(k);
  const CarTrait& T = trait();
  const float W = P.W * .5f, bw = W * T.belt, rw = P.roofW, yr = P.roofH - .045f;
  if (gProf && T.open) return b.finish(30);
  const V3 at = carSeat(k);
  const Mat ms = flatMat(skin), mt = texMat(T_CLOTH, shirt);
  // Cabeza y hombros en un plano: o, eje a lo ancho y eje hacia arriba
  auto bust = [&](V3 o, V3 u, V3 v, float s, bool head) {
    b.mat = mt, b.quad(o - u * (.20f * s), o + u * (.20f * s), o + u * (.13f * s) + v * (.17f * s), o - u * (.13f * s) + v * (.17f * s));
    b.mat = ms;
    const V3 c = o + v * (.29f * s);
    if (!head) return b.quad(c - u * (.085f * s) - v * (.11f * s), c + u * (.085f * s) - v * (.11f * s), c + u * (.075f * s) + v * (.11f * s), c - u * (.075f * s) + v * (.11f * s));
    V3 h[6];
    for (int i = 0; i < 6; ++i) { const float a = 2 * PI * ((float)i + .5f) / 6; h[i] = c + u * (cosf(a) * .095f * s) + v * (sinf(a) * .125f * s); }
    b.quad(h[0], h[1], h[2], h[3]), b.quad(h[0], h[3], h[4], h[5]);
  };
  const float eye = fminf(at.y + 1.16f, yr - .16f);           // la cara, por debajo del techo
  const float low = fmaxf(eye - .29f, P.belt + .02f);
  {  // parabrisas
    const V3 a{0, P.belt, P.wsBase}, c{0, yr, P.wsTop};
    const V3 v = norm(c - a), n = norm(cross({1, 0, 0}, v));
    const float u = (low - P.belt) / fmaxf(yr - P.belt, .2f), bow = mix(.10f, .05f, u), x = at.x / fmaxf(mix(bw, rw, u), .3f);
    bust(a + (c - a) * u + V3{at.x, .01f, bow * (1 - x * x) + .012f} + n * .012f, {1, 0, 0}, v, 1, true);
  }
  for (float sx : {1.f, -1.f}) {  // ventanillas
    const V3 a{sx * bw, P.belt, 0}, c{sx * rw, yr, 0};
    const V3 v = norm(c - a);
    const float u = (low - P.belt) / fmaxf(yr - P.belt, .2f);
    const V3 o = a + (c - a) * u;
    const float zc = clampf(at.z - .02f, mix(P.wsBase, P.rwBase, P.windows > 1 ? .9f / (float)P.windows : P.windows == 1 ? .3f : T.cutB) + .22f, mix(P.wsBase, P.wsTop, .7f) - .1f);
    if (P.windows != 1 || at.z > P.roofR) bust({o.x + sx * .014f, o.y, zc}, {0, 0, -sx}, v, sx > 0 ? 1.f : .86f, true);
    if (k == CarKind::Bus) for (int i = 1; i < P.windows; ++i) if ((i * 5 + (sx > 0)) % 3) bust({o.x + sx * .014f, fmaxf(low, P.belt + .12f), mix(P.wsBase, P.rwBase, ((float)i + .5f) / (float)P.windows)}, {0, 0, -sx}, v, 1, false);
  }
  return b.finish(30);
}
Model buildFarWheels(CarKind k) {   // ruedas quietas para la malla lejana: ahorra cuatro dibujos por coche
  Builder b;
  const CarDims d = carDims(k);
  const bool moto = k == CarKind::Moto;
  b.mat = flatMat(rgb(34, 34, 36));
  for (float z : {d.frontZ, d.rearZ}) for (float sx : {1.f, -1.f}) {
    const float x = moto ? sx * .05f : sx * (d.wheelX + .105f * d.wheelR / .34f), r = d.wheelR;
    V3 h[6];
    for (int i = 0; i < 6; ++i) { const float a = 2 * PI * (float)i / 6; h[sx > 0 ? 5 - i : i] = {x, r + sinf(a) * r, z + cosf(a) * r}; }
    b.quad(h[0], h[1], h[2], h[3]), b.quad(h[0], h[3], h[4], h[5]);
    if (!moto) { const float xi = x - sx * .2f; b.quad({fminf(x, xi), 0, z + r * .5f}, {fmaxf(x, xi), 0, z + r * .5f}, {fmaxf(x, xi), r, z + r}, {fminf(x, xi), r, z + r}), b.quad({fmaxf(x, xi), 0, z - r * .5f}, {fminf(x, xi), 0, z - r * .5f}, {fminf(x, xi), r, z - r}, {fmaxf(x, xi), r, z - r}); }
  }
  return b.finish(20);
}
#endif

Model buildCar(const CarSpec& s, int lod) {
#ifdef GP4_CAR_VARIANTS
  if (s.kind == CarKind::Moto && gProf) return buildMotoStyle(s, *gProf, gTrait, lod);
#endif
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

#ifdef GP4_CAR_VARIANTS
  const CarTrait& TR = trait();
  Mat clear = glass;                  // de cerca, la cabina de furgonetas, camiones y autobuses se ve: hay alguien conduciendo
  clear.color = rgb(108, 134, 148), clear.alpha = 120;
  const Mat& front = lod == 0 && !see ? clear : glass;
  auto halfW = [&](float q) {
    const float e = H - fabsf(q), k = q > 0 ? TR.nose : TR.stern;
    return W * (k + (1 - k) * smooth(0, q > 0 ? TR.noseL : TR.sternL, e));
  };
  auto flare = [&](float q) {         // aletas ensanchadas sobre las ruedas
    float f = 0;
    if (TR.flare > 0) for (float wz : {P.frontZ, P.rearZ}) f = fmaxf(f, 1 - smooth(ar * .7f, ar * 1.5f, fabsf(q - wz)));
    return f * TR.flare;
  };
#else
  auto halfW = [&](float q) {
    float e = H - fabsf(q);
    float t = smooth(0, .62f, e);
    return W * (.80f + .20f * t);
  };
#endif
  auto topY = [&](float q) {
    if (q > P.wsBase) {
      float t = (q - P.wsBase) / (H - P.wsBase);
#ifdef GP4_CAR_VARIANTS
      float y = mix(P.hoodR, P.hoodF, powf(t, TR.hoodPow));
      return y - TR.drop * smooth(.9f, 1.f, t);
#else
      float y = mix(P.hoodR, P.hoodF, powf(t, 1.6f));
      return y - .16f * smooth(.9f, 1.f, t);
#endif
    }
    if (q > P.rwBase) return mix(P.belt, P.deck, (P.wsBase - q) / (P.wsBase - P.rwBase));
    float t = (P.rwBase - q) / (P.rwBase + H);
#ifdef GP4_CAR_VARIANTS
    return P.deck - .03f * t - TR.tailDrop * smooth(.88f, 1.f, t);
#else
    return P.deck - .03f * t - .10f * smooth(.88f, 1.f, t);
#endif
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
#ifdef GP4_CAR_VARIANTS
    const float f = flare(q);
    float hip = mix(P.sill, t, TR.hip), sh = t - TR.edge;
#else
    float hip = mix(P.sill, t, .56f), sh = t - .075f;
#endif
    float y1 = fmaxf(y0 + .015f, mix(P.sill, t, .24f)), y2 = fmaxf(y1 + .015f, hip);
    sh = fmaxf(sh, y2 + .02f);
#ifdef GP4_CAR_VARIANTS
    o[0] = {w * TR.low + f, y0, q};
    o[1] = {w * .995f + f, y1, q};
    o[2] = {w + f * .8f, y2, q};
    o[3] = {w * TR.side, sh, q};
    o[4] = {w * TR.belt, t - .008f, q};
#else
    o[0] = {w * .955f, y0, q};
    o[1] = {w * .995f, y1, q};
    o[2] = {w, y2, q};
    o[3] = {w * .955f, sh, q};
    o[4] = {w * .83f, t - .008f, q};
#endif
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
#ifdef GP4_CAR_VARIANTS
        if ((zm > 0 && TR.lampKind) || (zm < 0 && TR.tailKind)) ;   // faros propios: el costado queda liso
        else
#endif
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
#ifdef GP4_CAR_VARIANTS
    const float bulge = side ? -TR.bulgeR : TR.bulgeF;
#else
    float bulge = side ? -.05f : .06f;
#endif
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
          const int G = T.grille < 5 ? T.grille : T.grille == 6 || T.grille == 8 ? 1 : 2;
          if (!side && k == 1) b.mat = centre && G != 2 ? (G == 3 ? chrome : dark) : paint;
          if (k == 2 && (side ? T.tailKind : T.lampKind)) {
            b.mat = side ? paint : mid > (cols < 6 ? 9.f : .5f) || G == 2 ? paint : G == 3 ? chrome : dark;
          } else if (k == 2) {
            if (cols < 6) b.mat = side ? tail : lamp;
            else if (side) b.mat = mid > T.tail || T.tailBar ? tail : paint;
            else b.mat = mid > T.lamp ? lamp : G == 2 ? paint : G == 3 ? chrome : G == 1 ? dark : G == 4 ? (mid > .1f && mid < .2f ? chrome : dark) : mid < .2f ? chrome : dark;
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
#ifdef GP4_CAR_VARIANTS
  const float bw = W * TR.belt;
#else
  const float bw = W * .83f;
#endif
  const float rw = P.roofW, yb = P.belt - .005f, ydk = P.deck - .008f, yr = P.roofH - .045f;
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
#ifdef GP4_CAR_VARIANTS
    else if (TR.third)
      cut = {0, .055f, TR.cutB, TR.cutB + .045f, TR.cutC, TR.cutC + .03f, .965f, 1};
    else
      cut = {0, .055f, two ? .60f : TR.cutB, two ? .66f : TR.cutB + .045f, two ? .94f : TR.cutC, 1};
#else
    else
      cut = {0, .055f, two ? .60f : .43f, two ? .66f : .475f, two ? .94f : .83f, 1};
#endif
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
      if (const int o = doors && (P.windows < 2 || (gProf && k == 1)) ? (k == 1 ? 1 : k == 3 && rear ? 3 : 0) : 0) {
        for (int h = 0; h < 2; ++h) {
          b.boneA = (uint8_t)(o + h), b.mat = k == 1 ? front : glass;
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
#ifdef GP4_CAR_VARIANTS
      b.mat = front;
#endif
      b.quad(wb[i], wb[i + 1], wt[i + 1], wt[i]);
#ifdef GP4_CAR_VARIANTS
      b.mat = glass;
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
      const float zi0 = P.wsBase - .05f, zi1 = DR.zb - .55f, zs = TR.fit ? carSeat(s.kind).z : (s.kind == CarKind::Truck ? P.frontZ - .1f : P.frontZ - .55f), y1 = P.roofH - .08f;
      b.mat = trim;
      face({-xi, fl, zi0}, {xi, fl, zi0}, {xi, fl, zi1}, {-xi, fl, zi1}, {0, 1, 0});
      face({-xi, fl, zi1}, {xi, fl, zi1}, {xi * .9f, y1, zi1}, {-xi * .9f, y1, zi1}, {0, 0, 1});
      b.mat = dark;
      face({-xi * .9f, y1, zi1}, {xi * .9f, y1, zi1}, {xi * .9f, y1, P.wsTop - .1f}, {-xi * .9f, y1, P.wsTop - .1f}, {0, -1, 0});
      b.box({0, P.belt - .13f, P.wsBase - .24f}, {W * 1.62f, .24f, .36f}, 0, Builder::SKIP_NY | Builder::SKIP_PZ);
      b.mat = seat;
      const float ys = TR.fit ? carSeat(s.kind).y + .39f : s.kind == CarKind::Truck ? 1.24f : .84f, xs = TR.fit ? carSeat(s.kind).x : .50f;
      for (float x : {-xs, xs}) b.box({x, (ys + fl) / 2, zs}, {.52f, ys - fl, .5f}, .6f, Builder::SKIP_NY), b.box({x, ys + .32f, zs - .28f}, {.50f, .66f, .12f}, .6f, Builder::SKIP_NY);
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
#ifdef GP4_CAR_VARIANTS
    const float zs = TR.fit ? carSeat(s.kind).z + .06f : mix(P.wsTop, P.roofR, P.bed ? .5f : .18f);
#else
    float zs = mix(P.wsTop, P.roofR, P.bed ? .5f : .18f);
#endif
    for (float x : {-.37f, .37f}) {
      seatAt(x, zs, .5f);
      b.box({x, fl + .16f + .7f, zs - .43f}, {.26f, .17f, .1f});
    }
    if (!P.bed) seatAt(0, mix(P.wsTop, P.roofR, .82f), 1.25f);
  }
#ifdef GP4_CAR_VARIANTS
  if (lod == 0 && s.kind == CarKind::Bus) {   // puesto del conductor y mampara: detras del parabrisas hay alguien
    const float fl = P.sill + .13f, zb = carSeat(s.kind).z - .55f, y1 = P.roofH - .1f, xi = W * .82f;
    b.mat = trim;
    b.quad({-xi, fl, P.wsBase - .05f}, {xi, fl, P.wsBase - .05f}, {xi, fl, zb}, {-xi, fl, zb});
    b.quad({-xi, fl, zb}, {xi, fl, zb}, {xi, y1, zb}, {-xi, y1, zb});
    b.mat = dark;
    b.box({0, P.belt - .10f, P.wsBase - .24f}, {W * 1.62f, .24f, .36f}, 0, Builder::SKIP_NY | Builder::SKIP_PZ);
    b.quad({-xi, y1, zb}, {xi, y1, zb}, {xi, y1, P.wsTop - .1f}, {-xi, y1, P.wsTop - .1f});
    b.mat = seat;
    const V3 at = carSeat(s.kind);
    b.box({at.x, at.y + .26f, at.z - .06f}, {.52f, .5f, .5f}, .6f, Builder::SKIP_NY), b.box({at.x, at.y + .76f, at.z - .32f}, {.5f, .7f, .12f}, .6f, Builder::SKIP_NY);
  }
#endif
  carExtras(b, s, carDims(s.kind), lod, W, P.roofH);
#ifdef GP4_CAR_VARIANTS
  if (gProf) carStyle(b, s, P, DR, doors, lod);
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
#ifdef GP4_CAR_VARIANTS
  if (s.kind == CarKind::Taxi && gProf && gTrait.cargo) {   // cada compania, su rotulo
    Mat t;
    t.color = rgb(250, 236, 168), t.unlit = true, b.mat = t;
    const float z = (P.wsTop + P.roofR) / 2, y = P.roofH;
    switch (gTrait.cargo) {
      case 1: b.box({0, y + .09f, z}, {.52f, .15f, .2f}, 0, Builder::SKIP_NY); break;
      case 2: b.box({0, y + .12f, z}, {.24f, .22f, .7f}, 0, Builder::SKIP_NY); break;
      case 3: b.box({0, y + .08f, z + .25f}, {.86f, .12f, .14f}, 0, Builder::SKIP_NY); break;
      default: b.box({0, y + .07f, z}, {.36f, .11f, .16f}, 0, Builder::SKIP_NY); if (lod < 2) b.mat = dark, b.box({0, y + .22f, z - .1f}, {.30f, .20f, .9f}, 0, Builder::SKIP_NY); break;
    }
  } else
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
