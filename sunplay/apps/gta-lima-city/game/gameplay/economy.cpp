#include "game/gameplay/economy.h"
#include <algorithm>
namespace gp4 {
const ItemInfo kItem[(int)Item::Count] = {{"Agua", 3, 10}, {"Pan con chicharrón", 8, 25}, {"Botiquín", 60, 100}, {"Galón de gasolina", 40, 0}, {"Emoliente", 3, 12}, {"Menú casero", 12, 60}};
const GoodInfo kGood[(int)Good::Count] = {{"Teléfono usado", 45}, {"Reloj", 80}, {"Cadena dorada", 120}, {"Audífonos", 30}, {"Cámara", 95}, {"Lentes de sol", 25}, {"Encendedor grabado", 14}, {"Radio de patrulla", 140}};
const Outfit kOutfit[kOutfits] = {{"Ropa de siempre", 0, 0, 0},   {"Pichanga", 35, 12, 7},       {"Polo del mercado", 25, 13, 3}, {"Casaca negra", 110, 22, 11},
                                  {"Domingo", 60, 15, 12},            {"Azul de taller", 55, 19, 2}, {"Buzo de trabajo", 45, 9, 9},   {"Camisa buena", 85, 24, 3},
                                  {"Verde y yute", 65, 18, 8},       {"Matrimonio", 220, 6, 11}};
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
