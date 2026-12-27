#include "audio.h"
#include <new>
namespace lb {
static const int16_t kStep[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t kIdx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static int step(int32_t& v, int32_t& i, int n) {
  const int st = kStep[i];
  int d = st >> 3;
  if (n & 1) d += st >> 2;
  if (n & 2) d += st >> 1;
  if (n & 4) d += st;
  v += n & 8 ? -d : d;
  v = v < -32768 ? -32768 : v > 32767 ? 32767 : v;
  i += kIdx[n & 7];
  i = i < 0 ? 0 : i > 88 ? 88 : i;
  return v;
}
bool Audio::table(const char* f, AudioEntry*& e, int& n) {   // indice de un archivo que se lee sobre la marcha
  AudioHead h;
  if (!host->read(false, f, 0, &h, sizeof h) || h.magic != 0x3141424C || h.version != 1 || h.count > 4000) return false;
  e = bigNew<AudioEntry>(h.count + 1), n = (int)h.count;
  return e && host->read(false, f, sizeof h, e, h.count * (uint32_t)sizeof(AudioEntry));
}
const char* Audio::begin() {
  uint32_t n = 0;
  uint8_t* b = loadFile("sonido.bin", n);
  if (!b || n < sizeof(AudioHead)) return "no se puede leer sonido.bin";
  void *m = host->fast(sizeof(Voice) * kVoices), *q = host->fast(sizeof(Stream) * kStreams);
  delay_ = bigNew<int16_t>(4096);
  if (!m || !q || !delay_) return "no hay memoria para el sonido";
  AudioHead h;
  memcpy(&h, b, sizeof h);
  if (h.magic != 0x3141424C || h.version != 1 || h.size != n || h.count != SFX_COUNT || crc32(b + sizeof h, n - sizeof h) != h.crc) return "sonido.bin no es de esta versión";
  e_ = (AudioEntry*)(b + sizeof h), data_ = b, bytes = n;
  v_ = new (m) Voice[kVoices], str_ = new (q) Stream[kStreams];
  for (int i = 0; i < kStreams; ++i) if (!(str_[i].ring = (uint8_t*)host->big(kRing))) return "no hay memoria para el sonido";
  if (!table("voces.bin", voz_, nvoz_)) nvoz_ = 0;                    // sin voces se juega con subtitulos
  if (!table("musica.bin", mus_, nmus_)) nmus_ = 0;
  ready_.store(true, std::memory_order_release);
  return nullptr;
}
void Audio::space(V3 p, float range, float& l, float& r) const {
  const V3 d = p - ear_;
  const float k = len(d);
  if (k >= range) return void(l = r = 0);
  const float a = (1 - k / range) * (1 - k / range), side = k > .6f ? (d.x * cosF(yaw_) - d.z * sinF(yaw_)) / k : 0;  // + a la izquierda
  l = a * (1 + .55f * side), r = a * (1 - .55f * side);
}
void Audio::start(int s, float l, float r, float pitch, float prio, int owner) {
  if (!ready_ || s < 0 || s >= SFX_COUNT || l + r < .012f || !e_[s].samples) return;
  int best = -1;
  float low = prio;
  for (int i = 0; i < kVoices; ++i) {  // si no hay hueco, calla lo menos importante; un paso nunca tapa una explosion
    if (!v_[i].on.load(std::memory_order_acquire)) { best = i; break; }
    if (v_[i].owner < 0 && v_[i].prio < low) low = v_[i].prio, best = i;
  }
  if (best < 0) return;
  Voice& v = v_[best];
  v.on.store(0, std::memory_order_release);
  v.sfx = (uint8_t)s, v.owner = (int16_t)owner, v.left = l, v.right = r, v.step = pitch, v.prio = prio, v.fresh = true;
  v.on.store(3, std::memory_order_release);
}
void Audio::at(int s, V3 p, float vol, float pitch) {
  float l, r;
  const float range = s == SFX_THUNDER || s == SFX_BELL ? 400 : s >= SFX_STEP_GRASS0 && s <= SFX_CLOTH ? 18 : s == SFX_CAPATAZ_STEP || s == SFX_ZAHORI_CRY || s == SFX_WAIL || s == SFX_BARK ? 55 : 32;
  space(p, range, l, r);
  start(s, l * vol, r * vol, pitch, (s <= SFX_CLOTH ? .6f : 2) * (l + r) * vol, -1);
}
void Audio::loop(int s, int owner, float vol, float pitch, float pan) {
  if (!ready_) return;
  const float l = vol * (1 + .5f * pan), r = vol * (1 - .5f * pan);
  for (int i = 0; i < kVoices; ++i) {
    Voice& v = v_[i];
    const uint8_t on = v.on.load(std::memory_order_acquire);
    if (on && on != 2 && v.owner == owner && v.sfx == s) return void((v.left = l, v.right = r, v.step = pitch, v.prio = 3 * vol, v.fresh = true));
  }
  if (vol > .015f) start(s, l, r, pitch, 3 * vol, owner);
}
void Audio::loopAt(int s, int owner, V3 p, float vol, float range, float pitch) { float l, r; space(p, range, l, r); loop(s, owner, (l + r) * .5f * vol, pitch, l + r > .01f ? (l - r) / (l + r) * 1.8f : 0); }
void Audio::frame() {
  if (!ready_) return;
  active = 0;
  for (int i = 0; i < kVoices; ++i) {
    Voice& v = v_[i];
    const uint8_t on = v.on.load(std::memory_order_acquire);
    if (!on) continue;
    ++active;
    if (v.owner >= 0 && !v.fresh && on == 1) v.on.store(2, std::memory_order_release);
    v.fresh = false;
  }
  bool talk = false;
  for (int i = 2; i < kStreams; ++i) { const uint8_t s = str_[i].st.load(std::memory_order_acquire); talk |= s == 1 || s == 2; }
  voiceOn_ = talk;
  // La musica pedida entra en el canal que quede libre; la otra se apaga
  if (nmus_) {
    int have = -1;
    for (int i = 0; i < 2; ++i) { const uint8_t s = str_[i].st.load(std::memory_order_acquire); if ((s == 1 || s == 2) && str_[i].entry == wantMusic_) have = i; }
    for (int i = 0; i < 2; ++i) if (i != have && str_[i].st.load(std::memory_order_acquire) == 2) str_[i].st.store(3, std::memory_order_release);
    if (have < 0 && wantMusic_ > 0 && wantMusic_ <= nmus_) for (int i = 0; i < 2; ++i) if (idle(i)) { Stream& s = str_[i]; s.isVoice = false, s.loops = true, s.entry = wantMusic_, s.at = s.pos = s.frac = 0, s.val = s.idx = 0, s.s0 = s.s1 = 0, s.gain = 0, s.want = 1, s.drained = false, s.samples = mus_[wantMusic_ - 1].samples, s.step = mus_[wantMusic_ - 1].loop * 65536u / kAudioRate, s.rd = 0, s.wr = 0; s.st.store(1, std::memory_order_release); break; }
    for (int i = 0; i < 2; ++i) str_[i].want = musicLevel_;
  }
}
void Audio::music(int m, float level) { wantMusic_ = m, musicLevel_ = level; }
float Audio::say(int line) {
  hush();
  if (!ready_ || line < 0 || line >= nvoz_ || !voz_[line].samples) return 0;
  for (int i = 2; i < kStreams; ++i) if (idle(i)) {
    Stream& s = str_[i];
    s.isVoice = true, s.loops = false, s.entry = line, s.at = s.pos = s.frac = 0, s.val = s.idx = 0, s.s0 = s.s1 = 0, s.gain = 1, s.want = 1, s.drained = false, s.samples = voz_[line].samples, s.step = voz_[line].loop * 65536u / kAudioRate, s.rd = 0, s.wr = 0;
    s.st.store(1, std::memory_order_release), voiceOn_ = true;
    break;
  }
  return (float)voz_[line].samples / (float)voz_[line].loop;
}
void Audio::hush() { if (ready_) for (int i = 2; i < kStreams; ++i) { const uint8_t s = str_[i].st.load(std::memory_order_acquire); if (s == 1 || s == 2) str_[i].st.store(3, std::memory_order_release); } }
bool Audio::feed() {
  if (!ready_.load(std::memory_order_acquire)) return false;
  bool did = false;
  struct Leave { std::atomic<int>& f; ~Leave() { f.store(-1); } } leave{feeding_};
  for (int pass = 0; pass < kStreams; ++pass) {
    const int id = (pass + 2) % kStreams;                                          // la voz, antes que la musica
    Stream& s = str_[id];
    feeding_.store(id);                                                            // primero se avisa y luego se mira: ver idle()
    const uint8_t st = s.st.load();
    if ((st != 1 && st != 2) || s.drained) continue;
    const uint32_t wr = s.wr.load(std::memory_order_relaxed), used = wr - s.rd.load(std::memory_order_acquire);
    if (kRing - used < kChunk || (st == 2 && used > kRing * 3 / 4)) continue;
    const AudioEntry& e = s.isVoice ? voz_[s.entry] : mus_[s.entry - 1];
    const uint32_t all = (e.samples + 1) / 2;
    uint32_t n = all - s.at;
    if (n > kChunk) n = kChunk;
    const uint32_t o = wr & (kRing - 1);
    if (n > kRing - o) n = kRing - o;
    if (!host->read(false, s.isVoice ? "voces.bin" : "musica.bin", e.ofs + s.at, s.ring + o, n)) { uint8_t was = st; s.st.compare_exchange_strong(was, 3); continue; }   // sin unidad: el juego sigue, con subtitulos
    s.at += n, streamed += n, s.wr.store(wr + n, std::memory_order_release), did = true;
    if (s.at >= all) { if (s.loops) s.at = 0; else s.drained = true; }
    if (st == 1 && (wr + n >= 2 * kChunk || s.drained)) { uint8_t want = 1; s.st.compare_exchange_strong(want, 2, std::memory_order_acq_rel); }
  }
  return did;
}
void Audio::mixStream(Stream& s, int32_t* L, int32_t* R, int n, float vol) {
  const uint8_t st = s.st.load(std::memory_order_acquire);
  if (!st || (st == 1)) return;
  const uint32_t wr = s.wr.load(std::memory_order_acquire);
  uint32_t rd = s.rd.load(std::memory_order_relaxed);
  const float to = st == 3 ? 0 : (float)s.want, k = s.isVoice ? .10f : .012f;
  const AudioEntry& e = s.isVoice ? voz_[s.entry] : mus_[s.entry - 1];
  const float g0 = s.gain;
  s.gain += (to - s.gain) * (st == 3 && s.isVoice ? .35f : k);
  int32_t g = (int32_t)(g0 * vol * e.gain * 16), dg = ((int32_t)(s.gain * vol * e.gain * 16) - g) / n;
  int64_t sum = 0;
  bool end = false;
  for (int i = 0; i < n; ++i) {
    const int32_t x = s.s0 + (((s.s1 - s.s0) * (int32_t)(s.frac >> 4)) >> 12), y = (x * (g >> 4)) >> 8;
    L[i] += y, R[i] += y, g += dg, sum += (int64_t)x * x;
    s.frac += s.step;
    while (s.frac >= 65536) {
      s.frac -= 65536, s.s0 = s.s1;
      if (s.pos >= s.samples) { if (!s.loops) { end = true; break; } s.pos = 0, s.val = s.idx = 0; }
      if (rd >= wr) { ++starved; s.s1 = (int16_t)(s.s1 * 7 / 8); s.frac = 0; break; }       // la unidad no llega: baja sin chasquido y espera
      s.s1 = (int16_t)step(s.val, s.idx, s.ring[rd & (kRing - 1)] >> ((s.pos & 1) * 4) & 15);
      if (s.pos & 1 || s.pos + 1 == s.samples) ++rd;
      ++s.pos;
    }
    if (end) break;
  }
  s.rd.store(rd, std::memory_order_release);
  if (s.isVoice && st == 2) level_ = level_ * .4f + .6f * minF2(1, sqrtf((float)(sum / n)) / 5200);
  if (end || (st == 3 && s.gain < .02f)) s.gain = 0, s.st.store(0, std::memory_order_release);
}
void Audio::silence() { if (!ready_) return; for (int i = 0; i < kVoices; ++i) if (v_[i].on.load(std::memory_order_acquire)) v_[i].on.store(2, std::memory_order_release); hush(); }
void Audio::mix(int16_t* out, int n) {
  for (; n > kBlock; n -= kBlock, out += 2 * kBlock) mixBlock(out, kBlock);
  mixBlock(out, n);
}
void Audio::mixBlock(int16_t* out, int n) {
  static int32_t L[kBlock], R[kBlock];
  for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
  if (!ready_.load(std::memory_order_acquire)) { for (int i = 0; i < 2 * n; ++i) out[i] = 0; return; }
  const float vol = vSfx_ * .62f;
  for (int k = 0; k < kVoices; ++k) {
    Voice& v = v_[k];
    uint8_t on = v.on.load(std::memory_order_acquire);
    if (!on) continue;
    const AudioEntry& e = e_[v.sfx];
    const uint8_t* d = data_ + e.ofs;
    if (on == 3) v.pos = v.frac = 0, v.val = v.idx = 0, v.s0 = 0, v.s1 = (int16_t)step(v.val, v.idx, d[0] & 15), v.pos = 1, v.cl = v.owner < 0 ? v.left * vol : 0, v.cr = v.owner < 0 ? v.right * vol : 0, v.on.compare_exchange_strong(on, 1) ? void(on = 1) : void();
    const float g = e.gain * (1 / 256.f), tl = on == 2 ? 0 : v.left * vol, tr = on == 2 ? 0 : v.right * vol, dl = (tl - v.cl) / (float)n, dr = (tr - v.cr) / (float)n;
    // Lo que no se oye no se descodifica: un bucle espera donde estaba y un sonido suelto se acaba
    if (v.cl + v.cr + tl + tr < .004f) { v.cl = tl, v.cr = tr; if (on == 2 || !e.loop) v.on.compare_exchange_strong(on, 0); continue; }
    const uint32_t st = (uint32_t)(clampf(v.step, .25f, 3) * 65536);
    int32_t gl = (int32_t)(v.cl * g * 4096), gr = (int32_t)(v.cr * g * 4096);
    const int32_t il = (int32_t)(dl * g * 4096), ir = (int32_t)(dr * g * 4096);
    bool end = false;
    int32_t s0 = v.s0, s1 = v.s1, val = v.val, idx = v.idx;   // en registros: escribir en L y R obligaria a releer la voz
    uint32_t frac = v.frac, pos = v.pos;
    const uint32_t len = e.samples;
    for (int i = 0; i < n; ++i) {
      const int32_t s = s0 + (((s1 - s0) * (int32_t)(frac >> 4)) >> 12);
      L[i] += (s * gl) >> 12, R[i] += (s * gr) >> 12, gl += il, gr += ir;
      frac += st;
      while (frac >= 65536) {
        frac -= 65536, s0 = s1;
        if (pos >= len) { if (!e.loop) { end = true, s1 = 0; break; } pos = 0, val = idx = 0; }
        s1 = (int16_t)step(val, idx, d[pos >> 1] >> ((pos & 1) * 4) & 15), ++pos;
      }
      if (end) break;
    }
    v.s0 = (decltype(v.s0))s0, v.s1 = (decltype(v.s1))s1, v.val = val, v.idx = idx, v.frac = frac, v.pos = pos;
    v.cl = tl, v.cr = tr;
    if (end || on == 2) v.on.compare_exchange_strong(on, 0);   // si entretanto se ha pedido otro sonido aqui, no se toca
  }
  // Interiores: un eco corto
  const float want = indoor_ ? .34f : 0;
  echo_ += (want - echo_) * .05f;
  if (echo_ > .01f) { const int32_t q = (int32_t)(echo_ * 256); for (int i = 0; i < n; ++i) { const int32_t w = delay_[(dat_ + 4096 - 1500) & 4095]; L[i] += w * q >> 8, R[i] += w * q >> 8; const int32_t m = (L[i] + R[i]) / 2; delay_[dat_] = (int16_t)(m < -32000 ? -32000 : m > 32000 ? 32000 : m), dat_ = (dat_ + 1) & 4095; } }
  // Lo que se lee de la unidad. La musica baja un poco mientras alguien habla
  duck_ += ((voiceOn_ ? .55f : 1) - duck_) * .03f;
  for (int i = 0; i < kStreams; ++i) mixStream(str_[i], L, R, n, i < 2 ? vMusic_ * duck_ : (float)vVoice_);
  // Altavoz pequeno: fuera los graves que no puede dar. Al final, limite suave
  for (int i = 0; i < n; ++i) {
    float l = (float)L[i], r = (float)R[i];
    if (small_) { hp_[0] += (l - hp_[0]) * .05f, hp_[1] += (r - hp_[1]) * .05f, l -= hp_[0], r -= hp_[1]; }
    auto soft = [](float x) { x *= 1 / 32768.f; if (x > .6f) x = .6f + .4f * (1 - 1 / (1 + (x - .6f) * 2.5f)); else if (x < -.6f) x = -.6f - .4f * (1 - 1 / (1 + (-x - .6f) * 2.5f)); return (int16_t)(x * 32700); };
    out[2 * i] = soft(l), out[2 * i + 1] = soft(r);
  }
}
}  // namespace lb
