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
  float M;                     // cota del descanso: por el se cruza de un anden al otro, bajo las vias
  V3 o;                        // centro, a la cota del carril
  float ux, uz;                // hacia el norte
  V3 local(V3 p) const { const float a = p.x - o.x, b = p.z - o.z; return {a * ux + b * uz, p.y, -a * uz + b * ux}; }
  V3 world(V3 p) const { return {o.x + p.x * ux - p.z * uz, p.y, o.z + p.x * uz + p.z * ux}; }
};
constexpr float kBorde = 3.52f, kE0 = 4.5f, kE1 = 6.9f;       // borde del anden; la escalera, entre estas dos distancias al eje
constexpr float kPend = .62f, kAlto1 = 5.2f, kTramo1 = kAlto1 / kPend, kDesc = 2.4f;   // del anden al descanso, y el descanso
Anden anden(const WStation& q);
Anden andenDe(int e);                                         // con su giro: despues de preparaMetro()
V3 pieEscalera(int e, bool norte);                            // en la calle, delante de los torniquetes
// Suelo pisable de la estacion en ese punto, por debajo de y + 1. false: ninguno
bool suelaMetro(float x, float z, float y, float& h);
// Choques: barandas y borde si se esta encima, macizos si se esta debajo
bool chocaMetro(V3& p, float r, float alto, V3* n, float* dep);
int cajas(const Building& b, Box* o, int max);                // macizos, para los rayos
void estacion(Mesher& m, const Building& b, bool near);
void viaducto(Mesher& m, int sub, V3 at, bool detail);
void preparaMetro(const WStation* q, int n, const WRail* via, int nvia);   // al leer el indice
}  // namespace vi
