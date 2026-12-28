// Partidas: ida y vuelta con el juego de verdad, corte de corriente en cada operacion (y dos seguidos) y archivos danados.
//   prueba_guardado RAIZ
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
int main(int, char** argv) {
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
  s.swapHero(), A.settle();
  s.eco.money = 77, s.eco.items[2] = 2;
  s.crowd.folk.remember(1234, Memory::Hurt, 1), s.crowd.folk.remember(77, Memory::Hurt, 1);
  s.weather.setHour(16.5f);
  s.go(Session::Go::Place, -1, {2324, 8, 1560}, 1), A.settle();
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
  {  // una partida de la 1.0.0, mas corta: se completa con lo de fabrica
    auto o = std::make_unique<SaveFile>();
    o->magic = kSaveMagic, o->version = 1, o->size = offsetof(SaveData, goods), o->seq = 9000, o->data = *a;
    o->crc = o->sum();
    char p[48];
    snprintf(p, sizeof p, "gp4/partidas/ranura2.sav");
    const int h = A.fs.open(p, true);
    A.fs.write(h, o.get(), (uint32_t)(offsetof(SaveFile, data) + o->size)), A.fs.close(h);
    g.toMenu(), A.wait(1);
    CHECK(g.saves.slot(2).used && g.loadSlot(2), "no abre una partida de la 1.0.0 (%u bytes)", o->size);
    A.settle();
    CHECK(s.eco.money == 77 && g.mis->done == 0x3FF && !s.crime.cases.open(0) && !s.eco.goods[(int)Good::Watch], "una partida de la 1.0.0 no vuelve igual");
    A.fs.remove(p);
  }
  printf("ida y vuelta: %zu bytes por partida, %d vehiculos y %d vecinos fuera de lo normal\n%s\n", sizeof(SaveFile), a->nfleet, a->nfolk, bad ? "MAL" : "OK");
  return bad != 0;
}
