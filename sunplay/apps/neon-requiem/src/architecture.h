#pragma once
// Construye en la consola las mallas de la ciudad a partir de los datos compactos de City. Cada edificio
// sale de su estilo, sus medidas y su semilla: 1288 edificios distintos sin guardar ninguno.
#include "city.h"
#include "materials.h"
namespace nr {
// Cuadrilateros sueltos que luego se agrupan por material y orientacion. Uno por tarea constructora.
class Mesher {
 public:
  static constexpr int kMax = 1500;
  bool create();                                 // reserva la mesa de trabajo (PSRAM)
  void begin(const MatRef* m) { mat_ = m, n_ = 0, dropped = 0; }
  struct Q { V3 p[4]; int16_t uv[4][2]; uint8_t ao[4], mt, face; };
  // Vertices en sentido antihorario vistos desde fuera; UV en repeticiones
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, V2 ta = {}, V2 tb = {}, V2 tc = {}, V2 td = {});
  void quad(Mt m, V3 a, V3 b, V3 c, V3 d, const V2 t[4], const uint8_t ao[4]);
  void tri(Mt m, V3 a, V3 b, V3 c, const uint8_t ao[3]) { const uint8_t k[4] = {ao[0], ao[1], ao[2], ao[2]}; const V2 t[4] = {}; quad(m, a, b, c, c, t, k); }
  void box(Mt m, V3 lo, V3 hi, float rep = 0, unsigned skip = 0);  // caras: 1 +X, 2 -X, 4 +Y, 8 -Y, 16 +Z, 32 -Z
  float shade = 1;                               // multiplica la luz ambiental de lo que se anade
  float street = 0;                              // cota de la calle: abajo llega el resplandor de los neones
  // Bytes que ocupara la malla, y volcado a `out` (alineado a 16). Devuelve lo usado, 0 si no cabe.
  uint32_t finish(uint8_t* out, uint32_t room, Mesh& mesh);
  int count() const { return n_; }
  int dropped = 0;

 private:
  uint8_t light(V3 p) const;
  Q* q_ = nullptr;
  uint16_t* order_ = nullptr;
  int n_ = 0;
  const MatRef* mat_ = nullptr;
};
void buildBuilding(Mesher& m, int index, int lod);            // 0 cerca, 1 media distancia; en el espacio del edificio
void buildFar(Mesher& m, int sector);                         // terreno lejano de un sector; origen en su esquina
void buildFarBuilding(Mesher& m, int id);                     // silueta de un edificio, en sus ejes
void buildGround(Mesher& m, int sector, bool hills);          // tableros, tunel, agua y monte; el pavimento va aparte
uint32_t buildPaving(const MatRef* mat, int sector, uint8_t* out, uint32_t room, Mesh& mesh);  // pavimento, directo desde los datos
}  // namespace nr
