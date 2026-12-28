#pragma once
// Lo que se ve de un golpe: chapa hundida por zonas, piezas que saltan, humo, llamas, chispas y polvo. Todo sale de depositos de
// tamano fijo que se reutilizan: al chocar no se pide memoria, y lo mas viejo cede su sitio.
//
// La chapa. Las mallas de los coches ya traen "huesos" para las puertas. Al cargar un modelo, los vertices de la carroceria se
// reparten en nueve zonas (centro, morro, cola, costados y esquinas) cambiandoles solo el numero de hueso; hundir una zona es darle
// otra matriz. Cada deformacion deja quieto el plano que separa su zona de la vecina, asi que la chapa nunca se abre. Un coche
// intacto se dibuja como siempre, sin huesos; no hay mallas de mas ni se reconstruye nada.
#include "game/vehicles/model.h"
#include "game/world/view.h"
namespace gp4 {
struct Vehicle;
enum Zona : uint8_t { Z_MORRO, Z_COLA, Z_IZQ, Z_DER };
enum Roto : uint8_t { R_PUERTA = 1, R_DELANTE = 16, R_DETRAS = 32, R_CRISTAL = 64 };   // puertas: R_PUERTA << numero
enum class Chapa : uint8_t { Intacta, Abollada, Destrozada };
Chapa chapaDe(const Vehicle& c);                 // estado visible, del peor de sus lados
void hundir(Vehicle& c, V3 at, float dv);        // golpe en ese punto, en m/s
uint8_t guardarChapa(const Vehicle& c);          // dos bits por zona: cabe en un byte de la ficha del parque
void ponerChapa(Vehicle& c, uint8_t g, int id);  // y al reves; un coche estropeado sin apuntes recibe siempre los mismos golpes
void repartirZonas(const Mesh& m, ModelKind k);  // al cargar un modelo
constexpr int huesoRueda(int i) { return 9 + i; }   // la esquina a la que va cada rueda, para que la siga
bool zonas(const Vehicle& c, ModelKind mesh, M4* b);   // matrices de las zonas, sobre las de las puertas que ya haya en b[1..4]; false: intacto

class Destrozos {
 public:
  static constexpr int kMotas = 96, kTrozos = 10;
  int motas = 72;                                // ajustes: cuantas particulas a la vez, 0 ninguna
  bool begin(const Assets* common, uint16_t paintPal);
  void clear();
  void choque(V3 at, V3 dir, float speed);       // chispas y polvo de un golpe
  void soltar(Vehicle& c, int what, const Recolor* paint);   // salta una pieza: puerta 0..3, 4 parachoques delantero, 5 trasero, 6 cristal
  void explosion(V3 at);
  void humear(Vehicle& c, V3 eye, float dt);     // lo que echa un vehiculo segun su estado
  void update(float dt, V3 eye, const Collision& col);
  void draw(Gfx& g, WorldView& w) const;
  int vivas() const, piezas() const;

 private:
  enum Clase : uint8_t { HumoClaro, HumoDenso, Llama, Chispa, Polvo, Destello };
  struct Mota {
    V3 p, v;
    float t = 0, life = 1, size = .3f;           // t: lo que le queda; 0, libre
    Clase k = HumoClaro;
  } m_[kMotas];
  struct Trozo {
    V3 p, v;
    float yaw = 0, a = 0, w = 0, t = 0;          // giro en planta, vuelco, velocidad de vuelco y tiempo que le queda
    uint8_t shape = 0, calma = 0;
    const Recolor* paint = nullptr;
  } z_[kTrozos];
  void echa(Clase k, V3 p, V3 v, float life, float size);
  bool shape(int i, uint16_t paint, uint16_t dark);
  static constexpr int kFormas = 3, kVert = 96, kInd = 144;
  struct Forma { Mesh mesh; Cluster cl[2]; PVtx v[kVert]; uint8_t idx[kInd]; } *f_ = nullptr;
  int at_ = 0;
  uint32_t n_ = 0;
  Rng rng_{47};
};
}  // namespace gp4
