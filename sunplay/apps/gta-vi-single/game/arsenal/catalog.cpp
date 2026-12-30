#include "game/arsenal/catalog.h"
namespace gp4 {
const char* const kFamily[(int)Family::Count] = {"Fusiles", "Subfusiles", "Escopetas", "Proyectores", "Pistolas"};
const uint8_t kArmColor[16][3] = {{40, 44, 54}, {228, 232, 238}, {150, 154, 160}, {96, 100, 108}, {112, 74, 48}, {170, 112, 66}, {80, 86, 66}, {190, 40, 44}, {40, 104, 160}, {226, 178, 82}, {214, 132, 142},
                                  {70, 230, 240}, {255, 150, 60}, {255, 90, 190}, {120, 250, 170}, {255, 236, 140}};
namespace {
enum { DARK, SHELL, STEEL, GREY, WOOD, OAK, OLIVE, RED, BLUE, SAND, PINK, CYAN, HOT, ROSE, MINT, GOLD };
enum Body : uint8_t { SLAB, ROUND, STEP, RIBS, FRAME, EGG, CORTA };                 // cuerpo
enum Barrel : uint8_t { THIN, JACKET, PAIR, TRIO, HORN, FAT, FINS, STACK };       // canon
enum Mag : uint8_t { NOMAG, CURVE, STICK, DRUM, PLATE, UNDER, CELL, REAR };       // cargador
enum Stock : uint8_t { NOSTOCK, SOLID, WIRE, STUB, BONE, THUMB, BARREL };         // culata
enum Top : uint8_t { BARE, POSTS, RAIL, HANDLE, SCOPE, ORB, FIN };
enum Glow : uint8_t { TIP, STRIP, DOTS, COIL, CAP };
constexpr From S = From::Shop, E = From::Stash, G = From::Gift, P = From::Police;
}  // namespace
const ArmDef kArm[kArms] = {
    // ---- Fusiles: cuerpos largos, madera y cargadores curvos ----
    {"Ceiba 7", 1400, S, 16, .14f, 1, .016f, 40, true, true, SLAB, THIN, CURVE, SOLID, POSTS, TIP, 34, 7, 30, 3, 22, 26, DARK, WOOD, GREY, HOT},
    {"Manglar", 1150, S, 14, .13f, 1, .022f, 40, true, true, STEP, JACKET, CURVE, WIRE, RAIL, DOTS, 28, 7, 20, 4, 18, 22, OLIVE, DARK, STEEL, MINT},
    {"Centella", 2300, S, 30, .34f, 1, .006f, 24, false, false, EGG, THIN, STICK, THUMB, SCOPE, STRIP, 36, 8, 32, 3, 10, 26, SHELL, BLUE, STEEL, CYAN},
    {"Farallón", 3200, S, 17, .13f, 1, .024f, 60, true, true, RIBS, FAT, DRUM, BONE, HANDLE, COIL, 38, 9, 24, 6, 15, 24, GREY, DARK, STEEL, HOT},
    {"Pelícano", 1900, S, 20, .20f, 1, .010f, 32, true, false, STEP, THIN, STICK, SOLID, HANDLE, CAP, 32, 7, 40, 3, 15, 24, SAND, SAND, DARK, GOLD},
    {"Barlovento", 2600, S, 26, .30f, 1, .010f, 30, false, false, SLAB, JACKET, REAR, NOSTOCK, RAIL, STRIP, 34, 10, 22, 4, 17, 0, DARK, GREY, STEEL, CYAN},
    {"Cordillera", 4800, G, 52, .72f, 1, .002f, 14, false, false, FRAME, THIN, STICK, THUMB, SCOPE, TIP, 36, 6, 48, 3, 9, 28, OAK, OAK, DARK, CYAN},
    {"Tamarindo", 950, S, 13, .12f, 1, .030f, 36, true, true, ROUND, FAT, CURVE, STUB, POSTS, COIL, 26, 7, 12, 5, 20, 10, OAK, WOOD, DARK, HOT},
    {"Relámpago", 5200, E, 18, .12f, 1, .012f, 54, true, false, EGG, FINS, CELL, BONE, FIN, COIL, 38, 9, 30, 5, 14, 22, BLUE, SHELL, STEEL, CYAN},
    {"Gavilán", 4100, S, 15, .21f, 2, .020f, 44, true, true, RIBS, STACK, CURVE, WIRE, SCOPE, DOTS, 32, 8, 28, 3, 16, 24, DARK, RED, GREY, HOT},
    // ---- Subfusiles: compactos y con aire antiguo ----
    {"Muelle 40", 620, S, 10, .11f, 1, .034f, 48, true, false, ROUND, THIN, STICK, WIRE, POSTS, TIP, 30, 5, 16, 2, 25, 24, DARK, GREY, STEEL, CYAN},
    {"Tranvía", 1250, S, 11, .10f, 1, .040f, 72, true, true, SLAB, JACKET, DRUM, SOLID, POSTS, CAP, 26, 6, 22, 4, 18, 25, GREY, OAK, DARK, HOT},
    {"Guayaba", 420, S, 9, .10f, 1, .052f, 40, true, true, SLAB, FAT, REAR, NOSTOCK, BARE, DOTS, 22, 7, 7, 4, 16, 0, PINK, DARK, GREY, ROSE},
    {"Cocuyo", 2400, E, 10, .10f, 1, .026f, 64, true, false, EGG, FINS, CELL, STUB, ORB, COIL, 24, 8, 14, 4, 12, 10, OLIVE, DARK, STEEL, MINT},
    {"Marejada", 980, S, 10, .10f, 1, .036f, 64, true, false, ROUND, JACKET, PLATE, SOLID, POSTS, STRIP, 28, 6, 24, 5, 21, 22, BLUE, WOOD, STEEL, CYAN},
    {"Bolero", 2100, G, 12, .11f, 1, .024f, 56, true, true, EGG, HORN, STICK, WIRE, BARE, CAP, 24, 7, 14, 4, 19, 18, RED, SAND, STEEL, GOLD},
    {"Linterna", 540, S, 9, .12f, 1, .030f, 44, true, false, ROUND, FAT, CURVE, NOSTOCK, HANDLE, CAP, 20, 8, 11, 7, 13, 0, SAND, DARK, GREY, GOLD},
    {"Trompo", 1500, S, 9, .10f, 1, .048f, 90, true, true, STEP, PAIR, DRUM, STUB, RAIL, DOTS, 25, 8, 12, 3, 22, 9, DARK, RED, GREY, HOT},
    {"Cigarra", 760, S, 8, .10f, 1, .044f, 56, true, false, FRAME, THIN, STICK, WIRE, FIN, STRIP, 27, 5, 12, 2, 17, 26, STEEL, GREY, DARK, MINT},
    {"Neón 84", 2900, E, 11, .10f, 1, .028f, 70, true, true, SLAB, FINS, REAR, THUMB, RAIL, STRIP, 30, 9, 16, 4, 14, 14, SHELL, PINK, GREY, ROSE},
    // ---- Escopetas: canones gordos, dobles y triples ----
    {"Doña Perla", 1800, G, 12, .62f, 6, .070f, 12, false, true, STEP, PAIR, NOMAG, SOLID, BARE, TIP, 16, 7, 44, 4, 0, 30, STEEL, OAK, DARK, HOT},
    {"Almirante", 880, S, 11, .66f, 5, .075f, 16, false, true, ROUND, FAT, UNDER, SOLID, POSTS, TIP, 24, 7, 40, 4, 34, 28, DARK, WOOD, GREY, HOT},
    {"Rompeolas", 560, S, 10, .60f, 5, .115f, 14, false, false, SLAB, FAT, UNDER, NOSTOCK, BARE, CAP, 22, 8, 16, 6, 15, 0, BLUE, DARK, STEEL, CYAN},
    {"Caimán", 1650, S, 11, .50f, 5, .080f, 20, false, false, RIBS, FINS, STICK, BONE, RAIL, DOTS, 36, 9, 26, 5, 10, 22, OLIVE, GREY, DARK, MINT},
    {"Tormenta", 3400, S, 9, .34f, 5, .100f, 30, true, true, SLAB, JACKET, DRUM, THUMB, HANDLE, COIL, 32, 9, 22, 6, 24, 24, GREY, DARK, STEEL, HOT},
    {"Bocana", 2700, E, 9, .78f, 8, .130f, 12, false, true, ROUND, HORN, NOMAG, SOLID, BARE, CAP, 18, 6, 36, 5, 0, 26, OAK, WOOD, SAND, GOLD},
    {"Trinidad", 3300, E, 11, .74f, 7, .085f, 15, false, false, STEP, TRIO, NOMAG, BONE, POSTS, TIP, 20, 8, 34, 4, 0, 24, SHELL, GREY, STEEL, CYAN},
    {"Martillo", 1300, S, 12, .64f, 5, .078f, 16, false, false, SLAB, THIN, CURVE, BONE, SCOPE, STRIP, 30, 11, 30, 5, 12, 20, DARK, GREY, STEEL, CYAN},
    {"Cangrejo", 740, S, 11, .54f, 5, .105f, 14, false, true, EGG, STACK, NOMAG, STUB, FIN, DOTS, 20, 9, 18, 4, 0, 12, RED, RED, DARK, GOLD},
    {"Pleamar", 2500, S, 13, .56f, 5, .064f, 18, false, false, EGG, FAT, CELL, THUMB, RAIL, STRIP, 32, 8, 34, 5, 9, 25, SHELL, STEEL, GREY, CYAN},
    // ---- Proyectores: inventos con luz, sonido y discos ----
    {"Espumadera", 1700, S, 15, .26f, 2, .060f, 40, true, false, EGG, HORN, CELL, BARREL, BARE, DOTS, 22, 9, 16, 5, 20, 22, PINK, SHELL, STEEL, ROSE},
    {"Vinilo", 3600, G, 34, .42f, 1, .012f, 24, false, true, FRAME, FINS, PLATE, STUB, BARE, STRIP, 30, 6, 18, 5, 30, 12, DARK, RED, STEEL, GOLD},
    {"Faro", 3900, E, 44, .60f, 1, .004f, 18, false, true, ROUND, FAT, CELL, WIRE, ORB, CAP, 26, 9, 14, 11, 13, 20, SHELL, RED, STEEL, GOLD},
    {"Sirena", 3800, G, 13, .48f, 5, .090f, 24, false, false, STEP, HORN, UNDER, STUB, HANDLE, CAP, 24, 8, 26, 6, 16, 10, SAND, BLUE, STEEL, CYAN},
    {"Medusa", 4600, E, 16, .40f, 3, .070f, 36, true, false, EGG, TRIO, CELL, NOSTOCK, ORB, COIL, 24, 11, 22, 4, 16, 0, BLUE, PINK, STEEL, ROSE},
    {"Colibrí", 1100, S, 19, .22f, 1, .008f, 30, false, false, FRAME, THIN, NOMAG, NOSTOCK, SCOPE, TIP, 18, 6, 24, 2, 0, 0, OLIVE, SAND, STEEL, MINT},
    {"Volcán", 5600, S, 58, .95f, 1, .010f, 10, false, true, RIBS, FAT, DRUM, SOLID, SCOPE, COIL, 30, 10, 30, 10, 20, 22, RED, DARK, GREY, HOT},
    {"Cometa", 6500, G, 24, .20f, 1, .004f, 45, true, false, FRAME, FINS, REAR, BONE, FIN, STRIP, 40, 8, 38, 5, 12, 20, SHELL, BLUE, GREY, CYAN},
    {"Órbita", 6200, E, 48, .55f, 1, .006f, 20, false, false, EGG, JACKET, PLATE, BARREL, ORB, COIL, 28, 9, 24, 8, 24, 18, GREY, BLUE, SHELL, MINT},
    {"Tiburón", 4300, S, 21, .24f, 2, .030f, 40, true, false, SLAB, STACK, STICK, THUMB, FIN, DOTS, 38, 10, 20, 4, 13, 20, STEEL, BLUE, DARK, CYAN},
    // ---- La de los agentes: corta, enfundada en la cadera. Solo sale de la policia ----
    {"Reglamentaria", 260, P, 15, .30f, 1, .014f, 15, false, false, CORTA, THIN, NOMAG, NOSTOCK, POSTS, TIP, 18, 3, 1, 2, 0, 0, DARK, GREY, STEEL, CYAN}};

float armReach(const ArmDef& d) { return (d.len * .62f + d.out) * .01f; }
int buildArm(const ArmDef& d, Prim* o) {
  int n = 0;
  constexpr float K = .01f;
  auto put = [&](Bit k, int c, float x, float y, float z, float sx, float sy, float sz, float tilt = 0, bool small = false) {
    if (n < kMaxPrims) o[n++] = {k, (uint8_t)c, small, V3{x, y, z} * K, V3{sx, sy, sz} * K, tilt};
  };
  if (d.body == CORTA) {
    put(Bit::Box, d.c1, -1.2f, -1.5f, 0, 4.2f, 9.5f, 3, -.22f), put(Bit::Box, d.c2, -2.4f, -6.4f, 0, 4.6f, 1, 3.3f, -.22f, true);   // empunadura
    put(Bit::Box, d.c0, 4.5f, 3.6f, 0, 15, 2.2f, 2.9f), put(Bit::Box, d.c0, 4.6f, .5f, 0, 5.4f, .8f, 1), put(Bit::Box, d.c0, 7.1f, 1.8f, 0, .8f, 2.6f, 1, 0, true);
    put(Bit::Box, d.c2, 4.6f, 6, 0, 18, 3, 3.2f), put(Bit::Tube, d.c0, 14, 6, 0, 1.4f, 1.7f, 1.7f);   // corredera y boca
    put(Bit::Tube, d.c2, 10.4f, 3, 0, 5.2f, 2, 2.3f), put(Bit::Tube, d.c3, 13.3f, 3, 0, .6f, 1.9f, 1.9f), put(Bit::Box, d.c3, .4f, 6.2f, 0, 3.4f, .8f, 3.5f, 0, true);   // luz
    put(Bit::Box, d.c0, -3.5f, 7.9f, 0, 1.4f, .9f, 1.8f, 0, true), put(Bit::Box, d.c0, 12.4f, 7.8f, 0, 1, .8f, .7f, 0, true);
    return n;
  }
  const float L = d.len, H = d.tall, back = -L * .38f, front = L * .62f, mid = (back + front) / 2, y = 3 + H * .5f, B = d.bore, axis = y + H * .12f, tip = front + d.out;
  // Empunadura
  put(Bit::Box, d.c1, -1.5f, -2.5f, 0, 4.2f, 10, 3.2f, -.26f);
  if (d.mag != REAR) put(Bit::Box, d.c2, 4.2f, 1.2f, 0, 5, 1, 1.2f, 0, true);
  // Cuerpo
  switch (d.body) {
    case SLAB: put(Bit::Box, d.c0, mid, y, 0, L, H, 4.6f), put(Bit::Box, d.c2, mid + L * .1f, y + H * .1f, 0, L * .4f, H * .28f, 5.2f, 0, true); break;
    case ROUND: put(Bit::Tube, d.c0, mid, y + .4f, 0, L, H, H), put(Bit::Box, d.c0, mid - L * .12f, y - H * .35f, 0, L * .62f, H * .5f, 3.8f), put(Bit::Tube, d.c2, back - .6f, y + .4f, 0, 2, H * .7f, H * 1.12f, 0, true); break;
    case STEP: put(Bit::Box, d.c0, back + L * .3f, y, 0, L * .6f, H, 4.8f), put(Bit::Box, d.c1, front - L * .2f, y + H * .12f, 0, L * .42f, H * .72f, 4.2f), put(Bit::Box, d.c2, back + L * .3f, y + H * .5f, 0, L * .5f, 1.2f, 2.6f, 0, true); break;
    case RIBS:
      put(Bit::Box, d.c0, mid, y, 0, L, H * .8f, 4.4f);
      for (int i = 0; i < 4; ++i) put(Bit::Box, d.c2, back + L * (.16f + .23f * (float)i), y, 0, L * .08f, H * 1.12f, 5.6f, 0, i & 1);
      break;
    case FRAME: put(Bit::Box, d.c0, mid, y + H * .42f, 0, L, H * .34f, 3.4f), put(Bit::Box, d.c0, mid - L * .08f, y - H * .40f, 0, L * .84f, H * .30f, 3.2f), put(Bit::Box, d.c2, front - L * .12f, y, 0, L * .10f, H * .8f, 3), put(Bit::Box, d.c2, back + L * .10f, y, 0, L * .12f, H * .8f, 3); break;
    default: put(Bit::Tube, d.c0, back + L * .28f, y, 0, L * .56f, H * .72f, H * 1.15f), put(Bit::Tube, d.c0, front - L * .22f, y, 0, L * .44f, H * 1.15f, H * .6f), put(Bit::Box, d.c1, mid, y - H * .30f, 0, L * .7f, H * .4f, 4.2f); break;
  }
  // Canon
  const float bx = front + d.out * .5f;
  switch (d.barrel) {
    case THIN: put(Bit::Tube, d.c2, bx, axis, 0, d.out, B, B * .8f), put(Bit::Box, d.c1, front + d.out * .20f, axis - B * .3f, 0, d.out * .42f, B * 1.7f, 4); break;
    case JACKET:
      put(Bit::Tube, d.c2, bx, axis, 0, d.out, B * .7f, B * .7f), put(Bit::Tube, d.c0, front + d.out * .36f, axis, 0, d.out * .72f, B * 1.5f, B * 1.5f);
      for (int i = 0; i < 3; ++i) put(Bit::Tube, d.c2, front + d.out * (.14f + .22f * (float)i), axis, 0, d.out * .07f, B * 1.85f, B * 1.85f, 0, true);
      break;
    case PAIR: for (float s : {-1.f, 1.f}) put(Bit::Tube, d.c2, bx, axis, s * B * .54f, d.out, B, B); put(Bit::Box, d.c1, front + d.out * .28f, axis - B * .8f, 0, d.out * .5f, B * .9f, B * 2); break;
    case TRIO: for (float s : {-1.f, 1.f}) put(Bit::Tube, d.c2, bx, axis - B * .45f, s * B * .55f, d.out, B, B); put(Bit::Tube, d.c2, bx + 1, axis + B * .5f, 0, d.out + 2, B, B), put(Bit::Tube, d.c0, front + d.out * .55f, axis, 0, 3, B * 2.6f, B * 2.6f); break;
    case HORN: put(Bit::Tube, d.c2, front + d.out * .32f, axis, 0, d.out * .64f, B, B), put(Bit::Tube, d.c2, tip - d.out * .19f, axis, 0, d.out * .38f, B, B * 2.9f), put(Bit::Box, d.c1, front + d.out * .2f, axis - B * .7f, 0, d.out * .4f, B, 3.8f); break;
    case FAT: put(Bit::Tube, d.c0, bx, axis, 0, d.out, B * 1.5f, B * 1.5f), put(Bit::Tube, d.c2, tip - 1.5f, axis, 0, 3, B * 1.8f, B * 1.8f), put(Bit::Box, d.c1, front + d.out * .30f, axis - B * .8f, 0, d.out * .44f, B * .8f, 4.4f, 0, true); break;
    case FINS:
      put(Bit::Tube, d.c2, bx, axis, 0, d.out, B, B * .6f);
      for (int i = 0; i < 4; ++i) put(Bit::Box, d.c1, front + d.out * (.12f + .2f * (float)i), axis, 0, d.out * .08f, B * (2.5f - .35f * (float)i), B * (1.7f - .2f * (float)i), -.35f);
      break;
    default: for (float s : {-1.f, 1.f}) put(Bit::Tube, d.c2, bx, axis + s * B * .62f, 0, d.out, B, B); put(Bit::Box, d.c0, front + d.out * .72f, axis, 0, 2.4f, B * 2.8f, B * 1.5f), put(Bit::Box, d.c1, front + d.out * .24f, axis - B, 0, d.out * .42f, B, 4, 0, true); break;
  }
  // Cargador
  const float M = d.mlen, mx = front - L * .30f, my = y - H * .5f;
  switch (d.mag) {
    case CURVE: put(Bit::Box, d.c2, mx, my - M * .16f, 0, 5.4f, M * .42f, 2.8f, .10f), put(Bit::Box, d.c2, mx + M * .09f, my - M * .48f, 0, 5.2f, M * .42f, 2.8f, .34f), put(Bit::Box, d.c2, mx + M * .29f, my - M * .76f, 0, 5, M * .38f, 2.8f, .60f); break;
    case STICK: put(Bit::Box, d.c2, mx + 1, my - M * .46f, 0, 3.8f, M, 2.4f, .05f), put(Bit::Box, d.c1, mx + 1, my - 1, 0, 5.4f, 3, 3.4f, 0, true); break;
    case DRUM: put(Bit::Disc, d.c2, mx + 1, my - M * .42f, 0, M, M, 5), put(Bit::Disc, d.c1, mx + 1, my - M * .42f, 0, M * .45f, M * .45f, 6, 0, true); break;
    case PLATE: put(Bit::Pan, d.c1, mid + L * .12f, y + H * .5f + 1.6f, 0, M, 2.2f, M), put(Bit::Pan, d.c3, mid + L * .12f, y + H * .5f + 2.9f, 0, M * .34f, .6f, M * .34f, 0, true); break;
    case UNDER: put(Bit::Tube, d.c2, front + M * .5f - 1, axis - B * 1.35f, 0, M, B * .9f, B * .9f), put(Bit::Tube, d.c1, front + M * .45f, axis - B * 1.35f, 0, M * .42f, B * 1.7f, B * 1.7f); break;
    case CELL: put(Bit::Tube, d.c3, mx, my - 2.2f, 0, M, 4.6f, 4.6f), put(Bit::Tube, d.c2, mx - M * .5f, my - 2.2f, 0, 2, 5.4f, 5.4f, 0, true), put(Bit::Tube, d.c2, mx + M * .5f, my - 2.2f, 0, 2, 5.4f, 5.4f, 0, true); break;
    case REAR: put(Bit::Box, d.c2, back + L * .10f, my - M * .40f, 0, 5, M, 2.8f, .08f); break;
    default: break;
  }
  // Culata
  const float T = d.slen, sy = y - H * .1f;
  switch (d.stock) {
    case SOLID: put(Bit::Box, d.c1, back - T * .24f, sy - T * .05f, 0, T * .54f, H * .66f, 3.6f, .16f), put(Bit::Box, d.c1, back - T * .70f, sy - T * .16f, 0, T * .60f, H * 1.25f, 3.8f, .16f), put(Bit::Box, d.c2, back - T + .4f, sy - T * .20f, 0, 1.4f, H * 1.4f, 4, .1f, true); break;
    case WIRE: put(Bit::Tube, d.c2, back - T * .5f, sy + H * .22f, 0, T, 1.4f, 1.4f), put(Bit::Tube, d.c2, back - T * .5f, sy - T * .16f, 0, T, 1.4f, 1.4f, .28f), put(Bit::Box, d.c2, back - T, sy - T * .10f, 0, 1.6f, 10, 4); break;
    case STUB: put(Bit::Box, d.c1, back - T * .5f, sy, 0, T, H * .8f, 4), put(Bit::Box, d.c2, back - T, sy, 0, 1.6f, H * 1.2f, 4.4f, 0, true); break;
    case BONE: put(Bit::Box, d.c1, back - T * .5f, sy + H * .18f, 0, T, 2.2f, 3), put(Bit::Box, d.c1, back - T * .52f, sy - T * .20f, 0, T * .98f, 1.8f, 2.8f, .40f), put(Bit::Box, d.c1, back - T, sy - T * .16f, 0, 2.4f, T * .62f, 4); break;
    case THUMB: put(Bit::Box, d.c1, back - T * .5f, sy + H * .06f, 0, T, H * .52f, 4), put(Bit::Box, d.c1, back - T * .74f, sy - H * .58f, 0, T * .52f, H * .95f, 3.8f), put(Bit::Box, d.c1, back - T * .20f, sy - H * .95f, 0, T * .62f, H * .28f, 3.4f, .1f); break;
    case BARREL: put(Bit::Tube, d.c1, back - T * .5f, y, 0, T, H * 1.25f, H * 1.25f), put(Bit::Tube, d.c2, back - T, y, 0, 2.4f, H * .6f, H * 1.4f), put(Bit::Tube, d.c2, back - T * .42f, y, 0, 1.6f, H * 1.4f, H * 1.4f, 0, true); break;
    default: put(Bit::Box, d.c2, back - .8f, y, 0, 1.8f, H * .8f, 3.6f, 0, true); break;
  }
  // Remates
  const float ty = y + H * .5f;
  switch (d.top) {
    case POSTS: put(Bit::Box, d.c2, back + L * .3f, ty + 1.2f, 0, 3, 2.6f, 1.4f, 0, true), put(Bit::Box, d.c2, tip - 3, axis + B * .5f + 1.6f, 0, 1.2f, 3.4f, 1, 0, true); break;
    case RAIL: put(Bit::Box, d.c2, mid + L * .04f, ty + .8f, 0, L * .78f, 1.5f, 2.4f), put(Bit::Box, d.c1, mid - L * .16f, ty + 2.6f, 0, 5, 2.6f, 2.8f, 0, true); break;
    case HANDLE: put(Bit::Box, d.c1, mid, ty + 5, 0, L * .52f, 1.7f, 2.2f), put(Bit::Box, d.c1, mid - L * .24f, ty + 2.4f, 0, 1.8f, 5.4f, 2, -.2f), put(Bit::Box, d.c1, mid + L * .24f, ty + 2.4f, 0, 1.8f, 5.4f, 2, .2f); break;
    case SCOPE: put(Bit::Tube, d.c2, mid - 1, ty + 3.6f, 0, 17, 3, 3), put(Bit::Tube, d.c2, mid + 8.4f, ty + 3.6f, 0, 5, 3, 4.8f), put(Bit::Box, d.c2, mid - 1, ty + 1, 0, 4, 2.4f, 2, 0, true), put(Bit::Tube, d.c3, mid + 11, ty + 3.6f, 0, .6f, 4, 4, 0, true); break;
    case ORB: put(Bit::Tube, d.c3, mid - 2.2f, ty + 2, 0, 4.4f, 3, 8), put(Bit::Tube, d.c3, mid + 2.2f, ty + 2, 0, 4.4f, 8, 3), put(Bit::Tube, d.c2, mid, ty + 2, 0, 1.2f, 9, 9, 0, true); break;
    case FIN: put(Bit::Box, d.c1, mid - L * .10f, ty + 2, 0, L * .42f, 3, 1.6f, -.24f), put(Bit::Box, d.c1, mid - L * .24f, ty + 4.4f, 0, L * .20f, 5, 1.4f, -.55f); break;
    default: break;
  }
  // Luz
  switch (d.glow) {
    case TIP: put(Bit::Tube, d.c3, tip + .8f, axis, 0, 1.6f, B * 1.1f, B * 1.4f); break;
    case STRIP: put(Bit::Box, d.c3, mid + L * .06f, y - H * .06f, 0, L * .72f, 1.1f, 5.7f); break;
    case DOTS: for (int i = 0; i < 3; ++i) put(Bit::Box, d.c3, back + L * (.42f + .16f * (float)i), y + H * .16f, 0, 1.8f, 1.8f, 6, 0, i == 1); break;
    case COIL: for (int i = 0; i < 3; ++i) put(Bit::Tube, d.c3, front + d.out * (.26f + .24f * (float)i), axis, 0, 1.3f, B * 2.1f, B * 2.1f, 0, i == 1); break;
    default: put(Bit::Tube, d.c3, tip + .4f, axis, 0, 1.1f, B * (d.barrel == HORN ? 2.5f : 1.3f), B * (d.barrel == HORN ? 2.5f : 1.3f)); break;
  }
  return n;
}
}  // namespace gp4
