#include "game/gameplay/economy.h"
#include <algorithm>
namespace gp4 {
const ItemInfo kItem[(int)Item::Count] = {{"Agua", 3, 10}, {"Sándwich", 8, 25}, {"Botiquín", 60, 100}, {"Lata de gasolina", 40, 0}, {"Café", 4, 12}, {"Menú del día", 22, 60}};
const GoodInfo kGood[(int)Good::Count] = {{"Teléfono usado", 45}, {"Reloj", 80}, {"Cadena dorada", 120}, {"Audífonos", 30}, {"Cámara", 95}, {"Lentes de sol", 25}, {"Encendedor grabado", 14}, {"Radio de patrulla", 140}};
const Outfit kOutfit[kOutfits] = {{"Ropa de siempre", 0, 0, 0},   {"Playa", 45, 12, 7},        {"Coral", 60, 13, 3},       {"Noche en el puerto", 120, 22, 11},
                                  {"Verano limón", 70, 15, 12},       {"Azul marino", 85, 19, 2}, {"Trabajo", 55, 9, 9},    {"Blanco y arena", 95, 24, 3},
                                  {"Verde manglar", 75, 18, 8},      {"Gala", 260, 6, 11}};
void Economy::reset() { *this = Economy{}; money = 180; }
bool Economy::pay(int n) {
  if (money < n) return false;
  money -= n, spent += n;
  lastChange = -n, changeT = 3;
  return true;
}
void Economy::earn(int n) {
  const int d = std::min(debt, n / 2);  // la mitad de lo ganado salda la deuda
  debt -= d;
  money += n - d, earned += n;
  lastChange = n - d, changeT = 3;
}
void Economy::fine(int n) {
  const int k = std::min(money, n);
  money -= k, debt += n - k, fines += n;
  lastChange = -n, changeT = 3;
}
int Economy::worth() const {
  int n = 0;
  for (int i = 0; i < (int)Good::Count; ++i) n += goods[i] * kGood[i].price;
  return n;
}
int Economy::addCar(ModelKind k, int paint) {
  for (int i = 0; i < kGarage; ++i)
    if (!garage[i].on) {
      garage[i] = OwnedCar{};
      garage[i].on = true, garage[i].kind = (uint8_t)k.k, garage[i].model = k.model, garage[i].paint = (uint8_t)paint;
      return i;
    }
  return -1;
}
int repairCost(const Vehicle& c) { return c.health > 99 ? 0 : (int)((100 - c.health) * (1.2f + carTune(c.kind).price * .00025f)) + 5; }
int fuelCost(const Vehicle& c, float to) { return (int)ceilf(fmaxf(0, to - c.fuel) * carTune(c.kind).tank * 1.6f); }
}  // namespace gp4
