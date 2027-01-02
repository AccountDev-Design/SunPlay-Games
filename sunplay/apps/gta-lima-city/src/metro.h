#pragma once
// Linea 1: el viaducto, el ramal y el patio de Bayovar, y las estaciones. Las medidas de cada estacion son las suyas (WStation, de OpenStreetMap); los
// cabezales, los publicados (7,5 x 1,7 x 1,5 m). Lo demas -alturas, forma de la cubierta, escaleras- es estimado: ver docs/25.
#include "fachadas.h"
namespace vi {
// Una estacion en sus ejes: x hacia el norte por la via, desde el centro de su cubierta; z hacia el lado izquierdo yendo al sur
struct Anden {
  float A, H;                  // centro del anden y su medio largo
  float R;                     // cota del piso del anden, un metro sobre el carril
  float zi, zd;                // hasta donde llega cada anden
  V3 o;                        // centro, a la cota del carril
  float ux, uz;                // hacia el norte
  V3 local(V3 p) const { const float a = p.x - o.x, b = p.z - o.z; return {a * ux + b * uz, p.y, -a * uz + b * ux}; }
  V3 world(V3 p) const { return {o.x + p.x * ux - p.z * uz, p.y, o.z + p.x * uz + p.z * ux}; }
};
constexpr float kBorde = 3.52f;  // borde del anden
// Las piezas de la obra (WPieza::tipo). El mismo orden que en herramientas/geo/estaciones.py. Las tres primeras se pisan
enum Tipo : uint8_t { TP_PISO = 1, TP_ESCALERA, TP_MECANICA, TP_MURO, TP_ANTEPECHO, TP_VIDRIO, TP_REJA, TP_TORNO, TP_BOLETERIA, TP_ASCENSOR, TP_BORDE, TP_LOSA, TP_ENTRADA, TP_COLUMNA, TP_PORTICO, TP_MAQUINA, TP_PANEL,
  TP_FACHADA, TP_TECHO, TP_BARANDA, TP_TOTEM, TP_SETO, TP_GUIA, TP_CERAMICO };   // las de estaciones_sur.py
enum : uint8_t { PD_EJE_Z = 1, PD_MACIZO = 2, PD_DINTEL = 4, PD_BOVEDA = 8 };   // WPieza::dato
struct Pieza {                                   // abierta, en metros
  float x0, x1, z0, z1, y0, y1;
  uint8_t tipo, dato; bool ejeZ;
  explicit Pieza(const WPieza& w, float corre = 0) : x0((float)w.x0 * (1 / 256.f) + corre), x1((float)w.x1 * (1 / 256.f) + corre), z0((float)w.z0 * (1 / 256.f)), z1((float)w.z1 * (1 / 256.f)), y0((float)w.y0 * (1 / 256.f)), y1((float)w.y1 * (1 / 256.f)), tipo(w.tipo), dato(w.dato), ejeZ(w.dato & 1) {}
  float alto(float x, float z) const { return tipo == TP_PISO ? y0 : ejeZ ? mix(y0, y1, clampf((z - z0) / (z1 - z0), 0, 1)) : mix(y0, y1, clampf((x - x0) / (x1 - x0), 0, 1)); }
};
Anden anden(const WStation& q);
Anden andenDe(int e);                                         // con su giro: despues de preparaMetro()
V3 entradaDe(int e, int cual);                                // en la calle, delante de la puerta. Las que no hay repiten la primera
int entradas(int e);
// Ascensor: si se esta delante de su puerta, abajo o arriba, donde se sale en el otro piso
bool ascensor(V3 p, V3& sale);
// Suelo pisable de la estacion en ese punto, por debajo de y + 1. false: ninguno
bool suelaMetro(float x, float z, float y, float& h);
// Choques: barandas y borde si se esta encima, macizos si se esta debajo
bool chocaMetro(V3& p, float r, float alto, V3* n, float* dep);
int cajas(const Building& b, Box* o, int max);                // macizos, para los rayos
void estacion(Mesher& m, const Building& b, bool near);
void viaducto(Mesher& m, int sub, V3 at, bool detail);
void preparaMetro(const WStation* q, int n, const WRail* via, int nvia, const WObra* obra, const WMayor* mayor, int nmayor);   // al leer el indice
// La obra de una estacion llega (o se va, con n = 0) desde el cargador: nunca mientras se construyen mallas
void ponObra(int e, const WPieza* p, int n);
bool tieneObra(int e);
bool enTorno(V3 p);                                           // pasa entre dos torniquetes
}  // namespace vi
