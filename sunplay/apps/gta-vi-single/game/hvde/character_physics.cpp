#include "game/hvde/character_physics.h"
#include "game/opt/sonda.h"
#include "game/player/rig.h"
#include <algorithm>
namespace gp4 {
namespace {
constexpr float kH = 1 / 120.f, kG = 9.8f;
// De que hueso cuelga cada masa, cuanto pesa (kg), cuanto abulta y donde esta en reposo
struct Dato { Bone de; float kg, r; V3 en; };
const Dato kMasa[M_TOTAL] = {
    {B_PELVIS, 8, .105f, {.095f, .945f, 0}},        {B_PELVIS, 8, .105f, {-.095f, .945f, 0}},      {B_SPINE, 14, .115f, {0, 1.19f, 0}},
    {B_CHEST, 10, .095f, {.185f, 1.445f, -.01f}},   {B_CHEST, 10, .095f, {-.185f, 1.445f, -.01f}}, {B_HEAD, 5, .105f, {0, 1.66f, .02f}},
    {B_ARM_L, 2.2f, .05f, {.215f, 1.165f, -.015f}}, {B_FORE_L, 1.3f, .05f, {.225f, .915f, .015f}}, {B_ARM_R, 2.2f, .05f, {-.215f, 1.165f, -.015f}}, {B_FORE_R, 1.3f, .05f, {-.225f, .915f, .015f}},
    {B_THIGH_L, 5, .065f, {.100f, .515f, .005f}},   {B_SHIN_L, 2.5f, .075f, {.102f, .085f, -.02f}}, {B_THIGH_R, 5, .065f, {-.100f, .515f, .005f}},  {B_SHIN_R, 2.5f, .075f, {-.102f, .085f, -.02f}}};
constexpr float kTodo = 77;
// Huesos (min = max = 1) y topes (fraccion de la distancia en reposo)
struct Hueso { uint8_t a, b; float lo, hi; };
const Hueso kHueso[] = {
    {M_CADERA_I, M_CADERA_D, 1, 1}, {M_CADERA_I, M_CINTURA, 1, 1}, {M_CADERA_D, M_CINTURA, 1, 1}, {M_HOMBRO_I, M_HOMBRO_D, 1, 1}, {M_HOMBRO_I, M_CINTURA, 1, 1}, {M_HOMBRO_D, M_CINTURA, 1, 1},
    {M_CABEZA, M_HOMBRO_I, 1, 1}, {M_CABEZA, M_HOMBRO_D, 1, 1}, {M_HOMBRO_I, M_CODO_I, 1, 1}, {M_CODO_I, M_MANO_I, 1, 1}, {M_HOMBRO_D, M_CODO_D, 1, 1}, {M_CODO_D, M_MANO_D, 1, 1},
    {M_CADERA_I, M_RODILLA_I, 1, 1}, {M_RODILLA_I, M_PIE_I, 1, 1}, {M_CADERA_D, M_RODILLA_D, 1, 1}, {M_RODILLA_D, M_PIE_D, 1, 1},
    {M_HOMBRO_I, M_CADERA_I, .72f, 1.06f}, {M_HOMBRO_D, M_CADERA_D, .72f, 1.06f}, {M_HOMBRO_I, M_CADERA_D, .74f, 1.05f}, {M_HOMBRO_D, M_CADERA_I, .74f, 1.05f},   // la espalda se dobla y se tuerce, hasta cierto punto
    {M_CABEZA, M_CINTURA, .86f, 1.03f}};
struct Tope { uint8_t a, b; float lo, hi; };       // en metros
const Tope kTope[] = {
    {M_HOMBRO_I, M_MANO_I, .17f, 9}, {M_HOMBRO_D, M_MANO_D, .17f, 9}, {M_CADERA_I, M_PIE_I, .30f, 9}, {M_CADERA_D, M_PIE_D, .30f, 9},                   // codo y rodilla no se pliegan del todo
    {M_RODILLA_I, M_RODILLA_D, .13f, .80f}, {M_PIE_I, M_PIE_D, .13f, 1.35f}, {M_PIE_I, M_RODILLA_D, .13f, 9}, {M_PIE_D, M_RODILLA_I, .13f, 9},        // las piernas no se atraviesan
    {M_CODO_I, M_CINTURA, .20f, 9}, {M_CODO_D, M_CINTURA, .20f, 9}, {M_MANO_I, M_CINTURA, .18f, 9}, {M_MANO_D, M_CINTURA, .18f, 9},                    // ni los brazos el tronco
    {M_MANO_I, M_CABEZA, .17f, 9}, {M_MANO_D, M_CABEZA, .17f, 9}, {M_MANO_I, M_CADERA_D, .16f, 9}, {M_MANO_D, M_CADERA_I, .16f, 9},
    {M_RODILLA_I, M_HOMBRO_I, .26f, 9}, {M_RODILLA_D, M_HOMBRO_D, .26f, 9}, {M_RODILLA_I, M_CINTURA, .24f, 9}, {M_RODILLA_D, M_CINTURA, .24f, 9}, {M_CABEZA, M_RODILLA_I, .22f, 9}, {M_CABEZA, M_RODILLA_D, .22f, 9}};
struct Largos {
  float l[sizeof kHueso / sizeof kHueso[0]];
  Largos() { for (size_t i = 0; i < sizeof l / sizeof l[0]; ++i) l[i] = len(kMasa[kHueso[i].a].en - kMasa[kHueso[i].b].en); }
};
const Largos kLargo;
struct Ejes { V3 X, Y, Z, o; V3 to(V3 l) const { return X * l.x + Y * l.y + Z * l.z; } V3 back(V3 w) const { return {dot(X, w), dot(Y, w), dot(Z, w)}; } };
Ejes ejes(V3 izq, V3 der, V3 medio, float hacia) {   // hacia: +1 el punto medio queda por encima, -1 por debajo
  Ejes e;
  e.o = (izq + der) * .5f;
  e.X = norm(izq - der), e.Z = norm(cross(e.X, (medio - e.o) * hacia)), e.Y = cross(e.Z, e.X);
  return e;
}
Ejes cadera(const V3* p) { return ejes(p[M_CADERA_I], p[M_CADERA_D], p[M_CINTURA], 1); }
Ejes pechoDe(const V3* p) { return ejes(p[M_HOMBRO_I], p[M_HOMBRO_D], p[M_CINTURA], -1); }
struct Reparto {                                  // masa e inercia del cuerpo tal como esta ahora
  V3 c;
  float inv[6];                                   // inversa de la inercia: xx yy zz xy xz yz
  explicit Reparto(const V3* p) {
    for (int i = 0; i < M_TOTAL; ++i) c = c + p[i] * (kMasa[i].kg / kTodo);
    float xx = .4f, yy = .4f, zz = .4f, xy = 0, xz = 0, yz = 0;   // las masas no son puntos
    for (int i = 0; i < M_TOTAL; ++i) {
      const V3 r = p[i] - c;
      const float m = kMasa[i].kg;
      xx += m * (r.y * r.y + r.z * r.z), yy += m * (r.x * r.x + r.z * r.z), zz += m * (r.x * r.x + r.y * r.y), xy -= m * r.x * r.y, xz -= m * r.x * r.z, yz -= m * r.y * r.z;
    }
    const float a = yy * zz - yz * yz, b = xz * yz - xy * zz, d = xy * yz - xz * yy, k = 1 / fmaxf(xx * a + xy * b + xz * d, 1e-6f);
    inv[0] = a * k, inv[1] = (xx * zz - xz * xz) * k, inv[2] = (xx * yy - xy * xy) * k, inv[3] = b * k, inv[4] = d * k, inv[5] = (xy * xz - xx * yz) * k;
  }
  V3 giro(V3 L) const { return {inv[0] * L.x + inv[3] * L.y + inv[4] * L.z, inv[3] * L.x + inv[1] * L.y + inv[5] * L.z, inv[4] * L.x + inv[5] * L.y + inv[2] * L.z}; }
};
}  // namespace
V3 angulos(V3 X, V3 Y, V3 Z) {
  const float s = clampf(-Z.y, -1, 1);
  if (fabsf(s) > .9995f) return {s > 0 ? PI / 2 : -PI / 2, atan2f(s > 0 ? Y.x : -Y.x, X.x), 0};   // mirando justo arriba o abajo, los otros dos giros son uno
  return {asinf(s), atan2f(Z.x, Z.z), atan2f(X.y, Y.y)};
}
float Cuerpo::peso(int i) { return kMasa[i].kg / kTodo; }
void Cuerpo::empieza(const Joints& j, const M4& m, float talla) {
  const Pose q = solvePose(j);
  *this = Cuerpo{};
  talla_ = talla;
  for (int i = 0; i < M_TOTAL; ++i) p_[i] = a_[i] = m.pos() + m.dir(q.bone[kMasa[i].de].point(kMasa[i].en) * talla), piso_[i] = -1e9f;
  for (V3& c : codo_) c = {1, 0, 0};
  postura(j, .3f);
}
void Cuerpo::empuja(V3 v, V3 w) {
  const V3 c = centro();
  for (int i = 0; i < M_TOTAL; ++i) v_[i] = v + cross(w, p_[i] - c);
}
void Cuerpo::postura(const Joints& j, float fuerza) {
  const Pose q = solvePose(j);
  V3 s[M_TOTAL];
  for (int i = 0; i < M_TOTAL; ++i) s[i] = q.bone[kMasa[i].de].point(kMasa[i].en) * talla_;
  const Ejes c = cadera(s), t = pechoDe(s);
  for (int i = 0; i < M_TOTAL; ++i) {
    const bool brazo = i >= M_CABEZA && i <= M_MANO_D;
    meta_[i] = brazo ? t.back(s[i] - t.o) : c.back(s[i] - c.o);
  }
  fuerza_ = clampf(fuerza, 0, 1);
}
V3 Cuerpo::centro() const { V3 c; for (int i = 0; i < M_TOTAL; ++i) c = c + p_[i] * (kMasa[i].kg / kTodo); return c; }
V3 Cuerpo::velocidad() const { V3 c; for (int i = 0; i < M_TOTAL; ++i) c = c + v_[i] * (kMasa[i].kg / kTodo); return c; }
V3 Cuerpo::giro() const {
  const Reparto R(p_);
  const V3 v = velocidad();
  V3 L;
  for (int i = 0; i < M_TOTAL; ++i) L = L + cross(p_[i] - R.c, v_[i] - v) * kMasa[i].kg;
  return R.giro(L);
}
float Cuerpo::energia() const { float e = 0; for (int i = 0; i < M_TOTAL; ++i) e += .5f * dot(v_[i], v_[i]) * kMasa[i].kg / kTodo; return e; }
static M4 comoMatriz(const Ejes& e, V3 o) {
  M4 r;
  r.m[0] = e.X.x, r.m[1] = e.X.y, r.m[2] = e.X.z, r.m[4] = e.Y.x, r.m[5] = e.Y.y, r.m[6] = e.Y.z, r.m[8] = e.Z.x, r.m[9] = e.Z.y, r.m[10] = e.Z.z, r.m[12] = o.x, r.m[13] = o.y, r.m[14] = o.z;
  return r;
}
M4 Cuerpo::pelvis() const { const Ejes e = cadera(p_); return comoMatriz(e, e.o); }
M4 Cuerpo::pecho() const { const Ejes e = pechoDe(p_); return comoMatriz(e, e.o); }
bool Cuerpo::cuadra() const {
  for (int i = 0; i < M_TOTAL; ++i) if (!std::isfinite(p_[i].x + p_[i].y + p_[i].z + v_[i].x + v_[i].y + v_[i].z)) return false;
  for (int i = 0; i < 16; ++i) if (fabsf(len(p_[kHueso[i].a] - p_[kHueso[i].b]) / (kLargo.l[i] * talla_) - 1) > .20f) return false;
  return true;
}

void Cuerpo::musculos(float h) {
  if (fuerza_ < .01f) return;
  const Reparto R(p_);
  const V3 v = velocidad();
  V3 L;
  for (int i = 0; i < M_TOTAL; ++i) L = L + cross(p_[i] - R.c, v_[i] - v) * kMasa[i].kg;
  const V3 w = R.giro(L);
  const Ejes c = cadera(p_), t = pechoDe(p_);
  V3 d[M_TOTAL], P, G;
  for (int i = M_HOMBRO_I; i < M_TOTAL; ++i) {
    const bool brazo = i >= M_CABEZA && i <= M_MANO_D, tronco = i <= M_CABEZA;
    const V3 to = brazo ? t.o + t.to(meta_[i]) : c.o + c.to(meta_[i]);
    const float W = (tronco ? 17.f : 13.f) * fuerza_, lejos = 1.5f * W;   // cuanto mas fuerza, mas deprisa llega
    V3 a = (to - p_[i]) * (W * W) - (v_[i] - v - cross(w, p_[i] - R.c)) * lejos;
    const float most = tronco ? 260.f : 190.f, l = len(a);
    if (l > most) a = a * (most / l);
    d[i] = a * h;
    P = P + d[i] * (kMasa[i].kg / kTodo), G = G + cross(p_[i] - R.c, d[i]) * kMasa[i].kg;
  }
  const V3 g = R.giro(G);                          // lo que el conjunto habria ganado de la nada, se devuelve
  for (int i = 0; i < M_TOTAL; ++i) v_[i] = v_[i] + d[i] - P - cross(g, p_[i] - R.c);
}
void Cuerpo::huesos() {
  auto une = [&](int a, int b, float lo, float hi) {
    const V3 d = p_[b] - p_[a];
    const float l = sqrtf(fmaxf(dot(d, d), 1e-8f));
    if (l >= lo && l <= hi) return;
    const float ia = 1 / kMasa[a].kg, ib = 1 / kMasa[b].kg, e = (l - (l < lo ? lo : hi)) / (l * (ia + ib));
    p_[a] = p_[a] + d * (e * ia), p_[b] = p_[b] - d * (e * ib);
  };
  for (const Tope& q : kTope) une(q.a, q.b, q.lo * talla_, q.hi * talla_);
  // La rodilla solo dobla hacia atras, el muslo no pasa mucho por detras del cuerpo y la espalda no se parte
  const Ejes c = cadera(p_);
  for (int s = 0; s < 2; ++s) {
    const int H = s ? M_CADERA_D : M_CADERA_I, K = s ? M_RODILLA_D : M_RODILLA_I, F = s ? M_PIE_D : M_PIE_I;
    const V3 u = p_[K] - p_[H], w = p_[F] - p_[K];
    if (const float C = dot(c.X, cross(u, w)); C < 0) {
      const V3 gu = cross(w, c.X), gw = cross(c.X, u), gk = gu - gw;
      const float ih = 1 / kMasa[H].kg, ik = 1 / kMasa[K].kg, f = 1 / kMasa[F].kg, l = -C / fmaxf(ih * dot(gu, gu) + ik * dot(gk, gk) + f * dot(gw, gw), 1e-6f);
      p_[H] = p_[H] - gu * (l * ih), p_[K] = p_[K] + gk * (l * ik), p_[F] = p_[F] + gw * (l * f);
    }
    if (const float z = dot(p_[K] - p_[H], c.Z), lim = -.17f * talla_; z < lim) {
      const float ih = 1 / kMasa[H].kg, ik = 1 / kMasa[K].kg, e = (lim - z) / (ih + ik) * .5f;
      p_[K] = p_[K] + c.Z * (e * ik), p_[H] = p_[H] - c.Z * (e * ih);
    }
  }
  if (const float z = dot((p_[M_HOMBRO_I] + p_[M_HOMBRO_D]) * .5f - p_[M_CINTURA], c.Z), lim = -.11f * talla_; z < lim) {
    const float e = (lim - z) * .5f;
    for (int i : {M_HOMBRO_I, M_HOMBRO_D}) p_[i] = p_[i] + c.Z * (e * .6f);
    for (int i : {M_CADERA_I, M_CADERA_D}) p_[i] = p_[i] + c.Z * (e * .25f);
    p_[M_CINTURA] = p_[M_CINTURA] - c.Z * (e * 1.16f);   // el conjunto no se mueve
  }
  for (size_t i = 0; i < sizeof kHueso / sizeof kHueso[0]; ++i) une(kHueso[i].a, kHueso[i].b, kLargo.l[i] * kHueso[i].lo * talla_, kLargo.l[i] * kHueso[i].hi * talla_);
}
void Cuerpo::suelo(const Contexto& c) {          // que hay debajo: se pregunta una vez cada dos pasos
  const Ejes e = cadera(p_);
  GroundHit g;
  const V3 o = centro();
  if (!c.col->ground(o.x, o.z, o.y + .5f, g)) { for (bool& h : hay_) h = false; return; }
  n_ = g.n, mat_ = g.mat;
  for (int i = 0; i < M_TOTAL; ++i) {
    const float y = g.y - ((p_[i].x - o.x) * n_.x + (p_[i].z - o.z) * n_.z) / fmaxf(n_.y, .3f);
    uint8_t m;
    if (simple) { hay_[i] = p_[i].y - y < 1.1f, piso_[i] = y; continue; }
    hay_[i] = p_[i].y - y < 1.1f && c.col->height(p_[i].x, p_[i].z, fmaxf(p_[i].y, e.o.y) + .45f, piso_[i], m);
  }
}
void Cuerpo::coches(const Contexto& c, float h) {
  const V3 o = centro();
  for (int k = 0; k < Vehicles::kMax; ++k) {
    const Vehicle& q = (*c.cars)[k];
    if (q.mode == CarMode::None || k == c.propio) continue;
    const CarDims& D = Vehicles::dims(q.kind);
    const V3 r = o - q.p;
    if (const float R = D.length * .5f + 1.3f; r.x * r.x + r.z * r.z > R * R || fabsf(r.y) > D.height + 2.2f) continue;
    Caja b[2];
    const int nb = c.cars->cajas(q, b);
    const V3 cg = q.centro(), w = q.libre ? q.w : V3{0, q.yawRate, 0}, vc{q.v.x, q.libre || q.air ? q.vy : 0, q.v.z};
    for (int i = 0; i < M_TOTAL; ++i) {
      const float rad = kMasa[i].r;
      for (int j = 0; j < nb; ++j) {
        const V3 d = p_[i] - b[j].c, l{dot(d, b[j].e[0]), dot(d, b[j].e[1]), dot(d, b[j].e[2])};
        const float ex = fabsf(l.x) - b[j].h.x - rad, ey = fabsf(l.y) - b[j].h.y - rad, ez = fabsf(l.z) - b[j].h.z - rad;
        if (ex >= 0 || ey >= 0 || ez >= 0) continue;
        // Sale por la cara mas cercana, contando de donde venia respecto al coche
        const V3 rel = v_[i] - vc - cross(w, p_[i] - cg);
        const float s[3] = {l.x < 0 ? -1.f : 1.f, l.y < 0 ? -1.f : 1.f, l.z < 0 ? -1.f : 1.f};
        const float gx = -ex + clampf(dot(rel, b[j].e[0]) * s[0], 0, 12) * .03f, gy = -ey * (s[1] < 0 ? 3.f : 1.f) + clampf(dot(rel, b[j].e[1]) * s[1], 0, 12) * .03f, gz = -ez + clampf(dot(rel, b[j].e[2]) * s[2], 0, 12) * .03f;
        const int a = gx < gy && gx < gz ? 0 : gy < gz ? 1 : 2;
        const V3 n = b[j].e[a] * s[a];
        const float deep = fminf(a == 0 ? -ex : a == 1 ? -ey : -ez, .06f);
        p_[i] = p_[i] + n * deep, a_[i] = a_[i] + n * deep;   // sacarlo no lo lanza
        const float vn = dot(rel, n);
        if (vn < 0) {                              // la chapa cede: no rebota; y roza al resbalar por ella
          V3 t = rel - n * vn;
          const float lt = len(t), f = escurre ? 0 : fminf(-vn * .3f + 4 * h, lt);
          v_[i] = v_[i] - n * vn - (lt > 1e-3f ? t * (f / lt) : V3{});
          if (escurre && a == 1 && s[1] > 0) v_[i] = v_[i] + b[j].e[0] * ((dot(o - b[j].c, b[j].e[0]) < 0 ? -1.f : 1.f) * 9 * h);
          if (-vn > toque.v * .5f && -vn > 1) toque.coche = k, toque.at = p_[i], toque.n = n, toque.masa = i;
          choque_ += -vn * kMasa[i].kg / kTodo;
        }
      }
    }
  }
}
void Cuerpo::paso(float dt, const Contexto& c) {
  toque = Toque{}, apoya = false;
  debe_ += dt;
  int n = (int)(debe_ / kH + 1e-3f);
  if (n > 8) n = 8, debe_ = 8 * kH;               // una imagen muy tarde no se recupera a base de pasos
  debe_ -= (float)n * kH;
  if (debe_ < 0) debe_ = 0;
  if (!n) return;
  Collision::Cerca cerca;
  if (simple) cerca.libre = true; else c.col->look(cerca, centro(), 1.25f);
  const float mu = materiaDe(mat_) == Materia::Blando ? .85f : .58f;
  for (int k = 0; k < n; ++k) {
    if (!(k & 1)) suelo(c);
    if (!simple) musculos(kH);
    V3 was[M_TOTAL];
    for (int i = 0; i < M_TOTAL; ++i) {
      V3& v = v_[i];
      v.y -= kG * kH;
      v = v * (1 - .0032f * len(v) * kH);
      a_[i] = p_[i], was[i] = v;
    }
    choque_ = 0;
    coches(c, kH);
    for (int i = 0; i < M_TOTAL; ++i) p_[i] = p_[i] + v_[i] * kH, was[i] = v_[i];
    bool pisa[M_TOTAL] = {};
    V3 muro[M_TOTAL];
    for (int it = 0; it < (simple ? 2 : 4); ++it) {
      huesos();
      for (int i = 0; i < M_TOTAL; ++i) {
        if (!hay_[i]) continue;
        const float deep = (piso_[i] + kMasa[i].r - p_[i].y) * n_.y;
        if (deep <= 0) continue;
        p_[i] = p_[i] + n_ * deep, pisa[i] = true;
        V3 d = p_[i] - a_[i];                     // rozamiento: lo que resbala en este paso, hasta mu por lo que aprieta
        d = d - n_ * dot(d, n_);
        const float l = len(d), f = mu * deep;
        p_[i] = p_[i] - (l > f ? d * (f / l) : d);
      }
      if (cerca.libre || it != 1) continue;
      for (int i : {M_CABEZA, M_CADERA_I, M_CADERA_D, M_HOMBRO_I, M_HOMBRO_D, M_MANO_I, M_MANO_D, M_RODILLA_I, M_RODILLA_D, M_PIE_I, M_PIE_D}) {
        V3 q{p_[i].x, p_[i].y - .55f, p_[i].z}, m;
        if (!c.col->push(q, kMasa[i].r, .65f, &m, cerca)) continue;
        p_[i].x = q.x, p_[i].z = q.z, muro[i] = m;
      }
    }
    // Velocidad nueva: la que resulta de donde ha acabado cada masa. Contra el suelo bota muy poco
    float baja = 0, empuje = 0;
    mueve = 0;
    for (int i = 0; i < M_TOTAL; ++i) {
      V3 v = (p_[i] - a_[i]) * (1 / kH);
      const float most = len(was[i]) + 7, l = len(v);
      if (l > most) v = v * (most / l);
      const float g = kMasa[i].kg / kTodo;
      if (pisa[i]) {
        const float vn = dot(was[i], n_);
        if (vn < -2) v = v + n_ * (-vn * .10f);
        baja += fmaxf(0, dot(v, n_) - vn) * g, apoya = true;
        hundido = fmaxf(hundido, piso_[i] - p_[i].y);
      }
      if (const V3& m = muro[i]; dot(m, m) > .5f) empuje += fmaxf(0, dot(v, m) - dot(was[i], m)) * g, muroN_ = m, muroAt_ = p_[i];
      v_[i] = v, mueve += l * g;
    }
    // El golpe es lo que cambia la velocidad del cuerpo en una decima de segundo: caer de plano no es lo mismo que rodar
    suelo_ = suelo_ * (1 - kH / .10f) + fmaxf(0, baja - kG * kH * 1.3f), pared_ = pared_ * (1 - kH / .10f) + empuje, chapa_ = chapa_ * (1 - kH / .10f) + choque_;
    if (suelo_ > toque.v) toque.v = suelo_, toque.n = n_, toque.mat = materiaDe(mat_), toque.coche = -1, toque.at = centro() - n_ * .15f;
    if (pared_ > toque.v) toque.v = pared_, toque.n = muroN_, toque.mat = Materia::Hormigon, toque.coche = -1, toque.at = muroAt_;
    if (chapa_ > toque.v) toque.v = chapa_, toque.mat = Materia::Metal;
  }
}

// Un brazo o una pierna, de tres puntos a angulos: el hueso de arriba apunta a la articulacion y gira hasta que la bisagra queda donde
// dobla el de abajo. `c`: ejes de la cadera; `ch`: el pecho, en ellos; `codo`: hacia donde doblaba, por si ahora esta recto
static void miembro(Joints& j, const Ejes& c, const M4& ch, int side, bool brazo, V3 A, V3 B, V3 C, V3& codo) {
  auto en = [&](V3 w) {
    const V3 l = c.back(w);
    return brazo ? V3{ch.m[0] * l.x + ch.m[1] * l.y + ch.m[2] * l.z, ch.m[4] * l.x + ch.m[5] * l.y + ch.m[6] * l.z, ch.m[8] * l.x + ch.m[9] * l.y + ch.m[10] * l.z} : l;
  };
  const V3 u = norm(en(B - A)), f = norm(en(C - B));
  V3 h = (brazo ? cross(f, u) : cross(u, f)) + codo * .14f;
  h = h - u * dot(h, u);
  if (dot(h, h) < 1e-5f) h = fabsf(u.x) < .9f ? V3{1, 0, 0} - u * u.x : V3{0, 0, 1} - u * u.z;
  const V3 X = norm(h), Y = u * -1.f, Z = cross(X, Y);
  codo = X;
  const float ph = brazo ? (side ? -.107f : .107f) : (side ? -.0116f : .0116f);   // en reposo, el hueso no cuelga justo a plomo
  const auto [s, co] = sinCos(-ph);
  const float th = rig::acosQ(clampf(dot(u, f), -1, 1));
  const int b = brazo ? (side ? B_ARM_R : B_ARM_L) : side ? B_THIGH_R : B_THIGH_L;
  j.r[b] = angulos(X * co + Y * s, Y * co - X * s, Z);
  j.r[b + 1] = {brazo ? -(th - .137f) : th - .07f, 0, 0};
}
static const uint8_t kMiembro[4][3] = {{M_HOMBRO_I, M_CODO_I, M_MANO_I}, {M_HOMBRO_D, M_CODO_D, M_MANO_D}, {M_CADERA_I, M_RODILLA_I, M_PIE_I}, {M_CADERA_D, M_RODILLA_D, M_PIE_D}};
void Cuerpo::dibujo(Joints& j, M4& m) const {
  V3 p[M_TOTAL];
  const float k = clampf(debe_ / kH, 0, 1);        // va medio paso por delante de lo que se dibuja
  for (int i = 0; i < M_TOTAL; ++i) p[i] = lerp(a_[i], p_[i], k);
  const Ejes c = cadera(p), t = pechoDe(p);
  j = Joints{};
  auto& r = j.r;
  m = comoMatriz(c, c.o - c.Y * (.945f * talla_));
  // Espalda: lo que hay entre la cadera y el pecho, a medias entre las dos articulaciones
  const V3 e = angulos(c.back(t.X), c.back(t.Y), c.back(t.Z));
  r[B_SPINE] = r[B_CHEST] = e * .5f;
  // Con dos mitades iguales, el cuello no cae justo donde esta: el tronco entero gira desde la cintura lo que falta
  const V3 eje = rig::rest(B_SPINE), va = norm(rig::chest(j).point(rig::rest(B_HEAD)) - eje), vb = norm(c.back(t.o + t.Y * ((rig::rest(B_HEAD).y - 1.445f) * talla_) - c.o) * (1 / talla_) + V3{0, .945f, 0} - eje);
  const V3 x = cross(va, vb);
  const float co = dot(va, vb);
  if (co > -.5f) {
    const M4 S = rotY(r[B_SPINE].y) * rotX(r[B_SPINE].x) * rotZ(r[B_SPINE].z);
    auto gira = [&](V3 u) { return u * co + cross(x, u) + x * (dot(x, u) / (1 + co)); };
    r[B_SPINE] = angulos(gira(columna(S, 0)), gira(columna(S, 1)), gira(columna(S, 2)));
  }
  const M4 ch = rig::chest(j);
  const V3 l = c.back(p[M_CABEZA] - (t.o + t.Y * (.105f * talla_)));
  const V3 cuello{ch.m[0] * l.x + ch.m[1] * l.y + ch.m[2] * l.z, ch.m[4] * l.x + ch.m[5] * l.y + ch.m[6] * l.z, ch.m[8] * l.x + ch.m[9] * l.y + ch.m[10] * l.z};
  r[B_HEAD] = {clampf(atan2f(cuello.z, cuello.y) - .136f, -.75f, .75f), 0, clampf(-atan2f(cuello.x, cuello.y), -.55f, .55f)};
  for (int q = 0; q < 4; ++q) {
    const int b = q < 2 ? (q ? B_ARM_R : B_ARM_L) : q == 3 ? B_THIGH_R : B_THIGH_L;
    miembro(j, c, ch, q & 1, q < 2, p[kMiembro[q][0]], p[kMiembro[q][1]], p[kMiembro[q][2]], codo_[q]);
    r[b + 2] = q < 2 ? V3{-.12f, 0, 0} : V3{.22f, 0, 0};
  }
  if (apoya) posado(j, m, talla_, {}, n_, piso_);   // el dibujo no pone cada hueso justo en su masa: que nada asome por debajo
}
// Al fundir la postura que deja la caida con la de levantarse, un brazo o una pierna podria pasar por debajo del suelo: aqui se queda encima
void posado(Joints& j, const M4& m, float talla, V3 suelo, V3 n, const float* piso) {
  const Pose q = solvePose(j);
  Ejes c;
  c.X = columna(m, 0), c.Y = columna(m, 1), c.Z = columna(m, 2), c.o = m.pos();
  const M4 ch = rig::chest(j);
  auto bajo = [&](int i, V3 q, float r) { return piso ? (piso[i] + r - q.y) * n.y : r - dot(q - suelo, n); };   // cuanto se mete
  for (int k = 0; k < 4; ++k) {
    const bool brazo = k < 2;
    V3 p[3];
    float r[3], hondo = 0;
    for (int i = 0; i < 3; ++i) {
      const Dato& d = kMasa[kMiembro[k][i]];
      p[i] = c.o + m.dir(q.bone[d.de].point(d.en) * talla), r[i] = d.r * .8f;
      if (i) hondo = fmaxf(hondo, bajo(kMiembro[k][i], p[i], r[i]));
    }
    if (hondo <= 0) continue;
    const float l1 = len(p[1] - p[0]), l2 = len(p[2] - p[1]);
    for (int it = 0; it < 6; ++it) {
      for (int i = 1; i < 3; ++i) if (const float d = bajo(kMiembro[k][i], p[i], r[i]); d > 0) p[i] = p[i] + n * d;
      p[1] = p[0] + norm(p[1] - p[0]) * l1;
      p[2] = p[1] + norm(p[2] - p[1]) * l2;
    }
    const int b = brazo ? (k ? B_ARM_R : B_ARM_L) : k == 3 ? B_THIGH_R : B_THIGH_L;
    V3 codo = columna(q.bone[b], 0);               // en los ejes de la cadera
    if (brazo) codo = alReves(ch, codo);
    Joints f = j;
    miembro(f, c, ch, k & 1, brazo, p[0], p[1], p[2], codo);
    acerca(f, j);
    const float w = smooth(0, .05f, hondo);
    j.r[b] = lerp(j.r[b], f.r[b], w), j.r[b + 1] = lerp(j.r[b + 1], f.r[b + 1], w);
  }
}
}  // namespace gp4
