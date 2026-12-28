#pragma once
// Carga en segundo plano. El juego decide que necesita (update) y la tarea de archivos lee de la unidad y construye las
// mallas (step): el dibujo nunca espera al disco.
//
//   sectores   suelo, alturas y superficies de 468 x 468 m; ocho huecos
//   mallas     trozos de 117 m y detalle de edificios, construidos aqui (src/obra.h)
//   coches     un modelo por hueco, de los 500 del catalogo
//   interior   el local donde se entra; uno cada vez
#include <atomic>
#include "../../src/obra.h"
#include "game/world/world_data.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
namespace gp4 {
class Streamer {
 public:
  static constexpr int kSec = 8, kCarSlots = 28;
  bool begin(FileSystem* fs, const WorldData* w, const Assets* common);
  // Hilo principal, una vez por imagen
  void update(V3 focus, V3 vel, V3 look, const Gfx& g, int budget, bool active = true);
  bool step();                                   // tarea de carga: un trabajo; false si no hay nada pendiente
  const Assets* interior(int chunk) const { return in_.chunk == chunk && in_.state.load(std::memory_order_acquire) == READY ? &in_.pack : nullptr; }
  void wantInterior(int chunk) { interior_ = chunk; }   // -1 = ninguno
  void (*onCar)(int model, const ObjSet& s) = nullptr;   // recien leido, antes de que nadie lo dibuje
  const ObjSet* car(int model);                  // malla de un modelo; si no esta, la pide y devuelve nullptr
  void relightAll(const Gfx&) {}                 // las paletas son todas comunes: no hay nada propio de cada sector
  bool settled() const;                          // todo lo necesario cerca ya esta listo
  bool failed() const { return errors_ > 6; }    // la unidad no responde
  void clearError() { errors_ = 0; }
  void dump() const;
  vi::Obra obra;
  struct Stats {
    int ready = 0, pending = 0;
    uint32_t used = 0, loads = 0, bytes = 0, crcErrors = 0, denied = 0;
  } stats;
  float lod = 1;                                 // hasta donde se construyen trozos con detalle

 private:
  enum State : uint8_t { FREE, QUEUED, LOADING, LOADED, READY, BAD };
  struct Slot {
    std::atomic<uint8_t> state{FREE};            // solo lecturas y escrituras simples: puede vivir en PSRAM
    int16_t chunk = -1;
    std::atomic<float> prio{0};
    std::atomic<uint32_t> used{0};
    uint8_t* data = nullptr;
    Assets pack;
  };
  struct Bin {                                   // archivo con piezas sueltas: cabecera, tabla y datos
    int file = -1;
    uint32_t n = 0, most = 0;
    WChunk* tab = nullptr;
  };
  bool openBin(Bin& b, const char* path);
  bool fetch(int& file, const char* path, const WChunk& c, uint8_t* to);
  Slot sec_[kSec], car_[kCarSlots], in_;
  int16_t carOf_[512];
  Bin cars_, rooms_;
  FileSystem* fs_ = nullptr;
  const WorldData* w_ = nullptr;
  const Assets* common_ = nullptr;
  int file_ = -1, interior_ = -1;
  uint32_t frame_ = 0;
  V3 focus_;
  bool active_ = false;
  // Solo lecturas y escrituras simples: esto vive en PSRAM, donde sumar de forma atomica no funciona
  template <class T, class N> static void add(std::atomic<T>& a, N n) { a.store(a.load(std::memory_order_relaxed) + (T)n, std::memory_order_relaxed); }
  std::atomic<int> errors_{0};
  std::atomic<uint32_t> loads_{0}, bytes_{0}, crcErrors_{0};
};
}  // namespace gp4
