#include "game/traffic/pasaje.h"
#include <algorithm>
#include <cstring>
#include <new>
#include "game/session.h"
#include "src/metro.h"
namespace gp4 {
using namespace vagon;
namespace {
inline float rumbo(const M4& m) { return atan2f(m.m[8], m.m[10]); }
inline float vuelta(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
inline float dxz(V3 a, V3 b) { const float x = a.x - b.x, z = a.z - b.z; return sqrtf(x * x + z * z); }
constexpr float kFuera = 2.55f;                  // en los ejes del coche, un paso dentro del anden
constexpr int kPie = 40;                         // desde aqui, `sitio` es una barra
}  // namespace
bool Pasaje::begin(Tren* t) {
  t_ = t;
  if (!v_ && !(v_ = (Viajero*)bigAlloc(sizeof(Viajero) * kMax))) return false;
  for (int i = 0; i < kMax; ++i) new (v_ + i) Viajero;
  return est_ = -1, cuenta = {}, true;
}
const char* Pasaje::carga(FileSystem& fs, const char* path) {
  const int64_t size = fs.size(path);
  if (size < 16 || size > 1 << 16) return "Falta metro.bin";
  if (!mem_ && !(mem_ = (uint8_t*)bigAlloc((size_t)size))) return "No hay memoria para los viajeros";
  const int f = fs.open(path, false);
  const bool ok = f >= 0 && fs.read(f, 0, mem_, (uint32_t)size) == (int32_t)size;
  if (f >= 0) fs.close(f);
  const uint32_t* h = (const uint32_t*)mem_;     // "MTR1", suma, estaciones, puntos; por camino, primero y cuantos; puntos
  if (!ok || h[0] != 0x3152544D || crc32(mem_ + 8, (size_t)size - 8) != h[1] || h[2] != (uint32_t)t_->estaciones() || 16 + h[2] * 4 * kCaminos * 2 + h[3] * 6 > size) { memset(mem_, 0, 16); return "metro.bin está dañado"; }
  return nullptr;
}
Pasaje::Camino Pasaje::camino(int e, int lado, int k) const {
  const uint32_t* h = (const uint32_t*)mem_;
  if (!h || !h[0] || e < 0 || e >= (int)h[2]) return {nullptr, 0};
  const uint16_t* q = (const uint16_t*)(h + 4) + (e * 2 + (lado > 0)) * kCaminos * 2 + k * 2;
  return {(const int16_t(*)[3])(mem_ + 16 + h[2] * 4 * kCaminos * 2) + q[0], q[1]};
}
void Pasaje::vacia() { for (int i = 0; i < kMax; ++i) v_[i].st = Viajero::Libre, v_[i].vivo = -1; est_ = -1, prisa_ = 0; for (auto& v : activo_) v = 0; }
int Pasaje::libre() const { for (int i = 0; i < kMax; ++i) if (v_[i].st == Viajero::Libre) return i; return -1; }
float Pasaje::hora(const Tren&) const {
  auto p = [&](float c, float a) { const float x = (h_ - c) / a; return expf(-x * x); };
  return h_ < 5 || h_ > 23 ? .15f : clampf(.42f + .5f * p(7.3f, 1.4f) + .5f * p(18, 2.f) + .12f * p(13, 1.6f), 0, 1) * fminf(1, .25f + densidad * .75f);
}
int Pasaje::destinoDe(int e, int dir, uint32_t h) const {
  const int n = t_->estaciones(), quedan = dir > 0 ? n - 1 - e : e;
  if (quedan <= 0) return e;
  const int a = 1 + (int)(h % 97 % (uint32_t)quedan), b = 1 + (int)(h / 97 % 89 % (uint32_t)std::min(quedan, 9));   // unos van lejos; los mas, a menos de nueve
  return e + dir * (h >> 20 & 3 ? b : a);
}
bool Pasaje::ocupante(const Tren& t, int k, int c, int s, int e, int dir, Plaza& p) const {
  const int n = t.estaciones(), j = dir > 0 ? e : n - 1 - e;   // tramos ya hechos
  const float llena = hora(t);
  uint32_t h = vi::hash((uint32_t)(k * 251 + c * 41 + s), dir > 0 ? 7u : 9u);
  for (int at = 0; at <= j;) {
    h = vi::hash(h, (uint32_t)at);
    if ((float)(h & 255) * (1 / 255.f) > llena * (at < 2 ? .6f : .95f)) { at += 1 + (int)(h >> 8 & 3); continue; }   // nadie se sienta durante unas estaciones
    const int l = 2 + (int)(h >> 12) % 8;
    if (at + l > j) { const int b = std::min(at + l, n - 1); return p = {(int8_t)(dir > 0 ? at : n - 1 - at), (int8_t)(dir > 0 ? b : n - 1 - b), h | 1u}, true; }
    at += l;
  }
  return false;
}
V3 Pasaje::deSitio(int k) const {
  if (k < kPie) { const Sitio s = sitio(k); return {s.x, kPiso, s.z}; }
  const Sitio b = barra(k - kPie);
  return {b.x + (b.x > 0 ? -.34f : b.x < 0 ? .34f : .30f), kPiso, b.z};
}
bool Pasaje::ocupado(int vivo, int c, int s) const {
  for (int i = 0; i < kMax; ++i) { const Viajero& q = v_[i]; if (q.sitio == s && q.vivo == vivo && q.coche == c && (q.st == Viajero::Busca || q.st == Viajero::Sentado || q.st == Viajero::DePie)) return true; }
  return false;
}
int Pasaje::plaza(int vivo, int c, const Viajero& q) const {
  const bool punta = c == 0, cola = c == kCoches - 1;
  int best = -1;
  float bd = 1e9f;
  for (int k = 0; k < kPie + kBarras; ++k) {
    if (k >= 2 * kFila && k < kPie) continue;
    const V3 a = deSitio(k);
    if ((punta && a.z > kCabina - .2f) || (cola && a.z < -kCabina + .2f) || ocupado(vivo, c, k)) continue;
    if (t_->abordo_ == vivo && t_->coche_ == c && (t_->asiento_ == k || dxz(a, t_->loc_) < .5f)) continue;
    float d = fabsf(a.z - q.p.z) + (k >= kPie ? 9 : 0) + (k < kPie && reservado(k) ? 4 : 0);   // de pie, solo si no hay asiento; los reservados, los ultimos
    d += 1.5f * vi::hash01(q.quien, (uint32_t)k);
    if (d < bd) bd = d, best = k;
  }
  return best;
}
bool Pasaje::enUmbral(int vivo) const {
  for (int i = 0; i < kMax; ++i) if (const Viajero& q = v_[i]; (q.st == Viajero::Entra || q.st == Viajero::Cruza) && q.vivo == vivo && q.p.x > 1.02f && q.p.x < 1.72f) return true;
  return false;
}
void Pasaje::choca(int vivo, int c, V3& q, float r) const {
  for (int i = 0; i < kMax; ++i) {
    const Viajero& o = v_[i];
    if (!o.dentro() || o.vivo != vivo || o.coche != c || o.st == Viajero::Sentado || o.v > .15f) continue;   // quien camina se aparta el: no lo empuja
    const float x = q.x - o.p.x, z = q.z - o.p.z, d2 = x * x + z * z, R = r + .17f;
    if (d2 >= R * R || d2 < 1e-6f) continue;
    const float d = sqrtf(d2), m = fminf(R - d, .04f);   // poco a poco, sin tirones
    q.x += x / d * m, q.z += z / d * m;
  }
}
M4 Pasaje::marco(const Viajero& q) const {
  if (q.dentro()) return t_->vivo_[q.vivo].m[q.coche] * translate(q.p) * rotY(q.yaw);
  const vi::Anden a = vi::andenDe(q.est);
  const V3 w = a.world({q.p.x, a.o.y + q.p.y, q.p.z});
  return translate(w) * rotY(q.yaw + atan2f(-a.uz, a.ux));
}
void Pasaje::aCoche(Viajero& q, int vivo, int c) {
  const M4 m = marco(q);
  q.vivo = (int8_t)vivo, q.coche = (int8_t)c;
  const Tren::Vivo& v = t_->vivo_[vivo];
  const V3 p = v.i[c].point(m.pos()), o = q.p;
  const float y = vuelta(rumbo(m) - rumbo(v.m[c]));
  q.body.carga(p - o, vuelta(y - q.yaw)), q.p = p, q.yaw = y;
}
void Pasaje::aAnden(Viajero& q) {
  const M4 m = marco(q);
  const vi::Anden a = vi::andenDe(q.est);
  V3 p = a.local(m.pos());
  p.y -= a.o.y;
  const float y = vuelta(rumbo(m) - atan2f(-a.uz, a.ux));
  q.body.carga(p - q.p, vuelta(y - q.yaw)), q.p = p, q.yaw = y, q.vivo = -1;
}
// La cola de cada puerta: dos filas, una a cada lado del vano, que queda libre para quien baja
V3 Pasaje::cola(const Viajero& q) const {
  const int k = t_->siguiente(q.est, q.lado);
  const float s = t_->para(q.est) + (float)q.lado * ((2.5f - (float)q.coche) * Tren::paso(k) + kPuerta[q.puerta]), x = -(s - t_->w_->station[q.est].s);
  return {x + (q.cola & 1 ? 1.f : -1.f) * (1.0f + .12f * vi::hash01(q.quien, 3)), 1.05f, (float)q.lado * (vi::kBorde + 1.0f + .72f * (float)(q.cola >> 1))};
}
bool Pasaje::cabe(const Viajero& q) const {
  const vi::Anden a = vi::andenDe(q.est);
  const V3 c = cola(q);
  V3 w = a.world({c.x, a.R, c.z}), o = w;
  if (fabsf(vi::mundo->ground(w.x, w.z, a.R) - a.R) > .1f) return false;
  return !vi::mundo->collide(w, .2f, 1.7f) || dxz(w, o) < .03f;
}
void Pasaje::pideCola(Viajero& q, int i) {       // el primer puesto libre de su puerta
  for (q.cola = 0; q.cola < 8; ++q.cola) {
    bool no = false;
    for (int o = 0; o < kMax && !no; ++o) no = o != i && v_[o].st == Viajero::Espera && v_[o].est == q.est && v_[o].lado == q.lado && v_[o].coche == q.coche && v_[o].puerta == q.puerta && v_[o].cola == q.cola;
    if (!no && cabe(q)) return;
  }
  q.cola = 0;
}
void Pasaje::porAnden(Viajero& q, V3 a, float v, float dt) {
  const float z = (float)q.lado * (vi::kBorde + .72f);
  // Primero a la franja, luego a lo largo y al final a su sitio: en diagonal se meteria por el hueco de una escalera
  if (fabsf(a.x - q.p.x) > .25f) anda(q, {fabsf(q.p.z - z) > .12f ? q.p.x : a.x, 0, z}, v, dt); else anda(q, a, v, dt);
}
void Pasaje::anda(Viajero& q, V3 a, float v, float dt) {
  const V3 d{a.x - q.p.x, 0, a.z - q.p.z};
  const float l = sqrtf(d.x * d.x + d.z * d.z);
  float w = l < .02f ? 0 : fminf(v, l / fmaxf(dt, 1e-3f));
  // Alguien justo delante: espera un momento, y si no se quita, pasa de lado
  if (w > 0 && q.tapado < 1.6f) {
    const float ux = d.x / l, uz = d.z / l;
    bool para = false;
    for (int i = 0; i < kMax && !para; ++i) {
      const Viajero& o = v_[i];
      if (&o == &q || o.st == Viajero::Libre || o.st == Viajero::Sentado || o.dentro() != q.dentro() || (q.dentro() ? o.vivo != q.vivo || o.coche != q.coche : o.est != q.est)) continue;
      const float x = o.p.x - q.p.x, z = o.p.z - q.p.z, al = x * ux + z * uz;
      para = al > .05f && al < .62f && fabsf(x * uz - z * ux) < .30f && fabsf(o.p.y - q.p.y) < 1 && (o.v < .2f || o.quien < q.quien);
    }
    if (!para) {                                 // ni atraviesa al jugador
      const V3 j = q.dentro() ? t_->vivo_[q.vivo].i[q.coche].point(jugador_) : V3{1e9f, 0, 0};
      if (q.dentro()) { const float x = j.x - q.p.x, z = j.z - q.p.z, al = x * ux + z * uz; para = al > 0 && al < .6f && fabsf(x * uz - z * ux) < .34f && fabsf(j.y - q.p.y) < 1; }
    }
    if (para) {
      w = 0, q.tapado += dt;
      if (q.dentro() && fabsf(uz) > .7f && q.tapado > .4f) q.p.x = clampf(q.p.x + (q.quien & 1 ? .5f : -.5f) * dt, -.55f, .55f);   // por el pasillo, a un lado
    } else q.tapado = fmaxf(0, q.tapado - dt * 2);
  } else if (q.tapado > 0) { if ((q.tapado += dt) > 2.6f) q.tapado = 0; }
  q.v += clampf(w - q.v, -6 * dt, 4 * dt);
  const float k = l > 1e-4f ? fminf(1, q.v * dt / l) : 0;
  q.p.x += d.x * k, q.p.z += d.z * k;
  if (l > .12f) q.yaw = vuelta(q.yaw + clampf(vuelta(atan2f(d.x, d.z) - q.yaw), -7 * dt, 7 * dt));
  q.body.set(q.v > .08f ? Anim::Move : Anim::Idle);
}
bool Pasaje::paso(Session& S, Viajero& q, float dt) {
  using St = Viajero::St;
  q.t += dt;
  const float ritmo = (1.15f + .45f * vi::hash01(q.quien, 11)) * q.prisa;
  const Tren::Vivo* V = q.vivo >= 0 ? t_->vivo_ + q.vivo : nullptr;
  if (V && V->k < 0) return false;
  auto mira = [&](float y) { q.yaw = vuelta(q.yaw + clampf(vuelta(y - q.yaw), -5 * dt, 5 * dt)); };
  // Por dentro del vagon: del sitio al pasillo, por el pasillo, y a su sitio
  auto vagon_ = [&](V3 a, float v) {
    const float dz = fabsf(a.z - q.p.z), eje = clampf(q.p.x, -.16f, .16f);
    if (dz > .45f && fabsf(q.p.x) > .45f && fabsf(q.p.x) < 1.2f) anda(q, {eje, 0, q.p.z + (a.z > q.p.z ? .2f : -.2f)}, v, dt);
    else if (dz > .45f) anda(q, {eje, 0, a.z}, v, dt);
    else anda(q, a, v, dt);
    return dxz(a, q.p) < .09f;
  };
  switch (q.st) {
    case St::Llega: {
      const Camino c = camino(q.est, q.lado, q.camino);
      if (q.paso < c.n) {
        const V3 a = c.punto(q.paso);
        const float lat = .15f * (vi::hash01(q.quien, 5) - .5f);
        anda(q, {a.x + lat, 0, a.z + lat}, ritmo, dt);
        if (dxz(a, q.p) < .19f) ++q.paso;
        break;
      }
      // En el anden: la puerta que mas le conviene, cerca de por donde mira el jugador para que se vea trabajar la estacion
      const vi::Anden an = vi::andenDe(q.est);
      const V3 j = an.local(jugador_);
      const bool cerca = fabsf(j.x - an.A) < an.H + 12;
      const float x = clampf(cerca && vi::hash01(q.quien, 21) < .7f ? j.x + 34 * (vi::hash01(q.quien, 22) - .5f) : an.A + 2 * an.H * (vi::hash01(q.quien, 23) - .5f), an.A - 49, an.A + 49);
      const float u = (-(x) + t_->w_->station[q.est].s - t_->para(q.est)) * (float)q.lado;   // hacia la cabeza del tren
      q.coche = (int8_t)std::clamp((int)floorf(3 - u / kPaso), 0, kCoches - 1);
      q.puerta = (int8_t)vano(u - (2.5f - (float)q.coche) * kPaso);
      pideCola(q, (int)(&q - v_));
      q.st = St::Espera, q.t = 0, ++cuenta.llegan;
      break;
    }
    case St::Espera: {
      const V3 a = cola(q);
      porAnden(q, a, ritmo, dt);
      if (dxz(a, q.p) < .25f) mira(q.lado > 0 ? PI : 0), q.v *= .5f;
      int iv = -1;
      for (int j = 0; j < Tren::kVivos; ++j) if (const Tren::Vivo& v = t_->vivo_[j]; v.k >= 0 && v.f.en >= 0 && v.f.est == q.est && v.f.dir == q.lado && v.f.prox != v.f.est) iv = j;
      if (iv < 0) break;
      const Tren::Vivo& v = t_->vivo_[iv];
      if (v.abre < .9f || v.f.en < 2.0f || v.f.en > t_->parada - 5.0f + .2f || dxz(a, q.p) > 1.2f) break;
      bool espera = false;                       // primero salen los de dentro; y se entra de uno en uno
      for (int i = 0; i < kMax && !espera; ++i) {
        const Viajero& o = v_[i];
        if (&o == &q) continue;
        if (o.dentro() && o.vivo == iv && o.coche == q.coche && o.puerta == q.puerta && ((o.st == St::Sale && o.destino == v.f.est) || o.st == St::Cruza || (o.st == St::Entra && o.p.x > 1.15f))) espera = true;
        if (o.st == St::Espera && o.est == q.est && o.lado == q.lado && o.coche == q.coche && o.puerta == q.puerta && o.cola < q.cola && dxz(o.p, cola(o)) < 1.2f) espera = true;
      }
      const V3 j = v.i[q.coche].point(jugador_);
      if (fabsf(j.z - kPuerta[q.puerta]) < .5f && j.x > .9f && j.x < 2.3f && fabsf(j.y - kPiso) < 1) espera = true;   // el jugador esta en la puerta
      if (espera || plaza(iv, q.coche, q) < 0) break;
      aCoche(q, iv, q.coche), q.st = St::Entra, q.t = 0;
      break;
    }
    case St::Entra: {
      const float z = kPuerta[q.puerta];
      if (q.p.x > 1.30f && (V->f.en < 0 || V->abre < .8f || V->f.puertas == Puertas::Cerrando)) { q.est = V->f.est, aAnden(q), q.st = St::Espera; break; }   // no le ha dado tiempo: al siguiente
      if (q.p.x > 1.7f && fabsf(q.p.z - z) > .30f) anda(q, {fmaxf(1.95f, q.p.x - .3f), 0, z}, ritmo * 1.1f, dt);
      else anda(q, {.50f, 0, z}, ritmo * 1.15f, dt);
      if (q.p.x < .85f) {
        q.sitio = (int8_t)plaza(q.vivo, q.coche, q), q.st = St::Busca, q.t = 0, ++cuenta.suben;
        q.origen = V->f.est, q.destino = (int8_t)destinoDe(V->f.est, V->f.dir, vi::hash(q.quien, 31));
        if (q.sitio < 0) q.sitio = kPie + 8 + q.puerta;
      }
      break;
    }
    case St::Busca: {
      V3 a = deSitio(q.sitio);
      if (q.sitio < kPie) a.x += a.x > 0 ? -kSeatBack : kSeatBack;
      if (q.t > 1 && t_->abordo_ == q.vivo && t_->coche_ == q.coche && t_->asiento_ == q.sitio) { q.sitio = (int8_t)plaza(q.vivo, q.coche, q); if (q.sitio < 0) q.sitio = kPie + 8 + q.puerta; break; }   // se lo han quitado
      if (!vagon_(a, ritmo * .85f) && q.t < 25) break;
      if (q.sitio < kPie) q.st = St::Sentado, q.p = deSitio(q.sitio), q.body.carga(q.p - a, 0), q.yaw = q.p.x > 0 ? -PI / 2 : PI / 2, q.body.set(Anim::Sit), ++cuenta.sentados;
      else q.st = St::DePie, ++cuenta.depie;
      q.v = 0, q.t = 0;
      break;
    }
    case St::Sentado: case St::DePie: {
      const Tren::Ficha& f = V->f;
      if (q.st == St::DePie) { q.body.set(Anim::Idle), q.v = 0; if (q.t < 2) mira(vi::hash01(q.quien, 41) * 2 * PI); }
      // Se levanta un poco antes de llegar; si es la ultima, todos
      const float antes_ = 9 + 7 * vi::hash01(q.quien, 42);
      const bool aqui = f.en >= 0 && f.est == q.destino, pronto = f.en < 0 && f.prox == q.destino && f.falta < antes_;
      if (!aqui && !pronto && f.servicio) break;
      if (q.st == St::Sentado) { const V3 a{q.p.x > 0 ? q.p.x - kSeatBack : q.p.x + kSeatBack, q.p.y, q.p.z}; q.body.carga(a - q.p, 0), q.p = a; }
      q.puerta = (int8_t)vano(q.p.z), q.st = St::Sale, q.sitio = -1, q.t = 0;
      q.cola = 0;
      for (int i = 0; i < kMax; ++i) if (const Viajero& o = v_[i]; &o != &q && o.st == St::Sale && o.vivo == q.vivo && o.coche == q.coche && o.puerta == q.puerta) ++q.cola;
      break;
    }
    case St::Sale: {
      const Tren::Ficha& f = V->f;
      const float z = kPuerta[q.puerta];
      const V3 a{.92f - .46f * (float)(q.cola >> 1), kPiso, z + (q.cola & 1 ? .30f : -.30f)};
      const bool llegado = vagon_(a, ritmo * .85f);
      if (llegado) mira(PI / 2);
      if (f.en >= 0 && (f.est == q.destino || f.prox == f.est) && V->abre > .88f && V->f.puertas != Puertas::Cerrando) {
        bool espera = false;
        for (int i = 0; i < kMax && !espera; ++i) if (const Viajero& o = v_[i]; &o != &q && o.vivo == q.vivo && o.coche == q.coche && o.puerta == q.puerta && o.dentro()) espera = (o.st == St::Cruza && o.p.x < 1.5f) || (o.st == St::Sale && o.destino == f.est && o.cola < q.cola);
        if (!espera && fabsf(q.p.z - z) < .75f) q.st = St::Cruza, q.t = 0;
      } else if (f.en < 0 && f.est == q.destino && f.prox != q.destino) q.destino = f.prox, ++cuenta.perdidos;   // se le ha pasado: baja en la siguiente
      break;
    }
    case St::Cruza: {
      const float z = kPuerta[q.puerta];
      if (q.p.x < 1.12f && fabsf(q.p.z - z) > .30f) anda(q, {.95f, 0, z}, ritmo, dt); else anda(q, {kFuera, 0, z + (q.cola & 1 ? .25f : -.25f)}, ritmo * 1.1f, dt);
      if (q.p.x < 1.9f) break;
      q.est = V->f.est, ++cuenta.bajan, cuenta.mal += q.est != q.destino && V->f.prox != V->f.est;
      aAnden(q), q.st = St::SeVa, q.t = 0, q.camino = (uint8_t)(camino(q.est, q.lado, 1).n && vi::hash01(q.quien, 51) < .5f);
      q.paso = (uint8_t)std::max(0, camino(q.est, q.lado, q.camino).n);
      break;
    }
    case St::SeVa: {
      const Camino c = camino(q.est, q.lado, q.camino);
      if (!c.n) return dxz(marco(q).pos(), ojo_) < 40 && q.t < 30;
      if (q.paso > 0) {
        const V3 a = c.punto(q.paso - 1);
        const float lat = .15f * (vi::hash01(q.quien, 5) - .5f);
        if (q.paso == c.n) porAnden(q, a, ritmo, dt); else anda(q, {a.x + lat, 0, a.z + lat}, ritmo, dt);
        if (dxz(a, q.p) < .19f) --q.paso;
        break;
      }
      // Ya en la vereda: sigue siendo la misma persona, ahora como un vecino mas
      ++cuenta.salen;
      const M4 m = marco(q);
      int hay = 0;
      for (const Ped& p : S.crowd.ped) hay += p.on;
      if (hay < S.crowd.limit && hay < Crowd::kMax - 2 && !S.onMission) if (const int i = S.crowd.script(q.look, m.pos(), rumbo(m)); i >= 0) S.crowd.dismiss(i);
      return false;
    }
    default: break;
  }
  // La cota del suelo, por donde se anda fuera del tren
  if (!q.dentro()) {
    const vi::Anden a = vi::andenDe(q.est);
    auto piso = [&](V3 p) { const V3 w = a.world(p); return vi::mundo->ground(w.x, w.z, a.o.y + q.p.y - .05f) - a.o.y; };
    float y = piso(q.p);
    if (fabsf(y - q.p.y) >= .96f && (q.st == St::Llega || q.st == St::SeVa)) {   // se ha salido un palmo de la escalera: la cota, la del centro de su camino
      const Camino c = camino(q.est, q.lado, q.camino);
      const int i = q.st == St::Llega ? q.paso : q.paso - 1, j = q.st == St::Llega ? i - 1 : i + 1;
      if (i >= 0 && j >= 0 && i < c.n && j < c.n) {
        const V3 A = c.punto(j), B = c.punto(i);
        const float ux = B.x - A.x, uz = B.z - A.z, t = clampf(((q.p.x - A.x) * ux + (q.p.z - A.z) * uz) / fmaxf(ux * ux + uz * uz, 1e-4f), 0, 1);
        const V3 m{A.x + ux * t, 0, A.z + uz * t};
        y = piso(m), q.p.x += clampf(m.x - q.p.x, -dt, dt), q.p.z += clampf(m.z - q.p.z, -dt, dt);
        if (dxz(B, q.p) < .3f && fabsf(y - q.p.y) >= .96f) y = B.y, q.p.y += clampf(y - q.p.y, -4 * dt, 4 * dt);
      }
    }
    if (fabsf(y - q.p.y) < .96f) q.p.y += clampf(y - q.p.y, -4 * dt, 4 * dt);
  } else if (q.p.x < 1.5f) q.p.y = kPiso; else q.p.y += clampf(kPiso - q.p.y, -dt, dt);
  return true;
}
void Pasaje::llena(int vivo) { activo_[vivo] = 0; }
void Pasaje::suelta(int vivo) {
  activo_[vivo] = 0;
  for (int i = 0; i < kMax; ++i) if (v_[i].dentro() && v_[i].vivo == vivo) v_[i].st = Viajero::Libre, v_[i].vivo = -1;
}
void Pasaje::puebla(Session& S, float dt) {
  using St = Viajero::St;
  // Vagones: los tres que quedan (o van a quedar, si el tren esta llegando) mas cerca del jugador, con la gente que ya llevaban
  struct C { float d; int8_t j, c; } o[Tren::kVivos * kCoches];
  int no = 0;
  for (int j = 0; j < Tren::kVivos; ++j) {
    const Tren::Vivo& v = t_->vivo_[j];
    if (v.k < 0) continue;
    const float queda = v.f.en < 0 && v.f.servicio && t_->abordo_ != j ? fabsf(t_->para(v.f.prox) - v.f.s) : 0;
    for (int c = 0; c < kCoches; ++c) {
      const V3 m = v.m[c].pos();
      const float ya = len(m - jugador_), luego = queda > 0 && queda < 130 ? len(m + V3{v.m[c].m[8], v.m[c].m[9], v.m[c].m[10]} * queda - jugador_) : ya;
      o[no++] = {t_->abordo_ == j ? ya * .5f : luego, (int8_t)j, (int8_t)c};   // los de su propio tren, antes que los del que se cruza
    }
  }
  std::sort(o, o + no, [](const C& a, const C& b) { return a.d < b.d; });
  for (int r = no; r-- > 0;) {                   // primero se sueltan los que sobran
    const C& a = o[r];
    if (!(activo_[a.j] >> a.c & 1) || (r < 4 && a.d < 40)) continue;
    activo_[a.j] &= (uint8_t)~(1 << a.c);
    for (int i = 0; i < kMax; ++i) if (v_[i].dentro() && v_[i].vivo == a.j && v_[i].coche == a.c) v_[i].st = St::Libre, v_[i].vivo = -1;
  }
  for (int r = 0; r < no && r < 3; ++r) {
    { const int j = o[r].j, c = o[r].c;
      const Tren::Vivo& v = t_->vivo_[j];
      if (o[r].d < 34 && !(activo_[j] >> c & 1) && v.f.servicio) {
        activo_[j] |= (uint8_t)(1 << c);
        int puestos = 0, libres = 0;
        for (int i = 0; i < kMax; ++i) libres += v_[i].st == St::Libre;
        const int tope = std::min(kCoche, libres - 14);
        const uint32_t h0 = vi::hash((uint32_t)v.k, (uint32_t)c);
        for (int u = 0; u < 2 * kFila && puestos < tope; ++u) {
          const int k = (int)((h0 + (uint32_t)u * 7u) % (2 * kFila));   // 7 y 38 no tienen divisores comunes: pasa por todos
          const V3 a = deSitio(k);
          Plaza p;
          if ((c == 0 && a.z > kCabina - .2f) || (c == kCoches - 1 && a.z < -kCabina + .2f) || ocupado(j, c, k) || !ocupante(*t_, v.k, c, k, v.f.est, v.f.dir, p) || (v.f.en >= 0 && p.baja == v.f.est)) continue;
          if (t_->abordo_ == j && t_->coche_ == c && t_->asiento_ == k) continue;
          const int i = libre();
          if (i < 0) break;
          Viajero& q = v_[i];
          q = Viajero{};
          q.st = St::Sentado, q.vivo = (int8_t)j, q.coche = (int8_t)c, q.sitio = (int8_t)k, q.lado = v.f.dir, q.origen = p.sube, q.destino = p.baja, q.quien = p.quien, q.look = folkLook(p.quien, (p.quien & 7) == 0);
          q.p = a, q.yaw = a.x > 0 ? -PI / 2 : PI / 2, q.t = 5, q.body.seed = p.quien, q.body.set(Anim::Sit), q.body.fade = 1;
          ++puestos;
        }
        const int pie = (int)((t_->carga(v.f) - .45f) * 9);
        for (int u = 0; u < pie && puestos < kCoche + 4; ++u) {
          const int k = kPie + (int)((h0 >> 3) + (uint32_t)u * 5u) % kBarras, i = libre();
          if (i < 0 || ocupado(j, c, k) || fabsf(deSitio(k).z) > kCabina - .3f) continue;
          Viajero& q = v_[i];
          q = Viajero{};
          q.quien = vi::hash(h0, (uint32_t)u + 900) | 1u;
          q.st = St::DePie, q.vivo = (int8_t)j, q.coche = (int8_t)c, q.sitio = (int8_t)k, q.lado = v.f.dir, q.origen = v.f.est, q.destino = (int8_t)destinoDe(v.f.est, v.f.dir, q.quien), q.look = folkLook(q.quien, false);
          q.p = deSitio(k), q.yaw = vi::hash01(q.quien, 41) * 2 * PI, q.t = 5, q.body.seed = q.quien;
        }
      }
    }
  }
  // La estacion: los que ya esperaban cuando se llega, y los que van viniendo de la calle
  int e = -1;
  for (int i = 0; i < t_->estaciones(); ++i) {
    const WStation& w = t_->w_->station[i];
    if (fabsf(w.x - jugador_.x) > 150 || fabsf(w.z - jugador_.z) > 150 || !vi::tieneObra(i)) continue;
    const vi::Anden a = vi::andenDe(i);
    const V3 q = a.local(jugador_);
    if (fabsf(q.x - a.A) < a.H + 42 && fabsf(q.z) < 48) e = i;
  }
  if (e != est_) {
    for (int i = 0; i < kMax; ++i) if (Viajero& q = v_[i]; q.st != St::Libre && !q.dentro() && q.est != e) q.st = St::Libre;
    est_ = e, nace_[0] = nace_[1] = 1;
    if (e >= 0 && S.inside() < 0) for (int l = 0; l < 2; ++l) {
      const int lado = l ? 1 : -1;
      float falta;
      t_->siguiente(e, lado, &falta);
      const int hay = std::min(8, (int)((float)t_->demanda(e, lado, h_) * densidad * clampf(t_->cada - falta, 0, 60) / 60 * .6f));
      for (int u = 0; u < hay; ++u) {
        const int i = libre();
        if (i < 0) break;
        Viajero& q = v_[i];
        q = Viajero{};
        q.quien = vi::hash(ids_++, (uint32_t)e) | 1u, q.look = folkLook(q.quien, (q.quien & 7) == 0), q.est = (int8_t)e, q.lado = (int8_t)lado, q.body.seed = q.quien;
        q.coche = (int8_t)(q.quien >> 4 & 3), q.coche = (int8_t)(1 + q.coche), q.puerta = (int8_t)(q.quien >> 7 & 3);
        pideCola(q, i);
        q.p = cola(q), q.yaw = lado > 0 ? PI : 0, q.st = St::Espera;
      }
    }
  }
  if (e < 0) return;
  for (int l = 0; l < 2; ++l) {
    const int lado = l ? 1 : -1, d = t_->demanda(e, lado, h_);
    if (d <= 0 || (nace_[l] -= dt) > 0) continue;
    nace_[l] = 60 / ((float)d * fmaxf(.1f, densidad) * .6f) * (.5f + vi::hash01(ids_, 61));
    int esperan = 0;
    for (int i = 0; i < kMax; ++i) esperan += !v_[i].dentro() && v_[i].lado == lado && (v_[i].st == St::Espera || v_[i].st == St::Llega);
    const int k = camino(e, lado, 1).n && (ids_ & 1) ? 1 : 0, i = libre();
    const Camino c = camino(e, lado, k);
    if (esperan > 13 || i < 0 || !c.n) continue;
    Viajero& q = v_[i];
    q = Viajero{};
    q.quien = vi::hash(ids_++, (uint32_t)e) | 1u, q.look = folkLook(q.quien, (q.quien & 7) == 0), q.est = (int8_t)e, q.lado = (int8_t)lado, q.camino = (uint8_t)k, q.body.seed = q.quien, q.p = c.punto(0);
    q.prisa = vi::hash01(q.quien, 62) < .15f ? 1.7f : 1;
    const V3 w = marco(q).pos();
    if (!negro_ && len(w - ojo_) < 38 && gfx_ && gfx_->visible(w + V3{0, 1, 0}, 1.2f) && S.col.ray(ojo_, w + V3{0, 1.5f, 0}) > .97f) { nace_[l] = .6f; continue; }   // nadie aparece a la vista: se vuelve a intentar
    q.st = St::Llega;
  }
}
void Pasaje::update(Session& S, float dt) {
  ojo_ = S.cam.camera().eye, jugador_ = S.player.pos(), gfx_ = S.r->gfx, h_ = S.weather.hour(), densidad = S.people01, negro_ = S.arriving() || S.fill;
  if (S.inside() >= 0) return;
  if ((prisa_ -= dt) <= 0) { const float d = .25f - prisa_; prisa_ = .25f, puebla(S, d); }
  const float h = fminf(dt, .15f);
  int turno = 0;
  for (int i = 0; i < kMax; ++i) {
    Viajero& q = v_[i];
    if (q.st == Viajero::Libre) continue;
    if (!paso(S, q, h)) { q.st = Viajero::Libre, q.vivo = -1; continue; }
    const V3 w = marco(q).pos();
    const float d = len(w - ojo_);
    const bool ve = d < 46 && gfx_->visible(w + V3{0, 1, 0}, 1.1f);
    // Sentados y quietos, de lejos, con la mitad de pasos: no se nota
    if (!ve || (d > 12 && q.v < .05f && ((++turno + i) & 1))) { q.body.visto = false; if (!ve) continue; }
    q.body.visto = ve;
    if (q.st != Viajero::Sentado) q.body.track(q.p, q.yaw, h);
    q.body.update(h, q.v);
  }
}
void Pasaje::draw(Gfx& g, const WorldView& w, People& people) {
  struct Q { float d; int16_t i; } o[kMax];
  int n = 0;
  const V3 e = w.eye();
  for (int i = 0; i < kMax; ++i) {
    if (v_[i].st == Viajero::Libre) continue;
    const V3 p = marco(v_[i]).pos();
    const float d = len(p - e);
    if (d > 46 || !g.visible(p + V3{0, .9f, 0}, 1.2f)) continue;
    o[n++] = {d, (int16_t)i};
  }
  std::sort(o, o + n, [](const Q& a, const Q& b) { return a.d < b.d; });
  const int luz = w.night() > .3f ? 34 : 14;
  for (int k = 0; k < n && k < 34; ++k) {        // los que no se dibujan quedan detras de otros treinta
    const Viajero& q = v_[o[k].i];
    people.simple = o[k].d > 7 || k > 9;
    people.draw(g, w, q.look, q.body.cur, marco(q), q.dentro() ? luz : 12, false);
  }
}
}  // namespace gp4
