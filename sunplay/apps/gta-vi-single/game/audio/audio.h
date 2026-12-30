#pragma once
// Mezclador de 16 canales a 22 050 Hz, mono. Los efectos viven en memoria y la musica se lee
// a trozos desde la USB. mix() lo llama la tarea de audio; el resto, el hilo del juego.
#include <atomic>
#include "game/audio/voces.h"
#include "gp4/math.h"
namespace gp4 {
constexpr int kAudioRate = 22050;
enum class Sfx : uint8_t {  // el orden es el de audio.gp4 (tools/audio/make_audio.py)
  EngineCar, EngineHeavy, EngineMoto, Skid, Wind, Rain, City, Sea, Night, Siren,          // en bucle
  Horn, HornBig, Crash, Bump, Step, StepSoft, Jump, CarDoor, Door, Thunder, Splash, Move, Ok, Back, Cash, Beep, Win, Fail, Photo, Voice0, Voice1, Voice2, Voice3, Gear,
  Punch, Hit, Block, Pulse, PulseHit, Cuffs, Whistle, Radio, Gasp0, Gasp1, Angry, Alarm, Yelp, Pickup, StarUp, StarDown,  // Alarm y Yelp, en bucle
  // Accidentes (herramientas/impactos.py): tres variantes de cada uno, seguidas; los elige game/hvde/impact_audio. Scrape, en bucle
  ImpMetal, ImpBody = ImpMetal + 3, ImpGlass = ImpBody + 3, ImpConcrete = ImpGlass + 3, ImpAsphalt = ImpConcrete + 3, ImpVehicle = ImpAsphalt + 3, ImpRollover = ImpVehicle + 3, ImpLanding = ImpRollover + 3,
  ImpDebris = ImpLanding + 3, Scrape = ImpDebris + 3,
  // Policia (herramientas/impactos.py): palas y turbina del helicoptero y sirena de dos tonos, en bucle; roce de la cuerda, pistola que sale de la funda
  Rotor, Turbina, SirenaAlta, Cuerda, Funda,
  Count
};
enum class Track : uint8_t { None, Intro, Menu, Radio1, Radio2, Radio3, Tension, Chase1, Chase2, Count };
extern const char* const kTrackName[(int)Track::Count];
enum class Bus : uint8_t { Sfx, Voice, Ambient, Ui, Car, Weather, Count };  // cada uno con su volumen en Ajustes; musica y general van aparte
Bus busOf(Sfx s);
// Frases grabadas (voces.bin): se buscan por su texto y por la voz que las dice. Cada una trae las posturas de la boca.
struct VoiceEntry {
  uint32_t key, ofs, bytes;     // en `ofs`: `nvis` posturas (una cada 40 ms) y despues el sonido
  uint16_t ms, nvis;
};
constexpr int kVoiceRate = 16000;
uint32_t voiceKey(const char* text, int voice);
struct AudioHeader {
  uint32_t magic, version, nsfx, ntrack, sfxBytes, pad[3];
};
struct AudioEntry {  // fmt: 0 PCM de 16 bits, 1 ADPCM de 4 bits (cabecera de 4 bytes: valor e indice)
  uint32_t ofs, bytes, samples;
  uint16_t fmt, loop;
};
class Audio {
 public:
  static constexpr int kChannels = 16;
  static constexpr uint32_t kHeadBytes = sizeof(AudioHeader) + sizeof(AudioEntry) * ((size_t)Sfx::Count + (size_t)Track::Count);
  bool begin();                                       // reserva los tampones
  const char* open(FileSystem* fs, const char* path); // en la tarea de almacenamiento: lee los efectos
  bool ready() const { return ready_.load(std::memory_order_acquire); }
  void volumes(int master, int music, const uint8_t bus[(int)Bus::Count]);  // 0..10
  // Voces: cinco a la vez. Devuelve el hueco, -1 si no hay grabacion o esta demasiado lejos, o -2 si no hay sitio.
  static constexpr int kVoices = 5, kLong = 2;   // kLong: las primeras tienen sitio para una frase larga de la historia
  int say(const Pista& p, V3 at, bool close, float pitch = 1, bool radio = false, int prio = 0, float range = 34, float gain = 1);
  Pista track(const char* text, int voice) const;   // la grabacion de una frase de la historia; ms = 0 si no hay
  const char* openVoices(FileSystem* fs, const char* path);  // en la tarea de almacenamiento
  int say(const char* text, int voice, V3 at, bool close, float pitch = 1, bool radio = false, int prio = 0);  // close: se oye igual en todas partes
  float length(const char* text, int voice) const;  // segundos que dura la grabacion; 0 si no hay
  bool saying(int k) const { return k >= 0 && voz_[k].st.load(std::memory_order_acquire) != 0; }
  bool sounds(int k) const { return k >= 0 && voz_[k].st.load(std::memory_order_acquire) == 2; }   // ya se oye
  uint8_t mouth(int k) const;        // postura de la boca ahora mismo
  float sayLeft(int k) const;        // segundos que faltan
  void moveVoice(int k, V3 at) { if (k >= 0) voz_[k].at = at; }
  void hush(int k = -1);             // calla una voz, o todas
  int voiceCount() const { return nvoice_; }
  void smallSpeaker(bool on) { small_.store(on, std::memory_order_relaxed); }  // quita los graves que un altavoz de 2 cm no da
  // Suelta un efecto. Si no hay canal libre, sustituye al menos importante.
  void play(Sfx s, float vol = 1, float pitch = 1);
  void playAt(Sfx s, V3 at, float vol = 1, float pitch = 1, float range = 60);
  // Sonido continuo con dueno: hay que renovarlo cada frame; si no, se apaga solo.
  void loop(Sfx s, int owner, float vol, float pitch);
  void listener(V3 p) { ear_ = p; }
  void music(Track t, float fade = 1.2f);
  Track track() const { return want_; }
  void duck(float k) { duck_ = k; }                   // baja la musica durante los dialogos
  // Camara lenta: lo que suena en la partida baja de tono y se oye como desde lejos. 1 y 0: normal. No toca la musica, las voces ni los menus
  void tempo(float ritmo, float apaga) { ritmo_.store(ritmo, std::memory_order_relaxed), apaga_.store(apaga, std::memory_order_relaxed); }
  float ritmo() const { return ritmo_.load(std::memory_order_relaxed); }
  float apagado() const { return apaga_.load(std::memory_order_relaxed); }
  void frame(float dt);                               // hilo del juego, una vez por frame
  void stopAll();
  void test() { test_.store(kAudioRate); }            // un segundo de tono, sin necesitar archivos
  void mix(int16_t* out, int n);                      // tarea de audio
  bool stream();                                      // tarea de almacenamiento: rellena la musica
  struct Stats {
    std::atomic<uint32_t> underruns{0}, mixed{0};
    int active = 0, stolen = 0;
  } stats;

 private:
  struct Adpcm {
    int32_t val = 0, idx = 0;
  };
  struct Channel {
    std::atomic<uint8_t> on{0};     // 0 libre, 1 suena, 2 apagandose
    uint8_t sfx = 0;
    int16_t owner = -1;
    std::atomic<float> vol{0}, step{1};
    float cur = 0, prio = 0;
    uint32_t pos = 0, frac = 0, serial = 0;
    Adpcm a;
    int16_t s0 = 0, s1 = 0;
    bool fresh = false;             // renovado en este frame
  } *ch_ = nullptr;                 // en memoria interna: usa operaciones atomicas compuestas
  template <bool PCM> bool tira(Channel& c, const AudioEntry& e, int32_t* acc, int m, uint32_t st, int32_t gf, int32_t dg);
  struct Voz {
    std::atomic<uint8_t> st{0};      // 0 libre, 1 pedida, 2 suena, 3 se corta
    uint8_t* buf = nullptr;
    Pista p;
    uint32_t room = 0;               // lo que cabe en buf
    float range = 34, gain = 1;
    bool full = false;               // buf ya tiene esa grabacion: si se repite, no hay que leerla
    std::atomic<uint32_t> pos{0};    // muestras ya dichas
    std::atomic<float> vol{0};
    uint32_t frac = 0;
    float pitch = 1, cur = 0;
    bool close = true, radio = false;
    int prio = 0;
    V3 at;
    Adpcm a;
    int16_t s0 = 0, s1 = 0;
    float lp = 0;
  } voz_[kVoices];
  static constexpr uint32_t kVoiceBytes = 68 << 10, kShortBytes = 48 << 10;  // ocho segundos y medio, para la historia; seis
  const VoiceEntry* findVoice(const char* text, int voice) const;
  VoiceEntry* vent_ = nullptr;
  int nvoice_ = 0, vfile_ = -1, bfile_ = -1, bopen_ = 0;   // bfile_: el ultimo banco leido
  char vpath_[64] = "";
  void mixVoices(int32_t* acc, int m);
  AudioHeader hdr_{};
  AudioEntry* ent_ = nullptr;       // en memoria grande: Audio vive en la interna, que es lo mas escaso
  uint8_t* bank_ = nullptr;
  std::atomic<bool> ready_{false};
  std::atomic<bool> small_{false};
  float hp_[2] = {};  // memoria del filtro
  std::atomic<float> ritmo_{1}, apaga_{0};
  float lp_[2] = {}, lpA_ = 1;  // paso bajo de la camara lenta
  std::atomic<float> vMusic_{.7f}, bus_[(int)Bus::Count], duckNow_{1}, fade_{1};  // los pone el juego, los lee la tarea de audio
  float duck_ = 1;
  V3 ear_;
  // Musica: anillo de ADPCM que llena la tarea de almacenamiento.
  static constexpr uint32_t kRing = 65536, kChunk = 8192;
  uint8_t* ring_ = nullptr;
  std::atomic<uint32_t> in_{0}, out_{0};
  std::atomic<uint8_t> cur_{0}, next_{0};   // pista que suena y la pedida
  std::atomic<int> test_{0};
  int toneAt_ = 0;
  std::atomic<bool> flush_{false}, atStart_{false};
  Track want_ = Track::None;
  uint32_t filePos_ = 0;
  Adpcm ma_;
  bool half_ = false;
  float gain_ = 0;
  FileSystem* fs_ = nullptr;
  char path_[64] = "";
  int file_ = -1;
  int open_ = 0;
};
}  // namespace gp4
