#pragma once
// SunPlay Save Manager: partidas de todos los juegos, por perfil y fuera de sus carpetas.
//
//   SunPlay/partidas/p<perfil>/<id del juego>/          las que escribe el juego
//   SunPlay/respaldo/p<perfil>/<id del juego>/          ultima copia comprobada, con lista de sumas
#include "os/system/settings.h"
namespace sp {
struct SaveSet {
  Str<41> game;
  int profile = 0;
  int slot = -1;
  uint64_t bytes = 0;
  int files = 0;
  int64_t time = 0;
  bool backup = false;
};
class Saves {
 public:
  Saves(Volumes& v) : vols_(v) {}
  static std::string dir(int profile, const char* game);
  static std::string backupDir(int profile, const char* game);
  // Unidad donde guarda un juego: la interna, o la del propio juego si asi se ha elegido, no hay interna o en la
  // interna no se puede escribir (llena o danada). En ese caso las partidas que hubiera alli se COPIAN a la del juego,
  // sin borrar nada, y desde entonces se usan esas: queda una marca. `moved`: acaba de pasar.
  Volume* home(const Settings& s, int gameSlot, int profile, const char* game, bool* moved = nullptr);
  // Un juego que ha cambiado de nombre: si con el nuevo no hay partidas y con uno de los de antes si, se COPIAN a la carpeta del nuevo, en la misma unidad o, si
  // alli no caben, en la del juego. Las de antes no se tocan. true: acaba de pasar
  bool inherit(int gameSlot, int profile, const char* game, const std::vector<Str<41>>& previous);
  static constexpr uint64_t kRoom = 128 << 10;                       // lo que necesita un juego para guardar con seguridad
  static bool writable(Volume& v, const std::string& dir);           // hay sitio, y un archivo de prueba se escribe y se relee
  void mend(Volume& v, int profile, const char* game);               // termina un cambio de carpeta cortado
  std::vector<SaveSet> list();
  bool snapshot(Volume& v, int profile, const char* game);          // tras jugar: copia comprobada, solo si algo ha cambiado
  enum class Health : uint8_t { Good, Changed, Damaged, NoBackup };  // la copia: coincide, hay partidas mas nuevas, esta mal
  Health check(Volume& v, int profile, const char* game);
  bool restore(Volume& v, int profile, const char* game, std::string& error);  // vuelve a la copia
  bool exportTo(const SaveSet& s, int slot, std::string& error);     // a SunPlay/partidas de otra unidad
  bool remove(const SaveSet& s);

 private:
  bool sums(Volume& v, const std::string& dir, std::string& out);
  Volumes& vols_;
};
}  // namespace sp
