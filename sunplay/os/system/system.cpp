#include "os/system/system.h"
#include <algorithm>
#ifndef SUNPLAY_STORE_URL
#define SUNPLAY_STORE_URL ""
#endif
namespace sp {
const char kDefaultStoreUrl[] = SUNPLAY_STORE_URL;
bool Jobs::begin(const char* name, int prio, uint32_t stack) {
  wake_ = semNew(1, 0);
  return taskStart(
      [](void* a) {
        auto& j = *(Jobs*)a;
        for (;;) {
          std::function<void()> f;
          {
            Lock l(j.m_);
            if (!j.q_.empty()) f = std::move(j.q_.front()), j.q_.pop_front();
          }
          if (!f) {
            semTake(j.wake_, kForever);
            continue;
          }
          f();
          --j.pending_;
        }
      },
      this, {name, stack, prio, 1, true});
}
void Jobs::post(std::function<void()> f) {
  {
    Lock l(m_);
    q_.push_back(std::move(f)), ++pending_;
  }
  semGive(wake_);
}
void System::begin() {
  started_ = micros();
  settings.load(hal);
  bootReport = recovery.boot(hal);
  char id[41] = "";
  if (hal.kvGet("abrir_juego", id, 40) > 0) pending_ = id, hal.kvErase("abrir_juego");
  screen.begin(&hal);
  vols.begin(&hal, &events);
  library.begin(&vols, &events);
  profiles.begin(&vols);
  input.begin(&events, &host);
  host.begin({&hal, &screen, &audio, &vols, &events, &saves});
  files_.begin("archivos", 4, 12288);
  work_.begin("trabajos", 3, 16384);  // HTTPS: Flex OS midio entre 10 y 16 KB en esta placa
  net.begin(&hal, &events);
  if (!audio.begin(&hal)) logf("sonido: no disponible");
  if (!bootReport.note.empty()) note(bootReport.gameCrashed || bootReport.mode == Recovery::Mode::Safe ? 2 : 0, bootReport.note);
}
void System::startDrivesDone() {
  files_.post([this] {
    library.load();
    events.post(Ev::LibraryChanged, -2);  // -2: ya se pueden leer los perfiles
  });
}
void System::wifi(bool on) {
  settings.wifiOn = on;
  settings.save(hal);
  if (!on) return net.power(false);
  if (settings.ssid.empty()) net.power(true);
  else net.join(settings.ssid, settings.pass);
}
void System::wifiJoin(const char* ssid, const char* pass) {
  settings.wifiOn = true;
  net.join(ssid, pass);
}
void System::wifiForget() {
  settings.ssid = "", settings.pass = "";
  settings.save(hal);
  net.leave();
}
std::string System::storeUrl() const { return settings.storeUrl.empty() ? kDefaultStoreUrl : (const char*)settings.storeUrl; }

bool System::startInstall(const Package& p, int slot) {
  if (working) return false;
  working = true, jobError.clear();
  job.step = JobState::Checking, jobTitle.fmt("%s", (const char*)p.man.name);
  work_.post([this, p, slot] {
    std::string error = installer.install(p, slot, job);
    events.post(error.empty() ? Ev::JobDone : Ev::JobFailed, job.step, error.empty() ? format(L("%s ya está instalado.", "%s is installed."), (const char*)p.man.name) : error);
  });
  return true;
}
bool System::startDownload(const StoreItem& i, int slot) {
  if (working) return false;
  working = true, jobError.clear();
  job.step = JobState::Checking, job.pause = false, jobTitle.fmt("%s", (const char*)i.man.name);
  work_.post([this, i, slot] {
    std::string path, error;
    error = downloader.fetch(i, slot, job, path);
    if (error.empty()) {
      Volume& v = vols.at(slot);
      SpgReader r;
      if (const char* e = r.open(v, path)) error = e, job.step = JobState::Failed;
      else {
        const Package p = {r.man, slot, path, (uint64_t)v.size(path.c_str()), r.unpacked, r.trust, ""};
        r.close();
        error = installer.install(p, slot, job);
      }
      if (error.empty()) v.remove(path.c_str());
    }
    events.post(error.empty() ? Ev::JobDone : Ev::JobFailed, job.step, error.empty() ? format(L("%s ya está instalado.", "%s is installed."), (const char*)i.man.name) : error);
  });
  return true;
}
bool System::startUpdate(int slot, const std::string& path) {
  if (working) return false;
  working = true, jobError.clear();
  job.step = JobState::Checking, jobTitle = "SunPlay OS";
  work_.post([this, slot, path] {
    std::string error = updater.install(slot, path, job, false);
    events.post(error.empty() ? Ev::JobDone : Ev::JobFailed, error.empty() ? 100 : (int)job.step, error.empty() ? L("Actualización lista. Reinicia para usarla.", "Update ready. Restart to use it.") : error);
  });
  return true;
}
bool System::startSystemDownload(int slot) {
  const StoreItem i = store.catalog().system;
  if (i.url.empty()) return false;
  if (working) return false;
  working = true, jobError.clear();
  job.step = JobState::Checking, job.pause = false, jobTitle = "SunPlay OS";
  work_.post([this, i, slot] {
    std::string path, error;
    error = downloader.fetch(i, slot, job, path);
    if (error.empty()) {
      error = updater.install(slot, path, job, false);
      vols.at(slot).remove(path.c_str());
    }
    events.post(error.empty() ? Ev::JobDone : Ev::JobFailed, error.empty() ? 100 : (int)job.step, error.empty() ? L("Actualización lista. Reinicia para usarla.", "Update ready. Restart to use it.") : error);
  });
  return true;
}
bool System::startModuleUpdate(int slot, const std::string& path) {
  if (working) return false;
  working = true, jobError.clear();
  job.step = JobState::Checking, jobTitle = "ESP32-C6";
  net.updateCoprocessor([this, slot, path](Radio& r) {
    const std::string e = updater.installModule(slot, path, job, r);
    events.post(e.empty() ? Ev::JobDone : Ev::JobFailed, 0, e.empty() ? L("Módulo Wi-Fi actualizado. Vuelve a conectarte.", "Wi-Fi module updated. Connect again.") : e);
    return e.empty();
  });
  return true;
}
std::string System::play(const Game& g) {
  if (host.active()) return L("Ya hay un juego abierto.", "A game is already open.");
  if (working) return L("Espera a que termine la instalación en curso.", "Wait for the current install to finish.");
  if (g.slot >= 0 && !library.verify(g, false).empty()) return L("Faltan archivos del juego. Vuelve a instalarlo.", "Game files are missing. Install it again.");
  // La radio se calla: gasta memoria y tiempo que son del juego. La apaga su tarea; aqui solo se espera
  // un poco, y si el C6 no contesta el juego se abre igual.
  net.suspend(), online_ = false;
  for (int i = 0; i < 400 && !(files_.idle() && net.idle()); ++i) sleepMs(10);
  Recovery::gameStarted(hal, g.man.id);
  std::string e = host.launch(g, settings, profiles.active());
  if (!e.empty()) {
    Recovery::gameEnded(hal);
    // La pila de red deja ocupada parte de la memoria interna aunque se apague: con la consola recien
    // arrancada si hay sitio. Se reinicia y el juego se abre solo.
    if (host.shortOfMemory() && net.used() && !working) {
      hal.kvSet("abrir_juego", (const char*)g.man.id, strlen(g.man.id));
      restart();
    }
    net.resume();
    return e;
  }
  profiles.played(g.man.id, hal.now(), 0, true), saveProfiles();
  return "";
}
std::string System::pendingGame() { return std::move(pending_); }
bool System::gameClosed() {
  const Game g = host.game();
  const uint32_t s = host.playedSeconds();
  const int code = host.exitCode();
  if (!host.finish()) return false;
  Recovery::gameEnded(hal);
  profiles.played(g.man.id, hal.now(), s, false), saveProfiles();
  if (code) note(3, format(L("%s se ha cerrado con el error %d.", "%s closed with error %d."), (const char*)g.man.name, code));
  const int who = profiles.active().id;
  Volume* v = saves.home(settings, g.slot);
  files_.post([this, g, who, v] {
    if (v) saves.snapshot(*v, who, g.man.id);
  });
  net.resume();
  return true;
}
void System::settingsChanged() {
  hal.backlight(settings.brightness);
  settings.save(hal);
}
void System::saveProfiles() {  // el texto se compone aqui; escribirlo tarda
  later([this, t = profiles.text()] { profiles.store(t); });
}
void System::profileChanged() {
  const Profile& p = profiles.active();
  audio.volume(p.volume), audio.enable(p.sounds), input.speed(p.mouseSpeed), englishUi = p.english;
  saveProfiles();
}
void System::closeAll() {
  job.cancel = true, net.suspend();
  for (int i = 0; i < 500 && (!work_.idle() || !files_.idle() || !net.idle()); ++i) sleepMs(10);
  for (int i = 0; i < Volumes::kMax; ++i) vols.eject(i);
}
void System::restart() {
  closeAll();
  recovery.clear(hal);
  hal.restart();
}
void System::powerOff() {
  closeAll();
  recovery.clear(hal);
  hal.sleep();
}
void System::note(int level, std::string text) { events.post(Ev::Note, level, std::move(text)); }
int System::clockMinutes() const {
  const int64_t t = hal.now();
  return t ? (int)(((t + settings.utcOffset * 900) / 60) % 1440) : -1;
}
void System::handle(Event& e) {
  switch (e.type) {
    case Ev::DriveIn: {
      const Volume& v = vols.at(e.a);
      if (v.info().kind == DriveKind::Internal) {
        files_.post([this, s = e.a] { library.scan(s); });
        break;
      }
      const bool playing = host.uses(e.a);
      files_.post([this, s = e.a, playing] {
        library.scan(s);
        if (playing) host.driveBack(s);
      });
      if (!drivesReady) break;  // las que ya estaban al encender no son noticia
      note(0, format(L("%s conectada: %s", "%s connected: %s"), kindName(v.info().kind), (const char*)v.info().name));
      if ((v.info().kind == DriveKind::Hdd || v.info().kind == DriveKind::Ssd) && warned_.insert(v.info().serial).second) note(2, L("Los discos externos necesitan un concentrador con alimentación propia.", "External disks need a powered hub."));
      break;
    }
    case Ev::DriveOut: {
      const Volume& v = vols.at(e.a);
      library.driveLost(e.a);
      host.driveLost(e.a);
      note(host.uses(e.a) ? 3 : 0, format(L("%s desconectada: %s", "%s disconnected: %s"), kindName(v.info().kind), (const char*)v.info().name));
      break;
    }
    case Ev::DriveBad: note(2, e.text); break;
    case Ev::NeedHubMode:  // un teclado o raton detras de un concentrador rapido: solo se ve a 12 Mbit/s
      if (host.active()) needHub_ = true, note(2, L("Hay un teclado o ratón en el concentrador que necesita el modo concentrador. Se activará al salir del juego.", "A keyboard or mouse on the hub needs hub mode. It will turn on when you quit the game."));
      else note(0, L("Reiniciando para usar los mandos del concentrador...", "Restarting to use the controllers on the hub...")), hal.setHubMode(true), hubAt_ = micros() + 2500000;
      break;
    case Ev::LibraryChanged:
      if (e.a == -2) {
        profiles.load();
        profileChanged();
        drivesReady = true;
        // Conexion automatica: solo si una hecha a mano ya funciono, con fusible (os/net/connect.h)
        if (net.tripped()) note(2, net.status().note.s);
        else if (settings.wifiOn && pending_.empty() && bootReport.mode == Recovery::Mode::Normal) net.autoStart(settings.ssid, settings.pass);
      }
      break;
    case Ev::PackagesChanged:
      if (!e.text.empty() && !host.active() && drivesReady) note(0, format(L("Listo para instalar: %s", "Ready to install: %s"), e.text.c_str()));
      break;
    case Ev::Input:
      if (e.a >= 10) {  // teclas de volumen
        Profile& p = profiles.active();
        p.volume = e.a == 12 ? 0 : std::clamp(p.volume + (e.a == 10 ? 5 : -5), 0, 100);
        profileChanged();
      }
      break;
    case Ev::NetChanged: {
      Str<33> id;
      Str<65> pw;
      if (net.takeProven(id, pw) && (!settings.ssid.is(id) || !settings.pass.is(pw))) settings.ssid = (const char*)id, settings.pass = (const char*)pw, settings.save(hal);
      break;
    }
    case Ev::JobDone:
    case Ev::JobFailed:
      working = false;
      if (e.type == Ev::JobFailed) jobError = e.text;
      note(e.type == Ev::JobDone ? 1 : 3, e.text); break;
    case Ev::UpdateFound: note(0, format(L("Hay una versión nueva de SunPlay OS: %s", "New SunPlay OS version: %s"), e.text.c_str())); break;
    case Ev::Note:
      if (e.a < 0) break;  // resultado para una ventana, no un aviso
      notices_.push_back({e.a, e.text, hal.now()});
      if (notices_.size() > 40) notices_.erase(notices_.begin());
      break;
    default: break;
  }
}
void System::tick() {
  Event e;
  while (events.take(e)) handle(e), out_.push_back(std::move(e));
  const uint64_t now = micros();
  if (needHub_ && !host.active()) needHub_ = false, events.post(Ev::NeedHubMode);
  if (hubAt_ && now > hubAt_ && !working) hubAt_ = 0, restart();
  if (now - second_ < 1000000) return;
  monitor.uiFps = (int)((uint64_t)(frames - lastFrames_) * 1000000 / (now - second_ ? now - second_ : 1));
  second_ = now, lastFrames_ = frames;
  monitor.mem = hal.memory(), monitor.display = hal.displayStats(), monitor.usb = hal.usb(), monitor.uptime = (uint32_t)((now - started_) / 1000000);
  for (int i = 0; i < 2; ++i) monitor.cpu[i] = hal.cpuLoad(i);
  if (settings.batteryFitted) {
    const int mv = hal.batteryMillivolts();
    batteryAvg_ = mv < 0 ? 0 : batteryAvg_ ? (batteryAvg_ * 7 + mv) / 8 : mv;
    monitor.batteryMv = mv < 0 ? -1 : batteryAvg_;
  } else
    monitor.batteryMv = -1, batteryAvg_ = 0;
  monitor.wifi = net.status();  // una copia: la interfaz no habla con la radio
  const bool on = monitor.wifi.state == WifiState::Online;
  if (on != online_ && !host.active()) {
    online_ = on;
    if (on) {
      note(1, format(L("Conectado a %s", "Connected to %s"), (const char*)monitor.wifi.ssid));
      later([this, u = storeUrl()] { store.refresh(u, true); });
    } else if (settings.wifiOn)
      note(2, L("Se ha perdido la conexión Wi-Fi.", "The Wi-Fi connection was lost."));
  }
  // Diez segundos con el menu en pantalla y sin fallos: este arranque ha ido bien.
  if (drivesReady && monitor.uptime > 10 && !host.active()) recovery.stable(hal);
}
bool System::takeEvent(Event& e) {
  if (out_.empty()) return false;
  e = std::move(out_.front());
  return out_.pop_front(), true;
}
}  // namespace sp
