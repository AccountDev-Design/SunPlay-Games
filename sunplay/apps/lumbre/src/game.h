#pragma once
// LUMBRE: une valle, reparto, guion, sonido e interfaz. No sabe en que maquina esta (ver lb.h).
#include "save.h"
namespace lb {
enum class Screen : uint8_t { Load, Title, NewGame, Episodes, Options, Controls, Sound, Play, Pause, Journal, Read, Dead, Closing, Credits, Test, Error };
enum class Phase : uint8_t { Logic, Geometry, Raster, Overlay, Wait, Count };
struct Perf {                                       // medidor (F3) y control automatico del detalle
  float ms[(int)Phase::Count] = {}, frame = 33, fps = 30, worst = 0, last = 33;
  uint32_t frames = 0, late = 0;
  void add(Phase p, uint32_t us) { float& v = ms[(int)p]; v += ((float)us * 1e-3f - v) * .08f; }
};
struct Row { const char* label; char value[20]; int id; bool on; };
// Lapiz de la interfaz: apunta lo que se sale por los lados, para que las pruebas lo vean
struct Pen : Hud {
  mutable int clipped = 0;
  Pen(uint16_t* p, int ww, int hh) : Hud{p, ww, hh} {}
  void text(int x, int y, const char* s, uint16_t c, int k = 1) const { clipped += x < 0 || x + textLen(s) * 6 * k > w + k + 1; Hud::text(x, y, s, c, k); }
  void textC(int x, int y, const char* s, uint16_t c, int k = 1) const { text(x - textLen(s) * 3 * k, y, s, c, k); }
};
class Game {
 public:
  bool begin();                                     // reserva lo minimo para ensenar la carga
  void update(float dt);
  bool scene() const { return scene_; }             // hay imagen 3D que dibujar en esta vuelta
  void overlay();                                   // textos y menus, sobre la imagen ya dibujada
  bool background();                                // tarea de fondo: sectores y sonido. false: nada pendiente
  void lateInput(void (*fn)(void*), void* arg) { late_ = fn, lateArg_ = arg; }
  void presented(uint64_t now) { input.shown(now); }
  const uint16_t* pixels() const { return sc.color; }
  void tune(float workMs);                          // control automatico del detalle, con lo que ha costado la imagen
  int saveNow();                                    // 1 guardado, 0 nada que guardar, -1 error
  void systemPause() { if (screen == Screen::Play && !script.stage.cine) open(Screen::Pause); audio.silence(); input.releaseAll(); }
  void systemResume() { input.releaseAll(); }
  void driveLost(bool lost) { lost_ = lost; if (!lost) world_.retry(); }
  void open(Screen s);
  void newGame(int level);
  void loadPoint(int episode, int point, bool fresh);   // fresh: borra lo hecho en ese episodio
  bool resume();
  Screen screen = Screen::Load;
  Scene sc;
  Cast cast;
  Script script;
  Audio audio;
  Input input;
  Settings settings;
  Progress prog, atStart;                           // atStart: como se empezo el episodio
  Perf perf;
  bool quit = false, hasSave = false, saveFailed = false;
  const char* error = nullptr;
  float ran = 0;
  int clipped() const { return h_.clipped; }        // textos que se salen de la pantalla: las pruebas exigen cero
  struct Tally { uint32_t n = 0, late = 0; float ms = 0, work = 0, worst = 0; } tally;   // desde el ultimo punto de control
  float gapT = 0;                                   // tiempo esperando sectores

 private:
  friend struct Probe;
  World world_;
  Pen h_{nullptr, kW, kH};
  std::atomic<int> bg_{0};                          // que hace la tarea de fondo: 0 nada, 1 el juego, 2 la prueba de los USB
  Shared<bool> lost_;
  bool scene_ = false, wasControl_ = false, wide_ = false;
  void (*late_)(void*) = nullptr;
  void* lateArg_ = nullptr;
  int loadStep_ = 0, focus_ = 0, top_ = 0, nrow_ = 0, bind_ = -1, page_ = 0, tab_ = 0, sel_ = 0, readId_ = -1, readFrom_ = 0, endTo_ = -1;
  Row rows_[24];
  Screen back_ = Screen::Title;
  float t_ = 0, saveT_ = 0, deadT_ = 0, saveTry_ = 0, goalShow_ = 0, menuT_ = 0, hitShow_ = 0, creditsY_ = 0;
  bool pendingSave_ = false, afterSave_ = false;
  Thing* near_ = nullptr;
  int nearFoeId_ = -1;
  void play(float dt);
  void render3d(float dt);
  void titleScene(float dt);
  void ambience(float dt);
  void menus(float dt);
  void startWorld();
  void commit(const char* where);                   // pide guardar; lo escribe la tarea de fondo
  bool store();                                     // guarda `toSave_` ahora mismo; true si se ha releido bien
  std::atomic<uint8_t> saveReq_{0};                 // 0 nada, 1 pedido, 2 guardado y releido, 3 no se pudo
  Progress toSave_;
  void note();                                      // apunta en medicion.csv como ha ido el tramo
  char* csv_ = nullptr;
  uint32_t csvN_ = 0;
  static constexpr uint32_t kCsv = 8192;
  void add(int id, const char* label, const char* value = "", bool on = true);
  bool list(const Menu& m, int x, int y, int w, int h);   // navega; true si se activa la fila focus_
  void choose(int id, int dir);
  // Dibujo
  void drawMenu(const char* title);
  void drawPlay();
  void drawJournal();
  void drawRead();
  void drawBoard();
  void drawCredits();
  void drawMeter();
  void fade(float k, bool white = false);
  void wrap(const char* s, int x, int y, int w, uint16_t color, int maxLines = 99, int from = 0, bool center = false, bool shadow = true);
  int lines(const char* s, int w) const;
  void label(int x, int y, const char* s, uint16_t c, bool center = false);
};
}  // namespace lb
