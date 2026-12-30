// Armamento: catalogo, inventario, recogida, escondites, armeria (compra, cierre, expulsion, veto) y guardado, con las mismas teclas
// que una persona.   prueba_armas RAIZ [parte 0..5] [CARPETA_DE_CAPTURAS]
#include <algorithm>
#include <memory>
#include "consola.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
struct Banco {
  Consola& C;
  Game& g;
  Session& s;
  const char* dir;
  int n = 0;
  void shot(const char* name) {
    if (!dir) return;
    char b[200];
    C.frame({});
    snprintf(b, sizeof b, "%s/%02d_%s.ppm", dir, n++, name), C.shot(b);
  }
  void play(V3 p, float yaw = 0, float hour = 12) {  // partida nueva, sin mision, en un sitio
    g.newGame();
    g.mis->reset();
    g.go(Screen::Play);
    s.start(p, yaw, hour, 3);
    s.weather.setSky(Sky::Clear, 9), s.weather.snap();
    C.settle();
  }
  void key(uint8_t raw) { Input in; in.rawKey = raw; C.frame(in); }
  void hold(Action a, float sec) { for (int i = 0; i < (int)(sec * 30); ++i) { Input in; in.held = 1u << a, in.pressed = i ? 0 : 1u << a; C.frame(in, i % 10 == 0); } }
  int gear() const { return s.crime.gear; }
  void pick() { C.tap(A_USE); for (int i = 0; i < 150 && (i < 5 || s.player.state == PState::Stoop); ++i) C.frame({}, false); C.wait(.2f); }
  bool through() { C.tap(A_USE); for (int i = 0; i < 240 && s.inside() < 0; ++i) C.frame({}, i % 10 == 0); return C.settle() && s.inside() >= 0; }  // tira de la puerta y entra
};
static const V3 kPlaza{3612, 5, 1900};

static void catalog(Banco& B) {
  puts("Catalogo");
  int per[5] = {}, from[4] = {}, most = 0;
  bool names = true, sane = true;
  for (int i = 0; i < kArms; ++i) {
    const ArmDef& a = kArm[i];
    ++per[i / 10], ++from[(int)a.from];
    Prim p[kMaxPrims];
    most = std::max(most, buildArm(a, p));
    for (int j = 0; j < i; ++j) names &= strcmp(a.name, kArm[j].name) != 0;
    sane &= a.gap >= .1f && a.shots >= 1 && a.shots <= 8 && a.pack > 0 && a.price >= 260;
  }
  check(per[0] == 10 && per[1] == 10 && per[2] == 10 && per[3] == 10 && per[4] == 1 && names && sane, "cuatro familias de diez y la pistola de los agentes, sin nombres repetidos");
  check(from[0] >= 24 && from[1] == Arsenal::kStashes && from[2] == 6 && from[3] == 1, "se consiguen de tres maneras, y la pistola solo de un agente", "%.0f en venta, %.0f escondidas, %.0f de contactos", from[0], from[1], from[2]);
  check(most < kMaxPrims, "las recetas caben", "%.0f piezas como mucho", most);
  // Siluetas distintas: no son cambios de color
  constexpr int W = 150, H = 66;
  static uint8_t m[kArms][W * H];
  for (int k = 0; k < kArms; ++k) {
    Prim p[kMaxPrims];
    const int n = buildArm(kArm[k], p);
    for (int i = 0; i < n; ++i)
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
          const float X = ((float)x - 62) / 125 - p[i].c.x, Y = (30 - (float)y) / 125 - p[i].c.y, c = cosf(p[i].tilt), q = sinf(p[i].tilt), u = X * c + Y * q, v = Y * c - X * q;
          const V3 z = p[i].s;
          m[k][y * W + x] |= p[i].k == Bit::Disc ? u * u + v * v < z.x * z.x / 4 : fabsf(u) < z.x / 2 && fabsf(v) < (p[i].k == Bit::Tube ? z.y + (z.z - z.y) * (u / z.x + .5f) : z.y) / 2;
        }
  }
  float worst = 0;
  int wa = 0, wb = 0;
  for (int a = 0; a < kArms; ++a)
    for (int b = a + 1; b < kArms; ++b) {
      int i = 0, u = 0;
      for (int k = 0; k < W * H; ++k) i += m[a][k] & m[b][k], u += m[a][k] | m[b][k];
      if (const float r = (float)i / (float)u; r > worst) worst = r, wa = a, wb = b;
    }
  printf("       las mas parecidas: %s y %s\n", kArm[wa].name, kArm[wb].name);
  check(worst < .80f, "todas las siluetas son distintas", "coinciden como mucho un %.0f %%", worst * 100);
  // Mallas hechas en la consola
  Forge& F = B.s.people.forge;
  const int was = F.stats.built;
  int nulls = 0, verts = 0;
  bool good = true;
  for (int far = 0; far < 2; ++far)
    for (int i = 0; i < kArms; ++i) {
      for (int k = 0; k < 4; ++k) F.frame();
      const Mesh* q = F.mesh(kFirstArm + i, far);
      if (!q) { ++nulls, printf("       no cabe: %s\n", kArm[i].name); continue; }
      verts = std::max(verts, (int)q->nv);
      for (uint32_t c = 0; c < q->ncl; ++c) {
        const Cluster& k = q->cl[c];
        good &= k.nv <= 200 && k.vofs + k.nv <= q->nv && k.iofs + k.nt * 3u <= q->nidx;
        for (uint32_t t = 0; t < k.nt * 3u; ++t) good &= q->idx[k.iofs + t] < k.nv;
      }
    }
  check(!nulls && good && F.stats.built - was == 2 * kArms, "la consola construye las 41, de cerca y de lejos", "%.0f vertices la mayor; memoria fija de %.0f KB", verts, F.stats.bytes / 1024);
  const double t0 = now();
  for (int r = 0; r < 50; ++r) for (int i = 0; i < kArms; ++i) F.build(F.kept_[0], kFirstArm + i, false);
  printf("       construir una: %.1f us en este PC\n", (now() - t0) * 1000 / (50 * kArms));
  for (int k = 0; k < 4; ++k) F.frame();
  int kept = 0;
  for (int i = 0; i < kArms; ++i) kept += F.mesh(kFirstArm + i, false) != nullptr;
  check(kept == Forge::kKeep, "con todo a la vez no pisa lo que se esta dibujando", "%.0f a la vez", kept);
}

static void inventory(Banco& B) {
  puts("Inventario");
  Session& s = B.s;
  B.play(kPlaza);
  Arsenal& A = s.crime.arsenal;
  const int r = armId(Family::Rifle, 0), m = armId(Family::Smg, 1), e = armId(Family::Shotgun, 1);
  check(!A.bag.count() && !B.gear(), "se empieza sin nada");
  A.give(r, 40, false), A.give(m, 50, false), A.give(e, 16, false);
  check(A.bag.count() == 3 && !B.gear(), "guardar tres no obliga a sacarlas");
  B.C.tap(A_MRIGHT);
  bool lifted = false;
  int t = 0;
  for (; t < 40 && A.busy(); ++t) B.C.frame({}), lifted |= s.player.body.hold.reach > .8f;
  check(B.gear() == r && lifted && s.crime.ammo == 40, "flecha derecha: la mano va a la espalda y vuelve con la primera", "%.2f s", t / 30.f);
  B.C.wait(.5f);
  check(s.player.body.hold.grip > .95f, "la sujeta con las dos manos", "%.2f", s.player.body.hold.grip);
  // Andando: las piernas no se paran al cambiar
  float slow = 9;
  for (int i = 0; i < 60; ++i) {
    Input in;
    in.held = 1u << A_FORWARD;
    if (i == 25) in.held |= 1u << A_MRIGHT, in.pressed = 1u << A_MRIGHT;
    B.C.frame(in, false);
    if (i > 25) slow = fminf(slow, s.player.speed());
  }
  check(B.gear() == m && slow > 1.2f, "cambia sin dejar de andar", "como minimo a %.1f m/s", slow);
  B.C.wait(.3f), B.key(0x20), B.C.wait(1);
  check(B.gear() == e, "tecla 3: la tercera");
  B.key(0x20), B.C.wait(1);
  check(!B.gear() && A.back() == e, "otra vez 3: a la espalda");
  B.C.tap(A_DOWN), B.C.wait(1);
  check(B.gear() == e, "flecha abajo: vuelve a la mano");
  B.C.tap(A_MRIGHT), B.C.wait(1);
  check(!B.gear(), "tras la ultima, manos libres");
  // Cargas: cada una las suyas
  A.select(0), B.C.wait(1);
  for (int i = 0; i < 6; ++i) { Input in; in.held = in.pressed = 1u << A_ATTACK; B.C.frame(in, false); for (int k = 0; k < 8; ++k) B.C.frame({}, false); }
  const int left = s.crime.ammo;
  A.select(1), B.C.wait(1), A.select(0), B.C.wait(1);
  check(left < 40 && s.crime.ammo == left, "cada arma recuerda sus cargas", "%.0f de 40", left);
  A.give(r, 400);
  check(s.crime.ammo == packOf(r) * 3 && A.bag.count() == 3, "repetida: suma cargas, con tope", "%.0f", s.crime.ammo);
  // Todas disparan y aciertan
  s.people01 = s.traffic01 = 0;
  int fired = 0, hit = 0;
  for (int i = 0; i < kArms; ++i) {
    B.s.crime.clear(), A.clear(), s.crowd.clear();
    s.player.place(kPlaza, 0), s.player.health = 100;
    const int id = kFirstArm + i, k = s.crowd.agent(Role::Crew, randomLook(5), s.player.p + V3{0, 0, 6}, PI);
    if (k < 0) continue;
    s.crowd.ped[k].hp = 200;
    A.give(id, packOf(id));
    s.cam.yaw = 0;
    for (int j = 0; j < 3; ++j) B.C.frame({}, false);
    const int a0 = s.crime.ammo;
    for (int j = 0; j < 45; ++j) { Input in; in.held = 1u << A_ATTACK | 1u << A_BLOCK, in.pressed = j % 8 ? 0 : 1u << A_ATTACK; B.C.frame(in, false); }
    fired += s.crime.ammo < a0, hit += s.crowd.ped[k].hp < 200;
    if (s.crime.ammo >= a0 || s.crowd.ped[k].hp >= 200) printf("       %s: cargas %d -> %d, aguante %.0f\n", armName(id), a0, s.crime.ammo, s.crowd.ped[k].hp);
  }
  s.people01 = s.traffic01 = 1;
  check(fired == kArms && hit == kArms, "las 41 disparan y alcanzan a quien se apunta", "%.0f y %.0f", fired, hit);
}

static void pickups(Banco& B) {
  puts("Recoger");
  Session& s = B.s;
  B.play(kPlaza);
  CrimeSystem& K = s.crime;
  Arsenal& A = K.arsenal;
  // Agentes y pandilla: lo que llevan es lo que sueltan
  int same = 0, dropped = 0, tries = 0;
  for (int i = 0; i < 24; ++i) {
    for (auto& b : K.box) if (!b.fixed) b = {};
    s.crowd.clear();
    s.player.place(kPlaza, 0);
    const bool cop = i & 1;
    const int k = cop ? K.police.newOfficer(i & 2 ? Role::Special : Role::Police, s.player.p + V3{1, 0, 8}, PI, -1) : s.crowd.agent(Role::Crew, randomLook(i), s.player.p + V3{1, 0, 8}, PI);
    if (k < 0) continue;
    if (!cop) s.crowd.ped[k].gear = issued(G_PULSE, i, true); else K.wanted.set(3, s.player.p), K.sabe(Crime::Shots), K.amenaza.update(1, {3, true}), s.crowd.ped[k].gear = K.police.tool(s.crowd.ped[k]);   // con permiso para disparar: pistola, o arma larga las unidades especiales
    K.wanted.set(3, s.player.p), B.C.frame({}, false);
    const int had = s.crowd.ped[k].gear;
    same += isArm(had);
    ++tries;
    K.hurtPed(k, 500, {}, kPlayer), K.hurtPed(k, 500, {}, kPlayer), K.hurtPed(k, 500, {}, kPlayer);
    int got = 0;
    for (auto& b : K.box) if (!b.fixed && b.gear) got = b.gear;
    dropped += got == had && got;
    K.wanted.clear();
  }
  check(same == tries && tries >= 20, "agentes y pandilla llevan modelos del catalogo", "%.0f de %.0f", same, tries);
  check(dropped >= tries / 2, "al caer dejan el arma que llevaban", "%.0f de %.0f (no siempre)", dropped, tries);
  // Cogerla con la tecla de siempre
  s.crowd.clear(), s.people01 = s.traffic01 = 0, K.clear(), A.clear(), s.player.place(kPlaza, 0);
  const int id = armId(Family::Shotgun, 1);
  K.drop((uint8_t)id, s.player.p + V3{.6f, 0, .8f}, 9);
  B.C.wait(.2f);
  check(s.prompt().what == Do::Gear, "la ofrece al acercarse");
  B.C.tap(A_USE);
  bool bent = false, early = false;
  for (int i = 0; i < 110; ++i) {
    B.C.frame({}, false);
    bent |= s.player.body.anim == Anim::PickUp;
    early |= i < 12 && B.gear();
    if (s.player.body.anim == Anim::PickUp && s.player.body.t > .7f && s.player.body.t < .74f) B.shot("recoge");
  }
  int lying = 0;
  for (auto& b : K.box) lying += !b.fixed && b.gear;
  check(bent && !early && B.gear() == id && K.ammo == 9 && !lying, "se agacha, la coge y se levanta con ella", "%.0f cargas", K.ammo);
  // Interrumpida: no se pierde ni se duplica
  K.drop((uint8_t)armId(Family::Smg, 0), s.player.p + V3{0, 0, .8f}, 5), B.C.wait(.2f), B.C.tap(A_USE), B.C.wait(.1f);
  s.player.hurt(3, {0, 0, -1}), B.C.wait(1);
  check(A.bag.count() == 1 && K.boxNear(s.player.p) >= 0, "si le pegan a medias, sigue en el suelo");
  // Llena: deja la que llevaba
  A.clear();
  for (int i = 0; i < Bag::kSlots; ++i) A.give(kFirstArm + i, 7 + i, i == 2);
  B.pick();
  bool left = false;
  for (auto& b : K.box) left |= b.gear == kFirstArm + 2 && b.ammo == 9;
  check(A.bag.count() == Bag::kSlots && B.gear() == armId(Family::Smg, 0) && A.bag.find(kFirstArm + 2) < 0 && left, "sin sitio: deja la que llevaba, con sus cargas");
  s.people01 = s.traffic01 = 1;
  // Escondites
  int fine = 0, once = 0;
  for (int i = 0; i < Arsenal::kStashes; ++i) {
    int want;
    const char* where = Arsenal::stashPlace(i, &want);
    A.found = 0, K.clear(), A.clear();
    const auto b0 = K.box[CrimeSystem::kFixed + i];
    if (!b0.gear) { printf("       %s: no esta\n", where); continue; }
    s.go(Session::Go::Place, -1, b0.p + V3{1.1f, 1, 0}, 0), B.C.settle(), B.C.wait(.3f);
    const V3 at = K.box[CrimeSystem::kFixed + i].p;
    V3 q = at;
    GroundHit h;
    const bool ground = s.col.ground(at.x, at.z, at.y + 1, h) && fabsf(h.y - at.y) < .1f && h.n.y > .8f, wet = s.col.water(at.x, at.z, at.y - .05f), blocked = s.col.push(q, .3f, 1.5f) && flat(q, at) > .15f;
    // Se llega andando desde el centro del lugar
    s.player.place(at + V3{1.0f, 0, 0}, 0), B.C.wait(.3f);
    B.pick();
    const bool got = B.gear() == want;
    if (h.y < .3f) printf("       %s: cota %.1f\n", where, h.y);
    if (!ground || wet || blocked || !got) printf("       %s: suelo %d agua %d tapado %d cogida %d (%.0f, %.1f, %.0f) suelo a %.1f\n", where, ground, wet, blocked, got, at.x, at.y, at.z, h.y);
    fine += ground && !wet && !blocked && got;
    if (i < 3) B.shot("escondite");
    K.clear();
    once += !K.box[CrimeSystem::kFixed + i].gear;
  }
  check(fine == Arsenal::kStashes, "los escondites estan en suelo firme y se pueden coger", "%.0f de %.0f", fine, Arsenal::kStashes);
  check(once == Arsenal::kStashes, "cada uno, una sola vez");
  // Contactos
  int gifts = 0;
  for (int i = 0; i < kMissions; ++i)
    if (const int g = Arsenal::gift(i)) A.clear(), A.reward(i), gifts += A.bag.find(g) >= 0 && arm(g).from == From::Gift;
  check(gifts == 6, "seis contactos entregan la suya al acabar su mision", "%.0f", gifts);
}

static void shop(Banco& B) {
  puts("Armeria: comprar");
  Session& s = B.s;
  B.play(kPlaza);
  Armory& M = s.crime.armory;
  Arsenal& A = s.crime.arsenal;
  check(M.poi() >= 0, "esta en el mundo");
  if (M.poi() < 0) return;
  const WPoi& q = s.poi(M.poi());
  static const char* const Z[] = {"Downtown", "Financial", "Residential", "Suburban", "Beach", "Industrial", "Bosque", "Sierra", "Agua", "Parque"};
  s.go(Session::Go::Place, -1, s.outside(q) + V3{0, .5f, 0}, q.yaw), B.C.settle();
  s.go(Session::Go::Place, -1, s.outside(q) + V3{0, .5f, 0}, q.yaw), B.C.settle();
  printf("       %s, en %s (%.0f, %.0f), %s\n", s.poiName(M.poi()), Z[s.world->zoneAt(q.x, q.z)], q.x, q.z, s.street());
  B.C.wait(.5f), B.shot("fachada");
  B.C.tap(A_MAP), B.C.wait(.2f), B.shot("mapa"), B.C.tap(A_CANCEL);
  s.player.place(V3{q.x, q.y, q.z} - V3{sinF(q.yaw), 0, cosF(q.yaw)} * .8f, q.yaw), B.C.wait(.2f);
  check(s.prompt().what == Do::Door && s.prompt().id == M.poi(), "la puerta se ofrece");
  B.through(), B.C.wait(.3f);
  check(s.inside() == M.poi(), "se entra con la tecla de siempre");
  B.shot("dentro");
  int clerk = -1;
  for (uint32_t i = 0; i < s.col.room.d->nspot; ++i) if (s.col.room.spot[i].use == USE_COUNTER) clerk = (int)i;
  const V3 at{s.col.room.spot[clerk].x, 0, s.col.room.spot[clerk].z};
  // Llega andando
  s.cam.yaw = PI;
  for (int i = 0; i < 200 && flat(s.player.p, at) > .8f; ++i) { Input in; in.held = 1u << A_FORWARD; s.cam.yaw = atan2f(at.x - s.player.p.x, at.z - s.player.p.z); B.C.frame(in, false); }
  B.C.wait(.3f);
  check(s.prompt().what == Do::Counter, "se llega andando al mostrador", "a %.1f m", flat(s.player.p, at));
  s.eco.money = 1000;
  B.C.tap(A_USE), B.C.wait(.3f);
  check(B.g.screen == Screen::Shop, "abre el mostrador");
  B.shot("mostrador");
  B.C.tap(A_OK), B.C.wait(.5f), B.shot("fusiles");
  check(B.g.page_ == 1, "familias");
  B.C.tap(A_OK), B.C.wait(.2f);
  check(!A.bag.count() && s.eco.money == 1000, "sin dinero bastante no se compra");
  for (int i = 0; i < 9 && !A.bag.count(); ++i) B.C.tap(A_DOWN), B.C.tap(A_OK);
  B.C.wait(.3f), B.shot("comprada");
  int id = 0;
  for (auto& k : A.bag.slot) if (k.id) id = k.id;
  check(A.bag.count() == 1 && id && s.eco.money == 1000 - priceOf(id) && arm(id).from == From::Shop, "compra una que si puede pagar", "%.0f $ y quedan %.0f $", id ? priceOf(id) : 0, s.eco.money);
  const int money = s.eco.money;
  B.C.tap(A_OK), B.C.wait(.2f);
  check(s.eco.money == money, "la misma no se vende dos veces");
  // Con dinero: solo hay a la venta lo que toca
  s.eco.money = 99999;
  int bought = 0, wrong = 0;
  for (int i = 0; i < kArms; ++i) { A.clear(); const bool ok = M.serve(kFirstArm + i); bought += ok, wrong += ok != (kArm[i].from == From::Shop); }
  check(!wrong && bought >= 24, "las escondidas y las regaladas no estan en venta", "%.0f a la venta", bought);
  A.clear();
  for (int i = 0; i < Bag::kSlots; ++i) A.give(kFirstArm + 20 + i, 5);
  const int full = s.eco.money;
  check(!M.serve(kFirstArm) && s.eco.money == full, "sin sitio no cobra");
  B.C.tap(A_CANCEL), B.C.wait(.2f);
  const int cost = A.refillCost();
  A.refill();
  bool top = cost > 0;
  for (auto& k : A.bag.slot) top &= k.ammo == packOf(k.id) * 3;
  check(top && !A.refillCost(), "cargas para todo", "%.0f $", cost);
  while (B.g.screen == Screen::Shop && B.C.frames < 90000) B.C.tap(A_CANCEL);
  B.C.wait(.2f);
  check(B.g.screen == Screen::Play && !s.cam.forced, "vuelve a la partida");
}

static bool enter(Banco& B) {
  Session& s = B.s;
  B.play(kPlaza);
  s.eco.money = 5000;
  s.go(Session::Go::Enter, s.crime.armory.poi());
  if (!B.C.settle()) return false;
  B.C.wait(.3f);
  s.player.p = {.4f, 0, -1.5f}, s.player.yaw = s.cam.yaw = PI;
  B.C.wait(.2f);
  return s.inside() == s.crime.armory.poi();
}
static void incident(Banco& B) {
  puts("Armeria: incidente");
  Session& s = B.s;
  Armory& M = s.crime.armory;
  Arsenal& A = s.crime.arsenal;
  check(enter(B), "dentro, ante el mostrador");
  const int money = s.eco.money;
  using Sc = Armory::Scene;
  uint32_t seen = 0;
  bool forced = false, control = false;
  float back = 0;
  int frames = 0, stars = 0;
  bool shown[8] = {};
  for (; frames < 30 * 25; ++frames) {
    Input in;
    in.held = M.scene_ <= Sc::Alarm && s.inside() >= 0 && frames % 10 == 0 ? 1u << A_ATTACK : 0, in.pressed = in.held;
    if (M.scene_ > Sc::Alarm) in.held |= 1u << A_FORWARD | 1u << A_RUN;  // los mandos no deben servir
    const V3 was = s.player.p;
    B.C.frame(in, true);
    seen |= 1u << (int)M.scene_;
    if (M.scene_ > Sc::Alarm && M.scene_ != Sc::Leave) forced |= s.cam.forced, control |= s.player.state == PState::Foot && !s.moving();
    if (M.scene_ == Sc::Street) back += flat(was, s.player.p);
    stars = std::max(stars, s.crime.wanted.stars());
    const int k = (int)M.scene_;
    if (k && !shown[k] && M.t_ > (k == 7 ? .5f : k == 6 ? .45f : k == 3 ? .5f : .2f)) shown[k] = true, B.shot("incidente");
    if (seen >> (int)Sc::Lying & 1 && !M.busy() && s.player.state == PState::Foot) break;
  }
  check(M.stats.knocked == 1 && M.memo.incidents == 1, "el vendedor queda fuera de combate");
  check((seen & 0xFE) == 0xFE, "lo agarran, lo llevan a la puerta, lo empujan y cae en la calle", "%.1f s en total", frames / 30.f);
  check(forced && !control, "la escena manda en la camara y en el protagonista");
  check(s.inside() < 0 && !s.cam.forced && s.player.health > 60, "acaba fuera, de pie y entero", "salud %.0f; trastabilla %.1f m", s.player.health, back);
  check(!A.bag.count() && s.eco.money == money, "ni armas ni dinero por ello");
  int near = 0;
  for (auto& b : s.crime.box) near += b.gear && !b.fixed;
  check(!near, "no aparece nada en el suelo");
  check(stars >= 2, "la policia acude", "%.0f estrellas", stars);
  int units = 0;
  for (int i = 0; i < 30 * 25; ++i) { B.C.frame({}, i % 15 == 0); s.player.health = 100; units = std::max(units, s.crime.police.stats.units + s.crime.police.stats.officers); if (s.crime.holds()) break; }
  check(units > 0, "llegan patrullas o agentes", "%.0f", units);
  // Cerrada
  s.crime.wanted.clear(), s.crime.police.standDown(), s.crime.clear();
  const WPoi& q = s.poi(M.poi());
  s.go(Session::Go::Place, -1, V3{q.x, q.y + .3f, q.z} - V3{sinF(q.yaw), 0, cosF(q.yaw)} * .8f, q.yaw), B.C.settle(), B.C.wait(.3f);
  check(M.closed() && s.prompt().what == Do::Closed, "la persiana esta echada");
  s.player.p = s.player.p - V3{sinF(q.yaw), 0, cosF(q.yaw)} * 3.2f, B.C.wait(.3f), B.shot("cerrada");
  s.player.place(V3{q.x, q.y, q.z} - V3{sinF(q.yaw), 0, cosF(q.yaw)} * .8f, q.yaw), B.C.wait(.2f);
  B.C.tap(A_USE), B.C.wait(1);
  check(s.inside() < 0 && !M.serve(kFirstArm), "no se entra ni se compra");
  // Guardado con la tienda cerrada
  auto d = std::make_unique<SaveData>();
  B.g.capture(*d);
  check(d->shopClosed > 0 && d->shopIncidents == 1, "queda en la partida");
  // Pasan las horas
  s.weather.setHour(s.weather.hour());
  const float open = M.memo.closed;
  s.weather.setDay((int)(open / 24)), s.weather.setHour(fmodf(open, 24) + .1f), B.C.wait(.3f);
  if (s.crime.wanted.stars() || s.crime.holds()) printf("       (lo han reconocido: %d estrellas)\n", s.crime.wanted.stars());
  s.crime.wanted.clear(), s.crime.cases.settle(s.hero), s.crime.police.standDown(), B.C.wait(.1f);
  check(!M.closed() && s.prompt().what == Do::Door, "reabre a las doce horas de juego", "cerrada %.0f, ofrece %.0f, estado %.0f", M.closed(), (int)s.prompt().what, (int)s.player.state);
  B.through(), B.C.wait(.3f);
  s.player.p = {.4f, 0, -1.3f}, B.C.wait(.2f);
  const int un = B.g.s->dialogo.stats.dichas;
  B.C.tap(A_USE), B.C.wait(.5f), B.shot("veto");
  check(s.inside() == M.poi() && B.g.screen == Screen::Play && M.stats.refused == 1, "pero el vendedor se acuerda y no atiende");
  check(B.g.s->dialogo.stats.dichas > un, "se lo dice de viva voz");
  M.memo.grudge[s.hero] = 0, B.C.wait(2.2f), B.C.tap(A_USE), B.C.wait(.2f);
  check(B.g.screen == Screen::Shop, "pasado el enfado vuelve a vender");
}
static void incident2(Banco& B) {
  puts("Armeria: otras maneras");
  Session& s = B.s;
  Armory& M = s.crime.armory;
  // Apuntar basta; y si se va por su pie, no hay empujon
  check(enter(B), "dentro");
  s.crime.arsenal.give(armId(Family::Rifle, 0), 20);
  for (int i = 0; i < 90 && !M.busy(); ++i) { Input in; in.held = 1u << A_BLOCK; B.C.frame(in, true); if (i == 25) B.shot("apunta"); }
  check(M.busy() && !M.closed() && M.refuses(), "apuntar hace saltar la alarma, sin cerrar la tienda", "alarma %.0f, cerrada %.0f, veto %.0f", M.busy(), M.closed(), M.refuses());
  s.go(Session::Go::Leave, -1), B.C.settle(), B.C.wait(.5f);
  check(!M.busy() && s.player.state == PState::Foot && s.inside() < 0 && !s.cam.forced, "si sale por su pie, la escena se corta");
  // Otro protagonista: con el no hay cuentas pendientes
  s.hero ^= 1;
  check(!M.refuses(), "el veto es de quien lo hizo");
  s.hero ^= 1;
  // Desde rincones: siempre acaba en la calle
  int out = 0, tries = 0;
  float worst = 0;
  for (V3 p : {V3{-3.4f, 0, 2.2f}, V3{3.9f, 0, 2.4f}, V3{-3.6f, 0, -3.2f}, V3{3.8f, 0, -1.2f}, V3{0, 0, 3.4f}}) {
    ++tries;
    if (!enter(B)) continue;
    s.player.p = p;
    M.staff(), M.alarm();
    int i = 0;
    for (; i < 30 * 20 && (M.busy() || s.player.state != PState::Foot); ++i) B.C.frame({}, i % 12 == 0);
    const WPoi& q = s.poi(M.poi());
    const bool ok = s.inside() < 0 && !M.busy() && flat(s.player.p, {q.x, 0, q.z}) < 7;
    if (!ok) printf("       desde (%.1f, %.1f): dentro %d escena %d a %.1f m\n", p.x, p.z, s.inside(), (int)M.scene_, flat(s.player.p, {q.x, 0, q.z}));
    out += ok, worst = fmaxf(worst, i / 30.f);
  }
  check(out == tries, "desde cualquier rincon acaba en la calle", "%.0f de %.0f; la mas larga, %.1f s", out, tries, worst);
}
static void saves(Banco& B) {
  puts("Guardado");
  Session& s = B.s;
  Game& g = B.g;
  Arsenal& A = s.crime.arsenal;
  B.play(kPlaza);
  g.mis->done = 0x3FF;
  A.give(armId(Family::Rifle, 3), 33), A.give(armId(Family::Projector, 6), 8, false), A.found = 5;
  s.other.bag.slot[0].id = armId(Family::Smg, 9), s.other.bag.slot[0].ammo = 21, s.other.bag.now = 0;
  s.crime.armory.memo = {40, {80, 0}, 2};
  check(g.saveSlot(3, false), "guarda"), B.C.wait(1.5f);
  g.newGame(), g.mis->reset(), B.C.wait(1);
  check(!A.bag.count() && !A.found && !s.crime.armory.memo.incidents, "una partida nueva empieza de cero");
  g.toMenu(), B.C.wait(.5f);
  check(g.loadSlot(3) && B.C.settle(), "carga"), B.C.wait(.5f);
  check(A.bag.count() == 2 && B.gear() == armId(Family::Rifle, 3) && s.crime.ammo == 33 && A.bag.slot[1].ammo == 8, "vuelven las armas, las cargas y la que llevaba en la mano");
  check(s.other.bag.count() == 1 && s.other.bag.slot[0].ammo == 21, "y las del otro protagonista");
  check(A.found == 5 && s.crime.armory.memo.incidents == 2 && fabsf(s.crime.armory.memo.grudge[0] - 80) < .01f, "y los escondites y la memoria del vendedor");
  s.swapHero(), B.C.settle(), B.C.wait(.3f);
  check(B.gear() == armId(Family::Smg, 9) && s.other.bag.count() == 2, "al cambiar de protagonista, cada uno lo suyo");
  // Partida anterior al inventario
  auto d = std::make_unique<SaveData>();
  g.capture(*d);
  for (auto& a : d->arms) a = {};
  d->hero[d->who].gear = G_PULSE, d->hero[d->who].ammo = 11;
  g.restore(*d), B.C.settle(), B.C.wait(.3f);
  check(B.gear() == G_PULSE && s.crime.ammo == 11 && A.bag.count() == 1, "una partida antigua conserva su equipo");
  // Datos absurdos
  Rng r(5);
  bool sane = true;
  for (int k = 0; k < 300; ++k) {
    Bag b;
    for (auto& q : b.slot) q.id = (uint8_t)r.i(256), q.ammo = (uint16_t)r.i(65536);
    b.now = (int8_t)(r.i(256) - 128);
    if (b.now >= Bag::kSlots) b.now = 7;
    A.set(b);
    for (auto& q : A.bag.slot) sane &= !q.id || (carriable(q.id) && q.ammo <= packOf(q.id) * 3);
    sane &= A.bag.now >= -1 && A.bag.now < Bag::kSlots && (A.bag.now < 0 ? !B.gear() : B.gear() == A.bag.slot[A.bag.now].id);
  }
  check(sane, "300 mochilas absurdas no rompen nada");
  A.set({}), s.crime.gear = G_BURST, s.crime.ammo = 9, B.C.wait(.1f);
  check(A.bag.count() == 1 && A.bag.now == 0, "si otro sistema pone algo en la mano, se incorpora");
  A.set({}), A.give(armId(Family::Rifle, 0), 40), A.give(armId(Family::Shotgun, 1), 9, false), A.give(G_BATON, 0, false);
  const Bag his = s.other.bag;
  g.bust(), B.C.settle(), B.C.wait(.3f);
  bool dry = true, same = true;
  for (int i = 0; i < Bag::kSlots; ++i) dry &= !A.bag.slot[i].ammo, same &= his.slot[i].id == s.other.bag.slot[i].id && his.slot[i].ammo == s.other.bag.slot[i].ammo;
  check(A.bag.count() == 3 && A.bag.find(armId(Family::Rifle, 0)) >= 0 && A.bag.find(armId(Family::Shotgun, 1)) >= 0, "una detencion no quita las armas", "%.0f de 3", A.bag.count());
  check(dry && !B.gear() && !s.crime.ammo, "pero si todas las cargas, y amanece con las manos libres");
  check(same, "las del otro protagonista no se tocan");
  A.select(0), B.C.wait(1);
  check(B.gear() == armId(Family::Rifle, 0) && !s.crime.ammo && A.refillCost() > 0, "se puede sacar descargada y rellenar en la armeria", "%.0f $", A.refillCost());
}
// Capturas de las posturas; solo con carpeta
static void poses(Banco& B) {
  if (!B.dir) return;
  Session& s = B.s;
  B.play(kPlaza, .6f);
  s.people01 = s.traffic01 = 0, s.crowd.clear();
  Arsenal& A = s.crime.arsenal;
  A.give(armId(Family::Rifle, 0), 40), A.give(armId(Family::Shotgun, 0), 12, false), A.give(armId(Family::Smg, 0), 48, false);
  s.cam.yaw = s.player.yaw + PI - .5f, s.cam.zoom = .75f, s.cam.pitch = -.05f;
  B.C.wait(1.5f), B.shot("reposo");
  s.cam.yaw = s.player.yaw + .7f, B.C.wait(.2f), B.shot("espalda");
  for (int k = 0; k < 3; ++k) {
    A.select(k), B.C.wait(1.2f);
    for (int i = 0; i < 25; ++i) { Input in; in.held = 1u << A_BLOCK; B.C.frame(in, i > 20); }
    s.cam.forced = true;
    const V3 p = s.player.p, f{sinF(s.player.yaw), 0, cosF(s.player.yaw)}, d{f.z, 0, -f.x};
    s.cam.manual = Camera{p + d * -1.9f + f * 1.2f + V3{0, 1.45f, 0}, p + V3{0, 1.15f, 0} + f * .25f, 48, .1f, 400};
    for (int i = 0; i < 2; ++i) { Input in; in.held = 1u << A_BLOCK; B.C.frame(in); }
    if (B.dir) { char b[200]; snprintf(b, sizeof b, "%s/%02d_apunta.ppm", B.dir, B.n++), B.C.shot(b); }
    for (int i = 0; i < 20; ++i) { Input in; in.held = 1u << A_FORWARD; B.C.frame(in, false); s.cam.manual = Camera{s.player.p + d * -2.1f + f * 1.2f + V3{0, 1.35f, 0}, s.player.p + V3{0, 1.f, 0} + f * .1f, 48, .1f, 400}; }
    B.C.frame({}), B.shot("anda");
    s.cam.forced = false;
  }
  A.select(0);
  for (int i = 0; i < 8; ++i) B.C.frame({});
  B.shot("saca");
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_armas RAIZ [parte] [CAPTURAS]"), 1;
  static Consola C(v[1]);
  if (!C.begin()) return puts("no arranca"), 1;
  Banco B{C, C.g, *C.g.s, n > 3 ? v[3] : nullptr};
  static void (*const P[])(Banco&) = {catalog, inventory, pickups, shop, incident, incident2, saves, poses};
  const int part = n > 2 ? atoi(v[2]) : -1;
  for (int i = 0; i < 8; ++i) if (part < 0 || part == i) P[i](B);
  puts(gFail ? "MAL" : "Armamento: bien");
  return gFail != 0;
}
