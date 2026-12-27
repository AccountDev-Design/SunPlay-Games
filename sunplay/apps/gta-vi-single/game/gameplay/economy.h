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
// Lo que se le puede quitar a alguien. No sirve para nada mas que para venderlo; si detienen al protagonista, se lo quedan.
enum class Good : uint8_t { Phone, Watch, Chain, Headset, Camera, Glasses, Lighter, Radio, Count };
struct GoodInfo {
  const char* name;
  int price;
};
extern const GoodInfo kGood[(int)Good::Count];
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
  uint8_t goods[(int)Good::Count] = {};
  int haul = 0;               // botin de un atraco reciente: se pierde si lo detienen antes de que se enfrie
  float haulT = 0;            // segundos que le quedan a eso
  void take(Good g) { if (goods[(int)g] < 99) ++goods[(int)g]; got = (int8_t)g, gotT = 2.6f; }
  int worth() const;          // lo que valen los objetos que lleva
  int8_t got = -1;            // lo ultimo que ha recogido, para el indicador
  float gotT = 0;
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
