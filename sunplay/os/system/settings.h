#pragma once
// SunPlay System Settings y SunPlay Profiles.
//
// Lo de la consola va en la memoria del chip (NVS). Lo de cada persona, en su perfil:
//   SunPlay/perfiles.json   en el almacenamiento interno
#include "os/storage/safe.h"
namespace sp {
struct Settings {                  // de la consola
  int brightness = 80;             // 10..100
  bool batteryFitted = false;      // la placa no sabe si hay bateria: lo dice el usuario
  bool resolutionSync = false;     // modo B: ofrecer a los juegos la resolucion del sistema
  int savesOn = 0;                 // 0 interno, 1 la unidad del juego
  int utcOffset = 0;               // en cuartos de hora
  bool wifiOn = false;
  Str<33> ssid;
  Str<65> pass;
  Str<200> storeUrl, updateUrl;    // vacio: el configurado al compilar
  bool load(Hal& h);
  bool save(Hal& h) const;
};
struct Profile {
  int id = 1;
  Str<24> name = "Jugador 1";
  int icon = 0;                    // color del emblema, 0..5
  // Preferencias
  int volume = 70;                 // 0..100
  bool sounds = true;              // sonidos de la interfaz
  bool reducedMotion = false;
  int mouseSpeed = 5;              // 1..10
  bool english = false;
  struct Played {
    Str<41> game;
    int64_t last = 0;              // hora Unix, o 0
    uint32_t order = 0, seconds = 0, times = 0;
  };
  std::vector<Played> history;
};
class Profiles {
 public:
  static constexpr int kMax = 6;
  void begin(Volumes* v) { vols_ = v; }
  void load();
  std::string text() const;        // para guardar: store() puede ir en otra tarea
  bool store(const std::string& text);  // false si no hay donde: se sigue con lo que hay en memoria
  bool save() { return store(text()); }
  Profile& active() { return list_[(size_t)active_]; }
  const Profile& active() const { return list_[(size_t)active_]; }
  const std::vector<Profile>& all() const { return list_; }
  bool add(const char* name);
  bool rename(int id, const char* name);
  void recolor(int id) {
    for (Profile& p : list_)
      if (p.id == id) p.icon = (p.icon + 1) % 6;
  }
  bool remove(int id);             // nunca el ultimo; sus partidas se quedan
  bool select(int id);
  void played(const char* game, int64_t now, uint32_t seconds, bool launch);

 private:
  Volumes* vols_ = nullptr;
  std::vector<Profile> list_{Profile{}};
  int active_ = 0;
};
}  // namespace sp
