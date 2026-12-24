#include "audio.h"
#include <new>
namespace nr {
static const int16_t kStep[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t kIdx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
int Audio::step(int32_t& v, int32_t& i, int n) {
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
const char* Audio::begin() {
  uint32_t n = 0;
  uint8_t* b = loadFile("audio.bin", n);
  if (!b || n < sizeof(AudioHead)) return "no se puede leer audio.bin";
  void* m = host->fast(sizeof(Voice) * kVoices);
  delay_ = bigNew<int16_t>(4096);
  if (!m || !delay_) return "no hay memoria para el sonido";
  AudioHead h;
  memcpy(&h, b, sizeof h);
  if (h.magic != 0x3141524E || h.version != 1 || h.size != n || h.nsfx != SFX_COUNT || h.nmusic != MUS_COUNT || crc32(b + sizeof h, n - sizeof h) != h.crc) return "audio.bin no es de esta versión";
  e_ = (AudioEntry*)(b + sizeof h), data_ = b, bytes = n;
  v_ = new (m) Voice[kVoices];
  return ready_ = true, nullptr;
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
  if (best < 0) return void(++stolen);
  Voice& v = v_[best];
  if (v.on.load(std::memory_order_acquire)) ++stolen;
  v.on.store(0, std::memory_order_release);
  v.sfx = (uint8_t)s, v.owner = (int16_t)owner, v.left = l, v.right = r, v.step = pitch, v.prio = prio, v.fresh = true;
  v.on.store(3, std::memory_order_release);
}
void Audio::at(int s, V3 p, float vol, float pitch) {
  float l, r;
  const float range = s == SFX_BLAST ? 320 : s >= SFX_HORN && s <= SFX_SIREN ? 110 : s >= SFX_STEP0 && s <= SFX_CLOTH ? 22 : 60;
  space(p, range, l, r);
  start(s, l * vol, r * vol, pitch, (s == SFX_BLAST ? 8 : 2) * (l + r) * vol, -1);
}
void Audio::shot(Gun g, V3 p, bool mine) {
  const int k = (int)g - (int)Gun::Glock17;
  if (k < 0) return;
  // Ninguna repeticion suena igual: tono y volumen varian un poco cada vez
  static uint32_t n = 0;
  const float q = .955f + .09f * hash01(++n, 3);
  if (mine) return start(SFX_GUN0 + k, .95f, .95f, q, 9, -1);
  const float d = len(p - ear_), loud = kGun[(int)g].loud * 1.7f;
  float l, r;
  space(p, loud, l, r);
  if (d > 95) start(SFX_FAR_SHOT, l * 1.5f, r * 1.5f, q * (kGun[(int)g].cls == GunClass::Sniper ? .75f : kGun[(int)g].cls == GunClass::Pistol ? 1.25f : 1), 1.5f * (l + r), -1);
  else start(SFX_GUN0 + k, l * .9f, r * .9f, q * (d > 45 ? .93f : 1), 4 * (l + r), -1);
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
void Audio::loopAt(int s, int owner, V3 p, float vol, float pitch, float range) { float l, r; space(p, range, l, r); loop(s, owner, (l + r) * .5f * vol, pitch, l + r > .01f ? (l - r) / (l + r) * 1.8f : 0); }
void Audio::frame(float) {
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
}
void Audio::silence() { if (ready_) for (int i = 0; i < kVoices; ++i) if (v_[i].on.load(std::memory_order_acquire)) v_[i].on.store(2, std::memory_order_release); }
void Audio::mix(int16_t* out, int n) {
  static int32_t L[256], R[256];
  if (n > 256) n = 256;
  for (int i = 0; i < n; ++i) L[i] = R[i] = 0;
  if (!ready_) { for (int i = 0; i < 2 * n; ++i) out[i] = 0; return; }
  const float vol = vSfx_ * .62f;
  for (int k = 0; k < kVoices; ++k) {
    Voice& v = v_[k];
    uint8_t on = v.on.load(std::memory_order_acquire);
    if (!on) continue;
    const AudioEntry& e = e_[v.sfx];
    const uint8_t* d = data_ + e.ofs;
    if (on == 3) v.pos = v.frac = 0, v.val = v.idx = 0, v.s0 = 0, v.s1 = (int16_t)step(v.val, v.idx, d[0] & 15), v.pos = 1, v.cl = v.owner < 0 ? v.left * vol : 0, v.cr = v.owner < 0 ? v.right * vol : 0, v.on.store(on = 1, std::memory_order_release);
    const float g = e.gain * (1 / 256.f), tl = on == 2 ? 0 : v.left * vol, tr = on == 2 ? 0 : v.right * vol, dl = (tl - v.cl) / (float)n, dr = (tr - v.cr) / (float)n;
    const uint32_t st = (uint32_t)(clampf(v.step, .25f, 3) * 65536);
    int32_t gl = (int32_t)(v.cl * g * 4096), gr = (int32_t)(v.cr * g * 4096);
    const int32_t il = (int32_t)(dl * g * 4096), ir = (int32_t)(dr * g * 4096);
    bool end = false;
    for (int i = 0; i < n; ++i) {
      const int32_t s = v.s0 + (((v.s1 - v.s0) * (int32_t)(v.frac >> 4)) >> 12);
      L[i] += (s * gl) >> 12, R[i] += (s * gr) >> 12, gl += il, gr += ir;
      v.frac += st;
      while (v.frac >= 65536) {
        v.frac -= 65536, v.s0 = v.s1;
        if (v.pos >= e.samples) { if (!e.loop) { end = true; v.s1 = 0; break; } v.pos = 0, v.val = v.idx = 0; }
        v.s1 = (int16_t)step(v.val, v.idx, d[v.pos >> 1] >> ((v.pos & 1) * 4) & 15), ++v.pos;
      }
      if (end) break;
    }
    v.cl = tl, v.cr = tr;
    if (end || on == 2) v.on.store(0, std::memory_order_release);
  }
  // Interiores y tuneles: un eco corto
  const float want = indoor_ ? .34f : 0;
  echo_ += (want - echo_) * .05f;
  if (echo_ > .01f) { const int32_t q = (int32_t)(echo_ * 256); for (int i = 0; i < n; ++i) { const int32_t w = delay_[(dat_ + 4096 - 1500) & 4095]; L[i] += w * q >> 8, R[i] += w * q >> 8; const int32_t m = (L[i] + R[i]) / 2; delay_[dat_] = (int16_t)(m < -32000 ? -32000 : m > 32000 ? 32000 : m), dat_ = (dat_ + 1) & 4095; } }
  // Musica: se cruza bajando una y subiendo la otra
  if (cur_ != want_) { mgain_ -= .012f; if (mgain_ <= 0) cur_ = want_, mpos_ = 0, mval_ = midx_ = 0, mgain_ = 0; }
  else mgain_ += (1 - mgain_) * .03f;
  const AudioEntry& m = e_[(int)SFX_COUNT + (int)cur_];
  if (cur_ != MUS_NONE && m.samples) {
    const int32_t q = (int32_t)(mgain_ * vMusic_ * level_ * m.gain * 8);
    const uint8_t* d = data_ + m.ofs;
    for (int i = 0; i < n; ++i) { if (mpos_ >= m.samples) mpos_ = 0, mval_ = midx_ = 0; const int32_t s = step(mval_, midx_, d[mpos_ >> 1] >> ((mpos_ & 1) * 4) & 15) * q >> 12; ++mpos_; L[i] += s, R[i] += s; }
  }
  // Altavoz pequeno: fuera los graves que no puede dar. Al final, limite suave
  for (int i = 0; i < n; ++i) {
    float l = (float)L[i], r = (float)R[i];
    if (small_) { hp_[0] += (l - hp_[0]) * .05f, hp_[1] += (r - hp_[1]) * .05f, l -= hp_[0], r -= hp_[1]; }
    auto soft = [](float x) { x *= 1 / 32768.f; if (x > .6f) x = .6f + .4f * (1 - 1 / (1 + (x - .6f) * 2.5f)); else if (x < -.6f) x = -.6f - .4f * (1 - 1 / (1 + (-x - .6f) * 2.5f)); return (int16_t)(x * 32700); };
    out[2 * i] = soft(l), out[2 * i + 1] = soft(r);
  }
}
}  // namespace nr
