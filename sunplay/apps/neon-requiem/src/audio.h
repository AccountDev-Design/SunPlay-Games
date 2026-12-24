#pragma once
// Mezclador de 18 voces a 22 050 Hz en estereo, con posicion, distancia y prioridad. Todo el sonido (ADPCM de
// 4 bits) vive en PSRAM: durante la partida no se lee nada de la unidad. mix() lo llama la tarea de sonido.
#include "world.h"
#include "sfx.h"
namespace nr {
constexpr int kAudioRate = 22050;
struct AudioEntry { uint32_t ofs, samples; uint16_t loop, gain; };  // gain: 256 = 1
struct AudioHead { uint32_t magic, version, size, crc, nsfx, nmusic; };
class Audio : public Sounds {
 public:
  static constexpr int kVoices = 18;
  const char* begin();
  void shot(Gun g, V3 p, bool mine) override;
  void at(int sfx, V3 p, float vol = 1, float pitch = 1) override;
  void ui(int sfx, float vol = 1, float pitch = 1) override { start(sfx, vol, vol, pitch, 5, -1); }
  void loop(int sfx, int owner, float vol, float pitch, float pan = 0);  // hay que renovarlo en cada imagen
  void loopAt(int sfx, int owner, V3 p, float vol, float pitch, float range);
  void listener(V3 p, float yaw, bool indoor) { ear_ = p, yaw_ = yaw, indoor_ = indoor; }
  void music(Music m, float level = 1) { want_ = m, level_ = level; }
  void volumes(int music, int sfx, bool small) { vMusic_ = (float)music * .1f, vSfx_ = (float)sfx * .1f, small_ = small; }
  void frame(float dt);
  void silence();
  void mix(int16_t* stereo, int n);
  int active = 0;
  uint32_t stolen = 0, bytes = 0;

 private:
  struct Voice {
    std::atomic<uint8_t> on{0};          // 0 libre, 1 suena, 2 apagandose, 3 recien pedida
    uint8_t sfx = 0;
    int16_t owner = -1;
    float left = 0, right = 0, step = 1, prio = 0;  // los escribe el juego
    float cl = 0, cr = 0;                // volumen actual: evita chasquidos
    uint32_t pos = 0, frac = 0;
    int32_t val = 0, idx = 0;
    int16_t s0 = 0, s1 = 0;
    bool fresh = false;
  } *v_ = nullptr;
  void start(int sfx, float l, float r, float pitch, float prio, int owner);
  void space(V3 p, float range, float& l, float& r) const;
  static int step(int32_t& val, int32_t& idx, int nib);
  AudioEntry* e_ = nullptr;
  uint8_t* data_ = nullptr;
  bool ready_ = false;
  V3 ear_;
  float yaw_ = 0, vMusic_ = .7f, vSfx_ = .8f, level_ = 1;
  bool indoor_ = false, small_ = false;
  Music want_ = MUS_NONE;
  // Solo la tarea de sonido
  Music cur_ = MUS_NONE;
  uint32_t mpos_ = 0;
  int32_t mval_ = 0, midx_ = 0;
  float mgain_ = 0, hp_[4] = {}, echo_ = 0;
  int16_t* delay_ = nullptr;
  int dat_ = 0;
};
}  // namespace nr
