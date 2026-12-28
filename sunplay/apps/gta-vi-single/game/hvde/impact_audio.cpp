#include "game/hvde/impact_audio.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
const char* nombre(ImpactSound s) {
  static const char* const N[(int)ImpactSound::Count] = {"IMPACT_METAL", "IMPACT_BODY", "IMPACT_GLASS", "IMPACT_CONCRETE", "IMPACT_ASPHALT", "IMPACT_VEHICLE", "IMPACT_ROLLOVER", "IMPACT_LANDING", "IMPACT_DEBRIS"};
  return N[(int)s];
}
void ImpactAudio::clear() {
  for (float& f : espera_) f = 0;
  for (float& f : fin_) f = 0;
}
int ImpactAudio::variante(ImpactSound s) {
  uint8_t& was = antes_[(int)s];                  // 0: aun ninguna; si no, la ultima mas uno
  const int k = was ? (was - 1 + 1 + rng_.i(kVariantes - 1)) % kVariantes : rng_.i(kVariantes);
  return was = (uint8_t)(k + 1), k;
}
int ImpactAudio::plan(const Impacto& q, const Vehicles& V, Capa out[kCapas]) {
  int n = 0;
  const float v = q.v, vol = clampf(.16f + v * .062f, 0, 1);
  // Un camion suena grave y una moto aguda; cuanto mas fuerte, un poco mas grave
  static const float Tono[(int)CarKind::Count] = {1, 1.06f, .92f, .92f, 1, 1.05f, .98f, .86f, .84f, .72f, .70f, 1.26f};
  float tono = Tono[q.clase < (int)CarKind::Count ? q.clase : 0] * (1.04f - .006f * fminf(v, 20));
  const Vehicle* c = q.que != Golpe::Cuerpo && q.a >= 0 && q.a < Vehicles::kMax ? &V[q.a] : nullptr;
  float frente = 1, estropeado = 0;
  if (c) frente = fabsf(dot(q.n, c->fwd())), estropeado = fmaxf(fmaxf(c->chapa[0], c->chapa[1]), fmaxf(c->chapa[2], c->chapa[3]));
  if (q.que <= Golpe::Muro) tono *= mix(.94f, 1, frente) * (1 - .07f * estropeado);   // la puerta es mas hueca que el morro, y la chapa ya arrugada no canta
  auto capa = [&](ImpactSound s, float g, float t, float alcance = 85) {
    if (n < kCapas && g > .04f) out[n++] = {s, 0, q.at, clampf(g, 0, 1), t, alcance};
  };
  auto suelo = [&](float g) {                     // contra que ha dado
    if (q.mat == Materia::Hormigon) capa(ImpactSound::Concrete, g, 1);
    else if (q.mat == Materia::Asfalto) capa(ImpactSound::Asphalt, g, 1);
    else if (q.mat == Materia::Blando) capa(ImpactSound::Body, g * .7f, .72f);      // tierra o hierba: sordo
    else if (q.mat == Materia::Metal) capa(ImpactSound::Metal, g * .8f, 1.05f);
  };
  switch (q.que) {
    case Golpe::Coche:
      if (v > 4) capa(ImpactSound::Vehicle, vol, tono, 130); else capa(ImpactSound::Metal, vol, tono);
      if (v > 4) capa(ImpactSound::Metal, vol * .55f, tono * 1.06f);
      if (v > 11 && !(c && c->cristales >= 2)) capa(ImpactSound::Glass, .30f + .02f * v, 1, 70);
      if (v > 8) capa(ImpactSound::Debris, .22f + .45f * estropeado, 1, 55);
      break;
    case Golpe::Muro:
      suelo(vol * .9f);
      capa(v > 6 ? ImpactSound::Vehicle : ImpactSound::Metal, vol * .85f, tono, 120);
      if (v > 11 && !(c && c->cristales >= 2)) capa(ImpactSound::Glass, .30f + .02f * v, 1, 70);
      if (v > 8) capa(ImpactSound::Debris, .22f + .45f * estropeado, 1, 55);
      break;
    case Golpe::Objeto:
      capa(ImpactSound::Metal, vol * .8f, tono * 1.1f), suelo(vol * .5f);
      break;
    case Golpe::Aterriza:
      capa(ImpactSound::Landing, vol, tono, 95), suelo(vol * .45f);
      if (v > 7) capa(ImpactSound::Metal, vol * .4f, tono);
      break;
    case Golpe::Vuelca:
      capa(ImpactSound::Rollover, vol, tono, 115), suelo(vol * .5f);
      if (v > 3.5f) capa(ImpactSound::Metal, vol * .5f, tono);
      if (v > 5) capa(ImpactSound::Debris, .3f, 1, 55);
      break;
    case Golpe::Cuerpo:
      capa(ImpactSound::Body, clampf(.30f + v * .09f, 0, 1), 1.06f - .02f * fminf(v, 9), 45), suelo(clampf(v * .045f, 0, .4f));
      break;
    case Golpe::Cristal: capa(ImpactSound::Glass, clampf(.45f + v * .04f, 0, 1), 1, 75); break;
    case Golpe::Pieza: capa(ImpactSound::Debris, clampf(.2f + v * .08f, 0, .8f), 1, 50), suelo(.12f); break;
  }
  for (int i = 0; i < n; ++i) out[i].variante = (uint8_t)variante(out[i].tipo), out[i].tono *= rng_.r(.96f, 1.04f);   // mas de un 4 % ya pareceria otra cosa
  return n;
}
int ImpactAudio::suenan() const { int n = 0; for (float f : fin_) n += f > 0; return n; }
void ImpactAudio::update(float dt, const Vehicles& V, Audio& a, V3 oido) {
  for (float& f : espera_) f = fmaxf(0, f - dt);
  for (float& f : fin_) f = fmaxf(0, f - dt);
  // Primero, lo que mas se oye desde aqui
  const Impactos& Q = V.impactos;
  struct { float g; int i; } orden[Impactos::kMax];
  int n = 0;
  for (int i = 0; i < Q.n; ++i) {
    const float d = len(Q.q[i].at - oido), g = Q.q[i].v / (1 + d * .06f);
    if (d > 130) continue;
    int k = n++;
    while (k > 0 && orden[k - 1].g < g) orden[k] = orden[k - 1], --k;
    orden[k] = {g, i};
  }
  static const float Dura[(int)ImpactSound::Count] = {.42f, .24f, .66f, .36f, .30f, .78f, .62f, .46f, .68f};
  for (int k = 0; k < n; ++k) {
    Capa c[kCapas];
    const int m = plan(Q.q[orden[k].i], V, c);
    for (int j = 0; j < m; ++j) {
      const int t = (int)c[j].tipo;
      const float d = len(c[j].at - oido);
      if (d >= c[j].alcance) continue;
      int hueco = -1;
      for (int h = 0; h < 12 && hueco < 0; ++h) if (fin_[h] <= 0) hueco = h;
      if (espera_[t] > 0 || suenan() >= maximo || hueco < 0) { ++stats.callados; continue; }
      a.playAt(c[j].sfx(), c[j].at, c[j].vol, c[j].tono, c[j].alcance);
      fin_[hueco] = Dura[t] * .7f, espera_[t] = t == (int)ImpactSound::Body ? .14f : .09f;
      ++stats.tocados[t], ultima = c[j];
      if (const int s = suenan(); s > stats.alavez) stats.alavez = s;
    }
  }
  // Chapa que se arrastra: los dos vehiculos mas cercanos que la llevan por el suelo
  int cerca[2] = {-1, -1};
  float cd[2] = {60, 60};
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = V[i];
    if (c.mode == CarMode::None || !c.libre || c.roce < .12f) continue;
    const float d = len(c.p - oido);
    if (d < cd[0]) cd[1] = cd[0], cerca[1] = cerca[0], cd[0] = d, cerca[0] = i;
    else if (d < cd[1]) cd[1] = d, cerca[1] = i;
  }
  for (int k = 0; k < 2; ++k)
    if (cerca[k] >= 0) { const Vehicle& c = V[cerca[k]]; const float g = 1 - cd[k] / 60; a.loop(Sfx::Scrape, 1200 + cerca[k], .55f * c.roce * g * g, (materiaDe(c.mat) == Materia::Blando ? .55f : .8f) + .35f * c.roce); }
}
}  // namespace gp4
