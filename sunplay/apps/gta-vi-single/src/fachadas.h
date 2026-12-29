#pragma once
// Construye en la consola las mallas del mundo a partir de los datos compactos. Cada edificio sale de su estilo, sus
// medidas y su semilla: 3117 edificios distintos sin guardar ninguno.
#include "materiales.h"
#include "mundo.h"
namespace vi {
// Cuadrilateros sueltos que luego se agrupan por material y orientacion.
class Mesher {
 public:
  static constexpr int kMax = 2200;
  bool create();                                 // reserva la mesa de trabajo (PSRAM)
  void begin(const MatRef* m) { mat_ = m, n_ = 0, dropped = 0, shade = 1, street = -1e6f; }
  struct Q { V3 p[4]; int16_t uv[4][2]; uint8_t ao[4], mt, face; };
  // Vertices en sentido antihorario vistos desde fuera; UV en repeticiones
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, V2 ta = {}, V2 tb = {}, V2 tc = {}, V2 td = {});
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, const V2 t[4], const uint8_t ao[4]);
  void tri(Mt m, V3 a, V3 b, V3 c, const uint8_t ao[3]) { const uint8_t k[4] = {ao[0], ao[1], ao[2], ao[2]}; const V2 t[4] = {}; quad(m, a, b, c, c, t, k); }
  void box(Mt m, V3 lo, V3 hi, float rep = 0, unsigned skip = 0);  // caras: 1 +X, 2 -X, 4 +Y, 8 -Y, 16 +Z, 32 -Z
  float shade = 1;                               // multiplica la luz ambiental de lo que se anade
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
};
void buildBuilding(Mesher& m, int index, int lod);            // 0 cerca, 1 media distancia; en los ejes del edificio
void buildSilhouette(Mesher& m, int index, V3 at, bool own);  // volumen lejano; own: en sus ejes; si no, en el mundo menos `at`
void buildFar(Mesher& m, int sub);                            // terreno, tableros y casas bajas de un trozo lejano; origen en su esquina
void buildLand(Mesher& m, int sub, int step);                 // relieve sin pavimentar, agua y tableros; step: 1 o 2 casillas de 9 m
uint32_t pavingBytes(int sub);                                // lo que ocupara
uint32_t buildPaving(const MatRef* mat, int sub, uint8_t* out, uint32_t room, Mesh& mesh);
constexpr float kLow = 11.5f;                                 // por debajo, el edificio lejano va en la malla de su trozo
}  // namespace vi
