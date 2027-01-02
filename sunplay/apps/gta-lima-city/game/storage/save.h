#pragma once
// Partidas guardadas. Cada ranura tiene el archivo bueno, una copia de la vez anterior y uno temporal: un corte de corriente o
// un cable arrancado en cualquier momento deja siempre al menos una valida. Todo lo grande vive en PSRAM.
#include <atomic>
#include "game/gameplay/missions.h"
#include "game/storage/storage.h"
namespace gp4 {
constexpr uint32_t kSaveMagic = 0x534C4A53, kSaveVersion = 1;  // "SJLS": no se confunde con las de GTA VI TSE
constexpr int kSlots = 5;                                      // 0 = automatica
enum class Guardado : uint8_t { Bien, SinUnidad, SinSitio, NoEscribe };   // en que acaba un guardado, para decirlo con palabras
struct SaveData {
  // Solo se anade al final: una partida mas corta se completa con los valores de fabrica.
  struct Car {
    uint8_t kind = 0, paint = 0, on = 0, tuned = 0;
    uint16_t model = kNoModel, pad = 0;
    float health = 0, fuel = 0;
  };
  struct Hero {                          // lo de cada protagonista, por separado
    float x = 0, y = 0, z = 0, yaw = 0, health = 100;
    int32_t money = 0, bank = 0, debt = 0, earned = 0, spent = 0, fines = 0, visited = 0;
    float km = 0, walked = 0;
    uint32_t outfits = 1, wearing = 0;
    uint8_t items[8] = {};
    int32_t gear = 0, ammo = 0, placed = 0;
    Car garage[8];
  } hero[2];
  int32_t who = 0;                       // a quien se maneja: 0 Jason, 1 Lucia
  float hour = 9, played = 0;            // segundos jugados
  int32_t day = 1, sky = 0;
  uint32_t missions = 0, spots = 0, races = 0, scenes = 0;  // scenes: cinematicas vistas (galeria)
  uint8_t choice[4] = {};
  int32_t home = 0;
  float best[8] = {};
  int32_t fares = 0, parcels = 0, arrests = 0, escapes = 0;
  Car last;                              // el vehiculo que tenia al lado o conducia
  float lx = 0, ly = 0, lz = 0, lyaw = 0;
  char place[40] = "";                   // para la lista: calle o local
  struct Pin { float x = 0, z = 0; int32_t on = 0; } pin[8];    // marcadores puestos en el mapa
  int32_t nfleet = 0, nfolk = 0;
  Fleet::Saved fleet[90];                // vehiculos que no estan donde siempre
  Folk::Saved folk[500];                 // vecinos con algo que recordar
  // Desde la 1.1
  uint8_t goods[2][8] = {};              // objetos recogidos, de cada protagonista
  Case cases[Cases::kMax];               // expedientes abiertos
  Shop shops[64];                        // locales atracados: los 64 primeros
  int32_t looted = 0, robberies = 0, tickets = 0;
  struct Arms { uint8_t id[8] = {}; uint16_t ammo[8] = {}; int32_t now = -1, on = 0; } arms[2];  // on 0: partida anterior al inventario, vale hero.gear
  uint32_t stashes = 0;                  // escondites abiertos
  float shopClosed = 0, shopGrudge[2] = {};  // armeria: horas desde el dia 0
  int32_t shopIncidents = 0;
  uint32_t missions2 = 0;                // misiones de la 32 en adelante
  int32_t edad = 2;                      // 0 nino, 1 adolescente, 2 adulto
  uint32_t favores = 0;
  // Desde GTA Lima City
  Shop shops2[Cases::kShops - 64];       // y los de los distritos nuevos
  // Desde la 3.0.0. Este de la esquina de la reja, UTM: una partida anterior no lo trae, y es la primera. Al leerla, sus sitios se llevan a la de ahora
  int32_t origen = kOrigenPrimero;
  void corre() {
    const float d = (float)(origen - kOrigenE);
    if (d == 0) return;
    origen = kOrigenE;
    for (Hero& h : hero) if (h.x >= 1 || h.z >= 1) h.x += d;   // 0, 0: aun no se ha jugado con el
    if (lx >= 1 || lz >= 1) lx += d;
    for (Pin& p : pin) if (p.on) p.x += d;
    for (Fleet::Saved& c : fleet) if (c.x >= 1 || c.z >= 1) c.x += d;
    for (Case& c : cases) if (c.state) c.x += d;
  }
};
struct SaveFile {
  uint32_t magic, version, size, seq, crc;  // crc: de version, size, seq y los `size` bytes de data
  SaveData data;
  uint32_t sum() const;
};
class SaveSystem {
 public:
  struct Slot {
    bool used = false, recovered = false, badVersion = false;  // recovered: se uso la copia
    uint32_t seq = 0;
    SaveData data;
  };
  bool begin(Storage* q, FileSystem* fs);         // reserva la primera vez
  bool scan();                                    // pide leer todas las ranuras
  SaveData* draft() { return &m_->pending; }      // se rellena y despues write()
  bool write(int slot);                           // guarda el borrador; false si ya hay una escritura en marcha
  void poll();                                    // hilo del juego, cada imagen: recoge lo que ya ha terminado
  bool busy() const { return op_ != None; }
  bool lastOk() const { return ok_ == Guardado::Bien; }
  Guardado last() const { return ok_; }
  static const char* aviso(Guardado g);           // lo que se le dice al jugador, y que puede hacer
  static constexpr uint64_t kSitio = 96 << 10;     // libres que se piden antes de empezar: el temporal, la copia y lo que gasta la carpeta
  Slot& slot(int i) { return m_->slot[i]; }       // del hilo del juego: la otra tarea nunca escribe aqui
  int newest() const;                             // ranura mas reciente, o -1

  // Operaciones reales, en la tarea de almacenamiento (y en las pruebas). `t`: dos tampones de trabajo.
  static bool store(FileSystem& fs, int slot, const SaveData& d, uint32_t seq, SaveFile t[2]);
  static Guardado porque(FileSystem& fs);         // tras un fallo: que ha pasado
  static bool fetch(FileSystem& fs, int slot, Slot& out, SaveFile t[2]);

 private:
  static bool readOne(FileSystem& fs, const char* path, SaveFile& f, bool& bad);
  static void doScan(void* self);
  static void doWrite(void* self);
  struct Mem {
    Slot slot[kSlots], fresh[kSlots];             // fresh: de la tarea de almacenamiento, hasta que done_ lo publica
    SaveData pending;
    SaveFile work[2];
  }* m_ = nullptr;
  Storage* q_ = nullptr;
  FileSystem* fs_ = nullptr;
  enum Op : uint8_t { None, Scan, Write } op_ = None;
  std::atomic<bool> done_{false};
  std::atomic<Guardado> ok_{Guardado::Bien};
  int target_ = 0;
  uint32_t seq_ = 0;
};
}  // namespace gp4
