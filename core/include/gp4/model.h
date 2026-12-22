#pragma once
// Modelo = lista de submallas, cada una con un unico material. Es un formato
// neutral: no depende de ningun motor, y por eso permite compararlos.
#include "gp4/math.h"
#include <vector>
namespace gp4 {
enum Tex : int16_t {
  T_NONE = -1,
  T_ROAD,
  T_ASPHALT,
  T_SIDEWALK,
  T_BRICK,
  T_PLASTER,
  T_WINDOWS,
  T_CURTAIN,
  T_GRASS,
  T_ROOF,
  T_SHOP,
  T_DOOR,
  T_WHEEL,
  T_FACE,
  T_CLOTH,
  T_PAINT,
  T_BARK,
  T_LEAF,
  T_SIGN,
  T_PLATE,
  T_FACADE_A,
  T_FACADE_B,
  T_CONCRETE,
  // Mundo abierto
  T_ROAD2,     // calle de dos carriles
  T_ROADR,     // carretera rural
  T_RING,      // glorieta
  T_CROSS,     // paso de peatones con linea de detencion
  T_DIRT,
  T_ROCK,
  T_SAND,
  T_PAVING,
  T_PARKING,
  T_WATER,
  T_FIELD,
  T_WOOD,
  T_COURT,
  T_PATH,
  T_FOREST,
  T_TUNNEL,
  T_SIDING,    // casas de madera
  T_TILES,     // teja
  T_METAL,     // chapa ondulada
  T_GARAGE,    // persiana enrollable
  T_WINA,      // atlas 4x4 de ventanas que se encienden
  T_WINB,      // cristalera de oficina, se enciende por paneles
  T_WINC,      // franja corrida de ventanas
  T_SHOPS,     // atlas 4x2 de escaparates con luz
  T_SIGN0,     // rotulos (16 filas)
  T_SIGN1,
  T_FENCE,     // valla con huecos
  T_HEDGE,
  T_SHELF,     // estanterias de tienda
  T_FLOOR,     // baldosa interior
  T_POSTER,    // cuadros y carteles
  T_COUNT
};
struct Texture {
  int w = 0, h = 0;                // potencias de dos
  std::vector<uint16_t> level[6];  // RGB565, nivel 0 = completo
  int levels = 0;
  std::vector<uint8_t> glow;  // por pixel: 0, o 1..4 = grupo de luces nocturnas
  std::vector<uint8_t> hole;  // por pixel: 1 = transparente
};
void buildTextures(Texture out[T_COUNT]);

struct Mat {
  int16_t tex = T_NONE;
  uint16_t color = 0xFFFF;  // multiplica a la textura
  uint8_t alpha = 255;      // <255: translucido (cristales)
  bool twoSided = false;
  bool unlit = false;   // luces, neones
  bool matcap = false;  // UV a partir de la normal: pintura con "reflejo"
  bool shadow = false;  // sombra pegada al suelo; UV.u = oscuridad
  uint8_t em = 0;       // Emissive (mesh.h); con unlit = EM_ALWAYS
  bool wet = false;     // suelo que se moja
  bool scroll = false;  // agua
  int32_t pal = -1;     // paleta ya elegida (fachadas fotografiadas)
  bool operator==(const Mat& o) const {
    return shadow == o.shadow && tex == o.tex && color == o.color && alpha == o.alpha && twoSided == o.twoSided &&
           unlit == o.unlit && matcap == o.matcap && em == o.em && wet == o.wet && scroll == o.scroll && pal == o.pal;
  }
};
struct Vtx {
  V3 p, n;
  V2 uv;
};
struct Skin {
  uint8_t a = 0, b = 0;
  float w = 1;
};  // w = peso del hueso a; b lleva 1-w
struct Part {
  Mat mat;
  std::vector<Vtx> v;
  std::vector<uint16_t> idx;
  std::vector<Skin> skin;
  Sphere bound;
};
struct Model {
  std::vector<Part> parts;
  Sphere bound;
  size_t tris() const {
    size_t n = 0;
    for (auto& p : parts) n += p.idx.size() / 3;
    return n;
  }
  size_t verts() const {
    size_t n = 0;
    for (auto& p : parts) n += p.v.size();
    return n;
  }
};

// Acumula triangulos y al terminar suaviza normales segun el angulo de arista,
// suelda vertices repetidos y separa por material.
class Builder {
 public:
  Mat mat;
  uint8_t boneA = 0, boneB = 0;
  M4 xf;  // transformacion aplicada al emitir
  void tri(V3 a, V3 b, V3 c, V2 ta = {}, V2 tb = {}, V2 tc = {});
  void quad(V3 a, V3 b, V3 c, V3 d, V2 ta = {0, 1}, V2 tb = {1, 1}, V2 tc = {1, 0}, V2 td = {0, 0});
  // Caja con centro c y tamano s. `uv` = metros por repeticion (0: textura completa por cara).
  void box(V3 c, V3 s, float uv = 0, unsigned skipFaces = 0);
  enum { SKIP_PX = 1, SKIP_NX = 2, SKIP_PY = 4, SKIP_NY = 8, SKIP_PZ = 16, SKIP_NZ = 32 };
  // Cilindro/cono entre dos puntos con radios elipticos.
  void tube(V3 a, V3 b, float ra, float rb, int seg, bool capA, bool capB, float uvLen = 1);
  // Vertice con peso de hueso explicito (personajes).
  void skinnedQuad(const V3 p[4], const Skin s[4], const V2 t[4]);
  Model finish(float creaseDeg = 38);
  size_t count() const { return tris_.size(); }

 private:
  struct T {
    V3 p[3];
    V2 t[3];
    Skin s[3];
    uint16_t m;
    V3 n;
  };
  std::vector<T> tris_;
  std::vector<Mat> mats_;
  uint16_t matIndex();
};
Sphere computeBound(const std::vector<Vtx>& v);
}  // namespace gp4
