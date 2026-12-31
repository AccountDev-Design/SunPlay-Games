#pragma once
// Linea 1 del Metro de Lima, el tramo de San Juan de Lurigancho: diez kilometros de viaducto y ocho estaciones, de Bayovar a Caja de Agua, con el trazado y
// los sitios reales. Seis trenes de seis coches van y vienen a su hora. Son solo un numero -a que metro de la via van- hasta que se ven. Hay dos clases, como
// en la linea: Alstom Metropolis 9000 (39 de 44; 102 m, blanco y verde) y AnsaldoBreda MB-300 (107 m, rojo). Otros esperan en las vias del patio de Bayovar.
//
// Se puede viajar: se sube en una estacion, se elige otra y se va sentado junto a la ventana, viendo pasar el distrito de verdad, que se va cargando. Con E
// se llega ya.
#include "game/player/people.h"
#include "game/world/view.h"
namespace gp4 {
class Session;
class Tren {
 public:
  static constexpr int kTrenes = 6, kCoches = 6, kVias = 6;
  static constexpr float kCoche = 17.0f, kLargo = kCoche * kCoches;   // los del MB-300 miden 17,8
  static constexpr bool ansaldo(int k) { return k == 4; }
  bool begin(const WorldData* w, const Assets* common);
  void update(float dt) { t_ += dt; if (t_ > 1e5f) t_ -= vuelta_ * floorf(1e5f / vuelta_ - 1); }
  void draw(Gfx& g, const WorldView& w, People& people);
  int estacion(V3 p) const;                      // aquella en cuyo anden se esta, o al pie de cuya escalera; o -1
  bool enAnden(int e, V3 p) const;
  int numero(const char* name) const;            // "Bayóvar" o "Estación Bayóvar"
  V3 entrada(int e, float* yaw = nullptr) const; // pie de la escalera, en la calle
  V3 llegada(int e, int dir, float* yaw) const;  // en el anden, delante de la puerta
  const char* nombre(int e) const;
  // Viaje del protagonista
  void sube(int from, int to);
  void baja() { modo_ = Nada; }
  bool viaja() const { return modo_ != Nada; }
  int destino() const { return to_; }
  float falta() const;                           // metros que quedan
  bool llego() const { return llego_; }
  void pide(const char* e) { pide_ = numero(e), llego_ = false; }   // la mision espera que viaje hasta alli
  int pedida() const { return pide_; }
  void lleva(Session& s, float dt, const Input& in);
  bool sonando = false;                          // en marcha, para el sonido
  float marcha = 0;                              // 0..1

 private:
  struct Via { V3 p, d; };                       // punto y direccion
  Via at(float s, float lat) const;
  float donde(int k, int* dir, float* v = nullptr) const;   // metro del morro del tren k ahora
  Via enPatio(int v, float s) const;
  void coche(Gfx& g, const WorldView& w, const Via& a, const Via& b, int dir, bool rojo, int k, float d) const;
  void patio(Gfx& g, const WorldView& w) const;
  void andenes(Gfx& g, const WorldView& w, People& people) const;
  const WorldData* w_ = nullptr;
  const ObjSet *cabina_[2] = {}, *coche_[2] = {}, *dentro_ = nullptr;   // 0 Alstom, 1 AnsaldoBreda
  struct { int a, b; float largo; } pv_[kVias] = {};   // vias del patio: puntos en WorldData::via
  int npv_ = 0;
  float largo_ = 0, vuelta_ = 1, tramo_ = 1, t_ = 0;
  float para_[10] = {}, llega_[10] = {};         // metro de cada estacion; segundo en que se llega desde la primera
  int n_ = 0;
  enum Modo : uint8_t { Nada, Anden, Dentro } modo_ = Nada;
  int from_ = 0, to_ = 0, pide_ = -1, dir_ = 1;
  float s_ = 0, v_ = 0, espera_ = 0, yaw_ = 0, pitch_ = 0;
  bool llego_ = false, saliendo_ = false;
};
}  // namespace gp4
