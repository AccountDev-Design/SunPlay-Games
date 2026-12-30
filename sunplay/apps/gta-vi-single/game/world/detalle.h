#pragma once
// Los cuatro niveles de detalle de vehiculos y personas, en un solo sitio.
//
//   0  malla completa        lo que se tiene al lado: puertas, golpes, ruedas, cara y manos
//   1  malla simplificada    misma postura y misma orientacion con la quinta parte de triangulos
//   2  figura                una imagen sacada de la propia malla, desde el lado que toca, con el paso y los colores de cada uno
//   3  figura lejana         lo mismo con la imagen mas pequena, sin gestos ni luces de freno, y su vida avanza cada dos o cuatro imagenes
//
// Los cuatro usan la misma posicion, la misma orientacion y la misma medida: solo cambia con que se pinta. Para que nadie salte de uno a otro
// en cada imagen, un nivel solo se deja cuando se ha pasado su frontera con cierta holgura.
#include <cstdint>
namespace gp4 {
enum Lod : uint8_t { LOD_FULL, LOD_SIMPLE, LOD_FIGURE, LOD_FAR, LOD_COUNT, LOD_NEW = 255 };   // LOD_NEW: acaba de aparecer
constexpr float kLodSlack = .07f;                // holgura: un 7 % a cada lado de la frontera
// Que tramo toca a la distancia `d`, con las fronteras `to[0..n-1]` de menor a mayor, si en la imagen anterior estaba en `was`
inline uint8_t lodStep(float d, const float* to, int n, uint8_t was) {
  if (was <= n) {
    const bool up = was < n && d > to[was] * (1 + kLodSlack), down = was > 0 && d < to[was - 1] * (1 - kLodSlack);
    if (!up && !down) return was;
  }
  int k = 0;
  while (k < n && d > to[k]) ++k;
  return (uint8_t)k;
}
struct LodCount { uint16_t cars[LOD_COUNT] = {}, people[LOD_COUNT] = {}; };   // lo que se ha dibujado en esta imagen, por niveles
// Fronteras, en metros con el detalle a 1. Las de malla se encogen y se estiran con el ajuste automatico; la de la figura lejana, no
constexpr float kCarFull = 11, kCarSimple = 30, kCarFigure = 46, kCarFar = 95;   // kCarSimple: entre la malla media y la de lejos, las dos de nivel 1
constexpr float kCarNearest = 20;                // por poco tiempo que haya, un vehiculo mas cercano que esto lleva malla
constexpr float kManFigure = 14, kManFar = 55, kAgentFigure = 24;   // un agente conserva la malla hasta mas lejos
}  // namespace gp4
