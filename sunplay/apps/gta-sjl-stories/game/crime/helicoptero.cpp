#include "game/crime/helicoptero.h"
#include <algorithm>
#include "game/crime/helicoptero_medidas.h"
#include "game/session.h"
#include "game/vehicles/boarding.h"
namespace gp4 {
namespace {
constexpr float kSinMirar = 1.1f;                // segundos sin verlo hasta darlo por perdido
constexpr float kSuelto = 13.5f;                 // altura a la que se quedan para soltar a la gente
constexpr float kCuerdaMax = 27;                 // la cuerda mas larga
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
// Postura de quien esta colgado. `fase`: 0 asomado y agarrado .. 1 deslizandose. Tres maneras de bajar, para que no parezcan copias
Joints colgado(float t, float fase, int modo) {
  Joints j;
  auto& r = j.r;
  const float vaiven = sinF(t * 2.3f + (float)modo) * .05f;
  // Asomado: agachado en el patin, con las dos manos en la cuerda
  r[B_PELVIS].x = mix(.35f, modo == 1 ? -.32f : -.10f, fase), r[B_SPINE].x = mix(.30f, .10f, fase), r[B_CHEST].x = .05f + vaiven;
  r[B_HEAD].x = mix(.35f, .42f, fase), r[B_HEAD].y = modo ? .28f : -.24f;
  // Piernas: juntas y recogidas; en escuadra; o una estirada y la otra doblada
  const float ml = modo == 0 ? -.55f : modo == 1 ? -1.15f : -.20f, mr = modo == 0 ? -.45f : modo == 1 ? -1.05f : -.85f;
  const float sl = modo == 0 ? .75f : modo == 1 ? .30f : .30f, sr = modo == 0 ? .80f : modo == 1 ? .35f : 1.15f;
  r[B_THIGH_L] = {mix(-1.35f, ml, fase) + vaiven, 0, .10f}, r[B_THIGH_R] = {mix(-1.20f, mr, fase) - vaiven, 0, -.10f};
  r[B_SHIN_L].x = mix(1.65f, sl, fase), r[B_SHIN_R].x = mix(1.55f, sr, fase), r[B_FOOT_L].x = r[B_FOOT_R].x = .35f * fase;
  j.move = {0, mix(-.34f, 0, fase), 0};
  const M4 c = rig::chest(j);
  // La cuerda pasa por delante del pecho: una mano arriba y otra a la altura de la cintura; de una manera, la de abajo frena separada
  rig::arm(j, c, 1, {-.03f, mix(1.45f, 1.88f + vaiven, fase), .30f}, .2f, 1);
  rig::arm(j, c, 0, modo == 2 ? V3{.30f, .98f, .16f} : V3{.03f, mix(1.25f, 1.42f, fase), .30f}, modo == 2 ? -.3f : .2f, 1);
  return j;
}
}  // namespace
const char* Helicoptero::nombre(St s) {
  static const char* const N[(int)St::Count] = {"fuera", "llega", "sigue", "busca", "coloca", "prepara", "cuerdas", "recoge", "vuelve"};
  return N[(int)s % (int)St::Count];
}
float Helicoptero::techo(V3 q, float r) const {
  const vi::Mundo& M = *vi::mundo;
  if (r <= 9) return M.tejado(q.x, q.z, r);      // cerca, para posarse o soltar a alguien, hace falta el tejado de verdad
  float y = M.ground(q.x, q.z, 1e4f);
  for (int p = 0; p < vi::kPages; ++p) {
    const vi::Page& P = M.slot(p);
    if (P.sector < 0 || q.x + r + 26 < P.X || q.z + r + 26 < P.Z || q.x - r - 26 > P.X + kBigSize || q.z - r - 26 > P.Z + kBigSize) continue;
    const vi::Grupo* G = M.grupo(p);
    const int i0 = (int)clampf((q.x - r - 26 - P.X) / vi::kGrupo, 0, vi::kGrupos - 1), i1 = (int)clampf((q.x + r + 26 - P.X) / vi::kGrupo, 0, vi::kGrupos - 1), j0 = (int)clampf((q.z - r - 26 - P.Z) / vi::kGrupo, 0, vi::kGrupos - 1), j1 = (int)clampf((q.z + r + 26 - P.Z) / vi::kGrupo, 0, vi::kGrupos - 1);
    for (int j = j0; j <= j1; ++j)
      for (int i = i0; i <= i1; ++i) {
        const vi::Grupo& g = G[j * vi::kGrupos + i];
        const float dx = g.x - q.x, dz = g.z - q.z;
        if (g.n && g.y1 > y && dx * dx + dz * dz < (g.r + r) * (g.r + r)) y = g.y1;   // con la casilla entera basta: vuela muy por encima
      }
  }
  return y;
}
V3 Helicoptero::donde() const {
  const Wanted& W = c_->wanted;
  return ve() ? s_->player.pos() : c_->police.red.cree(RedPolicial::kAire + n_, W.known);
}
M4 Helicoptero::marco() const { return translate(p) * rotY(yaw) * rotX(pitch) * rotZ(roll); }
bool Helicoptero::sale() {
  const V3 K = c_->wanted.known;
  const float a0 = rng_.r(0, 2 * PI);
  for (int t = 0; t < 10; ++t) {
    const float a = a0 + (float)t * 2.4f, d = 250 + 8.f * (float)t;
    V3 q{K.x + sinF(a) * d, 0, K.z + cosF(a) * d};
    if (q.x < 40 || q.z < 40 || q.x > kWorldW - 40 || q.z > kWorldD - 40) continue;
    q.y = fmaxf(techo(q, 14) + 34, K.y + 46);
    const V3 h = norm(V3{K.x - q.x, 0, K.z - q.z});
    for (float e = 14; e < 110; e += 16) q.y = fmaxf(q.y, techo(q + h * e, 10) + 13);   // sale ya por encima de lo que tiene delante
    if (len(q - s_->cam.camera().eye) < 205 && s_->r->gfx->visible(q, 7)) continue;   // nunca a la vista
    Session* s = s_;
    CrimeSystem* c = c_;
    const int n = n_;
    const Rng g = rng_;
    const Stats k = stats;
    *this = Helicoptero{};
    s_ = s, c_ = c, n_ = n, rng_ = g, stats = k;
    p = base_ = q, v = norm(V3{K.x - q.x, 0, K.z - q.z}) * 24.f, yaw = atan2f(v.x, v.z), haz = K, techo_ = q.y - 34;
    lado_ = rng_.f() < .5f ? 1.f : -1.f, fase_ = a + (n ? PI : 0), claroT_ = rng_.r(5, 9);
    c_->police.red.entra(RedPolicial::kAire + n_, K);
    pasa(St::Llega);
    return true;
  }
  return false;
}
void Helicoptero::vuelve() {
  if (!on() || st == St::Vuelve || st == St::Recoge) return;
  if (st == St::Cuerdas || st == St::Prepara) { plazas = 0; if (st == St::Prepara) pasa(St::Recoge); return; }   // quien ya cuelga, termina de bajar
  pasa(St::Vuelve);
}

// ---- Vista ----------------------------------------------------------------------------------------
void Helicoptero::mira(float dt) {
  const bool antes = ve();
  contacto_ = fmaxf(0, contacto_ - dt);
  (antes ? stats.visto : stats.ciego) += dt;
  if ((miraT_ -= dt) <= 0 && st != St::Vuelve && s_->inside() < 0) {
    miraT_ = .22f + .05f * (float)n_, ++stats.miradas;
    const V3 P = s_->player.pos() + V3{0, 1.2f, 0}, o = p + V3{0, -1.1f, 0} + V3{sinF(yaw), 0, cosF(yaw)} * 1.6f;
    const float d = flat(o, P), noche = s_->weather.night();
    const bool coche = s_->player.car() >= 0, bajoFaro = luz_ > .3f && flat(haz, P) < 8.5f;
    float ve = kAlcance * (1 - .45f * noche) * (1 - .35f * s_->weather.rain()) * (coche ? 1.25f : 1) + (bajoFaro ? 45 : 0);
    // Entre los arboles, a pie, solo se le distingue casi desde encima
    if (const uint8_t g = vi::mundo->cell(P.x, P.z); !coche && (g == vi::G_FOREST || g == vi::G_MARSH)) ve = fminf(ve, 34);
    if (!visto_ && !bajoFaro) ve *= .8f;          // aun no sabe a quien busca
    if (d < ve && s_->col.ray(o, P) > .985f) {
      dudaT_ += antes ? 1 : .34f + .5f * (1 - d / ve);   // para reconocerlo hacen falta un par de miradas
      if (dudaT_ >= 1) {
        dudaT_ = 1, contacto_ = kSinMirar;
        if (!antes) ++stats.contactos, stats.recuperados += visto_;
        visto_ = true;
        c_->police.seenT_ = fmaxf(c_->police.seenT_, .8f), c_->police.red.ve(RedPolicial::kAire + n_, s_->player.pos(), c_->wanted.knownV, coche);
      }
    } else
      dudaT_ = fmaxf(0, dudaT_ - .2f);
  }
  if (antes && !ve()) ++stats.perdidas, c_->police.red.emite(Parte::Perdido, RedPolicial::kAire + n_, c_->wanted.known, c_->wanted.knownV);
}

// ---- Vuelo ----------------------------------------------------------------------------------------
void Helicoptero::otea() {
  const V3 h{v.x, 0, v.z};
  const float V = len(h);
  techo_ = techo(p, 8), frena_ = 99;
  if (V < 1) return;
  const V3 u = h * (1 / V);
  const float lejos = 24 + V * 2.8f;               // lo que recorre mientras sube a un rascacielos
  for (float d = 12; d < lejos; d += 15) {
    const float y = techo(p + u * d, 9), falta = y + 8 - p.y;
    techo_ = fmaxf(techo_, y);
    if (falta > 0) frena_ = fminf(frena_, fmaxf(0, d - 11) / (falta * .125f + .4f));   // no da tiempo: mas despacio, y si hace falta se para y sube
  }
}
void Helicoptero::vuela(float dt, V3 a, float vmax, float rumbo) {
  // El tejado mas alto por donde pasa y por donde va a pasar, unas cuatro veces por segundo
  if ((techoT_ -= dt) <= 0) {
    techoT_ = .22f, otea();
  }
  const bool quieto = st == St::Coloca || st == St::Prepara || st == St::Cuerdas;
  a.y = fmaxf(a.y, techo_ + (quieto ? 6.5f : 13));
  V3 d = a - p;
  const float L = sqrtf(d.x * d.x + d.z * d.z), q = fminf(fminf(vmax, frena_), sqrtf(2 * 5.5f * L) * .92f);   // frena a tiempo
  const V3 u = L > .01f ? V3{d.x / L, 0, d.z / L} : V3{};
  V3 ac = (u * q - V3{v.x, 0, v.z}) * 1.5f;
  const float m = sqrtf(ac.x * ac.x + ac.z * ac.z), top = frena_ < vmax ? 13.f : 7.5f;
  if (m > top) ac = ac * (top / m);
  a_ = a_ + (ac - a_) * fminf(1, dt * 3.2f);      // un aparato de tres toneladas no cambia de idea de golpe
  v.x += a_.x * dt, v.z += a_.z * dt;
  const float sube = clampf(d.y * .9f, -6, frena_ < 90 ? 12 : 9);
  v.y += clampf(sube - v.y, -dt * 6, dt * 11);
  p = p + v * dt;
  stats.maxV = fmaxf(stats.maxV, sqrtf(v.x * v.x + v.z * v.z));
  // Rumbo e inclinacion: baja el morro para acelerar, se tumba para girar; y siempre se mece un poco
  const float e = wrap(rumbo - yaw), w = clampf(e * 1.6f, -1.3f, 1.3f);
  yaw = wrap(yaw + w * dt);
  const float s = sinF(yaw), c = cosF(yaw), al = a_.x * s + a_.z * c, lt = a_.x * c - a_.z * s, vl = v.x * s + v.z * c, x = s_->time * 1.3f + (float)n_ * 2;
  const float pw = clampf(al * .048f + vl * .0052f, -.32f, .38f) + .014f * sinF(x * 1.7f), rw = clampf(-lt * .055f - w * fabsf(vl) * .010f, -.42f, .42f) + .018f * sinF(x * 1.1f + 1);
  pitch += (pw - pitch) * fminf(1, dt * 2.6f), roll += (rw - roll) * fminf(1, dt * 2.6f);
  giro = fmodf(giro + dt * 31, 2 * PI);
  // Que nunca toque nada: ni un tejado que aparezca de golpe ni una ladera
  const float bajo = techo(p, 5.5f) + 4.2f;
  if (p.y < bajo) p.y += fminf(bajo - p.y, dt * 14), v.y = fmaxf(v.y, 1.5f);
  stats.minSuelo = fminf(stats.minSuelo, p.y - bajo + 4.2f);
}
void Helicoptero::apunta(float dt) {
  const float noche = s_->weather.night();
  const bool quiere = st != St::Vuelve && (noche > .30f || (s_->weather.rain() > .5f && noche > .12f));
  luz_ += clampf((quiere ? 1.f : 0.f) - luz_, -dt * .9f, dt * .9f);
  V3 a = donde();
  if (!ve()) {                                    // barre: ochos cada vez mas anchos alrededor de donde cree que esta
    const float r = fminf(34, 7 + t_ * 1.4f), w = s_->time * .85f + (float)n_ * 1.7f;
    a = a + V3{sinF(w) * r, 0, sinF(w * 1.63f + .7f) * r};
  } else
    a = a + V3{s_->player.car() >= 0 ? s_->cars[s_->player.car()].v.x * .25f : 0, 0, s_->player.car() >= 0 ? s_->cars[s_->player.car()].v.z * .25f : 0};
  if (st == St::Prepara || st == St::Cuerdas) a = ve() ? a : sitio_;
  // El foco lo mueve una persona: persigue el punto con retraso y se pasa un poco
  const V3 d{a.x - haz.x, 0, a.z - haz.z};
  vHaz_ = vHaz_ + (d * 9.f - vHaz_ * 4.6f) * dt;
  const float m = len(vHaz_);
  if (m > 40) vHaz_ = vHaz_ * (40 / m);
  haz = haz + vHaz_ * dt;
  const V3 o{haz.x - p.x, 0, haz.z - p.z};        // el cono tiene un limite
  if (const float r = len(o), top = (p.y - haz.y) * 2.4f + 20; r > top) haz = p + o * (top / r);
  GroundHit g;
  if (s_->col.ground(haz.x, haz.z, p.y, g)) haz.y = g.y; else haz.y = vi::mundo->farTerrain(haz.x, haz.z);
}

// ---- Descenso ---------------------------------------------------------------------------------------
bool Helicoptero::hayQueBajar() const {
  if (plazas <= 0 || s_->inside() >= 0 || c_->holds()) return false;
  const int pc = s_->player.car();
  return c_->police.room() && (pc < 0 || fabsf(s_->player.speed()) < 4);
}
bool Helicoptero::claro(V3 c, V3* out) {
  const V3 P = s_->player.pos();
  float mejor = 1e9f;
  for (int t = 0; t < 14; ++t) {
    const float a = fase_ + (float)t * 2.4f, d = 13 + 1.5f * (float)t;
    const V3 q{c.x + sinF(a) * d, c.y, c.z + cosF(a) * d};
    GroundHit g;
    if (!s_->col.loaded(q.x, q.z) || !s_->col.ground(q.x, q.z, c.y + 6, g) || g.n.y < .93f || g.mat == GM_WATER || fabsf(g.y - c.y) > 5) continue;
    if (s_->col.water(q.x, q.z, g.y - .2f) || techo(q, .5f) > g.y + 1.2f) continue;   // agua, tejado o un tablero por encima
    const float alto = fmaxf(g.y + kSuelto, techo(q, 7.5f) + 7);
    if (alto - g.y > kCuerdaMax - 1) continue;    // entre torres no llega la cuerda
    V3 o = q;
    o.y = g.y;
    const V3 was = o;
    if (s_->col.push(o, 1.9f, 3) && flat(o, was) > .1f) continue;   // farolas, bancos y muros
    if (!s_->cars.clearSpot(o, 1.6f)) continue;
    if (s_->col.ray({o.x, o.y + 1.4f, o.z}, {o.x, alto - 2, o.z}) < .97f) continue;
    const float nota = fabsf(flat(o, P) - 19) + (alto - g.y - kSuelto) * 1.5f + rng_.r(0, 5);
    if (nota < mejor) mejor = nota, *out = {o.x, g.y, o.z};
  }
  return mejor < 1e8f;
}
void Helicoptero::cuerdas(float dt) {
  Session& S = *s_;
  const M4 M = marco();
  bool alguien = false;
  for (int k = 0; k < 2; ++k) {
    Cuerda& c = cuerda[k];
    const float sx = k ? 1.f : -1.f;
    const V3 arriba = M.point({sx * kHeli.cuerdaX, kHeli.cuerdaY, kHeli.cuerdaZ});
    GroundHit g;
    const float suelo = S.col.ground(arriba.x, arriba.z, sitio_.y + 4, g) ? g.y : sitio_.y;
    const float larga = st == St::Recoge ? 0 : fminf(kCuerdaMax, arriba.y - suelo + .5f);
    c.larga += clampf(larga - c.larga, -dt * 15, dt * (7 + c.larga * 1.4f));   // cae cada vez mas deprisa
    c.tira = fmaxf(0, c.tira - dt * 2);
    if (c.ped >= 0) {
      Ped& a = S.crowd.ped[c.ped];
      if (!a.on || a.st != PedDo::Rope) { c.ped = -1; continue; }
      alguien = true, c.t += dt;
      const float pie = -1.42f;                    // los pies, respecto al enganche, mientras se asoma en el patin
      const float baja = st == St::Cuerdas ? 1.f : 0.f;
      if (baja && c.larga > larga - 1.5f && c.t > (k ? .75f : .15f)) {
        // Se suelta, coge velocidad y frena al final: nunca llega a mas de 3 m/s
        const float queda = arriba.y + pie - c.y - suelo, tope = fmaxf(.6f, fminf(6.2f + .5f * (float)c.modo, 1.7f + queda * 1.35f) + fminf(v.y, 0));   // respecto al suelo, aunque el aparato este bajando
        c.vy += clampf(tope - c.vy, -dt * 11, dt * 7), c.y += fmaxf(0, c.vy) * dt;
        c.tira = 1;
        if (c.vy > 1 && fmodf(c.t, .9f) < dt) c_->cue.add(Sfx::Cuerda, a.p, .6f, .9f + .1f * (float)c.modo, 40);
      }
      const float mece = .10f * sinF(S.time * 1.7f + (float)k * 2) * fminf(1, c.y * .25f);
      const V3 fuera = V3{sinF(yaw + PI / 2 * sx), 0, cosF(yaw + PI / 2 * sx)};
      V3 at{arriba.x - fuera.x * .30f * (c.y < .3f ? 1.f : 1.f) + mece, arriba.y + pie - c.y, arriba.z - fuera.z * .30f + mece * .6f};
      a.yaw = atan2f(fuera.x, fuera.z), a.v = {};
      if (at.y <= suelo + .04f) {                  // ya esta: desde aqui es un agente como los demas
        a.p = {at.x, suelo, at.z}, a.st = PedDo::Agent, a.n = {0, 1, 0};
        a.goal = a.p + fuera * (2.6f + rng_.f() * 1.4f), a.halt = .4f, a.pace = 3.2f, a.pose = Anim::Guard, a.scene = donde();
        a.body.set(Anim::Guard), a.body.settle(), a.body.land(fmaxf(3.2f, c.vy)), a.cool = 1.1f;
        c_->cue.add(Sfx::StepSoft, a.p, .9f, .7f, 30), ++stats.bajados;
        c.ped = -1, c.y = c.vy = c.t = 0;
        continue;
      }
      a.p = at;
      a.body.pose(colgado(S.time, smooth(.05f, 1.1f, c.y), c.modo), dt);
      a.body.hold.kind = 0;
    }
  }
  // El siguiente por cada lado, mientras quede gente y no sobren agentes en el suelo
  if (st == St::Prepara || st == St::Cuerdas)
    for (int k = 0; k < 2; ++k) {
      Cuerda& c = cuerda[k];
      if (c.ped >= 0 || plazas <= 0 || puerta < .85f || (st == St::Cuerdas && t_ > 14) || (c.t -= dt) > -.35f) continue;
      const V3 en = M.point({(k ? 1.f : -1.f) * kHeli.cuerdaX, kHeli.cuerdaY - 1.42f, kHeli.cuerdaZ});
      c.placa = (uint8_t)(1 + rng_.i(200));
      const int i = c_->police.land(Role::Special, c.placa, en, yaw + (k ? PI / 2 : -PI / 2), n_);
      c.t = 0;
      if (i < 0) { plazas = std::max(0, plazas - 1); continue; }
      --plazas, alguien = true;
      c.ped = (int16_t)i, c.y = c.vy = 0, c.modo = (uint8_t)((c.placa + k) % 3);
      S.crowd.ped[i].p = en, S.crowd.ped[i].body.cur = colgado(S.time, 0, c.modo), S.crowd.ped[i].body.settle();
    }
  if (st == St::Cuerdas && !alguien && (plazas <= 0 || t_ > 14) && t_ > .8f) pasa(St::Recoge);
}

// ---- Voz ----------------------------------------------------------------------------------------------
void Helicoptero::habla(float dt) {
  vozT_ -= dt, radioT_ -= dt;
  const float d = flat(p, s_->cam.camera().eye);
  if (d > 55 || s_->inside() >= 0 || c_->holds()) return;
  const Emisor e = s_->dialogo.aire(n_);
  if (vozT_ <= 0 && ve()) {                        // por el altavoz: se oye y no se escribe, como toda orden a distancia
    vozT_ = rng_.r(13, 24);
    c_->voz(c_->amenaza.letal() ? caso("poli.ultimo") : caso("poli.alto.firme"), e, "Policía", 0, Prio::Policia, Canal::Calle);
  } else if (radioT_ <= 0) {                       // y por la radio, lo que de verdad esta pasando
    radioT_ = rng_.r(15, 26);
    c_->voz(!ve() ? caso("radio.perdido") : s_->player.car() >= 0 ? caso("radio.coche") : caso("radio.pie"), e, "Policía", 0, Prio::Policia, Canal::Policial);
    c_->voz(ve() ? caso("central.responde") : caso("central.busca"), s_->dialogo.central(), "Central", 3.6f, Prio::Policia, Canal::Policial);
  }
}

void Helicoptero::update(float dt) {
  if (!on()) return;
  Session& S = *s_;
  const Wanted& W = c_->wanted;
  t_ += dt, turno += dt;
  mira(dt);
  const V3 K = donde(), P = S.player.pos();
  const int pc = S.player.car();
  const V3 vp = pc >= 0 && ve() ? V3{S.cars[pc].v.x, 0, S.cars[pc].v.z} : V3{};
  const float D = flat(p, K), hacia = atan2f(K.x - p.x, K.z - p.z);
  const float dura = W.stars() >= 5 ? 150.f : 105.f;
  if (turno > dura && (st == St::Sigue || st == St::Busca)) pasa(St::Vuelve);   // se le acaba el combustible: hueco para escapar hasta el relevo
  switch (st) {
    case St::Llega:
      vuela(dt, K + V3{0, 40, 0}, 40, atan2f(v.x, v.z));
      if (D < 58) pasa(ve() ? St::Sigue : St::Busca);
      break;
    case St::Sigue: {
      if (!ve()) { pasa(St::Busca); break; }
      // Circulo alrededor, del lado contrario al del otro helicoptero; si huye en coche, va delante y a un lado
      fase_ = wrap(fase_ + lado_ * dt * (pc >= 0 && len(vp) > 8 ? .10f : .24f));
      const float r = pc >= 0 ? 27 : 23;
      const V3 a = K + vp * 1.1f + V3{sinF(fase_) * r, 34, cosF(fase_) * r};
      vuela(dt, a, 24 + len(vp) * 1.25f, len(vp) > 9 ? atan2f(vp.x, vp.z) : wrap(hacia + .35f * lado_));
      if ((claroT_ -= dt) <= 0) {
        claroT_ = 2.5f;
        if (hayQueBajar() && claro(K, &sitio_)) pasa(St::Coloca), aviso_ = false;
      }
      break;
    }
    case St::Busca: {
      if (ve()) { pasa(St::Sigue); break; }
      fase_ = wrap(fase_ + lado_ * dt * .30f);
      const float r = fminf(66, 20 + t_ * 1.8f);
      vuela(dt, K + V3{sinF(fase_) * r, 37, cosF(fase_) * r}, 19, wrap(atan2f(v.x, v.z)));
      break;
    }
    case St::Coloca: {
      if (!ve() && t_ > 2.5f) { ++stats.anulados, claroT_ = 4, pasa(St::Busca); break; }   // a ciegas no baja nadie
      const V3 a{sitio_.x, fmaxf(sitio_.y + kSuelto, techo(sitio_, 7.5f) + 6.6f), sitio_.z};
      vuela(dt, a, 14, wrap(hacia + PI / 2 * lado_));   // de costado: los dos lados quedan libres y el jugador ve la maniobra
      if (flat(P, sitio_) > 62 || (pc >= 0 && fabsf(S.player.speed()) > 11) || t_ > 16) { ++stats.anulados, claroT_ = 7, pasa(St::Sigue); break; }
      if (flat(p, a) < 1.3f && fabsf(p.y - a.y) < 1.2f && v.x * v.x + v.z * v.z < 1.6f) pasa(St::Prepara), cuerda[0] = cuerda[1] = {}, cuerda[0].t = cuerda[1].t = 0;
      break;
    }
    case St::Prepara: case St::Cuerdas: case St::Recoge: {
      const V3 a{sitio_.x, fmaxf(sitio_.y + kSuelto, techo(sitio_, 7.5f) + 6.6f), sitio_.z};
      vuela(dt, a, 5, yaw);
      puerta = clampf(puerta + dt * (st == St::Recoge && t_ > .9f ? -1.1f : st == St::Recoge ? 0 : 1.1f), 0, 1);
      if (st == St::Prepara && !aviso_ && t_ > .2f) {
        aviso_ = true;
        c_->cue.add(Sfx::CarDoor, p, .8f, .7f, 60), S.dialogo.golpe = false, S.crowd.alarm(sitio_, 20);   // la gente se aparta
        S.cine.vista(S, p + V3{0, -3, 0}, 2.3f);   // un vistazo, sin quitarle el mando a nadie
      }
      cuerdas(dt);
      if (st == St::Prepara && t_ > 2.1f && puerta >= 1) pasa(St::Cuerdas), cuerda[0].t = 0, cuerda[1].t = 0;
      if (st == St::Recoge && t_ > 2 && cuerda[0].larga <= .1f && cuerda[1].larga <= .1f && puerta <= 0) claroT_ = W.stars() >= 5 ? 26 : 45, pasa(ve() ? St::Sigue : St::Busca);
      break;
    }
    case St::Vuelve: {
      const V3 u = norm(V3{p.x - K.x, 0, p.z - K.z} + V3{1e-3f, 0, 0});
      vuela(dt, p + u * 200 + V3{0, 18, 0}, 38, atan2f(v.x, v.z));
      if (flat(p, S.cam.camera().eye) > 215 && (!S.r->gfx->visible(p, 7) || flat(p, S.cam.camera().eye) > 330)) { const Stats k = stats; st = St::Fuera, stats = k; }
      break;
    }
    default: break;
  }
  if (!on()) return;
  apunta(dt), habla(dt);
  // Polvo bajo el rotor cuando esta bajo
  if ((polvoT_ -= dt) <= 0) {
    polvoT_ = .16f;
    GroundHit g;
    if (S.effects && flat(p, S.cam.camera().eye) < 80 && S.col.ground(p.x, p.z, p.y, g) && p.y - g.y < 17) {
      const float a = rng_.r(0, 2 * PI), r = rng_.r(3.5f, 8);
      c_->fx.puff({p.x + sinF(a) * r, g.y + .4f, p.z + cosF(a) * r}, .8f);
    }
  }
  const V3 ojo = S.cam.camera().eye;
  percibido = fmaxf(0, percibido - dt);
  if (S.inside() < 0 && (flat(p, ojo) < 150 || (flat(p, ojo) < 260 && S.r->gfx->visible(p, 5) && S.col.ray(ojo, p) > .97f))) percibido = 1.6f;   // se le oye antes de verlo
}

// ---- Dibujo --------------------------------------------------------------------------------------------
// La mancha de luz se encoge cuando la camara esta dentro: a ras de suelo llenaria la pantalla de puntos sumados unos sobre otros (15 ms), y a esa
// distancia lo que se nota es la luz sobre la gente, que no cuesta nada
void Helicoptero::alumbra(WorldView& w, Gfx& g, bool repetido) const {
  if (!on() || !faro() || repetido) return;
  const float d = len(haz - w.eye());
  if (d > 150) return;
  w.lampara(haz + V3{0, 2.2f, 0});
  if (!g.visible(haz, 5)) return;
  w.lightPool(g, haz + V3{0, .05f, 0}, {0, 1, 0}, clampf(d * .42f, 1.3f, 5.4f));
  if (d > 14) w.halo(haz + V3{0, .6f, 0}, 6.5f, .30f * luz_, HC_WHITE);
}
void Helicoptero::draw(WorldView& w, Gfx& g, People& q) const {
  if (!on()) return;
  const V3 e = w.eye();
  const float d = len(p - e);
  const M4 M = marco();
  const float t = s_->time;
  if (g.visible(p, 7)) {
    const ObjSet* o = w.set("heli");
    if (!o) return;
    g.draw(o->pick(d / w.lod()), M);
    // Rotores: palas cuando se distinguen y, siempre, el velo que dejan
    const M4 R = M * translate({0, kHeli.rotorY, kHeli.rotorZ}) * rotY(giro);
    w.object(g, *w.set("heli_rotor"), R);
    if (d < 120) g.draw(*w.set("heli_disco")->lod[0], M * translate({0, kHeli.rotorY + .03f, kHeli.rotorZ}));
    if (d < 90) g.draw(*w.set("heli_cola")->lod[0], M * translate({kHeli.colaX, kHeli.colaY, kHeli.colaZ}) * rotX(giro * 3.1f));
    const bool cerca = &o->pick(d / w.lod()) == o->lod[0];   // con el modelo completo: puertas, faro y gente dentro
    if (cerca) {
      const Mesh& D = *w.set("heli_puerta")->lod[0];
      const float zc = (kHeli.puertaZ0 + kHeli.puertaZ1) / 2, k = smooth(0, 1, puerta), z = zc - 1.36f * smooth(.12f, 1, k), x = .13f * smooth(0, .25f, k);
      g.draw(D, M * translate({x, 0, z})), g.draw(D, M * translate({-x, 0, z}) * rotY(PI));
      const V3 l = M.point({kHeli.faroX, kHeli.faroY, kHeli.faroZ}), f = norm(haz - l);
      g.draw(*w.set("heli_faro")->lod[0], translate(l) * rotY(atan2f(f.x, f.z)) * rotX(-asinf(clampf(f.y, -1, 1))));
    }
    if (d < 46) {                                  // quien pilota, y los que esperan su turno en el banco
      const float s = kHeli.suelo;
      const M4 a = M * translate({.42f, s + .42f, 1.18f});
      q.draw(g, w, officerLook(61 + (uint32_t)n_, false), seated(t, 0, true, -.42f), a, 0, false);
      for (int i = 0; i < std::min(plazas, 2) && puerta > .05f; ++i) {
        const M4 b = M * translate({i ? .45f : -.45f, s + .42f, kHeli.puertaZ0 + .28f});
        q.draw(g, w, officerLook(90 + (uint32_t)(i + n_ * 2), true), seated(t + (float)i, 0, false, -.42f), b, 0, false);
      }
    }
  }
  // Cuerdas: de la puerta al suelo, con una curva suave; tensa por encima de quien baja
  if (const ObjSet* o = w.set("heli_cuerda"); o && d < 110)
    for (int k = 0; k < 2; ++k) {
      const Cuerda& c = cuerda[k];
      if (c.larga < .2f) continue;
      const V3 a = M.point({(k ? 1.f : -1.f) * kHeli.cuerdaX, kHeli.cuerdaY, kHeli.cuerdaZ});
      constexpr int kTrozos = 6;
      V3 x = a;
      for (int i = 1; i <= kTrozos; ++i) {
        const float u = (float)i / kTrozos, y = c.larga * u, libre = c.ped >= 0 ? fmaxf(0, y - c.y - .4f) : y;
        const V3 z{a.x + .035f * libre * sinF(t * 1.6f + u * 2.4f + (float)k), a.y - y, a.z + .030f * libre * sinF(t * 1.2f + u * 2 + (float)k * 2)};
        const V3 dz = z - x;
        const float l = len(dz);
        const V3 n = dz * (-1 / fmaxf(l, .01f));  // eje Y del trozo, hacia arriba
        const V3 r = norm(cross(n, V3{0, .05f, 1})), f = cross(r, n);
        const float w = clampf(d * .045f, 1, 4);    // de lejos, mas gruesa: si no, entre dos puntos de la imagen desaparece
        M4 m;
        m.m[0] = r.x * w, m.m[1] = r.y * w, m.m[2] = r.z * w, m.m[4] = n.x * l, m.m[5] = n.y * l, m.m[6] = n.z * l, m.m[8] = f.x * w, m.m[9] = f.y * w, m.m[10] = f.z * w;
        m.m[12] = x.x, m.m[13] = x.y, m.m[14] = x.z;
        if (g.visible((x + z) * .5f, l)) g.draw(*o->lod[0], m);
        x = z;
      }
    }
  // Luces: rojo y azul alternos bajo la cabina, destello blanco en la cola y las de posicion
  const float noche = w.night(), brillo = .45f + .55f * noche, f = fmodf(t * 2.1f + (float)n_ * .3f, 1);
  const bool a = fmodf(f * 4, 1) < .55f;
  if (f < .5f ? a : false) w.halo(M.point({-.75f, -.95f, .55f}), 3.0f, brillo, HC_RED);
  if (f >= .5f ? a : false) w.halo(M.point({.75f, -.95f, .55f}), 3.2f, brillo, HC_BLUE);
  if (fmodf(t, 1.15f) < .07f) w.halo(M.point({0, 2.0f, -5.6f}), 3.6f, .9f, HC_WHITE);
  w.halo(M.point({-1.02f, .98f, -4.75f}), .8f, .6f * brillo, HC_RED), w.halo(M.point({1.02f, .98f, -4.75f}), .8f, .6f * brillo, HC_GREEN);
  if (faro()) {
    const V3 l = M.point({kHeli.faroX, kHeli.faroY, kHeli.faroZ}), u = haz - l;
    w.halo(l, 2.6f, luz_, HC_WHITE);
    const float L = len(u);
    for (int i = 1; i <= 7; ++i) {                 // el haz: velos que se ensanchan y se apagan
      const float k = (float)i / 8, z = 1.0f + k * fminf(L * .16f, 7);
      if (len(l + u * k - e) < z * 2.6f) continue;   // pegado a la camara no se ve: solo cuesta
      w.halo(l + u * k, z, luz_ * (.24f - .17f * k), HC_WHITE);
    }
  }
  // Sombra en el suelo, solo cuando esta bajo
  GroundHit h;
  if (noche < .6f && d < 90 && s_->col.ground(p.x, p.z, p.y, h) && p.y - h.y < 30) if (const ObjSet* o = w.set("sh_heli")) w.shadow(g, *o, {p.x, h.y, p.z}, h.n, yaw);
}
}  // namespace gp4
