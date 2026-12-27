#pragma once
// Lo que lleva encima el protagonista: varias armas, cambiar entre ellas, sacarlas, guardarlas y recogerlas. Tambien los escondites
// del mundo y las que regalan los contactos.
//
// CrimeSystem::gear y ::ammo siguen siendo lo que tiene en la mano, como siempre: aqui se guarda el resto y se decide cual toca.
#include "game/arsenal/catalog.h"
#include "game/player/people.h"
namespace gp4 {
class Session;
class CrimeSystem;
class Art;
struct Input;
struct Bag {
  static constexpr int kSlots = 8;
  struct { uint8_t id = 0; uint16_t ammo = 0; } slot[kSlots];
  int8_t now = -1;                                // en la mano; -1: manos libres
  int count() const { int n = 0; for (auto& s : slot) n += s.id != 0; return n; }
  int find(int id) const { for (int i = 0; i < kSlots; ++i) if (id && slot[i].id == id) return i; return -1; }
};
bool carriable(int g);                            // baston, pulsor, rafaga o una de las 40
int packOf(int g);                                // cargas de una caja
int priceOf(int g);
const char* armName(int g);
bool isGun(int g);
bool repeats(int g);
class Arsenal {
 public:
  void begin(Session* s, CrimeSystem* c) { s_ = s, c_ = c; }
  void clear();                                   // sin nada: partida nueva
  void unload();                                  // detencion: conserva las armas, guardadas y sin cargas
  void set(const Bag& b);                         // al cargar o al cambiar de protagonista
  const Bag& stored();                            // al dia, para guardar
  int give(int id, int ammo, bool draw = true);   // hueco donde queda, o -1 si no cabe
  void refill();
  int refillCost() const;
  void lose(int slot);                            // vendida o soltada
  void select(int slot);                          // -1: guardar
  void cycle(int d);
  void update(float dt, const Input& in, bool control);
  void fired() { show = fmaxf(show, .9f); }
  bool ready() const { return swap_ <= 0; }       // puede atacar o recoger
  bool busy() const { return !ready(); }
  void take(int box);                             // la mano ya la tiene (CrimeSystem::hands): pasa a la mochila
  // Escondites: uno por lugar y una sola vez
  static constexpr int kStashes = 8;
  uint32_t found = 0;                             // cuales ya se han abierto
  void hide();                                    // deja en el suelo los que faltan
  void reward(int mission);                       // el contacto de esa mision le entrega algo
  static int gift(int mission);                   // 0: nada
  static const char* stashPlace(int i, int* id = nullptr, V3* off = nullptr);
  uint8_t back() const;                           // la que se ve a la espalda
  float show = 0;                                 // segundos que quedan de la silueta en pantalla
  void overlay(const Art& a, float right, float y, bool aiming) const;
  Bag bag;

 private:
  void sync();
  void equip(int slot);                           // de golpe, sin gesto
  Session* s_ = nullptr;
  CrimeSystem* c_ = nullptr;
  float swap_ = 0;                                // tiempo que lleva el cambio; 0: ninguno en marcha
  bool out_ = false;                              // la mano ya ha pasado por la espalda
  int8_t to_ = -1, last_ = -1;
  bool fresh_ = false;                            // recien cogida: se ve en la mano mientras se levanta
};
uint8_t issued(int gear, uint32_t badge, bool crew);  // modelo que lleva un agente o alguien de la pandilla en lugar del equipo basico
}  // namespace gp4
