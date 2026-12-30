#pragma once
// Mallas de las armas. No estan en el paquete: la consola las construye con las recetas del catalogo la primera vez que hacen falta
// y guarda las ultimas en una memoria fija. Cuarenta modelos cuestan lo mismo que cuatro.
#include "game/arsenal/catalog.h"
#include "gp4/pack.h"
namespace gp4 {
class Forge {
 public:
  bool begin(const Assets* common);               // reserva una vez
  void frame() { ++now_; }                        // imagen nueva
  const Mesh* mesh(int gear, bool far);           // nullptr si todo lo guardado esta en uso
  struct Stats { int built = 0, missed = 0, verts = 0, bytes = 0; } stats;
  static constexpr int kKeep = 12;

 private:
  static constexpr int kVerts = 612, kIndex = 1400, kGroups = 20;
  struct Kept {
    int16_t gear;
    bool far;
    uint32_t used;                                // imagen en la que se dibujo por ultima vez
    Mesh mesh;
    PVtx v[kVerts];
    Cluster cl[kGroups];
    uint8_t idx[kIndex];
  };
  bool build(Kept& k, int gear, bool far);
  Kept* kept_ = nullptr;
  uint16_t pal_[16] = {};
  uint8_t flags_[16] = {};
  uint32_t now_ = 8;
};
}  // namespace gp4
