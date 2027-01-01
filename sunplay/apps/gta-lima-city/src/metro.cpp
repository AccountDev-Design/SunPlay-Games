#include "metro.h"
#include <algorithm>
namespace vi {
Anden anden(const WStation& q) {
  // El giro sale del edificio: su fachada mira al lado izquierdo de la via
  Anden a;
  a.A = -q.anden, a.H = q.landen / 2, a.R = q.y + 1.05f, a.M = a.R - kAlto1;
  a.zi = clampf(q.izq1 - .3f, kE1 + .25f, 8.6f), a.zd = clampf(-q.der1 - .3f, kE1 + .25f, 8.6f);
  a.o = {q.x, q.y, q.z}, a.ux = 0, a.uz = -1;
  return a;
}
static struct { float ux, uz; } gGiro[16];       // hacia el norte, por la via
void preparaMetro(const WStation* q, int n, const WRail* via, int nvia) {
  estaciones = q, numEstaciones = std::min(n, 16);
  for (int i = 0; i < numEstaciones; ++i) {
    auto en = [&](float s) { int k = 0; while (k + 2 < nvia && via[k + 1].s < s) ++k; const float t = (s - via[k].s) / maxF2(via[k + 1].s - via[k].s, .1f); return V3{mix(via[k].x, via[k + 1].x, t), 0, mix(via[k].z, via[k + 1].z, t)}; };
    const V3 d = norm(en(q[i].s - 30) - en(q[i].s + 30));
    gGiro[i] = {d.x, d.z};
  }
}
static Anden de(int e) {
  Anden a = anden(estaciones[e]);
  return a.ux = gGiro[e].ux, a.uz = gGiro[e].uz, a;
}
int estacionDe(float x, float z, float margen) {
  if (!estaciones) return -1;
  for (int i = 0; i < numEstaciones; ++i) {
    const WStation& q = estaciones[i];
    const float dx = x - q.x, dz = z - q.z, r = q.landen / 2 + fabsf(q.anden) + 30 + margen;   // hasta el pie de las escaleras
    if (dx * dx + dz * dz < r * r) return i;
  }
  return -1;
}
Anden andenDe(int e) { return de(e); }
V3 pieEscalera(int e, bool norte) {
  const Anden a = de(e);
  const float s = norte ? 1.f : -1.f, z = (kE0 + kE1) / 2;
  float t = kTramo1 + kDesc + 7;
  for (int k = 0; k < 4; ++k) { const V3 p = a.world({a.A + s * (a.H + t), 0, z}); t = kTramo1 + kDesc + maxF2(1.f, (a.M - mundo->terrain(p.x, p.z) - kCurb) / kPend) + 2.6f; }
  V3 p = a.world({a.A + s * (a.H + t), 0, z});
  return p.y = mundo->terrain(p.x, p.z) + kCurb, p;
}
// Superficies. t: metros mas alla de la punta del anden, hacia fuera
static float bajada(const Anden& a, float t) { return t < kTramo1 ? a.R - kPend * t : t < kTramo1 + kDesc ? a.M : a.M - kPend * (t - kTramo1 - kDesc); }
bool suelaMetro(float x, float z, float y, float& h) {
  const int e = estacionDe(x, z, 0);
  if (e < 0) return false;
  const Anden a = de(e);
  const V3 p = a.local({x, 0, z});
  const float t = fabsf(p.x - a.A) - a.H, w = fabsf(p.z);
  bool ok = false;
  auto prueba = [&](float k) { if (y + 1 >= k && (!ok || k > h)) h = k, ok = true; };
  if (t <= 0 && w >= kBorde - .05f && p.z < a.zi && p.z > -a.zd) prueba(a.R);
  if (t > 0 && w >= kE0 && w <= kE1 && (p.z > 0 || t < kTramo1 + kDesc)) prueba(bajada(a, t));
  if (t >= kTramo1 && t <= kTramo1 + kDesc && w < kE0) prueba(a.M);
  return ok;
}
bool chocaMetro(V3& P, float r, float alto, V3* n, float* dep) {
  const int e = estacionDe(P.x, P.z, r);
  if (e < 0) return false;
  const Anden a = de(e);
  V3 p = a.local(P);
  const V3 antes = p;
  const float s = p.x < a.A ? -1.f : 1.f, t = (p.x - a.A) * s - a.H, w = p.z < 0 ? -1.f : 1.f, z = p.z * w;
  const bool izq = w > 0;
  float x1 = t, z1 = z;
  bool toca = false;
  const float zona = z > kE0 - r && z < kE1 + r ? bajada(a, t < 0 ? 0 : t) : 0;
  if (fabsf(P.y - a.R) < .9f && t < r) {                         // en el anden: ni a la via ni por fuera; a la escalera, por su boca
    const float fin = izq ? a.zi : a.zd;
    if (z < kBorde - 1) return false;
    if (z1 < kBorde + r) z1 = kBorde + r, toca = true;
    if (z1 > fin - r) z1 = fin - r, toca = true;
    const bool boca = z1 > kE0 + .1f && z1 < kE1 - .1f;
    if (!boca && x1 > -r) x1 = -r, toca = true;
    if (boca && x1 > -r) { if (z1 < kE0 + r) z1 = kE0 + r, toca = true; if (z1 > kE1 - r) z1 = kE1 - r, toca = true; }
  } else if (t > 0 && z > kE0 - r && z < kE1 + r && (izq || t < kTramo1 + kDesc + r) && fabsf(P.y - zona) < .9f && P.y > a.M - 6) {   // en la escalera, entre sus barandas
    const bool paso = t > kTramo1 && t < kTramo1 + kDesc;          // el descanso se abre hacia el centro
    const bool encima = P.y > mundo->terrain(P.x, P.z) + .5f;
    if (encima && z > kE0 - .02f && z < kE1 + .02f) {
      if (!paso && z1 < kE0 + r) z1 = kE0 + r, toca = true;
      if (z1 > kE1 - r) z1 = kE1 - r, toca = true;
      if (!izq && x1 > kTramo1 + kDesc - r) x1 = kTramo1 + kDesc - r, toca = true;
    } else if ((encima || t < kTramo1 + kDesc) && !(paso && z < kE0)) {   // desde fuera, la baranda para; en el descanso se pasa hacia el centro
      if (z < kE0) z1 = kE0 - r, toca = true;
      else if (z > kE1) z1 = kE1 + r, toca = true;
    }
  } else if (t > kTramo1 - r && t < kTramo1 + kDesc + r && z <= kE0 && fabsf(P.y - a.M) < .9f) {   // en el paso bajo las vias
    if (x1 < kTramo1 + r) x1 = kTramo1 + r, toca = true;
    if (x1 > kTramo1 + kDesc - r) x1 = kTramo1 + kDesc - r, toca = true;
  } else if (izq && P.y < a.M + .5f) {                             // a pie de calle: bajo la escalera hay cuartos, y donde no cabe una persona no se pasa
    const float fondo = kTramo1 + kDesc + (a.M - P.y - alto - .3f > 0 ? 0 : 0);
    float hasta = fondo;
    while (hasta < 26 && bajada(a, hasta) - .35f < P.y + alto && bajada(a, hasta) > P.y + .4f) hasta += .5f;
    if (hasta < fondo + .6f) hasta = fondo + .6f;
    if (t > .2f - r && t < hasta + r && z > kE0 - r && z < kE1 + r) {
      const float d[4] = {z - (kE0 - r), kE1 + r - z, t - (.2f - r), hasta > fondo + 6 ? 1e9f : hasta + r - t};
      int k = 0;
      for (int i = 1; i < 4; ++i) if (d[i] < d[k]) k = i;
      if (k == 0) z1 = kE0 - r; else if (k == 1) z1 = kE1 + r; else if (k == 2) x1 = .2f - r; else x1 = hasta + r;
      toca = true;
    }
  }
  if (!toca) return false;
  p.x = a.A + s * (x1 + a.H), p.z = z1 * w;
  const V3 q = a.world(p);
  const V3 v{p.x - antes.x, 0, p.z - antes.z};
  const float d = sqrtf(v.x * v.x + v.z * v.z);
  if (d < 1e-5f) return false;
  if (!dep || d > *dep) {
    if (n) { const V3 k = a.world({v.x / d, 0, v.z / d}); *n = {k.x - a.o.x, 0, k.z - a.o.z}; }
    if (dep) *dep = d;
  }
  P.x = q.x, P.z = q.z;
  return true;
}
// Ejes del edificio: x crece hacia el norte y z hacia la izquierda, los mismos que los de Anden
int cajas(const Building& b, Box* o, int max) {
  int n = 0;
  auto add = [&](float x0, float z0, float x1, float z1, float y0, float y1) { if (n < max) o[n++] = {x0, z0, x1, z1, y0, y1}; };
  const WStation& q = estaciones[b.look & 15];
  const Anden a = anden(q);
  add(a.A - a.H, kBorde, a.A + a.H, a.zi, a.R - .75f, a.R), add(a.A - a.H, -a.zd, a.A + a.H, -kBorde, a.R - .75f, a.R);
  const float L = q.largo / 2;
  add(-L, q.izq0, L, q.izq1, a.R + 3.5f, a.R + 3.9f), add(-L, q.der1, L, q.der0, a.R + 3.5f, a.R + 3.9f);
  for (float s : {1.f, -1.f}) {
    const float x0 = a.A + s * (a.H + .2f), x1 = a.A + s * (a.H + kTramo1 + kDesc);
    add(minF2(x0, x1), kE0, maxF2(x0, x1), kE1, b.y - 3, a.M - .3f);   // cuartos bajo la escalera
  }
  return n;
}

// ---- Dibujo de una estacion ------------------------------------------------------------------------------------------------------------------
void estacion(Mesher& m, const Building& b, bool near) {
  const WStation& q = estaciones[b.look & 15];
  const Anden a = anden(q);
  m.street = -1e6f;
  const float L = q.largo / 2, x0 = a.A - a.H, x1 = a.A + a.H;
  // Un tramo de losa, pared o techo a lo largo de la via, partido para que la luz y la textura no se estiren
  auto tira = [&](float xa, float xb, float paso, auto f) { const int k = std::max(1, (int)ceilf((xb - xa) / paso)); for (int i = 0; i < k; ++i) f(mix(xa, xb, (float)i / (float)k), mix(xa, xb, (float)(i + 1) / (float)k)); };
  for (float w : {1.f, -1.f}) {
    const float fuera = w > 0 ? a.zi : a.zd, in = kBorde * w, out = fuera * w, lo = minF2(in, out), hi = maxF2(in, out), R = a.R;
    // Anden: losa, borde blanco, franja amarilla de aviso
    tira(x0, x1, near ? 24 : 60, [&](float xa, float xb) {
      m.box(MT_CONCRETE, {xa, R - .75f, lo}, {xb, R, hi}, 6, (xa > x0 ? 2u : 0u) | (xb < x1 ? 1u : 0u));
      const float e0 = (kBorde + .42f) * w, e1 = (kBorde + .82f) * w;
      m.quad(MT_NEONA, {xa, R + .015f, maxF2(e0, e1)}, {xb, R + .015f, maxF2(e0, e1)}, {xb, R + .015f, minF2(e0, e1)}, {xa, R + .015f, minF2(e0, e1)});
      if (near) m.quad(MT_WHITE, {xa, R + .012f, maxF2(in, in + .16f * w)}, {xb, R + .012f, maxF2(in, in + .16f * w)}, {xb, R + .012f, minF2(in, in + .16f * w)}, {xa, R + .012f, minF2(in, in + .16f * w)});
    });
    // Cerramiento por fuera: antepecho y vidrio con sus montantes
    const float c0 = minF2(out, out - .14f * w), c1 = maxF2(out, out - .14f * w);
    tira(x0, x1, 40, [&](float xa, float xb) { m.box(MT_WHITE, {xa, R - .75f, c0}, {xb, R + 1.05f, c1}, 4); });
    tira(x0, x1, near ? 6 : 30, [&](float xa, float xb) {
      m.box(MT_GLASS1, {xa + .06f, R + 1.05f, c0 + .05f}, {xb - .06f, R + 2.35f, c1 - .05f}, 5, 8 | 3);
      if (near) m.box(MT_STEEL, {xb - .06f, R + 1.05f, c0}, {xb + .06f, R + 2.42f, c1}, 0, 8);
    });
    // Mensulas que llevan el vuelo del anden al borde del tablero
    if (near) for (float x = x0 + 3; x < x1; x += 12) {
      const float p = 4.55f * w, k = out - .1f * w;
      const V3 A{x - .22f, R - .75f, p}, B{x - .22f, R - .75f, k}, C{x - .22f, R - 2.1f, p}, d{.44f, 0, 0};
      const uint8_t ao[3] = {200, 200, 170};
      if (w > 0) m.tri(MT_GREY, C, B, A, ao), m.tri(MT_GREY, A + d, B + d, C + d, ao), m.quad(MT_GREY, C, C + d, B + d, B);
      else m.tri(MT_GREY, A, B, C, ao), m.tri(MT_GREY, C + d, B + d, A + d, ao), m.quad(MT_GREY, B, B + d, C + d, C);
    }
    // Cubierta curva: cuatro paneles, del alero de fuera a la cumbrera junto a la via. De donde a donde, lo dice la planta de cada estacion
    const float t0 = (w > 0 ? q.izq0 : -q.der0), t1 = (w > 0 ? q.izq1 : -q.der1), ancho = t1 - t0;
    constexpr int P = 4;
    float zz[P + 1], yy[P + 1];
    for (int i = 0; i <= P; ++i) { const float k = (float)i / P; zz[i] = (t1 - ancho * k) * w, yy[i] = R + 2.75f + (1.3f + ancho * .10f) * sinF(k * PI * .55f); }
    tira(-L, L, near ? 20 : 60, [&](float xa, float xb) {
      for (int i = 0; i < P; ++i) {
        const V3 A{xa, yy[i], zz[i]}, B{xb, yy[i], zz[i]}, C{xb, yy[i + 1], zz[i + 1]}, D{xa, yy[i + 1], zz[i + 1]}, u{0, -.10f, 0};
        const float v = ancho / P / 3, r = (xb - xa) / 3;
        if (w > 0) m.quad(MT_METAL, A, B, C, D, {0, v}, {r, v}, {r, 0}, {0, 0}); else m.quad(MT_METAL, B, A, D, C, {0, v}, {r, v}, {r, 0}, {0, 0});
        if (w > 0) m.quad(MT_CIELO, B + u, A + u, D + u, C + u); else m.quad(MT_CIELO, A + u, B + u, C + u, D + u);
      }
      // Canto de la cubierta, por fuera y junto a la via
      const V3 u{0, -.26f, 0};
      const V3 A{xa, yy[0], zz[0]}, B{xb, yy[0], zz[0]}, C{xa, yy[P], zz[P]}, D{xb, yy[P], zz[P]};
      if (w > 0) m.quad(MT_PINT1, A + u, B + u, B, A), m.quad(MT_PINT1, D + u, C + u, C, D); else m.quad(MT_PINT1, B + u, A + u, A, B), m.quad(MT_PINT1, C + u, D + u, D, C);
    });
    // Testeros
    for (float s : {1.f, -1.f}) for (int i = 0; i < P; ++i) {
      const V3 A{L * s, yy[i], zz[i]}, B{L * s, yy[i + 1], zz[i + 1]}, u{0, -.26f, 0};
      if (w * s > 0) m.quad(MT_PINT1, A + u, B + u, B, A); else m.quad(MT_PINT1, B + u, A + u, A, B);
    }
    // Porticos: pie derecho por fuera y brazo que sigue la curva
    for (float x = -L + 3; x < L - 1; x += near ? 10.f : 20.f) {
      const float k = (minF2(fuera, t1) - .45f) * w;
      const float base = x > x0 && x < x1 ? R : a.M;
      m.box(MT_STEEL, {x - .13f, base, minF2(k, k + .26f * w)}, {x + .13f, yy[1] - .1f, maxF2(k, k + .26f * w)}, 0, 12);
      if (near) for (int i = 0; i < P; ++i) {
        const V3 A{x - .09f, yy[i] - .34f, zz[i]}, B{x - .09f, yy[i + 1] - .34f, zz[i + 1]}, d{.18f, 0, 0}, h{0, .24f, 0};
        if (w > 0) m.quad(MT_STEEL, B, A, A + h, B + h), m.quad(MT_STEEL, A + d, B + d, B + d + h, A + d + h), m.quad(MT_STEEL, B, B + d, A + d, A);
        else m.quad(MT_STEEL, A, B, B + h, A + h), m.quad(MT_STEEL, B + d, A + d, A + d + h, B + d + h), m.quad(MT_STEEL, A, A + d, B + d, B);
      }
      if (near && x > x0 && x < x1) m.box(MT_LAMP, {x + 3.8f, yy[2] - .28f, minF2(zz[2], zz[2] + .16f)}, {x + 6.0f, yy[2] - .20f, maxF2(zz[2], zz[2] + .16f)}, 0, 4);
    }
    // Bancas contra el cerramiento
    if (near) for (float x = x0 + 12; x < x1 - 8; x += 17) {
      const float z0 = (fuera - .75f) * w, z1 = (fuera - .28f) * w;
      m.box(MT_STEEL, {x, R + .42f, minF2(z0, z1)}, {x + 2.4f, R + .48f, maxF2(z0, z1)}), m.box(MT_STEEL, {x + .2f, R, minF2(z0, z1) + .15f}, {x + .3f, R + .42f, maxF2(z0, z1) - .15f}, 0, 12), m.box(MT_STEEL, {x + 2.1f, R, minF2(z0, z1) + .15f}, {x + 2.2f, R + .42f, maxF2(z0, z1) - .15f}, 0, 12);
    }
  }
  // Escaleras, descanso y paso bajo las vias, en las dos puntas
  for (float s : {1.f, -1.f}) {
    auto X = [&](float t) { return a.A + s * (a.H + t); };
    const V3 pie = b.world({X(kTramo1 + kDesc + 7), 0, (kE0 + kE1) / 2});
    const float suelo = mundo->terrain(pie.x, pie.z) + kCurb, T2 = kTramo1 + kDesc, T3 = T2 + maxF2(1.f, (a.M - suelo) / kPend);
    auto rampa = [&](float ta, float tb, float za, float zb, Mt t) {      // peldanos: la textura lleva los cantos
      const float ya = bajada(a, ta), yb = bajada(a, tb), z0 = minF2(za, zb), z1 = maxF2(za, zb), l = (tb - ta) / 1.5f;
      const V3 A{X(ta), ya, z0}, B{X(ta), ya, z1}, C{X(tb), yb, z1}, D{X(tb), yb, z0}, u{0, -.32f, 0};
      if (s > 0) m.quad(t, B, C, D, A, {0, 0}, {0, l}, {1, l}, {1, 0}), m.quad(MT_GREY, A + u, D + u, C + u, B + u);
      else m.quad(t, A, D, C, B, {0, 0}, {0, l}, {1, l}, {1, 0}), m.quad(MT_GREY, B + u, C + u, D + u, A + u);
      for (float z : {z0, z1}) {                                          // zanca y baranda
        const float e = z == z0 ? -1.f : 1.f;
        const V3 P{X(ta), ya, z}, Q{X(tb), yb, z}, d{0, -.42f, 0}, h{0, 1.05f, 0};
        if (s * e > 0) m.quad(MT_WHITE, P + d, Q + d, Q + h, P + h); else m.quad(MT_WHITE, Q + d, P + d, P + h, Q + h);
        const V3 i{0, 0, -.10f * e};
        if (s * e > 0) m.quad(MT_WHITE, Q + i, P + i, P + i + h, Q + i + h); else m.quad(MT_WHITE, P + i, Q + i, Q + i + h, P + i + h);
        if (near) { if (s * e > 0) m.quad(MT_STEEL, P + h, Q + h, Q + i + h, P + i + h); else m.quad(MT_STEEL, Q + h, P + h, P + i + h, Q + i + h); }
      }
    };
    rampa(0, kTramo1, kE0, kE1, MT_STEPS), rampa(0, kTramo1, -kE1, -kE0, MT_STEPS), rampa(T2, T3, kE0, kE1, MT_STEPS);
    // Descanso, de lado a lado
    const float xa = minF2(X(kTramo1), X(T2)), xb = maxF2(X(kTramo1), X(T2));
    m.box(MT_CONCRETE, {xa, a.M - .32f, -kE1}, {xb, a.M, kE1}, 5);
    for (float x : {xa, xb}) {                                            // barandas del paso; donde llegan las escaleras, abierto
      const bool dentro = (x == xa) == (s > 0);                           // el lado del anden
      m.box(MT_WHITE, {x - .05f, a.M, dentro ? -kE0 : -kE1}, {x + .05f, a.M + 1.05f, kE0}, 4, 8);
      if (near) m.box(MT_GLASS1, {x - .03f, a.M + 1.05f, dentro ? -kE0 : -kE1}, {x + .03f, a.M + 1.95f, kE0}, 5, 8);
    }
    m.box(MT_WHITE, {xa, a.M, -kE1 - .05f}, {xb, a.M + 1.05f, -kE1 + .05f}, 4, 8), m.box(MT_WHITE, {xa, a.M, kE1 - .05f}, {xb, a.M + 1.05f, kE1 + .05f}, 4, 8);
    // Apoyo del paso por el otro lado: un pie en la berma
    m.box(MT_GREY, {(xa + xb) / 2 - .35f, b.y - 3, -2.9f}, {(xa + xb) / 2 + .35f, a.M - .32f, -2.2f}, 3, 12);
    // Bajo la escalera: boleteria y cuartos tecnicos, con su puerta y su ventanilla
    const float c0 = minF2(X(.2f), X(T2)), c1 = maxF2(X(.2f), X(T2)), techo = a.M - .3f;
    m.box(MT_WHITE, {c0, suelo - 2.5f, kE0}, {c1, techo, kE1}, 4, 8);
    m.box(MT_PINT1, {c0 - .02f, suelo, kE0 - .02f}, {c1 + .02f, suelo + .9f, kE1 + .02f}, 4, 12);
    if (near) {
      const float x = (c0 + c1) / 2;
      m.quad(MT_DOOR, {x + 2.6f, suelo, kE1 + .04f}, {x + 3.6f, suelo, kE1 + .04f}, {x + 3.6f, suelo + 2.1f, kE1 + .04f}, {x + 2.6f, suelo + 2.1f, kE1 + .04f}, {0, 1}, {1, 1}, {1, 0}, {0, 0});
      for (int i = 0; i < 2; ++i) m.quad(MT_GLASS0, {x - 3 + 2.2f * (float)i, suelo + 1, kE1 + .04f}, {x - 1.4f + 2.2f * (float)i, suelo + 1, kE1 + .04f}, {x - 1.4f + 2.2f * (float)i, suelo + 2, kE1 + .04f}, {x - 3 + 2.2f * (float)i, suelo + 2, kE1 + .04f});
      // Torniquetes y reja al pie
      const float xt = X(T3 + 1.2f);
      for (int i = 0; i < 4; ++i) { const float z = kE0 + .1f + (kE1 - kE0 - .2f) * (float)i / 3; m.box(MT_STEEL, {xt - .55f, suelo, z - .09f}, {xt + .55f, suelo + 1.02f, z + .09f}, 0, 8); if (i < 3) m.box(MT_DARK, {xt - .03f, suelo + .78f, z + .09f}, {xt + .03f, suelo + .84f, z + .62f}); }
    }
    // Cubierta de la escalera: sigue su pendiente sobre cuatro pies
    for (int k = 0; k < 2; ++k) {
      const float ta = k ? T2 : 0, tb = k ? T3 : kTramo1, ya = bajada(a, ta) + 2.55f, yb = bajada(a, tb) + 2.55f;
      for (float w : {1.f, -1.f}) {
        if (k && w < 0) continue;
        const float z0 = w > 0 ? kE0 - .2f : -kE1 - .2f, z1 = w > 0 ? kE1 + .2f : -kE0 + .2f;
        const V3 A{X(ta), ya, z0}, B{X(ta), ya, z1}, C{X(tb), yb, z1}, D{X(tb), yb, z0}, u{0, -.08f, 0};
        if (s > 0) m.quad(MT_METAL, B, C, D, A, {0, 0}, {0, 3}, {1, 3}, {1, 0}), m.quad(MT_CIELO, A + u, D + u, C + u, B + u);
        else m.quad(MT_METAL, A, D, C, B, {0, 0}, {0, 3}, {1, 3}, {1, 0}), m.quad(MT_CIELO, B + u, C + u, D + u, A + u);
        for (float z : {z0 + .2f, z1 - .2f}) for (float t : {ta + .4f, tb - .4f}) { const float y = bajada(a, t); m.box(MT_STEEL, {X(t) - .06f, y, z - .06f}, {X(t) + .06f, y + 2.5f, z + .06f}, 0, 12); }
      }
    }
    // Ascensor del lado de la berma
    if (s > 0) {
      const float e0 = X(-3.2f), e1 = X(-1.0f), z0 = a.zi, z1 = a.zi + 2.0f;
      m.box(MT_GLASS1, {minF2(e0, e1), suelo - 1, z0}, {maxF2(e0, e1), a.R + 3.0f, z1}, 5, 8), m.box(MT_WHITE, {minF2(e0, e1) - .06f, a.R + 3.0f, z0 - .06f}, {maxF2(e0, e1) + .06f, a.R + 3.2f, z1 + .06f}, 4);
      for (float x : {e0, e1}) for (float z : {z0, z1}) m.box(MT_STEEL, {x - .09f, suelo - 1, z - .09f}, {x + .09f, a.R + 3.0f, z + .09f}, 0, 12);
    }
  }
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
    const bool dos = d.kind == DK_VIADUCTO, ras = d.kind == DK_RAS, ramal = d.at & 0x8000;
    const float h = d.half, over = .12f;
    Eje w = e;                                     // los tramos se montan un palmo: en las curvas no se abre rendija
    w.a = e.a - e.f * over, w.b = e.b + e.f * over;
    const uint8_t O[4] = {240, 240, 240, 240};
    // Balasto y rieles. La textura lleva las dos vias; para una sola se toma su mitad
    const float u0 = dos ? 0 : .2865f - h / 9.6f, u1 = dos ? 1 : .2865f + h / 9.6f;
    const V2 T[4] = {{u0, 0}, {u1, 0}, {u1, e.L / 9.2f}, {u0, e.L / 9.2f}};
    m.quad(MT_RAIL, w.a + e.r * h, w.a - e.r * h, w.b - e.r * h, w.b + e.r * h, T, O);
    const bool principio = dos ? d.at == 0 : false;
    if (ras) {                                     // terraplen: taludes hasta el terreno, y nada mas
      for (float s : {1.f, -1.f}) {
        auto pie = [&](V3 p) { const V3 q = p + e.r * (s * (h + .9f)); return V3{q.x, minF2(p.y - .25f, mundo->terrain(q.x + at.x, q.z + at.z) - at.y - .12f), q.z}; };
        const V3 A = w.a + e.r * (h * s), B = w.b + e.r * (h * s), C = pie(w.a), D = pie(w.b);
        if (s < 0) m.quad(MT_YARD, C, D, B, A, {0, .3f}, {e.L / 8, .3f}, {e.L / 8, 0}, {0, 0}); else m.quad(MT_YARD, D, C, A, B, {0, .3f}, {e.L / 8, .3f}, {e.L / 8, 0}, {0, 0});
      }
    } else {
      // Petos: donde sale el ramal o empieza un anden, no (flags 64 izquierda, 128 derecha)
      if (!(d.flags & 64)) lados(m, MT_GREY, w, h, h - .2f, detail ? -kLosa : -1.7f, .9f, detail ? 7 : 1);
      else lados(m, MT_GREY, w, h, h - .2f, -kLosa, 0, 1);
      if (!(d.flags & 128)) lados(m, MT_GREY, w, -h + .2f, -h, detail ? -kLosa : -1.7f, .9f, detail ? 7 : 2);
      else lados(m, MT_GREY, w, -h + .2f, -h, -kLosa, 0, 2);
      if (detail) {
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
    if (d.flags & 1) {                             // zapata a la vista, columna y cabezal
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
