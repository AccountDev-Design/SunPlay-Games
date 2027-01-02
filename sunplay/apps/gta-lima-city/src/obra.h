#pragma once
// Mallas del distrito: trozos de 117 m con todo su detalle, grupos de casas de cerca y trozos lejanos. Se piden desde el dibujo y se construyen en la
// tarea de archivos, en el segundo nucleo. Nada es permanente: lo que queda atras se suelta.
//
//   cerca     a menos de 205 m    32 trozos: calzada, relieve y las casas en nueve casillas de 39 m
//   detalle   a menos de 25 m     las mismas casas con toldos, rejas, azoteas con tanque y ropa tendida
//   lejos     hasta la bruma      relieve cada 39 m y masas de casas
//
// Un trozo de cerro vacio ocupa 5 KB y uno de Mangomarca 108: cada malla recibe la memoria justa, dentro de una zona por nivel (sim/medir_trozos).
#include <atomic>
#include "fachadas.h"
namespace vi {
struct Tree8 { uint16_t x, z; int16_t y; uint8_t kind, look; };
// Puerta entre el hilo del juego y la tarea de archivos: quien reparte los huecos la tiene unos microsegundos, y si esta ocupada se
// vuelve a intentar luego; nadie espera. Es una operacion atomica compuesta: debe estar en memoria interna (en PSRAM no funcionan).
struct Gate {
  std::atomic<uint32_t> v{0};
  bool enter() { uint32_t e = 0; return v.compare_exchange_strong(e, 1, std::memory_order_acquire); }
  void leave() { v.store(0, std::memory_order_release); }
};
// Los campos atomicos de los huecos solo se leen y se escriben: esos si pueden vivir en PSRAM.
struct NearSlot {
  std::atomic<uint8_t> state{0};                 // 0 libre, 1 pedido, 2 listo, 3 se esta construyendo: es de la tarea, 4 no cabia
  int32_t sub = -1;
  std::atomic<float> urgency{0};
  uint32_t used = 0;
  uint8_t* mem = nullptr;                        // solo lo toca la tarea
  float y = 0;                                   // cota del origen de sus mallas
  Mesh pave, land, grupo[9];
  uint8_t step = 2;                              // relieve cada 9 o cada 18 m
  Tree8* tree = nullptr;
  int ntree = 0;
};
struct DetailSlot {
  std::atomic<uint8_t> state{0};
  int32_t group = -1;                            // trozo * 9 + casilla
  std::atomic<float> urgency{0};
  uint32_t used = 0;
  uint8_t* mem = nullptr;
  float y = 0;
  Mesh mesh;
};
struct FarSlot {
  std::atomic<uint8_t> state{0};                 // 5: soltar; lo hace la tarea, que es quien reparte su memoria
  int32_t sub = -1;
  std::atomic<float> urgency{0};
  uint32_t used = 0;
  uint8_t* mem = nullptr;
  float y = 0;
  Mesh mesh;
};
// Zona de memoria con huecos de tamano variable, ordenados por posicion. La usa un solo hilo.
class Bloques {
 public:
  void begin(uint8_t* m, uint32_t n) { mem_ = m, size_ = n, n_ = 0; }
  uint8_t* alloc(uint32_t n);
  void free(const uint8_t* p);
  uint32_t used() const { uint32_t s = 0; for (int i = 0; i < n_; ++i) s += b_[i].n; return s; }

 private:
  static constexpr int kMax = 264;
  struct { uint32_t ofs, n; } b_[kMax];
  uint8_t* mem_ = nullptr;
  uint32_t size_ = 0;
  int n_ = 0;
};
class Obra {
 public:
  static constexpr int kNear = 32, kDetail = 16, kFarN = 256;
  static constexpr uint32_t kNearBytes = 2000 << 10, kDetailBytes = 400 << 10, kFarBytes = 1500 << 10, kTemp = 148 << 10;
  bool begin(const Extra* x);                    // reserva todo
  // Hilo principal
  void want(V3 eye, V3 look, float radius);      // trozos cercanos que hacen falta
  void wantFar(V3 eye, V3 look, float reach);    // y los lejanos
  const NearSlot* near(int sub) const { const NearSlot& q = near_[nearAt_[nearKey(sub)]]; return q.sub == sub && q.state.load(std::memory_order_acquire) == 2 ? &q : nullptr; }
  const FarSlot* far(int sub) const { const int k = farAt_[farKey(sub)]; return k >= 0 && far_[k].sub == sub && far_[k].state.load(std::memory_order_acquire) == 2 ? far_ + k : nullptr; }
  void seen(const FarSlot* f) { const_cast<FarSlot*>(f)->used = frame_; }
  const DetailSlot* detail(int group, float dist, bool ask);
  bool forget(int big);                          // ese sector se va a soltar: olvida sus trozos. false: hay uno a medio construir
  // Mientras se construye se leen las paginas: no se puede poner ni quitar ninguna. Quien lo necesita, pide paso
  void begin() { ask_.store(0, std::memory_order_release); }   // al empezar cada imagen, con la puerta
  bool free() { const bool ok = !building_.load(std::memory_order_acquire); ask_.store(!ok, std::memory_order_release); return ok; }
  bool settled(V3 at, float r) const;
  // Tarea de archivos
  struct Job { NearSlot* near = nullptr; DetailSlot* detail = nullptr; FarSlot* far = nullptr; };
  bool pick(Job& j);                             // con la puerta: elige lo mas urgente. false: nada pendiente
  void make(const Job& j);                       // sin ella: lo construye
  Gate* gate = nullptr;
  std::atomic<uint32_t> farUsed{0}, nearUsed{0}, detailUsed{0}, nearTop{0}, detailTop{0};   // para el medidor: memoria en uso y lo mas grande construido
  std::atomic<int> pending{0}, late{0}, built{0};  // solo los escribe la tarea

 private:
  static int nearKey(int sub) { return (sub / kSectorsX & 15) << 4 | (sub % kSectorsX & 15); }
  static int farKey(int sub) { return (sub / kSectorsX & 31) << 5 | (sub % kSectorsX & 31); }
  bool buildNear(NearSlot& n);                   // false: no queda memoria; el juego soltara lo mas lejano
  uint32_t desaloja_ = 0;                        // trozos soltados por falta de sitio: para el medidor
  bool buildFar_(FarSlot& f);                    // false: no hay sitio, o su pagina ya no esta; se vuelve a pedir
  const Extra* x_ = nullptr;
  Mesher mesher_;
  NearSlot near_[kNear];
  DetailSlot detail_[kDetail];
  FarSlot* far_ = nullptr;
  Bloques farMem_, nearMem_, detailMem_;
  uint8_t* temp_ = nullptr;
  uint8_t nearAt_[256] = {};
  int16_t farAt_[1024];
  uint32_t frame_ = 1;
  std::atomic<uint8_t> building_{0}, ask_{0};
};
}  // namespace vi
