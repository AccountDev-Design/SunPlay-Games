#include "game/player/gestures.h"
namespace gp4 {
namespace {
constexpr float kDeg = PI / 180;
// Centimetros y grados. Muneca derecha con x negativa (la derecha de quien se mueve).
struct Key {
  int16_t t;                          // centesimas de segundo
  int16_t py, pz, lean, twist, hx, hy;  // pelvis (altura y fondo), inclinacion, giro del pecho, cabeza (abajo y lado)
  int16_t rw, rx, ry, rz;             // peso (0..100) y punto de la muneca derecha
  int16_t lw, lx, ly, lz;
  int16_t kneel;
};
struct Clip {
  const Key* k;
  int n;
  bool loop;
};
const Key kPickUp[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {32, -34, -4, 34, 4, 22, 0, 70, -16, 56, 34, 60, 17, 66, 24, 70},
    {55, -62, -8, 64, 8, 14, 0, 100, -9, 9, 46, 90, 18, 46, 32, 100},
    {78, -63, -8, 66, 8, 14, 0, 100, -7, 5, 46, 90, 18, 46, 32, 100},
    {104, -40, -5, 38, 2, 12, 0, 100, -12, 58, 38, 70, 18, 62, 28, 80},
    {132, -6, 0, 12, -4, 24, -8, 100, -17, 104, 27, 20, 20, 92, 12, 10},
    {152, 0, 0, 4, -10, 16, -14, 90, -21, 95, 4, 0, 22, 92, 6, 0},
    {172, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kCheck[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {60, -58, -8, 44, 0, 22, 0, 100, -12, 24, 44, 90, 15, 26, 42, 100},
    {130, -58, -8, 48, 6, 24, 6, 100, -8, 20, 48, 90, 15, 30, 40, 100},
    {200, -57, -8, 42, -6, 20, -8, 100, -14, 27, 42, 90, 12, 21, 46, 100},
    {260, -58, -8, 46, 0, 23, 0, 100, -12, 24, 45, 90, 15, 26, 42, 100},
    {330, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kDoorPull[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {22, 0, 2, 5, 8, 12, 0, 100, -20, 104, 46, 0, 22, 92, 6, 0},
    {34, -1, 3, 7, 8, 12, 0, 100, -20, 103, 48, 0, 22, 92, 6, 0},
    {68, -2, -6, -3, -16, 4, -10, 100, -34, 104, 26, 10, 22, 96, 10, 0},
    {92, 0, 2, 4, -6, 0, -6, 70, -40, 108, 28, 0, 22, 92, 6, 0},
    {112, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kDoorPush[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {20, -1, 0, 4, 6, 4, 0, 100, -18, 112, 36, 0, 22, 92, 6, 0},
    {52, -2, 6, 12, 16, 0, 0, 100, -14, 114, 50, 0, 22, 92, 6, 0},
    {74, 0, 4, 6, 8, 0, 0, 80, -24, 112, 40, 0, 22, 92, 6, 0},
    {92, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kUse[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {24, 0, 0, 6, 8, 10, 0, 100, -18, 112, 44, 0, 22, 92, 6, 0},
    {42, 0, 0, 7, 9, 10, 0, 100, -16, 110, 47, 0, 22, 92, 6, 0},
    {72, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kFridge[] = {  // abre con la izquierda, mira, coge algo con la derecha, cierra y bebe
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 5, -8, 8, 0, 0, -22, 92, 6, 100, 18, 112, 46, 0},
    {62, -2, -5, 2, 14, 10, 6, 0, -22, 92, 6, 100, 42, 112, 28, 0},
    {95, -10, -2, 20, 10, 18, -8, 90, -14, 94, 46, 90, 44, 110, 28, 20},
    {125, -4, 0, 10, 0, 8, 0, 100, -16, 104, 34, 90, 44, 110, 28, 0},
    {155, 0, 0, 3, -6, 4, 0, 100, -14, 114, 28, 100, 20, 112, 44, 0},
    {185, 0, 0, -4, 0, -14, 0, 100, -6, 149, 21, 20, 22, 94, 8, 0},
    {240, 0, 0, -6, 0, -20, 0, 100, -5, 152, 21, 0, 22, 92, 6, 0},
    {285, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kDrink[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 4, 6, 10, 0, 100, -15, 110, 42, 0, 22, 92, 6, 0},
    {62, 0, 0, -3, 0, -12, 0, 100, -6, 149, 21, 0, 22, 92, 6, 0},
    {112, 0, 0, -6, 0, -20, 0, 100, -5, 153, 21, 0, 22, 92, 6, 0},
    {140, 0, 0, 3, 4, 8, 0, 100, -15, 112, 38, 0, 22, 92, 6, 0},
    {165, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kEat[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 6, 6, 14, 0, 100, -14, 110, 40, 80, 14, 108, 34, 0},
    {58, 0, 0, 8, 0, 6, 0, 100, -7, 147, 22, 80, 13, 112, 32, 0},
    {80, 0, 0, 4, 0, 8, 6, 100, -13, 126, 32, 80, 13, 112, 32, 0},
    {105, 0, 0, 8, 0, 6, 0, 100, -7, 147, 22, 80, 13, 112, 32, 0},
    {130, 0, 0, 3, 0, 4, -8, 90, -14, 118, 34, 60, 15, 108, 30, 0},
    {165, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kRemote[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {28, 0, 0, 2, 6, 6, 0, 100, -17, 112, 36, 0, 22, 92, 6, 0},
    {44, 0, 0, 3, 9, 2, 0, 100, -15, 122, 47, 0, 22, 92, 6, 0},
    {52, 0, 0, 3, 9, 2, 0, 100, -15, 119, 49, 0, 22, 92, 6, 0},
    {66, 0, 0, 2, 7, 0, 0, 100, -15, 122, 46, 0, 22, 92, 6, 0},
    {95, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kWardrobe[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {28, 0, 2, 5, 0, 6, 0, 100, -7, 118, 44, 100, 7, 118, 44, 0},
    {62, 0, -5, -3, 0, 2, 0, 100, -40, 118, 30, 100, 40, 118, 30, 0},
    {92, 0, 0, 6, 8, 4, -14, 100, -20, 138, 44, 60, 30, 116, 32, 0},
    {120, 0, 0, 6, -8, 4, 14, 100, -2, 138, 46, 60, 30, 116, 32, 0},
    {150, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kRummage[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {50, -58, -8, 46, 0, 22, 0, 100, -10, 28, 42, 100, 11, 30, 40, 100},
    {75, -58, -8, 50, 7, 24, 6, 100, -5, 16, 46, 100, 14, 32, 38, 100},
    {100, -57, -8, 48, -7, 24, -6, 100, -13, 32, 38, 100, 6, 17, 46, 100},
    {125, -58, -8, 46, 0, 22, 0, 100, -9, 24, 42, 100, 11, 28, 40, 100},
    {170, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kPin[] = {  // senala en el tablero, piensa y clava una nota
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {35, 0, 0, 2, 8, -4, -6, 100, -22, 146, 44, 0, 22, 92, 6, 0},
    {70, 0, 0, 2, 0, -4, 8, 100, -4, 152, 46, 0, 22, 92, 6, 0},
    {84, 0, 1, 3, 2, -4, 6, 100, -4, 152, 50, 0, 22, 92, 6, 0},
    {120, 0, 0, 0, 0, 4, 0, 100, -7, 142, 19, 70, 4, 118, 18, 0},
    {165, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kWash[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {20, 0, 0, 6, 0, 12, 0, 100, -17, 128, 40, 100, 17, 128, 40, 0},
    {36, 0, 0, 8, 0, 18, 0, 100, -11, 162, 10, 100, 11, 162, 10, 0},
    {50, 0, 0, 8, 0, 20, 6, 100, -6, 168, 6, 100, 13, 160, 8, 0},
    {66, 0, 0, 8, 0, 18, -6, 100, -13, 160, 8, 100, 6, 168, 6, 0},
    {84, 0, 0, 5, 0, 10, 0, 100, -18, 126, 38, 100, 18, 126, 38, 0},
    {110, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kPay[] = {  // saca del bolsillo y lo deja en el mostrador
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {22, 0, 0, 3, -8, 16, -10, 100, -22, 92, 3, 0, 22, 92, 6, 0},
    {38, 0, 0, 3, -6, 14, -6, 100, -21, 96, 8, 0, 22, 92, 6, 0},
    {68, 0, 0, 8, 10, 10, 0, 100, -12, 111, 47, 0, 22, 92, 6, 0},
    {84, 0, 0, 8, 10, 8, 0, 100, -12, 109, 48, 0, 22, 92, 6, 0},
    {120, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kGive[] = {  // entrega algo por encima del mostrador
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 4, 0, 14, 0, 90, -13, 108, 28, 90, 13, 108, 28, 0},
    {58, 0, 0, 9, 0, 2, 0, 100, -9, 116, 47, 100, 9, 116, 47, 0},
    {90, 0, 0, 8, 0, 0, 0, 100, -9, 116, 46, 100, 9, 116, 46, 0},
    {125, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kBag[] = {  // vacia la caja en una bolsa, a toda prisa
    {0, -3, 0, 16, 6, 24, 0, 100, -16, 100, 40, 100, 14, 112, 24, 0},
    {22, -4, 0, 20, 10, 26, 0, 100, -12, 96, 44, 100, 14, 112, 24, 0},
    {44, -2, 0, 12, -8, 14, 8, 100, 4, 116, 28, 100, 13, 110, 24, 0},
    {62, -2, 0, 12, -4, -4, 0, 100, -4, 112, 32, 100, 14, 112, 24, 0},
    {80, -3, 0, 16, 6, 24, 0, 100, -16, 100, 40, 100, 14, 112, 24, 0}};
const Key kThreat[] = {  // exige con el brazo por delante; mantiene el gesto
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {18, -4, 3, 7, 22, 2, -12, 100, -14, 140, 47, 40, 24, 100, 14, 0},
    {60, -5, 4, 8, 22, 3, -12, 100, -13, 137, 50, 40, 25, 102, 16, 0},
    {100, -4, 3, 7, 24, 1, -13, 100, -15, 142, 48, 40, 24, 100, 14, 0},
    {140, -5, 4, 9, 20, 3, -10, 100, -13, 138, 50, 40, 26, 104, 18, 0}};
const Key kWrite[] = {  // libreta en la izquierda y apunta con la derecha
    {0, 0, 0, 3, 0, 26, 0, 100, -4, 121, 28, 100, 9, 116, 27, 0},
    {30, 0, 0, 3, 0, 27, 2, 100, 0, 122, 29, 100, 9, 116, 27, 0},
    {55, 0, 0, 3, 0, 27, 3, 100, 4, 121, 29, 100, 9, 116, 27, 0},
    {70, 0, 0, 3, 0, 26, 0, 100, -4, 119, 28, 100, 9, 116, 27, 0},
    {125, 0, 0, 2, 2, 25, 1, 100, 2, 119, 29, 100, 9, 116, 27, 0},
    {190, 0, 0, 1, 0, -2, 0, 100, -8, 117, 26, 100, 10, 115, 26, 0},
    {260, 0, 0, 3, 0, 26, 0, 100, -4, 121, 28, 100, 9, 116, 27, 0}};
const Key kRadio[] = {  // habla por la radio del hombro
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 0, -6, 12, 26, 0, -22, 92, 6, 100, 13, 138, 15, 0},
    {90, 0, 0, 1, -6, 14, 28, 0, -22, 92, 6, 100, 13, 139, 15, 0},
    {150, 0, 0, 0, -4, 8, 20, 0, -22, 92, 6, 100, 13, 138, 15, 0},
    {185, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kPoint[] = {
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {24, 0, 0, 3, 14, 0, -10, 100, -19, 141, 50, 0, 22, 92, 6, 0},
    {40, 0, 0, 4, 16, 0, -12, 100, -18, 138, 51, 0, 22, 92, 6, 0},
    {58, 0, 0, 3, 14, 0, -10, 100, -20, 143, 50, 0, 22, 92, 6, 0},
    {95, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kBeckon[] = {  // venga, vamos
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {24, 0, 0, 0, -10, 0, -14, 100, -30, 130, 38, 0, 22, 92, 6, 0},
    {42, 0, 0, 0, -10, 0, -14, 100, -24, 148, 20, 0, 22, 92, 6, 0},
    {60, 0, 0, 0, -10, 0, -14, 100, -30, 130, 38, 0, 22, 92, 6, 0},
    {78, 0, 0, 0, -10, 0, -14, 100, -24, 148, 20, 0, 22, 92, 6, 0},
    {110, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kShove[] = {  // empujon con las dos manos
    {0, -3, 0, 6, 0, 0, 0, 100, -13, 124, 36, 100, 13, 124, 36, 0},
    {16, -6, -4, -4, 0, -4, 0, 100, -17, 122, 22, 100, 17, 122, 22, 0},
    {28, -4, 8, 20, 0, -4, 0, 100, -14, 130, 54, 100, 14, 130, 54, 0},
    {46, -3, 6, 14, 0, 0, 0, 100, -15, 126, 48, 100, 15, 126, 48, 0},
    {85, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kPush[] = {  // lo lleva agarrado por el pecho
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {22, -4, 4, 12, 0, 0, 0, 100, -13, 126, 46, 100, 13, 126, 46, 0},
    {42, -6, 7, 17, 5, -2, 0, 100, -12, 129, 50, 100, 13, 127, 46, 0},
    {64, -4, 4, 12, -3, 0, 0, 100, -13, 126, 46, 100, 12, 129, 49, 0},
    {84, -6, 7, 17, -5, -2, 0, 100, -13, 127, 46, 100, 12, 129, 50, 0},
    {106, -4, 4, 12, 0, 0, 0, 100, -13, 126, 46, 100, 13, 126, 46, 0}};
const Key kStumble[] = {  // de espaldas y sin equilibrio: los brazos buscan donde agarrarse
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {14, -5, -3, -13, 6, 12, 0, 90, -46, 128, 22, 80, 36, 108, 30, 0},
    {34, -9, -5, -20, -10, 16, 8, 100, -40, 150, 6, 100, 48, 124, 26, 0},
    {54, -5, -3, -12, 10, 12, -6, 100, -50, 122, 28, 100, 40, 152, 4, 0},
    {74, -9, -5, -19, -8, 16, 6, 100, -42, 148, 8, 100, 48, 122, 26, 0},
    {94, -5, -3, -13, 6, 12, 0, 100, -46, 128, 22, 100, 40, 150, 6, 0}};
const Key kHalt[] = {  // la palma por delante y la otra mano cerca de la cadera
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {20, -2, 2, 3, 12, -2, -6, 100, -19, 143, 47, 60, 24, 98, 2, 0},
    {55, -2, 3, 5, 12, -3, -6, 100, -18, 141, 50, 60, 24, 98, 2, 0},
    {90, -2, 2, 3, 10, -1, -5, 100, -20, 145, 47, 60, 25, 99, 3, 0},
    {125, -2, 3, 5, 13, -3, -7, 100, -18, 140, 50, 60, 24, 98, 2, 0},
    {160, -2, 2, 3, 12, -2, -6, 100, -19, 143, 47, 60, 24, 98, 2, 0}};
const Key kDraw[] = {  // a la cadera, y al frente con las dos manos
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {13, -3, 0, 3, -8, 8, 0, 100, -25, 99, -2, 60, 14, 112, 18, 0},
    {24, -4, 0, 4, -4, 4, 0, 100, -21, 108, 15, 90, 6, 114, 26, 0},
    {38, -4, 2, 5, 2, 0, 0, 100, -7, 131, 42, 100, 2, 129, 41, 0},
    {46, -4, 2, 5, 2, 0, 0, 100, -6, 134, 44, 100, 2, 132, 42, 0}};
const Key kHolster[] = {
    {0, -4, 2, 5, 2, 0, 0, 100, -6, 134, 44, 100, 2, 132, 42, 0},
    {18, -2, 0, 4, -4, 10, -8, 100, -21, 108, 14, 40, 14, 108, 20, 0},
    {34, -1, 0, 3, -8, 16, -14, 100, -25, 98, -2, 0, 22, 92, 6, 0},
    {52, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kScan[] = {  // otea con la mano de visera
    {0, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0},
    {30, 0, 0, 2, -16, 2, -22, 0, -22, 92, 6, 100, 10, 168, 16, 0},
    {85, 0, 0, 3, -20, 4, -34, 0, -22, 92, 6, 100, 9, 168, 17, 0},
    {140, 0, 0, 2, 18, 3, 32, 0, -22, 92, 6, 100, 12, 168, 16, 0},
    {190, 0, 0, 3, 22, 1, 38, 0, -22, 92, 6, 100, 12, 168, 16, 0},
    {225, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
const Key kTackle[] = {  // se lanza con los brazos por delante y lo sujeta
    {0, -3, 0, 8, 0, 0, 0, 100, -16, 112, 26, 100, 16, 112, 26, 0},
    {14, -14, 6, 30, 0, -16, 0, 100, -20, 108, 50, 100, 20, 108, 50, 0},
    {30, -18, 12, 38, 6, -20, 0, 100, -12, 112, 58, 100, 12, 112, 58, 20},
    {52, -12, 8, 24, 0, -10, 0, 100, -8, 118, 44, 100, 8, 118, 44, 0},
    {80, 0, 0, 0, 0, 0, 0, 0, -22, 92, 6, 0, 22, 92, 6, 0}};
#define CLIP(a, loop) {a, (int)(sizeof a / sizeof a[0]), loop}
const Clip* clip(Anim a) {
  static const Clip c[] = {CLIP(kPickUp, false), CLIP(kCheck, false), CLIP(kDoorPull, false), CLIP(kDoorPush, false), CLIP(kFridge, false), CLIP(kDrink, false), CLIP(kEat, false), CLIP(kRemote, false),
                           CLIP(kWardrobe, false), CLIP(kRummage, false), CLIP(kPin, false), CLIP(kWash, false), CLIP(kPay, false), CLIP(kGive, false), CLIP(kBag, true), CLIP(kThreat, true),
                           CLIP(kWrite, true), CLIP(kRadio, false), CLIP(kPoint, false), CLIP(kBeckon, false)};
  static const Clip use = CLIP(kUse, false);
  static const Clip shove[8] = {CLIP(kShove, false), CLIP(kPush, true), CLIP(kStumble, true), CLIP(kHalt, true), CLIP(kDraw, false), CLIP(kHolster, false), CLIP(kScan, false), CLIP(kTackle, false)};
  if (a == Anim::Use) return &use;
  if (a >= Anim::Shove && a <= Anim::Tackle) return &shove[(int)a - (int)Anim::Shove];
  return a >= Anim::PickUp && a <= Anim::Beckon ? &c[(int)a - (int)Anim::PickUp] : nullptr;
}
#undef CLIP
struct Mixed {
  float v[15];
};
Mixed at(const Clip& c, float t) {
  float q = t * 100;
  const float end = c.k[c.n - 1].t, from = c.loop ? c.k[1].t : 0;  // el bucle no vuelve a la entrada
  if (c.loop && q > end) q = from + fmodf(q - end, end - from);
  int i = 0;
  while (i + 2 < c.n && q > c.k[i + 1].t) ++i;
  const float u = smooth(c.k[i].t, c.k[i + 1].t, q);
  const int16_t *a = &c.k[i].t, *b = &c.k[i + 1].t;
  Mixed m;
  for (int k = 0; k < 15; ++k) m.v[k] = mix(a[k + 1], b[k + 1], u);
  return m;
}
// Tronco y brazos a partir de una postura clave
void body(Joints& j, float py, float pz, float lean, float twist, float hx, float hy) {
  auto& r = j.r;
  r[B_PELVIS].x += lean * .34f, r[B_SPINE].x += lean * .38f, r[B_CHEST].x += lean * .28f;
  r[B_SPINE].y += twist * .4f, r[B_CHEST].y += twist * .6f;
  r[B_HEAD].x += hx - lean * .55f, r[B_HEAD].y += hy - twist * .5f;
  j.move.y += py, j.move.z += pz;
}
float env(float t, float len, float in, float out) { return smooth(0, in, t) * (1 - smooth(len - out, len, t)); }  // entra y sale con suavidad
uint32_t mixBits(uint32_t a, uint32_t b) {
  a = (a ^ (b * 0x9E3779B9u)) * 0x85EBCA6Bu;
  return a ^ a >> 15;
}
}  // namespace
float gestureTime(Anim a) {
  if (a == Anim::SitDown) return .95f;
  if (a == Anim::StandUp) return .85f;
  if (a == Anim::Rise) return 1.6f;
  const Clip* c = clip(a);
  return !c || c->loop ? 0 : c->k[c->n - 1].t * .01f;
}
Joints gesture(Anim a, float t, uint32_t seed, float& kneel) {
  Joints j = idlePose(.7f, seed, false);
  const Clip* c = clip(a);
  if (!c) return j;
  const Mixed m = at(*c, t);
  body(j, m.v[0] * .01f, m.v[1] * .01f, m.v[2] * kDeg, m.v[3] * kDeg, m.v[4] * kDeg, m.v[5] * kDeg);
  const M4 ch = rig::chest(j);
  rig::arm(j, ch, 1, V3{m.v[7], m.v[8], m.v[9]} * .01f, .18f, m.v[6] * .01f);
  rig::arm(j, ch, 0, V3{m.v[11], m.v[12], m.v[13]} * .01f, .18f, m.v[10] * .01f);
  kneel = m.v[14] * .01f;
  return j;
}
Joints idlePose(float t, uint32_t seed, bool lively) {
  Joints j;
  auto& r = j.r;
  const float o = (float)(seed & 63) * .37f, br = sinF(t * 1.55f + o);
  // Descarga el peso en una pierna y luego en la otra
  const float w = clampf(1.7f * sinF(t * .42f + o), -1, 1);
  j.move = {.026f * w, -.012f - .004f * br - .006f * fabsf(w), 0};
  r[B_PELVIS] = {0, .02f * w, .045f * w};
  r[B_SPINE] = {.015f, 0, -.030f * w}, r[B_CHEST] = {.016f * br, 0, -.022f * w};
  r[B_HEAD] = {.02f + .02f * sinF(t * .63f + o), .26f * sinF(t * .37f + o) * smooth(-.2f, .4f, sinF(t * .21f + o)), .01f * w};
  r[B_ARM_L] = {.02f - .012f * br, 0, .10f + .008f * br}, r[B_ARM_R] = {.02f - .012f * br, 0, -.10f - .008f * br};
  r[B_FORE_L] = {-.20f, 0, -.08f}, r[B_FORE_R] = {-.20f, 0, .08f};
  if (!lively) return j;
  // De vez en cuando hace algo: cada persona lo suyo y a su ritmo
  const float slot = 9.f + (float)(seed % 5), q = t + o * 3;
  const int n = (int)(q / slot);
  const float u = q - (float)n * slot;
  const uint32_t h = mixBits(seed + 11, (uint32_t)n);
  const float len = 4.6f;
  if (u > len || (h & 3) == 0) return j;
  const float k = env(u, len, .55f, .55f), wob = sinF(u * 9);
  const M4 ch = rig::chest(j);
  switch ((h >> 4) % 6) {
    case 0:  // brazos cruzados
      rig::arm(j, ch, 1, {.075f, 1.205f, .185f}, .75f, k), rig::arm(j, ch, 0, {-.085f, 1.175f, .215f}, .75f, k);
      break;
    case 1:  // manos en la cintura
      rig::arm(j, ch, 1, {-.205f, 1.035f, .035f}, -1.05f, k), rig::arm(j, ch, 0, {.205f, 1.035f, .035f}, -1.05f, k);
      break;
    case 2:  // se rasca la nuca
      rig::arm(j, ch, 1, V3{-.095f + .012f * wob, 1.585f, -.02f}, -.7f, k), r[B_HEAD].x += .16f * k, r[B_HEAD].z += .08f * k;
      break;
    case 3:  // mira el reloj
      rig::arm(j, ch, 0, {.02f, 1.235f, .235f}, .6f, k), r[B_HEAD].x += .36f * k, r[B_HEAD].y *= 1 - k;
      break;
    case 4:  // mira a un lado y al otro
      r[B_HEAD].y = mix(r[B_HEAD].y, .75f * sinF(u * 1.4f), k), r[B_CHEST].y += .22f * sinF(u * 1.4f) * k;
      break;
    default:  // estira el cuello y los hombros
      r[B_HEAD].z += .26f * sinF(u * 1.7f) * k, r[B_ARM_L].x += .30f * k, r[B_ARM_R].x += .30f * k, r[B_CHEST].x -= .10f * k;
  }
  return j;
}
Joints talkPose(float t, uint32_t seed) {
  Joints j = idlePose(t, seed, false);
  auto& r = j.r;
  const float slot = 1.7f + .12f * (float)(seed % 4);
  const int n = (int)(t / slot);
  const float u = t - (float)n * slot, k = env(u, slot, .32f, .34f);
  uint32_t h = mixBits(seed + 5, (uint32_t)n);
  if (h % 8 == mixBits(seed + 5, (uint32_t)n - 1) % 8) ++h;  // no repite el gesto anterior
  const float b = sinF(u * 7.4f), c = sinF(u * 3.7f);
  r[B_HEAD].x += .05f * sinF(t * 4.1f) * (.4f + .6f * k);  // asiente al ritmo de lo que dice
  const M4 ch = rig::chest(j);
  auto R = [&](V3 p, float s) { rig::arm(j, ch, 1, p, s, k); };
  auto L = [&](V3 p, float s) { rig::arm(j, ch, 0, p, s, k); };
  switch (h % 8) {
    case 0: R({-.20f - .03f * c, 1.15f + .03f * b, .30f}, .1f), L({.20f + .03f * c, 1.15f - .03f * b, .30f}, .1f); break;        // explica con las dos manos
    case 1: R({-.17f, 1.20f + .045f * b, .36f}, .15f); break;                                                                    // remarca con una
    case 2: R({-.30f, 1.17f, .26f}, -.25f), L({.30f, 1.17f, .26f}, -.25f), r[B_HEAD].z += .12f * k, r[B_ARM_L].z += .06f * k, r[B_ARM_R].z -= .06f * k; break;  // se encoge de hombros
    case 3: R({-.02f, 1.27f, .175f}, .55f), r[B_HEAD].x += .06f * k; break;                                                      // mano al pecho
    case 4: L({.06f, 1.16f, .27f}, .4f), R({.01f, 1.19f + .025f * b, .30f}, .45f); break;                                        // cuenta con los dedos
    case 5: L({.23f, 1.24f + .05f * c, .33f}, 0), r[B_CHEST].y += .16f * k, r[B_HEAD].y += .16f * k; break;                      // senala a un lado
    case 6: R({-.09f, 1.45f, .16f + .015f * b}, .15f), r[B_HEAD].x += .10f * k; break;                                           // se toca la barbilla
    default: r[B_HEAD].x += .10f * b * k, r[B_CHEST].x += .04f * k; break;                                                       // escucha y asiente
  }
  return j;
}
Joints jumpPose(float t) {
  Joints j;
  auto& r = j.r;
  // Impulso con las piernas estiradas, rodillas arriba en lo alto y piernas que buscan el suelo al caer
  const float push = 1 - smooth(.04f, .20f, t), tuck = smooth(.06f, .30f, t) * (1 - smooth(.42f, .68f, t)), reach = smooth(.42f, .72f, t), sway = reach * .06f * sinF(t * 9);
  r[B_THIGH_L].x = -.95f * tuck - .28f * reach + .10f * push, r[B_THIGH_R].x = -.30f * tuck - .10f * reach + .22f * push;
  r[B_SHIN_L].x = 1.25f * tuck + .36f * reach + .06f, r[B_SHIN_R].x = .95f * tuck + .30f * reach + .10f * push + .06f;
  r[B_FOOT_L].x = .55f * push + .35f * tuck - .02f * reach, r[B_FOOT_R].x = .65f * push + .45f * tuck + .05f * reach;
  r[B_THIGH_L].z = .05f + .05f * reach, r[B_THIGH_R].z = -.05f - .05f * reach;
  r[B_SPINE].x = -.06f * push + .20f * tuck + .10f * reach, r[B_CHEST].x = .08f * tuck, r[B_HEAD].x = -.10f * tuck + .18f * reach;
  r[B_ARM_L] = {-.85f * push - .60f * tuck - .15f * reach + sway, 0, .22f + .38f * tuck + .62f * reach};
  r[B_ARM_R] = {-.50f * push - .35f * tuck - .15f * reach - sway, 0, -.22f - .38f * tuck - .62f * reach};
  r[B_FORE_L].x = -.95f * push - 1.05f * tuck - .45f * reach, r[B_FORE_R].x = -.95f * push - 1.05f * tuck - .45f * reach;
  return j;
}
Joints sitPose(float k) {
  // Primero se inclina y saca la cadera hacia atras; luego baja; al final endereza la espalda
  Joints j = idlePose(.7f, 0, false);
  const float down = smooth(.12f, .86f, k), back = smooth(.04f, .74f, k), lean = sinF(PI * smooth(0, 1, clampf(k * 1.02f, 0, 1)));
  j.move = {0, -.47f * down, -kSeatBack * back};
  body(j, 0, 0, .95f * lean * (1 - .25f * k), 0, .10f * lean, 0);
  const M4 ch = rig::chest(j);
  // Las manos acaban en los muslos
  const float h = smooth(.15f, .8f, k), y = mix(.80f, .585f, down), z = mix(.22f, -.12f, down);
  rig::arm(j, ch, 1, {-.155f, y, z}, .25f, h), rig::arm(j, ch, 0, {.155f, y, z}, .25f, h);
  return j;
}
Joints risePose(float k, V3 foot[2]) {
  // Boca arriba -> sentado con las rodillas dobladas -> en cuclillas -> de pie. Los pies se recogen hacia el cuerpo.
  const float sit = smooth(0, .34f, k), squat = smooth(.32f, .64f, k), up = smooth(.60f, 1, k);
  Joints j = idlePose(.7f, 0, false);
  auto& r = j.r;
  const float pitch = mix(mix(-1.50f, -.42f, sit), mix(.35f, 0, up), squat);
  j.move = {0, mix(mix(-.80f, -.84f, sit), mix(-.62f, 0, up), squat), mix(mix(-.15f, -.40f, sit), mix(-.10f, 0, up), squat)};
  r[B_PELVIS].x = pitch, r[B_SPINE].x = .30f * sit * (1 - up) + .30f * squat * (1 - up), r[B_CHEST].x = .20f * sit * (1 - up);
  r[B_HEAD].x = .15f * (1 - sit) - .35f * squat * (1 - up);
  const M4 ch = rig::chest(j);
  const float hold = smooth(.10f, .34f, k) * (1 - smooth(.44f, .62f, k));  // se apoya en las manos
  rig::arm(j, ch, 1, {-.26f, .09f, -.60f}, -.5f, hold), rig::arm(j, ch, 0, {.26f, .09f, -.60f}, -.5f, hold);
  const float knee = smooth(.42f, .60f, k) * (1 - smooth(.72f, .95f, k));  // y luego en la rodilla
  rig::arm(j, ch, 1, {-.14f, mix(.52f, .78f, up), .28f}, .2f, knee), rig::arm(j, ch, 0, {.14f, mix(.52f, .78f, up), .28f}, .2f, knee);
  for (int s = 0; s < 2; ++s) {
    const float lag = s ? smooth(.10f, .52f, k) : smooth(.04f, .40f, k);
    foot[s] = {s ? -.12f : .12f, .06f * sinF(PI * lag) * (lag > 0 && lag < 1 ? 1.f : 0.f), mix(.62f, s ? -.06f : .04f, lag)};
  }
  return j;
}
}  // namespace gp4
