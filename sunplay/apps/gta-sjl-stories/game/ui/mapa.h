#pragma once
// Mapa vectorial. No amplia ninguna imagen: en cada fotograma traza, a la escala que toque, la misma red de calles por la que circulan los carros y se calcula la
// ruta, y cerca del jugador las casas y vias que hay de verdad en las paginas cargadas. De lejos, la red principal, que esta siempre en memoria; de cerca, todas las
// calles, de las hojas del indice que pide la propia vista (WorldData::Q_MAPA). Si el generador mueve una calle, se mueve aqui. Todo con bordes suavizados.
#include "game/world/world_data.h"
#include "gp4/hud.h"
namespace gp4 {
struct Lienzo {                                  // recuadro de la imagen donde se traza
  Hud h;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  // Linea de `w` puntos de ancho con los bordes suavizados. a: 0..32
  void trazo(float ax, float ay, float bx, float by, float w, uint16_t c, int a = 32) const;
  void disco(float x, float y, float r, uint16_t c, int a = 32) const;
  void poligono(const float* xy, int n, uint16_t c, int a = 32) const;   // relleno par-impar, sin suavizar: el contorno se repasa con trazo()
  void punto(int x, int y, uint16_t c, int a) const;
};
class Mapa {
 public:
  struct Vista {                                 // que se ve: centro en el mundo y en la imagen, y metros por punto
    float x, z, cx, cy, mpp;
    float X(float wx) const { return cx + (wx - x) / mpp; }
    float Y(float wz) const { return cy + (wz - z) / mpp; }
  };
  static void fondo(const Lienzo& l, const WorldData& w, const Vista& v);      // relieve, distrito, parques, rio
  static void calles(const Lienzo& l, const WorldData& w, const Vista& v);     // casas de cerca, calles, Linea 1
  static constexpr float kFino = 16;             // metros por punto: por debajo, calle a calle
  // Un tramo, con sus curvas: f(x0, z0, x1, z1) por cada recta
  template <class F> static void tramo(const Hoja& h, int e, const WCurva* k, F f) {
    const WGEdge& E = h.edge[e];
    const float ax = h.X(E.a), az = h.Z(E.a), bx = h.X(E.b), bz = h.Z(E.b);
    if (!k) return f(ax, az, bx, bz);
    const float px = ax + (bx - ax) / 3 + (float)k->ax * .75f, pz = az + (bz - az) / 3 + (float)k->az * .75f, qx = ax + (bx - ax) * 2 / 3 + (float)k->bx * .75f, qz = az + (bz - az) * 2 / 3 + (float)k->bz * .75f;
    f(ax, az, px, pz), f(px, pz, qx, qz), f(qx, qz, bx, bz);
  }
  static uint16_t colorClase(int clase);
  static const char* nombreClase(int clase);
};
}  // namespace gp4
