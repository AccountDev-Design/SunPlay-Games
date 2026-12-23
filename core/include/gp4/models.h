#pragma once
#include "gp4/model.h"
#include "gp4/pose.h"
namespace gp4 {
// ---- Vehiculos ----------------------------------------------------------
enum class CarKind : uint8_t { Sedan, Hatch, Suv, Pickup, Taxi, Sport, Police, Van, Ambulance, Bus, Truck, Moto, Count };
struct CarSpec {
  CarKind kind;
  uint16_t paint;
};
struct CarDims {
  float wheelR, wheelX, frontZ, rearZ, length, width, height;
};
CarDims carDims(CarKind k);
Model buildCar(const CarSpec& s, int lod);  // lod 0 = interior y cristales; 2 = lejano
Model buildWheel(int lod);                  // eje de giro en X, cara exterior hacia +X
// ---- Personas ------------------------------------------------------------
struct HumanSpec {
  uint16_t skin, hair, top, bottom, shoes;
  float build;
  uint8_t hairStyle;
  bool longSleeve;
  bool cap;
  uint8_t uniform = 0;  // 1 policia (gorra de plato, banda, cinturon); 2 unidad especial (casco, chaleco)
};
HumanSpec randomHuman(uint32_t seed);
Model buildHuman(const HumanSpec& s, int lod);
void skinPart(const Part& src, const Pose& p, Vtx* dst);
// ---- Criminalidad y policia ------------------------------------------------
Model buildMotoKit(int lod);   // maletas, parabrisas y luz: convierte la moto normal en policial
Model buildGear(int kind);     // 1 baston de luz, 2 pulsor, 3 rafaga, 4 telefono: colocado en la mano derecha en reposo
Model buildCuffs();            // centradas en el origen, a lo largo de X
Model buildGearBox();          // equipo en el suelo, para recoger
// ---- Edificios y calle -----------------------------------------------------
enum class BuildingKind : uint8_t { Deco, Brick, Tower, Count };
struct BuildingSpec {
  BuildingKind kind;
  uint32_t seed;
  int bays, depthBays, floors;
};
struct BuildingSize {
  float w, h, d;
};
BuildingSize buildingSize(const BuildingSpec& s);
// Fachadas "fotografiadas" del modelo cercano: sustituyen a los muros en los LOD 1 y 2.
struct FacadeCards {
  int16_t tex[4];
  float margin, height;
};  // frente, derecha, atras, izquierda
// Fachada principal hacia +Z, base centrada en el origen.
Model buildBuilding(const BuildingSpec& s, int lod, const FacadeCards* cards = nullptr);
Model buildShadow(float halfW, float halfL, float dark);  // mancha de sombra difusa a ras de suelo
Model buildPalm(uint32_t seed, int lod);
Model buildTree(uint32_t seed, int lod);
Model buildLamp(int lod);
Model buildTrafficLight();
Model buildBench();
Model buildStreet(float halfLen);  // calzada + aceras a lo largo de Z
Model buildGround(float half);     // cesped/parcelas y colinas de fondo
}  // namespace gp4
