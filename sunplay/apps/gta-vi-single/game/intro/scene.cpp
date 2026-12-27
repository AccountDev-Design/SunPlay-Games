#include "game/intro/scene.h"
#include <cstring>
#include "game/gameplay/missions.h"
namespace gp4 {
namespace {
constexpr int8_t N = -1;
constexpr float H = -1;
#define T2(...) {__VA_ARGS__}
// ---- 0: presentacion ---------------------------------------------------------------------------------------
const Take kIntro[] = {
    {{420, 34, -260}, {0, 26, -900}, {330, 26, -420}, {-60, 30, -1000}, 5.5f, 46, N, nullptr, "#Playa del Lido", 6.6f},
    {{60, 2.2f, 40}, {-30, 6, -60}, {30, 2.6f, 10}, {-50, 9, -90}, 4.2f, 48, N, nullptr, "#Paseo de la Bahía", 7.6f},
    {{-60, 30, 60}, {0, 14, -80}, {-40, 22, 20}, {0, 20, -120}, 4.2f, 50, N, nullptr, "#Parque Central", 9.5f},
    {{10, 24, 60}, {0, 4, -60}, {-20, 16, 10}, {-10, 2, -120}, 4.2f, 50, N, nullptr, "#Interestatal del Sol", 11},
    {{-10, 5, -7}, {500, 60, 320}, {-2, 9, -2}, {560, 50, 360}, 5, 46, N, nullptr, "#Mirador Centella", 17.2f},
    {{70, 9, -40}, {-20, 9, 10}, {48, 7, -10}, {-30, 12, 0}, 4.2f, 46, N, nullptr, "#Puerto Industrial", 19},
    {{42.5f, 1.3f, 5.2f}, {36.2f, 1.5f, 1.4f}, {41.2f, 1.5f, 3.6f}, {36.2f, 1.45f, 1.4f}, 4.6f, 38, N, nullptr, "#Playa del Lido", 6.75f},
    {{38.7f, 1.55f, 1.15f}, {36.2f, 1.42f, 1.4f}, {38.25f, 1.56f, 1.5f}, {36.2f, 1.45f, 1.42f}, 4.2f, 32, N, nullptr, nullptr, H}};
const Actor kA0[] = {{"Lucía", 36.3f, .95f, 1.45f, Anim::Idle, 99, 6}, {"Jason", 36.1f, 1.9f, 1.65f, Anim::Idle, 99, 6}};
// ---- 1: Jason ----------------------------------------------------------------------------------------------
const Actor kA1[] = {{"Jason", .5f, 7.6f, .35f, Anim::Idle}, {"Teo", -1.1f, 7.9f, 1.4f, Anim::Idle}};
const Take kT1[] = {
    {{30, 9, 46}, {0, 3, 0}, {20, 5, 32}, {0, 2, 4}, 4.6f, 44, N, nullptr, nullptr, H},
    {{2.6f, 1.5f, 11.4f}, {.5f, 1.45f, 7.6f}, {2.0f, 1.55f, 10.4f}, {.5f, 1.5f, 7.6f}, 3.6f, 34, 0, "Cuarto amanecer seguido que me despierta un motor ajeno.", nullptr, H},
    {{-3.2f, 1.7f, 10.6f}, {-1.1f, 1.45f, 7.9f}, {-2.8f, 1.65f, 10.1f}, {-1.1f, 1.5f, 7.9f}, 3.6f, 32, 1, "Aquí el alquiler se paga despertando. ¿Te arrepientes?", nullptr, H},
    {{1.9f, 1.6f, 9.4f}, {.5f, 1.55f, 7.6f}, {1.7f, 1.6f, 9.1f}, {.5f, 1.55f, 7.6f}, 4, 30, 0, "Del ejército salí con una mochila. De los cayos no me sacan ni con grúa.", nullptr, H},
    {{0, 3, 15}, {-.3f, 1.2f, 7.6f}, {0, 6, 21}, {-.3f, 1.2f, 7.6f}, 3.4f, 42, 1, "Eso lo vamos a ver. Hay trabajo.", nullptr, H}};
// ---- 2: Lucia ----------------------------------------------------------------------------------------------
const Actor kA2[] = {{"Lucía", .4f, 6.4f, PI, Anim::Idle}, {"Marisol", .2f, 3.2f, 0, Anim::HandsUp}};
const Take kT2[] = {
    {{14, 8, 26}, {0, 5, 0}, {9, 4, 18}, {0, 3, 2}, 4.4f, 46, N, nullptr, nullptr, H},
    {{1.9f, 1.65f, 9.2f}, {.3f, 1.4f, 4.6f}, {1.6f, 1.6f, 8.4f}, {.3f, 1.4f, 4.6f}, 3.8f, 34, 1, "¡Mija! Déjame verte. Estás flaca. Estás igual. Estás aquí.", nullptr, H},
    {{-1.2f, 1.55f, 3.7f}, {.4f, 1.5f, 6.4f}, {-1.0f, 1.55f, 4.2f}, {.4f, 1.52f, 6.4f}, 4, 30, 0, "Me dieron la bolsa, los zapatos y la puerta. En ese orden.", nullptr, H},
    {{1.8f, 1.5f, 6.2f}, {.2f, 1.4f, 3.2f}, {1.5f, 1.5f, 5.8f}, {.2f, 1.42f, 3.2f}, 3.8f, 32, 1, "Tu cuarto sigue pintado de azul. No dejé que nadie lo tocara.", nullptr, H},
    {{-1.7f, 1.6f, 4.6f}, {.4f, 1.52f, 6.4f}, {-1.3f, 1.58f, 5.0f}, {.4f, 1.54f, 6.4f}, 4.2f, 28, 0, "La vida buena que querías, mamá. Voy a buscarla. Pero esta vez, sin esposas.", nullptr, H}};
// ---- 3: el mismo coche --------------------------------------------------------------------------------------
const Actor kA3[] = {{"Jason", 1.4f, 6.5f, -1.2f, Anim::Idle}, {"Lucía", -1.2f, 6.1f, 1.3f, Anim::Idle}};
const Take kT3[] = {
    {{12, 5, 22}, {0, 1.5f, 5}, {8, 2.4f, 15}, {0, 1.5f, 6}, 3.6f, 42, N, nullptr, nullptr, H},
    {{3, 1.65f, 7.5f}, {-1.2f, 1.45f, 6.1f}, {2.6f, 1.62f, 7.3f}, {-1.2f, 1.48f, 6.1f}, 3.2f, 28, 1, "¿Se te perdió algo?", nullptr, H},
    {{-2.8f, 1.65f, 7.2f}, {1.4f, 1.5f, 6.5f}, {-2.5f, 1.62f, 7.1f}, {1.4f, 1.52f, 6.5f}, 3.2f, 28, 0, "Un coche negro. ¿Y a ti?", nullptr, H},
    {{0, 1.9f, 11}, {0, 1.35f, 6.2f}, {0, 1.7f, 9.8f}, {0, 1.4f, 6.2f}, 3, 34, 1, "Qué casualidad.", nullptr, H}};
// ---- 4: capitulo 2 ------------------------------------------------------------------------------------------
const Actor kA4[] = {{"Jason", .8f, 6.4f, -.9f, Anim::Idle}, {"Lucía", -.9f, 6.2f, 1.f, Anim::Idle}, {"Teo", 0, 4.9f, 0, Anim::Talk}};
const Take kT4[] = {
    {{30, 9, 46}, {0, 3, 0}, {19, 5, 30}, {0, 2, 4}, 5, 44, N, nullptr, nullptr, H},
    {{0, 1.6f, 8.6f}, {0, 1.45f, 4.9f}, {.3f, 1.6f, 8.2f}, {0, 1.45f, 4.9f}, 4, 32, 2, "Terrenos, bares, muelles... Este hombre no compra negocios. Compra el mapa.", nullptr, H},
    {{1.9f, 1.6f, 7.8f}, {-.9f, 1.5f, 6.2f}, {1.7f, 1.6f, 7.6f}, {-.9f, 1.5f, 6.2f}, 3.6f, 30, 1, "Cada página tiene una fecha. Y la del varadero es dentro de un mes.", nullptr, H},
    {{-2.1f, 1.62f, 7.6f}, {.8f, 1.52f, 6.4f}, {-1.9f, 1.6f, 7.5f}, {.8f, 1.52f, 6.4f}, 3.6f, 30, 0, "Un mes es bastante. Somos tres, y Teo cuenta por medio.", nullptr, H}};
// ---- 5: capitulo 3 ------------------------------------------------------------------------------------------
const Actor kA5[] = {{"Aurelio", 0, 5, .2f, Anim::Phone}};
const Take kT5[] = {
    {{10, 60, 90}, {0, 40, -40}, {-10, 44, 60}, {0, 30, -40}, 5, 46, N, nullptr, "@2690,1420", 19.2f},
    {{1.8f, 1.6f, 8}, {0, 1.5f, 5}, {1.4f, 1.6f, 7.4f}, {0, 1.52f, 5}, 4.4f, 30, 0, "Me robaron ocho mil dólares y un camión. Los ocho mil me dan risa.", "Banco Ámbar", 19.6f},
    {{-1.6f, 1.55f, 7}, {0, 1.52f, 5}, {-1.3f, 1.55f, 6.7f}, {0, 1.54f, 5}, 4, 26, 0, "Empiecen por el varadero. Con educación. Al principio.", nullptr, H}};
// ---- 6: dos mitades -----------------------------------------------------------------------------------------
const Actor kA6[] = {{"Lucía", 34.4f, 1.2f, 1.4f, Anim::Idle}, {"Jason", 38.8f, 2.4f, -1.6f, Anim::Idle}};
const Take kT6[] = {
    {{22, 3, 18}, {60, 2, -10}, {27, 2.2f, 12}, {60, 3, -10}, 5, 46, N, nullptr, nullptr, H},
    {{36.6f, 1.6f, 3.4f}, {34.4f, 1.5f, 1.2f}, {36.3f, 1.58f, 3.0f}, {34.4f, 1.5f, 1.2f}, 4.2f, 30, 0, "De chica venía a esta playa a contar barcos. Mi mamá decía que uno iba a ser nuestro.", nullptr, H},
    {{31, 1.7f, 4.8f}, {37, 1.3f, 1.8f}, {31.6f, 1.7f, 4.4f}, {37, 1.35f, 1.8f}, 3.6f, 32, 1, "¿Y cuál te gustaba?", nullptr, H},
    {{36.2f, 1.6f, -.6f}, {34.4f, 1.52f, 1.2f}, {35.9f, 1.6f, -.3f}, {34.4f, 1.52f, 1.2f}, 3.6f, 28, 0, "El que se iba.", nullptr, H}};
// ---- 7: capitulo 4 ------------------------------------------------------------------------------------------
const Actor kA7[] = {{"Jason", .6f, 6.6f, .1f, Anim::Idle}};
const Take kT7[] = {
    {{40, 5, 50}, {-40, 6, -30}, {30, 7, 40}, {-40, 9, -30}, 5, 46, N, nullptr, "#Faro del Cayo", 16.5f},
    {{-3, 1.7f, 10}, {.6f, 1.4f, 6.6f}, {-2.4f, 1.65f, 9.4f}, {.6f, 1.45f, 6.6f}, 4.4f, 34, 0, "Tres semanas sin saber de ella. Y ahora el cielo también está de malas.", "Casa del cayo", 16.8f},
    {{2.4f, 1.6f, 8.4f}, {.6f, 1.52f, 6.6f}, {2.0f, 1.6f, 8.0f}, {.6f, 1.52f, 6.6f}, 3, 28, N, nullptr, nullptr, H}};
// ---- 8: la casa (dentro) --------------------------------------------------------------------------------------
const Actor kA8[] = {{"Lucía", -.9f, .6f, 1.7f, Anim::Idle}, {"Jason", 1.0f, .9f, -1.7f, Anim::Idle}};
const Take kT8[] = {
    {{3.4f, 1.9f, 3.0f}, {-1.2f, 1.1f, -.6f}, {2.9f, 1.8f, 2.6f}, {-1.0f, 1.1f, -.4f}, 4.4f, 52, N, nullptr, nullptr, H},
    {{1.7f, 1.6f, 1.9f}, {-.9f, 1.5f, .6f}, {1.6f, 1.58f, 1.8f}, {-.9f, 1.5f, .6f}, 4, 34, 0, "Esa mancha del techo parece un delfín.", nullptr, H},
    {{-1.8f, 1.65f, 1.6f}, {1.0f, 1.52f, .9f}, {-1.7f, 1.62f, 1.5f}, {1.0f, 1.52f, .9f}, 3.8f, 34, 1, "Tengo tres más. Un zoológico completo.", nullptr, H},
    {{1.5f, 1.6f, 2.2f}, {-.9f, 1.52f, .6f}, {1.3f, 1.58f, 2.0f}, {-.9f, 1.52f, .6f}, 4.6f, 30, 0, "Ponle agua a la planta. Si se muere, me voy. Si vive... ya veremos.", nullptr, H}};
// ---- 9: capitulo 5 ------------------------------------------------------------------------------------------
const Actor kA9[] = {{"Lucía", -.8f, 6.0f, .3f, Anim::Idle}, {"Jason", .9f, 6.2f, -.2f, Anim::Idle}};
const Take kT9[] = {
    {{-60, 26, 60}, {20, 6, -20}, {-40, 18, 40}, {10, 4, -10}, 5, 46, N, nullptr, "#Puerto Industrial", 5.2f},
    {{2.6f, 1.7f, 9.6f}, {0, 1.45f, 6.1f}, {2.1f, 1.65f, 9.0f}, {0, 1.45f, 6.1f}, 4, 34, 0, "La marea sube a las cuatro. Y esta vez no me voy a quedar en la orilla.", "Casa del cayo", 6.4f},
    {{-2.4f, 1.65f, 8.2f}, {.9f, 1.52f, 6.2f}, {-2.1f, 1.62f, 7.9f}, {.9f, 1.52f, 6.2f}, 3.6f, 30, 1, "Entonces hay que aprender a nadar.", nullptr, H}};
// ---- 10: la entrada del puerto -----------------------------------------------------------------------------------
const Actor kA10[] = {{"Jason", 14, 16, 3.5f, Anim::Idle}, {"Lucía", 15.6f, 15.2f, 3.6f, Anim::Idle}, {"Nadia", 17.6f, 16.8f, 3.6f, Anim::Phone}, {"Teo", 13, 18.4f, 3.4f, Anim::Idle}, {"Chispa", 16.6f, 18.8f, 3.5f, Anim::Use}};
const Take kT10[] = {
    {{60, 18, 60}, {0, 3, 0}, {40, 10, 44}, {8, 2, 10}, 5, 44, N, nullptr, nullptr, H},
    {{11, 1.5f, 10.5f}, {15.4f, 1.45f, 17}, {11.8f, 1.55f, 11.5f}, {15.4f, 1.5f, 17}, 4.4f, 40, 4, "Transmisor listo. Cuando quieran, toda la bahía escucha.", nullptr, H},
    {{16.8f, 1.6f, 12.6f}, {15.6f, 1.52f, 15.2f}, {16.5f, 1.6f, 12.9f}, {15.6f, 1.52f, 15.2f}, 3.8f, 30, 1, "Nadie se hace el héroe. Entramos, tomamos los papeles y salimos a desayunar.", nullptr, H},
    {{12.4f, 1.62f, 13.2f}, {14, 1.52f, 16}, {12.6f, 1.6f, 13.5f}, {14, 1.52f, 16}, 3, 30, 0, "Yo invito.", nullptr, H}};
// ---- 11: final, la portada ----------------------------------------------------------------------------------------
const Actor kA11[] = {{"Lucía", -.9f, 6.4f, .5f, Anim::Idle}, {"Jason", 1.0f, 6.6f, -.4f, Anim::Idle}, {"Nadia", 0, 4.6f, 0, Anim::Talk, 1}};
const Take kT11[] = {
    {{16, 8, 26}, {0, 2, 3}, {10, 4, 18}, {0, 1.6f, 5}, 4.4f, 44, N, nullptr, nullptr, H},
    {{.8f, 1.6f, 8.2f}, {0, 1.5f, 4.6f}, {.6f, 1.6f, 7.8f}, {0, 1.5f, 4.6f}, 4.4f, 30, 2, "Edición especial, doce páginas y ni un solo anuncio de Montt. Porque ya no tiene con qué pagarlos.", nullptr, H},
    {{30, 4, 40}, {60, 6, -60}, {40, 12, 50}, {60, 8, -60}, 6, 46, N, nullptr, "#Playa del Lido", 6.7f},
    {{-2.2f, 1.6f, 9.0f}, {0, 1.45f, 6.5f}, {-1.9f, 1.58f, 8.6f}, {0, 1.45f, 6.5f}, 4.2f, 34, 0, "Mi mamá recortó la foto. Salgo con los ojos cerrados.", "Casa del cayo", 7.4f},
    {{2.6f, 1.65f, 9.0f}, {.3f, 1.5f, 6.5f}, {2.3f, 1.62f, 8.6f}, {.3f, 1.5f, 6.5f}, 4.2f, 32, 1, "Es la primera vez que te veo dormir tranquila.", nullptr, H},
    {{0, 3, 16}, {0, 1.6f, 4}, {0, 26, 60}, {0, 4, 0}, 7, 46, N, nullptr, nullptr, H}};
// ---- 12: final, la inspectora --------------------------------------------------------------------------------------
const Actor kA12[] = {{"Lucía", -.9f, 6.4f, .5f, Anim::Idle}, {"Jason", 1.0f, 6.6f, -.4f, Anim::Idle}, {"Salgado", 0, 4.6f, 0, Anim::Idle, 1}};
const Take kT12[] = {
    {{16, 8, 26}, {0, 2, 3}, {10, 4, 18}, {0, 1.6f, 5}, 4.4f, 44, N, nullptr, nullptr, H},
    {{.8f, 1.6f, 8.2f}, {0, 1.5f, 4.6f}, {.6f, 1.6f, 7.8f}, {0, 1.5f, 4.6f}, 4.6f, 30, 2, "Montt va a pasar muchos años contando otra cosa. Ustedes dos nunca estuvieron aquí.", nullptr, H},
    {{30, 4, 40}, {60, 6, -60}, {40, 12, 50}, {60, 8, -60}, 6, 46, N, nullptr, "#Playa del Lido", 6.7f},
    {{-2.2f, 1.6f, 9.0f}, {0, 1.45f, 6.5f}, {-1.9f, 1.58f, 8.6f}, {0, 1.45f, 6.5f}, 4.4f, 34, 0, "Nadie va a saber que fuimos nosotros. ¿Te molesta?", "Casa del cayo", 7.4f},
    {{2.6f, 1.65f, 9.0f}, {.3f, 1.5f, 6.5f}, {2.3f, 1.62f, 8.6f}, {.3f, 1.5f, 6.5f}, 4.2f, 32, 1, "Teo lo sabe. Y ya se lo contó a todo el cayo.", nullptr, H},
    {{0, 3, 16}, {0, 1.6f, 4}, {0, 26, 60}, {0, 4, 0}, 7, 46, N, nullptr, nullptr, H}};
#define CAST(a) a, (int)(sizeof a / sizeof *a)
}  // namespace
const SceneDef kScene[] = {
    {"#Playa del Lido", false, 6.6f, Sky::Clear, nullptr, nullptr, CAST(kA0), CAST(kIntro), Track::Intro},
    {"Varadero Sur", false, 6.9f, Sky::Clear, "CAPÍTULO 1", "Marea baja", CAST(kA1), CAST(kT1), Track::None},
    {"Depto de Lucía", false, 17.4f, Sky::Clear, "CAPÍTULO 1", "Marea baja", CAST(kA2), CAST(kT2), Track::None},
    {"Taller Ancla", false, 15.5f, Sky::Cloudy, nullptr, nullptr, CAST(kA3), CAST(kT3), Track::Tension},
    {"Varadero Sur", false, 18.4f, Sky::Clear, "CAPÍTULO 2", "Sociedad limitada", CAST(kA4), CAST(kT4), Track::None},
    {"Banco Ámbar", false, 19.4f, Sky::Clear, "CAPÍTULO 3", "Ciudad en venta", CAST(kA5), CAST(kT5), Track::Tension},
    {"#Playa del Lido", false, 18.2f, Sky::Cloudy, nullptr, nullptr, CAST(kA6), CAST(kT6), Track::None},
    {"Casa del cayo", false, 16.6f, Sky::Rain, "CAPÍTULO 4", "Temporada de huracanes", CAST(kA7), CAST(kT7), Track::Tension},
    {"Casa del cayo", true, 18.5f, Sky::Clear, nullptr, nullptr, CAST(kA8), CAST(kT8), Track::None},
    {"Casa del cayo", false, 6.4f, Sky::Clear, "CAPÍTULO 5", "Pleamar", CAST(kA9), CAST(kT9), Track::Tension},
    {"#Puerto Industrial", false, 4, Sky::Clear, nullptr, nullptr, CAST(kA10), CAST(kT10), Track::Tension},
    {"Imprenta Farallón", false, 6.3f, Sky::Clear, nullptr, "Pleamar", CAST(kA11), CAST(kT11), Track::Intro},
    {"Comisaría Central", false, 6.3f, Sky::Clear, nullptr, "Pleamar", CAST(kA12), CAST(kT12), Track::Intro}};
const int kScenes = (int)(sizeof kScene / sizeof kScene[0]);
const char* sceneName(int i) {
  static const char* const N2[] = {"Presentación", "Jason", "Lucía", "El mismo coche", "Sociedad limitada", "Ciudad en venta", "El que se iba", "Temporada de huracanes", "La casa del cayo", "Pleamar", "Todo el barrio", "Final: la portada", "Final: la inspectora"};
  return N2[i];
}

void ScenePlayer::place(Session& s, const char* name) {
  const WorldData& w = *s.world;
  yaw_ = 0, poi_ = -1;
  if (name[0] == '#') {
    const int k = w.placeNamed(name + 1);
    o_ = k < 0 ? V3{} : V3{w.place[k].x, w.place[k].y, w.place[k].z};
  } else if (name[0] == '@') {
    char* e;
    o_.x = strtof(name + 1, &e), o_.z = strtof(e + 1, nullptr), o_.y = vi::mundo->farTerrain(o_.x, o_.z);
  } else if ((poi_ = w.poiNamed(name)) >= 0) {
    const WPoi& q = w.poi[poi_];
    o_ = {q.x, q.y, q.z}, yaw_ = q.yaw + PI;  // hacia fuera
  }
  if (inside_) o_ = {}, yaw_ = 0;
  c_ = cosF(yaw_), n_ = sinF(yaw_);
}
void ScenePlayer::start(int id, Session& s) {
  const SceneDef& d = kScene[id];
  id_ = id, i_ = 0, phase_ = 0, t_ = 0, black_ = 1, warm_ = 0;
  who = line = nullptr, lineNew = false, hold = 0, speaker = -1;
  over = d.over, title = d.title, titleT = 0;
  for (int& p : ped_) p = -1;
  wasInside_ = s.inside() >= 0;
  home_ = s.player.state == PState::Drive ? s.cars.door(s.player.car()) : s.where(), homeYaw_ = s.player.heading();
  hourWas_ = s.weather.hour(), skyWas_ = s.weather.sky();
  inside_ = d.indoor;
  place(s, d.place);
  if (inside_) s.go(Session::Go::Enter, s.world->poiNamed(d.place)), s.heroHidden = true;
  s.crowd.sceneOnly = true;
}
void ScenePlayer::cast(Session& s) {
  const SceneDef& d = kScene[id_];
  for (int k = 0; k < 6; ++k) {
    if (!inside_ && ped_[k] >= 0 && s.crowd.ped[ped_[k]].extra) s.crowd.drop(s.crowd.ped[ped_[k]]);
    ped_[k] = -1;
  }
  if (inside_) s.nroom = 0;
  for (int k = 0; k < d.nactor && k < 6; ++k) {
    const Actor& a = d.actor[k];
    if (i_ > a.last || i_ < a.first) continue;
    const Look l = character(a.who).look;
    V3 p = world({a.x, 0, a.z});
    if (inside_) {
      ped_[k] = s.addRoom(l, p, a.yaw, false, a.who);
      if (ped_[k] >= 0) s.room[ped_[k]].anim = (int8_t)a.anim, s.room[ped_[k]].body.t = (float)k * 1.7f;
      continue;
    }
    GroundHit g;
    p.y = s.col.ground(p.x, p.z, o_.y + 4, g) ? g.y : o_.y;
    s.col.push(p, .35f, 1.7f);
    const int i = s.crowd.script(l, p, yaw_ + a.yaw);
    ped_[k] = i;
    if (i < 0) continue;
    Ped& q = s.crowd.ped[i];
    q.extra = true, q.nside = (int8_t)a.anim, q.ndir = 0, q.body.t = (float)k * 1.7f;
    if (a.anim == Anim::Phone) q.gear = G_PHONE;
  }
}
void ScenePlayer::finish(Session& s) {
  for (int& p : ped_) {
    if (!inside_ && p >= 0 && s.crowd.ped[p].extra) s.crowd.drop(s.crowd.ped[p]);
    p = -1;
  }
  s.crowd.sceneOnly = s.heroHidden = false;
  s.intro = s.fill = s.cam.forced = false;
  s.weather.frozen = false;
  if (id_) s.weather.setHour(hourWas_), s.weather.setSky(skyWas_, 8), s.weather.snap();
  if (inside_) s.go(Session::Go::Leave, -1);
  else if (wasInside_) s.go(Session::Go::Leave, -1);
  else s.go(Session::Go::Place, -1, home_ + V3{0, .4f, 0}, homeYaw_);
  who = line = nullptr;
  id_ = -1;
}
bool ScenePlayer::update(float dt, Session& s, bool skip) {
  if (id_ < 0) return false;
  const SceneDef& d = kScene[id_];
  lineNew = false;
  if (skip) return finish(s), false;
  const Take& q = d.take[i_];
  Camera& c = s.cam.manual;
  s.cam.forced = true;
  auto up = [&](V3 p) {
    const float h = p.y;
    if (inside_) return p;
    p = world(p);
    GroundHit g;
    const float y = s.col.ground(p.x, p.z, 900, g) ? (g.mat == GM_WATER ? 0 : g.y) : vi::mundo->farTerrain(p.x, p.z);
    p.y = y + h;
    return p;
  };
  auto frame = [&] {
    e0_ = up(q.eye0), a0_ = up(q.at0), e1_ = up(q.eye1), a1_ = up(q.at1);
    if (inside_) return;
    // Si un edificio tapa el plano, gira alrededor del motivo hasta que se vea
    auto clear = [&] {
      auto one = [&](V3 e, V3 a) { const V3 u = a - e; const float l = len(u); return s.col.ray(e, e + u * (fminf(l * .92f, 70) / fmaxf(l, .1f)), .2f); };
      return fminf(one(e0_, a0_), one(e1_, a1_));
    };
    float best = clear();
    static const float A[8] = {.45f, -.45f, .9f, -.9f, 1.4f, -1.4f, 2.f, -2.f};
    V3 be0 = e0_, be1 = e1_;
    for (int k = 0; k < (q.actor >= 0 ? 4 : 8) && best < .97f; ++k) {
      auto turn = [&](V3 e, V3 a) { const float m = q.actor >= 0 ? A[k] * .7f : A[k], x = e.x - a.x, z = e.z - a.z; return V3{a.x + x * cosF(m) + z * sinF(m), e.y, a.z - x * sinF(m) + z * cosF(m)}; };
      e0_ = turn(up(q.eye0), a0_), e1_ = turn(up(q.eye1), a1_);
      GroundHit g;
      for (V3* e : {&e0_, &e1_}) if (s.col.ground(e->x, e->z, e->y + 40, g) && e->y < g.y + .8f) e->y = g.y + .8f;
      if (const float f = clear(); f > best + .02f) best = f, be0 = e0_, be1 = e1_;
    }
    e0_ = be0, e1_ = be1;
  };
  if (phase_ == 0) {  // en negro: carga el sitio, pone la hora y coloca al reparto
    black_ = 1;
    if (t_ == 0) {
      if (q.place && !inside_) place(s, q.place);
      if (!inside_) s.intro = true;
      s.weather.frozen = true;
      s.weather.setHour(q.hour >= 0 ? q.hour : d.hour), s.weather.setSky(d.sky, 60), s.weather.snap();
      if (!inside_) s.r->gfx->setEnvironment(s.weather.environment());
      warm_ = 0;
    }
    t_ += dt, titleT += dt;
    frame();
    c.eye = e0_, c.at = a0_, c.fovY = q.fov, c.zNear = .15f, c.zFar = 1100;
    s.cam.yaw = atan2f(a0_.x - e0_.x, a0_.z - e0_.z);
    s.r->gfx->beginFrame(c);
    s.step(dt, Input{}, false, inside_);
    const bool ready = inside_ ? !s.arriving() && s.inside() >= 0 : s.stream.settled();
    if (ready && warm_ < 90) {
      if (!warm_) cast(s);
      s.fill = warm_ < 20;
      for (int k = 0; k < 6 && warm_ < 90; ++k, ++warm_) if (!inside_) s.step(1 / 15.f, Input{}, false, true); else ++warm_;
      s.fill = false;
      frame();
    }
    const float least = title && i_ == 0 ? 3.2f : i_ ? .25f : .6f;
    if ((warm_ >= 90 && t_ > least) || t_ > 12) {
      if (warm_ < 90) cast(s), frame();
      phase_ = 1, t_ = 0;
    }
    return true;
  }
  if (t_ == 0) {
    speaker = q.actor >= 0 ? ped_[q.actor] : -1;
    who = q.actor >= 0 ? d.actor[q.actor].who : nullptr, line = q.line, lineNew = q.line != nullptr, hold = q.time;
    if (i_ && !q.place) frame();
  }
  t_ += dt;
  const float len = fmaxf(q.time, hold), k = clampf(t_ / len, 0, 1), e = k * k * (3 - 2 * k) * .4f + k * .6f;
  c.eye = lerp(e0_, e1_, e), c.at = lerp(a0_, a1_, e), c.fovY = q.fov;
  if (!inside_) {
    // Si algo se cruza entre la camara y quien habla, la camara se acerca
    if (q.actor >= 0) c.eye = c.at + (c.eye - c.at) * fmaxf(.45f, s.col.ray(c.at, c.eye, .12f));
    GroundHit g;
    if (s.col.ground(c.eye.x, c.eye.z, c.eye.y + 3, g) && g.mat != GM_WATER) c.eye.y = fmaxf(c.eye.y, g.y + .4f);
  }
  s.cam.yaw = atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z);
  s.step(dt, Input{}, false, true);
  for (int a = 0; a < d.nactor; ++a) {  // quien habla gesticula; los demas escuchan
    if (ped_[a] < 0) continue;
    const Anim base = d.actor[a].anim, now = a == q.actor && base == Anim::Idle ? Anim::Talk : base;
    if (inside_) s.room[ped_[a]].anim = (int8_t)now; else s.crowd.ped[ped_[a]].nside = (int8_t)now;
  }
  const bool cutTo = i_ + 1 < d.ntake && !d.take[i_ + 1].place;  // al siguiente plano del mismo sitio se corta sin fundido
  black_ = fmaxf(i_ && !q.place ? 0 : 1 - t_ / .5f, cutTo ? 0 : (t_ - len + .5f) / .5f);
  if (t_ >= len) {
    who = line = nullptr, speaker = -1;
    if (++i_ >= d.ntake) return finish(s), false;
    t_ = 0, phase_ = cutTo ? 1 : 0;
  }
  return true;
}
void ScenePlayer::overlay(const Hud& h) const {
  const int b = h.h * 26 / 240;
  if (black_ > 0) h.blend(0, 0, h.w, h.h, 0, (int)(clampf(black_, 0, 1) * 32 + .5f));
  h.fill(0, 0, h.w, b, 0), h.fill(0, h.h - b, h.w, b, 0);
}

void MenuView::start(Session& s) {
  t_ = 0;
  s.intro = true, s.cam.forced = true;
  s.weather.frozen = true;
  s.weather.setHour(18.6f), s.weather.setSky(Sky::Clear, 60), s.weather.snap();
}
void MenuView::update(float dt, Session& s) {
  t_ += dt;
  const float a = .10f * sinF(t_ * .05f);
  const V3 at{3420 + 40 * sinF(t_ * .03f), 26, 1640}, eye = at + V3{sinF(a + 2.62f) * 170, 12 + 6 * sinF(t_ * .04f), cosF(a + 2.62f) * 170};
  Camera& c = s.cam.manual;
  c.eye = eye, c.at = at, c.fovY = 48, c.zNear = .3f, c.zFar = 1100;
  s.cam.yaw = atan2f(at.x - eye.x, at.z - eye.z);
  s.step(dt, Input{}, false, true);
}
}  // namespace gp4
