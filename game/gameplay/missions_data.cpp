// Historia original de GTA Retro P4: Bahia Aurora, un pueblo grande que cambia de manos.
#include <cstring>
#include "game/gameplay/missions.h"
namespace gp4 {
const Character& character(const char* n) {
  static const Character C[] = {{"Inés", {3, 12, 1, 3, 3, .97f}},   {"Toño", {5, 9, 6, 1, 5, 1.05f}},  {"Clara", {6, 2, 4, 5, 1, .98f}},  {"Salina", {8, 7, 1, 6, 2, 1.04f}},
                                {"Doctora Vega", {9, 2, 2, 1, 4, .99f}}, {"Nando", {4, 5, 3, 2, 6, 1.f}},  {"Vecina", {7, 10, 5, 4, 2, .95f}}, {"Registro", {2, 11, 1, 2, 1, 1.f}}};
  for (const Character& c : C)
    if (!strcmp(c.name, n)) return c;
  static Character other;
  other = {n, randomLook((uint32_t)n[0] * 31 + (uint32_t)n[1])};
  return other;
}
namespace {
constexpr int car(CarKind k, int paint) { return (int)k | paint << 8; }
const Step S0[] = {
    {Op::Cast, "Café Nube", "Inés"},
    {Op::Talk, "Habla con Inés en la puerta del Café Nube", nullptr},
    {Op::Say, "Inés", "¡Dani! Tres años fuera y apareces a la hora del café."},
    {Op::Say, "Dani", "He vuelto por la mensajería de la familia. ¿Queda algo?"},
    {Op::Say, "Inés", "Queda el nombre, Mensajería Marea, y un montón de facturas."},
    {Op::Say, "Inés", "Toño guardó vuestra furgoneta en su taller. Llévate mi compacto."},
    {Op::Car, "Café Nube", "el compacto de Inés", 0, 0, car(CarKind::Hatch, 6)},
    {Op::Board, "Sube al compacto naranja con F", nullptr},
    {Op::Say, "Dani", "Sigue la línea del mapa. Con el ratón miro alrededor."},
    {Op::Go, "Taller Rueda Libre", "Ve al Taller Rueda Libre", 13, 0, GF_OWN | GF_STOP},
    {Op::Cast, "Taller Rueda Libre", "Toño"},
    {Op::Talk, "Baja del coche y habla con Toño", nullptr},
    {Op::Say, "Toño", "¡La sangre nueva de Marea! La furgoneta arranca... casi siempre."},
    {Op::Say, "Toño", "Vuelve cuando quieras y salimos a repartir."},
    {Op::End}};
const Step S1[] = {
    {Op::Cast, "Taller Rueda Libre", "Toño"},
    {Op::Talk, "Habla con Toño en el taller", nullptr},
    {Op::Say, "Toño", "Tres paquetes, tres direcciones. La gente aún se acuerda de vosotros."},
    {Op::Car, "Taller Rueda Libre", "la furgoneta", 0, 0, car(CarKind::Van, 1)},
    {Op::Board, "Sube a la furgoneta", nullptr},
    {Op::Timer, nullptr, "Los paquetes llegaron tarde.", 390},
    {Op::Go, "Gimnasio Pulso", "Primer paquete: Gimnasio Pulso", 13, 0, GF_OWN | GF_STOP},
    {Op::Say, "Dani", "Uno. Quedan dos."},
    {Op::Go, "Súper Bahía", "Segundo paquete: Súper Bahía", 13, 0, GF_OWN | GF_STOP},
    {Op::Say, "Dani", "Dos. El último es para el hospital."},
    {Op::Go, "Hospital Santa Clara", "Último paquete: Hospital Santa Clara", 13, 0, GF_OWN | GF_STOP},
    {Op::NoTimer},
    {Op::Say, "Dani", "Mensajería Marea vuelve a estar en la calle."},
    {Op::End}};
const Step S2[] = {
    {Op::Cast, "Taller Rueda Libre", "Toño"},
    {Op::Talk, "Habla con Toño", nullptr},
    {Op::Say, "Toño", "Una clienta dejó su todoterreno en la Gasolinera Norte. Tráelo entero."},
    {Op::Say, "Toño", "Entero, Dani. Cada arañazo sale de mi bolsillo."},
    {Op::Car, "Gasolinera Norte", "el todoterreno", 0, 0, car(CarKind::Suv, 3)},
    {Op::Go, "Gasolinera Norte", "Ve a la Gasolinera Norte", 22},
    {Op::Board, "Sube al todoterreno verde", nullptr},
    {Op::Fragile, nullptr, "El todoterreno quedó demasiado dañado.", 62},
    {Op::Go, "Taller Rueda Libre", "Lleva el todoterreno al taller sin golpes", 13, 0, GF_OWN | GF_STOP},
    {Op::Say, "Toño", "Ni una marca. Si algún día te aburres, aquí hay trabajo."},
    {Op::End}};
const Step S3[] = {
    {Op::Cast, "#Plaza del Reloj", "Clara"},
    {Op::Talk, "Habla con Clara en la Plaza del Reloj", nullptr},
    {Op::Say, "Clara", "Soy Clara, del Diario de la Bahía. El Grupo Salina compra medio puerto."},
    {Op::Say, "Clara", "Necesito fotos y a mí ya me conocen. Tú solo repartes paquetes."},
    {Op::Photo, "@1780,650", "Fotografía las grúas del puerto (E)", 150, 14},
    {Op::Say, "Dani", "Grúas nuevas. Demasiadas para un puerto que dicen que cierra."},
    {Op::Photo, "@1912,527", "Fotografía los depósitos (E)", 110, 7},
    {Op::Say, "Clara", "¡Perfecto! Tráelas a la plaza y te invito a algo."},
    {Op::Go, "#Plaza del Reloj", "Vuelve con Clara", 5, 0, GF_FOOT},
    {Op::Say, "Clara", "Con esto ya puedo preguntar. Y a alguien no le va a gustar."},
    {Op::End}};
const Step S4[] = {
    {Op::Cast, "#Plaza del Reloj", "Clara"},
    {Op::Talk, "Habla con Clara", nullptr},
    {Op::Say, "Clara", "Salina sale ahora del Banco Austral en su deportivo negro."},
    {Op::Say, "Clara", "Averigua adónde va. Ni pegado ni perdido."},
    {Op::Go, "Banco Austral", "Ve en coche al Banco Austral", 45, 0, GF_CAR},
    {Op::Tail, "Banco Austral", "@1700,790", 11, 120, car(CarKind::Sport, 4)},
    {Op::Say, "Dani", "El muelle viejo. Aquí está el almacén de mi familia..."},
    {Op::Say, "Dani", "No quieren el puerto: quieren el terreno de Marea."},
    {Op::End}};
const Step S5[] = {
    {Op::Cast, "Café Nube", "Inés"},
    {Op::Talk, "Habla con Inés", nullptr},
    {Op::Say, "Inés", "Encontré la escritura de tus abuelos. ¡El almacén es vuestro!"},
    {Op::Say, "Inés", "Pero el registro está al otro lado del monte y cierra ya."},
    {Op::Go, "@694,491", "Ve a la salida oeste con un vehículo", 16, 0, GF_CAR},
    {Op::Checks, nullptr, "Cruza el monte antes de que cierren", 170, 0, 0},
    {Op::Say, "Dani", "¡Por los pelos! Registrada y sellada."},
    {Op::End}};
const Step S6[] = {
    {Op::Cast, "Hospital Santa Clara", "Doctora Vega"},
    {Op::Talk, "Habla con la doctora Vega en el hospital", nullptr},
    {Op::Hour, nullptr, nullptr, 21, 3},
    {Op::Weather, nullptr, nullptr, 9, 0, (int)Sky::Storm},
    {Op::Say, "Doctora Vega", "La tormenta cortó la radio y hay una vecina enferma en el monte."},
    {Op::Say, "Doctora Vega", "Nos falta conductor. Coge la ambulancia, yo voy contigo."},
    {Op::Car, "Hospital Santa Clara", "la ambulancia", 0, 0, car(CarKind::Ambulance, 0)},
    {Op::Board, "Sube a la ambulancia", nullptr},
    {Op::Pick, nullptr, "Espera a la doctora", 0, 0, 0},
    {Op::Timer, nullptr, "Llegasteis demasiado tarde.", 260},
    {Op::Go, "@330,330", "Lleva a la doctora a la casa del monte", 14, 0, GF_OWN | GF_STOP},
    {Op::NoTimer},
    {Op::Drop, "@326,322", nullptr, 0, 0, 0},
    {Op::Say, "Doctora Vega", "A tiempo. Esta ciudad te debe una, Dani."},
    {Op::Weather, nullptr, nullptr, 6, 0, (int)Sky::Clear},
    {Op::End}};
const Step S7[] = {
    {Op::Cast, "Café Nube", "Inés"},
    {Op::Talk, "Habla con Inés en el Café Nube", nullptr},
    {Op::Say, "Inés", "Esta tarde votan el futuro del muelle. Si vamos todos, no pueden cerrarlo."},
    {Op::Hour, nullptr, nullptr, 16, 18},
    {Op::Car, "Café Nube", "la furgoneta de Marea", 0, 0, car(CarKind::Suv, 2)},
    {Op::Board, "Sube al todoterreno azul", nullptr},
    {Op::Pick, nullptr, "Espera a Inés", 0, 0, 0},
    {Op::Cast, "Taller Rueda Libre", "Toño", 0, 0, 1},
    {Op::Go, "Taller Rueda Libre", "Recoge a Toño en el taller", 13, 0, GF_OWN | GF_STOP},
    {Op::Pick, nullptr, "Espera a Toño", 0, 0, 1},
    {Op::Say, "Toño", "He cerrado el taller. Es la primera vez en veinte años."},
    {Op::Cast, "#Plaza del Reloj", "Clara", 0, 0, 2},
    {Op::Go, "#Plaza del Reloj", "Recoge a Clara en la Plaza del Reloj", 30, 0, GF_OWN | GF_STOP},
    {Op::Pick, nullptr, "Espera a Clara", 0, 0, 2},
    {Op::Say, "Clara", "Sale hoy en portada, con tus fotos."},
    {Op::Go, "#Parque del Muelle", "Llevad la noticia al Parque del Muelle", 30, 0, GF_OWN | GF_STOP},
    {Op::Drop, "#Parque del Muelle", nullptr, 0, 0, 0},
    {Op::Drop, "#Parque del Muelle", nullptr, 0, 0, 1},
    {Op::Drop, "#Parque del Muelle", nullptr, 0, 0, 2},
    {Op::Say, "Inés", "Mira cuánta gente. El muelle se queda."},
    {Op::Say, "Dani", "Y Mensajería Marea también. Mañana hay reparto."},
    {Op::End}};

const float C0[][2] = {{628, 472}, {512, 514}, {385, 506}, {274, 424}, {427, 408}, {376, 303}, {205, 335}};
const float C1[][2] = {{1110, 640}, {1110, 740}, {1200, 830}, {1330, 850}, {1330, 700}, {1330, 560}, {1220, 480}, {1110, 520}};
const float C2[][2] = {{900, 900}, {1050, 900}, {1250, 890}, {1450, 890}, {1650, 860}, {1780, 780}};
const float C3[][2] = {{628, 472}, {448, 523}, {274, 424}, {425, 340}, {205, 335}, {149, 151}, {380, 112}, {592, 122}, {775, 105}};
}  // namespace
const Mission kMission[] = {
    {"De vuelta en la bahía", "Café Nube", "Dani regresa a Bahía Aurora.", S0, 200, 0},
    {"Primer reparto", "Taller Rueda Libre", "La furgoneta de la familia vuelve a la calle.", S1, 350, 1},
    {"Ni un arañazo", "Taller Rueda Libre", "Un favor para Toño.", S2, 450, 1 | 2},
    {"Tres fotos y un café", "#Plaza del Reloj", "Clara investiga las obras del puerto.", S3, 500, 1 | 2},
    {"El deportivo negro", "#Plaza del Reloj", "Seguir a Salina sin que lo note.", S4, 650, 1 | 2 | 8},
    {"Antes de que cierren", "Café Nube", "La escritura tiene que llegar hoy.", S5, 800, 1 | 2 | 8 | 16},
    {"Noche de tormenta", "Hospital Santa Clara", "Hace falta alguien al volante.", S6, 900, 1 | 2 | 4},
    {"La bahía es de todos", "Café Nube", "El muelle no se vende.", S7, 2500, 127}};
const int kMissions = (int)(sizeof kMission / sizeof kMission[0]);
const Circuit kCircuit[] = {{"Subida del monte", C0, 7, 62, 150, 400}, {"Vuelta al centro", C1, 8, 85, 220, 500}, {"Paseo del Mar", C2, 6, 75, 205, 450}, {"Gran travesía", C3, 9, 118, 260, 900}};
const int kCircuits = 4;
const Spot kSpot[] = {{"El faro", "La luz más vieja de la bahía.", 1912, 905},
                      {"Mirador del monte", "Desde aquí se ve toda Bahía Aurora.", 260, 240},
                      {"Plaza del Reloj", "Aquí queda todo el mundo.", 1154, 540},
                      {"Parque de los Olmos", "Sombra y silencio.", 1101, 278},
                      {"Parque del Muelle", "El muelle que no se vende.", 1674, 842},
                      {"Canchas del Norte", "Siempre falta uno para el equipo.", 1500, 141},
                      {"Jardín del Este", "Buenas vistas del puerto.", 1853, 289},
                      {"Plaza de los Mercados", "Todo se compra y se vende aquí.", 849, 662},
                      {"La playa", "Arena, sombrillas y agua tibia.", 1180, 925},
                      {"Las grúas", "De noche parecen jirafas.", 1780, 650}};
const int kSpots = (int)(sizeof kSpot / sizeof kSpot[0]);
}  // namespace gp4
