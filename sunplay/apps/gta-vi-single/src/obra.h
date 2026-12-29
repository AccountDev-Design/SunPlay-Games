#pragma once
// Mallas del mundo: trozos de 117 m con todo su detalle, edificios de cerca y siluetas de lo lejano. Se piden desde el
// dibujo y se construyen en la tarea de archivos, en el segundo nucleo.
#include <atomic>
#include "fachadas.h"
namespace vi {
struct Tree8 { uint16_t x, z; int16_t y; uint8_t kind, look; };   // x, z: 1/256 m desde la esquina del trozo; look: giro y tamano
// Puerta entre el hilo del juego y la tarea de archivos: quien reparte los huecos la tiene unos microsegundos, y si esta ocupada se
// vuelve a intentar luego; nadie espera. Es una operacion atomica compuesta: debe estar en memoria interna (en PSRAM no funcionan).
struct Gate {
  std::atomic<uint32_t> v{0};
  bool enter() { uint32_t e = 0; return v.compare_exchange_strong(e, 1, std::memory_order_acquire); }
  void leave() { v.store(0, std::memory_order_release); }
};
// Los campos atomicos de los huecos solo se leen y se escriben: esos si pueden vivir en PSRAM.
struct NearSlot {
  std::atomic<uint8_t> state{0};                 // 0 libre, 1 pedido, 2 listo, 3 se esta construyendo: es de la tarea
  int16_t sub = -1;
  std::atomic<float> urgency{0};
  uint32_t used = 0, room = 0;                   // room: lo que cabe en `mem`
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
  std::atomic<float> urgency{0};
  uint32_t used = 0, room = 0;
  uint8_t* mem = nullptr;
  Mesh mesh;
};
class Obra {
 public:
  static constexpr int kNear = 28, kDetail = 20;
  // El mayor de cada clase en todo el mapa ocupa 50 y 37 KB, pero la mayoria caben en 30 y 18 (sim/medir_mallas): parte de los
  // huecos son grandes y parte pequenos. Lo que no cabe en uno pequeno queda apuntado y se rehace en uno grande.
  static constexpr int kNearBig = 18, kDetailBig = 8;   // desde ningun punto del mapa hacen falta mas de 18 trozos grandes a la vez
  static constexpr uint32_t kNearBytes = 53 << 10, kNearSmall = 30 << 10, kDetailBytes = 39 << 10, kDetailSmall = 18 << 10;
  Mesher& table() { return mesher_; }            // solo antes de que la tarea empiece a construir
  bool begin(const Extra* x);                    // reserva todo
  bool far(void (*progress)(int));               // siluetas de los 14 km2: quedan siempre en memoria
  // Hilo principal
  void want(V3 eye, V3 look, float radius);      // trozos que hacen falta
  const NearSlot* near(int sub) const { const int k = nearOf_[sub]; return k >= 0 && near_[k].state.load(std::memory_order_acquire) == 2 ? near_ + k : nullptr; }
  const Mesh* detail(int building, float dist, bool ask);
  bool forget(int big);                          // ese sector se va a soltar: olvida sus trozos. false: hay uno a medio construir
  // Mientras se construye se leen los sectores: no se puede poner ni quitar ninguno. Quien lo necesita, pide paso
  void begin() { ask_.store(0, std::memory_order_release); }   // al empezar cada imagen, con la puerta
  bool free() { const bool ok = !building_.load(std::memory_order_acquire); ask_.store(!ok, std::memory_order_release); return ok; }
  bool settled(V3 at, float r) const;
  // Tarea de archivos
  struct Job { NearSlot* near = nullptr; DetailSlot* detail = nullptr; };
  bool pick(Job& j);                             // con la puerta: elige lo mas urgente. false: nada pendiente
  void make(const Job& j);                       // sin ella: lo construye
  bool build();                                  // las dos cosas; false: nada pendiente
  Gate* gate = nullptr;
  const Mesh& farLand(int sub) const { return far_[sub]; }
  const Mesh* farBuilding(int id) const { return tall_[id] >= 0 ? far_ + kSectors + tall_[id] : nullptr; }
  uint32_t farBytes = 0;
  std::atomic<int> pending{0}, late{0}, built{0};  // solo los escribe la tarea

 private:
  bool buildNear(NearSlot& n);                   // false: no cabe en ese hueco
  const Extra* x_ = nullptr;
  Mesher mesher_;
  Mesh* far_ = nullptr;
  int16_t* tall_ = nullptr;
  NearSlot near_[kNear];
  DetailSlot detail_[kDetail];
  int16_t nearOf_[kSectors];
  int8_t* detailOf_ = nullptr;
  uint8_t bigSub_[(kSectors + 7) / 8] = {}, *bigBld_ = nullptr;   // los que ya se sabe que necesitan un hueco grande
  static bool big(const uint8_t* m, int i) { return m[i >> 3] >> (i & 7) & 1; }
  uint32_t frame_ = 1;
  std::atomic<uint8_t> building_{0}, ask_{0};
};
}  // namespace vi
