#include "game/crime/wanted.h"
namespace gp4 {
// La unica clasificacion de delitos del juego: nombre, gravedad para las estrellas, estrellas minimas, multa y con que fuerza se responde.
// Leve: se arregla hablando o sujetandolo. Grave: bastones. Extrema: puede acabar a tiros y con unidades especiales.
constexpr Delito LEVE = Delito::Leve, GRAVE = Delito::Grave, EXTREMO = Delito::Extremo;
const CrimeInfo kCrime[(int)Crime::Count] = {
    {"Alteración del orden", 11, 1, 40, LEVE}, {"Choque", 5, 0, 60, LEVE}, {"Daños a un vehículo", 12, 1, 80, LEVE}, {"Robo de coche aparcado", 14, 1, 200, LEVE}, {"Atropello", 16, 1, 220, GRAVE},
    {"Agresión", 16, 1, 120, LEVE}, {"Disparos", 26, 1, 180, EXTREMO}, {"Robo con conductor", 32, 1, 320, GRAVE}, {"Dejar a alguien fuera de combate", 18, 1, 160, GRAVE},
    {"Quitarle sus cosas a alguien", 15, 1, 90, LEVE}, {"Robo de un local", 58, 2, 420, GRAVE},
    {"Embestir a la policía", 30, 2, 260, GRAVE}, {"Agredir a un agente", 45, 2, 300, GRAVE}, {"Derribar a un agente", 38, 3, 340, EXTREMO}};
static constexpr float kFrom[Wanted::kMax + 1] = {0, 10, 42, 95, 165, 250}, kTop = 300;
static constexpr float kHide[Wanted::kMax + 1] = {1, 14, 18, 22, 26, 30};

int Wanted::level() const {
  int k = 0;
  while (k < kMax && heat >= kFrom[k + 1]) ++k;
  return k;
}
float Wanted::hideTime() const { return kHide[stars_]; }
void Wanted::commit(Crime c, V3 at, bool seen, float scale) {
  const CrimeInfo& q = kCrime[(int)c];
  heat = fminf(kTop, heat + q.heat * scale);
  heat = fmaxf(heat, kFrom[q.floor]);
  const int k = level();
  // De una en una, aunque la infraccion sea grave: la presion crece, no aparece de golpe.
  if (const int top = stars_ + 1 > q.floor ? stars_ + 1 : q.floor; k > top) heat = kFrom[top + 1] - 1;
  const int now = level();
  if (now > stars_) raised = true;
  stars_ = now;
  if (!stars_) return;
  known = at, last_ = at, knownV = {};
  lost = 0;
  if (seen) phase = Phase::Pursuit, met_ = true;
  else if (phase == Phase::Calm) phase = Phase::Alert, met_ = false;
}
void Wanted::update(float dt, bool seen, V3 p, float defiance) {
  raised = dropped = escaped = false;
  if (!stars_) {
    heat = fmaxf(0, heat - dt * .35f);  // lo poco que se sepa tambien se olvida
    phase = Phase::Calm;
    return;
  }
  if (seen) {
    if (phase != Phase::Pursuit) last_ = p, knownV = {};
    const V3 v = (p - last_) * (1 / fmaxf(dt, .001f));
    if (dt > 0 && len(v) < 90) knownV = knownV + (v - knownV) * fminf(1, dt * 3);
    phase = Phase::Pursuit, met_ = true;
    known = last_ = p, lost = 0;
    // Resistirse agrava las cosas, pero solo hasta tres estrellas: las dos ultimas hay que ganarselas.
    if (defiance > 0 && heat < kFrom[4] - 1) {
      const int was = stars_;
      heat = fminf(kFrom[4] - 1, heat + dt * 1.1f * defiance);
      if ((stars_ = level()) > was) raised = true;
    }
    return;
  }
  phase = met_ ? Phase::Search : Phase::Alert;
  const V3 d{p.x - known.x, 0, p.z - known.z};
  lost += dt * (met_ ? 1 : .5f) * (d.x * d.x + d.z * d.z > radius() * radius() ? 1.6f : 1.f);  // fuera de la zona se enfria antes
  if (lost < hideTime()) return;
  lost = 0;
  --stars_;
  heat = stars_ ? kFrom[stars_] : 0;
  dropped = true;
  if (!stars_) escaped = met_, phase = Phase::Calm;
}
void Wanted::set(int k, V3 at) {
  clear();
  if (k <= 0) return;
  stars_ = k > kMax ? kMax : k;
  heat = kFrom[stars_] + 1;
  known = last_ = at, raised = true;
  phase = Phase::Alert;
}
}  // namespace gp4
