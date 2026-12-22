#pragma once
// Paquete de recursos: un unico bloque binario que se lee sin convertir nada.
// Lo crea tools/pack.cpp en el PC. En la placa vendra de la flash (benchmark) o
// del USB (juego).
#include <vector>
#include "gp4/mesh.h"
namespace gp4 {
constexpr uint32_t kPackMagic = 0x34504750;  // "PGP4"
constexpr uint32_t kPackVersion = 2;
struct PackHeader {
  uint32_t magic, version, size, crc;  // ver packCrc()
  uint32_t ntex, npal, ntexels, nmesh, nset, nv, nidx, ncl;
  uint32_t oTex, oPal, oTexels, oSky, oMesh, oSet, oV, oIdx, oCl;
  uint32_t oExtra, nExtra, reserved;  // datos propios del sector (colisiones...)
};
struct PackMesh {
  float scale;
  Sphere bound;
  uint32_t v, nv, idx, nidx, cl, ncl;
};
struct PackSet {  // un objeto con sus niveles de detalle
  char name[24];
  uint16_t mesh[3];
  uint8_t levels, npaint;
  float d1, d2;
  uint16_t paint[8];  // paletas alternativas (la 0 es la original)
};
struct ObjSet {
  const Mesh* lod[3] = {};
  int levels = 0;
  float d1 = 0, d2 = 0;
  const PackSet* info = nullptr;
  const Mesh& pick(float d) const { return *lod[levels > 2 && d > d2 ? 2 : levels > 1 && d > d1 ? 1 : 0]; }
};
uint32_t crc32(const void* data, size_t n, uint32_t seed = 0);
uint32_t packCrc(const void* blob, size_t n);  // de todo el paquete, con el campo crc a cero
// Memoria de las tablas de cada paquete abierto. Hay un paquete por sector cargado: en la placa
// deben ir a la PSRAM, o los 40 sectores se comen la memoria interna. El firmware cambia estas dos.
extern void* (*packAlloc)(size_t);
extern void (*packFree)(void*);
template <class T>
struct PackMem {
  using value_type = T;
  PackMem() = default;
  template <class U>
  PackMem(const PackMem<U>&) {}
  T* allocate(size_t n) { return (T*)packAlloc(n * sizeof(T)); }
  void deallocate(T* p, size_t) { packFree(p); }
  bool operator==(const PackMem&) const { return true; }
};
class Assets {
 public:
  // Devuelve nullptr si todo es correcto, o el motivo del fallo. No copia datos:
  // `blob` debe seguir vivo. Comprueba tamanos, indices y crc: un paquete danado
  // se rechaza aqui y nunca llega al motor de dibujo.
  // `common`: paquete comun al que se refiere un paquete de sector.
  const char* open(const void* blob, size_t size, const Assets* common = nullptr, bool checkCrc = true);
  void close();
  const ObjSet* find(const char* name) const;  // nullptr si no existe
  const TexBank& bank() const { return bank_; }
  size_t sets() const { return sets_.size(); }
  const ObjSet& set(size_t i) const { return sets_[i]; }
  const Mesh& mesh(size_t i) const { return mesh_[i]; }
  size_t meshes() const { return mesh_.size(); }
  const uint8_t* extra() const { return extra_; }
  uint32_t extraSize() const { return nextra_; }
  void setLut(const uint16_t* lut) { local_.lut = lut; }  // tablas de luz de un sector

 private:
  TexBank bank_;
  std::vector<Mesh, PackMem<Mesh>> mesh_;
  std::vector<ObjSet, PackMem<ObjSet>> sets_;
  LocalBank local_;
  const uint8_t* extra_ = nullptr;
  uint32_t nextra_ = 0;
};
}  // namespace gp4
