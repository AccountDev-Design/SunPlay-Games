#pragma once
// La aplicacion: arranque, cinematicas, menus, partida, guardado y sonido.
//
// Cada imagen, la plataforma hace:
//   game.update(dt, mandos);
//   if (game.scene()) { gfx.endScene(); geometria y relleno en los dos nucleos }
//   game.overlay(dt);          // iconos, menus, minimapa
//   amplia si hace falta (Renderer::ola) y presenta game.r.salida(), de outW() x outH()
// Aparte, una tarea llama sin parar a game.io() y otra a game.audio.mix().
//
// Durante la partida no hay rotulos ni avisos: lo que pasa se ve, se oye o lo dice alguien. Las acciones posibles son iconos en el
// borde derecho, y las explicaciones estan en Ayuda.
#include "game/audio/audio.h"
#include "game/controls.h"
#include "game/gameplay/missions.h"
#include "game/hvde/impact_audio.h"
#include "game/intro/scene.h"
#include "game/opt/banco.h"
#include "game/storage/save.h"
#include "game/ui/ui.h"
namespace gp4 {
enum class Screen : uint8_t { Boot, Intro, Main, Play, Scene, Pause, Slots, Settings, Keys, Map, Phone, Shop, Store, Help, Gallery, Viewer, Photo, Credits, Confirm, Lost, Fatal, Bench, Count };
enum : int { ACT_NEW = 1, ACT_MENU = 2, ACT_ABORT = 3, ACT_EXIT = 4, ACT_RESET = 5, ACT_SAVE0 = 10, ACT_LOAD0 = 30, ACT_DELPHOTO = 50 };
class Game {
 public:
  bool begin(Platform* p);                       // memoria del motor y pantalla: antes de nada
  void update(float dt, const Input& in) { avanza(dt, in), dibuja(); }
  void avanza(float dt, const Input& in);        // la partida y los menus
  void dibuja();                                 // el mundo, si se esta jugando. En los menus ya lo ha hecho avanza()
  void indicadores(float dt);                    // overlay() de la imagen anterior, entre las dos
  bool scene() const { return scene_; }          // hay una escena 3D preparada en esta imagen
  bool calm() const { return screen == Screen::Play && loaded_ && scene_; }   // los indicadores solo miran: mientras, el otro nucleo puede hacer back()
  // La vida de la calle, mientras se pintan los indicadores: dos bloques, y cada nucleo coge el siguiente en cuanto queda libre
  void back() {
    for (int k; (k = reparto_.fetch_add(1)) < 2;) { s->fondo(k); if (hechos_.fetch_add(1) == 1) s->fondo(2); }
  }
  void luz() { s->luz(), back(); }                 // de quien pinta los indicadores, al acabar
  void overlay(float dt);
  uint16_t* pixels() const { return r.gfx->pixels(); }
  Gfx* gfx() const { return r.gfx; }
  bool io();                                     // tarea de almacenamiento: true si hizo algo
  uint32_t budget() const { return cfg.pace ? 50000 : 33333; }

  Platform* plat = nullptr;
  Renderer r;
  Session* s = nullptr;                          // memoria grande
  Missions* mis = nullptr;
  Storage* queue = nullptr;                      // memoria interna: operaciones atomicas
  Audio audio;
  ImpactAudio golpes;                            // sonido de los accidentes
  Settings cfg;
  SaveSystem saves;
  PerfMonitor perf;
  LodManager lod;
  Ui ui;
  Art art;
  Screen screen = Screen::Boot;
  const char* error = nullptr;
  float played = 0;
  bool playing = false;                          // hay una partida empezada
  bool instant = false;                          // pruebas: sin presentacion ni esperas
  ScenePlayer film;
  // Para las pruebas y el arranque directo
  void newGame();
  bool loadSlot(int k);
  bool saveSlot(int k, bool quiet);
  void capture(SaveData& d) const;
  void restore(const SaveData& d);
  void toMenu();
  bool openShop(int poi, bool car);
  bool ready() const { return loaded_; }
  void applySettings();
  void bench();                                  // banco de pruebas de conduccion: solo desde el menu, sin partida abierta
  Pasada* pasada = nullptr;                      // memoria grande
  uint32_t scenesSeen = 0;

 private:
  friend struct GameTest;
  // Navegacion: go() cambia de pantalla; open() ademas recuerda la actual y close() vuelve a ella.
  void go(Screen n) {
    screen = n, t_ = 0, page_ = 0, note_ = nullptr;
    if (n == Screen::Play || n == Screen::Main || n == Screen::Pause) depth_ = 0;
  }
  void open(Screen n) {
    if (depth_ < 6) back_[depth_] = screen, backPage_[depth_] = page_, backSel_[depth_++] = ui.selected();
    const int d = depth_;
    go(n);
    depth_ = d;
  }
  void close();
  void note(const char* t) { note_ = t, noteT_ = 3; }  // linea al pie de los menus, nunca durante la partida
  void play(float dt, const Input& in);
  void sounds(float dt);
  void crimeSounds(V3 ear);
  void voices(float dt);
  void sitios(const Step* q, int soon, int most);
  int ultima_ = -1, turno_ = 0;                  // la ultima mision de la historia, por si se repite
  void autosave();
  void saveSettings();
  bool finishLoading();
  static void doLoad(void* g);
  static void doArt(void* g);
  static void doPhoto(void* g);
  static void doList(void* g);
  static void doView(void* g);
  static void doErase(void* g);
  static void doBench(void* g);
  void setQuality();
  char neighbour_[56] = "";              // con quien se habla: para el subtitulo
  float speechTime(const char* text, int voice) const;
  // Pantallas
  void scrBoot(), scrMain(), scrPause(), scrSlots(), scrSettings(), scrKeys(), scrMap(), scrPhone(), scrShop(), scrStore(), scrHelp(), scrGallery(), scrViewer(), scrPhoto(), scrCredits(), scrConfirm(), scrLost(), scrFatal(), scrBench();
  void pageGame(float x, float y, float w);
  void hud(float dt);
  void actions(float dt);
  void subtitles();
  void letreroTren();
  void sonidosTren(float dt, float muffle);
  bool cinema() const;                           // la camara manda: sin indicadores
  bool mapBox(float& x, float& y, float& w, float& h) const;   // donde va el minimapa; false: no se ve
  void minimap(float x, float y, float w, float h, float dt);
  void mapIcon(float x, float y, Icon i, uint16_t c, float size = 1) const;
  void perfPanel();
  void smoothEdges();
  void prompts(const Input& in);
  void usePlace(int use, bool now = false);
  void ask(const char* q, const char* yes, int action);
  void answer(int action);
  void chat(int ped);
  void bust();
  void photoMode(float dt, const Input& in);
  void filter(uint16_t* px, int n) const;
  static int percent(const SaveData& d);
  void carsPage(int fee, bool sell);
  bool bringCar(int k, int fee);
  void storeCar(int car);
  void leaveShop();
  bool useItem(Item k);
  bool swapAllowed() const;
  const char* clock(char (&b)[16]) const;
  Icon poiIcon(const char* type, uint16_t* c = nullptr) const;

  Hud h_{};
  Input in_;
  bool scene_ = false, cfgDirty_ = false;
  float t_ = 0, time_ = 0;
  Screen back_[6] = {};
  int backSel_[6] = {}, backPage_[6] = {};
  int depth_ = 0, page_ = 0, restoreSel_ = -1;
  int trenDe_ = 0;                               // estacion en la que esta al abrir la lista de la Linea 1
  struct Megafono { char t[112]; V3 at; bool cerca; float edad; } mega_[5];   // lo que le queda por decir a la megafonia, en orden
  int nmega_ = 0, megaVoz_ = -1;
  float junta_ = 0;                              // metros de via desde la ultima junta
  const char* note_ = nullptr;
  const uint16_t* portada_ = nullptr;            // la portada, mientras carga: de prestado, como los logotipos
  float noteT_ = 0;
  // carga
  uint8_t *common_ = nullptr, *artMem_ = nullptr;
  WorldData* world_ = nullptr;
  Assets* assets_ = nullptr;
  std::atomic<int> loadStep_{0}, loadPct_{0};    // 0 nada, 1 leyendo, 2 leido, 3 fallo
  bool toca_ = false;                            // avanza() ha dejado un mundo por dibujar
  std::atomic<int> reparto_{2}, hechos_{0};   // bloques de back() ya repartidos y ya hechos en esta imagen
  std::atomic<bool> artOk_{false}, artBusy_{false};   // la letra de la resolucion activa esta lista; se esta leyendo otra
  std::atomic<int> artSet_{-1};                  // de que resolucion es la que hay
  int artWant_ = 0;
  float artRetry_ = 0;
  const char* loadError_ = nullptr;
  bool loaded_ = false;
  std::atomic<bool> ioOn_{false};                // la tarea puede cargar sectores, voces y musica
  MenuView menuView_;
  // partida
  Prompt prompt_;
  float autoT_ = 0, engineT_ = 0, copStep_ = 0, hudT_ = 0, moneyT_ = 0, hurtT_ = 0, saveT_ = 0, remindT_ = 0, swapT_ = 0;
  int moneyWas_ = 0, lastZone_ = -1, saveMode_ = 0;  // 0 cargar, 1 guardar
  float zoneT_ = 0, zoneShow_ = 0;                // distrito en que se esta (lastZone_) y lo que queda de ensenar su nombre
  const char* objWas_ = nullptr;
  float useWait_ = 0;                       // el gesto antes de abrir el armario, la mochila o el tablero
  int useNow_ = 0;
  bool wasSaving_ = false, failedWas_ = false, tvOn_ = false;
  Track radio_ = Track::Radio1;
  bool radioOn_ = true;
  int shop_ = -1, preview_ = -1, bindKey_ = -1, storeClass_ = 0, storeAt_ = 0, shopPage_ = 0;
  bool shopCar_ = false;
  float mapX_ = 5000, mapZ_ = 11500, mapZoom_ = 1, mapFull_ = 0;
  bool mapPick_ = false;                         // el mapa elige destino del taxi
  SaveData::Pin pin_[8];
  int pinNow_ = -1;                              // marcador al que guia el GPS
  char ask_[160] = "", askYes_[24] = "";
  int askAct_ = 0;
  int sceneNext_ = 0;                            // que hacer al acabar la cinematica: 0 seguir la mision, 1 menu, 2 galeria
  int filmWas_ = -1;
  Bus tvBus_ = Bus::Ambient;
  int lostStep_ = 0;
  Screen lostBack_ = Screen::Main;
  float crowd_ = 1, press_ = 1;                              // recorta el detalle cuando la escena se acerca al tope de triangulos
  float creditsY_ = 0;
  bool credEnd_ = false, credVistos_ = false;
  // foto
  struct { V3 p; float yaw = 0, pitch = 0, fov = 50; int filter = 0; bool ui = true; } cam_;
  uint16_t* shot_ = nullptr;                     // copia de la imagen que se guarda o se mira
  int shotW_ = 0, shotH_ = 0, shotN_ = 0, photos_ = 0;
  uint8_t photoId_[40] = {};
  int helpAt_ = -1, helpPage_ = 0;               // tema y pagina de la Ayuda
  int benchSel_ = 0;                             // fila de Configuracion desde la que se lanzo
  void benchBack();
  std::atomic<int> benchState_{0};               // 1 guardando el informe, 2 guardado, 3 fallo
  std::atomic<bool> shotFull_{false};            // no queda sitio para otra sin quitarselo a las partidas
  std::atomic<int> photoState_{0};               // 1 guardando, 2 guardada, 3 fallo; 4 leyendo, 5 leida, 6 no se puede leer; 7 listando, 8 lista
  float flashT_ = 0;
  bool wantShot_ = false;
};
}  // namespace gp4
