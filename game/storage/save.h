#pragma once
// Partidas guardadas. Cada ranura tiene el archivo bueno, una copia de la vez anterior y uno
// temporal: un corte de corriente en cualquier momento deja siempre al menos una valida.
#include <atomic>
#include "game/gameplay/missions.h"
#include "game/storage/storage.h"
namespace gp4 {
constexpr uint32_t kSaveMagic = 0x53345047, kSaveVersion = 1;  // "GP4S"
constexpr int kSlots = 4;                                      // 0 = automatica
struct SaveData {
  // Estado de la partida. Solo se anade al final: una partida antigua (mas corta) se
  // completa con los valores de fabrica.
  float x = 0, y = 0, z = 0, yaw = 0, hour = 9, health = 100;
  int32_t day = 1, sky = 0;
  int32_t money = 0, bank = 0, debt = 0, earned = 0, spent = 0, fines = 0, visited = 0;
  float km = 0, walked = 0, played = 0;  // segundos jugados
  uint32_t outfits = 1, wearing = 0;
  uint8_t items[8] = {};
  struct Car {
    uint8_t kind = 0, paint = 0, on = 0, tuned = 0;
    float health = 0, fuel = 0;
  } garage[8], last;                     // `last`: el vehiculo que tenia al lado o conducia
  float lx = 0, ly = 0, lz = 0, lyaw = 0;
  uint32_t missions = 0, spots = 0, races = 0;
  float best[8] = {};
  int32_t fares = 0, parcels = 0;
  char place[40] = "";                   // para la lista: calle o local
  int32_t gear = 0, ammo = 0, arrests = 0, escapes = 0;
};
struct SaveFile {
  uint32_t magic, version, size, seq, crc;  // crc: de version, size, seq y los `size` bytes de data
  SaveData data;
  uint32_t sum() const;
};
class SaveSystem {
 public:
  void begin(Storage* q, FileSystem* fs) { q_ = q, fs_ = fs; }
  bool scan();                                    // pide leer todas las ranuras
  bool write(int slot, const SaveData& d);        // false si ya hay una escritura en marcha
  void poll();                                    // hilo del juego, cada frame: recoge lo que ya ha terminado
  bool busy() const { return op_ != None; }
  bool lastOk() const { return ok_; }
  struct Slot {
    bool used = false, recovered = false, badVersion = false;  // recovered: se uso la copia
    uint32_t seq = 0;
    SaveData data;
  } slot[kSlots];                                 // del hilo del juego: la otra tarea nunca escribe aqui
  int newest() const;                             // ranura mas reciente, o -1

  // Operaciones reales, en la tarea de almacenamiento (y en las pruebas).
  static bool store(FileSystem& fs, int slot, const SaveData& d, uint32_t seq);
  static bool fetch(FileSystem& fs, int slot, Slot& out);

 private:
  static bool readOne(FileSystem& fs, const char* path, SaveFile& f, bool& bad);
  static void doScan(void* self);
  static void doWrite(void* self);
  Storage* q_ = nullptr;
  FileSystem* fs_ = nullptr;
  enum Op : uint8_t { None, Scan, Write } op_ = None;
  std::atomic<bool> done_{false};
  Slot fresh_[kSlots];                            // de la tarea de almacenamiento, hasta que done_ lo publica
  bool ok_ = true;
  int target_ = 0;
  uint32_t seq_ = 0;
  SaveData pending_;
};
}  // namespace gp4
