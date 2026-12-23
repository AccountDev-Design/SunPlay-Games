#include "os/net/connect.h"
#include <algorithm>
namespace sp {
static const char kFuse[] = "red_fusible";
void Connect::begin(Hal* h, Events* e) {
  hal_ = h, ev_ = e, radio_ = &h->radio();
  uint8_t f = Untrusted;
  h->kvGet(kFuse, &f, 1);
  if (f == Trying) tripped_ = true, f = Untrusted, fuse(Untrusted);  // la consola se reinicio a mitad del intento
  fuse_ = f;
  st_.state = WifiState::Off;
  if (tripped_) st_.note = L("El último intento de conexión reinició la consola. Conéctate a mano para volver a probar.", "The last connection attempt restarted the console. Connect by hand to try again.");
  wake_ = semNew(1, 0);
  // 8 KB, como en Flex OS. En PSRAM: aqui no hay prisa y la interna hace falta para otras cosas.
  taskStart([](void* a) { ((Connect*)a)->run(); }, this, {"red", 8192, 4, 1, true});
}
void Connect::fuse(Fuse f) {
  fuse_ = f;
  const uint8_t v = f;
  hal_->kvSet(kFuse, &v, 1);
}
void Connect::post(Request r) {
  {
    Lock l(m_);
    ++busy_, q_.push_back(std::move(r));
  }
  semGive(wake_);
}
void Connect::autoStart(const char* s, const char* p) { post({Cmd::AutoStart, s, p, {}}); }
void Connect::power(bool on) { post({on ? Cmd::PowerOn : Cmd::PowerOff, {}, {}, {}}); }
void Connect::join(const char* s, const char* p) { post({Cmd::Join, s, p, {}}); }
void Connect::leave() { post({Cmd::Leave, {}, {}, {}}); }
void Connect::scan() {
  if (!scanning_.exchange(true)) post({Cmd::Scan, {}, {}, {}});
}
void Connect::suspend() { post({Cmd::Suspend, {}, {}, {}}); }
void Connect::resume() { post({Cmd::Resume, {}, {}, {}}); }
void Connect::updateCoprocessor(std::function<bool(Radio&)> f) { post({Cmd::Update, {}, {}, std::move(f)}); }
WifiStatus Connect::status() const {
  Lock l(m_);
  return st_;
}
std::vector<WifiNet> Connect::networks() const {
  Lock l(m_);
  return nets_;
}
Connect::Stats Connect::stats() const {
  Lock l(m_);
  return stats_;
}
bool Connect::takeProven(Str<33>& s, Str<65>& p) {
  Lock l(m_);
  if (provenSsid_.empty()) return false;
  return s = (const char*)provenSsid_, p = (const char*)provenPass_, provenSsid_ = "", true;
}
void Connect::set(WifiState s, const char* note) {
  {
    Lock l(m_);
    st_.state = s, st_.note = note, st_.ssid = (const char*)ssid_;
    if (s != WifiState::Online) st_.ip = "", st_.rssi = 0;
  }
  ev_->post(Ev::NetChanged);
}

// ---- Tarea -------------------------------------------------------------------------------------
void Connect::run() {
  for (;;) {
    Request r;
    bool have = false;
    {
      Lock l(m_);
      if (!q_.empty()) r = std::move(q_.front()), q_.pop_front(), have = true;
    }
    if (have) handle(r), --busy_;
    Radio::Event e;
    // Los avisos de la radio solo dejan constancia en su cola: aqui se atienden, con pila de sobra y sin carreras
    while (link_ && radio_->event(e)) onRadio(e);
    tick();
    if (!have) semTake(wake_, link_ && !asleep_ ? 100 : 1000);
  }
}
bool Connect::bring() {
  if (link_ && (!asleep_ || radio_->wake())) return asleep_ = false, true;
  if (link_) link_ = asleep_ = false, radio_->down();  // no despierta: se empieza de nuevo
  const uint32_t free = hal_->memory().fastFree;
  if (free < kMinFast) {  // sin sitio, el fallo ocurriria dentro del controlador, donde ya no hay vuelta atras
    logf("red: %lu KB internos libres; hacen falta %lu", (unsigned long)(free >> 10), (unsigned long)(kMinFast >> 10));
    return set(WifiState::Failed, L("No hay memoria para encender el Wi-Fi. Reinicia la consola.", "Not enough memory to turn on Wi-Fi. Restart the console.")), false;
  }
  const uint8_t before = fuse_;
  fuse(Trying);  // si esto reinicia la consola, el proximo arranque lo sabra
  used_ = true;
  std::string why;
  for (Radio::Event e; radio_->event(e);) {}  // avisos atrasados del enlace anterior: ya se trataron
  link_ = radio_->up(why);
  if (!link_) {
    fuse((Fuse)before);
    return set(WifiState::Absent, why.c_str()), false;
  }
  fuse((Fuse)before);
  {
    Lock l(m_);
    st_.module = radio_->moduleVersion(), st_.moduleOld = radio_->moduleOld();
  }
  return asleep_ = false, true;
}
void Connect::hush() {
  if (!link_ || asleep_) return;
  radio_->leave();
  if (radio_->sleep()) asleep_ = true;
  else link_ = false, radio_->down();
}
void Connect::dial() {
  deadline_ = micros() + (uint64_t)kJoinMs * 1000, retryAt_ = 0;
  set(WifiState::Connecting);
  for (Radio::Event e; radio_->event(e);)  // lo que quede de la conexion anterior no cuenta para esta
    if (e.type == Radio::Event::LinkLost || e.type == Radio::Event::ModuleReset) return onRadio(e);
  if (!manual_ && fuse_ == Trusted && !survived_) fuse(Trying);  // una vez por arranque: la Flash se gasta
  if (!radio_->join(ssid_, pass_)) retry(5000, L("No se ha podido iniciar la conexión.", "The connection could not be started."));
}
void Connect::retry(uint32_t ms, const char* why) {
  deadline_ = 0, survived_ = true;
  if (fuse_ == Trying) fuse(Trusted);  // un router apagado no es un fallo de la placa
  ++tries_;
  // Si ya habia funcionado, se insiste sin limite y cada vez mas despacio; si no, cuatro veces
  if (!want_ || (!wasOnline_ && tries_ >= 4)) {
    if (radio_->moduleOld()) why = L("El firmware del módulo Wi-Fi es antiguo y puede impedir la conexión. Actualízalo desde Configuración.", "The Wi-Fi module firmware is old and may prevent connecting. Update it in Settings.");
    return want_ = false, set(WifiState::Failed, why);
  }
  const uint32_t wait = std::min<uint32_t>(ms << std::min(tries_ - 1, 5), 60000);
  retryAt_ = micros() + (uint64_t)wait * 1000;
  set(WifiState::Connecting, why);
}
void Connect::lost(const char* why) {
  {
    Lock l(m_);
    ++stats_.linkFailures;
  }
  logf("red: %s", why);
  link_ = false, asleep_ = false, deadline_ = 0;
  radio_->down();  // libera el enlace; up() vuelve a empezar con el C6 reiniciado
  const uint64_t now = micros();
  faults_[0] = faults_[1], faults_[1] = faults_[2], faults_[2] = now;
  if (faults_[0] && now - faults_[0] < 120000000ull) {  // tres caidas en dos minutos: insistir no lo arregla
    want_ = false, faults_[0] = faults_[1] = faults_[2] = 0;
    return set(WifiState::Failed, L("El módulo Wi-Fi se desconecta una y otra vez. Revisa la alimentación o actualiza su firmware.", "The Wi-Fi module keeps dropping. Check the power supply or update its firmware."));
  }
  if (!want_ || quiet_) return set(WifiState::Off, why);  // con un juego en marcha se espera a que acabe
  retryAt_ = now + 2000000, set(WifiState::Connecting, why);
}
void Connect::handle(Request& r) {
  if (r.cmd == Cmd::Join || r.cmd == Cmd::PowerOn || r.cmd == Cmd::Scan) quiet_ = false;
  switch (r.cmd) {
    case Cmd::AutoStart:
      if (fuse_ != Trusted || !r.ssid || !*r.ssid) return;  // nunca se ha conectado a mano con exito: esperar al usuario
      manual_ = false, want_ = true, wasOnline_ = false, tries_ = badAuth_ = 0, ssid_ = (const char*)r.ssid, pass_ = (const char*)r.pass;
      if (bring()) dial();
      else want_ = false;
      break;
    case Cmd::PowerOn:
      tripped_ = false;
      if (bring() && !want_) set(WifiState::Idle);
      break;
    case Cmd::PowerOff:
      want_ = false, retryAt_ = deadline_ = 0;
      hush();
      if (fuse_ == Trying) fuse(Trusted);
      set(WifiState::Off);
      break;
    case Cmd::Join:
      tripped_ = false;
      if (want_ && link_ && !asleep_) radio_->leave();
      manual_ = true, want_ = true, wasOnline_ = false, tries_ = badAuth_ = 0, ssid_ = (const char*)r.ssid, pass_ = (const char*)r.pass;
      set(WifiState::Connecting);
      if (bring()) dial();
      else want_ = false;
      break;
    case Cmd::Leave:
      want_ = false, retryAt_ = deadline_ = 0, ssid_ = "", pass_ = "";
      if (link_ && !asleep_) radio_->leave(), set(WifiState::Idle);
      fuse(Untrusted);
      break;
    case Cmd::Scan: {
      std::vector<WifiNet> found, out;
      const bool ok = bring() && radio_->scan(found);
      std::sort(found.begin(), found.end(), [](const WifiNet& a, const WifiNet& b) { return a.rssi > b.rssi; });
      for (const WifiNet& n : found) {
        bool have = n.ssid.empty();  // redes ocultas, y la misma en varios puntos de acceso
        for (const WifiNet& o : out) have |= o.ssid.is(n.ssid);
        if (!have && out.size() < 24) out.push_back(n);
      }
      {
        Lock l(m_);
        if (ok) nets_ = std::move(out);
      }
      scanning_ = false;
      if (ok && !want_ && status().state != WifiState::Failed) set(WifiState::Idle);
      else ev_->post(Ev::NetChanged);
      break;
    }
    case Cmd::Suspend:
      quiet_ = true, retryAt_ = deadline_ = 0;
      hush();
      if (fuse_ == Trying) fuse(Trusted);
      if (status().state != WifiState::Off) set(WifiState::Off);
      break;
    case Cmd::Resume:
      quiet_ = false;
      if (!want_ || ssid_.empty()) break;
      tries_ = 0;
      if (bring()) dial();
      break;
    case Cmd::Update: {
      want_ = false, retryAt_ = deadline_ = 0;
      if (bring()) r.f(*radio_);
      // El C6 arranca con otra version: el enlace se rehace entero
      if (link_) link_ = false, radio_->down();
      set(WifiState::Off);
      break;
    }
  }
}
void Connect::onRadio(const Radio::Event& e) {
  switch (e.type) {
    case Radio::Event::GotIp:
      if (!want_) return;
      deadline_ = retryAt_ = 0, tries_ = badAuth_ = 0, wasOnline_ = true, rssiAt_ = 0, silent_ = 0;
      survived_ = true;
      if (fuse_ != Trusted) fuse(Trusted);
      {
        Lock l(m_);
        st_.ip = (const char*)e.ip;
        ++stats_.joins, provenSsid_ = (const char*)ssid_, provenPass_ = (const char*)pass_;
      }
      set(WifiState::Online);
      break;
    case Radio::Event::Disconnected:
      if (!want_ || retryAt_) return;  // lo hemos pedido nosotros, o ya se esta esperando para reintentar
      if (status().state == WifiState::Online) {
        Lock l(m_);
        ++stats_.drops;
      }
      if (e.badPassword && ++badAuth_ >= 2 && !wasOnline_) {
        want_ = false, deadline_ = 0;
        if (fuse_ == Trying) fuse(Trusted);
        return set(WifiState::Failed, L("Contraseña incorrecta.", "Wrong password."));
      }
      retry(1000, e.noNetwork ? L("No se encuentra la red. La consola solo usa la banda de 2,4 GHz.", "Network not found. The console only uses the 2.4 GHz band.") : e.badPassword ? L("La red no acepta la contraseña.", "The network does not accept the password.") : L("La red ha cortado la conexión.", "The network closed the connection."));
      break;
    case Radio::Event::ModuleReset: {
      {
        Lock l(m_);
        ++stats_.resets;
      }
      lost(L("El módulo Wi-Fi se ha reiniciado.", "The Wi-Fi module restarted."));
      break;
    }
    case Radio::Event::LinkLost: lost(L("Se ha perdido el enlace con el módulo Wi-Fi.", "The link to the Wi-Fi module was lost.")); break;
  }
}
void Connect::tick() {
  const uint64_t now = micros();
  if (deadline_ && now > deadline_) radio_->leave(), retry(2000, L("La red no contesta.", "The network does not answer."));
  if (retryAt_ && now > retryAt_ && want_) {
    retryAt_ = 0;
    if (bring()) dial();
    else want_ = false;
  }
  // La senal cruza el SDIO: de vez en cuando y desde aqui, nunca desde la interfaz
  if (link_ && !asleep_ && status().state == WifiState::Online && now > rssiAt_) {
    const int r = radio_->rssi();
    rssiAt_ = micros() + (r ? 5000000 : 1000000);  // puede haber tardado
    // Un C6 colgado no avisa de nada: se nota en que deja de contestar
    if (!r && ++silent_ >= 3) return silent_ = 0, lost(L("El módulo Wi-Fi ha dejado de contestar.", "The Wi-Fi module stopped answering."));
    if (!r) return;
    silent_ = 0;
    Lock l(m_);
    st_.rssi = r;
  }
}
}  // namespace sp
