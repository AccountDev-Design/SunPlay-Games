#pragma once
// Nivel de busqueda: cinco estrellas segun lo que la policia SABE que ha hecho el jugador.
// Logica pura, sin mundo ni dibujo: se prueba sola (tools/sim/prueba_crimen.cpp).
#include "gp4/math.h"
namespace gp4 {
enum class Crime : uint8_t { Disorder, Crash, VehicleHit, Theft, RunOver, Assault, Shots, Carjack, KnockOut, Loot, Robbery, RamPolice, AssaultCop, KnockOutCop, Count };
enum class Delito : uint8_t { Leve, Grave, Extremo };   // de aqui sale con que fuerza responden (game/crime/amenaza)
struct CrimeInfo {
  const char* name;
  float heat;     // gravedad
  uint8_t floor;  // estrellas minimas en cuanto la policia lo sabe
  int16_t fine;   // multa si se le puede atribuir
  Delito grave = Delito::Leve;
};
extern const CrimeInfo kCrime[(int)Crime::Count];

class Wanted {
 public:
  enum class Phase : uint8_t {
    Calm,     // nadie busca al jugador
    Alert,    // hay un aviso: acuden al sitio, pero aun no lo han visto
    Pursuit,  // lo estan viendo
    Search    // lo han perdido de vista: buscan alrededor del ultimo sitio
  };
  static constexpr int kMax = 5;
  void clear() { *this = Wanted{}; }
  // La policia se entera de una infraccion: la ha visto o alguien ha llamado. `scale`: gravedad segun el contexto.
  void commit(Crime c, V3 at, bool seen, float scale = 1);
  // `seen`: algun agente lo ve ahora. `defiance` 0..1: huye a lo loco o planta cara; quieto y tranquilo, 0.
  void update(float dt, bool seen, V3 player, float defiance);
  void set(int stars, V3 at);  // para pruebas
  int stars() const { return stars_; }
  float radius() const { return 55 + 28.f * stars_; }  // zona que registran
  float hideTime() const;                              // segundos sin ser visto para bajar una estrella
  float hidden() const { return stars_ ? lost / hideTime() : 0; }  // 0..1 hasta la proxima bajada
  Phase phase = Phase::Calm;
  V3 known;         // ultimo sitio donde se sabe que estuvo
  V3 knownV;        // hacia donde iba
  float heat = 0, lost = 0;
  bool raised = false, dropped = false, escaped = false;  // cambios de este paso, para avisos y sonido

 private:
  int level() const;
  int stars_ = 0;
  bool met_ = false;  // lo han visto desde el aviso
  V3 last_;
};
}  // namespace gp4
