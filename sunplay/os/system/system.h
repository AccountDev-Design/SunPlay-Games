#pragma once
// SunPlay OS: une los servicios. La interfaz (os/ui) solo habla con esta clase.
//
//   hilo de la interfaz   tick(), menus, pausa y cierre de juegos
//   tarea "archivos"      buscar juegos, portadas, partidas, red: trabajos cortos
//   tarea "red"           la unica que toca la radio (os/net/connect)
//   tarea "trabajos"      instalar, descargar, actualizar: uno cada vez
//   tareas del hardware   USB, tarjeta, sonido: avisan por Events, Volumes e InputManager
#include <functional>
#include <set>
#include "os/games/host.h"
#include "os/input/input.h"
#include "os/net/connect.h"
#include "os/net/store.h"
#include "os/system/update.h"
namespace sp {
class Jobs {
 public:
  bool begin(const char* name, int prio, uint32_t stack);
  void post(std::function<void()> f);
  bool idle() const { return !pending_; }

 private:
  Mutex m_;
  void* wake_ = nullptr;
  std::deque<std::function<void()>> q_;
  std::atomic<int> pending_{0};
};
struct Notice {
  int level;                       // 0 informa, 1 bien, 2 aviso, 3 error
  std::string text;
  int64_t time;
};
struct Monitor {                   // se actualiza una vez por segundo
  Memory mem;
  int cpu[2] = {-1, -1};
  DisplayStats display;
  UsbStatus usb;
  WifiStatus wifi;
  int uiFps = 0;
  int batteryMv = -1;
  uint32_t uptime = 0;
};
class System {
 public:
  explicit System(Hal& h) : hal(h), installer(vols, library), saves(vols), store(h, events), downloader(h, vols), updater(h, vols) {}
  void begin();                    // servicios que hacen falta para la primera pantalla
  void startDrivesDone();          // el hardware ya ha buscado unidades: cargar perfiles y biblioteca
  void tick();                     // hilo de la interfaz, varias veces por segundo
  // Trabajo largo en curso (uno)
  JobState job;
  Str<80> jobTitle;
  bool working = false;            // hasta que se recoge el resultado
  std::string jobError;            // del ultimo, si fallo
  bool startInstall(const Package& p, int slot);
  bool startDownload(const StoreItem& i, int slot);
  bool startUpdate(int slot, const std::string& path);
  bool startSystemDownload(int slot);
  void later(std::function<void()> f) { files_.post(std::move(f)); }   // tarea de archivos
  // Juegos
  std::string play(const Game& g); // "" si ha arrancado; la interfaz debe apartarse antes
  std::string pendingGame();       // juego que hay que abrir tras reiniciar para tener memoria, una vez
  bool gameClosed();               // devuelve los recursos tras Ev::GameEnded. false: hay que reiniciar
  // Ajustes: guardar y aplicar
  void settingsChanged();
  void profileChanged();
  void wifi(bool on);
  void wifiJoin(const char* ssid, const char* pass);  // se guarda si funciona
  void wifiForget();
  bool startModuleUpdate(int slot, const std::string& path);  // firmware del ESP32-C6
  std::string storeUrl() const;
  // Energia
  void restart();
  void powerOff();                 // cierra todo y duerme: la placa no puede cortar su corriente
  // Lo que la interfaz recoge en cada vuelta
  bool takeEvent(Event& e);        // ya tratado por el sistema; la interfaz decide que ensenar
  void note(int level, std::string text);
  const std::vector<Notice>& notices() const { return notices_; }
  Monitor monitor;
  int clockMinutes() const;        // minutos del dia, -1 si el reloj no esta en hora
  Recovery::Report bootReport;
  bool drivesReady = false;

  Hal& hal;
  Events events;
  Volumes vols;
  Library library;
  Installer installer;
  Saves saves;
  Connect net;
  Store store;
  Downloader downloader;
  Updater updater;
  Screen screen;
  AudioManager audio;
  GameHost host;
  InputManager input;
  Settings settings;
  Profiles profiles;
  Recovery recovery;
  uint32_t frames = 0;             // imagenes de la interfaz; las cuenta ella

 private:
  void handle(Event& e);
  void saveProfiles();
  void closeAll();
  Jobs files_, work_;
  std::deque<Event> out_;
  std::vector<Notice> notices_;
  uint64_t second_ = 0, started_ = 0;
  uint32_t lastFrames_ = 0;
  int batteryAvg_ = 0;
  bool online_ = false, needHub_ = false;
  std::string pending_;
  uint64_t hubAt_ = 0;             // reinicio pendiente para cambiar de modo USB
  std::set<uint32_t> warned_;      // discos de los que ya se ha avisado de la alimentacion
};
extern const char kDefaultStoreUrl[];  // vacio salvo que se configure al compilar
}  // namespace sp
