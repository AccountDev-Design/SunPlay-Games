#include "game/traffic/tren.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "game/session.h"
#include "game/vehicles/boarding.h"
#include "src/metro.h"
namespace gp4 {
using namespace vagon;
const char* const kPuertas[7] = {"cerradas", "por abrir", "abriéndose", "abiertas", "por cerrar", "cerrándose", "bloqueadas"};
namespace {
constexpr float kAce = 1.0f;                     // m/s2, al salir y al frenar
// La parada, en segundos desde que el tren queda quieto: aguarda, abre, baja y sube la gente, avisa, cierra y comprueba
constexpr float kAguarda = .5f, kAbre = 1.2f, kAvisa = 3.9f, kCierra = 2.1f, kVerifica = .7f;
constexpr float kCola = 225, kEspera = 8;        // cola de via: metros desde el anden hasta donde se para, y segundos que aguarda antes de volver
constexpr float kCajaX = 1.42f, kTecho = 3.50f;
float tiempo(float d, float vel) {               // de parada a parada
  const float f = vel * vel / kAce;
  return d > f ? 2 * vel / kAce + (d - f) / vel : 2 * sqrtf(d / kAce);
}
float avance(float d, float t, float vel, float* v) {   // metros recorridos a los t segundos de salir
  const float T = tiempo(d, vel), a = fminf(vel / kAce, T / 2), top = a * kAce;
  if (t <= 0) return *v = 0, 0;
  if (t >= T) return *v = 0, d;
  if (t < a) return *v = kAce * t, kAce * t * t / 2;
  if (t > T - a) return *v = kAce * (T - t), d - kAce * (T - t) * (T - t) / 2;
  return *v = top, kAce * a * a / 2 + top * (t - a);
}
M4 inversa(const M4& a) {                        // de un giro y un traslado
  M4 r;
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) r.m[i * 4 + j] = a.m[j * 4 + i];
  for (int j = 0; j < 3; ++j) r.m[12 + j] = -(a.m[12] * a.m[j * 4] + a.m[13] * a.m[j * 4 + 1] + a.m[14] * a.m[j * 4 + 2]);
  return r;
}
inline float rumbo(const M4& m) { return atan2f(m.m[8], m.m[10]); }
inline float vuelta(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
inline Puertas cuando(float en, float parada) {
  return en < 0 ? Puertas::Cerradas : en < kAguarda ? Puertas::PorAbrir : en < kAguarda + kAbre ? Puertas::Abriendo : en < parada - kAvisa ? Puertas::Abiertas : en < parada - kCierra ? Puertas::PorCerrar : en < parada - kVerifica ? Puertas::Cerrando : Puertas::Cerradas;
}
inline float abertura(float en, float parada) { return en < 0 ? 0 : clampf(fminf((en - kAguarda) / kAbre, (parada - kVerifica - .15f - en) / (kCierra - kVerifica - .15f)), 0, 1); }
// Cuanta gente mueve cada estacion, de 1 a 10: las de mas trasbordo y las cabeceras, mas. Estimado a partir de las que se ampliaron por afluencia en 2019
constexpr uint8_t kPeso[26] = {9, 5, 5, 6, 5, 6, 5, 6, 3, 3, 10, 10, 5, 9, 6, 8, 7, 5, 5, 8, 6, 6, 6, 5, 5, 9};
}  // namespace

// ---- Horario ------------------------------------------------------------------------------------------------------------------------------------
bool Tren::begin(const WorldData* w, const Assets* c) {
  w_ = w;
  for (int r = 0; r < 2; ++r) {
    char s[24];
    auto f = [&](const char* q) { return snprintf(s, sizeof s, "%s%s", q, r ? "2" : ""), c->find(s); };
    punta_[r] = f("tren_punta"), caja_[r] = f("tren_coche"), hojaA_[r] = f("tren_hojaA"), hojaB_[r] = f("tren_hojaB");
    if (!punta_[r] || !caja_[r] || !hojaA_[r] || !hojaB_[r]) return false;
  }
  interior_ = c->find("tren_dentro"), interiorC_ = c->find("tren_dentroC");
  npv_ = 0;
  for (int i = 0; i < w->nvia; ++i) {            // la primera es el ramal: baja, entra y es tambien la via del medio
    if (i == 0 || w->via[i].s < w->via[i - 1].s) { if (npv_ == kVias) break; pv_[npv_++].a = i; }
    pv_[npv_ - 1].b = i, pv_[npv_ - 1].largo = w->via[i].s;
  }
  largo_ = w->rail[w->nrail - 1].s;
  n = std::min(w->nstation, kEstaciones);
  if (n < 2 || !interior_ || !interiorC_) return false;
  for (int i = 0; i < n; ++i) para_[i] = w->station[i].s + w->station[i].anden;   // el centro del anden, que no siempre es el de la cubierta
  // La velocidad de crucero que da el viaje publicado, con las paradas que se hacen aqui; y despues, un pelo mas o menos para que la vuelta entera sea un numero justo de trenes
  const float cola = fminf(kCola, fminf(para_[0], largo_ - para_[n - 1]) - 55);
  auto vuelta_ = [&](float v) {
    vel_ = v, llega_[0] = 0;
    for (int i = 0; i + 1 < n; ++i) llega_[i + 1] = llega_[i] + parada + tiempo(para_[i + 1] - para_[i], v);
    return 2 * (llega_[n - 1] + parada + 2 * tiempo(cola, v) + kEspera);
  };
  auto busca = [&](float meta, bool solo) { float lo = 5, hi = 24; for (int k = 0; k < 34; ++k) { const float m = (lo + hi) / 2, t = vuelta_(m); ((solo ? llega_[n - 1] - parada : t) > meta ? lo : hi) = m; } return vuelta_(hi); };
  n_ = (int)lroundf(busca(viaje * (float)(n - 1) / 25.f, true) / cada), ciclo_ = (float)n_ * cada;
  busca(ciclo_, false);
  // Las colas de via: el tren sigue, pasa a la otra via (lateral), espera y vuelve. Cortas, para que deje libre el cruce antes de que entre el de detras
  cola_[1] = para_[n - 1] + cola, cola_[0] = para_[0] - cola, tcola_[0] = tcola_[1] = tiempo(cola, vel_);
  const float ida = llega_[n - 1] + parada;
  giro_ = ciclo_ / 2 - ida - 2 * tcola_[0];
  fin_[1] = ida, norte_ = ida + 2 * tcola_[1] + giro_, fin_[0] = norte_ + ida;
  for (auto& d : demora_) d = {};
  for (Vivo& v : vivo_) v = Vivo{};
  abordo_ = asiento_ = sube_ = pide_ = destino = -1, ncerca_ = 0, mira_ = 0;
  if (!pasaje.begin(this)) return false;
  return vi::movil = this, true;
}
Tren::Ficha Tren::donde(float t) const {
  Ficha f;
  if (t >= fin_[1] && t < norte_) {              // da la vuelta en la cola del sur
    const float u = t - fin_[1], T = tcola_[1], d = cola_[1] - para_[n - 1];
    f.servicio = false, f.est = (int8_t)(n - 1), f.prox = (int8_t)(n - 1), f.falta = norte_ - t;
    if (u < T + giro_ / 2) f.dir = 1, f.s = para_[n - 1] + avance(d, u, vel_, &f.v);
    else f.dir = -1, f.s = cola_[1] - avance(d, u - T - giro_, vel_, &f.v);
    return f;
  }
  if (t >= fin_[0]) {                            // y en la del norte
    const float u = t - fin_[0], T = tcola_[0], d = para_[0] - cola_[0];
    f.servicio = false, f.est = f.prox = 0, f.falta = ciclo_ - t;
    if (u < T + giro_ / 2) f.dir = -1, f.s = para_[0] - avance(d, u, vel_, &f.v);
    else f.dir = 1, f.s = cola_[0] + avance(d, u - T - giro_, vel_, &f.v);
    return f;
  }
  const bool sur = t < fin_[1];
  f.dir = sur ? 1 : -1;
  const float u = sur ? t : t - norte_, todo = llega_[n - 1];
  // Segundo en que se llega a la parada j de este sentido, contada desde su cabecera
  auto llega = [&](int j) { return sur ? llega_[j] : todo - llega_[n - 1 - j]; };
  int lo = 0, hi = n - 1;
  while (lo < hi) { const int m = (lo + hi + 1) / 2; if (llega(m) <= u) lo = m; else hi = m - 1; }
  const int e = sur ? lo : n - 1 - lo, q = std::clamp(e + f.dir, 0, n - 1);
  const float in = u - llega(lo);
  f.est = (int8_t)e, f.prox = (int8_t)q, f.s = para_[e];
  if (in < parada || q == e) { f.en = in, f.falta = parada - in, f.sale = f.falta, f.llega = q == e ? 0 : f.falta + tiempo(fabsf(para_[q] - para_[e]), vel_); return f; }
  const float d = fabsf(para_[q] - para_[e]);
  f.s += (float)f.dir * avance(d, in - parada, vel_, &f.v);
  f.falta = tiempo(d, vel_) - (in - parada), f.sale = parada - in, f.llega = f.falta;
  return f;
}
float Tren::fase(int k) const {
  float t = t_ + (float)k * cada;
  for (const auto& d : demora_) if (d.k == k) t -= d.s;
  t = fmodf(t, ciclo_);
  return t < 0 ? t + ciclo_ : t;
}
Tren::Ficha Tren::ficha(int k) const {
  Ficha f = donde(fase(k));
  f.id = k, f.sale += t_, f.llega += t_;
  f.puertas = f.servicio ? cuando(f.en, parada) : Puertas::Cerradas;
  f.viajeros = f.servicio ? (int)(1200 * carga(f)) : 0;
  for (const Vivo& v : vivo_) if (v.k == k) f.puertas = v.bloqueo > 0 ? Puertas::Bloqueadas : f.puertas;
  return f;
}
int Tren::siguiente(int e, int dir, float* falta) const {
  int best = -1;
  float bt = 1e9f;
  for (int k = 0; k < n_; ++k) {
    const float u = fase(k), a = dir > 0 ? llega_[e] : norte_ + llega_[n - 1] - llega_[e];   // segundo del ciclo en el que llega alli
    float d = a - u;
    if (d < -parada) d += ciclo_;
    if (d < bt) bt = d, best = k;
  }
  if (falta) *falta = bt;
  return best;
}
int Tren::demanda(int e, int dir, float h) const {
  // Dos puntas: de seis y media a ocho y de cuatro y media a siete y media (las que publica la linea). De madrugada casi nadie
  auto punta = [&](float c, float a) { const float x = (h - c) / a; return expf(-x * x); };
  const float hora = h < 5 || h > 23 ? .06f : .38f + .75f * punta(7.3f, 1.3f) + .70f * punta(18, 1.9f) + .18f * punta(13, 1.5f);
  const float queda = (float)(dir > 0 ? n - 1 - e : e) / (float)(n - 1);   // al final de la linea ya casi nadie sube
  return (int)(3.2f * (float)kPeso[std::min(e, 25)] * hora * fminf(1, queda * 2.6f) + .5f);
}
float Tren::carga(const Ficha& f) const {
  if (!f.servicio) return 0;
  // Sube hacia el medio del viaje y baja hacia el final; y cada tren, un poco distinto
  const float x = clampf((f.s - para_[0]) / (para_[n - 1] - para_[0]), 0, 1), r = f.dir > 0 ? x : 1 - x;
  return clampf((.16f + .9f * sinF(PI * fminf(1, r * 1.05f))) * pasaje.hora(*this) * (.8f + .4f * vi::hash01((uint32_t)f.id, 77)), 0, 1);
}

// ---- Geometria de la via ----------------------------------------------------------------------------------------------------------------------------
Tren::Via Tren::at(float s, float lat) const {
  s = clampf(s, 0, largo_ - .01f);
  int i = std::min(w_->nrail - 2, (int)(s / 24.f));
  while (i > 0 && w_->rail[i].s > s) --i;
  while (i + 2 < w_->nrail && w_->rail[i + 1].s < s) ++i;
  const WRail &a = w_->rail[i], &b = w_->rail[i + 1], &z = w_->rail[i + 2 < w_->nrail ? i + 2 : i + 1], &o = w_->rail[i ? i - 1 : 0];
  const float t = (s - a.s) / fmaxf(b.s - a.s, .1f);
  const V3 p{b.x - o.x, b.y - o.y, b.z - o.z}, q{z.x - a.x, z.y - a.y, z.z - a.z};
  const V3 d = norm(lerp(norm(p), norm(q), t));   // sin esquinas entre tramos
  return {{a.x + (b.x - a.x) * t + d.z * lat, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t - d.x * lat}, d};
}
float Tren::proyecta(V3 p, float* dd) const {
  float best = 1e18f, s = 0;
  for (int i = 0; i + 1 < w_->nrail; ++i) {
    const WRail &a = w_->rail[i], &b = w_->rail[i + 1];
    const float ux = b.x - a.x, uz = b.z - a.z, qx = p.x - a.x, qz = p.z - a.z;
    if (qx * qx + qz * qz > best * 4 + 4000) continue;
    const float l = ux * ux + uz * uz, t = l > 0 ? clampf((qx * ux + qz * uz) / l, 0, 1) : 0, ex = qx - ux * t, ez = qz - uz * t, d = ex * ex + ez * ez;
    if (d < best) best = d, s = a.s + (b.s - a.s) * t;
  }
  return *dd = sqrtf(best), s;
}
float Tren::lateral(const Ficha& f, float s) const {
  const float va = kVia * (float)f.dir;
  if (f.servicio) return va;
  // En la cola: al entrar cambia a la otra via, pasado el anden; para volver ya esta en la suya
  const int k = f.est == 0 ? 0 : 1;
  if ((k == 1) != (f.dir > 0)) return va;
  return mix(va, -va, smooth(70, 150, k ? s - para_[n - 1] : para_[0] - s));
}
M4 Tren::matriz(const Ficha& f, int c, float L) const {
  const float k = (float)f.dir, m = f.s + k * ((float)(kCoches - 1) * .5f - (float)c) * L;
  const V3 a = at(m + 6.1f * k, lateral(f, m + 6.1f * k)).p, b = at(m - 6.1f * k, lateral(f, m - 6.1f * k)).p;   // apoyado en sus dos bogies: en las curvas gira entero
  const V3 z = norm(a - b), x = norm(cross({0, 1, 0}, z)), y = cross(z, x), p = (a + b) * .5f + V3{0, kOrigen, 0};
  M4 M;
  M.m[0] = x.x, M.m[1] = x.y, M.m[2] = x.z, M.m[4] = y.x, M.m[5] = y.y, M.m[6] = y.z, M.m[8] = z.x, M.m[9] = z.y, M.m[10] = z.z, M.m[12] = p.x, M.m[13] = p.y, M.m[14] = p.z;
  return M;
}
void Tren::matrices(Vivo& v) const {
  const float L = paso(v.k);
  for (int c = 0; c < kCoches; ++c) v.m[c] = matriz(v.f, c, L), v.i[c] = inversa(v.m[c]);
  v.c = (v.m[2].pos() + v.m[3].pos()) * .5f;
}

// ---- El coche como suelo ------------------------------------------------------------------------------------------------------------------------------
bool Tren::local(V3 p, int& iv, int& ic, V3& q) const {
  for (int j = 0; j < kVivos; ++j) {
    const Vivo& v = vivo_[j];
    if (v.k < 0) continue;
    const V3 d = p - v.c;
    if (d.x * d.x + d.z * d.z > 57 * 57 || fabsf(d.y) > 9) continue;
    const float L = paso(v.k) / 2 + .03f;
    for (int c = 0; c < kCoches; ++c) {
      const V3 e = p - v.m[c].pos();
      if (e.x * e.x + e.z * e.z > 92) continue;
      const V3 l = v.i[c].point(p);
      if (fabsf(l.z) <= L && fabsf(l.x) < 2.4f && l.y > -1.6f && l.y < 6) return iv = j, ic = c, q = l, true;
    }
  }
  return false;
}
bool Tren::suela(float x, float z, float y, float& h) const {
  int j, c;
  V3 q;
  if (atropellado() || !local({x, y, z}, j, c, q)) return false;
  const Vivo& v = vivo_[j];
  const float ax = fabsf(q.x);
  bool ok = false;
  auto mira = [&](float ly) { const float w = v.m[c].point({q.x, ly, q.z}).y; if (w <= y + .62f && (!ok || w > h)) h = w, ok = true; };   // desde la via no se sube: el piso queda a un metro
  if (ax < kCajaX || (q.x > 0 && ax < 1.56f && v.abre > .3f && enVano(q.z))) mira(kPiso);   // el estribo llega hasta el canto del anden
  if (ax < 1.25f) mira(kTecho);
  return ok;
}
bool Tren::choca(V3& P, float r, float alto, V3* nn, float* dep) const {
  int j, c;
  V3 q;
  if (!local(P, j, c, q)) return false;
  const Vivo& v = vivo_[j];
  const float h = q.y - kPiso;
  if (h > kTecho - kPiso - .6f || h + alto < -1.0f) return false;
  const V3 o = q;
  const int k = vano(q.z);
  const float dz = q.z - kPuerta[k];
  const bool abierta = v.abre > .62f && q.x > 0 && h > -.6f;
  if (h < -.6f || atropellado()) {               // junto al tren, a la altura de la via: la caja es maciza
    if (fabsf(q.x) >= kCajaX + r) return false;
    // Por delante lo empuja el testero; por los lados, hacia el hueco entre las dos vias, que es donde cabe: por fuera estan el anden o el peto. A ras de suelo, por donde quede mas cerca
    const float frente = (c == 0 && q.z > 7.6f) ? 8.55f - q.z : 9, lado_ = kCajaX + r - fabsf(q.x);
    const bool fuera = q.x > .4f && !vi::entreAndenes(P.x, P.z) && vi::mundo->terrain(P.x, P.z) > P.y - 1.3f;
    if (frente < lado_) q.z = 8.56f; else q.x = fuera || q.x > kCajaX + r - .12f ? kCajaX + r : -kCajaX - r;
  } else if (fabsf(q.x) < kAncho) {              // dentro
    const bool delante = c > 0, detras = c < kCoches - 1;   // se pasa al coche de al lado
    const float zm = q.z > 0 ? (delante ? kLargo : kCabina) : (detras ? kLargo : kCabina), paso_ = q.z > 0 ? delante : detras, az = fabsf(q.z);
    if (az > zm - r) {
      if (paso_ && fabsf(q.x) < kPasillo - r * .35f) q.x = clampf(q.x, -(kPasillo - r * .6f), kPasillo - r * .6f);
      else if (az < zm + .1f || !paso_) q.z = q.z > 0 ? zm - r : r - zm;
      else q.x = clampf(q.x, -(kPasillo - r * .6f), kPasillo - r * .6f);
    }
    const float lim = kAncho - r;
    if (q.x > lim) {
      if (abierta && fabsf(dz) < kAnchoHoja - .06f) q.z = kPuerta[k] + clampf(dz, -(kAnchoHoja - r * .8f), kAnchoHoja - r * .8f);
      else q.x = lim;
    } else if (q.x < -lim) q.x = -lim;
    auto fuera = [&](float x0, float x1, float z0, float z1) {
      const float cx = clampf(q.x, x0, x1), cz = clampf(q.z, z0, z1), ex = q.x - cx, ez = q.z - cz, d2 = ex * ex + ez * ez;
      if (d2 >= r * r) return;
      if (d2 > 1e-7f) { const float d = sqrtf(d2); q.x = cx + ex / d * r, q.z = cz + ez / d * r; }
      else q.x = q.x > 0 ? x0 - r : x1 + r;      // encima del banco: al pasillo
    };
    for (int b = 0; b < 5; ++b) {
      if ((b == 4 && c == 0) || (b == 0 && c == kCoches - 1)) continue;   // alli esta la cabina
      if (q.z < kBancos[b].z0 - r || q.z > kBancos[b].z1 + r) continue;
      if (q.x > 0) fuera(kBanco, kAncho, kBancos[b].z0, kBancos[b].z1); else fuera(-kAncho, -kBanco, kBancos[b].z0, kBancos[b].z1);
    }
    for (int b = 0; b < kBarras; ++b) { const Sitio s = barra(b); if (fabsf(q.z - s.z) < .5f) fuera(s.x - .02f, s.x + .02f, s.z - .02f, s.z + .02f); }
    pasaje.choca(j, c, q, r);
  } else if (fabsf(q.x) < kCajaX + r) {          // en el umbral o pegado por fuera
    if (abierta && fabsf(dz) < kAnchoHoja - .05f) q.z = kPuerta[k] + clampf(dz, -(kAnchoHoja - r * .8f), kAnchoHoja - r * .8f);
    else q.x = q.x > 0 ? (q.x < (kAncho + kCajaX) * .5f && v.abre > .05f ? kAncho - r : kCajaX + r) : -kCajaX - r;   // la puerta que se cierra empuja hacia el lado en el que esta casi todo el cuerpo
  }
  const float mx = q.x - o.x, mz = q.z - o.z, d = sqrtf(mx * mx + mz * mz);
  if (d < 1e-5f) return false;
  const V3 w = v.m[c].point({q.x, o.y, q.z});
  if (!dep || d > *dep) { if (nn) *nn = norm(V3{w.x - P.x, 0, w.z - P.z}); if (dep) *dep = d; }
  return P.x = w.x, P.z = w.z, true;
}
void Tren::rayo(V3 o, V3 d, float& far, vi::Hit& hit) const {
  auto inv = [](float v) { return fabsf(v) < 1e-6f ? (v < 0 ? -1e6f : 1e6f) : 1 / v; };
  int j, c;
  V3 q;
  if (local(o, j, c, q) && fabsf(q.x) < kAncho && q.y > kPiso && q.y < kPiso + kAlto) {   // desde dentro: paredes, techo y testeros, de coche en coche
    const Vivo& v = vivo_[j];
    const M4& I = v.i[c];
    const V3 u{I.m[0] * d.x + I.m[4] * d.y + I.m[8] * d.z, I.m[1] * d.x + I.m[5] * d.y + I.m[9] * d.z, I.m[2] * d.x + I.m[6] * d.y + I.m[10] * d.z};
    const float X = kAncho - .10f, tx = ((u.x > 0 ? X : -X) - q.x) * inv(u.x), ty = ((u.y > 0 ? kPiso + kAlto : kPiso) - q.y) * inv(u.y), lado = fminf(tx, ty);
    float t = lado;
    const float L = paso(v.k);
    for (int k = c; u.z != 0;) {                 // el testero siguiente
      const bool cab = u.z > 0 ? k == 0 : k == kCoches - 1;
      const float zt = (u.z > 0 ? 1.f : -1.f) * ((cab ? kCabina : kLargo) + (float)abs(k - c) * L), tz = (zt - q.z) * inv(u.z);
      if (tz >= t) break;
      const float x = q.x + u.x * tz, y = q.y + u.y * tz;
      if (cab || fabsf(x) > kPasillo - .05f || y > kPiso + 1.95f) { t = tz; break; }
      k += u.z > 0 ? -1 : 1;
    }
    if (t > 0 && t < far) far = t, hit.building = -1, hit.n = {-d.x, 0, -d.z};
    return;
  }
  for (const Vivo& v : vivo_) {                  // desde fuera, la caja de cada coche
    if (v.k < 0) continue;
    const V3 e = v.c - o;
    if (e.x * e.x + e.z * e.z > (57 + far) * (57 + far)) continue;
    for (int k = 0; k < kCoches; ++k) {
      const M4& I = v.i[k];
      const V3 a = I.point(o), u{I.m[0] * d.x + I.m[4] * d.y + I.m[8] * d.z, I.m[1] * d.x + I.m[5] * d.y + I.m[9] * d.z, I.m[2] * d.x + I.m[6] * d.y + I.m[10] * d.z};
      const float lo[3] = {-kCajaX, 0, -8.45f}, hi[3] = {kCajaX, kTecho, 8.45f}, A[3] = {a.x, a.y, a.z}, U[3] = {u.x, u.y, u.z};
      float t0 = 0, t1 = far;
      for (int i = 0; i < 3; ++i) { const float w = inv(U[i]); float p = (lo[i] - A[i]) * w, r = (hi[i] - A[i]) * w; if (p > r) std::swap(p, r); t0 = fmaxf(t0, p), t1 = fminf(t1, r); }
      if (t0 > .01f && t0 <= t1 && t0 < far) far = t0, hit.building = -1, hit.n = {-d.x, 0, -d.z};
    }
  }
}

// ---- Una imagen -----------------------------------------------------------------------------------------------------------------------------------------
void Tren::elige(V3 p) {
  float d;
  const float s = proyecta(p, &d);
  ncerca_ = 0;
  float q[kCerca];
  if (d < 900)
    for (int k = 0; k < n_; ++k) {
      const float a = fabsf(donde(fase(k)).s - s);
      if (a > 760) continue;
      int i = ncerca_ < kCerca ? ncerca_++ : kCerca;
      for (; i > 0 && q[i - 1] > a; --i) if (i < kCerca) q[i] = q[i - 1], cerca_[i] = cerca_[i - 1];
      if (i < kCerca) q[i] = a, cerca_[i] = (int16_t)k;
    }
  // Viven los que quedan a menos de 62 m de alguno de sus coches; para soltarlos, 90
  for (int j = 0; j < kVivos; ++j) {
    Vivo& v = vivo_[j];
    if (v.k < 0 || j == abordo_) continue;
    if (d > 110 || fabsf(donde(fase(v.k)).s - s) > 51 + 90) pasaje.suelta(j), v = Vivo{};
  }
  if (d > 90) return;
  for (int i = 0; i < ncerca_ && q[i] < 51 + 62; ++i) {
    bool hay = false;
    int libre = -1;
    for (int j = 0; j < kVivos; ++j) hay |= vivo_[j].k == cerca_[i], libre = libre < 0 && vivo_[j].k < 0 ? j : libre;
    if (hay || libre < 0) continue;
    Vivo& v = vivo_[libre];
    v = Vivo{}, v.k = cerca_[i], v.f = ficha(v.k), v.abre = v.f.servicio ? abertura(v.f.en, parada) : 0, v.antes = v.f.puertas;
    v.dicho = (int8_t)(v.f.en >= 0 ? 3 : 1);
    matrices(v), pasaje.llena(libre);
  }
}
void Tren::puertas(Session& S, Vivo& v, float dt) {
  auto retiene = [&](float s) {
    int libre = -1;
    for (int i = 0; i < 6; ++i) { if (demora_[i].k == v.k) { demora_[i].s += s; return; } if (demora_[i].k < 0 && libre < 0) libre = i; }
    if (libre >= 0) demora_[libre].k = (int16_t)v.k, demora_[libre].s = s;
  };
  const Ficha& f = v.f;
  if (f.en < 0) { v.rebotes = 0, v.bloqueo = 0, v.abre = 0, v.antes = Puertas::Cerradas; return; }
  Puertas p = cuando(f.en, parada);
  if (v.bloqueo > 0) {                           // otra vez abiertas: el reloj de este tren no corre
    retiene(dt), p = Puertas::Bloqueadas;
    if ((v.bloqueo -= dt) <= 0) v.bloqueo = 0, retiene(kAvisa - kCierra - .8f);   // y avisa de nuevo antes de volver a cerrar
  } else if (p == Puertas::Cerrando && v.rebotes < 3 && v.abre > .12f) {
    V3 q;
    int j, c;
    const bool jugador = local(S.player.p, j, c, q) && &vivo_[j] == &v && q.x > kAncho - .22f && q.x < 1.72f && q.y > kPiso - .4f && enVano(q.z, .05f);
    if (jugador || pasaje.enUmbral((int)(&v - vivo_))) v.bloqueo = 1.6f, ++v.rebotes, p = Puertas::Bloqueadas;
  }
  const bool abre = p == Puertas::Abriendo || p == Puertas::Abiertas || p == Puertas::PorCerrar || p == Puertas::Bloqueadas;
  v.abre = clampf(v.abre + (abre ? dt / (kAbre - .1f) : -dt / (kCierra - kVerifica - .15f)), 0, 1);
  if (v.abre > 0 && f.en > parada - .12f) retiene(dt);   // con una puerta abierta no se sale nunca
  if (p != v.antes) {
    const V3 w = v.m[coche_].point({1.4f, 2, 0}), a = abordo_ >= 0 && vivo_ + abordo_ == &v ? w : S.player.pos();
    V3 cerca = v.c;                              // suena en la puerta mas cercana
    float bd = 1e9f;
    for (int c = 0; c < kCoches; ++c) for (float z : kPuerta) { const V3 o = v.m[c].point({1.3f, 2, z}); if (const float d = len(o - a); d < bd) bd = d, cerca = o; }
    if (p == Puertas::Abriendo) suena(1, cerca);
    if (p == Puertas::PorCerrar) suena(2, cerca);
    if (p == Puertas::Cerrando) suena(3, cerca);
    v.antes = p;
  }
}
void Tren::atropella(Session& S, const Vivo& v) {
  const Ficha& f = v.f;
  if (f.v < 1.2f || golpe_ > 0 || (abordo_ >= 0 && vivo_ + abordo_ == &v) || S.player.state != PState::Foot) return;
  const V3 p = S.player.p;
  const V3 a = v.i[0].point(p);
  // Bocina al verlo delante, en su via
  if (fabsf(a.x) < 2.2f && a.z > 8 && a.z < 130 && fabsf(a.y) < 3 && fmodf(t_, 3.2f) < .05f) suena(4, v.m[0].point({0, 2, 8}));
  int j, c;
  V3 q;
  if (!local(p, j, c, q) || vivo_ + j != &v || fabsf(q.x) > kCajaX + .32f || q.y > kTecho - .5f || q.y > kPiso - .45f + 3) return;
  if (q.y > kPiso - .4f && fabsf(q.x) > kCajaX) return;   // en el anden, rozandolo: lo aparta la caja
  const V3 z{v.m[c].m[8], 0, v.m[c].m[10]}, x{v.m[c].m[0], 0, v.m[c].m[2]};
  S.player.health = fmaxf(5, S.player.health - f.v * 5);
  S.player.knock(z * (f.v * 1.5f) + x * (q.x > .4f && !vi::entreAndenes(p.x, p.z) && vi::mundo->terrain(p.x, p.z) > p.y - 1.3f ? 6.f : -6.f));
  golpe_ = 2.5f;
}
void Tren::update(Session& S, float dt, const Input& in) {
  nruido = naviso = 0, rumor = rumorV = 0;
  rapido = abordo_ >= 0 && S.player.seated() && in.on(A_RUN);
  const float paso_ = dt * (rapido ? 4 : 1);
  golpe_ = fmaxf(0, golpe_ - dt), pagadoT_ = fmaxf(0, pagadoT_ - dt);
  if ((t_ += paso_) >= ciclo_) t_ -= ciclo_;
  for (auto& d : demora_) if (d.k >= 0) { if (donde(fase(d.k)).en < 0 && (d.s -= paso_ * .12f) <= 0) d.k = -1, d.s = 0; }
  // Quien mas va dentro: se apunta su sitio antes de mover el tren
  struct { int16_t i; int8_t v, c; V3 q; float yaw; } va[12];
  int nva = 0;
  for (int i = 0; i < Crowd::kMax && nva < 12; ++i) {
    const Ped& p = S.crowd.ped[i];
    int j, c;
    V3 q;
    if (p.on && p.st != PedDo::Aboard && local(p.p, j, c, q) && fabsf(q.x) < kCajaX && q.y > kPiso - .4f) va[nva++] = {(int16_t)i, (int8_t)j, (int8_t)c, q, rumbo(vivo_[j].m[c])};
  }
  if ((mira_ -= dt) <= 0) mira_ = .25f, elige(S.intro ? S.cam.camera().eye : S.player.pos());
  for (Vivo& v : vivo_) if (v.k >= 0) v.f = ficha(v.k), matrices(v);
  for (int k = 0; k < nva; ++k) {
    Ped& p = S.crowd.ped[va[k].i];
    const Vivo& v = vivo_[va[k].v];
    if (v.k < 0) continue;
    const V3 w = v.m[va[k].c].point(va[k].q);
    const float a = vuelta(rumbo(v.m[va[k].c]) - va[k].yaw);
    p.body.carga(w - p.p, a), p.goal = p.goal + (w - p.p), p.p = w, p.yaw += a;
  }
  if (abordo_ >= 0) {                            // el jugador, a su sitio de siempre dentro del coche
    const M4& m = vivo_[abordo_].m[coche_];
    const V3 w = m.point(loc_);
    const float a = vuelta(rumbo(m) - yawTren_);
    S.player.carga(w, a), S.cam.yaw = vuelta(S.cam.yaw + a), yawTren_ = rumbo(m), puesto_ = w;
    if (asiento_ >= 0) {
      const Sitio q = sitio(asiento_);
      S.player.asienta(m.point({q.x, kPiso, q.z}), rumbo(m) + (q.x > 0 ? -PI / 2 : PI / 2)), S.player.pisoAsiento(m.point({0, kPiso, q.z}).y);
      if (S.player.seated()) S.player.body.carga(S.player.p - w, 0), puesto_ = S.player.p, loc_ = {q.x, kPiso, q.z};
    }
  }
  for (Vivo& v : vivo_) if (v.k >= 0) { puertas(S, v, paso_); if (S.player.state == PState::Foot) atropella(S, v); }
  pasaje.update(S, paso_);
}
void Tren::corta() { abordo_ = asiento_ = sube_ = -1, mira_ = 0, pasaje.vacia(); }
void Tren::despues(Session& S, float) {
  Player& P = S.player;
  if (asiento_ >= 0 && P.state != PState::Seat) asiento_ = -1;
  int j, c;
  V3 q;
  const bool pie = P.state == PState::Foot || P.state == PState::Seat || P.state == PState::Stoop || P.state == PState::Down || P.state == PState::Held;
  const bool esta = pie && !atropellado() && S.inside() < 0 && local(P.p, j, c, q) && ((fabsf(q.x) < kAncho + .05f && q.y > kPiso - .35f && q.y < kPiso + 2.2f) || (fabsf(q.x) < 1.3f && q.y > kTecho - .3f && q.y < kTecho + .4f && P.ground));
  if (esta) {
    const bool nuevo = abordo_ != j;
    // Mientras no se mueva, su sitio no se vuelve a calcular: una hora de viaje no lo corre ni un milimetro
    if (nuevo || c != coche_ || len(P.p - puesto_) > .0015f) loc_ = q;
    abordo_ = j, coche_ = c, yawTren_ = rumbo(vivo_[j].m[c]), puesto_ = P.p;
    if (nuevo) sube_ = vivo_[j].f.est, dicho_ = 0, avisado_ = false, vivo_[j].dicho = (int8_t)std::min<int>(vivo_[j].dicho, 3);
  } else if (abordo_ >= 0) {
    const Ficha f = vivo_[abordo_].f;
    abordo_ = asiento_ = -1;
    if (pide_ >= 0 && f.en >= 0 && f.est == pide_) llego_ = true, pide_ = -1;
    if (destino == f.est) destino = -1;
  }
  if (const int e = estacion(P.p); pide_ >= 0 && e == pide_ && sube_ >= 0 && sube_ != pide_) llego_ = true, pide_ = -1;
  // Torniquetes: al pasar se cobra el pasaje; al salir, no
  if (pagadoT_ <= 0 && P.state == PState::Foot && vi::enTorno(P.p)) {
    pagadoT_ = 2.5f;
    if (!pagado_) { if (S.eco.pay(2)) pagado_ = true, suena(5, P.p); } else pagado_ = false, suena(5, P.p);
  }
  // Lo que se oye de las ruedas: el suyo, o el que pasa cerca
  for (const Vivo& v : vivo_) {
    if (v.k < 0) continue;
    const float d = abordo_ >= 0 && vivo_ + abordo_ == &v ? 0 : fmaxf(0, len(P.pos() - v.c) - 45), k = (1 - clampf(d / 90, 0, 1)) * clampf(v.f.v / vel_, 0, 1);
    if (k > rumor) rumor = k, rumorV = v.f.v / vel_;
  }
  for (Vivo& v : vivo_) if (v.k >= 0) habla(S, v, 0);
}
// ---- Megafonia: que se dice y cuando. Las grabaciones, en voces.bin (herramientas/megafonia.py) -----------------------------------------------------------------
namespace {
const char* const INFO[7] = {"Ceda el asiento reservado a adultos mayores, embarazadas y personas con discapacidad o con niños en brazos.", "Por su seguridad, cuide sus pertenencias en todo momento.", "Mantenga despejadas las puertas. No se apoye en ellas.", "La Línea 1 recorre veintiséis estaciones, de Villa El Salvador a Bayóvar.",
  "Por su seguridad, sujétese de los pasamanos mientras el tren está en movimiento.", "En caso de emergencia, accione la palanca roja que se encuentra junto a las puertas.", "Gracias por mantener limpios los trenes y las estaciones."};
enum { F_SALIR, F_CIERRE, F_HOLA, F_TIEMPO, F_FIN, F_VACIO, F_FIJAS };
const char* const FIJA[F_FIJAS] = {"Por favor, permita salir a los pasajeros antes de ingresar.", "Atención, cierre de puertas.", "Línea 1 les da la bienvenida.", "Tiempo estimado de viaje: aproximadamente 54 minutos.", "Hemos llegado a la estación terminal. Gracias por viajar en la Línea 1. Hasta pronto.", "Este tren ha finalizado su servicio."};
const char* const SONIDO[5] = {"#abre", "#timbre", "#cierra", "#bocina", "#torno"};
const char *const PROX = "Próxima estación: %s.", *const LLEGA = "Estación %s.", *const HACIA = "Este tren se dirige hacia la estación %s.", *const VIENE_ = "Atención. Tren con dirección a la estación %s.";
}  // namespace
bool Tren::frase(int i, const char* const* E, int n, char* t, size_t cabe) {
  if (i < 2 * n) return snprintf(t, cabe, i < n ? PROX : LLEGA, E[i % n]), true;
  if ((i -= 2 * n) < 4) return snprintf(t, cabe, i & 1 ? VIENE_ : HACIA, E[i < 2 ? 0 : n - 1]), true;
  if ((i -= 4) < F_FIJAS) return snprintf(t, cabe, "%s", FIJA[i]), true;
  if ((i -= F_FIJAS) < 7) return snprintf(t, cabe, "%s", INFO[i]), true;
  if ((i -= 7) < 5) return snprintf(t, cabe, "%s", SONIDO[i]), true;
  return false;
}
const char* Tren::sonido(int que) { return SONIDO[std::clamp(que - 1, 0, 4)]; }
void Tren::di(const char* t, V3 at, bool cerca) {
  if (naviso < 4) { Aviso& a = aviso[naviso++]; snprintf(a.texto, sizeof a.texto, "%s", t), a.at = at, a.cerca = cerca; }
}
void Tren::habla(Session& S, Vivo& v, float) {
  const Ficha& f = v.f;
  const bool mio = abordo_ >= 0 && vivo_ + abordo_ == &v;
  int lado = 0;
  const int e = mio ? -1 : estacion(S.player.p);
  const bool anden = e >= 0 && enAnden(e, S.player.p, &lado) && lado == f.dir && (e == f.est || e == f.prox);
  if (!mio && !anden) return;
  const V3 a = S.player.pos() + V3{0, 2, 0};
  char t[112];
  const int fin = f.dir > 0 ? n - 1 : 0;
  auto paso_ = [&](int k) { if (v.dicho >= k) return false; v.dicho = (int8_t)k; return true; };
  if (!f.servicio) { if (mio && paso_(9)) di(FIJA[F_VACIO], a, true); return; }
  if (f.en >= 0) {                               // parado
    if (v.dicho < 3 || v.dicho > 5) v.dicho = 3;
    if (v.antes >= Puertas::Abriendo && paso_(4)) di(FIJA[F_SALIR], a, mio);
    if (v.antes == Puertas::PorCerrar && paso_(5)) di(FIJA[F_CIERRE], a, mio);
    return;
  }
  const float hecho = tiempo(fabsf(para_[f.prox] - para_[f.est]), vel_) - f.falta;
  if (v.dicho >= 3) v.dicho = -1, dicho_ = 0;
  if (!mio) { if (f.prox == e && f.falta < 15 && paso_(2)) snprintf(t, sizeof t, VIENE_, corto(fin)), di(t, a, false); return; }
  if (hecho > 2.5f && f.falta > 12 && paso_(0)) {
    if (sube_ >= 0 && sube_ == f.est) {
      di(FIJA[F_HOLA], a, true);
      snprintf(t, sizeof t, HACIA, corto(fin)), di(t, a, true);
      if (f.est == n - 1 - fin) di(FIJA[F_TIEMPO], a, true);
    }
    snprintf(t, sizeof t, PROX, corto(f.prox)), di(t, a, true);
  }
  if (hecho > 30 && f.falta > 30 && paso_(1)) {
    di(INFO[turno_++ % 7], a, true);
  }
  if (f.falta < 9 && paso_(2)) {
    snprintf(t, sizeof t, LLEGA, corto(f.prox)), di(t, a, true);
    if (f.prox == fin) di(FIJA[F_FIN], a, true);
  }
}

// ---- Estaciones ------------------------------------------------------------------------------------------------------------------------------------------
const char* Tren::nombre(int e) const { return w_->str(w_->station[e].name); }
const char* Tren::corto(int e) const { const char* s = nombre(e); return strncmp(s, "Estación ", 10) ? s : s + 10; }
int Tren::numero(const char* q) const {
  for (int i = 0; i < n; ++i) if (!strcmp(nombre(i), q) || !strcmp(corto(i), q)) return i;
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
  if (yaw) *yaw = atan2f(v.d.z * (float)dir, -v.d.x * (float)dir);   // de espaldas a la via
  return a.world({a.A, a.R, (float)dir * (vi::kBorde + 1.5f)});
}
bool Tren::enAnden(int e, V3 p, int* lado) const {
  const vi::Anden a = vi::andenDe(e);
  const V3 q = a.local(p);
  if (lado) *lado = q.z > 0 ? 1 : -1;
  return fabsf(q.x - a.A) < a.H && fabsf(q.z) > vi::kBorde - .3f && fabsf(q.z) < 9 && fabsf(p.y - a.R) < .5f;
}
int Tren::estacion(V3 p) const {
  for (int i = 0; i < n; ++i) {
    const WStation& q = w_->station[i];
    if (fabsf(q.x - p.x) > 145 || fabsf(q.z - p.z) > 145) continue;
    if (enAnden(i, p)) return i;
    for (int k = 0, m = vi::entradas(i); k < m; ++k) if (const V3 e = vi::entradaDe(i, k); fabsf(p.y - e.y) < 2.5f && (p.x - e.x) * (p.x - e.x) + (p.z - e.z) * (p.z - e.z) < 3.6f * 3.6f) return i;
  }
  return -1;
}
bool Tren::guia(V3 p, V3& meta, bool& ya) const {
  int j, c;
  V3 q;
  const bool el = local(p, j, c, q) && fabsf(q.x) < kAncho + .05f && q.y > kPiso - .35f;
  if (el == dentro() && (!el || j == abordo_)) return false;
  const Vivo& v = vivo_[el ? j : abordo_];
  float bd = 1e9f, z = 0;
  int b = 0;
  for (int k = 0; k < kCoches; ++k) { if (el && k != c) continue; for (float w : kPuerta) { const V3 o = v.m[k].point({el ? .6f : 2.2f, kPiso, w}) - p; if (const float d = o.x * o.x + o.z * o.z; d < bd) bd = d, b = k, z = w; } }
  q = v.i[b].point(p);
  ya = v.f.en < 0 || v.f.puertas >= Puertas::PorCerrar;
  const bool frente = fabsf(q.z - z) < .35f;
  meta = v.m[b].point({el ? (ya || frente ? 2.7f : .6f) : ya || (frente && q.x < 2.7f) ? .35f : 2.2f, kPiso, z});
  return true;
}
bool Tren::enVia(V3 p) const {
  float d;
  const float s = proyecta(p, &d);
  return d < 4 && fabsf(p.y - at(s, 0).p.y) < .7f && abordo_ < 0;
}
int Tren::asiento(V3 p) const {
  if (abordo_ < 0 || asiento_ >= 0) return -1;
  const Vivo& v = vivo_[abordo_];
  const V3 q = v.i[coche_].point(p);
  const bool punta = coche_ == 0, cola = coche_ == kCoches - 1;
  int best = -1;
  float bd = .95f * .95f;
  for (int k = 0; k < 2 * kFila; ++k) {
    const Sitio s = sitio(k);
    if ((punta && s.z > kCabina - .2f) || (cola && s.z < -kCabina + .2f) || pasaje.ocupado(abordo_, coche_, k)) continue;
    const float d = (s.x - q.x) * (s.x - q.x) + (s.z - q.z) * (s.z - q.z);
    if (d < bd) bd = d, best = k;
  }
  return best;
}
void Tren::sienta(Session& S, int k) {
  if (abordo_ < 0 || k < 0) return;
  const M4& m = vivo_[abordo_].m[coche_];
  const Sitio q = sitio(k);
  S.player.sit(m.point({q.x, kPiso, q.z}), rumbo(m) + (q.x > 0 ? -PI / 2 : PI / 2));
  if (S.player.state == PState::Seat) asiento_ = k;
}

// ---- Dibujo ---------------------------------------------------------------------------------------------------------------------------------------------
void Tren::pinta(Gfx& g, const WorldView& w, const M4* m, float abre, int k, bool mio) const {
  const bool rojo = ansaldo(k);
  const V3 e = w.eye();
  const float noche = w.night(), sale = abre * (kAnchoHoja - .03f), hacia = .05f * smooth(0, .25f, abre);
  for (int c = 0; c < kCoches; ++c) {
    const M4& M = m[c];
    const V3 p = M.pos();
    if (!g.visible(p + V3{0, 2, 0}, 10)) continue;
    const M4 I = inversa(M);
    const V3 q = I.point(e);
    const float dz = fmaxf(0, fabsf(q.z) - 8.5f), dx = fmaxf(0, fabsf(q.x) - 1.4f), d = sqrtf(dx * dx + dz * dz + (q.y > 3 ? (q.y - 3) * (q.y - 3) : 0)) / w.lod();
    const bool punta = c == 0, cola = c == kCoches - 1;
    const M4 F = cola ? M * rotY(PI) : M;        // la cabina de atras mira hacia atras
    const ObjSet& caja = *(punta || cola ? punta_ : caja_)[rojo];
    const int luz = noche > .3f ? 30 : 0;
    g.draw(caja.pick(d), F, nullptr, false, nullptr, 0, luz);
    if (d > caja.d2) continue;
    // Las hojas: las del lado del anden se corren hacia fuera del vano; las otras, quietas
    const M4 A = M * translate({hacia, 0, sale}), B = M * translate({hacia, 0, -sale}), R = M * rotY(PI);
    g.draw(*hojaA_[rojo]->lod[0], A, nullptr, false, nullptr, 0, luz), g.draw(*hojaB_[rojo]->lod[0], B, nullptr, false, nullptr, 0, luz);
    g.draw(*hojaA_[rojo]->lod[0], R, nullptr, false, nullptr, 0, luz), g.draw(*hojaB_[rojo]->lod[0], R, nullptr, false, nullptr, 0, luz);
    const ObjSet& in = punta || cola ? *interiorC_ : *interior_;
    g.draw(in.pick(mio && c == coche_ ? 0 : d + 4), F, nullptr, false, nullptr, 0, noche > .3f ? 44 : 22);
  }
}
void Tren::draw(Gfx& g, const WorldView& w, People& people) {
  const V3 e = w.eye();
  if (npv_ && len(V3{w_->via[0].x - e.x, 0, w_->via[0].z - e.z}) < 1100) patio(g, w);
  else if (npv_ > 6 && len(V3{w_->via[pv_[6].a].x - e.x, 0, w_->via[pv_[6].a].z - e.z}) < 1100) patio(g, w);
  for (int i = 0; i < ncerca_; ++i) {
    const int k = cerca_[i];
    const Vivo* v = nullptr;
    for (const Vivo& q : vivo_) if (q.k == k) v = &q;
    const Ficha f = v ? v->f : ficha(k);
    if (len(at(f.s, 0).p - e) > 620 + 50) continue;
    M4 m[kCoches];
    if (!v) for (int c = 0; c < kCoches; ++c) m[c] = matriz(f, c, paso(k));
    const M4* M = v ? v->m : m;
    pinta(g, w, M, v ? v->abre : f.servicio ? abertura(f.en, parada) : 0, k, abordo_ >= 0 && v == vivo_ + abordo_);
    if (w.night() > .3f) for (int c : {0, kCoches - 1}) for (float x : {.8f, -.8f}) const_cast<WorldView&>(w).halo(M[c].point({x, 1.05f, c ? -8.5f : 8.5f}), c ? .7f : 1.6f, .9f, c ? HC_RED : HC_WHITE);
    // Quien conduce
    if (v && len(M[0].point({.35f, 1.6f, 7.4f}) - e) < 34 && f.v >= 0) { const float y = .30f; people.simple = true, people.draw(g, w, officerLook(900u + (uint32_t)k, false), seated(t_ + (float)k, 0, true, .42f), M[0] * translate({.35f, y, 7.25f}), w.night() > .3f ? 30 : 10, false); }
  }
  pasaje.draw(g, w, people);
}
Tren::Via Tren::enPatio(int v, float s) const {
  int i = pv_[v].a;
  while (i + 2 <= pv_[v].b && w_->via[i + 1].s < s) ++i;
  const WRail &a = w_->via[i], &b = w_->via[i + 1];
  const float t = clampf((s - a.s) / fmaxf(b.s - a.s, .1f), 0, 1);
  return {{mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t)}, norm(V3{b.x - a.x, b.y - a.y, b.z - a.z})};
}
// Los que descansan en los dos patios, Bayovar y Villa El Salvador: de dia la mitad de las vias, de noche casi todas. Cada uno en la suya, contra el tope
void Tren::patio(Gfx& g, const WorldView& w) const {
  const V3 e = w.eye();
  const float nn = w.night();
  for (int v = 0; v < npv_; ++v) {
    if (v % 2 && nn < .5f) continue;
    const bool rojo = v == 3;
    const float L = rojo ? kPasoR : kPaso, fin = pv_[v].largo - 9;
    if (pv_[v].largo < L * kCoches + 60) continue;
    for (int c = 0; c < kCoches; ++c) {
      const float s = fin - ((float)c + .5f) * L;
      const Via a = enPatio(v, s + 6.1f), b = enPatio(v, s - 6.1f);
      const float d = len(a.p - e);
      if (d > 620) continue;
      const V3 z = norm(a.p - b.p) * (c == kCoches - 1 ? -1.f : 1.f), x = norm(cross({0, 1, 0}, z)), y = cross(z, x), m = (a.p + b.p) * .5f + V3{0, kOrigen, 0};
      if (!g.visible(m + V3{0, 2, 0}, 10)) continue;
      M4 M;
      M.m[0] = x.x, M.m[1] = x.y, M.m[2] = x.z, M.m[4] = y.x, M.m[5] = y.y, M.m[6] = y.z, M.m[8] = z.x, M.m[9] = z.y, M.m[10] = z.z, M.m[12] = m.x, M.m[13] = m.y, M.m[14] = m.z;
      const ObjSet& q = *(c == 0 || c == kCoches - 1 ? punta_ : caja_)[rojo];
      const float k = d / w.lod();
      g.draw(q.pick(fmaxf(k, 21)), M);
      if (k > q.d2) continue;
      const M4 R = M * rotY(PI);
      for (const M4& h : {M, R}) g.draw(*hojaA_[rojo]->lod[0], h), g.draw(*hojaB_[rojo]->lod[0], h);
      g.draw(*(c == 0 || c == kCoches - 1 ? interiorC_ : interior_)->lod[1], M);
    }
  }
}
}  // namespace gp4
