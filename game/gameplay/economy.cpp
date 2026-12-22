#include "game/gameplay/economy.h"
#include <algorithm>
namespace gp4 {
const ItemInfo kItem[(int)Item::Count] = {{"Agua", 3, 10}, {"Bocadillo", 8, 25}, {"Botiquín", 60, 100}, {"Bidón de gasolina", 40, 0}, {"Café", 4, 12}, {"Menú del día", 22, 60}};
const Outfit kOutfit[kOutfits] = {{"Camisa de siempre", 0, 0, 0},   {"Playa", 45, 4, 2},        {"Coral", 60, 1, 3},       {"Noche en el puerto", 120, 7, 1},
                                  {"Verano limón", 70, 5, 5},       {"Deportivo azul", 85, 3, 4}, {"Trabajo", 55, 9, 6},    {"Blanco y arena", 95, 2, 5},
                                  {"Verde manglar", 75, 6, 3},      {"Gala", 260, 11, 1}};
void Economy::reset() { *this = Economy{}; money = 150; }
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
int Economy::addCar(CarKind k, int paint) {
  for (int i = 0; i < kGarage; ++i)
    if (!garage[i].on) {
      garage[i] = OwnedCar{};
      garage[i].on = true, garage[i].kind = (uint8_t)k, garage[i].paint = (uint8_t)paint;
      return i;
    }
  return -1;
}
int repairCost(const Vehicle& c) { return c.health > 99 ? 0 : (int)((100 - c.health) * (1.2f + carTune(c.kind).price * .00025f)) + 5; }
int fuelCost(const Vehicle& c, float to) { return (int)ceilf(fmaxf(0, to - c.fuel) * carTune(c.kind).tank * 1.6f); }
}  // namespace gp4
