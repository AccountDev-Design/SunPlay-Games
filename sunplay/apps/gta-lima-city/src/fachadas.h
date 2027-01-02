#pragma once
// Construye en la consola las mallas del distrito a partir de los datos compactos. Cada edificio sale de su estilo, sus medidas y su semilla:
// 279.000 edificios distintos sin guardar ninguno.
#include "materiales.h"
#include "mundo.h"
namespace vi {
// Cuadrilateros sueltos que luego se agrupan por material y orientacion.
class Mesher {
 public:
  static constexpr int kMax = 2200;
  bool create();                                 // reserva la mesa de trabajo (PSRAM)
  void begin(const MatRef* m) { mat_ = m, n_ = 0, dropped = 0, cola = junto = false, shade = 1, street = -1e6f, c_ = 1, s_ = 0, o_ = {}; }
  struct Q { V3 p[4]; int16_t uv[4][2]; uint8_t ao[4], mt, face, cola; };
  // A partir de aqui, lo que se anade esta en los ejes de ese edificio; `at`: origen de la malla en el mundo
  void frame(const Building& b, V3 at) { c_ = b.c, s_ = b.s, o_ = V3{b.x, 0, b.z} - at; }
  // Vertices en sentido antihorario vistos desde fuera; UV en repeticiones
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, V2 ta = {}, V2 tb = {}, V2 tc = {}, V2 td = {});
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, const V2 t[4], const uint8_t ao[4]);
  void tri(Mt m, V3 a, V3 b, V3 c, const uint8_t ao[3]) { const uint8_t k[4] = {ao[0], ao[1], ao[2], ao[2]}; const V2 t[4] = {}; quad(m, a, b, c, c, t, k); }
  void box(Mt m, V3 lo, V3 hi, float rep = 0, unsigned skip = 0);  // caras: 1 +X, 2 -X, 4 +Y, 8 -Y, 16 +Z, 32 -Z
  float shade = 1;                               // multiplica la luz ambiental de lo que se anade
  bool junto = false;                            // un trozo lejano: grupos grandes, sin partirlos por cercania. Se ve entero o no se ve
  bool cola = false;                             // lo que se anade se pinta al final de todo: a igual profundidad, gana lo demas
  float street = -1e6f;                          // cota de la acera: cerca del suelo llega menos cielo
  uint32_t finish(uint8_t* out, uint32_t room, Mesh& mesh);  // bytes usados, 0 si no cabe
  int count() const { return n_; }
  int dropped = 0;

 private:
  uint8_t light(V3 p) const;
  Q* q_ = nullptr;
  uint16_t* order_ = nullptr;
  int n_ = 0;
  const MatRef* mat_ = nullptr;
  float c_ = 1, s_ = 0;
  V3 o_;
};
// Todas las mallas de un trozo tienen el mismo origen: su esquina, a la cota que devuelve chunkY()
float chunkY(int sub);
inline V3 chunkOrigin(int sub, float y) { return {(float)(sub % kSectorsX) * kSectorSize, y, (float)(sub / kSectorsX) * kSectorSize}; }
void buildGroup(Mesher& m, int sub, int g, V3 at, int lod);   // las casas de la casilla `g` (0..8) del trozo. lod: 0 cerca, 1 media distancia
void buildFar(Mesher& m, int sub, V3 at);                     // relieve, masas de casas y viaducto de un trozo lejano
void buildLand(Mesher& m, int sub, int step, V3 at);          // relieve sin pavimentar, rio y viaducto; step: 1 o 2 casillas de 9 m
uint32_t pavingBytes(int sub);                                // lo que ocupara
uint32_t buildPaving(const MatRef* mat, int sub, uint8_t* out, uint32_t room, Mesh& mesh, V3 at);
int groupHouses(int sub, int g, int* out, int max);           // numeros de las casas de esa casilla
}  // namespace vi
