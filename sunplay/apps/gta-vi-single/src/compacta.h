#pragma once
// Mallas de vehiculos comprimidas. Con 3.500 modelos distintos, el formato de consola tal cual ocuparia 148 MB; asi ocupa unos 30 y, de
// lejos, de cada coche solo se leen 0,8 KB. Lo escribe herramientas/compactar.h y lo descomprime la tarea de archivos de la consola.
//
//   coches.bin   [cabecera][fichas][tablas de Huffman][piezas...]      tres piezas por modelo: cerca, media distancia y lejos
//
// Las posiciones van a 1/1024 m. Cada coordenada es su puesto en una lista de las usadas hace poco: una carroceria torneada repite
// casi siempre las mismas. Un vertice puede ser el espejo de otro. Todo se comprueba al descomprimir: un archivo danado no llega al dibujo.
#include "gp4/mesh.h"
namespace vi {
using namespace gp4;
constexpr uint32_t kCarMagic = 0x32524356;       // "VCR2"
constexpr float kCarUnit = 1 / 1024.f;
constexpr int kCarLevels = 3, kCarMaxBits = 11, kMeshes = 2;   // la de media distancia lleva dos mallas: el coche y quien va dentro
enum CarStream : uint8_t { CS_HEAD, CS_IDX, CS_MIRROR, CS_X, CS_Y, CS_Z, CS_NORMAL, CS_NA, CS_NB, CS_AO, CS_BONE, CS_UV, CS_COUNT };
struct CarFileHeader { uint32_t magic, n, most[kCarLevels], packed[kCarLevels]; };         // most: memoria de la pieza mayor; packed: lo mismo comprimida
struct CarEntry { uint32_t ofs; uint16_t size[kCarLevels], mem[kCarLevels]; };              // piezas seguidas: suma de 16 bits y datos. mem: memoria que ocupa abierta, en bloques de 8 bytes
static_assert(sizeof(CarFileHeader) == 32 && sizeof(CarEntry) == 16);
struct CarPiece { Mesh mesh[kMeshes]; };         // al principio de la memoria de la pieza
class CarCodec {
 public:
  bool begin(const uint8_t (*lens)[256]);        // longitudes de cada tabla; false si no son validas o falta memoria
  // false: datos danados. `ntex` y `npal`: los del paquete comun
  bool decode(const uint8_t* in, uint32_t n, uint8_t* out, uint32_t cap, uint32_t ntex, uint32_t npal) const;
 private:
  uint16_t (*table_)[1 << kCarMaxBits] = nullptr;   // simbolo << 4 | bits
};
// Lista de valores recientes, comun al que escribe y al que lee
struct Recent {
  static constexpr int kMax = 250;
  int32_t v[kMax];
  int n = 0;
  void front(int k) { const int32_t x = v[k]; for (; k > 0; --k) v[k] = v[k - 1]; v[0] = x; }
  void add(int32_t x) { if (n < kMax) ++n; for (int k = n - 1; k > 0; --k) v[k] = v[k - 1]; v[0] = x; }
};
constexpr int kNew = 255;                        // simbolo: valor que no esta en la lista
constexpr int kOct = 24;                         // normales: octaedro de 49 x 49
inline void octNormal(int a, int b, int8_t o[3]) {
  float x = (float)a / kOct, y = (float)b / kOct, z = 1 - fabsf(x) - fabsf(y);
  if (z < 0) { const float t = x; x = (1 - fabsf(y)) * (t >= 0 ? 1.f : -1.f), y = (1 - fabsf(t)) * (y >= 0 ? 1.f : -1.f); }
  const float k = 127 / sqrtf(x * x + y * y + z * z);
  o[0] = (int8_t)lroundf(x * k), o[1] = (int8_t)lroundf(y * k), o[2] = (int8_t)lroundf(z * k);
}
}  // namespace vi
