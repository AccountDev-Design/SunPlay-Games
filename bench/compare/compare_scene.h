#pragma once
// Escena de benchmark (seccion 2 del encargo): coche con interior, edificio con
// texturas, carretera, personaje con esqueleto, camara libre y objetos moviles.
#include "gp4/gfx.h"
#include "gp4/models.h"
#include <memory>
namespace gp4 {
struct Frustum {  // en espacio de vista
  float tx, ty, nx, ny, zn, zf;
  M4 view;
  Frustum(const Camera& c, float aspect);
  bool sees(V3 world, float r) const;
};
enum class Density : uint8_t { Small, Medium, Dense };
struct Draw {
  const Part* part;
  const Vtx* verts;
  const M4* world;
  float dist;
};
struct FrameStats {
  int objects = 0, culled = 0, draws = 0, tris = 0, skinnedVerts = 0;
};
enum class Shot : uint8_t { Hero, Orbit, Whip, Street, Overview, Count };  // recorridos de camara
struct LodSet {
  Model lod[3];
  int levels = 3;
  float d1 = 22, d2 = 55;
  const Model& pick(float d) const { return lod[levels > 2 && d > d2 ? 2 : levels > 1 && d > d1 ? 1 : 0]; }
};

class BenchScene {
 public:
  void build(Density d);
  void update(float t);  // anima objetos moviles
  Camera camera(Shot s, float t) const;
  // Recorta por frustum, elige LOD, calcula esqueletos visibles. Orden: opacos, luego translucidos.
  FrameStats collect(const Camera& c, float aspect, std::vector<Draw>& out);
  size_t bytes() const;  // geometria en memoria
  std::vector<std::unique_ptr<LodSet>> sets;

 private:
  struct Inst {
    const LodSet* set;
    M4 world;
    float r;
    V3 c;
    int human = -1;
  };
  struct Car {
    int body, wheel0;
    const LodSet* set;
    float x, z, v, R, wx, fz, rz;
    bool moving;
    float spin;
  };
  struct Walker {
    int inst;
    float x, z, v, phase, off;
    bool run;
    std::vector<std::vector<Vtx>> buf;
    Pose pose;
  };
  std::vector<Inst> inst_;
  std::vector<Car> cars_;
  std::vector<Walker> walkers_;
  int add(const LodSet* s, const M4& w);
  void place(int i, const M4& w);
  int addCar(const LodSet* s, CarKind k, float x, float z, float v, float yaw);
  const LodSet* wheels_ = nullptr;
  float span_ = 80;
};
}  // namespace gp4
