// Interiores de San Juan de Lurigancho. Los comercios, la comisaria, el hospital, el banco... son los de GTA VI TSE; propios son la casa de los Salazar, el
// cuarto que alquila Mateo al volver y las salas del establecimiento penitenciario (ficticio) del capitulo 4.
#include "../../gta-vi-single/herramientas/interiores.cpp"
namespace gp4 {
Interior buildSjlInterior(const std::string& kind, uint32_t seed) {
  Room R(seed);
  auto silla = [&](float x, float z, uint16_t c) { R.box(flat(c), x, 0, z, .42f, .44f, .42f, 0), R.box(flat(c), x, .44f, z - .19f, .42f, .44f, .05f, 0), R.solid(x, z, .44f, .44f); };
  if (kind == "casa" || kind == "casa2" || kind == "casa3") {
    // Sala comedor delante; detras, cocina al fondo, el cuarto de los padres y el que comparten Mateo y Lucero. Mejora con los anos
    const int e = kind == "casa" ? 0 : kind == "casa2" ? 1 : 2;
    const uint16_t muro = e == 0 ? rgb(204, 226, 214) : e == 1 ? rgb(214, 208, 186) : rgb(250, 232, 200), techo = rgb(236, 232, 222), piso = e == 2 ? rgb(236, 220, 200) : rgb(186, 110, 90);
    const float zw = -.4f;
    R.shell(10, 9, 2.6f, e == 2 ? T_FLOOR : T_CONCRETE, piso, muro, techo);
    wall(R, true, zw, -5, -1.4f, -2.6f, muro, 2.6f), wall(R, true, zw, -1.4f, 1.4f, 0, muro, 2.6f), wall(R, true, zw, 1.4f, 5, 2.6f, muro, 2.6f);
    wall(R, false, -1.4f, -4.5f, zw, -99, muro, 2.6f), wall(R, false, 1.4f, -4.5f, zw, -99, muro, 2.6f);
    kitchen(R, -.35f, -4.05f, 1.5f);
    R.bed(-3.5f, -3.0f, rgb(150, 60, 62), true), R.box(tex(T_WOOD), -4.65f, 0, -1.2f, .5f, 1.8f, 1.0f), R.solid(-4.65f, -1.2f, .55f, 1.f);
    R.bed(2.3f, -3.3f, rgb(62, 98, 150), false), R.bed(4.3f, -3.3f, rgb(214, 132, 142), false);
    R.box(tex(T_WOOD), 4.65f, 0, -1.1f, .5f, 1.7f, 1.1f), R.solid(4.65f, -1.1f, .55f, 1.1f), R.spot(3.9f, -1.1f, PI / 2, VI_USE_CLOSET);
    R.sofa(-3.4f, 1.2f, 1.9f, e == 2 ? rgb(96, 128, 116) : rgb(134, 92, 66)), tv(R, -4.6f, 3.4f, PI / 2);
    R.table(2.4f, 1.8f, 0, 4), rug(R, -3.0f, 2.6f, 2.0f, 1.5f, rgb(170, 60, 58));
    R.poster(1, -2.6f, 1), R.poster(2, 2.0f, 4), R.poster(0, 3.2f, 6);              // calendario, foto de familia y una lamina
    if (e == 0) { R.box(flat(rgb(230, 186, 74)), 3.9f, 0, .4f, .22f, .22f, .22f, 0), crate(R, 4.5f, 3.9f, 0, .5f); }   // la pelota y la caja de juguetes
    else { R.plant(4.4f, 3.9f); if (e == 2) lampFloor(R, -4.5f, .3f), R.plant(-4.4f, 4.0f); }
    if (e == 1) R.box(tex(T_CLOTH, rgb(110, 120, 126)), 4.3f, .56f, -3.3f, .9f, .2f, 1.9f);
  } else if (kind == "depto") {                                                       // el cuarto alquilado: lo justo
    R.shell(5.2f, 5.4f, 2.6f, T_CONCRETE, rgb(200, 188, 172), rgb(214, 226, 230), rgb(236, 232, 222));
    R.bed(-1.7f, -1.5f, rgb(62, 98, 150), false), R.desk(1.6f, -2.2f, 0), R.box(tex(T_WOOD), -2.2f, 0, 1.4f, .5f, 1.8f, 1.f), R.solid(-2.2f, 1.4f, .55f, 1.f), R.spot(-1.45f, 1.4f, -PI / 2, VI_USE_CLOSET);
    R.box(flat(rgb(222, 226, 228)), 2.2f, 0, .2f, .6f, 1.2f, .6f, 0), R.solid(2.2f, .2f, .62f, .62f), R.spot(1.4f, .2f, PI / 2, VI_USE_FRIDGE), tv(R, .4f, -2.45f, 0), silla(1.6f, -1.3f, rgb(66, 98, 150));
    R.poster(0, -.6f, 5), R.poster(1, .8f, 1);
  } else if (kind == "penal") {
    // Sala comun: mesas de concreto, taller de carpinteria, biblioteca y la mesa de visitas. Es un decorado de la historia; no reproduce ningun lugar real
    R.shell(16, 12, 3.6f, T_CONCRETE, rgb(196, 194, 186), rgb(206, 214, 204), rgb(150, 160, 156));
    for (float x : {-4.4f, -1.2f}) for (float z : {-.6f, 2.4f}) R.table(x, z, 0, 4);
    R.box(tex(T_WOOD), 5.6f, 0, -4.6f, 3.6f, .9f, .9f), R.solid(5.6f, -4.6f, 3.6f, .9f), R.box(tex(T_WOOD, rgb(214, 178, 130)), 5.0f, .9f, -4.6f, 1.2f, .5f, .5f), crate(R, 7.3f, -2.6f, 0, .8f), R.spot(5.6f, -3.7f, PI, VI_USE_CLOSET);   // banco del taller
    R.shelf(-7.5f, -3.4f, 3.2f, true, false), R.shelf(-5.0f, -5.7f, 2.4f, false, false), R.desk(-5.4f, -3.6f, 0), R.spot(-5.4f, -2.6f, PI, VI_USE_PLAN);   // biblioteca
    R.box(tex(T_CONCRETE), 1.8f, .55f, -5.7f, 1.8f, .35f, .5f), R.box(flat(rgb(190, 196, 200)), 1.8f, 1.1f, -5.86f, .06f, .3f, .06f, 0), R.solid(1.8f, -5.7f, 1.8f, .55f), R.spot(1.8f, -4.9f, PI, VI_USE_WASH);   // lavadero
    R.table(4.6f, 2.2f, 0, 2);   // visitas
    for (int i = 0; i < 5; ++i) R.box(flat(rgb(120, 130, 126)), 7.0f, .0f, -.6f + (float)i * 1.2f, .06f, 3.2f, .06f, 0);               // reja hacia el patio
    R.box(flat(rgb(120, 130, 126)), 7.0f, 1.2f, 1.8f, .05f, .06f, 5.0f, 0), R.box(flat(rgb(120, 130, 126)), 7.0f, 2.9f, 1.8f, .05f, .06f, 5.0f, 0), R.solid(7.0f, 1.8f, .2f, 5.2f);
    R.poster(0, 0, 4), R.poster(1, -2.5f, 2), R.poster(2, 1.5f, 6);
  } else return buildViInterior(kind, seed);
  Interior o = std::move(R.o);
  o.model = R.b.finish(30);
  return o;
}
}  // namespace gp4
