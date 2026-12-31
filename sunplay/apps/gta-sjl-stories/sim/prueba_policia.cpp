// El sistema policial: con que fuerza responden, equipo, estados de los agentes, helicopteros y descenso con cuerdas.
//   prueba_policia CARPETA [parte 0..8] [CAPTURAS]
#include "host.h"
#include <algorithm>
#include <set>
#include "game/crime/helicoptero_medidas.h"
static int gFail = 0;
static const char* gFotos = nullptr;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static constexpr float DT = 1 / 30.f;
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
static void foto(Partida& P, const char* n) {
  if (!gFotos) return;
  char b[300];
  snprintf(b, sizeof b, "%s/%s.ppm", gFotos, n);
  P.shot(b);
}
// A alguien, de cerca y en tres cuartos, sin tocar la camara de la partida
static void retrata(Partida& P, const char* n, int ped, float lado = .7f, float lejos = 3.6f) {
  if (!gFotos || ped < 0) return;
  Session& s = P.s;
  const Ped& p = s.crowd.ped[ped];
  s.cam.forced = true;
  s.cam.manual.at = p.p + V3{0, 1.05f, 0}, s.cam.manual.eye = p.p + V3{sinf(p.yaw + lado) * lejos, 1.5f, cosf(p.yaw + lado) * lejos}, s.cam.manual.fovY = 48, s.cam.manual.zNear = .2f, s.cam.manual.zFar = 1100;
  s.drawPlay();
  Gfx& g = *P.r.gfx;
  g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
  foto(P, n), s.cam.forced = false;
}
static int agenteCon(Partida& P, Anim a) {
  for (int i = 0; i < Crowd::kMax; ++i) if (P.s.crime.police.officer(i) && P.s.crowd.ped[i].up() && P.s.crowd.ped[i].body.anim == a && P.s.crowd.ped[i].body.t > .3f) return i;
  return -1;
}
// Lo que nunca puede pasar, se mire cuando se mire
struct Guardia {
  int vuelos = 0, sogas = 0, nan = 0, dentro = 0, salto = 0, letal = 0, apareceVisto = 0, sinCuerda = 0, estados = 0, pasos = 0;
  V3 antes[Crowd::kMax], heli[2];
  uint32_t id[Crowd::kMax] = {};
  bool habia[2] = {}, rope[Crowd::kMax] = {};
  float fuego = 0;                                 // segundos desde que se permite el fuego
  std::set<int> vistos;
  char cola[40][120] = {};
  int ncola = 0;
  void mira(Partida& P) {
    Session& s = P.s;
    Police& L = s.crime.police;
    ++pasos;
    fuego = s.crime.amenaza.letal() ? 0 : fuego + DT;
    for (int i = 0; i < Crowd::kMax; ++i) {
      const Ped& p = s.crowd.ped[i];
      if (!p.on) { id[i] = 0; continue; }
      if (!(fabsf(p.p.x) < 1e5f && fabsf(p.p.y) < 1e4f && fabsf(p.p.z) < 1e5f)) ++nan;
      if (id[i] == p.id && !s.moving() && p.caido < 0 && !p.riding() && len(p.p - antes[i]) > 1.6f) {
        ++salto;
        printf("       salto: peaton %d estado %d papel %d, de %.1f %.1f %.1f a %.1f %.1f %.1f\n", i, (int)p.st, (int)p.role, antes[i].x, antes[i].y, antes[i].z, p.p.x, p.p.y, p.p.z);
      }
      if (id[i] == p.id && rope[i] && p.st == PedDo::Agent && fabsf(p.p.y - antes[i].y) > .8f) ++sinCuerda;
      if (L.officer(i) && fuego > 2.5f && isGun(p.gear) && !letal++) printf("       armado sin permiso: estado %d foe %d unidad %d deber %s saca %.1f act %.1f estrellas %d\n", (int)p.st, p.foe, p.unit, Police::nombre(L.deber(i)), L.mente_[i].saca, p.actT, s.crime.wanted.stars());
      sogas += p.st == PedDo::Rope && !(id[i] == p.id && rope[i]);
      if (L.officer(i)) vistos.insert((int)L.deber(i));
      antes[i] = p.p, id[i] = p.id, rope[i] = p.st == PedDo::Rope;
    }
    for (int h = 0; h < 2; ++h) {
      const Helicoptero& H = L.aire[h];
      if (H.on()) {
        if (!(fabsf(H.p.x) < 1e5f && fabsf(H.p.y) < 1e4f && fabsf(H.yaw) < 10 && fabsf(H.roll) < 1)) ++nan;
        if (const float y = H.techo(H.p, 1.f); y > H.p.y - 1.4f) { if (!dentro++) { for (int q = 0; q < 40; q += 3) printf("         %s\n", cola[(ncola + q) % 40]); } if (dentro == 1) printf("       toca: %s en %.0f %.1f %.0f, debajo %.1f, velocidad %.0f\n", Helicoptero::nombre(H.st), H.p.x, H.p.y, H.p.z, y, len(H.v)); }
        if (h == (getenv("HELI") ? 1 : 0)) snprintf(cola[ncola++ % 40], 120, "%s %.0f %.1f %.0f v %.1f %.1f %.1f techo %.1f frena %.1f", Helicoptero::nombre(H.st), H.p.x, H.p.y, H.p.z, H.v.x, H.v.y, H.v.z, H.techo_, H.frena_);
        vuelos += !habia[h];
        if (!habia[h] && s.r->gfx->visible(H.p, 6) && len(H.p - s.cam.camera().eye) < 200) ++apareceVisto;
        if (habia[h] && len(H.p - heli[h]) > 3) ++salto;
      }
      habia[h] = H.on(), heli[h] = H.p;
    }
  }
  void dice() {
    check(!nan && !dentro && !salto && !apareceVisto && !sinCuerda, "sin numeros invalidos, saltos ni choques con tejados", "%.0f pasos", pasos);
    if (nan || dentro || salto || apareceVisto || sinCuerda) printf("       invalidos %d, dentro de algo %d, saltos %d, helicoptero que aparece a la vista %d, agente que se suelta en el aire %d\n", nan, dentro, salto, apareceVisto, sinCuerda);
    check(!letal, "nadie con un arma de fuego en la mano sin permiso", "%.0f veces", letal);
  }
};
static void anda(Partida& P, float t, const Input& in, Guardia* g = nullptr, int cada = 1) {
  for (int i = 0; i < (int)(t / DT); ++i) {
    P.frame(in, DT, i % cada == 0);
    if (g) g->mira(P);
  }
}
static void empieza(Partida& P, V3 at, float hora, uint32_t seed) {
  Session& s = P.s;
  s.start(at, 0, hora, seed), P.settle();
  s.eco.reset(), s.crime.cases.clear(), s.onMission = false;
  s.player.health = 100;
}
static V3 calle() {                              // SITIO="x y z": otro sitio que el de siempre
  V3 p{2996, 231, 14220};
  if (const char* e = getenv("SITIO")) sscanf(e, "%f %f %f", &p.x, &p.y, &p.z);
  return p;
}
static const V3 kCentro{4423, 271, 12390}, kCalle = calle();   // kCentro: dentro de la estacion Santa Rosa
static const V3 kEsquina{4457, 270, 12408};                    // la acera de enfrente
static int agente(Partida& P, float d, Role r = Role::Police, float a = 0) {
  Session& s = P.s;
  V3 q = s.player.p + V3{sinf(a) * d, 0, cosf(a) * d};
  GroundHit g;
  if (s.col.ground(q.x, q.z, q.y + 2, g)) q.y = g.y;
  const int i = s.crime.police.newOfficer(r, q, a + PI, -1);
  return i;
}
static int armados(Partida& P) {
  int n = 0;
  for (int i = 0; i < Crowd::kMax; ++i) n += P.s.crime.police.officer(i) && P.s.crowd.ped[i].up() && isGun(P.s.crowd.ped[i].gear);
  return n;
}

// ---- 0. La decision, sola ----
static void decision() {
  puts("La decision de fuerza, sin mundo");
  auto corre = [](Amenaza& a, float t, Amenaza::Hechos h) { for (float k = 0; k < t; k += DT) a.update(DT, h); return a.fuerza(); };
  Amenaza a;
  check(corre(a, 2, {1, true}) == Fuerza::Palabra, "una estrella: primero, un aviso");
  check(corre(a, 5, {1, true}) == Fuerza::Manos, "si no hace caso, lo sujetan");
  a.clear(), a.sabe(Crime::Theft);
  check(corre(a, 40, {1, true, false, false, true}) == Fuerza::Manos, "delito leve y huye: nunca pasa de las manos");
  a.clear(), a.sabe(Crime::AssaultCop);
  Fuerza m = Fuerza::Palabra;
  for (int i = 0; i < 30; ++i) m = std::max(m, corre(a, 1, {2, true, false, i % 4 == 0, false}));
  check(m == Fuerza::Contener, "agrede a un agente a punetazos: bastones, no pistolas");
  a.clear(), a.sabe(Crime::Shots);
  check(corre(a, .2f, {2, true, true}) == Fuerza::Fuego, "dispara: pistolas enseguida");
  check(corre(a, 9, {2, true, false, false, false}) < Fuerza::Fuego, "guarda el arma y se queda quieto: dejan de apuntarle");
  a.clear(), a.sabe(Crime::KnockOutCop);
  check(corre(a, 8, {3, true}) == Fuerza::Contener, "un agente en el suelo: todavia bastones");
  a.sabe(Crime::KnockOutCop);
  check(corre(a, 2, {3, true, false, true}) == Fuerza::Fuego, "dos: pistolas");
  a.clear();
  check(corre(a, 5, {4, true, false, false, true}) == Fuerza::Contener && corre(a, 25, {4, true, false, false, true}) == Fuerza::Fuego, "cuatro estrellas: contienen, y si sigue huyendo mucho rato, pistolas");
  a.clear();
  check(corre(a, 4, {5, true, false, false, true}) == Fuerza::Fuego, "cinco estrellas: pistolas");
  corre(a, 1, {0});
  check(a.fuerza() == Fuerza::Palabra && a.peor() == Delito::Leve, "se acaba la busqueda: borron y cuenta nueva");
  int orden = 0;
  for (int c = 0; c < (int)Crime::Count; ++c) orden += (int)kCrime[c].grave;
  check(kCrime[(int)Crime::Theft].grave == Delito::Leve && kCrime[(int)Crime::Robbery].grave == Delito::Grave && kCrime[(int)Crime::Shots].grave == Delito::Extremo && orden > 6, "todos los delitos tienen su gravedad en la misma tabla");
}
// ---- 1. Leves ----
static void leves(Partida& P) {
  puts("Delitos leves: nadie saca la pistola");
  Session& s = P.s;
  int casos = 0, limpio = 0, avisos = 0, multas = 0, detenido = 0;
  Guardia g;
  const Crime C[] = {Crime::Disorder, Crime::Theft, Crime::VehicleHit, Crime::Assault, Crime::Loot, Crime::Crash};
  for (int n = 0; n < 6; ++n) {
    empieza(P, n & 1 ? kCentro : kCalle, 12, 400 + n);
    agente(P, 9), agente(P, 11, Role::Police, 1.2f);
    const int w0 = s.crime.police.stats.warnings;
    s.crime.commit(C[n], s.player.p);
    if (!s.crime.wanted.stars()) s.crime.wanted.set(1, s.player.p), s.crime.sabe(C[n]);
    int arma = 0;
    for (int k = 0; k < 30 * 24 && !s.crime.busted; ++k) {
      Input in;
      if (n >= 3 && k > 120 && k < 420) in.held |= 1u << A_FORWARD;   // la mitad echa a andar
      P.frame(in, DT, k % 4 == 0), g.mira(P);
      arma += armados(P);
      if (static bool una = false; !una) if (const int q = agenteCon(P, Anim::Halt); q >= 0) una = true, retrata(P, "p_aviso", q);
    }
    ++casos, limpio += !arma, avisos += s.crime.police.stats.warnings > w0, multas += s.crime.stats.tickets > 0, detenido += s.crime.stats.arrests > 0 || s.crime.busted;
  }
  check(limpio == casos, "ni una pistola en la mano", "%.0f de %.0f casos", limpio, casos);
  check(avisos >= 4, "antes de nada, un aviso", "%.0f de %.0f", avisos, casos);
  check(multas + detenido > 0, "acaba en multa o detencion, no a tiros");
  // Pegarle a un agente con las manos
  int arma = 0, baston = 0, veces = 0;
  for (int n = 0; n < 3; ++n) {
    empieza(P, kCalle, 13, 440 + n);
    const int i = agente(P, 1.3f);
    agente(P, 7, Role::Police, 2);
    s.crowd.ped[i].hp = 400;
    for (int k = 0; k < 30 * 16; ++k) {
      if (k % 40 == 20 && k < 200) s.crime.hurtPed(i, 8, {0, 0, 1}, kPlayer), s.crime.provoke = 2.5f;
      s.player.health = 100;
      P.frame({}, DT, k % 4 == 0), g.mira(P);
      arma += armados(P);
      for (int j = 0; j < Crowd::kMax; ++j) baston += s.crime.police.officer(j) && s.crowd.ped[j].gear == G_BATON;
      if (n == 0 && k == 150) retrata(P, "p_baston", i, -.8f, 4);
    }
    ++veces;
  }
  check(!arma && baston > 60, "agredido con las manos, responde con el baston", "%.0f veces, %.0f armas", veces, arma);
  g.dice();
}
// ---- 2. Graves ----
static void graves(Partida& P) {
  puts("Delitos graves: la respuesta sube y tambien baja");
  Session& s = P.s;
  Guardia g;
  empieza(P, kCalle, 12, 500);
  for (int i = 0; i < 3; ++i) agente(P, 12 + i * 2, Role::Police, i * 1.9f);
  s.crime.arsenal.give(armId(Family::Smg, 0), 40);
  s.crime.commit(Crime::Shots, s.player.p), s.crime.commit(Crime::Shots, s.player.p);
  float saca = -1;
  int alaVez = 0, tiros = 0;
  bool simultaneo = false;
  for (int k = 0; k < 30 * 12; ++k) {
    s.player.health = 100;
    P.frame({}, DT, k % 3 == 0), g.mira(P);
    const int n = armados(P);
    if (n && saca < 0) saca = k * DT;
    if (n - alaVez >= 3) simultaneo = true;
    alaVez = n, tiros += s.crime.fx.shots() > 0;
    if (static bool una = false; !una) if (const int q = agenteCon(P, Anim::Aim); q >= 0) una = true, retrata(P, "p_pistolas", q);
    if (static bool una = false; !una) if (const int q = agenteCon(P, Anim::AimLow); q >= 0) una = true, retrata(P, "p_rodilla", q, 1.f);
  }
  check(saca > 0 && saca < 4, "si dispara, desenfundan", "a los %.1f s", saca);
  check(!simultaneo, "cada uno a su tiempo, no todos a la vez");
  check(tiros > 10, "y responden");
  s.crime.arsenal.select(-1);
  int con = 0;
  for (int k = 0; k < 30 * 14; ++k) { s.player.health = 100, s.crime.provoke = 0, s.crime.grab = 0; P.frame({}, DT, k % 4 == 0), g.mira(P); con = armados(P); if (s.crime.holds()) break; }
  check(!con || s.crime.holds(), "guarda el arma y se queda quieto: enfundan y lo detienen", "quedan %.0f apuntando", con);
  check(s.crime.amenaza.stats.subidas > 0 && s.crime.amenaza.stats.bajadas > 0, "la decision sube y baja", "%.0f y %.0f veces", s.crime.amenaza.stats.subidas, s.crime.amenaza.stats.bajadas);
  g.dice();
}
// ---- 3. Pistola ----
static void pistola(Partida& P) {
  puts("La pistola de los agentes");
  Session& s = P.s;
  empieza(P, kCalle, 12, 600);
  int con = 0, n = 0;
  for (int i = 0; i < 6; ++i) if (const int k = agente(P, 14 + i, i > 3 ? Role::Special : Role::Police, i * 1.f); k >= 0) ++n, con += s.crowd.ped[k].funda == kPistola && s.crowd.ped[k].cargas > 0;
  check(n && con == n, "todos la llevan, tambien las unidades especiales", "%.0f de %.0f", con, n);
  check(arm(kPistola).from == From::Police && familyOf(kPistola) == Family::Pistol && carriable(kPistola) && isGun(kPistola), "es un arma mas del catalogo, y no se vende");
  // Se cae, se recoge y se usa
  int caen = 0, dobles = 0;
  for (int t = 0; t < 40; ++t) {
    empieza(P, kCalle, 12, 610 + t % 4);
    for (auto& b : s.crime.box) if (!b.fixed) b = {};
    const int i = agente(P, 2);
    auto suelo = [&] { int c = 0; for (auto& b : s.crime.box) c += b.gear == kPistola; return c; };
    s.crime.hurtPed(i, 500, {0, 0, 1}, kPlayer);
    const int a = suelo();
    caen += a;
    s.crowd.ped[i].st = PedDo::Agent, s.crowd.ped[i].hp = 40;   // se levanta y vuelve a caer
    s.crime.hurtPed(i, 500, {0, 0, 1}, kPlayer);
    s.crowd.ped[i].st = PedDo::Agent, s.crowd.ped[i].hp = 40;
    s.crime.hurtPed(i, 500, {0, 0, 1}, kPlayer);
    dobles += suelo() > 1;
    if (t > 7 && caen > 4) { caen = caen * 40 / (t + 1); break; }
  }
  check(caen >= 20 && caen < 40, "al caer queda en el suelo casi siempre", "%.0f de cada 40", caen);
  check(!dobles, "y cada agente deja una sola, aunque caiga tres veces");
  empieza(P, kCalle, 12, 660);
  for (int i = 0; i < 25; ++i) s.crime.soltarPistola(s.player.p + V3{5.f + i * .3f, 0, 5}, 12);
  int hay = 0;
  for (auto& b : s.crime.box) hay += b.gear == kPistola;
  check(hay <= CrimeSystem::kPistolas, "en el suelo nunca hay mas de unas pocas", "%.0f tras 25", hay);
  for (auto& b : s.crime.box) if (!b.fixed) b = {};
  s.crime.arsenal.clear();
  s.crime.soltarPistola(s.player.p + V3{0, 0, .8f}, 9);
  anda(P, .3f, {});
  foto(P, "p_suelo");
  const Prompt q = s.prompt();
  check(q.what == Do::Gear, "se ofrece recogerla", q.text);
  s.act(q), anda(P, 2.5f, {});
  check(s.crime.arsenal.bag.find(kPistola) >= 0 && s.crime.gear == kPistola && s.crime.ammo == 9, "pasa a la mochila con sus cargas", "%.0f", s.crime.ammo);
  for (int i = 0; i < 12; ++i) s.crime.soltarPistola(s.player.p + V3{0, 0, .8f}, 12), s.crime.take(s.crime.boxNear(s.player.p));
  int veces = 0;
  for (auto& x : s.crime.arsenal.bag.slot) veces += x.id == kPistola;
  check(veces == 1 && s.crime.ammo <= arm(kPistola).pack * 3, "recoger otras no la duplica, y las cargas tienen tope", "%.0f cargas", s.crime.ammo);
  const int antes = s.crime.ammo;
  Input in;
  in.held = 1u << A_BLOCK;
  anda(P, .8f, in);
  foto(P, "p_apunta");
  in.held |= 1u << A_ATTACK, in.pressed = 1u << A_ATTACK;
  P.frame(in, DT);
  check(s.crime.ammo == antes - 1, "dispara");
  const Bag b = s.crime.arsenal.stored();
  s.crime.arsenal.clear(), s.crime.arsenal.set(b);
  check(s.crime.gear == kPistola, "y se guarda en la partida como las demas");
}
// ---- 4. Estrellas ----
static void niveles(Partida& P) {
  puts("Los cinco niveles, a pie y huyendo en coche");
  Session& s = P.s;
  int pat[6] = {}, aire[6] = {}, esp[6] = {};
  float primero[6] = {};
  Guardia g;
  for (int coche = 0; coche < 2; ++coche)
    for (int k = 1; k <= 5; ++k) {
      empieza(P, coche ? kCentro : kCalle, 12, 700 + k);
      s.crime.wanted.set(k, s.player.p);
      primero[k] = -1;
      for (int f = 0; f < 30 * 45; ++f) {
        s.player.health = 100, s.crime.grab = 0;   // que no lo detengan: se mira cuanta gente manda la policia
        if (s.crime.holds()) s.crime.arrest = CrimeSystem::Arrest::None, s.player.release();
        if (s.crime.wanted.stars() < k) s.crime.wanted.set(k, s.player.pos());
        if (s.crime.wanted.stars() > k) s.crime.wanted.set(k, s.player.pos());
        s.crime.wanted.lost = 0;
        Input in;
        if (coche || (f / 90) % 3 == 0) in.held |= 1u << A_FORWARD;
        P.frame(in, DT, f % 5 == 0), g.mira(P);
        const Police& L = s.crime.police;
        pat[k] = std::max(pat[k], L.stats.units), aire[k] = std::max(aire[k], L.enAire());
        if (L.enAire() && primero[k] < 0) primero[k] = f * DT;
        int e = 0;
        for (int i = 0; i < Crowd::kMax; ++i) e += s.crowd.ped[i].on && s.crowd.ped[i].role == Role::Special;
        esp[k] = std::max(esp[k], e);
      }
    }
  for (int k = 1; k <= 5; ++k) printf("       %d estrellas: hasta %d patrullas, %d agentes especiales, %d helicopteros%s\n", k, pat[k], esp[k], aire[k], aire[k] ? "" : "");
  check(pat[1] >= 1 && pat[1] <= pat[3] && pat[3] <= pat[5], "a mas estrellas, mas patrullas");
  check(!aire[1] && !aire[2] && !aire[3], "sin helicoptero hasta la cuarta");
  check(aire[4] == 1 && aire[5] == 2, "uno con cuatro estrellas y dos con cinco");
  check(primero[4] > 4 && primero[5] > 4, "y no aparece de golpe", "a los %.0f y %.0f s", primero[4], primero[5]);
  check(!esp[1] && !esp[2] && !esp[3] && esp[5] >= 2, "unidades especiales, solo en los niveles altos");
  g.dice();
  printf("       estados de los agentes vistos: ");
  for (int d : g.vistos) printf("%s, ", Police::nombre((Deber)d));
  puts("");
  check(g.vistos.size() >= 7, "los agentes pasan por estados distintos", "%.0f", (double)g.vistos.size());
}
// ---- 5. Helicoptero: seguir, perder y recuperar ----
static void helicoptero(Partida& P) {
  puts("Helicoptero: vista, busqueda y recuperacion");
  Session& s = P.s;
  Police& L = s.crime.police;
  Guardia g;
  for (int noche = 0; noche < 2; ++noche) {
    empieza(P, kCalle, noche ? 23.f : 12.f, 800 + noche);
    s.crime.wanted.set(4, s.player.p);
    float llega = -1, ve = -1;
    auto paso = [&](const Input& in, int f) {
      s.player.health = 100, s.crime.grab = 0, s.crime.wanted.lost = 0;
      if (s.crime.holds()) s.crime.arrest = CrimeSystem::Arrest::None, s.player.release();
      if (s.crime.wanted.stars() != 4) s.crime.wanted.set(4, s.player.pos());
      L.aire[0].plazas = 0;
      L.sendT_ = 9;                                // solo el helicoptero: que no lo vean desde el suelo
      P.frame(in, DT, f % 4 == 0), g.mira(P);
    };
    for (int f = 0; f < 30 * 40 && ve < 0; ++f) {
      paso({}, f);
      if (L.aire[0].on() && llega < 0) llega = f * DT;
      if (L.aire[0].ve()) ve = f * DT;
    }
    check(llega > 0 && ve > llega + 2, noche ? "de noche: llega y lo encuentra con el faro" : "de dia: llega y lo encuentra", "sale a los %.0f s, lo ve a los %.0f", llega, ve);
    for (int f = 0; f < 200; ++f) paso({}, f);
    if (gFotos) {                                  // desde el suelo, mirando hacia arriba
      s.cam.forced = true;
      s.cam.manual.eye = s.player.p + V3{0, 1.6f, 0}, s.cam.manual.at = L.aire[0].p, s.cam.manual.fovY = 40, s.cam.manual.zNear = .3f, s.cam.manual.zFar = 1100;
      P.frame({}, DT), foto(P, noche ? "p_heli_noche" : "p_heli_dia");
      const V3 o = L.aire[0].p + V3{sinf(L.aire[0].yaw + .8f) * 11, 2.5f, cosf(L.aire[0].yaw + .8f) * 11};
      s.cam.manual.eye = o, s.cam.manual.fovY = 55;
      P.frame({}, DT), s.cam.manual.at = L.aire[0].p, P.frame({}, DT), foto(P, noche ? "p_heli_cerca_noche" : "p_heli_cerca");
      s.cam.forced = false;
    }
    const int perdidas = L.aire[0].stats.perdidas;
    const float luz = L.aire[0].luz_;
    check(noche ? luz > .9f : luz < .05f, noche ? "con el faro encendido" : "con el faro apagado");
    // Desaparece debajo de un tablero o dentro de un local: se le quita de la vista sin que nadie se lo diga
    int poi = -1;
    for (int i = 0; i < s.world->npoi; ++i) if (s.poi(i).interior >= 0 && (poi < 0 || flat({s.poi(i).x, 0, s.poi(i).z}, s.player.p) < flat({s.poi(poi).x, 0, s.poi(poi).z}, s.player.p))) poi = i;
    const V3 fuera = s.player.p;
    s.go(Session::Go::Enter, poi);
    for (int f = 0; f < 30 * 3; ++f) P.frame({}, DT, false);
    const bool dentro = s.inside() >= 0;
    s.go(Session::Go::Leave, -1);
    for (int f = 0; f < 200 && (s.inside() >= 0 || s.moving()); ++f) P.frame({}, DT, false);
    (void)fuera;
    g.habia[0] = g.habia[1] = false;
    check(dentro, "se mete en un local");
    // En la calle, tapado por un edificio puesto a proposito: se simula con la vista del helicoptero cegada
    if (s.crime.wanted.stars() != 4) s.crime.wanted.set(4, s.player.p);
    for (int f = 0; f < 30 * 5; ++f) L.aire[0].miraT_ = 1, paso({}, f);
    const bool busca = L.aire[0].st == Helicoptero::St::Busca;
    check(busca && L.aire[0].stats.perdidas > perdidas, "sin verlo, pasa a buscar", "ha avisado de %.0f perdidas", L.aire[0].stats.perdidas);
    const V3 cree = L.aire[0].donde();
    s.player.p = s.player.p + V3{0, 0, 9};          // se mueve mientras no lo ven
    for (int f = 0; f < 30; ++f) L.aire[0].miraT_ = 1, paso({}, f);
    check(flat(L.aire[0].donde(), cree) < 3 || flat(L.aire[0].donde(), s.player.p) > 3, "y no sabe que se ha movido");
    float otra = -1;
    for (int f = 0; f < 30 * 40 && otra < 0; ++f) { paso({}, f); if (L.aire[0].ve()) otra = f * DT; }
    check(otra >= 0 && L.aire[0].stats.recuperados > 0, "vuelve a encontrarlo por si mismo", "en %.0f s", otra);
    // Baja la busqueda: se marcha y desaparece lejos
    s.crime.wanted.clear();
    int f = 0;
    for (; f < 30 * 40 && L.aire[0].on(); ++f) P.frame({}, DT, f % 4 == 0), g.mira(P);
    check(!L.aire[0].on(), "al acabar la busqueda se va", "en %.0f s", f * DT);
  }
  printf("       altura minima sobre lo que tenia debajo %.1f m; velocidad maxima %.0f m/s\n", L.aire[0].stats.minSuelo, L.aire[0].stats.maxV);
  g.dice();
}
// ---- 6. Cuerdas ----
static void descenso(Partida& P) {
  puts("Descenso con cuerdas");
  Session& s = P.s;
  Police& L = s.crime.police;
  Guardia g;
  int bajan = 0, escenas = 0, intentos = 0, integrados = 0, clases = 0;
  float dura = 0, vmax = 0;
  const V3 S[] = {kCalle, kEsquina, {3159, 246, 12913}, {5019, 304, 11384}, {3105, 215, 16650}};
  std::set<int> modos;
  for (int n = 0; n < 5; ++n) {
    empieza(P, S[n], n == 1 ? 21.5f : 12, 900 + n);
    s.crime.wanted.set(5, s.player.p);
    ++intentos;
    float t0 = -1, t1 = -1;
    bool foto1 = false, foto2 = false, foto3 = false;
    const int b0 = L.stats.roped;
    std::set<uint32_t> colgados;
    float antes[Crowd::kMax] = {};
    for (int f = 0; f < 30 * 75 && t1 < 0; ++f) {
      s.player.health = 100, s.crime.grab = 0, s.crime.wanted.lost = 0;
      if (s.crime.holds()) s.crime.arrest = CrimeSystem::Arrest::None, s.player.release();
      if (s.crime.wanted.stars() != 5) s.crime.wanted.set(5, s.player.pos());
      L.sendT_ = 9;
      Helicoptero* H = L.aire[0].st >= Helicoptero::St::Prepara && L.aire[0].st <= Helicoptero::St::Recoge ? &L.aire[0] : L.aire[1].st >= Helicoptero::St::Prepara && L.aire[1].st <= Helicoptero::St::Recoge ? &L.aire[1] : nullptr;
      if (H && gFotos && n < 2) {
        s.cam.forced = true;
        const V3 lado{sinf(H->yaw + 1.1f), 0, cosf(H->yaw + 1.1f)};
        s.cam.manual.eye = V3{H->sitio_.x, H->sitio_.y + 3.f, H->sitio_.z} + lado * 17, s.cam.manual.at = V3{H->p.x, H->sitio_.y + 8, H->p.z}, s.cam.manual.fovY = 58, s.cam.manual.zNear = .3f, s.cam.manual.zFar = 1100;
      }
      P.frame({}, DT, !H || f % 2 == 0 || gFotos), g.mira(P);
      if (H && t0 < 0) t0 = f * DT;
      for (int i = 0; i < Crowd::kMax; ++i) {
        const Ped& p = s.crowd.ped[i];
        if (p.on && p.st == PedDo::Rope) {
          if (colgados.count(p.id) && antes[i] - p.p.y > 0) vmax = fmaxf(vmax, (antes[i] - p.p.y) / DT);
          colgados.insert(p.id), antes[i] = p.p.y;
          if (n == 0 && !foto2 && H && p.p.y < H->p.y - 5.5f) foto(P, "p_cuerdas"), foto2 = true;
          if (n == 1 && !foto2 && H && p.p.y < H->p.y - 5.5f) foto(P, "p_cuerdas_noche"), foto2 = true;
        }
      }
      for (int h = 0; h < 2; ++h) for (int k = 0; k < 2; ++k) if (L.aire[h].cuerda[k].ped >= 0) modos.insert(L.aire[h].cuerda[k].modo);
      if (H && n == 0 && !foto1 && H->puerta > .95f && H->cuerda[0].larga > 4) foto(P, "p_prepara"), foto1 = true;
      if (H && H->st == Helicoptero::St::Recoge && !foto3) foto3 = true, t1 = f * DT;
    }
    s.cam.forced = false;
    printf("       sitio %.0f %.0f: %s\n", S[n].x, S[n].z, t0 >= 0 ? "despliega" : "no hay claro");
    if (t0 >= 0) ++escenas, dura = fmaxf(dura, t1 - t0);
    bajan += L.stats.roped - b0;
    anda(P, 2, {}, &g, 3);
    for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = s.crowd.ped[i]; p.on && colgados.count(p.id)) integrados += p.st == PedDo::Agent && L.officer(i) && p.funda == kPistola && fabsf(p.p.y - s.player.p.y) < 9;
    clases += (int)colgados.size();
  }
  check(escenas >= 2, "encuentra un claro y despliega", "en %.0f de %.0f sitios", escenas, intentos);
  check(bajan >= 8 && clases == bajan, "los agentes bajan colgados de la cuerda", "%.0f", bajan);
  check(integrados >= bajan * 3 / 4, "y al llegar abajo son agentes como los demas", "%.0f de %.0f", integrados, bajan);
  check(vmax > 2.5f && vmax < 9, "ni flotan ni caen a plomo", "hasta %.1f m/s", vmax);
  check(modos.size() >= 2, "no bajan todos igual", "%.0f maneras", (double)modos.size());
  check(dura > 5 && dura < 19, "la maniobra es breve", "%.0f s", dura);
  g.dice();
}
// ---- 7. Vuelta a la calma y mucha tralla ----
static void calma(Partida& P) {
  puts("Vuelta a la patrulla, y diez minutos de persecuciones");
  Session& s = P.s;
  Police& L = s.crime.police;
  Guardia g;
  empieza(P, kCalle, 12, 1000);
  for (int i = 0; i < 3; ++i) agente(P, 8 + 3 * i, Role::Police, i * 2.f);
  s.crime.wanted.set(3, s.player.p), s.crime.sabe(Crime::Shots);
  for (int k = 0; k < 30 * 6; ++k) { s.player.health = 100, s.crime.grab = 0; if (s.crime.holds()) s.crime.arrest = CrimeSystem::Arrest::None, s.player.release(); P.frame({}, DT, k % 4 == 0), g.mira(P); }
  s.crime.wanted.clear(), s.crime.amenaza.clear(), L.standDown();
  anda(P, 14, {}, &g, 4);
  int arma = 0, dando = 0, n = 0;
  for (int i = 0; i < Crowd::kMax; ++i) if (L.officer(i) && s.crowd.ped[i].unit < 0) ++n, arma += isGun(s.crowd.ped[i].gear) || s.crowd.ped[i].gear == G_BATON, dando += s.crowd.ped[i].st != PedDo::Agent;
  check(!arma && dando == n, "en calma, enfundan y vuelven a pasear", "%.0f de %.0f", dando, n);
  const size_t mem = gUsed;
  Rng r(5);
  g.vuelos = g.sogas = 0;
  int estrellas = 0, placajes = 0, avisos = 0;
  for (int v = 0; v < 5; ++v) {
    const V3 at[] = {kCentro, kCalle, {3159, 246, 12913}, {5019, 304, 11384}, {3359, 285, 11409}};
    empieza(P, at[v], v & 1 ? 22.f : 11.f, 1100 + v);
    if (v & 1) if (const int c = s.deliver(CarKind::Sport, 1, 100, 1); c >= 0) s.player.p = s.cars.door(c), s.player.tryEnter();
    for (int k = 0; k < 30 * 120; ++k) {
      if (k % 700 == 0) s.crime.wanted.set(1 + r.i(5), s.player.pos());
      if (k % 900 == 300) s.crime.sabe(Crime::Shots);
      if (s.crime.busted) s.crime.clear(), s.player.health = 100;
      if (s.player.health < 30) s.player.health = 100;
      Input in;
      in.held |= (r.u() % 5 ? 1u << A_FORWARD : 0) | ((k / 50) % 4 == 1 ? 1u << A_LEFT : 0) | ((k / 70) % 5 == 2 ? 1u << A_RIGHT : 0) | ((k / 200) & 1 ? 1u << A_RUN : 0);
      in.lookX = sinf(k * .01f) * .01f;
      P.frame(in, DT, k % 6 == 0), g.mira(P);
      estrellas = std::max(estrellas, s.crime.wanted.stars());
    }
    placajes += L.stats.tackles, avisos += L.stats.warnings;
  }
  printf("       %d vuelos, %d agentes por cuerda, %d placajes, %d avisos\n", g.vuelos, g.sogas, placajes, avisos);
  check(g.vuelos > 1, "los helicopteros han volado");
  check(gUsed == mem, "sin pedir memoria nueva");
  g.dice();
}
// ---- 8. El capitulo 1: con dieciseis anos ya hay peleas y policia; en el prologo, con nueve, no ----
static int vecino(Partida& P, float lejos) {     // el civil a pie mas cercano
  int b = -1;
  for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& q = P.s.crowd.ped[i]; q.on && q.up() && q.role == Role::Civil && !q.riding() && fabsf(q.p.y - P.s.player.p.y) < 2 && flat(q.p, P.s.player.p) < lejos) b = i, lejos = flat(q.p, P.s.player.p);
  return b;
}
static void capitulo1(Partida& P) {
  puts("Capitulo 1: Mateo, con dieciseis anos");
  Session& s = P.s;
  Guardia g;
  auto pega = [&](int i, float t) {              // se le planta delante y le da al boton de siempre
    const float hp = s.crowd.ped[i].hp;
    float menos = hp;
    for (int k = 0; k < (int)(t / DT); ++k) {
      const Ped& q = s.crowd.ped[i];
      const V3 d = q.p - s.player.p;
      Input in;
      if (flat(q.p, s.player.p) > 1.1f) in.held |= 1u << A_FORWARD | 1u << A_RUN;
      s.cam.yaw = atan2f(d.x, d.z);
      if (k % 14 == 0) in.held |= 1u << A_ATTACK, in.pressed |= 1u << A_ATTACK;
      P.frame(in, DT, k % 4 == 0), g.mira(P);
      if (!q.on) break;
      menos = fminf(menos, q.hp);
    }
    return hp - menos;
  };
  int probados = 0, pegados = 0, sabidos = 0, detenido = 0, armas = 0, letal = 0, perseguido = 0, maximo = 0, limpio = 0;
  for (int n = 0; n < 4; ++n) {
    empieza(P, n & 1 ? kEsquina : kCalle, 12, 1200 + n), s.crece(1);
    int v = -1;
    for (int k = 0; k < 30 * 25 && (v = vecino(P, 9)) < 0; ++k) P.frame({}, DT, k % 4 == 0);
    if (v < 0) continue;
    ++probados;
    agente(P, 16), agente(P, 19, Role::Police, 2.2f);
    const V3 de = s.player.p, el = s.crowd.ped[v].p;
    const float dano = pega(v, 7);
    pegados += dano > 0;
    if (!(dano > 0)) printf("       sitio %d: el en (%.1f %.1f), a %.1f m; acaba a %.1f m en (%.1f %.1f), estado %d\n", n, el.x, el.z, flat(de, el), flat(s.player.p, s.crowd.ped[v].p), s.player.p.x, s.player.p.z, (int)s.crowd.ped[v].st);
    sabidos += s.crime.wanted.stars() > 0;
    for (int k = 0; k < 30 * 70 && !s.crime.busted; ++k) {   // corre un rato y al final se queda quieto
      Input in;
      if (k < 240) in.held |= 1u << A_FORWARD | 1u << A_RUN;
      P.frame(in, DT, k % 4 == 0), g.mira(P);
      armas += armados(P), letal += s.crime.amenaza.letal(), maximo = std::max(maximo, s.crime.wanted.stars());
      perseguido += s.crime.wanted.phase == Wanted::Phase::Pursuit;
    }
    detenido += s.crime.busted;
    s.crime.clear(), limpio += !s.crime.wanted.stars() && !s.crime.busted;
  }
  check(probados >= 3 && pegados == probados, "puede pegar a cualquier vecino", "%.0f de %.0f", pegados, probados);
  check(sabidos >= probados - 1, "la policia se entera", "%.0f de %.0f", sabidos, probados);
  check(perseguido > 60, "lo persiguen", "%.0f s", perseguido * DT);
  check(detenido >= probados - 1, "y lo detienen", "%.0f de %.0f", detenido, probados);
  check(limpio == probados, "despues queda libre y sin cuentas en marcha");
  // Con un agente, y con la busqueda al maximo
  empieza(P, kCalle, 13, 1240), s.crece(1);
  const int a = agente(P, 1.6f);
  agente(P, 8, Role::Police, 2);
  s.crowd.ped[a].hp = 300;
  const float quita = pega(a, 6);
  s.crime.sabe(Crime::KnockOutCop), s.crime.sabe(Crime::KnockOutCop), s.crime.wanted.set(5, s.player.p);
  for (int k = 0; k < 30 * 20; ++k) { s.player.health = 100; if (s.crime.busted) s.crime.clear(); P.frame({}, DT, k % 4 == 0), g.mira(P), armas += armados(P), letal += s.crime.amenaza.letal(), maximo = std::max(maximo, s.crime.wanted.stars()); }
  check(quita > 0, "tambien a un agente", "%.0f de dano", quita);
  check(!armas && !letal && maximo <= 3, "nunca le apuntan: tres estrellas y bastones, como mucho", "%.0f armas, %.0f estrellas", armas, maximo);
  // El prologo sigue siendo tranquilo
  empieza(P, kCalle, 12, 1250), s.crece(0);
  int v = -1;
  for (int k = 0; k < 30 * 25 && (v = vecino(P, 9)) < 0; ++k) P.frame({}, DT, k % 4 == 0);
  const float nino = v >= 0 ? pega(v, 4) : 0;
  s.crime.commit(Crime::Assault, s.player.p), P.frame({}), P.frame({});
  check(nino == 0 && !s.crime.wanted.stars(), "en el prologo, con nueve anos, ni peleas ni policia");
  s.crece(2);
  g.dice();
}
int main(int argc, char** argv) {
  if (argc < 2) return puts("prueba_policia CARPETA [parte] [CAPTURAS]"), 2;
  const int part = argc > 2 ? atoi(argv[2]) : -1;
  gFotos = argc > 3 ? argv[3] : nullptr;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  if (part <= 0) decision();
  if (part == 0) return gFail != 0;
  static Partida P(argv[1]);

  void (*const F[])(Partida&) = {leves, graves, pistola, niveles, helicoptero, descenso, calma, capitulo1};
  for (int i = 0; i < 8; ++i) if (part < 0 || part == i + 1) F[i](P);
  printf(gFail ? "%d MAL\n" : "Todo bien\n", gFail);
  return gFail != 0;
}
