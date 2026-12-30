#include "game/audio/audio.h"
#include "gp4/pack.h"
#include <cstdio>
#include <cstring>
#include <new>
namespace gp4 {
const char* const kTrackName[(int)Track::Count] = {"Radio apagada", "Intro", "Menú", "Onda Litoral", "Marea FM", "Radio Humedal", "Tensión", "Persecución", "Búsqueda máxima"};
namespace {
constexpr uint32_t kEntries = sizeof(AudioEntry) * ((uint32_t)Sfx::Count + (uint32_t)Track::Count);
constexpr uint32_t kMagic = 0x31415047, kVersion = 1;  // "GPA1"
constexpr int16_t kStep[89] = {7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,   28,   31,   34,   37,   41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
                           130,  143,  157,  173,  190,  209,  230,  253,  279,  307,  337,  371,  408,  449,  494,  544,  598,  658,  724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
                           2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int8_t kIdx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
// Importancia: un choque desplaza a un paso, nunca al reves.
float weight(Sfx s) {
  switch (s) {
    case Sfx::Crash: case Sfx::Win: case Sfx::Fail: case Sfx::Thunder: case Sfx::Ok: case Sfx::Move: case Sfx::Back: case Sfx::Cuffs: case Sfx::StarUp: case Sfx::StarDown: return 3;
    case Sfx::EngineCar: case Sfx::EngineHeavy: case Sfx::EngineMoto: case Sfx::Skid: case Sfx::Rain: case Sfx::Siren: case Sfx::Yelp: case Sfx::Hit: case Sfx::Pulse: return 2;
    case Sfx::Step: case Sfx::StepSoft: return .5f;
    case Sfx::Scrape: case Sfx::Turbina: case Sfx::Cuerda: return 1.6f;
    case Sfx::Rotor: case Sfx::SirenaAlta: return 2;
    default: return s >= Sfx::ImpMetal && s < Sfx::Scrape ? 2.4f : 1;
  }
}
}  // namespace
Bus busOf(Sfx s) {
  switch (s) {
    case Sfx::EngineCar: case Sfx::EngineHeavy: case Sfx::EngineMoto: case Sfx::Skid: case Sfx::Horn: case Sfx::HornBig: case Sfx::CarDoor: case Sfx::Rotor: case Sfx::Turbina: case Sfx::SirenaAlta: case Sfx::Siren: case Sfx::Yelp: case Sfx::Alarm: return Bus::Car;
    case Sfx::Rain: case Sfx::Thunder: case Sfx::Wind: return Bus::Weather;
    case Sfx::City: case Sfx::Sea: case Sfx::Night: return Bus::Ambient;
    case Sfx::Move: case Sfx::Ok: case Sfx::Back: case Sfx::Cash: case Sfx::Beep: case Sfx::Photo: return Bus::Ui;
    case Sfx::Voice0: case Sfx::Voice1: case Sfx::Voice2: case Sfx::Voice3: case Sfx::Gasp0: case Sfx::Gasp1: case Sfx::Angry: return Bus::Voice;
    default: return Bus::Sfx;
  }
}
uint32_t voiceKey(const char* t, int v) { return crc32(t, strlen(t), 0) ^ (uint32_t)(v + 1) * 2654435761u; }
void Audio::volumes(int master, int music, const uint8_t b[(int)Bus::Count]) {
  auto curve = [&](int v) { return (float)(v * v) / 100 * (float)(master * master) / 100; };  // el oido oye por razones, no por diferencias
  vMusic_ = curve(music) * 1.2f;
  for (int i = 0; i < (int)Bus::Count; ++i) bus_[i] = curve(b[i]) * 1.35f;
}
// ADPCM: por cada escalon y cada codigo de tres bits, cuanto sube o baja la onda y cual es el escalon siguiente, ya por ocho. Hecha de antemano:
// se consulta unas ciento cincuenta mil veces por segundo
namespace {
struct Pasos {
  uint32_t t[89 * 8] = {};
  constexpr Pasos() {
    for (int i = 0; i < 89; ++i)
      for (int n = 0; n < 8; ++n) {
        const int s = kStep[i], k = i + kIdx[n], j = k < 0 ? 0 : k > 88 ? 88 : k;
        t[i * 8 + n] = (uint32_t)((s >> 3) + (n & 1 ? s >> 2 : 0) + (n & 2 ? s >> 1 : 0) + (n & 4 ? s : 0)) | (uint32_t)(j * 8) << 16;
      }
  }
};
constexpr Pasos kPasos;
// El estado, en los registros mientras dura el bucle de quien mezcla
struct Onda {
  int32_t val;
  uint32_t ix;
  explicit Onda(int32_t v, int32_t i) : val(v), ix((uint32_t)i * 8) {}
  int32_t idx() const { return (int32_t)(ix >> 3); }
  __attribute__((always_inline)) int32_t next(uint32_t n) {
    const uint32_t e = kPasos.t[ix | (n & 7)];
    const int32_t d = (int32_t)(e & 0xFFFF);
    ix = e >> 16, val += n & 8 ? -d : d;
    if (val != (int16_t)val) val = val < 0 ? -32768 : 32767;
    return val;
  }
};
// Mezclar un sonido son dos vueltas cortas en vez de una larga: primero se descomprime de un tiron lo que hara falta, y luego se lee a la velocidad que
// toque. Cada una cabe entera en los registros, y lo que no va comprimido se salta la primera
constexpr int kBloque = 512;
int16_t* gMuestras = nullptr;                    // la velocidad no pasa de 4. Solo mezcla una tarea
template <bool PCM>
int saca(const uint8_t* p, uint32_t samples, bool loop, uint32_t& pos, Onda& w, int16_t* o, int k) {   // devuelve cuantas habia
  int n = 0;
  while (n < k) {
    if (pos >= samples) {
      if (!loop) break;
      pos = 0;
    }
    const uint32_t q = samples - pos < (uint32_t)(k - n) ? samples - pos : (uint32_t)(k - n);
    int16_t *d = o + n, *const z = d + q;
    if (PCM) memcpy(d, p + pos * 2, q * 2);
    else {
      if (!pos) w = Onda((int16_t)(p[0] | p[1] << 8), p[2]);   // una frase puede empezar en direccion impar
      const uint8_t* b = p + 4 + (pos >> 1);
      Onda v = w;
      if (pos & 1) *d++ = (int16_t)v.next(*b++ >> 4);
      while (z - d >= 2) { const uint32_t u = *b++; d[0] = (int16_t)v.next(u), d[1] = (int16_t)v.next(u >> 4), d += 2; }
      if (d != z) *d = (int16_t)v.next(*b);
      w = v;
    }
    pos += q, n += (int)q;
  }
  return n;
}
// t[0] y t[1], las dos ultimas del bloque anterior; gf, el volumen por 2^20
void suma(int32_t* a, int n, const int16_t* t, uint32_t frac, uint32_t st, int32_t gf, int32_t dg) {
  int32_t* const z = a + n;
  if (st == 65536 && frac < 4) {                 // a su velocidad: no hay nada que interpolar
    for (++t; a != z; ++a, ++t, gf += dg) *a += *t * (gf >> 8) >> 12;
    return;
  }
  for (; a != z; ++a, gf += dg) {
    frac += st, t += frac >> 16, frac &= 0xFFFF;
    const int32_t s0 = t[0];
    *a += (s0 + (((t[1] - s0) * (int32_t)(frac >> 2)) >> 14)) * (gf >> 8) >> 12;
  }
}
// Cuantas salidas dan `hay` muestras nuevas, como mucho m
int alcanza(uint32_t frac, uint32_t st, int hay, int m) {
  const uint32_t n = ((uint32_t)(hay + 1) * 65536u - 1 - frac) / st;
  return n < (uint32_t)m ? (int)n : m;
}
}  // namespace
bool Audio::begin() {
  if (!ring_) ring_ = (uint8_t*)bigAlloc(kRing);
  if (!gMuestras && !(gMuestras = (int16_t*)bigAlloc(sizeof(int16_t) * (kBloque * 4 + 4)))) return false;
  if (!ch_) {
    void* m = fastAlloc(sizeof(Channel) * kChannels);
    if (m) ch_ = new (m) Channel[kChannels];
  }
  if (!ent_) ent_ = (AudioEntry*)bigAlloc(kEntries);
  for (Voz& v : voz_) if (!v.buf && !(v.buf = (uint8_t*)bigAlloc(v.room = &v - voz_ < kLong ? kVoiceBytes : kShortBytes))) return false;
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
  for (Voz& v : voz_) {
    if (!v.st.load(std::memory_order_acquire)) continue;
    const float r = v.close ? 0 : len(v.at - ear_), k = clampf(1 - r / v.range, 0, 1);
    v.vol.store((v.close ? 1.15f : 1.35f * k * k) * v.gain, std::memory_order_relaxed);
  }
  duckNow_.store(d + (duck_ - d) * fminf(1, dt * 4), std::memory_order_relaxed);
  duck_ = 1;
}
void Audio::stopAll() {
  hush();
  for (int i = 0; i < kChannels; ++i)
    if (Channel& c = ch_[i]; c.on.load(std::memory_order_acquire)) c.vol = 0, c.on.store(2, std::memory_order_release);
}
// ---- Voces ----------------------------------------------------------------------------------
const char* Audio::openVoices(FileSystem* fs, const char* path) {
  snprintf(vpath_, sizeof vpath_, "%s", path);
  const int h = fs->open(path, false);
  if (h < 0) return "No se encuentra voces.bin";
  uint32_t q[4];
  const char* e = nullptr;
  if (fs->read(h, 0, q, 16) != 16 || q[0] != 0x315A4F56 || q[1] > 4096 || q[2] != kVoiceRate || q[3] > kVoiceBytes) e = "voces.bin no es de esta versión";
  if (!e && !vent_ && !(vent_ = (VoiceEntry*)bigAlloc(q[1] * sizeof(VoiceEntry)))) e = "No hay memoria para las voces";
  if (!e) {
    const uint32_t n = q[1] * (uint32_t)sizeof(VoiceEntry);
    for (uint32_t o = 0; o < n && !e; o += 16384)
      if (const uint32_t k = n - o < 16384 ? n - o : 16384; fs->read(h, 16 + o, (uint8_t*)vent_ + o, k) != (int32_t)k) e = "No se puede leer voces.bin";
  }
  if (!e) nvoice_ = (int)q[1], vfile_ = h; else fs->close(h);
  return e;
}
const VoiceEntry* Audio::findVoice(const char* t, int voice) const {
  if (!ready() || !nvoice_ || voice < 0 || !t) return nullptr;
  const uint32_t key = voiceKey(t, voice);
  int lo = 0, hi = nvoice_ - 1;
  while (lo < hi) {
    const int m = (lo + hi) / 2;
    if (vent_[m].key < key) lo = m + 1; else hi = m;
  }
  return vent_[lo].key == key ? vent_ + lo : nullptr;
}
float Audio::length(const char* t, int voice) const {
  const VoiceEntry* e = findVoice(t, voice);
  return e ? (float)e->ms * .001f : 0;
}
Pista Audio::track(const char* t, int voice) const {
  const VoiceEntry* e = findVoice(t, voice);
  return e ? Pista{e->ofs, e->bytes, e->ms, e->nvis, 0} : Pista{};
}
int Audio::say(const char* t, int voice, V3 at, bool close, float pitch, bool radio, int prio) { return say(track(t, voice), at, close, pitch, radio, prio); }
int Audio::say(const Pista& p, V3 at, bool close, float pitch, bool radio, int prio, float range, float gain) {
  if (!ready() || !p.ms || p.bytes > kVoiceBytes || (!close && len(at - ear_) > range)) return -1;
  int k = -1;
  for (int i = 0; i < kVoices; ++i) {
    const Voz& v = voz_[i];
    if (v.st.load(std::memory_order_acquire) || p.bytes > v.room) continue;
    k = i;                                       // las cortas, en los huecos cortos: los largos quedan para quien los necesita
    if (v.full && v.p.file == p.file && v.p.ofs == p.ofs) break;
  }
  if (k < 0) {
    int worst = -1;
    for (int i = 0; i < kVoices; ++i) if (voz_[i].prio < prio && p.bytes <= voz_[i].room && (worst < 0 || voz_[i].prio < voz_[worst].prio)) worst = i;
    if (worst >= 0) hush(worst);                 // lo importante tiene preferencia: el hueco queda libre en el siguiente intento
    return -2;
  }
  Voz& v = voz_[k];
  const bool same = v.full && v.p.file == p.file && v.p.ofs == p.ofs;
  v.p = p, v.pos = 0, v.frac = 0, v.pitch = pitch, v.cur = 0, v.close = close, v.radio = radio, v.prio = prio, v.at = at, v.range = range, v.gain = gain;
  v.vol = 0, v.lp = 0, v.s0 = v.s1 = 0, v.full = same;
  v.st.store(same ? 2 : 1, std::memory_order_release);
  return k;
}
void Audio::hush(int k) {
  for (int i = 0; i < kVoices; ++i)
    if (k < 0 || k == i) {
      uint8_t was = 2;
      if (!voz_[i].st.compare_exchange_strong(was, 3) && was == 1) voz_[i].st.compare_exchange_strong(was, 0);
    }
}
uint8_t Audio::mouth(int k) const {
  if (k < 0 || voz_[k].st.load(std::memory_order_acquire) != 2) return 0;
  const Voz& v = voz_[k];
  const uint32_t i = v.pos.load(std::memory_order_relaxed) * 25 / kVoiceRate;
  return i < v.p.nvis ? v.buf[i] : 0;
}
float Audio::sayLeft(int k) const {
  if (!saying(k)) return 0;
  const Voz& v = voz_[k];
  return ((float)v.p.ms * .001f - (float)v.pos.load(std::memory_order_relaxed) / kVoiceRate) / v.pitch;
}
void Audio::mixVoices(int32_t* acc, int m) {
  for (Voz& v : voz_) {
    const uint8_t st = v.st.load(std::memory_order_acquire);
    if (st < 2) continue;
    const uint8_t* p = v.buf + v.p.nvis;
    const uint32_t samples = (v.p.bytes - v.p.nvis - 4) * 2, step = (uint32_t)(v.pitch * (float)kVoiceRate / kAudioRate * 65536);
    uint32_t pos = v.pos.load(std::memory_order_relaxed);
    if (!pos) v.a.val = (int16_t)(p[0] | p[1] << 8), v.a.idx = p[2];
    const float to = st == 3 ? 0 : v.vol.load(std::memory_order_relaxed) * bus_[(int)Bus::Voice].load(std::memory_order_relaxed), dv = (to - v.cur) / (float)m;
    Onda w(v.a.val, v.a.idx);
    int16_t* const s = gMuestras;
    s[0] = (int16_t)v.s0, s[1] = (int16_t)v.s1;
    uint32_t frac = v.frac;
    const uint32_t fin = frac + step * (uint32_t)m;
    const int k = (int)(fin >> 16), hay = saca<false>(p, samples, false, pos, w, s + 2, k), n = hay == k ? m : alcanza(frac, step, hay, m);
    const bool end = hay != k;
    if (v.radio) {                               // telefono: sin graves y algo saturado
      float g = v.cur, lp = v.lp;
      const int16_t* q = s;
      for (int i = 0; i < n; ++i, g += dv) {
        frac += step, q += frac >> 16, frac &= 0xFFFF;
        const float x = (float)q[0] + (float)(q[1] - q[0]) * (float)frac * (1 / 65536.f);
        lp += (x - lp) * .16f;
        acc[i] += (int32_t)(clampf((x - lp) * 2.2f, -9000, 9000) * g);
      }
      v.lp = lp;
    } else
      suma(acc, n, s, frac, step, (int32_t)(v.cur * 1048576), (int32_t)(dv * 1048576));
    v.frac = fin & 0xFFFF, v.s0 = s[hay], v.s1 = s[hay + 1], v.a.val = w.val, v.a.idx = w.idx();
    v.cur = to;
    v.pos.store(pos, std::memory_order_relaxed);
    if (end || (st == 3 && to <= 0)) v.st.store(0, std::memory_order_release);
  }
}
void Audio::music(Track t, float fade) {
  if (want_ == t) return;
  want_ = t;
  fade_.store(fmaxf(fade, .05f), std::memory_order_relaxed);
  next_.store((uint8_t)t, std::memory_order_release);
}
// Un canal, con todo su estado en los registros. Falso: se ha acabado la grabacion
template <bool PCM>
__attribute__((always_inline)) inline bool Audio::tira(Channel& c, const AudioEntry& e, int32_t* acc, int m, uint32_t st, int32_t gf, int32_t dg) {
  const uint8_t* const p = bank_ + e.ofs;
  const uint32_t samples = e.samples;
  uint32_t pos = c.pos;
  const uint32_t frac = c.frac;
  const int32_t s0 = c.s0, s1 = c.s1;
  Onda w(c.a.val, c.a.idx);
  int16_t* const s = gMuestras;
  s[0] = (int16_t)s0, s[1] = (int16_t)s1;
  const uint32_t fin = frac + st * (uint32_t)m;
  const int k = (int)(fin >> 16), hay = saca<PCM>(p, samples, e.loop, pos, w, s + 2, k);
  suma(acc, hay == k ? m : alcanza(frac, st, hay, m), s, frac, st, gf, dg);
  c.pos = pos, c.frac = fin & 0xFFFF, c.s0 = s[hay], c.s1 = s[hay + 1], c.a.val = w.val, c.a.idx = w.idx();
  return hay == k;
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
        const float to = c.vol.load(std::memory_order_relaxed) * bus_[(int)busOf((Sfx)c.sfx)].load(std::memory_order_relaxed);
        const float dv = (to - c.cur) / (float)m;
        const bool mundo = busOf((Sfx)c.sfx) != Bus::Ui && busOf((Sfx)c.sfx) != Bus::Voice;
        const uint32_t st = (uint32_t)(clampf(c.step.load(std::memory_order_relaxed) * (mundo ? ritmo_.load(std::memory_order_relaxed) : 1), .1f, 4) * 65536);
        int32_t g = (int32_t)(c.cur * 4096), dg = (int32_t)(dv * 4096 * 256);
        if (c.owner >= 0 && c.cur == 0 && to == 0) { if (on == 2) c.on.store(0, std::memory_order_release); continue; }   // suena, pero lejos: ni se oye ni se calcula
        const AudioEntry& e = ent_[c.sfx];
        if (!(e.fmt ? tira<false>(c, e, acc, m, st, g << 8, dg) : tira<true>(c, e, acc, m, st, g << 8, dg))) c.on.compare_exchange_strong(on, 0), on = 0;   // salvo que ya le hayan dado otro sonido
        c.cur = to;
        if (on == 2 && to <= 0) c.on.store(0, std::memory_order_release);
      }
      // Amortiguado de la camara lenta: dos polos que se cierran hasta unos 700 Hz. Abierto del todo no se calcula
      const float cierra = 1 - .82f * apaga_.load(std::memory_order_relaxed);
      if (cierra < .999f || lpA_ < .999f) {
        const float da = (cierra - lpA_) / (float)m;
        float a = lpA_, y = lp_[0], z = lp_[1];
        for (int i = 0; i < m; ++i) a += da, y += ((float)acc[i] - y) * a, z += (y - z) * a, acc[i] = (int32_t)z;
        lpA_ = cierra, lp_[0] = y, lp_[1] = z;
      } else
        lp_[0] = lp_[1] = 0, lpA_ = 1;
      mixVoices(acc, m);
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
        bool dry = false, half = half_;
        Onda w(ma_.val, ma_.idx);
        for (int i = 0; i < m; ++i) {
          if (o == in) {
            dry = true;
            break;
          }
          const uint32_t b = ring_[o % kRing];
          const int32_t v = w.next(half ? b >> 4 : b);
          o += half, half = !half;
          acc[i] += v * (gf >> 8) >> 12;
          gf += dg;
        }
        ma_.val = w.val, ma_.idx = w.idx(), half_ = half;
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
  for (Voz& v : voz_) {  // una frase pedida va antes que la musica: es corta y alguien la espera
    if (v.st.load(std::memory_order_acquire) != 1) continue;
    int h = -1;
    if (!v.p.file) h = vfile_ >= 0 ? vfile_ : (vfile_ = fs_->open(vpath_, false));
    else {
      if (bopen_ != v.p.file && bfile_ >= 0) fs_->close(bfile_), bfile_ = -1;
      if (bfile_ < 0) { char p[32]; Bancos::path(v.p.file - 1, p), bfile_ = fs_->open(p, false), bopen_ = v.p.file; }
      h = bfile_;
    }
    bool ok = h >= 0;
    for (uint32_t o = 0; ok && o < v.p.bytes; o += 16384) {
      const uint32_t n = v.p.bytes - o < 16384 ? v.p.bytes - o : 16384;
      ok = fs_->read(h, v.p.ofs + o, v.buf + o, n) == (int32_t)n;
    }
    if (!ok && h >= 0) fs_->close(h), (v.p.file ? bfile_ : vfile_) = -1;
    v.full = ok;
    uint8_t was = 1;
    v.st.compare_exchange_strong(was, ok ? 2 : 0);
    return true;
  }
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
