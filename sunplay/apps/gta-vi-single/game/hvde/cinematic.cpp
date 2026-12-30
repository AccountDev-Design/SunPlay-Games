#include "game/hvde/cinematic.h"
#include "game/session.h"
namespace gp4 {
// Muelle con el amortiguamiento justo: llega sin pasarse y sin tirones, sea cual sea la duracion de la imagen
static void sigue(V3& x, V3& v, V3 to, float w, float dt) {
  const float e = expf(-w * dt);
  const V3 d = x - to, q = (v + d * w) * dt;
  x = to + (d + q) * e, v = (v - q * w) * e;
}
void CinematicController::corta() {
  if (activa()) ++stats.cortadas;
  const Ajustes a = ajustes;
  const auto s = stats;
  const float c = vistaCalma_;
  *this = CinematicController{};
  ajustes = a, stats = s, vistaCalma_ = c;
}
bool CinematicController::objetivo(Session& s, V3& at, V3& v, float& alto) const {
  if (const Accidentado* a = s.accidentes.de(hueco)) {
    const bool pie = a->st >= CharState::Recovery;
    at = pie ? a->p + V3{0, .8f, 0} : a->cuerpo.centro() * .7f + a->cuerpo.masa(M_CABEZA) * .3f;   // algo mas hacia la cabeza
    v = pie ? V3{} : a->cuerpo.velocidad(), alto = fmaxf(0, at.y - a->p.y);
    return true;
  }
  if (coche_ >= 0 && s.cars[coche_].mode != CarMode::None) {
    const Vehicle& c = s.cars[coche_];
    return at = c.visto() + (c.centro() - c.p), v = {c.v.x, c.vy, c.v.z}, alto = 0, true;
  }
  if (jugador && s.player.state != PState::Drive) return at = s.player.p + V3{0, .9f, 0}, v = {}, alto = 0, true;   // ya esta de pie
  return false;
}
void CinematicController::empieza(Session& s, int h, bool jug, float fuerza) {
  hueco = h, jugador = jug, fuerza_ = fuerza, total = 0, desde_ = escala_, peso_ = 0;
  coche_ = h < 0 ? s.player.car() : -1;
  V3 at, v;
  float alto;
  if (!objetivo(s, at, v, alto)) return;
  ++stats.empezadas;
  pasa(Fase::Impacto);
  const Camera k = s.cam.camera();
  foco_ = k.at, ojo_ = k.eye, vFoco_ = vOjo_ = {}, fov_ = k.fovY;   // sale de donde ya esta la camara
  rumbo_ = v.x * v.x + v.z * v.z > 1 ? norm(V3{v.x, 0, v.z}) : s.cam.forward();
  // Se pone del lado en el que ya esta, si se ve algo desde ahi
  const V3 d = ojo_ - at;
  lado_ = d.x * rumbo_.z - d.z * rumbo_.x >= 0 ? 1.f : -1.f;
  auto libre = [&](float l) { const V3 e = at + V3{rumbo_.z, 0, -rumbo_.x} * (l * 5.5f) + rumbo_ * 2 + V3{0, 1.2f, 0}; return s.col.ray(at + V3{0, .4f, 0}, e, .25f); };
  if (libre(lado_) < .75f && libre(-lado_) > libre(lado_) + .1f) lado_ = -lado_;
  giro_ = 0, dist_ = h < 0 ? 8.5f : 5.6f, sube_ = 1.25f;
}
void CinematicController::vista(Session& s, V3 a, float dura) {
  if (activa() || !ajustes.camara || vistaCalma_ > 0 || vistaT_ > 0 || s.intro || s.cam.forced || s.inside() >= 0 || s.moving() || s.crime.holds() || s.player.guard || s.player.state == PState::Down) return;
  if (s.player.car() >= 0 && fabsf(s.player.speed()) > 9) return;
  const V3 ojo = s.cam.camera().eye;
  if (s.col.ray(ojo, a, .1f) < .97f) return;       // tapado: no hay nada que ensenar
  vista_ = a, vistaT_ = vistaDe_ = dura, vistaCalma_ = 90;
}
void CinematicController::update(float real, Session& s) {
  vistaCalma_ = fmaxf(0, vistaCalma_ - real);
  const Accidentes::Aviso& a = s.accidentes.aviso;
  calma_ = fmaxf(0, calma_ - real);
  const bool puede = !s.intro && !s.cam.forced && s.inside() < 0 && !s.arriving();
  if (!puede && activa()) return corta();
  if (puede && (ajustes.lenta || ajustes.camara)) {
    if (a.salida && a.jugador) { if (!activa() || !jugador) empieza(s, a.hueco, true, a.fuerza); }   // la del protagonista manda sobre cualquier otra
    else if (a.salida && !activa() && calma_ <= 0) {
      // Un vecino: solo si sale despedido cerca, a la vista y por un choque en el que esta metido el protagonista
      const Accidentado* q = s.accidentes.de(a.hueco);
      const int pc = s.player.car();
      const V3 d = q ? q->cuerpo.centro() - s.player.pos() : V3{99, 0, 0};
      if (q && pc >= 0 && dot(d, d) < 18 * 18 && s.cars[pc].sucesoT > 0 && q->suceso == s.cars[pc].suceso) empieza(s, a.hueco, false, a.fuerza), calma_ = ajustes.descanso;
    }
  }
  if (!activa()) {
    escala_ = 1, apaga_ = 0, s.cam.cine.peso = 0;
    if (vistaT_ <= 0) return;
    vistaT_ -= real;
    if (!puede || s.player.guard || s.crime.holds()) { vistaT_ = 0; return; }
    const Camera k = s.cam.camera();               // el ojo de siempre, y la mirada hacia arriba
    s.cam.cine.eye = k.eye + V3{0, .35f, 0}, s.cam.cine.at = vista_, s.cam.cine.fov = 50;
    s.cam.cine.peso = .86f * smooth(0, .55f, vistaDe_ - vistaT_) * smooth(0, .65f, vistaT_);
    return;
  }
  vistaT_ = 0;
  t_ += real, total += real;
  const Accidentado* q = s.accidentes.de(hueco);
  const bool suelo = coche_ >= 0 ? s.cars[coche_].mode == CarMode::None || (s.cars[coche_].toca && t_ > .5f) || !s.cars[coche_].libre : !q || q->haCaido();
  switch (fase) {
    case Fase::Impacto: if (t_ > .05f) pasa(Fase::Lenta), desde_ = escala_; break;
    case Fase::Lenta: if (t_ > ajustes.baja) pasa(Fase::Seguir); break;
    case Fase::Seguir: if (suelo && total > .55f) pasa(Fase::Caida); break;
    case Fase::Caida: {
      const bool quieto = !q || q->st >= CharState::Downed;
      if (t_ > ajustes.espera && (quieto || t_ > ajustes.espera * 2.2f)) pasa(Fase::Fin), desde_ = escala_;
      break;
    }
    default: break;
  }
  if (total > ajustes.tope && fase != Fase::Fin) ++stats.tope, pasa(Fase::Fin), desde_ = escala_;
  // Tiempo. En la caida ya empieza a soltarse: resbalar por el suelo a camara muy lenta cansa
  const float lenta = ajustes.lenta ? ajustes.escala : 1;
  float to = 1;
  if (fase == Fase::Impacto) to = 1;
  else if (fase == Fase::Lenta) to = mix(desde_, lenta, smooth(0, 1, t_ / ajustes.baja));
  else if (fase == Fase::Seguir) to = lenta;
  else if (fase == Fase::Caida) to = mix(lenta, fminf(1, lenta * 2.4f), smooth(0, ajustes.espera * 1.6f, t_));
  else to = mix(desde_, 1, smooth(0, 1, t_ / ajustes.sube));
  escala_ = clampf(to, .05f, 1);
  apaga_ = lenta < 1 ? clampf((1 - escala_) / (1 - lenta), 0, 1) : 0;
  camara(real, s);
  if (fase == Fase::Fin && t_ >= ajustes.sube && s.cam.cine.peso <= 0) {
    ++stats.acabadas, stats.larga = fmaxf(stats.larga, total);
    const Ajustes g = ajustes;
    const auto k = stats;
    const float calma = calma_, c = vistaCalma_;
    *this = CinematicController{};
    ajustes = g, stats = k, calma_ = calma, vistaCalma_ = c;
  }
}
void CinematicController::camara(float real, Session& s) {
  CameraRig::Cine& c = s.cam.cine;
  V3 at, v;
  float alto = 0;
  const bool hay = objetivo(s, at, v, alto);
  if (!ajustes.camara) { c.peso = 0; return; }
  // Entra deprisa y se va despacio; al irse, la camara de siempre ya esta detras del protagonista
  peso_ = fase == Fase::Fin ? fmaxf(0, peso_ - real / (ajustes.sube * 1.15f)) : fminf(1, peso_ + real / .45f);
  if (hay) {
    const V3 h{v.x, 0, v.z};
    if (dot(h, h) > 4) rumbo_ = norm(rumbo_ + (norm(h) - rumbo_) * fminf(1, real * 1.5f));   // no gira de golpe si rebota
    // Encuadre: de perfil al principio, y rodea hacia delante mientras vuela; cuando cae, baja y se acerca
    const bool cae = fase >= Fase::Caida;
    giro_ += ((cae ? .95f : .30f + .25f * fminf(total, 2)) - giro_) * fminf(1, real * 1.1f);
    const float corre = len(h), D = coche_ >= 0 ? 8.5f : cae ? 3.6f : 5.2f + fminf(corre * .05f, .9f) + fminf(alto * .5f, 1.6f);
    dist_ += (D - dist_) * fminf(1, real * 1.3f), sube_ += ((cae ? .95f : 1.15f + alto * .25f) - sube_) * fminf(1, real * 1.6f);
    const V3 lat{rumbo_.z * lado_, 0, -rumbo_.x * lado_}, dir = norm(lat * cosF(giro_) + rumbo_ * sinF(giro_));
    const V3 delante = fase == Fase::Seguir || fase == Fase::Lenta ? h * .10f : V3{};   // deja sitio hacia donde va
    const V3 mira = at + delante;
    V3 ojo = at + dir * dist_ + V3{0, sube_, 0} - V3{0, fminf(alto * .35f, .8f), 0};
    const float k = s.col.ray(at + V3{0, .3f, 0}, ojo, .25f);
    if (k < 1) ojo = at + V3{0, .3f, 0} + (ojo - at - V3{0, .3f, 0}) * fmaxf(k - .03f, .25f);
    // Ni dentro de un coche, ni con uno delante: sube lo justo para mirar por encima. Cuenta donde estara el coche dentro de un momento
    float salta = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& q = s.cars[i];
      if (q.mode == CarMode::None || i == coche_) continue;
      const V3 d = q.p - at;
      if (d.x * d.x + d.z * d.z > 150) continue;
      const V3 va = V3{q.v.x, 0, q.v.z} * (.5f * escala_);
      for (float u : {.35f, .55f, .75f, 1.f, 1.15f}) if (const V3 p = lerp(at, ojo, u); s.cars.dentro(q, p, .35f) || s.cars.dentro(q, p - va, .35f)) salta = fmaxf(salta, q.p.y + Vehicles::dims(q.kind).height + .7f - p.y);
    }
    esquiva_ += (fminf(salta, 2.6f) - esquiva_) * fminf(1, real * (salta > esquiva_ ? 5 : 1.5f));
    ojo.y += esquiva_;
    GroundHit g;
    if (s.col.ground(ojo.x, ojo.z, ojo.y + 1.5f, g) && ojo.y < g.y + .45f) ojo.y = g.y + .45f;
    sigue(foco_, vFoco_, mira, 9, real), sigue(ojo_, vOjo_, ojo, 3.6f, real);
    // Zoom poco a poco: se va cerrando mientras dura el vuelo
    const float f = coche_ >= 0 ? 48 : cae ? 37 : 50 - 9 * smooth(.3f, 2.4f, total);
    fov_ += (f - fov_) * fminf(1, real * 1.6f);
  }
  if (fase != Fase::Fin && hay) s.cam.yaw = atan2f(foco_.x - ojo_.x, foco_.z - ojo_.z), s.cam.pitch = -.16f;   // y al volver sigue mirando hacia el mismo lado
  c.eye = ojo_, c.at = foco_, c.fov = fov_, c.peso = smooth(0, 1, peso_);
}
}  // namespace gp4
