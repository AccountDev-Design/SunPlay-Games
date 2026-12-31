// Las cinematicas de "El precio de crecer". Coordenadas en metros desde el sitio: z hacia la calle y x a la izquierda de la puerta; en una sala, desde su centro.
#include "game/intro/scene.h"
#include <cstring>
#include "game/gameplay/missions.h"
namespace gp4 {
namespace {
constexpr int8_t N = -1;
constexpr float H = -1;
constexpr int auto_(CarKind k, int paint, int model) { return (int)k | paint << 8 | (model + 1) << 16; }
// Plano de alguien que esta en (x, z), desde (dx, dz) a su alrededor
constexpr Take P(int8_t a, float x, float z, float dx, float dz, const char* l, float fov = 30, float t = 3.2f, float y = 1.5f) { return {{x + dx, y + .10f, z + dz}, {x, y, z}, {x + dx * .88f, y + .08f, z + dz * .88f}, {x, y + .02f, z}, t, fov, a, l, nullptr, H, 0}; }
constexpr Take V(V3 e0, V3 a0, V3 e1, V3 a1, float t, float fov, const char* p = nullptr, float h = H) { return {e0, a0, e1, a1, t, fov, N, nullptr, p, h, 0}; }
constexpr Take A(int8_t a, V3 e0, V3 a0, V3 e1, V3 a1, float t, float fov, const char* l, uint8_t m = TM_AUTO) { return {e0, a0, e1, a1, t, fov, a, l, nullptr, H, m}; }

// ---- 0: presentacion: el distrito de punta a punta -------------------------------------------------------------------------------------------
const Take k0[] = {V({-60, 70, 260}, {0, 20, -200}, {-20, 60, 120}, {20, 26, -260}, 5.5f, 50, "#Óvalo de Bayóvar", 6.4f), V({-18, 7, 60}, {4, 10, -40}, {-14, 7, 20}, {4, 11, -60}, 4.4f, 50, "#Estación Santa Rosa", 7.4f), V({26, 2.2f, 24}, {-10, 4, -20}, {16, 2.4f, 14}, {-14, 5, -30}, 4.2f, 48, "#Mercado Municipal Canto Grande", 9.5f),
                   V({30, 40, 120}, {0, 4, 0}, {10, 30, 70}, {0, 3, -20}, 4.2f, 50, "#Parque Zonal Huiracocha", 11), V({60, 20, 90}, {-10, 10, -60}, {44, 17, 50}, {-14, 10, -90}, 4.2f, 50, "#Estación Caja de Agua", 15), V({40, 60, 90}, {-40, 30, -200}, {20, 70, 40}, {-60, 30, -240}, 4.4f, 50, "#Cruz de Motupe alta", 17.6f),
                   V({-8, 3.2f, 16}, {60, 4, 120}, {-6, 3.0f, 12}, {70, 6, 130}, 5.2f, 46, "#Mirador de Huáscar", 18.4f)};
// ---- 1: prologo ------------------------------------------------------------------------------------------------------------------------------
const Actor a1[] = {{"Carmen", .9f, 1.2f, .5f, Anim::Idle}, {"Mateo niño", -.7f, 2.2f, 2.4f, Anim::Idle}};
const Take k1[] = {V({26, 30, 50}, {0, 6, 0}, {14, 18, 30}, {0, 3, 2}, 5.2f, 46), P(0, .9f, 1.2f, -1.9f, 2.1f, "¡Mateo! Baja de ahí, que se te enfría la avena."), P(1, -.7f, 2.2f, 1.7f, 1.5f, "¡Es que estoy viendo pasar a papá!", 32, 3, 1.12f), P(0, .9f, 1.2f, -1.6f, 2.2f, "Tu papá pasa a las seis de la mañana y a las ocho de la noche. Lo demás es otra combi, hijito.", 30, 4)};
// ---- 2: el camino a casa. En el carro de la familia; lo que pasa se ve en la cara de Mateo ------------------------------------------------------
const Actor a2[] = {{"Julio", 0, 0, 0, Anim::Idle, 99, 0, 0}, {"Carmen", 0, 0, 0, Anim::Idle, 99, 0, 1}, {"Mateo niño", 0, 0, 0, Anim::Idle, 99, 0, 2}, {"Lucero niña", 0, 0, 0, Anim::Idle, 99, 0, 3}, {"Cobrador", .9f, 4.6f, PI, Anim::HandsUp, 8, 5, -2}, {"Nico", -1.1f, 5.0f, PI, Anim::Idle, 8, 5, -2}};
const Take k2[] = {A(N, {5, 2.2f, 7}, {0, 1, 0}, {3.4f, 1.8f, 6}, {0, 1, 0}, 5, 44, nullptr), A(0, {.55f, 1.36f, 3.4f}, {.36f, 1.08f, 0}, {.5f, 1.34f, 3.1f}, {.36f, 1.08f, 0}, 3.4f, 34, "Hoy sí alcanzó para el pollo. Y para el helado de alguien."), A(2, {1.9f, 1.32f, -1.0f}, {.40f, 1.0f, -.92f}, {1.75f, 1.30f, -1.0f}, {.40f, 1.0f, -.92f}, 3, 32, "¡De lúcuma!"),
                   A(1, {-.7f, 1.36f, 3.2f}, {-.36f, 1.08f, 0}, {-.6f, 1.34f, 3.0f}, {-.36f, 1.08f, 0}, 3.6f, 34, "Julio... ¿por qué están esos muchachos parados en medio de la pista?"), A(0, {.55f, 1.34f, 3.2f}, {.36f, 1.08f, 0}, {.5f, 1.32f, 3.0f}, {.36f, 1.08f, 0}, 3, 32, "Tranquilos. Nadie se baja. Nadie habla.", TM_AUTO | TM_PARA),
                   A(4, {-2.6f, 1.7f, 1.8f}, {.6f, 1.45f, 4.6f}, {-2.3f, 1.7f, 2.0f}, {.6f, 1.45f, 4.6f}, 3.6f, 36, "Buenas noches, familia. Hoy se colabora con el barrio.", TM_AUTO | TM_PARA), A(0, {2.2f, 1.34f, 1.6f}, {.38f, 1.08f, -.1f}, {2.0f, 1.34f, 1.5f}, {.38f, 1.08f, -.1f}, 4, 32, "Es todo lo que hay. Mis hijos están atrás. Llévate la plata y déjanos pasar.", TM_AUTO | TM_PARA),
                   A(N, {1.9f, 1.24f, -.98f}, {.40f, 1.0f, -.92f}, {1.45f, 1.16f, -.95f}, {.40f, 1.02f, -.92f}, 5.5f, 30, nullptr, TM_AUTO | TM_PARA), A(3, {-1.9f, 1.24f, -.98f}, {-.36f, .95f, -.92f}, {-1.75f, 1.22f, -.98f}, {-.36f, .95f, -.92f}, 3, 30, "Mamá, ¿por qué papá está temblando?", TM_AUTO | TM_PARA),
                   A(1, {-.7f, 1.36f, 3.2f}, {-.36f, 1.08f, 0}, {-.6f, 1.34f, 3.0f}, {-.36f, 1.08f, 0}, 3.4f, 32, "Porque tiene frío, mi amor. Ya nos vamos. Ya pasó."), A(N, {1.8f, 1.22f, -.98f}, {.40f, 1.0f, -.92f}, {1.30f, 1.12f, -.94f}, {.40f, 1.02f, -.92f}, 6, 27, nullptr)};
// ---- 3: nuevos recuerdos -----------------------------------------------------------------------------------------------------------------------
const Actor a3[] = {{"Julio", .5f, .6f, .9f, Anim::Idle}, {"Mateo niño", -.4f, 1.1f, .7f, Anim::Idle}, {"Lucero niña", 1.3f, 1.2f, .6f, Anim::Wave}};
const Take k3[] = {V({-6, 3, -6}, {40, 6, 70}, {-4.5f, 2.6f, -4.6f}, {50, 10, 80}, 5, 48), P(0, .5f, .6f, 1.5f, 2.1f, "Quietos los dos. Esta foto la van a mirar cuando sean viejos.", 32), P(1, -.4f, 1.1f, 1.1f, 1.7f, "Papá... ¿tú también tenías miedo?", 28, 3.4f, 1.12f), P(0, .5f, .6f, -1.3f, 2.0f, "Muchísimo. Pero ustedes estaban atrás.", 30, 3.6f),
                   V({3, 2, 6}, {0, 1.2f, 1}, {14, 16, 30}, {0, 2, 0}, 6, 44), V({-40, 40, 80}, {0, 10, 0}, {-60, 60, 120}, {0, 10, 0}, 4, 46, "#Losa del barrio", 17.8f)};
// ---- 4: capitulo 1 ------------------------------------------------------------------------------------------------------------------------------
const Actor a4[] = {{"Mateo joven", -.6f, .4f, .6f, Anim::Idle}, {"Chato joven", 1.0f, .7f, -.7f, Anim::Idle}};
const Take k4[] = {V({30, 22, 44}, {0, 2, 0}, {18, 12, 28}, {0, 1.5f, 0}, 5.2f, 46), P(1, 1.0f, .7f, -1.9f, 1.8f, "¿Sabes cuántos años llevamos en esta losa, mano?"), P(0, -.6f, .4f, 1.8f, 1.7f, "Los mismos que lleva sin arcos."), P(1, 1.0f, .7f, -1.6f, 1.9f, "Un día la arreglamos nosotros. Con luz y todo. Acuérdate.", 28, 3.6f)};
// ---- 5: nuevas amistades -------------------------------------------------------------------------------------------------------------------------
const Actor a5[] = {{"Kike", .3f, 1.6f, .2f, Anim::Idle}, {"Mateo joven", 2.4f, 3.6f, -2.5f, Anim::Idle}, {"Chato joven", 3.2f, 3.0f, -2.2f, Anim::Idle}};
const Take k5[] = {V({12, 5, 14}, {0, 1.6f, 1}, {8, 3, 10}, {0, 1.6f, 1.4f}, 4.4f, 44), P(0, .3f, 1.6f, 1.3f, 1.9f, "Ese de ahí camina como si el barrio le debiera algo. Me cae bien."), P(2, 3.2f, 3.0f, -1.9f, 1.3f, "No mires. Sigue caminando.", 30, 2.8f), P(1, 2.4f, 3.6f, -1.7f, -1.6f, "¿Por qué? Solo está saludando.", 28, 3)};
// ---- 6: distanciamiento ------------------------------------------------------------------------------------------------------------------------
const Actor a6[] = {{"Julio", 1.2f, 2.6f, -1.2f, Anim::Idle}, {"Mateo joven", -1.4f, 3.2f, 1.5f, Anim::Idle}, {"Lucero niña", 3.4f, .8f, -.7f, Anim::Idle}};
const Take k6[] = {V({-4.0f, 2.0f, 4.0f}, {2.0f, 1.0f, 1.6f}, {-3.4f, 1.9f, 3.8f}, {2.0f, 1.0f, 1.6f}, 4.4f, 54), P(0, 1.2f, 2.6f, -1.7f, 1.0f, "Tu hermana sopló las velas mirando la puerta.", 32, 3.4f), P(1, -1.4f, 3.2f, 1.7f, .5f, "Tú tampoco estabas nunca. ¿O ya te olvidaste?", 32, 3.4f), P(0, 1.2f, 2.6f, -1.5f, 1.1f, "Yo faltaba por traer pan. ¿Tú por qué faltas, Mateo?", 28, 3.8f), P(2, 3.4f, .8f, -1.6f, 1.4f, "Te guardé un pedazo. Ya no lo quieres, ¿no?", 30, 4, .95f)};
// ---- 7: capitulo 2 -------------------------------------------------------------------------------------------------------------------------------
const Actor a7[] = {{"Carmen", .8f, 1.4f, .4f, Anim::Idle}, {"Mateo", -.8f, 2.0f, 1.9f, Anim::Idle}};
const Take k7[] = {V({-24, 24, 44}, {0, 5, 0}, {-14, 14, 28}, {0, 3, 2}, 5.2f, 46), P(0, .8f, 1.4f, -1.8f, 1.9f, "Diecinueve años, Mateo. A tu edad yo ya vendía en la esquina con tu hermana en la espalda."), P(1, -.8f, 2.0f, 1.7f, 1.4f, "Ya sé, ma. Ya sé."), P(0, .8f, 1.4f, -1.5f, 2.0f, "Todos dicen ya sé. Es la frase más cara que existe.", 28, 3.6f)};
// ---- 8: dinero facil -----------------------------------------------------------------------------------------------------------------------------
const Actor a8[] = {{"Kike", .4f, 3.0f, .3f, Anim::Phone}, {"Mateo", -1.6f, 4.2f, 2.2f, Anim::Idle}};
const Take k8[] = {V({14, 5, 20}, {0, 2, 0}, {9, 3, 14}, {0, 1.6f, 2}, 4.6f, 44), P(0, .4f, 3.0f, -1.7f, 1.8f, "¡El hijo de Julio! Mira cómo creciste. ¿Y la chamba?"), P(1, -1.6f, 4.2f, 1.8f, .9f, "No hay chamba. Hay colas para pedir chamba."), P(0, .4f, 3.0f, -1.5f, 1.9f, "Entonces deja de hacer cola, causa.", 28, 3.2f)};
// ---- 9: una amistad rota -------------------------------------------------------------------------------------------------------------------------
const Actor a9[] = {{"Chato", .9f, .6f, -.6f, Anim::Idle}, {"Mateo", -.8f, .4f, .9f, Anim::Idle}};
const Take k9[] = {V({-14, 4, 20}, {0, 1.4f, 0}, {-9, 2.6f, 13}, {0, 1.4f, 0}, 4.6f, 42), P(0, .9f, .6f, -1.8f, 1.8f, "Ya no te veo en la losa. Te veo en carros que no son tuyos."), P(1, -.8f, .4f, 1.8f, 1.6f, "¿Ahora me cuentas los carros?"), P(0, .9f, .6f, -1.5f, 1.9f, "Te cuento porque un día van a dejar de pasar.", 28, 3.6f)};
// ---- 10: el punto de quiebre ---------------------------------------------------------------------------------------------------------------------
const Actor a10[] = {{"Doña Julia", -1.0f, -1.6f, .3f, Anim::Idle}, {"Mateo", -.6f, 1.4f, PI, Anim::Idle}};
const Take k10[] = {V({2.8f, 2.0f, 3.2f}, {-.8f, 1.1f, -1}, {2.2f, 1.8f, 2.6f}, {-.8f, 1.1f, -1}, 4.6f, 50), P(0, -1.0f, -1.6f, 1.2f, 1.8f, "¿Mateíto? A esta hora ya cerré, hijo. ¿Necesitas algo para tu mamá?", 32, 4, 1.36f), P(1, -.6f, 1.4f, 1.0f, -1.8f, "Doña Julia... váyase por atrás. Por favor. Váyase ahora.", 28, 4), P(0, -1.0f, -1.6f, 1.0f, 1.7f, "Ay, Mateo. Tú no. Cualquiera menos tú.", 26, 4.4f, 1.36f), P(N, -.6f, 1.4f, .8f, -1.5f, nullptr, 24, 4)};
// ---- 11: capitulo 3 ------------------------------------------------------------------------------------------------------------------------------
const Actor a11[] = {{"Mateo", .2f, 1.8f, .5f, Anim::Phone}};
const Take k11[] = {V({10, 40, 60}, {0, 8, -10}, {4, 26, 40}, {0, 4, 0}, 5.2f, 46), P(N, .2f, 1.8f, 1.7f, 2.2f, nullptr, 34, 3.6f), P(0, .2f, 1.8f, -1.4f, 1.9f, "¿Aló? ...¿Quién te dio este número?", 28, 3.4f)};
// ---- 12: el ultimo encuentro ---------------------------------------------------------------------------------------------------------------------
const Actor a12[] = {{"Kike", .9f, .6f, -.9f, Anim::Idle}, {"Mateo", -1.0f, .9f, 1.2f, Anim::Idle}};
const Take k12[] = {V({-9, 4, -9}, {30, 4, 60}, {-7, 3.4f, -7}, {40, 8, 70}, 5, 46), P(0, .9f, .6f, -1.8f, 1.6f, "Mira qué bonito. Todo esto y nadie nos dio nada."), P(1, -1.0f, .9f, 1.8f, 1.4f, "A Doña Julia tampoco. Y ella nunca le quitó nada a nadie."), P(0, .9f, .6f, -1.5f, 1.7f, "Tú subiste al furgón. Tú entraste a la bodega. ¿A quién crees que van a buscar primero?", 28, 4.2f), P(1, -1.0f, .9f, 1.6f, 1.3f, "A mí. Y está bien.", 24, 4)};
// ---- 13: la investigacion ------------------------------------------------------------------------------------------------------------------------
const Actor a13[] = {{"Capitana Medina", .6f, -.6f, .4f, Anim::Idle}, {"Rojas", -1.2f, .2f, 1.4f, Anim::Idle}};
const Take k13[] = {V({3.4f, 2.0f, 3.4f}, {-.4f, 1.2f, -.4f}, {2.8f, 1.9f, 2.9f}, {-.4f, 1.2f, -.4f}, 4.4f, 52), P(0, .6f, -.6f, -1.3f, 1.9f, "Un furgón, un carro gris, tres negocios que pagan por miedo. Y en todos, el mismo muchacho a veinte metros.", 32, 5), P(1, -1.2f, .2f, 1.7f, 1.1f, "Lo conozco, capitana. Lo tuve sentado aquí a los dieciséis. Le dije que quería que fuera la única vez.", 32, 4.6f), P(0, .6f, -.6f, -1.1f, 1.8f, "No siempre alcanza con decirlo, Rojas. Prepara la orden. Y que sea sin gritos: hay familia.", 28, 4.8f)};
// ---- 14: el dia de la detencion ------------------------------------------------------------------------------------------------------------------
const Actor a14[] = {{"Mateo", .1f, 2.4f, .1f, Anim::HandsUp, 99, 1}, {"Rojas", 1.5f, 4.2f, -2.7f, Anim::Idle, 99, 1}, {"Capitana Medina", -1.4f, 4.6f, 2.8f, Anim::Idle, 99, 1}, {"Carmen", 1.0f, .9f, .2f, Anim::Idle, 99, 1}, {"Julio", -.9f, 1.0f, .1f, Anim::Idle, 99, 1}};
const Take k14[] = {V({30, 26, 40}, {0, 4, 0}, {18, 16, 28}, {0, 3, 2}, 5.4f, 46), V({-6, 1.6f, 8}, {0, 1.4f, 2}, {-4.4f, 1.6f, 6.6f}, {0, 1.4f, 2.4f}, 4, 42), P(2, -1.4f, 4.6f, 1.0f, -2.0f, "Mateo Salazar. Policía Nacional. Tenemos una orden. Despacio, por favor.", 34, 4.2f), P(0, .1f, 2.4f, .8f, 1.9f, "Estoy aquí. No voy a correr. Mi mamá está adentro, no la asusten.", 28, 4.4f),
                    P(3, 1.0f, .9f, -1.2f, 2.0f, "¡Es mi hijo! ¡Es mi hijo!", 30, 3.6f, 1.42f), P(4, -.9f, 1.0f, 1.3f, 1.9f, "Déjalo, Carmen. Está haciendo lo correcto. Por primera vez en mucho tiempo.", 28, 5), P(1, 1.5f, 4.2f, -1.6f, -1.5f, "Te dije que quería verte una sola vez, muchacho.", 30, 3.8f), P(N, .1f, 2.4f, .5f, 1.5f, nullptr, 22, 5)};
// ---- 15: la comisaria: la patrulla cruza el barrio que despierta ---------------------------------------------------------------------------------
const Actor a15[] = {{"Rojas", 0, 0, 0, Anim::Idle, 99, 0, 0}, {"Capitana Medina", 0, 0, 0, Anim::Idle, 99, 0, 1}, {"Mateo", 0, 0, 0, Anim::Idle, 99, 0, 2}};
const Take k15[] = {A(N, {6, 3, 9}, {0, 1, 0}, {4.4f, 2.2f, 7}, {0, 1, 0}, 5, 44, nullptr), A(N, {2.1f, 1.40f, -.75f}, {.40f, 1.30f, -.72f}, {1.8f, 1.38f, -.75f}, {.40f, 1.32f, -.72f}, 5, 30, nullptr), A(2, {2.0f, 1.40f, -.75f}, {.40f, 1.32f, -.72f}, {1.7f, 1.38f, -.75f}, {.40f, 1.32f, -.72f}, 4.4f, 28, "Pasamos por la losa. Alguien le había puesto arcos."), V({14, 6, 20}, {0, 3, 0}, {10, 4, 14}, {0, 2.6f, 0}, 5.5f, 44, "Comisaría Bayóvar", 7.4f)};
// ---- 16: capitulo 4 ------------------------------------------------------------------------------------------------------------------------------
const Actor a16[] = {{"Mateo", .4f, 4.4f, PI, Anim::Idle}, {"Nico", -1.2f, .8f, .5f, Anim::Idle}, {"Profesor Ramírez", -5.0f, -1.6f, .8f, Anim::Idle}};
const Take k16[] = {V({5.6f, 2.6f, 4.8f}, {-4, 1, -2}, {4.6f, 2.3f, 4.2f}, {-4, 1, -2}, 5.4f, 56), P(N, .4f, 4.4f, .6f, -2.0f, nullptr, 32, 4), P(1, -1.2f, .8f, 1.3f, 1.8f, "Otro que mira el suelo. Levanta la cabeza, chibolo. El suelo ya lo limpiamos.", 32, 4.2f)};
// ---- 17: una visita familiar ---------------------------------------------------------------------------------------------------------------------
const Actor a17[] = {{"Carmen", 4.6f, 3.2f, PI, Anim::Idle}, {"Mateo", 4.6f, 1.1f, 0, Anim::Idle}, {"Julio", 5.6f, 3.5f, 3.4f, Anim::Idle}};
const Take k17[] = {V({1.0f, 2.0f, 4.6f}, {5, 1, 2}, {1.6f, 1.8f, 4.0f}, {5, 1.1f, 2}, 4.6f, 50), P(0, 4.6f, 3.2f, -1.3f, -1.6f, "Te traje la chompa azul. Me la revisaron tres veces, como si una chompa fuera a escaparse.", 32, 4.6f, 1.42f), P(1, 4.6f, 1.1f, -1.2f, 1.7f, "No tenías que venir hasta acá, ma. Son tres horas.", 30, 3.6f), P(0, 4.6f, 3.2f, -1.1f, -1.6f, "Tres horas esperé también para que nacieras. ¿Y me quejé?", 28, 4.4f, 1.42f), P(2, 5.6f, 3.5f, -1.9f, -1.0f, "Yo iba a quedarme en la puerta. Pero la puerta está más lejos que tú.", 30, 4.6f), P(1, 4.6f, 1.1f, -.9f, 1.6f, "Papá. Gracias por pararte al lado mío.", 24, 4.4f)};
// ---- 18: una oportunidad -------------------------------------------------------------------------------------------------------------------------
const Actor a18[] = {{"Doctora Paredes", -.2f, -.4f, .4f, Anim::Idle}, {"Mateo", 1.4f, 1.0f, -2.2f, Anim::Idle}};
const Take k18[] = {V({-3.6f, 2.0f, 2.8f}, {.6f, 1.2f, 0}, {-3.0f, 1.9f, 2.4f}, {.6f, 1.2f, 0}, 4.2f, 50), P(0, -.2f, -.4f, 1.3f, 1.8f, "Mateo, soy la doctora Paredes. Llevo casos que otros ya archivaron. El tuyo tiene una carta que me hizo leerlo dos veces."), P(1, 1.4f, 1.0f, -1.6f, -1.2f, "Esa carta no era para el juez, doctora. Era para una bodega.", 30, 4), P(0, -.2f, -.4f, 1.1f, 1.8f, "Por eso mismo sirve.", 26, 3.4f)};
// ---- 19: el ultimo dia ---------------------------------------------------------------------------------------------------------------------------
const Actor a19[] = {{"Mateo", 0, 1.6f, .2f, Anim::Idle, 99, 1}};
const Take k19[] = {V({-50, 30, 60}, {40, 10, -20}, {-30, 22, 40}, {40, 8, -20}, 5.4f, 46, "#Puente nuevo", 8.2f), V({-3, 1.7f, 6}, {0, 1.5f, 1.6f}, {-2.2f, 1.7f, 5}, {0, 1.5f, 1.6f}, 4.4f, 38, "#Estación Caja de Agua", 8.6f), P(0, 0, 1.6f, 1.6f, 2.0f, "Cinco años. Y lo primero que huelo es pan.", 30, 4), V({2, 2, 8}, {0, 3, 0}, {6, 9, 20}, {0, 6, 0}, 5, 46)};
// ---- 20: volver a casa ---------------------------------------------------------------------------------------------------------------------------
const Actor a20[] = {{"Carmen", .6f, 1.3f, .2f, Anim::Idle}, {"Mateo", -.3f, 3.4f, 2.9f, Anim::Idle}, {"Lucero", 1.7f, 3.0f, -2.6f, Anim::Idle}, {"Julio", -.8f, 1.0f, .2f, Anim::Idle}};
const Take k20[] = {V({14, 8, 20}, {0, 2.4f, 0}, {9, 5, 14}, {0, 2, 1.6f}, 4.8f, 44), P(0, .6f, 1.3f, -1.4f, 2.0f, "Estás flaco. ¿No te daban de comer? Ven. Ven, que te toco para creérmelo.", 32, 4.6f, 1.42f), P(1, -.3f, 3.4f, 1.3f, -1.6f, "Ma, estoy en la puerta y no sé si tocar o entrar.", 28, 4), P(3, -.8f, 1.0f, 1.4f, 1.9f, "En esta casa no se toca. Pasa, hijo. La luz está prendida.", 28, 5)};
// ---- 21: capitulo 6 ------------------------------------------------------------------------------------------------------------------------------
const Actor a21[] = {{"Don Hilario", .8f, 2.2f, .2f, Anim::Use}, {"Mateo", -1.2f, 4.4f, 2.5f, Anim::Idle}};
const Take k21[] = {V({16, 9, 26}, {0, 3, 0}, {10, 5, 17}, {0, 2, 1}, 5.2f, 46), P(1, -1.2f, 4.4f, 1.6f, -1.6f, "Una puerta más. Si esta también se cierra, mañana hay otra."), P(0, .8f, 2.2f, -1.6f, 1.9f, "¿Vas a entrar o vas a vigilarme el portón, muchacho?", 30, 3.6f)};
// ---- 22: una tarde tranquila ---------------------------------------------------------------------------------------------------------------------
const Actor a22[] = {{"Valeria", .7f, .5f, -.7f, Anim::Idle}, {"Mateo", -.7f, .7f, .9f, Anim::Idle}};
const Take k22[] = {V({24, 12, 36}, {0, 2, 0}, {14, 6, 22}, {0, 1.6f, 0}, 5, 44), P(0, .7f, .5f, -1.7f, 1.8f, "¿Sabes qué es lo raro? Que nadie habla de algo que no sea tu pasado. ¿Qué te gusta ahora?"), P(1, -.7f, .7f, 1.6f, 1.6f, "El olor de la madera recién lijada. Que me digan buenos días. El silencio de las cinco de la mañana.", 30, 5), P(0, .7f, .5f, -1.4f, 1.9f, "A mí las cinco me parecen un castigo. Pero lo demás te lo acepto.", 28, 4.2f)};
// ---- 23: capitulo 7 ------------------------------------------------------------------------------------------------------------------------------
const Actor a23[] = {{"Mateo", .2f, 1.7f, .4f, Anim::Phone, 99, 1}};
const Take k23[] = {V({-12, 40, 50}, {0, 6, 0}, {-6, 26, 34}, {0, 3, 0}, 5.2f, 46), P(N, .2f, 1.7f, 1.8f, 2.0f, nullptr, 34, 3.4f), P(0, .2f, 1.7f, -1.4f, 1.8f, "Número desconocido. A esta hora solo llama lo que uno ya enterró.", 28, 4)};
// ---- 24: una reunion incomoda --------------------------------------------------------------------------------------------------------------------
const Actor a24[] = {{"Kike", .7f, 1.5f, .1f, Anim::Idle}, {"Mateo", -.8f, 3.4f, 2.4f, Anim::Idle}};
const Take k24[] = {V({12, 5, 16}, {0, 2, 0}, {8, 3, 11}, {0, 1.7f, 1}, 4.4f, 44), P(0, .7f, 1.5f, -1.4f, 1.9f, "Ocho años, causa. Estás más viejo. Yo también, pero a mí se me nota menos."), P(1, -.8f, 3.4f, 1.6f, -1.3f, "Vine porque nombraste a mi hermana. No por ti.", 28, 3.6f)};
// ---- 25: una conversacion familiar ---------------------------------------------------------------------------------------------------------------
const Actor a25[] = {{"Julio", 1.0f, 2.8f, -1.3f, Anim::Idle}, {"Mateo", -1.2f, 3.0f, 1.5f, Anim::Idle}};
const Take k25[] = {V({-4.0f, 2.0f, 3.8f}, {2, 1, 1.8f}, {-3.4f, 1.9f, 3.6f}, {2, 1, 1.8f}, 4.6f, 54), P(0, 1.0f, 2.8f, -1.6f, 1.0f, "Te contaron que volvieron a cobrar en la ruta. A mí también, hace treinta años. Pagué y me callé.", 32, 4.8f), P(1, -1.2f, 3.0f, 1.6f, .8f, "Nos estabas cuidando, papá. Yo iba atrás. Me acuerdo.", 30, 4.2f), P(0, 1.0f, 2.8f, -1.4f, 1.1f, "Cuidar también es enseñar a no agachar la cabeza. Eso no te lo enseñé. Perdóname.", 28, 4.8f),
                    P(1, -1.2f, 3.0f, 1.4f, .9f, "Mañana voy a declarar. ¿Vienes?", 26, 3.6f), P(0, 1.0f, 2.8f, -1.2f, 1.1f, "Me pongo la camisa buena.", 24, 4.4f)};
// ---- 26: cerrar una etapa ------------------------------------------------------------------------------------------------------------------------
const Actor a26[] = {{"Doña Julia", .5f, 1.3f, .2f, Anim::Idle}, {"Mateo", -.5f, 3.2f, 2.8f, Anim::Idle}};
const Take k26[] = {V({9, 4, 13}, {0, 1.8f, 0}, {6, 2.6f, 9}, {0, 1.6f, 1}, 4.6f, 44), P(1, -.5f, 3.2f, 1.4f, -1.5f, "Doña Julia. No vengo a pedirle nada. Vengo a decírselo en persona, porque una carta se puede doblar.", 30, 4.8f), P(0, .5f, 1.3f, -1.4f, 1.9f, "La leí tantas veces que se le borraron las esquinas. Te tuve miedo, Mateo. A ti, que te vi aprender a caminar.", 30, 5.4f, 1.36f), P(1, -.5f, 3.2f, 1.2f, -1.5f, "Lo sé. Y no se lo puedo quitar. Pero puedo barrerle la vereda todos los domingos, si me deja.", 28, 5),
                    P(0, .5f, 1.3f, -1.2f, 1.9f, "Ocho panes, ¿no? ...Toma. La yapa. Esta vez sí dile a tu mamá.", 26, 5.4f, 1.36f)};
// ---- 27: capitulo 8 ------------------------------------------------------------------------------------------------------------------------------
const Actor a27[] = {{"Don Hilario", .7f, 2.4f, .1f, Anim::Idle}, {"Mateo", -.9f, 3.0f, 1.2f, Anim::Use}};
const Take k27[] = {V({-20, 10, 28}, {0, 3, 0}, {-12, 6, 18}, {0, 2, 1}, 5.2f, 46), P(0, .7f, 2.4f, -1.6f, 1.9f, "Suelta esa llave un momento. Ven, que te quiero enseñar un papel."), P(1, -.9f, 3.0f, 1.6f, 1.6f, "Los papeles me dan más miedo que los motores, Don Hilario.", 28, 3.8f)};
// ---- 28: una celebracion familiar -----------------------------------------------------------------------------------------------------------------
const Actor a28[] = {{"Lucero", 1.2f, 3.2f, -1.2f, Anim::Idle}, {"Mateo", -.6f, 3.0f, 1.3f, Anim::Idle}, {"Carmen", 3.4f, 2.6f, -1.5f, Anim::Idle}, {"Julio", 2.4f, .4f, -.4f, Anim::Idle}, {"Chato", -2.2f, 1.4f, 1.1f, Anim::Wave}, {"Valeria", -1.6f, .6f, .9f, Anim::Idle}};
const Take k28[] = {V({-4.2f, 2.1f, 4.0f}, {2, 1.1f, 1.6f}, {-3.2f, 1.9f, 3.7f}, {2, 1.1f, 1.6f}, 4.6f, 56), P(0, 1.2f, 3.2f, -1.7f, .8f, "¿Quién dijo? ¿Quién fue el que...? Mateo. ¡Dijiste que tenías mucho trabajo!", 32, 4.4f, 1.42f), P(1, -.6f, 3.0f, 1.6f, .8f, "Te lo debía desde los dieciséis. Con intereses: esta es de tres leches.", 30, 4.2f), P(2, 3.4f, 2.6f, -1.6f, 1.2f, "Todos en la mesa. Todos. Hace años que no contaba hasta seis.", 28, 4.6f, 1.42f), P(3, 2.4f, .4f, -1.3f, 1.6f, "Apaguen la luz para las velas. Un ratito nomás.", 28, 4.2f), V({-3.6f, 1.7f, 3.2f}, {1.6f, 1.1f, 2.2f}, {-2.2f, 1.6f, 2.9f}, {1.6f, 1.1f, 2.2f}, 5, 44)};
// ---- 29: capitulo final ---------------------------------------------------------------------------------------------------------------------------
const Actor a29[] = {{"Mateo", .1f, 1.6f, .3f, Anim::Idle, 99, 2}};
const Take k29[] = {V({-30, 60, 120}, {0, 16, -60}, {-10, 46, 80}, {0, 10, -60}, 5.4f, 48, "#Estación San Carlos", 6.0f), V({20, 3, 18}, {-10, 3, -14}, {14, 2.6f, 13}, {-12, 3, -16}, 4.4f, 46, "#Mercado San Carlos", 6.3f), P(N, .1f, 1.6f, 1.6f, 2.1f, nullptr, 34, 4), P(0, .1f, 1.6f, -1.4f, 1.9f, "Seis y diez. Llave, billetera, buzo limpio. Y nadie me está buscando.", 28, 4.4f)};
// ---- 30: el lugar de siempre ----------------------------------------------------------------------------------------------------------------------
const Actor a30[] = {{"Chato", .9f, .6f, -.6f, Anim::Idle}, {"Mateo", -.8f, .5f, .8f, Anim::Idle}, {"Mateo niño", 5.0f, -3.2f, .8f, Anim::Wave}, {"Chato niño", 6.4f, -2.4f, -.9f, Anim::Idle}};
const Take k30[] = {V({22, 12, 32}, {0, 2, 0}, {13, 6, 20}, {0, 1.5f, 0}, 5, 44), P(0, .9f, .6f, -1.8f, 1.8f, "Arcos, luz y malla nueva. ¿Te acuerdas de que dije que un día la arreglábamos nosotros?"), P(1, -.8f, .5f, 1.8f, 1.6f, "Dije que no tenía plata. Y ahora puse la mitad. Estafador.", 30, 4), V({1.6f, 1.6f, 4.0f}, {5.6f, 1, -3}, {2.0f, 1.5f, 3.2f}, {5.6f, 1, -3}, 4.4f, 40), P(0, .9f, .6f, -1.5f, 1.9f, "Mira a esos dos. Uno tapa y el otro habla. Me suenan.", 28, 4), P(1, -.8f, .5f, 1.5f, 1.7f, "Ojalá lleguen a casa antes de que se enfríe el pan.", 24, 5)};
// ---- 31: la normalidad ----------------------------------------------------------------------------------------------------------------------------
const Actor a31[] = {{"Mateo", .3f, 2.2f, .6f, Anim::Idle}, {"Doña Julia", 1.6f, 1.2f, -.2f, Anim::Idle}, {"Vecina", -1.8f, 3.0f, 1.9f, Anim::Idle}, {"Carmen", -2.6f, 2.2f, 1.2f, Anim::Idle}, {"Beto", 3.4f, 3.2f, -1.7f, Anim::Phone}};
const Take k31[] = {V({7, 2.2f, 9}, {0, 1.6f, 1}, {4.8f, 1.9f, 7}, {0, 1.6f, 1.6f}, 5, 42), P(1, 1.6f, 1.2f, -1.5f, 1.9f, "¿Ocho panes, Mateo?", 30, 3, 1.36f), P(0, .3f, 2.2f, 1.5f, 1.8f, "Ocho, Doña Julia. Como siempre.", 28, 3.6f), P(3, -2.6f, 2.2f, 1.6f, 1.7f, "Mira a los dos lados antes de cruzar, hijito.", 30, 3.8f, 1.42f), P(0, .3f, 2.2f, 1.2f, 1.9f, "Sí, ma.", 24, 4.4f), {{2.6f, 2.0f, 7}, {.3f, 1.5f, 2}, {30, 70, 110}, {0, 6, -20}, 13, 46, N, nullptr, nullptr, H, 0}};
#define TODO(a) a, (int)(sizeof a / sizeof *a)
}  // namespace
const SceneDef kScene[] = {
    {"#Óvalo de Bayóvar", false, 6.4f, Sky::Clear, nullptr, nullptr, nullptr, 0, TODO(k0), Track::Intro},
    {"Casa de los Salazar", false, 7.2f, Sky::Clear, "PRÓLOGO", "Los primeros recuerdos", TODO(a1), TODO(k1), Track::None},
    {"#Mercado La Unión", false, 19.2f, Sky::Clear, nullptr, "El camino a casa", TODO(a2), TODO(k2), Track::Tension, "Casa de los Salazar", auto_(CarKind::Sedan, 9, 93)},
    {"#Mirador de Huáscar", false, 17.4f, Sky::Clear, nullptr, "Nuevos recuerdos", TODO(a3), TODO(k3), Track::Intro},
    {"#Losa del barrio", false, 16.4f, Sky::Clear, "CAPÍTULO 1", "Crecer entre problemas", TODO(a4), TODO(k4), Track::None},
    {"Paradero Los Halcones", false, 17.2f, Sky::Cloudy, nullptr, nullptr, TODO(a5), TODO(k5), Track::None},
    {"Casa de los Salazar", true, 21, Sky::Clear, nullptr, "Distanciamiento", TODO(a6), TODO(k6), Track::Tension},
    {"Casa de los Salazar", false, 7.6f, Sky::Cloudy, "CAPÍTULO 2", "Malas decisiones", TODO(a7), TODO(k7), Track::None},
    {"Grifo Bayóvar", false, 18.6f, Sky::Clear, nullptr, "Dinero fácil", TODO(a8), TODO(k8), Track::Tension},
    {"#Losa del barrio", false, 17.8f, Sky::Cloudy, nullptr, "Una amistad rota", TODO(a9), TODO(k9), Track::None},
    {"Bodega Doña Julia", true, 21, Sky::Clear, nullptr, "El punto de quiebre", TODO(a10), TODO(k10), Track::Tension},
    {"Casa de los Salazar", false, 6.6f, Sky::Cloudy, "CAPÍTULO 3", "El día que todo cambió", TODO(a11), TODO(k11), Track::Tension},
    {"#Mirador de Huáscar", false, 18.3f, Sky::Cloudy, nullptr, "El último encuentro", TODO(a12), TODO(k12), Track::Tension},
    {"Comisaría Bayóvar", true, 10, Sky::Clear, nullptr, "La investigación", TODO(a13), TODO(k13), Track::None},
    {"Casa de los Salazar", false, 6.1f, Sky::Cloudy, nullptr, "El día de la detención", TODO(a14), TODO(k14), Track::Tension},
    {"Casa de los Salazar", false, 6.6f, Sky::Cloudy, nullptr, nullptr, TODO(a15), TODO(k15), Track::Tension, "Comisaría Bayóvar", auto_(CarKind::Police, 0, 1974)},
    {"Centro de reinserción", true, 9, Sky::Clear, "CAPÍTULO 4", "Detrás de las puertas", TODO(a16), TODO(k16), Track::None},
    {"Centro de reinserción", true, 11, Sky::Clear, nullptr, "Una visita familiar", TODO(a17), TODO(k17), Track::None},
    {"Estudio Jurídico Paredes", true, 10, Sky::Clear, nullptr, "Una oportunidad", TODO(a18), TODO(k18), Track::None},
    {"#Puente nuevo", false, 8.2f, Sky::Clear, nullptr, "El último día", TODO(a19), TODO(k19), Track::Intro},
    {"Casa de los Salazar", false, 12, Sky::Clear, "CAPÍTULO 5", "Una segunda oportunidad", TODO(a20), TODO(k20), Track::Intro},
    {"Taller Hermanos Quispe", false, 8, Sky::Clear, "CAPÍTULO 6", "Empezar desde cero", TODO(a21), TODO(k21), Track::None},
    {"#Parque Zonal Huiracocha", false, 17.2f, Sky::Clear, nullptr, "Una tarde tranquila", TODO(a22), TODO(k22), Track::Intro},
    {"Cuarto de Mateo", false, 22.4f, Sky::Rain, "CAPÍTULO 7", "La vida que quedó atrás", TODO(a23), TODO(k23), Track::Tension},
    {"Cevichería El Puerto", false, 13, Sky::Clear, nullptr, "Una reunión incómoda", TODO(a24), TODO(k24), Track::Tension},
    {"Casa de los Salazar", true, 20.4f, Sky::Clear, nullptr, "Una conversación familiar", TODO(a25), TODO(k25), Track::None},
    {"Bodega Doña Julia", false, 10.6f, Sky::Clear, nullptr, "Cerrar una etapa", TODO(a26), TODO(k26), Track::Intro},
    {"Taller Hermanos Quispe", false, 9, Sky::Clear, "CAPÍTULO 8", "Vivir de nuevo", TODO(a27), TODO(k27), Track::None},
    {"Casa de los Salazar", true, 19.2f, Sky::Clear, nullptr, "Una celebración familiar", TODO(a28), TODO(k28), Track::Intro},
    {"Cuarto de Mateo", false, 6.2f, Sky::Clear, "CAPÍTULO FINAL", "La normalidad", TODO(a29), TODO(k29), Track::Intro},
    {"#Losa del barrio", false, 17.4f, Sky::Clear, nullptr, "El lugar de siempre", TODO(a30), TODO(k30), Track::None},
    {"Bodega Doña Julia", false, 17.6f, Sky::Clear, nullptr, "La normalidad", TODO(a31), TODO(k31), Track::Intro, nullptr, 0, "GTA: SAN JUAN DE LURIGANCHO STORIES", "El pasado forma parte de tu historia, pero no tiene por qué decidir tu futuro."}};
const int kScenes = (int)(sizeof kScene / sizeof kScene[0]);
static_assert(sizeof kScene / sizeof kScene[0] <= 32, "las vistas se guardan en 32 bits");
const char* sceneName(int i) {
  static const char* const N2[] = {"Presentación", "Los primeros recuerdos", "El camino a casa", "Nuevos recuerdos", "Crecer entre problemas", "Nuevas amistades", "Distanciamiento", "Malas decisiones", "Dinero fácil", "Una amistad rota", "El punto de quiebre", "El día que todo cambió", "El último encuentro", "La investigación", "El día de la detención", "Rumbo a la comisaría",
                                   "Detrás de las puertas", "Una visita familiar", "Una oportunidad", "El último día", "Volver a casa", "Empezar desde cero", "Una tarde tranquila", "La vida que quedó atrás", "Una reunión incómoda", "Una conversación familiar", "Cerrar una etapa", "Vivir de nuevo", "Una celebración familiar", "Un nuevo día", "El lugar de siempre", "La normalidad"};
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
  estaba_ = s.inside(), car_ = -1, cierre = cierre2 = nullptr, cierreT = -1;
  home_ = s.player.state == PState::Drive ? s.cars.door(s.player.car()) : s.where(), homeYaw_ = s.player.heading();
  hourWas_ = s.weather.hour(), skyWas_ = s.weather.sky();
  inside_ = d.indoor;
  place(s, d.place);
  if (inside_) s.go(Session::Go::Enter, s.world->poiNamed(d.place)), s.heroHidden = true;
  s.crowd.sceneOnly = true;
}
void ScenePlayer::auto_(Session& s) {
  const SceneDef& d = kScene[id_];
  if (!d.ruta || car_ >= 0 || inside_) return;
  const int k = d.ruta[0] == '#' ? s.world->placeNamed(d.ruta + 1) : -1, q = k < 0 ? s.world->poiNamed(d.ruta) : -1;
  const V3 to = k >= 0 ? V3{s.world->place[k].x, s.world->place[k].y, s.world->place[k].z} : q >= 0 ? V3{s.world->poi[q].x, s.world->poi[q].y, s.world->poi[q].z} : o_;
  car_ = s.traffic.spawnGoto(ModelKind{(CarKind)(d.coche & 255), d.coche >> 16 ? (uint16_t)((d.coche >> 16) - 1) : kNoModel}, d.coche >> 8 & 15, o_, to, Job::Goto, Temper::Pro);
  if (car_ < 0) return;
  s.cars[car_].mission = true, s.cars[car_].mate = 0, s.nrider = 0, s.riderCar = car_, s.choferDe = -1;
  for (int a = 0; a < d.nactor; ++a) {
    const Actor& A = d.actor[a];
    if (A.asiento == 0) s.choferDe = car_, s.chofer = character(A.who).look;
    else if (A.asiento > 0 && s.nrider < 3) s.rider[s.nrider++] = {character(A.who).look, {}, (uint8_t)A.asiento};
  }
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
    if (i_ > a.last || i_ < a.first || a.asiento >= 0 || (a.asiento == -2 && car_ < 0)) continue;
    const Look l = character(a.who).look;
    V3 p = a.asiento == -2 ? s.cars[car_].frame().point({a.x, 0, a.z}) : world({a.x, 0, a.z});
    const float mira = a.asiento == -2 ? s.cars[car_].yaw : yaw_;
    if (inside_) {
      ped_[k] = s.addRoom(l, p, a.yaw, false, a.who);
      if (ped_[k] >= 0) s.room[ped_[k]].anim = (int8_t)a.anim, s.room[ped_[k]].body.t = (float)k * 1.7f;
      continue;
    }
    GroundHit g;
    p.y = s.col.ground(p.x, p.z, o_.y + 4, g) ? g.y : o_.y;
    s.col.push(p, .35f, 1.7f);
    const int i = s.crowd.script(l, p, mira + a.yaw);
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
  if (car_ >= 0) s.cars[car_].mission = false, s.nrider = 0, s.riderCar = s.choferDe = -1, s.traffic.quita(car_), car_ = -1;
  s.crowd.sceneOnly = s.heroHidden = false;
  s.intro = s.fill = s.cam.forced = false;
  s.weather.frozen = false;
  if (id_) s.weather.setHour(hourWas_), s.weather.setSky(skyWas_, 8), s.weather.snap();
  if (wasInside_ && inside_ && s.inside() == estaba_) s.go(Session::Go::Enter, estaba_);   // sigue en la misma sala
  else if (inside_) s.go(Session::Go::Place, -1, home_ + V3{0, .4f, 0}, homeYaw_);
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
    if (q.modo & TM_AUTO && car_ >= 0) return s.cars[car_].frame().point(p);
    p = world(p);
    GroundHit g;
    const float y = s.col.ground(p.x, p.z, 900, g) ? (g.mat == GM_WATER ? 0 : g.y) : vi::mundo->farTerrain(p.x, p.z);
    p.y = y + h;
    return p;
  };
  auto frame = [&] {
    e0_ = up(q.eye0), a0_ = up(q.at0), e1_ = up(q.eye1), a1_ = up(q.at1);
    if (inside_ || (q.modo & TM_AUTO && car_ >= 0)) return;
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
      if (!warm_) auto_(s), cast(s);
      s.fill = warm_ < 20;
      for (int k = 0; k < 6 && warm_ < 90; ++k, ++warm_) if (!inside_) s.step(1 / 15.f, Input{}, false, true); else ++warm_;
      s.fill = false;
      frame();
    }
    const float least = title && i_ == 0 ? 3.2f : i_ ? .25f : .6f;
    if ((warm_ >= 90 && t_ > least) || t_ > 12) {
      if (warm_ < 90) auto_(s), cast(s), frame();
      phase_ = 1, t_ = 0;
    }
    return true;
  }
  if (t_ == 0) {
    speaker = q.actor >= 0 ? ped_[q.actor] : -1;
    who = q.actor >= 0 ? d.actor[q.actor].who : nullptr, line = q.line, lineNew = q.line != nullptr, hold = q.time;
    if (car_ >= 0) {
      if (q.modo & TM_PARA) s.traffic.driver(car_).pause = 60; else if (s.traffic.driver(car_).pause > 20) s.traffic.driver(car_).pause = .1f;
    }
    if (i_ && !q.place) {                        // quien entra en este plano, y quien ya no sale
      bool cambia = false;
      for (int a = 0; a < d.nactor; ++a) cambia |= d.actor[a].asiento < 0 && (d.actor[a].first == i_ || d.actor[a].last == i_ - 1);
      if (cambia) cast(s);
      speaker = q.actor >= 0 ? ped_[q.actor] : -1;
    }
    if (i_ && !q.place) frame();
    if (i_ + 1 == d.ntake && d.cierre) cierre = d.cierre, cierre2 = d.cierre2, cierreT = 0;
  }
  if (cierreT >= 0) cierreT += dt;
  if (q.modo & TM_AUTO && car_ >= 0) frame();    // la camara viaja con el coche
  t_ += dt;
  const float len = fmaxf(q.time, hold), k = clampf(t_ / len, 0, 1), e = k * k * (3 - 2 * k) * .4f + k * .6f;
  c.eye = lerp(e0_, e1_, e), c.at = lerp(a0_, a1_, e), c.fovY = q.fov;
  if (!inside_ && !(q.modo & TM_AUTO)) {
    // Si algo se cruza entre la camara y quien habla, la camara se acerca
    if (q.actor >= 0) c.eye = c.at + (c.eye - c.at) * fmaxf(.45f, s.col.ray(c.at, c.eye, .12f));
    GroundHit g;
    if (s.col.ground(c.eye.x, c.eye.z, c.eye.y + 3, g) && g.mat != GM_WATER) c.eye.y = fmaxf(c.eye.y, g.y + .4f);
  }
  s.cam.yaw = atan2f(c.at.x - c.eye.x, c.at.z - c.eye.z);
  s.step(dt, Input{}, false, true);
  for (int a = 0; a < d.nactor; ++a) {  // quien habla gesticula; los demas escuchan
    if (ped_[a] < 0) continue;
    if (!inside_ && !s.crowd.ped[ped_[a]].extra) continue;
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
  s.weather.setHour(18.3f), s.weather.setSky(Sky::Clear, 60), s.weather.snap();
}
// Fondo del menu: el viaducto y las laderas de Bayovar al atardecer
void MenuView::update(float dt, Session& s) {
  t_ += dt;
  const int k = s.world->placeNamed("Estación Bayóvar");
  const V3 o = k < 0 ? V3{5057, 302, 11461} : V3{s.world->place[k].x, s.world->place[k].y, s.world->place[k].z};
  const float a = .16f * sinF(t_ * .05f);
  const V3 at = o + V3{-60 + 20 * sinF(t_ * .03f), 14, -140}, eye = o + V3{70 + 160 * sinF(a), 40 + 6 * sinF(t_ * .04f), 130};
  Camera& c = s.cam.manual;
  c.eye = eye, c.at = at, c.fovY = 48, c.zNear = .3f, c.zFar = 1100;
  s.cam.yaw = atan2f(at.x - eye.x, at.z - eye.z);
  s.step(dt, Input{}, false, true);
}
}  // namespace gp4
