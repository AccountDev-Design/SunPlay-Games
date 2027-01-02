// Partidas: ida y vuelta con el juego de verdad, corte de corriente en cada operacion (y dos seguidos) y archivos danados.
//   prueba_guardado RAIZ
//   prueba_guardado RAIZ 110      abre las ranuras 2 y 3 que dejo esta misma prueba con GTA SJL Stories 1.1.0 y mira que no se pierde nada
#include <bit>
#include <map>
#include <memory>
#include "consola.h"
static int bad = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++bad, printf("FALLO: " __VA_ARGS__), puts("")))
struct Corte : FileSystem {  // disco en memoria que se queda sin corriente a las `left` operaciones; una escritura queda a medias
  std::map<std::string, std::vector<uint8_t>> f;
  std::string open_[4];
  bool used[4] = {}, wr[4] = {};
  int left = 1 << 30, ops = 0;
  bool dead() { ++ops; return left <= 0 || --left <= 0; }
  bool present() override { return left > 0; }
  int open(const char* p, bool w) override {
    if (w ? dead() : left <= 0) return -1;
    if (!w && !f.count(p)) return -1;
    for (int i = 0; i < 4; ++i) if (!used[i]) { used[i] = true, wr[i] = w, open_[i] = p; if (w) f[p].clear(); return i; }
    return -1;
  }
  int32_t read(int h, uint32_t o, void* p, uint32_t n) override { if (left <= 0) return -1; auto& d = f[open_[h]]; if (o >= d.size()) return 0; n = std::min<uint32_t>(n, (uint32_t)d.size() - o); memcpy(p, d.data() + o, n); return (int32_t)n; }
  bool write(int h, const void* p, uint32_t n) override {
    auto& d = f[open_[h]];
    const bool cut = dead();
    if (cut) n = n * 2 / 3;
    d.insert(d.end(), (const uint8_t*)p, (const uint8_t*)p + n);
    return !cut;
  }
  bool close(int h) override { used[h] = false; return !(wr[h] && dead()); }
  int64_t size(const char* p) override { return f.count(p) ? (int64_t)f[p].size() : -1; }
  bool rename(const char* a, const char* b) override { if (dead() || !f.count(a) || f.count(b)) return false; f[b] = f[a], f.erase(a); return true; }
  bool remove(const char* p) override { if (dead()) return false; return f.erase(p) > 0; }
  bool mkdir(const char*) override { return left > 0; }
  int list(const char*, char (*)[64], int) override { return 0; }
  bool space(uint64_t& t, uint64_t& l) override { return t = l = 1 << 30, true; }
  void reboot() { left = 1 << 30; for (bool& u : used) u = false; }
};
// Unidad llena, unidad que falta y unidad protegida: se dice que pasa y no se toca lo que habia
struct Limite : Corte {
  uint64_t libre = 1 << 30;
  bool esta = true, escribe = true;
  bool present() override { return esta; }
  bool space(uint64_t& t, uint64_t& f_) override { return t = 1 << 30, f_ = libre, esta; }
  int open(const char* p, bool w) override { return !esta || (w && !escribe) ? -1 : Corte::open(p, w); }
};
static void sinSitio() {
  auto t = std::make_unique<SaveFile[]>(2);
  auto d = std::make_unique<SaveData>();
  Limite u;
  d->hour = 7;
  CHECK(SaveSystem::store(u, 1, *d, 1, t.get()), "no guarda con sitio de sobra");
  const auto antes = u.f;
  u.libre = 40 << 10, d->hour = 9;
  CHECK(!SaveSystem::store(u, 1, *d, 2, t.get()) && SaveSystem::porque(u) == Guardado::SinSitio && u.f == antes, "llena: no lo dice, o ha tocado algo");
  u.libre = 1 << 30, u.escribe = false;
  CHECK(!SaveSystem::store(u, 1, *d, 2, t.get()) && SaveSystem::porque(u) == Guardado::NoEscribe && u.f == antes, "protegida: no lo dice, o ha tocado algo");
  u.escribe = true, u.esta = false;
  CHECK(!SaveSystem::store(u, 1, *d, 2, t.get()) && SaveSystem::porque(u) == Guardado::SinUnidad && u.f == antes, "sin unidad: no lo dice, o ha tocado algo");
  u.esta = true;
  SaveSystem::Slot q;
  CHECK(SaveSystem::fetch(u, 1, q, t.get()) && q.data.hour == 7, "la partida de antes no se lee");
  CHECK(SaveSystem::store(u, 1, *d, 2, t.get()) && SaveSystem::fetch(u, 1, q, t.get()) && q.data.hour == 9, "al volver el sitio no guarda");
  puts("sin sitio, protegida y ausente: avisa y no toca nada");
}
static int heredadas(const char* raiz) {
  static Consola A(raiz);
  CHECK(A.begin(), "no arranca"), A.wait(1);
  Game& g = A.g;
  Session& s = *g.s;
  auto b = std::make_unique<SaveData>();
  CHECK(g.saves.slot(3).used && g.saves.slot(2).used, "no reconoce las partidas de la 1.1.0");
  const SaveData a = g.saves.slot(3).data;
  CHECK(g.loadSlot(3), "no carga la ranura 3"), A.settle(), g.capture(*b);
  CHECK(a.hero[0].money == 4321 && a.hero[0].bank == 999 && (a.missions & 0x3FF) == 0x3FF, "no es la partida que se esperaba");
  CHECK(b->hero[0].money == a.hero[0].money && b->hero[0].bank == a.hero[0].bank && !memcmp(b->hero[0].items, a.hero[0].items, 8), "dinero u objetos");
  CHECK(b->missions == a.missions && b->missions2 == a.missions2 && b->spots == a.spots && b->races == a.races && b->fares == a.fares && b->home == a.home && !memcmp(b->choice, a.choice, 4), "campana");
  CHECK(fabsf(b->hero[0].x - a.hero[0].x) < 3 && fabsf(b->hero[0].z - a.hero[0].z) < 3 && fabsf(b->hero[0].y - a.hero[0].y) < 1.5f, "sitio: %.1f %.1f %.1f y era %.1f %.1f %.1f", (double)b->hero[0].x, (double)b->hero[0].y, (double)b->hero[0].z, (double)a.hero[0].x, (double)a.hero[0].y, (double)a.hero[0].z);
  CHECK(b->cases[0].state == 1 && b->cases[0].poi == 6 && !memcmp(a.shops, b->shops, sizeof a.shops) && !memcmp(a.goods, b->goods, sizeof a.goods), "expedientes, locales u objetos recogidos");
  CHECK(s.crowd.folk.memo[1234].fear > 100 && s.crowd.folk.memo[77].fear > 100 && a.nfolk == b->nfolk, "los vecinos no recuerdan");
  printf("ranura 3: %d misiones hechas, %d vecinos con memoria, %d vehiculos fuera de sitio, en %.0f %.0f\n", std::popcount(a.missions), b->nfolk, b->nfleet, (double)b->hero[0].x, (double)b->hero[0].z);
  CHECK(g.loadSlot(2), "no carga la ranura 2"), A.settle();
  const V3 q = s.where();
  const WPoi& c = s.poi(s.world->poiNamed("Casa de los Salazar"));
  CHECK(hypotf(q.x - c.x, q.z - c.z) < 15, "guardo en casa y aparece en %.0f %.0f", (double)q.x, (double)q.z);
  puts(bad ? "MAL" : "OK");
  return bad != 0;
}
int main(int n, char** argv) {
  if (n > 2) return heredadas(argv[1]);
  sinSitio();
  // 1. Cortes
  auto w = std::make_unique<SaveFile[]>(2);
  auto slot = std::make_unique<SaveSystem::Slot>();
  auto d = std::make_unique<SaveData>();
  int cuts = 0;
  for (int first = 1; first < 14; ++first)
    for (int second = 0; second < 14; ++second) {
      Corte c;
      uint32_t good = 0;
      for (uint32_t s = 1; s <= 3; ++s) { d->hero[0].money = (int32_t)s * 100; if (SaveSystem::store(c, 1, *d, s, w.get())) good = s; }
      CHECK(good == 3, "no guarda sin cortes");
      uint32_t seq = 3;
      for (int cut : {first, second}) {
        if (!cut) continue;
        d->hero[0].money = (int32_t)++seq * 100, c.left = cut, ++cuts;
        const bool ok = SaveSystem::store(c, 1, *d, seq, w.get());
        c.reboot();
        CHECK(SaveSystem::fetch(c, 1, *slot, w.get()), "corte %d/%d: no queda ninguna partida", first, second);
        CHECK(slot->seq >= good && slot->data.hero[0].money == (int32_t)slot->seq * 100, "corte %d/%d: partida %u con la %u a salvo", first, second, slot->seq, good);
        if (ok) good = seq;
        good = std::max(good, slot->seq);
      }
      d->hero[0].money = (int32_t)++seq * 100;
      CHECK(SaveSystem::store(c, 1, *d, seq, w.get()) && SaveSystem::fetch(c, 1, *slot, w.get()) && slot->seq == seq, "tras el corte %d/%d ya no se puede guardar", first, second);
    }
  // 2. Danos: un byte cambiado, recortes y basura. O sirve la copia o se rechaza; nunca datos falsos
  Rng r(7);
  int refused = 0, saved = 0;
  for (int k = 0; k < 4000; ++k) {
    Corte c;
    for (uint32_t s = 1; s <= 2; ++s) d->hero[0].money = (int32_t)s * 100, SaveSystem::store(c, 1, *d, s, w.get());
    auto& f = c.f["gp4/partidas/ranura1.sav"];
    const int how = k % 4;
    if (how == 0) f[(size_t)r.i((int)f.size())] ^= (uint8_t)(1 + r.i(255));
    else if (how == 1) f.resize((size_t)r.i((int)f.size()));
    else if (how == 2) for (auto& b : f) b = (uint8_t)r.i(256);
    else for (auto& q : c.f) q.second[(size_t)r.i((int)q.second.size())] ^= 0x40;
    if (SaveSystem::fetch(c, 1, *slot, w.get())) ++saved, CHECK(slot->data.hero[0].money == (int32_t)slot->seq * 100, "dano %d: acepta datos falsos", k);
    else ++refused, CHECK(how == 3, "dano %d: no usa la copia", k);
  }
  printf("%d cortes; 4000 archivos danados: %d recuperados con la copia, %d rechazados\n", cuts, saved, refused);
  // 3. Ida y vuelta con el juego
  static Consola A(argv[1]);
  for (int i = 0; i < kSlots; ++i) for (const char* x : {"sav", "bak", "tmp"}) { char b[48]; snprintf(b, sizeof b, "gp4/partidas/ranura%d.%s", i, x), A.fs.remove(b); }
  CHECK(A.begin(), "no arranca"), A.wait(1);
  Game& g = A.g;
  g.newGame();
  for (int i = 0; i < 200; ++i) A.frame({}, false);
  CHECK(g.saves.slot(0).used && !g.saves.slot(0).data.missions, "una partida nueva no se guarda al empezar");
  g.toMenu(), A.wait(1);
  CHECK(g.loadSlot(0), "no carga la partida recien empezada");
  A.settle();
  CHECK(g.playing && !g.mis->active() && g.mis->offered() == 0, "al volver no se ofrece la primera mision");
  {
    const V3 q = g.mis->anchor(kMission[0].start);
    CHECK(sqrtf((g.s->player.p.x - q.x) * (g.s->player.p.x - q.x) + (g.s->player.p.z - q.z) * (g.s->player.p.z - q.z)) < 40, "al volver no esta donde empieza la historia: %.0f %.0f", g.s->player.p.x, g.s->player.p.z);
  }
  // Una partida con de todo
  Session& s = *g.s;
  g.mis->done = 0x3FF, g.mis->choice[0] = 2, g.mis->spots = 0x55, g.mis->races = 1, g.mis->fares = 3;
  s.eco.money = 4321, s.eco.bank = 999, s.homeStage = 1;
  s.eco.items[1] = 4;
  s.eco.goods[(int)Good::Watch] = 3;
  s.crime.cases.report(Crime::Robbery, 2300, 1500, 6, s.crime.appearance(), CLUE_CLOTHES | CLUE_CAMERA, s.crime.clock(), 1), s.crime.cases.robbed(6, s.weather.day());
  s.crowd.folk.remember(1234, Memory::Hurt, 1), s.crowd.folk.remember(77, Memory::Hurt, 1);
  s.weather.setHour(16.5f);
  s.go(Session::Go::Place, -1, antes(4423, 271, 12390), 1), A.settle();
  auto a = std::make_unique<SaveData>(), b = std::make_unique<SaveData>();
  CHECK(g.saveSlot(3, false), "no deja guardar: jugando %d ocupado %d moviendo %d mision %d cine %d estrellas %d detenido %d", g.playing, g.saves.busy(), s.moving(), g.mis->active(), g.film.playing(), s.crime.wanted.stars(), s.crime.holds());
  for (int i = 0; i < 60; ++i) A.frame({}, false);
  *a = g.saves.slot(3).data;
  CHECK(g.saves.lastOk() && g.saves.slot(3).used, "no se ha guardado");
  g.toMenu(), A.wait(1);
  g.newGame(), A.wait(1);
  g.toMenu(), A.wait(1);
  CHECK(g.loadSlot(3), "no carga");
  A.settle();
  g.capture(*b);
  CHECK(b->who == a->who && b->missions == a->missions && b->spots == a->spots && b->races == a->races && b->fares == a->fares && b->home == a->home && !memcmp(b->choice, a->choice, 4), "la campana no vuelve igual");
  for (int h = 0; h < 2; ++h) CHECK(b->hero[h].money == a->hero[h].money && b->hero[h].bank == a->hero[h].bank && !memcmp(b->hero[h].items, a->hero[h].items, 8) && fabsf(b->hero[h].x - a->hero[h].x) < 3 && fabsf(b->hero[h].z - a->hero[h].z) < 3, "el protagonista %d no vuelve igual: %d $ y %d $, %.0f %.0f y %.0f %.0f", h, a->hero[h].money, b->hero[h].money, a->hero[h].x, a->hero[h].z, b->hero[h].x, b->hero[h].z);
  CHECK(fabsf(b->hour - a->hour) < .3f, "la hora no vuelve: %.2f y %.2f", a->hour, b->hour);
  CHECK(s.crowd.folk.memo[1234].fear > 100 && s.crowd.folk.memo[77].fear > 100, "los vecinos no recuerdan");
  CHECK(a->nfolk == b->nfolk, "vecinos con memoria: %d y %d", a->nfolk, b->nfolk);
  CHECK(!memcmp(a->goods, b->goods, sizeof a->goods) && a->goods[0][(int)Good::Watch] == 3, "los objetos recogidos no vuelven");
  CHECK(!memcmp(a->shops, b->shops, sizeof a->shops) && b->cases[0].state == 1 && b->cases[0].poi == 6 && b->cases[0].fine == a->cases[0].fine && s.crime.cases.closed(6, s.weather.day(), s.weather.hour()), "los expedientes y los locales no vuelven");
  {  // dormir y guardar en casa: al cargar aparece delante de su puerta
    const int casa = s.world->poiNamed("Casa de los Salazar");
    s.go(Session::Go::Enter, casa), A.settle();
    CHECK(s.inside() == casa && g.saveSlot(2, false), "no guarda dentro de casa");
    for (int i = 0; i < 60; ++i) A.frame({}, false);
    g.toMenu(), A.wait(1);
    CHECK(g.loadSlot(2), "no carga lo guardado en casa");
    A.settle();
    const V3 q = s.where();
    CHECK(hypotf(q.x - s.poi(casa).x, q.z - s.poi(casa).z) < 15, "guardo en casa y aparece en %.0f %.0f", q.x, q.z);
  }
  printf("ida y vuelta: %zu bytes por partida, %d vehiculos y %d vecinos fuera de lo normal\n%s\n", sizeof(SaveFile), a->nfleet, a->nfolk, bad ? "MAL" : "OK");
  return bad != 0;
}
