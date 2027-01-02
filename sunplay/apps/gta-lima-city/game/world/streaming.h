#pragma once
// Carga en segundo plano. El juego decide que necesita (update) y la tarea de archivos lee de la unidad y construye las
// mallas (step): el dibujo nunca espera al disco.
//
//   hojas      el indice, por partes de 1,9 km: las de alrededor, la del destino y las que ensena el mapa. Sin la suya, una pagina no se puede pedir
//   sectores   paginas de 468 x 468 m con todo lo que hay en ellas: suelo, calles, casas y mobiliario; diez huecos
//   lejanas    2 KB por sector: relieve grueso y masas de casas, hasta donde llega la vista
//   mallas     trozos de 117 m cerca y lejos, y detalle de las casas, construidos aqui (src/obra.h)
//   coches     de cada modelo, solo el detalle que hace falta: tres piezas sueltas y comprimidas (src/compacta.h)
//   interior   el local donde se entra; uno cada vez
#include <atomic>
#include "src/compacta.h"
#include "../../src/obra.h"
#include "game/world/world_data.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
namespace gp4 {
// Zona de memoria con huecos de tamano variable. Solo la usa el hilo del juego.
class Arena {
 public:
  void begin(uint8_t* mem, uint32_t size) { mem_ = mem, size_ = size, n_ = 0; }
  uint8_t* alloc(uint32_t n);                    // nullptr si no hay hueco
  void free(const uint8_t* p);
  uint32_t used() const;

 private:
  static constexpr int kMax = 160;
  static_assert(kMax >= WorldData::kSlots);
  struct Block { uint32_t ofs, n; } b_[kMax];    // ocupados, ordenados por posicion
  uint8_t* mem_ = nullptr;
  uint32_t size_ = 0;
  int n_ = 0;
};
class Streamer {
 public:
  static constexpr int kSec = vi::kPages, kPieces = 150;
  static constexpr uint32_t kFarBytes = 190 << 10;
  static constexpr uint32_t kHojaBytes = 480 << 10;  // hojas del indice. Lo peor que se puede pedir hoy, centro y un pasillo de 6,5 km: 435 KB
  static constexpr float kHojaCerca = 1500;          // alrededor del jugador siempre estan las calles hasta aqui
  static constexpr uint32_t kCarBytes = 800 << 10;   // para todas las piezas de coches: unos 8 de cerca, 20 a media distancia y 90 lejos
  bool begin(FileSystem* fs, WorldData* w, const Assets* common);
  // Hilo principal, una vez por imagen
  void update(V3 focus, V3 vel, V3 look, const Gfx& g, int budget, bool active = true);
  bool step();                                   // tarea de carga: un trabajo; false si no hay nada pendiente
  const Assets* interior(int chunk) const { return in_.chunk == chunk && in_.state.load(std::memory_order_acquire) == READY ? &in_.pack : nullptr; }
  void wantInterior(int chunk) { interior_ = chunk; }   // -1 = ninguno
  void (*onCar)(int model, const Mesh& m) = nullptr;     // recien leida, antes de que nadie la dibuje
  // Pieza de un modelo: 0 de cerca (interior y puertas), 1 a media distancia (la segunda malla es quien va dentro), 2 lejos (con sus ruedas).
  // Si no esta, la pide y devuelve nullptr.
  const vi::CarPiece* piece(int model, int level);
  const vi::CarPiece* loaded(int model, int level) {   // solo si ya esta
    const int k = carOf_[model * 3 + level];
    if (k >= kPieces || car_[k].state.load(std::memory_order_acquire) != READY) return nullptr;
    car_[k].used = frame_;
    return (const vi::CarPiece*)car_[k].data;
  }
  const ObjSet* car(int model, ObjSet& all);     // las tres a la vez, para las pruebas
  uint32_t carBytes() const { return arena_.used(); }
  int carPieces() const { int n = 0; for (const CarSlot& s : car_) n += s.chunk >= 0; return n; }
  void relightAll(const Gfx&) {}                 // las paletas son todas comunes: no hay nada propio de cada sector
  bool settled() const;                          // todo lo necesario cerca ya esta listo
  bool failed() const { return errors_ > 6; }    // la unidad no responde
  void clearError() { errors_ = 0; }
  void dump() const;
  vi::Obra obra;
  struct Stats {
    int ready = 0, pending = 0;
    uint32_t used = 0, loads = 0, bytes = 0, crcErrors = 0, denied = 0;
    int hojas = 0, hojasFaltan = 0;              // del indice: cargadas y pedidas
    uint32_t hojaBytes = 0, hojaMax = 0;         // ocupado, con lo que se guarda por si se vuelve; y lo que de verdad hacia falta a la vez, lo mas
  } stats;
  float lod = 1;                                 // hasta donde se construyen trozos con detalle
  float reach = 800;                             // y hasta donde los lejanos

 private:
  enum State : uint8_t { FREE, QUEUED, LOADING, LOADED, READY, BAD };
  struct Slot {
    std::atomic<uint8_t> state{FREE};            // solo lecturas y escrituras simples: puede vivir en PSRAM
    int32_t chunk = -1;
    std::atomic<float> prio{0};
    std::atomic<uint32_t> used{0};
    uint8_t* data = nullptr;
    Assets pack;
  };
  struct CarSlot {
    std::atomic<uint8_t> state{FREE};
    int16_t chunk = -1;                          // modelo * 3 + detalle
    std::atomic<uint32_t> used{0};
    uint8_t* data = nullptr;
  };
  struct FarPage {
    std::atomic<uint8_t> state{FREE};
    int32_t sector = -1;
    std::atomic<float> prio{0};
    uint32_t used = 0;
    uint8_t* data = nullptr;
  };
  struct HojaSlot {
    std::atomic<uint8_t> state{FREE};
    int16_t hoja = -1;
    std::atomic<float> prio{0};
    uint32_t used = 0;
    uint8_t* data = nullptr;
  };
  void hojas(V3 p, V3 q);                        // que partes del indice hacen falta
  bool sueltaHoja(int k);                        // false: ahora no se puede
  HojaSlot hoja_[WorldData::kSlots];
  // La obra de las estaciones de la Linea 1 que quedan mas cerca: cada una, unos tres KB
  static constexpr int kObras = 3;
  struct EstSlot { std::atomic<uint8_t> state{FREE}; int8_t est = -1; uint8_t* data = nullptr; } est_[kObras];
  void estaciones(V3 p);
  bool conObra(int sector) const;
  Arena hojaArena_;
  bool openCars();
  bool fetchCar(int id, uint8_t* to);            // tarea: lee y descomprime
  struct Pieza { uint32_t ofs, size, crc, pad; };
  struct Bin {                                   // archivo con piezas sueltas: cabecera, tabla y datos
    int file = -1;
    uint32_t n = 0, most = 0;
    Pieza* tab = nullptr;
  };
  bool openBin(Bin& b, const char* path);
  bool fetch(int& file, const char* path, const WChunk& c, uint8_t* to, bool sum = true);
  Slot sec_[kSec], in_;
  FarPage lejos_[vi::kLejos];
  Arena farArena_;
  CarSlot car_[kPieces];
  Arena arena_;
  uint8_t* carOf_ = nullptr;                     // [modelo * 3 + detalle] -> hueco, o 255
  vi::CarCodec codec_;
  vi::CarFileHeader carHead_{};
  vi::CarEntry* carTab_ = nullptr;
  uint8_t* packed_ = nullptr;                    // de la tarea: la pieza tal como viene de la unidad
  int carFile_ = -1;
  Bin rooms_;
  FileSystem* fs_ = nullptr;
  WorldData* w_ = nullptr;
  const Assets* common_ = nullptr;
  int file_ = -1, interior_ = -1;
  uint32_t frame_ = 0;
  int lejosN_ = 0;
  bool farAsked_ = false;
  V3 focus_;
  bool active_ = false;
  // Solo lecturas y escrituras simples: esto vive en PSRAM, donde sumar de forma atomica no funciona
  template <class T, class N> static void add(std::atomic<T>& a, N n) { a.store(a.load(std::memory_order_relaxed) + (T)n, std::memory_order_relaxed); }
  std::atomic<int> errors_{0};
  std::atomic<uint32_t> loads_{0}, bytes_{0}, crcErrors_{0};
};
}  // namespace gp4
