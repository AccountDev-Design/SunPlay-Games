#pragma once
// Banco de pruebas de San Juan de Lurigancho: ocho situaciones que salen siempre igual (mismo sitio, hora, semilla y mandos, y pasos de
// 1/30 s sin mirar el reloj), para comparar antes y despues. Lo usan la consola (Configuracion > Rendimiento), QEMU y el PC.
#include "game/opt/sonda.h"
#include "game/session.h"
namespace gp4 {
class Escenario {
 public:
  static constexpr int kN = 8, kCalienta = 90, kMide = 300;      // imagenes de calentamiento y de medida
  enum Que : uint8_t { Maneja, Corro, Huye, Vuela };              // conducir hasta un sitio; coches dando vueltas; con la policia detras; choques
  struct Sitio { const char* name; Que que; V3 p; float hour; V3 to; float vmax, coches; };
  static const Sitio& sitio(int k);
  // Monta la situacion. Despues hay que esperar a que la partida este lista: session.ready() y sin fundido
  void begin(Session& s, int k);
  // Mandos de esta imagen; antes de Session::step
  void drive(Session& s, Input& in, float dt);
  int escena() const { return k_; }

 private:
  void anillo(Session& s, int n, float r, bool hurt);            // coches sueltos en corro
  bool llano() const { return sitio(k_).que == Corro || sitio(k_).que == Vuela; }
  int k_ = 0, f_ = 0, car_ = -1, ring_[24] = {}, nring_ = 0;
  float jam_ = 0, back_ = 0;
  V3 sitio_;
  Rng rng_{9};
};
// Una pasada completa dentro del juego: monta, calienta, mide y apunta las siete situaciones.
class Pasada {
 public:
  bool on = false;
  Sonda::Informe r[Escenario::kN];
  int hechas = 0;
  Escenario banco;
  void start() { on = true, hechas = 0, f_ = -1; }
  void stop() { sonda.on = on_, sonda.serie = serie_, on = false; }
  // Antes de avanzar la partida. false: ya no queda nada que medir
  bool step(Session& s, Input& in, float& dt, bool& medir);
  int texto(char* out, int n, const char* version, int fila) const;   // una fila del informe; -1: cabecera

 private:
  int f_ = -1, espera_ = 0;
  bool serie_ = false, on_ = false;
};
}  // namespace gp4
