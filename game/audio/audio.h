#pragma once
// Mezclador de 16 canales a 22 050 Hz, mono. Los efectos viven en memoria y la musica se lee
// a trozos desde la USB. mix() lo llama la tarea de audio; el resto, el hilo del juego.
#include <atomic>
#include "game/platform.h"
#include "gp4/math.h"
namespace gp4 {
constexpr int kAudioRate = 22050;
enum class Sfx : uint8_t {  // el orden es el de audio.gp4 (tools/audio/make_audio.py)
  EngineCar, EngineHeavy, EngineMoto, Skid, Wind, Rain, City, Sea, Night, Siren,          // en bucle
  Horn, HornBig, Crash, Bump, Step, StepSoft, Jump, CarDoor, Door, Thunder, Splash, Move, Ok, Back, Cash, Beep, Win, Fail, Photo, Voice0, Voice1, Voice2, Voice3, Gear,
  Punch, Hit, Block, Pulse, PulseHit, Cuffs, Whistle, Radio, Gasp0, Gasp1, Angry, Alarm, Yelp, Pickup, StarUp, StarDown,  // Alarm y Yelp, en bucle
  Count
};
enum class Track : uint8_t { None, Intro, Menu, Radio1, Radio2, Radio3, Tension, Chase1, Chase2, Count };
extern const char* const kTrackName[(int)Track::Count];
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
  void volumes(int music, int sfx) { vMusic_ = music / 10.f, vSfx_ = sfx / 10.f; }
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
  static int16_t decode(Adpcm& a, int nib);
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
  int16_t sample(Channel& c);
  AudioHeader hdr_{};
  AudioEntry* ent_ = nullptr;       // en memoria grande: Audio vive en la interna, que es lo mas escaso
  uint8_t* bank_ = nullptr;
  std::atomic<bool> ready_{false};
  std::atomic<bool> small_{false};
  float hp_[2] = {};  // memoria del filtro
  std::atomic<float> vMusic_{.7f}, vSfx_{.8f}, duckNow_{1}, fade_{1};  // los pone el juego, los lee la tarea de audio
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
