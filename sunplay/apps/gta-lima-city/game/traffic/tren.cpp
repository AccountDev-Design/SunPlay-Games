#include "game/traffic/tren.h"
#include <algorithm>
#include <cstring>
#include "game/session.h"
#include "game/vehicles/boarding.h"
#include "src/metro.h"
namespace gp4 {
namespace {
constexpr float kVel = 19.5f, kAce = 1.0f, kParada = 22, kVia = 2.05f, kPiso = 1.05f;   // m/s, m/s2, s; separacion al eje; piso del coche sobre el carril
float tiempo(float d) {                          // de parada a parada
  const float f = kVel * kVel / kAce;
  return d > f ? 2 * kVel / kAce + (d - f) / kVel : 2 * sqrtf(d / kAce);
}
float avance(float d, float t, float* v) {       // metros recorridos a los t segundos de salir
  const float T = tiempo(d), a = fminf(kVel / kAce, T / 2), top = a * kAce;
  if (t <= 0) return *v = 0, 0;
  if (t >= T) return *v = 0, d;
  if (t < a) return *v = kAce * t, kAce * t * t / 2;
  if (t > T - a) return *v = kAce * (T - t), d - kAce * (T - t) * (T - t) / 2;
  return *v = top, kAce * a * a / 2 + top * (t - a);
}
}  // namespace
bool Tren::begin(const WorldData* w, const Assets* c) {
  w_ = w, dentro_ = c->find("tren_dentro");
  cabina_[0] = c->find("tren_punta"), coche_[0] = c->find("tren_coche"), cabina_[1] = c->find("tren_punta2"), coche_[1] = c->find("tren_coche2");
  npv_ = 0;
  for (int i = 0; i < w->nvia && npv_ < kVias; ++i) {   // la primera es el ramal: baja, entra y es tambien la via del medio
    if (i == 0 || w->via[i].s < w->via[i - 1].s) pv_[npv_++].a = i;
    pv_[npv_ - 1].b = i, pv_[npv_ - 1].largo = w->via[i].s;
  }
  largo_ = w->rail[w->nrail - 1].s;
  n_ = std::min(w->nstation, 16);
  for (int i = 0; i < n_; ++i) para_[i] = w->station[i].s + w->station[i].anden;   // el centro del anden, que no siempre es el de la cubierta
  std::sort(para_, para_ + n_);
  float t = 0;
  for (int i = 0; i < n_; ++i) llega_[i] = t, t += kParada + (i + 1 < n_ ? tiempo(para_[i + 1] - para_[i]) : 0);
  tramo_ = t, vuelta_ = 2 * t;                   // ida y vuelta
  return cabina_[0] && coche_[0] && cabina_[1] && coche_[1] && dentro_ && n_ >= 2;
}
Tren::Via Tren::at(float s, float lat) const {
  s = clampf(s, 0, largo_ - .01f);
  int i = std::min(w_->nrail - 2, (int)(s / 24.f));
  while (i > 0 && w_->rail[i].s > s) --i;
  while (i + 2 < w_->nrail && w_->rail[i + 1].s < s) ++i;
  const WRail &a = w_->rail[i], &b = w_->rail[i + 1], &z = w_->rail[i + 2 < w_->nrail ? i + 2 : i + 1], &o = w_->rail[i ? i - 1 : 0];
  const float t = (s - a.s) / fmaxf(b.s - a.s, .1f);
  const V3 u{b.x - a.x, b.y - a.y, b.z - a.z}, p{b.x - o.x, b.y - o.y, b.z - o.z}, q{z.x - a.x, z.y - a.y, z.z - a.z};
  const V3 d = norm(lerp(norm(p), norm(q), t));   // sin esquinas entre tramos
  (void)u;
  return {{a.x + (b.x - a.x) * t + d.z * lat, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t - d.x * lat}, d};
}
// Horario fijo: cada tren da la vuelta completa y vuelve a empezar
float Tren::donde(int k, int* dir, float* v) const {
  float t = fmodf(t_ + vuelta_ * (float)k / kTrenes, vuelta_), sp = 0;
  *dir = t < tramo_ ? 1 : -1;
  if (t >= tramo_) t = vuelta_ - t;              // la vuelta es la ida al reves
  int i = n_ - 1;
  while (i > 0 && llega_[i] > t) --i;
  const float in = t - llega_[i];
  const float s = in < kParada || i + 1 >= n_ ? para_[i] : para_[i] + avance(para_[i + 1] - para_[i], in - kParada, &sp);
  if (v) *v = sp;
  return s;
}
const char* Tren::nombre(int e) const { return w_->str(w_->station[e].name); }
int Tren::numero(const char* n) const {
  for (int i = 0; i < n_; ++i) if (const char* q = nombre(i); !strcmp(q, n) || (strlen(q) > strlen(n) && !strcmp(q + strlen(q) - strlen(n), n))) return i;
  return -1;
}
V3 Tren::entrada(int e, float* yaw) const {
  const V3 p = vi::entradaDe(e, 0);
  if (yaw) { const WStation& q = w_->station[e]; *yaw = atan2f(p.x - q.x, p.z - q.z); }
  return p;
}
V3 Tren::llegada(int e, int dir, float* yaw) const {
  const vi::Anden a = vi::andenDe(e);
  const Via v = at(para_[e], 0);
  const float z = (float)dir * (vi::kBorde + 1.5f);
  if (yaw) *yaw = atan2f(v.d.z * (float)dir, -v.d.x * (float)dir);   // de espaldas a la via
  return a.world({a.A, a.R, z});
}
bool Tren::enAnden(int e, V3 p) const {
  const vi::Anden a = vi::andenDe(e);
  const V3 q = a.local(p);
  return fabsf(q.x - a.A) < a.H && fabsf(q.z) > vi::kBorde - .3f && fabsf(q.z) < 9 && fabsf(p.y - a.R) < 1.3f;
}
int Tren::estacion(V3 p) const {
  for (int i = 0; i < n_; ++i) {
    const WStation& q = w_->station[i];
    if (fabsf(q.x - p.x) > 125 || fabsf(q.z - p.z) > 125) continue;
    if (enAnden(i, p)) return i;
    for (int k = 0, n = vi::entradas(i); k < n; ++k) if (const V3 e = vi::entradaDe(i, k); fabsf(p.y - e.y) < 2.5f && (p.x - e.x) * (p.x - e.x) + (p.z - e.z) * (p.z - e.z) < 3.6f * 3.6f) return i;
  }
  return -1;
}
void Tren::sube(int from, int to) {
  from_ = from, to_ = to, dir_ = w_->station[to].s > w_->station[from].s ? 1 : -1;
  s_ = para_[from] + (float)dir_ * kLargo * .5f, v_ = 0, espera_ = 2.2f, modo_ = Dentro, llego_ = saliendo_ = false;
  yaw_ = 0, pitch_ = -.05f;
}
float Tren::falta() const { return fabsf(para_[to_] + (float)dir_ * kLargo * .5f - s_); }
// Sentado junto a la ventana. La vista se mueve con el raton; el mundo se carga por donde va el tren
void Tren::lleva(Session& S, float dt, const Input& in) {
  const float left = falta(), stop = v_ * v_ / (2 * kAce);
  if (espera_ > 0) espera_ -= dt, v_ = 0;
  else v_ = left <= stop + .3f ? fmaxf(.25f, v_ - kAce * dt) : fminf(kVel, v_ + kAce * dt);
  s_ += (float)dir_ * v_ * dt;
  marcha = v_ / kVel, sonando = true;
  const bool ya = (in.hit(A_USE) || in.hit(A_OK)) && espera_ <= 0;
  if ((left < .6f || ya) && !saliendo_) {        // llega, o se da por hecho el resto del camino
    const bool encargo = pide_ >= 0;
    saliendo_ = true, llego_ = to_ == pide_ || pide_ < 0;
    if (ya) S.weather.setHour(S.weather.hour() + left / 17 / 60);
    if (llego_) pide_ = -1;
    float y;
    const V3 e = encargo ? entrada(to_, &y) : llegada(to_, dir_, &y);   // en una mision, ya en la calle; por gusto, en el anden
    S.go(Session::Go::Place, -1, e + V3{0, .5f, 0}, encargo ? y + PI : y);
  }
  const float coche = s_ - (float)dir_ * kCoche * 1.5f;   // en el segundo coche
  const Via v = at(coche, kVia * (float)dir_);
  const V3 f = v.d * (float)dir_, r{f.z, 0, -f.x};
  yaw_ = clampf(yaw_ - in.lookX, -1.5f, 1.5f), pitch_ = clampf(pitch_ - in.lookY, -.6f, .5f);
  const V3 eye = v.p + V3{0, kPiso + 1.32f, 0} + r * .75f + f * 1.4f + V3{0, .006f * sinF(t_ * 9) * marcha, 0};
  const float a = atan2f(r.x, r.z) + yaw_ - .32f;  // hacia fuera y algo hacia delante
  Camera& c = S.cam.manual;
  c.eye = eye, c.at = eye + V3{sinF(a) * cosF(pitch_), sinF(pitch_), cosF(a) * cosF(pitch_)}, c.fovY = 58, c.zNear = .1f, c.zFar = 1100;
  S.cam.forced = true, S.cam.yaw = a;
  S.player.p = v.p + V3{0, kPiso, 0}, S.player.v = f * v_, S.player.yaw = atan2f(f.x, f.z);
}
// Cada coche se apoya en sus dos bogies: en las curvas gira entero, como los de verdad. k: 0 la cabeza, kCoches - 1 la cola
void Tren::coche(Gfx& g, const WorldView& w, const Via& a, const Via& b, int dir, bool rojo, int k, float d) const {
  const bool punta = k == 0, cola = k == kCoches - 1;
  const V3 z = norm(a.p - b.p) * (cola ? -(float)dir : (float)dir), x = norm(cross({0, 1, 0}, z)), y = cross(z, x), m = (a.p + b.p) * .5f + V3{0, .35f, 0};
  if (!g.visible(m + V3{0, 2, 0}, 10)) return;
  M4 M;
  M.m[0] = x.x, M.m[1] = x.y, M.m[2] = x.z, M.m[4] = y.x, M.m[5] = y.y, M.m[6] = y.z, M.m[8] = z.x, M.m[9] = z.y, M.m[10] = z.z, M.m[12] = m.x, M.m[13] = m.y, M.m[14] = m.z;
  g.draw((punta || cola ? cabina_ : coche_)[rojo]->pick(d / w.lod()), M, nullptr, false, nullptr, 0, w.night() > .3f ? 30 : 0);
}
Tren::Via Tren::enPatio(int v, float s) const {
  int i = pv_[v].a;
  while (i + 2 <= pv_[v].b && w_->via[i + 1].s < s) ++i;
  const WRail &a = w_->via[i], &b = w_->via[i + 1];
  const float t = clampf((s - a.s) / fmaxf(b.s - a.s, .1f), 0, 1);
  return {{mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t)}, norm(V3{b.x - a.x, b.y - a.y, b.z - a.z})};
}
// Los que descansan en el patio: de dia tres, de noche casi todos. Cada uno en su via, contra el tope
void Tren::patio(Gfx& g, const WorldView& w) const {
  const V3 e = w.eye();
  const float n = w.night();
  for (int v = 0; v < npv_; ++v) {
    if (v % 2 && n < .5f) continue;
    const bool rojo = v == 3;
    const float L = rojo ? 17.8f : kCoche, fin = pv_[v].largo - 9;
    if (pv_[v].largo < L * kCoches + 60) continue;
    for (int c = 0; c < kCoches; ++c) {
      const float s = fin - ((float)c + .5f) * L;
      const Via a = enPatio(v, s + 6.1f), b = enPatio(v, s - 6.1f);
      const float d = len(a.p - e);
      if (d < 620) coche(g, w, a, b, 1, rojo, c, d);
    }
  }
}
void Tren::draw(Gfx& g, const WorldView& w, People& people) {
  const V3 e = w.eye();
  if (!viaja()) sonando = false, marcha = 0;
  if (npv_ && fabsf(w_->via[0].x - e.x) < 1100 && fabsf(w_->via[0].z - e.z) < 1100) patio(g, w);
  for (int k = 0; k < kTrenes; ++k) {
    const bool rojo = ansaldo(k);
    const float L = rojo ? 17.8f : kCoche;
    int dir;
    float v;
    const float s = donde(k, &dir, &v), mid = s;   // parado, el centro del tren queda en el centro del anden
    if (modo_ == Dentro && dir == dir_ && fabsf(mid - s_) < kLargo * 1.6f) continue;   // no se atraviesa con el del protagonista
    const Via q = at(mid, 0);
    const float d = len(q.p - e);
    if (d > 620) continue;
    if (d < 90 && v > 2) sonando = true, marcha = fmaxf(marcha, (1 - d / 90) * v / kVel);
    for (int c = 0; c < kCoches; ++c) {
      const float at0 = mid + (float)dir * ((float)(kCoches - 1) * .5f - (float)c) * L;
      const float dc = len(at(at0, kVia * (float)dir).p - e);
      coche(g, w, at(at0 + 6.1f, kVia * (float)dir), at(at0 - 6.1f, kVia * (float)dir), dir, rojo, c, dc);
      if (w.night() > .3f && (c == 0 || c == kCoches - 1)) {   // faros delante, pilotos detras
        const Via f = at(at0 + (float)dir * (c ? -1.f : 1.f) * L * .5f, kVia * (float)dir);
        const V3 r{f.d.z, 0, -f.d.x};
        for (float o : {.8f, -.8f}) const_cast<WorldView&>(w).halo(f.p + r * o + V3{0, 1.5f, 0}, c ? .7f : 1.6f, .9f, c ? HC_RED : HC_WHITE);
      }
    }
  }
  if (modo_ == Dentro) {
    for (int c = 0; c < kCoches; ++c) {
      const float at0 = s_ - (float)dir_ * ((float)c + .5f) * kCoche;
      const Via a = at(at0 + 6.1f, kVia * (float)dir_), b = at(at0 - 6.1f, kVia * (float)dir_);
      if (c != 1) { coche(g, w, a, b, dir_, false, c, 30); continue; }
      const V3 z = norm(a.p - b.p) * (float)dir_, x = norm(cross({0, 1, 0}, z)), y = cross(z, x), m = (a.p + b.p) * .5f + V3{0, .35f, 0};
      M4 M;
      M.m[0] = x.x, M.m[1] = x.y, M.m[2] = x.z, M.m[4] = y.x, M.m[5] = y.y, M.m[6] = y.z, M.m[8] = z.x, M.m[9] = z.y, M.m[10] = z.z, M.m[12] = m.x, M.m[13] = m.y, M.m[14] = m.z;
      g.draw(*dentro_->lod[0], M, nullptr, false, nullptr, 0, 40);
      // Pasajeros: sentados enfrente y de pie, agarrados
      static const struct { float x, z, yaw; bool sit; } P[9] = {{-1.05f, 3.2f, 1.57f, true}, {-1.05f, 2.5f, 1.57f, true}, {-1.05f, .4f, 1.57f, true}, {-1.05f, -1.6f, 1.57f, true}, {1.05f, 4.4f, -1.57f, true}, {1.05f, -1.2f, -1.57f, true}, {-.2f, 5.6f, 2.6f, false}, {.3f, -3.2f, .4f, false}, {-.4f, -4.4f, 1.2f, false}};
      for (int i = 0; i < 9; ++i) {
        const Look l = folkLook(7000u + (uint32_t)(i * 13 + from_ * 101), false);
        const M4 q = M * translate({P[i].x, kPiso - .35f - (P[i].sit ? .02f : 0), P[i].z}) * rotY(P[i].yaw);
        people.draw(g, w, l, P[i].sit ? seated(t_ + (float)i, 0, false, .42f) : idlePose(t_ + (float)i * 1.7f, 7000u + (uint32_t)i, false), q, 40, false);
      }
    }
  }
  andenes(g, w, people);
}
// Quien espera en los andenes: solo cuando se esta cerca y a su altura
void Tren::andenes(Gfx& g, const WorldView& w, People& people) const {
  const V3 e = w.eye();
  for (int i = 0; i < n_; ++i) {
    const Via c = at(para_[i], 0);
    if (len(c.p - e) > 85 || e.y < c.p.y - 1) continue;
    for (int k = 0; k < 12; ++k) {
      const uint32_t h = vi::hash((uint32_t)(i * 31 + k), (uint32_t)(t_ / 90));
      const float side = k & 1 ? 1.f : -1.f, at0 = para_[i] + (float)(h % 84) - 42;
      const Via v = at(at0, side * (4.7f + (float)(h >> 8 & 7) * .24f));
      const V3 p = v.p + V3{0, kPiso + .02f, 0};
      if (len(p - e) > 42 || !g.visible(p + V3{0, 1, 0}, 1)) continue;
      if (float h; !vi::suelaMetro(p.x, p.z, p.y, h) || fabsf(h - p.y) > .3f) continue;   // ahi baja una escalera
      people.simple = len(p - e) > 12;
      people.draw(g, w, folkLook(h, false), idlePose(t_ + (float)k, h, false), translate(p) * rotY(atan2f(-v.d.z * side, v.d.x * side)), 20, false);
    }
  }
}
}  // namespace gp4
