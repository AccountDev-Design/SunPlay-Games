#include "game/hvde/npc_bridge.h"
#include "game/opt/sonda.h"
#include "game/session.h"
#include "game/vehicles/boarding.h"
#include <algorithm>
namespace gp4 {
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
const Accidentado* Accidentes::jugador() const { for (int i = 0; i < kMax; ++i) if (cuerpo[i].on && dueno[i] == kPlayer) return &cuerpo[i]; return nullptr; }
void Accidentes::clear() {
  for (int i = 0; i < kMax; ++i) cuerpo[i].on = false, dueno[i] = -1, contacto_[i] = 0;
  salud.clear(), aviso = Aviso{}, ultimoGolpe = 0, stats.activos = 0;
  Accidentado::ultimo = Vuelo::Count;             // el banco de pruebas tiene que salir siempre igual
}
int Accidentes::libre(bool jugador) {
  int n = 0;
  for (int i = 0; i < kMax; ++i) n += cuerpo[i].on && dueno[i] != kPlayer;
  if (jugador || n < kMax - 1) for (int i = 0; i < kMax; ++i) if (!cuerpo[i].on) return i;
  int b = -1;                                     // no queda: cede el que lleve mas rato quieto en el suelo
  for (int i = 0; i < kMax; ++i) if (cuerpo[i].on && dueno[i] != kPlayer && cuerpo[i].st == CharState::Downed && (b < 0 || cuerpo[i].t > cuerpo[b].t)) b = i;
  if (b >= 0) suelta(b);
  return b;
}
void Accidentes::suelta(int i) {
  Accidentado& a = cuerpo[i];
  if (dueno[i] >= 0) {
    Ped& p = s_->crowd.ped[dueno[i]];
    if (p.on && p.caido == i) {                   // sigue en el suelo con la caida de siempre, desde la postura en la que esta
      p.caido = -1, p.v = a.cuerpo.velocidad() * .8f, p.v.y = 0, p.p = a.p, p.yaw = a.yaw;
      p.body.cur = apoyada(a.j, a.m, a.p, a.yaw, a.cuerpo.talla()), p.body.restart(Anim::Fall), p.body.settle();
      p.t = fminf(p.t, 2);
    }
  }
  a.on = false, dueno[i] = -1;
}
float Accidentes::exige(const Vehicle& c, V3 l, int asiento) const {
  if (c.kind == CarKind::Moto) return len(l) / umbral.moto;
  const bool hueco = c.roto & (R_PUERTA << (asiento & 1)) || c.door[asiento & 1] > .5f;
  const float k = (c.kind == CarKind::Bus || c.kind == CarKind::Truck ? umbral.pesado : 1) * (c.volcado() ? .85f : 1);   // dando vueltas, el asiento sujeta menos
  const float f = l.z > 0 ? umbral.frente * (c.cristales & 1 ? .85f : 1) : umbral.detras, s = umbral.costado * (hueco && (l.x > 0) == !(asiento & 1) ? umbral.hueco : 1), u = umbral.arriba;
  return sqrtf((l.z / f) * (l.z / f) + (l.x / s) * (l.x / s) + (l.y / u) * (l.y / u)) / k;
}
void Accidentes::quita(int quien, float d) {
  if (d <= 0) return;
  if (quien == kPlayer) {
    Player& P = s_->player;
    P.health = fmaxf(5, P.health - d), ultimoGolpe += d;
  } else if (quien >= 0 && quien < Crowd::kMax) {
    Ped& p = s_->crowd.ped[quien];
    p.hp = fmaxf(-20, p.hp - d * .6f);            // un vecino tiene 60
  }
}
void Accidentes::ocupantes(float dt) {
  Session& S = *s_;
  aviso = Aviso{}, ultimoGolpe = 0;
  salud.update(dt);
  const int pc = S.player.car();
  for (int i = 0; i < Vehicles::kMax; ++i) {
    Vehicle& c = S.cars[i];
    const float tiron = c.tiron;
    c.tiron = 0;
    if (c.mode == CarMode::None) continue;
    if (c.aturdido > 0 && (c.aturdido -= dt) <= 0) c.aturdido = 0, c.vida = (uint8_t)std::max<int>(c.vida, 35);   // vuelve en si
    if (c.libre && c.nivel == Nivel::Dormida) c.quieta += dt;
    if (c.volcado() && c.quieta > 2 && c.driver && i != pc && c.aturdido <= 0) {   // ha quedado volcado y no se ha soltado: sale por el lado de arriba
      if (c.mission || c.kind == CarKind::Bus || c.kind == CarKind::Moto) { S.cars.enderezar(i); continue; }   // a los de la historia no los puede parar un vuelco
      const V3 s = columna(c.frame(), 0), fuera = fabsf(s.y) > .4f ? s * (s.y > 0 ? 1.f : -1.f) : s;
      c.suceso = S.cars.nuevoSuceso(c);
      if (expulsa(i, 0, fuera * 2.6f, fuera * 2.6f, .3f) && c.mate) expulsa(i, 1, fuera * 2.9f, fuera * 2.9f, .3f);
      continue;
    }
    if (tiron < 2.4f || c.mode == CarMode::Parked || c.sucesoT <= 0) continue;   // sin un choque de por medio no hay accidente: una frenada solo lo vence
    const V3 l = alReves(c.frame(), c.tironD);
    const bool mio = i == pc && S.player.driving();
    Gravedad g;
    const float dano = salud.ocupante(l, c.kind, &g);
    if (mio) quita(kPlayer, salud.cobra(kPlayer, c.suceso, HealthDamage::Cabina, dano * S.cars.harm * S.cars.ease, g));
    for (int k = 0; k < 2; ++k) {
      uint8_t &vida = k ? c.vidaCopiloto : c.vida, dentro = k ? c.mate : c.driver;
      if (!dentro || (mio && !k)) continue;
      const float d = salud.cobra(1000 + i * 2 + k, c.suceso, HealthDamage::Cabina, dano, g);
      vida = (uint8_t)clampf((float)vida - d, 0, 100);
      if (!k && vida <= 0 && c.aturdido <= 0) c.aturdido = 9;
    }
    // Quien sale despedido. A los de la historia y a los autobuses, el asiento siempre los sujeta
    const float e = exige(c, l, 0);
    if (e < 1) continue;
    if (mio) { expulsa(i, 0, c.tironD, c.tironV, e); continue; }
    if (c.mission || c.kind == CarKind::Bus || i == pc) continue;
    const V3 rel = c.tironD, abs = c.tironV;
    if (c.mate && exige(c, l, 1) >= 1.15f) expulsa(i, 1, rel, abs, e / 1.15f);
    if (c.driver) expulsa(i, 0, rel, abs, e);
  }
}
bool Accidentes::expulsa(int coche, int asiento, V3 rel, V3 abs, float fuerza) {
  Session& S = *s_;
  Vehicle& c = S.cars[coche];
  const bool jug = !asiento && coche == S.player.car() && S.player.driving(), moto = c.kind == CarKind::Moto;
  const int h = libre(jug);
  if (h < 0) { ++stats.sinSitio; return false; }
  const M4 F = c.frame();
  M4 as;
  S.cars.seat(coche, &as, asiento);
  // Por donde sale: por el hueco que tiene mas de cara
  static const V3 Hueco[4] = {{0, .42f, .91f}, {1, .14f, 0}, {-1, .14f, 0}, {0, .35f, -.94f}};
  const V3 l = alReves(F, rel);
  const float r = fmaxf(len(l), .1f);
  int por = 0;
  for (int k = 1; k < 4; ++k) if (dot(l, Hueco[k]) > dot(l, Hueco[por])) por = k;
  const int puerta = (por == 1 || por == 2) ? por - 1 + (asiento >= 2 ? 2 : 0) : -1;
  const bool abierto = moto || (por == 0 && c.cristales >= 2) || (puerta >= 0 && (c.roto >> puerta & 1 || c.door[puerta] > .5f));
  const float cuesta = moto ? 1.f : umbral.cristal * (abierto ? .35f : 1), sale = sqrtf(fmaxf(r * r - cuesta * cuesta, r * r * .2f));
  const V3 d = F.dir(norm(l * (1 / r) + (moto ? V3{0, .22f, 0} : Hueco[por] * .45f)));   // el marco lo desvia hacia fuera
  Salida s;
  s.v = abs - rel + d * sale, s.dir = d, s.fuerza = fuerza, s.coche = coche, s.retiene = sale * (moto ? .55f : 1), s.suceso = c.suceso;
  s.semilla = vi::hash(c.suceso * 97u + (uint32_t)coche, (uint32_t)asiento + (uint32_t)(S.time * 30));
  int quien = kPlayer;
  Joints j;
  float talla;
  if (jug) {
    j = sacudido(S.player.body.cur, l, false), talla = S.player.look.height;
    S.player.lanzado(h);
  } else {
    const uint8_t placa = asiento ? c.mate : c.driver;
    const Look look = !asiento ? S.driverLook(coche) : c.police ? officerLook(placa, c.police > 1) : randomLook(placa * 613u);
    const int who = asiento ? -1 : S.traffic.folkOf(coche);
    j = sacudido(moto ? jointsMoto(c.lean) : seated(S.time + placa, asiento ? 0 : c.steer, !asiento, cabinFloor(c.kind)), l, false), talla = look.height;
    const int k = S.crowd.agent(c.police ? c.police > 1 ? Role::Special : Role::Police : Role::Civil, look, as.pos(), c.yaw);
    if (k < 0) { ++stats.sinSitio; return false; }
    if (!asiento) {
      S.traffic.detach(coche);
      if (c.mode == CarMode::Rail) c.mode = CarMode::Loose;
      c.throttle = 0, c.horn = false, c.brake = .1f, c.who = -1;
    }
    Ped& p = S.crowd.ped[k];
    p.hp *= (float)(asiento ? c.vidaCopiloto : c.vida) / 100;
    p.badge = placa, p.body.style = styleOf(look, false), p.st = PedDo::Down, p.t = 0, p.caido = (int8_t)h, p.body.set(Anim::Fall);
    if (who >= 0 && S.crowd.folk.memo[who].slot < 0) p.folk = (int16_t)who, S.crowd.folk.memo[who].slot = (int16_t)k;
    (asiento ? c.mate : c.driver) = 0;
    if (c.police) S.crime.police.thrown(coche, asiento, k);
    quien = k;
  }
  // El cuerpo ya no va donde el dibujo lo pinta agrandado: `lanza` recibe la talla aparte
  cuerpo[h].lanza(j, as, talla, s), dueno[h] = (int16_t)quien, contacto_[h] = 0;
  if (!moto && !abierto) {
    if (puerta >= 0 && catalogue.doors(c.kind).front()) c.setDoor(puerta, 1);   // la puerta cede
    else S.cars.rompeCristal(c, F.point(Hueco[por] * 1.2f), 2);
    S.cars.impactos.add({Golpe::Cristal, Materia::Cristal, (uint8_t)c.kind.k, (int16_t)coche, -1, as.pos() + d, d, r, c.suceso});
  }
  aviso.salida = true, aviso.hueco = h, aviso.jugador = jug, aviso.fuerza = fuerza;
  ++stats.expulsados, ++(jug ? stats.jugador : stats.vecinos);
  return true;
}
bool Accidentes::atropella(int i, int coche) {
  Session& S = *s_;
  Ped& p = S.crowd.ped[i];
  if (p.caido >= 0) return true;
  if (flat(p.p, S.cam.camera().eye) > 70) return false;   // lejos: la caida sencilla
  const int h = libre(false);
  if (h < 0) return ++stats.sinSitio, false;
  Vehicle& c = S.cars[coche];
  Salida s;
  s.v = p.v * .6f, s.dir = norm(V3{c.v.x, 0, c.v.z} + V3{1e-3f, 0, 0}), s.fuerza = clampf(len(c.v) / 11, .4f, 2), s.suceso = S.cars.nuevoSuceso(c);
  s.semilla = p.id * 131u + (uint32_t)(S.time * 30);
  cuerpo[h].lanza(p.body.cur, translate(p.p) * rotY(p.yaw), p.look.height, s), dueno[h] = (int16_t)i, contacto_[h] = 0;
  p.caido = (int8_t)h;
  const float m = carTune(c.kind).mass;
  c.v = c.v * (m / (m + 77));
  ++stats.atropellos;
  return true;
}
void Accidentes::acaba(int i) {
  Accidentado& a = cuerpo[i];
  Session& S = *s_;
  ++stats.levantados;
  if (dueno[i] == kPlayer) S.player.alzado(a.p, a.yaw, a.pie);
  else {
    Ped& p = S.crowd.ped[dueno[i]];
    p.p = a.p, p.yaw = a.yaw, p.v = {}, p.caido = -1;
    p.body.cur = a.pie, p.body.restart(Anim::Idle), p.body.settle();
    S.crowd.alzado(dueno[i]);
  }
  a.on = false, dueno[i] = -1;
}
void Accidentes::update(float dt) {
  Sonda::Tramo tramo(Tr::Cuerpos);
  Session& S = *s_;
  Player& P = S.player;
  if (P.state == PState::Down && P.caido < 0 && P.pideCaer && !S.col.room.d) {   // lo han tirado estando a pie
    const int h = libre(true);
    if (h >= 0) {
      Salida s;
      s.v = P.v * .7f + V3{0, 1.6f, 0}, s.dir = norm(P.v + V3{1e-3f, 0, 0}), s.fuerza = clampf(len(P.v) / 9, .3f, 2), s.semilla = (uint32_t)(S.time * 60) + 5, s.suceso = S.cars.nuevoSuceso();
      cuerpo[h].lanza(P.body.cur, translate(P.p) * rotY(P.yawCaida), P.look.height, s), dueno[h] = kPlayer, contacto_[h] = 0, P.caido = (int8_t)h;
    }
  }
  P.pideCaer = false;
  // Los mas cercanos a la camara, con todo el calculo
  const V3 eye = S.cam.camera().eye;
  struct { float d; int i; } fila[kMax];
  int n = 0;
  for (int i = 0; i < kMax; ++i) {
    if (!cuerpo[i].on) continue;
    const bool vale = dueno[i] == kPlayer ? P.state == PState::Down && P.caido == i : dueno[i] >= 0 && S.crowd.ped[dueno[i]].on && S.crowd.ped[dueno[i]].caido == i && S.crowd.ped[dueno[i]].st == PedDo::Down;
    if (!vale) { cuerpo[i].on = false, dueno[i] = -1; continue; }   // lo han llevado a otro sitio
    const float d = dueno[i] == kPlayer ? -1.f : flat(cuerpo[i].p, eye);
    int k = n++;
    while (k > 0 && fila[k - 1].d > d) fila[k] = fila[k - 1], --k;
    fila[k] = {d, i};
  }
  stats.activos = n;
  Cuerpo::Contexto c{&S.col, &S.cars, -1};
  for (int k = 0; k < n; ++k) {
    const int i = fila[k].i;
    Accidentado& a = cuerpo[i];
    const int quien = dueno[i];
    if (fila[k].d > 95) { suelta(i); continue; }
    a.simple = a.cuerpo.simple = fila[k].d > 34 || k >= cerca;
    const CharState was = a.st;
    a.update(dt, c);
    contacto_[i] = fmaxf(0, contacto_[i] - dt);
    const Cuerpo::Toque& q = a.cuerpo.toque;
    if (q.v > 1.5f) {
      const V3 v = a.cuerpo.velocidad(), t = v - q.n * dot(v, q.n);
      const HealthDamage::Fase f = q.coche >= 0 ? HealthDamage::Aire : a.haCaido() || a.cuerpo.apoya ? HealthDamage::Suelo : HealthDamage::Aire;
      Gravedad g;
      const float dano = salud.cuerpo(q.v, len(t), q.mat, q.masa == M_CABEZA, &g) * (quien == kPlayer ? S.cars.harm * S.cars.ease : 1);
      const float d = salud.cobra(quien, a.suceso, f, dano, g);
      quita(quien, d);
      if (contacto_[i] <= 0) S.cars.impactos.add({Golpe::Cuerpo, q.mat, 0, (int16_t)i, -1, q.at, q.n, q.v, a.suceso}), contacto_[i] = .16f;
    }
    if (was < CharState::GroundContact && a.st == CharState::GroundContact) {
      aviso.suelo = true, aviso.jugador |= quien == kPlayer;
      if (aviso.hueco < 0) aviso.hueco = i;
    }
    if (was != CharState::Downed && a.st == CharState::Downed) {   // cuanto tarda depende de como ha quedado
      const float mal = quien == kPlayer ? 100 - P.health : 100 * (1 - clampf(S.crowd.ped[quien].hp / 60, 0, 1));
      a.reposo = quien != kPlayer && S.crowd.ped[quien].hp <= 0 ? 13 : .9f + mal * .014f;   // aturdido: el rato de siempre
    }
    if (quien == kPlayer) P.p = a.p, P.yaw = a.yaw, P.v = a.cuerpo.velocidad();
    else {
      Ped& p = S.crowd.ped[quien];
      p.p = a.p, p.yaw = a.yaw, p.v = a.haCaido() ? V3{} : a.cuerpo.velocidad();
      if (p.role == Role::Civil && a.st == CharState::Downed && S.col.water(a.p.x, a.p.z, a.p.y)) { a.on = false, dueno[i] = -1, S.crowd.drop(p); continue; }
    }
    if (a.acabado()) acaba(i);
  }
}
}  // namespace gp4
