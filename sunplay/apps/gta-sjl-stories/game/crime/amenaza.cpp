#include "game/crime/amenaza.h"
namespace gp4 {
const char* Amenaza::nombre(Fuerza f) {
  static const char* const N[(int)Fuerza::Count] = {"palabra", "manos", "contener", "fuego"};
  return N[(int)f % (int)Fuerza::Count];
}
void Amenaza::sabe(Crime c) {
  const Delito g = kCrime[(int)c].grave;
  if (g > peor_) peor_ = g;
  if (c == Crime::Shots) disparos_ = 40;
  if (c == Crime::KnockOutCop) caidos_ = caidos_ < 9 ? caidos_ + 1 : 9, caidoT_ = 60;
  if (c >= Crime::RamPolice || c == Crime::Assault || c == Crime::KnockOut) agrede_ = 18;
}
Fuerza Amenaza::manda(const Hechos& h) const {
  // Con el arma guardada, sin moverse y sin pegar a nadie durante tres segundos ya no hay motivo para encanonarlo
  const bool manso = manso_ > 3;
  if (disparos_ > 0 && !manso) return Fuerza::Fuego;
  if (caidos_ >= 2 && !manso) return Fuerza::Fuego;
  if (h.stars >= Wanted::kMax && !manso) return Fuerza::Fuego;
  if (h.stars >= 4 && !manso && (h.arma || peor_ == Delito::Extremo || resiste_ > 20)) return Fuerza::Fuego;
  if (h.arma || agrede_ > 0 || h.stars >= 3 || (peor_ >= Delito::Grave && h.stars >= 2)) return Fuerza::Contener;
  if (h.stars >= 2 || aviso_ > 4.5f) return Fuerza::Manos;
  return Fuerza::Palabra;
}
void Amenaza::update(float dt, const Hechos& h) {
  if (!h.stars) {
    const Stats s = stats;
    clear(), stats = s;
    return;
  }
  if (disparos_ > 0) disparos_ -= dt * (h.arma ? .4f : 1);
  if (agrede_ > 0) agrede_ -= dt;
  if (h.agrede && h.seen) agrede_ = 12;
  if (caidos_ && (caidoT_ -= dt) <= 0) --caidos_, caidoT_ = 60;
  if (h.seen) aviso_ += dt * (h.huye ? 3.f : 1.f);   // quien echa a correr ya ha contestado al aviso
  resiste_ = h.stars >= 4 && h.seen && (h.huye || h.agrede) ? resiste_ + dt : resiste_ > 0 ? resiste_ - dt * .5f : 0;
  manso_ = h.seen && !h.arma && !h.agrede && !h.huye ? manso_ + dt : 0;
  if (manso_ > 3 && disparos_ > 0) disparos_ -= dt * 9;
  fijo_ += dt, stats.t[(int)f_] += dt;
  Fuerza w = manda(h);
  if (w > tope) w = tope;
  if (f_ > tope) f_ = tope;
  if (w == f_) return;
  if (w > f_) {                                  // sube de un nivel en otro, salvo que haya disparos
    if (disparos_ <= 0 && fijo_ < .7f) return;
    f_ = disparos_ > 0 ? w : (Fuerza)((int)f_ + 1), fijo_ = 0, ++stats.subidas;
  } else if (fijo_ > (f_ == Fuerza::Fuego && manso_ > 3 ? 1.2f : 5.f)) {
    f_ = (Fuerza)((int)f_ - 1), fijo_ = 0, ++stats.bajadas;
  }
}
}  // namespace gp4
