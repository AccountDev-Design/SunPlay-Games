#include "game/game.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>
namespace gp4 {
using namespace theme;
static Gfx* velo_ = nullptr;
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

bool Game::begin(Platform* p) {
  plat = p;
  sonda.memoria(plat->memory());                 // lo libre antes de pedir nada: de ahi sale lo que gasta el juego
  if (!plat->loadConfig(&cfg, sizeof cfg) || !cfg.valid()) cfg.defaults();
  if (!r.create(kMaxPal)) return false;
  Hud::whole = [](uint16_t c, int a) { if (velo_) velo_->veil(c, a); }, velo_ = r.gfx;
  void* q = fastAlloc(sizeof(Storage));  // Game (esta clase) tambien debe estar en memoria interna o ser estatica
  void* m = bigAlloc(sizeof(Session));
  void* n = bigAlloc(sizeof(Missions));
  void* w = bigAlloc(sizeof(WorldData));
  void* a = bigAlloc(sizeof(Assets));
  void* b = bigAlloc(sizeof(Pasada));
  if (!q || !m || !n || !w || !a || !b || !audio.begin()) return false;
  queue = new (q) Storage;
  s = new (m) Session;
  mis = new (n) Missions;
  world_ = new (w) WorldData;
  assets_ = new (a) Assets;
  pasada = new (b) Pasada;
  if (!saves.begin(queue, plat->usb())) return false;
  h_ = Hud{r.gfx->pixels(), r.w(), r.h()};
  memset(h_.px, 0, (size_t)(h_.w * h_.h) * 2);
  loadStep_ = 1;
  queue->post(doLoad, this);
  return true;
}
// Todos los ajustes pasan por aqui: cada uno cambia algo que se ve, se oye o se nota.
void Game::applySettings() {
  const uint8_t bus[(int)Bus::Count] = {cfg.vSfx, cfg.vVoice, cfg.vAmbient, cfg.vUi, cfg.vCar, cfg.vWeather};
  audio.volumes(cfg.vMaster, cfg.vMusic, bus);
  audio.smallSpeaker(!cfg.bigSpeaker);
  plat->brightness(cfg.bright);
  if (!pasada->on) sonda.on = cfg.showFps >= 3, sonda.serie = cfg.showFps == 4;
  if (!loaded_) return;
  s->cam.autoCenter = cfg.autoCenter;
  static const float Dist[3] = {.82f, 1, 1.25f}, Fov[5] = {46, 51, 56, 62, 68};
  s->cam.reach = Dist[cfg.camDist % 3], s->cam.fovBase = Fov[cfg.fov % 5], s->cam.shakeK = (float)cfg.shake / 5;
  s->missionCars = 4 + cfg.traffic * 26 / 10, s->missionPeople = 3 + cfg.people * 27 / 10;
  s->traffic.limit = 4 + cfg.traffic * 37 / 10, s->crowd.limit = 3 + cfg.people * 33 / 10;
  s->traffic01 = .35f + .09f * (float)cfg.traffic, s->people01 = .35f + .09f * (float)cfg.people;
  static const int Turns[3] = {50, 20, 8};
  s->cars.fleet.turns = Turns[cfg.farSim % 3];
  static const float Time[3] = {30, 60, 120};
  s->weather.timeScale = Time[cfg.timeSpeed % 3];
  static const float Reach[4] = {380, 560, 700, 840};
  s->reach = Reach[cfg.reach & 3];
  s->view.shadowQ = cfg.shadows, s->view.lightQ = cfg.lights, s->view.particles = s->effects = cfg.particles;
  s->reflect = cfg.reflect, s->haze = cfg.fog, s->water = cfg.water;
  s->people.faceRange = cfg.lod == 0 ? 5.f : cfg.lod == 1 ? 9.f : 13.f;
  gfxMipBias = 2 - cfg.tex;
  static const int Full[3] = {3, 8, 14};
  s->cars.full = Full[cfg.physics % 3], s->cars.fine = cfg.collide ? 2 : 1;
  static const int Motas[3] = {40, 72, Destrozos::kMotas};
  s->cars.destrozos.motas = cfg.particles ? Motas[cfg.physics % 3] : 0;
  static const float Harm[3] = {.35f, 1, 1.7f};
  s->cars.harm = Harm[cfg.damage % 3];
  static const int Sueltos[3] = {2, 4, 6}, Cuerpos[3] = {2, 4, 6};
  s->cars.maxSueltos = Sueltos[cfg.physics % 3], s->accidentes.cerca = Cuerpos[cfg.physics % 3];
  static const float Escala[4] = {1, .25f, .35f, .5f};
  s->cine.ajustes.lenta = cfg.slowmo, s->cine.ajustes.escala = Escala[cfg.slowmo & 3], s->cine.ajustes.camara = cfg.crashCam;
  s->r->gfx->setEnvironment(s->environment(), 1);
}
void Game::saveSettings() {
  cfg.seal();
  plat->saveConfig(&cfg, sizeof cfg);
  cfgDirty_ = false;
}
// Detalle automatico: si falta tiempo acorta distancias y simplifica lo lejano, y lo recupera despacio. La resolucion no se toca nunca.
void Game::setQuality() {
  if (pasada->on) { s->lod = s->stream.lod = .85f; return; }   // en el banco el detalle no cambia: las pasadas se comparan
  static const float Fix[3] = {.72f, .9f, 1.1f};
  if (cfg.dynamic) lod.update(perf.work, 2, budget());
  else lod.value = 1;
  s->cars.govern(perf.work > budget(), (float)s->cars.ciclos / (sonda.mhz > 0 ? sonda.mhz : 360));
  s->lod = fminf(lod.value, 1.12f) * Fix[cfg.lod % 3];
  s->stream.lod = s->lod;
  // Si con el detalle al minimo aun no llega, se simplifica antes lo que no se mira: nunca se quita gente ni se toca la resolucion
  if (cfg.dynamic) press_ = clampf(press_ + (lod.value <= .52f && perf.work > budget() * 24 / 25 ? -.02f : lod.value > .6f || perf.work < budget() * 4 / 5 ? .005f : 0), .66f, 1), s->lod *= press_;
  // Un atasco con gente y puertas abiertas junta demasiados triangulos: se recorta enseguida y se recupera despacio
  constexpr float kMany = 5600;
  const GfxStats g = r.gfx->stats();
  if (const float n = (float)(g.trisOut + g.trisDropped); n > kMany) crowd_ = fmaxf(.5f, crowd_ * kMany / n);
  else if (n < kMany * .9f) crowd_ = fminf(1, crowd_ + .01f);
  s->lod *= crowd_;
}

// ---- Tarea de almacenamiento ----
bool Game::io() {
  if (queue->step()) return true;
  if (!ioOn_.load(std::memory_order_acquire)) return false;
  bool w = audio.stream();
  if (s->stream.step()) w = true;
  return w;
}
static uint8_t* readAll(FileSystem& fs, const char* path, size_t& n, std::atomic<int>* pct, int a, int b) {
  const int64_t size = fs.size(path);
  if (size <= 0 || size > 12 << 20) return nullptr;
  uint8_t* m = (uint8_t*)bigAlloc((size_t)size + 64);
  if (!m) return nullptr;
  m = (uint8_t*)(((uintptr_t)m + 63) & ~(uintptr_t)63);
  const int f = fs.open(path, false);
  bool ok = f >= 0;
  for (int64_t o = 0; ok && o < size; o += 1 << 16) {
    const uint32_t k = (uint32_t)(size - o < 1 << 16 ? size - o : 1 << 16);
    ok = fs.read(f, (uint32_t)o, m + o, k) == (int32_t)k;
    if (pct) pct->store(a + (int)((b - a) * (o + k) / size));
  }
  if (f >= 0) fs.close(f);
  n = (size_t)size;
  return ok ? m : nullptr;
}
// El juego de letras e iconos de una resolucion, sobre el que hubiera. Mientras se lee, artOk_ es falso y nadie dibuja letra
static bool leeLetra(FileSystem& fs, int mode, uint8_t*& mem, uint8_t* logos, size_t sitio, size_t& n, uint32_t* portada = nullptr) {
  Art::Index x;
  const int f = fs.open("gp4/interfaz.bin", false);
  if (f < 0) return false;
  bool ok = fs.read(f, 0, &x, sizeof x) == (int32_t)sizeof x && x.magic == Art::kIndex && x.n == (uint32_t)kScreenModes && x.set[mode].w == kScreenMode[mode].w && x.set[mode].size <= x.most && x.most < 1u << 20;
  if (ok && !mem) mem = (uint8_t*)bigAlloc(x.most + 16);   // sitio para la mayor: cambiar de resolucion no pide memoria
  ok = ok && mem;
  auto lee = [&](uint32_t at, uint32_t size, uint8_t* to) { for (uint32_t o = 0; ok && o < size; o += 1 << 15) { const uint32_t k = size - o < 1 << 15 ? size - o : 1 << 15; ok = fs.read(f, at + o, to + o, k) == (int32_t)k; } };
  if (ok) lee(x.set[mode].at, x.set[mode].size, mem), n = x.set[mode].size;
  if (ok && logos && x.set[mode].logoSize <= sitio) lee(x.set[mode].logoAt, x.set[mode].logoSize, logos), portada && x.set[mode].pad && x.set[mode].pad + kScreenW * kScreenH * 2u <= x.set[mode].logoSize ? (void)(*portada = x.set[mode].pad) : (void)0;
  return fs.close(f), ok;
}
void Game::doArt(void* g) {
  auto& G = *(Game*)g;
  size_t n = 0;
  const int m = G.artWant_;
  const bool ok = leeLetra(*G.plat->usb(), m, G.artMem_, nullptr, 0, n) && G.art.open(G.artMem_, n);
  G.artSet_ = ok ? m : -1, G.artBusy_.store(false, std::memory_order_release), G.artOk_.store(ok, std::memory_order_release);
}
void Game::doLoad(void* g) {
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  const char* e = nullptr;
  size_t n = 0;
  // Los logotipos solo se ven mientras carga: de prestado, en la memoria de los triangulos, que aun no hacen falta
  uint8_t* const logos = (uint8_t*)G.r.buf.tris;
  uint32_t donde = 0;
  if (!leeLetra(fs, G.r.mode, G.artMem_, logos, (size_t)G.r.buf.maxTris * sizeof(STri), n, &donde) || !G.art.open(G.artMem_, n)) e = "No se puede leer interfaz.bin"; else G.art.logos(logos);
  if (!e && donde) G.portada_ = (const uint16_t*)(logos + donde);
  G.artSet_ = G.r.mode;
  G.artOk_ = !e;
  if (!e && !(G.common_ = readAll(fs, "gp4/comun.gp4", n, &G.loadPct_, 2, 48))) e = "No se puede leer comun.gp4";
  if (!e) e = G.assets_->open(G.common_, n);
  if (!e) e = G.world_->load(fs, "gp4/mundo.bin");
  if (!e) e = G.world_->loadFolk(fs, "gp4/poblacion.bin");
  G.loadPct_ = 60;
  if (!e) e = G.audio.open(&fs, "gp4/audio.gp4");
  if (!e) G.audio.openVoices(&fs, "gp4/voces.bin");  // sin voces se puede jugar: quedan los subtitulos
  if (!e) G.s->dialogo.bancos.open(&fs);
  G.loadPct_ = 68;
  if (!e) e = G.s->begin(&fs, G.assets_, G.world_, &G.r);
  G.loadPct_ = 100;
  G.loadError_ = e;
  G.loadStep_.store(e ? 3 : 2, std::memory_order_release);
}
bool Game::finishLoading() {
  if (!r.attach(assets_->bank())) {
    error = "El motor no acepta los recursos";
    return false;
  }
  mis->begin(s);
  s->letreros.fuente(&art);
  s->view.recorta(*r.gfx);
  art.logos(nullptr), portada_ = nullptr;
  loaded_ = true;
  ioOn_.store(true, std::memory_order_release);
  saves.scan();
  applySettings();
  return true;
}

// ---- Partida ----
void Game::newGame() {
  mis->reset();
  s->eco.reset(), s->other = Session::HeroState{}, s->other.eco.reset();
  s->eco.money = 60;                              // una propina de cumpleanos
  s->homeStage = 0, s->edad = 0;                  // la historia empieza cuando Mateo tiene nueve anos
  s->crime.stats = {}, s->crime.arsenal.found = 0, s->crime.armory.memo = {};
  s->intro = false, s->cam.forced = false;
  s->weather.frozen = false;
  s->cars.clear(), s->cars.fleet.reset(), s->crowd.clear(), s->crowd.folk.reset();
  const WPoi& a = world_->poi[std::max(0, world_->poiNamed("Casa de los Salazar"))];
  const V3 at = V3{a.x, a.y + .5f, a.z} - V3{sinF(a.yaw), 0, cosF(a.yaw)} * 2.6f;   // lejos de la puerta: que saltar una frase no la abra
  s->start(at, a.yaw + PI, 7, 1);
  for (auto& q : pin_) q = {};
  pinNow_ = -1, scenesSeen = 1, credEnd_ = credVistos_ = false;
  played = 0, playing = true;
  autoT_ = 0, lastZone_ = -1, zoneT_ = zoneShow_ = 0, moneyWas_ = s->eco.money, objWas_ = nullptr, tvOn_ = false;
  go(Screen::Play);
  if (cfg.autosave && !saves.busy()) {            // salir a mitad de la primera mision no obliga a empezar de cero
    SaveData& d = *saves.draft();
    capture(d);
    SaveData::Hero& h = d.hero[s->hero];          // el fundido aun no lo ha colocado: sin esto, al continuar saldria en la esquina del mapa
    h.x = at.x, h.y = at.y, h.z = at.z, h.yaw = a.yaw + PI;
    saves.write(0);
  }
  mis->startStory(0);  // la historia empieza sola
}
void Game::bench() {
  if (!loaded_ || playing || saves.busy()) return;
  const uint8_t keep = cfg.autosave;             // la partida que se monta para medir no debe pisar el guardado automatico
  cfg.autosave = 0, newGame(), cfg.autosave = keep;
  mis->abort(""), mis->giveUp(), mis->reset();
  playing = false, benchState_ = 0;
  audio.stopAll(), audio.music(Track::None, .2f);
  pasada->start(), go(Screen::Bench);
}
void Game::benchBack() {                          // a la misma fila de Configuracion de la que se salio
  if (pasada->on) pasada->stop(), applySettings(), toMenu();
  go(Screen::Main), open(Screen::Settings), page_ = 9, restoreSel_ = benchSel_;
}
void Game::doBench(void* g) {  // tarea de almacenamiento: el informe queda junto a las partidas, y sale por el puerto serie
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  static char b[700];
  const char* const p = "gp4/banco.txt";
  if (fs.size(p) >= 0) fs.remove(p);
  const int h = fs.open(p, true);
  bool ok = h >= 0;
  for (int k = -1; k < G.pasada->hechas; ++k) {
    const int n = G.pasada->texto(b, sizeof b, G.plat->version(), k);
    G.plat->log(b);
    ok = ok && fs.write(h, b, (uint32_t)n);
  }
  if (h >= 0) ok = fs.close(h) && ok;
  G.benchState_.store(ok ? 2 : 3, std::memory_order_release);
}
void Game::toMenu() {
  if (film.playing()) film.update(0, *s, true);
  if (mis->active()) mis->abort("");
  mis->giveUp();
  s->dialogo.calla(Prio::Cine);
  playing = false;
  s->col.setRoom(nullptr);
  s->cars.clear(), s->cars.fleet.reset(), s->crowd.clear();
  s->edad = 2;
  if (const int k = world_->placeNamed("Óvalo de Bayóvar"); k >= 0) s->start({world_->place[k].x, world_->place[k].y, world_->place[k].z}, 0, 17.6f, 3);
  menuView_.start(*s);
  audio.stopAll();
  audio.music(Track::Menu);
  if (!saves.busy()) saves.scan();
  go(Screen::Main);
}
static SaveData::Car carOf(const OwnedCar& c) { return {c.kind, c.paint, c.on, c.tuned, c.model, 0, c.health, c.fuel}; }
static void heroOut(SaveData::Hero& h, const Economy& e, V3 p, float yaw, float health, const Bag& bag) {
  h = SaveData::Hero{};
  h.x = p.x, h.y = p.y, h.z = p.z, h.yaw = yaw, h.health = health;
  h.money = e.money, h.bank = e.bank, h.debt = e.debt, h.earned = e.earned, h.spent = e.spent, h.fines = e.fines, h.visited = e.visited;
  h.km = e.km, h.walked = e.walked, h.outfits = e.outfits, h.wearing = e.wearing, h.gear = bag.now >= 0 ? bag.slot[bag.now].id : 0, h.ammo = bag.now >= 0 ? bag.slot[bag.now].ammo : 0, h.placed = 1;
  for (int i = 0; i < (int)Item::Count; ++i) h.items[i] = e.items[i];
  for (int i = 0; i < 8; ++i) h.garage[i] = carOf(e.garage[i]);
}
void Game::capture(SaveData& d) const {
  d = SaveData{};
  Session& S = *s;
  V3 p = S.where();
  float yaw = S.inside() >= 0 ? S.poi(S.inside()).yaw + PI : S.player.heading();
  if (S.inside() >= 0) p = S.outside(S.poi(S.inside()));
  Economy e = S.eco;
  for (int i = 0; i < Vehicles::kMax; ++i)  // los coches propios que estan en la calle guardan su estado actual
    if (const Vehicle& c = S.cars[i]; c.mode != CarMode::None && c.garage >= 0) e.garage[c.garage].health = c.health, e.garage[c.garage].fuel = c.fuel, e.garage[c.garage].paint = c.paint;
  // El vehiculo que conduce o el mas cercano que no sea de una mision
  int b = S.player.car();
  if (b < 0) {
    float bd = 30;
    for (int i = 0; i < Vehicles::kMax; ++i)
      if (S.cars[i].mode == CarMode::Loose && !S.cars[i].driver && flat(S.cars[i].p, p) < bd) bd = flat(S.cars[i].p, p), b = i;
  }
  if (b >= 0 && S.player.state != PState::Ride && !S.cars[b].mission && !S.cars[b].dead()) {
    const Vehicle& c = S.cars[b];
    d.last = {(uint8_t)c.kind.k, c.paint, (uint8_t)(c.garage >= 0 ? 2 + c.garage : 1), c.tuned, c.kind.model, (uint16_t)(c.fleet + 1), c.health, c.fuel};
    d.lx = c.p.x, d.ly = c.p.y, d.lz = c.p.z, d.lyaw = c.yaw;
    if (S.player.car() >= 0) p = S.cars.door(b);  // al cargar aparece de pie junto a la puerta
  }
  d.who = 0, d.edad = S.edad;
  heroOut(d.hero[S.hero], e, p, yaw, S.player.health, S.crime.arsenal.stored());
  heroOut(d.hero[S.hero ^ 1], S.other.eco, S.other.p, S.other.yaw, S.other.health, S.other.bag);
  for (int k = 0; k < 2; ++k) {
    const Bag& b = k == S.hero ? S.crime.arsenal.bag : S.other.bag;
    SaveData::Arms& a = d.arms[k];
    a.on = 1, a.now = b.now;
    for (int i = 0; i < Bag::kSlots; ++i) a.id[i] = b.slot[i].id, a.ammo[i] = b.slot[i].ammo;
  }
  const Armory::Memo& M = S.crime.armory.memo;
  d.stashes = S.crime.arsenal.found, d.shopClosed = M.closed, d.shopGrudge[0] = M.grudge[0], d.shopGrudge[1] = M.grudge[1], d.shopIncidents = M.incidents;
  d.hour = S.weather.hour(), d.day = S.weather.day(), d.sky = (int)S.weather.sky(), d.played = played;
  d.missions = (uint32_t)mis->done, d.missions2 = (uint32_t)(mis->done >> 32), d.spots = mis->spots, d.races = mis->races, d.favores = mis->favores, d.scenes = scenesSeen, d.home = S.homeStage;
  for (int i = 0; i < SC_COUNT; ++i) d.choice[i] = mis->choice[i];
  for (int i = 0; i < 8; ++i) d.best[i] = mis->best[i], d.pin[i] = pin_[i];
  d.fares = mis->fares, d.parcels = mis->parcels, d.arrests = S.crime.stats.arrests, d.escapes = S.crime.stats.escapes;
  snprintf(d.place, sizeof d.place, "%.39s", S.street());
  for (int i = 0; i < (int)Good::Count; ++i) d.goods[S.hero][i] = e.goods[i], d.goods[S.hero ^ 1][i] = S.other.eco.goods[i];
  for (int i = 0; i < Cases::kMax; ++i) d.cases[i] = S.crime.cases.list[i];
  for (int i = 0; i < Cases::kShops; ++i) (i < 64 ? d.shops[i] : d.shops2[i - 64]) = S.crime.cases.shop[i];
  d.looted = S.crime.stats.looted, d.robberies = S.crime.stats.robberies, d.tickets = S.crime.stats.tickets;
  d.origen = kOrigenE;
  d.nfleet = S.cars.fleet.save(d.fleet, 90), d.nfolk = S.crowd.folk.save(d.folk, 500);
}
void Game::restore(const SaveData& d) {
  s->fondo();                                    // lo que quedaba a medias del menu, con su camara: antes, y no encima de lo que se carga
  Session& S = *s;
  auto good = [](float v, float lo, float hi, float def) { return v >= lo && v <= hi ? v : def; };  // tambien rechaza NaN
  auto heroIn = [&](const SaveData::Hero& h, Economy& e) {
    e.reset();
    e.money = h.money, e.bank = h.bank, e.debt = h.debt, e.earned = h.earned, e.spent = h.spent, e.fines = h.fines, e.visited = h.visited;
    e.km = h.km, e.walked = h.walked, e.outfits = (uint16_t)(h.outfits | 1), e.wearing = (uint8_t)(h.wearing < (uint32_t)kOutfits ? h.wearing : 0);
    for (int i = 0; i < (int)Item::Count; ++i) e.items[i] = h.items[i] < 10 ? h.items[i] : 9;
    for (int i = 0; i < 8; ++i)
      if (const SaveData::Car& c = h.garage[i]; c.on && c.kind < (uint8_t)CarKind::Count) {
        OwnedCar& o = e.garage[i];
        o.on = true, o.kind = c.kind, o.paint = c.paint & 15, o.tuned = c.tuned, o.model = c.model < kModels ? c.model : kNoModel, o.health = good(c.health, 0, 100, 60), o.fuel = good(c.fuel, 0, 1, .5f);
      }
  };
  mis->reset();
  s->dialogo.calla(Prio::Cine);
  S.intro = false, S.cam.forced = false, S.weather.frozen = false;
  S.cars.clear(), S.cars.fleet.reset(), S.crowd.clear(), S.crowd.folk.reset();
  S.cars.fleet.restore(d.fleet, d.nfleet < 0 ? 0 : d.nfleet > 90 ? 90 : d.nfleet), S.crowd.folk.restore(d.folk, d.nfolk < 0 ? 0 : d.nfolk > 500 ? 500 : d.nfolk, {d.hero[0].x, 0, d.hero[0].z});
  S.edad = d.edad < 0 || d.edad > 2 ? 2 : d.edad;
  const SaveData::Hero &h = d.hero[S.hero], &o = d.hero[S.hero ^ 1];
  S.other = Session::HeroState{};
  heroIn(o, S.other.eco);
  S.other.p = {good(o.x, 0, kWorldW, 5000 + kCorrido), good(o.y, -10, 2200, 300), good(o.z, 0, kWorldD, 11500)}, S.other.yaw = good(o.yaw, -10, 10, 0), S.other.health = good(o.health, 1, 100, 100), S.other.placed = o.placed != 0;
  auto bagIn = [&](int k) {
    Bag b;
    const SaveData::Arms& a = d.arms[k];
    for (int i = 0; i < Bag::kSlots; ++i) b.slot[i].id = a.id[i], b.slot[i].ammo = a.ammo[i];
    b.now = (int8_t)(a.now >= 0 && a.now < Bag::kSlots ? a.now : -1);
    if (const SaveData::Hero& h = d.hero[k]; !a.on && h.gear >= G_BATON && h.gear <= G_BURST) b = Bag{}, b.slot[0].id = (uint8_t)h.gear, b.slot[0].ammo = (uint16_t)(h.ammo > 0 && h.ammo < 200 ? h.ammo : 0), b.now = 0;
    return b;
  };
  S.crime.arsenal.set(bagIn(S.hero ^ 1)), S.other.bag = S.crime.arsenal.stored();  // set() descarta lo que no valga
  const float hours = (float)d.day * 24 + 24 * 30;
  S.crime.arsenal.found = d.stashes & ((1u << Arsenal::kStashes) - 1);
  S.crime.armory.memo = {good(d.shopClosed, 0, hours, 0), {good(d.shopGrudge[0], 0, hours, 0), good(d.shopGrudge[1], 0, hours, 0)}, d.shopIncidents < 0 ? 0 : d.shopIncidents > 99 ? 99 : d.shopIncidents};
  S.homeStage = d.home < 0 ? 0 : d.home > 2 ? 2 : d.home;
  const WPoi& casa = world_->poi[std::max(0, world_->poiNamed("Casa de los Salazar"))];
  const bool nada = h.x < 1 && h.z < 1;
  S.start({nada ? casa.x : good(h.x, 0, kWorldW, casa.x), nada ? casa.y + .5f : good(h.y, -10, 2200, casa.y) + .5f, nada ? casa.z : good(h.z, 0, kWorldD, casa.z)}, good(h.yaw, -10, 10, 0), good(d.hour, 0, 24, 9), (uint32_t)d.day * 31 + 7);
  heroIn(h, S.eco);
  S.weather.setDay(d.day);
  if (d.sky >= 0 && d.sky < (int)Sky::Count) S.weather.setSky((Sky)d.sky, 3), S.weather.snap();
  S.player.health = good(h.health, 1, 100, 100);
  S.crime.arsenal.set(bagIn(S.hero));
  for (int i = 0; i < (int)Good::Count; ++i) S.eco.goods[i] = std::min<uint8_t>(d.goods[S.hero][i], 99), S.other.eco.goods[i] = std::min<uint8_t>(d.goods[S.hero ^ 1][i], 99);
  S.crime.cases.clear();
  for (int i = 0; i < Cases::kMax; ++i)
    if (const Case& k = d.cases[i]; k.state && k.state < 3 && k.crime < (uint8_t)Crime::Count && k.heat <= 100 && k.poi < world_->npoi && good(k.x, 0, kWorldW, -1) >= 0 && good(k.z, 0, kWorldD, -1) >= 0 && good(k.opened, 0, 1e6f, -1) >= 0 && k.fine >= 0) S.crime.cases.list[i] = k, S.crime.cases.list[i].hero &= 1;
  for (int i = 0; i < Cases::kShops; ++i) if (const Shop& q = i < 64 ? d.shops[i] : d.shops2[i - 64]; q.day <= d.day) S.crime.cases.shop[i] = q;
  S.crime.stats = {}, S.crime.stats.looted = d.looted, S.crime.stats.robberies = d.robberies, S.crime.stats.tickets = d.tickets, S.crime.stats.arrests = d.arrests, S.crime.stats.escapes = d.escapes;
  S.crece(S.edad);
  if (d.last.on && d.last.kind < (uint8_t)CarKind::Count) {
    const int id = (int)d.last.pad - 1;
    const V3 at{d.lx, d.ly, d.lz};
    const int i = id >= 0 && id < Fleet::kCars ? S.cars.bring(id, at, d.lyaw, CarMode::Loose) : S.cars.spawn({(CarKind)d.last.kind, d.last.model < kModels ? d.last.model : kNoModel}, d.last.paint, at, d.lyaw, CarMode::Loose);
    if (i >= 0) S.cars[i].health = good(d.last.health, 0, 100, 60), S.cars[i].fuel = good(d.last.fuel, 0, 1, .5f), S.cars[i].paint = d.last.paint & 15, S.cars[i].owned = d.last.on >= 2, S.cars[i].garage = (int8_t)(d.last.on >= 2 && d.last.on < 10 ? d.last.on - 2 : -1), S.cars[i].tuned = d.last.tuned, S.cars[i].brake = 1, S.cars[i].used = true;
  }
  mis->done = (uint64_t)d.missions | (uint64_t)d.missions2 << 32, mis->spots = d.spots & ((1u << kSpots) - 1), mis->races = (uint16_t)d.races, mis->favores = d.favores & ((1u << kFavores) - 1);
  for (int i = 0; i < SC_COUNT; ++i) mis->choice[i] = d.choice[i] < 3 ? d.choice[i] : 0;
  for (int i = 0; i < 8; ++i) mis->best[i] = d.best[i], pin_[i] = d.pin[i];
  mis->fares = d.fares, mis->parcels = d.parcels, scenesSeen = d.scenes;
  credEnd_ = credVistos_ = mis->done >> (kMissions - 1) & 1;   // los creditos salen solos una vez, al terminar
  if (const int k = mis->offered(); k >= 0 && !strcmp(kMission[k].start, "Centro de reinserción")) S.go(Session::Go::Enter, world_->poiNamed(kMission[k].start));   // guardo dentro: sigue dentro
  pinNow_ = -1, played = good(d.played, 0, 1e9f, 0), playing = true;
  autoT_ = 0, lastZone_ = -1, zoneT_ = zoneShow_ = 0, moneyWas_ = S.eco.money, objWas_ = nullptr;
  go(Screen::Play);
}
bool Game::loadSlot(int k) {
  if (k < 0 || k >= kSlots || !saves.slot(k).used) return false;
  restore(saves.slot(k).data);
  return true;
}
bool Game::saveSlot(int k, bool quietly) {
  if (!playing || saves.busy() || s->moving() || mis->active() || film.playing()) return false;
  if (s->crime.wanted.stars() || s->crime.holds() || s->player.state == PState::Down) {
    if (!quietly) note("Con la policía detrás no se puede guardar");
    return false;
  }
  capture(*saves.draft());
  if (!saves.write(k)) return false;
  wasSaving_ = true;
  autoT_ = 0;
  return true;
}
void Game::autosave() {
  if (cfg.autosave && playing) saveSlot(0, true);
}
void Game::ask(const char* q, const char* yes, int act) {
  snprintf(ask_, sizeof ask_, "%s", q);
  snprintf(askYes_, sizeof askYes_, "%s", yes);
  askAct_ = act;
  open(Screen::Confirm);
}
void Game::answer(int a) {
  if (a == ACT_NEW) newGame();
  else if (a >= ACT_LOAD0 && a < ACT_LOAD0 + kSlots) loadSlot(a - ACT_LOAD0);
  else if (a == ACT_MENU) toMenu();
  else if (a >= ACT_SAVE0 && a < ACT_SAVE0 + kSlots) {
    go(Screen::Pause);
    if (saveSlot(a - ACT_SAVE0, false)) note("Guardando...");
  } else if (a == ACT_EXIT) {
    if (cfgDirty_) saveSettings();
    audio.music(Track::None, .4f), audio.stopAll();
    plat->leave();
  } else if (a == ACT_ABORT) {
    mis->abort("Cancelada"), mis->giveUp();
    go(Screen::Play);
  } else if (a == ACT_RESET) {
    const uint8_t seen = cfg.introSeen;
    cfg.defaults(), cfg.introSeen = seen;
    applySettings(), saveSettings();
    close();
    note("Ajustes de fábrica restaurados");
  } else if (a == ACT_DELPHOTO) {
    if (queue->post(doErase, this)) photoState_ = 7;
    close(), close();
  }
}
void Game::close() {
  if (screen == Screen::Settings && cfgDirty_) saveSettings();
  const int sel = depth_ ? backSel_[depth_ - 1] : -1, page = depth_ && back_[depth_ - 1] == Screen::Settings ? backPage_[depth_ - 1] : 0;   // a los ajustes se vuelve por el apartado del que se salio
  go(depth_ ? back_[--depth_] : playing ? Screen::Play : loaded_ ? Screen::Main : Screen::Boot);
  restoreSel_ = sel;
  if (page) page_ = page;
}

// ---- Voz -------------------------------------------------------------------------------------------------
float Game::speechTime(const char* t, int v) const {
  const float k = audio.length(t, v);
  return k > 0 ? k + .2f : 1.2f + .055f * (float)textLen(t);
}
// Los pasos que vienen: hueco para los coches que va a poner la mision. Los `soon` primeros no pueden esperar a que nadie mire
void Game::sitios(const Step* q, int soon, int most) {
  for (int k = 0; q && k <= most && q[k].op != Op::End; ++k)
    if (q[k].op == Op::Car && q[k].a && q[k].a[0] != '$')
      s->sitio(mis->anchor(q[k].a), {(CarKind)(q[k].k & 255), q[k].k >> 16 ? (uint16_t)((q[k].k >> 16) - 1) : kNoModel}, k <= soon);
}
// En pantalla, el nombre a secas: "Mateo nino" y "Chato joven" son Mateo y Chato
static const char* deQuien(const char* w) {
  static const struct { const char *largo, *corto; } N[] = {{"Mateo niño", "Mateo"}, {"Mateo joven", "Mateo"}, {"Lucero niña", "Lucero"}, {"Chato niño", "Chato"}, {"Chato joven", "Chato"}, {"Rojas", "Suboficial Rojas"}, {"Beto", "Tío Beto"}};
  for (const auto& q : N) if (w && !strcmp(w, q.largo)) return q.corto;
  return w;
}
void Game::voices(float dt) {
  Session& S = *s;
  Dialogo& D = S.dialogo;
  const char* me = "Mateo";
  D.oido(&audio), D.grande = cfg.subSize;
  // La historia
  if (mis->lineNew && mis->line) {
    const bool hero = mis->speakerPed < 0 && !strcmp(mis->speaker, me), sala = mis->speakerSala >= 0;
    const int voz = hero ? D.vozMateo() : character(mis->speaker).voice;
    D.fija(mis->line, deQuien(mis->speaker), voz, hero ? D.heroe() : sala ? D.sala(mis->speakerSala) : mis->speakerPed >= 0 ? D.actor(mis->speakerPed) : D.radio(0), Prio::Historia, true, mis->speakerPed < 0 && !sala && !hero);
    mis->lineT = speechTime(mis->line, voz) + .15f, mis->lineNew = false;
  } else if (!mis->line && !film.playing()) D.solo(Prio::Historia);   // solo la suya: lo que diga la calle sigue
  if (film.playing() && film.lineNew) {
    const Character& c = character(film.who);
    D.fija(film.line, deQuien(film.who), c.voice, film.speaker < 0 ? D.radio(0) : S.inside() >= 0 ? D.sala(film.speaker) : D.actor(film.speaker), Prio::Cine, true, false);
    film.hold = fmaxf(film.hold, speechTime(film.line, c.voice) + .5f), film.lineNew = false;
  }
  if (screen == Screen::Play && S.crime.line && !mis->line) D.fija(S.crime.line, me, D.vozMateo(), D.heroe(), Prio::Heroe, true, false);   // lo que dice el protagonista en un atraco
  Player& P = S.player;
  const float blink = fmodf(time_ + (float)S.hero * 1.3f, 4.1f);
  P.face.eye = blink < .12f ? 5 : 0, P.face.mouth = 0;
  D.update(dt, screen == Screen::Play && S.inside() < 0 && !S.moving() && !mis->line && !film.playing());
}
// Conversacion con un vecino: lo que dice depende de lo que recuerda, del sitio, de la hora y del tiempo que hace
void Game::chat(int i) {
  Session& S = *s;
  Ped& p = S.crowd.ped[i];
  Dialogo& D = S.dialogo;
  if (p.role == Role::Police || p.role == Role::Special) {   // un agente de ronda: contesta como agente, y no cuenta nada de lo que se dicen entre ellos
    const Seen yo = S.crime.appearance();
    const float n = S.weather.hour();
    const uint32_t c = S.crime.cases.match(yo) > .12f || S.eco.debt > 1500 ? caso("poli.papeles") : n > 21 || n < 5 ? caso("poli.noche") : caso("poli.calma");
    const Emisor e = D.peaton(i);
    if (D.dice(c, e, Canal::Jugador, Prio::Heroe, 0, "Policía")) D.conversa(e), S.crowd.talkTo(i, S.player.p, D.ultima + 1.2f);
    return;
  }
  if (p.folk < 0) return;
  Folk& F = S.crowd.folk;
  const Folk::Memo& m = F.memo[p.folk];
  const int z = world_->zoneAt(p.p.x, p.p.z);
  const uint32_t d = vi::hash((uint32_t)p.folk, (uint32_t)(played * .1f) + m.talks);
  Say k = Say::Chat;
  if (m.mood < 70 || m.fear > 140) k = Say::Grudge;
  else if (m.talks && m.mood > 150 && d % 3 == 0) k = Say::HelloFriend;
  else if (S.weather.rain() > .4f && d % 2) k = Say::Rain;
  else if (S.weather.night() > .7f && d % 2) k = Say::Night;
  else if (z == WZ_BEACH && d % 3 == 1) k = Say::Beach;
  else if ((z == WZ_FOREST || z == WZ_MOUNTAIN || z == WZ_PARK) && d % 2) k = Say::Woods;
  else if (F.doing(p.folk, S.weather.hour(), S.weather.day()) == Doing::Commute) k = Say::Job;
  const Emisor e = D.peaton(i);
  D.dice(sayCase(k), e, Canal::Jugador, Prio::Heroe, 0, F.name(p.folk, neighbour_)), D.conversa(e);   // con nombre y apellidos
  S.crowd.talkTo(i, S.player.p, S.dialogo.ultima + 1.2f);
  p.mute = 6;
  F.remember(p.folk, k == Say::Grudge ? Memory::Met : Memory::Talked, S.weather.day());
}

// ---- Acciones ----------------------------------------------------------------------------------------------
bool Game::swapAllowed() const { return false; }   // un solo protagonista
void Game::prompts(const Input& in) {
  Session& S = *s;
  prompt_ = S.prompt();
  Prompt m;
  if (mis->prompt(m)) prompt_ = m;
  if (S.player.driving() && (S.player.stuck > 5 || (S.cars[S.player.car()].volcado() && S.cars[S.player.car()].quieta > .8f))) prompt_.what = Do::Rescue, prompt_.id = -1;
  if (mis->talking() || mis->optA || (mis->line && prompt_.what != Do::Mission)) prompt_ = Prompt{};  // E pasa la frase: no debe abrir puertas
  if (S.player.state == PState::Ride) {
    const int c = S.player.car();
    const bool taxi = S.cars[c].kind == CarKind::Taxi, still = fabsf(S.cars[c].speed()) < .4f;
    prompt_ = Prompt{};
    prompt_.what = Do::Bus, prompt_.id = -1;
    const bool there = taxi && S.traffic.driver(c).arrived;
    if (!in.hit(A_USE) && !in.hit(A_VEHICLE) && !there) return;
    auto letOff = [&] {
      S.traffic.driver(c).job = Job::Wander, S.traffic.driver(c).npath = 0, S.traffic.driver(c).arrived = false, S.traffic.driver(c).goalS = -1;
      S.taxiCar = -1;
      S.gps.clear();
    };
    if (taxi && !there) {  // pasa el tiempo y aparece en el destino
      const V3 to = S.gps.to;
      const float d = flat(to, S.player.pos());
      S.eco.pay(4 + (int)(d * .02f));
      letOff();
      float q, l;
      const int e = world_->nearestEdge(to.x, to.z, 200, &q, &l);
      V3 at = e >= 0 ? world_->along(e, q, (l >= 0 ? 1 : -1) * (world_->edge[e].hw + .9f)) : to;
      if (e < 0) if (const int k = world_->nearestNode(to.x, to.z); k >= 0) world_->sitio(k, at.x, at.z), at.y = -1e4f;   // sin cargar aun: al cruce mas cercano; la cota, al llegar
      S.weather.setHour(S.weather.hour() + d / 12 / 60);
      S.go(Session::Go::Place, -1, at + V3{0, .5f, 0}, 0);
      return;
    }
    if (!taxi && !still) {
      float mt;
      const int k = S.traffic.nextStop(c, &mt);
      if (k < 0) return;
      const BusStop& b = S.traffic.stops()[k];
      V3 u;
      const V3 q = S.traffic.lanes.at(b.lane, b.s, S.traffic.lanes.E(b.lane).hw + 1.f, &u);
      S.weather.setHour(S.weather.hour() + mt / 7 / 60);
      S.go(Session::Go::Place, -1, q + V3{0, .5f, 0}, atan2f(u.x, u.z) - PI / 2);
      return;
    }
    if (taxi) {
      S.eco.pay(10), letOff();
      S.traffic.driver(c).pause = 3.5f;  // espera a que cierre la puerta
    } else
      S.traffic.driver(c).pause = fmaxf(S.traffic.driver(c).pause, 2);
    S.player.getOut();
    return;
  }
  if (in.hit(A_VEHICLE) && !mis->optA && !mis->talking()) {
    if (S.player.driving()) {
      if (!S.player.tryExit()) audio.play(Sfx::Back, .8f);
    } else if (S.player.state == PState::Foot) {
      if (prompt_.what == Do::Jack) S.crime.startJack(prompt_.id);
      else S.player.tryEnter();
    }
  }
  if (!in.hit(A_USE) || prompt_.what == Do::None) return;
  const Prompt p = prompt_;
  if (p.what == Do::Mission && p.id >= 100) autosave();  // justo antes de cada mision
  if (p.what == Do::Mission && p.id >= 100) sitios(kMission[p.id - 100].step, 14, 14);
  if (mis->act(p)) {
    if (p.id == 1) audio.play(Sfx::Photo), flashT_ = 1;
    return;
  }
  if (S.act(p)) {
    if (p.what == Do::Leave) audio.play(Sfx::Door, .8f);
    return;
  }
  switch (p.what) {
    case Do::Talk: chat(p.id); break;
    case Do::EnterCar:
      S.player.tryEnter();
      break;
    case Do::Jack: S.crime.startJack(p.id); break;
    case Do::Counter:
      if (S.crime.threatened()) break;
      if (S.crime.refused()) break;  // se acuerda de lo que hizo
      openShop(S.inside(), false);
      break;
    case Do::Bed: openShop(S.inside(), false); break;
    case Do::Garage: openShop(p.id, true); break;
    case Do::Use: mis->usado = S.ev.use, usePlace(S.ev.use); break;
    case Do::Fuel: {
      Vehicle& c = S.cars[S.player.car()];
      const int full = fuelCost(c), n = S.eco.money < full ? S.eco.money : full;
      if (n < 1) { audio.play(Sfx::Fail, .5f); break; }
      c.fuel = fminf(1, c.fuel + (1 - c.fuel) * (float)n / (float)full);
      S.eco.pay(n);
      audio.play(Sfx::Cash);
      break;
    }
    case Do::Bus:
      if (S.cars[p.id].kind == CarKind::Taxi) {  // el destino se elige en el mapa
        mapPick_ = true, mapX_ = S.where().x, mapZ_ = S.where().z;
        open(Screen::Map);
        break;
      }
      if (!S.eco.pay(2)) { audio.play(Sfx::Fail, .5f); break; }
      S.traffic.driver(p.id).pause = fmaxf(S.traffic.driver(p.id).pause, 5);  // el conductor lo espera
      S.player.ride(p.id, 0);
      break;
    case Do::Tren: trenDe_ = p.id, open(Screen::Phone), page_ = 6; break;   // Linea 1: a que hora pasa el proximo, y donde se quiere bajar
    case Do::Rescue:
      if (!S.rescue()) audio.play(Sfx::Fail, .5f);
      break;
    default: break;
  }
}
// Objetos de la vivienda (y de otros interiores)
void Game::usePlace(int use, bool now) {
  Session& S = *s;
  if (S.inside() >= 0 && !strcmp(S.poiType(S.inside()), "penal")) return S.player.act(use == 9 ? Anim::Use : use == 11 ? Anim::Pin : Anim::Wash);   // el taller, la mesa de la biblioteca, el lavadero
  if (use >= 9 && !now) {  // primero abre el armario, la mochila o senala el tablero; la pantalla llega despues
    S.player.act(use == 9 ? Anim::Wardrobe : use == 10 ? Anim::Rummage : Anim::Pin);
    useWait_ = .75f, useNow_ = use;
    return;
  }
  if (use == 8) S.player.act(Anim::Wash);
  switch (use) {
    case 6: S.player.act(Anim::Remote), tvOn_ = !tvOn_, audio.play(Sfx::Beep, .5f); break;                                                     // tele: noticias de fondo
    case 7: audio.play(Sfx::Door, .5f, 1.3f), S.player.health = fminf(100, S.player.health + 25), S.player.act(Anim::Fridge); break;   // nevera
    case 8: audio.play(Sfx::Splash, .35f, 1.4f), S.player.health = fminf(100, S.player.health + 10); S.go(Session::Go::Hours, -1, {}, 0, .3f); break;   // ducha
    case 9: openShop(S.inside(), false), page_ = 1; break;                                                         // armario
    case 10: open(Screen::Phone), page_ = 3; break;                                                                // mochila: inventario
    case 11: open(Screen::Pause), page_ = 1; break;                                                                // tablero con lo pendiente
    default: break;
  }
}
bool Game::openShop(int poi, bool car) {
  if (poi < 0) return false;
  shop_ = poi, shopCar_ = car, preview_ = -1;
  open(Screen::Shop);
  return true;
}

// Lo que pide el sistema de criminalidad. Pocos canales a la vez: dos sirenas y una alarma como mucho.
void Game::crimeSounds(V3 ear) {
  Session& S = *s;
  const Cues& q = S.crime.cue;
  for (int i = 0; i < q.n; ++i) audio.playAt(q.q[i].s, q.q[i].at, q.q[i].vol, q.q[i].pitch, q.q[i].range);
  // Helicopteros: las palas se oyen desde lejos y graves; la turbina, solo cerca. Al acercarse sube el tono y al irse baja. Dentro de un local, apagado
  for (int h = 0; h < Police::kAire; ++h) {
    const Helicoptero& H = S.crime.police.aire[h];
    if (!H.on()) continue;
    const V3 d = H.p - ear;
    const float r = len(d), viene = -dot(H.v, d) / fmaxf(r, 1), k = clampf(1 - r / 280, 0, 1), dentro = S.inside() >= 0 ? .28f : 1;
    audio.loop(Sfx::Rotor, 1110 + h, .85f * k * k * dentro, clampf(1 + viene / 340, .85f, 1.15f) * (h ? .95f : 1));
    if (r < 90) audio.loop(Sfx::Turbina, 1112 + h, .30f * (1 - r / 90) * (1 - r / 90) * dentro, clampf(1 + viene / 340, .85f, 1.15f));
  }
  if (S.inside() >= 0) return;
  int a = -1, b = -1, al = -1;
  float da = 135, db = 135, dl = 60;
  for (int i = 0; i < Vehicles::kMax; ++i) {
    const Vehicle& c = S.cars[i];
    if (c.mode == CarMode::None) continue;
    const float d = len(c.p - ear);
    if (c.alarm > 0 && d < dl) dl = d, al = i;
    if (!(c.lights & CL_SIREN) || d >= db) continue;
    if (d < da) db = da, b = a, da = d, a = i;
    else db = d, b = i;
  }
  // Cada patrulla alterna entre tres sirenas, a su ritmo; cuanto mas grave, mas insistente
  auto tono = [&](int i) {
    const int k = ((int)(time_ / 6.5f + (float)(i % 7) * .37f) + i) % 4, stars = S.crime.wanted.stars();
    return k == 3 ? Sfx::SirenaAlta : stars >= 3 && k != 1 ? Sfx::Yelp : Sfx::Siren;
  };
  if (a >= 0) audio.loop(tono(a), 1100, .60f * (1 - da / 135) * (1 - da / 135), 1);
  if (b >= 0) audio.loop(tono(b), 1101, .40f * (1 - db / 135) * (1 - db / 135), 1.06f);
  if (al >= 0) audio.loop(Sfx::Alarm, 1102, .40f * (1 - dl / 60) * (1 - dl / 60), 1);
  const int run = S.crime.police.nearest(S.player.pos(), 16);  // pasos del agente que viene detras
  if (run >= 0) {
    const Ped& p = S.crowd.ped[run];
    const float ph = p.body.phase;
    if (p.body.anim == Anim::Move && sinF(ph) * sinF(copStep_) < 0) audio.playAt(Sfx::Step, p.p, .5f, 1.1f, 18);
    copStep_ = ph;
  }
}
// La Linea 1: puertas, timbre, bocina y torniquetes, la rodadura y la megafonia. Todo grabado en voces.bin; se lee de la unidad al sonar y no ocupa memoria
void Game::sonidosTren(float dt, float muffle) {
  Session& S = *s;
  Tren& T = S.tren;
  for (int i = 0; i < T.nruido; ++i) { const auto& q = T.ruido[i]; audio.say(audio.track(Tren::sonido(q.que), Tren::kMegafono), q.at, false, 1, false, 0, q.que == 4 ? 170.f : 30.f, q.que == 4 ? 1.f : .8f); }
  T.nruido = 0;
  if (T.rumor > .01f) {                          // motores y aire; y el golpe de las juntas, cada dieciocho metros
    const float v = T.rumorV, dentro = T.dentro() ? 1.f : .8f;
    audio.loop(Sfx::EngineHeavy, 1100, .16f * T.rumor * dentro * muffle, 1.1f + 1.3f * v), audio.loop(Sfx::Wind, 1101, .34f * T.rumor * dentro * muffle, .45f + .5f * v);
    if ((junta_ += v * 12.4f * dt * (T.rapido ? 4 : 1)) > 18) junta_ = fmodf(junta_, 18), audio.play(Sfx::Bump, .10f * T.rumor * muffle, .62f);
  }
  for (int i = 0; i < T.naviso; ++i) if (nmega_ < 5) { Megafono& m = mega_[nmega_++]; snprintf(m.t, sizeof m.t, "%s", T.aviso[i].texto), m.at = T.aviso[i].at, m.cerca = T.aviso[i].cerca, m.edad = 0; }
  T.naviso = 0;
  for (int i = 0; i < nmega_; ++i) mega_[i].edad += dt;
  if (audio.saying(megaVoz_)) return audio.moveVoice(megaVoz_, S.player.pos() + V3{0, 2, 0}), (void)0;
  megaVoz_ = -1;
  if (!nmega_) return;
  const Pista p = audio.track(mega_[0].t, Tren::kMegafono);
  const int k = p.ms ? audio.say(p, mega_[0].at, mega_[0].cerca, 1, false, 1, 60, mega_[0].cerca ? .62f : .8f) : -1;
  if (k == -2 && mega_[0].edad < 9) return;      // todos los huecos hablan: espera su turno, no corta a nadie
  megaVoz_ = k, --nmega_;
  for (int i = 0; i < nmega_; ++i) mega_[i] = mega_[i + 1];
}
void Game::sounds(float dt) {
  Session& S = *s;
  const V3 ear = S.inside() >= 0 ? S.player.p : S.cam.camera().eye;
  audio.listener(ear);
  const bool in = S.inside() >= 0;
  const float muffle = in ? .22f : 1;
  audio.tempo(mix(.52f, 1, clampf((S.cine.escala() - .2f) / .8f, 0, 1)), S.cine.apaga());   // la camara lenta baja el tono y amortigua; al acabar, 1 y 0
  auto engine = [](const Vehicle& c) { return c.kind == CarKind::Moto ? Sfx::EngineMoto : c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::EngineHeavy : Sfx::EngineCar; };
  // Cada modelo tiene su propio tono de motor
  auto tone = [](const Vehicle& c) { return c.kind.model < kModels ? .88f + .24f * vi::hash01(c.kind.model, 0x33) : 1.f; };
  const int pc = S.player.car();
  if (pc >= 0) {
    const Vehicle& c = S.cars[pc];
    engineT_ += (c.rpm() - engineT_) * fminf(1, dt * 9);
    if (c.fuel > 0 && !c.dead()) audio.loop(engine(c), 1000, .34f + .30f * fabsf(c.throttle), (.55f + engineT_ * 1.55f) * tone(c));
    if (c.slip > .35f && !c.air) audio.loop(Sfx::Skid, 1001, clampf(c.slip * .7f, 0, .75f), (.85f + c.slip * .1f));
    const float v = fabsf(c.speed());
    if (v > 8) audio.loop(Sfx::Wind, 1002, clampf((v - 8) * .014f, 0, .5f), (.7f + v * .012f));
    if (S.player.driving() && in_.hit(A_HORN)) audio.play(c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::HornBig : Sfx::Horn, .8f, (c.kind == CarKind::Moto ? 1.35f : 1) * tone(c));
  }
  // Los tres motores ajenos mas cercanos
  int near[3] = {-1, -1, -1};
  float nd[3] = {45, 45, 45};
  static uint32_t hornWas[2];
  if (!in)
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& c = S.cars[i];
      if (c.mode == CarMode::None || i == pc) continue;
      const float d = len(c.p - ear);
      uint32_t& w = hornWas[i >> 5];
      if (c.horn && !(w >> (i & 31) & 1)) audio.playAt(c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::HornBig : Sfx::Horn, c.p, .7f, tone(c), 85);
      w = c.horn ? w | 1u << (i & 31) : w & ~(1u << (i & 31));
      if (c.mode == CarMode::Parked || !c.driver || d >= nd[2]) continue;
      int k = 2;
      while (k > 0 && nd[k - 1] > d) nd[k] = nd[k - 1], near[k] = near[k - 1], --k;
      nd[k] = d, near[k] = i;
    }
  for (int k = 0; k < 3; ++k) {
    if (near[k] < 0) continue;
    const Vehicle& c = S.cars[near[k]];
    const float a = 1 - nd[k] / 45;
    audio.loop(engine(c), near[k], .42f * a * a, (.55f + c.rpm() * 1.35f) * tone(c));
  }
  sonidosTren(dt, muffle);
  // Ambiente segun el barrio, el mar, la lluvia y la hora
  const V3 p = S.where();
  const int z = world_->zoneAt(p.x, p.z);
  const float night = S.weather.night(), rain = S.weather.rain();
  static const float City[WZ_COUNT] = {1, .95f, .7f, .5f, .8f, .7f, .1f, .06f, .3f, .25f};
  audio.loop(Sfx::City, 2000, .26f * City[z] * muffle * (1 - .4f * night), 1);
  float sea = 0;
  for (int k = 0; k < 8; ++k) {  // cuanta agua hay alrededor
    const float a = (float)k * .785f;
    sea += .125f * (float)(world_->zoneAt(p.x + cosF(a) * 90, p.z + sinF(a) * 90) == WZ_WATER);
  }
  if (sea > .05f) audio.loop(Sfx::Sea, 2001, .4f * fminf(1, sea * 1.6f) * muffle, 1);
  if (rain > .03f) audio.loop(Sfx::Rain, 2002, .6f * rain * (in ? .35f : pc >= 0 ? .7f : 1), in ? .7f : 1);
  if (night > .5f && rain < .3f && (z == WZ_SUBURB || z == WZ_FOREST || z == WZ_MOUNTAIN || z == WZ_PARK || z == WZ_RESIDENTIAL)) audio.loop(Sfx::Night, 2003, .22f * (night - .5f) * 2 * muffle, 1);
  if ((z == WZ_MOUNTAIN || z == WZ_FOREST) && !in) audio.loop(Sfx::Wind, 2004, z == WZ_MOUNTAIN ? .2f : .1f, .6f);
  crimeSounds(ear);
  for (int i = 0; i < S.cars.ncue; ++i) audio.playAt(Sfx::CarDoor, S.cars.cue[i].at, S.cars.cue[i].shut ? .8f : .5f, S.cars.cue[i].shut ? .92f : 1.18f, 40);
  if (S.doors.rang) audio.playAt(Sfx::Door, S.doors.cue, .7f, 1, 30), S.doors.rang = false;
  // Sucesos
  const uint8_t gm = S.player.mat;
  if (S.ev.stepped) audio.play(S.player.ground && (gm == GM_GRASS || gm == GM_SAND || gm == GM_DIRT || gm == GM_FOREST || gm == GM_FIELD) ? Sfx::StepSoft : Sfx::Step, .28f + .06f * S.player.speed(), .9f + .2f * fmodf(time_ * 7.3f, 1));
  if (!in) golpes.update(dt, S.cars, audio, ear);
  if (S.ev.thunder) audio.play(Sfx::Thunder, .9f * muffle + .1f, .85f + .3f * fmodf(time_, 1));
  if (S.ev.splash) audio.play(Sfx::Splash);
  // Musica: radio en el coche, tele en casa, y la tension cuando toca
  const int hot = S.crime.on ? S.crime.wanted.stars() : 0;
  if (hot >= 2 && S.crime.wanted.phase == Wanted::Phase::Search) audio.duck(.55f);  // baja mientras se esconde
  const bool fight = mis->step() && mis->step()->op == Op::Fight && mis->hasTarget && flat(mis->target, p) < 60;
  audio.music(S.crime.holds() ? Track::None : hot >= 4 ? Track::Chase2 : hot >= 2 ? Track::Chase1 : mis->camCar >= 0 || fight ? Track::Tension : pc >= 0 && radioOn_ && S.player.state != PState::Enter ? radio_ : in && tvOn_ ? Track::Radio2 : Track::None, .8f);
  if (in && tvOn_ && pc < 0) audio.duck(.4f);
  if (S.dialogo.hablando(Prio::Heroe)) audio.duck(.35f);
  else if (S.dialogo.hablando(Prio::Suceso)) audio.duck(.5f);
}

// Detenido: amanece en la calle, con las armas descargadas y la fianza pagada. Sin rotulos: se nota en el reloj, en el bolsillo y en el sitio.
void Game::bust() {
  Session& S = *s;
  if (mis->active()) mis->abort("Detenido");
  S.crime.arsenal.unload();
  S.player.health = 100;
  S.gps.clear();
  // Le quitan el botin y lo que no es suyo, y paga por todo lo que tenia abierto
  const int due = std::max(S.crime.dues(), S.crime.cases.settle(S.hero));
  if (S.eco.haul > 0) S.eco.pay(std::min(S.eco.money, S.eco.haul)), S.eco.haul = 0, S.eco.haulT = 0;
  for (uint8_t& g : S.eco.goods) g = 0;
  S.eco.fine(std::clamp(due + 60, 90, 2500));
  S.crime.settled(), S.player.bag = false;
  const V3 p = S.where();
  const int k = world_->findPoi("police", p);
  float h = S.weather.hour() + 6;
  if (h >= 24) h -= 24, S.weather.setDay(S.weather.day() + 1);
  S.weather.setHour(h);
  if (k >= 0) S.go(Session::Go::Place, -1, S.outside(world_->poi[k]) + V3{0, .5f, 0}, world_->poi[k].yaw + PI);
  else S.go(Session::Go::Place, -1, p + V3{0, .5f, 0}, 0);
  s->dialogo.calla(Prio::Cine);
}
void Game::play(float dt, const Input& in) {
  Session& S = *s;
  // Accidente grave: el mundo se ralentiza y la camara sigue a quien ha salido despedido (game/hvde/cinematic)
  if (S.cine.activa() && (in.hit(A_USE) || in.hit(A_OK))) S.cine.salta();
  S.cine.update(dt, S);
  const float step = dt * S.cine.escala();
  played += dt;
  Input use = in;
  if (mis->failed()) {  // elegir: repetir o dejarlo
    if (in.hit(A_USE) || in.hit(A_OK)) { if (ultima_ >= 0) sitios(kMission[ultima_].step, 14, 14); mis->retry(); }
    else if (in.hit(A_VEHICLE) || in.hit(A_CANCEL)) mis->giveUp();
    use.pressed = 0;
  }
  const bool talking = mis->talking();
  if (talking) {
    if (in.hit(A_PAUSE)) mis->skipTalk(), s->dialogo.calla(Prio::Cine);
    const uint32_t keep = use.pressed & (1u << A_USE | 1u << A_OK | 1u << A_VEHICLE);
    use = Input{}, use.pressed = keep;
  }
  if (in.hit(A_CAMERA)) S.cam.mode = (CamMode)(((int)S.cam.mode + 1) % 2);
  if (in.hit(A_CINEMA)) S.cam.mode = S.cam.mode == CamMode::Cinema ? CamMode::Follow : CamMode::Cinema;
  if (S.player.car() >= 0 && !mis->failed()) {  // flechas: emisora (si no se usan para conducir)
    const int d = in.hit(A_MRIGHT) && cfg.key[A_RIGHT] != 0x4F ? 1 : in.hit(A_MLEFT) && cfg.key[A_LEFT] != 0x50 ? -1 : 0;
    if (d) {
      static const Track T[4] = {Track::None, Track::Radio1, Track::Radio2, Track::Radio3};
      int k = radioOn_ ? (int)radio_ - (int)Track::Radio1 + 1 : 0;
      k = (k + d + 4) % 4;
      radioOn_ = k > 0;
      if (k) radio_ = T[k];
      audio.play(Sfx::Radio, .3f, 1.2f);
    }
  }
  const int poi0 = S.inside();
  const PState st0 = S.player.state;
  const int car0 = S.player.car();
  const float hp0 = car0 >= 0 ? S.cars[car0].health : 100;
  S.step(step, use, !mis->talking() && !mis->optA);
  if (mis->job != JobKind::None) ultima_ = mis->job == JobKind::Story ? mis->index : -1;
  if (mis->job == JobKind::Story) sitios(mis->step(), 3, ++turno_ & 7 ? 3 : 14);
  mis->update(step, use);
  s->keep = mis->target, s->keepR = mis->active() && mis->hasTarget ? fminf(mis->targetR, 8) + 5 : 0;   // los vecinos dejan libre el objetivo
  prompts(use);
  voices(dt);
  if (S.crime.busted && !S.moving()) return bust();
  if (useWait_ > 0 && (useWait_ -= dt) <= 0) {
    if (S.inside() >= 0 && S.player.state == PState::Foot) return usePlace(useNow_, true);
  }
  if (S.ev.rescued) S.eco.pay(std::min(S.eco.money, 30));
  if (st0 == PState::Ride && S.player.car() >= 0 && S.cars[S.player.car()].mode == CarMode::None) S.player.place(S.player.p, 0);
  // Golpes: tiembla la camara
  if (car0 >= 0 && S.player.carImpact > 3) {
    if (!S.cine.activa()) S.cam.jolt(S.player.carImpact * .06f);
    if (hp0 > 0 && S.cars[car0].health <= 0) S.ev.wreck = true, S.crime.fx.puff(S.cars[car0].p + V3{0, 1, 0}, 2.2f);
  } else if (S.player.state == PState::Foot && S.crime.flash > .4f) S.cam.jolt(.1f);
  if (S.player.health < 8 && !S.moving() && S.player.state == PState::Foot) {  // al hospital mas cercano
    const int h = world_->findPoi("hospital", S.player.p);
    if (mis->active()) mis->abort("Hospital");
    S.eco.pay(std::min(S.eco.money, 80));
    S.player.health = 100;
    S.crime.clear();
    if (h >= 0) S.go(Session::Go::Place, -1, S.outside(world_->poi[h]) + V3{0, .5f, 0}, world_->poi[h].yaw + PI);
  }
  // Resultado de misiones y guardado automatico en momentos seguros
  if (mis->finished) {
    mis->finished = false;
    audio.play(Sfx::Win);
    saveT_ = 1.5f;  // cuando acabe el fundido
    if ((mis->done >> (kMissions - 1) & 1) && !credEnd_) credEnd_ = true, saveT_ = 2.5f;
  }
  if (saveT_ > 0 && (saveT_ -= dt) <= 0) {
    if (!S.moving()) autosave(); else saveT_ = .5f;
    if (saveT_ <= 0 && credEnd_ && !credVistos_) { credVistos_ = true, creditsY_ = 0, open(Screen::Credits); return; }
  }
  if (mis->failed() && !failedWas_) audio.play(Sfx::Fail, .7f), s->dialogo.calla(Prio::Cine);
  failedWas_ = mis->failed();
  if (mis->found) audio.play(Sfx::Pickup, .7f, .8f);
  if (S.eco.money != moneyWas_) {
    if (moneyT_ <= 0) hurtT_ = 0;
    moneyT_ = 3, audio.play(Sfx::Cash, .5f), moneyWas_ = S.eco.money;
  }
  moneyT_ = fmaxf(0, moneyT_ - dt);
  if (mis->objective != objWas_) objWas_ = mis->objective, remindT_ = objWas_ && *objWas_ ? 5.f : 0;
  remindT_ = fmaxf(0, remindT_ - dt);
  if (S.ev.door && mis->active()) audio.play(Sfx::Beep, .4f);
  // Marcador del mapa alcanzado
  if (pinNow_ >= 0 && flat({pin_[pinNow_].x, 0, pin_[pinNow_].z}, S.where()) < 14) {
    if (!mis->active()) S.gps.clear();
    pinNow_ = -1;
  }
  autoT_ += dt;
  static const float Every[4] = {1e9f, 120, 300, 600};
  if (autoT_ > Every[cfg.autosave & 3] && !S.moving()) autosave(), autoT_ = 0;
  if (S.inside() >= 0 && poi0 < 0 && autoT_ > 45) autosave();
  if (wasSaving_ && !saves.busy()) wasSaving_ = false;
  flashT_ = fmaxf(0, flashT_ - dt * 2.2f);
  if (in.toggleHud) cfg.hud ^= 1, saveSettings(), audio.play(Sfx::Move, .6f);
  if (mis->scene >= 0 && !S.moving()) {
    s->dialogo.calla(Prio::Cine);
    film.start(mis->scene, S), scenesSeen |= 1u << mis->scene, sceneNext_ = 0, filmWas_ = -1;
    audio.stopAll();
    go(Screen::Scene);
    return;
  }
  const V3 p = S.where();
  if (talking || mis->talking()) return;
  if (in.hit(A_PAUSE) && !mis->failed()) go(Screen::Pause), audio.play(Sfx::Back);
  else if (in.hit(A_MAP)) mapX_ = p.x, mapZ_ = p.z, mapPick_ = false, open(Screen::Map), audio.play(Sfx::Ok);
  else if (in.hit(A_PHONE) && !mis->failed()) open(Screen::Phone), audio.play(Sfx::Ok);
  if (in.hit(A_PERF)) cfg.showFps = (uint8_t)((cfg.showFps + 1) % 5), sonda.clear(), sonda.on = cfg.showFps >= 3, sonda.serie = cfg.showFps == 4;
}
void Game::avanza(float dt, const Input& in) {
  reparto_ = hechos_ = 0;
  in_ = in;
  time_ += dt, t_ += dt, noteT_ = fmaxf(0, noteT_ - dt);
  if (noteT_ <= 0) note_ = nullptr;
  scene_ = false;
  if (screen != Screen::Play) audio.tempo(1, 0);   // en los menus no hay camara lenta que valga
  sonda.imagen(perf, budget(), *plat);
  saves.poll();
  // La unidad ha desaparecido: se para todo lo que la usa, pero la imagen sigue viva.
  if (loaded_ && screen != Screen::Lost && screen != Screen::Fatal && (!plat->usb()->present() || s->stream.failed())) {
    lostBack_ = screen, lostStep_ = 0;
    ioOn_ = false;
    audio.music(Track::None, .2f), audio.stopAll();
    go(Screen::Lost);
  }
  if (loaded_) setQuality();
  Session& S = *s;
  switch (screen) {
    case Screen::Boot:
      if (loadStep_.load(std::memory_order_acquire) == 3) error = loadError_, go(Screen::Fatal);
      else if (loadStep_.load(std::memory_order_acquire) == 2 && (instant || t_ > (portada_ ? 6.2f : 4.6f))) {
        loadStep_ = 0;
        if (!finishLoading()) {
          go(Screen::Fatal);
          break;
        }
        if (instant) { toMenu(); break; }
        S.start(antes(3612, 5, 1900), 0, 7, 3);
        film.start(0, S), scenesSeen |= 1, sceneNext_ = 1;
        audio.music(Track::Intro, .1f);
        go(Screen::Intro);
      }
      break;
    case Screen::Intro: case Screen::Scene: {
      const bool skip = t_ > .5f && (in.hit(A_PAUSE) || in.hit(A_CANCEL));
      const SceneDef& d = kScene[film.id()];
      if (screen == Screen::Scene) audio.music(d.music, .5f);
      const int was = film.id();
      const bool on = film.update(dt, S, skip);
      voices(dt);
      audio.listener(S.cam.camera().eye);
      if (skip) s->dialogo.calla(Prio::Cine);
      if (!on) {
        if (sceneNext_ == 1) {
          cfg.introSeen = 1, saveSettings();
          toMenu();
        } else if (sceneNext_ == 2) {
          toMenu(), go(Screen::Gallery);
        } else
          mis->sceneDone(), go(Screen::Play);
        (void)was;
        break;
      }
      r.cine(true), S.drawPlay(), scene_ = true;
      break;
    }
    case Screen::Play:
      play(dt, in);
      sounds(dt);
      if (screen != Screen::Play && screen != Screen::Scene && !loaded_) break;
      toca_ = true;                              // el mundo se dibuja en dibuja(): hasta entonces puede estar acabandose la imagen anterior
      break;
    case Screen::Photo:
      photoMode(dt, in);
      r.cine(false), S.drawPlay(), scene_ = true;
      break;
    case Screen::Map:                            // el mapa ocupa toda la imagen; la partida espera, pero siguen llegando las calles de lo que se mira
      if (s && loaded_) s->stream.update(s->where(), {}, s->cam.forward(), *r.gfx, 0, false);
      break;
    case Screen::Bench: {
      Input use;
      float step = dt;
      bool on = false;
      if (pasada->on && !pasada->step(S, use, step, on)) {
        applySettings(), toMenu(), go(Screen::Bench);
        benchState_ = queue->post(doBench, this) ? 1 : 3;
      } else if (pasada->on) S.step(step, use, true);
      r.cine(false), S.drawPlay(), scene_ = true;
      break;
    }
    default:
      if (!loaded_) break;
      if (!playing) {  // fondo vivo del menu
        if (screen != Screen::Lost) menuView_.update(dt, S);
      } else if (screen == Screen::Shop) {
        Input none;
        S.step(dt, none, false, S.inside() >= 0);
        voices(dt);
      } else if (screen != Screen::Lost)
        S.light(4);
      if (screen == Screen::Store && page_ >= 1) {  // escaparate: el modelo gira contra el cielo
        const V3 c = playing ? S.where() + V3{0, 520, 0} : V3{3400, 520, 1600};
        const float a = time_ * .5f;
        S.cam.forced = true;
        S.cam.manual = Camera{c + V3{sinF(a) * 6.4f, 1.5f, cosF(a) * 6.4f}, c + V3{-cosF(a) * 1.5f, .15f, sinF(a) * 1.5f}, 44, .2f, 1100};
      }
      r.cine(false), S.drawPlay();
      if (screen == Screen::Store && page_ >= 1 && preview_ >= 0) {
        Vehicle v;
        v.kind = catalogue.kind(preview_), v.paint = (uint8_t)(storeAt_ & 15), v.mode = CarMode::Parked;
        v.p = playing ? S.where() + V3{0, 520, 0} : V3{3400, 520, 1600};
        S.cars.show(*r.gfx, S.view, v);
      }
      scene_ = true;
      if (wasSaving_ && !saves.busy()) wasSaving_ = false, note(SaveSystem::aviso(saves.last()));
      break;
  }
  audio.frame(dt);
}
void Game::dibuja() {
  if (!toca_) return;
  toca_ = false;
  Session& S = *s;
  r.cine(mis->talking());                        // hablando con alguien tambien hay franjas
  S.draw(S.cam.camera());
  if (cfg.markers && !mis->talking()) mis->drawWorld(*r.gfx, S.view);
  scene_ = true;
}
void Game::indicadores(float dt) {
  // Los de la imagen que se acaba de pintar, con la partida ya un paso por delante. Si en ese paso se ha abierto un menu, empieza en la siguiente
  const Screen s0 = screen;
  screen = Screen::Play, scene_ = true;
  overlay(dt);
  if (screen == Screen::Play) screen = s0;
  scene_ = false;
}
void Game::overlay(float dt) {
  h_ = Hud{r.gfx->pixels(), r.w(), r.h()};       // la misma imagen y la misma medida que el mundo
  art.begin(h_);
  if (artSet_ == r.mode) artRetry_ = 0;
  if (loaded_ && artSet_ != r.mode && !artBusy_.load(std::memory_order_acquire) && (artRetry_ -= dt) <= 0) {   // acaba de cambiar la resolucion: hace falta su letra
    artRetry_ = 1;
    artOk_ = false, art.close(), artWant_ = r.mode, artBusy_ = true;
    if (!queue->post(doArt, this)) artBusy_ = false;
  }
  if (artBusy_.load(std::memory_order_acquire)) return h_.blend(0, 0, h_.w, h_.h, 0, 32);   // mientras llega, un instante en negro: nada se ensena a otra medida
  if (loaded_ && !artOk_.load(std::memory_order_acquire)) art.close();                       // no se puede leer (sin unidad): letra de emergencia, y se reintenta
  if (!scene_) {
    const bool dark = screen == Screen::Boot;
    for (int y = 0; y < h_.h; ++y) h_.fill(0, y, h_.w, 1, dark ? 0 : c565(16 + y * 24 / h_.h, 12, 34 + y * 24 / h_.h));
  } else {
    if (cfg.aa && loaded_) smoothEdges();
    if (screen != Screen::Intro && screen != Screen::Scene && screen != Screen::Store) s->overlay(h_, screen == Screen::Play ? dt : 0);
  }
  ui.begin(art, in_, dt);
  ui.screen((int)screen * 16 + page_);
  if (restoreSel_ >= 0) ui.select(restoreSel_), restoreSel_ = -1;
  ui.pointer = screen != Screen::Play && screen != Screen::Intro && screen != Screen::Scene && screen != Screen::Photo && screen != Screen::Boot;
  const Screen now = screen;
  switch (screen) {
    case Screen::Boot: scrBoot(); break;
    case Screen::Intro: case Screen::Scene:
      if (film.playing()) {
        film.overlay(h_);
        subtitles();
        if (film.title && !film.showing() && film.take() == 0 && film.titleT > .4f) {  // cartela de capitulo
          const int a = (int)(clampf((film.titleT - .4f) * 1.6f, 0, 1) * 32);
          if (film.over) art.textC(200, 92, film.over, Coral, F_TEXT, a);
          art.textC(200, 106, film.title, Sand, F_BIG, a);
        }
        if (film.cierre && film.cierreT > 5) {   // el final: titulo y despedida mientras la camara se aleja
          const int a = (int)(clampf((film.cierreT - 5) * .8f, 0, 1) * 32), b = (int)(clampf((film.cierreT - 7) * .8f, 0, 1) * 32);
          art.textC(200, 84, film.cierre, Sand, F_HEAD, a);
          if (film.cierre2 && b) art.wrap(70, 106, 260, film.cierre2, 0xFFFF, F_TEXT, true, b);
        }
      }
      break;
    case Screen::Main: scrMain(); break;
    case Screen::Play: hud(dt); break;
    case Screen::Pause: scrPause(); break;
    case Screen::Slots: scrSlots(); break;
    case Screen::Settings: scrSettings(); break;
    case Screen::Keys: scrKeys(); break;
    case Screen::Map: scrMap(); break;
    case Screen::Phone: scrPhone(); break;
    case Screen::Shop: scrShop(); break;
    case Screen::Store: scrStore(); break;
    case Screen::Help: scrHelp(); break;
    case Screen::Gallery: scrGallery(); break;
    case Screen::Viewer: scrViewer(); break;
    case Screen::Photo: scrPhoto(); break;
    case Screen::Credits: scrCredits(); break;
    case Screen::Confirm: scrConfirm(); break;
    case Screen::Lost: scrLost(); break;
    case Screen::Fatal: scrFatal(); break;
    case Screen::Bench: scrBench(); break;
    case Screen::Count: break;
  }
  if (note_ && now == screen && screen != Screen::Play && screen != Screen::Photo) {
    const float w = art.width(note_) + 20;
    art.round(200 - w / 2, 222, w, 14, Night, 26), art.textC(200, 224, note_, Teal);
  }
  ui.end();
  if (cfg.showFps && loaded_ && screen != Screen::Intro) perfPanel();
  if (ui.pointer && ui.sound != Ui::None) audio.play(ui.sound == Ui::Move ? Sfx::Move : ui.sound == Ui::Ok ? Sfx::Ok : Sfx::Back, .6f);
}
// Suavizado de bordes: mezcla con el vecino de la izquierda y el de arriba donde hay un salto de brillo
void Game::smoothEdges() {
  const int W = h_.w, H = h_.h;
  for (int y = 1; y < H; ++y) {
    uint16_t *p = h_.px + y * W, *q = p - W;
    int l = (p[0] >> 5) & 63;
    for (int x = 1; x < W; ++x) {
      const uint32_t c = p[x];
      const int g = (int)(c >> 5 & 63), u = q[x] >> 5 & 63, a = g - l, b = g - u;
      if (a > 9 || a < -9) p[x] = (uint16_t)((((c & 0xF7DE) >> 1) + ((p[x - 1] & 0xF7DE) >> 1)));
      else if (b > 9 || b < -9) p[x] = (uint16_t)((((c & 0xF7DE) >> 1) + ((q[x] & 0xF7DE) >> 1)));
      l = g;
    }
  }
}
}  // namespace gp4
