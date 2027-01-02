#pragma once
// El coche de la Linea 1 por dentro: donde estan sus puertas, sus asientos, sus barras y sus testeros. Lo usan el generador de modelos (herramientas/vehiculos.h) y el juego
// (game/traffic/tren, game/traffic/pasaje): lo que se ve y lo que se toca son lo mismo.
//
// Ejes del coche: z a lo largo, hacia la cabeza del tren; x hacia su izquierda; y desde 0,35 m sobre el carril. El piso queda a 0,70: a la altura del anden.
//   Publicado (Wikipedia, ficha de la Linea 1): seis coches; Alstom Metropolis 9000, 102 m de tren, 2,71 de ancho y 3,86 de alto; AnsaldoBreda MB-300, 107, 2,85 y 3,67; 1.200 viajeros
//   Estimado, con la foto de San Borja Sur delante: cuatro puertas por costado, asientos corridos, el sitio de las barras
#include "gp4/math.h"
namespace gp4::vagon {
constexpr int kCoches = 6, kPuertas = 4;
constexpr float kPaso = 17.0f, kPasoR = 17.8f;     // de coche a coche: Alstom y AnsaldoBreda
constexpr float kPiso = .70f, kOrigen = .35f;      // el piso en el modelo, y el modelo sobre el carril
constexpr float kAncho = 1.28f, kAlto = 2.18f;     // media anchura y altura libre por dentro
constexpr float kLargo = 8.30f;                    // del centro al testero; en el coche de punta, hacia +z, al mamparo de la cabina
constexpr float kCabina = 6.78f;
constexpr float kPuerta[kPuertas] = {-6.05f, -2.05f, 2.05f, 6.05f};   // centro de cada vano
constexpr float kAnchoHoja = .65f, kDintel = 1.94f;     // ancho de cada hoja; altura del vano
constexpr float kPasillo = .62f;                   // media anchura del paso de un coche a otro
// Asientos corridos, de espaldas a las ventanas: los mismos en los dos costados. Los dos ultimos no estan en los coches con cabina
constexpr int kFila = 19, kFilaCab = 17;
constexpr float kAsiento[kFila] = {-7.80f, -7.30f, -5.05f, -4.55f, -4.05f, -3.55f, -3.05f, -1.f, -.5f, 0.f, .5f, 1.f, 3.05f, 3.55f, 4.05f, 4.55f, 5.05f, 7.30f, 7.80f};
constexpr float kAsientoX = 1.03f, kAsientoY = .44f, kBanco = .80f;   // centro, altura sobre el piso y borde del banco hacia el pasillo
constexpr int fila(bool punta) { return punta ? kFilaCab : kFila; }
constexpr int asientos(bool punta) { return 2 * fila(punta); }
constexpr bool reservado(int k) { k %= kFila; return k == 6 || k == 12; }   // junto a las puertas del medio: para quien lo necesita
struct Sitio { float x, z; };                      // el numero k: 0..18 costado izquierdo (+x), 19..37 el derecho
constexpr Sitio sitio(int k) { return {k < kFila ? kAsientoX : -kAsientoX, kAsiento[k % kFila]}; }
// Bancos: los tramos de asientos seguidos
struct Banco { float z0, z1; };
constexpr Banco kBancos[5] = {{-8.06f, -7.04f}, {-5.31f, -2.79f}, {-1.26f, 1.26f}, {2.79f, 5.31f}, {7.04f, 8.06f}};
// Barras: una a cada lado de cada vano, y otra en medio
constexpr int kBarras = 12;
constexpr Sitio barra(int k) { return k < 8 ? Sitio{k & 1 ? .74f : -.74f, kPuerta[k >> 1] + (k >> 1 & 1 ? -.86f : .86f)} : Sitio{0, kPuerta[k - 8]}; }
inline bool enVano(float z, float margen = 0) { for (float p : kPuerta) if (fabsf(z - p) < kAnchoHoja - margen) return true; return false; }
inline int vano(float z) { int k = 0; for (int i = 1; i < kPuertas; ++i) if (fabsf(z - kPuerta[i]) < fabsf(z - kPuerta[k])) k = i; return k; }
}  // namespace gp4::vagon
