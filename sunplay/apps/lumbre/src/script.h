#pragma once
// Guion: maquina de ordenes con varios hilos. Cada episodio es un bloque de campana.bin (lo compila herramientas/guion.py).
// Saltar una escena es ejecutar el resto de sus ordenes sin esperas: el mundo acaba igual que si se hubiera visto entera.
#include "actors.h"
#include "audio.h"
namespace lb {
enum class Op : uint32_t {
#define X(n, s) n,
#include "ops.h"
#undef X
  Count
};
constexpr int kFlags = 256, kVars = 16, kEpisodes = 6, kNames = 24, kDocs = 32;
struct Progress {                                   // lo que se guarda en cada punto de control
  uint32_t version = 1;
  uint8_t episode = 0, point = 0, unlocked = 1, finished = 0;
  uint32_t flags[kFlags / 32] = {};
  int16_t vars[kVars] = {};
  uint32_t names = 0, docs = 0, items = 0;          // coleccionables, de toda la campana
  float battery = 100, calm = 100;
  int16_t spares = 1, flares = 0, called = 0, deaths = 0;
  uint8_t torch = 0, canName = 0, level = 1, pad = 0;
  uint32_t seconds = 0, saves = 0;
  char where[40] = "";
  bool flag(int i) const { return i >= 0 && i < kFlags && (flags[i >> 5] >> (i & 31) & 1); }
  void set(int i, bool on) { if (i < 0 || i >= kFlags) return; if (on) flags[i >> 5] |= 1u << (i & 31); else flags[i >> 5] &= ~(1u << (i & 31)); }
};
// ---- campana.bin ----
struct CampHead { uint32_t magic, version, episodes, crc; struct { uint32_t ofs, packed, size, crc; } ep[kEpisodes + 1]; };   // el ultimo: textos comunes (documentos, nombres, titulos)
struct EpHead { uint32_t magic, ncode, nscene, nroutine, nstop, npoint, oCode, oScene, oRoutine, oStop, oPoint, oText, ntext; };
struct EpScene { uint32_t name, pc; };
struct EpRoutine { uint32_t name, first, count; };
struct EpStop { uint32_t place; uint32_t gest; float secs; };
struct EpPoint { uint32_t id, pc, text; };
struct BookHead { uint32_t magic, ndoc, nname, nep, oDoc, oName, oEp, oText; };
struct BookDoc { uint32_t title, text, episode; };
struct BookEp { uint32_t title, sub; };

struct Thing { bool on = false, used = false; uint32_t name = 0, scene = 0; Prop prop = Prop::Count; V3 p; const char* prompt = nullptr; uint8_t kind = 0; int16_t value = 0, flag = -1; float yaw = 0; int8_t person = -1; };   // kind: 0 del guion, 1 pilas, 2 bengalas, 3 documento, 4 nombre, 5 persona
struct Zone { bool on = false, once = true; uint32_t name = 0, scene = 0; V3 p; float r = 1; };
struct Thread { bool on = false, cine = false; uint32_t pc = 0, scene = 0, back[4] = {}; int8_t depth = 0; float wait = 0; uint32_t need = 0; };
struct ShotPlan {                                   // plano en curso
  Op op = Op::Count;
  uint32_t a = 0, b = 0, c = 0;                     // objetivos o sitios
  float ha = 0, hb = 0, hc = 0, x[9] = {}, t = 0;
  uint32_t d = 0; float hd = 0;
};
struct Board { bool on = false, sw[6] = {}; float load[6] = {}, want = 0, shake = 0; int flag = -1, pick = 0; };   // cuadro electrico
// Lo que el guion ensena en pantalla; lo dibuja la interfaz
struct Stage {
  bool cine = false, skippable = false, control = true, loading = false;
  float bars = 0, fade = 0, fadeTo = 0, fadeRate = 1, white = 0, whiteTo = 0, cineT = 0, skipHint = 0;
  const char *title = nullptr, *sub = nullptr, *sign = nullptr, *hint = nullptr, *goal = nullptr, *line = nullptr;
  float titleT = 0, signT = 0, signMax = 4, hintT = 0, goalT = 99, lineT = 0, lineMax = 1;
  int speaker = -1;                                 // Who, o -1 si es un pensamiento
  bool goalDone = false;
  V3 goalAt; bool hasGoalAt = false;
  int savePoint = -1; const char* saveText = nullptr;   // punto de control pedido
  int nextEpisode = -1;                             // fin del episodio
  bool credits = false;
  int readDoc = -1;                                 // documento que hay que abrir
  int gotName = -1; float gotNameT = 0;
  int ambience = 0; float ambienceVol = 0;
  float ambNow = 0; int ambCur = 0;
  Board board;
};
class Script {
 public:
  void link(Cast* c, Scene* s, Audio* a, Progress* p) { cast = c, sc = s, snd = a, prog = p; }
  const char* openBook();                           // textos comunes
  const char* load(int episode);                    // lee el episodio
  void reset();                                     // hilos, cosas y pantalla a cero (el mundo lo reinicia el juego)
  void startEpisode();                              // desde el principio
  bool startPoint(int id);                          // desde un punto de control
  void step(float dt);
  void skip();                                      // saltar la escena en curso
  bool canSkip() const { return stage.cine && stage.skippable; }
  bool camera(Shot& s, float dt);                   // false: la lleva el juego
  Thing* reachable(V3 p, float yaw) const;          // lo que se puede usar ahora
  void use(Thing& t);
  void boardInput(const Menu& m);
  bool run(uint32_t scene) { return spawn(scene) != nullptr; }
  Stage stage;
  Thing thing[48];
  Zone zone[24];
  const char* docTitle(int i) const { return i < docs ? text(book_ + bh_->oText, doc_[i].title) : ""; }
  const char* docText(int i) const { return i < docs ? text(book_ + bh_->oText, doc_[i].text) : ""; }
  int docEpisode(int i) const { return i < docs ? (int)doc_[i].episode : 0; }
  const char* nameText(int i) const { return i < names ? text(book_ + bh_->oText, ((const uint32_t*)(book_ + bh_->oName))[i]) : ""; }
  const char* epTitle(int i) const { return text(book_ + bh_->oText, ((const BookEp*)(book_ + bh_->oEp))[i].title); }
  const char* epSub(int i) const { return text(book_ + bh_->oText, ((const BookEp*)(book_ + bh_->oEp))[i].sub); }
  int points() const { return ep_ ? (int)eh_->npoint : 0; }
  int docs = 0, names = 0, episode = -1;
  uint32_t errors = 0;                              // nombres que no existen: las pruebas exigen cero
  Cast* cast = nullptr;
  Scene* sc = nullptr;
  Audio* snd = nullptr;
  Progress* prog = nullptr;

 private:
  static const char* text(const uint8_t* base, uint32_t o) { return (const char*)base + o; }
  const char* str(uint32_t o) const { return o == 0xFFFFFFFF ? nullptr : (const char*)ep_ + eh_->oText + o; }
  Thread* spawn(uint32_t scene);
  uint32_t find(uint32_t scene) const;
  bool exec(Thread& t, bool fast);                  // una orden; false: el hilo espera
  void collect(int name);
  bool target(uint32_t h, float height, V3& out, float* yaw = nullptr) const;
  bool place(uint32_t h, float height, V3& p, float& yaw);
  Thing* addThing();
  void endCine();
  uint8_t *book_ = nullptr, *ep_ = nullptr;
  const BookHead* bh_ = nullptr;
  const BookDoc* doc_ = nullptr;
  const EpHead* eh_ = nullptr;
  const uint32_t* code_ = nullptr;
  Thread th_[14];
  ShotPlan shot_;
  V3 lastEye_, lastAt_;
  float handheld_ = 0, shotYaw_ = 99;
  int waveAt_ = 0;
};
}  // namespace lb
