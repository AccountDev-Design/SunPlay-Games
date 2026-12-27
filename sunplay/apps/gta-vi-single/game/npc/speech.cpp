#include "game/npc/speech.h"
namespace gp4 {
#define G(name, ...) static const char* const name[] = {__VA_ARGS__}
G(kHello, "Buenas.", "¿Qué tal?", "Buen día.", "Hola, ¿todo bien?", "¿Qué hubo?");
G(kHelloFriend, "¡Mira quién anda por acá!", "¡Qué gusto verte otra vez!", "Hola, justo me acordaba de ti.");
G(kChat, "¿Viste cómo está el tráfico? Ya mejor me voy caminando.", "Dicen que van a cerrar el muelle viejo. Una lástima.", "En el Café Colibrí hacen el mejor cortado de la bahía.", "Subieron la renta otra vez. No hay quien aguante.",
  "Mi prima trabaja en el puerto. Dice que de noche hay barcos raros.", "Este fin de semana me voy al mirador, a ver si se me quita el ruido de la cabeza.", "Si vas por la autopista, sal temprano. Después de las cinco no se mueve nadie.", "¿Ya probaste los mariscos del Farallón? Hazme caso.",
  "El varadero del sur siempre tiene luz de noche. Me da curiosidad.", "Ayer vi un pelícano robarse un sándwich entero.", "Con este calor, hasta las palmeras buscan sombra.", "Estoy ahorrando para una lancha. Voy por el ancla.");
G(kChatAnswer, "¿En serio? No tenía idea.", "Así es esta ciudad.", "Jajá, tienes toda la razón.", "Eso mismo digo yo.", "Uf, ni me lo recuerdes.", "Pues habrá que ir.");
G(kRain, "Justo hoy dejé el paraguas en casa.", "Cuando llueve así, la ciudad parece otra.", "Mejor me meto en algún lado.");
G(kNight, "A esta hora solo quedamos los de siempre.", "De noche los letreros hacen compañía.", "¿Tú tampoco duermes?");
G(kBeach, "El agua está perfecta hoy.", "Vengo por la playa y me quedo por la brisa.", "Cuidado con la arena, quema.");
G(kWoods, "Aquí arriba se respira distinto.", "Si sigues el camino, llegas al mirador.", "Anoche escuché búhos toda la madrugada.");
G(kJob, "Voy tarde al trabajo, hablamos luego.", "Salgo a las seis, si llego viva la semana.", "Doble turno otra vez.", "Hoy me toca cerrar a mí.");
G(kClose, "Oye, un poco de espacio.", "¿Se te perdió algo?", "Ey, muy cerca.", "Con permiso.");
G(kBlocked, "¿Me dejas pasar?", "Estás en medio del camino.", "Permiso, por favor.");
G(kFollowed, "¿Me estás siguiendo?", "Llevas rato detrás de mí. ¿Qué quieres?", "Deja de seguirme.");
G(kLeave, "Mejor me voy.", "No quiero problemas.", "Hasta aquí.");
G(kHelp, "¡Que alguien me ayude!", "¡Oigan, esta persona me está molestando!", "¡Ayuda!");
G(kLook, "¿Nos conocemos?", "Bonito día, ¿no?", "Mmm.");
G(kScared, "¡Ay, no, no, no!", "¡Vámonos de aquí!", "¡Corran!", "¡Cuidado!");
G(kHurt, "¡Ay! ¿Qué te pasa?", "¡Me lastimaste!", "¡Oye!");
G(kCrash, "¡Mira lo que hiciste!", "¡Mi coche!", "¿Pero no miras por dónde vas?");
G(kHonk, "¡Muévete, hombre!", "¡Dale, que está en verde!", "¡No tengo todo el día!");
G(kRobbed, "¡Mi coche! ¡Se llevan mi coche!", "¡Vuelve acá!", "¡Llévatelo, pero no me hagas nada!");
G(kGrudge, "Tú otra vez no.", "Me acuerdo de ti. Aléjate.", "No tengo nada que hablar contigo.");
G(kThanks, "¡Gracias, de verdad!", "Te debo una.", "Qué amable.");
G(kGoodbye, "Cuídate.", "Nos vemos por ahí.", "Que te vaya bien.");
G(kHalt, "¡Alto ahí!", "¡Policía, no se mueva!", "¡Las manos donde pueda verlas!", "¡Deténgase!");
G(kBackup, "Central, necesito apoyo.", "Va hacia el sur, lo perdemos.", "Rodeen la cuadra.");
G(kCalm, "Circule, por favor.", "Todo en orden por aquí.", "Buenas noches, tenga cuidado.");
#undef G
#define L(a) {a, (int)(sizeof a / sizeof *a)}
const SayGroup kSay[(int)Say::Count] = {L(kHello), L(kHelloFriend), L(kChat), L(kChatAnswer), L(kRain), L(kNight), L(kBeach), L(kWoods), L(kJob), L(kClose), L(kBlocked), L(kFollowed), L(kLeave), L(kHelp), L(kLook),
                                        L(kScared), L(kHurt), L(kCrash), L(kHonk), L(kRobbed), L(kGrudge), L(kThanks), L(kGoodbye), L(kHalt), L(kBackup), L(kCalm)};
#undef L
const char* sayLine(Say s, uint32_t dice) { return kSay[(int)s].line[(dice * 2654435761u >> 16) % (uint32_t)kSay[(int)s].n]; }
}  // namespace gp4
