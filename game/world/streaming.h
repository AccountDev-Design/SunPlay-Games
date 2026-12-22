#pragma once
// Carga de sectores en segundo plano. El juego decide que necesita (update) y una
// tarea aparte lee de la USB (step): el dibujo nunca espera al disco.
#include <atomic>
#include "game/world/world_data.h"
#include "gp4/gfx.h"
#include "gp4/pack.h"
namespace gp4 {
// Zona de memoria con huecos de tamano variable. Solo la usa el hilo principal.
class Arena {
 public:
  void begin(uint8_t* mem, uint32_t size) { mem_ = mem, size_ = size, n_ = 0; }
  uint8_t* alloc(uint32_t n);  // nullptr si no hay hueco
  void free(const uint8_t* p);
  uint32_t used() const;
  uint32_t size() const { return size_; }

 private:
  static constexpr int kMax = 64;
  struct Block {
    uint32_t ofs, n;
  } b_[kMax];  // ocupados, ordenados por posicion
  uint8_t* mem_ = nullptr;
  uint32_t size_ = 0;
  int n_ = 0;
};

class Streamer {
 public:
  static constexpr int kSlots = 40;
  bool begin(FileSystem* fs, const WorldData* w, const Assets* common, const char* path, uint32_t arenaBytes);
  // Hilo principal, una vez por frame. `budget`: paletas que se pueden iluminar.
  void update(V3 focus, V3 vel, V3 look, const Gfx& g, int budget, bool active = true);
  // Tarea de carga: hace un trabajo y devuelve true, o false si no hay nada pendiente.
  bool step();
  const Assets* sector(int s) const { return get(s); }
  const Assets* detail(int s) const { return get(kFirstDetail + s); }
  const Assets* far() const { return get(kFarChunk); }
  const Assets* interior(int chunk) const { return get(chunk); }
  void wantInterior(int chunk) { interior_ = chunk; }  // -1 = ninguno
  void relightAll(const Gfx& g);                       // de golpe: durante un fundido a negro
  bool settled() const;                                // todo lo necesario cerca ya esta listo
  bool failed() const { return errors_ > 6; }          // la USB no responde
  void clearError() { errors_ = 0; }
  void dump() const;  // diagnostico: que hay en cada hueco
  struct Stats {
    int ready = 0, pending = 0;
    uint32_t used = 0, loads = 0, bytes = 0, crcErrors = 0, denied = 0;
  } stats;

 private:
  enum State : uint8_t { FREE, QUEUED, LOADING, LOADED, READY, BAD };
  struct Slot {
    int16_t chunk = -1;
    uint8_t* data = nullptr;
    uint16_t* lut = nullptr;
    int lit = 0;                  // paletas ya iluminadas en esta vuelta
    uint32_t serial = 0, turn = 0;  // luz de la ultima vuelta completa y de la que esta en curso
    std::atomic<float> prio{0};  // el juego la cambia mientras espera en la cola
    Assets pack;
  };
  const Assets* get(int chunk) const {
    const int s = of_[chunk];
    return s >= 0 && state_[s].load(std::memory_order_relaxed) == READY ? &slot_[s].pack : nullptr;
  }
  float need(int chunk, float margin) const;  // distancia de uso; negativa si sobra
  bool drop(int s);  // false si la tarea acaba de empezar a leerlo
  bool queue(int chunk, float prio);
  Slot slot_[kSlots];
  // En memoria interna: las operaciones atomicas compuestas no valen en la PSRAM.
  std::atomic<uint8_t>* state_ = nullptr;
  int16_t of_[kFirstInterior + 24];
  Arena arena_;
  FileSystem* fs_ = nullptr;
  const WorldData* w_ = nullptr;
  const Assets* common_ = nullptr;
  char path_[96] = "";
  int file_ = -1;
  int interior_ = -1, spin_ = 0;
  V3 focus_, ahead_, look_;
  std::atomic<int> errors_{0};
  std::atomic<uint32_t> loads_{0}, bytes_{0}, crcErrors_{0};
};
}  // namespace gp4
