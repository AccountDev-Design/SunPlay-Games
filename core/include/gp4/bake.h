#pragma once
// Conversion de modelos de edicion a formato de consola. Se ejecuta en el PC
// (tools/pack.cpp); el juego en la placa solo lee el resultado.
#include <map>
#include "gp4/mesh.h"
#include "gp4/model.h"
namespace gp4 {
struct BakedMesh {
  std::vector<PVtx> v;
  std::vector<uint8_t> idx;
  std::vector<Cluster> cl;
  Mesh mesh;
  void link() {
    mesh.v = v.data();
    mesh.idx = idx.data();
    mesh.cl = cl.data();
    mesh.nv = (uint32_t)v.size();
    mesh.nidx = (uint32_t)idx.size();
    mesh.ncl = (uint32_t)cl.size();
  }
  size_t bytes() const { return v.size() * sizeof(PVtx) + idx.size() + cl.size() * sizeof(Cluster); }
};
struct Image {  // imagen de origen de una textura
  int w = 0, h = 0;
  std::vector<uint16_t> px;
  std::vector<uint8_t> hole, glow;  // vacios = sin huecos / sin luces
};
// Texturas y paletas propias de un sector. Varias imagenes comparten una paleta.
struct LocalTextures {
  std::vector<Tex8> tex;
  std::vector<uint8_t> texels;
  std::vector<Palette> pal;
  // Devuelve el indice de la primera textura; todas usan la paleta `*palette`.
  int add(const std::vector<Image>& img, int* palette);
};
class Baker {
 public:
  explicit Baker(const Texture* t);  // T_COUNT texturas RGB565
  // ao: calcula luz ambiental por trazado de rayos contra la propia malla.
  // scale: 0 = la justa para la malla; fija (p. ej. 1/256 m) para que piezas vecinas encajen al bit.
  // around: lo que rodea a la malla y tambien le quita luz (el interior de una casa y sus muros).
  void bake(const Model& m, BakedMesh& out, bool ao = true, float scale = 0, const Model* around = nullptr);
  uint16_t palette(const Mat& m);  // material -> paleta (la crea si no existe)
  // Textura nueva a partir de una imagen; `hole` marca los pixeles transparentes.
  int16_t addTexture(int w, int h, const uint16_t* px, const uint8_t* hole);
  TexBank bank() const;
  std::vector<Tex8> tex;
  std::vector<uint8_t> texels;
  std::vector<Palette> pal;
  std::vector<uint8_t> sky;

 private:
  std::vector<Palette> base_;  // paleta original de cada textura
  std::map<uint32_t, uint16_t> palOf_;

 public:
  bool frozen = false;  // true: palette() ya no crea paletas (varios hilos a la vez)
};
}  // namespace gp4
