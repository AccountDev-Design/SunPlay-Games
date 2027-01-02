#include "metro.h"
#include <algorithm>
namespace vi {
// ---- La obra de cada estacion -----------------------------------------------------------------------------------------------------------------
static struct { float ux, uz, r, corre; const WPieza* p; int pisos, z; const WObra* w; } gObra[kEstaciones];   // giro: hacia el norte, por la via; radio; sus piezas: z, y hasta `pisos` las que se pisan
static const WMayor* gMayor = nullptr;
static int gMayores = 0;
Anden anden(const WStation& q) {
  // El giro sale del edificio: su fachada mira al lado izquierdo de la via
  Anden a;
  a.A = -q.anden, a.H = q.landen / 2, a.R = q.y + 1.05f;
  const float tope = q.tipo ? 8.9f : 7.2f;       // como en estaciones.py
  a.zi = minF2(q.izq1, tope) - .3f, a.zd = minF2(-q.der1, tope) - .3f;
  a.o = {q.x, q.y, q.z}, a.ux = 0, a.uz = -1;
  return a;
}
void preparaMetro(const WStation* q, int n, const WRail* via, int nvia, const WObra* obra, const WMayor* mayor, int nmayor) {
  estaciones = q, numEstaciones = std::min(n, kEstaciones), gMayor = mayor, gMayores = nmayor;
  for (int i = 0; i < numEstaciones; ++i) {
    auto en = [&](float s) { int k = 0; while (k + 2 < nvia && via[k + 1].s < s) ++k; const float t = (s - via[k].s) / maxF2(via[k + 1].s - via[k].s, .1f); return V3{mix(via[k].x, via[k + 1].x, t), 0, mix(via[k].z, via[k + 1].z, t)}; };
    const V3 d = norm(en(q[i].s - 30) - en(q[i].s + 30));
    gObra[i] = {d.x, d.z, maxF2(q[i].landen / 2 + fabsf(q[i].anden) + 4, obra[i].r + .5f), q[i].corre, nullptr, 0, 0, obra + i};
  }
}
void ponObra(int e, const WPieza* p, int n) {
  auto& o = gObra[e];
  o.p = n ? p : nullptr, o.z = o.pisos = 0;
  if (!n) return;
  while (o.pisos < n && p[o.pisos].tipo <= TP_MECANICA) ++o.pisos;
  o.z = n;
}
bool tieneObra(int e) { return gObra[e].z > 0; }
static Anden de(int e) {
  Anden a = anden(estaciones[e]);
  return a.ux = gObra[e].ux, a.uz = gObra[e].uz, a;
}
int estacionDe(float x, float z, float margen) {
  if (!estaciones) return -1;
  for (int i = 0; i < numEstaciones; ++i) {
    const float dx = x - estaciones[i].x, dz = z - estaciones[i].z, r = gObra[i].r + margen;
    if (dx * dx + dz * dz < r * r) return i;
  }
  return -1;
}
Anden andenDe(int e) { return de(e); }
bool enTorno(V3 P) {
  const int e = estacionDe(P.x, P.z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local(P);
  const float y = p.y - a.o.y;
  for (int k = gObra[e].pisos; k < gObra[e].z; ++k) {
    if (gObra[e].p[k].tipo != TP_TORNO) continue;
    const Pieza q(gObra[e].p[k], gObra[e].corre);
    if (fabsf(y - q.y0) > .6f) continue;
    const bool z = q.ejeZ && q.z1 - q.z0 > q.x1 - q.x0;   // en casi todas se pasa a lo largo de la via; en San Borja Sur, de traves
    if (z ? p.z > q.z0 && p.z < q.z1 && fabsf(p.x - (q.x0 + q.x1) / 2) < .9f : p.x > q.x0 && p.x < q.x1 && fabsf(p.z - (q.z0 + q.z1) / 2) < .9f) return true;
  }
  return false;
}
int entradas(int e) { return gObra[e].w->nboca; }
V3 entradaDe(int e, int cual) {
  const Anden a = de(e);
  const WObra& w = *gObra[e].w;
  const int k = cual < w.nboca ? cual : 0;
  V3 p = a.world(w.nboca ? V3{w.boca[k][0], 0, w.boca[k][1]} : V3{a.A, 0, 10});
  return p.y = mundo->terrain(p.x, p.z) + kCurb, p;
}
bool ascensor(V3 P, V3& sale) {
  const int e = estacionDe(P.x, P.z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local(P);
  for (int k = gObra[e].pisos; k < gObra[e].z; ++k) {
    if (gObra[e].p[k].tipo != TP_ASCENSOR) continue;
    const Pieza q(gObra[e].p[k], gObra[e].corre);
    const float w = q.z0 + q.z1 > 0 ? 1.f : -1.f, dentro = w > 0 ? q.z0 : q.z1;   // la puerta mira a la via: arriba da al anden y abajo a la sala
    if (p.x < q.x0 - .2f || p.x > q.x1 + .2f || (dentro - p.z) * w < -.1f || (dentro - p.z) * w > 1.5f) continue;
    const float abajo = a.o.y + q.y0 + .2f, arriba = a.o.y + q.y1 - 2.9f, x = (q.x0 + q.x1) / 2;
    if (fabsf(P.y - abajo) < 1.2f) return sale = a.world({x, arriba, dentro - .75f * w}), true;
    if (fabsf(P.y - arriba) < 1.2f) return sale = a.world({x, abajo, dentro - .75f * w}), true;
  }
  return false;
}
// Superficies: de todo lo que se pisa en ese punto, lo mas alto a lo que se llega de un paso
bool suelaMetro(float x, float z, float y, float& h) {
  const int e = estacionDe(x, z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local({x, 0, z});
  const float tope = y + 1 - a.o.y;
  const int px = (int)((p.x - gObra[e].corre) * 256), pz = (int)(p.z * 256);
  bool ok = false;
  for (int k = 0; k < gObra[e].pisos; ++k) {
    const WPieza& w = gObra[e].p[k];
    if (px < w.x0 - 6 || px > w.x1 + 6 || pz < w.z0 - 6 || pz > w.z1 + 6) continue;
    const float q = Pieza(w, gObra[e].corre).alto(p.x, p.z);
    if (q <= tope && (!ok || q + a.o.y > h)) h = q + a.o.y, ok = true;
  }
  return ok;
}
static bool esAnden(const Pieza& q) { return fabsf(q.y0 - 1.05f) < .01f && minF2(fabsf(q.z0), fabsf(q.z1)) < kBorde + .1f; }
namespace {
// Empuja un circulo fuera de una caja, por la cara mas cercana
bool saca(float& x, float& z, float r, float x0, float z0, float x1, float z1) {
  const float cx = clampf(x, x0, x1), cz = clampf(z, z0, z1), dx = x - cx, dz = z - cz, d2 = dx * dx + dz * dz;
  if (d2 >= r * r) return false;
  if (d2 > 1e-8f) { const float d = sqrtf(d2); return x = cx + dx / d * r, z = cz + dz / d * r, true; }
  const float a = x - x0, b = x1 - x, c = z - z0, e = z1 - z, k = minF2(minF2(a, b), minF2(c, e));
  if (k == a) x = x0 - r; else if (k == b) x = x1 + r; else if (k == c) z = z0 - r; else z = z1 + r;
  return true;
}
template <class F> void macizos(const Pieza& q, F f) {   // las cajas que paran el paso
  // El canto del anden (TP_BORDE) no para a nadie: a la via se puede bajar
  switch (q.tipo) {
    case TP_MURO: case TP_ANTEPECHO: case TP_VIDRIO: case TP_REJA: case TP_TORNO: case TP_BOLETERIA: case TP_COLUMNA: case TP_MAQUINA: case TP_ASCENSOR: case TP_FACHADA: case TP_TECHO: case TP_BARANDA: case TP_TOTEM: case TP_SETO: case TP_CERAMICO: f(q.x0, q.z0, q.x1, q.z1, q.y0, q.y1); break;
    case TP_PORTICO: {
      const float z = q.z0 + q.z1 > 0 ? q.z1 - .3f : q.z0;
      f(q.x0, z, q.x0 + .3f, z + .3f, q.y0, q.y1), f(q.x1 - .3f, z, q.x1, z + .3f, q.y0, q.y1);
      break;
    }
    default: break;
  }
}
}  // namespace
bool entreAndenes(float x, float z) {
  const int e = estacionDe(x, z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local({x, 0, z});
  return fabsf(p.x - a.A) < a.H + .4f && fabsf(p.z) < kBorde + 2;
}
bool bajoAnden(float x, float z, float y) {
  const int e = estacionDe(x, z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local({x, 0, z});
  return fabsf(p.x - a.A) < a.H && fabsf(p.z) < kBorde && fabsf(y - a.o.y) < .6f;
}
bool chocaMetro(V3& P, float r, float alto, V3* n, float* dep) {
  const int e = estacionDe(P.x, P.z, r);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local(P);
  const float y = p.y - a.o.y;
  float x = p.x, z = p.z;
  bool toca = false;
  const int mx = (int)(r * 256) + 8, px = (int)((p.x - gObra[e].corre) * 256), pz = (int)(p.z * 256);
  for (int k = 0; k < gObra[e].z; ++k) {
    const WPieza& w = gObra[e].p[k];
    if (px < w.x0 - mx || px > w.x1 + mx || pz < w.z0 - mx || pz > w.z1 + mx) continue;
    const Pieza q(w, gObra[e].corre);
    if (q.tipo == TP_PISO) {                     // desde la via, el anden es una pared de un metro: se salta encima
      if (esAnden(q) && y < q.y0 - .56f && y + alto > q.y0 - (q.dato & PD_MACIZO ? 2.2f : .75f)) toca |= saca(x, z, r, q.x0, q.z0, q.x1, q.z1);
      continue;
    }
    if (q.tipo == TP_ESCALERA || q.tipo == TP_MECANICA) {
      if (q.ejeZ || x < q.x0 || x > q.x1) continue;
      const float h = q.alto(x, z), bajo = minF2(q.y0, q.y1);
      if (fabsf(y - h) < 1.05f && h > bajo + .4f) {      // en la escalera, entre sus barandas; desde fuera, la baranda para
        const float c = (q.z0 + q.z1) / 2, m = (q.z1 - q.z0) / 2, k = maxF2(.05f, m - minF2(r, m - .06f));
        if (fabsf(z - c) <= m + .02f) { if (fabsf(z - c) > k) z = c + (z > c ? k : -k), toca = true; }
        else if (fabsf(z - c) < m + r) z = c + (z > c ? m + r : -m - r), toca = true;
      } else if (y < h - 1.05f && h - .35f < y + alto)   // debajo, donde no cabe una persona
        toca |= saca(x, z, r, q.x0, q.z0, q.x1, q.z1);
      continue;
    }
    macizos(q, [&](float x0, float z0, float x1, float z1, float y0, float y1) { if (y1 > y + .45f && y0 < y + alto) toca |= saca(x, z, r, x0, z0, x1, z1); });
  }
  if (!toca) return false;
  const V3 q = a.world({x, 0, z}), v{x - p.x, 0, z - p.z};
  const float d = sqrtf(v.x * v.x + v.z * v.z);
  if (d < 1e-5f) return false;
  if (!dep || d > *dep) {
    if (n) { const V3 k = a.world({v.x / d, 0, v.z / d}); *n = {k.x - a.o.x, 0, k.z - a.o.z}; }
    if (dep) *dep = d;
  }
  P.x = q.x, P.z = q.z;
  return true;
}
void rayoMetro(V3 o, V3 d, float& far, Hit& hit) {
  const int e = estacionDe(o.x, o.z, 0);
  if (e < 0) return;
  const Anden a = de(e);
  const V3 p = a.local(o), k = a.local({a.o.x + d.x, d.y, a.o.z + d.z}), q{p.x, p.y - a.o.y, p.z};
  auto inv = [](float v) { return fabsf(v) < 1e-6f ? (v < 0 ? -1e6f : 1e6f) : 1 / v; };
  const float ix = inv(k.x), iy = inv(d.y), iz = inv(k.z);
  for (int j = gObra[e].pisos; j < gObra[e].z; ++j)
    macizos(Pieza(gObra[e].p[j], gObra[e].corre), [&](float x0, float z0, float x1, float z1, float y0, float y1) {
      if (const uint8_t t = gObra[e].p[j].tipo; t == TP_TORNO || t == TP_REJA || t == TP_BARANDA || t == TP_SETO) return;   // no tapan la vista
      float t0 = (x0 - q.x) * ix, t1 = (x1 - q.x) * ix, u0 = (y0 - q.y) * iy, u1 = (y1 - q.y) * iy, v0 = (z0 - q.z) * iz, v1 = (z1 - q.z) * iz;
      if (t0 > t1) std::swap(t0, t1);
      if (u0 > u1) std::swap(u0, u1);
      if (v0 > v1) std::swap(v0, v1);
      const float in = maxF2(t0, maxF2(u0, v0)), out = minF2(t1, minF2(u1, v1));
      if (in <= 0 || in > out || in >= far) return;
      far = in, hit.building = -1;
      const V3 m = in == t0 ? V3{k.x > 0 ? -1.f : 1.f, 0, 0} : in == u0 ? V3{0, d.y > 0 ? -1.f : 1.f, 0} : V3{0, 0, k.z > 0 ? -1.f : 1.f}, w = a.world({m.x, 0, m.z});
      hit.n = {w.x - a.o.x, m.y, w.z - a.o.z};
    });
}
// Ejes del edificio: x crece hacia el norte y z hacia la izquierda, los mismos que los de Anden
int cajas(const Building& b, Box* o, int max) {
  int n = 0;
  auto add = [&](float x0, float z0, float x1, float z1, float y0, float y1) { if (n < max) o[n++] = {x0, z0, x1, z1, y0, y1}; };
  const WStation& q = estaciones[b.look & 31];
  const Anden a = anden(q);
  add(a.A - a.H, kBorde, a.A + a.H, a.zi, a.R - .75f, a.R), add(a.A - a.H, -a.zd, a.A + a.H, -kBorde, a.R - .75f, a.R);
  const float L = q.largo / 2;
  add(-L, q.izq0, L, q.izq1, a.R + 3.5f, a.R + 3.9f), add(-L, q.der1, L, q.der0, a.R + 3.5f, a.R + 3.9f);
  return n;
}

// ---- Dibujo de una estacion ------------------------------------------------------------------------------------------------------------------
namespace {
void baranda(Mesher& m, V3 p, V3 q, bool near, float s) {   // por los dos lados; s: hacia que lado crece z
  const V3 h{0, 1.0f, 0}, c{0, .06f, 0};
  const float l = len(q - p) / 2;
  m.quad(MT_REJA, p, q, q + h, p + h, {0, 1}, {l, 1}, {l, .5f}, {0, .5f}), m.quad(MT_REJA, q, p, p + h, q + h, {0, 1}, {l, 1}, {l, .5f}, {0, .5f});
  if (near) { if (s > 0) m.quad(MT_STEEL, p + h, q + h, q + h + c, p + h + c); else m.quad(MT_STEEL, q + h, p + h, p + h + c, q + h + c); }
}
// Un tramo de escalera. Se dibuja en el eje x; si baja de lado, se cambian los ejes
void tramo(Mesher& m, const Pieza& q, float Y, bool near, float cada, Mt bajo) {
  const bool mec = q.tipo == TP_MECANICA;
  auto V = [&](float u, float y, float v) { return q.ejeZ ? V3{v, Y + y, u} : V3{u, Y + y, v}; };
  const float u0 = q.ejeZ ? q.z0 : q.x0, u1 = q.ejeZ ? q.z1 : q.x1, v0 = q.ejeZ ? q.x0 : q.z0, v1 = q.ejeZ ? q.x1 : q.z1, l = (u1 - u0) / 1.5f, g = .34f;
  auto cara = [&](Mt t, V3 a, V3 b, V3 c, V3 d, V2 ta = {}, V2 tb = {}, V2 tc = {}, V2 td = {}) { if (q.ejeZ) m.quad(t, b, a, d, c, tb, ta, td, tc); else m.quad(t, a, b, c, d, ta, tb, tc, td); };   // al cambiar los ejes se invierte el giro
  const V3 A = V(u0, q.y0, v0), B = V(u0, q.y0, v1), C = V(u1, q.y1, v1), D = V(u1, q.y1, v0), b{0, -g, 0};
  cara(mec ? MT_DARK : MT_STEPS, B, C, D, A, {0, 0}, {0, l}, {1, l}, {1, 0});
  cara(bajo, A + b, D + b, C + b, B + b, {0, 0}, {l / 3, 0}, {l / 3, .8f}, {0, .8f});
  cara(MT_GREY, B + b, C + b, C, B), cara(MT_GREY, D + b, A + b, A, D);
  if (mec && near) {                             // peldanos claros cada metro y balaustradas de acero y vidrio
    const int n = (int)((u1 - u0) / cada);
    for (int i = 0; i < n; ++i) { const float t = ((float)i + .5f) / (float)n, u = mix(u0, u1, t), y = mix(q.y0, q.y1, t), s = (q.y1 - q.y0) / (u1 - u0); cara(MT_GREY, V(u - .05f, y + .02f - s * .05f, v1 - .12f), V(u + .05f, y + .02f + s * .05f, v1 - .12f), V(u + .05f, y + .02f + s * .05f, v0 + .12f), V(u - .05f, y + .02f - s * .05f, v0 + .12f)); }
  }
  for (float v : {v0, v1}) {
    const V3 p = V(u0, q.y0, v), r = V(u1, q.y1, v);
    if (!mec) { baranda(m, p, r, near, v == v0 ? -1.f : 1.f); continue; }
    const V3 h{0, .95f, 0}, c{0, .1f, 0};
    m.quad(MT_STEEL, p, r, r + h, p + h), m.quad(MT_STEEL, r, p, p + h, r + h);
    if (near) m.quad(MT_DARK, p + h, r + h, r + h + c, p + h + c), m.quad(MT_DARK, r + h, p + h, p + h + c, r + h + c);
  }
}
}  // namespace
// Con que se viste cada una: cubierta por fuera y por dentro, canto, muros de la sala y boveda del vestibulo. El 0, las trece de Bayovar a Arriola. Comprobado con fotos: el amarillo
// de Angamos, la cubierta gris con arcos sobre las vias de San Borja Sur, la ceramica de Maria Auxiliadora, la boveda azul de Pumacahua y la de hormigon de Villa El Salvador
struct Pinta { Mt techo, cielo, canto, muro, boveda; bool arcos; };
static const Pinta kPinta[14] = {
  {MT_METAL, MT_CIELO, MT_PINT1, MT_WHITE, MT_METAL, false},
  {MT_METAL, MT_CIELO, MT_STEEL, MT_TANQUE, MT_METAL, true}, {MT_METAL, MT_CIELO, MT_STEEL, MT_WHITE, MT_METAL, true}, {MT_AMAR, MT_CIELO, MT_TANQUE, MT_TANQUE, MT_METAL, true},
  {MT_METAL, MT_CIELO, MT_STEEL, MT_TANQUE, MT_METAL, true}, {MT_METAL, MT_CIELO, MT_STEEL, MT_TANQUE, MT_METAL, true}, {MT_METAL, MT_CIELO, MT_STEEL, MT_TANQUE, MT_METAL, true},
  {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_ROJIZO, false},
  {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_AZUL, false}, {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_AZUL, false}, {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_AZUL, false},
  {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_AZUL, false}, {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_AZUL, false}, {MT_ROJIZO, MT_ROJIZO, MT_STEEL, MT_WALL0, MT_BASE, false}};
void estacion(Mesher& m, const Building& b, bool near) {
  const int e = b.look & 31;
  const WStation& q = estaciones[e];
  const Anden a = anden(q);
  const Pinta& T = kPinta[q.estilo < 14 ? q.estilo : 0];
  const bool ras = q.tipo == 1, nueva = q.estilo > 0, mucha = nueva && gObra[e].z > 200;   // mucha: con dos salas completas, lo repetido va algo mas espaciado para que quepa en la mesa de trabajo
  m.street = -1e6f;
  const float L = q.largo / 2, x0 = a.A - a.H, x1 = a.A + a.H, Y = q.y, R = a.R;
  // Un tramo de losa, pared o techo a lo largo de la via, partido para que la luz y la textura no se estiren
  auto tira = [&](float xa, float xb, float paso, auto f) { const int k = std::max(1, (int)ceilf((xb - xa) / paso)); for (int i = 0; i < k; ++i) f(mix(xa, xb, (float)i / (float)k), mix(xa, xb, (float)(i + 1) / (float)k)); };
  auto pieza = [&](auto f) { for (int k = 0; k < gObra[e].z; ++k) f(Pieza(gObra[e].p[k], gObra[e].corre)); };
  // Hasta donde llega la losa del anden en ese punto, y si por alli se sale a una escalera
  auto ancho = [&](float x, float w, bool& boca) { float z = 0; pieza([&](const Pieza& p) { if (p.tipo == TP_PISO && fabsf(p.y0 - 1.05f) < .01f && (p.z0 + p.z1) * w > 0 && x >= p.x0 && x <= p.x1) { const float o = w > 0 ? p.z1 : -p.z0, i = w > 0 ? p.z0 : -p.z1; if (i < kBorde + .1f) z = maxF2(z, o); else boca = true; } }); return z; };
  for (float w : {1.f, -1.f}) {
    const float fuera = w > 0 ? a.zi : a.zd, in = kBorde * w;
    // Canto blanco y franja amarilla de aviso, a lo largo de todo el anden
    tira(x0, x1, near ? 24 : 60, [&](float xa, float xb) {
      const float e0 = (kBorde + .42f) * w, e1 = (kBorde + .82f) * w;
      m.quad(nueva ? MT_AMAR : MT_NEONA, {xa, R + .015f, maxF2(e0, e1)}, {xb, R + .015f, maxF2(e0, e1)}, {xb, R + .015f, minF2(e0, e1)}, {xa, R + .015f, minF2(e0, e1)});
      if (near) m.quad(MT_WHITE, {xa, R + .012f, maxF2(in, in + .16f * w)}, {xb, R + .012f, maxF2(in, in + .16f * w)}, {xb, R + .012f, minF2(in, in + .16f * w)}, {xa, R + .012f, minF2(in, in + .16f * w)});
    });
    // Mensulas que llevan el vuelo del anden al borde del tablero
    if (near && !ras) for (float x = x0 + 3; x < x1; x += mucha ? 18 : 12) {
      const float p = 4.55f * w, k = (fuera - .1f) * w;
      const V3 A{x - .22f, R - .75f, p}, B{x - .22f, R - .75f, k}, C{x - .22f, R - 2.1f, p}, d{.44f, 0, 0};
      const uint8_t ao[3] = {200, 200, 170};
      if (w > 0) m.tri(MT_GREY, C, B, A, ao), m.tri(MT_GREY, A + d, B + d, C + d, ao), m.quad(MT_GREY, C, C + d, B + d, B);
      else m.tri(MT_GREY, A, B, C, ao), m.tri(MT_GREY, C + d, B + d, A + d, ao), m.quad(MT_GREY, B, B + d, C + d, C);
    }
    // Cubierta curva: cuatro paneles, del alero de fuera a la cumbrera junto a la via. De donde a donde, lo dice la planta de cada estacion
    const float t0 = (w > 0 ? q.izq0 : -q.der0), t1 = (w > 0 ? q.izq1 : -q.der1), largo = t1 - t0;
    constexpr int P = 4;
    float zz[P + 1], yy[P + 1];
    for (int i = 0; i <= P; ++i) { const float k = (float)i / P; zz[i] = (t1 - largo * k) * w, yy[i] = R + 2.75f + (1.3f + largo * .10f) * sinF(k * PI * .55f); }
    tira(-L, L, near ? 40 : 60, [&](float xa, float xb) {
      for (int i = 0; i < P; ++i) {
        const V3 A{xa, yy[i], zz[i]}, B{xb, yy[i], zz[i]}, C{xb, yy[i + 1], zz[i + 1]}, D{xa, yy[i + 1], zz[i + 1]}, u{0, -.10f, 0};
        const float v = largo / P / 3, r = (xb - xa) / 3;
        if (w > 0) m.quad(T.techo, A, B, C, D, {0, v}, {r, v}, {r, 0}, {0, 0}); else m.quad(T.techo, B, A, D, C, {0, v}, {r, v}, {r, 0}, {0, 0});
        if (w > 0) m.quad(T.cielo, B + u, A + u, D + u, C + u, {0, v}, {r, v}, {r, 0}, {0, 0}); else m.quad(T.cielo, A + u, B + u, C + u, D + u, {0, v}, {r, v}, {r, 0}, {0, 0});
      }
      // Canto de la cubierta, por fuera y junto a la via
      const V3 u{0, -.26f, 0};
      const V3 A{xa, yy[0], zz[0]}, B{xb, yy[0], zz[0]}, C{xa, yy[P], zz[P]}, D{xb, yy[P], zz[P]};
      if (w > 0) m.quad(T.canto, A + u, B + u, B, A), m.quad(T.canto, D + u, C + u, C, D); else m.quad(T.canto, B + u, A + u, A, B), m.quad(T.canto, C + u, D + u, D, C);
    });
    // Testeros
    for (float s : {1.f, -1.f}) for (int i = 0; i < P; ++i) {
      const V3 A{L * s, yy[i], zz[i]}, B{L * s, yy[i + 1], zz[i + 1]}, u{0, -.26f, 0};
      if (w * s > 0) m.quad(T.canto, A + u, B + u, B, A); else m.quad(T.canto, B + u, A + u, A, B);
    }
    // Porticos: pie derecho en el borde del anden y brazo que sigue la curva
    for (float x = maxF2(-L, x0) + 3; x < minF2(L, x1) - 1; x += !near ? 24.f : mucha ? 16.f : 12.f) {
      bool boca = false;
      const float z = minF2(ancho(x, w, boca), t1);
      if (z < kBorde + .5f) continue;
      const float k = (z - .42f) * w;
      m.box(MT_STEEL, {x - .13f, R, minF2(k, k + .26f * w)}, {x + .13f, yy[1] - .1f, maxF2(k, k + .26f * w)}, 0, 12);
      if (near) for (int i = 0; i < P; i += 2) {
        const V3 A{x - .09f, yy[i] - .34f, zz[i]}, B{x - .09f, yy[i + 2] - .34f, zz[i + 2]}, d{.18f, 0, 0}, h{0, .24f, 0};
        if (w > 0) m.quad(MT_STEEL, B, A, A + h, B + h), m.quad(MT_STEEL, A + d, B + d, B + d + h, A + d + h);
        else m.quad(MT_STEEL, A, B, B + h, A + h), m.quad(MT_STEEL, B + d, A + d, A + d + h, B + d + h);
      }
      if (near) m.box(MT_LAMP, {x + 4.6f, yy[2] - .28f, zz[2]}, {x + 7.2f, yy[2] - .20f, zz[2] + .16f}, 0, 4 | 1 | 2);
    }
    // Bancas contra el cerramiento, donde no hay escalera
    if (near) for (float x = x0 + 12; x < x1 - 8; x += 17) {
      bool boca = false;
      if (minF2(ancho(x, w, boca), ancho(x + 2.4f, w, boca)) < fuera - .05f || boca) continue;
      const float z0 = (fuera - .75f) * w, z1 = (fuera - .28f) * w;
      m.box(MT_STEEL, {x, R + .42f, minF2(z0, z1)}, {x + 2.4f, R + .48f, maxF2(z0, z1)}), m.box(MT_STEEL, {x + .25f, R, minF2(z0, z1) + .15f}, {x + 2.15f, R + .42f, maxF2(z0, z1) - .15f}, 0, 12);
    }
  }
  // Los arcos que van de una cubierta a la otra por encima de las vias
  if (T.arcos) for (float x = -L + 3; x < L - 1; x += !near ? 36.f : mucha ? 24.f : 12.f) {
    const float za = -q.der0, zb = q.izq0, ya = R + 2.75f + (1.3f + (-q.der1 + q.der0) * .10f) * sinF(PI * .55f), yb = R + 2.75f + (1.3f + (q.izq1 - q.izq0) * .10f) * sinF(PI * .55f);
    V3 p{};
    for (int k = 0; k <= 4; ++k) {
      const float t = (float)k * .25f;
      const V3 c{x, mix(ya, yb, t) + .75f * sinF(PI * t), mix(-za, zb, t)}, h{0, .2f, 0}, g{.18f, 0, 0};
      if (k) m.quad(MT_STEEL, p, c, c + h, p + h), m.quad(MT_STEEL, c + g, p + g, p + g + h, c + g + h), m.quad(MT_STEEL, p + g, c + g, c, p);
      p = c;
    }
  }
  // La obra: losas, escaleras, muros, rejas, torniquetes...
  pieza([&](const Pieza& p) {
    const V3 A{p.x0, Y + p.y0, p.z0}, B{p.x1, Y + p.y1, p.z1};
    const float w = p.z0 + p.z1 > 0 ? 1.f : -1.f, alto = p.y1 - p.y0;
    const bool aX = p.x1 - p.x0 >= p.z1 - p.z0;  // a lo largo de la via
    switch (p.tipo) {
      case TP_PISO: {
        const bool and_ = esAnden(p);
        const float g = p.dato & PD_MACIZO ? 1.9f : and_ ? .75f : .32f;
        const Mt t = ras && p.y0 > 4 ? MT_CERAM : MT_CONCRETE;
        if (aX) tira(p.x0, p.x1, near ? 30 : 60, [&](float xa, float xb) { m.box(t, {xa, Y + p.y0 - g, p.z0}, {xb, Y + p.y0, p.z1}, 6, 3u); });
        else m.box(t, {p.x0, Y + p.y0 - g, p.z0}, {p.x1, Y + p.y0, p.z1}, 6);
        if (!and_ && aX) m.box(MT_CONCRETE, {p.x0, Y + p.y0 - g, p.z0}, {p.x1, Y + p.y0, p.z1}, 6, 4 | 8 | 48);
        break;
      }
      case TP_ESCALERA: case TP_MECANICA: tramo(m, p, Y, near, mucha ? 3.2f : 1.6f, nueva ? MT_WHITE : MT_GREY); break;
      case TP_MURO: {
        m.box(MT_WHITE, A, B, 4, 8);
        const float o = .02f, g = .55f;          // zocalo verde, como el de toda la linea
        m.box(MT_PINT1, {A.x - o, Y + p.y1 - 2.7f, A.z - o}, {B.x + o, Y + p.y1 - 2.7f + g, B.z + o}, 4, 12);
        break;
      }
      case TP_ANTEPECHO: {
        const float s = minF2(p.y1, p.y0 + 1.8f);
        m.box(MT_WHITE, A, {B.x, Y + s, B.z}, 4, aX ? (fabsf(p.y1 - 2.1f) < .02f ? 3 : 8 | 3) : 8);
        if (fabsf(p.y1 - 2.1f) < .02f && (aX ? p.x1 - p.x0 : p.z1 - p.z0) > 1.9f) {   // arriba, en los andenes, vidrio hasta la cabeza y montantes
          const float t = .05f;
          if (aX) {
            tira(p.x0, p.x1, near ? 12 : 60, [&](float xa, float xb) { m.box(MT_GLASS1, {xa, Y + s, p.z0 + t}, {xb, Y + s + 1.3f, p.z1 - t}, 5, 8 | 3 | (near ? 0 : 4)); });
            if (near) tira(p.x0, p.x1, mucha ? 16 : 8, [&](float, float xb) { m.box(MT_STEEL, {xb - .06f, Y + s, p.z0}, {xb + .06f, Y + s + 1.37f, p.z1}, 0, 8 | 4 | 3); });
          }
          else m.box(MT_GLASS1, {p.x0 + t, Y + s, p.z0}, {p.x1 - t, Y + s + 1.3f, p.z1}, 5, 8 | 48);
        } else if (near && aX) m.box(MT_STEEL, {p.x0, Y + s, p.z0}, {p.x1, Y + s + .05f, p.z1}, 0, 8 | 3);
        break;
      }
      case TP_VIDRIO:
        m.box(nueva ? MT_VIDRIO : MT_GLASS1, A, B, nueva ? 0.f : 5.f, 8);
        if (nueva && near) for (int k = mucha ? 1 : 0; k < 2; ++k) { const float y = k ? B.y - .07f : A.y; m.box(MT_DARK, {A.x - .02f, y, A.z - .02f}, {B.x + .02f, y + .07f, B.z + .02f}, 0, aX ? 3 : 48); }
        break;
      case TP_FACHADA:
        m.box(T.muro, A, B, 4, p.dato & PD_DINTEL ? 0 : 8);
        if (near && ras && !(p.dato & PD_DINTEL) && p.y1 - p.y0 > 2) m.box(MT_ROJIZO, {A.x - .03f, A.y, A.z - .03f}, {B.x + .03f, A.y + .9f, B.z + .03f}, 3, 8);
        break;
      case TP_TECHO: {
        if (!(p.dato & PD_BOVEDA)) { m.box(MT_GREY, A, B, 4); break; }
        const int n = near ? 8 : 5;              // boveda de medio punto rebajada, a lo largo de la via
        const float zc = (A.z + B.z) / 2, hz = (B.z - A.z) / 2, sube = B.y - A.y;
        auto en = [&](int k, float dy) { const float t = PI * (float)k / (float)n; return V2{zc + hz * cosF(t), A.y + sube * sinF(t) + dy}; };   // de +z a -z
        tira(A.x, B.x, near ? 14 : 60, [&](float xa, float xb) {
          for (int k = 0; k < n; ++k) {
            const V2 p0 = en(k, 0), p1 = en(k + 1, 0);
            const float l = (xb - xa) / 3, v = hz * PI / (float)n / 3;
            m.quad(T.boveda, {xa, p0.v, p0.u}, {xb, p0.v, p0.u}, {xb, p1.v, p1.u}, {xa, p1.v, p1.u}, {0, v}, {l, v}, {l, 0}, {0, 0});
            m.quad(T.boveda, {xb, p0.v - .1f, p0.u}, {xa, p0.v - .1f, p0.u}, {xa, p1.v - .1f, p1.u}, {xb, p1.v - .1f, p1.u}, {0, v}, {l, v}, {l, 0}, {0, 0});
          }
        });
        const Mt arco = T.boveda == MT_AZUL ? MT_AMAR : MT_GREY;
        for (float x = A.x; x <= B.x + .1f; x += maxF2(4.f, (B.x - A.x) / (near ? 5.f : 1.f) - .01f)) {   // cerchas
          for (int k = 0; k < n; ++k) { const V2 p0 = en(k, -.34f), p1 = en(k + 1, -.34f); const V3 a0{x - .06f, p0.v, p0.u}, a1{x - .06f, p1.v, p1.u}, h{0, .26f, 0}, g{.12f, 0, 0}; m.quad(arco, a1, a0, a0 + h, a1 + h), m.quad(arco, a0 + g, a1 + g, a1 + g + h, a0 + g + h); if (near) m.quad(arco, a0, a1, a1 + g, a0 + g); }
          if (near) m.box(arco, {x - .05f, A.y + .05f, A.z}, {x + .05f, A.y + .17f, B.z}, 0, 48);
        }
        break;
      }
      case TP_BARANDA: {
        const float y0 = A.y + .3f, y1 = B.y;
        V3 P0, P1;
        if (p.ejeZ) { const float x = (A.x + B.x) / 2; P0 = {x, y0, A.z}, P1 = {x, y0, B.z}; } else { const float z = (A.z + B.z) / 2; P0 = {A.x, y0, z}, P1 = {B.x, y0, z}; }
        const V3 h{0, y1 - y0 - .05f, 0}, c{0, .06f, 0};
        const float l = len(P1 - P0) / 2;
        m.quad(MT_REJA, P0, P1, P1 + h, P0 + h, {0, 1}, {l, 1}, {l, .5f}, {0, .5f}), m.quad(MT_REJA, P1, P0, P0 + h, P1 + h, {0, 1}, {l, 1}, {l, .5f}, {0, .5f});
        m.quad(MT_STEEL, P0 + h, P1 + h, P1 + h + c, P0 + h + c), m.quad(MT_STEEL, P1 + h, P0 + h, P0 + h + c, P1 + h + c);
        if (near) m.box(MT_GREY, {A.x, A.y, A.z}, {B.x, A.y + .32f, B.z}, 4, 4);
        break;
      }
      case TP_TOTEM:
        m.box(MT_AWN3, A, {B.x, B.y - .8f, B.z}, 4, 8 | 4), m.box(MT_WHITE, {A.x, B.y - .8f, A.z}, B, 4, 8);
        if (near) m.box(MT_AWN3, {A.x - .01f, B.y - .55f, A.z + .15f}, {B.x + .01f, B.y - .25f, B.z - .15f}, 4, 4 | 8 | 48);
        break;
      case TP_SETO: m.box(MT_WOODS, A, B, 2, 8); break;
      case TP_GUIA: if (near) m.quad(MT_AMAR, {A.x, A.y, B.z}, {B.x, A.y, B.z}, {B.x, A.y, A.z}, {A.x, A.y, A.z}); break;
      case TP_CERAMICO: {                        // muro forrado, pilastras mas oscuras y la cenefa con el nombre de la estacion
        tira(aX ? p.x0 : 0, aX ? p.x1 : 1, near ? 24 : 60, [&](float xa, float xb) { m.box(MT_CERAM, {aX ? xa : A.x, A.y, A.z}, {aX ? xb : B.x, B.y - .42f, B.z}, 3, 8 | (aX ? 3 : 0)); });
        m.box(MT_NARANJA, {A.x - .02f, B.y - .42f, A.z - .03f}, {B.x + .02f, B.y - .05f, B.z + .03f}, 0, 8);
        if (near && aX) tira(p.x0, p.x1, 8, [&](float xa, float) { m.box(MT_ROJIZO, {xa + .2f, A.y, A.z - .04f}, {xa + .75f, B.y - .42f, B.z + .04f}, 3, 8 | 4); });
        break;
      }
      case TP_REJA: {                            // barrotes de suelo a dintel: se ve la sala desde la calle
        const float c = (p.z0 + p.z1) / 2, l = (p.x1 - p.x0) / 2, t = p.y1 - 2.7f;
        m.box(MT_GREY, {p.x0, Y + p.y0, p.z0}, {p.x1, Y + t + .35f, p.z1}, 4, 8 | 3);
        { const float y0 = Y + t + .35f, y1 = y0 + 2.2f; m.quad(MT_REJA, {p.x0, y0, c}, {p.x1, y0, c}, {p.x1, y1, c}, {p.x0, y1, c}, {0, 1}, {l, 1}, {l, 0}, {0, 0}), m.quad(MT_REJA, {p.x1, y0, c}, {p.x0, y0, c}, {p.x0, y1, c}, {p.x1, y1, c}, {0, 1}, {l, 1}, {l, 0}, {0, 0}); }
        m.box(MT_PINT1, {p.x0, Y + t + 2.5f, p.z0}, {p.x1, Y + p.y1, p.z1}, 4, near ? 8 | 3 : 8 | 4 | 3);
        break;
      }
      case TP_TORNO:
        m.box(MT_STEEL, {p.x0, A.y, p.z0}, {p.x1, B.y, p.z1}, 0, near ? 8 : 8 | 3);
        if (near) {                              // el brazo y la luz verde
          const float x = (p.x0 + p.x1) / 2, y = B.y;
          if (mucha) m.quad(MT_DARK, {x, y - .15f, p.z1}, {x, y - .24f, p.z1}, {x, y - .24f, p.z1 + .45f}, {x, y - .15f, p.z1 + .45f}); else m.box(MT_DARK, {x - .03f, y - .24f, p.z1}, {x + .03f, y - .15f, p.z1 + .45f}, 0, 8 | 48 | 2);
          m.quad(MT_NEONG, {p.x0 + .1f, y + .012f, p.z1 - .05f}, {p.x0 + .32f, y + .012f, p.z1 - .05f}, {p.x0 + .32f, y + .012f, p.z0 + .05f}, {p.x0 + .1f, y + .012f, p.z0 + .05f});
        }
        break;
      case TP_BOLETERIA: {
        m.box(MT_WHITE, A, B, 4, 8), m.box(MT_PINT1, {A.x - .03f, B.y - .5f, A.z - .03f}, {B.x + .03f, B.y, B.z + .03f}, 4);
        const float z = (w > 0 ? p.z0 : p.z1) - .03f * w, y = B.y - 2.6f;   // la ventanilla, hacia la sala
        for (int k = 0; k < 2; ++k) {
          const float xa = p.x0 + .35f + (p.x1 - p.x0) / 2 * (float)k, xb = xa + (p.x1 - p.x0) / 2 - .7f;
          const V3 a0{xa, y + 1, z}, a1{xb, y + 1, z}, a2{xb, y + 2, z}, a3{xa, y + 2, z};
          if (w > 0) m.quad(MT_GLASS0, a1, a0, a3, a2); else m.quad(MT_GLASS0, a0, a1, a2, a3);
        }
        break;
      }
      case TP_ASCENSOR: {
        m.box(nueva ? MT_VIDRIO : MT_GLASS1, A, B, nueva ? 0.f : 5.f, 8), m.box(MT_WHITE, {A.x - .08f, B.y, A.z - .08f}, {B.x + .08f, B.y + .2f, B.z + .08f}, 4);
        for (float x : {A.x, B.x}) for (float z : {A.z, B.z}) m.box(MT_STEEL, {x - .09f, A.y, z - .09f}, {x + .09f, B.y, z + .09f}, 0, 12);
        const float z = (w > 0 ? p.z0 : p.z1) - .1f * w, xa = A.x + .35f, xb = B.x - .35f;
        for (float y : {A.y + .2f, B.y - 2.9f}) { const V3 a0{xa, y, z}, a1{xb, y, z}, h{0, 2.1f, 0}; if (w > 0) m.quad(MT_STEEL, a1, a0, a0 + h, a1 + h); else m.quad(MT_STEEL, a0, a1, a1 + h, a0 + h); if (near) m.box(MT_NEONG, {xb + .08f, y + 1.1f, minF2(z, z - .03f * w)}, {xb + .2f, y + 1.3f, maxF2(z, z - .03f * w)}); }
        break;
      }
      case TP_COLUMNA: m.box(MT_GREY, A, B, 3, 12); break;
      case TP_PORTICO: {                         // marquesina verde sobre dos pies: es la puerta
        const float z = w > 0 ? p.z1 - .3f : p.z0;
        for (float x : {p.x0, p.x1 - .3f}) m.box(MT_STEEL, {x, A.y - .2f, z}, {x + .3f, B.y - .8f, z + .3f}, 0, 12);
        m.box(MT_PINT1, {p.x0 - .2f, B.y - .85f, p.z0}, {p.x1 + .2f, B.y, p.z1}, 4);
        if (near) m.box(MT_LAMP, {p.x0 + .8f, B.y - .9f, (p.z0 + p.z1) / 2 - .1f}, {p.x1 - .8f, B.y - .86f, (p.z0 + p.z1) / 2 + .1f}, 0, 4);
        break;
      }
      case TP_MAQUINA: {
        m.box(MT_PINT1, A, B, 2, 8);
        const float z = (w > 0 ? p.z0 : p.z1) - .02f * w;
        const V3 a0{A.x + .12f, B.y - .75f, z}, a1{B.x - .12f, B.y - .75f, z}, h{0, .5f, 0};
        if (near) { if (w > 0) m.quad(MT_NEONC, a1, a0, a0 + h, a1 + h); else m.quad(MT_NEONC, a0, a1, a1 + h, a0 + h); }
        break;
      }
      case TP_PANEL: {                           // bastidor del rotulo, colgado del canto de la cubierta
        m.box(MT_PINT1, A, B, 4);
        const float z = w > 0 ? p.z0 : p.z1;
        if (near) for (float x : {p.x0 + .4f, p.x1 - .5f}) m.box(MT_STEEL, {x, B.y, minF2(z, z - .1f * w)}, {x + .1f, R + 2.8f, maxF2(z, z - .1f * w)}, 0, 12 | 1), m.box(MT_STEEL, {x, Y + .3f, minF2(z, (w > 0 ? a.zi : a.zd) * w)}, {x + .1f, Y + .4f, maxF2(z, (w > 0 ? a.zi : a.zd) * w)}, 0, 48 | 3);
        break;
      }
      default: break;
    }
    (void)alto;
  });
}
// Canto de la viga de un puente en voladizo en el metro `s` del eje: parabola entre apoyo y apoyo
static float canto(const WMayor& p, float s) {
  if (s <= p.s[0] || s >= p.s[3]) return p.punta;
  if (s < p.s[1]) { const float t = (s - p.s[0]) / (p.s[1] - p.s[0]); return p.punta + (p.pilar - p.punta) * t * t; }
  if (s > p.s[2]) { const float t = (p.s[3] - s) / (p.s[3] - p.s[2]); return p.punta + (p.pilar - p.punta) * t * t; }
  const float t = fabsf(s - (p.s[1] + p.s[2]) / 2) / ((p.s[2] - p.s[1]) / 2);
  return p.centro + (p.pilar - p.centro) * t * t;
}

// ---- Viaducto ------------------------------------------------------------------------------------------------------------------------------------
namespace {
constexpr float kLosa = .32f, kViga = 1.38f;                              // losa y canto de las vigas prefabricadas
struct Eje { V3 a, b, f, r; float L, h; };                                // un tramo, en los ejes de la malla. r: a la izquierda yendo hacia delante
void lados(Mesher& m, Mt t, const Eje& e, float o0, float o1, float y0, float y1, int caras = 15) {   // prisma recto a lo largo del tramo: 1 izquierda, 2 derecha, 4 arriba, 8 abajo
  const V3 u{0, 1, 0}, A = e.a + e.r * o0, B = e.b + e.r * o0, C = e.a + e.r * o1, D = e.b + e.r * o1;   // o0 > o1
  const float l = e.L / 5, v = (y1 - y0) / 4, w = (o0 - o1) / 4;
  if (caras & 1) m.quad(t, B + u * y0, A + u * y0, A + u * y1, B + u * y1, {0, v}, {l, v}, {l, 0}, {0, 0});
  if (caras & 2) m.quad(t, C + u * y0, D + u * y0, D + u * y1, C + u * y1, {0, v}, {l, v}, {l, 0}, {0, 0});
  if (caras & 4) m.quad(t, C + u * y1, D + u * y1, B + u * y1, A + u * y1, {0, 0}, {l, 0}, {l, w}, {0, w});
  if (caras & 8) { const float k = m.shade; m.shade = k * .55f, m.quad(t, A + u * y0, B + u * y0, D + u * y0, C + u * y0, {0, w}, {l, w}, {l, 0}, {0, 0}), m.shade = k; }
}
void columna(Mesher& m, const Eje& e, V3 c, float g, float techo, float w, bool ocho) {   // de ocho caras de cerca, cuatro de lejos
  const int n = ocho ? 8 : 4;
  const float R = ocho ? w * 1.0824f : w * 1.4142f, a0 = ocho ? PI / 8 : PI / 4, v = (techo - g) / 4;
  V3 p0{};
  for (int i = 0; i <= n; ++i) {
    const float t = a0 + 2 * PI * (float)i / (float)n;
    const V3 p = c + e.r * (cosF(t) * R) + e.f * (sinF(t) * R);
    if (i) m.quad(MT_GREY, {p.x, g, p.z}, {p0.x, g, p0.z}, {p0.x, techo, p0.z}, {p.x, techo, p.z}, {0, v}, {.4f, v}, {.4f, 0}, {0, 0});
    p0 = p;
  }
}
void cabezal(Mesher& m, const Eje& e, V3 c, float y, float largo, float base, bool detail) {   // en martillo: canto variable, de 1,5 m en el centro a 0,75 en las puntas
  const float h = largo / 2, k = base, d = .85f;
  const V3 u{0, 1, 0}, t{c.x, y, c.z};
  const float y1 = -.75f, y2 = -1.5f;
  for (float s : {1.f, -1.f}) {
    const V3 z = e.f * (d * s);
    auto q = [&](V3 a, V3 b, V3 cc, V3 dd) { if (s > 0) m.quad(MT_GREY, a, b, cc, dd); else m.quad(MT_GREY, b, a, dd, cc); };
    q(t + z - e.r * h + u * y1, t + z + e.r * h + u * y1, t + z + e.r * h, t + z - e.r * h);
    q(t + z - e.r * k + u * y2, t + z + e.r * k + u * y2, t + z + e.r * h + u * y1, t + z - e.r * h + u * y1);
  }
  const V3 z = e.f * d;
  for (float s : {1.f, -1.f}) {
    const V3 a = t + e.r * (h * s), b = t + e.r * (k * s);
    if (s > 0) m.quad(MT_GREY, a + z + u * y1, a - z + u * y1, a - z, a + z);
    else m.quad(MT_GREY, a - z + u * y1, a + z + u * y1, a + z, a - z);
    if (detail) { m.shade = .6f; if (s < 0) m.quad(MT_GREY, b + z + u * y2, a + z + u * y1, a - z + u * y1, b - z + u * y2); else m.quad(MT_GREY, a + z + u * y1, b + z + u * y2, b - z + u * y2, a - z + u * y1); m.shade = 1; }
  }
}
}  // namespace
// Puentes de carretera con sus rampas, y pasarelas de peatones
namespace {
void puente(Mesher& m, const Deck& d, const Eje& e, V3 at, bool detail) {
  const V3 u{0, 1, 0};
  const float h = d.half;
  const uint8_t O[4] = {240, 240, 240, 240};
  Eje w = e;
  w.a = e.a - e.f * .06f, w.b = e.b + e.f * .06f;
  if (d.kind == DK_PASARELA) {
    const float l = e.L / 2;
    m.quad(MT_CONCRETE, w.a + e.r * h, w.a - e.r * h, w.b - e.r * h, w.b + e.r * h, {0, 0}, {.3f, 0}, {.3f, l / 3}, {0, l / 3});
    lados(m, MT_GREY, w, h, -h, -.28f, -.01f, detail ? 1 | 2 | 8 : 1 | 2);
    if (d.at && detail) {                        // peldanos
      const int n = std::max(1, (int)(fabsf(d.y1 - d.y0) / .36f));
      for (int i = 0; i < n; ++i) { const V3 c = e.a + (e.b - e.a) * (((float)i + .5f) / (float)n) + u * .03f, g = e.f * (e.L / (float)n * .3f); m.quad(MT_GREY, V3{c.x, c.y, c.z} + e.r * h - g, V3{c.x, c.y, c.z} - e.r * h - g, V3{c.x, c.y, c.z} - e.r * h + g, V3{c.x, c.y, c.z} + e.r * h + g); }
    }
    for (float s : {1.f, -1.f}) {                // barandas
      const V3 A = e.a + e.r * (h * s), B = e.b + e.r * (h * s);
      m.quad(MT_REJA, A, B, B + u * 1.1f, A + u * 1.1f, {0, 1}, {l, 1}, {l, .5f}, {0, .5f}), m.quad(MT_REJA, B, A, A + u * 1.1f, B + u * 1.1f, {0, 1}, {l, 1}, {l, .5f}, {0, .5f});
    }
    if (d.flags & 1) { const V3 q = pilar(d), c = q - at; columna(m, e, c, mundo->terrain(q.x, q.z) - at.y - .6f, c.y - .25f, .32f, detail); }
    return;
  }
  // Calzada: el mismo firme que la calle que trae
  const Mt firme = (Mt)(d.at < 16 ? (int)d.at : (int)MT_ASPHALT);
  const float ancho = firme == MT_ONEWAY ? maxF2(1, roundf(h * 2 / 3.2f)) / 2 : 1, rep = firme == MT_AVENUE || firme == MT_ONEWAY ? 16.f : 10.f, k = h - .3f;
  m.quad(firme, w.a + e.r * k, w.a - e.r * k, w.b - e.r * k, w.b + e.r * k, {0, 0}, {ancho, 0}, {ancho, e.L / rep}, {0, e.L / rep});
  const bool rampa = d.kind == DK_RAMPA;
  for (float s : {1.f, -1.f}) {
    const bool abierto = d.flags & (s > 0 ? 64 : 128);
    const float o0 = s > 0 ? h : -h + .28f, o1 = s > 0 ? h - .28f : -h;
    if (abierto) m.quad(MT_ASPHALT, w.a + e.r * (s > 0 ? h + .5f : -k), w.a + e.r * (s > 0 ? k : -h - .5f), w.b + e.r * (s > 0 ? k : -h - .5f), w.b + e.r * (s > 0 ? h + .5f : -k), {0, 0}, {.1f, 0}, {.1f, e.L / 10}, {0, e.L / 10});   // sin rendija con la de al lado
    else lados(m, MT_GREY, w, o0, o1, rampa ? -.1f : -1.05f, .85f, detail ? 7 : s > 0 ? 1 | 4 : 2 | 4);
    if (!rampa) continue;
    auto pie = [&](V3 p) { const V3 q = p + e.r * (s * h); return V3{q.x, minF2(p.y, mundo->terrain(q.x + at.x, q.z + at.z) - at.y) - .35f, q.z}; };
    const V3 A = w.a + e.r * (h * s), B = w.b + e.r * (h * s), C = pie(w.a), D = pie(w.b);
    const float va = (A.y - C.y) / 4, vb = (B.y - D.y) / 4, l = e.L / 4;
    if (s < 0) m.quad(MT_BRUTO2, C, D, B, A, {0, va}, {l, vb}, {l, 0}, {0, 0}); else m.quad(MT_BRUTO2, D, C, A, B, {l, vb}, {0, va}, {0, 0}, {l, 0});
  }
  if (!rampa) {
    lados(m, MT_GREY, w, h, -h, -1.05f, -1.04f, 8);
    if (detail) for (float o = -h + 1.1f; o < h - .6f; o += 2.2f) { m.shade = .84f, lados(m, MT_GREY, e, o + .25f, o - .25f, -1.75f, -1.05f, 1 | 2 | 8), m.shade = 1; }
  }
  if (d.flags & 1) {
    const V3 q = pilar(d), c = q - at;
    const float g = mundo->terrain(q.x, q.z) - at.y - 1, top = c.y - 1.05f - (detail ? .7f : 0);
    cabezal(m, e, c, top, h * 1.7f, 1.0f, detail), columna(m, e, c, g, top - 1.45f, .8f, detail);
  }
  (void)O;
}
}  // namespace
void viaducto(Mesher& m, int sub, V3 at, bool detail) {
  const Page* P = mundo->page(Mundo::bigOf(sub));
  if (!P) return;
  m.street = -1e6f, m.shade = 1;
  const V3 u{0, 1, 0};
  for (int i = 0; i < P->ndeck; ++i) {
    const Deck& d = P->deck[i];
    const float mx = (d.x0 + d.x1) / 2 - at.x, mz = (d.z0 + d.z1) / 2 - at.z;
    if (mx < 0 || mz < 0 || mx >= kSectorSize || mz >= kSectorSize) continue;
    Eje e;
    e.a = V3{d.x0, d.y0, d.z0} - at, e.b = V3{d.x1, d.y1, d.z1} - at, e.f = norm(V3{e.b.x - e.a.x, 0, e.b.z - e.a.z}), e.r = {e.f.z, 0, -e.f.x}, e.L = len(e.b - e.a), e.h = d.half;
    if (d.kind >= DK_CARRETERA) { puente(m, d, e, at, detail); continue; }
    const bool cajon = d.kind == DK_CAJON, ras = d.kind == DK_RAS, dos = d.kind == DK_VIADUCTO || cajon || (ras && d.half > 3), ramal = d.at & 0x8000;
    const float h = d.half, over = .12f;
    Eje w = e;                                     // los tramos se montan un palmo: en las curvas no se abre rendija
    w.a = e.a - e.f * over, w.b = e.b + e.f * over;
    const uint8_t O[4] = {240, 240, 240, 240};
    // Balasto y rieles. La textura lleva las dos vias; para una sola se toma su mitad
    const float u0 = dos ? .5f - h / 9.2f : .2865f - h / 9.6f, u1 = dos ? .5f + h / 9.2f : .2865f + h / 9.6f;
    const V2 T[4] = {{u0, 0}, {u1, 0}, {u1, e.L / 9.2f}, {u0, e.L / 9.2f}};
    m.quad(MT_RAIL, w.a + e.r * h, w.a - e.r * h, w.b - e.r * h, w.b + e.r * h, T, O);
    const bool principio = dos ? d.at == 0 : false;
    if (ras) {                                     // terraplen: taludes hasta el terreno, y nada mas
      for (float s : {1.f, -1.f}) {
        auto pie = [&](V3 p) { const V3 q = p + e.r * (s * (h + .9f)); return V3{q.x, minF2(p.y - .25f, mundo->terrain(q.x + at.x, q.z + at.z) - at.y - .12f), q.z}; };
        const V3 A = w.a + e.r * (h * s), B = w.b + e.r * (h * s), C = pie(w.a), D = pie(w.b);
        if (const float alto = (A.y + B.y - C.y - D.y) / 2; dos && alto > 1.3f) {   // donde el terreno se va, muro de contencion y no talud
          const V3 z{0, -alto - .6f, 0};
          const float v = (alto + .6f) / 4, l = e.L / 5;
          if (s > 0) m.quad(MT_GREY, B + z, A + z, A, B, {0, v}, {l, v}, {l, 0}, {0, 0}); else m.quad(MT_GREY, A + z, B + z, B, A, {0, v}, {l, v}, {l, 0}, {0, 0});
          lados(m, MT_GREY, w, s > 0 ? h : -h + .2f, s > 0 ? h - .2f : -h, 0, .9f, 7);
          continue;
        }
        if (s < 0) m.quad(MT_YARD, C, D, B, A, {0, .3f}, {e.L / 8, .3f}, {e.L / 8, 0}, {0, 0}); else m.quad(MT_YARD, D, C, A, B, {0, .3f}, {e.L / 8, .3f}, {e.L / 8, 0}, {0, 0});
      }
    } else {
      // Petos: donde sale el ramal o empieza un anden, no (flags 64 izquierda, 128 derecha)
      if (!(d.flags & 64)) lados(m, MT_GREY, w, h, h - .2f, detail ? -kLosa : -1.7f, .9f, detail ? 7 : 1);
      else lados(m, MT_GREY, w, h, h - .2f, -kLosa, 0, 1);
      if (!(d.flags & 128)) lados(m, MT_GREY, w, -h + .2f, -h, detail ? -kLosa : -1.7f, .9f, detail ? 7 : 2);
      else lados(m, MT_GREY, w, -h + .2f, -h, -kLosa, 0, 2);
      if (cajon) {                               // viga cajon de canto variable: dos almas inclinadas y el fondo
        const float s0 = (float)d.at * 24, l = sqrtf((d.x1 - d.x0) * (d.x1 - d.x0) + (d.z1 - d.z0) * (d.z1 - d.z0));
        const WMayor* p = nullptr;
        for (int k = 0; k < gMayores; ++k) if (s0 + l > gMayor[k].s[0] - 3 && s0 < gMayor[k].s[3] + 3) p = gMayor + k;
        lados(m, MT_GREY, w, h, -h, -kLosa, -kLosa + .01f, 8);
        const int n = detail ? 4 : 2;
        for (int k = 0; p && k < n; ++k) {
          const float t0 = (float)k / (float)n, t1 = (float)(k + 1) / (float)n, c0 = canto(*p, s0 + l * t0), c1 = canto(*p, s0 + l * t1);
          const V3 A = lerp(w.a, w.b, t0), B = lerp(w.a, w.b, t1), ya = u * -c0, yb = u * -c1, z = u * -kLosa, q = e.r * 2.75f, f = e.r * 2.35f;
          const float L = (B - A).x * e.f.x + (B - A).z * e.f.z, v0 = c0 / 4, v1 = c1 / 4;
          m.quad(MT_GREY, B + f + yb, A + f + ya, A + q + z, B + q + z, {0, v1}, {L / 5, v0}, {L / 5, 0}, {0, 0});
          m.quad(MT_GREY, A - f + ya, B - f + yb, B - q + z, A - q + z, {0, v0}, {L / 5, v1}, {L / 5, 0}, {0, 0});
          const float sh = m.shade;
          m.shade = sh * .55f, m.quad(MT_GREY, A + f + ya, B + f + yb, B - f + yb, A - f + ya, {0, 1}, {L / 5, 1}, {L / 5, 0}, {0, 0}), m.shade = sh;
        }
      } else if (detail) {
        lados(m, MT_GREY, w, h, -h, -kLosa, -kLosa + .01f, 8);
        // Vigas prefabricadas: cuatro por vano con dos vias, dos con una
        const int n = dos ? 4 : 2;
        for (int k = 0; k < n; ++k) { const float o = dos ? -3.36f + 2.24f * (float)k : -1.1f + 2.2f * (float)k; m.shade = .84f, lados(m, MT_GREY, e, o + .26f, o - .26f, -kLosa - kViga, -kLosa, 1 | 2 | 8), m.shade = 1; }
      } else lados(m, MT_GREY, w, h, -h, -1.7f, 0, 8);
    }
    if (principio || (ramal && false)) {           // final de la cola de via: el tablero se cierra y las dos vias acaban en topes
      const V3 p = e.a + e.r * h, q = e.a - e.r * h;
      m.quad(MT_GREY, p - u * 1.7f, q - u * 1.7f, q + u * .9f, p + u * .9f, {0, .7f}, {2, .7f}, {2, 0}, {0, 0});
      m.quad(MT_GREY, q, p, p + u * .9f, q + u * .9f);
      for (float s : {2.05f, -2.05f}) {
        const V3 c = e.a + e.r * s + e.f * 1.4f;
        Eje t = e;
        t.a = c, t.b = c + e.f * .5f, t.L = .5f;
        lados(m, MT_WALL3, t, 1.15f, -1.15f, .55f, 1.15f), lados(m, MT_WHITE, t, .3f, -.3f, .02f, .55f, 3);
        const V3 a = t.a + e.r * 1.15f, b = t.a - e.r * 1.15f, a2 = t.b + e.r * 1.15f, b2 = t.b - e.r * 1.15f;
        m.quad(MT_WALL3, a + u * .55f, b + u * .55f, b + u * 1.15f, a + u * 1.15f), m.quad(MT_WALL3, b2 + u * .55f, a2 + u * .55f, a2 + u * 1.15f, b2 + u * 1.15f);
      }
    }
    if (d.flags & 1 && cajon) {                    // los del centro, dobles; los de las puntas, sencillos: hasta 25 m de alto
      const V3 q = pilar(d), c = q - at;
      const float s = (float)d.at * 24 + (float)(d.flags >> 1 & 15) * 2.4f, g = mundo->terrain(q.x, q.z) - at.y - 1;
      const WMayor* p = nullptr;
      for (int k = 0; k < gMayores; ++k) if (s > gMayor[k].s[0] - 3 && s < gMayor[k].s[3] + 3) p = gMayor + k;
      const bool doble = p && s > p->s[0] + 10 && s < p->s[3] - 10;
      const float top = c.y - (p ? canto(*p, s) : 3);
      if (doble) for (float k : {1.f, -1.f}) columna(m, e, c + e.f * (kPilarDoble * k), g, top + .2f, 1.05f, detail);
      else columna(m, e, c, g, top - .8f, 1.15f, detail), m.box(MT_GREY, {c.x - 1.9f, top - .8f, c.z - 1.9f}, {c.x + 1.9f, top + .1f, c.z + 1.9f}, 3);
      if (detail) { const float z = doble ? 3.6f : 2.2f; m.box(MT_BASE, {c.x - z, g, c.z - z}, {c.x + z, g + 1.35f, c.z + z}, 3, 8); }
    } else if (d.flags & 1) {                      // zapata a la vista, columna y cabezal
      const V3 q = pilar(d), c = q - at;
      const float g = mundo->terrain(q.x, q.z) - at.y - 1, top = c.y - kLosa - kViga;
      cabezal(m, e, c, top, dos ? 7.5f : 4.2f, dos ? 1.25f : .8f, detail);
      columna(m, e, c, g, top - 1.45f, dos ? .95f : .7f, detail);
      if (detail) { const float z = dos ? 1.35f : 1.05f; m.box(MT_BASE, {c.x - z, g, c.z - z}, {c.x + z, g + 1.28f, c.z + z}, 3, 8); }
    }
    if (d.flags & 32 && !ras) {                    // postes de catenaria y sus mensulas
      for (float s : {1.f, -1.f}) {
        if (!dos && s < 0) continue;
        const V3 p = e.a + e.r * ((h - .1f) * s);
        m.box(MT_STEEL, {p.x - .11f, p.y - .2f, p.z - .11f}, {p.x + .11f, p.y + 6.6f, p.z + .11f}, 0, 8);
        if (!detail) continue;
        const V3 k = e.a + e.r * ((dos ? 1.9f : 0.f) * s);
        const V3 n = e.f * .05f;
        for (float y : {5.7f, 6.35f}) m.quad(MT_STEEL, p + u * (y - .05f) + n, k + u * (y - .05f) + n, k + u * (y + .05f) + n, p + u * (y + .05f) + n), m.quad(MT_STEEL, k + u * (y - .05f) + n, p + u * (y - .05f) + n, p + u * (y + .05f) + n, k + u * (y + .05f) + n);
      }
    }
    if (d.flags & 32 && ras) { const V3 p = e.a + e.r * (h + .5f); m.box(MT_STEEL, {p.x - .1f, p.y - .8f, p.z - .1f}, {p.x + .1f, p.y + 6.4f, p.z + .1f}, 0, 8); }
    if (detail) for (float s : {2.05f, -2.05f}) {  // hilo de contacto y sustentador
      const V3 o = e.r * (dos ? s : 0.f);
      if (!dos && s < 0) break;
      for (float y : {5.05f, 5.9f}) { const V3 a = e.a + o + u * y, b = e.b + o + u * y, t{0, .045f, 0}; m.quad(MT_DARK, a, b, b + t, a + t), m.quad(MT_DARK, b, a, a + t, b + t); }
    }
  }
}
}  // namespace vi
