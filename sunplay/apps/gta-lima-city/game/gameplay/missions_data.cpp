// "El precio de crecer": la historia de Mateo Salazar, de los nueve anos a la vida normal. Prologo, ocho capitulos y final, 62 misiones. Personajes, trama y
// dialogos propios y ficticios. Lo que Mateo hace mal se cuenta por lo que cuesta, no por como se hace: aqui no hay instrucciones de nada.
#include <cstring>
#include "game/gameplay/missions.h"
namespace gp4 {
const Character& character(const char* n) {
  auto body = [](int b, float h = 1) { Look l; l.body = (uint8_t)b, l.height = h; return l; };
  auto ropa = [](int b, int top, int bottom, int hair, int skin, int shoe, float h = 1) { Look l; l.body = (uint8_t)b, l.top = (uint8_t)top, l.bottom = (uint8_t)bottom, l.hair = (uint8_t)hair, l.skin = (uint8_t)skin, l.shoe = (uint8_t)shoe, l.height = h; return l; };
  static const Character C[] = {
      {"Mateo", body(24), 0}, {"Mateo joven", body(25, .97f), 1}, {"Mateo niño", body(28, .74f), 2}, {"Carmen", body(29, .95f), 3}, {"Julio", body(30), 4}, {"Lucero", body(33, .95f), 5}, {"Lucero niña", ropa(33, 13, 10, 0, 0, 1, .66f), 6},
      {"Chato", body(32, .96f), 7}, {"Chato joven", ropa(32, 3, 1, 0, 0, 1, .93f), 8}, {"Chato niño", ropa(28, 9, 5, 7, 5, 4, .72f), 9}, {"Kike", ropa(14, 6, 11, 7, 4, 2, 1.02f), 10}, {"Doña Julia", ropa(11, 9, 6, 9, 5, 3, .92f), 11}, {"Don Hilario", ropa(6, 2, 2, 9, 5, 3), 12},
      {"Rojas", body(26), 13}, {"Capitana Medina", ropa(3, 9, 9, 7, 4, 2, .98f), 14}, {"Doctora Paredes", body(31, .97f), 15}, {"Valeria", ropa(7, 14, 1, 2, 3, 1, .96f), 16}, {"Profesor Ramírez", ropa(4, 8, 2, 5, 4, 3, 1.01f), 17}, {"Nico", ropa(16, 16, 5, 5, 6, 2, 1.02f), 18}, {"Beto", ropa(2, 5, 1, 1, 5, 2, 1.01f), 19}, {"Vecina", ropa(23, 5, 6, 2, 4, 3, .94f), 3}, {"Encargado", ropa(8, 11, 4, 1, 3, 2), 19}, {"Cliente", ropa(12, 3, 4, 7, 4, 2), 18}, {"Cobrador", ropa(18, 21, 1, 7, 5, 1), 8}};
  for (const Character& c : C)
    if (!strcmp(c.name, n)) return c;
  static Character other;
  other = {n, folkLook((uint32_t)n[0] * 31 + (uint32_t)n[1] * 7 + (uint32_t)strlen(n), false), -1};
  return other;
}
const char* const kChapter[kChapters + 1] = {"", "Los primeros recuerdos", "Crecer entre problemas", "Malas decisiones", "El día que todo cambió", "Detrás de las puertas", "Una segunda oportunidad", "Empezar desde cero", "La vida que quedó atrás", "Vivir de nuevo", "La normalidad"};
namespace {
constexpr int auto_(CarKind k, int paint, int model = -1) { return (int)k | paint << 8 | (model + 1) << 16; }
constexpr Step D(const char* who, const char* t) { return {Op::Say, who, t}; }
constexpr Step CINE(int n) { return {Op::Scene, nullptr, nullptr, 0, 0, n}; }
constexpr Step HABLAN{Op::Cut, nullptr, nullptr, 0, 0, 1}, SIGUE{Op::Cut}, FIN{Op::End};
constexpr Step VIENE(const char* p, const char* who, int k = 0) { return {Op::Cast, p, who, 0, 0, k}; }
constexpr Step SALA(const char* who, float x, float z, int k = 0) { return {Op::Cast, "=", who, x, z, k}; }   // dentro del local
constexpr Step IR(const char* p, const char* t, float r = 5, int f = 0) { return {Op::Go, p, t, r, 0, f}; }
constexpr Step AUTO(const char* p, const char* t, int k) { return {Op::Car, p, t, 0, 0, k}; }
constexpr Step SUBE(const char* t) { return {Op::Board, t}; }
constexpr Step HABLAR(const char* t, int k = 0) { return {Op::Talk, t, nullptr, 0, 0, k}; }
constexpr Step ACOMPANA(int k = 0) { return {Op::Join, nullptr, nullptr, 0, 0, k}; }
constexpr Step HORA(float a, float b) { return {Op::Hour, nullptr, nullptr, a, b}; }
constexpr Step USA(int use, const char* t) { return {Op::Use, nullptr, t, 0, 0, use}; }
constexpr Step PAUSA(float s) { return {Op::Wait, nullptr, nullptr, s}; }
constexpr Step TREN(const char* e, const char* t) { return {Op::Tren, e, t}; }
constexpr Step DENTRO(const char* p) { return {Op::Dentro, p}; }
constexpr Step PAGO(int n) { return {Op::Pay, nullptr, nullptr, 0, 0, n}; }
constexpr int A_PIE = GF_FOOT, EN_AUTO = GF_CAR | GF_STOP, EN_ESE = GF_OWN | GF_STOP;
constexpr const char *CASA = "Casa de los Salazar", *JULIA = "Bodega Doña Julia", *LOSA = "#Losa del barrio", *ESCALERA = "#Escalera del cerro", *MIRADOR = "#Mirador de Huáscar", *OVALO = "#Óvalo de Bayóvar", *TALLER = "Taller Hermanos Quispe", *CUARTO = "Cuarto de Mateo", *PENAL = "Centro de reinserción";
constexpr int COMBI = auto_(CarKind::Van, 9, 521), MOTOTAXI = auto_(CarKind::Hatch, 2, 1980), VIEJO = auto_(CarKind::Sedan, 13, 94), GRIS = auto_(CarKind::Sedan, 5, 323), CAMIONETA = auto_(CarKind::Pickup, 0, 171), FURGON = auto_(CarKind::Van, 1, 417), CLIENTE = auto_(CarKind::Hatch, 11, 48), CLIENTE2 = auto_(CarKind::Suv, 7, 117), DE_KIKE = auto_(CarKind::Sedan, 4, 333), REPARTO = auto_(CarKind::Van, 6, 375);

// ==== PROLOGO: los primeros recuerdos. Mateo tiene nueve anos =================================================================================
const Step P1[] = {  // Un dia cualquiera
    CINE(1),
    VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Mateo, corre donde Doña Julia y tráete ocho panes. Con el vuelto no hagas magia, ¿ah?"),
    D("Mateo", "¿Y si me sobra para una gelatina?"),
    D("Carmen", "Si sobra, sobra. Mira a los dos lados antes de cruzar."), SIGUE,
    IR(JULIA, "Ir a la bodega de Doña Julia", 4, A_PIE),
    VIENE(JULIA, "Doña Julia"), HABLAN,
    D("Doña Julia", "¡Mateíto! Ocho panes, como siempre. ¿Y tu papá, ya salió a la ruta?"),
    D("Mateo", "Salió a las cinco. Dice que el que madruga encuentra pasajeros."),
    D("Doña Julia", "Tu papá tiene razón en casi todo. Toma, la yapa. No le digas a tu mamá."), SIGUE,
    VIENE(LOSA, "Chato niño", 1),
    IR(LOSA, "Buscar a Chato en la losa", 6, A_PIE), HABLAN,
    D("Chato niño", "¡Mateo! Nos falta uno. ¿Tapas tú o tapo yo?"),
    D("Mateo", "Tapo yo, pero un ratito nomás. Si el pan llega frío me matan."),
    D("Chato niño", "Siempre dices un ratito. Y siempre te quedas hasta que oscurece."), SIGUE,
    PAUSA(1.5f), D("Mateo", "¡Ya, me voy! Mañana la revancha."),
    IR(CASA, "Llevar el pan a casa", 4, A_PIE),
    D("Carmen", "¿Ocho panes o siete y medio? Ese bigote de migas te delata, hijito."), FIN};
const Step P2[] = {  // El camino a casa
    CINE(2),
    VIENE(CASA, "Julio"), HABLAN,
    D("Julio", "Ya pasó, campeón. Ya estamos en casa. ¿Ves? Todos enteros."),
    D("Mateo", "¿Quiénes eran, papá?"),
    D("Julio", "Gente que se olvidó de que alguien la espera en su casa. No les tengas miedo. Tampoco los imites."),
    D("Mateo", "Les diste toda la plata del día."),
    D("Julio", "La plata se vuelve a hacer. Ustedes no. Acompáñame a la escalera, que necesito aire."), SIGUE,
    ACOMPANA(), IR(ESCALERA, "Caminar con papá hasta la escalera", 7, A_PIE), HABLAN,
    D("Julio", "Desde aquí se ve todo. De chico yo contaba las luces. Ahora ya no se puede: hay demasiadas."),
    D("Mateo", "¿Y cuál es la nuestra?"),
    D("Julio", "La que tu mamá deja prendida hasta que llegamos."), SIGUE,
    IR(CASA, "Volver a casa con papá", 5, A_PIE), FIN};
const Step P3[] = {  // Una noche dificil
    HORA(19.5f, 23), VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Se fue la luz otra vez. Tu papá está revisando la combi y tu hermana no para de llorar."),
    D("Mateo", "Yo voy por velas, ma. Ya sé el camino."),
    D("Carmen", "Derechito a la bodega y derechito de vuelta. Es tarde, Mateo."), SIGUE,
    IR(JULIA, "Comprar velas donde Doña Julia", 4, A_PIE), VIENE(JULIA, "Doña Julia"), HABLAN,
    D("Doña Julia", "Las últimas dos velas. Escuché lo que les pasó. ¿Tu papá está bien?"),
    D("Mateo", "Dice que sí. Pero está sentado en la combi con las luces apagadas."),
    D("Doña Julia", "Entonces dile que venga mañana por un café. Que no es fiado, es invitado."), SIGUE,
    VIENE(CASA, "Lucero niña", 1),
    IR(CASA, "Llevar las velas a casa", 4, A_PIE), HABLAN,
    D("Lucero niña", "Mateo, ¿van a volver esos señores?"),
    D("Mateo", "No. Y si vuelven, yo te cuido."),
    D("Lucero niña", "Pero tú también eres chiquito."),
    D("Mateo", "Pero menos que tú. Ven, te enseño a hacer sombras con la vela."), SIGUE, FIN};
const Step P4[] = {  // Nuevos recuerdos
    HORA(15.5f, 18), VIENE(CASA, "Julio"), VIENE(CASA, "Lucero niña", 1), HABLAN,
    D("Julio", "Hoy no hay ruta. Hoy hay mirador. ¿Quién se apunta?"),
    D("Lucero niña", "¡Yo primero! ¡Yo lo dije primero!"),
    D("Mateo", "¿Y la combi? ¿Y la cuota?"),
    D("Julio", "La cuota puede esperar una tarde. Ustedes crecen, y eso no espera a nadie."), SIGUE,
    ACOMPANA(0), ACOMPANA(1),
    IR(ESCALERA, "Ir hacia el cerro con papá y Lucero", 7, A_PIE),
    D("Lucero niña", "¡Una escalera más y me tienen que cargar!"),
    IR(MIRADOR, "Subir al mirador de Huáscar", 9, A_PIE), HABLAN,
    D("Julio", "Miren. Todo eso era arena cuando tu abuelo llegó con cuatro esteras. Nadie nos regaló ni un ladrillo."),
    D("Mateo", "¿Y yo qué voy a construir, papá?"),
    D("Julio", "Lo que quieras. Pero con tus manos. Lo que se levanta con las manos de otros, se cae."), SIGUE,
    CINE(3), {Op::Edad, LOSA, nullptr, 16.5f, 0, 1}, FIN};

// ==== CAPITULO 1: crecer entre problemas. Dieciseis anos =======================================================================================
const Step A1[] = {  // Viejos conocidos
    CINE(4), VIENE(LOSA, "Chato joven"), HABLAN,
    D("Chato joven", "¡Causa! Siete años y sigues tapando igual de mal."),
    D("Mateo", "Y tú sigues hablando igual de mucho, mano."),
    D("Chato joven", "¿Ya sabes qué vas a hacer cuando acabe el cole? Mi tío dice que en el taller de Quispe buscan aprendiz."),
    D("Mateo", "¿Grasa por dos soles? No, pe. Algo mejor saldrá."),
    D("Chato joven", "Vamos por una gaseosa. Doña Julia todavía pregunta por ti."), SIGUE,
    ACOMPANA(), IR(JULIA, "Ir con Chato a la bodega", 4, A_PIE), VIENE(JULIA, "Doña Julia", 1), HABLAN,
    D("Doña Julia", "Miren quiénes son. Uno más alto y el otro más vago. ¿Cómo está tu papá, Mateo?"),
    D("Mateo", "Trabajando. Siempre está trabajando."),
    D("Doña Julia", "Y siempre pregunta por ti cuando viene. Pregúntale tú por él, de vez en cuando."), SIGUE, FIN};
const Step A2[] = {  // Una vuelta por el barrio
    VIENE(JULIA, "Chato joven"), HABLAN,
    D("Chato joven", "¿Una vuelta? Mi prima dice que en el parque han puesto juegos nuevos."),
    D("Mateo", "Dale. En mi casa hay sermón a esta hora."), SIGUE,
    ACOMPANA(), IR("#Parque Túpac Amaru", "Caminar con Chato hasta el parque Túpac Amaru", 12, A_PIE), HABLAN,
    D("Chato joven", "Antes esto era puro cascajo. ¿Te acuerdas cuando volábamos cometa acá?"),
    D("Mateo", "Me acuerdo de que se me rompió y mi viejo la arregló con bolsas de pan."),
    D("Chato joven", "Tu viejo es bravo, mano. El mío ni sé dónde está."),
    D("Mateo", "El mío está, pero nunca está. ¿Me entiendes?"),
    D("Chato joven", "Sí, pues. Oye, mira quién está allá. Ese es Kike, el de la moto."), SIGUE,
    IR("#Parque Túpac Amaru", "Esperar a que se vaya Kike", 14, A_PIE), D("Mateo", "Buena moto."), FIN};
const Step A3[] = {  // Nuevas amistades
    CINE(5), VIENE("Paradero Los Halcones", "Kike"), HABLAN,
    D("Kike", "Mateo, ¿no? El hijo de Julio, el de la combi. Tu viejo es respetado, causa."),
    D("Mateo", "Respetado y misio."),
    D("Kike", "Eso me da pena. Un pata como tú no tendría que andar contando monedas."),
    D("Chato joven", "Mateo, vámonos. Ya es tarde."),
    D("Kike", "Tranquilo, chibolo, nadie muerde. Los invito un salchipapa. Entre amigos no se cobra."), SIGUE,
    IR("Cafetín El Paradero", "Ir con Kike al cafetín", 6, A_PIE), VIENE("Cafetín El Paradero", "Kike"), HABLAN,
    D("Kike", "¿Ves? La gente me saluda, me guarda sitio. Eso no se compra trabajando doce horas."),
    D("Mateo", "¿Y cómo se compra?"),
    D("Kike", "Se gana. Siendo útil. Cuando quieras, me buscas."), SIGUE, FIN};
const Step A4[] = {  // Un favor complicado
    VIENE("Paradero Los Halcones", "Kike"), HABLAN,
    D("Kike", "Un favorcito, nada más. Llevas este sobre al bar El Rinconcito y vuelves. Ni lo abras, ni preguntes."),
    D("Mateo", "¿Qué hay adentro?"),
    D("Kike", "¿Ves? Ya empezaste preguntando. Papeles, causa. Papeles."), SIGUE,
    IR("Bar El Rinconcito", "Llevar el sobre a El Rinconcito", 4, A_PIE), VIENE("Bar El Rinconcito", "Encargado"), HABLAN,
    D("Encargado", "¿Tú también, chico? El mes pasado mandaron a uno mayor."),
    D("Mateo", "Yo solo traigo el sobre, señor."),
    D("Encargado", "Eso dicen todos. Dile que ya le pagué lo de este mes. Y tú... tú tienes cara de tener casa. Vuelve a ella."), SIGUE,
    D("Mateo", "Le están cobrando. Y yo llevé el recibo."),
    IR("Paradero Los Halcones", "Volver con Kike", 5, A_PIE), VIENE("Paradero Los Halcones", "Kike"), HABLAN,
    D("Kike", "Rápido y calladito. Toma, cincuenta. ¿Cuánto saca tu viejo en un día?"),
    D("Mateo", "Menos. Y llega más cansado."),
    D("Kike", "Entonces ya sacaste tus cuentas."), SIGUE, FIN};
const Step A5[] = {  // Consecuencias pequenas
    VIENE(OVALO, "Rojas"), HABLAN,
    D("Rojas", "Joven, un momento. Suboficial Rojas. Nadie está detenido, solo quiero conversar."),
    D("Mateo", "Yo no hice nada, jefe."),
    D("Rojas", "Te vieron entrar al Rinconcito con un sobre. El dueño no quiere denunciar porque tiene miedo. ¿Eso te parece nada?"),
    D("Mateo", "Supongo que no."),
    D("Rojas", "Eres menor y es la primera vez que te veo. Quiero que siga siendo la única. Vamos a la comisaría, tu mamá ya está en camino."), SIGUE,
    IR("Comisaría Bayóvar", "Ir a la comisaría de Bayóvar", 5, A_PIE), VIENE("Comisaría Bayóvar", "Carmen"), HABLAN,
    D("Carmen", "Dejé el puesto solo, Mateo. Cerré todo y vine corriendo. Pensé que te habían atropellado."),
    D("Mateo", "Era un favor, ma. Un sobre."),
    D("Carmen", "Los favores que dan vergüenza no son favores, hijo. ¿Tú crees que no sé de quién era?"),
    D("Mateo", "Perdón."),
    D("Carmen", "No me lo digas a mí. Díselo al señor que tiene miedo de abrir su negocio."), SIGUE, FIN};
const Step A6[] = {  // Distanciamiento
    HORA(20, 23), VIENE(LOSA, "Chato joven"), HABLAN,
    D("Chato joven", "Oye, ¿hoy no era el cumple de Lucero? Te vi hace dos horas en la esquina con esos."),
    D("Mateo", "¿Hoy? ¿Qué hora es?"),
    D("Chato joven", "Tarde, mano. Ya es tarde."), SIGUE,
    IR(CASA, "Llegar a casa", 4, A_PIE), CINE(6), HABLAN,
    D("Mateo", "Nadie entiende nada en esta casa."), SIGUE,
    IR(ESCALERA, "Salir a tomar aire a la escalera", 7, A_PIE),
    D("Mateo", "Conté las luces otra vez. La nuestra ya estaba apagada."),
    {Op::Edad, CASA, nullptr, 9, 0, 2}, {Op::Home, nullptr, nullptr, 0, 0, 1}, FIN};

// ==== CAPITULO 2: malas decisiones. Diecinueve anos ============================================================================================
const Step B1[] = {  // Una promesa
    CINE(7), VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Tu papá no puede con la combi hoy, le duele la espalda. ¿Me llevas la mercadería al mercado?"),
    D("Mateo", "Claro, ma. Y te prometo que esta semana busco chamba en serio."),
    D("Carmen", "No me prometas. Hazlo, y me cuentas."), SIGUE,
    AUTO(CASA, "la combi de papá", COMBI), SUBE("Subir a la combi"), {Op::Pick, nullptr, "Esperar a mamá"},
    IR("#Mercado La Unión", "Llevar a mamá al mercado La Unión", 16, EN_ESE), {Op::Drop, "#Mercado La Unión"},
    D("Carmen", "Gracias, hijito. A las seis cierro. No te olvides de almorzar."),
    IR("Cochera Los Halcones", "Dejar la combi en la cochera", 15, EN_ESE), VIENE("Cochera Los Halcones", "Beto"), HABLAN,
    D("Beto", "Sobrino, chofer no me falta. Me falta plata para pagarle. Vuelve en marzo."),
    D("Mateo", "Todos me dicen que vuelva, tío. Nadie me dice que me quede."), SIGUE, FIN};
const Step B2[] = {  // Dinero facil
    CINE(8), VIENE("Grifo Bayóvar", "Kike"), HABLAN,
    D("Kike", "Es simple. Un carro está aquí y tiene que estar allá. Tú manejas bonito. Doscientos."),
    D("Mateo", "¿Es robado?"),
    D("Kike", "Es de un amigo que debe. ¿Quieres el discurso o quieres los doscientos?"),
    D("Mateo", "...Dame las llaves."), SIGUE,
    AUTO("Grifo Bayóvar", "el carro gris", GRIS), SUBE("Subir al carro gris"),
    {Op::Fragile, nullptr, "El carro quedó destrozado.", 50},
    IR("Galería Canto Grande", "Llevar el carro a la galería Canto Grande", 16, EN_ESE),
    D("Mateo", "Doscientos soles por veinte minutos. Y me tiembla la mano."), PAGO(200), FIN};
const Step B3[] = {  // Problemas en casa
    VIENE(CASA, "Lucero"), HABLAN,
    D("Lucero", "¡Por fin! Papá no se puede levantar. Le duele el pecho y no quiere que llamemos a nadie."),
    D("Mateo", "¿Hace cuánto?"),
    D("Lucero", "Desde la mañana. Te llamé siete veces, Mateo. Siete."), SIGUE,
    AUTO(CASA, "la combi de papá", COMBI), SUBE("Subir a la combi"), VIENE(CASA, "Julio", 1), {Op::Pick, nullptr, "Esperar a papá", 0, 0, 1},
    {Op::Timer, nullptr, "Papá necesitaba llegar antes.", -7.0f},
    IR("Hospital San Juan de Lurigancho", "Llevar a papá al hospital", 18, EN_ESE), {Op::NoTimer}, {Op::Drop, "Hospital San Juan de Lurigancho", nullptr, 0, 0, 1},
    VIENE("Hospital San Juan de Lurigancho", "Carmen"), HABLAN,
    D("Carmen", "Dicen que llegó a tiempo. Tiene que descansar y tomar pastillas de por vida. ¿Y tú de dónde sacaste para las recetas?"),
    D("Mateo", "Ahorros, ma."),
    D("Carmen", "Yo sé cuánto pesa la plata que se gana, Mateo. Esa no pesa nada."), SIGUE, FIN};
const Step B4[] = {  // Una deuda pendiente
    VIENE("Bar El Rinconcito", "Kike"), HABLAN,
    D("Kike", "Supe lo de tu viejo. La clínica privada también cuesta, ¿no? Ya la pagué. No me agradezcas."),
    D("Mateo", "Yo no te pedí eso."),
    D("Kike", "Por eso mismo me lo debes. Hay un señor que se me esconde. Averigua dónde guarda su carro. Solo eso."), SIGUE,
    AUTO("Bar El Rinconcito", "el carro de Kike", DE_KIKE), SUBE("Subir al carro de Kike"),
    {Op::Tail, "Bar El Rinconcito", "Cochera Los Halcones", 12, 130, auto_(CarKind::Suv, 6, 118)},
    D("Mateo", "Hay una silla de bebé en el asiento de atrás. Es una familia."),
    D("Kike", "¿Y? ¿Dónde para?"),
    D("Mateo", "Lo perdí. Se me fue en el semáforo."),
    D("Kike", "Qué raro. Tú nunca pierdes a nadie. Esa mentira te la anoto en la cuenta."), FIN};
const Step B5[] = {  // Una amistad rota
    CINE(9), VIENE(LOSA, "Chato"), HABLAN,
    D("Chato", "Saqué mi brevete, mano. Con la mototaxi de mi tío. Hay otra parada. Vamos juntos."),
    D("Mateo", "¿Mototaxi? Chato, yo en una noche hago lo que tú en una semana."),
    D("Chato", "Y en una noche también lo pierdes todo. Te lo digo porque te quiero, pe. Sal de ahí."), SIGUE,
    {Op::Choice, "Escucharlo", "Cortarle", 0, 0, SC_CHATO},
    {Op::If, nullptr, nullptr, 1, 3, SC_CHATO},
    D("Mateo", "Tienes razón. Dame unas semanas. Termino esto y me salgo."),
    D("Chato", "Eso mismo dijo mi hermano. Pero ya. Te espero, causa."),
    {Op::If, nullptr, nullptr, 9, 2, SC_CHATO},
    D("Mateo", "Si tanto te molesta, no me busques más."),
    D("Chato", "Normal. Cuando se te pase, ya sabes dónde está la losa."),
    PAUSA(.6f), IR(MIRADOR, "Caminar solo hasta el mirador", 9, A_PIE),
    D("Mateo", "Desde acá todos parecen hormigas. Yo también, seguro."), FIN};
const Step B6[] = {  // El encargo equivocado
    HORA(21, 4), VIENE("Paradero Los Halcones", "Kike"), HABLAN,
    D("Kike", "Un furgón con repuestos. Lo recoges en Canto Grande y lo traes. Con esto quedas a mano conmigo."),
    D("Mateo", "¿A mano de verdad?"),
    D("Kike", "Palabra de amigo."), SIGUE,
    IR("#Parque Zonal Huiracocha", "Llegar al parque Huiracocha, donde está el furgón", 28, GF_CAR),
    AUTO("#Parque Zonal Huiracocha", "el furgón", FURGON), SUBE("Subir al furgón"),
    D("Mateo", "Taller Hermanos Quispe. Esto es de Don Hilario. Él me regaló mi primera bicicleta."),
    {Op::Heat, nullptr, nullptr, 0, 0, 2}, D("Kike", "¿Qué esperas? ¡Muévete, que ya llamaron!"), {Op::Lose},
    D("Mateo", "Ya no quiero estar a mano. Quiero no haber subido."),
    IR("#Mercado Mayorista Hugo Cervantes Minaya", "Dejar el furgón", 18, EN_ESE), FIN};
const Step B7[] = {  // El punto de quiebre
    HORA(20, 23), VIENE(ESCALERA, "Kike"), HABLAN,
    D("Kike", "Falta uno. La bodega de la esquina. La vieja nunca cierra con llave. Entras, pides, sales."),
    D("Mateo", "No. Esa bodega no."),
    D("Kike", "¿Te estoy preguntando? Sé dónde vive tu hermana, a qué hora sale del instituto y por dónde camina."), SIGUE,
    IR(JULIA, "Ir a la bodega", 4, A_PIE), CINE(10),
    D("Mateo", "No me llevé nada. Pero ella ya me había visto la cara."),
    IR(LOSA, "Alejarse de la bodega", 7, A_PIE), {Op::Fight, LOSA, "Quitarse de encima a la gente de Kike", 55, 0, 2},
    D("Mateo", "Díganle a Kike que se acabó."), FIN};
const Step B8[] = {  // Todo tiene consecuencias
    HORA(8, 11), VIENE(JULIA, "Vecina"), HABLAN,
    D("Vecina", "Cerró la bodega. Treinta años abiertos y cerró. Dice que ya no conoce a sus propios vecinos."),
    D("Mateo", "¿Le hicieron algo?"),
    D("Vecina", "Dicen que fue un chico del barrio. Imagínate. Uno al que le fiaba el pan."), SIGUE,
    IR(CASA, "Volver a casa", 4), VIENE(CASA, "Lucero"), HABLAN,
    D("Lucero", "Vinieron dos policías preguntando por ti. Mamá les sirvió agua. Le temblaban las manos."),
    D("Mateo", "¿Qué les dijo?"),
    D("Lucero", "La verdad. Que no sabe quién eres últimamente."), SIGUE,
    IR(ESCALERA, "Salir a pensar", 7),
    D("Mateo", "Papá decía que lo que se levanta con manos ajenas se cae. Se está cayendo."), FIN};

// ==== CAPITULO 3: el dia que todo cambio =======================================================================================================
const Step C1[] = {  // Una llamada inesperada
    CINE(11), HABLAN,
    D("Kike", "Mateo. Están preguntando por todos lados. Necesito que guardes unas cosas en tu casa. Hoy."),
    D("Mateo", "En mi casa no entra nada tuyo."),
    D("Kike", "Entonces ven y me lo dices en la cara. En el mirador, cuando baje el sol. Solo."), SIGUE,
    IR("Cochera Los Halcones", "Hablar con el tío Beto en la cochera", 6), VIENE("Cochera Los Halcones", "Beto"), HABLAN,
    D("Beto", "Sobrino, vende lo que tengas y vete a provincia unos meses. Todos lo hacen."),
    D("Mateo", "¿Y mi mamá, tío? ¿Ella también se va a provincia?"),
    D("Beto", "...No. Ella se queda respondiendo por ti."), SIGUE, FIN};
const Step C2[] = {  // El ultimo encuentro
    HORA(17.6f, 19.5f), IR(MIRADOR, "Encontrarse con Kike en el mirador", 9), CINE(12),
    {Op::Fight, MIRADOR, "Defenderse", 60, 0, 2},
    D("Mateo", "Se fue. Se fue y dejó todo con mi nombre."), FIN};
const Step C3[] = {  // La investigacion
    CINE(13), IR("Taller Hermanos Quispe", "Pasar por el taller de Don Hilario", 6), VIENE("Taller Hermanos Quispe", "Don Hilario"), HABLAN,
    D("Don Hilario", "Se llevaron el furgón y las herramientas de treinta años. ¿Tú sabes algo, muchacho?"),
    D("Mateo", "...No, Don Hilario."),
    D("Don Hilario", "Está bien. Si te acuerdas de algo, la puerta está abierta. Siempre lo estuvo."), SIGUE,
    D("Mateo", "Lo sabe. Me miró y lo supo, y no me dijo nada."), FIN};
const Step C4[] = {  // Sin vuelta atras
    HORA(18.5f, 22), IR(OVALO, "Ir al paradero del óvalo de Bayóvar", 12), HABLAN,
    D("Cobrador", "¡Sube, sube, al norte, asiento al fondo! ¿Subes o no subes, causa?"),
    D("Mateo", "Un bus. Una mochila. Nadie se entera hasta mañana."),
    D("Lucero", "Mateo, contesta. Mamá dejó la luz prendida. No sé qué hiciste, pero ven a contárnoslo tú."), SIGUE,
    {Op::Choice, "Volver a casa", "Quedarse un rato más", 0, 0, SC_TESTIGO},
    {Op::If, nullptr, nullptr, 2, 2, SC_TESTIGO}, PAUSA(2), D("Mateo", "Pasaron tres buses. No me subí a ninguno."),
    IR(CASA, "Volver a casa", 4), VIENE(CASA, "Julio"), HABLAN,
    D("Julio", "Siéntate. No te voy a gritar. Ya no tengo pecho para eso."),
    D("Mateo", "Papá, hice cosas. Muchas."),
    D("Julio", "Entonces mañana vas a dar la cara, y yo voy a estar parado al lado tuyo."), SIGUE, FIN};
const Step C5[] = {  // El dia de la detencion
    HORA(6, 8), CINE(14), CINE(15), DENTRO(PENAL), FIN};

// ==== CAPITULO 4: detras de las puertas ========================================================================================================
const Step E1[] = {  // Nuevas caras
    DENTRO(PENAL), CINE(16), SALA("Profesor Ramírez", -5.0f, -1.6f), SALA("Nico", -1.2f, .4f, 1), HABLAN,
    D("Profesor Ramírez", "Salazar, ¿no? Soy Ramírez, el de los talleres. Aquí nadie te pregunta qué hiciste. Te van a preguntar qué vas a hacer."),
    D("Mateo", "Nada. Contar días."),
    D("Nico", "Yo conté cuatro mil, chibolo. No sirve. Mejor cuenta tablas, que al menos termina siendo una mesa."), SIGUE,
    USA(9, "Acercarse al banco del taller"), D("Mateo", "Huele a madera. Es la primera cosa que huele bien aquí."), FIN};
const Step E2[] = {  // Una conversacion pendiente
    DENTRO(PENAL), SALA("Profesor Ramírez", -5.0f, -1.6f), HABLAN,
    D("Profesor Ramírez", "Hay hojas y hay lapicero. Escríbele a alguien a quien le debas algo."),
    D("Mateo", "Le debo a medio barrio, profe."),
    D("Profesor Ramírez", "Entonces empieza por la que más te cueste."), SIGUE,
    USA(11, "Sentarse a escribir en la biblioteca"), HABLAN,
    D("Mateo", "Doña Julia: no sé cómo empezar esta carta, así que empiezo por el pan. Usted siempre me daba uno de más."),
    D("Mateo", "Yo le quité treinta años de dormir tranquila. No le pido que me perdone. Le pido que vuelva a abrir."), SIGUE, FIN};
const Step E3[] = {  // Lo que perdi
    DENTRO(PENAL), SALA("Nico", -1.2f, .4f), HABLAN,
    D("Nico", "Llegó correo. Una foto. ¿Es tu hermana?"),
    D("Mateo", "Es Lucero. Se graduó del instituto. Yo ni sabía qué estudiaba."),
    D("Nico", "Yo tengo una hija que ya tiene hijos. No los conozco. ¿Sabes qué es lo peor de aquí? Que afuera nadie pone pausa."),
    D("Mateo", "Mi papá está parado atrás, en la foto. Se le ve chiquito."), SIGUE,
    USA(8, "Lavarse la cara"), D("Mateo", "Tres cumpleaños, dos navidades y una graduación. Eso es lo que costó."), FIN};
const Step E4[] = {CINE(17), DENTRO(PENAL), D("Mateo", "Dijo que me esperan. No sé si me lo merezco, pero me esperan."), FIN};   // Una visita familiar
const Step E5[] = {  // Un cambio de mentalidad
    DENTRO(PENAL), SALA("Profesor Ramírez", 4.0f, -3.0f), SALA("Nico", 6.6f, -3.4f, 1), HABLAN,
    D("Profesor Ramírez", "La junta está floja. Desármala."),
    D("Mateo", "¿Toda? Me tomó tres días, profe."),
    D("Profesor Ramírez", "Y te va a durar treinta años si la haces bien. ¿Qué prefieres?"), SIGUE,
    USA(9, "Rehacer la silla en el taller"), HABLAN,
    D("Nico", "Mírenlo. Lijó hasta donde no se ve."),
    D("Mateo", "Donde no se ve también cuenta. Mi viejo decía eso. Recién le entiendo."), SIGUE,
    USA(11, "Estudiar para el examen de secundaria"), D("Mateo", "Aprobado. Con doce, pero aprobado."), FIN};
const Step E6[] = {  // Una oportunidad
    CINE(18), DENTRO(PENAL), SALA("Doctora Paredes", 4.6f, 1.0f), HABLAN,
    D("Doctora Paredes", "Estudios, taller, buena conducta. El informe es bueno, Mateo. Pero el juez va a querer escucharte a ti."),
    D("Mateo", "¿Y qué le digo?"),
    D("Doctora Paredes", "Lo que me dijiste a mí el primer día. Que lo hiciste. Todos llegan con excusas; tú llegaste con una lista."), SIGUE,
    USA(11, "Preparar lo que va a decir"), HABLAN,
    D("Mateo", "Señor juez: no voy a decir que era joven. Había otros igual de jóvenes que no lo hicieron."), SIGUE, FIN};
const Step E7[] = {  // El ultimo dia
    DENTRO(PENAL), SALA("Nico", -1.2f, .4f), SALA("Profesor Ramírez", -3.0f, 1.2f, 1), HABLAN,
    D("Nico", "Toma. La hice yo. Una caja, para que guardes tus papeles buenos. Los malos ya los cargaste bastante."),
    D("Mateo", "Voy a venir a verte, Nico."),
    D("Nico", "Mejor ve a ver a mi hija. Dile que hago cajas."),
    D("Profesor Ramírez", "Afuera es más difícil que aquí, Mateo. Aquí te decían qué hacer. Allá te va a tocar decidir todos los días."), SIGUE,
    CINE(19), {Op::Edad, "#Estación Caja de Agua", nullptr, 9, 0, 2}, {Op::Home, nullptr, nullptr, 0, 0, 2}, FIN};

// ==== CAPITULO 5: una segunda oportunidad ======================================================================================================
const Step F1[] = {  // Volver a casa
    VIENE("#Estación Caja de Agua", "Lucero"), HABLAN,
    D("Lucero", "Estás más flaco. Y más grande. ¿Cómo haces las dos cosas?"),
    D("Mateo", "Comiendo mal y pensando mucho. ¿Y mamá?"),
    D("Lucero", "Cocinando desde ayer. Vamos en tren, que quiero que veas todo desde arriba."), SIGUE,
    TREN("Bayóvar", "Subir a la Línea 1 en Caja de Agua, hacia Bayóvar"),
    D("Mateo", "El barrio entero cabe en una ventana. Y siguió creciendo sin mí."),
    IR(CASA, "Volver a casa", 5), CINE(20), FIN};
const Step F2[] = {  // Una habitacion diferente
    VIENE(CASA, "Lucero"), HABLAN,
    D("Lucero", "Tu cuarto ahora es mi estudio. Mamá quería que te quedes en la sala, pero..."),
    D("Mateo", "Pero ya estoy grande para la sala. Tranquila. Encontré un cuarto en San Carlos."),
    D("Lucero", "¿Seguro?"),
    D("Mateo", "Seguro no. Pero toca."), SIGUE,
    IR(CUARTO, "Ir al cuarto que alquila en San Carlos", 5), {Op::Enter, CUARTO, "Entrar al cuarto"},
    D("Mateo", "Una cama, una mesa y una ventana. Y la llave la tengo yo. Eso es lo nuevo."),
    {Op::Leave, nullptr, "Salir"}, FIN};
const Step F3[] = {  // Caminar de nuevo
    D("Mateo", "Nadie me dice a qué hora volver. Qué raro se siente."),
    {Op::Photo, "#Parque Zonal Huiracocha", "Mirar el parque Huiracocha", 110, 4}, D("Mateo", "Aquí me trajo papá a ver patos. Los patos siguen. Yo soy el que se fue."),
    {Op::Photo, "Juguería La Selvática", "Mirar la juguería", 45, 3}, D("Mateo", "Jugo especial, el mismo cartel. Hay cosas que tienen la decencia de esperarte."),
    IR("#Estación San Martín", "Caminar hasta la estación San Martín", 40), HABLAN,
    D("Vecina", "¿Tú no eres el hijo de Carmen? El que..."),
    D("Mateo", "Sí, señora. Ese."),
    D("Vecina", "Ah. Bueno. Saludos a tu mamá."), SIGUE, FIN};
const Step F4[] = {  // El primer rechazo
    IR("Autos Canto Grande", "Pedir trabajo en Autos Canto Grande", 5), VIENE("Autos Canto Grande", "Encargado"), HABLAN,
    D("Encargado", "Sabes de motores, bien. ¿Y estos años en blanco en tu hoja?"),
    D("Mateo", "No están en blanco. Estuve preso. Ya cumplí."),
    D("Encargado", "Aprecio la franqueza. Nosotros te llamamos."), SIGUE,
    IR("Minimarket San Carlos", "Probar en el minimarket San Carlos", 5), VIENE("Minimarket San Carlos", "Vecina"), HABLAN,
    D("Vecina", "El puesto se ocupó hace una hora, joven."),
    D("Mateo", "El cartel todavía dice que buscan gente."),
    D("Vecina", "Ay. Voy a sacar el cartel."), SIGUE,
    IR(CUARTO, "Volver al cuarto", 5), D("Mateo", "Dos no en un día. Antes con uno ya hubiera llamado a Kike. Mañana, otro cartel."), FIN};
const Step F5[] = {  // Un viejo conocido
    VIENE("#Estación San Carlos", "Chato"), HABLAN,
    D("Chato", "¿Le hago una carrerita, joven? A los ingratos les cobro doble."),
    D("Mateo", "¡Chato! ¿Es tuya?"),
    D("Chato", "Mía y del banco. Súbete adelante, que quiero ver si te acuerdas de manejar algo honesto."), SIGUE,
    AUTO("#Estación San Carlos", "la mototaxi de Chato", MOTOTAXI), SUBE("Subir a la mototaxi"), {Op::Pick, nullptr, "Esperar a Chato"},
    IR("Pollería El Buen Sabor", "Ir a la pollería con Chato", 14, EN_ESE),
    {Op::If, nullptr, nullptr, 1, 3, SC_CHATO}, D("Chato", "Me dijiste unas semanas, ¿te acuerdas? Fueron cinco años, causa. Pero viniste."), D("Mateo", "Llegué tarde. Como siempre."),
    {Op::If, nullptr, nullptr, 9, 2, SC_CHATO}, D("Chato", "Me dijiste que no te buscara. Y no te busqué. Pero la losa sigue ahí, pe."), D("Mateo", "Fui un imbécil, Chato."),
    D("Chato", "Ya fue. Te invito el pollo. Con todas las cremas, como los hombres libres."), FIN};
const Step F6[] = {  // No volver atras
    HORA(18, 23), IR("Bar El Rinconcito", "Pasar por El Rinconcito a pedir disculpas", 5), VIENE("Bar El Rinconcito", "Encargado"), HABLAN,
    D("Mateo", "Señor, usted no se acuerda de mí. Hace años le traje un sobre."),
    D("Encargado", "Me acuerdo de todos los sobres."),
    D("Mateo", "Vengo a decirle que lo siento. Nada más."),
    D("Encargado", "Eres el primero que vuelve para eso. Siéntate, te invito algo sin alcohol. Afuera hay dos que preguntaron por ti."), SIGUE,
    VIENE("Bar El Rinconcito", "Cobrador", 1), HABLAN,
    D("Cobrador", "Kike sale pronto. Dice que hay sitio para ti. Con adelanto."),
    D("Mateo", "Dile que gracias, y que no."),
    D("Cobrador", "¿Eso es todo?"),
    D("Mateo", "Es la palabra más cara que he dicho en mi vida. Sí, es todo."), SIGUE,
    IR(CUARTO, "Volver al cuarto", 5), FIN};

// ==== CAPITULO 6: empezar desde cero ===========================================================================================================
const Step G1[] = {  // Buscar oportunidades
    CINE(21), VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Primero lo primero. ¿Fuiste tú?"),
    D("Mateo", "Sí. El furgón lo manejé yo. Vengo a pagarle, aunque sea de a pocos."),
    D("Don Hilario", "Ocho años esperé que alguien me lo diga de frente. Empiezas barriendo."), SIGUE,
    AUTO(TALLER, "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta del taller"),
    IR("Grifo San Carlos", "Recoger un filtro en el grifo San Carlos", 18, EN_ESE), D("Mateo", "Un filtro de aire. Veinte soles. Boleta. Todo con boleta, ahora."),
    IR(TALLER, "Volver al taller con el repuesto", 18, EN_ESE), FIN};
const Step G2[] = {  // Primer dia
    HORA(7, 10), VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Este carrito es de una clienta. Le cambiamos frenos. Llévaselo a San Carlos sin un rasguño, que ella cuenta los rasguños."),
    D("Mateo", "¿Me lo confía?"),
    D("Don Hilario", "Te confío el carro. La confianza grande viene después."), SIGUE,
    AUTO(TALLER, "el carro de la clienta", CLIENTE), SUBE("Subir al carro de la clienta"), {Op::Fragile, nullptr, "La clienta contó los rasguños.", 60},
    IR("#Mercado San Carlos", "Entregar el carro en el mercado San Carlos", 18, EN_ESE), VIENE("#Mercado San Carlos", "Vecina"), HABLAN,
    D("Vecina", "Ni una rayita. ¿Y tú eres nuevo? Dile a Hilario que mande siempre al mismo."),
    D("Mateo", "Le digo, señora. Muchas gracias."), SIGUE, PAGO(60), D("Mateo", "Sesenta soles. Pesan. Mamá tenía razón."), FIN};
const Step G3[] = {  // Llegar a fin de mes
    VIENE(CUARTO, "Encargado"), HABLAN,
    D("Encargado", "El alquiler, joven. Hoy es treinta."),
    D("Mateo", "Me faltan ochenta. Deme hasta la noche."), SIGUE,
    AUTO(CUARTO, "el furgón de reparto", REPARTO), SUBE("Subir al furgón de reparto"), {Op::Timer, nullptr, "Los pedidos llegaron tarde.", -7.0f},
    IR("Pollería El Buen Sabor", "Primer pedido: Pollería El Buen Sabor", 16, EN_ESE), D("Mateo", "Uno."),
    IR("Gimnasio Titán", "Segundo pedido: Gimnasio Titán", 16, EN_ESE), D("Mateo", "Dos. ¿Quién pide pesas a domicilio?"),
    IR("Autos Canto Grande", "Último pedido: Autos Canto Grande", 16, EN_ESE), {Op::NoTimer},
    D("Mateo", "Los que me iban a llamar. Buenas tardes, firme aquí, por favor."), PAGO(90),
    IR(CUARTO, "Pagar el alquiler", 16), D("Mateo", "Pagado. Me quedan diez soles y ninguna deuda. Es un récord."), FIN};
const Step G4[] = {  // Un favor familiar
    VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Tu papá tiene control en el hospital y la combi no arranca. Y él no quiere pedirte nada."),
    D("Mateo", "Entonces no me lo pidió él. Me lo pediste tú."), SIGUE,
    AUTO(CASA, "el carro prestado de Don Hilario", VIEJO), SUBE("Subir al carro"), VIENE(CASA, "Julio", 1), {Op::Pick, nullptr, "Esperar a papá", 0, 0, 1},
    D("Julio", "No era necesario."), D("Mateo", "Ya sé."),
    IR("Hospital San Juan de Lurigancho", "Llevar a papá a su control", 18, EN_ESE), {Op::Drop, "Hospital San Juan de Lurigancho", nullptr, 0, 0, 1},
    D("Julio", "Frenas mejor que antes."), D("Mateo", "Antes no frenaba, papá."), FIN};
const Step G5[] = {  // Viejas amistades
    VIENE(LOSA, "Chato"), HABLAN,
    D("Chato", "Los de Bayóvar dicen que mi mototaxi es un triciclo. Hay apuesta: una vuelta, contra el reloj."),
    D("Mateo", "¿Y quieres que maneje el ex presidiario?"),
    D("Chato", "Quiero que maneje mi pata."), SIGUE,
    AUTO(LOSA, "la mototaxi de Chato", MOTOTAXI), SUBE("Subir a la mototaxi"), {Op::Pick, nullptr, "Esperar a Chato"},
    {Op::Checks, nullptr, "Dar la vuelta a tiempo", 0, 0, 0},
    D("Chato", "¡Ganamos! ¡Triciclo tu abuela!"), PAGO(120), D("Mateo", "Hacía años que no me reía así, mano."), FIN};
const Step G6[] = {  // Una tarde tranquila
    HORA(15, 18), VIENE("Juguería La Selvática", "Valeria"), HABLAN,
    D("Valeria", "¿Mateo Salazar? Soy Valeria. Colegio Fe y Alegría, tercera fila. Me copiabas en matemática."),
    D("Mateo", "Y salía mal igual. ¿Trabajas aquí?"),
    D("Valeria", "Es de mi mamá. Yo soy técnica en enfermería. ¿Y tú? No me digas, ya me contaron."),
    D("Mateo", "¿Y no te vas?"),
    D("Valeria", "Estoy en mi local. El que se va, en todo caso, eres tú. ¿Caminamos?"), SIGUE,
    ACOMPANA(), IR("#Parque Zonal Huiracocha", "Caminar con Valeria al parque Huiracocha", 28, A_PIE), CINE(22), FIN};
const Step G7[] = {  // Problemas inesperados
    VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Anoche forzaron el candado. Falta la caja de herramientas nueva."),
    D("Mateo", "Y yo tengo llave."),
    D("Don Hilario", "Yo no he dicho nada."),
    D("Mateo", "Pero lo pensó un segundito. Es normal. Déjeme averiguar, sin meterme en problemas."), SIGUE,
    IR("#Mercado Mayorista Hugo Cervantes Minaya", "Preguntar en el mercado mayorista", 20), VIENE("#Mercado Mayorista Hugo Cervantes Minaya", "Cobrador"), HABLAN,
    D("Cobrador", "Las trajeron a vender al amanecer. Un chibolo, asustado. No quise comprarlas."),
    D("Mateo", "¿Dónde está?"),
    D("Cobrador", "Sentado allá atrás, desde entonces. No se atreve a devolverlas."), SIGUE,
    IR("Comisaría Canto Rey", "Dar aviso en la comisaría de Canto Rey", 5), VIENE("Comisaría Canto Rey", "Rojas"), HABLAN,
    D("Rojas", "Salazar. Pensé que no te vería entrar por esa puerta caminando."),
    D("Mateo", "Vengo a que devuelvan unas herramientas. El chico tiene quince. Hable con él como habló conmigo."),
    D("Rojas", "¿Sirvió de algo?"),
    D("Mateo", "Tarde. Pero sirvió."), SIGUE, FIN};
const Step G8[] = {  // Seguir adelante
    VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Apareció la caja completa. Y un muchacho que quiere aprender. Lo mandaste tú."),
    D("Mateo", "Necesitaba un sitio donde barrer."),
    D("Don Hilario", "Toma. Tu propia llave. La otra era prestada; esta tiene tu nombre."), SIGUE,
    AUTO(TALLER, "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta"),
    IR("Grifo San Carlos", "Llenar el tanque en el grifo San Carlos", 18, EN_ESE),
    IR(CASA, "Contárselo a mamá", 18, EN_ESE), VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "¿Una llave? ¿Tanta cosa por una llave?"),
    D("Mateo", "Dice Mateo, ma. Mira. Dice Mateo."),
    D("Carmen", "Ven acá, hijito. Ven acá."), SIGUE, FIN};

// ==== CAPITULO 7: la vida que quedo atras ======================================================================================================
const Step I1[] = {  // Una llamada del pasado
    CINE(23), HABLAN,
    D("Kike", "Mateíto. Ya salí. ¿No me vas a dar la bienvenida?"),
    D("Mateo", "¿Quién te dio este número?"),
    D("Kike", "El barrio es chico, causa. Quiero conversar, nada más. En la cevichería, el domingo."),
    D("Mateo", "No tengo nada que conversar."),
    D("Kike", "Yo sí. Y tu hermana también, si tú no vienes."), SIGUE,
    IR("#Estación San Carlos", "Buscar a Chato en la estación San Carlos", 14), VIENE("#Estación San Carlos", "Chato"), HABLAN,
    D("Chato", "Salió la semana pasada. Anda buscando gente vieja. No vayas solo, mano."),
    D("Mateo", "Si no voy, va a venir él."), SIGUE, FIN};
const Step I2[] = {  // El barrio habla
    IR(JULIA, "Preguntar en la cuadra de la bodega", 5), VIENE(JULIA, "Vecina"), HABLAN,
    D("Vecina", "Dicen que volvieron a cobrar cupo en la avenida. Y dicen que tú sabes quién."),
    D("Mateo", "Dicen muchas cosas, señora. ¿Doña Julia volvió a abrir?"),
    D("Vecina", "Abre medio día. Con reja. Recibió una carta y la tiene pegada junto a la caja."), SIGUE,
    IR("Cafetín El Paradero", "Escuchar lo que se dice en el paradero", 6), VIENE("Cafetín El Paradero", "Beto"), HABLAN,
    D("Beto", "Los choferes están hartos, sobrino. Quieren denunciar todos juntos, pero nadie quiere ser el primero."),
    D("Mateo", "Siempre falta el primero."), SIGUE, FIN};
const Step I3[] = {  // Una reunion incomoda
    HORA(12, 16), IR("Cevichería El Puerto", "Encontrarse con Kike en la cevichería", 5), CINE(24), VIENE("Cevichería El Puerto", "Kike"), HABLAN,
    D("Kike", "Un solo trabajo, por los viejos tiempos. Tú conoces los talleres, sabes quién tiene plata."),
    D("Mateo", "Esos talleres me dieron de comer cuando tú ni preguntaste si yo comía."),
    D("Kike", "Cuidado, Mateo. La gente no cambia."), SIGUE,
    {Op::Choice, "Decirle que no, sin más", "Decirle que va a declarar", 0, 0, SC_CASACA},
    {Op::If, nullptr, nullptr, 1, 2, SC_CASACA}, D("Mateo", "La gente cambia. Lo que pasa es que cuesta, y tú nunca quisiste pagar."), D("Kike", "Ya veremos cuánto te dura."),
    {Op::If, nullptr, nullptr, 2, 2, SC_CASACA}, D("Mateo", "Voy a declarar. Todo. Incluido lo mío."), D("Kike", "No sabes lo que acabas de decir."), FIN};
const Step I4[] = {  // No es mi problema
    HORA(18, 22), VIENE("Paradero Los Halcones", "Beto"), HABLAN,
    D("Beto", "Sobrino, mejor da la vuelta. Están cobrándole a Chato, ahí en la cochera."),
    D("Mateo", "Hace unos años hubiera dicho que no es mi problema."), SIGUE,
    IR("Cochera Los Halcones", "Llegar a la cochera", 12), {Op::Fight, "Cochera Los Halcones", "Defender a Chato", 60, 0, 3},
    VIENE("Cochera Los Halcones", "Chato"), HABLAN,
    D("Chato", "¿Estás loco? Podías perderlo todo."),
    D("Mateo", "Ya lo perdí una vez. ¿Llamaste a la policía?"),
    D("Chato", "Mi primo llamó al ciento cinco. Vienen en camino. Esta vez nos quedamos, ¿no?"),
    D("Mateo", "Esta vez nos quedamos."), SIGUE, FIN};
const Step I5[] = {CINE(25), FIN};   // Una conversacion familiar
const Step I6[] = {  // Cerrar una etapa
    HORA(9, 13), IR("Comisaría Bayóvar", "Ir a declarar a la comisaría de Bayóvar", 5), VIENE("Comisaría Bayóvar", "Capitana Medina"), HABLAN,
    D("Capitana Medina", "Señor Salazar. Trajo a once choferes con usted."),
    D("Mateo", "Faltaba el primero, capitana. Nada más."),
    D("Capitana Medina", "Con esto Enrique Lazo no vuelve a cobrarle a nadie. Firme aquí. Y gracias."), SIGUE,
    IR(JULIA, "Ir a la bodega de Doña Julia", 4), CINE(26), FIN};

// ==== CAPITULO 8: vivir de nuevo ===============================================================================================================
const Step K1[] = {  // Una nueva oportunidad laboral
    CINE(27), VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Mi hermano se jubila. Yo no puedo con todo. Necesito un socio, no un ayudante."),
    D("Mateo", "Don Hilario, yo le robé a usted."),
    D("Don Hilario", "Por eso sé exactamente cuánto vales ahora. ¿Firmas o me vas a hacer rogar?"), SIGUE,
    AUTO(TALLER, "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta"),
    IR("Caja Canto Grande", "Firmar los papeles en la Caja Canto Grande", 18, EN_ESE), D("Mateo", "Mi firma al lado de la suya. Que alguien me pellizque."), PAGO(300), FIN};
const Step K2[] = {  // Un nuevo comienzo
    VIENE(TALLER, "Chato"), HABLAN,
    D("Chato", "¿Quispe y Salazar? Suena a dúo de huayno."),
    D("Mateo", "Suena a que hoy trabajas. Ayúdame a recoger el letrero."), SIGUE,
    AUTO(TALLER, "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta"), {Op::Pick, nullptr, "Esperar a Chato"},
    IR("Galería Canto Grande", "Recoger el letrero en la galería", 18, EN_ESE), D("Chato", "Cuidado con los baches, que las letras son pintadas a mano."), {Op::Fragile, nullptr, "El letrero se hizo pedazos.", 60},
    IR(TALLER, "Llevar el letrero al taller", 18, EN_ESE), D("Chato", "Un poquito a la izquierda. No, tu otra izquierda. Ahí. Ahí está perfecto."), FIN};
const Step K3[] = {  // Un dia en la ciudad
    HORA(9, 13), VIENE("#Estación San Carlos", "Valeria"), HABLAN,
    D("Valeria", "Hoy no trabajas, no cargas nada y no pides perdón a nadie. ¿Puedes?"),
    D("Mateo", "Puedo intentarlo. ¿A dónde?"),
    D("Valeria", "Al sur. En tren. Yo invito el pasaje, tú invitas el chifa."), SIGUE,
    TREN("Pirámide del Sol", "Viajar con Valeria hasta Pirámide del Sol"),
    IR("Chifa Dragón Feliz", "Ir al chifa Dragón Feliz", 6), VIENE("Chifa Dragón Feliz", "Valeria"), HABLAN,
    D("Valeria", "Cuando tenía dieciséis pensaba que me iba a ir de aquí. Ahora no me quiero ir ni a votar."),
    D("Mateo", "Yo pensaba en irme todo el tiempo. Incluso cuando no podía."),
    D("Valeria", "¿Y ahora?"),
    D("Mateo", "Ahora pienso en qué vamos a pedir."), SIGUE,
    {Op::Photo, "#Parque Sayhuite", "Tomarle una foto al parque desde Mangomarca", 170, 3}, D("Valeria", "Saliste con los ojos cerrados."), D("Mateo", "Siempre salgo con los ojos cerrados."), FIN};
const Step K4[] = {  // Recuperar la confianza
    VIENE(CASA, "Julio"), HABLAN,
    D("Julio", "La combi está parada desde el año pasado. Le falta alguien que la entienda."),
    D("Mateo", "¿Me la vas a prestar?"),
    D("Julio", "Te la voy a dar. Pero primero me llevas de copiloto. Quiero ver cómo tratas a los pasajeros."), SIGUE,
    AUTO(CASA, "la combi de papá", COMBI), SUBE("Subir a la combi"), {Op::Pick, nullptr, "Esperar a papá"},
    IR("#Mercado La Unión", "Hacer la ruta: mercado La Unión", 18, EN_ESE), D("Julio", "Despacio, que sube una señora con bolsas."),
    IR(OVALO, "Hacer la ruta: óvalo de Bayóvar", 22, EN_ESE), D("Julio", "Diste bien el vuelto. Eso también se nota."),
    IR("#Mercado Primero de Septiembre", "Hacer la ruta: mercado Primero de Septiembre", 20, EN_ESE),
    D("Julio", "A tu edad yo creía que ser duro era no pedir ayuda. Mira dónde me dejó. Tú eres mejor que yo en eso."), D("Mateo", "Tuve buen ejemplo, papá. Solo que me demoré en mirarlo."),
    {Op::Gift, nullptr, nullptr, 0, 0, (int)CarKind::Van | 9 << 8}, FIN};
const Step K5[] = {  // Una celebracion familiar
    VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "La torta está en la galería de Los Jardines y tu hermana llega a las siete. No puede sospechar."),
    D("Mateo", "Le debo un cumpleaños desde los dieciséis, ma. Esta torta no se me cae."), SIGUE,
    AUTO(CASA, "el carro prestado de Don Hilario", VIEJO), SUBE("Subir al carro"),
    IR("Pollería El Buen Sabor", "Recoger el pollo en San Carlos", 18, EN_ESE), {Op::Fragile, nullptr, "La comida quedó por todo el carro.", 52},
    IR("Galería Canto Grande", "Recoger la torta en Canto Grande", 18, EN_ESE), {Op::Timer, nullptr, "Lucero llegó antes que la torta.", -7.5f},
    IR(CASA, "Volver a casa antes que Lucero", 18, EN_ESE), {Op::NoTimer}, CINE(28), FIN};
const Step K6[] = {  // Decisiones para el futuro
    IR(MIRADOR, "Subir al mirador con Valeria", 10), VIENE(MIRADOR, "Valeria"), HABLAN,
    D("Valeria", "Me ofrecieron plaza en el hospital, aquí. Fija."),
    D("Mateo", "Y a mí me ofrecieron un taller más grande, en Zárate. Lejos de todo lo que conozco."),
    D("Valeria", "¿Y qué quieres tú? No lo que debes. Lo que quieres."), SIGUE,
    {Op::Choice, "Quedarse en Canto Grande", "Abrir también en Zárate", 0, 0, SC_FUTURO},
    {Op::If, nullptr, nullptr, 1, 1, SC_FUTURO}, D("Mateo", "Quiero quedarme. Me fui bastante tiempo ya."),
    {Op::If, nullptr, nullptr, 2, 1, SC_FUTURO}, D("Mateo", "Quiero intentarlo. Sin soltar lo de acá. Por una vez, crecer sin deberle a nadie."),
    D("Valeria", "Entonces ya decidiste. ¿Viste? No dolió tanto."), FIN};

// ==== CAPITULO FINAL: la normalidad ============================================================================================================
const Step N1[] = {  // Un nuevo dia
    HORA(6, 9), CINE(29), IR("#Mercado San Carlos", "Comprar el desayuno en el mercado San Carlos", 14), VIENE("#Mercado San Carlos", "Vecina"), HABLAN,
    D("Vecina", "Dos panes con chicharrón y una quinua, como todos los días. ¿Al taller?"),
    D("Mateo", "Al taller, señora. Como todos los días. Qué bonito suena."), SIGUE, FIN};
const Step N2[] = {  // Los pequenos detalles
    IR(TALLER, "Ir a trabajar al taller", 6), VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "Llegas dos minutos tarde, socio."),
    D("Mateo", "Me quedé saludando a la gente, Don Hilario."),
    D("Don Hilario", "Entonces no es tarde. Hay un carro que llevar, y luego almuerzas. Es una orden."), SIGUE,
    AUTO(TALLER, "el carro del cliente", CLIENTE2), SUBE("Subir al carro del cliente"),
    IR("Juguería La Selvática", "Entregar el carro en la juguería", 18, EN_ESE), VIENE("Juguería La Selvática", "Valeria"), HABLAN,
    D("Valeria", "Mi mamá pregunta si el mecánico se queda a almorzar."),
    D("Mateo", "El mecánico no se mueve de aquí."), SIGUE, PAGO(80), FIN};
const Step N3[] = {  // Una visita especial
    HORA(14, 17), IR("#Estación San Martín", "Esperar en la estación San Martín", 40), VIENE("#Estación San Martín", "Nico"), HABLAN,
    D("Nico", "Me dijeron que había un taller donde contratan viejos."),
    D("Mateo", "¡Nico! ¿Cuándo saliste?"),
    D("Nico", "Ayer. Y ayer mismo conocí a mis nietos. Alguien le contó a mi hija que hago cajas."),
    D("Mateo", "Ven. Quiero que me hagas una bien grande."), SIGUE,
    ACOMPANA(), IR("Juguería La Selvática", "Invitarle un jugo a Nico", 6, A_PIE), D("Nico", "Cuatro mil días soñando con un jugo de lúcuma. Está mejor de lo que soñé."), FIN};
const Step N4[] = {IR(LOSA, "Pasar por la losa del barrio", 8), CINE(30), FIN};   // El lugar de siempre
const Step N5[] = {  // Mirar hacia adelante
    VIENE(CASA, "Lucero"), HABLAN,
    D("Lucero", "¿Te acuerdas de las sombras con la vela?"),
    D("Mateo", "Te hacía un perro y tú decías que era un pato."),
    D("Lucero", "Era un pato, Mateo. Siempre fue un pato."),
    D("Mateo", "¿Subes conmigo? Papá dice que todavía se pueden contar las luces."), SIGUE,
    ACOMPANA(), IR(ESCALERA, "Caminar con Lucero hasta la escalera", 7, A_PIE), HABLAN,
    D("Lucero", "¿Cuál es la nuestra?"),
    D("Mateo", "La que está prendida."), SIGUE, FIN};
const Step N6[] = {CINE(31), FIN};                     // La normalidad

// ==== FAVORES DEL BARRIO: aparte de la historia. Los dos primeros solo antes de que todo se tuerza =============================================
const Step Fa0[] = {  // Una vuelta con papa
    IR(CASA, "Ver a papá en casa", 6), VIENE(CASA, "Julio"), HABLAN,
    D("Julio", "El cobrador no vino y yo ya no puedo manejar y cobrar a la vez. ¿Me haces la tarde?"),
    D("Mateo", "Una vuelta, pa. Después tengo que ver a alguien."),
    D("Julio", "Una vuelta, entonces. La plata que se gana así tarda más, pero llega sola a la casa."), SIGUE,
    AUTO(CASA, "la combi de papá", COMBI), SUBE("Subir a la combi"), {Op::Pick, nullptr, "Esperar a papá"},
    IR("#Mercado La Unión", "Dejar pasajeros en el mercado La Unión", 18, EN_ESE), D("Mateo", "¿Nunca te aburres de la misma ruta?"), D("Julio", "La ruta es la misma. La gente no."),
    IR(OVALO, "Seguir hasta el óvalo de Bayóvar", 18, EN_ESE), IR(CASA, "Volver a casa", 18, EN_ESE),
    D("Julio", "Veinticinco soles. Cuéntalos: ninguno te va a venir a buscar."), FIN};
const Step Fa1[] = {  // Un mandado de mama
    IR(CASA, "Ver a mamá en casa", 6), VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Llévale esta olla a Don Hilario, al taller. Le prometí un ají de gallina el día que me arregló la refrigeradora."),
    D("Mateo", "Estoy apurado, ma."), D("Carmen", "Todos estamos apurados. La olla, no."), SIGUE,
    IR(TALLER, "Llevar la olla al taller", 8), VIENE(TALLER, "Don Hilario"), HABLAN,
    D("Don Hilario", "¿Y tú, muchacho? ¿En qué andas?"), D("Mateo", "En nada, Don Hilario. Cosas."),
    D("Don Hilario", "Cosas. Conocí a varios que andaban en cosas. Aquí siempre hay una escoba libre, por si te cansas."), SIGUE, FIN};
const Step Fa2[] = {  // Lucero sale tarde
    HORA(20.5f, 22.5f), IR("#Estación San Martín", "Esperar a Lucero en la estación San Martín", 8), VIENE("#Estación San Martín", "Lucero"), HABLAN,
    D("Lucero", "No tenías que venir. Son seis cuadras."), D("Mateo", "Son seis cuadras con dos postes de luz. Las conté."),
    D("Lucero", "Cuando no estabas las caminaba contando pasos. Quinientos once."), SIGUE,
    ACOMPANA(), IR("#Mercado Municipal Canto Grande", "Acompañar a Lucero hasta el mercado", 9, A_PIE), HABLAN, D("Lucero", "Llegamos. No conté ni uno."), SIGUE, FIN};
const Step Fa3[] = {  // Agua para la ladera
    IR("#Subida a Mariátegui", "Ir a la subida a Mariátegui", 8), VIENE("#Subida a Mariátegui", "Vecina"), HABLAN,
    D("Vecina", "El camión del agua no sube hace tres días. Y mi rodilla no baja."), D("Mateo", "¿Cuántos bidones son, señora?"),
    D("Vecina", "Seis. Y los del costado, otros seis. Una pide por una y termina pidiendo por la cuadra."), SIGUE,
    AUTO("#Subida a Mariátegui", "la camioneta de la junta vecinal", CAMIONETA), SUBE("Subir a la camioneta"),
    IR("#Mercado 11 de enero", "Llenar los bidones junto al mercado 11 de enero", 18, EN_ESE), D("Mateo", "Abajo el agua sale del caño. Arriba se cuenta por bidones."),
    IR("#Subida a Mariátegui", "Subir el agua a la ladera", 18, EN_ESE), HABLAN, D("Vecina", "Dios se lo pague, joven. Y si se demora, le pago yo con un caldo el sábado."), SIGUE, FIN};
const Step Fa4[] = {  // La olla comun
    IR(JULIA, "Ir a la bodega de Doña Julia", 6), VIENE(JULIA, "Doña Julia"), HABLAN,
    D("Doña Julia", "En el cerro cocinan para sesenta. Hoy tienen olla, leña y ganas. Les falta qué echarle."), D("Mateo", "¿Qué traigo?"),
    D("Doña Julia", "Papa, zanahoria y fideo. En el mercado La Unión ya dejé pagado. Di que vas de mi parte."), SIGUE,
    AUTO(JULIA, "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta"), IR("#Mercado La Unión", "Recoger las bolsas en el mercado La Unión", 18, EN_ESE),
    IR(ESCALERA, "Llevarlas a la escalera del cerro", 20), VIENE(ESCALERA, "Vecina"), HABLAN,
    D("Vecina", "¿De parte de Doña Julia? Pase, pase. Aquí nadie come sin que coma el que trajo."), D("Mateo", "Gracias, señora. Pero primero pelo papas."), SIGUE, FIN};
const Step Fa5[] = {  // El turno de Chato
    IR("Paradero Los Halcones", "Ver a Chato en su paradero", 8), VIENE("Paradero Los Halcones", "Chato"), HABLAN,
    D("Chato", "Tengo fiebre, mano, y la letra de la mototaxi vence el viernes. ¿Me haces tres carreras?"), D("Mateo", "¿Todavía la debes?"),
    D("Chato", "Cuatro cuotas. Cuando termine, saco otra y te contrato. Vas a ver."), SIGUE,
    AUTO("Paradero Los Halcones", "la mototaxi de Chato", MOTOTAXI), SUBE("Subir a la mototaxi"),
    IR("#Mercado La Unión", "Primera carrera: al mercado La Unión", 18, EN_ESE), IR(OVALO, "Segunda carrera: al óvalo", 18, EN_ESE), IR("Grifo Bayóvar", "Tercera carrera: al grifo Bayóvar", 18, EN_ESE),
    IR("Paradero Los Halcones", "Devolverle la mototaxi a Chato", 18, EN_ESE), HABLAN, D("Chato", "Veintisiete soles y la moto entera. Te ganaste un emoliente, causa."), SIGUE, FIN};
const Step Fa6[] = {  // Nico sale hoy
    IR("#Estación Caja de Agua", "Esperar a Nico en la estación Caja de Agua", 8), VIENE("#Estación Caja de Agua", "Nico"), HABLAN,
    D("Nico", "Viniste, chibolo. Pensé que eso se decía por decir."), D("Mateo", "Usted me enseñó a contar tablas. Lo mínimo es contar con alguien."),
    D("Nico", "Mi hija vive por el parque Sayhuite. Tiene dos hijos que no conozco. No sé si quiero que me abran."), D("Mateo", "Yo espero afuera. Si no abren, igual se vuelve acompañado."), SIGUE,
    AUTO("#Estación Caja de Agua", "el carro prestado de Don Hilario", VIEJO), SUBE("Subir al carro"), {Op::Pick, nullptr, "Esperar a Nico"},
    IR("#Parque Sayhuite", "Llevar a Nico al parque Sayhuite", 18, EN_ESE), D("Nico", "Es esa puerta. La verde. Hay una bicicleta chiquita."), D("Mateo", "Levante la cabeza, don Nico. El suelo ya lo limpiamos."),
    PAUSA(2.5f), D("Nico", "Me abrió, Mateo. No dijo nada. Pero abrió."), FIN};
const Step Fa7[] = {  // Pichanga del domingo
    HORA(16, 18), IR(LOSA, "Ir a la losa con los muchachos", 7), VIENE(LOSA, "Chato"), HABLAN,
    D("Chato", "Nos falta uno, como siempre. ¿Tapas tú o tapo yo?"), D("Mateo", "Tapo yo. Y esta vez me quedo hasta que oscurezca."), SIGUE, PAUSA(3), HABLAN,
    D("Chato", "¡Con la cara la sacaste! Siete a cinco. Perdimos, pero con honor."), D("Mateo", "Mañana, la revancha."), SIGUE, FIN};
const Step Fa8[] = {  // Vacunas a Mangomarca
    IR("Juguería La Selvática", "Ver a Valeria en la juguería", 7), VIENE("Juguería La Selvática", "Valeria"), HABLAN,
    D("Valeria", "Tengo que llevar esta caja de vacunas a Mangomarca antes de que se caliente. ¿En qué andas?"), D("Mateo", "En la camioneta del taller. Tengo una hora."),
    D("Valeria", "Con media alcanza. Y sin baches, por favor: esto no es cemento."), SIGUE,
    AUTO("Juguería La Selvática", "la camioneta del taller", CAMIONETA), SUBE("Subir a la camioneta"), {Op::Pick, nullptr, "Esperar a Valeria"}, {Op::Fragile, nullptr, "La caja se golpeó demasiado.", 45},
    IR("#Mercado Mangomarca", "Llevar las vacunas a Mangomarca", 18, EN_ESE), HABLAN, D("Valeria", "Cuarenta chicos en la cola. ¿Ves? Nadie pregunta quién manejó."),
    D("Mateo", "Mejor. Así no tengo que explicar nada."), D("Valeria", "A mí sí me puedes explicar. Cuando quieras."), SIGUE, FIN};
const Step Fa9[] = {  // Doscientos sesenta domingos
    HORA(10, 13), IR(CASA, "Visitar a mamá", 6), VIENE(CASA, "Carmen"), HABLAN,
    D("Carmen", "Llegas justo. Vamos al parque, que tu papá ya se adelantó y no quiere decir que nos está esperando."), SIGUE,
    ACOMPANA(), IR("#Parque Túpac Amaru", "Caminar con mamá al parque Túpac Amaru", 9, A_PIE), HABLAN,
    D("Carmen", "¿Sabes cuántos domingos hay en cinco años? Doscientos sesenta."), D("Mateo", "Ma..."), D("Carmen", "Este es el primero que no cuento."), SIGUE, FIN};
const Step Fa10[] = {  // Sillas con nombre
    IR(TALLER, "Ver al profesor Ramírez en el taller", 8), VIENE(TALLER, "Profesor Ramírez"), HABLAN,
    D("Profesor Ramírez", "Salazar. Los muchachos terminaron seis sillas y un comedor de San Carlos las compra. Me falta quien las lleve."), D("Mateo", "¿Las hicieron adentro?"),
    D("Profesor Ramírez", "Adentro se hacen. Afuera se sientan. Ese es todo el truco."), SIGUE,
    AUTO(TALLER, "la camioneta con las sillas", CAMIONETA), SUBE("Subir a la camioneta"), {Op::Fragile, nullptr, "Las sillas llegaron rotas.", 45},
    IR("#Mercado San Carlos", "Llevar las sillas al mercado San Carlos", 18, EN_ESE), D("Mateo", "Debajo de cada una hay un nombre tallado. El mío fue el primero."), FIN};
const Step Fa11[] = {  // Barro, agua y paciencia
    IR("#Mercado Mangomarca", "Ver al profesor Ramírez en Mangomarca", 8), VIENE("#Mercado Mangomarca", "Profesor Ramírez"), HABLAN,
    D("Profesor Ramírez", "Traigo a los muchachos a ver las ruinas y me falta un guía que llegue puntual."), D("Mateo", "Yo solo sé que están ahí."),
    D("Profesor Ramírez", "Así empieza todo el que sabe. Aquí ya vivía gente hace cientos de años. Barro, agua y paciencia. ¿Te suena?"), D("Mateo", "A mi mamá levantando el cuarto del fondo."), SIGUE,
    ACOMPANA(), IR("#Parque Sayhuite", "Caminar con el profesor al parque Sayhuite", 9, A_PIE), HABLAN, D("Profesor Ramírez", "El que construye deja algo. El que rompe, también. Tú ya conoces las dos."), SIGUE, FIN};
const char* const Q0[] = {"#Losa del barrio", "Bodega Doña Julia", "#Parque Túpac Amaru", "#Mercado La Unión", "Bar El Rinconcito", "#Óvalo de Bayóvar"};
const char* const Q1[] = {"#Óvalo de Bayóvar", "#Estación Santa Rosa", "Galería Canto Grande", "#Estación San Martín", "#Estación San Carlos"};
const char* const Q2[] = {"#Puente nuevo", "#Estación Caja de Agua", "#Parque Nicolini", "Minimarket Zárate", "#Parque Sayhuite", "#Mercado Mangomarca"};
const char* const Q3[] = {"#Plaza Mariscal Cáceres", "#Mercado 11 de enero", "#Plaza de Armas Cruz de Motupe", "#Quebrada de Canto Grande", "#Fin de la pista"};
const char* const Q4[] = {"#Plaza de Armas de Campoy", "Grifo Campoy", "#Mercado Niño Jesús de Campoy", "#Parque Sayhuite", "Grifo Zárate"};
#define PASOS(a) a, (int)(sizeof a / sizeof *a)
}  // namespace
const Mission kMission[] = {
    {"Un día cualquiera", CASA, "Traer el pan, jugar un rato y volver a casa.", P1, 0, 1}, {"El camino a casa", CASA, "Lo que pasó en el carro de papá.", P2, 0, 1}, {"Una noche difícil", CASA, "Se fue la luz. Hacen falta velas.", P3, 0, 1}, {"Nuevos recuerdos", CASA, "Una tarde en el mirador con papá y Lucero.", P4, 0, 1},
    {"Viejos conocidos", LOSA, "Chato, la losa y una gaseosa.", A1, 0, 2}, {"Una vuelta por el barrio", JULIA, "Caminar con Chato hasta el parque.", A2, 0, 2}, {"Nuevas amistades", "Paradero Los Halcones", "Kike invita.", A3, 0, 2}, {"Un favor complicado", "Paradero Los Halcones", "Un sobre que no se abre.", A4, 50, 2}, {"Consecuencias pequeñas", OVALO, "El suboficial Rojas quiere conversar.", A5, 0, 2}, {"Distanciamiento", LOSA, "El cumpleaños de Lucero.", A6, 0, 2},
    {"Una promesa", CASA, "Llevar a mamá al mercado y buscar trabajo.", B1, 20, 3}, {"Dinero fácil", "Grifo Bayóvar", "Llevar un carro de un sitio a otro.", B2, 0, 3}, {"Problemas en casa", CASA, "Papá no se puede levantar.", B3, 0, 3}, {"Una deuda pendiente", "Bar El Rinconcito", "Kike hizo un favor que nadie pidió.", B4, 80, 3}, {"Una amistad rota", LOSA, "Chato tiene otra propuesta.", B5, 0, 3}, {"El encargo equivocado", "Paradero Los Halcones", "Un furgón de repuestos.", B6, 250, 3}, {"El punto de quiebre", ESCALERA, "La bodega de la esquina.", B7, 0, 3}, {"Todo tiene consecuencias", JULIA, "La bodega está cerrada.", B8, 0, 3},
    {"Una llamada inesperada", CASA, "Kike necesita guardar unas cosas.", C1, 0, 4}, {"El último encuentro", ESCALERA, "En el mirador, cuando baje el sol.", C2, 0, 4}, {"La investigación", CASA, "Alguien junta las piezas.", C3, 0, 4}, {"Sin vuelta atrás", CASA, "Un bus al norte, o volver a casa.", C4, 0, 4}, {"El día de la detención", CASA, "Amanece.", C5, 0, 4},
    {"Nuevas caras", PENAL, "El primer día adentro.", E1, 0, 5}, {"Una conversación pendiente", PENAL, "Una carta para Doña Julia.", E2, 0, 5}, {"Lo que perdí", PENAL, "Una foto por correo.", E3, 0, 5}, {"Una visita familiar", PENAL, "Domingo de visita.", E4, 0, 5}, {"Un cambio de mentalidad", PENAL, "Desarmar la silla y volver a empezar.", E5, 0, 5}, {"Una oportunidad", PENAL, "La doctora Paredes trae noticias.", E6, 0, 5}, {"El último día", PENAL, "Despedirse también cuesta.", E7, 0, 5},
    {"Volver a casa", "#Estación Caja de Agua", "En tren, con Lucero.", F1, 0, 6}, {"Una habitación diferente", CASA, "Un cuarto propio en San Carlos.", F2, 0, 6}, {"Caminar de nuevo", CUARTO, "Mirar el barrio sin apuro.", F3, 0, 6}, {"El primer rechazo", CUARTO, "Buscar trabajo con la verdad por delante.", F4, 0, 6}, {"Un viejo conocido", "#Estación San Carlos", "Una carrerita en mototaxi.", F5, 20, 6}, {"No volver atrás", CUARTO, "Pedir disculpas y decir que no.", F6, 0, 6},
    {"Buscar oportunidades", TALLER, "Decirle la verdad a Don Hilario.", G1, 30, 7}, {"Primer día", TALLER, "Entregar un carro sin un rasguño.", G2, 0, 7}, {"Llegar a fin de mes", CUARTO, "Hoy es treinta.", G3, 0, 7}, {"Un favor familiar", CASA, "Llevar a papá a su control.", G4, 20, 7}, {"Viejas amistades", LOSA, "Una vuelta contra el reloj.", G5, 0, 7}, {"Una tarde tranquila", "Juguería La Selvática", "Alguien del colegio.", G6, 0, 7}, {"Problemas inesperados", TALLER, "Falta la caja de herramientas.", G7, 0, 7}, {"Seguir adelante", TALLER, "Una llave con nombre.", G8, 100, 7},
    {"Una llamada del pasado", CUARTO, "Kike salió.", I1, 0, 8}, {"El barrio habla", CASA, "Escuchar lo que se dice.", I2, 0, 8}, {"Una reunión incómoda", "Cevichería El Puerto", "El domingo, en la cevichería.", I3, 0, 8}, {"No es mi problema", "Paradero Los Halcones", "Le están cobrando a Chato.", I4, 0, 8}, {"Una conversación familiar", CASA, "Papá quiere hablar.", I5, 0, 8}, {"Cerrar una etapa", "Paradero Los Halcones", "Declarar. Y volver a la bodega.", I6, 0, 8},
    {"Una nueva oportunidad laboral", TALLER, "Don Hilario busca socio.", K1, 0, 9}, {"Un nuevo comienzo", TALLER, "Un letrero pintado a mano.", K2, 50, 9}, {"Un día en la ciudad", "#Estación San Carlos", "Un día sin pedir perdón a nadie.", K3, 0, 9}, {"Recuperar la confianza", CASA, "La combi de papá vuelve a la ruta.", K4, 60, 9}, {"Una celebración familiar", CASA, "Una torta que Mateo debe hace años.", K5, 0, 9}, {"Decisiones para el futuro", ESCALERA, "Lo que quieres, no lo que debes.", K6, 0, 9},
    {"Un nuevo día", CUARTO, "Desayuno y al taller.", N1, 0, 10}, {"Los pequeños detalles", CUARTO, "Un día de trabajo.", N2, 0, 10}, {"Una visita especial", TALLER, "Alguien llega en tren.", N3, 0, 10}, {"El lugar de siempre", CASA, "La losa del barrio.", N4, 0, 10}, {"Mirar hacia adelante", CASA, "Contar las luces.", N5, 0, 10}, {"La normalidad", JULIA, "Un día cualquiera.", N6, 500, 10}};
const int kMissions = (int)(sizeof kMission / sizeof kMission[0]);
const Favor kFavor[] = {{"Una vuelta con papá", "La combi se quedó sin cobrador.", Fa0, 25, 10, 16}, {"Un mandado de mamá", "Una olla para Don Hilario.", Fa1, 0, 10, 16}, {"Lucero sale tarde", "Seis cuadras de noche.", Fa2, 0, 32, 99},
                        {"Agua para la ladera", "El camión no sube hace tres días.", Fa3, 20, 33, 99}, {"La olla común", "Sesenta almuerzos en el cerro.", Fa4, 0, 34, 99}, {"El turno de Chato", "Tres carreras y una cuota.", Fa5, 27, 36, 99},
                        {"Nico sale hoy", "Alguien tiene que esperarlo.", Fa6, 0, 37, 99}, {"La pichanga", "Falta uno, como siempre.", Fa7, 0, 41, 99}, {"Las vacunas", "Valeria tiene media hora.", Fa8, 30, 42, 99},
                        {"260 domingos", "Visitar a mamá.", Fa9, 0, 44, 99}, {"Sillas con nombre", "El taller del profesor Ramírez.", Fa10, 60, 46, 99}, {"Barro y paciencia", "Las ruinas de Mangomarca.", Fa11, 0, 50, 99}};
const int kFavores = (int)(sizeof kFavor / sizeof kFavor[0]);
const Circuit kCircuit[] = {{"Vuelta a Bayóvar", PASOS(Q0), 300}, {"Próceres de punta a punta", PASOS(Q1), 500}, {"Zárate y Mangomarca", PASOS(Q2), 500}, {"Hasta el fin de la pista", PASOS(Q3), 700}, {"Campoy", PASOS(Q4), 500}};
const int kCircuits = 5;
const Spot kSpot[] = {{"Mirador de Huáscar", "De aquí se ve el distrito entero. Y de noche, más.", MIRADOR}, {"Escalera del cerro", "Doscientos escalones con vista.", ESCALERA}, {"Óvalo de Bayóvar", "Todo San Juan pasa por aquí.", OVALO}, {"Parque Zonal Huiracocha", "Sombra, patos y cometas.", "#Parque Zonal Huiracocha"},
                      {"Plaza de Armas de Campoy", "El otro lado del cerro.", "#Plaza de Armas de Campoy"}, {"Mangomarca", "Ya vivía gente aquí hace mil años.", "#Mercado Mangomarca"}, {"Malecón Checa", "El Rímac, cuando se deja mirar.", "#Malecón Checa"}, {"Puente nuevo", "La entrada de toda la vida.", "#Puente nuevo"},
                      {"Mercado de Canto Grande", "Aquí hay de todo. Y si no hay, lo traen mañana.", "#Mercado Municipal Canto Grande"}, {"Quebrada de Canto Grande", "Seca casi siempre. Casi.", "#Quebrada de Canto Grande"}, {"Fin de la pista", "El asfalto se rinde. El barrio, no.", "#Fin de la pista"}, {"Cruz de Motupe", "Arriba, el viento habla solo.", "#Cruz de Motupe alta"},
                      {"Mariátegui", "Las casas más altas ven amanecer primero.", "#Subida a Mariátegui"}, {"Plaza Mariscal Cáceres", "Emoliente a las seis, fulbito a las siete.", "#Plaza Mariscal Cáceres"}, {"Estación Bayóvar", "Última parada. O la primera, según de dónde vengas.", "#Estación Bayóvar"}, {"Parque Sayhuite", "Piedras viejas y banca nueva.", "#Parque Sayhuite"}};
const int kSpots = (int)(sizeof kSpot / sizeof kSpot[0]);
}  // namespace gp4
