#include "game/game.h"
#include <cstdio>
#include <cstring>
#include <new>
namespace gp4 {
using namespace theme;
static constexpr uint32_t kArena = 14u << 20;
static constexpr int kMaxPal = 400;
static float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

bool Game::begin(Platform* p) {
  plat = p;
  if (!plat->loadConfig(&cfg, sizeof cfg) || !(cfg.valid() || cfg.upgrade())) cfg.defaults();
  if (!r.create(kMaxPal)) return false;
  void* q = fastAlloc(sizeof(Storage));  // Game (esta clase) tambien debe estar en memoria interna o ser estatica
  void* m = bigAlloc(sizeof(Session));
  void* n = bigAlloc(sizeof(Missions));
  void* w = bigAlloc(sizeof(WorldData));
  void* a = bigAlloc(sizeof(Assets));
  if (!q || !m || !n || !w || !a || !audio.begin()) return false;
  queue = new (q) Storage;
  s = new (m) Session;
  mis = new (n) Missions;
  world_ = new (w) WorldData;
  assets_ = new (a) Assets;
  saves.begin(queue, plat->usb());
  h_ = Hud{r.gfx->pixels(), kScreenW, kScreenH};
  applySettings();
  return true;
}
void Game::applySettings() {
  audio.volumes(cfg.music, cfg.sfx);
  audio.smallSpeaker(!cfg.bigSpeaker);
  plat->brightness(cfg.bright);
  s->cam.autoCenter = cfg.autoCenter;
  static const int T[3] = {10, 18, 26}, P[3] = {8, 14, 20};
  s->traffic.limit = T[cfg.traffic % 3];
  s->crowd.limit = P[cfg.people % 3];
}
int Game::trafficLimit() const { return s->traffic.limit; }
void Game::saveSettings() {
  cfg.seal();
  plat->saveConfig(&cfg, sizeof cfg);
  cfgDirty_ = false;
}
void Game::toast(const char* t, uint16_t c) {
  snprintf(toast_, sizeof toast_, "%s", t);
  toastT_ = 3.5f, toastC_ = c;
}

// ---- Tarea de almacenamiento ----
bool Game::io() {
  if (queue->step()) return true;
  if (!ioOn_.load(std::memory_order_acquire)) return false;
  bool w = audio.stream();
  if (s->stream.step()) w = true;
  return w;
}
void Game::doFind(void* g) {
  auto& G = *(Game*)g;
  int f = -1;
  for (int i = 0; f < 0; ++i) {  // primero otras unidades; despues, el paquete suelto en la propia USB
    FileSystem* q = G.plat->source(i);
    if (!q) break;
    if (G.content.findPackage(*q)) f = i;
  }
  if (f < 0 && G.content.findPackage(*G.plat->usb())) f = 100;
  if (!G.plat->usb()->space(G.spTotal_, G.spFree_)) G.spTotal_ = G.spFree_ = 0;
  G.found_.store(f, std::memory_order_release);
}
void Game::doCheck(void* g) { ((Game*)g)->content.check(*((Game*)g)->plat->usb(), false); }
void Game::doDeep(void* g) { ((Game*)g)->content.check(*((Game*)g)->plat->usb(), true); }
void Game::doInstall(void* g) {
  auto& G = *(Game*)g;
  const int f = G.found_.load();
  FileSystem* q = f == 100 ? G.plat->usb() : G.plat->source(f);
  if (q) G.content.install(*q, *G.plat->usb());
}
void Game::doLoad(void* g) {
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  const char* e = nullptr;
  if (!G.content.load(fs, "comun.gp4", G.common_, G.commonSize_)) e = "No se puede leer comun.gp4";
  if (!e) e = G.world_->load(fs, "gp4/mundo.gp4");
  if (!e) e = G.audio.open(&fs, "gp4/audio.gp4");
  if (!e)
    for (int i = 0; i < kSlots; ++i) SaveSystem::fetch(fs, i, G.saves.slot[i]);
  G.loadError_ = e;
  G.loadStep_.store(e ? 3 : 2, std::memory_order_release);
}
void Game::startLoading() {
  commonSize_ = content.sizeOf("comun.gp4");
  if (!commonSize_) {
    error = "La instalación no incluye comun.gp4";
    go(Screen::Fatal);
    return;
  }
  if (commonSize_ > commonCap_) {
    common_ = (uint8_t*)bigAlloc(commonSize_ + 64);
    if (!common_) {
      error = "No hay memoria para los recursos";
      go(Screen::Fatal);
      return;
    }
    common_ = (uint8_t*)(((uintptr_t)common_ + 63) & ~(uintptr_t)63);
    commonCap_ = commonSize_;
  }
  content.prog.done = 0, content.prog.total = commonSize_;
  loadStep_ = 1;
  queue->post(doLoad, this);
  go(Screen::Loading);
}
bool Game::finishLoading() {
  const char* e = assets_->open(common_, commonSize_);
  if (!e && (int)assets_->bank().npal > kMaxPal) e = "Demasiadas paletas";
  if (!e && !r.attach(assets_->bank())) e = "El motor no acepta los recursos";
  if (!e) e = s->begin(plat->usb(), "gp4/mundo.gp4", assets_, world_, &r, kArena);
  if (e) {
    error = e;
    return false;
  }
  mis->begin(s);
  loaded_ = true;
  manCrc_ = content.man.crc;
  ioOn_.store(true, std::memory_order_release);
  saves.begin(queue, plat->usb());
  applySettings();
  return true;
}

// ---- Partida ----
void Game::newGame() {
  mis->reset();
  s->eco.reset();
  s->crime.stats = {};
  s->intro = false, s->cam.forced = false;
  s->weather.frozen = false;
  const int h = world_->poiNamed("Apartamento");
  const WPoi& p = world_->poi[h < 0 ? 0 : h];
  s->start({p.x - sinF(p.yaw) * 3.2f, p.y + .5f, p.z - cosF(p.yaw) * 3.2f}, p.yaw + PI, 9, 1);
  s->player.look = Look{};
  played = 0, playing = true;
  autoT_ = 0, lastZone_ = -1;
  go(Screen::Play);
  toast("WASD para caminar, ratón para mirar, E para usar");
}
void Game::toMenu() {
  if (mis->active()) mis->abort("");
  mis->giveUp();
  mis->bannerT = 0;
  playing = false;
  s->col.setRoom(nullptr);
  s->start({1180, 5, 880}, 0, 18.5f, 3);
  menuCam_.bars = false;
  menuCam_.play(kMenuShot, kMenuShots, true);
  audio.stopAll();
  audio.music(Track::Menu);
  saves.scan();
  go(Screen::Main);
}
void Game::capture(SaveData& d) const {
  d = SaveData{};
  const V3 p = s->where();
  d.x = p.x, d.y = p.y, d.z = p.z;
  d.yaw = s->inside() >= 0 ? s->poi(s->inside()).yaw + PI : s->player.heading();
  d.hour = s->weather.hour(), d.health = s->player.health;
  d.day = s->weather.day(), d.sky = (int)s->weather.sky();
  const Economy& e = s->eco;
  // Los coches propios que estan en la calle guardan su estado actual
  OwnedCar g[8];
  for (int i = 0; i < 8; ++i) g[i] = e.garage[i];
  for (int i = 0; i < Vehicles::kMax; ++i)
    if (const Vehicle& c = s->cars[i]; c.mode != CarMode::None && c.garage >= 0) g[c.garage].health = c.health, g[c.garage].fuel = c.fuel, g[c.garage].paint = c.paint;
  d.money = e.money, d.bank = e.bank, d.debt = e.debt, d.earned = e.earned, d.spent = e.spent, d.fines = e.fines, d.visited = e.visited;
  d.km = e.km, d.walked = e.walked, d.played = played;
  d.outfits = e.outfits, d.wearing = e.wearing;
  for (int i = 0; i < (int)Item::Count; ++i) d.items[i] = e.items[i];
  for (int i = 0; i < 8; ++i) {
    const OwnedCar& c = g[i];
    d.garage[i] = {c.kind, c.paint, c.on, c.tuned, c.health, c.fuel};
  }
  // El vehiculo que conduce o el mas cercano que no sea de una mision
  int b = s->player.car();
  if (b < 0) {
    float bd = 30;
    for (int i = 0; i < Vehicles::kMax; ++i)
      if (s->cars[i].mode == CarMode::Loose && !s->cars[i].driver && flat(s->cars[i].p, p) < bd) bd = flat(s->cars[i].p, p), b = i;
  }
  if (b >= 0 && s->player.state != PState::Ride && !s->cars[b].mission) {
    const Vehicle& c = s->cars[b];
    d.last = {(uint8_t)c.kind, c.paint, (uint8_t)(c.garage >= 0 ? 2 + c.garage : 1), c.tuned, c.health, c.fuel};
    d.lx = c.p.x, d.ly = c.p.y, d.lz = c.p.z, d.lyaw = c.yaw;
    if (s->player.car() >= 0) {  // al cargar aparece de pie junto a la puerta
      const V3 q = s->cars.door(b);
      d.x = q.x, d.y = q.y, d.z = q.z;
    }
  }
  d.missions = mis->done, d.spots = mis->spots, d.races = mis->races;
  for (int i = 0; i < 8; ++i) d.best[i] = mis->best[i];
  d.fares = mis->fares, d.parcels = mis->parcels;
  d.gear = s->crime.gear, d.ammo = s->crime.ammo, d.arrests = s->crime.stats.arrests, d.escapes = s->crime.stats.escapes;
  snprintf(d.place, sizeof d.place, "%.39s", s->street());
}
void Game::restore(const SaveData& d) {
  mis->reset();
  s->eco.reset();
  s->intro = false, s->cam.forced = false;
  s->weather.frozen = false;
  auto good = [](float v, float lo, float hi, float def) { return v >= lo && v <= hi ? v : def; };  // tambien rechaza NaN
  s->start({good(d.x, 0, kWorldW, 1114), good(d.y, -10, 200, 5) + .5f, good(d.z, 0, kWorldD, 853)}, good(d.yaw, -10, 10, 0), good(d.hour, 0, 24, 9), (uint32_t)d.day * 31 + 7);
  s->weather.setDay(d.day);
  if (d.sky >= 0 && d.sky < (int)Sky::Count) s->weather.setSky((Sky)d.sky, 3), s->weather.snap();
  Economy& e = s->eco;
  e.money = d.money, e.bank = d.bank, e.debt = d.debt, e.earned = d.earned, e.spent = d.spent, e.fines = d.fines, e.visited = d.visited;
  e.km = d.km, e.walked = d.walked;
  e.outfits = (uint16_t)(d.outfits | 1), e.wearing = (uint8_t)(d.wearing < (uint32_t)kOutfits ? d.wearing : 0);
  for (int i = 0; i < (int)Item::Count; ++i) e.items[i] = d.items[i];
  for (int i = 0; i < 8; ++i) {
    const SaveData::Car& c = d.garage[i];
    if (c.on && c.kind < (uint8_t)CarKind::Count) e.garage[i].on = true, e.garage[i].kind = c.kind, e.garage[i].paint = c.paint, e.garage[i].tuned = c.tuned, e.garage[i].health = c.health, e.garage[i].fuel = c.fuel;
  }
  s->player.health = good(d.health, 1, 100, 100);
  s->crime.gear = d.gear > 0 && d.gear <= G_BURST ? (uint8_t)d.gear : (uint8_t)0, s->crime.ammo = d.ammo > 0 && d.ammo < 200 ? d.ammo : 0;
  s->crime.stats = {}, s->crime.stats.arrests = d.arrests, s->crime.stats.escapes = d.escapes;
  s->player.look.top = kOutfit[e.wearing].top, s->player.look.bottom = kOutfit[e.wearing].bottom;
  if (d.last.on && d.last.kind < (uint8_t)CarKind::Count) {
    const int i = s->cars.spawn((CarKind)d.last.kind, d.last.paint, {d.lx, d.ly, d.lz}, d.lyaw, CarMode::Loose);
    if (i >= 0) s->cars[i].health = d.last.health, s->cars[i].fuel = d.last.fuel, s->cars[i].owned = d.last.on >= 2, s->cars[i].garage = (int8_t)(d.last.on >= 2 && d.last.on < 10 ? d.last.on - 2 : -1), s->cars[i].tuned = d.last.tuned, s->cars[i].brake = 1, s->cars[i].used = true;
  }
  mis->done = d.missions & ((1u << kMissions) - 1), mis->spots = d.spots, mis->races = (uint16_t)d.races;
  for (int i = 0; i < 8; ++i) mis->best[i] = d.best[i];
  mis->fares = d.fares, mis->parcels = d.parcels;
  played = d.played, playing = true;
  autoT_ = 0, lastZone_ = -1;
  go(Screen::Play);
}
bool Game::loadSlot(int k) {
  if (k < 0 || k >= kSlots || !saves.slot[k].used) return false;
  restore(saves.slot[k].data);
  if (saves.slot[k].recovered) toast("Se ha recuperado la copia de seguridad", Gold);
  return true;
}
bool Game::saveSlot(int k, bool quiet) {
  if (!playing || saves.busy() || s->moving()) return false;
  if (s->crime.wanted.stars() || s->crime.holds()) {
    if (!quiet) toast("Con la policía detrás no se puede guardar", Red);
    return false;
  }
  SaveData d;
  capture(d);
  if (!saves.write(k, d)) return false;
  wasSaving_ = true;
  if (!quiet) toast("Guardando...");
  autoT_ = 0;
  return true;
}
void Game::autosave(const char*) {
  if (!cfg.autosave || !playing || mis->active() || s->player.state == PState::Down) return;
  if (saveSlot(0, true)) saveMode_ = 0;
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
  else if (a == ACT_INSTALL) {
    content.prog.state = (uint8_t)Content::State::Working;
    ioOn_ = false;
    queue->post(doInstall, this);
    go(Screen::Install);
  } else if (a >= ACT_SAVE0 && a < ACT_SAVE0 + kSlots) {
    go(Screen::Pause);
    saveSlot(a - ACT_SAVE0, false);
  } else if (a == ACT_LAUNCHER) {
    if (cfgDirty_) saveSettings();
    plat->restart();
    audio.music(Track::None, .4f);
    audio.stopAll();
    checked_ = false, found_ = -2;
    go(Screen::Launcher);
  } else if (a == ACT_USBMODE) {  // en la placa, restart() no vuelve: arranca ya en el modo nuevo
    cfg.usbMode ^= 1;
    saveSettings();
    plat->restart();
    go(Screen::Launcher);
  } else if (a == ACT_ABORT) {
    mis->abort("Misión cancelada.");
    mis->giveUp();
    go(Screen::Play);
  }
}

void Game::talk(int i) {
  static const char* const L[] = {
      "¿Has visto cómo está el tráfico? Yo ya voy andando a todas partes.", "Dicen que la furgoneta de Marea vuelve a repartir. ¡Ya era hora!", "El café de Inés es lo mejor de la calle Espuma.",
      "Si subes al monte al atardecer, lleva cámara.", "Nunca cruces en rojo por la avenida. Hazme caso.", "Mi primo trabaja en el puerto. Dice que hay barcos raros por la noche.",
      "¿Un autobús? Las paradas están en las avenidas. Pasa uno cada dos minutos.", "En Moda Prisma tienen una chaqueta que no me puedo quitar de la cabeza.", "La playa, por la mañana, es solo para los que madrugan.",
      "He perdido tres sombreros por el viento este mes.", "El Taller Rueda Libre me arregló el coche en una tarde.", "¿Eres de aquí? Tienes cara de saber adónde vas.",
      "En el banco me hicieron esperar una hora para decirme que no.", "Dicen que quieren vender el muelle viejo. Una pena.", "Hoy no llego a tiempo ni corriendo.", "¿Hueles eso? Pan recién hecho. Sigue tu nariz."};
  static const char* const R[] = {"¡Vaya manera de llover! Y yo sin paraguas.", "Con esta lluvia los coches frenan fatal. Cuidado.", "Lo bueno de la lluvia: la ciudad brilla."};
  static const char* const N[] = {"A estas horas solo quedamos los de siempre.", "De noche los letreros hacen compañía.", "¿No duermes? Yo tampoco."};
  const uint32_t k = s->crowd.ped[i].id * 7 + (uint32_t)(played / 20);
  say_ = s->weather.rain() > .4f && k % 3 ? R[k % 3] : s->weather.night() > .7f && k % 2 ? N[k % 3] : L[k % (sizeof L / sizeof L[0])];
  sayWho_ = "Vecino";
  if (k % 5 == 0) sayWho_ = "Paseante";
  sayT_ = 2 + .055f * (float)strlen(say_);
  s->crowd.talkTo(i, s->player.p, sayT_);
  audio.play((Sfx)((int)Sfx::Voice0 + k % 4), .7f, .9f + (k % 7) * .04f);
}

void Game::prompts(const Input& in) {
  prompt_ = s->prompt();
  Prompt m;
  if (mis->prompt(m)) prompt_ = m;
  if (s->player.driving() && s->player.stuck > 5) prompt_.what = Do::Rescue, prompt_.id = -1, snprintf(prompt_.text, sizeof prompt_.text, "Volver a la calzada");
  if (mis->line && prompt_.what != Do::Mission) prompt_ = Prompt{};  // E pasa la frase: no debe abrir puertas
  if (s->player.state == PState::Ride) {
    const int c = s->player.car();
    const bool taxi = s->cars[c].kind == CarKind::Taxi, still = fabsf(s->cars[c].speed()) < .4f;
    prompt_ = Prompt{};
    prompt_.what = Do::Bus, prompt_.id = -1;
    const bool there = taxi && s->traffic.driver(c).arrived;
    snprintf(prompt_.text, sizeof prompt_.text, there ? "Has llegado: bajar" : taxi ? "Saltar el viaje" : still ? "Bajar del autobús" : "Saltar a la próxima parada");
    if (!in.hit(A_USE) && !in.hit(A_VEHICLE) && !there) return;
    if (taxi && !there) {  // pasa el tiempo y aparece en el destino
      const V3 to = s->gps.to;
      const float d = flat(to, s->player.pos());
      s->eco.pay(4 + (int)(d * .02f));
      s->traffic.driver(c).job = Job::Wander, s->traffic.driver(c).npath = 0, s->traffic.driver(c).arrived = false;
      s->taxiCar = -1;
      s->gps.clear();
      float q, l;
      const int e = world_->nearestEdge(to.x, to.z, 200, &q, &l);
      const V3 at = e >= 0 ? world_->along(e, q, (l >= 0 ? 1 : -1) * (world_->edge[e].hw + 1.4f)) : to;
      s->weather.setHour(s->weather.hour() + d / 12 / 60);
      s->go(Session::Go::Place, -1, at + V3{0, .5f, 0}, 0);
      return;
    }
    if (!taxi && !still) {
      float m;
      const int k = s->traffic.nextStop(c, &m);
      if (k < 0) return;
      const BusStop& b = s->traffic.stops()[k];
      V3 u;
      const V3 q = s->traffic.lanes.at(b.lane, b.s, s->traffic.lanes.E(b.lane).hw + 1.f, &u);
      s->weather.setHour(s->weather.hour() + m / 7 / 60);
      s->go(Session::Go::Place, -1, q + V3{0, .5f, 0}, atan2f(u.x, u.z) - PI / 2);
      return;
    }
    if (still || there) {
      const Vehicle& v = s->cars[c];
      const float w = Vehicles::dims(v.kind).width * .5f + .7f;
      if (taxi) {
        s->eco.pay(4 + (int)(s->eco.km > 0 ? 6 : 6));
        s->traffic.driver(c).job = Job::Wander, s->traffic.driver(c).npath = 0, s->traffic.driver(c).arrived = false, s->traffic.driver(c).goalS = -1;
        s->taxiCar = -1;
        s->gps.clear();
      }
      s->player.place(v.p - v.side() * w + V3{0, .5f, 0}, v.yaw - PI / 2);
      audio.play(Sfx::CarDoor, .8f);
    }
    return;
  }
  if (in.hit(A_VEHICLE)) {
    if (s->player.driving()) {
      if (!s->player.tryExit()) toast(fabsf(s->player.speed()) > 3 ? "Frena antes de bajar" : "No hay sitio para abrir la puerta");
      else audio.play(Sfx::CarDoor, .8f);
    } else if (s->player.state == PState::Foot) {
      if (prompt_.what == Do::Jack) s->crime.startJack(prompt_.id);
      else if (s->player.tryEnter()) audio.play(Sfx::CarDoor, .7f, .95f);
      else if (s->inside() < 0) toast("No hay ningún vehículo libre al lado");
    }
  }
  if (!in.hit(A_USE) || prompt_.what == Do::None) return;
  const Prompt p = prompt_;
  if (mis->act(p)) {
    if (p.id == 1) audio.play(Sfx::Photo), photo_ = 1;
    return;
  }
  if (s->act(p)) {
    if (p.what == Do::Door || p.what == Do::Leave) audio.play(Sfx::Door, .8f);
    return;
  }
  switch (p.what) {
    case Do::Talk: talk(p.id); break;
    case Do::EnterCar:
      if (s->player.tryEnter()) audio.play(Sfx::CarDoor, .7f, .95f);
      break;
    case Do::Jack: s->crime.startJack(p.id); break;
    case Do::Counter: case Do::Bed: openShop(s->inside(), false); break;
    case Do::Garage: openShop(p.id, true); break;
    case Do::Fuel: {
      Vehicle& c = s->cars[s->player.car()];
      const int full = fuelCost(c);
      const int n = s->eco.money < full ? s->eco.money : full;
      if (n < 1) {
        toast("No te queda dinero para gasolina", Red);
        break;
      }
      c.fuel = fminf(1, c.fuel + (1 - c.fuel) * n / (float)full);
      s->eco.pay(n);
      audio.play(Sfx::Cash);
      toast("Depósito repostado");
      break;
    }
    case Do::Bus: {
      if (s->cars[p.id].kind == CarKind::Taxi) {  // el taxi pregunta el destino en el mapa
        mapPick_ = true;
        mapX_ = s->where().x, mapZ_ = s->where().z;
        open(Screen::Map);
        break;
      }
      if (!s->eco.pay(2)) {
        toast("No tienes 2 $ para el billete", Red);
        break;
      }
      s->player.ride(p.id);
      audio.play(Sfx::CarDoor, .6f, .8f);
      break;
    }
    case Do::Rescue:
      if (!s->rescue()) toast("Aquí no llega la grúa", Red);
      break;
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
  const Sfx siren = S.crime.wanted.stars() >= 3 ? Sfx::Yelp : Sfx::Siren;
  if (a >= 0) audio.loop(siren, 1100, .60f * (1 - da / 135) * (1 - da / 135), 1);
  if (b >= 0) audio.loop(Sfx::Siren, 1101, .40f * (1 - db / 135) * (1 - db / 135), 1.06f);
  if (al >= 0) audio.loop(Sfx::Alarm, 1102, .40f * (1 - dl / 60) * (1 - dl / 60), 1);
  for (const Unit& u : S.crime.police.unit)  // derrapes de la patrulla mas cercana
    if (u.st == Unit::St::Drive && u.car == a && S.cars[a].slip > .35f) audio.loop(Sfx::Skid, 1103, clampf(S.cars[a].slip * .4f, 0, .5f) * (1 - da / 135), .95f);
  const int run = S.crime.police.nearest(S.player.pos(), 16);  // pasos del agente que viene detras
  if (run >= 0) {
    const Ped& p = S.crowd.ped[run];
    const float ph = p.body.phase;
    if (p.body.anim == Anim::Move && sinF(ph) * sinF(copStep_) < 0) audio.playAt(Sfx::Step, p.p, .5f, 1.1f, 18);
    copStep_ = ph;
  }
}
void Game::sounds(float dt) {
  Session& S = *s;
  const V3 ear = S.inside() >= 0 ? S.player.p : S.cam.camera().eye;
  audio.listener(ear);
  const bool in = S.inside() >= 0;
  const float muffle = in ? .25f : 1;
  // Motor propio
  const int pc = S.player.car();
  if (pc >= 0) {
    const Vehicle& c = S.cars[pc];
    const Sfx e = c.kind == CarKind::Moto ? Sfx::EngineMoto : c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::EngineHeavy : Sfx::EngineCar;
    const float rpm = c.rpm();
    engineT_ += (rpm - engineT_) * fminf(1, dt * 9);
    if (c.fuel > 0 && c.health > 0) audio.loop(e, 1000, .34f + .30f * fabsf(c.throttle), .55f + engineT_ * 1.55f);
    if (c.slip > 1.2f && !c.air) audio.loop(Sfx::Skid, 1001, clampf((c.slip - 1.2f) * .16f, 0, .75f), .85f + c.slip * .02f);
    const float v = fabsf(c.speed());
    if (v > 8) audio.loop(Sfx::Wind, 1002, clampf((v - 8) * .014f, 0, .5f), .7f + v * .012f);
    if (S.player.driving() && in_.hit(A_HORN)) audio.play(c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::HornBig : Sfx::Horn, .8f, c.kind == CarKind::Moto ? 1.35f : 1);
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
      if (c.horn && !(w >> (i & 31) & 1)) audio.playAt(c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::HornBig : Sfx::Horn, c.p, .7f, .9f + (i % 5) * .06f, 85);
      w = c.horn ? w | 1u << (i & 31) : w & ~(1u << (i & 31));
      if (c.mode == CarMode::Parked || !c.driver || d >= nd[2]) continue;
      int k = 2;
      while (k > 0 && nd[k - 1] > d) nd[k] = nd[k - 1], near[k] = near[k - 1], --k;
      nd[k] = d, near[k] = i;
    }
  for (int k = 0; k < 3; ++k) {
    if (near[k] < 0) continue;
    const Vehicle& c = S.cars[near[k]];
    const Sfx e = c.kind == CarKind::Moto ? Sfx::EngineMoto : c.kind == CarKind::Bus || c.kind == CarKind::Truck ? Sfx::EngineHeavy : Sfx::EngineCar;
    const float a = 1 - nd[k] / 45;
    audio.loop(e, near[k], .42f * a * a, .55f + c.rpm() * 1.35f + (near[k] % 5) * .03f);
  }
  // Ambiente
  const V3 p = S.where();
  const int z = world_->zoneAt(p.x, p.z);
  const float night = S.weather.night(), rain = S.weather.rain();
  static const float City[6] = {1, .55f, .12f, .9f, .7f, .25f};
  audio.loop(Sfx::City, 2000, .26f * City[z] * muffle * (1 - .4f * night), 1);
  const float sea = clampf((p.z - 780) / 160, 0, 1) + clampf((p.x - 1880) / 120, 0, 1);
  if (sea > .02f) audio.loop(Sfx::Sea, 2001, .34f * fminf(1, sea) * muffle, 1);
  if (rain > .03f) audio.loop(Sfx::Rain, 2002, .6f * rain * (in ? .35f : pc >= 0 ? .7f : 1), in ? .7f : 1);
  if (night > .5f && rain < .3f && (z == 1 || z == 2 || z == 5)) audio.loop(Sfx::Night, 2003, .22f * (night - .5f) * 2 * muffle, 1);
  if (z == 2 && !in) audio.loop(Sfx::Wind, 2004, .16f, .6f);
  crimeSounds(ear);
  // Sucesos
  if (S.ev.stepped) audio.play(S.player.ground && (S.player.mat == GM_GRASS || S.player.mat == GM_SAND || S.player.mat == GM_DIRT || S.player.mat == GM_FOREST) ? Sfx::StepSoft : Sfx::Step, .28f + .06f * S.player.speed(), .9f + .2f * fmodf(time_ * 7.3f, 1));
  if (S.ev.crash > 1.6f) audio.playAt(S.ev.crash > 5 ? Sfx::Crash : Sfx::Bump, S.ev.crashAt, clampf(S.ev.crash * .11f, .2f, 1), .9f + .2f * fmodf(time_ * 3.1f, 1), 80);
  if (S.ev.thunder) audio.play(Sfx::Thunder, .9f * muffle + .1f, .85f + .3f * fmodf(time_, 1));
  if (S.ev.splash) audio.play(Sfx::Splash);
  // Musica: la radio solo dentro del coche
  const bool tail = mis->camCar >= 0;
  const int hot = S.crime.on ? S.crime.wanted.stars() : 0;
  if (hot >= 2 && S.crime.wanted.phase == Wanted::Phase::Search) audio.duck(.55f);  // la musica baja mientras se esconde
  audio.music(S.crime.holds() ? Track::None : hot >= 4 ? Track::Chase2 : hot >= 2 ? Track::Chase1 : tail ? Track::Tension : pc >= 0 && radioOn_ && S.player.state != PState::Enter ? radio_ : Track::None, .8f);
  if (say_ || mis->line) audio.duck(.45f);
}

void Game::bust() {
  Session& S = *s;
  bust_.crimes = (int16_t)S.crime.spree, bust_.stars = (int16_t)S.crime.wanted.stars(), bust_.gear = S.crime.gear;
  if (mis->active()) mis->abort("Te han detenido."), mis->giveUp(), mis->bannerT = 0;
  S.crime.gear = 0, S.crime.ammo = 0;  // se quedan con el equipo; el dinero no se toca
  S.player.health = 100;
  S.gps.clear();
  const V3 p = S.where();
  const int k = world_->findPoi("police", p);
  float h = S.weather.hour() + 6;
  if (h >= 24) h -= 24, S.weather.setDay(S.weather.day() + 1);
  S.weather.setHour(h);
  if (k >= 0) S.go(Session::Go::Place, -1, S.outside(world_->poi[k]) + V3{0, .5f, 0}, world_->poi[k].yaw + PI);
  else S.go(Session::Go::Place, -1, p + V3{0, .5f, 0}, 0);
  say_ = nullptr;
  audio.play(Sfx::Fail);
  go(Screen::Busted);
}
void Game::play(float dt, const Input& in) {
  Session& S = *s;
  played += dt;
  Input use = in;
  if (mis->failed()) {  // elegir: repetir o dejarlo
    if (in.hit(A_USE) || in.hit(A_OK)) mis->retry();
    else if (in.hit(A_VEHICLE) || in.hit(A_CANCEL)) mis->giveUp();
    use.pressed = 0;
  }
  if (in.hit(A_CAMERA)) S.cam.mode = (CamMode)(((int)S.cam.mode + 1) % 2), toast(S.cam.mode == CamMode::Follow ? "Cámara cercana" : "Cámara lejana");
  if (in.hit(A_CINEMA)) S.cam.mode = S.cam.mode == CamMode::Cinema ? CamMode::Follow : CamMode::Cinema;
  if (S.player.car() >= 0 && !mis->failed()) {  // flechas: emisora
    const int d = in.hit(A_MRIGHT) ? 1 : in.hit(A_MLEFT) ? -1 : 0;
    if (d) {
      static const Track T[4] = {Track::None, Track::Radio1, Track::Radio2, Track::Radio3};
      int k = radioOn_ ? (int)radio_ - (int)Track::Radio1 + 1 : 0;
      k = (k + d + 4) % 4;
      radioOn_ = k > 0;
      if (k) radio_ = T[k];
      char b[48];
      snprintf(b, sizeof b, "Radio: %s", kTrackName[(int)T[k]]);
      toast(b, Teal);
    }
  }
  const int poi0 = S.inside();
  const PState st0 = S.player.state;
  S.lod = lod.value;
  S.step(dt, use, true);
  mis->update(dt, use);
  prompts(use);
  // Atropellar o tumbar a alguien ni da ni quita dinero: las consecuencias son policiales (game/crime).
  if (S.crime.note) toast(S.crime.note, S.crime.alertNote ? Coral : Teal);
  if (S.crime.line && !mis->line) say_ = S.crime.line, sayWho_ = S.crime.who, sayT_ = 1.6f + .045f * (float)strlen(say_);
  if (S.crime.busted && !S.moving()) return bust();
  if (S.ev.rescued) toast("Te han sacado del agua", Teal), S.eco.pay(S.eco.money < 30 ? S.eco.money : 30);
  if (st0 == PState::Ride && S.player.car() >= 0 && S.cars[S.player.car()].mode == CarMode::None) S.player.place(S.player.p, 0);
  // Avisos del coche
  if (S.player.driving()) {
    const Vehicle& c = S.cars[S.player.car()];
    if (c.fuel <= 0 && fmodf(time_, 6) < dt) toast("Sin gasolina. Usa un bidón (P) o llama a un taxi", Red);
    else if (c.health <= 0 && fmodf(time_, 6) < dt) toast("Motor averiado. Pide otro coche con el teléfono (P)", Red);
  }
  if (S.player.health < 8 && !S.moving() && S.player.state == PState::Foot) {  // al hospital
    const V3 h = mis->anchor("Hospital Santa Clara");
    if (mis->active()) mis->abort("Acabaste en el hospital."), mis->giveUp();
    S.eco.pay(S.eco.money < 80 ? S.eco.money : 80);
    S.player.health = 100;
    S.crime.clear();
    S.go(Session::Go::Place, -1, h + V3{0, .5f, 0}, PI);
    toast("Te han atendido en el hospital (-80 $)", Coral);
  }
  if (say_ && (sayT_ -= dt) <= 0) say_ = nullptr;
  if (mis->line && speakT_ <= 0 && mis->speaker) {
    const uint32_t k = (uint32_t)mis->speaker[0];
    audio.play((Sfx)((int)Sfx::Voice0 + k % 4), .6f, .85f + (k % 9) * .035f);
    speakT_ = 1.1f;
  }
  speakT_ = mis->line ? speakT_ - dt : 0;
  // Resultado de misiones y guardado automatico en momentos seguros
  if (mis->finished) {
    mis->finished = false;
    audio.play(Sfx::Win);
    autosave("mision");
  }
  if (mis->failed() && !failedWas_) audio.play(Sfx::Fail);
  failedWas_ = mis->failed();
  if (S.eco.changeT > 2.98f && S.eco.lastChange) audio.play(Sfx::Cash, .5f);
  if (S.ev.door && mis->active()) audio.play(Sfx::Beep, .6f);
  autoT_ += dt;
  static const float Every[4] = {1e9f, 120, 300, 600};
  if (autoT_ > Every[cfg.autosave & 3] && !S.moving()) autosave("tiempo"), autoT_ = 0;
  if (S.inside() >= 0 && poi0 < 0 && autoT_ > 45) autosave("local");
  const V3 p = S.where();
  const int z = world_->zoneAt(p.x, p.z);
  if (z != lastZone_ && !S.moving()) {
    if (lastZone_ >= 0 && autoT_ > 90 && fabsf(S.player.speed()) < 40) autosave("zona");
    lastZone_ = z;
  }
  if (wasSaving_ && !saves.busy()) {
    wasSaving_ = false;
    if (saves.lastOk()) toast("Partida guardada", Green);
    else toast("¡No se pudo guardar! Revisa la unidad USB", Red);
  }
  photo_ = fmaxf(0, photo_ - dt * 2.2f);
  if (in.hit(A_PAUSE)) go(Screen::Pause), audio.play(Sfx::Back);
  else if (in.hit(A_MAP)) mapX_ = p.x, mapZ_ = p.z, mapPick_ = false, open(Screen::Map), audio.play(Sfx::Ok);
  else if (in.hit(A_PHONE)) open(Screen::Phone), audio.play(Sfx::Ok);
  if (in.hit(A_PERF)) cfg.showFps = (uint8_t)((cfg.showFps + 1) % 3);
}

// Elige solo el modo USB. Un teclado o raton detras de un concentrador rapido solo funciona con todo a
// 12 Mbit/s, y eso se decide al arrancar: fuera de la partida se reinicia sin preguntar.
void Game::usbMode(float dt) {
  const int a = plat->usbAdvice();
  const bool change = a > 0 ? !cfg.usbMode : a < 0 && cfg.usbMode && screen == Screen::Launcher;
  if (!change) {
    usbT2_ = 0;
    return;
  }
  if (screen == Screen::Play && !usbAsked_ && !s->moving() && !mis->failed()) {
    usbAsked_ = true;
    autosave("usb");
    ask("Hay un teclado o ratón en un concentrador. Para usarlo hay que reiniciar en modo hub. Se pierde lo que no esté guardado.", "Reiniciar", ACT_USBMODE);
    return;
  }
  if ((screen != Screen::Launcher && screen != Screen::Main && screen != Screen::Intro) || playing || saves.busy()) {
    usbT2_ = 0;
    return;
  }
  if ((usbT2_ += dt) < 2.5f) return;
  usbT2_ = 0;
  const uint8_t was = cfg.usbMode;
  cfg.usbMode = a > 0;
  cfg.seal();
  if (!plat->saveConfig(&cfg, sizeof cfg)) {  // sin poder guardarlo se reiniciaria una y otra vez
    cfg.usbMode = was, cfg.seal(), usbT2_ = -1e9f;
    return;
  }
  plat->restart();
  go(Screen::Launcher);
}
void Game::update(float dt, const Input& in) {
  in_ = in;
  time_ += dt, t_ += dt;
  toastT_ = fmaxf(0, toastT_ - dt);
  scene_ = false;
  saves.poll();
  usbMode(dt);
  // La unidad ha desaparecido: se para todo lo que la usa, pero la imagen sigue viva.
  if (loaded_ && screen != Screen::Lost && screen != Screen::Fatal && screen != Screen::Launcher && screen != Screen::Install && (!plat->usb()->present() || s->stream.failed())) {
    lostIntro_ = screen == Screen::Intro, lostStep_ = 0, readErr_ = plat->usb()->present();
    ioOn_ = false;
    audio.music(Track::None, .2f);
    audio.stopAll();
    go(Screen::Lost);
  }
  lod.update(perf.work, cfg.quality);
  switch (screen) {
    case Screen::Loading:
      if (loadStep_.load(std::memory_order_acquire) == 3) error = loadError_, go(Screen::Fatal);
      else if (loadStep_.load(std::memory_order_acquire) == 2) {
        loadStep_ = 0;
        if (!finishLoading()) {
          go(Screen::Fatal);
          break;
        }
        if (wantBench_) wantBench_ = false, startBench();
        else if (!cfg.introSeen || cfg.introFor != kContentVersion || replay_) {
          replay_ = false;
          s->start({1180, 5, 880}, 0, 7, 3);
          intro_.start();
          audio.music(Track::Intro, .1f);
          go(Screen::Intro);
        } else
          toMenu();
      }
      break;
    case Screen::Intro: {
      const bool skip = t_ > .6f && (in.hit(A_OK) || in.hit(A_CANCEL) || in.hit(A_USE) || in.hit(A_JUMP) || in.click || in.touchX >= 0);
      s->lod = lod.value;
      const bool on = intro_.update(dt, *s, skip);
      if (intro_.cue == Intro::Whoosh) audio.play(Sfx::Wind, .5f, 1.6f);
      if (intro_.cue == Intro::Hit) audio.play(Sfx::Thunder, .35f, 1.7f);
      if (!on) {
        cfg.introSeen = 1, cfg.introFor = kContentVersion;
        saveSettings();
        toMenu();
        break;
      }
      if (intro_.on3D()) s->drawPlay(), scene_ = true;
      break;
    }
    case Screen::Bench: benchFrame(dt); break;
    case Screen::Play:
      play(dt, in);
      sounds(dt);
      s->draw(s->cam.camera());
      if (s->poiType(0) && !s->intro) mis->drawWorld(*r.gfx, s->view);
      scene_ = true;
      break;
    case Screen::Busted: {
      Input none;
      s->step(dt, none, false);
      s->drawPlay();
      scene_ = true;
      break;
    }
    case Screen::Pause: case Screen::Shop: case Screen::Phone: case Screen::Map: case Screen::Lost: case Screen::Slots: case Screen::Options: case Screen::Graphics: case Screen::Keys: case Screen::Credits:
    case Screen::Stats: case Screen::Confirm: case Screen::Main:
      if (!loaded_) break;
      if (!playing) {  // fondo vivo del menu
        s->lod = lod.value;
        if (screen != Screen::Lost) menuCam_.update(dt, *s);
        s->drawPlay();
        scene_ = true;
      } else if (screen != Screen::Map) {
        if (screen == Screen::Shop) {
          Input none;
          s->step(dt, none, false, s->inside() >= 0);
        } else if (screen != Screen::Lost)
          s->light(4);
        s->drawPlay();
        scene_ = true;
      }
      if (wasSaving_ && !saves.busy()) {
        wasSaving_ = false;
        toast(saves.lastOk() ? "Partida guardada" : "¡No se pudo guardar! Revisa la unidad USB", saves.lastOk() ? Green : Red);
      }
      break;
    default: break;
  }
  audio.frame(dt);
}
void Game::overlay(float dt) {
  h_.px = r.gfx->pixels();
  if (!scene_) {
    for (int y = 0; y < h_.h; ++y) {
      const int t = y * 32 / h_.h;
      h_.fill(0, y, h_.w, 1, c565(14 + t, 10 + t / 3, 30 + t));
    }
  } else if (screen != Screen::Intro)
    s->overlay(h_, screen == Screen::Play ? dt : 0);
  ui.begin(h_, in_, dt);
  ui.screen((int)screen * 8 + page_);
  ui.pointer = screen != Screen::Play && screen != Screen::Intro && (screen != Screen::Bench || bench_.done());
  switch (screen) {
    case Screen::Launcher: scrLauncher(); break;
    case Screen::Install: scrInstall(); break;
    case Screen::Loading: scrLoading(); break;
    case Screen::Intro:
      intro_.overlay(h_);
      if (t_ > 1 && t_ < 5) h_.text(h_.w - 100, h_.h - 11, "Espacio: saltar", c565(120, 110, 140));
      break;
    case Screen::Main: scrMain(); break;
    case Screen::Play: hud(dt); break;
    case Screen::Pause: scrPause(); break;
    case Screen::Slots: scrSlots(); break;
    case Screen::Options: scrOptions(); break;
    case Screen::Graphics: scrGraphics(); break;
    case Screen::Keys: scrKeys(); break;
    case Screen::Credits: scrCredits(); break;
    case Screen::Map: scrMap(); break;
    case Screen::Shop: scrShop(); break;
    case Screen::Phone: scrPhone(); break;
    case Screen::Confirm: scrConfirm(); break;
    case Screen::Lost: scrLost(); break;
    case Screen::Stats: scrStats(); break;
    case Screen::Fatal: scrFatal(); break;
    case Screen::Board: scrBoard(); break;
    case Screen::Bench: scrBench(); break;
    case Screen::Busted: scrBusted(); break;
  }
  if (toastT_ > 0 && screen != Screen::Launcher && screen != Screen::Intro) {
    const int w = textLen(toast_) * 6 + 12, x = (h_.w - w) / 2, a = (int)(fminf(1, toastT_ * 2) * 22);
    const int y = screen == Screen::Play ? (s->crime.wanted.stars() ? 42 : 27) : screen == Screen::Shop ? 0 : 167;  // en los menus, fuera de los paneles
    h_.blend(x, y, w, 13, Night, a);
    if (toastT_ > .3f) h_.textC(h_.w / 2, y + 3, toast_, toastC_);
  }
  if (usbT2_ > 0) {
    h_.blend(20, 66, 280, 44, Night, 30), h_.frame(20, 66, 280, 44, Teal);
    h_.textC(160, 74, cfg.usbMode ? "Memoria USB sin concentrador" : "Concentrador con teclado o ratón", Sand);
    h_.textC(160, 90, cfg.usbMode ? "Reiniciando en modo directo..." : "Reiniciando en modo hub...", White);
  }
  ui.end();
  if (cfg.showFps && screen != Screen::Intro) perfPanel();
  if (screen != Screen::Play && ui.sound != Ui::None) audio.play(ui.sound == Ui::Move ? Sfx::Move : ui.sound == Ui::Ok ? Sfx::Ok : Sfx::Back, .6f);
}
}  // namespace gp4
