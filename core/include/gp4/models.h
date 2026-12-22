#pragma once
#include "gp4/model.h"
namespace gp4 {
// ---- Vehiculos ----------------------------------------------------------
enum class CarKind : uint8_t { Sedan, Hatch, Suv, Pickup, Taxi, Count };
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
enum Bone : uint8_t {
  B_PELVIS,
  B_SPINE,
  B_CHEST,
  B_HEAD,
  B_ARM_L,
  B_FORE_L,
  B_HAND_L,
  B_ARM_R,
  B_FORE_R,
  B_HAND_R,
  B_THIGH_L,
  B_SHIN_L,
  B_FOOT_L,
  B_THIGH_R,
  B_SHIN_R,
  B_FOOT_R,
  B_COUNT
};
struct HumanSpec {
  uint16_t skin, hair, top, bottom, shoes;
  float build;
  uint8_t hairStyle;
  bool longSleeve;
  bool cap;
};
HumanSpec randomHuman(uint32_t seed);
Model buildHuman(const HumanSpec& s, int lod);
struct Pose {
  M4 bone[B_COUNT];
};  // reposo -> pose, en espacio del modelo
Pose poseIdle(float t);
Pose poseWalk(float phase, float run);  // fase en radianes; run 0..1
void skinPart(const Part& src, const Pose& p, Vtx* dst);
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
