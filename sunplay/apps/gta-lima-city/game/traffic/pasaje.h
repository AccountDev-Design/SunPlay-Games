#pragma once
// Los viajeros de la Linea 1. Cada uno sale de una estacion y va a otra: llega andando de la calle, pasa los torniquetes, sube al anden, hace cola junto a una puerta, deja salir,
// entra, busca asiento -o una barra, si no quedan-, se levanta antes de su parada, baja, vuelve a la calle y sigue por la vereda como cualquier vecino.
//
//   de verdad    los del anden y del vagon en los que esta el jugador: hasta 64, con su cuerpo. Andan por el camino que trae cada estacion (gp4/metro.bin) y por el pasillo del coche
//   de cuenta    los demas: ocupante() dice quien va en cada asiento de cada tren sin guardar nada, y demanda(), cuantos entran en cada estacion. Al acercarse, esos mismos toman cuerpo
#include "game/player/people.h"
#include "gp4/world_format.h"
#include "src/vagon.h"
namespace gp4 {
class Session;
class Tren;
class FileSystem;
struct Viajero {
  enum St : uint8_t { Libre, Llega, Espera, Entra, Busca, Sentado, DePie, Sale, Cruza, SeVa } st = Libre;
  // Llega: de la calle al anden. Espera: en su cola. Entra: cruza la puerta. Busca: por el vagon, hacia su sitio. Sale: del sitio a la puerta, y aguarda. Cruza: baja al anden. SeVa: del anden a la calle
  int8_t lado = 1;            // 1, los trenes hacia Villa El Salvador; -1, hacia Bayovar
  int8_t est = 0, origen = 0, destino = 0;   // est: en la que esta, si no va en un tren
  int8_t vivo = -1, coche = 0, puerta = 0;
  int8_t sitio = -1;          // 0..37 asiento; 40 en adelante, de pie en la barra sitio - 40
  uint8_t paso = 0, camino = 0, cola = 0;
  V3 p;                       // en un tren, en los ejes de su coche; si no, en los de la estacion (y desde el carril)
  V3 a;                       // adonde va
  float yaw = 0, t = 0, v = 0, prisa = 1, tapado = 0;
  uint32_t quien = 0;
  Look look;
  Body body;
  bool dentro() const { return st >= Entra && st <= Cruza && vivo >= 0; }
};
class Pasaje {
 public:
  static constexpr int kMax = 64, kPuntos = 28, kCaminos = 2, kCoche = 14;   // kCoche: sentados con cuerpo en cada uno de los tres coches mas cercanos
  bool begin(Tren* t);
  const char* carga(FileSystem& fs, const char* path);   // metro.bin: los caminos de cada estacion
  void update(Session& s, float dt);
  void draw(Gfx& g, const WorldView& w, People& people);
  void llena(int vivo);                          // un tren acaba de ponerse cerca: los que ya iban en el
  void suelta(int vivo);
  void vacia();                                  // todos fuera: cambio de sitio
  bool ocupado(int vivo, int coche, int sitio) const;
  bool enUmbral(int vivo) const;                 // alguien en el hueco de una puerta
  void choca(int vivo, int coche, V3& q, float r) const;   // el jugador no atraviesa a quien va de pie
  float hora(const Tren& t) const;               // 0..1: cuanta gente viaja a esta hora
  const Viajero* lista() const { return v_; }
  // Quien va en ese asiento de ese tren entre la estacion `e` y la siguiente, sin guardar nada. false: va libre
  struct Plaza { int8_t sube, baja; uint32_t quien; };
  bool ocupante(const Tren& t, int k, int coche, int sitio, int e, int dir, Plaza& p) const;
  // El camino de la calle al anden: puntos en los ejes de la estacion. n = 0: no hay
  struct Camino { const int16_t (*p)[3]; int n; V3 punto(int i) const { return {(float)p[i][0] * (1 / 64.f), (float)p[i][2] * (1 / 64.f), (float)p[i][1] * (1 / 64.f)}; } };
  Camino camino(int e, int lado, int k = 0) const;
  struct Cuenta { int suben = 0, bajan = 0, sentados = 0, depie = 0, salen = 0, llegan = 0, perdidos = 0, mal = 0; } cuenta;   // desde que se empezo. mal: bajaron donde no era
  float densidad = 1, h_ = 12;

 private:
  int libre() const;
  V3 cola(const Viajero& q) const;               // donde le toca esperar
  bool cabe(const Viajero& q) const;             // en ese puesto de la cola hay anden y no hay un banco ni una escalera
  void porAnden(Viajero& q, V3 a, float v, float dt);   // a lo largo del anden, por la franja libre junto al borde
  void pideCola(Viajero& q, int i);
  void anda(Viajero& q, V3 a, float v, float dt);   // un paso hacia `a`, en los ejes en los que este
  bool paso(Session& s, Viajero& q, float dt);   // false: desaparece
  void aCoche(Viajero& q, int vivo, int coche);  // de los ejes de la estacion a los del coche, y al reves
  void aAnden(Viajero& q);
  int plaza(int vivo, int coche, const Viajero& q) const;   // el asiento libre que mas le conviene, o una barra, o -1
  V3 deSitio(int k) const;
  void puebla(Session& s, float dt);
  M4 marco(const Viajero& q) const;
  int destinoDe(int e, int dir, uint32_t h) const;
  Tren* t_ = nullptr;
  Viajero* v_ = nullptr;
  uint8_t* mem_ = nullptr;
  int est_ = -1;                                 // estacion poblada ahora
  float nace_[2] = {}, prisa_ = 0;
  uint8_t activo_[3] = {};                       // por tren vivo, que coches tienen gente con cuerpo
  uint32_t ids_ = 1;
  V3 ojo_, jugador_;
  const Gfx* gfx_ = nullptr;
  bool negro_ = false;
};
}  // namespace gp4
