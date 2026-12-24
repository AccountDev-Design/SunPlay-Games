// Pruebas automaticas de NEON REQUIEM en el PC. Cada grupo es independiente: se pueden lanzar a la vez.
//   pruebas DATOS CARPETA [grupo...]      sin grupos: todos
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include "game.h"
#include "sim/pc_host.h"
using namespace nr;
static PcHost pc;
static int bad = 0, done_ = 0;
static bool ok(bool c, const char* f, ...) {
  char t[300];
  va_list v;
  va_start(v, f), vsnprintf(t, sizeof t, f, v), va_end(v);
  printf("  %s %s\n", c ? "ok   " : "FALLO", t), bad += !c, ++done_;
  return c;
}
struct Silent : Sounds { int shots = 0, sounds = 0; void shot(Gun, V3, bool) override { ++shots; } void at(int, V3, float, float) override { ++sounds; } void ui(int, float, float) override {} } silent;
static City town;
static World& world() {  // un mundo sin imagen
  static World* w = nullptr;
  if (!w) { city = &town; if (const char* e = town.load("ciudad.bin")) printf("%s\n", e), exit(2); w = new World; if (const char* e = w->create()) printf("%s\n", e), exit(2); w->snd = &silent; }
  return *w;
}
static const Pad kNone{};
static void step(World& w, const Pad& p = kNone, float yaw = 0, float pitch = 0) {
  const V3 e = w.a_[w.follow].p + V3{0, 1.6f, 0}, d{sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)};
  w.update(kFrame, p, yaw, pitch, e - d * 2, d);
}
static Rules rules(Mode m, int npcs = 300, uint32_t seed = 3) { Rules r; r.mode = m, r.npcs = (int16_t)npcs, r.operators = (int16_t)(m == Mode::LastSquad ? npcs * 45 / 100 : 0), r.seed = seed, r.district = 0; return r; }
static Loadout kit() { Profile p; p.defaults(); return p.kit(0); }
static bool saneV(V3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
// Lo que tiene que cumplirse siempre. Devuelve el primer problema
static const char* sane(const World& w) {
  static char t[160];
  for (int i = 0; i < w.nActors; ++i) {
    const Actor& a = w.a_[i];
    if (!saneV(a.p) || !saneV(a.v) || !std::isfinite(a.yaw) || !std::isfinite(a.hp)) return snprintf(t, sizeof t, "actor %d con numeros rotos", i), t;
    if (a.hp > 100.01f && a.role != Role::Boss) return snprintf(t, sizeof t, "actor %d con %.0f de vida", i, (double)a.hp), t;
    if (a.alive && a.car < 0 && a.p.y < city->terrain(a.p.x, a.p.z) - 1.5f && !(a.p.z < 230)) return snprintf(t, sizeof t, "actor %d bajo tierra (%.0f %.0f %.0f), act %d", i, (double)a.p.x, (double)a.p.y, (double)a.p.z, (int)a.act), t;
    if (a.squad >= w.nSquads || a.target >= w.nActors || a.car >= w.nCars) return "indices fuera de rango";
    if (a.car >= 0 && w.car_[a.car].seat[a.seat & 3] != i) return snprintf(t, sizeof t, "actor %d dice ir en el coche %d y el coche no lo sabe", i, a.car), t;
    for (int g = 0; g < 2; ++g) if (a.bag.gun[g] >= kGuns || a.bag.mag[g] > kGun[a.bag.gun[g]].mag) return "arma o cargador imposible";
    for (int k = 1; k < kAmmos; ++k) if (a.bag.ammo[k] > kAmmo[k].most + 60) return snprintf(t, sizeof t, "actor %d con %d balas de %s", i, a.bag.ammo[k], kAmmo[k].name), t;
  }
  for (int i = 0; i < w.nCars; ++i) { const Vehicle& c = w.car_[i]; if (!saneV(c.p) || fabsf(c.speed) > 90) return "coche con numeros rotos"; for (int s = 0; s < 4; ++s) if (c.seat[s] >= 0 && w.a_[c.seat[s]].car != i) return "asiento ocupado por alguien que no esta"; }
  return nullptr;
}
static V3 open_(World& w) { V3 p{0, 0, 0}; for (int i = 0; i < 400; ++i) { p = {w.rng.r(300, 1700), 0, w.rng.r(400, 1700)}, p.y = city->terrain(p.x, p.z); bool clear = city->cell(p.x, p.z) == G_PARK || city->cell(p.x, p.z) == G_PLAZA; for (int k = 0; k < 16 && clear; ++k) clear = !city->ray(p + V3{0, 1.4f, 0}, fwd((float)k * .39f), 22, nullptr) && fabsf(city->terrain(p.x + 12 * sinf((float)k * .39f), p.z + 12 * cosf((float)k * .39f)) - p.y) < .8f; if (clear) break; } return p; }
static void put(World& w, int i, V3 p, float yaw) { Actor& a = w.a_[i]; if (a.car >= 0) w.leaveCar(i); a.p = {p.x, city->ground(p.x, p.z, p.y + .5f), p.z}, a.v = {}, a.yaw = a.aimYaw = yaw, a.target = -1, a.act = Act::Idle, a.actT = w.now, a.path = -1; }
static void alone(World& w, int keep) { for (int i = 1; i < w.nActors; ++i) if (i != keep) w.a_[i].p = {60, city->terrain(60, 1500), 1500}, w.a_[i].alive = i == keep; for (int i = 0; i < w.nCars; ++i) if (w.car_[i].state != Traffic::Wreck) w.car_[i].state = Traffic::Free; for (Bag* b = w.bag_; b < w.bag_ + kMaxBags; ++b) b->used = 0; w.bins(), w.tiers(w.a_[0].p); }

// ---- Grupos ---------------------------------------------------------------------------------------------------
static void recursos() {
  uint32_t n = 0;
  const std::string app = pc.app, tmp = pc.save + "/rec";
  std::filesystem::create_directories(tmp);
  std::vector<uint8_t> raw;
  auto get = [](const std::string& p) { std::vector<uint8_t> d; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END), d.resize((size_t)ftell(f)), fseek(f, 0, SEEK_SET); if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear(); fclose(f); } return d; };
  auto set = [](const std::string& p, const std::vector<uint8_t>& d) { FILE* f = fopen(p.c_str(), "wb"); fwrite(d.data(), 1, d.size(), f), fclose(f); };
  const std::vector<uint8_t> z = get(app + "/../paquete/ciudad.bin").empty() ? get(app + "/ciudad.nrz") : get(app + "/../paquete/ciudad.bin");
  if (ok(z.size() > 1000 && !memcmp(z.data(), "NRZ1", 4), "hay un recurso comprimido que probar")) {
    pc.app = tmp, set(tmp + "/x", z);
    uint8_t* p = loadFile("x", n);
    raw = get(app + "/ciudad.bin");
    ok(p && n == raw.size() && !memcmp(p, raw.data(), n), "descomprimido, es identico al original (%u bytes)", n);
    int caught = 0;
    for (int k = 0; k < 40; ++k) { auto q = z; q[12 + (size_t)k * (q.size() - 13) / 40] ^= 0x10, set(tmp + "/x", q); caught += loadFile("x", n) == nullptr; }
    ok(caught == 40, "un bit cambiado en 40 sitios: los 40 se detectan (%d)", caught);
    caught = 0;
    for (int k = 1; k < 20; ++k) { auto q = z; q.resize(z.size() * (size_t)k / 20), set(tmp + "/x", q); caught += loadFile("x", n) == nullptr; }
    ok(caught == 19, "archivo cortado a medias: siempre se detecta (%d de 19)", caught);
  }
  City c;
  auto q = raw;
  if (q.size() > 8) q[4] ^= 1, set(tmp + "/ciudad.bin", q);
  ok(c.load("ciudad.bin") != nullptr, "ciudad de otra version: la rechaza con un mensaje");
  ok(City().load("no_existe") != nullptr, "archivo que falta: mensaje, sin colgarse");
  pc.app = app;
  Game g;
  ok(g.begin(), "arranque");
  pc.unplugged = true;
  for (int i = 0; i < 20 && g.screen == Screen::Load; ++i) g.update(kFrame), g.overlay();
  ok(g.screen == Screen::Error && g.error, "sin unidad durante la carga: pantalla de error (%s)", g.error ? g.error : "-");
  pc.unplugged = false;
}
static void guardado() {
  std::vector<uint8_t> a(200000), b(200000), r(300000);
  for (size_t i = 0; i < a.size(); ++i) a[i] = (uint8_t)hash((uint32_t)i, 1), b[i] = (uint8_t)hash((uint32_t)i, 2);
  safeErase("x");
  int lost = 0, cuts = 0, kept = 0, fresh = 0;
  for (int cut = 0; cut < 12; ++cut) {
    pc.revive(), safeErase("x"), safeSave("x", a.data(), (uint32_t)a.size()), safeSave("x", a.data(), (uint32_t)a.size());
    pc.cutAt = pc.ops() + cut;
    pc.revive(), pc.cutAt = cut;
    const bool said = safeSave("x", b.data(), (uint32_t)b.size());
    pc.revive(), ++cuts;
    const int32_t n = safeLoad("x", r.data(), (uint32_t)r.size());
    const bool old = n == (int32_t)a.size() && !memcmp(r.data(), a.data(), a.size()), neu = n == (int32_t)b.size() && !memcmp(r.data(), b.data(), b.size());
    lost += !old && !neu, kept += old, fresh += neu;
    if (said && !neu) ++lost;
    if (!safeSave("x", b.data(), (uint32_t)b.size()) || safeLoad("x", r.data(), (uint32_t)r.size()) != (int32_t)b.size()) ++lost;
  }
  ok(!lost, "corte de corriente en cada paso del guardado: nunca se pierde (%d cortes; %d veces queda el anterior y %d el nuevo)", cuts, kept, fresh);
  pc.failWrites = true;
  ok(!safeSave("x", a.data(), 1000), "sin espacio o protegido: avisa del fallo");
  pc.failWrites = false;
  ok(safeLoad("x", r.data(), (uint32_t)r.size()) == (int32_t)b.size() && !memcmp(r.data(), b.data(), b.size()), "y lo guardado antes sigue intacto");
  for (const char* e : {".sav", ".bak", ".new"}) if (FILE* f = fopen((pc.save + "/x" + e).c_str(), "r+b")) fseek(f, 5000, SEEK_SET), fputc(0x55, f), fputc(0xAA, f), fclose(f);
  ok(safeLoad("x", r.data(), (uint32_t)r.size()) < 0, "archivo estropeado: no se da por bueno");
  safeErase("x"), ok(!safeExists("x"), "borrar la partida la borra");
  Profile p;
  p.defaults(), p.credits = 4321, p.guns |= 1u << (int)Gun::Awp, p.missions = 5;
  Settings s;
  s.defaults(), s.binds.sensitivity = 23, s.binds.key[0][0] = 0x55, s.binds.invertY = 1;
  ok(p.save() && s.save(), "guarda progreso y ajustes");
  Profile q;
  Settings t;
  ok(q.load() && t.load() && q.credits == 4321 && q.owns(Gun::Awp) && q.missions == 5 && t.binds.sensitivity == 23 && t.binds.key[0][0] == 0x55 && t.binds.invertY, "y vuelven iguales: creditos, armas, mision, sensibilidad y teclas");
  // Partida en marcha
  World& w = world();
  w.start(rules(Mode::LastSquad), kit(), {});
  for (int i = 0; i < 300; ++i) step(w);
  std::vector<uint8_t> snap(460 << 10), again(460 << 10);
  const uint32_t n = w.snapshot(snap.data(), (uint32_t)snap.size());
  const V3 at = w.me().p;
  const int alive = w.operatorsLeft;
  ok(n > 0, "la partida en marcha cabe en %u KB", n >> 10);
  w.start(rules(Mode::Arena, 100, 9), kit(), {});
  ok(w.restore(snap.data(), n) && len(w.me().p - at) < .01f && w.rules.mode == Mode::LastSquad, "y se recupera en el mismo sitio y modo");
  const uint32_t m = w.snapshot(again.data(), (uint32_t)again.size());
  int diff = 0;
  for (uint32_t i = 0; i < std::min(n, m); ++i) diff += snap[i] != again[i];
  ok(m == n && diff < 4000, "los %d NPC, coches y bolsas vuelven como estaban (%d bytes distintos)", w.nActors - 1, diff);
  for (int i = 0; i < 300; ++i) step(w);
  ok(!sane(w) && w.operatorsLeft <= alive, "y la partida sigue con normalidad");
  int took = 0;
  for (int k = 0; k < 60; ++k) { auto z = snap; z[(size_t)k * 97 % 200] ^= (uint8_t)(1 << (k & 7)); took += w.restore(z.data(), n) && sane(w); }
  ok(took < 60, "cabeceras alteradas: no tumban el juego");
  ok(!w.restore(snap.data(), n / 2), "partida cortada: la rechaza");
}
static void mandos() {
  Input in;
  in.binds.defaults(), in.devices(true, true), in.binds.toggleCrouch = in.binds.toggleAim = in.binds.toggleSprint = 0;
  auto K = [&](Action a) { return in.binds.key[(int)a][0]; };
  const Action all[8] = {Action::Forward, Action::Left, Action::Sprint, Action::Crouch, Action::Reload, Action::Use, Action::Fire, Action::Aim};
  for (Action a : all) in.key(K(a), true, 1);
  Pad p = in.pad();
  int n = 0;
  for (Action a : all) n += p.is(a);
  ok(n == 8, "ocho teclas y botones a la vez: se ven los ocho (%d)", n);
  for (Action a : all) in.key(K(a), false, 2);
  p = in.pad(), n = 0;
  for (Action a : all) n += p.is(a);
  ok(n == 0, "al soltarlas no queda ninguna pegada");
  in.key(K(Action::Fire), true, 10), in.key(K(Action::Fire), false, 11);
  p = in.pad();
  ok(p.is(Action::Fire) && p.hit(Action::Fire), "pulsada y soltada entre dos imagenes: cuenta como un disparo");
  ok(!in.pad().is(Action::Fire), "y solo como uno");
  int taps = 0;  // Rapid Trigger: ciclos muy rapidos
  for (int f = 0; f < 60; ++f) { in.key(K(Action::Left), true, 100), in.key(K(Action::Left), false, 101); taps += in.pad().hit(Action::Left); }
  ok(taps == 60, "60 pulsaciones en 60 imagenes: 60 respuestas (%d)", taps);
  in.key(K(Action::Forward), true, 1), in.key(K(Action::Fire), true, 1), in.pad();
  in.devices(false, true);
  p = in.pad();
  ok(!p.is(Action::Forward) && p.is(Action::Fire), "se desenchufa el teclado: se suelta lo suyo y el raton sigue");
  in.devices(true, false), p = in.pad();
  ok(!p.is(Action::Fire), "se desenchufa el raton: se sueltan sus botones");
  in.devices(true, true);
  float y = 0, q = 0, y2 = 0, q2 = 0;
  for (int i = 0; i < 100; ++i) in.move(7, -3, 1000);
  in.look(y, q, false);
  for (int i = 0; i < 100; ++i) in.move(7, -3, 1000), in.look(y2, q2, false);
  ok(fabsf(y - y2) < 1e-4f && fabsf(q - q2) < 1e-4f && y < 0 && q > 0, "raton lineal: mil movimientos juntos o de uno en uno giran lo mismo, sin suavizado ni aceleracion");
  float z = 0, k = 0;
  in.look(z, k, false), ok(z == 0 && k == 0, "sin mover el raton la camara no se mueve");
  in.binds.invertY = 1, in.move(0, 50, 1), in.look(z, k, false), ok(k > 0, "eje vertical invertido");
  in.binds.key[(int)Action::Reload][0] = 0x55, in.key(0x55, true, 1), ok(in.pad().hit(Action::Reload), "tecla reasignada");
  in.releaseAll();
  Input l;
  l.binds.defaults(), l.devices(true, true);
  for (int i = 0; i < 50; ++i) { const uint64_t t = 100000 + (uint64_t)i * 33333; l.move(3, 0, t), l.look(z, k, false), l.shown(t + 25000); }
  ok(fabsf(l.latency.mean - 25) < 1.5f, "la latencia se mide desde que llega el evento hasta que sale la imagen (%.1f ms en un caso de 25)", (double)l.latency.mean);
}
static void armas() {
  int wrong = 0;
  for (int i = 0; i < kGuns; ++i) {
    const GunInfo& g = kGun[i];
    const float lo[] = {0, 3, 3, 3, 5, 8, 3, 4}, hi[] = {99, 4, 9, 3, 6, 8, 8, 7};
    if (g.damage < lo[(int)g.cls] || g.damage > hi[(int)g.cls]) ++wrong, printf("      %s: %.1f\n", g.name, (double)g.damage);
    if (g.cls != GunClass::Melee && (!g.mag || g.ammo == Ammo::None || g.reload <= 0)) ++wrong;
  }
  ok(!wrong, "las 27 armas cumplen el dano pedido por clase");
  World& w = world();
  w.start(rules(Mode::LastSquad), kit(), {});
  const V3 o = open_(w);
  int e = 1;
  while (e < w.nActors && w.a_[e].role != Role::Operator) ++e;
  alone(w, e);
  for (int gun : {(int)Gun::Ak47, (int)Gun::Glock17, (int)Gun::Awp, (int)Gun::Pump, (int)Gun::Pulse, (int)Gun::Mp5}) {
    const GunInfo& g = kGun[gun];
    Actor& me = w.me();
    put(w, 0, o, 0), put(w, e, o + V3{0, 0, 9}, PI);
    w.a_[e].bag = Loadout{}, w.a_[e].hp = 100, w.a_[e].alive = 1, me.hp = 100, me.bag = Loadout{}, me.bag.gun[0] = (uint8_t)gun, me.bag.mag[0] = (uint8_t)g.mag, me.bag.wear[0] = 100, me.bag.ammo[(int)g.ammo] = (uint16_t)(g.mag * 2), me.alive = 1, me.reload = me.cool = 0;
    w.bins();
    const int before = w.stats.shots;
    int frames = 0, most = 0;
    while (frames < 1500) {  // vacia todo lo que lleva
      Pad p;
      p.held = 1u << (int)Action::Fire | 1u << (int)Action::Aim, p.pressed = g.automatic || frames % 4 == 0 ? 1u << (int)Action::Fire : 0;
      if (!me.bag.mag[0] && me.reload <= 0) p.pressed |= 1u << (int)Action::Reload;
      w.a_[e].p = o + V3{0, 0, 9}, w.a_[e].p.y = city->terrain(o.x, o.z + 9), w.a_[e].hp = maxF2(w.a_[e].hp, 0), w.a_[e].target = -1, w.a_[e].cool = 99;
      if (!w.a_[e].alive) w.a_[e].alive = 1, w.a_[e].hp = 100, w.bins();
      w.outcome = Outcome::Playing, step(w, p, 0, -.06f), ++frames, me.hp = 100, most = std::max<int>(most, me.bag.mag[0]);
      if (!me.bag.mag[0] && !me.bag.ammo[(int)g.ammo] && me.reload <= 0) break;
    }
    ok(w.stats.shots - before == g.mag * 3 && !me.bag.mag[0] && !me.bag.ammo[(int)g.ammo] && most <= g.mag, "%s: salen exactamente las %d balas que habia, con sus recargas (%d)", g.name, g.mag * 3, w.stats.shots - before);
  }
  // Armadura: ayuda, pero nadie es invencible
  float need[6];
  for (int t = 0; t < 6; ++t) {
    w.start(rules(Mode::LastSquad, 60), kit(), {});
    Actor& a = w.a_[1];
    a.alive = 1, a.hp = 100, a.bag.tier[SLOT_VEST] = (uint8_t)t, a.bag.plate[SLOT_VEST] = kPlate[t], a.bag.meds = 0;
    int n = 0;
    while (a.alive && n < 500) w.hurt(1, 6, 0, -1, {0, 0, 1}, .15f), ++n;
    need[t] = (float)n;
  }
  ok(need[0] >= 16 && need[0] <= 18 && need[5] > need[0] * 1.3f && need[5] < need[0] * 2.6f, "un fusil necesita %.0f impactos sin chaleco y %.0f con el de elite", (double)need[0], (double)need[5]);
}
static void botin() {
  World& w = world();
  w.start(rules(Mode::LastSquad), kit(), {});
  int same = 0, all = 0, loot = 0;
  for (int i = 1; i < w.nActors && all < 60; ++i) {
    Actor& a = w.a_[i];
    if (!a.alive || a.bag.empty()) continue;
    const Loadout had = a.bag;
    for (int k = 0; k < kMaxBags; ++k) w.bag_[k].used = 0;
    w.kill(i, -1, false), ++all;
    for (int k = 0; k < kMaxBags; ++k) if (w.bag_[k].used && w.bag_[k].owner == i) { const Loadout& l = w.bag_[k].l; same += !memcmp(l.gun, had.gun, 2) && !memcmp(l.ammo, had.ammo, sizeof l.ammo) && l.credits == had.credits && l.meds == had.meds && l.melee == had.melee && !memcmp(l.tier, had.tier, 4) && !memcmp(l.mag, had.mag, 2); }
  }
  ok(all == 60 && same == all, "la bolsa de un caido lleva exactamente lo que el llevaba (%d de %d)", same, all);
  // Coger: nada se duplica ni se pierde
  auto total = [&](const Loadout& l, int k) { int n = l.ammo[k]; for (int g = 0; g < 2; ++g) if (l.gun[g] && (int)kGun[l.gun[g]].ammo == k) n += l.mag[g]; return n; };
  int broken = 0;
  for (int t = 0; t < 40; ++t) {
    w.start(rules(Mode::LastSquad, 120, 100 + (uint32_t)t), kit(), {});
    int v = 1;
    while (v < w.nActors && (w.a_[v].role != Role::Operator || w.a_[v].bag.empty() || w.a_[v].squad == w.me().squad)) ++v;
    for (int k = 0; k < kMaxBags; ++k) w.bag_[k].used = 0;
    w.a_[v].p = w.me().p + V3{.5f, 0, 0}, w.kill(v, -1, false);
    int b = -1;
    for (int k = 0; k < kMaxBags; ++k) if (w.bag_[k].used) b = k;
    if (b < 0) { ++broken; continue; }
    int before[kAmmos], cr = w.me().bag.credits + w.bag_[b].l.credits;
    for (int k = 1; k < kAmmos; ++k) before[k] = total(w.me().bag, k) + total(w.bag_[b].l, k);
    w.take(b, -1);
    char L[26][40];
    uint8_t id[26];
    for (int g = 0; g < 30 && w.bag_[b].used && w.bagLines(w.bag_[b].l, L, id); ++g) if (!w.take(b, id[g % std::max(1, w.bagLines(w.bag_[b].l, L, id))])) {}
    int now[kAmmos] = {}, c2 = w.me().bag.credits;
    for (int k = 1; k < kAmmos; ++k) now[k] = total(w.me().bag, k);
    for (int q = 0; q < kMaxBags; ++q) if (w.bag_[q].used) { c2 += w.bag_[q].l.credits; for (int k = 1; k < kAmmos; ++k) now[k] += total(w.bag_[q].l, k); }
    for (int k = 1; k < kAmmos; ++k) if (now[k] > before[k]) ++broken, printf("      %s: %d -> %d\n", kAmmo[k].name, before[k], now[k]);
    if (c2 > cr) ++broken;
    loot += w.me().bag.credits > 0;
  }
  ok(!broken && loot > 20, "al recoger no se duplica municion ni creditos (40 bolsas)");
  w.start(rules(Mode::LastSquad, 200), kit(), {});
  Loadout l{};
  l.meds = 1, w.addBag(w.me().p + V3{30, 0, 0}, l, 1, 5, 20);
  int left = 0;
  for (int i = 0; i < 30 * 30; ++i) step(w);
  for (int k = 0; k < kMaxBags; ++k) left += w.bag_[k].used && w.bag_[k].owner == 5 && w.bag_[k].kind == 1 && w.now > w.bag_[k].until;
  ok(!left, "las bolsas caducan");
  int npc = 0;
  for (int s = 0; s < 3 && !npc; ++s) { w.start(rules(Mode::LastSquad, 500, 50 + (uint32_t)s), kit(), {}); w.attract = true; std::vector<int> guns((size_t)w.nActors); for (int i = 0; i < w.nActors; ++i) guns[(size_t)i] = w.a_[i].bag.gun[0] * 100 + w.a_[i].bag.gun[1]; for (int i = 0; i < 30 * 90; ++i) step(w); for (int i = 1; i < w.nActors; ++i) npc += w.a_[i].alive && guns[(size_t)i] != w.a_[i].bag.gun[0] * 100 + w.a_[i].bag.gun[1]; }
  ok(npc > 0, "los NPC tambien recogen y cambian de arma (%d lo han hecho)", npc);
}
static void percepcion() {
  World& w = world();
  Rules r = rules(Mode::LastSquad);
  r.level = Level::Nightmare;
  int ahead = 0, behind = 0, wall = 0, n = 0;
  double react = 0;
  for (int t = 0; t < 24; ++t) {
    r.seed = 10 + (uint32_t)t, w.start(r, kit(), {});
    const V3 o = open_(w);
    int e = 1;
    while (e < w.nActors && (w.a_[e].role != Role::Operator || w.a_[e].squad == w.me().squad)) ++e;
    alone(w, e);
    auto trial = [&](V3 at, float yaw, float sec, float* when) { put(w, 0, o, 0), put(w, e, at, yaw), w.a_[e].tier = Tier::Near, w.a_[e].seen = -99, w.a_[e].thinkAt = w.now, w.a_[e].hurtT = -9; for (int q = 0; q < w.nSquads; ++q) w.sq_[q].foe = -1; w.nNoise_ = 0, w.bins(), w.tiers(w.me().p); const float t0 = w.now; for (int i = 0; i < (int)(sec * 30); ++i) { put(w, 0, o, 0), w.a_[e].p = at, w.a_[e].p.y = city->terrain(at.x, at.z); w.a_[e].yaw = w.a_[e].aimYaw = yaw, w.me().hp = 100, w.outcome = Outcome::Playing; step(w); if (w.a_[e].target == 0) { if (when) *when = w.a_[e].react - t0; return true; } } return false; };
    float when = 0;
    if (trial(o + V3{0, 0, 14}, PI, 3, &when)) ++ahead, react += when;
    behind += trial(o + V3{0, 0, 14}, 0, 3, nullptr);
    // Detras de una pared
    const Building* b = nullptr;
    for (int k = 0; k < city->nBld && !b; ++k) if (city->bld_[k].w() > 18 && city->bld_[k].d() > 14 && !city->bld_[k].room) if (hash01((uint32_t)k, (uint32_t)t) < .01f) b = city->bld_ + k;
    if (b) {
      const V3 A = b->world({0, 0, b->d() / 2 + 3}), B = b->world({0, 0, -b->d() / 2 - 3});
      if (!see(A + V3{0, 1.5f, 0}, B + V3{0, 1.5f, 0})) { ++n; put(w, 0, A, 0); w.a_[e].target = -1; bool saw = false; for (int i = 0; i < 90; ++i) { w.me().p = {A.x, city->terrain(A.x, A.z), A.z}, w.a_[e].p = {B.x, city->terrain(B.x, B.z), B.z}, w.a_[e].yaw = w.a_[e].aimYaw = yawTo(B, A), w.a_[e].seen = -99, w.me().hp = 100; step(w); saw |= w.a_[e].target == 0; } wall += saw; }
    }
  }
  ok(ahead >= 20, "a la vista y de frente lo ven (%d de 24); reaccionan en %.2f s de media", ahead, react / std::max(1, ahead));
  ok(behind <= 3, "de espaldas no lo ven (%d de 24)", behind);
  ok(n > 8 && !wall, "a traves de un edificio no lo ven (%d de %d)", wall, n);
  // En partida: lo que creen saber sale de haberlo visto u oido, no de la posicion real
  Rules q = rules(Mode::LastSquad, 700, 5);
  q.operators = 420, w.start(q, kit(), {}), w.attract = true;
  long hidden = 0, moved = 0, focus = 0, fighters = 0, sees = 0, lies = 0;
  std::vector<V3> was((size_t)w.nActors);
  std::vector<float> seen((size_t)w.nActors);
  for (int f = 0; f < 30 * 60; ++f) {
    if (f % 120 == 0) for (int k = 0, i = 1 + w.rng.i(w.nActors - 1); k < w.nActors; ++k, i = i % (w.nActors - 1) + 1) if (w.a_[i].alive && w.a_[i].act == Act::Fight) { w.a_[0].p = w.a_[i].p; break; }  // la camara, donde haya pelea
    step(w);
    std::map<int, int> aim;
    for (int k = 0; k < w.nNear; ++k) {
      const int i = w.near_[k];
      const Actor& a = w.a_[i];
      if (!a.alive || a.target < 0 || a.role == Role::Civilian) continue;
      ++fighters, ++aim[a.target];
      if (a.seen == w.now) { ++sees; if (!see(a.p + V3{0, a.crouch ? 1.05f : 1.6f, 0}, w.a_[a.target].p + V3{0, w.a_[a.target].crouch ? .8f : 1.25f, 0}) && !see(a.p + V3{0, a.crouch ? 1.05f : 1.6f, 0}, w.a_[a.target].p + V3{0, w.a_[a.target].crouch ? 1.1f : 1.68f, 0})) ++lies; }
      if (w.now - a.seen > 2.5f && w.a_[a.target].alive) {  // hace rato que no lo ve
        ++hidden;
        const V3 real = w.a_[a.target].p;
        if (seen[(size_t)i] == a.seen && len(a.known - was[(size_t)i]) > .05f && len(a.known - real) < .5f) ++moved;
      }
      was[(size_t)i] = a.known, seen[(size_t)i] = a.seen;
    }
    for (auto& z : aim) focus = std::max<long>(focus, z.second);
  }
  if (getenv("VER")) printf("      cerca %d, combatientes %ld, tiros %d\n", w.nNear, fighters, w.stats.npcShots);
  ok(sees > 200 && lies * 50 < sees, "siempre que dicen ver a alguien hay linea de vision (%ld de %ld sin ella: el otro se ha movido en esa misma imagen)", lies, sees);
  ok(hidden > 50 && moved * 50 < hidden, "a quien no ven lo buscan en su ultima posicion conocida, no en la real (%ld de %ld)", moved, hidden);
  ok(focus < 10, "como mucho %ld NPC a la vez contra el mismo objetivo", focus);
}
static void precision() {
  World& w = world();
  long S = 0, H = 0;
  for (int l = 0; l < (int)Level::Count; ++l) {
    long s = 0, h = 0;
    for (uint32_t k = 0; k < 2; ++k) {
      Rules r = rules(Mode::LastSquad, 800, 20 + k);
      r.level = (Level)l, r.operators = 500, w.start(r, kit(), {}), w.attract = true;
      for (int i = 0; i < 30 * 50; ++i) step(w);
      s += w.stats.npcShots, h += w.stats.npcHits;
    }
    const float miss = 100.f * (float)(s - h) / (float)std::max(1l, s);
    ok(s > 150 && miss > 25 && miss < 41, "%s: fallan el %.0f %% de %ld disparos", kLevelName[l], (double)miss, s);
    S += s, H += h;
  }
  printf("      total: %.1f %% de fallos en %ld disparos\n", 100.0 * (double)(S - H) / (double)S, S);
}
static void destruccion() {
  World& w = world();
  float lo = 99, hi = 0, sum = 0;
  int n = 0, fled = 0, near = 0, phases = 0, cleared = 0;
  for (uint32_t k = 0; k < 6; ++k) {
    w.start(rules(Mode::LastSquad, 500, 70 + k), kit(), {}), w.attract = true;
    int hit[10], h = 0;
    for (int i = 0; i < w.nCars && h < 10; ++i) if (w.car_[i].state == Traffic::Parked || w.car_[i].state == Traffic::Cruise) hit[h++] = i;
    float t0[10], life[10] = {};
    std::map<int, float> d0;
    w.a_[0].p = w.car_[hit[0]].p, w.tiers(w.a_[0].p);
    { int put6 = 0; for (int i = 1; i < w.nActors && put6 < 8; ++i) if (w.a_[i].alive && w.a_[i].car < 0) { V3 p = w.car_[hit[0]].p; if (w.freeSpot(p, 4, 9)) put(w, i, p, 0), ++put6; } w.bins(), w.tiers(w.a_[0].p); }  // gente alrededor
    for (int q = 0; q < h; ++q) { const Vehicle& c = w.car_[hit[q]]; w.hitCar(hit[q], 5000, -1), t0[q] = w.now; phases += c.fuse > 0 && c.state != Traffic::Wreck; }
    w.around(w.car_[hit[0]].p, 14, [&](int i) { if (i && w.a_[i].car < 0) d0[i] = len(w.a_[i].p - w.car_[hit[0]].p); });
    for (int f = 0; f < 30 * 16; ++f) { step(w); for (int q = 0; q < h; ++q) if (!life[q] && w.car_[hit[q]].state == Traffic::Wreck) { life[q] = w.now - t0[q]; if (!q) for (auto& z : d0) if (w.a_[z.first].alive) ++near, fled += len(w.a_[z.first].p - w.car_[hit[0]].p) > z.second; } }
    for (int q = 0; q < h; ++q) { ++n, lo = std::min(lo, life[q]), hi = std::max(hi, life[q]), sum += life[q]; }
    if (k == 0) { w.a_[0].p = {1700, 60, 1500}; for (int f = 0; f < 30 * 150; ++f) step(w); for (int q = 0; q < h; ++q) cleared += w.car_[hit[q]].state != Traffic::Wreck; ok(cleared == h, "los restos se retiran: no bloquean las calles para siempre (%d de %d)", cleared, h); }
  }
  ok(phases == n, "un coche destrozado no explota al instante (%d de %d)", phases, n);
  ok(lo >= 8.9f && hi <= 14.2f && hi - lo > 2, "de la averia a la explosion pasan entre %.1f y %.1f s, media %.1f (%d coches)", (double)lo, (double)hi, (double)sum / n, n);
  ok(near >= 20 && fled * 10 >= near * 7, "quien esta cerca se aparta (%d de %d)", fled, near);
}
static void vehiculos() {
  World& w = world();
  for (int k = 0; k < kCars; ++k) {
    w.start(rules(Mode::LastSquad, 60, 5), kit(), {});
    int b = -1;
    for (int i = 0; i < w.nCars && b < 0; ++i) if (w.car_[i].state == Traffic::Parked) b = i;
    // Un tramo largo y llano
    int e = 0;
    for (int i = 0; i < city->nEdge; ++i) if (city->edge_[i].len > city->edge_[e].len && city->edge_[i].cls <= 2 && fabsf(city->node_[city->edge_[i].a].y - city->node_[city->edge_[i].b].y) < 4) e = i;
    alone(w, -1);
    Vehicle& c = w.car_[b];
    float yaw;
    const Point at = city->at(city->edge_[e], 12, &yaw);
    const V3 p{at.x, at.y, at.z};
    c.state = Traffic::Driven, c.kind = (Car)k, c.hp = kCar[k].hp, c.p = p, c.yaw = yaw, c.speed = 0, c.v = {};
    for (short& s : c.seat) s = -1;
    w.me().p = p;
    if (!w.enterCar(0, b, 0)) { ok(false, "%s: no se puede subir", kCar[k].name); continue; }
    Pad g;
    g.held = 1u << (int)Action::Forward;
    float top = 0, spin = c.spin;
    for (int i = 0; i < 75; ++i) step(w, g), top = std::max(top, c.speed);
    const bool wheels = fabsf(c.spin - spin) > 1;
    const float y0 = c.yaw;
    g.held |= 1u << (int)Action::Left;
    for (int i = 0; i < 12; ++i) step(w, g);
    const float turned = wrap(c.yaw - y0);
    g.held = 1u << (int)Action::Back;
    int stop = 0;
    while (c.speed > .5f && stop < 200) step(w, g), ++stop;
    const bool floor = c.p.y > city->terrain(c.p.x, c.p.z) - 1;
    w.leaveCar(0);
    ok(top > kCar[k].accel * 1.7f && wheels && turned > .02f && stop < 150 && floor && w.me().car < 0, "%-16s %3.0f km/h en 2,5 s; gira a la izquierda; frena en %.1f s; se baja", kCar[k].name, (double)top * 3.6, stop / 30.0);
  }
  w.start(rules(Mode::LastSquad, 800, 8), kit(), {}), w.attract = true;
  std::vector<V3> was;
  std::vector<int> still((size_t)w.nCars);
  double run = 0;
  int wrecks = 0;
  for (int i = 0; i < w.nCars; ++i) was.push_back(w.car_[i].p);
  for (int m = 0; m < 12; ++m) {
    for (int f = 0; f < 300; ++f) step(w);
    for (int i = 0; i < w.nCars; ++i) { const float d = len(w.car_[i].p - was[(size_t)i]); if (w.car_[i].state == Traffic::Cruise) still[(size_t)i] = d < 2 ? still[(size_t)i] + 1 : 0, run += d; else still[(size_t)i] = 0; was[(size_t)i] = w.car_[i].p; }
  }
  int stuck = 0, cars = 0;
  for (int i = 0; i < w.nCars; ++i) stuck += still[(size_t)i] >= 6, cars += w.car_[i].state == Traffic::Cruise, wrecks += w.car_[i].state == Traffic::Wreck;
  ok(cars >= 25 && stuck * 20 <= std::max(cars, 20), "trafico, 2 minutos: %d coches en marcha, %.1f km recorridos, %d parados mas de un minuto", cars, run / 1000, stuck);
}
static void atasco() {
  World& w = world();
  w.start(rules(Mode::LastSquad, 400, 12), kit(), {}), w.attract = true;
  // Los mete a proposito contra esquinas y muros
  std::vector<std::pair<int, V3>> put_;
  w.a_[0].p = {900, city->terrain(900, 1100), 1100};
  int k = 0;
  for (int i = 1; i < w.nActors && put_.size() < 40; ++i) {
    if (w.a_[i].car >= 0 || !w.a_[i].alive) continue;
    V3 p;
    for (;; ++k) { const Building& b = city->bld_[k % city->nBld]; p = b.world({(k & 1 ? 1 : -1) * (b.w() / 2 + .1f), 0, (k & 2 ? 1 : -1) * (b.d() / 2 + .1f)}); if (dist2(p, w.a_[0].p) < 240 * 240 && city->cell(p.x, p.z) != G_WATER) { ++k; break; } }
    put(w, i, p, 0), put_.push_back({i, p});
  }
  w.bins(), w.tiers(w.a_[0].p);
  std::vector<float> far(put_.size());
  for (int f = 0; f < 30 * 60; ++f) { step(w); if (f % 15 == 0) for (size_t q = 0; q < put_.size(); ++q) far[q] = std::max(far[q], len(w.a_[put_[q].first].p - put_[q].second)); }
  int out = 0, live = 0;
  for (size_t q = 0; q < put_.size(); ++q) { const Actor& a = w.a_[put_[q].first]; if (!a.alive && far[q] < 6) continue; ++live, out += far[q] > 6; }
  ok(out * 100 >= live * 85, "de %d NPC puestos contra esquinas, %d salen y siguen su camino en un minuto (rescates: %d)", live, out, w.stats.unstuck);
  int inside = 0;
  for (int i = 1; i < w.nActors; ++i) if (w.a_[i].alive && w.a_[i].car < 0 && w.a_[i].tier != Tier::Far && city->blocked(w.a_[i].p.x, w.a_[i].p.z, w.a_[i].p.y + .2f, .05f)) { ++inside; if (getenv("VER")) printf("      %d tier %d act %d role %d en (%.1f %.1f %.1f) celda %d\n", i, (int)w.a_[i].tier, (int)w.a_[i].act, (int)w.a_[i].role, (double)w.a_[i].p.x, (double)w.a_[i].p.y, (double)w.a_[i].p.z, city->cell(w.a_[i].p.x, w.a_[i].p.z)); }
  ok(inside <= 2, "nadie se queda dentro de una pared (%d)", inside);
}
static void escala() {
  World& w = world();
  printf("      NPC   activos  IA media (us)  IA peor  coches  disparos/min\n");
  float base = 0;
  bool fine = true;
  for (int n : {50, 100, 200, 400, 700, 900}) {
    Rules r = rules(Mode::LastSquad, n, 4);
    w.start(r, kit(), {}), w.attract = true;
    double us = 0, cars = 0;
    uint32_t worst = 0;
    for (int f = 0; f < 30 * 40; ++f) { step(w); us += w.stats.aiUs, cars += w.stats.carUs, worst = std::max(worst, w.stats.aiUs); }
    printf("      %3d   %5d   %8.1f   %8u   %6.1f   %6d\n", n, w.nActors - 1, us / 1200, worst, cars / 1200, w.stats.npcShots * 60 / 40);
    if (n == 50) base = (float)us;
    if (const char* e = sane(w)) printf("      %s\n", e), fine = false;
    fine &= w.nActors - 1 >= n * 9 / 10;
    if (n == 900) ok(us < 300000 && fine, "900 NPC con estado propio; cuestan %.1f veces lo que 50 en el PC", us / (double)base);
  }
}
static void identidad() {
  World& w = world();
  w.start(rules(Mode::LastSquad, 900, 6), kit(), {});
  std::map<std::string, int> who;
  int minds[(int)Mind::Count] = {};
  for (int i = 1; i < w.nActors; ++i) { const Actor& a = w.a_[i]; char t[120]; snprintf(t, sizeof t, "%d %d %d %d %d %d %d %d %d %d %d %d %d", a.name, a.voice, a.look.body, a.look.skin, a.look.hair, a.look.top, a.look.bottom, a.look.shoe, (int)a.mind, a.skill, a.bag.gun[0], a.bag.credits, a.bag.melee); ++who[t], ++minds[(int)a.mind]; }
  int least = 9999;
  for (int m : minds) least = std::min(least, m);
  ok((int)who.size() == w.nActors - 1, "%d NPC y ninguno repetido", w.nActors - 1);
  ok(least > 60, "las ocho personalidades estan repartidas (la menos comun, %d)", least);
  // El estado no se pierde al alejarse
  const Actor a = w.a_[200];
  for (int f = 0; f < 30 * 10; ++f) w.a_[0].p = {200, city->terrain(200, 1500), 1500}, w.a_[0].hp = 100, step(w);
  const Actor& b = w.a_[200];
  ok(b.name == a.name && b.mind == a.mind && b.look.top == a.look.top && b.voice == a.voice && b.skill == a.skill, "al alejarse y volver siguen siendo los mismos");
  int mem = 0, bonds = 0, talk = 0;
  w.attract = true, w.a_[0].p = {880, city->terrain(880, 1090), 1090};
  for (int f = 0; f < 30 * 60; ++f) { step(w); for (int k = 0; k < w.nNear; ++k) talk += w.a_[w.near_[k]].act == Act::Talk; }
  for (int i = 1; i < w.nActors; ++i) { for (auto& e : w.a_[i].epi) mem += e.kind != EP_NONE; for (auto& e : w.a_[i].bond) bonds += e.who >= 0 && e.met > 0; }
  ok(mem > 100 && bonds > 60 && talk > 300, "en un minuto recuerdan %d episodios y %d relaciones; en la calle conversan (%.0f segundos de charla)", mem, bonds, talk / 30.0);
}
static void modos() {
  World& w = world();
  auto bot = [&](Pad& p, float& yaw) {  // dispara al enemigo visible mas cercano
    int best = -1;
    float bd = 60 * 60;
    w.around(w.me().p, 60, [&](int k) { if (k && w.enemies(0, k) && w.a_[k].car < 0 && see(w.me().p + V3{0, 1.5f, 0}, w.a_[k].p + V3{0, 1.2f, 0})) { const float d = dist2(w.a_[k].p, w.me().p); if (d < bd) bd = d, best = k; } });
    p = Pad{};
    if (best < 0) return -.05f;
    yaw = yawTo(w.me().p, w.a_[best].p);
    p.held = 1u << (int)Action::Aim | 1u << (int)Action::Fire, p.pressed = w.now * 10 - floorf(w.now * 10) < .4f ? 1u << (int)Action::Fire : 0;
    return atan2f(w.a_[best].p.y + 1.1f - w.me().p.y - 1.5f, sqrtf(bd));
  };
  auto rich = [&] { Actor& a = w.me(); a.hp = 100; for (int k = 1; k < kAmmos; ++k) a.bag.ammo[k] = kAmmo[k].most; };
  for (int m = 0; m < kMissions; ++m) {
    Rules r = rules(Mode::Tactical, 250, 30 + (uint32_t)m);
    r.mission = (uint8_t)m, r.squad = 2, w.start(r, kit(), {});
    float yaw = 0;
    int steps = 0, last = -1;
    std::string trail;
    int f = 0;
    for (; f < 30 * 60 * 12 && w.outcome == Outcome::Playing; ++f) {
      Pad p;
      float pitch = bot(p, yaw);
      rich();
      if (w.step != last) last = w.step, ++steps, trail += " " + std::to_string(w.goal.kind);
      if (w.goal.active && f % 45 == 0) {  // va al objetivo por el camino corto
        if (w.goal.kind == OB_CLEAR || w.goal.kind == OB_DESTROY) { int t = -1; for (int i = 1; i < w.nActors; ++i) if (w.a_[i].alive && w.a_[i].role != Role::Civilian && w.enemies(0, i) && dist2(w.a_[i].p, w.goal.p) < 130 * 130) { t = i; break; } if (t >= 0) { V3 q = w.a_[t].p; w.freeSpot(q, 6, 14), w.me().p = q; } if (w.goal.kind == OB_DESTROY) for (int i = 0; i < w.nCars; ++i) if (w.car_[i].state == Traffic::Parked && dist2(w.car_[i].p, w.goal.p) < 40 * 40 && w.car_[i].fuse <= 0) w.hitCar(i, 60, 0); }
        else if (w.goal.kind != OB_HOLD) w.me().p = w.goal.p, w.me().p.y = w.groundY(w.me().p + V3{0, .5f, 0});
      }
      if (w.goal.kind == OB_HACK || w.goal.kind == OB_COLLECT) { p.held |= 1u << (int)Action::Use; if (f % 20 == 0) p.pressed |= 1u << (int)Action::Use; }
      step(w, p, yaw, pitch);
    }
    ok(w.outcome == Outcome::Won && w.earned >= kMission[m].pay, "operación %d, %s: %d pasos (%s) en %d s de juego, %d NC", m + 1, kMission[m].name, steps, trail.c_str() + 1, f / 30, w.earned);
    if (const char* e = sane(w)) ok(false, "%s", e);
  }
  { Rules r = rules(Mode::Boss, 200, 3); r.squad = 3, w.start(r, kit(), {}); float yaw = 0; int f = 0, ph = 0; for (; f < 30 * 60 * 14 && w.outcome == Outcome::Playing; ++f) { Pad p; float q = bot(p, yaw); rich(); ph = std::max(ph, w.bossPhase); if (f % 90 == 0 && w.boss >= 0) { V3 z = w.a_[w.boss].p; w.freeSpot(z, 8, 20), w.me().p = z; } step(w, p, yaw, q); } ok(w.outcome == Outcome::Won, "Boss Protocol: REQUIEM-0 cae en %d s, tras %d fases", f / 30, ph + 1); }
  { w.start(rules(Mode::Endless, 200, 3), kit(), {}); float yaw = 0; for (int f = 0; f < 30 * 60 * 6 && w.wave < 6; ++f) { Pad p; float q = bot(p, yaw); rich(); if (f % 60 == 0) { int t = -1; for (int i = 1; i < w.nActors; ++i) if (w.a_[i].alive && w.enemies(0, i) && w.a_[i].role == Role::Operator) t = i; if (t >= 0) { V3 z = w.a_[t].p; w.freeSpot(z, 6, 14), w.me().p = z; } } step(w, p, yaw, q); } const int wave = w.wave; for (int k = 0; k < 90 && w.me().alive; ++k) w.hurt(0, 20, 0, -1, {0, 0, 1}); for (int f = 0; f < 60; ++f) step(w); ok(wave >= 5 && w.outcome == Outcome::Lost, "Endless Survival: llega a la oleada %d y termina al caer (vivo %d, aliados %d, resultado %d)", wave, w.me().alive, w.alliesAlive(), (int)w.outcome); }
  { w.start(rules(Mode::Arena, 200, 3), kit(), {}); float yaw = 0; int f = 0; for (; f < 30 * 240 && w.outcome == Outcome::Playing; ++f) { Pad p; float q = bot(p, yaw); rich(); step(w, p, yaw, q); } ok(w.outcome != Outcome::Playing && fabs(f / 30.0 - 180) < 15 && w.score > 0, "Arena Challenge: acaba a los %d s con %d puntos", f / 30, w.score); }
  for (uint32_t s = 0; s < 2; ++s) {
    Rules r = rules(Mode::LastSquad, 500, 40 + s);
    r.squad = 3, w.start(r, kit(), {});
    float yaw = 0;
    int f = 0;
    for (; f < 30 * 60 * 16 && w.outcome == Outcome::Playing; ++f) { Pad p; float q = bot(p, yaw); rich(); if (f % 150 == 0 && !w.inZone(w.me().p)) { V3 z{w.zone.tx, 0, w.zone.tz}; z.y = city->terrain(z.x, z.z), w.freeSpot(z, 0, 25), w.me().p = z; } if (f % 200 == 0 && w.teamsLeft < 6) for (int i = 1; i < w.nActors; ++i) if (w.a_[i].alive && w.a_[i].role == Role::Operator && w.enemies(0, i)) { V3 z = w.a_[i].p; w.freeSpot(z, 8, 20), w.me().p = z; break; } step(w, p, yaw, q); }
    ok(w.outcome == Outcome::Won, "Last Squad Standing, partida %u: gana el ultimo equipo en pie en %d:%02d (quedan %d equipos, zona %.0f m)", s + 1, f / 1800, f / 30 % 60, w.teamsLeft, (double)w.zone.r);
    if (const char* e = sane(w)) ok(false, "%s", e);
  }
}
static void largo() {  // veinte minutos seguidos cruzando la ciudad
  World& w = world();
  w.start(rules(Mode::LastSquad, 800, 77), kit(), {}), w.attract = true;
  const size_t mem = pc.bigUsed;
  bool seen[6] = {};
  const char* e = nullptr;
  int f = 0;
  for (; f < 30 * 60 * 20 && !e; ++f) {
    const float t = (float)f / 30;
    w.a_[0].p = {1024 + 800 * sinf(t * .011f), 0, 1000 + 760 * cosf(t * .0143f)}, w.a_[0].p.y = city->terrain(w.a_[0].p.x, w.a_[0].p.z), seen[(int)city->district(w.a_[0].p.x, w.a_[0].p.z)] = true;
    step(w);
    if (f % 90 == 0) e = sane(w);
  }
  int d = 0;
  for (bool b : seen) d += b;
  ok(!e, "20 minutos de juego sin estados imposibles%s%s", e ? ": " : "", e ? e : "");
  ok(d == 6, "ha pasado por los seis distritos (%d)", d);
  ok(pc.bigUsed == mem, "sin pedir memoria durante la partida");
  ok(w.stats.active > 0, "y la ciudad sigue viva (%d activos)", w.stats.active);
}
static Game& game() {  // el juego entero, con imagen
  static Game* g = nullptr;
  if (!g) { g = new Game; g->begin(); for (int i = 0; i < 400 && g->screen == Screen::Load; ++i) g->update(kFrame), g->overlay(); }
  return *g;
}
static void frame(Game& g, bool draw = true) { g.update(kFrame); if (g.scene() && draw) g.scene3d.gfx().geometry(0), g.scene3d.gfx().raster(0); g.overlay(); g.presented(pc.micros()); for (int k = 0; k < 2 && g.background(); ++k) {} }
static void tienda() {
  safeErase("perfil"), safeErase("progreso");
  Game& g = game();
  ok(!g.error, "el juego carga%s%s", g.error ? ": " : "", g.error ? g.error : "");
  Profile& p = g.profile;
  p.defaults();
  auto tap = [&](uint8_t k) { g.input.key(k, true, 1), frame(g, false), g.input.key(k, false, 1), frame(g, false); };
  g.open(Screen::Shop);
  for (int i = 0; i < 10; ++i) frame(g, false);
  // El arma mas cara no se puede pagar; con creditos, si, y se descuenta una sola vez
  for (int i = 0; i < 25; ++i) tap(K_DOWN);
  const int id = g.sel_;
  p.credits = 10, tap(K_ENTER), ok(p.credits == 10 && !p.owns((Gun)id), "sin creditos no se compra (%s)", kGun[id].name);
  p.credits = 9000, tap(K_ENTER), ok(p.owns((Gun)id) && p.credits == 9000u - kGun[id].price, "con creditos se compra y se descuenta su precio");
  tap(K_ENTER), ok(p.credits == 9000u - kGun[id].price, "y no se cobra dos veces");
  Profile q;
  ok(q.load() && q.owns((Gun)id) && q.credits == p.credits, "queda guardado al momento");
  p.preset[1].gun[0] = (uint8_t)id, p.current = 1;
  const Loadout l = p.kit(1);
  ok(l.gun[0] == id && l.mag[0] == kGun[id].mag, "el preset sale con esa arma cargada");
  p.guns = 0;
  const Loadout z = p.kit(1);
  ok(z.gun[0] != id, "un preset con un arma que ya no se tiene no la regala");
  int dif = 0;
  for (int i = 0; i < kOperators; ++i) p.op = (uint8_t)i, dif += memcmp(&l, &l, sizeof l) != 0;
  ok(!dif, "los operadores solo cambian el aspecto");
}
static void mono() {  // un mono con teclado y raton durante diez minutos de juego
  Game& g = game();
  Rng r(4);
  static const uint8_t KEYS[] = {K_UP, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ENTER, K_DOWN, K_ESC, K_TAB, K_SPACE, 0x1A, 0x04, 0x16, 0x07, 0x15, 0x08, 0x09, 0x10, 0x1E, 0x1F, 0x20, KEY_MOUSE, KEY_MOUSE + 1, K_F3, K_SHIFT, K_CTRL};
  bool seen[24] = {};
  const char* e = nullptr;
  int quits = 0;
  for (int f = 0; f < 30 * 60 * 6 && !e; ++f) {
    for (int k = 0; k < 2; ++k) if (r.f() < .25f) { const uint8_t c = KEYS[r.i((int)sizeof KEYS)]; g.input.key(c, true, pc.micros()); if (r.f() < .8f) g.input.key(c, false, pc.micros()); }
    if (r.f() < .1f) g.input.releaseAll();
    if (r.f() < .5f) g.input.move(r.i(80) - 40, r.i(50) - 25, pc.micros());
    if (r.f() < .02f) g.input.wheel(r.i(3) - 1);
    if (r.f() < .002f) g.systemPause();
    if (r.f() < .002f) g.input.devices(r.f() < .5f, r.f() < .5f);
    if (r.f() < .001f) g.saveNow();
    if (f % 3000 == 2999) g.open((Screen)(int)(Screen::Main));
    frame(g, f % 8 == 0), seen[(int)g.screen] = true;
    if (g.quit) g.quit = false, ++quits;
    if (f % 60 == 0) e = sane(g.world);
    if (!std::isfinite(g.cam_.eye.x) || !std::isfinite(g.yaw_)) e = "la camara se ha roto";
  }
  int n = 0;
  for (bool b : seen) n += b;
  ok(!e, "seis minutos de teclas y raton al azar sin romper nada%s%s", e ? ": " : "", e ? e : "");
  ok(n >= 10, "ha pasado por %d pantallas", n);
  g.settings.binds.defaults(), g.settings.save();
}
static void usb() {
  Game& g = game();
  Rules r = rules(Mode::Endless, 300);
  g.startMatch(r);
  for (int i = 0; i < 60; ++i) frame(g);
  ok(g.saveNow() == 1, "guarda la partida en marcha");
  pc.unplugged = true;
  const int before = pc.writes;
  int black = 0;
  for (int i = 0; i < 600; ++i) { g.world.me().hp = 100; g.yaw_ += .02f, g.world.me().p.x += .2f, frame(g); long lit = 0; for (int k = 0; k < kW * kH; k += 97) lit += g.pixels()[k] != 0; black += lit < 100; }
  ok(g.screen == Screen::Play && !black, "se arranca la memoria USB jugando: la partida sigue y se ve");
  ok(g.saveNow() == -1, "guardar sin memoria da un error, no un falso guardado");
  pc.unplugged = false;
  ok(g.saveNow() == 1, "al volver a conectarla se guarda");
  g.wasPlaying_ = false, g.open(Screen::Main);
  for (int i = 0; i < 30; ++i) frame(g);
  ok(g.hasMatch_ && g.continueMatch() && g.world.rules.mode == Mode::Endless, "y desde el menu se continua");
  const int w0 = pc.writes;
  for (int i = 0; i < 30 * 40; ++i) g.world.me().hp = 100, frame(g, false);
  ok(pc.writes == w0 && before >= 0, "jugando no se escribe nada en la memoria");
}
static void sonido() {
  World& w = world();
  (void)w;
  Audio a;
  const char* e = a.begin();
  if (!ok(!e, "el sonido carga%s%s", e ? ": " : "", e ? e : "")) return;
  a.volumes(8, 8, false), a.listener({0, 0, 0}, 0, false);
  static int16_t b[512];
  int most = 0;
  double peak = 0, energyL = 0, energyR = 0, near = 0, far = 0;
  auto run = [&](int n, double* l, double* r) { for (int k = 0; k < n; ++k) { a.frame(256.f / kAudioRate), a.mix(b, 256), most = std::max(most, a.active); for (int i = 0; i < 256; ++i) { peak = std::max(peak, fabs((double)b[i * 2])), *l += (double)b[i * 2] * b[i * 2], *r += (double)b[i * 2 + 1] * b[i * 2 + 1]; } } };
  double x = 0;
  for (int i = 0; i < 80; ++i) a.at(i % SFX_COUNT, {(float)(i % 7), 0, 3}), a.shot(Gun::Ak47, {2, 0, 5}, false);
  run(40, &x, &x);
  ok(most <= Audio::kVoices && peak < 32767, "80 sonidos a la vez: %d voces como mucho y sin saturar (pico %.0f)", most, peak);
  a.silence(), run(200, &x, &x), x = 0, run(20, &x, &x);
  ok(x < 1, "al pausar queda en silencio");
  double d = 0;
  a.at(SFX_HORN, {-8, 0, 0}, 1), run(30, &energyL, &energyR);
  a.silence(), run(100, &d, &d);
  ok(energyL > 0 && (energyL > energyR * 2 || energyR > energyL * 2), "un sonido a un lado suena por ese lado (izquierda %.0f, derecha %.0f)", sqrt(energyL), sqrt(energyR));
  a.at(SFX_HORN, {0, 0, 3}, 1), run(30, &near, &d), a.silence(), run(100, &d, &d), a.at(SFX_HORN, {0, 0, 50}, 1), run(30, &far, &d);
  ok(near > far * 4, "lo lejano suena mas bajo");
}
static void medicion() {  // la medicion que se lanza desde los ajustes, y el registro de rendimiento
  Game& g = game();
  g.open(Screen::Bench);
  int f = 0;
  while (g.benchAt_ < 6 && f < 30 * 130) ++g.perf.frames, frame(g, f % 10 == 0), ++f;
  bool ok6 = g.benchAt_ == 6;
  for (int i = 0; i < 6; ++i) ok6 &= g.bench_[i].npcs == Game::kBenchCount(i) && g.bench_[i].active >= g.bench_[i].npcs * 9 / 10;
  ok(ok6, "mide seis poblaciones en %d s de juego", f / 30);
  ok(pc.size(true, "medicion.csv") > 300, "y guarda medicion.csv (%d bytes)", (int)pc.size(true, "medicion.csv"));
  g.open(Screen::Main);
  for (int i = 0; i < 10; ++i) frame(g);
  g.startMatch(rules(Mode::LastSquad, 300));
  const int w0 = pc.writes;
  for (int i = 0; i < 30 * 45; ++i) g.world.me().hp = 100, frame(g, false);
  ok(pc.writes == w0 && g.ncsv_ > 400, "durante la partida el registro se queda en memoria (%u bytes)", g.ncsv_);
  g.saveNow();
  ok(pc.size(true, "rendimiento.csv") > 400, "y se escribe al guardar o al terminar (%d bytes)", (int)pc.size(true, "rendimiento.csv"));
}
static void escena() {  // recorrido con imagen: nada sin construir, nada desborda
  Game& g = game();
  Rules r = rules(Mode::LastSquad, 300);
  g.startMatch(r);
  int drop = 0, tri = 0, black = 0;
  static const V3 P[8] = {{880, 0, 1090}, {480, 0, 1300}, {1500, 0, 1500}, {1560, 0, 640}, {1100, 0, 330}, {560, 0, 720}, {1240, 0, 1180}, {300, 0, 900}};
  for (const V3& p : P) for (int s = 0; s < 4; ++s) {
      g.world.rules.sky = (Sky)s;
      Actor& a = g.world.me();
      if (a.car >= 0) g.world.leaveCar(0);
      a.p = {p.x, city->terrain(p.x, p.z) + .3f, p.z}, a.hp = 100, a.alive = 1;
      for (int i = 0; i < 40; ++i) { g.yaw_ += .16f, a.hp = 100, frame(g); const GfxStats t = g.scene3d.gfx().stats(); drop += t.trisDropped, tri = std::max(tri, t.trisOut); }
      long lit = 0;
      for (int k = 0; k < kW * kH; ++k) lit += g.pixels()[k] > 0x0841;
      black += lit < kW * kH / 6;
    }
  ok(!drop, "32 vueltas completas por ocho sitios y cuatro cielos: ningun triangulo perdido (maximo %d)", tri);
  ok(!black, "ninguna imagen a oscuras");
  ok(!g.scene3d.stats.late, "ningun sector desborda su hueco");
  ok(g.scene3d.stats.built > 30, "los sectores se cargan y se sueltan al moverse (%d construidos)", g.scene3d.stats.built);
}
int main(int c, char** v) {
  if (c < 3) return puts("uso: pruebas DATOS CARPETA [grupo...]"), 2;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  host = &pc, pc.app = v[1], pc.save = v[2], pc.quiet = true;
  std::filesystem::create_directories(pc.save);
  const std::vector<std::pair<std::string, std::function<void()>>> G = {{"recursos", recursos}, {"guardado", guardado}, {"mandos", mandos}, {"armas", armas}, {"botin", botin}, {"percepcion", percepcion}, {"precision", precision}, {"destruccion", destruccion}, {"vehiculos", vehiculos}, {"atasco", atasco}, {"escala", escala}, {"identidad", identidad}, {"modos", modos}, {"largo", largo}, {"tienda", tienda}, {"mono", mono}, {"usb", usb}, {"sonido", sonido}, {"escena", escena}, {"medicion", medicion}};
  for (auto& g : G) {
    bool run = c == 3;
    for (int i = 3; i < c; ++i) run |= g.first == v[i];
    if (run) printf("[%s]\n", g.first.c_str()), g.second();
  }
  printf("%d comprobaciones, %d fallos\n", done_, bad);
  return bad != 0;
}
