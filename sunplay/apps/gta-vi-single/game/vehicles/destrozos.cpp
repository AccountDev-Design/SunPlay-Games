#include "game/vehicles/destrozos.h"
#include <algorithm>
#include "game/vehicles/vehicle.h"
namespace gp4 {
// ---- Chapa ---------------------------------------------------------------------------------------------------------------------
Chapa chapaDe(const Vehicle& c) {
  float k = 0;
  for (float d : c.chapa) k = fmaxf(k, d);
  return k > .55f ? Chapa::Destrozada : k > .12f ? Chapa::Abollada : Chapa::Intacta;
}
void hundir(Vehicle& c, V3 at, float dv) {
  if (c.kind == CarKind::Moto || dv < 2.5f) return;
  const CarDims& D = Vehicles::dims(c.kind);
  const V3 l = alReves(c.libre ? matriz(c.q, {}) : onSlope({}, c.n, c.yaw), at - c.p);   // en los ejes del coche, aunque este volcado
  const float z = l.z / (D.length * .5f), x = l.x / (D.width * .5f), k = clampf((dv - 2.5f) * .09f, 0, .8f);
  const float mid = 1 - .6f * smooth(.75f, 1, fabsf(z));   // en una esquina se hunde sobre todo la punta
  auto add = [&](int q, float w) { c.chapa[q] = fminf(1, c.chapa[q] + k * w); };
  add(Z_MORRO, smooth(.5f, .92f, z)), add(Z_COLA, smooth(.5f, .92f, -z)), add(Z_IZQ, smooth(.5f, .92f, x) * mid), add(Z_DER, smooth(.5f, .92f, -x) * mid);
}
uint8_t guardarChapa(const Vehicle& c) {
  int g = 0;
  for (int i = 0; i < 4; ++i) g |= (int)(c.chapa[i] * 3 + .5f) << (i * 2);
  return (uint8_t)g;
}
void ponerChapa(Vehicle& c, uint8_t g, int id) {
  if (g) { for (int i = 0; i < 4; ++i) c.chapa[i] = (float)(g >> (i * 2) & 3) / 3; return; }
  const float bad = clampf((85 - c.health) / 70, 0, 1);
  if (bad <= 0) return;
  const uint32_t h = vi::hash((uint32_t)id, 0x60);
  for (int i = 0; i < 4; ++i) c.chapa[i] = fmaxf(0, bad * ((float)(h >> (i * 8) & 255) / 255 * 1.4f - .3f));
  c.chapa[h & 1] = fmaxf(c.chapa[h & 1], bad * .7f);
}
struct Planos { float zf, zr, x; };              // donde empiezan el morro, la cola y los costados
static Planos planos(ModelKind k) {
  const CarDims& D = Vehicles::dims(k);
  const DoorCard& d = catalogue.doors(k);
  Planos p{D.length * .22f, D.length * -.27f, D.width * .27f};
  if (d.front() && k != CarKind::Bus) p.zf = fmaxf((float)d.za * .001f + .03f, D.length * .16f);   // por delante de la bisagra
  if (d.rear() && k != CarKind::Bus) p.zr = fminf((float)d.zd * .001f - .03f, D.length * -.2f);
  return p;
}
enum { B_MORRO = 5, B_COLA, B_IZQ, B_DER, B_MI, B_MD, B_CI, B_CD, B_CAPO, B_ESPEJO_I, B_ESPEJO_D };   // los huesos 1 a 4 son las puertas
static const uint8_t kZona[3][3] = {{B_MI, B_MD, B_MORRO}, {B_CI, B_CD, B_COLA}, {B_IZQ, B_DER, 0}};
static_assert(huesoRueda(0) == B_MI && huesoRueda(3) == B_CD);
void repartirZonas(const Mesh& m, ModelKind k) {
  if (k == CarKind::Moto) return;
  const Planos p = planos(k);
  const int zf = (int)(p.zf / m.scale), zr = (int)(p.zr / m.scale), x = (int)(p.x / m.scale);
  PVtx* v = const_cast<PVtx*>(m.v);              // el paquete es nuestro: esta en memoria, recien leido
  for (uint32_t i = 0; i < m.nv; ++i) {
    const int b = v[i].bones >> 4;
    if ((b >= 1 && b <= 4) || v[i].weight != 255) continue;
    const int a = v[i].z > zf ? 0 : v[i].z < zr ? 1 : 2, s = v[i].x > x ? 0 : v[i].x < -x ? 1 : 2;
    v[i].bones = (uint8_t)(kZona[a][s] << 4);
  }
  const CarDims& D = Vehicles::dims(k);
  const float u = m.scale, W = D.width * .5f;
  // Capo: los vertices de dentro de la tapa. Los del borde se quedan con el morro, asi que al combarse no se abre
  if (k != CarKind::Van && k != CarKind::Ambulance && k != CarKind::Bus && k != CarKind::Truck) {
    const int zc = (int)((p.zf + .12f) / u), zm = (int)((D.length * .5f - .16f) / u), y0 = (int)(D.height * .42f / u), y1 = (int)(D.height * .72f / u), xm = (int)(W * .47f / u);
    uint16_t otro[320];                          // los que estan por ahi y no son tapa
    int no = 0;
    for (uint32_t i = 0; i < m.nv; ++i) {
      if (v[i].z < zc - 2 || v[i].z > zm + 2 || v[i].y < y0 - 2 || v[i].y > y1 + 2 || abs(v[i].x) > xm + 2) continue;
      if (v[i].bones >> 4 >= B_MORRO && v[i].ny > 70 && abs(v[i].x) < xm && v[i].y > y0 && v[i].y < y1 && v[i].z > zc && v[i].z < zm) v[i].bones = B_CAPO << 4;
      else if (no < 320) otro[no++] = (uint16_t)i;
    }
    for (uint32_t i = 0; i < m.nv; ++i)           // donde la tapa toca otra pieza hay dos vertices en el mismo sitio: ese borde tampoco se levanta
      for (int j = 0; j < no && v[i].bones >> 4 == B_CAPO; ++j) {
        const PVtx& q = v[otro[j]];
        if (abs(v[i].x - q.x) + abs(v[i].y - q.y) + abs(v[i].z - q.z) <= 2) v[i].bones = q.bones;
      }
  }
  // Retrovisores: lo que sobresale de los costados a la altura de la ventanilla, junto a la bisagra de la puerta
  const DoorCard& T = catalogue.doors(k);
  if (k == CarKind::Bus || k == CarKind::Truck) return;   // los suyos van en un brazo: no se caen
  // Se sabe donde los pone el torneado: a la altura de la cintura, justo detras de la bisagra. Solo falta cuanto salen
  if (!T.front()) return;
  const float y0 = (float)T.belt * .001f + .07f, z0 = (float)T.za * .001f - .28f;
  bool puertas = false;                          // en la malla cercana son parte de la puerta; en las demas, de la carroceria
  for (uint32_t i = 0; i < m.nv && !puertas; ++i) puertas = v[i].bones >> 4 == 1;
  for (int lado = 0; lado < 2; ++lado) {
    const float g = lado ? -1.f : 1.f;
    float fuera = 0;
    auto suyo = [&](const PVtx& p, V3& q) {
      if (puertas && p.bones >> 4 != 1 + lado) return false;
      q = {(float)p.x * u * g, (float)p.y * u, (float)p.z * u};
      return fabsf(q.y - y0) < .0635f && fabsf(q.z - z0) < .049f;
    };
    V3 q;
    for (uint32_t i = 0; i < m.nv; ++i) if (suyo(v[i], q)) fuera = fmaxf(fuera, q.x);
    if (fuera < W * .9f) continue;
    for (uint32_t i = 0; i < m.nv; ++i) if (suyo(v[i], q) && q.x > fuera - .178f && v[i].weight == 255) v[i].bones = (uint8_t)((B_ESPEJO_I + lado) << 4);
  }
}
int huesoDe(ModelKind k, V3 l) {
  if (k == CarKind::Moto) return 0;
  const Planos p = planos(k);
  return kZona[l.z > p.zf ? 0 : l.z < p.zr ? 1 : 2][l.x > p.x ? 0 : l.x < -p.x ? 1 : 2];
}
// Lo que un golpe deja en la pintura. Un golpe seco abolla; si ademas resbala, raya. En una esquina se lleva el faro
void marcar(Vehicle& c, V3 at, float dv, bool rasca) {
  if (c.kind == CarKind::Moto || dv < 1.8f) return;
  const CarDims& D = Vehicles::dims(c.kind);
  const V3 l = alReves(c.libre ? matriz(c.q, {}) : onSlope({}, c.n, c.yaw), at - c.p);
  const float x = l.x / (D.width * .5f), z = l.z / (D.length * .5f), y = l.y / D.height;
  const int cara = y > .82f ? 4 : fabsf(x) > fabsf(z) * 1.02f ? (x > 0 ? 0 : 1) : z > 0 ? 2 : 3;
  auto pon = [&](int que, float px, float py, float pz, int en, int tam) {
    Marca& m = c.marca[c.nmarca++ & 3];
    if (c.nmarca >= 8) c.nmarca = 4;              // sigue dando la vuelta sin desbordarse
    m = {(int8_t)(clampf(px, -1, 1) * 127), (int8_t)(clampf(py, 0, 1) * 127), (int8_t)(clampf(pz, -1, 1) * 127), (uint8_t)(que | en << 2 | std::min(tam, 7) << 5)};
  };
  if (cara >= 2 && cara < 4 && dv > 5)            // faros: los del lado del golpe; de lleno y fuerte, los dos
    for (int s = 0; s < 2; ++s) {
      const int bit = (cara == 2 ? 1 : 4) << s;
      if (c.luces & bit || (s ? -x : x) < (dv > 10 ? -.5f : .15f)) continue;
      c.luces |= (uint8_t)bit;
      pon(3, s ? -.72f : .72f, (D.wheelR + .32f) / D.height, cara == 2 ? 1.f : -1.f, cara, 3);
    }
  for (int i = 0; i < 4; ++i) {                   // encima de otra marca no hace falta otra
    const Marca& m = c.marca[i];
    if ((m.forma & 3) && (m.forma >> 2 & 7) == cara && fabsf((float)m.x / 127 - x) < .22f && fabsf((float)m.z / 127 - z) < .14f) return;
  }
  pon(rasca || dv < 4.5f ? 1 : 2, x, clampf(y, .30f, cara == 4 ? 1.f : .52f), z, cara, 1 + (int)(dv * .4f));
}
bool zonas(const Vehicle& c, ModelKind k, M4* b) {
  if (k == CarKind::Moto) return false;
  const float* d = c.chapa;
  if (d[0] + d[1] + d[2] + d[3] < .08f && !(c.roto & 15)) return false;
  const Planos p = planos(k);
  const float D = Vehicles::dims(k).length;
  auto end = [&](float z0, float q, float skew) {  // el plano z = z0 no se mueve: se acorta, cae y se tuerce a partir de el
    M4 m;
    const float a = q * fminf(.34f, .55f / (D * .5f - fabsf(z0) + .01f)), drop = q * .17f * (z0 > 0 ? 1.f : -1.f), side = q * skew;
    m.m[8] = side, m.m[9] = -drop, m.m[10] = 1 - a;
    m.m[12] = -side * z0, m.m[13] = drop * z0, m.m[14] = a * z0;
    return m;
  };
  auto flank = [&](float x0, float q) {            // el plano x = x0 no se mueve: el costado se mete hacia dentro
    M4 m;
    m.m[0] = 1 - .3f * q, m.m[12] = .3f * q * x0;
    return m;
  };
  const float way = c.driver & 1 ? .13f : -.13f;
  const M4 F = end(p.zf, d[Z_MORRO], way), R = end(p.zr, d[Z_COLA], way), I = flank(p.x, d[Z_IZQ]), E = flank(-p.x, d[Z_DER]);
  b[B_MORRO] = F, b[B_COLA] = R, b[B_IZQ] = I, b[B_DER] = E;
  b[B_MI] = F * I, b[B_MD] = F * E, b[B_CI] = R * I, b[B_CD] = R * E;
  const float comba = smooth(.18f, .8f, d[Z_MORRO]);   // al acortarse el morro, el capo se dobla hacia arriba
  b[B_CAPO] = F * translate({way * .5f * comba, .17f * comba, -.05f * comba});
  for (int i = 0; i < 4; ++i) {
    if (c.roto >> i & 1) { M4 none; for (float& q : none.m) q = 0; none.m[15] = 1, none.m[14] = (p.zf + p.zr) * .5f, none.m[13] = .5f; b[1 + i] = none; }   // se queda en un punto: no se dibuja
    else b[1 + i] = b[1 + i] * (i & 1 ? E : I);
  }
  return true;
}
void espejos(const Vehicle& c, ModelKind k, M4* b) {   // van con su puerta; el que se ha caido se queda en un punto
  const Planos p = planos(k);
  for (int s = 0; s < 2; ++s) {
    b[B_ESPEJO_I + s] = b[1 + s];
    if (!(c.roto >> (7 + s) & 1)) continue;
    M4 none;
    for (float& q : none.m) q = 0;
    none.m[15] = 1, none.m[14] = (p.zf + p.zr) * .5f, none.m[13] = .5f, b[B_ESPEJO_I + s] = none;
  }
}
// ---- Piezas y particulas ---------------------------------------------------------------------------------------------------------
bool Destrozos::begin(const Assets* a, uint16_t paint) {
  const ObjSet* o = a->find("colores");           // una pieza por color (herramientas/armas.cpp): la primera es el negro mate
  if (!o) return false;
  uint16_t dark = o->lod[0]->cl[0].pal;
  for (uint32_t i = 0; i < o->lod[0]->ncl; ++i) if (o->lod[0]->cl[i].cx < .5f) dark = o->lod[0]->cl[i].pal;
  if (!f_ && !(f_ = (Forma*)bigAlloc(sizeof(Forma) * (kFormas + kDibujos)))) return false;
  for (int i = 0; i < kFormas; ++i) if (!shape(i, paint, dark)) return false;
  // De esos colores, el gris mas claro para las grietas y uno medio para la chapa sin pintura
  banco_ = &a->bank(), negro_ = dark, r_ = f_ + kFormas;
  uint16_t clara = dark, acero = dark;
  int top = 0, cerca = 99;
  for (uint32_t i = 0; i < o->lod[0]->ncl; ++i) {
    const Palette& p = banco_->pal[o->lod[0]->cl[i].pal];
    const int r = p.rgb[0][0], g = p.rgb[0][1], b = p.rgb[0][2], hi = std::max(r, std::max(g, b)), lo = std::min(r, std::min(g, b));
    if (p.emissive != EM_NONE || hi - lo > 25) continue;
    if (lo > top) top = lo, clara = o->lod[0]->cl[i].pal;
    if (abs(lo - 150) < cerca) cerca = abs(lo - 150), acero = o->lod[0]->cl[i].pal;
  }
  for (int i = 0; i < kDibujos; ++i) if (!rayas(i, clara, acero, dark)) return false;
  clear();
  return true;
}
void Destrozos::clear() {
  for (Mota& q : m_) q.t = 0;
  for (Trozo& q : z_) q.t = 0;
}
// Parachoques, puerta y trozo de plastico: unas pocas cajas, en dos grupos (pintura y negro)
bool Destrozos::shape(int k, uint16_t paint, uint16_t dark) {
  struct B { V3 c, s; bool dark; };
  static const B P0[] = {{{0, 0, 0}, {1.05f, .20f, .10f}, false}, {{.66f, 0, -.07f}, {.32f, .20f, .10f}, false}, {{-.66f, 0, -.07f}, {.32f, .20f, .10f}, false}, {{0, -.02f, .055f}, {.70f, .07f, .03f}, true}};
  static const B P1[] = {{{0, -.16f, 0}, {.06f, .60f, 1.00f}, false}, {{0, .46f, -.05f}, {.04f, .05f, .84f}, true}, {{0, .30f, -.46f}, {.04f, .34f, .05f}, true}, {{0, .28f, .36f}, {.04f, .36f, .05f}, true}};
  static const B P2[] = {{{0, 0, 0}, {.34f, .05f, .24f}, true}, {{.12f, .03f, .05f}, {.16f, .04f, .10f}, true}};
  static const struct { const B* b; int n; } S[kFormas] = {{P0, 4}, {P1, 4}, {P2, 2}};
  Forma& f = f_[k];
  constexpr float kUnit = 1 / 16000.f;
  int nv = 0, ni = 0, nc = 0;
  for (int pass = 0; pass < 2; ++pass) {
    Cluster* q = nullptr;
    for (int i = 0; i < S[k].n; ++i) {
      const B& r = S[k].b[i];
      if (r.dark != (pass == 1)) continue;
      if (nv + 24 > kVert || ni + 36 > kInd) return false;
      if (!q) q = &f.cl[nc++], *q = Cluster{}, q->coneSin = 255, q->alpha = 32, q->tex = -1, q->pal = pass ? dark : paint, q->flags = CF_FLAT, q->vofs = (uint32_t)nv, q->iofs = (uint32_t)ni, q->r = 1.1f;
      for (int s = 0; s < 6; ++s) {
        const int ax = s >> 1, u = (ax + 1) % 3, w = (ax + 2) % 3, base = q->nv;
        const float g = s & 1 ? -1.f : 1.f, h[3] = {r.s.x * .5f, r.s.y * .5f, r.s.z * .5f}, c[3] = {r.c.x, r.c.y, r.c.z};
        for (int j = 0; j < 4; ++j) {
          float o[3];
          o[ax] = c[ax] + g * h[ax], o[u] = c[u] + (j == 1 || j == 2 ? 1.f : -1.f) * h[u], o[w] = c[w] + (j > 1 ? 1.f : -1.f) * h[w];
          PVtx& v = f.v[nv++];
          v = PVtx{};
          v.x = (int16_t)(o[0] / kUnit), v.y = (int16_t)(o[1] / kUnit), v.z = (int16_t)(o[2] / kUnit);
          (ax == 0 ? v.nx : ax == 1 ? v.ny : v.nz) = (int8_t)(127 * g);
          v.ao = 240, v.weight = 255, ++q->nv;
        }
        static const uint8_t T[2][6] = {{0, 1, 2, 0, 2, 3}, {0, 2, 1, 0, 3, 2}};
        for (int j = 0; j < 6; ++j) f.idx[ni++] = (uint8_t)(base + T[s & 1][j]);
        q->nt += 2;
      }
    }
  }
  f.mesh = Mesh{};
  f.mesh.scale = kUnit, f.mesh.bound.r = 1.1f, f.mesh.v = f.v, f.mesh.idx = f.idx, f.mesh.cl = f.cl, f.mesh.nv = (uint32_t)nv, f.mesh.nidx = (uint32_t)ni, f.mesh.ncl = (uint32_t)nc;
  return true;
}
// Grietas y aranazos: tiras de dos triangulos en el plano XY, mirando a +Z, en dos grupos (claro y oscuro)
// A 400 x 240 un punto son un par de centimetros a cinco metros: mas finas no se verian
bool Destrozos::rayas(int k, uint16_t clara, uint16_t acero, uint16_t dark) {
  Forma& f = r_[k];
  constexpr float kUnit = 1 / 16000.f;
  Rng r((uint32_t)(41 + k * 7));
  int nv = 0, ni = 0, nc = 0;
  Cluster* q = nullptr;
  auto grupo = [&](uint16_t pal) { q = &f.cl[nc++], *q = Cluster{}, q->coneSin = 255, q->alpha = 32, q->tex = -1, q->pal = pal, q->flags = CF_FLAT | CF_TWOSIDED, q->vofs = (uint32_t)nv, q->iofs = (uint32_t)ni, q->r = 1.5f; };
  auto tira = [&](V3 a, V3 b, float wa, float wb) {
    if (nv + 4 > kVert || ni + 6 > kInd) return;
    const V3 d = norm(b - a), n{-d.y, d.x, 0};
    const int base = q->nv;
    for (const V3& p : {a - n * wa, b - n * wb, b + n * wb, a + n * wa}) {
      PVtx& v = f.v[nv++];
      v = PVtx{}, v.x = (int16_t)(p.x / kUnit), v.y = (int16_t)(p.y / kUnit), v.z = (int16_t)(p.z / kUnit), v.nz = 127, v.ao = 255, v.weight = 255, ++q->nv;
    }
    for (int i : {0, 1, 2, 0, 2, 3}) f.idx[ni++] = (uint8_t)(base + i);
    q->nt += 2;
  };
  switch (k) {
    case 0:                                       // parabrisas: radios que salen de un punto y dos anillos rotos
      grupo(clara);
      for (int i = 0; i < 11; ++i) { const float a = (float)i * 2 * PI / 11 + r.r(-.2f, .2f), l = r.r(.45f, 1); tira({cosF(a) * .03f, sinF(a) * .03f, 0}, {cosF(a) * l, sinF(a) * l, 0}, .030f, .008f); }
      for (int j = 0; j < 2; ++j) for (int i = 0; i < 6; ++i) { const float a = (float)i * PI / 3 + r.r(-.3f, .3f), b = a + r.r(.5f, .9f), R = j ? .46f : .20f; tira({cosF(a) * R, sinF(a) * R, 0}, {cosF(b) * R, sinF(b) * R, 0}, .018f, .012f); }
      break;
    case 1:                                       // aranazo: rayas largas casi paralelas
      grupo(acero);
      for (int i = 0; i < 6; ++i) { const float y = -.30f + .12f * (float)i + r.r(-.03f, .03f), x = r.r(-.9f, -.4f), l = r.r(.7f, 1.6f); tira({x, y, 0}, {fminf(1, x + l), y + r.r(-.07f, .07f), 0}, r.r(.030f, .055f), .008f); }
      grupo(dark);
      for (int i = 0; i < 4; ++i) { const float y = r.r(-.28f, .28f), x = r.r(-.8f, -.1f); tira({x, y, .004f}, {x + r.r(.4f, .9f), y + r.r(-.05f, .05f), .004f}, .024f, .006f); }
      break;
    case 2:                                       // golpe: chapa al aire y pintura saltada alrededor
      grupo(acero);
      for (int i = 0; i < 6; ++i) { const float a = (float)i * 1.05f + r.r(-.3f, .3f), l = r.r(.25f, .6f); tira({cosF(a) * .05f, sinF(a) * .05f, 0}, {cosF(a) * l, sinF(a) * l * .8f, 0}, r.r(.06f, .12f), .02f); }
      grupo(dark);                                // pliegues
      for (int i = 0; i < 4; ++i) { const float a = r.r(0, 6.28f), b = a + r.r(.3f, .8f), l = r.r(.15f, .5f); tira({cosF(a) * l, sinF(a) * l * .8f, .004f}, {cosF(b) * (l + .2f), sinF(b) * (l + .2f) * .8f, .004f}, .032f, .008f); }
      break;
    default:                                      // faro roto: hueco oscuro con esquirlas
      grupo(dark);
      tira({-.85f, 0, 0}, {.85f, 0, 0}, .55f, .5f);
      grupo(clara);
      for (int i = 0; i < 5; ++i) { const float x = r.r(-.8f, .8f), y = r.i(2) ? .5f : -.5f; tira({x, y, .006f}, {x + r.r(-.3f, .3f), y * .2f, .006f}, .09f, .01f); }
  }
  f.mesh = Mesh{};
  f.mesh.scale = kUnit, f.mesh.bound.r = 1.5f, f.mesh.v = f.v, f.mesh.idx = f.idx, f.mesh.cl = f.cl, f.mesh.nv = (uint32_t)nv, f.mesh.nidx = (uint32_t)ni, f.mesh.ncl = (uint32_t)nc;
  return true;
}
void Destrozos::marca(Gfx& g, const M4& m, int cual, int boost) const { g.draw(r_[cual & 3].mesh, m, nullptr, false, nullptr, 0, boost); }
bool Destrozos::esCristal(uint16_t p) const {     // gris azulado oscuro, con reflejo: solo lo usan las lunas
  if (p >= banco_->npal) return false;
  const Palette& q = banco_->pal[p];
  if (q.emissive != EM_NONE || q.used < 8) return false;
  int r = 0, b = 0;
  for (int k = 0; k < q.used; ++k) r += q.rgb[k][0], b += q.rgb[k][2];
  return r / q.used > 40 && r / q.used < 135 && b / q.used > r / q.used + 11 && b / q.used < r / q.used + 60;
}
// Donde esta el parabrisas lo dice la propia malla: los cristales que miran hacia delante
void Destrozos::grieta(Gfx& g, const Mesh& m, const M4& K, float x, int boost) const {
  V3 lo{0, 9, 0}, hi{0, -9, 0};
  float ancho = 0;
  for (uint32_t i = 0; i < m.ncl; ++i) {
    const Cluster& c = m.cl[i];
    if (!esCristal(c.pal)) continue;
    for (uint32_t k = c.vofs; k < c.vofs + c.nv; ++k) {
      const PVtx& v = m.v[k];
      if (v.nz < 30 || v.ny < 10) continue;
      const V3 q{(float)v.x * m.scale, (float)v.y * m.scale, (float)v.z * m.scale};
      if (q.y < lo.y || (q.y < lo.y + .02f && q.z > lo.z)) lo = {0, q.y, q.z};
      if (q.y > hi.y || (q.y > hi.y - .02f && q.z > hi.z)) hi = {0, q.y, q.z};
      ancho = fmaxf(ancho, fabsf(q.x));
    }
  }
  if (hi.y - lo.y < .12f) return;
  const V3 up = hi - lo;
  const float l = len(up);
  const V3 Y = up * (1 / l), Z = cross({1, 0, 0}, Y), o = lo + up * .5f + V3{clampf(x, -.45f, .45f) * ancho, 0, 0} + Z * .035f;
  M4 a;
  const float sx = ancho * .62f, sy = l * .62f;
  a.m[0] = sx, a.m[4] = 0, a.m[5] = Y.y * sy, a.m[6] = Y.z * sy, a.m[8] = 0, a.m[9] = Z.y, a.m[10] = Z.z, a.m[12] = o.x, a.m[13] = o.y, a.m[14] = o.z;
  g.draw(r_[0].mesh, K * a, nullptr, false, nullptr, 0, boost);
}
void Destrozos::echa(Clase k, V3 p, V3 v, float life, float size) {
  if (motas <= 0) return;
  at_ = (at_ + 1) % (motas < kMotas ? motas : kMotas);   // la mas vieja cede su sitio
  m_[at_] = {p, v, life, life, size, k};
}
void Destrozos::choque(V3 at, V3 dir, float speed) {
  if (speed < 3) return;
  const int n = speed > 16 ? 9 : 2 + (int)(speed * .45f);
  for (int i = 0; i < n; ++i) echa(Chispa, at, V3{dir.x * rng_.r(-1, 3) + rng_.r(-3, 3), rng_.r(1, 4), dir.z * rng_.r(-1, 3) + rng_.r(-3, 3)}, rng_.r(.25f, .55f), rng_.r(.07f, .14f));
  if (speed > 6) for (int i = 0; i < 2; ++i) echa(Polvo, at, {rng_.r(-1, 1), .6f, rng_.r(-1, 1)}, .9f, .9f);
}
void Destrozos::explosion(V3 at) {
  echa(Destello, at, {}, .26f, 5), echa(Destello, at + V3{0, .6f, 0}, {}, .40f, 3);
  for (int i = 0; i < 12; ++i) echa(Chispa, at, V3{rng_.r(-6, 6), rng_.r(3, 8), rng_.r(-6, 6)}, rng_.r(.5f, .9f), .16f);
  for (int i = 0; i < 6; ++i) echa(Llama, at + V3{rng_.r(-.8f, .8f), 0, rng_.r(-.8f, .8f)}, {rng_.r(-1, 1), rng_.r(1.5f, 3), rng_.r(-1, 1)}, rng_.r(.5f, .9f), 1.3f);
  for (int i = 0; i < 8; ++i) echa(HumoDenso, at + V3{rng_.r(-1, 1), .4f, rng_.r(-1, 1)}, {rng_.r(-1.2f, 1.2f), rng_.r(1.5f, 3), rng_.r(-1.2f, 1.2f)}, rng_.r(1.6f, 2.6f), 1.8f);
}
void Destrozos::soltar(Vehicle& c, int what, const Recolor* paint) {
  const CarDims& D = Vehicles::dims(c.kind);
  const M4 F = c.frame();
  if (what == 6) {                                // un cristal se deshace: solo brillos
    for (int i = 0; i < 12; ++i) echa(Chispa, F.point({rng_.r(-.6f, .6f), D.height * .72f, D.length * .12f}), c.v * .6f + F.dir({rng_.r(-2, 2), rng_.r(.5f, 2.5f), rng_.r(0, 3)}), rng_.r(.4f, .8f), rng_.r(.05f, .09f));
    return;
  }
  if (what >= 7) {                                // retrovisor
    Trozo* z = z_;
    for (Trozo& q : z_) if (q.t < z->t) z = &q;
    const float x = what == 7 ? 1.f : -1.f;
    *z = Trozo{F.point({x * (D.width * .5f + .05f), D.height * .62f, D.length * .12f}), c.v * .8f + F.dir({x * rng_.r(1, 2.5f), rng_.r(.8f, 2), rng_.r(-1, 1)}), c.yaw, 0, rng_.r(6, 12), 12, 2, 0, paint};
    return;
  }
  Trozo* z = z_;                                  // si estan todos, la que lleva mas tiempo por el suelo
  for (Trozo& q : z_) if (q.t < z->t) z = &q;
  const bool door = what < 4;
  const float x = what & 1 ? -1.f : 1.f, end = what == 4 ? 1.f : -1.f;
  const V3 at = door ? V3{x * D.width * .5f, D.height * .45f, what < 2 ? .4f : -.6f} : V3{0, D.wheelR + .12f, end * D.length * .5f};
  const V3 out = F.dir(door ? V3{x, .5f, 0} : V3{0, .55f, end});
  *z = Trozo{F.point(at), c.v * .72f + out * rng_.r(1.6f, 3.2f), c.yaw + (what == 5 ? PI : 0), 0, rng_.r(3, 8) * (rng_.i(2) ? 1.f : -1.f), 16, (uint8_t)(door ? 1 : 0), 0, paint};
  Trozo* s = z_;                                  // y un trozo de plastico con ella
  for (Trozo& q : z_) if (&q != z && (s == z || q.t < s->t)) s = &q;
  if (s != z && s->t <= 0) *s = Trozo{F.point(at + V3{.3f, .1f, 0}), c.v * .8f + out * 2.4f, c.yaw, 0, 11, 9, 2, 0, paint};
}
void Destrozos::humear(Vehicle& c, V3 eye, float dt) {
  const float d2 = (c.p.x - eye.x) * (c.p.x - eye.x) + (c.p.z - eye.z) * (c.p.z - eye.z);
  if (c.arde > 0) c.arde = fmaxf(0, c.arde - dt);
  if (d2 > 75 * 75 || motas <= 0) return;
  const float few = d2 > 45 * 45 ? .45f : 1;      // lejos, la mitad y mas grandes
  auto now = [&](float perSecond) { return rng_.f() < perSecond * few * dt; };
  const CarDims& D = Vehicles::dims(c.kind);
  if (c.health < 40) {
    const M4 F = c.frame();
    const V3 at = F.point({rng_.r(-.25f, .25f), D.height * .6f, D.length * .32f}), v{c.v.x * .3f + rng_.r(-.3f, .3f), rng_.r(1.1f, 1.7f), c.v.z * .3f + rng_.r(-.3f, .3f)};
    if (now(c.health < 14 ? 7.f : c.health < 28 ? 5.f : 3.5f)) echa(c.health < 28 ? HumoDenso : HumoClaro, at, v, rng_.r(1.1f, 1.8f), c.health < 14 ? 1.1f : .7f);
    if (c.arde > 0 && now(14)) echa(Llama, at + V3{rng_.r(-.4f, .4f), -.1f, rng_.r(-.4f, .4f)}, {0, rng_.r(1, 2), 0}, rng_.r(.3f, .6f), .8f);
    if (c.health > 0 && c.health < 14 && now(3)) echa(Chispa, at, V3{rng_.r(-1, 1), 1.5f, rng_.r(-1, 1)}, .3f, .08f);
  }
  if (c.air || c.mode == CarMode::Rail || c.mode == CarMode::Parked) return;
  const float v2 = c.v.x * c.v.x + c.v.z * c.v.z;
  const bool soft = c.mat == GM_GRASS || c.mat == GM_SAND || c.mat == GM_FIELD || c.mat == GM_FOREST || c.mat == GM_DIRT;
  const bool skid = c.slip > .45f;
  if ((skid && now(16 * c.slip)) || (soft && v2 > 36 && now(9))) {
    const M4 F = c.frame();
    echa(soft ? Polvo : HumoClaro, F.point({(rng_.i(2) ? 1.f : -1.f) * D.wheelX, .15f, D.rearZ}), {rng_.r(-.5f, .5f), .5f, rng_.r(-.5f, .5f)}, rng_.r(.6f, 1.1f), soft ? .8f : .6f);
  }
}
void Destrozos::update(float dt, V3 eye, const Collision& col) {
  ++n_;
  for (int i = 0; i < kMotas; ++i) {
    Mota& q = m_[i];
    if (q.t <= 0) continue;
    const float dx = q.p.x - eye.x, dz = q.p.z - eye.z;
    const bool far = dx * dx + dz * dz > 40 * 40;
    if (far && ((n_ + (uint32_t)i) & 1)) continue;   // lejos, una de cada dos imagenes y el doble de tiempo
    const float h = far ? 2 * dt : dt;
    q.t -= h;
    q.p = q.p + q.v * h;
    if (q.k == Chispa) q.v.y -= 9.8f * h; else q.v = q.v * (1 - fminf(1, h * 1.1f));
  }
  for (Trozo& q : z_) {
    if (q.t <= 0) continue;
    q.t -= dt;
    const float dx = q.p.x - eye.x, dz = q.p.z - eye.z;
    if (dx * dx + dz * dz > 90 * 90) { q.t = 0; continue; }
    if (q.calma > 8) continue;                    // quieta: ya no cuesta nada
    q.v.y -= 9.8f * dt, q.p = q.p + q.v * dt, q.a += q.w * dt;
    float y;
    uint8_t mat;
    if (!col.height(q.p.x, q.p.z, q.p.y + 1.2f, y, mat)) { q.t = 0; continue; }
    const float rest = y + .07f;
    if (q.p.y > rest) continue;
    q.p.y = rest;
    if (q.v.y < -1) {
      if (avisos && q.v.y < -1.6f) avisos->add({Golpe::Pieza, materiaDe(mat), 0, -1, -1, q.p, {0, 1, 0}, -q.v.y, 0});
      q.v.y *= -.32f, q.w *= -.45f;
    } else q.v.y = 0;
    const float k = 1 - fminf(1, dt * 5);
    q.v.x *= k, q.v.z *= k;
    // Acaba tumbada: la puerta de plano, lo demas como caiga
    const float flat = q.shape == 1 ? PI / 2 : 0, e = remainderf(flat - q.a, PI);
    q.w *= k, q.a += e * fminf(1, dt * 6);
    q.calma = q.v.x * q.v.x + q.v.z * q.v.z < .04f && fabsf(e) < .03f ? (uint8_t)(q.calma + 1) : 0;
  }
}
void Destrozos::draw(Gfx& g, WorldView& w) const {
  const V3 e = w.eye();
  // De lejos a cerca: contra el cielo, la primera que pinta un punto tapa a las que esten detras de ella
  struct { float d2; int16_t i; } on[kMotas];
  int n = 0;
  if (w.particles)
    for (int i = 0; i < kMotas; ++i) {
      const Mota& q = m_[i];
      if (q.t <= 0) continue;
      const float d2 = dot(q.p - e, q.p - e);
      if (d2 > 90 * 90 || d2 < 1 || !g.visible(q.p, q.size * 2)) continue;
      int k = n++;
      while (k > 0 && on[k - 1].d2 < d2) on[k] = on[k - 1], --k;
      on[k] = {d2, (int16_t)i};
    }
  for (int j = 0; j < n; ++j) {
    const Mota& q = m_[on[j].i];
    const float k = q.t / q.life, in = fminf(1, (1 - k) * 6);   // el humo aparece poco a poco
    switch (q.k) {                                // el humo suma luz: cada bocanada es tenue y son varias juntas las que se ven
      case HumoClaro: w.smoke(q.p, q.size * (2.4f - k * 1.4f), k * in * .17f); break;
      case HumoDenso: w.smoke(q.p, q.size * (3.f - k * 1.9f), k * in * .26f); break;
      case Polvo: w.smoke(q.p, q.size * (2.4f - k * 1.4f), k * in * .16f); break;
      case Llama: w.halo(q.p, q.size * (.5f + .7f * k), .55f * k, HC_WARM), w.star(q.p, q.size * .45f * k, k * .8f); break;
      case Chispa: w.star(q.p, q.size * (.6f + .6f * k), fminf(1, k * 1.6f)); break;
      case Destello: w.halo(q.p, q.size * (1.3f - .4f * k), k * .9f, HC_WARM), w.halo(q.p, q.size * .45f * k, k * .8f, HC_WHITE); break;
    }
  }
  for (const Trozo& q : z_) {
    if (q.t <= 0 || (q.t < 1.5f && fmodf(q.t, .2f) < .1f) || dot(q.p - e, q.p - e) > 45 * 45 || !g.visible(q.p, 1.1f)) continue;   // antes de irse, parpadea
    g.draw(f_[q.shape].mesh, translate(q.p) * rotY(q.yaw) * (q.shape == 1 ? rotZ(q.a) : rotX(q.a)), nullptr, false, q.paint, q.paint ? 1 : 0, w.lampBoost(q.p));
  }
}
int Destrozos::vivas() const { int n = 0; for (const Mota& q : m_) n += q.t > 0; return n; }
int Destrozos::piezas() const { int n = 0; for (const Trozo& q : z_) n += q.t > 0; return n; }
}  // namespace gp4
