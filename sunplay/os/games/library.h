#pragma once
// SunPlay Library: juegos instalados en cualquier unidad y paquetes .spg listos para instalar.
#include "os/package/spg.h"
namespace sp {
// En cada unidad:  SunPlay/juegos/<id>/        el juego, con su instalado.json
//                  SunPlay/juegos/<id>.new/    instalacion a medias
//                  SunPlay/juegos/<id>.old/    la version anterior, mientras se cambia
//                  SunPlay/juegos/<id>.del/    desinstalacion a medias
extern const char kGames[], kReceipt[];
struct InstalledFile {
  std::string path;
  uint64_t size;
  Str<65> sha;
};
struct Game {
  enum class State : uint8_t { Ready, Damaged, Unavailable, TooNew };
  Manifest man;
  State state = State::Ready;
  int slot = -1;                 // -1: la unidad no ha aparecido en esta sesion
  uint32_t serial = 0;           // unidad donde esta instalado
  uint64_t driveBytes = 0;
  Str<32> drive;
  uint64_t bytes = 0;
  Trust trust = Trust::Unsigned;
  std::string dir() const { return std::string(kGames) + "/" + (const char*)man.id; }
};
struct Package {
  Manifest man;
  int slot;
  std::string path;
  uint64_t bytes, unpacked;
  Trust trust;
  std::string problem;           // vacio si se puede instalar
};
class Library {
 public:
  void begin(Volumes* v, Events* e) { vols_ = v, ev_ = e; }
  // Lentas: en la tarea de archivos.
  void scan(int slot);           // una unidad recien conectada: repara, busca juegos y paquetes
  void rescan();
  void load();                   // juegos conocidos de sesiones anteriores (unidad interna)
  // Comprueba tamanos (rapido) o ademas SHA-256. Devuelve el primer archivo con problemas, o "".
  std::string verify(const Game& g, bool deep, const Progress& p = {});
  bool uninstall(const Game& g, std::string& error);  // no toca las partidas
  void forget(const char* id, uint32_t serial);
  // Rapidas
  void driveLost(int slot);
  std::vector<Game> games() const;
  std::vector<Package> packages() const;
  bool find(const char* id, Game& out) const;         // la copia que se puede jugar, si la hay
  static bool readReceipt(Volume& v, const std::string& dir, Game& g, std::vector<InstalledFile>* files);
  static std::string repair(Volume& v);               // termina o deshace instalaciones cortadas; devuelve que hizo

 private:
  void save();
  Volumes* vols_ = nullptr;
  Events* ev_ = nullptr;
  mutable Mutex m_;
  std::vector<Game> games_;
  std::vector<Package> pkgs_;
};
}  // namespace sp
