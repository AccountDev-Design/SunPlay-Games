#include "game/crime/radio.h"
namespace gp4 {
void RedPolicial::update(float dt) {
  callaT_ -= dt;
  for (Sabe& s : sabe_) s.edad += dt, s.propio += dt;
  for (float& m : mirado_) m += dt;
  for (Parte& p : cola_)
    if (p.que != Parte::Nada && (p.t -= dt) <= 0) { const Parte q = p; p.que = Parte::Nada, recibe(q); }
}
void RedPolicial::emite(Parte::Que q, int de, V3 at, V3 v, bool coche, int sector) {
  Parte* w = nullptr;
  for (Parte& p : cola_) if (p.que == Parte::Nada) { w = &p; break; }
  if (!w) {                                      // la emisora esta ocupada: se queda sin decir lo mas viejo
    w = cola_;
    for (Parte& p : cola_) if (p.t < w->t) w = &p;
  }
  n_ = n_ * 1664525u + 1013904223u;
  *w = {q, (int16_t)de, at, v, .35f + (float)(n_ >> 24) * (.45f / 256), coche, (uint8_t)sector};   // entre que lo dice y los demas lo entienden
  ++stats.partes, ++stats.porTipo[q];
  if (q != Parte::Registrado && (q != Parte::Visto || voz_.que == Parte::Nada)) voz_ = *w;
}
void RedPolicial::ve(int k, V3 at, V3 v, bool coche) {
  if (k < 0 || k >= kTodos) return;
  sabe_[k] = {at, v, 0, 0, coche};
  if (callaT_ > 0) return;
  callaT_ = .6f, emite(Parte::Visto, k, at, v, coche);
}
void RedPolicial::entra(int k, V3 at) { if (k >= 0 && k < kTodos) sabe_[k] = Sabe{}, sabe_[k].at = at, sabe_[k].edad = 3, suyo_[k] = -1; }
void RedPolicial::recibe(const Parte& p) {
  if (p.que == Parte::Registrado) { mirado_[p.sector % kSectores] = 0; return; }
  if (p.que == Parte::Detenido) { for (float& m : mirado_) m = 99; for (int8_t& s : suyo_) s = -1; return; }
  if (p.que != Parte::Visto && p.que != Parte::Aviso && p.que != Parte::Sospecha) return;
  for (int k = 0; k < kTodos; ++k) {
    Sabe& s = sabe_[k];
    if (k == p.de || s.propio < .9f || s.edad < .1f) continue;   // lo que ve uno vale mas que lo que le cuentan
    s.at = p.at, s.v = p.v, s.edad = .5f, s.coche = p.coche, ++stats.recibidos;
  }
  for (float& m : mirado_) m = 99;               // hay noticias: se empieza otra vez a buscar desde ahi
  for (int8_t& s : suyo_) s = -1;
}
V3 RedPolicial::cree(int k, V3 si) const {
  if (k < 0 || k >= kTodos || sabe_[k].edad > 12) return si;
  const Sabe& s = sabe_[k];
  return s.at + s.v * (s.edad < 2.2f ? s.edad : 2.2f);
}
int RedPolicial::reparte(int k, V3 c, V3 p) {
  const float a = atan2f(p.x - c.x, p.z - c.z);
  int best = 0;
  float w = -1e9f;
  for (int s = 0; s < kSectores; ++s) {
    float d = fabsf((float)s * (2 * PI / kSectores) - PI - a);
    if (d > PI) d = 2 * PI - d;
    float q = (mirado_[s] < 40 ? mirado_[s] : 40) - d * 4;
    for (int o = 0; o < kTodos; ++o) if (o != k && suyo_[o] == s) q -= 25;   // ahi ya va otro
    if (q > w) w = q, best = s;
  }
  if (k >= 0 && k < kTodos) suyo_[k] = (int8_t)best;
  return best;
}
}  // namespace gp4
