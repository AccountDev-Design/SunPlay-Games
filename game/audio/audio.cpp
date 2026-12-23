#include "game/audio/audio.h"
#include <cstdio>
#include <cstring>
#include <new>
namespace gp4 {
const char* const kTrackName[(int)Track::Count] = {"Radio apagada", "Intro", "Menú", "Onda Aurora", "Marea FM", "Radio Monte", "Tensión", "Persecución", "Búsqueda máxima"};
namespace {
constexpr uint32_t kEntries = sizeof(AudioEntry) * ((uint32_t)Sfx::Count + (uint32_t)Track::Count);
constexpr uint32_t kMagic = 0x31415047, kVersion = 1;  // "GPA1"
const int16_t kStep[89] = {7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,   28,   31,   34,   37,   41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
                           130,  143,  157,  173,  190,  209,  230,  253,  279,  307,  337,  371,  408,  449,  494,  544,  598,  658,  724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
                           2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
const int8_t kIdx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
// Importancia: un choque desplaza a un paso, nunca al reves.
float weight(Sfx s) {
  switch (s) {
    case Sfx::Crash: case Sfx::Win: case Sfx::Fail: case Sfx::Thunder: case Sfx::Ok: case Sfx::Move: case Sfx::Back: case Sfx::Cuffs: case Sfx::StarUp: case Sfx::StarDown: return 3;
    case Sfx::EngineCar: case Sfx::EngineHeavy: case Sfx::EngineMoto: case Sfx::Skid: case Sfx::Rain: case Sfx::Siren: case Sfx::Yelp: case Sfx::Hit: case Sfx::Pulse: return 2;
    case Sfx::Step: case Sfx::StepSoft: return .5f;
    default: return 1;
  }
}
}  // namespace
int16_t Audio::decode(Adpcm& a, int n) {
  const int st = kStep[a.idx];
  int d = st >> 3;
  if (n & 1) d += st >> 2;
  if (n & 2) d += st >> 1;
  if (n & 4) d += st;
  a.val += n & 8 ? -d : d;
  a.val = a.val < -32768 ? -32768 : a.val > 32767 ? 32767 : a.val;
  a.idx += kIdx[n & 7];
  a.idx = a.idx < 0 ? 0 : a.idx > 88 ? 88 : a.idx;
  return (int16_t)a.val;
}
bool Audio::begin() {
  if (!ring_) ring_ = (uint8_t*)bigAlloc(kRing);
  if (!ch_) {
    void* m = fastAlloc(sizeof(Channel) * kChannels);
    if (m) ch_ = new (m) Channel[kChannels];
  }
  if (!ent_) ent_ = (AudioEntry*)bigAlloc(kEntries);
  return ring_ && ch_ && ent_;
}
const char* Audio::open(FileSystem* fs, const char* path) {
  ready_ = false;
  fs_ = fs;
  snprintf(path_, sizeof path_, "%s", path);
  const int h = fs->open(path, false);
  if (h < 0) return "No se encuentra audio.gp4";
  const char* e = nullptr;
  if (fs->read(h, 0, &hdr_, sizeof hdr_) != (int32_t)sizeof hdr_ || hdr_.magic != kMagic || hdr_.version != kVersion || hdr_.nsfx != (uint32_t)Sfx::Count || hdr_.ntrack != (uint32_t)Track::Count ||
      fs->read(h, sizeof hdr_, ent_, kEntries) != (int32_t)kEntries)
    e = "audio.gp4 no es de esta versión";
  if (!e && !bank_ && !(bank_ = (uint8_t*)bigAlloc(hdr_.sfxBytes))) e = "No hay memoria para el sonido";
  for (uint32_t o = 0; !e && o < hdr_.sfxBytes; o += 32768) {
    const uint32_t n = hdr_.sfxBytes - o < 32768 ? hdr_.sfxBytes - o : 32768;
    if (fs->read(h, kHeadBytes + o, bank_ + o, n) != (int32_t)n) e = "No se puede leer audio.gp4";
  }
  fs->close(h);
  if (!e) ready_.store(true, std::memory_order_release);
  return e;
}
void Audio::play(Sfx s, float vol, float pitch) {
  if (!ready() || vol < .01f) return;
  int best = -1;
  float low = weight(s) * vol;
  for (int i = 0; i < kChannels; ++i) {
    if (!ch_[i].on.load(std::memory_order_acquire)) {
      best = i;
      break;
    }
    if (ch_[i].owner < 0 && ch_[i].prio < low) low = ch_[i].prio, best = i;
  }
  if (best < 0) return;
  Channel& c = ch_[best];
  if (c.on.load(std::memory_order_acquire)) ++stats.stolen;
  c.on.store(0, std::memory_order_release);
  c.sfx = (uint8_t)s, c.owner = -1;
  c.vol = vol, c.step = pitch;
  c.prio = weight(s) * vol;
  c.on.store(3, std::memory_order_release);  // 3: el mezclador lo prepara y lo pasa a 1
}
void Audio::playAt(Sfx s, V3 p, float vol, float pitch, float range) {
  const float d = len(p - ear_);
  if (d < range) play(s, vol * (1 - d / range) * (1 - d / range), pitch);
}
void Audio::loop(Sfx s, int owner, float vol, float pitch) {
  if (!ready()) return;
  int free = -1, weak = -1;
  float low = weight(s) * vol;
  for (int i = 0; i < kChannels; ++i) {
    Channel& c = ch_[i];
    const uint8_t on = c.on.load(std::memory_order_acquire);
    if (on && on != 2 && c.owner == owner && c.sfx == (uint8_t)s) {
      c.vol = vol, c.step = pitch, c.prio = weight(s) * vol, c.fresh = true;
      return;
    }
    if (!on) free = i;
    else if (c.owner >= 0 && c.prio < low * .7f) low = c.prio, weak = i;
  }
  if (vol < .012f) return;
  const int k = free >= 0 ? free : weak;
  if (k < 0) return;
  Channel& c = ch_[k];
  c.on.store(0, std::memory_order_release);
  c.sfx = (uint8_t)s, c.owner = (int16_t)owner;
  c.vol = vol, c.step = pitch, c.prio = weight(s) * vol, c.fresh = true;
  c.on.store(3, std::memory_order_release);
}
void Audio::frame(float dt) {
  stats.active = 0;
  for (int i = 0; i < kChannels; ++i) {
    Channel& c = ch_[i];
    const uint8_t on = c.on.load(std::memory_order_acquire);
    if (!on) continue;
    ++stats.active;
    if (c.owner >= 0 && !c.fresh && on == 1) c.vol = 0, c.on.store(2, std::memory_order_release);
    c.fresh = false;
  }
  const float d = duckNow_.load(std::memory_order_relaxed);
  duckNow_.store(d + (duck_ - d) * fminf(1, dt * 4), std::memory_order_relaxed);
  duck_ = 1;
}
void Audio::stopAll() {
  for (int i = 0; i < kChannels; ++i)
    if (Channel& c = ch_[i]; c.on.load(std::memory_order_acquire)) c.vol = 0, c.on.store(2, std::memory_order_release);
}
void Audio::music(Track t, float fade) {
  if (want_ == t) return;
  want_ = t;
  fade_.store(fmaxf(fade, .05f), std::memory_order_relaxed);
  next_.store((uint8_t)t, std::memory_order_release);
}
int16_t Audio::sample(Channel& c) {
  const AudioEntry& e = ent_[c.sfx];
  if (c.pos >= e.samples) {
    if (!e.loop) {
      c.on.store(0, std::memory_order_release);
      return 0;
    }
    c.pos = 0;
  }
  const uint8_t* p = bank_ + e.ofs;
  if (e.fmt == 0) return ((const int16_t*)p)[c.pos++];
  if (!c.pos) c.a.val = *(const int16_t*)p, c.a.idx = p[2];
  const uint8_t b = p[4 + (c.pos >> 1)];
  const int16_t v = decode(c.a, c.pos & 1 ? b >> 4 : b & 15);
  ++c.pos;
  return v;
}
void Audio::mix(int16_t* out, int n) {
  static int32_t acc[512];
  while (n > 0) {
    const int m = n < 512 ? n : 512;
    memset(acc, 0, sizeof(int32_t) * (size_t)m);
    if (ready()) {
      for (int k = 0; k < kChannels; ++k) {
        Channel& c = ch_[k];
        uint8_t on = c.on.load(std::memory_order_acquire);
        if (!on) continue;
        if (on == 3) {
          c.pos = c.frac = 0;
          c.s0 = c.s1 = 0;
          c.cur = c.owner >= 0 ? 0 : c.vol.load(std::memory_order_relaxed);  // los continuos entran suaves
          uint8_t w = 3;
          if (!c.on.compare_exchange_strong(w, 1)) continue;
          on = 1;
        }
        const float to = c.vol.load(std::memory_order_relaxed) * vSfx_.load(std::memory_order_relaxed);
        const float dv = (to - c.cur) / (float)m;
        const uint32_t st = (uint32_t)(clampf(c.step.load(std::memory_order_relaxed), .1f, 4) * 65536);
        int32_t g = (int32_t)(c.cur * 4096), dg = (int32_t)(dv * 4096 * 256);
        int32_t gf = g << 8;
        for (int i = 0; i < m; ++i) {
          c.frac += st;
          while (c.frac >= 65536) {
            c.frac -= 65536;
            c.s0 = c.s1;
            c.s1 = sample(c);
            if (!c.on.load(std::memory_order_relaxed)) break;
          }
          if (!c.on.load(std::memory_order_relaxed)) break;
          const int32_t v = c.s0 + (((c.s1 - c.s0) * (int32_t)(c.frac >> 2)) >> 14);
          acc[i] += v * (gf >> 8) >> 12;
          gf += dg;
        }
        c.cur = to;
        if (on == 2 && to <= 0) c.on.store(0, std::memory_order_release);
      }
      // Musica
      const uint8_t cur = cur_.load(std::memory_order_acquire), nx = next_.load(std::memory_order_acquire);
      const float goal = cur && cur == nx ? vMusic_.load(std::memory_order_relaxed) * duckNow_.load(std::memory_order_relaxed) * .8f : 0;
      const float stepG = (float)m / (kAudioRate * fade_.load(std::memory_order_relaxed));
      const float g1 = gain_ < goal ? fminf(goal, gain_ + stepG) : fmaxf(goal, gain_ - stepG);
      if (cur && !flush_.load(std::memory_order_acquire)) {
        uint32_t o = out_.load(std::memory_order_relaxed);
        const uint32_t in = in_.load(std::memory_order_acquire);
        int32_t gf = (int32_t)(gain_ * 4096 * 256);
        const int32_t dg = (int32_t)((g1 - gain_) * 4096 * 256 / (float)m);
        bool dry = false;
        for (int i = 0; i < m; ++i) {
          if (o == in) {
            dry = true;
            break;
          }
          const uint8_t b = ring_[o % kRing];
          const int16_t v = decode(ma_, half_ ? b >> 4 : b & 15);
          if (half_) ++o;
          half_ = !half_;
          acc[i] += v * (gf >> 8) >> 12;
          gf += dg;
        }
        out_.store(o, std::memory_order_release);
        if (dry && goal > 0 && in) stats.underruns.store(stats.underruns.load() + 1);
      }
      gain_ = g1;
      if (cur != nx && gain_ <= .001f && !flush_.load(std::memory_order_acquire)) {
        ma_ = Adpcm{}, half_ = false;
        flush_.store(true, std::memory_order_release);  // la tarea de almacenamiento cambia de pista
      }
    }
    if (const int left = test_.load(std::memory_order_relaxed); left > 0) {  // tono de prueba: onda triangular de 440 Hz
      for (int i = 0; i < m; ++i) {
        toneAt_ += 440;
        if (toneAt_ >= kAudioRate) toneAt_ -= kAudioRate;
        const int d = toneAt_ * 2 - kAudioRate;
        acc[i] += ((d < 0 ? -d : d) - kAudioRate / 2) * 12000 / kAudioRate;
      }
      test_.store(left > m ? left - m : 0, std::memory_order_relaxed);
    }
    if (small_.load(std::memory_order_relaxed)) {  // paso alto de 170 Hz (Butterworth de orden 2) y algo mas de volumen
      constexpr float B0 = 0.9663263f, A1 = -1.9315184f, A2 = 0.9337869f;
      float z1 = hp_[0], z2 = hp_[1];
      for (int i = 0; i < m; ++i) {
        const float x = (float)acc[i], y = B0 * x + z1;
        z1 = -2 * B0 * x - A1 * y + z2, z2 = B0 * x - A2 * y;
        acc[i] = (int32_t)(y * 1.35f);
      }
      hp_[0] = z1, hp_[1] = z2;
    }
    for (int i = 0; i < m; ++i) {  // limite suave: evita el chasquido de la saturacion
      int32_t v = acc[i];
      if (v > 24000) v = 24000 + (v - 24000) / 4;
      if (v < -24000) v = -24000 + (v + 24000) / 4;
      out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    stats.mixed.store(stats.mixed.load() + (uint32_t)m);
    out += m, n -= m;
  }
}
bool Audio::stream() {
  if (!ready()) return false;
  if (flush_.load(std::memory_order_acquire)) {
    const uint8_t t = next_.load(std::memory_order_acquire);
    in_.store(0), out_.store(0);
    filePos_ = 0;
    cur_.store(t, std::memory_order_release);
    flush_.store(false, std::memory_order_release);
    return true;
  }
  const uint8_t t = cur_.load(std::memory_order_acquire);
  if (!t) return false;
  const uint32_t in = in_.load(std::memory_order_relaxed);
  if (in - out_.load(std::memory_order_acquire) > kRing - kChunk) return false;
  const AudioEntry& e = ent_[(size_t)Sfx::Count + t];
  if (!e.bytes) return false;
  if (filePos_ >= e.bytes) filePos_ = 0;  // vuelve a empezar; las pistas terminan en silencio
  const uint32_t at = in % kRing;
  uint32_t n = e.bytes - filePos_;
  if (n > kChunk) n = kChunk;
  if (n > kRing - at) n = kRing - at;
  if (file_ < 0) file_ = fs_->open(path_, false);
  if (file_ < 0) return false;
  if (fs_->read(file_, e.ofs + filePos_, ring_ + at, n) != (int32_t)n) {
    fs_->close(file_);
    file_ = -1;
    return false;
  }
  filePos_ += n;
  in_.store(in + n, std::memory_order_release);
  return true;
}
}  // namespace gp4
