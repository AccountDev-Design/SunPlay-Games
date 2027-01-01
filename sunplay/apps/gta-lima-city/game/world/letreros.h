#pragma once
// Letreros con el nombre de cada negocio, colegio, templo, calle y estacion. Los nombres y los sitios vienen en la pagina de cada sector (herramientas/geo/
// lugares.py); aqui se escribe la textura de los que se ven, unas pocas decenas, en huecos que se reutilizan. Se escriben en
// grande con la letra de la interfaz y se reducen con filtro a cada nivel de detalle: de lejos se difuminan en vez de perder trazos. Uno por imagen como mucho.
#include "game/ui/art.h"
#include "game/world/view.h"
namespace gp4 {
class Letreros {
 public:
  static constexpr int kHuecos = 40, kW = 128, kH = 16, kTonos = 6, kLw = 640, kLh = 40;
  bool begin(const Assets* common);              // las texturas en blanco van en comun.gp4 ("letrero")
  void fuente(const Art* a) { art_ = a; }        // la letra de la interfaz; sin ella, la de puntos
  void draw(Gfx& g, const WorldView& w);
  // El establecimiento mas cercano, para los mapas y los avisos. nullptr: ninguno a menos de `lejos`
  static const vi::PLetrero* cerca(V3 p, float lejos, const char** nombre);
  int vistos = 0, escritos = 0;                  // para las pruebas

 private:
  struct Hueco {
    uint32_t id = 0;                             // sector << 12 | numero + 1
    uint32_t usado = 0;
    PVtx v[8];
    uint8_t idx[12];
    Cluster cl;
    Mesh mesh;
    int16_t tex = -1;
  }* h_ = nullptr;
  void escribe(Hueco& q, const vi::PLetrero& l, const char* t);
  const TexBank* bank_ = nullptr;
  const Art* art_ = nullptr;
  uint16_t* tinta_ = nullptr;                    // donde se escribe en grande antes de reducir
  uint16_t pal_[2][2] = {};                      // con luz de noche, y sin ella; cada una, media lista de clases
  uint32_t frame_ = 8;
};
}  // namespace gp4
