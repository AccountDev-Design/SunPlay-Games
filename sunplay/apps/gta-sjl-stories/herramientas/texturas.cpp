// Texturas de San Juan de Lurigancho. Se parte de las de GTA VI TSE (las del motor y las suyas) y se repintan las que dan caracter al distrito: pistas
// gastadas, laderas de polvo, casas de ladrillo a medio terminar, tarrajeadas y con mayolica, viviendas de triplay y calamina, rotulos de barrio.
// Todo se pinta por codigo: ninguna imagen sale de fotografias ni de otro juego.
#include "../../gta-vi-single/herramientas/texturas.cpp"
#include "texturas_sjl.h"
namespace gp4 {
namespace {
constexpr uint32_t J = 7300;
C polvo(C c, float u, float v, float k, uint32_t s) { return mixc(c, {188, 172, 146}, k * smooth(.42f, .78f, fbm(u, v, 5, s))); }   // el polvo lo cubre todo
Px ventana(float a, float b, uint32_t s, bool reja) {   // aluminio y vidrio, casi siempre con reja
  Px p = framed(a, b, s, .055f, h01((int)s, 1, J) > .5f ? C{232, 232, 226} : C{92, 76, 66}, 1);
  if (reja && (fmodf(a * 8 + .08f, 1.f) < .16f || fmodf(b * 3 + .06f, 1.f) < .10f)) p.c = h01((int)s, 2, J) > .4f ? C{40, 40, 42} : C{226, 226, 220}, p.glow = 0;
  return p;
}
// Ladrillo pandereta con mortero que rebosa, columnas y vigas de concreto
C ladrillo(float u, float v, int x, int y, int filas, int cols, uint32_t s) {
  const int r = (int)(v * (float)filas);
  const float o = (float)(r & 1) * .5f, f = fmodf(v * (float)filas, 1.f), q = fmodf(u * (float)cols + o, 1.f);
  C c = mixc({176, 92, 62}, {204, 120, 84}, h01((int)(u * (float)cols + o) % cols, r, s)) * (.92f + .14f * h01(x, y, s + 1));
  if (f < .20f || q < .07f) c = C{164, 152, 138} * (.9f + .16f * h01(x, y, s + 2));
  return c;
}
}  // namespace
void buildSjlTextures(Texture t[T_COUNT], const std::vector<std::string>& poi) {
  buildViTextures(t, poi);
  // ---- Pistas --------------------------------------------------------------------------------------------------------------------
  make(t[T_ROAD2], 128, 128, [](float u, float v, int x, int y) {      // calle de barrio: parches, polvo en los bordes, sin linea central
    C c = asphalt(u, v, x, y, J + 1) * 1.08f;
    for (float w : {.27f, .73f}) c = c * (1 - .06f * smooth(.07f, 0, fabsf(u - w)));
    if (noise(u * 3 + .5f, v * 4, 4, J + 2) > .80f) c = c * .74f;       // parche nuevo
    if (noise(u * 6, v * 6, 6, J + 3) > .90f) c = {150, 138, 120};      // hueco con tierra
    return polvo(c, u, v, .30f + .6f * smooth(.16f, .0f, fminf(u, 1 - u)), J + 4);
  });
  make(t[T_ROAD], 256, 256, [](float u, float v, int x, int y) {        // avenida: dos carriles por sentido, 16 m de largo
    C c = asphalt(u, v, x, y, J + 6);
    const float l = fmodf(u * 4, 1.f), w = .62f + .34f * h01(x, y, J + 7);
    c = c * (1 - .08f * smooth(.14f, 0, fminf(fabsf(l - .28f), fabsf(l - .72f))));
    if (noise(u * 5, v * 5, 5, J + 8) > .86f) c = c * .80f;
    if (line(u, .4875f, .005f) || line(u, .5125f, .005f)) c = C{222, 176, 62} * w;
    if ((line(u, .25f, .0055f) || line(u, .75f, .0055f)) && fmodf(v * 2, 1.f) < .38f) c = C{214, 214, 206} * w;
    return polvo(c, u, v, .14f + .5f * smooth(.06f, 0, fminf(u, 1 - u)), J + 9);
  });
  make(t[T_RING], 256, 256, [](float u, float v, int x, int y) {        // una sola direccion: tres carriles y flecha
    C c = asphalt(u, v, x, y, J + 11);
    const float l = fmodf(u * 3, 1.f), w = .62f + .34f * h01(x, y, J + 12);
    c = c * (1 - .08f * smooth(.14f, 0, fminf(fabsf(l - .28f), fabsf(l - .72f))));
    if ((line(u, .3333f, .006f) || line(u, .6667f, .006f)) && fmodf(v * 2, 1.f) < .38f) c = C{214, 214, 206} * w;
    if (line(u, .02f, .006f)) c = C{222, 176, 62} * w;
    return polvo(c, u, v, .14f + .5f * smooth(.05f, 0, fminf(u, 1 - u)), J + 13);
  });
  make(t[T_ROADR], 128, 128, [](float u, float v, int x, int y) {       // trocha afirmada: tierra, huellas y piedras
    C c = mixc({168, 150, 122}, {198, 182, 154}, fbm(u, v, 5, J + 15)) * (.90f + .18f * h01(x, y, J + 16));
    for (float w : {.27f, .73f}) c = mixc(c, {150, 134, 110}, .55f * smooth(.10f, 0, fabsf(u - w)));
    if (noise(u * 26, v * 26, 26, J + 17) > .84f) c = c * .78f;
    return c;
  });
  make(t[T_CROSS], 128, 32, [](float u, float v, int x, int y) {
    C c = asphalt(u, v, x, y, J + 19);
    const float w = .60f + .36f * h01(x, y, J + 20);
    if (v > .08f && v < .72f && fmodf(u * 12 + .25f, 1.f) < .54f && noise(u * 9, v * 3, 9, J + 21) > .22f) c = C{222, 222, 214} * w;
    if (v > .84f && v < .95f) c = C{222, 222, 214} * w;
    return c;
  });
  make(t[T_FIELD], 128, 128, [](float u, float v, int x, int y) {       // loza deportiva: concreto pintado de verde, gastado
    C c = mixc({62, 122, 92}, {86, 142, 108}, fbm(u, v, 4, J + 23)) * (.94f + .1f * h01(x, y, J + 24));
    if (edge(u, 8) < .02f || edge(v, 8) < .02f) c = c * .78f;
    return mixc(c, {166, 164, 154}, .8f * smooth(.60f, .72f, fbm(u + .2f, v + .7f, 5, J + 25)));
  });
  make(t[T_SIDEWALK], 128, 128, [](float u, float v, int x, int y) {    // vereda de concreto frotachado, con manchas
    float g = 172 + 16 * (h01((int)(u * 3), (int)(v * 3), J + 27) - .5f) + 9 * (h01(x, y, J + 28) - .5f) + 26 * (fbm(u, v, 4, J + 29) - .5f);
    if (edge(u, 3) < .02f || edge(v, 3) < .02f) g *= .74f;
    if (fabsf(noise(u * 5, v * 5, 5, J + 30) - .5f) < .012f) g *= .74f;
    return polvo(gray(g, 5), u, v, .4f, J + 31);
  });
  make(t[T_PAVING], 128, 128, [](float u, float v, int x, int y) {      // plazas: adoquin rojo y gris
    const int i = (int)(u * 12), j = (int)(v * 6);
    const float q = fmodf(u * 12 + (float)(j & 1) * .5f, 1.f);
    C c = (i / 3 + j / 2) & 1 ? C{172, 96, 78} : C{160, 156, 148};
    c = c * (.88f + .2f * h01(i, j, J + 33) + .05f * (h01(x, y, J + 34) - .5f));
    return polvo(q < .08f || edge(v, 6) < .04f ? c * .72f : c, u, v, .3f, J + 35);
  });
  make(t[T_GRASS], 128, 128, [](float u, float v, int x, int y) {       // parque: cesped regado a medias
    const float f = fbm(u, v, 5, J + 37), n = h01(x, y, J + 38);
    C c = mixc({78, 112, 52}, {132, 152, 82}, .6f * f + .4f * n);
    return mixc(c, {176, 156, 122}, .85f * smooth(.60f, .74f, fbm(u + .3f, v + .6f, 4, J + 39))) * (.92f + .14f * n);
  });
  make(t[T_DIRT], 128, 128, [](float u, float v, int x, int y) {        // tierra apisonada
    C c = mixc({162, 144, 116}, {196, 178, 148}, fbm(u, v, 4, J + 41));
    if (noise(u * 22, v * 22, 22, J + 42) > .86f) c = c * .80f;
    return c * (.92f + .16f * h01(x, y, J + 43));
  });
  make(t[T_ROCK], 128, 128, [](float u, float v, int x, int y) {        // cerro de Lima: roca gris parda cubierta de polvo
    const float f = fbm(u, v, 4, J + 45), r = fabsf(fbm(u + .15f, v + .4f, 6, J + 46) - .5f);
    C c = mixc({134, 118, 98}, {186, 168, 142}, f);
    c = mixc(c, {96, 84, 72}, .55f * smooth(.05f, 0, r));
    if (noise(u * 18, v * 18, 18, J + 47) > .82f) c = mixc(c, {112, 100, 88}, .6f);
    return c * (.90f + .2f * h01(x, y, J + 48));
  });
  make(t[T_SAND], 128, 128, [](float u, float v, int x, int y) {        // quebrada: arena y canto rodado
    C c = mixc({182, 166, 138}, {212, 196, 168}, fbm(u, v, 5, J + 50));
    const float n = noise(u * 20, v * 20, 20, J + 51);
    if (n > .74f) c = mixc(c, n > .86f ? C{140, 132, 122} : C{166, 154, 138}, .8f);
    return c * (.92f + .16f * h01(x, y, J + 52));
  });
  make(t[T_WATER], 128, 128, [](float u, float v, int, int) {           // el Rimac baja cargado de tierra
    const float a = fbm(u + .08f * sinf(v * 4 * PI), v, 4, J + 54), b = fbm(u, v + .1f * a, 9, J + 55);
    C c = mixc({98, 88, 66}, {142, 130, 100}, a * .7f + b * .3f);
    if (noise(u * 10 + a * 2, v * 20 + a, 20, J + 56) > .84f) c = mixc(c, {206, 200, 182}, .55f);
    return c;
  });
  // ---- Viviendas: cuatro modulos de 3,2 m por cuatro pisos -----------------------------------------------------------------------------
  makeG(t[T_FACADE_A], 256, 256, [](float u, float v, int x, int y) {   // tarrajeada y pintada: el tono lo da la paleta
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    Px p{stucco(u, v, x, y, J + 61, 228), 0, 0};
    p.c = p.c * (1 - .16f * smooth(.55f, 1.f, noise(u * 16, v * 2, 16, J + 62)));      // chorreones de la azotea
    if (b > .955f) p.c = p.c * .66f;                                                   // junta de losa
    const uint32_t s = (uint32_t)(300 + cx * 7 + cy * 31);
    const int k = (int)(hash2(cx, cy, J + 63) % 5);
    const float w = k == 0 ? .30f : .29f;
    if (k == 4 && fabsf(a - .5f) < .33f && b > .14f && b < .93f) {                      // mampara a un balcon con baranda
      p = framed((a - .17f) / .66f, (b - .14f) / .79f, s, .04f, {226, 226, 222}, 1);
      if (b > .60f && (fmodf(a * 20, 1.f) < .26f || b < .635f)) p = Px{{54, 54, 58}, 0, 0};
    } else if (fabsf(a - .5f) < w && b > .18f && b < .80f) p = ventana((a - .5f + w) / (2 * w), (b - .18f) / .62f, s, k < 3);
    else if (fabsf(a - .5f) < w + .05f && b > .13f && b < .84f) p.c = p.c * (k & 1 ? .80f : 1.10f);   // derrame pintado
    return p;
  });
  makeG(t[T_SHOP], 256, 256, [](float u, float v, int x, int y) {       // ladrillo visto: columnas, vigas y vanos a medio poner
    const int cx = (int)(u * 4), cy = (int)(v * 4);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    Px p{ladrillo(u, v, x, y, 44, 20, J + 71), 0, 0};
    const C gris = gray(168 + 14 * (h01(x, y, J + 72) - .5f) + 20 * (fbm(u, v, 6, J + 73) - .5f), 2);
    if (a < .045f || a > .955f || b > .90f || b < .03f) p.c = gris;
    const uint32_t s = (uint32_t)(400 + cx * 5 + cy * 29);
    const int k = (int)(hash2(cx, cy, J + 74) % 6);
    if (fabsf(a - .5f) < .28f && b > .18f && b < .78f) {
      const float q = (a - .22f) / .56f, r = (b - .18f) / .60f;
      if (k == 0) p = Px{C{46, 42, 40} * (.7f + .5f * r), 0, 0};                         // vano sin ventana
      else if (k == 1) p = Px{mixc({70, 110, 160}, {110, 150, 190}, noise(q * 5, r * 3, 5, J + 75)), 0, 0};   // tapado con plastico
      else if (k == 2) p = Px{C{186, 150, 104} * (.86f + .16f * sinf(q * 40)), 0, 0};     // triplay
      else p = ventana(q, r, s, k != 3);
    } else if (fabsf(a - .5f) < .33f && b > .13f && b < .18f) p.c = gris;                 // dintel
    return p;
  });
  makeG(t[T_CURTAIN], 256, 256, [](float u, float v, int x, int y) {    // mayolica: azulejo brillante de colores
    const int cx = (int)(u * 4), cy = (int)(v * 4), i = (int)(u * 40), j = (int)(v * 36);
    const float a = u * 4 - (float)cx, b = v * 4 - (float)cy;
    C c = (((i / 2 + j / 2) % 3) == 0 ? C{188, 200, 206} : C{236, 236, 230}) * (.92f + .10f * h01(i, j, J + 81));
    if (edge(u, 40) < .06f || edge(v, 36) < .06f) c = c * .82f;
    c = mixc(c, {250, 252, 255}, .22f * smooth(.35f, .55f, fmodf(u * 2 + v, 1.f)) * smooth(.75f, .55f, fmodf(u * 2 + v, 1.f)));
    Px p{c, 0, 0};
    if (b > .94f) p.c = gray(180 + 10 * h01(x, y, J + 82));
    const uint32_t s = (uint32_t)(500 + cx * 9 + cy * 37);
    if (cx & 1 && fabsf(a - .5f) < .36f && b > .12f && b < .92f) {
      p = framed((a - .14f) / .72f, (b - .12f) / .80f, s, .035f, {196, 200, 202}, 1);
      if (b > .58f && (fmodf(a * 14, 1.f) < .16f || b < .615f)) p = Px{{214, 218, 220}, 0, 0};
    } else if (!(cx & 1) && fabsf(a - .5f) < .30f && b > .18f && b < .80f) p = framed((a - .20f) / .60f, (b - .18f) / .62f, s, .05f, {206, 208, 208}, 1);
    return p;
  });
  makeG(t[T_FACADE_B], 256, 64, [](float u, float v, int x, int y) {    // vivienda precaria: cuatro panos de 1,6 m
    const int k = (int)(u * 4);
    const float a = u * 4 - (float)k;
    C c;
    if (k == 0 || k == 2) c = C{198, 162, 114} * (.80f + .24f * fbm(u, v * .5f, 7, J + 91)) * (.96f + .06f * h01(x, y, J + 92));   // triplay
    else if (k == 1) c = C{150, 130, 92} * (.70f + .4f * (((int)(a * 14 + v * 10) + (int)(v * 20)) & 1)) * (.9f + .16f * h01(x, y, J + 93));   // estera
    else c = gray(170 + 32 * sinf(a * 12 * 2 * PI) - 40 * smooth(.55f, .8f, noise(u * 9, v * 3, 9, J + 94)));                          // calamina
    if (a < .035f || a > .965f || v < .05f) c = {112, 84, 58};                            // parantes
    Px p{polvo(c, u, v, .35f + .4f * smooth(.75f, 1.f, v), J + 95), 0, 0};
    if (k == 0 && a > .25f && a < .72f && v > .20f && v < .58f) p = framed((a - .25f) / .47f, (v - .20f) / .38f, 620, .08f, {96, 72, 52}, 3);
    return p;
  });
  make(t[T_BRICK], 128, 128, [](float u, float v, int x, int y) {       // medianera: 4 m por 4 m, columna y viga
    C c = ladrillo(u, v, x, y, 24, 10, J + 101);
    if (u < .06f || v < .05f) c = gray(164 + 18 * (h01(x, y, J + 102) - .5f), 2);
    c = c * (1 - .18f * smooth(.55f, 1.f, noise(u * 7, v * 2, 7, J + 103)));
    return polvo(c, u, v, .22f, J + 104);
  });
  make(t[T_ROOF], 128, 128, [](float u, float v, int x, int y) {        // azotea: losa de concreto, manchas de agua y desmonte
    float g = 158 + 30 * (fbm(u, v, 4, J + 106) - .5f) + 10 * (h01(x, y, J + 107) - .5f);
    if (edge(u, 2) < .012f || edge(v, 2) < .012f) g *= .84f;
    C c = gray(g, 4);
    if (noise(u * 9, v * 9, 9, J + 108) > .86f) c = mixc(c, {170, 98, 72}, .55f);
    return polvo(c, u, v, .5f, J + 109);
  });
  // ---- Rotulos: los locales, por su numero, y una hoja de negocios de barrio sin interior --------------------------------------------------
  static const char* const G[16] = {"BODEGA ROSITA", "BOTICA SALUD", "FERRETERÍA", "LIBRERÍA BAZAR", "PELUQUERÍA", "CABINAS INTERNET", "PANADERÍA", "MULTISERVICIOS", "VETERINARIA", "MENÚ CASERO", "RECARGAS", "REPUESTOS", "COSTURERA", "ABARROTES", "VIDRIERÍA", "SE ALQUILA"};
  signs(t[T_PARKING], std::vector<std::string>(G, G + 16), 0, 14);
}
Extras extras(const std::function<int16_t(int, int, const uint16_t*, const uint8_t*)>& mete) {
  Extras e{};
  auto pone = [&](int w, int h, const std::function<Px(float, float, int, int)>& f) {
    Texture t;
    makeG(t, w, h, f);
    bool hueco = false;
    for (uint8_t q : t.hole) hueco |= q != 0;
    return mete(w, h, t.level[0].data(), hueco ? t.hole.data() : nullptr);
  };
  e.porton = pone(64, 64, [](float u, float v, int x, int y) {          // porton metalico de cochera, pintado
    C c = C{150, 74, 60} * (.90f + .10f * h01(x, y, J + 121) + .08f * sinf(u * 24 * PI));
    if (edge(u, 2) < .03f) c = c * .55f;
    if (edge(v, 3) < .03f) c = c * .70f;
    if (v < .16f) c = fmodf(u * 12, 1.f) < .3f ? C{120, 58, 48} : C{58, 54, 54};
    return Px{polvo(c, u, v, .5f * smooth(.6f, 1.f, v), J + 122), 0, 0};
  });
  e.reja = pone(64, 64, [](float u, float v, int, int) {                // reja de fierro: barrotes y marco
    const bool f = fmodf(u * 12, 1.f) < .24f || v < .05f || v > .95f || (v > .46f && v < .50f) || (v < .14f && fmodf(u * 12 + v * 8, 1.f) < .2f);
    return Px{f ? C{58, 60, 64} : C{58, 60, 64}, 0, (uint8_t)!f};
  });
  e.ropa = pone(128, 32, [](float u, float v, int x, int y) {           // cordel con ropa
    const int k = (int)(u * 9);
    const float a = u * 9 - (float)k, h = .35f + .6f * h01(k, 1, J + 131), w = .30f + .16f * h01(k, 2, J + 132);
    const C P[6] = {{206, 70, 66}, {236, 236, 230}, {66, 98, 150}, {230, 186, 74}, {92, 140, 104}, {150, 104, 152}};
    if (v < .06f) return Px{{200, 200, 196}, 0, 0};
    if (fabsf(a - .5f) < w && v < h && h01(k, 3, J + 133) > .2f) return Px{P[hash2(k, 4, J + 134) % 6] * (.86f + .14f * h01(x, y, J + 135)), 0, 0};
    return Px{{128, 128, 128}, 0, 1};
  });
  e.riel = pone(128, 128, [](float u, float v, int x, int y) {          // tablero del viaducto: dos vias en placa, 9,6 m por 9,2 m
    const float X = (u - .5f) * 9.6f;
    C c = gray(150 + 16 * (h01(x, y, J + 141) - .5f) + 14 * (fbm(u, v, 5, J + 142) - .5f), 2);
    for (float s : {-2.05f, 2.05f}) {
      const float d = fabsf(X - s);
      if (d < 1.25f && fmodf(v * 14, 1.f) < .42f) c = gray(118 + 10 * h01(x, y, J + 143), 1);
      if (fabsf(d - .72f) < .075f) c = {186, 184, 180};
      else if (fabsf(d - .72f) < .13f) c = {92, 74, 62};
    }
    if (fabsf(fabsf(X) - 4.3f) < .12f) c = c * .7f;
    return Px{c, 0, 0};
  });
  e.grada = pone(64, 64, [](float u, float v, int x, int y) {           // escalera de ladera: 4 gradas por metro y medio, canto amarillo
    const float f = fmodf(v * 5, 1.f);
    C c = gray(176 - 44 * smooth(.55f, 1.f, f) + 12 * (h01(x, y, J + 151) - .5f), 4);
    if (f < .16f) c = C{226, 182, 62} * (.78f + .24f * h01(x, y, J + 152));
    if (u < .05f || u > .95f) c = {150, 144, 134};
    return Px{polvo(c, u, v, .3f, J + 153), 0, 0};
  });
  // Costado de un coche, de 2,9 m de alto. Cuatro puertas dobles por lado; entre ellas, lunas corridas. El reparto y los tonos exactos son estimados: de la
  // fuente solo consta que el Alstom es blanco y verde, y el AnsaldoBreda, rojo
  auto costado = [&](int w, float L, bool rojo) {
    return pone(w, 64, [=](float u, float v, int x, int y) {
      const float X = u * L, Y = (1 - v) * 2.95f;  // metros desde el faldon
      const C blanco = rojo ? C{206, 208, 210} : C{238, 242, 242}, marca = rojo ? C{190, 44, 46} : C{62, 154, 84}, luna{40, 52, 62};
      C c = Y < .34f ? C{64, 68, 74} : rojo ? (Y < .92f || Y > 2.62f ? marca : blanco) : Y < .74f ? marca : Y < .82f ? C{150, 204, 120} : blanco;
      if (Y > 2.80f) c = {184, 188, 192};
      uint8_t brillo = 0;
      const float paso = L / 2, d = fmodf(X, paso) - paso / 2, a = fabsf(d);   // puerta en el centro de cada cuarto
      if (a < .70f && Y > .30f && Y < 2.52f) {
        c = a < .025f || a > .665f ? C{52, 56, 60} : marca;
        const float q = fabsf(a - .345f);
        if (a > .06f && q < .23f && Y > 1.10f && Y < 2.24f) c = mixc(luna, {116, 142, 156}, smooth(1.4f, 2.3f, Y + d * .3f)), brillo = 2;
      } else if (a > .92f && Y > 1.10f && Y < 2.10f) {
        const float borde = fminf(a - .92f, fminf(Y - 1.10f, 2.10f - Y));
        c = borde < .05f ? C{70, 76, 82} : mixc(luna, {120, 146, 160}, smooth(1.3f, 2.2f, Y + sinf(X * 1.7f) * .2f)), brillo = borde < .05f ? 0 : 2;
      }
      c = c * (.965f + .05f * h01(x, y, J + 161) - .05f * smooth(.55f, 0, Y));
      return Px{c, brillo, 0};
    });
  };
  e.tren = costado(256, 8.35f, false), e.tren2 = costado(256, 8.75f, true);   // medio coche: se repite dos veces
  e.pnp = pone(256, 32, [](float u, float v, int, int) {                // franja verde con POLICIA en blanco (diseno propio, sin escudos oficiales)
    static uint16_t px[256 * 32];
    static bool ya = false;
    if (!ya) {
      ya = true;
      const Hud h{px, 256, 32};
      h.fill(0, 0, 256, 32, rgb(20, 92, 58));
      h.fill(0, 0, 256, 2, rgb(240, 242, 240)), h.fill(0, 30, 256, 2, rgb(240, 242, 240));
      const char* s = "POLICÍA";
      uint16_t g[5];
      float X = 26;
      while (const uint32_t cp = utf8Next(s)) {
        glyph(cp, g);
        for (int a = 0; a < 5; ++a) for (int j = 0; j < 10; ++j) if (g[a] >> j & 1) h.fill((int)(X + (float)a * 5), 4 + j * 2 + (j > 1 ? 1 : 0), 5, 2, rgb(248, 250, 248));
        X += 30;
      }
    }
    const uint16_t c = px[std::min(31, (int)(v * 32)) * 256 + std::min(255, (int)(u * 256))];
    return Px{{(float)((c >> 11) << 3), (float)((c >> 5 & 63) << 2), (float)((c & 31) << 3)}, 0, 0};
  });
  return e;
}
}  // namespace gp4
