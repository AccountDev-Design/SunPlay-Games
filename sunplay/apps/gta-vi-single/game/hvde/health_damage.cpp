#include "game/hvde/health_damage.h"
namespace gp4 {
const char* nombre(Gravedad g) {
  static const char* const N[(int)Gravedad::Count] = {"NONE", "IMPACT_LIGHT", "IMPACT_MODERATE", "IMPACT_SEVERE", "IMPACT_EXTREME"};
  return N[(int)g];
}
Gravedad HealthDamage::gravedad(float dv) const {
  int g = 0;
  while (g + 1 < (int)Gravedad::Count && dv >= tabla.desde[g + 1]) ++g;
  return (Gravedad)g;
}
float HealthDamage::dano(float dv) const {
  const int g = (int)gravedad(dv);
  if (!g) return 0;
  const float a = tabla.desde[g], q = tabla.quita[g];
  if (g + 1 == (int)Gravedad::Count) return fminf(tabla.tope, q + (dv - a) * tabla.extremo);
  return mix(q, tabla.quita[g + 1], (dv - a) / (tabla.desde[g + 1] - a));
}
float HealthDamage::ocupante(V3 l, CarKind k, Gravedad* g) const {
  const float n = len(l);
  if (n < .1f) return 0;
  const V3 u = l * (1 / n);                       // cada direccion pesa segun cuanto va el golpe por ella
  const float w = u.z * u.z * (u.z > 0 ? tabla.frente : tabla.detras) + u.x * u.x * tabla.costado + u.y * u.y * tabla.arriba;
  const float dv = n * w * (k == CarKind::Moto ? tabla.moto : tabla.cabina);
  if (g) *g = gravedad(dv);
  return dano(dv);
}
float HealthDamage::cuerpo(float dv, float roza, Materia m, bool cabeza, Gravedad* g) const {
  static const float Duro[] = {1.f, .8f, 1.12f, 1.f, .72f, .8f, .8f, .35f};   // metal, cristal, hormigon, asfalto, blando, cuerpo, plastico, agua
  const float q = dv * Duro[(int)m] * (cabeza ? 1.15f : 1);
  if (g) *g = gravedad(q);
  const float rasca = m == Materia::Agua ? 0 : fmaxf(0, roza - 3) * (m == Materia::Blando ? .35f : .8f);
  return fminf(tabla.tope, dano(q) + (q > tabla.desde[1] * .6f ? rasca : 0));
}
float HealthDamage::cobra(int quien, uint16_t suceso, Fase f, float dano, Gravedad g) {
  if (dano <= 0) return 0;
  Cuenta* v = q_;
  for (Cuenta& c : q_) {
    if (c.t > 0 && c.quien == quien && c.suceso == suceso && c.fase == f) {
      c.t = 1.5f;
      if (dano <= c.hecho) { ++stats.repetidos; return 0; }
      const float falta = dano - c.hecho;
      return c.hecho = dano, stats.total += falta, falta;
    }
    if (c.t < v->t) v = &c;
  }
  *v = {quien, suceso, f, dano, 1.5f};
  ++stats.golpes, ++stats.por[(int)g], stats.total += dano;
  return dano;
}
void HealthDamage::update(float dt) { for (Cuenta& c : q_) c.t = fmaxf(0, c.t - dt); }
}  // namespace gp4
