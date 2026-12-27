#pragma once
// Constructor del valle: acumula mallas, choques, objetos, luces, puertas y sitios, y al final los reparte por sectores.
#include <string>
#include <vector>
#include "gp4/bake.h"
#include "extra.h"
#include "mapdata.h"
#include "modelos.h"
namespace lb {
struct Plan {                                     // planta en casillas de medio metro. Fila 0: detras; la ultima: fachada (+Z)
  int w, d;
  std::vector<char> c;                            // '#' muro, 'W' muro con ventana, 'D' puerta, 'O' arco, '.' suelo, ' ' fuera
  Plan(int W, int D, char fill = '#') : w(W), d(D), c((size_t)(W * D), fill) {}
  char at(int x, int z) const { return x < 0 || z < 0 || x >= w || z >= d ? ' ' : c[(size_t)(z * w + x)]; }
  Plan& set(int x, int z, int a, int b, char k) { for (int j = z; j < z + b; ++j) for (int i = x; i < x + a; ++i) if (i >= 0 && j >= 0 && i < w && j < d) c[(size_t)(j * w + i)] = k; return *this; }
  Plan& room(int x, int z, int a, int b) { return set(x, z, a, b, '.'); }
  Plan& win(int x, int z, int a, int b) { return set(x, z, a, b, 'W'); }
  Plan& door(int x, int z, int a, int b) { return set(x, z, a, b, 'D'); }
  Plan& arch(int x, int z, int a, int b) { return set(x, z, a, b, 'O'); }
};
struct Look {                                     // aspecto de un edificio
  LTex wall = L_PLASTER, base = L_STONE, roof = L_SLATE, in = L_LIME, floor = L_FLOORWOOD, ceil = L_PLANKS;
  uint16_t tint = 0xFFFF, inTint = 0xFFFF;
  float room = 2.8f, height = 5.6f;               // alto de las habitaciones y de la fachada
  bool gable = true, ruin = false, flat = false, windows = true, always = false;
};
struct DoorSpec { const char* name; Prop kind; int state; };
struct Put { Prop p; float x, z, yaw, y = 0, s = 1; };         // en metros respecto al centro del edificio; yaw en grados
struct LampSpec { const char* name; float x, y, z, r, power; LampKind kind; LampGroup group; bool on; };
struct Map {
  struct Piece { Model out, in; V3 org; int sector, building; uint8_t kind; };
  Baker& k;
  std::vector<Piece> piece;
  std::vector<Collider> col;
  std::vector<Inst> inst;
  std::vector<DoorDef> door;
  std::vector<LampDef> lamp;
  std::vector<Place> place;
  struct Gap { V3 c, n, u; };
  std::vector<Gap> gap;                           // huecos de paso: centro, direccion de paso y a lo ancho
  std::vector<BuildingDef> building;
  std::vector<Model> farModel;                    // mallas residentes, ya en coordenadas del mundo / 8
  std::vector<float> h;                           // relieve, 2 m
  std::vector<uint8_t> ground;
  explicit Map(Baker& b);
  float height(float x, float z) const;           // relieve interpolado
  void put(Prop p, float x, float z, float yawDeg, float y = -999, float s = 1);
  void site(const char* name, float x, float z, float yawDeg = 0, float y = -999);
  void light(const char* name, float x, float y, float z, float r, float power, LampKind kd, LampGroup g, bool on = true);
  // Edificio a partir de su planta. Devuelve su indice
  int house(const char* name, float x, float z, float yawDeg, const Plan& p, const Look& l, const std::vector<DoorSpec>& doors, const std::vector<Put>& in, const std::vector<LampSpec>& lamps, const std::vector<Put>& sites = {}, const std::vector<const char*>& names = {}, float y = -999);
  int solid(const char* name, float x, float z, float yawDeg, float w, float d, const Look& l);   // casa cerrada
  void road(const std::vector<V2>& pts, float width, Ground g, bool mesh);
  void dam();
  void terrain();
  void village();
  void forest();
  void oldTown();
  void plant();
  void pockets();
  void nature();
  bool write(const char* path, const char* maps);
};
}  // namespace lb
