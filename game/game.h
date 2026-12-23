#pragma once
// La aplicacion: launcher, carga, introduccion, menus, partida, guardado y sonido.
//
// Cada frame, la plataforma hace:
//   game.update(dt, mandos);
//   if (game.scene()) { gfx.endScene(); geometria y relleno en los dos nucleos }
//   game.overlay(dt);          // textos, menus, minimapa
//   presenta game.pixels()
// Aparte, una tarea llama sin parar a game.io() y otra a game.audio.mix().
#include "game/audio/audio.h"
#include "game/controls.h"
#include "game/gameplay/missions.h"
#include "game/intro/director.h"
#include "game/opt/bench.h"
#include "game/opt/perf.h"
#include "game/storage/content.h"
#include "game/storage/save.h"
#include "game/ui/ui.h"
namespace gp4 {
enum class Screen : uint8_t {
  Launcher, Install, Loading, Intro, Main, Play, Pause, Slots, Options, Graphics, Keys, Credits, Map, Shop, Phone, Confirm, Lost, Stats, Fatal, Board, Bench, Busted
};
// Lo que se confirma en la pantalla de preguntas.
enum : int { ACT_NEW = 1, ACT_MENU = 2, ACT_INSTALL = 3, ACT_SAVE0 = 10, ACT_LAUNCHER = 20, ACT_ABORT = 21, ACT_USBMODE = 22, ACT_LOAD0 = 30 };
class Game {
 public:
  bool begin(Platform* p);                       // memoria del motor y pantalla: antes de nada
  void update(float dt, const Input& in);
  bool scene() const { return scene_; }          // hay una escena 3D preparada en este frame
  void overlay(float dt);
  uint16_t* pixels() const { return r.gfx->pixels(); }
  Gfx* gfx() const { return r.gfx; }
  bool io();                                     // tarea de almacenamiento: true si hizo algo
  int trafficLimit() const;

  Platform* plat = nullptr;
  Renderer r;
  Session* s = nullptr;                          // memoria grande
  Missions* mis = nullptr;
  Storage* queue = nullptr;                      // memoria interna: operaciones atomicas
  Audio audio;
  Settings cfg;
  Content content;
  SaveSystem saves;
  PerfMonitor perf;
  LodManager lod;
  Ui ui;
  Screen screen = Screen::Launcher;
  const char* error = nullptr;
  float played = 0;
  bool playing = false;                          // hay una partida empezada
  // Para las pruebas y el arranque directo
  void newGame();
  bool loadSlot(int k);
  bool saveSlot(int k, bool quiet);
  void capture(SaveData& d) const;
  void restore(const SaveData& d);
  void toMenu();
  void toast(const char* t, uint16_t c = 0xFFFF);
  bool openShop(int poi, bool car);
  float usbSwitch() const { return usbT2_; }     // cuenta atras del cambio de modo USB

 private:
  friend struct GameTest;
  friend class Remote;
  // Navegacion: go() cambia de pantalla; open() ademas recuerda la actual y close() vuelve a ella.
  void go(Screen n) {
    screen = n, t_ = 0, page_ = 0;
    if (n == Screen::Play || n == Screen::Main || n == Screen::Launcher || n == Screen::Pause) depth_ = 0;
  }
  void open(Screen n) {
    if (depth_ < 6) back_[depth_++] = screen;
    const int d = depth_;
    go(n);
    depth_ = d;
  }
  void close() { go(depth_ ? back_[--depth_] : playing ? Screen::Play : loaded_ ? Screen::Main : Screen::Launcher); }
  void play(float dt, const Input& in);
  void sounds(float dt);
  void autosave(const char* why);
  void usbMode(float dt);
  void applySettings();
  void saveSettings();
  void startLoading();
  bool finishLoading();
  static void doLoad(void* g);
  static void doCheck(void* g);
  static void doDeep(void* g);
  static void doInstall(void* g);
  static void doFind(void* g);
  static void doSpeed(void* g);
  static void doReport(void* g);
  bool needText();
  void startBench();
  void benchFrame(float dt);
  // Pantallas
  void scrLauncher(), scrInstall(), scrLoading(), scrMain(), scrPause(), scrSlots(), scrOptions(), scrGraphics(), scrKeys(), scrCredits(), scrMap(), scrShop(), scrPhone(), scrConfirm(),
      scrLost(), scrStats(), scrFatal(), scrBoard(), scrBench(), scrBusted();
  void bust();                                   // termina la detencion: comisaria y resultado
  void crimeHud(int& right);
  void crimeSounds(V3 ear);
  void hud(float dt);
  void minimap(int x, int y, int w, int h, float dt);
  void mapIcon(int x, int y, int kind) const;
  void perfPanel();
  void prompts(const Input& in);
  void ask(const char* q, const char* yes, int action);
  void answer(int action);
  void talk(int ped);
  static int percent(const SaveData& d);
  void carsPage(int fee, bool sell);
  bool bringCar(int k, int fee);
  void storeCar(int car);
  void leaveShop();
  void useItem(Item k);
  const char* clock(char (&b)[16]) const;

  Hud h_{};
  Input in_;
  bool scene_ = false, cfgDirty_ = false;
  float t_ = 0, time_ = 0;
  Screen back_[6] = {};
  int depth_ = 0, page_ = 0;
  // launcher
  int src_ = -1;                                 // origen del paquete encontrado
  std::atomic<int> found_{-2};                   // -2 buscando, -1 nada, 0.. origen
  bool usbHere_ = false, checked_ = false, replay_ = false;
  float usbT_ = 0, usbT2_ = 0;
  bool usbAsked_ = false;
  uint64_t spTotal_ = 0, spFree_ = 0;
  // carga
  uint8_t* common_ = nullptr;
  uint32_t commonSize_ = 0, commonCap_ = 0;
  WorldData* world_ = nullptr;
  Assets* assets_ = nullptr;
  std::atomic<int> loadStep_{0};                 // 0 nada, 1 leyendo, 2 leido, 3 fallo
  const char* loadError_ = nullptr;
  bool loaded_ = false;
  std::atomic<bool> ioOn_{false};                // la tarea puede cargar sectores y musica
  // intro y menu
  Intro intro_;
  Director menuCam_;
  // partida
  Prompt prompt_;
  float autoT_ = 0, toastT_ = 0, streetT_ = 0, speakT_ = 0, engineT_ = 0;
  char toast_[80] = "", street_[40] = "";
  uint16_t toastC_ = 0xFFFF;
  int lastZone_ = -1, saveMode_ = 0;             // 0 cargar, 1 guardar
  bool ranLoad_ = false, wasSaving_ = false;
  const char *say_ = nullptr, *sayWho_ = nullptr;
  float sayT_ = 0;
  Track radio_ = Track::Radio1;
  bool radioOn_ = true;
  int shop_ = -1, preview_ = -1, bindKey_ = -1;
  bool shopCar_ = false;
  float mapX_ = 1000, mapZ_ = 500, mapZoom_ = 1.f;
  bool mapPick_ = false;                         // el mapa elige destino del taxi
  bool cineMode_ = false;
  char ask_[160] = "", askYes_[24] = "";
  int askAct_ = 0;
  Screen askBack_ = Screen::Main;
  float photo_ = 0;
  struct {                                       // lo que ensena la pantalla de detencion
    int16_t crimes = 0, stars = 0;
    uint8_t gear = 0;
  } bust_;
  float copStep_ = 0;
  int lostStep_ = 0;                             // 0 sin unidad, 1 comprobando, 2 no es la misma, 3 danada
  bool lostIntro_ = false, readErr_ = false;     // readErr_: la unidad sigue ahi, pero algo no se puede leer
  // prueba de la placa y medicion
  Benchmark bench_;
  bool wantBench_ = false;
  char* text_ = nullptr;                         // informe pendiente de guardar
  int textLen_ = 0;
  std::atomic<float> seekMs_{0}, seekMax_{0};
  std::atomic<int> speed_{0}, reportState_{0};   // KB/s (-1 midiendo, -2 fallo); 1 guardando, 2 guardado, 3 fallo
  uint8_t lastKey_ = 0;
  int wheel_ = 0;
  float mouseX_ = 0, mouseY_ = 0, touchX_ = -1, touchY_ = -1, lookT_ = 0;
  char diag_[640] = "";
  uint32_t manCrc_ = 0;                          // contenido con el que se cargo el juego
  bool failedWas_ = false;
};
}  // namespace gp4
