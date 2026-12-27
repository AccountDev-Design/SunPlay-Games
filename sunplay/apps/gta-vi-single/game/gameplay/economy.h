#pragma once
// Dinero, objetos, ropa y vehiculos propios.
#include "game/player/people.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
enum class Item : uint8_t { Water, Snack, Kit, Fuel, Coffee, Meal, Count };
struct ItemInfo {
  const char* name;
  int price, heal;
};
extern const ItemInfo kItem[(int)Item::Count];
struct Outfit {
  const char* name;
  int price;
  uint8_t top, bottom;  // colores de People (0 = original)
};
constexpr int kOutfits = 10;
extern const Outfit kOutfit[kOutfits];
struct OwnedCar {
  uint8_t kind = 0, paint = 0;
  uint16_t model = kNoModel;  // en el catalogo
  ModelKind what() const { return {(CarKind)kind, model}; }
  bool on = false, tuned = false;
  float health = 100, fuel = 1;
};
class Economy {
 public:
  static constexpr int kGarage = 8;
  void reset();
  bool pay(int amount);       // false si no alcanza
  void earn(int amount);
  void fine(int amount);      // multa: puede dejar deuda, que se descuenta de lo que se gane
  int money = 0, bank = 0, debt = 0;
  uint8_t items[(int)Item::Count] = {};
  uint16_t outfits = 1;       // mascara de conjuntos comprados
  uint8_t wearing = 0;
  OwnedCar garage[kGarage];
  int addCar(ModelKind k, int paint);  // -1 si el garaje esta lleno
  int lastChange = 0;         // para el aviso en pantalla
  float changeT = 0;
  // Estadisticas de la partida
  int earned = 0, spent = 0, fines = 0, visited = 0;
  float km = 0, walked = 0;
};
int repairCost(const Vehicle& c);
int fuelCost(const Vehicle& c, float to = 1);
}  // namespace gp4
