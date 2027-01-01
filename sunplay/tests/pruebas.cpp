// Pruebas automaticas de SunPlay OS en el PC.   build/sunplay/pruebas [grupo]
// Los cortes de corriente se simulan de verdad: a partir de la operacion de disco numero N fallan todas.
#include <fcntl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdarg>
#include <random>
#include <thread>
#include "os/base/json.h"
#include "os/base/sha256.h"
#include "os/storage/fat.h"
#include "sim/sim_hal.h"
#include "tests/juego_prueba.h"
using namespace sim;
static int bad = 0, good = 0;
#define CHECK(x)                                                   \
  do {                                                             \
    if (x) ++good;                                                 \
    else ++bad, printf("  FALLO %s:%d  %s\n", __FILE__, __LINE__, #x); \
  } while (0)

// ---- Averias de disco ----
static std::atomic<int64_t> opsLeft{INT64_MAX}, ops{0};
static bool spend() { return ++ops, --opsLeft >= 0; }
extern "C" {
ssize_t __real_write(int, const void*, size_t);
int __real_rename(const char*, const char*);
int __real_unlink(const char*);
int __real_rmdir(const char*);
int __real_mkdir(const char*, mode_t);
int __real_open(const char*, int, ...);
ssize_t __wrap_write(int f, const void* p, size_t n) {
  if (f <= 2) return __real_write(f, p, n);
  if (!spend()) return opsLeft == -1 ? __real_write(f, p, n / 2) : (errno = EIO, -1);  // el corte pilla la escritura a medias
  return __real_write(f, p, n);
}
int __wrap_rename(const char* a, const char* b) { return spend() ? __real_rename(a, b) : (errno = EIO, -1); }
int __wrap_unlink(const char* a) { return spend() ? __real_unlink(a) : (errno = EIO, -1); }
int __wrap_rmdir(const char* a) { return spend() ? __real_rmdir(a) : (errno = EIO, -1); }
int __wrap_mkdir(const char* a, mode_t m) { return spend() ? __real_mkdir(a, m) : (errno = EIO, -1); }
int __wrap_open(const char* p, int fl, ...) {
  if (fl & O_CREAT && !spend()) return errno = EIO, -1;
  return __real_open(p, fl, 0644);
}
}
static void power(int64_t n = INT64_MAX) { opsLeft = n, ops = 0; }

static std::string slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static void spill(const std::string& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
static void clean() {
  for (const char* d : {"int", "usb0", "usb1"}) fs::remove_all(d), fs::create_directories(d);
}
struct Rig {
  SimHal& hal = *new SimHal;  // las tareas del sistema no acaban nunca: tampoco lo que usan
  std::unique_ptr<System> s;
  Rig() { boot(); }
  void boot(bool second = true) {
    s = std::make_unique<System>(hal);
    s->begin();
    s->audio.enable(false);
    s->vols.attach(drive("int", DriveKind::Internal, "Interno", 1, 5600000));
    s->vols.attach(drive("usb0", DriveKind::Usb, "SUNPLAY_USB", 2));
    if (second) s->vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3));
    s->startDrivesDone();
    until([&] { return s->drivesReady; });
    settle();
  }
  bool until(const std::function<bool()>& f, int ms = 5000) {
    for (int i = 0; i < ms / 2; ++i) {
      s->tick();
      if (f()) return true;
      sleepMs(2);
    }
    return false;
  }
  void settle() {
    until([&] {
      std::atomic<bool> ran{false};
      s->later([&] { ran = true; });
      for (int i = 0; i < 1000 && !ran; ++i) sleepMs(1);
      return true;
    });
    s->tick();
  }
  Volume& usb() { return s->vols.at(1); }
  Volume& ssd() { return s->vols.at(2); }
  Package pkg(const char* name = "juego.spg") {
    for (auto& p : s->library.packages())
      if (p.path == name) return p;
    return {};
  }
  bool installed(int slot) {
    for (auto& g : s->library.games())
      if (g.slot == slot && g.state == Game::State::Ready) return true;
    return false;
  }
  void leave() {  // los hilos de las tareas siguen vivos: el System no se destruye
    if (!s) return;
    s->net.power(false);  // la radio es de la consola nueva
    until([&] { return s->net.idle(); });
    s.release(), hal.wifi.owner = {};
  }
  ~Rig() { leave(); }
};

static void base() {
  uint8_t d[32];
  Sha256 h;
  h.add("abc", 3), h.end(d);
  CHECK(hex(d, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  Sha256 m;
  const std::string a(1000000, 'a');
  for (size_t i = 0; i < a.size();) { const size_t k = std::min<size_t>(a.size() - i, i % 777 + 1); m.add(a.data() + i, k), i += k; }
  m.end(d);
  CHECK(hex(d, 32) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  for (const char* s : {"..", "a/../b", "/etc", "a//b", "a/", "C:x", "a\\b", ".oculto", "con", "COM1.txt", "a ", "a.", "", "x\ny"}) CHECK(!safePath(s));
  for (const char* s : {"a", "datos/mapa.bin", "gp4/mundo.gp4", "Año nuevo.txt", "console.log"}) CHECK(safePath(s));
  CHECK(!safeId("GTA") && !safeId("a.new") && safeId("gta-retro-p4"));
  CHECK(compareVersions("1.2", "1.10") < 0 && compareVersions("1.0", "1.0.0") == 0 && compareVersions("2", "1.9.9") > 0);
  Json j;
  const std::string t = R"({"a":[1,2.5,-3e2,{"b":"\u00f1 \ud83d\ude00\n"}],"c":true,"d":null})";
  CHECK(Json::parse(t.data(), t.size(), j) && j["a"].items()[2].num() == -300 && !strcmp(j["a"].items()[3]["b"].str(), "ñ 😀\n") && j["c"].boolean() && j["x"]["y"].type == Json::Null);
  for (const char* s : {"", "{", "[1,]", "{\"a\"}", "\"\\u12\"", "01x", "[1 2]", "{\"a\":1}x", "\"\\ud800\""}) CHECK(!Json::parse(s, strlen(s), j));
  const std::string deep(100000, '[');
  CHECK(!Json::parse(deep.data(), deep.size(), j));
  JsonWriter w;
  w.open().put("k\"", "v\\\n").list("l").open().put("n", (int64_t)-5).close().close().flag("f", false).close();
  CHECK(Json::parse(w.text().data(), w.text().size(), j) && !strcmp(j["k\""].str(), "v\\\n") && j["l"].items()[0]["n"].integer() == -5);
  Str<6> s;
  s = "aaaañ";
  CHECK(s.is("aaaa"));  // no parte una letra
}

static void packages() {
  clean();
  Events ev;
  SimHal hal;
  Volumes v;
  v.begin(&hal, &ev);
  Volume& u = v.at(v.attach(drive("usb0", DriveKind::Usb, "U", 9)));
  const std::string ok = slurp("../juego.spg");
  auto open = [&](const std::string& data, SpgReader& r) { return spill("usb0/x.spg", data), r.open(u, "x.spg"); };
  SpgReader r;
  CHECK(!open(ok, r) && r.man.id.is("prueba") && r.files.size() == 5 && r.trust == Trust::Unsigned);
  std::string all;
  for (const SpgEntry& e : r.files) CHECK(r.extractTo(e, all, 1 << 20) && all == slurp(std::string("../paquete/") + e.path));
  CHECK(open(ok.substr(0, ok.size() - 1), r) && open(ok + "x", r) && open(ok.substr(0, 40), r) && open("", r));
  CHECK(!open(slurp("../firmado.spg"), r) && r.trust == Trust::Unknown);
  uint8_t key[64];
  unhex(slurp("../clave.txt").c_str(), key, 64);
  officialKey = key;
  CHECK(!open(slurp("../firmado.spg"), r) && r.trust == Trust::Official);
  officialKey = nullptr;
  // Un byte cambiado en cualquier parte: se detecta al abrir o al extraer, y nunca se sale de la memoria.
  std::mt19937 rnd(1);
  int seen = 0, n = 1500;
  const std::string sg = slurp("../firmado.spg");
  for (int i = 0; i < n; ++i) {
    std::string b = i & 1 ? ok : sg;
    b[i < 600 ? (size_t)i % 1400 : rnd() % b.size()] ^= (char)(1 + rnd() % 255);
    if (open(b, r)) { ++seen; continue; }
    for (const SpgEntry& e : r.files)
      if (!r.extractTo(e, all, 1 << 20)) { ++seen; break; }
  }
  printf("  paquetes alterados detectados: %d de %d\n", seen, n);
  CHECK(seen == n);
  CHECK(open(slurp("../ruta.spg"), r) && open(slurp("../nuevo.spg"), r) == nullptr && compatible(r.man));
}

static void install() {
  clean();
  fs::copy("../juego.spg", "usb0/juego.spg");
  Rig g;
  System& s = *g.s;
  CHECK(g.pkg().man.name.is("Juego de prueba") && s.library.games().empty());
  // De una unidad a otra: ni rastro en la interna ni en la de origen
  CHECK(s.startInstall(g.pkg(), 2) && !s.startInstall(g.pkg(), 1));
  CHECK(g.until([&] { return !s.working; }) && s.jobError.empty());
  g.settle();
  CHECK(g.installed(2) && !g.installed(1) && !g.installed(0));
  CHECK(!fs::exists("int/SunPlay/juegos") && !fs::exists("usb0/SunPlay"));
  CHECK(slurp("usb1/SunPlay/juegos/prueba/datos/mapa.bin") == slurp("../paquete/datos/mapa.bin"));
  Game q;
  CHECK(s.library.find("prueba", q) && s.library.verify(q, true).empty());
  // En la propia unidad del paquete
  CHECK(s.startInstall(g.pkg(), 1) && g.until([&] { return !s.working; }) && s.jobError.empty());
  g.settle();
  CHECK(g.installed(1) && fs::exists("usb0/juego.spg"));
  // Sin sitio: ni empieza
  g.hal.room["int"] = 100000;
  CHECK(!s.installer.check(g.pkg(), 0).ok);
  JobState j;
  CHECK(!s.installer.install(g.pkg(), 0, j).empty() && j.step == JobState::Failed && !fs::exists("int/SunPlay/juegos/prueba.new"));
  // Danado despues de instalar
  auto map = slurp("usb1/SunPlay/juegos/prueba/datos/mapa.bin");
  map[3] ^= 1, spill("usb1/SunPlay/juegos/prueba/datos/mapa.bin", map);
  CHECK(s.library.verify(q, false).empty() && s.library.verify(q, true) == "datos/mapa.bin");
  fs::remove("usb1/SunPlay/juegos/prueba/datos/mapa.bin");
  s.library.scan(2);
  CHECK(!g.installed(2));
  // Reinstalar lo arregla; desinstalar no toca las partidas
  CHECK(s.installer.install(g.pkg(), 2, j).empty() && g.installed(2));
  fs::create_directories("int/SunPlay/partidas/p1/prueba"), spill("int/SunPlay/partidas/p1/prueba/a.sav", "x");
  std::string e;
  for (auto& x : s.library.games())
    if (x.slot == 2) CHECK(s.library.uninstall(x, e));
  CHECK(!g.installed(2) && !fs::exists("usb1/SunPlay/juegos/prueba") && fs::exists("int/SunPlay/partidas/p1/prueba/a.sav"));
  // Paquete danado
  std::string b = slurp("../juego.spg");
  b[b.size() - 50] ^= 4, spill("usb0/malo.spg", b);
  s.library.scan(1);
  CHECK(!s.installer.install(g.pkg("malo.spg"), 2, j).empty() && !fs::exists("usb1/SunPlay/juegos/prueba.new") && !fs::exists("usb1/SunPlay/juegos/prueba"));
  // Cancelar
  std::thread t([&] { while (j.step != JobState::Copying) sleepMs(0); j.cancel = true; });
  j.step = JobState::Idle;
  const std::string why = s.installer.install(g.pkg(), 2, j);
  t.join();
  CHECK((j.step == JobState::Cancelled && !fs::exists("usb1/SunPlay/juegos/prueba.new")) || why.empty());
}

// Corta la corriente en CADA operacion de disco de una instalacion sobre otra anterior.
static void powerCuts() {
  auto prepare = [] {
    clean();
    fs::copy("../juego.spg", "usb0/juego.spg"), fs::copy("../juego2.spg", "usb0/juego2.spg");
  };
  int64_t total = 0;
  {
    prepare();
    Rig g;
    JobState j;
    CHECK(g.s->installer.install(g.pkg(), 2, j).empty());
    power();
    CHECK(g.s->installer.install(g.pkg("juego2.spg"), 2, j).empty());
    total = ops;
  }
  int kept = 0, updated = 0;
  for (int64_t n = 0; n < total; ++n) {
    prepare();
    Events ev;
    SimHal hal;
    Volumes v;
    v.begin(&hal, &ev);
    v.attach(drive("usb0", DriveKind::Usb, "U", 2)), v.attach(drive("usb1", DriveKind::Ssd, "S", 3));
    Library l;
    l.begin(&v, &ev), l.scan(0);
    Installer in(v, l);
    JobState j;
    Package a, b;
    for (auto& p : l.packages()) (p.path == "juego.spg" ? a : b) = p;
    in.install(a, 1, j);
    power(n);
    in.install(b, 1, j);
    power();
    // Vuelve la corriente
    Library l2;
    l2.begin(&v, &ev), l2.scan(1);
    Game q;
    const bool ok = l2.find("prueba", q) && q.state == Game::State::Ready && l2.verify(q, true).empty();
    CHECK(ok);
    if (ok) ++(q.man.version.is("1.0.0") ? kept : updated);
    int extra = 0;
    for (auto& e : fs::directory_iterator("usb1/SunPlay/juegos")) extra += e.path().filename() != "prueba";
    CHECK(!extra);
  }
  printf("  %lld cortes durante una actualizacion: %d siguen con la version anterior y %d con la nueva\n", (long long)total, kept, updated);
  // Lo mismo con el archivo de perfiles y las partidas
  int lost = 0;
  for (int64_t n = 0;; ++n) {
    clean();
    Events ev;
    SimHal hal;
    Volumes v;
    v.begin(&hal, &ev);
    Volume& d = v.at(v.attach(drive("int", DriveKind::Internal, "I", 1)));
    d.mkdirs("SunPlay");
    safeWrite(d, "SunPlay/a", "uno", 3);
    std::string r;
    power(n);
    const bool w1 = safeWrite(d, "SunPlay/a", "dos", 3);
    const bool all = ops <= n;
    power(n / 2);  // segundo corte, durante el intento siguiente
    safeWrite(d, "SunPlay/a", "tres", 4);
    power();
    if (!safeRead(d, "SunPlay/a", r) || (r != "uno" && r != "dos" && r != "tres") || (w1 && r == "uno")) ++lost;
    CHECK(safeWrite(d, "SunPlay/a", "cuatro", 6) && safeRead(d, "SunPlay/a", r) && r == "cuatro");
    if (all) break;
  }
  CHECK(!lost);
}

static void drives() {
  clean();
  fs::copy("../grande.spg", "usb0/juego.spg");
  Rig g;
  System& s = *g.s;
  // Se va la unidad de destino a mitad de la copia
  s.startInstall(g.pkg(), 2);
  CHECK(g.until([&] { return s.job.step == JobState::Copying && s.job.doneKb > 500; }));
  s.vols.lost("usb1"), s.vols.detach("usb1");
  CHECK(g.until([&] { return !s.working; }) && s.job.step == JobState::Failed);
  printf("  aviso: %s\n", s.jobError.c_str());
  CHECK(fs::exists("usb1/SunPlay/juegos/prueba.new"));
  // Vuelve la misma: misma ranura, y se limpia lo que quedo
  CHECK(s.vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3)) == 2);
  g.until([&] { return !fs::exists("usb1/SunPlay/juegos/prueba.new"); });
  CHECK(!fs::exists("usb1/SunPlay/juegos/prueba.new"));
  // Se va la de origen
  s.startInstall(g.pkg(), 2);
  CHECK(g.until([&] { return s.job.step == JobState::Copying && s.job.doneKb > 500; }));
  s.vols.lost("usb0"), s.vols.detach("usb0");
  CHECK(g.until([&] { return !s.working; }) && s.job.step == JobState::Failed && !fs::exists("usb1/SunPlay/juegos/prueba.new"));
  g.settle();
  CHECK(s.library.packages().empty());
  // Otra unidad distinta no se confunde con la que falta
  CHECK(s.vols.attach(drive("usb0", DriveKind::Usb, "OTRA", 77)) == 3);
  // Asas antiguas
  Volume& v = g.ssd();
  spill("usb1/a.txt", "hola");
  char b[4];
  const int h = v.open("a.txt", false);
  CHECK(v.read(h, 0, b, 4) == 4);
  s.vols.lost("usb1");
  CHECK(v.read(h, 0, b, 4) == -1 && v.open("a.txt", false) == -1);
  s.vols.detach("usb1"), s.vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3));
  CHECK(v.read(h, 0, b, 4) == -1 && !v.close(h) && v.open("a.txt", false) >= 0);
  // Expulsar; la interna no se expulsa
  CHECK(s.vols.eject(2) && !v.ready() && g.hal.unmounted.size() == 1 && !s.vols.eject(0));
}

// Imagenes de disco hechas por preparar.py: superfloppy, con MBR, GPT, exFAT, NTFS y basura.
static void formats() {
  auto id = [](const std::string& img, DriveInfo& d, std::string& why) {
    d = DriveInfo{}, d.name = "modelo";
    return fatIdentify([&](uint32_t n, uint8_t* o) { return (n + 1) * 512ull <= img.size() && memcpy(o, img.data() + n * 512ull, 512); }, d, why);
  };
  DriveInfo d;
  std::string w;
  CHECK(id(slurp("../fat32.img"), d, w) && d.fs.is("FAT32") && d.serial == 0x1234ABCD && d.name.is("SUNPLAY_USB"));
  CHECK(id(slurp("../fat32_mbr.img"), d, w) && d.fs.is("FAT32") && d.serial == 0x1234ABCD && d.name.is("SUNPLAY_USB"));
  CHECK(id(slurp("../fat16.img"), d, w) && d.fs.is("FAT16") && d.serial == 0x0BADCAFE && d.name.is("modelo"));
  for (const char* f : {"../gpt.img", "../exfat.img", "../ntfs.img", "../vacio.img"}) {
    CHECK(!id(slurp(f), d, w) && w.size() > 20);
    printf("  %s: %s\n", f + 3, w.c_str());
  }
  std::mt19937 rnd(2);
  const std::string ok = slurp("../fat32_mbr.img").substr(0, 70000);
  for (int i = 0; i < 3000; ++i) {
    std::string b = ok;
    for (int k = 0; k < 20; ++k) b[(rnd() & 1 ? 0 : 1024) + rnd() % 512] = (char)rnd();
    id(b, d, w);  // valores absurdos: ni se cuelga ni lee fuera
  }
}
// Si la interna no admite la carpeta de partidas, se usa la unidad del juego (USB o MicroSD).
static void fallbackSaves() {
  for (const DriveKind kind : {DriveKind::Usb, DriveKind::Sd}) {
    clean();
    fs::remove_all("sd"), fs::create_directories("sd/SunPlay");
    fs::copy("../juego.spg", "sd/juego.spg");
    if (kind == DriveKind::Usb) fs::rename("sd/juego.spg", "usb0/juego.spg");
    Rig g;
    System& s = *g.s;
    const char* const root = kind == DriveKind::Usb ? "usb0" : "sd";
    const DriveInfo info = drive(root, kind, "Juegos", kind == DriveKind::Usb ? 2 : 4);
    const int slot = kind == DriveKind::Usb ? 1 : s.vols.attach(info);
    CHECK(g.until([&] { return !g.pkg().path.empty() && g.pkg().slot == slot; }));
    JobState j;
    CHECK(s.installer.install(g.pkg(), slot, j).empty());
    g.hal.native["prueba"] = (void*)test_game_main;
    Game q;
    CHECK(s.library.find("prueba", q));
    const std::string own = std::string(root) + "/SunPlay/partidas", mine = own + "/p1/prueba";
    auto play = [&] {
      tg.frames = 0, tg.events = 0;
      const std::string e = s.play(q);
      return e.empty() && g.until([&] { return tg.frames > 5; });
    };
    auto pause = [&] { return s.host.pause(), g.until([&] { return s.host.state() == GameHost::State::Paused; }); };
    auto save = [&] { return s.host.save() && g.until([&] { return s.host.state() == GameHost::State::Paused; }) && s.host.saveResult() == SP_OK; };
    auto quit = [&] {
      s.host.quit();
      const bool ok = g.until([&] { return s.host.state() == GameHost::State::Ended; }) && s.gameClosed();
      return g.settle(), ok;
    };
    spill("int/SunPlay/partidas", "");  // un archivo en su sitio: en la interna no se puede crear la carpeta
    // Ni en la interna ni en la del juego: aviso, sin abrir
    spill(own, "");
    CHECK(!s.play(q).empty() && !s.host.active());
    fs::remove(own);
    CHECK(play() && pause() && save() && fs::exists(mine + "/partida.sav"));
    // Errores de escritura: el guardado falla y lo de antes sigue ahi
    const std::string before = slurp(mine + "/partida.sav");
    power(0);
    CHECK(!save());
    power();
    CHECK(slurp(mine + "/partida.sav") == before);
    CHECK(quit() && s.saves.check(s.vols.at(slot), 1, "prueba") == Saves::Health::Good);
    // Con la interna ya libre se sigue en la unidad, donde esta la partida
    fs::remove("int/SunPlay/partidas");
    CHECK(play() && tg.loaded == 1 && !fs::exists("int/SunPlay/partidas/p1/prueba"));
    // Se saca la unidad jugando: no se puede guardar ni se crea nada en la interna
    s.vols.lost(root), s.vols.detach(root);
    CHECK(g.until([&] { return tg.events >> SP_EV_STORAGE_LOST & 1; }) && pause() && !save());
    CHECK(quit() && !fs::exists("int/SunPlay/partidas/p1/prueba") && slurp(mine + "/partida.sav") == before);
    CHECK(!s.play(q).empty() && !s.host.active() && !fs::exists("int/SunPlay/partidas/p1/prueba"));
    s.vols.attach(info);
    CHECK(g.until([&] { return s.library.find("prueba", q) && q.state == Game::State::Ready; }) && play() && tg.loaded == 1 && quit());
    // Un cambio de carpeta cortado (.old) en la unidad tambien cuenta, y se termina
    fs::rename(mine, mine + ".old");
    CHECK(play() && tg.loaded == 1 && fs::exists(mine) && !fs::exists("int/SunPlay/partidas/p1/prueba") && quit());
    CHECK(!g.hal.misuse);
    // Sin nada que lo impida y sin partidas previas, la interna, como siempre
    fs::remove_all(own);
    CHECK(s.saves.home(s.settings, slot, 1, "prueba") == &s.vols.at(0));
    s.settings.savesOn = 1;
    CHECK(s.saves.home(s.settings, slot, 1, "prueba") == &s.vols.at(slot));
    s.settings.savesOn = 0;
  }
}
// La interna se llena con las partidas ya dentro: se copian a la unidad del juego, no se borra nada y se sigue alli
static void fullInternal() {
  clean();
  fs::copy("../juego.spg", "usb0/juego.spg");
  Rig g;
  System& s = *g.s;
  CHECK(g.until([&] { return !g.pkg().path.empty() && g.pkg().slot == 1; }));
  JobState j;
  CHECK(s.installer.install(g.pkg(), 1, j).empty());
  g.hal.native["prueba"] = (void*)test_game_main;
  Game q;
  CHECK(s.library.find("prueba", q));
  auto play = [&] { tg.frames = 0, tg.events = 0; return s.play(q).empty() && g.until([&] { return tg.frames > 5; }); };
  auto save = [&] { s.host.pause(); return g.until([&] { return s.host.state() == GameHost::State::Paused; }) && s.host.save() && g.until([&] { return s.host.state() == GameHost::State::Paused; }) && s.host.saveResult() == SP_OK; };
  auto quit = [&] { s.host.quit(); const bool ok = g.until([&] { return s.host.state() == GameHost::State::Ended; }) && s.gameClosed(); return g.settle(), ok; };
  const std::string in = "int/SunPlay/partidas/p1/prueba", own = "usb0/SunPlay/partidas/p1/prueba";
  CHECK(play() && save() && !s.host.savesMoved() && quit() && fs::exists(in + "/partida.sav") && !fs::exists(own));
  CHECK(!fs::exists(in + "/prueba.tmp"));         // la comprobacion no deja rastro
  const std::string mine = slurp(in + "/partida.sav");
  uint64_t t, f;
  g.hal.space("int", t, f);
  g.hal.room["int"] = t - f + (40 << 10);         // quedan 40 KB
  CHECK(play() && tg.loaded == 1 && s.host.savesMoved() && s.host.saveSlot() == 1);
  CHECK(slurp(in + "/partida.sav") == mine && slurp(own + "/partida.sav") == mine);
  CHECK(save() && quit() && slurp(in + "/partida.sav") == mine);
  g.hal.room.erase("int");                        // vuelve a haber sitio: no se regresa a las viejas
  CHECK(play()); CHECK(tg.loaded == 2); CHECK(!s.host.savesMoved() && s.host.saveSlot() == 1); CHECK(quit());
  // Llena y sin partidas de este juego: directamente la del juego
  fs::remove_all(in), fs::remove_all(own);
  g.hal.space("int", t, f), g.hal.room["int"] = t - f + (40 << 10);
  CHECK(play()); CHECK(s.host.saveSlot() == 1 && !s.host.savesMoved()); CHECK(save()); CHECK(quit());
  g.hal.room.erase("int");
}
// Un juego cambia de nombre: la primera vez hereda una copia de las partidas de antes, y las de antes no se tocan
static void renamedGame() {
  clean();
  Manifest m;
  CHECK(!m.parse(R"({"format":1,"id":"nuevo","name":"N","version":"2.0.0","arch":"any","exec":"a","icon":"b","cover":"c","previous":["viejo","nuevo","../malo","otro"]})"));
  CHECK(m.previous.size() == 2 && m.previous[0].is("viejo") && m.previous[1].is("otro"));
  Rig g;
  System& s = *g.s;
  CHECK(g.until([&] { return s.vols.at(1).ready(); }));
  const std::string in = "int/SunPlay/partidas/p1/", own = "usb0/SunPlay/partidas/p1/";
  CHECK(!s.saves.inherit(1, 1, "nuevo", m.previous) && !fs::exists(in + "nuevo"));   // sin nada que heredar
  fs::create_directories(in + "viejo/sub"), spill(in + "viejo/a.sav", "uno"), spill(in + "viejo/sub/b.sav", "dos");
  CHECK(!s.saves.inherit(1, 2, "nuevo", m.previous));   // las de otro perfil no son suyas
  CHECK(s.saves.inherit(1, 1, "nuevo", m.previous) && slurp(in + "nuevo/a.sav") == "uno" && slurp(in + "nuevo/sub/b.sav") == "dos" && slurp(in + "viejo/a.sav") == "uno");
  spill(in + "viejo/a.sav", "sigue jugando al viejo");
  CHECK(!s.saves.inherit(1, 1, "nuevo", m.previous) && slurp(in + "nuevo/a.sav") == "uno");   // solo una vez
  // Las de antes se habian pasado a la unidad del juego: valen las de alli, y alli se quedan
  fs::remove_all(in + "nuevo"), fs::create_directories(own + "viejo"), spill(own + "viejo/a.sav", "buena"), spill(own + "viejo/.aqui", "1");
  CHECK(s.saves.inherit(1, 1, "nuevo", m.previous) && slurp(own + "nuevo/a.sav") == "buena" && !fs::exists(in + "nuevo"));
  CHECK(s.saves.home(s.settings, 1, 1, "nuevo") == &s.vols.at(1));
  // No caben en la interna: a la unidad del juego
  fs::remove_all(own + "nuevo"), fs::remove_all(own + "viejo");
  uint64_t t, f;
  g.hal.space("int", t, f), g.hal.room["int"] = t - f;
  CHECK(s.saves.inherit(1, 1, "nuevo", m.previous) && slurp(own + "nuevo/sub/b.sav") == "dos" && !fs::exists(in + "nuevo") && !fs::exists(in + "nuevo.new"));
  g.hal.room.erase("int");
}
static void savesTest() {
  fallbackSaves();
  fullInternal();
  renamedGame();
  clean();
  Rig g;
  System& s = *g.s;
  Volume& v = s.vols.at(0);
  fs::create_directories("int/SunPlay/partidas/p1/prueba/sub");
  spill("int/SunPlay/partidas/p1/prueba/a.sav", "uno"), spill("int/SunPlay/partidas/p1/prueba/sub/b.sav", "dos");
  CHECK(s.saves.check(v, 1, "prueba") == Saves::Health::NoBackup && s.saves.snapshot(v, 1, "prueba") && s.saves.check(v, 1, "prueba") == Saves::Health::Good);
  auto l = s.saves.list();
  CHECK(l.size() == 1 && l[0].files == 2 && l[0].bytes == 6 && l[0].backup);
  spill("int/SunPlay/partidas/p1/prueba/a.sav", "roto");
  CHECK(s.saves.check(v, 1, "prueba") == Saves::Health::Changed);
  std::string e;
  CHECK(s.saves.restore(v, 1, "prueba", e) && slurp("int/SunPlay/partidas/p1/prueba/a.sav") == "uno" && slurp("int/SunPlay/partidas/p1/prueba/sub/b.sav") == "dos" && !fs::exists("int/SunPlay/partidas/p1/prueba/sumas.json"));
  CHECK(s.saves.exportTo(l[0], 1, e) && slurp("usb0/SunPlay/partidas/p1/prueba/a.sav") == "uno" && s.saves.list().size() == 2);
  spill("int/SunPlay/respaldo/p1/prueba/a.sav", "mal");
  CHECK(s.saves.check(v, 1, "prueba") == Saves::Health::Damaged && !s.saves.restore(v, 1, "prueba", e) && slurp("int/SunPlay/partidas/p1/prueba/a.sav") == "uno");
  // Perfiles y ajustes sobreviven a apagar
  CHECK(s.profiles.add("Ana") && s.profiles.select(2) && !s.profiles.add("") && s.profiles.rename(2, "Anä"));
  s.profiles.active().volume = 33, s.profiles.played("prueba", 0, 60, true), s.profiles.save(), s.settings.brightness = 45, s.settings.ssid = "Casa \"x\"", s.settingsChanged();
  g.leave(), g.boot();
  CHECK(g.s->profiles.active().name.is("Anä") && g.s->profiles.active().volume == 33 && g.s->profiles.active().history.size() == 1 && g.s->settings.brightness == 45 && g.s->settings.ssid.is("Casa \"x\""));
  CHECK(g.s->profiles.remove(2) && !g.s->profiles.remove(1) && g.s->profiles.active().id == 1);
}

static void hidTest() {
  Events ev;
  static const uint8_t kKeyboard[] = {5, 1, 9, 6, 0xA1, 1, 5, 7, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0, 0x25, 1, 0x75, 1, 0x95, 8, 0x81, 2, 0x95, 1, 0x75, 8, 0x81, 1, 0x95, 6, 0x75, 8, 0x15, 0, 0x25, 0x65, 5, 7, 0x19, 0, 0x29, 0x65, 0x81, 0, 0xC0};
  // Receptor inalambrico con teclado y panel tactil: una interfaz con teclado y otra con raton de 12 bits
  // (informe 2), multimedia (informe 3) y teclas de sistema (4). Es la estructura de los receptores Logitech.
  static const uint8_t kCombo[] = {5, 1, 9, 2, 0xA1, 1, 0x85, 2, 9, 1, 0xA1, 0, 5, 9, 0x19, 1, 0x29, 0x10, 0x15, 0, 0x25, 1, 0x95, 0x10, 0x75, 1, 0x81, 2, 5, 1, 0x16, 1, 0xF8, 0x26, 0xFF, 7, 0x75, 0x0C, 0x95, 2, 9, 0x30, 9, 0x31, 0x81, 6, 0x15, 0x81, 0x25, 0x7F, 0x75, 8, 0x95, 1, 9, 0x38, 0x81, 6, 5, 0x0C, 0x0A, 0x38, 2, 0x95, 1, 0x81, 6, 0xC0, 0xC0,
                                   5, 0x0C, 9, 1, 0xA1, 1, 0x85, 3, 0x75, 0x10, 0x95, 2, 0x15, 1, 0x26, 0xFF, 2, 0x19, 1, 0x2A, 0xFF, 2, 0x81, 0, 0xC0,
                                   5, 1, 9, 0x80, 0xA1, 1, 0x85, 4, 0x75, 2, 0x95, 1, 0x15, 1, 0x25, 3, 9, 0x82, 9, 0x81, 9, 0x83, 0x81, 0x60, 0x75, 6, 0x81, 3, 0xC0};
  static const uint8_t kNkro[] = {5, 1, 9, 6, 0xA1, 1, 0x85, 1, 5, 7, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0, 0x25, 1, 0x75, 1, 0x95, 8, 0x81, 2, 0x19, 0, 0x29, 0x77, 0x95, 0x78, 0x81, 2, 0xC0};
  static const uint8_t kTablet[] = {5, 1, 9, 2, 0xA1, 1, 9, 1, 0xA1, 0, 5, 9, 0x19, 1, 0x29, 3, 0x15, 0, 0x25, 1, 0x95, 3, 0x75, 1, 0x81, 2, 0x95, 1, 0x75, 5, 0x81, 1, 5, 1, 9, 0x30, 9, 0x31, 0x15, 0, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 2, 0x81, 2, 0xC0, 0xC0};
  InputManager in;
  in.begin(&ev, nullptr);
  const int kb = in.attach(kKeyboard, sizeof kKeyboard, 1, "Teclado"), ms = in.attach(kCombo, sizeof kCombo, 2, "Receptor");
  CHECK(kb >= 0 && ms >= 0 && in.keyboards() == 1 && in.mice() == 1);
  // Los dos a la vez, informes intercalados
  KeyPress k;
  const auto p0 = in.pointer();
  const uint8_t a1[] = {2, 0, 4, 0, 0, 0, 0, 0}, none[8] = {}, m1[] = {2, 1, 0, 0x14, 0xC0, 0xFF, 1, 0}, m0[] = {2, 0, 0, 0, 0, 0, 0, 0};
  in.report(kb, a1, 8), in.report(ms, m1, 8);
  CHECK(in.key(k) && k.code == 0xE1 && k.down);
  CHECK(in.key(k) && k.code == 4 && k.down && k.shift && !strcmp(keyText(k, true), "A"));
  auto p = in.pointer();
  CHECK(p.left && p.x > p0.x && p.y < p0.y && p.wheel == 1);  // +20, -4 en 12 bits
  in.report(ms, m0, 8), in.report(kb, none, 8);
  CHECK(in.key(k) && !k.down && in.key(k) && !k.down && !in.key(k) && !in.pointer().left);
  // Un clic entero entre dos imagenes no se pierde
  in.report(ms, m1, 8), in.report(ms, m0, 8);
  CHECK(in.pointer().left && !in.pointer().left);
  // Ctrl + Mayus + Esc abre el menu y Esc no llega a nadie
  Event e;
  while (ev.take(e)) {}
  const uint8_t chord[] = {3, 0, 0x29, 0, 0, 0, 0, 0}, mods[] = {3, 0, 0, 0, 0, 0, 0, 0};
  in.report(kb, mods, 8), in.report(kb, chord, 8), in.report(kb, mods, 8), in.report(kb, none, 8);
  CHECK(ev.take(e) && e.type == Ev::QuickMenu);
  int esc = 0;
  while (in.key(k)) esc += k.code == 0x29;
  CHECK(!esc);
  // Tecla de inicio y volumen del receptor
  const uint8_t home[] = {3, 0x23, 2, 0, 0}, up[] = {3, 0xE9, 0, 0, 0};
  in.report(ms, home, 5), in.report(ms, up, 5);
  CHECK(ev.take(e) && e.type == Ev::QuickMenu && ev.take(e) && e.type == Ev::Input && e.a == 10);
  // Desenchufar con teclas pulsadas las suelta; volver a enchufar funciona
  in.report(kb, a1, 8), in.detach(kb);
  int down = 0;
  while (in.key(k)) down += k.down ? 1 : -1;
  CHECK(!down && in.keyboards() == 0);
  in.report(kb, a1, 8);  // informe rezagado
  CHECK(!in.key(k));
  const int kb2 = in.attach(kNkro, sizeof kNkro, 0, "NKRO");
  uint8_t nk[17] = {1};
  for (int c = 4; c < 14; ++c) nk[2 + c / 8] |= (uint8_t)(1 << c % 8);
  in.report(kb2, nk, 17);
  int n = 0;
  while (in.key(k)) n += k.down;
  CHECK(n == 10);
  // Dos teclados con la misma tecla: cuenta una vez y se suelta con el ultimo
  const int kb3 = in.attach(nullptr, 0, 1, "Sin descriptor");
  CHECK(kb3 >= 0 && in.needsBoot(kb3) && !in.needsBoot(kb2));
  const uint8_t a0[] = {0, 0, 4, 0, 0, 0, 0, 0}, many[] = {0, 0, 1, 1, 1, 1, 1, 1};
  in.report(kb3, a0, 8);
  CHECK(!in.key(k));
  in.report(kb3, many, 8), in.detach(kb2);
  n = 0;
  while (in.key(k)) n += k.code == 4;
  CHECK(!n);  // sigue pulsada en el otro; el informe de "demasiadas teclas" no la suelta
  // Posicion absoluta
  const int tb = in.attach(kTablet, sizeof kTablet, 0, "Tableta");
  const uint8_t t1[] = {1, 0xFF, 0x3F, 0xFF, 0x7F};
  in.report(tb, t1, 5), p = in.pointer();
  CHECK(tb >= 0 && abs(p.x - 400) < 3 && p.y == 479 && p.left);
  CHECK(in.attach(kTablet, 6, 0, "nada") == -1);
  // Basura: ni se cuelga ni lee fuera
  std::mt19937 rnd(5);
  for (int i = 0; i < 20000; ++i) {
    std::vector<uint8_t> d(rnd() % 90), rep(rnd() % 20);
    if (i & 1) d.assign(kCombo, kCombo + sizeof kCombo), d[rnd() % d.size()] = (uint8_t)rnd(), d.resize(rnd() % sizeof kCombo + 1), d.shrink_to_fit();
    else for (auto& x : d) x = (uint8_t)rnd();
    for (auto& x : rep) x = (uint8_t)rnd();
    HidDecoder q;
    HidReport r;
    if (q.parse(d.data(), d.size())) q.decode(rep.data(), rep.size(), r);
  }
  const KeyPress at = {0x1F, true, false, true, false, true}, eu = {0x33, true, true, false, false, false};
  CHECK(!strcmp(keyText(at, true), "@") && !strcmp(keyText(eu, true), "Ñ") && !strcmp(keyText(eu, false), ":"));
}

static void hostTest() {
  clean();
  fs::copy("../juego.spg", "usb0/juego.spg");
  Rig g;
  System& s = *g.s;
  JobState j;
  CHECK(s.installer.install(g.pkg(), 1, j).empty());
  g.hal.native["prueba"] = (void*)test_game_main;
  Game q;
  CHECK(s.library.find("prueba", q));
  auto run = [&] {
    tg.frames = 0, tg.events = 0, tg.audioDone = false, tg.dx = 0, tg.presses = 0;
    const std::string e = s.play(q);
    if (!e.empty()) printf("  %s\n", e.c_str());
    return e.empty() && g.until([&] { return tg.frames > 5; });
  };
  auto closed = [&] { return g.until([&] { return s.host.state() == GameHost::State::Ended; }) && s.gameClosed(); };
  CHECK(run());
  CHECK(!s.play(q).empty());  // solo uno a la vez
  CHECK(tg.aligned && tg.arena == 230400 && tg.arenaClean && !tg.escape && tg.data == 4 && !memcmp(tg.bytes, slurp("../paquete/datos/mapa.bin").data(), 4));
  CHECK(g.hal.kv.count("juego_activo"));
  // Mandos dentro del juego, teclado y raton a la vez
  const int kb = s.input.attach(nullptr, 0, 1, "T"), ms = s.input.attach(nullptr, 0, 2, "R");
  const uint8_t w[] = {0, 0, 0x1A, 0, 0, 0, 0, 0}, mv[] = {1, 10, 0xFB, 0};
  s.input.report(kb, w, 8);
  for (int i = 0; i < 50; ++i) s.input.report(ms, mv, 4);
  CHECK(g.until([&] { return tg.keys[0x1A] && tg.dx == 500 && tg.dy == -250 && tg.button; }));
  // Pausa: para la imagen, el reloj y el sonido, y suelta las teclas
  s.host.pause();
  CHECK(g.until([&] { return s.host.state() == GameHost::State::Paused; }));
  const uint32_t f0 = tg.frames;
  const uint64_t c0 = tg.clock;
  sleepMs(30);
  const uint64_t au = g.hal.audioFrames;
  sleepMs(120);
  int iw, ih;
  CHECK(tg.frames == f0 && g.hal.audioFrames - au < 300 && s.host.frozen(iw, ih) && iw == 320 && ih == 180);
  // Guardar desde el menu
  CHECK(s.host.save() && g.until([&] { return s.host.state() == GameHost::State::Paused; }) && s.host.saveResult() == SP_OK);
  CHECK(fs::exists("int/SunPlay/partidas/p1/prueba/partida.sav"));
  s.host.resume();
  CHECK(g.until([&] { return tg.frames > f0 + 10; }) && !tg.keys[0x1A] && !tg.button && tg.clock - c0 < 100000);
  CHECK((tg.events >> SP_EV_PAUSE & 1) && (tg.events >> SP_EV_RESUME & 1));
  // Se desconecta OTRA unidad: el juego ni se entera. La suya: aviso, y al volver sigue.
  tg.events = 0;
  s.vols.lost("usb1"), s.vols.detach("usb1");
  g.until([&] { return false; }, 60);
  CHECK(!(tg.events >> SP_EV_STORAGE_LOST & 1) && tg.read == 4);
  s.vols.lost("usb0"), s.vols.detach("usb0");
  CHECK(g.until([&] { return tg.events >> SP_EV_STORAGE_LOST & 1 && tg.read < 0; }));
  // La partida va a la interna: se puede guardar aunque el juego no tenga su unidad
  s.host.pause();
  g.until([&] { return s.host.state() == GameHost::State::Paused; });
  CHECK(s.host.save() && g.until([&] { return s.host.state() == GameHost::State::Paused; }) && s.host.saveResult() == SP_OK);
  s.vols.attach(drive("usb0", DriveKind::Usb, "SUNPLAY_USB", 2));
  s.host.resume();
  CHECK(g.until([&] { return tg.events >> SP_EV_STORAGE_BACK & 1; }));
  // Salir: sin fugas y con copia de la partida
  s.host.quit();
  CHECK(closed() && tg.audioDone && s.host.usage().big == 0 && s.host.usage().fast == 0 && !s.host.active());
  g.settle();
  CHECK(!g.hal.kv.count("juego_activo") && s.saves.check(s.vols.at(0), 1, "prueba") == Saves::Health::Good && s.profiles.active().history[0].game.is("prueba"));
  CHECK(!g.hal.misuse);
  s.library.find("prueba", q);
  // Un juego que no contesta
  CHECK(run() && tg.loaded == 1);
  tg.hang = true;
  s.host.pause();
  CHECK(g.until([&] { return s.host.stuck(); }, 5000));
  tg.hang = false;
  CHECK(g.until([&] { return s.host.state() == GameHost::State::Paused; }));
  // Una tarea que no termina: el sistema lo sabe y no libera nada a ciegas
  tg.leaveTask = true, s.host.quit();
  CHECK(g.until([&] { return s.host.state() == GameHost::State::Ended; }, 8000) && !s.gameClosed());
  tg.leaveTask = false;
}
// Abrir y cerrar muchas veces no gasta memoria.
static void stability() {
  clean();
  fs::copy("../juego.spg", "usb0/juego.spg");
  Rig g;
  System& s = *g.s;
  JobState j;
  s.installer.install(g.pkg(), 1, j);
  g.hal.native["prueba"] = (void*)test_game_main;
  Game q;
  size_t first = 0, last = 0;
  int done = 0;
  for (int i = 0; i < 60; ++i) {
    s.library.find("prueba", q), tg.frames = 0;
    if (!s.play(q).empty() || !g.until([&] { return tg.frames > 3; })) break;
    s.host.pause(), g.until([&] { return s.host.state() == GameHost::State::Paused; });
    if (i & 1) s.host.resume();
    s.host.quit();
    if (!g.until([&] { return s.host.state() == GameHost::State::Ended; }) || !s.gameClosed()) break;
    s.vols.lost("usb1"), s.vols.detach("usb1"), s.vols.attach(drive("usb1", DriveKind::Ssd, "SSD_EXTERNO", 3));
    g.settle();
    Event e;
    while (s.takeEvent(e)) {}
    ++done;
    if (i == 19) first = mallinfo2().uordblks;
    last = mallinfo2().uordblks;
  }
  printf("  60 partidas y 60 reconexiones: memoria %+ld bytes entre la 20 y la 60\n", (long)last - (long)first);
  CHECK(done == 60 && (long)last - (long)first < 20000 && !g.hal.misuse);
}

static void recoveryTest() {
  SimHal h;
  Recovery r;
  CHECK(r.boot(h).mode == Recovery::Mode::Normal);
  h.why = BootReason::Crash;
  for (int i = 0; i < 2; ++i) CHECK(Recovery().boot(h).mode == Recovery::Mode::Normal);
  auto rep = Recovery().boot(h);
  CHECK(rep.mode == Recovery::Mode::Safe && !rep.note.empty());
  Recovery ok;
  ok.boot(h), ok.stable(h);
  CHECK(Recovery().boot(h).mode == Recovery::Mode::Normal);
  // Un juego que falla siempre no bloquea la consola
  for (int i = 0; i < 6; ++i) {
    Recovery::gameStarted(h, "prueba");
    rep = Recovery().boot(h);
    CHECK(rep.mode == Recovery::Mode::Normal && rep.gameCrashed && rep.game.is("prueba"));
  }
  h.why = BootReason::Restart;
  for (int i = 0; i < 9; ++i) CHECK(Recovery().boot(h).mode == Recovery::Mode::Normal);
  Recovery::forceSafe(h);
  CHECK(Recovery().boot(h).mode == Recovery::Mode::Safe && Recovery().boot(h).mode == Recovery::Mode::Normal);
  // Biblioteca y ajustes destrozados: arranca igual
  clean();
  fs::create_directories("int/SunPlay/juegos/roto");
  for (const char* f : {"perfiles.json", "biblioteca.json", "juegos/roto/instalado.json"}) spill(std::string("int/SunPlay/") + f, "\x01\x02 basura");
  Rig g;
  CHECK(g.s->profiles.all().size() == 1 && g.s->library.games().size() == 1 && g.s->library.games()[0].state == Game::State::Damaged);
}
// El firmware solo se cambia desde un PC: un paquete de sistema no es instalable ni desde una unidad ni desde la tienda
static void noFirmware(Rig& g) {
  System& s = *g.s;
  fs::copy("../sistema.spg", "usb0/sistema.spg"), s.library.scan(1);
  SpgReader r;
  const char* why = r.open(g.usb(), "sistema.spg");
  CHECK(why && strstr(why, "desde un PC"));
  for (auto& p : s.library.packages()) CHECK(p.path != "sistema.spg" || !p.problem.empty());
  JobState j;
  CHECK(!s.installer.install(g.pkg("sistema.spg"), 2, j).empty() && !fs::exists("usb1/SunPlay/juegos/sunplay-os"));
}
static void storeTest() {
  clean();
  Rig g;
  noFirmware(g);
  System& s = *g.s;
  const std::string B = "https://ejemplo.test/sp/";
  g.hal.web[B + "catalogo.json"].body = slurp("../catalogo.json"), g.hal.web[B + "grande.spg"].body = slurp("../grande.spg");
  CHECK(Store::resolve(B + "catalogo.json", "x.spg") == B + "x.spg" && Store::resolve(B + "c.json", "/y") == "https://ejemplo.test/y" && Store::resolve(B, "../z").empty() && Store::resolve(B, "file:///etc/passwd").empty() && Store::resolve("", "ftp://a").empty());
  s.store.refresh("", true);
  CHECK(s.store.catalog().state == Catalog::State::NoServer);
  s.settings.storeUrl = (B + "catalogo.json").c_str();
  s.store.refresh(s.storeUrl(), false);
  CHECK(s.store.catalog().state == Catalog::State::Offline);
  s.wifiJoin("Casa", "mal");
  CHECK(g.until([&] { return s.monitor.wifi.state == WifiState::Failed; }) && s.settings.ssid.empty());  // lo que no funciona no se guarda
  s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return s.store.catalog().state == Catalog::State::Ready; }) && s.store.catalog().games.size() == 1);
  const StoreItem it = s.store.catalog().games[0];
  auto wait = [&] { return g.until([&] { return !s.working; }, 8000); };
  // Se corta dos veces: sigue sola donde iba
  WebFile& f = g.hal.web[B + "grande.spg"];
  f.cutAfter = 700000, g.hal.served = 0, g.hal.requests = 0;
  CHECK(s.startDownload(it, 2) && wait() && s.jobError.empty() && g.hal.requests == 2 && g.hal.served == f.body.size());
  g.settle();
  CHECK(g.installed(2) && !g.installed(0) && !g.installed(1) && fs::is_empty("usb1/SunPlay/descargas"));
  // Pausa y sigue; apaga y sigue
  g.hal.webDelayMs = 2;
  s.startDownload(it, 1);
  g.until([&] { return s.job.doneKb > 300; });
  s.job.pause = true, sleepMs(40);
  const uint32_t at = s.job.doneKb;
  sleepMs(60);
  CHECK(s.working && s.job.doneKb == at);
  s.vols.lost("usb0"), s.vols.detach("usb0"), s.job.pause = false;
  CHECK(wait() && s.job.step == JobState::Failed);
  s.vols.attach(drive("usb0", DriveKind::Usb, "SUNPLAY_USB", 2));
  const uint64_t had = Downloader::partial(g.usb(), it);
  g.hal.webDelayMs = 0, g.hal.served = 0;
  CHECK(had >= at * 1024ull && s.startDownload(it, 1) && wait() && s.jobError.empty() && g.hal.served == f.body.size() - had);
  // Servidor sin reanudacion, contenido cambiado, 404 y cancelar
  f.ranges = false, f.cutAfter = 500000;
  CHECK(s.startDownload(it, 1) && wait() && s.jobError.empty());
  f.ranges = true, f.body[90000] ^= 1;
  CHECK(s.startDownload(it, 1) && wait() && s.job.step == JobState::Failed && !Downloader::partial(g.usb(), it));
  g.hal.web.erase(B + "grande.spg");
  CHECK(s.startDownload(it, 1) && wait() && s.job.step == JobState::Failed);
  g.hal.web[B + "grande.spg"].body = slurp("../grande.spg"), g.hal.webDelayMs = 3;
  s.startDownload(it, 1), g.until([&] { return s.job.doneKb > 200; }), s.job.cancel = true;
  CHECK(wait() && s.job.step == JobState::Cancelled && !Downloader::partial(g.usb(), it));
  g.hal.web[B + "catalogo.json"].body = "<html>";
  s.store.refresh(s.storeUrl(), true);
  CHECK(s.store.catalog().state == Catalog::State::Failed);
}
// SunPlay Connect con un C6 simulado: ausente, lento, que se reinicia, que pierde el enlace...
static void network() {
  clean();
  auto state = [](Rig& g) { return g.s->net.status().state; };
  {  // al arrancar no se toca la radio si nunca se ha conectado a mano
    Rig g;
    g.s->settings.wifiOn = true, g.s->settings.ssid = "Casa", g.s->settings.pass = "secreta123", g.s->settings.save(g.hal);
    g.leave(), g.boot(), g.until([&] { return false; }, 150);
    CHECK(g.hal.wifi.calls == 0 && state(g) == WifiState::Off);
    // Conexion a mano: funciona, se guarda y deja el fusible en "de fiar"
    System& s = *g.s;
    s.settings.ssid = "", s.wifiJoin("Casa", "secreta123");
    CHECK(g.until([&] { return state(g) == WifiState::Online; }) && g.until([&] { return s.settings.ssid.is("Casa") && s.settings.pass.is("secreta123"); }));
    CHECK(s.net.status().ip.is("192.168.1.40") && g.until([&] { return s.net.status().rssi == -52; }) && g.hal.kv["red_fusible"][0] == 1);
    // Con eso, el arranque siguiente si se conecta solo
    g.leave(), g.boot();
    CHECK(g.until([&] { return state(g) == WifiState::Online; }));
    // La consola se reinicia a mitad del intento: fusible abierto y no se repite
    g.leave(), g.hal.kv["red_fusible"] = std::string(1, 2);
    const int calls = g.hal.wifi.calls;
    g.boot(), g.until([&] { return false; }, 150);
    CHECK(g.s->net.tripped() && g.hal.wifi.calls == calls && !g.s->notices().empty() && g.hal.kv["red_fusible"][0] == 0);
    g.leave(), g.boot(), g.until([&] { return false; }, 100);
    CHECK(g.hal.wifi.calls == calls && !g.s->net.tripped());
  }
  Rig g;
  System& s = *g.s;
  SimHal::SimRadio& r = g.hal.wifi;
  // El C6 no contesta y tarda: la interfaz sigue viva y el error llega
  r.present = false, r.upMs = 400;
  const uint64_t t0 = micros();
  s.wifiJoin("Casa", "secreta123");
  for (int i = 0; i < 20; ++i) s.tick(), s.net.status(), s.net.networks();
  CHECK(micros() - t0 < 50000 && g.until([&] { return state(g) == WifiState::Absent; }) && g.hal.kv["red_fusible"][0] != 2);
  r.present = true, r.upMs = 5;
  // Poca memoria: ni lo intenta
  g.hal.mem.fastFree = 40 << 10;
  const int before = r.ups;
  s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return state(g) == WifiState::Failed; }) && r.ups == before);
  g.hal.mem.fastFree = 300 << 10;
  // Clave mala: dos intentos y para. Red que no existe: cuatro
  s.wifiJoin("Casa", "mala");
  CHECK(g.until([&] { return state(g) == WifiState::Failed; }, 8000));
  s.net.scan();
  CHECK(s.net.scanning() && g.until([&] { return !s.net.scanning(); }) && s.net.networks().size() == 2 && s.net.networks()[0].ssid.is("Cafe"));
  s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return state(g) == WifiState::Online; }));
  // Avisos rezagados tras apagar: no cambian nada
  s.wifi(false);
  CHECK(g.until([&] { return s.net.idle(); }));
  r.push({Radio::Event::GotIp, false, false, "10.0.0.1"}), r.push({Radio::Event::Disconnected}), g.until([&] { return false; }, 200);
  CHECK(state(g) == WifiState::Off && !r.awake);
  s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return state(g) == WifiState::Online; }));
  // El router corta: vuelve solo
  r.joined = false, r.push({Radio::Event::Disconnected});
  CHECK(g.until([&] { return state(g) != WifiState::Online; }) && g.until([&] { return state(g) == WifiState::Online; }));
  // El C6 se reinicia: se rehace el enlace entero y vuelve
  const int ups = r.ups, downs = r.downs;
  r.push({Radio::Event::ModuleReset});
  CHECK(g.until([&] { return state(g) != WifiState::Online; }) && g.until([&] { return state(g) == WifiState::Online; }) && r.ups == ups + 1 && r.downs == downs + 1);
  // Una rafaga de fallos del enlace cuenta como uno (el controlador los repite en bucle)
  for (int i = 0; i < 50; ++i) r.push({Radio::Event::LinkLost});
  CHECK(g.until([&] { return r.downs == downs + 2; }) && g.until([&] { return state(g) == WifiState::Online; }));
  // A la tercera en dos minutos, se rinde y lo dice
  r.push({Radio::Event::LinkLost});
  CHECK(g.until([&] { return state(g) == WifiState::Failed; }) && s.net.status().note.s[0]);
  // Se reinicia en cada intento: tambien se para
  r.resetsOnJoin = true, s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return state(g) == WifiState::Failed; }, 12000));
  r.resetsOnJoin = false;
  // Jugar calla la radio y la devuelve al salir
  fs::copy("../juego.spg", "usb0/juego.spg"), s.library.scan(1);
  JobState j;
  s.installer.install(g.pkg(), 1, j), g.hal.native["prueba"] = (void*)test_game_main;
  s.wifiJoin("Casa", "secreta123");
  CHECK(g.until([&] { return state(g) == WifiState::Online; }));
  Game q;
  tg.frames = 0, s.library.find("prueba", q);
  CHECK(s.play(q).empty() && g.until([&] { return tg.frames > 3; }) && !r.awake && r.linked);
  const int quiet = r.calls;
  g.until([&] { return false; }, 300);
  CHECK(r.calls == quiet);
  // El C6 se cae a mitad de la partida: se cierra el enlace y no se vuelve a encender hasta que acabe
  const int upsGame = r.ups;
  r.push({Radio::Event::ModuleReset});
  CHECK(g.until([&] { return !r.linked; }));
  g.until([&] { return false; }, 2600);
  CHECK(r.ups == upsGame && !r.awake && s.host.active());  // durante el juego, ni una llamada
  s.host.quit();
  CHECK(g.until([&] { return s.host.state() == GameHost::State::Ended; }) && s.gameClosed() && g.until([&] { return state(g) == WifiState::Online; }));
  // Un C6 colgado que no avisa de nada: se nota y se rehace el enlace
  const int upsMute = r.ups;
  r.mute = true;
  CHECK(g.until([&] { return r.downs > upsMute || state(g) != WifiState::Online; }, 12000));
  r.mute = false;
  CHECK(g.until([&] { return state(g) == WifiState::Online; }) && r.ups > upsMute);
  // Sin memoria para el juego tras usar la red: reinicia y lo abre al volver
  g.hal.mem.fastFree = 20 << 10;
  CHECK(!s.play(q).empty() && g.hal.restarts == 1 && g.hal.kv["abrir_juego"] == "prueba");
  g.hal.mem.fastFree = 300 << 10;
  g.leave(), g.boot();
  CHECK(g.s->pendingGame() == "prueba" && g.s->pendingGame().empty() && !g.hal.kv.count("abrir_juego"));
  CHECK(!r.wrongThread);  // todo desde la tarea de red
}
int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  if (c > 1) fs::create_directories(v[1]), fs::current_path(v[1]);  // cada grupo, en su carpeta: se pueden lanzar a la vez
  static const struct { const char* name; void (*f)(); } T[] = {{"base", base}, {"paquetes", packages}, {"instalacion", install}, {"cortes", powerCuts}, {"unidades", drives}, {"partidas", savesTest}, {"formatos", formats},
                                                               {"mandos", hidTest}, {"juego", hostTest}, {"estabilidad", stability}, {"recuperacion", recoveryTest}, {"tienda", storeTest}, {"red", network}};
  for (auto& t : T) {
    if (c > 1 && strcmp(v[1], t.name)) continue;
    const int b = bad, g = good;
    const uint64_t t0 = micros();
    t.f();
    printf("%-14s %s  %d comprobaciones, %.1f s\n", t.name, bad == b ? "bien" : "MAL ", good + bad - g - b, (double)(micros() - t0) / 1e6);
  }
  printf("%d bien, %d mal\n", good, bad);
  fflush(stdout);
  _exit(bad != 0);
}
