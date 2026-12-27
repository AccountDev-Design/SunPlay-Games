#pragma once
// Mallas del mundo: trozos de 117 m con todo su detalle, edificios de cerca y siluetas de lo lejano. Se piden desde el
// dibujo y se construyen en la tarea de archivos, en el segundo nucleo.
#include <atomic>
#include "fachadas.h"
namespace vi {
struct Tree8 { uint16_t x, z; int16_t y; uint8_t kind, look; };   // x, z: 1/256 m desde la esquina del trozo; look: giro y tamano
struct NearSlot {
  std::atomic<uint8_t> state{0}, busy{0};        // 0 libre, 1 pedido, 2 listo; busy: la tarea lo esta construyendo
  int16_t sub = -1;
  float urgency = 0;
  uint32_t used = 0;
  uint8_t* mem = nullptr;
  Mesh pave, land;
  Mesh* bld = nullptr;
  Tree8* tree = nullptr;
  int nbld = 0, ntree = 0;
  uint8_t step = 2;                              // relieve cada 9 o cada 18 m
};
struct DetailSlot {
  std::atomic<uint8_t> state{0};
  int16_t building = -1;
  float urgency = 0;
  uint32_t used = 0;
  uint8_t* mem = nullptr;
  Mesh mesh;
};
class Obra {
 public:
  static constexpr int kNear = 28, kDetail = 20;
  static constexpr uint32_t kNearBytes = 60 << 10, kDetailBytes = 40 << 10;  // el mayor de cada clase en todo el mapa: 57 y 37 KB (sim/medir_mallas)
  bool begin(const Extra* x);                    // reserva todo
  bool far(void (*progress)(int));               // siluetas de los 14 km2: quedan siempre en memoria
  // Hilo principal
  void want(V3 eye, V3 look, float radius);      // trozos que hacen falta
  const NearSlot* near(int sub) const { const int k = nearOf_[sub]; return k >= 0 && near_[k].state.load(std::memory_order_acquire) == 2 ? near_ + k : nullptr; }
  const Mesh* detail(int building, float dist, bool ask);
  bool forget(int big);                          // ese sector se va a soltar: olvida sus trozos. false: hay uno a medio construir
  bool settled(V3 at, float r) const;
  // Tarea de archivos
  bool build();                                  // un trabajo; false: nada pendiente
  const Mesh& farLand(int sub) const { return far_[sub]; }
  const Mesh* farBuilding(int id) const { return tall_[id] >= 0 ? far_ + kSectors + tall_[id] : nullptr; }
  uint32_t farBytes = 0;
  int pending = 0, late = 0, built = 0;

 private:
  void buildNear(NearSlot& n);
  const Extra* x_ = nullptr;
  Mesher mesher_;
  Mesh* far_ = nullptr;
  int16_t* tall_ = nullptr;
  NearSlot near_[kNear];
  DetailSlot detail_[kDetail];
  int16_t nearOf_[kSectors];
  int8_t* detailOf_ = nullptr;
  uint32_t frame_ = 1;
};
}  // namespace vi
