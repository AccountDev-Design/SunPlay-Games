#include "cast.h"
namespace lb {
//                                id         nombre      color subtitulo         alto   encorv. vaiven brazos zancada ancho cojera rebote cabeza
const CastInfo kCast[W_COUNT] = {{"INES", "Inés", rgb(255, 214, 120), 1.70f, {.03f, .85f, .95f, 1.00f, .95f, 0, .9f, 1.0f}, 0},
                                 {"AMPARO", "Amparo", rgb(240, 160, 130), 1.60f, {.09f, 1.35f, .70f, .82f, 1.25f, 0, 1.0f, .8f}, 0},
                                 {"ELADIO", "Eladio", rgb(180, 200, 230), 1.66f, {.26f, .60f, .45f, .62f, 1.05f, .45f, .7f, .6f}, 1},
                                 {"TASIO", "Tasio", rgb(140, 180, 220), 1.76f, {-.03f, 1.10f, .85f, .95f, 1.30f, 0, 1.1f, .9f}, 0},
                                 {"BRUNO", "Bruno", rgb(150, 210, 140), 1.86f, {.04f, .80f, 1.10f, 1.12f, 1.05f, 0, 1.0f, 1.0f}, 0},
                                 {"MARISA", "Marisa", rgb(214, 160, 220), 1.68f, {-.04f, 1.00f, .60f, .90f, .70f, 0, .8f, .7f}, 0},
                                 {"MATEO", "Mateo", rgb(255, 240, 170), 1.42f, {-.02f, .90f, 1.30f, 1.05f, .85f, 0, 1.4f, 1.3f}, 0},
                                 {"ABUELA", "Casilda", rgb(230, 214, 190), 1.58f, {.20f, .90f, .50f, .70f, 1.10f, .15f, .7f, .6f}, 0},
                                 {"PILAR", "Pilar", rgb(220, 190, 170), 1.63f, {.05f, 1.10f, .75f, .88f, .90f, 0, .9f, .9f}, 0},
                                 {"GOYO", "Goyo", rgb(200, 190, 150), 1.72f, {.14f, 1.00f, .80f, .85f, 1.30f, .20f, 1.0f, .7f}, 0},
                                 {"JULIAN", "Julián", rgb(160, 200, 200), 1.79f, {.10f, .70f, .70f, .96f, 1.00f, 0, .9f, .8f}, 0},
                                 {"LOLA", "Lola", rgb(240, 180, 200), 1.66f, {.00f, 1.15f, 1.00f, .95f, .80f, 0, 1.0f, 1.1f}, 0},
                                 {"NINA", "Inés, 1989", rgb(255, 224, 160), 1.28f, {.00f, .80f, 1.20f, 1.05f, .85f, 0, 1.4f, 1.2f}, 0}};
const Skeleton kHuman = {{{0, .98f, 0}, {0, 1.10f, 0}, {0, 1.28f, 0}, {0, 1.55f, .005f}, {.185f, 1.445f, -.01f}, {.215f, 1.165f, -.015f}, {.225f, .915f, .015f}, {-.185f, 1.445f, -.01f}, {-.215f, 1.165f, -.015f}, {-.225f, .915f, .015f},
                          {.095f, .945f, 0}, {.100f, .515f, .005f}, {.102f, .085f, -.02f}, {-.095f, .945f, 0}, {-.100f, .515f, .005f}, {-.102f, .085f, -.02f}},
                         {-1, B_PELVIS, B_SPINE, B_CHEST, B_CHEST, B_ARM_L, B_FORE_L, B_CHEST, B_ARM_R, B_FORE_R, B_PELVIS, B_THIGH_L, B_SHIN_L, B_PELVIS, B_THIGH_R, B_SHIN_R}};
// El zahori: 2,5 m, brazos hasta las rodillas
const Skeleton kTall = {{{0, 1.42f, 0}, {0, 1.56f, 0}, {0, 1.80f, 0}, {0, 2.14f, .04f}, {.19f, 2.02f, -.01f}, {.24f, 1.52f, -.02f}, {.25f, 1.02f, .02f}, {-.19f, 2.02f, -.01f}, {-.24f, 1.52f, -.02f}, {-.25f, 1.02f, .02f},
                         {.09f, 1.38f, 0}, {.095f, .74f, .01f}, {.10f, .09f, -.02f}, {-.09f, 1.38f, 0}, {-.095f, .74f, .01f}, {-.10f, .09f, -.02f}},
                        {-1, B_PELVIS, B_SPINE, B_CHEST, B_CHEST, B_ARM_L, B_FORE_L, B_CHEST, B_ARM_R, B_FORE_R, B_PELVIS, B_THIGH_L, B_SHIN_L, B_PELVIS, B_THIGH_R, B_SHIN_R}};
const Skeleton kDog = {{{0, .68f, -.38f}, {0, .72f, -.12f}, {0, .72f, .20f}, {0, .80f, .40f}, {0, .95f, .60f}, {0, .90f, .66f}, {.11f, .64f, .30f}, {.12f, .34f, .30f}, {-.11f, .64f, .30f}, {-.12f, .34f, .30f}, {.11f, .66f, -.40f}, {.12f, .34f, -.46f}, {-.11f, .66f, -.40f},
                        {-.12f, .34f, -.46f}, {0, .74f, -.52f}, {0, .66f, -.74f}},
                       {-1, D_HIP, D_SPINE, D_CHEST, D_NECK, D_HEAD, D_CHEST, D_FLU, D_CHEST, D_FRU, D_HIP, D_BLU, D_HIP, D_BRU, D_HIP, D_TAIL}};
}  // namespace lb
