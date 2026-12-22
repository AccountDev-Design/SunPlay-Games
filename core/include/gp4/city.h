#pragma once
// Edificios, mobiliario e interiores del mundo abierto (solo PC: tools/bake_world.cpp).
#include "gp4/model.h"
namespace gp4 {
enum class CityKind : uint8_t { Deco, Brick, Tower, House, Shop, Warehouse, Office, Hotel, Gas, Villa, Landmark, Count };
struct CitySpec {
  CityKind kind = CityKind::Deco;
  int bays = 4, depth = 4, floors = 3, zone = 0, shop = -1;
  uint32_t seed = 1;
  float plinth = .4f;  // zocalo por debajo de la planta baja
};
// Encuadre comun de las cuatro fachadas "fotografiadas" (LOD 1 y 2).
struct PhotoFrame {
  float x0, x1, z0, z1, y1;
  int16_t tex[4];  // frente, derecha, atras, izquierda
  int32_t pal;
};
constexpr float kCityBay = 3.2f;
// Fachada principal hacia +Z; base centrada en el origen; ancho = bays*3,2 y fondo = depth*3,2.
struct CityBox {  // volumen macizo: choques y ocultacion
  float x0, z0, x1, z1, y0, y1;
};
Model buildCity(const CitySpec& s, int lod, const PhotoFrame* pf = nullptr, std::vector<CityBox>* boxes = nullptr);
PhotoFrame photoFrame(const Model& lod0);

enum class PropKind : uint8_t {
  Lamp, Lamp2, Palm0, Palm1, Tree, Tree2, Pine, Bush, Bench, Bin, Hydrant, Signal, Stop, BusStop, Pole, Fence, Container, Tank, Crane,
  Umbrella, Fountain, Rock, Table, Sign, Chimney, Boat, Kiosk, Barrier, Pool, Swing, Hedge, Lighthouse, Billboard, Cone, Count
};
extern const char* const kPropName[(int)PropKind::Count];
Model buildProp(PropKind k, int lod);
Model buildLightPool();  // charco de luz de farola, radio 1 m

// Interior completo de un establecimiento: sala de w x d metros con la puerta en +Z.
struct InteriorBox {  // obstaculo para el personaje
  float x, z, hx, hz;
};
struct InteriorSpot {  // sitio con funcion: mostrador, asiento, dependiente, cama...
  float x, z, yaw;
  int16_t use, arg;
};
struct Interior {
  Model model;
  float w, d, h;
  std::vector<InteriorBox> box;
  std::vector<InteriorSpot> spot;
};
enum InteriorUse : int16_t { USE_NONE, USE_CLERK, USE_SEAT, USE_COUNTER, USE_BED, USE_PATRON };
Interior buildInterior(const char* kind, uint32_t seed);
}  // namespace gp4
