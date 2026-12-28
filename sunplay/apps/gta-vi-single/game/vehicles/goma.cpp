#include "game/vehicles/goma.h"
#include "gp4/world_format.h"
namespace gp4 {
Goma goma;
void Goma::begin() {
  constexpr float B = 1.4f, C = 1.45f, E = -.35f;  // forma de la curva; el maximo se normaliza despues
  auto y = [](float x) { const float b = B * x; return sinf(C * atanf(b - E * (b - atanf(b)))); };
  float top = 0, at = 1;
  for (int i = 1; i < 600; ++i) if (const float v = y((float)i * .01f); v > top) top = v, at = (float)i * .01f;
  for (int i = 1; i <= kN; ++i) { const float r = (float)i / kPaso; t_[i] = y(r * at) / (top * r); }
  t_[0] = t_[1] + (t_[1] - t_[2]) * .5f;
}
static const Chasis kChasis[(int)CarKind::Count] = {
    {.58f, .52f, 1, 1, true},     {.60f, .52f, 1, 1, true},      // turismo, compacto: delantera
    {.54f, .70f, .5f, .9f, true}, {.55f, .70f, 0, .8f, false},   // todoterreno a las cuatro, camioneta trasera
    {.55f, .54f, 0, 1, true},     {.51f, .44f, 0, .6f, false},  // taxi; deportivo, que se cruza si se le pide
    {.54f, .50f, 0, .8f, true},   {.55f, .80f, 1, 1, true},      // patrulla, furgoneta
    {.50f, .95f, 0, 1, true},     {.40f, 1.05f, 0, 1, true},     // ambulancia, autobus
    {.46f, 1.15f, 0, 1, true},    {.48f, .55f, 0, 1.6f, true}};  // camion, moto
const Chasis& chasis(CarKind k) { return kChasis[(int)k]; }
Suelo sueloDe(uint8_t m, bool campo) {
  switch (m) {
    case GM_GRASS: case GM_FIELD: case GM_FOREST: return {campo ? .82f : .62f, 1.7f};
    case GM_SAND: return {campo ? .76f : .54f, 2.2f};
    case GM_DIRT: case GM_ROCK: return {campo ? .86f : .68f, 1.6f};
    case GM_WATER: return {.5f, 1.4f};
    default: return {1, 1};
  }
}
}  // namespace gp4
