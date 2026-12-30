#pragma once
// Catalogo de armas: 40 modelos inventados, cuatro familias de diez, y la pistola reglamentaria de los agentes, que no se vende. Formas de juguete, sin mecanismos: cada modelo es una receta
// de piezas sencillas. Con la misma receta la herramienta del PC hace la malla y la consola dibuja la silueta de la interfaz.
//
// El numero de un arma prolonga el de Gear (game/player/people.h): 1..3 es el equipo de siempre, luego vienen los objetos de cada
// gesto y desde kFirstArm, con sitio de sobra, estas. Ese numero va en la partida guardada: no se cambia.
#include <cstdint>
#include <initializer_list>
#include "gp4/math.h"
namespace gp4 {
constexpr int kFirstArm = 64, kArms = 41, kGearEnd = kFirstArm + kArms, kPistola = kFirstArm + 40;   // kPistola: la que lleva todo agente
enum class Family : uint8_t { Rifle, Smg, Shotgun, Projector, Pistol, Count };   // las cuatro primeras, en la armeria
constexpr int kShopFamilies = 4;
enum class From : uint8_t { Shop, Stash, Gift, Police };   // armeria, escondite del mundo, regalo de un contacto o caida a un agente

struct ArmDef {
  const char* name;
  uint16_t price;                                  // en la armeria; de las demas, su valor al venderlas
  From from;
  // Manejo (de juego: no representa a ninguna arma real)
  uint8_t dmg;                                     // por proyectil; un vecino aguanta 60
  float gap;                                       // segundos entre disparos
  uint8_t shots;                                   // proyectiles de cada disparo
  float spread;
  uint8_t pack;                                    // cargas que trae; como mucho se llevan tres veces mas
  bool repeat, hot;                                // dispara mientras se mantiene el boton; color
  // Receta: estilo de cada parte, medidas en centimetros y colores
  uint8_t body, barrel, mag, stock, top, glow;
  uint8_t len, tall, out, bore, mlen, slen;        // cuerpo (largo y alto), canon (largo y diametro), cargador y culata
  uint8_t c0, c1, c2, c3;                          // cuerpo, guarnicion, metal y luz
};
extern const ArmDef kArm[kArms];
extern const char* const kFamily[(int)Family::Count];
inline bool isArm(int g) { return g >= kFirstArm && g < kGearEnd; }
inline const ArmDef& arm(int g) { return kArm[g - kFirstArm]; }
inline Family familyOf(int g) { return (Family)((g - kFirstArm) / 10); }
constexpr int armId(Family f, int k) { return kFirstArm + (int)f * 10 + k; }

// Pieza: centro y tamano en metros. Espacio del arma: +X al frente, +Y arriba, +Z a la derecha; el origen, en la mano.
enum class Bit : uint8_t { Box, Tube, Disc, Pan };  // Tube: a lo largo de X, sy y sz diametros de atras y de delante. Disc: canto a los lados. Pan: tumbado
struct Prim {
  Bit k;
  uint8_t color;
  bool small;                                      // detalle: de lejos no se dibuja
  V3 c, s;
  float tilt;                                      // giro alrededor de Z, en radianes
};
constexpr int kMaxPrims = 30;
int buildArm(const ArmDef& d, Prim* out);          // piezas de un modelo
extern const uint8_t kArmColor[16][3];
constexpr int kGlowFrom = 11;                      // desde este color, la pieza da luz
float armReach(const ArmDef& d);                   // de la mano a la punta
}  // namespace gp4
