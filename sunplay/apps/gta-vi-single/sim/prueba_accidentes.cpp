// Accidentes (game/hvde): los 16 escenarios de principio a fin, con el juego entero en marcha, y lo que nunca debe pasar.
//   prueba_accidentes CARPETA [parte] [CAPTURAS]
#include "bot.h"
#include "consola.h"
#include "game/vehicles/goma.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0, double d = 0) {
  char s[220];
  snprintf(s, sizeof s, f, a, b, c, d);
  printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static const V3 kPista{830, 3, 3640};               // la del aeropuerto: el unico llano grande, y sin trafico
static const float kDt = 1 / 30.f;
struct Mesa {                                       // la partida, vaciada y lista para chocar
  Consola& C;
  Game& G;
  Session& s;
  Vehicles& V;
  explicit Mesa(Consola& c) : C(c), G(c.g), s(*c.g.s), V(c.g.s->cars) {}
  void limpia(V3 at = kPista, float yaw = PI / 2) {
    if (!G.playing) G.newGame();
    G.mis->abort(""), G.mis->giveUp(), G.mis->reset();
    s.traffic01 = s.people01 = 0;
    s.start(at, yaw, 12, 5), C.settle(), G.go(Screen::Play);
    V.clear(), s.crowd.clear(), s.accidentes.clear(), G.golpes.clear();
    s.weather.setSky(Sky::Clear, 6000), s.weather.snap(), s.player.health = 100;
    V.cuenta = {}, s.accidentes.stats = {}, s.accidentes.salud.stats = {}, s.cine.stats = {};
  }
  int coche(CarKind k, float x, float z, float yaw, float v, bool conductor = false) {
    const int i = V.spawn(k, 1, kPista + V3{x, 0, z}, yaw, CarMode::Loose);
    if (conductor) V[i].driver = 7;
    lanza(i, v);
    return i;
  }
  void lanza(int i, float v) { V[i].v = V[i].fwd() * v, V[i].conoce = false, V[i].still = 0, V[i].nivel = Nivel::Simple; for (Rueda& r : V[i].rueda) r.v = v; }
  void conduce(int i) { s.player.state = PState::Drive, s.player.car_ = i, V[i].mode = CarMode::Player, V[i].driver = 0, s.cam.reset(s.player.target()); }
  void solo(int n, float dt = kDt) { for (int f = 0; f < n; ++f) V.step(dt, kPista, 1); }   // solo los vehiculos
};
static float up(const Vehicle& c) { return columna(c.frame(), 1).y; }
static bool sano(const Vehicle& c) { return std::isfinite(c.p.x + c.p.y + c.p.z + c.v.x + c.vy + c.v.z + c.q.w + c.w.x + c.w.y + c.w.z) && len(c.v) < 80 && fabsf(c.vy) < 40; }
// Lo mas hondo que se mete la carroceria en el suelo
static float hondo(Mesa& M, const Vehicle& c) {
  V3 k[12];
  const int n = Vehicles::casco(c.kind, k);
  const M4 F = c.frame();
  float d = 0;
  for (int i = 0; i < n; ++i) { const V3 p = F.point(k[i]); GroundHit g; if (M.s.col.ground(p.x, p.z, c.centro().y + .5f, g)) d = fmaxf(d, g.y - p.y); }
  return d;
}
// ---- 1 a 6: choques ------------------------------------------------------------------------------------------------------------
static void choques(Mesa& M) {
  puts("1-6. Colisiones");
  M.limpia();
  Vehicles& V = M.V;
  struct R { float dv[2] = {}, tiron[2] = {}, hondo = 0, chapa = 0; int vuelcos = 0; bool bien = true; uint16_t suceso[2] = {}; };
  auto choca = [&](CarKind a, CarKind b, float va, float vb, float yb, float dz, int n = 90) {
    V.clear(), V.cuenta = {};
    const float hueco = (Vehicles::dims(a).length + (yb == 0 ? Vehicles::dims(b).width : Vehicles::dims(b).length)) * .5f + .6f;
    const int i = M.coche(a, -hueco, 0, PI / 2, va), j = M.coche(b, 0, dz, yb, vb);
    R r;
    for (int f = 0; f < n; ++f) {
      const V3 v0 = V.solido(V[i]).v, w0 = V.solido(V[j]).v;
      V[i].tiron = V[j].tiron = 0;
      V.step(kDt, kPista, 1);
      r.dv[0] = fmaxf(r.dv[0], len(V.solido(V[i]).v - v0)), r.dv[1] = fmaxf(r.dv[1], len(V.solido(V[j]).v - w0));
      r.tiron[0] = fmaxf(r.tiron[0], V[i].tiron), r.tiron[1] = fmaxf(r.tiron[1], V[j].tiron);
      r.bien &= sano(V[i]) && sano(V[j]), r.hondo = fmaxf(r.hondo, fmaxf(hondo(M, V[i]), hondo(M, V[j])));
    }
    r.vuelcos = (int)V.cuenta.vuelcos;
    for (int q = 0; q < 4; ++q) r.chapa = fmaxf(r.chapa, fmaxf(V[i].chapa[q], V[j].chapa[q]));
    return r;
  };
  const R leve = choca(CarKind::Sedan, CarKind::Sedan, 5, 0, PI / 2, 0), medio = choca(CarKind::Sedan, CarKind::Sedan, 9, 6, -PI / 2, .2f), grave = choca(CarKind::Sedan, CarKind::Sedan, 19, 19, -PI / 2, .2f);
  check(leve.bien && leve.dv[1] < 4.5f && leve.chapa < .15f && !leve.vuelcos, "1. leve: se empujan y casi no se marcan", "cambio %.1f m/s, chapa %.2f", leve.dv[1], leve.chapa);
  check(medio.bien && medio.dv[0] > leve.dv[0] * 1.6f && medio.chapa > .3f && !medio.vuelcos, "2. moderada: mas cambio de velocidad y chapa hundida", "%.1f m/s, chapa %.2f", medio.dv[0], medio.chapa);
  check(grave.bien && grave.dv[0] > medio.dv[0] * 1.5f && grave.chapa > .7f && !grave.vuelcos, "3. frontal grave: a 137 km/h entre los dos, sin volcar", "%.1f m/s, chapa %.2f", grave.dv[0], grave.chapa);
  const R lado = choca(CarKind::Suv, CarKind::Sedan, 15, 0, 0, 0), detras = choca(CarKind::Sedan, CarKind::Sedan, 18, 5, PI / 2, 0);
  check(lado.bien && lado.dv[1] > 5 && lado.dv[1] > lado.dv[0], "4. lateral: el embestido, que pesa menos, se lleva la peor parte", "%.1f y %.1f m/s", lado.dv[0], lado.dv[1]);
  check(detras.bien && detras.dv[1] > 4 && !detras.vuelcos, "5. trasera: el de delante sale empujado", "%.1f m/s", detras.dv[1]);
  // La masa y la velocidad relativa mandan
  const R pesado = choca(CarKind::Truck, CarKind::Hatch, 12, 0, PI / 2, 0);
  check(pesado.dv[1] > pesado.dv[0] * 2.5f, "   la masa cuenta: camion contra compacto", "%.1f frente a %.1f m/s", pesado.dv[0], pesado.dv[1]);
  // Fuera del plano, lo que gana uno lo pierde el otro: el impulso horizontal del conjunto se conserva aunque se levanten
  float peor = 0, gana = 0;
  int libres = 0;
  for (int k = 0; k < 11; ++k) for (int q = 0; q < 3; ++q) {
    V.clear();
    const int i = M.coche((CarKind)k, 0, .3f, PI / 2, 17), j = M.coche(CarKind::Sedan, (Vehicles::dims((CarKind)k).length + (q == 1 ? 1.8f : Vehicles::dims(CarKind::Sedan).length)) * .5f - .1f, 0, q == 1 ? 0 : q ? PI / 2 : -PI / 2, q == 1 ? 0 : q ? 3 : 15);
    const float ma = carTune(V[i].kind).mass, mb = carTune(V[j].kind).mass;
    auto P = [&] { V3 p = V.solido(V[i]).v * ma + V.solido(V[j]).v * mb; return p.y = 0, p; };
    auto E = [&] { return V.solido(V[i]).energia() * ma + V.solido(V[j]).energia() * mb; };
    const V3 p0 = P();
    const float e0 = E();
    V.nhits = 0, V.collide(i, j), libres += V[i].libre + V[j].libre;
    peor = fmaxf(peor, len(P() - p0) / (mb * 17)), gana = fmaxf(gana, E() / e0 - 1);
  }
  check(peor < .01f && gana < .001f && libres > 40, "   se conserva el impulso y nunca aparece energia", "error %.2f %%, energia %+.1f %%, %.0f despegues", peor * 100, gana * 100, libres);
  // 6. Obstaculos de verdad, en la calle: farolas, edificios y muros
  M.limpia({2324, 30, 1560}, 0);
  int tries = 0, malos = 0, toca = 0, tumbados = 0;
  float mete = 0;
  Rng r(12);
  for (int i = 0; i < 70; ++i) {
    V.clear();
    const V3 q = M.s.player.p + V3{r.r(-60, 60), 0, r.r(-60, 60)};
    V3 x = q;
    if (!V.clearSpot(q, 4) || M.s.col.push(x, 1.5f, 1.5f)) continue;
    const int c = V.spawn((CarKind)r.i(12), 1, q, r.r(-PI, PI), CarMode::Loose);
    M.lanza(c, r.r(14, 34)), ++tries;
    V3 was = V[c].centro();
    bool hit = false;
    for (int f = 0; f < 90; ++f) {
      V[c].health = 100, V.step(kDt, V[c].p, 1);
      for (int k = 0; k < V.impactos.n; ++k) hit |= V.impactos.q[k].que == Golpe::Muro;
      const V3 now = V[c].centro();
      if (!sano(V[c]) || (len(now - was) > .05f && M.s.col.ray(was, now) < .98f)) { ++malos; break; }
      mete = fmaxf(mete, hondo(M, V[c])), was = now;
    }
    toca += hit, tumbados += V[c].volcado();
  }
  check(malos == 0 && toca > 15, "6. contra obstaculos de la ciudad: nadie los atraviesa", "%.0f lanzamientos, %.0f golpes, %.0f fallos", tries, toca, malos);
  check(fmaxf(mete, fmaxf(grave.hondo, lado.hondo)) < .22f, "   ni se hunden en el suelo", "%.0f cm como mucho; %.0f volcados", mete * 100, tumbados);
}
// ---- 7 a 9: aire, aterrizaje y vuelco ------------------------------------------------------------------------------------------
static void vuelos(Mesa& M) {
  puts("7-9. Aire, aterrizaje y vuelco");
  M.limpia();
  Vehicles& V = M.V;
  const float y0 = V[M.coche(CarKind::Sedan, 0, 0, 0, 0)].p.y;
  bool cae = true, posa = true, gira = true;
  float g = 0, bota = 0, salto = 0, mete = 0;
  for (int k = 0; k < 12; ++k) {
    V.clear();
    const int i = M.coche((CarKind)k, -20, 0, PI / 2, 16);
    Vehicle& c = V[i];
    if (k == 11) c.driver = 1;                      // la moto, con quien la lleve
    c.p.y += 3, c.air = true, V.despegar(c), c.w = c.side() * .25f, c.vy = 1.5f;
    const float v0 = c.vy, vx = c.v.x, w0 = len(c.w);
    float t = 0, vista = c.p.y;
    M.solo(1);                                      // el dibujo ya va interpolado
    V3 antes = c.visto();
    while (c.air && t < 3) {
      M.solo(1), t += kDt;
      if (fabsf(t - .5f) < .01f) g = fmaxf(g, fabsf((v0 - c.vy) / (t + kDt) - 9.8f)), cae &= fabsf(c.v.x - vx) < 1.2f, gira &= fabsf(len(c.w) - w0) < .05f;
      salto = fmaxf(salto, fabsf(len(c.visto() - antes) - len(V3{c.v.x, c.vy, c.v.z}) * kDt)), antes = c.visto();
    }
    (void)vista;
    float alto = 0;
    int f = 0;
    for (; f < 150 && (c.libre || f < 10); ++f) M.solo(1), alto = fmaxf(alto, f > 4 ? c.p.y - y0 : 0), mete = fmaxf(mete, hondo(M, c));
    posa &= !c.libre && up(c) > .99f && fabsf(c.p.y - y0) < .06f, bota = fmaxf(bota, alto);
  }
  check(cae && g < .6f && gira, "7. en el aire: cae con la gravedad y conserva avance y giro", "error %.2f m/s2, sin saltos de mas de %.0f cm", g, salto * 100);
  check(posa && V.cuenta.aterrizajes >= 11 && mete < .15f, "8. aterriza, bota y sigue sobre sus ruedas, las 12 clases", "bota %.0f cm, se hunde %.0f", bota * 100, mete * 100);
  // Mas alto, mas golpe
  float golpe[2];
  for (int q = 0; q < 2; ++q) {
    V.clear();
    Vehicle& c = V[M.coche(CarKind::Sedan, 0, 0, PI / 2, 10)];
    c.p.y += q ? 5 : 1.2f, c.air = true, V.despegar(c), golpe[q] = 0;
    for (int f = 0; f < 70; ++f) { M.solo(1); for (int k = 0; k < V.impactos.n; ++k) if (V.impactos.q[k].que == Golpe::Aterriza) golpe[q] = fmaxf(golpe[q], V.impactos.q[k].v); }
  }
  check(golpe[0] > 2 && golpe[1] > golpe[0] * 1.6f, "   caer de mas alto golpea mas", "%.1f y %.1f m/s", golpe[0], golpe[1]);
  // 9. Volcar: solo cuando la fisica lo pide
  V.clear(), V.cuenta = {};
  for (int k = 0; k < 11; ++k) for (float v : {8.f, 16.f, 24.f}) {      // resbalar de lado en llano no vuelca a nadie
    V.clear();
    Vehicle& c = V[M.coche((CarKind)k, -60, 0, 0, 0)];     // a lo largo de la pista: en el borde hay bordillo
    c.v = c.side() * v, M.solo(120);
  }
  const uint32_t llano = V.cuenta.vuelcos;
  Rng r(4);
  for (int k = 0; k < 40; ++k) {                      // conducir a lo loco, tampoco
    V.clear();
    Vehicle& c = V[M.coche((CarKind)(k % 11), -200, 0, PI / 2, r.r(8, 26))];
    for (int f = 0; f < 150; ++f) { if (f % 20 == 0) c.steer = r.r(-1, 1), c.throttle = r.r(-1, 1), c.handbrake = r.i(3) == 0; M.solo(1); }
  }
  check(llano == 0 && V.cuenta.vuelcos == 0, "9. en llano no vuelca nadie: ni resbalando de lado ni a volantazos", "%.0f y %.0f", llano, V.cuenta.vuelcos);
  M.limpia({2324, 30, 1560}, 0);
  float ss, la;
  const WorldData& w = *M.s.world;
  const int e = w.nearestEdge(M.s.player.p.x, M.s.player.p.z, 60, &ss, &la);
  V3 d;
  w.along(e, ss, 0, &d);
  int lento = 0, deprisa = 0;
  float brusco = 0;
  V.clear();                                          // la calle, vacia: aqui se prueba el bordillo, no lo que haya aparcado
  for (int k = 0; k < Fleet::kCars; ++k) if (V.fleet.car[k].st == Fleet::St::Parked || V.fleet.car[k].st == Fleet::St::Left) V.fleet.car[k].st = Fleet::St::Garage;
  for (int k : {2, 7, 9, 10}) for (int q = 0; q < 2; ++q) {     // de lado contra un bordillo: despacio aguanta, deprisa se tropieza
    V.clear(), V.cuenta = {};
    const int i = V.spawn((CarKind)k, 1, w.along(e, ss, -w.edge[e].hw * .2f), atan2f(d.x, d.z), CarMode::Loose);
    const V3 lat = w.along(e, ss, 1) - w.along(e, ss, 0);
    M.lanza(i, 0), V[i].v = V3{lat.x, 0, lat.z} * (q ? 15.f : 6.f);
    M4 was = V[i].frame();
    for (int f = 0; f < 150; ++f) {
      V.step(kDt, V[i].p, 1);
      const M4 now = V[i].frame();                  // nunca cambia de orientacion de golpe
      brusco = fmaxf(brusco, acosf(clampf((dot(columna(was, 0), columna(now, 0)) + dot(columna(was, 1), columna(now, 1)) + dot(columna(was, 2), columna(now, 2)) - 1) * .5f, -1, 1))), was = now;
    }
    (q ? deprisa : lento) += (int)(V.cuenta.vuelcos > 0);
  }
  check(lento == 0 && deprisa == 4, "   de lado contra un bordillo: a 22 km/h aguantan, a 54 vuelcan", "%.0f y %.0f de 4", lento, deprisa);
  check(brusco < .36f, "   girando siempre poco a poco: nunca cambia de postura de golpe", "%.0f grados por imagen como mucho", brusco * 57.3f);
  // Repetible: el mismo accidente sale igual dos veces
  V3 fin[2];
  M.limpia();
  for (V3& p : fin) { V.clear(), V.debe_ = 0; const int i = M.coche(CarKind::Truck, -9, .4f, PI / 2, 20), j = M.coche(CarKind::Sedan, 1.5f, 0, 0, 0); (void)i; M.solo(150), p = V[j].p; }
  check(len(fin[0] - fin[1]) < .001f, "   el mismo choque acaba igual dos veces: no hay azar");
  // Volcado: se puede poner en pie, empujando y sin saltos
  V.clear();
  const int i = M.coche(CarKind::Sedan, 0, 0, 0, 0);
  Vehicle& c = V[i];
  V.despegar(c), c.q = deMatriz(rotY(0) * rotZ(PI * .96f)), c.p.y += 1.9f;
  M.solo(110);
  const bool techo = c.volcado() && up(c) < -.5f, duerme = c.nivel == Nivel::Dormida;
  const bool empuja = V.enderezar(i);
  float paso = 0;
  V3 u = columna(c.frame(), 1);
  for (int f = 0; f < 150; ++f) { M.solo(1); const V3 n = columna(c.frame(), 1); paso = fmaxf(paso, len(n - u)), u = n; }
  check(techo && duerme && empuja && up(c) > .95f && !c.volcado() && paso < .35f, "   uno de techo se queda quieto, y empujandolo vuelve a sus ruedas poco a poco", "%.2f por imagen", paso);
}
// ---- 10 a 13 y 16: personas ----------------------------------------------------------------------------------------------------
struct Seguido { uint32_t estados = 0; float hondo = 0, alto = 0, salto = 0, reposo = 0; bool cuadra = true, flota = false; int imagenes = 0; Vuelo vuelo = Vuelo::Count; Alza alza = Alza::Count; V3 v0; };
// Avanza la partida siguiendo un cuerpo hasta que se levanta
static Seguido sigue(Mesa& M, int quien, int max = 700, const Input& in = {}) {
  Seguido r;
  V3 antes;
  bool hay = false;
  int quieto = 0;
  float vieja = 0;
  static const bool cuenta = getenv("CUENTA");
  for (int f = 0; f < max; ++f) {
    M.C.frame(in, false);
    const Accidentado* a = nullptr;
    for (int i = 0; i < Accidentes::kMax; ++i) if (M.s.accidentes.cuerpo[i].on && (quien == -99 ? M.s.accidentes.dueno[i] >= 0 : M.s.accidentes.dueno[i] == quien)) a = &M.s.accidentes.cuerpo[i];
    if (!a) { if (hay) break; continue; }
    if (!hay) r.v0 = a->cuerpo.velocidad();
    ++r.imagenes, r.estados |= a->pasado, r.cuadra &= a->cuerpo.cuadra();
    const V3 cadera = a->m.point({0, .945f, 0});
    GroundHit g;
    const float y = M.s.col.ground(cadera.x, cadera.z, cadera.y + .6f, g) ? cadera.y - g.y : 0;
    r.alto = fmaxf(r.alto, y);
    const float h0 = r.hondo, s0 = r.salto;
    r.hondo = fmaxf(r.hondo, a->cuerpo.hundido);
    if (a->haCaido()) {                            // y lo que se dibuja: ni manos, ni pies, ni rodillas, ni cabeza bajo el suelo
      const Pose p = solvePose(a->j);
      for (int b : {(int)B_HAND_L, (int)B_HAND_R, (int)B_FOOT_L, (int)B_FOOT_R, (int)B_HEAD, (int)B_SHIN_L, (int)B_SHIN_R}) { const V3 q = a->m.point(p.bone[b].point(rig::rest(b))); if (M.s.col.ground(q.x, q.z, q.y + .6f, g)) { if (cuenta && g.y - q.y > fmaxf(.08f, r.hondo)) printf("      hueso %d a %.2f\n", b, g.y - q.y); r.hondo = fmaxf(r.hondo, g.y - q.y); } }
    }
    if (a->st == CharState::Downed) { quieto = a->t > .3f && y > .42f ? quieto + 1 : 0, r.flota |= quieto > 20 && !a->cuerpo.apoya, r.reposo = fmaxf(r.reposo, a->t); }
    const float dt = kDt * M.s.cine.escala(), ahora = a->st < CharState::Recovery ? len(a->cuerpo.velocidad()) : 1.2f, v = fmaxf(ahora, vieja);
    vieja = ahora;
    if (hay) r.salto = fmaxf(r.salto, len(cadera - antes) - (v * 1.6f + 2.2f) * dt - .02f);   // la cadera se mueve lo que dice su velocidad
    if (cuenta && (r.hondo > fmaxf(h0, .08f) || r.salto > fmaxf(s0, .10f) || !a->cuerpo.cuadra())) printf("      %s t %.2f alza %d: hondo %.2f salto %.2f cuadra %d, cadera %.2f mueve %.2f\n", nombre(a->st), a->t, (int)a->alza, r.hondo, r.salto, a->cuerpo.cuadra(), y, a->cuerpo.mueve);
    if (cuenta && r.flota && f % 40 == 0) for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = M.V[i]; c.mode != CarMode::None) { const V3 l = alReves(c.frame(), a->cuerpo.centro() - c.p); printf("      colgado en %d (clase %d, postura %d, a %.1f m/s): %.2f %.2f %.2f\n", i, (int)c.kind.k, (int)c.postura, len(c.v), l.x, l.y, l.z); }
    if (a->st >= CharState::Airborne) r.vuelo = a->vuelo;
    if (a->st >= CharState::Recovery) r.alza = a->alza;
    antes = cadera, hay = true;
  }
  return r;
}
static constexpr uint32_t bit(CharState s) { return 1u << (int)s; }
static const uint32_t kCamino = bit(CharState::ImpactReaction) | bit(CharState::Ejection) | bit(CharState::GroundContact) | bit(CharState::Downed) | bit(CharState::Recovery) | bit(CharState::Standing);
static void personas(Mesa& M) {
  puts("10-13 y 16. Personas: expulsion, caida, dano y recuperacion");
  Session& s = M.s;
  Vehicles& V = M.V;
  // Por debajo del umbral nadie sale, pero se nota
  M.limpia();
  int a = M.coche(CarKind::Sedan, -9, 0, PI / 2, 11), b = M.coche(CarKind::Sedan, 9, 0, -PI / 2, 6);
  M.conduce(a), M.lanza(a, 11);
  float vence = 0;
  for (int f = 0; f < 60; ++f) M.C.frame({}, false), vence = fmaxf(vence, len(V[a].inercia));
  check(s.accidentes.stats.expulsados == 0 && s.player.driving() && vence > 4 && s.player.health > 80, "   un golpe moderado sacude al conductor y no lo saca", "sacudida %.1f m/s, salud %.0f", vence, s.player.health);
  // 10. Jugador
  M.limpia();
  a = M.coche(CarKind::Sedan, -9, 0, PI / 2, 0), b = M.coche(CarKind::Suv, 9, .3f, -PI / 2, 19);
  M.conduce(a), M.lanza(a, 20), M.lanza(b, 19);
  Seguido j = sigue(M, kPlayer);
  check(s.accidentes.stats.jugador == 1 && (j.estados & kCamino) == kCamino && j.estados & (bit(CharState::Airborne) | bit(CharState::Falling)), "10. el jugador sale despedido y pasa por todos los estados", "%.0f imagenes, sube a %.2f m", j.imagenes, j.alto);
  check(dot(j.v0, V3{1, 0, 0}) > 5 && V[a].cristales == 2, "   hacia delante, por el parabrisas, con la velocidad que llevaba", "%.1f m/s", j.v0.x);
  check(j.cuadra && !j.flota && j.hondo < .09f && j.salto < .12f, "12. toca el suelo, no flota ni se hunde, y los huesos cuadran", "%.0f cm bajo el suelo, %.0f cm de salto", j.hondo * 100, j.salto * 100);
  M.C.wait(.5f);
  check(s.player.state == PState::Foot && s.player.caido < 0 && s.player.ground, "16. se levanta y recupera el control");
  const V3 p0 = s.player.p;
  Input in;
  in.held = 1u << A_FORWARD;
  for (int f = 0; f < 30; ++f) M.C.frame(in, false);
  check(len(s.player.p - p0) > .8f, "   y anda", "%.1f m en un segundo", len(s.player.p - p0));
  // 11. Conductor de un coche ajeno
  M.limpia();
  a = M.coche(CarKind::Truck, -9, 0, PI / 2, 0), b = M.coche(CarKind::Sedan, 1.5f, 0, 0, 0, true);
  s.player.p = kPista + V3{-6, 0, 12}, M.solo(3), M.lanza(a, 20);
  Seguido n = sigue(M, -99);
  check(s.accidentes.stats.vecinos == 1 && (n.estados & kCamino) == kCamino && !V[b].driver, "11. un vecino embestido de lado sale despedido, por la misma via", "%.0f imagenes", n.imagenes);
  check(n.cuadra && !n.flota && n.hondo < .09f, "   con las mismas reglas: ni flota ni se hunde", "%.0f cm", n.hondo * 100);
  int pie = -1;
  for (int i = 0; i < Crowd::kMax; ++i) if (s.crowd.ped[i].on && s.crowd.ped[i].caido < 0) pie = i;
  check(pie >= 0 && s.crowd.ped[pie].st != PedDo::Down && s.crowd.ped[pie].hp > 0, "   se levanta y sigue con lo suyo", "salud %.0f de 60", pie >= 0 ? s.crowd.ped[pie].hp : -1);
  // Direccion, vuelo y manera de levantarse cambian con el accidente
  uint32_t vuelos = 0, alzas = 0;
  int seguidos = 0, fuera = 0, casos = 0, bien = 0, distintos = 0;
  float rumbo[24], hond = 0, salto = 0, reposo = 0;
  Vuelo was = Vuelo::Count;
  Rng r(8);
  for (int q = 0; q < 18; ++q) {
    M.limpia();
    const CarKind k = q % 3 == 2 ? CarKind::Moto : q % 3 ? CarKind::Sedan : CarKind::Hatch;
    const float yb = q % 4 == 0 ? -PI / 2 : q % 4 == 1 ? 0 : q % 4 == 2 ? r.r(-1, 1) : PI;
    a = M.coche(k, -9, r.r(-.6f, .6f), PI / 2, 0, true), b = M.coche(q & 1 ? CarKind::Truck : CarKind::Van, 5, 0, yb, 0);
    s.player.p = kPista + V3{-4, 0, 11}, M.solo(3), M.lanza(a, k == CarKind::Moto ? r.r(13, 22) : r.r(21, 29));
    const Seguido x = sigue(M, -99);
    if (!s.accidentes.stats.vecinos) continue;
    if (getenv("CUENTA")) printf("    caso %d: estados %03x cuadra %d flota %d hondo %.2f salto %.2f reposo %.1f imagenes %d vuelo %d alza %d\n", q, x.estados, x.cuadra, x.flota, x.hondo, x.salto, x.reposo, x.imagenes, (int)x.vuelo, (int)x.alza);
    ++casos, bien += (x.estados & kCamino) == kCamino && x.cuadra && !x.flota, vuelos |= 1u << (int)x.vuelo, alzas |= 1u << (int)x.alza, seguidos += x.vuelo == was, was = x.vuelo;
    hond = fmaxf(hond, x.hondo), salto = fmaxf(salto, x.salto), reposo = fmaxf(reposo, x.reposo);
    rumbo[fuera++] = atan2f(x.v0.x, x.v0.z);
    bool otro = true;
    for (int i = 0; i + 1 < fuera; ++i) otro &= fabsf(rumbo[i] - rumbo[fuera - 1]) > .01f;
    distintos += otro;
  }
  check(casos >= 14 && bien == casos, "   dieciocho accidentes distintos: todos acaban en pie", "%.0f expulsiones, %.0f bien; %.0f cm bajo el suelo, %.0f de salto", casos, bien, hond * 100, salto * 100);
  check(__builtin_popcount(vuelos) >= 4 && __builtin_popcount(alzas) >= 3 && seguidos <= 2 && distintos >= 6, "   no son siempre iguales", "%.0f vuelos, %.0f formas de levantarse, %.0f rumbos; %.0f repetidas seguidas", __builtin_popcount(vuelos), __builtin_popcount(alzas), distintos, seguidos);
  check(reposo < 16, "   y nadie se queda congelado en el suelo", "%.1f s como mucho", reposo);
  // Atropello: la misma fisica
  M.limpia();
  Look l = randomLook(77);
  const int k = s.crowd.agent(Role::Civil, l, kPista + V3{0, 0, .3f}, 0);
  a = M.coche(CarKind::Sedan, -7, 0, PI / 2, 0), M.conduce(a), M.lanza(a, 11), s.crowd.ped[k].actT = 3;
  const Seguido t = sigue(M, k, 900);
  if (getenv("CUENTA")) printf("    atropellos %d cuadra %d flota %d estados %x\n", (int)s.accidentes.stats.atropellos, t.cuadra, t.flota, t.estados);
  check(s.accidentes.stats.atropellos == 1 && t.alto > .8f && t.cuadra && !t.flota, "   un atropello lo levanta sobre el capo, con la misma fisica", "sube a %.2f m", t.alto);
  // 13. Salud
  puts("13. Salud");
  HealthDamage H;
  Gravedad g[4];
  const float d1 = H.ocupante({0, 0, 6}, CarKind::Sedan, g), d2 = H.ocupante({0, 0, 11}, CarKind::Sedan, g + 1), d3 = H.ocupante({0, 0, 18}, CarKind::Sedan, g + 2), d4 = H.ocupante({0, 0, 26}, CarKind::Sedan, g + 3);
  check(g[0] == Gravedad::Light && g[1] == Gravedad::Moderate && g[2] == Gravedad::Severe && g[3] == Gravedad::Extreme && d1 < d2 && d2 < d3 && d3 < d4, "13. cuatro categorias, y cada una quita mas", "%.0f, %.0f, %.0f y %.0f puntos", d1, d2, d3, d4);
  check(H.ocupante({11, 0, 0}, CarKind::Sedan) > d2 && H.ocupante({0, 0, -11}, CarKind::Sedan) < d2 && H.ocupante({0, 0, 11}, CarKind::Moto) > d2 * 1.5f, "   de lado duele mas que de frente, por detras menos, y en moto mucho mas");
  check(H.cuerpo(6, 0, Materia::Blando, false) < H.cuerpo(6, 0, Materia::Asfalto, false) && H.cuerpo(6, 12, Materia::Asfalto, false) > H.cuerpo(6, 0, Materia::Asfalto, false), "   la hierba amortigua y resbalar por el asfalto rasca");
  const float c1 = H.cobra(1, 9, HealthDamage::Suelo, 20), c2 = H.cobra(1, 9, HealthDamage::Suelo, 14), c3 = H.cobra(1, 9, HealthDamage::Suelo, 26), c4 = H.cobra(1, 10, HealthDamage::Suelo, 20), c5 = H.cobra(2, 9, HealthDamage::Suelo, 20);
  check(c1 == 20 && c2 == 0 && c3 == 6 && c4 == 20 && c5 == 20, "   un mismo golpe se cobra una sola vez; si va a mas, solo la diferencia");
  float quita[3];
  int cobros = 0;
  for (int q = 0; q < 3; ++q) {                       // el mismo choque a tres velocidades, en la partida
    M.limpia();
    a = M.coche(CarKind::Sedan, -9, 0, PI / 2, 0), b = M.coche(CarKind::Van, 9, .2f, -PI / 2, 0);
    M.conduce(a), M.lanza(a, 8.f + 6 * q), M.lanza(b, 6.f + 5 * q);
    float antes = 100;
    int veces = 0;
    for (int f = 0; f < 45; ++f) { M.C.frame({}, false); veces += s.player.health < antes - .5f, antes = s.player.health; }
    quita[q] = 100 - s.player.health, cobros = std::max(cobros, veces);
  }
  check(quita[0] < quita[1] && quita[1] < quita[2] && quita[2] > 12 && cobros <= 6, "   en la partida: a mas velocidad, mas dano, y sin gotear", "%.0f, %.0f y %.0f puntos; %.0f cobros como mucho", quita[0], quita[1], quita[2], cobros);
  M.limpia();
  a = M.coche(CarKind::Truck, -9, 0, PI / 2, 0), b = M.coche(CarKind::Sedan, 1.5f, 0, 0, 0, true);
  s.player.p = kPista + V3{-6, 0, 14}, M.solo(3), M.lanza(a, 10);
  for (int f = 0; f < 40; ++f) M.C.frame({}, false);
  if (getenv("CUENTA")) printf("    conductor %d vida %d jugador %.0f\n", V[b].driver, V[b].vida, s.player.health);
  check(V[b].driver && V[b].vida < 100 && V[b].vida > 40 && s.player.health >= 99, "   al conductor que no sale tambien le baja la salud, y a nadie mas", "%.0f de 100", V[b].vida);
  s.player.health = 9;
  M.limpia(), s.player.health = 9;
  a = M.coche(CarKind::Sedan, -9, 0, PI / 2, 0), b = M.coche(CarKind::Truck, 9, 0, -PI / 2, 0);
  M.conduce(a), M.lanza(a, 27), M.lanza(b, 20);
  float menos = 100;
  for (int f = 0; f < 90; ++f) M.C.frame({}, false), menos = fminf(menos, s.player.health);
  check(menos >= 5, "   el protagonista no baja de 5, como siempre: acaba en el hospital", "%.1f", menos);
}
// ---- Volcados: nadie se queda encerrado ni sin coche ----------------------------------------------------------------------------
static void volcados(Mesa& M) {
  puts("Vehiculos volcados");
  Session& s = M.s;
  Vehicles& V = M.V;
  auto vuelca = [&](int i, float a) { Vehicle& c = V[i]; V.despegar(c), c.q = deMatriz(rotY(c.yaw) * rotZ(a)), c.p.y += a > 2 ? 1.9f : 1.2f; };
  for (float a : {PI * .5f, PI * .97f}) {
    M.limpia();
    const int i = M.coche(CarKind::Sedan, 0, 0, 0, 0);
    M.conduce(i), vuelca(i, a);
    for (int f = 0; f < 150; ++f) { M.C.frame({}, false); if (getenv("CUENTA") && f % 15 == 0) printf("    up %.2f quieta %.2f v %.3f w %.3f toca %d air %d\n", up(V[i]), V[i].quieta, len(V[i].v), len(V[i].w), V[i].toca, V[i].air); }
    const bool grua = M.G.prompt_.what == Do::Rescue, dentro = s.player.driving() && V[i].volcado();
    M.C.tap(A_VEHICLE);
    float salto = 0;
    V3 was = s.player.pos();
    bool seve = true;
    for (int f = 0; f < 100; ++f) { M.C.frame({}, false); const V3 p = s.player.p; if (f) salto = fmaxf(salto, len(p - was)); was = p; GroundHit g; if (s.player.state == PState::Exit && f > 25 && s.col.ground(p.x, p.z, p.y + .6f, g)) seve &= p.y > g.y - .05f; }
    if (getenv("CUENTA")) printf("    grua %d dentro %d estado %d volcado %d lejos %.2f seve %d\n", grua, dentro, (int)s.player.state, V[i].volcado(), Bot::flat(s.player.p, V[i].centro()), seve);
    const bool fuera = s.player.state == PState::Foot && V[i].volcado() && Bot::flat(s.player.p, V[i].centro()) > 1;
    check(grua && dentro && fuera && salto < .45f && seve, a > 2 ? "de techo: ofrece la grua, y tambien se puede salir a gatas" : "de lado: ofrece la grua, y tambien se puede salir a gatas", "%.2f m por imagen como mucho", salto);
    M.C.tap(A_VEHICLE);                              // desde fuera, lo empuja
    bool empuja = s.player.acting() == Anim::Push;
    for (int f = 0; f < 130; ++f) M.C.frame({}, false);
    if (getenv("CUENTA")) printf("    empuja %d libre %d up %.2f ayuda %.2f postura %d toca %d\n", empuja, V[i].libre, up(V[i]), V[i].ayuda, (int)V[i].postura, V[i].toca);
    const bool enpie = !V[i].libre && up(V[i]) > .95f;
    if (Bot::flat(s.player.p, V[i].p) > 2.5f) s.player.p = V[i].p + V[i].side() * 2;   // al rodar se ha separado: se acerca
    M.C.tap(A_VEHICLE);
    for (int f = 0; f < 170; ++f) M.C.frame({}, false);
    if (getenv("CUENTA")) printf("    estado %d coche %d salud %.0f\n", (int)s.player.state, s.player.car(), V[i].health);
    check(empuja && enpie && s.player.driving() && s.player.car() == i, "   lo empuja hasta ponerlo en pie, y sube");
  }
  M.limpia();
  const int m = M.coche(CarKind::Moto, 0, 0, 0, 0);
  vuelca(m, PI * .5f), s.player.p = kPista + V3{1.3f, 0, 0};
  for (int f = 0; f < 60; ++f) M.C.frame({}, false);
  const bool tumbada = V[m].volcado();
  M.C.tap(A_VEHICLE);
  for (int f = 0; f < 110; ++f) M.C.frame({}, false);
  const float recta = up(V[m]);
  M.C.tap(A_VEHICLE);
  for (int f = 0; f < 130; ++f) M.C.frame({}, false);
  check(tumbada && recta > .9f && s.player.driving(), "una moto tumbada se levanta y se conduce", "queda a %.2f", recta);
  // Un vecino volcado sale por su pie; uno de la historia, vuelve a sus ruedas y sigue
  M.limpia();
  const int v = M.coche(CarKind::Suv, 0, 0, 0, 0, true);
  s.player.p = kPista + V3{0, 0, 12}, vuelca(v, PI * .5f);
  if (getenv("CUENTA")) { for (int f = 0; f < 10; ++f) { M.C.frame({}, false); if (f % 30 == 0) printf("    suv up %.2f volcado %d quieta %.2f driver %d v %.2f w %.2f aturdido %.1f vida %d modo %d\n", up(V[v]), V[v].volcado(), V[v].quieta, V[v].driver, len(V[v].v), len(V[v].w), V[v].aturdido, V[v].vida, (int)V[v].mode); } }
  const Seguido q = sigue(M, -99, 700);
  check(s.accidentes.stats.vecinos == 1 && !V[v].driver && (q.estados & bit(CharState::Standing)) && q.cuadra && !q.flota && s.cine.stats.empezadas == 0, "un vecino volcado sale solo, sin camara lenta", "estados %.0f", q.estados);
  M.limpia();
  const int h = M.coche(CarKind::Van, 0, 0, 0, 0, true);
  V[h].mission = true, s.player.p = kPista + V3{0, 0, 12}, vuelca(h, PI * .97f);
  for (int f = 0; f < 330; ++f) M.C.frame({}, false);
  if (getenv("CUENTA")) printf("    furgoneta up %.2f quieta %.2f aturdido %.1f ayuda %.1f driver %d mision %d\n", up(V[h]), V[h].quieta, V[h].aturdido, V[h].ayuda, V[h].driver, V[h].mission);
  check(V[h].driver && !V[h].libre && up(V[h]) > .95f, "el de una mision vuelve a sus ruedas con quien lo lleva");
}
// ---- 14: sonido ----------------------------------------------------------------------------------------------------------------
static void sonido(Mesa& M) {
  puts("14. Sonido");
  Vehicles& V = M.V;
  M.limpia();
  ImpactAudio A;
  ImpactAudio::Capa c[ImpactAudio::kCapas];
  const int s = M.coche(CarKind::Sedan, 0, 0, 0, 0), t = M.coche(CarKind::Truck, 20, 0, 0, 0);
  auto tiene = [&](Impacto i, ImpactSound q) { const int n = A.plan(i, V, c); for (int k = 0; k < n; ++k) if (c[k].tipo == q) return true; return false; };
  auto golpe = [&](Golpe q, Materia m, float v, int a) { Impacto i; return i.que = q, i.mat = m, i.v = v, i.a = (int16_t)a, i.clase = (uint8_t)V[a].kind.k, i.at = V[a].p, i.n = {0, 0, 1}, i; };
  using S = ImpactSound;
  const bool mat = tiene(golpe(Golpe::Muro, Materia::Hormigon, 9, s), S::Concrete) && !tiene(golpe(Golpe::Muro, Materia::Hormigon, 9, s), S::Asphalt) && tiene(golpe(Golpe::Vuelca, Materia::Asfalto, 5, s), S::Asphalt) && tiene(golpe(Golpe::Vuelca, Materia::Asfalto, 5, s), S::Rollover) &&
                   tiene(golpe(Golpe::Aterriza, Materia::Asfalto, 5, s), S::Landing) && tiene(golpe(Golpe::Coche, Materia::Metal, 9, s), S::Vehicle) && tiene(golpe(Golpe::Coche, Materia::Metal, 9, s), S::Metal) && tiene(golpe(Golpe::Cristal, Materia::Cristal, 9, s), S::Glass) &&
                   tiene(golpe(Golpe::Cuerpo, Materia::Asfalto, 5, 0), S::Body) && tiene(golpe(Golpe::Pieza, Materia::Asfalto, 3, 0), S::Debris) && !tiene(golpe(Golpe::Cuerpo, Materia::Blando, 5, 0), S::Asphalt);
  check(mat, "14. cada golpe suena a lo que es: las nueve categorias, por su material");
  auto capa0 = [&](Impacto i) { float v = 0, k = 0; for (int q = 0; q < 24; ++q) A.plan(i, V, c), v += c[0].vol / 24, k += c[0].tono / 24; return std::pair{v, k}; };
  const auto flojo = capa0(golpe(Golpe::Coche, Materia::Metal, 5, s)), fuerte = capa0(golpe(Golpe::Coche, Materia::Metal, 13, s)), camion = capa0(golpe(Golpe::Coche, Materia::Metal, 13, t));
  check(fuerte.first > flojo.first * 1.5f && camion.second < fuerte.second * .8f, "   mas fuerte, mas volumen; un camion, mas grave", "%.2f y %.2f; tono %.2f y %.2f", flojo.first, fuerte.first, fuerte.second, camion.second);
  V[s].cristales = 2;
  const bool sin = !tiene(golpe(Golpe::Coche, Materia::Metal, 14, s), S::Glass);
  V[s].cristales = 0;
  check(sin && tiene(golpe(Golpe::Coche, Materia::Metal, 14, s), S::Glass) && !tiene(golpe(Golpe::Coche, Materia::Metal, 6, s), S::Glass), "   sin lunas ya no suena a cristal, y un golpe flojo tampoco");
  int rep = 0, last[(int)S::Count];
  uint32_t vistas = 0;
  float lo = 9, hi = 0;
  for (int& x : last) x = -1;
  for (int k = 0; k < 300; ++k) {
    const int n = A.plan(golpe((Golpe)(k % 8), (Materia)(k % 5), 4 + k % 11, s), V, c);
    for (int q = 0; q < n; ++q) { rep += last[(int)c[q].tipo] == c[q].variante, last[(int)c[q].tipo] = c[q].variante, vistas |= 1u << ((int)c[q].tipo * 3 + c[q].variante); }
    const int m = A.plan(golpe(Golpe::Cristal, Materia::Cristal, 6, s), V, c);
    if (m) rep += last[(int)c[0].tipo] == c[0].variante, last[(int)c[0].tipo] = c[0].variante, lo = fminf(lo, c[0].tono), hi = fmaxf(hi, c[0].tono);
  }
  check(rep == 0 && vistas == (1u << 27) - 1 && hi - lo < .09f && hi - lo > .03f, "   nunca la misma grabacion dos veces seguidas, y se usan las 27", "%.0f repetidas; tono +-%.0f %%", rep, (hi - lo) * 50);
  // En la partida: un monton de choques no tapa lo demas, y la camara lenta amortigua
  M.limpia();
  Game& G = M.G;
  G.golpes.stats = {};
  Rng r(6);
  for (int i = 0; i < 16; ++i) M.coche((CarKind)r.i(11), r.r(-12, 12), r.r(-9, 9), r.r(-PI, PI), r.r(8, 20));
  M.s.player.p = kPista + V3{0, 0, 16};
  int canales = 0;
  for (int f = 0; f < 150; ++f) M.C.frame({}, false), canales = std::max(canales, G.audio.stats.active);
  uint32_t suma = 0;
  for (uint32_t k : G.golpes.stats.tocados) suma += k;
  check(suma > 12 && G.golpes.stats.alavez <= G.golpes.maximo && G.golpes.stats.callados > 0 && canales <= Audio::kChannels, "   dieciseis coches chocando: suenan los importantes, con tope", "%.0f sonidos, %.0f a la vez, %.0f callados", suma, G.golpes.stats.alavez, G.golpes.stats.callados);
}
// ---- 15: camara lenta y secuencia ------------------------------------------------------------------------------------------------
static void cine(Mesa& M, const char* fotos) {
  puts("15. Secuencia cinematografica");
  Session& s = M.s;
  Game& G = M.G;
  auto prepara = [&](float va = 21, float vb = 18) {
    M.limpia();
    const int a = M.coche(CarKind::Sedan, -12, 0, PI / 2, 0), b = M.coche(CarKind::Suv, 11, .5f, -PI / 2, 0);
    M.conduce(a);
    for (int f = 0; f < 6; ++f) M.C.frame({}, false);
    M.lanza(a, va), M.lanza(b, vb);
    return a;
  };
  using F = CinematicController::Fase;
  prepara();
  std::vector<int16_t> pcm;
  float minimo = 1, giro = 0, salto = 0, real = 0, lento = 0, sube = 0, antes = 1, fondo = 0, ritmo = 1;
  int orden = 0, fuera = 0, n = 0;
  bool enOrden = true, tiembla = false;
  F fase = F::Nada;
  Camera k0 = s.cam.camera();
  V3 sujeto0;
  bool hay = false;
  for (int f = 0; f < 420; ++f) {
    M.C.frame({}, fotos != nullptr);
    const float e = s.cine.escala();
    if (s.cine.activa()) real += kDt, lento += e < .9f ? kDt : 0, sube = fmaxf(sube, fabsf(e - antes));
    antes = e, minimo = fminf(minimo, e), fondo = fmaxf(fondo, G.audio.apagado()), ritmo = fminf(ritmo, G.audio.ritmo());
    if (s.cine.fase != fase) { if (s.cine.fase != F::Nada) enOrden &= (int)s.cine.fase == (int)fase + 1, ++orden; fase = s.cine.fase; }
    const Camera k = s.cam.camera();
    if (s.cine.activa()) {
      const V3 a = norm(k0.at - k0.eye), b = norm(k.at - k.eye), sujeto = s.player.p;
      giro = fmaxf(giro, acosf(clampf(dot(a, b), -1, 1)));
      if (hay) salto = fmaxf(salto, len((k.eye - k0.eye) - (sujeto - sujeto0)));   // respecto a quien sigue
      tiembla |= s.cam.shake_ > 0;
      const Accidentado* q = s.accidentes.jugador();
      if (q && s.cine.fase >= F::Seguir && s.cine.fase < F::Fin && s.cam.cine.peso > .95f) { const V3 d = q->cuerpo.centro() - k.eye, x = norm(cross(b, {0, 1, 0})), y = cross(x, b); const float z = dot(d, b) * tanf(k.fovY * PI / 360); ++n, fuera += z <= 0 || fabsf(dot(d, y)) > z || fabsf(dot(d, x)) > z * 800 / 480; }
      sujeto0 = sujeto, hay = true;
    }
    k0 = k;
    if (fotos && f % 6 == 0 && f < 240) { char p[300]; snprintf(p, sizeof p, "%s/cine_%03d.ppm", fotos, f); M.C.shot(p); }
  }
  check(s.cine.stats.empezadas == 1 && orden == 5 && enOrden, "15. las cinco fases, en orden y una sola vez", "%.0f fases, %.1f s", orden, real);
  check(fabsf(minimo - .25f) < .01f && sube < .24f, "   el tiempo baja a 0,25 y vuelve sin escalones", "minimo %.2f, cambio mayor %.2f por imagen", minimo, sube);
  check(s.cine.stats.acabadas == 1 && s.cine.escala() == 1 && !s.cine.activa() && lento < 8.5f && s.cam.cine.peso == 0, "   al acabar, el tiempo y la camara son los de siempre", "%.1f s a camara lenta", lento);
  check(fondo > .95f && ritmo < .6f && G.audio.apagado() == 0 && G.audio.ritmo() == 1, "   el sonido se amortigua, y al final vuelve a lo normal", "tono %.2f", ritmo);
  check(!tiembla && giro < .30f && salto < 1.15f, "   sin temblor ni saltos de camara", "%.0f grados y %.2f m por imagen como mucho", giro * 57.3f, salto);
  check(n > 30 && fuera == 0, "   y quien sale despedido no se sale del plano", "%.0f imagenes, %.0f fuera", n, fuera);
  // La fisica no cambia por ir despacio: el coche, que solo depende del paso fijo, acaba donde acababa
  float lejos[2] = {}, coche[2] = {};
  for (int q = 0; q < 2; ++q) for (int k = 0; k < 6; ++k) {
    const int a = prepara(17.f + (float)k, 20.f - (float)k * .7f);
    G.cfg.slowmo = (uint8_t)(q ? 1 : 0), G.applySettings();
    s.traffic01 = s.people01 = 0;
    float x = 0;
    for (int f = 0; f < 260; ++f) { M.C.frame({}, false); if (const Accidentado* c = s.accidentes.jugador()) x = c->p.x - kPista.x; }
    lejos[q] += x / 6, coche[q] += (M.V[a].p.x - kPista.x) / 6;
  }
  G.cfg.slowmo = 1, G.applySettings();
  check(fabsf(lejos[0] - lejos[1]) < 2.5f && fabsf(coche[0] - coche[1]) < 1, "   a camara lenta, coches y personas acaban donde a velocidad normal", "personas a %.1f y %.1f m; coches a %.1f y %.1f", lejos[0], lejos[1], coche[0], coche[1]);
  // Cortarla de cualquier manera nunca deja el juego ralentizado
  bool limpio = true;
  for (int q = 0; q < 5; ++q) {
    prepara();
    int f = 0;
    for (; f < 120 && s.cine.escala() > .3f; ++f) M.C.frame({}, false);
    limpio &= f < 120;
    if (q == 0) M.C.tap(A_USE);                      // el jugador la salta
    if (q == 1) s.go(Session::Go::Place, -1, kPista + V3{40, .5f, 0}, 0);   // un fundido
    if (q == 2) M.C.tap(A_PAUSE), M.C.wait(.5f), limpio &= G.audio.ritmo() == 1, G.go(Screen::Play);
    if (q == 3) G.toMenu(), M.C.wait(1);
    if (q == 4) s.accidentes.clear(), s.player.place(kPista, 0);           // el cuerpo desaparece
    for (int i = 0; i < 330; ++i) M.C.frame({}, false);
    limpio &= s.cine.escala() == 1 && !s.cine.activa() && G.audio.ritmo() == 1 && G.audio.apagado() == 0 && s.cam.cine.peso == 0 && (q == 3 || s.player.state == PState::Foot);
    if (!limpio) printf("     falla cortandola de la forma %d\n", q);
  }
  check(limpio, "   saltarla, un fundido, la pausa o el menu: nunca se queda ralentizado");
  // Un vecino: solo si el protagonista esta metido en el choque, y no una detras de otra
  M.limpia();
  int a = M.coche(CarKind::Truck, -12, 0, PI / 2, 0);
  M.coche(CarKind::Sedan, 1.5f, 0, 0, 0, true), M.conduce(a);
  for (int f = 0; f < 6; ++f) M.C.frame({}, false);
  M.lanza(a, 20);
  bool vecino = false;
  for (int f = 0; f < 330; ++f) M.C.frame({}, false), vecino |= s.cine.activa() && !s.cine.jugador;
  check(vecino && s.cine.stats.empezadas == 1 && s.cine.stats.acabadas == 1 && s.player.driving(), "   con un vecino despedido por el jugador, tambien; y el jugador sigue al volante");
  M.limpia();
  a = M.coche(CarKind::Truck, -12, 0, PI / 2, 0, true), M.coche(CarKind::Sedan, 1.5f, 0, 0, 0, true), s.player.p = kPista + V3{0, 0, 14}, M.solo(3), M.lanza(a, 21);
  for (int f = 0; f < 200; ++f) M.C.frame({}, false);
  check(s.accidentes.stats.vecinos >= 1 && s.cine.stats.empezadas == 0, "   un accidente ajeno no le quita la camara a nadie");
  // Ajustes
  G.cfg.slowmo = 0, G.cfg.crashCam = 0, G.applySettings(), prepara();
  float e = 1, peso = 0;
  for (int f = 0; f < 240; ++f) M.C.frame({}, false), e = fminf(e, s.cine.escala()), peso = fmaxf(peso, s.cam.cine.peso);
  G.cfg.slowmo = G.cfg.crashCam = 1, G.applySettings();
  check(e == 1 && peso == 0 && s.accidentes.stats.jugador == 1, "   con las dos opciones quitadas, ni camara lenta ni plano; la fisica, igual");
}
// ---- Danos visuales --------------------------------------------------------------------------------------------------------------
static void danos(Mesa& M) {
  puts("Danos visuales");
  M.limpia();
  Vehicles& V = M.V;
  bool lado = true, orden = true, espejo = true, capo = true, junta = true;
  int modelos = 0;
  float abre = 0;
  for (int k = 0; k < 11; ++k) {
    V.clear();
    Vehicle& c = V[M.coche((CarKind)k, 0, 0, .4f, 0)];
    const CarDims& D = Vehicles::dims(c.kind);
    auto en = [&](float x, float z) { return c.frame().point({x * D.width * .5f, .42f * D.height, z * D.length * .5f}); };
    V.golpear(c, en(.7f, 1), 6);
    lado &= c.luces == 1 && !(c.roto & R_ESPEJO);     // solo el faro de ese lado
    V.golpear(c, en(-.7f, -1), 6), lado &= c.luces == (1 | 8);
    const int raja = c.cristales;
    V.golpear(c, en(.2f, 1), 5.5f), orden &= raja == 0 && c.cristales == 1;   // primero se raja y despues salta
    V.golpear(c, en(0, 1), 14), orden &= c.cristales == 2 && (c.luces & 3) == 3;
    V.golpear(c, en(1, .1f), 9), espejo &= (c.roto & R_ESPEJO) && !(c.roto & R_ESPEJO << 1);
    int n = 0;
    for (const Marca& m : c.marca) n += (m.forma & 3) != 0;
    lado &= n >= 3;
    c.health = 60, V.step(kDt, kPista, 1), c.health = 100, V.step(kDt, kPista, 1);
    n = 0;
    for (const Marca& m : c.marca) n += (m.forma & 3) != 0;
    orden &= !c.luces && !c.cristales && !c.roto && !n;   // el taller lo deja entero
  }
  check(lado, "cada golpe rompe el faro de su lado y deja su marca");
  check(orden, "la luna se raja, luego salta, y en el taller vuelve todo a estar entero");
  check(espejo, "el retrovisor que cae es el del lado golpeado");
  ObjSet tres;
  for (int m = 0; m < kModels + 11; m += 7) {         // sobre las mallas de verdad: capo y retrovisores tienen su hueso y nada se abre
    const ObjSet* o = nullptr;
    for (int i = 0; i < 40 && !(o = M.s.stream.car(m, tres)); ++i) M.s.stream.step(), M.s.stream.update(M.s.player.p, {}, {0, 0, 1}, *M.G.r.gfx, 0);
    const ModelKind k = m < kModels ? catalogue.kind(m) : ModelKind((CarKind)(m - kModels));
    if (!o || k == CarKind::Moto) continue;
    ++modelos;
    const Mesh& q = *o->lod[0];
    int ne[2] = {}, nc = 0, parte = 0;
    for (uint32_t i = 0; i < q.nv; ++i) { const int b = q.v[i].bones >> 4; nc += b == 13, ne[0] += b == 14, ne[1] += b == 15; }
    for (uint32_t i = 0; i < q.ncl; ++i) for (int t = 0; t < q.cl[i].nt; ++t) {   // ningun triangulo a medias: al caerse el retrovisor quedaria estirado
      int e = 0;
      for (int j = 0; j < 3; ++j) e += q.v[q.cl[i].vofs + q.idx[q.cl[i].iofs + (uint32_t)(t * 3 + j)]].bones >> 4 >= 14;
      parte += e == 1 || e == 2;
    }
    const bool grande = k == CarKind::Bus || k == CarKind::Truck, plano = k == CarKind::Van || k == CarKind::Ambulance || grande;
    capo &= plano ? nc == 0 : nc > 8, espejo &= parte == 0 && (grande ? ne[0] + ne[1] == 0 : ne[0] >= 8 && ne[0] <= 48 && ne[1] >= 8 && ne[1] <= 48);
    Vehicle c;
    c.kind = k, c.chapa[0] = 1, c.roto = R_ESPEJO;
    M4 b[16];
    zonas(c, k, b), espejos(c, k, b);
    for (uint32_t i = 0; i < q.nv; ++i) {
      const PVtx& p = q.v[i];
      const int B = p.bones >> 4;
      if (B != 13) continue;
      for (uint32_t j = 0; j < q.nv; ++j) {            // un vertice del capo y otro en el mismo sitio van juntos
        const PVtx& u = q.v[j];
        if (abs(p.x - u.x) + abs(p.y - u.y) + abs(p.z - u.z) > 2) continue;
        const V3 x{p.x * q.scale, p.y * q.scale, p.z * q.scale};
        abre = fmaxf(abre, len(b[B].point(x) - b[u.bones >> 4].point(x)));
      }
    }
  }
  junta = abre < .012f;
  check(modelos > 60 && capo && espejo && junta, "en los modelos de verdad: capo y retrovisores sueltos, y la chapa no se abre", "%.0f modelos, separacion %.1f mm", modelos, abre * 1000);
}
// ---- Largo: que nada crezca ni se quede a medias -----------------------------------------------------------------------------------
static void aguante(Mesa& M) {
  puts("Aguante");
  M.limpia();
  Session& s = M.s;
  Vehicles& V = M.V;
  for (int f = 0; f < 30; ++f) M.C.frame({}, false);
  const size_t mem = gUsed, fast = gFast;
  Rng r(99);
  int peor = 0, estancado = 0, lentas = 0, cuerpos = 0, cuadran = 0;
  bool bien = true;
  for (int f = 0; f < 2700; ++f) {                    // minuto y medio de golpes sin parar, con gente en medio
    if (f % 45 == 0) {
      int n = 0;
      for (int i = 0; i < Vehicles::kMax; ++i) n += V[i].mode != CarMode::None;
      if (n > 18) for (int i = 0; i < Vehicles::kMax && n > 10; ++i) if (V[i].mode != CarMode::None && i != s.player.car()) V.remove(i), --n;
      const float a = r.r(-PI, PI), x = r.r(-20, 20);
      for (int q = 0; q < 2; ++q) {                  // de dos en dos, uno contra otro y con gente en medio
        const float g = a + (q ? PI : 0) + r.r(-.05f, .05f);
        const int i = V.spawn((CarKind)r.i(12), r.i(16), kPista + V3{x - sinF(g) * 9, 0, -cosF(g) * 6}, g, CarMode::Loose);
        if (i >= 0) V[i].driver = (uint8_t)(1 + r.i(200)), M.lanza(i, r.r(12, 27));
      }
      if (f % 90 == 0) { const Look l = randomLook(r.u()); s.crowd.agent(Role::Civil, l, kPista + V3{x + r.r(-2, 2), 0, r.r(-2, 2)}, r.r(-PI, PI)); }
    }
    s.player.health = 100;
    M.C.frame({}, f % 5 == 0);
    lentas += s.cine.escala() < .9f;
    for (int i = 0; i < Vehicles::kMax; ++i) if (V[i].mode != CarMode::None && !sano(V[i])) { if (bien) printf("     imagen %d, vehiculo %d clase %d: v %.1f vy %.1f y %.1f\n", f, i, (int)V[i].kind.k, len(V[i].v), V[i].vy, V[i].p.y); bien = false; }
    for (int i = 0; i < Accidentes::kMax; ++i) {
      const Accidentado& a = s.accidentes.cuerpo[i];
      cuadran += a.on && !a.cuerpo.cuadra(), cuerpos += a.on, estancado = std::max(estancado, a.on ? (int)a.total : 0);
    }
    peor = std::max(peor, V.sueltos());
  }
  check(bien && cuadran * 500 < cuerpos && s.accidentes.stats.expulsados > 15 && s.accidentes.stats.atropellos > 3, "minuto y medio de accidentes seguidos: ni un valor imposible", "%.0f expulsados, %.0f atropellos; %.0f de %.0f imagenes de cuerpos estirados", s.accidentes.stats.expulsados, s.accidentes.stats.atropellos, cuadran, cuerpos);
  check(gUsed == mem && gFast == fast, "no pide memoria mientras se juega");
  check(peor <= V.maxSueltos + 1 && estancado < 40, "con tope de vehiculos sueltos, y nadie se queda tirado para siempre", "%.0f a la vez; %.0f s el que mas", peor, estancado);
  for (int f = 0; f < 700; ++f) M.C.frame({}, false);
  check(s.accidentes.stats.activos == 0 && s.cine.escala() == 1, "y al acabar, todos en pie y el tiempo normal");
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_accidentes CARPETA [parte] [CAPTURAS]"), 1;
  static Consola C(v[1]);
  if (!C.begin()) return puts("no arranca"), 1;
  static Mesa M(C);
  const int parte = n > 2 ? atoi(v[2]) : -1;
  if (parte < 0 || parte == 0) choques(M);
  if (parte < 0 || parte == 1) vuelos(M);
  if (parte < 0 || parte == 2) personas(M);
  if (parte < 0 || parte == 2 || parte == 7) volcados(M);
  if (parte < 0 || parte == 3) sonido(M);
  if (parte < 0 || parte == 4) cine(M, n > 3 ? v[3] : nullptr);
  if (parte < 0 || parte == 5) danos(M);
  if (parte < 0 || parte == 6) aguante(M);
  puts(gFail ? "MAL" : "Accidentes: bien");
  return gFail != 0;
}
