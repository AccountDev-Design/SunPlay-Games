#pragma once
// Linea 1 del Metro de Lima, de Bayovar a Villa El Salvador: 34,6 km y veintiseis estaciones, con el trazado y los sitios reales. Dos clases de tren, como en la linea: Alstom
// Metropolis 9000 (39 de 44; 102 m, blanco y verde) y AnsaldoBreda MB-300 (5; 107 m, rojo). Seis coches cada uno.
//
//   horario    uno solo para todos: cada tren es un numero, y donde esta, a que velocidad y con que puertas sale de la hora. Con un tren por minuto y sentido y 54 minutos de viaje
//              hacen falta 113 trenes; los de verdad son 44. Aqui 113 cuestan lo mismo que uno: los que no se ven no ocupan memoria ni se mueven
//   vivos      hasta tres, los que estan junto al jugador: tienen piso, paredes, asientos, puertas que se abren y viajeros (pasaje.h). Son vi::Movil: los pisa y choca con ellos
//              cualquiera, con las mismas teclas y los mismos choques que en la calle. No hay pantallas ni saltos para subir
//   a bordo    quien esta dentro conserva su sitio respecto al coche: se guarda en los ejes del coche, y de ahi sale donde esta en la ciudad. Por eso ni se queda atras ni se cae
//
// Cada tren para en todas las estaciones, vaya quien vaya dentro. Elegir destino solo sirve para que avise.
#include "game/player/people.h"
#include "game/traffic/pasaje.h"
#include "game/world/view.h"
#include "src/vagon.h"
namespace gp4 {
class Session;
enum class Puertas : uint8_t { Cerradas, PorAbrir, Abriendo, Abiertas, PorCerrar, Cerrando, Bloqueadas };   // Bloqueadas: hay alguien en medio; se vuelven a abrir
extern const char* const kPuertas[7];
class Tren : public vi::Movil {
 public:
  static constexpr int kCoches = vagon::kCoches, kVias = 10, kVivos = 3, kCerca = 12;
  static constexpr float kVia = 2.05f;           // del eje a cada via
  // ---- El servicio: se puede cambiar antes de begin() ----
  float viaje = 54 * 60;                         // segundos de punta a punta. Publicado: 54 minutos
  float cada = 60;                               // entre tren y tren, en cada sentido
  float parada = 11;                             // de 10 a 12
  static constexpr bool ansaldo(int k) { return k % 9 == 4; }   // 5 de cada 44
  static constexpr float paso(int k) { return ansaldo(k) ? vagon::kPasoR : vagon::kPaso; }
  bool begin(const WorldData* w, const Assets* common);
  // Como esta un tren ahora. No se guarda en ningun sitio: se calcula
  struct Ficha {
    int id = -1;
    int8_t dir = 1;                              // 1, hacia Villa El Salvador; -1, hacia Bayovar
    int8_t est = 0, prox = 0;                    // estacion en la que esta, o la ultima; y la siguiente
    bool servicio = true;                        // false: dando la vuelta en la cola de via, sin viajeros
    float s = 0, v = 0;                          // metro del eje en el que va su centro; m/s
    float en = -1;                               // segundos que lleva parado en la estacion; -1, en marcha
    float falta = 0;                             // segundos hasta llegar a `prox`; si esta parado, hasta salir
    float sale = 0, llega = 0;                   // horario: a que segundo del reloj de la linea salio (o sale) de `est` y a cual llega a `prox`
    Puertas puertas = Puertas::Cerradas;
    int viajeros = 0;                            // los que lleva ahora, de 1.200
  };
  int trenes() const { return n_; }
  Ficha ficha(int k) const;
  int siguiente(int e, int dir, float* falta = nullptr) const;   // el proximo en llegar a esa estacion en ese sentido (o el que esta parado en ella)
  int demanda(int e, int dir, float hora) const; // viajeros por minuto que entran a ese anden
  float carga(const Ficha& f) const;             // 0..1: como de lleno va
  float reloj() const { return t_; }
  void pon(float t) { t_ = t; }                  // para las pruebas
  // ---- Una imagen ----
  void update(Session& s, float dt, const Input& in);   // antes de que nadie se mueva: los trenes avanzan y llevan a quien va dentro
  void corta();                                  // el jugador cambia de sitio: ni va en un tren ni quedan viajeros con cuerpo
  void despues(Session& s, float dt);            // y despues: donde ha quedado el jugador, viajeros, puertas, avisos
  void draw(Gfx& g, const WorldView& w, People& people);
  // ---- Estaciones ----
  int estacion(V3 p) const;                      // aquella en cuyo anden se esta, o a cuya puerta; o -1
  bool enAnden(int e, V3 p, int* lado = nullptr) const;
  int numero(const char* name) const;            // "Bayóvar" o "Estación Bayóvar"
  V3 entrada(int e, float* yaw = nullptr) const; // delante de la puerta, en la calle
  V3 llegada(int e, int dir, float* yaw) const;  // en el anden, a dos metros del borde
  const char* nombre(int e) const;               // "Estación Bayóvar"
  const char* corto(int e) const;                // "Bayóvar"
  float para(int e) const { return para_[e]; }
  int estaciones() const { return n; }
  // ---- El jugador ----
  bool dentro() const { return abordo_ >= 0; }   // va en un tren
  int cual() const { return abordo_ < 0 ? -1 : vivo_[abordo_].k; }
  int coche() const { return coche_; }
  Ficha suyo() const { return abordo_ < 0 ? Ficha{} : ficha(vivo_[abordo_].k); }
  int asiento(V3 p) const;                       // el libre mas cercano al alcance de la mano, o -1
  void sienta(Session& s, int k);
  int destino = -1;                              // donde quiere bajar: solo para avisar. El tren para igual en todas
  bool rapido = false;                           // sentado y con la tecla de avanzar: el reloj de la linea corre cuatro veces mas
  void pide(const char* e) { pide_ = numero(e), llego_ = false; }   // la mision espera que viaje hasta alli
  int pedida() const { return pide_; }
  bool llego() const { return llego_; }
  // Por donde tiene que pasar quien acompana al jugador para subir o bajar con el. false: ya estan en el mismo sitio. `ya`: se cierran las puertas, hay que ponerlo en `meta`
  bool guia(V3 p, V3& meta, bool& ya) const;
  bool enVia(V3 p) const;                        // anda por las vias
  // Lo que se oye: lo recoge Game
  float rumor = 0, rumorV = 0;                   // rodadura: cuanto y a que velocidad (0..1)
  struct Ruido { uint8_t que; V3 at; } ruido[8]; // 1 se abren las puertas, 2 timbre de cierre, 3 se cierran, 4 bocina, 5 torniquete
  static const char* sonido(int que);            // y como se llama su grabacion
  int nruido = 0;
  struct Aviso { char texto[112]; V3 at; bool cerca; } aviso[4];   // frases de la megafonia (voces.bin, voz kMegafono)
  int naviso = 0;
  static constexpr int kMegafono = 20;
  static bool frase(int i, const char* const* estacion, int n, char* t, size_t cabe);   // todas las que puede decir, una a una: para grabarlas y para comprobar que estan
  // ---- vi::Movil ----
  bool suela(float x, float z, float y, float& h) const override;
  bool choca(V3& p, float r, float alto, V3* n, float* dep) const override;
  void rayo(V3 o, V3 d, float& far, vi::Hit& h) const override;

  struct Vivo {                                  // un tren con cuerpo
    int k = -1;
    Ficha f;
    M4 m[kCoches], i[kCoches];                   // de cada coche: z hacia delante, x hacia el anden; y su inversa
    V3 c;                                        // centro
    float abre = 0;                              // 0 cerradas .. 1 abiertas
    float bloqueo = 0;                           // segundos que faltan para volver a intentar el cierre
    uint8_t rebotes = 0;
    Puertas antes = Puertas::Cerradas;
    int8_t dicho = -1;                           // por donde va la megafonia en este tramo
  };
  const Vivo& vivo(int i) const { return vivo_[i]; }
  Pasaje pasaje;
  struct Via { V3 p, d; };                       // punto y direccion
  Via at(float s, float lat) const;

 private:
  friend class Pasaje;
  Ficha donde(float t) const;                    // la parte del horario, a los t segundos de empezar la vuelta
  float fase(int k) const;
  float lateral(const Ficha& f, float s) const;  // en que via esta ese punto del tren: al dar la vuelta cambia de una a otra
  void matrices(Vivo& v) const;
  M4 matriz(const Ficha& f, int c, float L) const;
  bool local(V3 p, int& v, int& c, V3& q) const; // en que coche cae ese punto, y donde
  void elige(V3 p);                              // que trenes estan cerca, y cuales de ellos viven
  void puertas(Session& s, Vivo& v, float dt);
  void habla(Session& s, Vivo& v, float dt);
  void di(const char* t, V3 at, bool cerca);
  void suena(uint8_t que, V3 at) { if (nruido < 8) ruido[nruido++] = {que, at}; }
  void atropella(Session& s, const Vivo& v);
  bool atropellado() const { return golpe_ > 0 && abordo_ < 0; }   // acaba de golpear al jugador: por un momento es macizo, que no acabe dentro
  void pinta(Gfx& g, const WorldView& w, const M4* m, float abre, int k, bool mio) const;
  void patio(Gfx& g, const WorldView& w) const;
  Via enPatio(int v, float s) const;
  float proyecta(V3 p, float* d) const;          // metro del eje mas cercano
  const WorldData* w_ = nullptr;
  const ObjSet *punta_[2] = {}, *caja_[2] = {}, *hojaA_[2] = {}, *hojaB_[2] = {}, *interior_ = nullptr, *interiorC_ = nullptr;   // 0 Alstom, 1 AnsaldoBreda
  struct { int a, b; float largo; } pv_[kVias] = {};   // vias en las que descansan trenes: puntos en WorldData::via
  int npv_ = 0;
  int n = 0, n_ = 0;                             // estaciones y trenes
  float largo_ = 0, t_ = 0, ciclo_ = 1, vel_ = 12;
  float para_[kEstaciones] = {}, llega_[kEstaciones] = {};   // metro de cada estacion; segundo en que se llega, contado desde la primera
  float cola_[2] = {}, tcola_[2] = {}, giro_ = 0, fin_[2] = {}, norte_ = 0;   // colas de via: hasta donde se entra, lo que se tarda, lo que se espera; fin del viaje al sur y del viaje al norte; principio del segundo
  struct { int16_t k = -1; float s = 0; } demora_[6];  // trenes retenidos por alguien en una puerta: lo recuperan en marcha
  int16_t cerca_[kCerca];
  int ncerca_ = 0;
  float mira_ = 0;
  Vivo vivo_[kVivos];
  // El jugador a bordo
  int abordo_ = -1, coche_ = 0, asiento_ = -1, sube_ = -1;
  V3 loc_;                                       // en los ejes de su coche
  float giroLoc_ = 0, yawTren_ = 0;
  V3 puesto_;                                    // donde lo dejo el tren en esta imagen
  float golpe_ = 0, pagadoT_ = 0;
  bool pagado_ = false;
  int pide_ = -1;
  bool llego_ = false, avisado_ = false;
  float dicho_ = 0;
  uint8_t turno_ = 0;
};
}  // namespace gp4
