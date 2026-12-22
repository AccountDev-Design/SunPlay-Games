#pragma once
// Escena de prueba de la Fase 2. Cumple la lista del encargo: coche con interior,
// cristales y ruedas, edificios con ventanas y puertas, carretera en perspectiva,
// personaje con esqueleto, camara libre, texturas, luz y objetos en movimiento.
#include <vector>
#include "gp4/gfx.h"
#include "gp4/models.h"
#include "gp4/pack.h"
namespace gp4 {
enum class Density : uint8_t { Small, Medium, Dense, Count };
enum class Shot : uint8_t { Hero, Orbit, Whip, Street, Overview, Count };
extern const char* const kDensityName[];
extern const char* const kShotName[];

class BenchScene {
 public:
  bool build(const Assets& a, Density d);  // false si falta algun recurso
  void update(float t);                    // posiciones y esqueletos
  Camera camera(Shot s, float t) const;
  void submit(Gfx& g, const Camera& c);  // elige nivel de detalle y encola
 private:
  enum Kind : uint8_t { Static, Ground, Person };
  struct Inst {
    const ObjSet* set;
    M4 world;
    V3 c;
    float r;
    Recolor rc;
    uint8_t nrc;
    Kind kind;
    int16_t person;
  };
  struct Car {
    int body, wheel, shadow;
    float x, z, v, yaw, R, wx, fz, rz;
  };
  struct Walker {
    int inst, shadow;
    float x, z, v, off, yaw;
    bool run;
    Pose pose;
  };
  int add(const ObjSet* s, const M4& w, Kind k = Static);
  void place(int i, const M4& w);
  void addCar(int kind, int paint, float x, float z, float v, float yaw);
  const ObjSet* need(const char* name);
  const Assets* a_ = nullptr;
  bool ok_ = true;
  float span_ = 80, t_ = 0;
  std::vector<Inst> inst_;
  std::vector<Car> cars_;
  std::vector<Walker> walk_;
};
}  // namespace gp4
