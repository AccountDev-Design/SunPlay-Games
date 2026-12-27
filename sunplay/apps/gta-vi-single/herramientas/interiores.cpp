// Interiores propios. Reutiliza las piezas de core/src/interiors.cpp y anade las viviendas de los protagonistas, el bar, el
// motel, la oficina, la base de taxis y el varadero. La casa del cayo tiene tres etapas, que siguen a la historia.
#include "../../../../core/src/interiors.cpp"
#include "armas.h"
#include "interiores.h"
namespace gp4 {
namespace {
// Pared interior con hueco de puerta. `at`: posicion de la pared; de a a c; hueco centrado en door (ancho 1,1 m)
void wall(Room& R, bool alongX, float at, float a, float c, float door, uint16_t col, float h) {
  const Mat m = tex(T_PLASTER, col);
  auto piece = [&](float p, float q, float y0, float y1) {
    if (q - p < .05f) return;
    const float mid = (p + q) / 2, l = q - p;
    R.b.mat = m;
    R.b.box(alongX ? V3{mid, (y0 + y1) / 2, at} : V3{at, (y0 + y1) / 2, mid}, alongX ? V3{l, y1 - y0, .12f} : V3{.12f, y1 - y0, l}, 2.4f, y0 < .01f ? (unsigned)Builder::SKIP_NY : 0u);
    if (y0 < 1) alongX ? R.solid(mid, at, l, .14f) : R.solid(at, mid, .14f, l);
  };
  if (door < -90) return piece(a, c, 0, h);
  piece(a, door - .55f, 0, h), piece(door + .55f, c, 0, h), piece(door - .55f, door + .55f, 2.15f, h);
}
void kitchen(Room& R, float x, float z, float w) {   // encimera contra el fondo, con placa, fregadero y nevera
  R.counter(x, z, w);
  R.box(flat(rgb(48, 50, 54)), x - w * .25f, 1.01f, z, .56f, .02f, .5f, 0), R.box(flat(rgb(190, 196, 200)), x + w * .22f, .985f, z, .6f, .05f, .42f, 0);
  R.box(tex(T_WOOD, rgb(236, 228, 212)), x, 1.55f, z - .16f, w, .62f, .34f);
  R.box(flat(rgb(222, 226, 228)), x + w / 2 + .45f, 0, z, .74f, 1.85f, .72f, 0), R.solid(x + w / 2 + .45f, z, .8f, .8f);
  R.spot(x + w / 2 + .45f, z + .95f, PI, VI_USE_FRIDGE);
}
void bath(Room& R, float x, float z) {              // inodoro, lavabo y ducha en un cuarto de 2,2 x 2,2
  const Mat w = flat(rgb(244, 246, 246));
  R.box(w, x - .75f, 0, z - .65f, .4f, .42f, .6f, 0), R.box(w, x - .75f, .42f, z - .92f, .42f, .4f, .16f, 0), R.solid(x - .75f, z - .7f, .5f, .7f);
  R.box(tex(T_WOOD), x + .05f, 0, z - .78f, .7f, .8f, .42f), R.box(w, x + .05f, .8f, z - .78f, .72f, .08f, .46f, 0), R.solid(x + .05f, z - .8f, .75f, .5f);
  Mat g = flat(rgb(170, 210, 220));
  g.alpha = 120;
  R.box(flat(rgb(214, 226, 228)), x + .78f, 0, z + .15f, .75f, .08f, 1.1f, 0), R.box(g, x + .42f, .08f, z + .15f, .03f, 1.9f, 1.1f, 0), R.solid(x + .78f, z + .15f, .8f, 1.15f);
  R.spot(x + .05f, z - .1f, PI, VI_USE_WASH);
}
void tv(Room& R, float x, float z, float yaw) {      // mueble y pantalla; se mira desde yaw
  const bool side = fabsf(sinf(yaw)) > .5f;
  R.box(tex(T_WOOD), x, 0, z, side ? .42f : 1.7f, .5f, side ? 1.7f : .42f), R.solid(x, z, side ? .5f : 1.8f, side ? 1.8f : .5f);
  R.box(flat(rgb(22, 24, 28)), x, .56f, z, side ? .06f : 1.35f, .78f, side ? 1.35f : .06f, 0);
  Mat s = flat(rgb(70, 130, 168));
  s.unlit = true;
  const float k = side ? (sinf(yaw) > 0 ? .035f : -.035f) : cosf(yaw) > 0 ? .035f : -.035f;
  R.box(s, side ? x + k : x, .61f, side ? z : z + k, side ? .01f : 1.25f, .68f, side ? 1.25f : .01f, 0);
  R.spot(x + sinf(yaw) * 1.5f, z + cosf(yaw) * 1.5f, yaw + PI, VI_USE_TV);
}
void crate(Room& R, float x, float z, float y, float s) { R.box(tex(T_WOOD, rgb(214, 178, 130)), x, y, z, s, s * .8f, s * .9f, .8f); if (y < .1f) R.solid(x, z, s, s); }
void rug(Room& R, float x, float z, float w, float d, uint16_t c) { R.box(tex(T_CLOTH, c), x, .002f, z, w, .012f, d, 1); }
void lampFloor(Room& R, float x, float z) { R.b.mat = flat(rgb(70, 66, 62)); R.b.tube({x, 0, z}, {x, 1.45f, z}, .02f, .02f, 5, false, false); Mat m = flat(rgb(255, 226, 170)); m.unlit = true; R.b.mat = m; R.b.tube({x, 1.40f, z}, {x, 1.70f, z}, .20f, .12f, 8, true, true); }
}  // namespace

Interior buildViInterior(const std::string& kind, uint32_t seed) {
  static const char* const CORE[] = {"market", "gas", "clothes", "cafe", "food", "garage", "dealer", "hospital", "police", "bank", "gym"};
  for (const char* k : CORE) if (kind == k) return buildInterior(k, seed);
  Room R(seed);
  const uint16_t cream = rgb(248, 238, 220), white = rgb(246, 246, 242), aqua = rgb(196, 226, 222);
  if (kind == "casa" || kind == "casa2" || kind == "casa3") {
    // 12 x 9,5 m. Delante, salon y cocina; detras, bano al centro y un dormitorio a cada lado
    const int stage = kind == "casa" ? 0 : kind == "casa2" ? 1 : 2;
    const uint16_t wc = stage == 2 ? aqua : cream, tone = stage == 2 ? rgb(240, 244, 238) : rgb(232, 216, 190);
    R.shell(12, 9.5f, 2.75f, T_WOOD, stage == 2 ? rgb(255, 244, 226) : rgb(224, 206, 184), wc, tone);
    const float zw = -.55f;                                         // tabique entre salon y dormitorios
    wall(R, true, zw, -6, 6, -99, wc, 2.75f);
    R.o.box.pop_back(), R.b = Builder{};                            // se rehace con sus puertas
    R = Room(seed);
    R.shell(12, 9.5f, 2.75f, T_WOOD, stage == 2 ? rgb(255, 244, 226) : rgb(224, 206, 184), wc, tone);
    wall(R, true, zw, -6, -1.3f, -2.4f, tone, 2.75f), wall(R, true, zw, -1.3f, 1.3f, .35f, tone, 2.75f), wall(R, true, zw, 1.3f, 6, 2.4f, tone, 2.75f);
    wall(R, false, -1.3f, -4.75f, zw, -99, tone, 2.75f), wall(R, false, 1.3f, -4.75f, zw, -99, tone, 2.75f);
    bath(R, 0, -3.6f);
    kitchen(R, -3.6f, zw + .50f, 1.9f);
    R.bed(-4.3f, -3.3f, stage == 0 ? rgb(96, 104, 116) : stage == 1 ? rgb(196, 108, 92) : rgb(86, 150, 156), true);
    R.box(tex(T_WOOD), -2.0f, 0, -4.35f, 1.2f, 1.9f, .55f), R.solid(-2.0f, -4.35f, 1.2f, .6f), R.spot(-2.0f, -3.5f, PI, VI_USE_CLOSET);
    tv(R, 5.55f, 2.2f, -PI / 2);
    R.poster(1, 3.0f, 1);
    if (stage == 0) {  // soltero y de prestado: cajas, una silla de playa y poco mas
      R.sofa(2.7f, 1.0f, 1.9f, rgb(126, 112, 92));
      crate(R, 3.0f, -3.9f, 0, .7f), crate(R, 3.8f, -4.1f, 0, .6f), crate(R, 3.1f, -3.9f, .56f, .5f), crate(R, 5.3f, -1.5f, 0, .7f), crate(R, 4.8f, -4.2f, 0, .55f);
      R.table(-1.0f, 2.6f, 0, 1), R.box(flat(rgb(62, 92, 122)), 5.4f, 0, 4.2f, .5f, .4f, .9f, 0), R.solid(5.4f, 4.2f, .5f, .9f);
      R.box(tex(T_CLOTH, rgb(110, 120, 126)), 4.6f, 0, -2.6f, .95f, .22f, 1.9f), R.solid(4.6f, -2.6f, 1.f, 1.9f);
    } else {
      R.sofa(2.5f, .85f, 2.1f, stage == 1 ? rgb(64, 118, 126) : rgb(232, 150, 116));
      rug(R, 3.7f, 2.3f, 2.4f, 1.9f, stage == 1 ? rgb(206, 170, 120) : rgb(246, 232, 206));
      R.box(tex(T_WOOD), 3.6f, 0, 2.3f, 1.0f, .36f, .6f), R.solid(3.6f, 2.3f, 1.f, .6f);
      R.table(-1.2f, 2.7f, 0, 2), R.plant(5.5f, 4.2f), R.plant(-5.5f, 4.2f), lampFloor(R, 1.0f, .1f);
      // Segundo dormitorio: en la segunda etapa, cuarto del plan; en la tercera, de invitados
      if (stage == 1) {
        R.desk(3.6f, -4.1f, 0), R.spot(3.6f, -3.2f, PI, VI_USE_PLAN);
        for (int i = 0; i < 4; ++i) R.panel(tex(T_POSTER), 0, 2.4f + (float)i * .8f, 1.3f + .2f * (float)(i & 1), .62f, .62f, Room::cell2(i, {0, 0}), Room::cell2(i, {1, 1}));
        R.b.mat = flat(rgb(150, 60, 52)), R.b.tube({5.2f, .9f, -1.6f}, {5.2f, 2.0f, -1.6f}, .19f, .19f, 9, true, true), R.solid(5.2f, -1.6f, .45f, .45f);   // saco de boxeo de Lucia
        R.b.mat = flat(rgb(60, 60, 64)), R.b.tube({5.2f, 2.0f, -1.6f}, {5.2f, 2.75f, -1.6f}, .015f, .015f, 4, false, false), R.spot(4.4f, -1.6f, PI / 2, VI_USE_BAG);
      } else {
        R.bed(4.4f, -3.3f, rgb(236, 196, 120), false), R.plant(2.0f, -4.2f);
        R.poster(2, -2.6f, 3), R.poster(0, 4.4f, 6);
        R.shelf(-5.75f, 1.6f, 1.6f, true, false);
      }
      R.poster(1, 1.6f, 5), R.poster(2, 4.0f, stage + 1);
    }
  } else if (kind == "depto") {  // apartamento de Lucia: una habitacion, todo en su sitio
    R.shell(7.5f, 6.5f, 2.7f, T_FLOOR, rgb(236, 224, 206), rgb(236, 226, 220), rgb(214, 186, 176));
    wall(R, false, 1.4f, -3.25f, -.9f, -99, rgb(236, 226, 220), 2.7f), wall(R, true, -.9f, 1.4f, 3.75f, 2.1f, rgb(236, 226, 220), 2.7f);
    bath(R, 2.6f, -2.2f), R.bed(-2.6f, -2.0f, rgb(150, 90, 120), true), kitchen(R, -.1f, -2.85f, 1.5f);
    R.table(1.9f, 1.4f, 0, 2), R.shelf(-3.5f, 1.4f, 1.4f, true, false), tv(R, -.8f, 2.85f, PI), R.poster(1, -.6f, 4), R.poster(2, .4f, 2), R.plant(3.3f, 2.7f);
    R.b.mat = flat(rgb(150, 60, 52)), R.b.tube({.2f, .8f, .6f}, {.2f, 1.9f, .6f}, .18f, .18f, 9, true, true), R.solid(.2f, .6f, .42f, .42f), R.spot(-.6f, .6f, PI / 2, VI_USE_BAG);
  } else if (kind == "bar") {
    R.shell(13, 10, 3.6f, T_WOOD, rgb(150, 112, 84), rgb(74, 58, 84), rgb(48, 40, 62));
    R.counter(-2.2f, -3.2f, 6.5f), R.till(.4f, -3.2f), R.shelf(-2.2f, -4.7f, 6.2f, false, false);
    R.spot(-1.2f, -4.1f, 0, USE_CLERK), R.spot(-1.2f, -2.3f, PI, USE_COUNTER);
    for (int i = 0; i < 4; ++i) { const float x = -4.6f + (float)i * 1.5f; R.box(flat(rgb(150, 154, 160)), x, 0, -2.4f, .07f, .7f, .07f, 0), R.box(tex(T_CLOTH, rgb(170, 50, 60)), x, .7f, -2.4f, .38f, .08f, .38f, 0); if (i & 1) R.spot(x, -2.4f, PI, USE_PATRON, 1); }
    R.table(3.6f, -1.6f, .3f), R.table(4.8f, 1.6f, 1.2f), R.table(-3.8f, 1.9f, .2f);
    R.box(tex(T_WOOD, rgb(96, 70, 60)), 4.4f, 0, -4.0f, 3.4f, .35f, 1.7f), R.solid(4.4f, -4.f, 3.4f, 1.7f), R.spot(4.4f, -2.6f, PI, USE_PATRON);
    Mat n = flat(rgb(255, 90, 190));
    n.unlit = true;
    R.box(n, -2.2f, 2.9f, -4.95f, 5.6f, .07f, .05f, 0), n.color = rgb(70, 220, 240), R.b.mat = n, R.box(n, 6.44f, 2.7f, 0, .05f, .07f, 6.4f, 0);
    R.poster(1, 1.5f, 6), R.poster(1, -1.2f, 7), R.poster(2, 2.5f, 3);
  } else if (kind == "armeria") {  // mostrador al fondo con los modelos en la pared; pasillo libre hasta la puerta
    R.shell(11, 9.5f, 3.1f, T_CONCRETE, rgb(206, 204, 198), rgb(188, 200, 204), rgb(110, 132, 140));
    R.counter(.4f, -2.4f, 5.6f), R.till(2.4f, -2.4f), R.spot(.4f, -3.3f, 0, USE_CLERK), R.spot(.4f, -1.45f, PI, USE_COUNTER);
    R.box(tex(T_WOOD), .4f, .95f, -4.70f, 7.4f, 1.75f, .06f);
    static const int Wall[8] = {0, 10, 21, 4, 11, 2, 24, 36};
    for (int i = 0; i < 8; ++i) emitArm(R.b, kArm[Wall[i]], translate({-2.55f + 1.95f * (float)(i % 4), 1.28f + .72f * (float)(i / 4), -4.62f}), 1);
    R.counter(-4.9f, -.4f, 4.2f, true), R.shelf(5.2f, .2f, 3.0f, true, false);
    emitArm(R.b, kArm[29], translate({-4.9f, 1.05f, .3f}) * rotY(PI / 2) * rotX(PI / 2), 1);
    R.spot(2.6f, 3.4f, PI, USE_PATRON, 2), R.spot(-3.7f, .3f, -PI / 2, USE_PATRON);
    R.poster(2, 3.0f, 3), R.poster(1, 3.2f, 5), R.plant(4.9f, 4.1f);
  } else if (kind == "motel") {
    R.shell(6.5f, 6, 2.7f, T_FLOOR, rgb(206, 190, 170), rgb(232, 214, 190), rgb(176, 120, 104));
    R.bed(-1.6f, -1.7f, rgb(180, 92, 74), true), R.desk(1.9f, -2.5f, 0), tv(R, 2.9f, .8f, -PI / 2), R.plant(-2.8f, 2.4f), R.poster(1, -.4f, 1), lampFloor(R, -2.9f, .3f);
  } else if (kind == "oficina" || kind == "taxi") {
    const bool taxi = kind == "taxi";
    R.shell(10, 8, 3.1f, T_FLOOR, 0xFFFF, white, taxi ? rgb(244, 206, 96) : rgb(176, 190, 206));
    R.counter(0, .6f, 3.4f), R.till(.9f, .6f), R.spot(0, -.4f, 0, USE_CLERK), R.spot(0, 1.6f, PI, USE_COUNTER);
    R.desk(-3.2f, -2.4f, 0), R.desk(0, -2.6f, 0), R.desk(3.2f, -2.4f, 0), R.spot(-3.2f, -1.4f, PI, USE_PATRON, 1);
    R.shelf(-4.6f, 1.2f, 2.f, true, false), R.plant(4.4f, 3.2f), R.sofa(3.4f, 1.9f, 1.8f, rgb(90, 100, 116)), R.poster(0, -3.2f, 0), R.poster(0, 3.2f, 5), R.poster(2, -1, 2);
  } else {  // varadero: nave con banco de trabajo, casco en obra y la mesa de Teo
    R.shell(15, 11, 5.0f, T_CONCRETE, rgb(206, 204, 198), rgb(188, 200, 204), rgb(110, 132, 140));
    R.b.mat = tex(T_PAINT, rgb(240, 240, 236));
    const float z0 = -3.6f, z1 = 2.2f;
    for (int i = 0; i < 6; ++i) {  // casco de lancha sobre caballetes
      const float a = (float)i / 6, c = (float)(i + 1) / 6, wa = 1.25f * sqrtf(fmaxf(0, 1 - a * a * a)), wc2 = 1.25f * sqrtf(fmaxf(0, 1 - c * c * c)), za = mix(z0, z1, a), zc = mix(z0, z1, c), ya = 1.0f + .3f * a * a, yc = 1.0f + .3f * c * c;
      for (float s : {-1.f, 1.f}) { const V3 p{-2.8f + s * wa, 1.95f, za}, q{-2.8f + s * wc2, 1.95f, zc}, r{-2.8f, yc, zc}, t{-2.8f, ya, za}; s > 0 ? R.b.quad(q, p, t, r) : R.b.quad(p, q, r, t); R.b.mat.color = i & 1 ? rgb(236, 236, 232) : rgb(226, 228, 226); }
    }
    R.box(tex(T_WOOD), -2.8f, 1.75f, (z0 + z1) / 2 - .5f, 2.1f, .08f, 4.2f);
    for (float z : {-2.6f, .6f}) R.box(tex(T_WOOD), -2.8f, 0, z, 1.9f, 1.05f, .25f);
    R.solid(-2.8f, (z0 + z1) / 2, 2.6f, z1 - z0);
    R.counter(4.4f, -4.7f, 5.5f), R.box(flat(rgb(196, 60, 50)), 3.0f, 1.01f, -4.8f, .7f, .32f, .4f, 0), R.box(flat(rgb(60, 66, 74)), 5.4f, 1.01f, -4.8f, .5f, .25f, .4f, 0);
    R.shelf(7.05f, -.6f, 3.4f, true, false), R.desk(4.6f, 1.4f, 0), R.spot(4.6f, 2.4f, PI, USE_COUNTER), R.spot(4.6f, .4f, 0, USE_CLERK);
    crate(R, -6.6f, -4.6f, 0, 1.1f), crate(R, -5.4f, -4.7f, 0, .9f), crate(R, -6.5f, -4.6f, .88f, .8f), R.poster(2, 3.4f, 3), R.poster(0, -5, 4);
  }
  Interior o = std::move(R.o);
  o.model = R.b.finish(30);
  return o;
}
}  // namespace gp4
