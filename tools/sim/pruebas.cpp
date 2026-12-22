// Pruebas de guardado e instalacion con fallos provocados: cortes de corriente en cada operacion
// de disco, unidad llena, desconectada, danada, paquete corrupto, versiones distintas.
//
//   build/sim/pruebas          todo; termina con codigo 1 si algo falla
//
// El disco es una simulacion en memoria con las peores costumbres de una memoria USB con FAT:
// lo no cerrado se pierde o queda a medias, y un cambio de nombre puede dejar los dos nombres.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include "game/storage/content.h"
#include "game/storage/save.h"
#include "gp4/pack.h"
using namespace gp4;
using Bytes = std::vector<uint8_t>;

struct Disk {  // lo que hay de verdad en la unidad
  std::map<std::string, Bytes> f;
};
class MemFs : public FileSystem {
 public:
  explicit MemFs(Disk* d) : d_(d) {}
  int cut = -1;       // corte de corriente en la operacion numero `cut`
  int variant = 0;    // como queda la operacion interrumpida
  int unplugAt = -1;  // desconexion en la operacion numero n (incluye lecturas)
  int readFail = -1;  // la lectura numero n da error
  uint64_t cap = 1ull << 40;
  bool dead = false, gone = false;
  int ops = 0, all = 0, reads = 0;
  bool present() override { return !dead && !gone; }
  int open(const char* p, bool w) override {
    if (!tick()) return -1;
    if (!w) {
      if (!d_->f.count(p)) return -1;
      return add(p, false);
    }
    if (step()) return die(), -1;
    d_->f[p] = {};  // el directorio ya tiene la entrada, vacia
    return add(p, true);
  }
  int32_t read(int h, uint32_t o, void* p, uint32_t n) override {
    if (!tick() || reads++ == readFail) return -1;
    const auto it = d_->f.find(h_[h].name);
    if (it == d_->f.end()) return -1;
    const Bytes& b = it->second;
    if (o >= b.size()) return 0;
    const uint32_t k = std::min<uint32_t>(n, (uint32_t)b.size() - o);
    memcpy(p, b.data() + o, k);
    return (int32_t)k;
  }
  bool write(int h, const void* p, uint32_t n) override {
    if (!tick()) return false;
    H& q = h_[h];
    const uint8_t* s = (const uint8_t*)p;
    if (step()) {
      if (variant == 1) q.data.insert(q.data.end(), s, s + n / 2), flush(q);
      if (variant == 2) q.data.insert(q.data.end(), n, 0xE5), flush(q);  // sectores asignados sin escribir
      return die(), false;
    }
    if (used() + q.data.size() + n > cap) return false;
    q.data.insert(q.data.end(), s, s + n);
    return true;
  }
  bool close(int h) override {
    H q = h_[h];
    h_.erase(h);
    if (!q.w) return true;
    if (!tick()) return false;
    if (step()) {
      if (variant == 1) q.data.resize(q.data.size() / 2), flush(q);
      if (variant == 2) flush(q);
      return die(), false;
    }
    flush(q);
    return true;
  }
  int64_t size(const char* p) override {
    if (!tick()) return -1;
    const auto it = d_->f.find(p);
    return it == d_->f.end() ? -1 : (int64_t)it->second.size();
  }
  bool rename(const char* a, const char* b) override {
    if (!tick() || !d_->f.count(a) || d_->f.count(b)) return false;  // FATFS: el destino no debe existir
    if (step()) {
      if (variant == 1) d_->f[b] = d_->f[a];
      if (variant == 2) d_->f[b] = d_->f[a], d_->f.erase(a);
      return die(), false;
    }
    d_->f[b] = d_->f[a], d_->f.erase(a);
    return true;
  }
  bool remove(const char* p) override {
    if (!tick() || !d_->f.count(p)) return false;
    if (step()) {
      if (variant) d_->f.erase(p);
      return die(), false;
    }
    d_->f.erase(p);
    return true;
  }
  bool mkdir(const char*) override { return tick() && !(step() && (die(), true)); }
  int list(const char*, char (*)[64], int) override { return 0; }
  bool space(uint64_t& t, uint64_t& f) override {
    if (!tick()) return false;
    t = cap, f = cap - std::min(cap, used());
    return true;
  }
  int handles() const { return (int)h_.size(); }

 private:
  struct H {
    std::string name;
    bool w = false;
    Bytes data;
  };
  bool tick() {
    if (all++ == unplugAt) gone = true;
    return !dead && !gone;
  }
  bool step() { return ops++ == cut; }
  void die() { dead = true; }
  void flush(H& q) { d_->f[q.name] = q.data; }
  uint64_t used() const {
    uint64_t t = 0;
    for (auto& [k, v] : d_->f) t += v.size();
    return t;
  }
  int add(const char* p, bool w) {
    h_[++n_] = {p, w, {}};
    return n_;
  }
  Disk* d_;
  std::map<int, H> h_;
  int n_ = 0;
};

namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n); }
void* fastAlloc(size_t n) { return calloc(1, n); }
}  // namespace gp4
static int fails = 0, checks = 0;
static std::string where;
#define CHECK(c)                                                            \
  do {                                                                      \
    ++checks;                                                               \
    if (!(c) && ++fails < 30) printf("  FALLO %s: %s\n", where.c_str(), #c); \
  } while (0)
static std::mt19937 rng(7);
static uint32_t rnd(uint32_t n) { return (uint32_t)(rng() % n); }

static SaveData sample(int k) {
  SaveData d;
  d.money = k * 1000 + 7, d.x = (float)k, d.missions = (uint32_t)k;
  snprintf(d.place, sizeof d.place, "Calle %d", k);
  return d;
}
static bool same(const SaveData& a, const SaveData& b) { return !memcmp(&a, &b, sizeof a); }

static void saves() {
  // 1. Corte en cada operacion de la 3.a, 4.a... escritura: siempre queda la anterior o la nueva
  int cuts = 0;
  for (int before = 0; before < 4; ++before)
    for (int variant = 0; variant < 3; ++variant)
      for (int cut = 0;; ++cut) {
        Disk d;
        MemFs a(&d);
        for (int i = 1; i <= before; ++i) CHECK(SaveSystem::store(a, 1, sample(i), (uint32_t)i));
        MemFs b(&d);
        b.cut = cut, b.variant = variant;
        where = "corte guardando " + std::to_string(before) + "/" + std::to_string(variant) + "/" + std::to_string(cut);
        const bool ok = SaveSystem::store(b, 1, sample(before + 1), (uint32_t)before + 1);
        if (!b.dead) {
          CHECK(ok);
          break;
        }
        ++cuts;
        CHECK(!ok);
        MemFs c(&d);  // se enciende otra vez
        SaveSystem::Slot s;
        const bool got = SaveSystem::fetch(c, 1, s);
        CHECK(got || before == 0);
        if (got) CHECK((s.seq == (uint32_t)before && same(s.data, sample(before))) || (s.seq == (uint32_t)before + 1 && same(s.data, sample(before + 1))));
        // Y un segundo corte encima del primero tampoco lo pierde todo
        for (int c2 = 0; c2 < 14; ++c2) {
          Disk d2 = d;
          MemFs e(&d2);
          e.cut = c2, e.variant = (variant + 1) % 3;
          SaveSystem::store(e, 1, sample(50), 50);
          MemFs g(&d2);
          SaveSystem::Slot s2;
          CHECK(SaveSystem::fetch(g, 1, s2) || !got);
          if (got) CHECK(s2.seq >= s.seq);
        }
        CHECK(SaveSystem::store(c, 1, sample(60), 60));
        CHECK(SaveSystem::fetch(c, 1, s) && s.seq == 60 && same(s.data, sample(60)) && !s.recovered);
        CHECK(c.handles() == 0);
      }
  printf("guardado: %d cortes de corriente simulados (cada uno con 14 segundos cortes)\n", cuts);
  // 2. Archivos danados al azar: nunca se acepta basura
  for (int t = 0; t < 4000; ++t) {
    where = "danado " + std::to_string(t);
    Disk d;
    MemFs a(&d);
    for (int i = 1; i <= 3; ++i) SaveSystem::store(a, 1, sample(i), (uint32_t)i);
    auto it = d.f.begin();
    std::advance(it, rnd((uint32_t)d.f.size()));
    Bytes& b = it->second;
    switch (t % 4) {
      case 0: b[rnd((uint32_t)b.size())] ^= (uint8_t)(1 << rnd(8)); break;
      case 1: b.resize(rnd((uint32_t)b.size())); break;
      case 2:
        for (auto& x : b) x = (uint8_t)rng();
        break;
      case 3: b.clear(); break;
    }
    SaveSystem::Slot s;
    CHECK(SaveSystem::fetch(a, 1, s));
    CHECK(s.used && (same(s.data, sample(3)) || same(s.data, sample(2))));
    if (it->first.find(".sav") != std::string::npos) CHECK(s.recovered);
    CHECK(SaveSystem::store(a, 1, sample(9), 9) && SaveSystem::fetch(a, 1, s) && same(s.data, sample(9)));
  }
  // 3. Unidad llena y desconexiones
  for (int room = 0; room < 900; room += 60) {
    where = "llena " + std::to_string(room);
    Disk d;
    MemFs a(&d);
    CHECK(SaveSystem::store(a, 1, sample(1), 1));
    MemFs b(&d);
    b.cap = d.f.begin()->second.size() + (uint64_t)room;
    const bool ok = SaveSystem::store(b, 1, sample(2), 2);
    SaveSystem::Slot s;
    CHECK(SaveSystem::fetch(a, 1, s) && s.seq == (ok ? 2u : 1u));
  }
  for (int at = 0; at < 60; ++at) {
    where = "desconexion guardando " + std::to_string(at);
    Disk d;
    MemFs a(&d);
    SaveSystem::store(a, 1, sample(1), 1), SaveSystem::store(a, 1, sample(2), 2);
    MemFs b(&d);
    b.unplugAt = at;
    const bool ok = SaveSystem::store(b, 1, sample(3), 3);
    SaveSystem::Slot s;
    CHECK(SaveSystem::fetch(a, 1, s) && s.seq >= 2 && (!ok || s.seq == 3));
  }
  // 4. Versiones: la antigua (mas corta) se completa; la mas nueva no se pisa
  {
    where = "version";
    Disk d;
    MemFs a(&d);
    SaveSystem::store(a, 2, sample(5), 5);
    Bytes& b = d.f["gp4/partidas/ranura2.sav"];
    SaveFile f;
    memcpy(&f, b.data(), sizeof f);
    f.size = 100, f.crc = f.sum();
    memcpy(b.data(), &f, sizeof f);
    b.resize(offsetof(SaveFile, data) + 100);
    SaveSystem::Slot s;
    CHECK(SaveSystem::fetch(a, 2, s) && s.data.money == 5007 && s.data.best[0] == 0);
    f.version = kSaveVersion + 1, f.size = sizeof(SaveData), f.crc = f.sum();
    b.assign((uint8_t*)&f, (uint8_t*)(&f + 1));
    const Bytes newer = b;
    CHECK(!SaveSystem::fetch(a, 2, s) && s.badVersion);
    SaveSystem::store(a, 2, sample(6), 6);
    bool kept = false;
    for (auto& [k, v] : d.f) kept |= v == newer;
    CHECK(kept);  // la partida del juego mas nuevo sigue en la unidad
  }
}

static Bytes blob(uint32_t n, uint32_t seed) {
  Bytes b(n);
  std::mt19937 r(seed);
  for (auto& x : b) x = (uint8_t)r();
  return b;
}
static Bytes makePackage(uint32_t seed, uint32_t version = kContentVersion, const char* evil = nullptr) {
  static const char* const N[] = {"comun.gp4", "audio.gp4", "mundo.gp4"};
  static const uint32_t Z[] = {70001, 32768, 100000};
  Manifest m{};
  m.magic = kManMagic, m.version = version, m.files = 3;
  Bytes body;
  for (int i = 0; i < 3; ++i) {
    const Bytes b = blob(Z[i], seed * 10 + (uint32_t)i);
    snprintf(m.file[i].name, sizeof m.file[i].name, "%s", evil && i == 1 ? evil : N[i]);
    m.file[i].size = Z[i], m.file[i].crc = crc32(b.data(), b.size());
    body.insert(body.end(), b.begin(), b.end());
  }
  m.crc = crc32((const uint8_t*)&m, sizeof m);
  Bytes p((uint8_t*)&m, (uint8_t*)(&m + 1));
  p.insert(p.end(), body.begin(), body.end());
  return p;
}
static const std::map<std::string, Bytes> kMine = {{"FOTOS.JPG", blob(500, 1)}, {"gp4/partidas/ranura1.sav", blob(300, 2)}, {"gp4/apuntes.txt", blob(40, 3)}};
static bool mineOk(const Disk& d) {
  for (auto& [k, v] : kMine)
    if (!d.f.count(k) || d.f.at(k) != v) return false;
  return true;
}
static int leftovers(const Disk& d) {
  int n = 0;
  for (auto& [k, v] : d.f) n += k.find(".nuevo") != std::string::npos;
  return n;
}
// Que instalacion hay: 0 ninguna valida, si no la semilla. Comprueba los datos byte a byte.
static int installed(Disk& d) {
  MemFs fs(&d);
  Content c;
  c.check(fs, true);
  if (c.state() != Content::State::Ready) return 0;
  for (int seed = 1; seed < 4; ++seed) {
    const Bytes p = makePackage((uint32_t)seed);
    size_t o = sizeof(Manifest);
    bool ok = true;
    for (const char* n : {"comun.gp4", "audio.gp4", "mundo.gp4"}) {
      const Bytes& b = d.f[std::string("gp4/") + n];
      ok &= std::equal(b.begin(), b.end(), p.begin() + (long)o), o += b.size();
    }
    if (ok) return seed;
  }
  return -1;  // dice estar bien, pero los datos no son los de ningun paquete
}
static void installs() {
  Disk src;
  src.f["GTARETRO.PKG"] = makePackage(1);
  Disk src2;
  src2.f["GTARETRO.PKG"] = makePackage(2);
  Content c;
  {
    where = "instalacion normal";
    Disk d{kMine};
    MemFs from(&src), to(&d);
    c.install(from, to);
    CHECK(c.state() == Content::State::Ready && installed(d) == 1 && mineOk(d) && !leftovers(d));
    CHECK(from.handles() == 0 && to.handles() == 0);
    MemFs from2(&src2), to2(&d);
    c.install(from2, to2);
    CHECK(c.state() == Content::State::Ready && installed(d) == 2 && mineOk(d) && !leftovers(d));
  }
  int cuts = 0;
  for (int old = 0; old < 2; ++old)
    for (int variant = 0; variant < 3; ++variant)
      for (int cut = 0;; ++cut) {
        Disk d{kMine};
        if (old) {
          MemFs f(&src), t(&d);
          c.install(f, t);
        }
        MemFs from(&src2), to(&d);
        to.cut = cut, to.variant = variant;
        c.install(from, to);
        where = "corte instalando " + std::to_string(old) + "/" + std::to_string(variant) + "/" + std::to_string(cut);
        if (!to.dead) {
          CHECK(c.state() == Content::State::Ready);
          break;
        }
        ++cuts;
        CHECK(c.state() != Content::State::Ready);
        const int q = installed(d);
        CHECK(q == 0 || q == 2 || (q == 1 && old));  // o una entera, o ninguna: nunca una mezcla
        CHECK(mineOk(d));
        MemFs f3(&src2), t3(&d);  // repetir la instalacion lo arregla
        c.install(f3, t3);
        CHECK(c.state() == Content::State::Ready && installed(d) == 2 && mineOk(d) && !leftovers(d));
      }
  printf("instalacion: %d cortes de corriente simulados\n", cuts);
  // Desconexion del origen o del destino en cualquier momento
  for (int side = 0; side < 2; ++side)
    for (int at = 0; at < 120; ++at) {
      where = "desconexion instalando " + std::to_string(side) + "/" + std::to_string(at);
      Disk d{kMine};
      MemFs f(&src), t(&d);
      c.install(f, t);
      MemFs from(&src2), to(&d);
      (side ? to : from).unplugAt = at;
      c.install(from, to);
      const int q = installed(d);
      CHECK(mineOk(d) && (q == 0 || q == 1 || q == 2) && (c.state() != Content::State::Ready || q == 2));
      if (!side && c.state() != Content::State::Ready) CHECK(q == 1 && !leftovers(d));  // el destino sigue: queda como estaba
    }
  // Errores de lectura, paquete corrupto, unidad llena, cancelacion
  for (int t = 0; t < 600; ++t) {
    where = "paquete danado " + std::to_string(t);
    Disk s2 = src2, d{kMine};
    Bytes& p = s2.f["GTARETRO.PKG"];
    if (t % 3 == 0) p[rnd((uint32_t)p.size())] ^= (uint8_t)(1 << rnd(8));
    else if (t % 3 == 1) p.resize(rnd((uint32_t)p.size()));
    MemFs from(&s2), to(&d);
    if (t % 3 == 2) from.readFail = (int)rnd(9);
    c.install(from, to);
    CHECK(c.state() == Content::State::Missing || c.state() == Content::State::Error);
    CHECK(installed(d) == 0 && mineOk(d) && !leftovers(d) && from.handles() == 0 && to.handles() == 0);
    CHECK(strlen(c.prog.text) > 5);
  }
  {
    where = "sin sitio";
    Disk d{kMine};
    MemFs from(&src), to(&d);
    to.cap = 1000000;
    c.install(from, to);
    CHECK(c.state() == Content::State::Error && strstr(c.prog.text, "libres") && !leftovers(d) && mineOk(d));
    where = "version distinta";
    Disk s3;
    s3.f["GTARETRO.PKG"] = makePackage(1, kContentVersion + 1);
    MemFs f3(&s3), t3(&d);
    c.install(f3, t3);
    CHECK(c.state() == Content::State::Missing && mineOk(d));
    where = "nombres peligrosos";
    for (const char* e : {"../FOTOS.JPG", "a/b", "C:x", "..\\x", ""}) {
      s3.f["GTARETRO.PKG"] = makePackage(1, kContentVersion, e);
      MemFs f4(&s3), t4(&d);
      c.install(f4, t4);
      CHECK(c.state() == Content::State::Missing && mineOk(d));
    }
    where = "sin unidad";
    MemFs f5(&src), t5(&d);
    t5.gone = true;
    c.install(f5, t5);
    CHECK(c.state() == Content::State::NoDrive);
    c.check(t5, false);
    CHECK(c.state() == Content::State::NoDrive);
  }
  {  // contenido de otra version ya instalado
    where = "instalada otra version";
    Disk d;
    const Bytes p = makePackage(1, kContentVersion + 3);
    d.f["gp4/contenido.man"] = Bytes(p.begin(), p.begin() + sizeof(Manifest));
    MemFs a(&d);
    c.check(a, true);
    CHECK(c.state() == Content::State::WrongVersion);
  }
}
int main() {
  saves();
  installs();
  printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "ok", checks, fails);
  return fails != 0;
}
