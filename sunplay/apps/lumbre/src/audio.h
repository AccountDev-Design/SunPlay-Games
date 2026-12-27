#pragma once
// Mezclador de 16 voces a 22 050 Hz con posicion y distancia, mas tres canales que se leen de la unidad mientras suenan:
// musica (dos, para fundir una con otra) y voz. En memoria solo estan los efectos cortos: 1 MB escaso.
#include "actors.h"
namespace lb {
constexpr int kAudioRate = 22050;
struct AudioEntry { uint32_t ofs, samples; uint16_t loop, gain; };   // gain: 256 = 1. En voces y musica, `loop` es la frecuencia
struct AudioHead { uint32_t magic, version, count, size, crc; };     // "LBA1"
class Audio : public Sounds {
 public:
  static constexpr int kVoices = 16;
  const char* begin();
  bool feed();                                       // tarea de fondo: lee de la unidad lo que haga falta. false: nada pendiente
  void at(int sfx, V3 p, float vol = 1, float pitch = 1) override;
  void ui(int sfx, float vol = 1, float pitch = 1) override { start(sfx, vol, vol, pitch, 5, -1); }
  void loop(int sfx, int owner, float vol, float pitch = 1, float pan = 0);     // hay que renovarlo en cada imagen
  void loopAt(int sfx, int owner, V3 p, float vol, float range, float pitch = 1);
  void listener(V3 p, float yaw, bool indoor) { ear_ = p, yaw_ = yaw, indoor_ = indoor; }
  void music(int m, float level = 1);                // se funde con la anterior
  int musicNow() const { return wantMusic_; }
  float say(int line);                               // empieza una frase; devuelve lo que dura, 0 si no tiene voz
  void hush();                                       // corta la frase
  bool talking() const { return voiceOn_; }
  float voiceLevel() const { return level_; }        // para mover la boca
  void volumes(int music, int sfx, int voice, bool small) { vMusic_ = (float)music * .1f, vSfx_ = (float)sfx * .1f, vVoice_ = (float)voice * .1f, small_ = small; }
  void frame();
  void silence();
  void mix(int16_t* stereo, int n);
  static constexpr int kBlock = 128;                 // lo que se mezcla de una vez
  int active = 0;
  Shared<uint32_t> starved, streamed;
  uint32_t bytes = 0;     // starved: veces que un canal se quedo sin datos

 private:
  void mixBlock(int16_t* out, int n);
  struct Voice {
    std::atomic<uint8_t> on{0};                      // 0 libre, 1 suena, 2 apagandose, 3 recien pedida
    Shared<uint8_t> sfx;
    Shared<int16_t> owner = -1;
    Shared<float> left, right, step = 1;             // los mueve el juego mientras suena
    float prio = 0, cl = 0, cr = 0;
    uint32_t pos = 0, frac = 0;
    int32_t val = 0, idx = 0;
    int16_t s0 = 0, s1 = 0;
    bool fresh = false;
  } *v_ = nullptr;
  struct Stream {                                    // canal leido de la unidad. rd y wr solo crecen
    std::atomic<uint8_t> st{0};                      // 0 libre, 1 pedido, 2 suena, 3 apagandose
    std::atomic<uint32_t> rd{0}, wr{0};
    bool isVoice = false, loops = false, drained = false;
    int entry = 0;
    uint32_t at = 0, pos = 0, frac = 0, samples = 0, step = 65536;
    int32_t val = 0, idx = 0;
    int16_t s0 = 0, s1 = 0;
    float gain = 0;
    Shared<float> want = 1;
    uint8_t* ring = nullptr;
  } *str_ = nullptr;
  static constexpr uint32_t kRing = 32768, kChunk = 4096;
  static constexpr int kStreams = 4;                 // dos de musica y dos de voz
  bool idle(int i) const { return !str_[i].st.load() && feeding_.load() != i; }
  void start(int sfx, float l, float r, float pitch, float prio, int owner);
  void space(V3 p, float range, float& l, float& r) const;
  bool table(const char* file, AudioEntry*& e, int& n);
  void mixStream(Stream& s, int32_t* L, int32_t* R, int n, float vol);
  AudioEntry *e_ = nullptr, *voz_ = nullptr, *mus_ = nullptr;
  int nvoz_ = 0, nmus_ = 0;
  uint8_t* data_ = nullptr;
  std::atomic<bool> ready_{false};
  Shared<bool> small_, indoor_, voiceOn_;
  std::atomic<int> feeding_{-1};                     // canal al que la tarea de fondo le esta leyendo: no se reutiliza
  V3 ear_;
  float yaw_ = 0, musicLevel_ = 1, duck_ = 1;
  Shared<float> vMusic_ = .6f, vSfx_ = .8f, vVoice_ = 1, level_;
  int wantMusic_ = 0;
  float hp_[4] = {}, echo_ = 0;
  int16_t* delay_ = nullptr;
  int dat_ = 0;
};
}  // namespace lb
