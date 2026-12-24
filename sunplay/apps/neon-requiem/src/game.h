#pragma once
// El juego completo: carga, menus, partida, camara, HUD, tienda, guardado y cinematicas. La plataforma solo
// mete eventos en `input`, llama a update(), reparte geometry() y raster() entre nucleos y llama a overlay().
#include "audio.h"
#include "missions.h"
#include "profile.h"
namespace nr {
enum class Screen : uint8_t { Load, Error, Intro, Main, Mode, Mission, Setup, Armory, PickGun, Shop, Operators, Settings, Controls, Test, Bench, Credits, Play, Pause, Bag, Map, Results, Ending };
enum class Phase : uint8_t { Logic, Prepare, Geometry, Raster, Overlay, Wait, Count };
struct Perf {
  float ms[(int)Phase::Count] = {}, frame = 33, fps = 30, worst = 0;
  uint32_t frames = 0, late = 0;
  float last = 33;                // duracion de la ultima imagen, en ms
  float now = 0, recent = 0;      // trabajo de la imagen en curso, y el mayor de las ultimas (se olvida en medio segundo)
  void add(Phase p, uint32_t us) {
    const float v = (float)us * 1e-3f;
    ms[(int)p] += (v - ms[(int)p]) * .08f;
    if (p == Phase::Logic) now = 0;
    if (p < Phase::Wait) now += v;
    if (p == Phase::Overlay) recent = now > recent ? now : recent + (now - recent) * .06f;
  }
  float busy() const { return ms[0] + ms[1] + ms[2] + ms[3] + ms[4]; }
};
struct Shot2Text { const char *a, *b; float sec; };
struct Row { char text[48], value[24]; uint16_t color; bool off; };
class Game {
 public:
  // Reserva lo minimo y ensena la pantalla de carga. Todo lo demas, en update()
  bool begin();
  void update(float dt);          // una imagen de logica; deja la escena lista para geometry()/raster()
  void later() { world.rest(); }  // la IA de esta imagen: se puede hacer mientras el otro nucleo dibuja
  bool scene() const { return scene_; }
  void overlay();                 // HUD y menus sobre la imagen
  uint16_t* pixels() { return px_; }
  void presented(uint64_t now) { input.shown(now); }
  bool background() { return ready_ && scene3d.build(); }   // tarea de fondo
  void lateInput(void (*pump)(void*), void* arg) { pump_ = pump, pumpArg_ = arg; }  // relee el raton justo antes de fijar la camara
  // Del sistema
  void systemPause();
  int saveNow();                  // 1 guardado, 0 nada que guardar, -1 error
  bool quit = false;
  Input input;
  Scene scene3d;
  World world;
  Audio audio;
  City map;
  Profile profile;
  Settings settings;
  Perf perf;
  Screen screen = Screen::Load;
  const char* error = nullptr;
  void open(Screen s);
  void startMatch(const Rules& r);
  bool continueMatch();
  uint32_t ran = 0;               // imagenes desde el arranque

 private:
  friend struct Probe;            // simulador y pruebas
  void load();
  void play(float dt);
  void camera(float dt);
  void cinema(float dt);
  Shot2Text cineText() const;
  void sounds(float dt);
  void hud();
  void miniMap(int x, int y, int r);
  void bigMap(int x, int y, int s);
  void meter();
  void rain();
  void crosshair();
  void menus();
  int list(int x, int y, int w, int rows, int step = 11);   // dibuja filas_; devuelve la elegida o -1
  Row& row(const char* text, const char* value = "", uint16_t color = 0, bool off = false);
  void title(const char* t, const char* sub = "");
  void panel(int x, int y, int w, int h, uint16_t edge);
  void footer(const char* t);
  void wrapText(int x, int y, int w, const char* t, uint16_t c, int step = 9);
  void bar(int x, int y, int w, int h, float k, uint16_t c);
  void icon(Gun g, int x, int y, uint16_t c);
  void gunStats(Gun g, int x, int y);
  void finishMatch();
  void backdrop(float dt);
  void logPerf();
  void bench(float dt);
  void benchTable();
  static int kBenchCount(int k) { static const int N[6] = {50, 100, 200, 400, 700, 900}; return N[k % 6]; }
  bool writeCsv();
  // Medicion en la consola: la misma vuelta por el centro con mas y mas NPC
  struct BenchRow { int npcs, active; float fps, busy, worst, ai, logic, late; uint32_t fastMin, bigFree; } bench_[6]{};
  int benchAt_ = 0;
  float benchT_ = 0, benchWorst_ = 0, benchSum_[3] = {};
  uint32_t benchF0_ = 0, benchL0_ = 0;
  uint64_t benchT0_ = 0;
  char* csv_ = nullptr;           // registro de la partida: se escribe al terminar, nunca jugando
  uint32_t ncsv_ = 0;
  uint16_t* px_ = nullptr;
  Hud h_{};
  bool ready_ = false, scene_ = false;
  int stage_ = 0;
  Menu m_{};
  Row rows_[26];
  char lines_[2][26][40];          // lista de la mochila
  int nrow_ = 0, focus_ = 0, scroll_ = 0, delta_ = 0, focusOf_[24] = {};
  // Camara
  float yaw_ = 0, pitch_ = -.08f, zoom_ = 0, side_ = 1, shake_ = 0, recoil_ = 0, dist_ = 2.6f, orbit_ = 0, orbitT_ = 0;
  Camera cam_;
  V3 dir_{0, 0, 1};
  // Eleccion de partida
  Rules pick_;
  int slot_ = 0, tab_ = 0, sel_ = 0, wait_ = -1;   // wait_: accion que espera una tecla
  float t_ = 0, shot_ = 0, toast_ = 0, music_ = 0, logT_ = 0;
  char toastText_[64] = "";
  bool saved_ = false, hasMatch_ = false, wasPlaying_ = false;
  uint8_t* small_ = nullptr;      // mapa de 512 x 512, un byte por punto
  uint8_t* snap_ = nullptr;
  uint32_t snapRoom_ = 0;
  void (*pump_)(void*) = nullptr;
  void* pumpArg_ = nullptr;
  void toast(const char* f, ...) __attribute__((format(printf, 2, 3)));
  void saveAll() { profile.save(), settings.save(); }
  void applySettings();
  float lastHp_ = 100, zoneBeep_ = 0;
};
}  // namespace nr
