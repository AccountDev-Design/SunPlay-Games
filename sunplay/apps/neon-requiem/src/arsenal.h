#pragma once
// Datos de equilibrio: armas, municion, armaduras y vehiculos. Todo lo ajustable esta en estas tablas.
#include <cstdint>
namespace nr {
enum class Gun : uint8_t {
  Fists, Knife, Baton,
  Glock17, Usp, M1911, P250, Revolver, Magnum,
  Mp40, Mp5, Ump45, Vector, P90,
  Ak47, M4a1, ScarL, Famas, G36,
  Awp, M24, Dmr,
  Pump, Double,
  Plasma, Pulse, Blaster,
  Count
};
constexpr int kGuns = (int)Gun::Count;
enum class GunClass : uint8_t { Melee, Pistol, Revolver, Smg, Rifle, Sniper, Shotgun, Energy, Count };
enum class Ammo : uint8_t { None, Mm9, Acp45, Mm556, Mm762, Mag357, Lapua, Shell, Cell, Count };
constexpr int kAmmos = (int)Ammo::Count;
struct GunInfo {
  const char* name;
  GunClass cls;
  Ammo ammo;
  float damage;        // HP por impacto (cada perdigon, en las escopetas)
  uint16_t rpm, mag;
  float reload;        // segundos
  float spread;        // grados, quieto y apuntando
  float range;         // metros con dano completo; a partir de ahi cae hasta la mitad
  float recoil;        // grados por disparo
  uint8_t pellets, automatic, rarity;  // rareza 0..4
  uint16_t price;      // NC
  float pierce;        // parte del dano que ignora la armadura
  float loud;          // metros a los que se oye
  bool scope;
};
// Dano inicial pedido en el encargo: pistolas 3-4, subfusiles 3, fusiles 5-6, escopetas 3-8 por perdigon,
// precision 8, energia 4-7. En la cabeza se multiplica (kHead).
constexpr GunInfo kGun[kGuns] = {
    {"Puños", GunClass::Melee, Ammo::None, 5, 110, 0, 0, 0, 1.7f, 0, 1, 0, 0, 0, 0, 4, false},
    {"Cuchillo", GunClass::Melee, Ammo::None, 12, 95, 0, 0, 0, 1.8f, 0, 1, 0, 0, 250, .3f, 4, false},
    {"Bastón tecnológico", GunClass::Melee, Ammo::None, 15, 70, 0, 0, 0, 2.1f, 0, 1, 0, 2, 700, .4f, 8, false},
    {"Glock 17", GunClass::Pistol, Ammo::Mm9, 3, 400, 17, 1.5f, 1.3f, 35, .9f, 1, 0, 0, 300, 0, 95, false},
    {"USP", GunClass::Pistol, Ammo::Acp45, 3.5f, 340, 12, 1.6f, 1.1f, 38, 1.1f, 1, 0, 0, 380, .05f, 90, false},
    {"M1911", GunClass::Pistol, Ammo::Acp45, 4, 300, 8, 1.5f, 1.2f, 36, 1.4f, 1, 0, 1, 450, .05f, 105, false},
    {"P250", GunClass::Pistol, Ammo::Mm9, 3.5f, 370, 13, 1.5f, 1.2f, 36, 1, 1, 0, 0, 360, 0, 95, false},
    {"Classic Revolver", GunClass::Revolver, Ammo::Mag357, 7, 170, 6, 2.6f, 1.0f, 44, 2.6f, 1, 0, 1, 700, .15f, 130, false},
    {"Magnum", GunClass::Revolver, Ammo::Mag357, 9, 130, 6, 2.8f, .9f, 50, 3.6f, 1, 0, 2, 1100, .25f, 150, false},
    {"MP40", GunClass::Smg, Ammo::Mm9, 3, 520, 32, 2.2f, 2.0f, 40, .7f, 1, 1, 0, 800, 0, 110, false},
    {"MP5", GunClass::Smg, Ammo::Mm9, 3, 780, 30, 2.0f, 1.5f, 45, .6f, 1, 1, 1, 1150, 0, 100, false},
    {"UMP45", GunClass::Smg, Ammo::Acp45, 3, 620, 25, 2.1f, 1.6f, 48, .75f, 1, 1, 1, 1100, .05f, 105, false},
    {"Vector", GunClass::Smg, Ammo::Acp45, 3, 1050, 25, 1.9f, 1.8f, 34, .5f, 1, 1, 3, 1900, .05f, 105, false},
    {"P90", GunClass::Smg, Ammo::Mm9, 3, 880, 50, 2.6f, 1.7f, 46, .5f, 1, 1, 2, 1750, .1f, 100, false},
    {"AK-47", GunClass::Rifle, Ammo::Mm762, 6, 590, 30, 2.4f, 1.5f, 85, 1.35f, 1, 1, 1, 1800, .15f, 170, false},
    {"M4A1", GunClass::Rifle, Ammo::Mm556, 5.5f, 700, 30, 2.1f, 1.1f, 95, .95f, 1, 1, 2, 2100, .12f, 155, false},
    {"SCAR-L", GunClass::Rifle, Ammo::Mm556, 5.5f, 620, 30, 2.2f, 1.0f, 100, .9f, 1, 1, 2, 2200, .12f, 160, true},
    {"FAMAS", GunClass::Rifle, Ammo::Mm556, 5, 900, 25, 2.3f, 1.3f, 85, 1.0f, 1, 1, 2, 1950, .1f, 155, false},
    {"G36", GunClass::Rifle, Ammo::Mm556, 5, 730, 30, 2.2f, 1.0f, 98, .85f, 1, 1, 1, 1850, .1f, 150, true},
    {"AWP", GunClass::Sniper, Ammo::Lapua, 8, 42, 5, 3.4f, .12f, 420, 5, 1, 0, 4, 3800, .8f, 260, true},
    {"M24", GunClass::Sniper, Ammo::Mm762, 8, 52, 5, 3.0f, .18f, 340, 4, 1, 0, 2, 2600, .6f, 220, true},
    {"DMR Kestrel", GunClass::Sniper, Ammo::Mm762, 8, 210, 12, 2.6f, .35f, 260, 2.2f, 1, 0, 3, 3100, .4f, 190, true},
    {"Pump Shotgun", GunClass::Shotgun, Ammo::Shell, 4, 66, 7, 3.6f, 4.2f, 16, 4, 8, 0, 1, 1200, 0, 170, false},
    {"Double Barrel", GunClass::Shotgun, Ammo::Shell, 5, 150, 2, 2.4f, 5.6f, 13, 5.5f, 9, 0, 1, 950, 0, 180, false},
    {"Plasma Rifle", GunClass::Energy, Ammo::Cell, 7, 300, 24, 2.7f, .9f, 110, .7f, 1, 1, 4, 3600, .35f, 120, true},
    {"Pulse Gun", GunClass::Energy, Ammo::Cell, 4, 720, 40, 2.3f, 1.4f, 60, .45f, 1, 1, 3, 2700, .25f, 90, false},
    {"Energy Blaster", GunClass::Energy, Ammo::Cell, 6, 240, 14, 1.9f, 1.0f, 70, 1.1f, 1, 0, 2, 1500, .3f, 95, false}};
constexpr float kHead = 2.5f, kHeadSniper = 4, kLimb = .8f;
struct AmmoInfo { const char* name; uint16_t most, box, price; };  // maximo que se lleva, cuanto trae una caja y su precio
constexpr AmmoInfo kAmmo[kAmmos] = {{"", 0, 0, 0}, {"9 mm", 180, 34, 40}, {".45 ACP", 140, 25, 45}, {"5,56 mm", 180, 30, 60}, {"7,62 mm", 150, 30, 65}, {".357", 48, 12, 55}, {".338", 25, 5, 90}, {"Cartuchos", 40, 8, 50}, {"Células", 160, 28, 80}};
constexpr const char* kRarity[5] = {"Común", "Mejorada", "Rara", "Épica", "Requiem"};
constexpr uint16_t kRarityColor[5] = {0xC618, 0x57F0, 0x4DFF, 0xC31F, 0xFD60};

// ---- Armaduras: cuatro piezas, cinco niveles ----
enum Slot : uint8_t { SLOT_VEST, SLOT_HELMET, SLOT_GLOVES, SLOT_BOOTS, SLOT_COUNT };
constexpr const char* kSlot[SLOT_COUNT] = {"Chaleco", "Casco", "Guantes", "Botas"};
constexpr const char* kTier[6] = {"Sin protección", "Militia", "Security", "Tactical", "Military", "Elite"};
// Parte del dano que detiene cada nivel; nunca mas del 55 %: la armadura ayuda, no hace invencible.
constexpr float kGuard[6] = {0, .15f, .25f, .35f, .45f, .55f};
constexpr uint8_t kPlate[6] = {0, 40, 60, 85, 110, 140};   // puntos de durabilidad del chaleco; el casco lleva la mitad
constexpr uint16_t kArmorPrice[6] = {0, 250, 500, 950, 1600, 2600};
// Guantes: recarga y retroceso. Botas: velocidad y ruido de pasos.
constexpr float kGloves[6] = {1, .97f, .94f, .91f, .88f, .85f}, kBoots[6] = {1, 1.01f, 1.02f, 1.035f, 1.05f, 1.065f}, kQuiet[6] = {1, .95f, .88f, .8f, .72f, .62f};

// ---- Vehiculos ----
enum class Car : uint8_t { Sedan, Sport, Suv, Luxury, Van, Patrol, Futur, Moto, Pickup, Truck, Count };
constexpr int kCars = (int)Car::Count;
struct CarInfo {
  const char* name;
  float length, width, height, wheel, wheelX, frontZ, rearZ;  // metros
  float top, accel, brake, grip, steer;                       // m/s, m/s2, m/s2, agarre lateral, rad
  uint16_t hp;
  uint8_t seats, engine;                                       // engine: 0 electrico, 1 gasolina, 2 pesado, 3 moto
  float mass;
};
constexpr CarInfo kCar[kCars] = {{"Kaido Strata", 4.6f, 1.86f, 1.42f, .34f, .80f, 1.42f, -1.38f, 44, 6.4f, 13, 9.5f, .62f, 170, 4, 1, 1400},   {"Vanta GT-R", 4.4f, 1.96f, 1.14f, .35f, .86f, 1.36f, -1.34f, 64, 10.5f, 17, 12.5f, .55f, 140, 2, 1, 1250},
                                 {"Orion Bastion", 4.9f, 2.02f, 1.86f, .42f, .86f, 1.52f, -1.48f, 41, 5.6f, 12, 8.6f, .60f, 240, 4, 2, 2100},  {"Solace Imperia", 5.5f, 2.0f, 1.50f, .38f, .86f, 1.80f, -1.70f, 50, 6.8f, 13, 9.0f, .56f, 210, 4, 0, 2000},
                                 {"Tessel Cargo", 5.2f, 2.04f, 2.35f, .38f, .86f, 1.66f, -1.60f, 34, 4.2f, 10, 7.6f, .58f, 230, 4, 2, 2300},   {"Interceptor N-9", 4.9f, 1.96f, 1.48f, .37f, .84f, 1.50f, -1.46f, 58, 8.8f, 16, 11.5f, .60f, 240, 4, 1, 1700},
                                 {"Axon Halcyon", 4.7f, 2.04f, 1.20f, .36f, .88f, 1.46f, -1.42f, 60, 11.0f, 17, 13, .56f, 180, 2, 0, 1500},    {"Mirai Ronin", 2.2f, .80f, 1.20f, .33f, 0, .76f, -.74f, 58, 11.5f, 15, 10, .50f, 70, 2, 3, 260},
                                 {"Cobalto Mula", 5.4f, 2.0f, 1.84f, .42f, .86f, 1.72f, -1.62f, 40, 5.4f, 12, 8.2f, .58f, 250, 2, 2, 2000},    {"Praxis Coloso", 7.6f, 2.4f, 3.1f, .50f, .98f, 2.55f, -2.30f, 28, 3.0f, 9, 6.8f, .52f, 420, 2, 2, 6500}};
}  // namespace nr
