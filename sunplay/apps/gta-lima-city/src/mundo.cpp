// Datos de las paginas, relieve, choques y rayos. Las plantas de los edificios grandes y las cuentas de cajas son las de GTA VI TSE (src/mundo.cpp).
#include "mundo.h"
#include "game/platform.h"
#include "gp4/city.h"
#include <algorithm>
#include <utility>
namespace vi {
Mundo* mundo = nullptr;
Movil* movil = nullptr;
const WStation* estaciones = nullptr;
int numEstaciones = 0;
float floorHeight(Style s) {
  switch (s) {
    case Style::Slab: case Style::Corner: case Style::Walkup: case Style::Row: case Style::House: case Style::Bungalow: case Style::Motel: case Style::Deco: case Style::Stilt: return 3.2f;
    case Style::Warehouse: case Style::Factory: case Style::Tanks: case Style::Hangar: return 4.5f;
    case Style::Gas: return 4.4f;
    case Style::Garage: return 3.4f;
    case Style::Casa: return 2.75f;
    case Style::Precaria: return 2.5f;
    case Style::Colegio: return 3.2f;
    case Style::Mercado: return 6.f;
    case Style::Estacion: return 15.f;
    case Style::Muro: return 2.6f;
    case Style::Templo: return 4.6f;
    case Style::Casona: return 4.3f;
    case Style::Republicano: return 3.9f;
    case Style::Catedral: return 4.4f;
    case Style::Palacio: return 5.2f;
    case Style::Acho: return 3.6f;
    case Style::Galeria: return 3.3f;
    case Style::Monumento: return 1.f;
    default: return 3.8f;
  }
}
// ---- Planta de cada estilo ---------------------------------------------------------------------------------
int layout(const Building& b, Box o[kMaxBoxes]) {
  int n = 0;
  // u: a lo ancho de la fachada; v: hacia el fondo, desde la fachada
  const float W = b.w(), D = b.d(), H = buildingHeight(b), y = b.y;
  constexpr float P = -5;  // zocalo: en ladera, el lado bajo queda por debajo de la entrada
  auto add = [&](float u0, float v0, float u1, float v1, float h0, float h1) {
    if (n == kMaxBoxes || u1 - u0 < .1f || v1 - v0 < .1f || h1 - h0 < .1f) return;
    o[n++] = {u0 - W / 2, D / 2 - v1, u1 - W / 2, D / 2 - v0, y + h0, y + h1};
  };
  Rng r(b.seed);
  const float a = r.f(), c = r.f(), e = r.f();
  auto cells = [](float v) { return floorf(v / 2 + .5f) * 2; };
  switch (b.style) {
    case Style::Tower: {
      const float s1 = cells(1.5f + a * 2), s2 = cells(s1 + 1.5f + c * 2), h1 = H * (.35f + .15f * e), h2 = H * (.72f + .1f * a);
      add(0, 0, W, D, P, h1), add(s1, s1, W - s1, D - s1, h1, h2), add(s2, s2, W - s2, D - s2, h2, H);
      break;
    }
    case Style::Twin: {
      const float w = cells(W * .36f), ph = 8 + 4 * a, hb = H * (.45f + .3f * c);
      add(0, 0, W, D, P, ph), add(1, 1, 1 + w, D - 1, ph, H), add(W - 1 - w, 2, W - 1, D - 2, ph, H * (.78f + .2f * e)), add(1 + w, D * .35f, W - 1 - w, D * .65f, hb, hb + 7);
      break;
    }
    case Style::Octagon: {
      const float k = minF2(W, D) * .24f;
      add(k, 0, W - k, D, P, H), add(0, k, W, D - k, P, H * (.86f + .12f * a));
      break;
    }
    case Style::Fins: add(0, 0, W, D, P, 6), add(2, 2, W - 2, D - 2, 6, H), add(W * .3f, D * .3f, W * .7f, D * .7f, H, H + 4 + 5 * a); break;
    case Style::Cross: add(W * .3f, 0, W * .7f, D, P, H), add(0, D * .3f, W, D * .7f, P, H * (.7f + .25f * a)), add(0, 0, W, D, P, 5); break;
    case Style::Slab: add(0, 2, W, D - 1, P, H), add(W * .4f, 1, W * .6f, D, P, H + 3), add(1, 0, W - 1, 2, P, 4); break;
    case Style::Corner: add(0, 0, W, cells(D * .5f), P, H), add(0, cells(D * .5f), cells(W * .5f), D, P, H * (.8f + .19f * a)); break;
    case Style::Deco: {  // hotel art deco: cuerpo, mastil central y escalones
      const float m = minF2(4.f, W * .26f);
      add(0, .8f, W, D, P, H), add(W / 2 - m / 2, 0, W / 2 + m / 2, D * .4f, P, H + 2.2f + 1.6f * a);
      if (W > 12) add(W / 2 - m * 1.15f, .4f, W / 2 + m * 1.15f, D * .3f, P, H + 1.1f);
      break;
    }
    case Style::Motel: add(0, D * .52f, W, D, P, H), add(0, 0, minF2(6.f, W * .3f), D * .52f, P, H * (a < .5f ? 1 : .5f)); break;
    case Style::Walkup: add(0, .6f, W, D, P, H), add(W * .36f, 0, W * .64f, .6f, P, H + .8f); break;
    case Style::Row: {
      const int k = W > 14 ? 3 : 2;
      for (int i = 0; i < k; ++i) add(W * (float)i / (float)k + (i ? .05f : 0), hash01(b.seed, (uint32_t)i) * 1.6f, W * (float)(i + 1) / (float)k, D, P, H + hash01(b.seed, (uint32_t)i + 5) * 1.2f - .5f);
      break;
    }
    case Style::House: add(0, 1, W, D, P, H), add(W * (a < .5f ? 0 : .6f), 0, W * (a < .5f ? .4f : 1), 1.2f, P, 2.9f); break;
    case Style::Bungalow: add(0, 1.6f, W, D, P, 3.2f), add(W * (a < .5f ? 0 : .55f), 0, W * (a < .5f ? .45f : 1), D * .6f, P, 3.2f); break;
    case Style::Villa: add(1.5f, 3, W - 1.5f, D, P, 3.6f), add(a < .5f ? 0 : W * .3f, 0, a < .5f ? W * .7f : W, D * .72f, 3.6f, maxF2(H, 6.8f)), add(a < .5f ? W * .78f : W * .06f, D * .3f, a < .5f ? W * .94f : W * .22f, D * .6f, 3.6f, maxF2(H, 6.8f) + 1.2f); break;
    case Style::Court: add(0, 0, W * .3f, D, P, H), add(W * .7f, 0, W, D, P, H), add(W * .3f, D * .62f, W * .7f, D, P, H + 1); break;
    case Style::Mall: add(0, 0, W, D, P, H), add(W * .35f, 0, W * .65f, D * .5f, H, H + 4), add(W * .08f, D * .55f, W * .3f, D * .9f, H, H + 2.4f); break;
    case Style::Shops: add(0, 0, W, D, P, H + 1), add(W * .1f, D * .5f, W * .35f, D * .9f, H + 1, H + 2.8f); break;
    case Style::Hotel: add(0, 0, W, D, P, 7.6f), add(1.5f, 2, W - 1.5f, D - 2, 7.6f, H), add(W * .5f - 2, 0, W * .5f + 2, 2, 0, H + 4); break;
    case Style::Hospital: add(0, 0, W, D * .5f, P, H * .6f), add(W * .3f, D * .15f, W * .7f, D, P, H), add(0, D * .72f, W, D, P, H * .45f); break;
    case Style::Civic: add(0, 3, W, D, P, H), add(W * .12f, .6f, W * .88f, 3, H - 2, H), add(W * .35f, D * .35f, W * .65f, D * .75f, H, H + 5); break;
    case Style::Warehouse: add(0, 0, W, D, P, H); break;
    case Style::Factory: add(0, 0, W * .62f, D, P, H), add(W * .62f, D * .35f, W, D, P, H * .6f), add(W * .72f, D * .08f, W * .72f + 2.4f, D * .08f + 2.4f, P, H * 2.f), add(W * .87f, D * .08f, W * .87f + 2, D * .08f + 2, P, H * (1.6f + .3f * a)); break;
    case Style::Tanks: {
      const float t = minF2(W, D) * .42f;
      add(1, 1, 1 + t, 1 + t, P, H), add(W - 1 - t, 1, W - 1, 1 + t, P, H * (.7f + .3f * a)), add(1, D - 1 - t, 1 + t, D - 1, P, H * (.6f + .3f * c)), add(W - 1 - t, D - 1 - t, W - 1, D - 1, P, H * .4f);
      break;
    }
    case Style::Garage: add(0, 0, W, D, P, H + 1), add(W * .8f, D * .8f, W, D, H + 1, H + 4); break;
    case Style::Office: add(0, 0, W, D, P, H), add(W * .2f, D * .3f, W * .55f, D * .75f, H, H + 2.6f); break;
    case Style::Church: add(W * .10f, D * .16f, W * .90f, D, P, 6.f), add(W * .5f - 1.5f, 0, W * .5f + 1.5f, 3.f, P, 9.f); break;
    case Style::Hangar: add(0, 0, W, D, P, H), add(W * .06f, D * .1f, W * .94f, D, H, H + 2.6f), add(W * .24f, D * .1f, W * .76f, D, H + 2.6f, H + 4); break;
    case Style::Terminal: add(0, D * .3f, W, D, P, H * .7f), add(W * .15f, 0, W * .85f, D * .8f, P, H), add(W * .3f, D * .15f, W * .7f, D * .6f, H, H + 3); break;
    case Style::Control: add(W * .28f, D * .28f, W * .72f, D * .72f, P, H - 5), add(0, 0, W, D, H - 5, H), add(W * .4f, D * .4f, W * .6f, D * .6f, H, H + 6); break;
    case Style::Stilt:  // casa sobre pilotes: los dormitorios arriba, el porche debajo
      add(0, 2.6f, W, D, 2.7f, 5.8f), add(W * .06f, D * .5f, W * .36f, D * .94f, P, 2.7f), add(W * .72f, 0, W * .86f, 2.6f, P, 1.3f);
      for (int i = 0; i < 4; ++i) add(W * (.05f + .3f * (float)i) - (i == 3 ? .3f : 0), 2.8f, W * (.05f + .3f * (float)i) + (i == 3 ? 0 : .3f), 3.1f, P, 2.7f);
      break;
    case Style::Gas: add(W * .52f, D * .45f, W, D, P, 3.8f), add(0, 0, W * .46f, D * .7f, 4.6f, 5.3f), add(W * .08f, D * .32f, W * .08f + .5f, D * .32f + .5f, P, 4.6f), add(W * .36f, D * .32f, W * .36f + .5f, D * .32f + .5f, P, 4.6f), add(W * .19f, D * .26f, W * .27f, D * .44f, P, 1.5f); break;
    case Style::Lookout: add(W * .2f, D * .2f, W * .8f, D * .8f, P, H * .7f), add(0, 0, W, D, H * .7f, H * .7f + 1), add(W * .3f, D * .3f, W * .7f, D * .7f, H * .7f + 1, H + 1); break;
    case Style::Boatyard: add(0, D * .25f, W, D, P, 5.4f), add(0, 0, W * .3f, D * .25f, P, 3.1f); break;
    case Style::Casa: case Style::Precaria: o[0] = {-W / 2, -D / 2, W / 2, D / 2, y + P, y + H}; return 1;   // lo mas pedido, sin rodeos
    case Style::Colegio: if (W > 26) add(0, 0, W, minF2(D, 9.f), P, H), add(0, 0, minF2(9.f, W * .25f), D, P, H); else add(0, 0, W, D, P, H); break;
    case Style::Muro: add(0, D / 2 - .13f, W, D / 2 + .13f, -2, H); break;
    case Style::Templo: add(0, 0, W, D, P, H), add(W * .5f - 1.1f, 0, W * .5f + 1.1f, .3f, 0, H + 1.6f); break;
    case Style::Mercado: add(0, 0, W, D, P, 4.6f), add(W * .06f, D * .06f, W * .94f, D * .94f, 4.6f, H); break;
    case Style::Casona: case Style::Republicano: case Style::Galeria: add(0, 0, W, D, P, H); break;
    case Style::Catedral: {                       // dos torres a los lados de la portada, la nave y el crucero
      const float t = clampf(W * .2f, 3.2f, 9.f), f = minF2(D * .3f, t * 1.15f);
      add(0, 0, t, f, P, H * 1.45f), add(W - t, 0, W, f, P, H * 1.45f), add(t, .5f, W - t, f, P, H * .92f), add(W * .06f, f, W * .94f, D, P, H * .72f), add(W * .3f, f, W * .7f, D * .96f, H * .72f, H * .95f);
      break;
    }
    case Style::Monumento: {                      // look: 0 columna, 1 ecuestre, 2 cruz, 3 fuente
      const float q = b.look == 0 ? 1.1f : b.look == 1 ? 1.6f : b.look == 2 ? .9f : 1.f, z = b.look == 2 ? 4.f : b.look == 3 ? .8f : b.look == 1 ? H * .62f : 5.f;
      add(0, 0, W, D, -2, z), add(W / 2 - q, D / 2 - (b.look == 1 ? 2.4f : q), W / 2 + q, D / 2 + (b.look == 1 ? 2.4f : q), z, H);
      if (b.look == 2) add(W / 2 - H * .24f, D / 2 - .8f, W / 2 + H * .24f, D / 2 + .8f, H * .66f, H * .66f + 1.8f);
      break;
    }
    case Style::Palacio: add(0, 0, W, D, P, H), add(W * .38f, 0, W * .62f, minF2(D, 9.f), H, H * 1.12f); break;
    case Style::Acho: {                           // el ruedo: ocho costados alrededor de la arena, con su puerta delante
      const float R = W / 2, e = 13.f, k = R * .586f;
      add(R - k, 0, R - 2.4f, e, P, H), add(R + 2.4f, 0, R + k, e, P, H), add(R - 2.4f, 0, R + 2.4f, e, 4.2f, H), add(R - k, D - e, R + k, D, P, H), add(0, R - k, e, R + k, P, H), add(W - e, R - k, W, R + k, P, H);
      for (float s : {0.f, 1.f}) for (float t : {0.f, 1.f}) add(s > 0 ? W - R * .5f : R * .2f, t > 0 ? D - R * .5f : R * .2f, s > 0 ? W - R * .2f : R * .5f, t > 0 ? D - R * .2f : R * .5f, P, H);
      break;
    }
    case Style::Estacion: return cajas(b, o, kMaxBoxes);
    default: add(0, 0, W, D, P, H); break;
  }
  return n;
}


float planar(uint8_t m) {
  static const float S[M_COUNT] = {0, 0, 10, 0, 4, 7, 9, 8, 9, 0, 0, 0, 0, 24, 0, 0};
  return S[m];
}
// ---- Datos -------------------------------------------------------------------------------------------------------
bool Page::attach(int id, int baseY, const uint8_t* b, uint32_t size) {
  const WSec* t = (const WSec*)b;
  static const uint8_t E[WP_COUNT] = {1, 2, 4, sizeof(GroundPart), 4, 1, sizeof(PNode), 2, sizeof(PEdge), sizeof(PPt), sizeof(PProp), 2, sizeof(PSpot), 2, sizeof(PCasa), 2, 2, 2, sizeof(Deck), sizeof(PLetrero), 1};
  if (size < sizeof(WSec) * WP_COUNT) return false;
  for (int i = 0; i < WP_COUNT; ++i) if (t[i].ofs % 4 || (uint64_t)t[i].ofs + (uint64_t)t[i].n * E[i] > size) return false;
  if (t[WP_CELL].n != kSecCells * kSecCells / 2 || t[WP_HEIGHT].n != kSecH * kSecH || t[WP_GPARTOF].n != 17 || t[WP_CASAOF].n != 17 || t[WP_PROPOF].n != 17 || t[WP_SPOTOF].n != 17 || t[WP_BINOF].n != kGrupos * kGrupos + 1) return false;
  auto at = [&](WPart p) { return b + t[p].ofs; };
  sector = id, X = (float)(id % kBigX) * kBigSize, Z = (float)(id / kBigX) * kBigSize, Y = (float)baseY;
  cell = at(WP_CELL), height = (const int16_t*)at(WP_HEIGHT);
  gv = (const GroundPos*)at(WP_GV), part = (const GroundPart*)at(WP_GPART), partOf = (const uint32_t*)at(WP_GPARTOF), idx = at(WP_IDX);
  const uint32_t nuv = *(const uint32_t*)idx, npos = t[WP_GV].n - nuv;   // las coordenadas de textura van detras de las posiciones
  uv = (const GroundUv*)(gv + npos), idx += 4;
  node = (const PNode*)at(WP_NODE), nnode = (int)t[WP_NODE].n, arm = (const uint16_t*)at(WP_ARM), edge = (const PEdge*)at(WP_EDGE), nedge = (int)t[WP_EDGE].n, pt = (const PPt*)at(WP_PT), npt = (int)t[WP_PT].n;
  prop = (const PProp*)at(WP_PROP), nprop = (int)t[WP_PROP].n, propOf = (const uint16_t*)at(WP_PROPOF), spot = (const PSpot*)at(WP_SPOT), nspot = (int)t[WP_SPOT].n, spotOf = (const uint16_t*)at(WP_SPOTOF);
  casa = (const PCasa*)at(WP_CASA), ntodas = (int)t[WP_CASA].n, casaOf = (const uint16_t*)at(WP_CASAOF), ncasa = casaOf[16], bin = (const uint16_t*)at(WP_BIN), binOf = (const uint16_t*)at(WP_BINOF);
  deck = (const Deck*)at(WP_DECK), ndeck = (int)t[WP_DECK].n;
  letrero = (const PLetrero*)at(WP_LETRERO), nletrero = (int)t[WP_LETRERO].n, texto = (const char*)at(WP_TEXTO);
  if (nletrero && (!t[WP_TEXTO].n || texto[t[WP_TEXTO].n - 1])) return false;
  for (int i = 0; i < nletrero; ++i) if (letrero[i].texto >= t[WP_TEXTO].n || letrero[i].clase >= CL_COUNT) return false;
  if (ndeck > 256) return false;
  memset(conDeck, 0, sizeof conDeck);
  for (int k = 0; k < ndeck; ++k) {              // con ocho metros de margen: lo que pregunta un coche desde la casilla de al lado
    const Deck& d = deck[k];
    const float m = d.half + 8;
    auto c = [](float v) { return (int)clampf(v * (1 / 39.f), 0, 11); };
    for (int j = c(minF2(d.z0, d.z1) - m - Z); j <= c(maxF2(d.z0, d.z1) + m - Z); ++j) for (int i = c(minF2(d.x0, d.x1) - m - X); i <= c(maxF2(d.x0, d.x1) + m - X); ++i) conDeck[j] |= (uint16_t)(1 << i);
  }
  return nuv <= t[WP_GV].n && ntodas <= 4096 && ncasa <= ntodas;
}
bool Mundo::prepare() {
  pageOf_ = (int8_t*)bigAlloc(kBig), farOf_ = (int8_t*)bigAlloc(kBig), grupo_ = (Grupo*)bigAlloc(sizeof(Grupo) * kPages * kGrupos * kGrupos);
  if (!pageOf_ || !farOf_ || !grupo_) return false;
  memset(pageOf_, -1, kBig), memset(farOf_, -1, kBig);
  return true;
}
Building Mundo::casa(int id) const {
  const Page& P = page_[id >> 12];
  const PCasa& q = P.casa[id & 4095];
  const float a = (float)q.yaw * (2 * PI / 65536), u = q.floors & 128 ? 1.f : .25f;
  Building b;
  b.x = P.X + (float)q.x * (1 / 64.f), b.z = P.Z + (float)q.z * (1 / 64.f), b.y = P.Y + (float)q.y * (1 / 64.f);
  b.c = cosF(a), b.s = sinF(a), b.w_ = (float)q.w * u, b.d_ = (float)q.d * u, b.floors = q.floors & 127, b.style = (Style)q.style, b.zone = WZ_RESIDENTIAL, b.sign = q.sign, b.look = q.look;
  b.seed = hash((uint32_t)q.seed | (uint32_t)q.x << 16, (uint32_t)(uint16_t)q.z);
  return b;
}
void Mundo::put(int k, const Page& p) {
  page_[k] = p, pageOf_[p.sector] = (int8_t)k, ++epoca;
  // Las casas de cada casilla: caja que las contiene y las tres que mas tapan
  Grupo* G = grupo_ + k * kGrupos * kGrupos;
  struct Caja { float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, y0 = 1e9f, y1 = -1e9f, m[3] = {}; uint16_t n = 0; uint16_t id[3] = {0xFFFF, 0xFFFF, 0xFFFF}; } fila[kGrupos];
  for (int j = 0; j < kGrupos; ++j) {
    for (Caja& c : fila) c = Caja{};
    for (int t = j / 3 * 4; t < j / 3 * 4 + 4; ++t)
      for (int q = p.casaOf[t]; q < p.casaOf[t + 1]; ++q) {
        const Building b = casa(casaId(k, q));
        if ((int)((b.z - p.Z) / kGrupo) != j) continue;
        const int i = (int)clampf((b.x - p.X) / kGrupo, 0, kGrupos - 1);
        Caja& c = fila[i];
        const float hx = (fabsf(b.c) * b.w_ + fabsf(b.s) * b.d_) / 2, hz = (fabsf(b.s) * b.w_ + fabsf(b.c) * b.d_) / 2, H = buildingHeight(b);
        c.x0 = minF2(c.x0, b.x - hx), c.x1 = maxF2(c.x1, b.x + hx), c.z0 = minF2(c.z0, b.z - hz), c.z1 = maxF2(c.z1, b.z + hz), c.y0 = minF2(c.y0, b.y), c.y1 = maxF2(c.y1, b.y + H), ++c.n;
        if (b.style == Style::Estacion || b.style == Style::Catedral || b.style == Style::Acho || b.style == Style::Monumento || H < 4) continue;
        float s = (b.w_ + b.d_) * H;
        uint16_t id = (uint16_t)q;
        for (int m = 0; m < 3; ++m) if (s > c.m[m]) { std::swap(s, c.m[m]); std::swap(id, c.id[m]); }
      }
    for (int i = 0; i < kGrupos; ++i) {
      const Caja& c = fila[i];
      Grupo& g = G[j * kGrupos + i];
      g = c.n ? Grupo{(c.x0 + c.x1) / 2, (c.z0 + c.z1) / 2, .5f * sqrtf((c.x1 - c.x0) * (c.x1 - c.x0) + (c.z1 - c.z0) * (c.z1 - c.z0)), c.y0, c.y1, c.n, {c.id[0], c.id[1], c.id[2]}} : Grupo{};
    }
  }
}
void Mundo::drop(int k) {
  if (page_[k].sector >= 0) pageOf_[page_[k].sector] = -1;
  page_[k] = Page{}, ++epoca;
}

// ---- Suelo ------------------------------------------------------------------------------------------------------------
static float tilt(float h00, float h10, float h01, float h11, float a, float b) {  // dos triangulos, con la diagonal que se dibuja
  return a + b <= 1 ? h00 + (h10 - h00) * a + (h01 - h00) * b : h11 + (h01 - h11) * (1 - a) + (h10 - h11) * (1 - b);
}
uint8_t Mundo::farCell(int s, float x, float z) const {
  const Lejana* l = lejana(s);
  if (!l) return G_WILD;
  const int i = std::min(kFarG - 1, (int)((x - (float)(s % kBigX) * kBigSize) / kFar)), j = std::min(kFarG - 1, (int)((z - (float)(s / kBigX) * kBigSize) / kFar));
  return l->g[j * kFarG + i];
}
float Mundo::farTerrain(float x, float z) const {
  x = clampf(x, 0, kWorldW - .01f), z = clampf(z, 0, kWorldD - .01f);
  const int s = sectorId(x, z);
  const Lejana* l = lejana(s);
  if (!l) return 250;                            // nadie deberia preguntar por alli
  const float u = clampf((x - (float)(s % kBigX) * kBigSize) / kFar, 0, kFarG - .001f), v = clampf((z - (float)(s / kBigX) * kBigSize) / kFar, 0, kFarG - .001f);
  const int i = (int)u, j = (int)v;
  const int16_t* h = l->h + j * kFarH + i;
  return tilt(h[0], h[1], h[kFarH], h[kFarH + 1], u - (float)i, v - (float)j) * .125f;
}
float Mundo::terrain(float x, float z) const {
  x = clampf(x, 0, kWorldW - .01f), z = clampf(z, 0, kWorldD - .01f);
  const Page* P = pageAt(x, z);
  // Justo en el borde, el punto es del vecino, que quiza no esta: la ultima fila de esta pagina es la misma
  if (!P && !(P = pageAt(x - .05f, z)) && !(P = pageAt(x, z - .05f)) && !(P = pageAt(x - .05f, z - .05f))) return farTerrain(x, z);
  return terrainIn(*P, x, z);
}
float Mundo::terrainIn(const Page& q, float x, float z) const {
  const Page* P = &q;
  const float u = clampf((x - P->X) * (1 / kHc), 0, 51.999f), v = clampf((z - P->Z) * (1 / kHc), 0, 51.999f);
  const int i = (int)u, j = (int)v;
  const int16_t* h = P->height + j * kSecH + i;
  return P->Y + tilt(h[0], h[1], h[kSecH], h[kSecH + 1], u - (float)i, v - (float)j) * kHeightUnit;
}
float Mundo::raw(int i, int j) const {
  i = i < 0 ? 0 : i > kBigX * 52 ? kBigX * 52 : i, j = j < 0 ? 0 : j > kBigZ * 52 ? kBigZ * 52 : j;
  const int si = std::min(kBigX - 1, i / 52), sj = std::min(kBigZ - 1, j / 52);
  if (const Page* P = page(sj * kBigX + si)) return P->Y + (float)P->height[(j - sj * 52) * kSecH + i - si * 52] * kHeightUnit;
  // En el borde de lo cargado, la ultima fila es la primera del vecino que si esta
  if (i % 52 == 0 && si > 0 && i / 52 == si) if (const Page* P = page(sj * kBigX + si - 1)) return P->Y + (float)P->height[(j - sj * 52) * kSecH + 52] * kHeightUnit;
  if (j % 52 == 0 && sj > 0 && j / 52 == sj) if (const Page* P = page((sj - 1) * kBigX + si)) return P->Y + (float)P->height[52 * kSecH + i - si * 52] * kHeightUnit;
  return farTerrain((float)i * kHc, (float)j * kHc);
}
bool Mundo::onDeck(const Deck& d, float x, float z, float& t, float& side) {
  const float dx = d.x1 - d.x0, dz = d.z1 - d.z0, l2 = dx * dx + dz * dz, a = x - d.x0, b = z - d.z0;
  t = (a * dx + b * dz) / l2;
  side = (a * dz - b * dx) / sqrtf(l2);
  return t > -.02f && t < 1.02f && fabsf(side) <= d.half;
}
float Mundo::ground(float x, float z, float y, int* on) const {
  const uint8_t g = cell(x, z);
  float best = terrain(x, z) + (raised(g) || g == G_BUILDING ? kCurb : 0);
  if (on) *on = -1;
  decksNear(x, z, [&](int id, const Deck& d) {
    float t, side;
    if (!onDeck(d, x, z, t, side)) return;
    const float h = mix(d.y0, d.y1, clampf(t, 0, 1));
    if (y + 1.f >= h && h > best) { best = h; if (on) *on = id; }
  });
  if (float h; suelaMetro(x, z, y, h) && h > best) { best = h; if (on) *on = -1; }   // andenes y escaleras de la Linea 1
  if (float h; movil && movil->suela(x, z, y, h) && h > best) { best = h; if (on) *on = -1; }   // y el piso de un tren
  return best;
}
V3 Mundo::normal(float x, float z) const { return norm({terrain(x - 2, z) - terrain(x + 2, z), 4, terrain(x, z - 2) - terrain(x, z + 2)}); }

// ---- Choques --------------------------------------------------------------------------------------------------------------
static bool pushBox(V3& p, float r, float x0, float z0, float x1, float z1, V3* n, float* dep) {
  const float cx = clampf(p.x, x0, x1), cz = clampf(p.z, z0, z1), dx = p.x - cx, dz = p.z - cz, d2 = dx * dx + dz * dz;
  if (d2 >= r * r) return false;
  V3 m{0, 0, 0};
  float k;
  if (d2 > 1e-8f) {
    const float d = sqrtf(d2);
    m = {dx / d, 0, dz / d}, k = r - d;
    p.x = cx + m.x * r, p.z = cz + m.z * r;
  } else {  // dentro: por la cara mas cercana
    const float a = p.x - x0, b = x1 - p.x, c = p.z - z0, e = z1 - p.z;
    k = minF2(minF2(a, b), minF2(c, e));
    if (k == a) p.x = x0 - r, m.x = -1;
    else if (k == b) p.x = x1 + r, m.x = 1;
    else if (k == c) p.z = z0 - r, m.z = -1;
    else p.z = z1 + r, m.z = 1;
    k += r;
  }
  if (!dep || k > *dep) { if (n) *n = m; if (dep) *dep = k; }
  return true;
}
// Puentes: por arriba, el peto no deja caer; por abajo, los muros de una rampa cierran el paso
static bool lado(const Deck& d, V3& p, float r, V3* n, float* dep) {
  const float dx = d.x1 - d.x0, dz = d.z1 - d.z0, l = sqrtf(dx * dx + dz * dz), ux = dx / l, uz = dz / l, a = p.x - d.x0, b = p.z - d.z0;
  const float s = a * ux + b * uz, side = a * uz - b * ux, as = fabsf(side);   // positivo: a la izquierda
  if (s < -.05f || s > l + .05f || as > d.half + r) return false;
  const float y = mix(d.y0, d.y1, clampf(s / l, 0, 1)), sg = side < 0 ? -1.f : 1.f;
  float q;                                       // a que distancia del eje se queda
  if (p.y > y - 1.1f && p.y < y + 1.0f) {        // encima
    if (d.flags & (side > 0 ? 64 : 128)) return false;
    const float tope = d.half - .3f;
    if (as > d.half) q = p.y > y - .4f ? d.half + r : as;   // ya por fuera: que no atraviese el peto hacia dentro
    else if (as + r > tope) q = maxF2(0, tope - r);
    else return false;
    if (q == as) return false;
  } else if (d.kind == DK_RAMPA && p.y < y - 1.0f) q = d.half + r;
  else return false;
  const float m = (q - as) * sg;                 // lo que se mueve hacia la izquierda
  p.x += uz * m, p.z -= ux * m;
  const float k = fabsf(m);
  if (!dep || k > *dep) { if (n) *n = {uz * (m < 0 ? -1.f : 1.f), 0, -ux * (m < 0 ? -1.f : 1.f)}; if (dep) *dep = k; }
  return true;
}
template <class F> bool Mundo::cerca(float x0, float z0, float x1, float z1, F f) const {
  // Cada pagina tiene en sus casillas todo lo que las toca, tambien lo que asoma desde el sector de al lado: no hace falta mirar fuera
  for (int sj = (int)(maxF2(z0, 0) / kBigSize); sj <= (int)(z1 / kBigSize) && sj < kBigZ; ++sj)
    for (int si = (int)(maxF2(x0, 0) / kBigSize); si <= (int)(x1 / kBigSize) && si < kBigX; ++si) {
      const int k = pageOf_[sj * kBigX + si];
      if (k < 0) continue;
      const Page& P = page_[k];
      const int i0 = std::max(0, (int)floorf((x0 - P.X) / kGrupo)), i1 = std::min(kGrupos - 1, (int)floorf((x1 - P.X) / kGrupo)), j0 = std::max(0, (int)floorf((z0 - P.Z) / kGrupo)), j1 = std::min(kGrupos - 1, (int)floorf((z1 - P.Z) / kGrupo));
      for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i)
          for (int q = P.binOf[j * kGrupos + i]; q < P.binOf[j * kGrupos + i + 1]; ++q) if (f(casaId(k, P.bin[q]), P.casa[P.bin[q]], P)) return true;
    }
  return false;
}
// Descarte rapido sin senos: distancia al centro contra el radio que envuelve la planta
static bool lejos(const PCasa& q, const Page& P, float x, float z, float r) {
  const float u = q.floors & 128 ? .5f : .125f, w = (float)q.w * u, d = (float)q.d * u, dx = P.X + (float)q.x * (1 / 64.f) - x, dz = P.Z + (float)q.z * (1 / 64.f) - z, R = r + w + d;
  return dx * dx + dz * dz > (w * w + d * d) + r * (r + 2 * (w + d)) && dx * dx + dz * dz > R * R * .5f;
}
float Mundo::tejado(float x, float z, float r) const {
  float y = ground(x, z, 1e4f);
  cerca(x - r, z - r, x + r, z + r, [&](int id, const PCasa& q, const Page& P) {
    if (lejos(q, P, x, z, r)) return false;
    const Building b = casa(id);
    const V3 a = b.local({x, 0, z});
    Box c[kMaxBoxes];
    const int n = layout(b, c);
    for (int i = 0; i < n; ++i) if (c[i].y1 > y && a.x > c[i].x0 - r && a.x < c[i].x1 + r && a.z > c[i].z0 - r && a.z < c[i].z1 + r) y = c[i].y1;
    return false;
  });
  return y;
}
bool Mundo::collide(V3& p, float r, float h, V3* n, float* dep) const {
  bool hit = false;
  const float lo = p.y + .45f, hi = p.y + h;
  decksNear(p.x, p.z, [&](int, const Deck& d) {   // las columnas del viaducto, y los petos y muros de puentes y rampas
    if (d.kind != DK_RAS && !(d.kind <= DK_UNA && entreAndenes(p.x, p.z))) hit |= lado(d, p, r, n, dep);   // tambien los del viaducto: se anda por las vias
    if (!(d.flags & 1)) return;
    const V3 q = pilar(d);
    if (fabsf(p.x - q.x) < 5 && fabsf(p.z - q.z) < 5 && p.y < q.y - 2) {
      if (d.kind == DK_CAJON) {                  // pilar doble, a lo largo de la via
        const float l = sqrtf((d.x1 - d.x0) * (d.x1 - d.x0) + (d.z1 - d.z0) * (d.z1 - d.z0)), ux = (d.x1 - d.x0) / l * kPilarDoble, uz = (d.z1 - d.z0) / l * kPilarDoble;
        for (float s : {1.f, -1.f}) hit |= pushBox(p, r + 1.1f, q.x + ux * s, q.z + uz * s, q.x + ux * s, q.z + uz * s, n, dep);
      } else hit |= pushBox(p, r + (d.kind == DK_UNA ? .7f : .95f), q.x, q.z, q.x, q.z, n, dep);
    }
  });
  {  // la roca y el limite del distrito cierran el paso
    const int i0 = (int)floorf((p.x - r) / kCell), i1 = (int)floorf((p.x + r) / kCell), j0 = (int)floorf((p.z - r) / kCell), j1 = (int)floorf((p.z + r) / kCell);
    for (int j = j0; j <= j1; ++j)
      for (int i = i0; i <= i1; ++i)
        if (const uint8_t g = cell(((float)i + .5f) * kCell, ((float)j + .5f) * kCell); g == G_ROCK || g == G_LIMIT) hit |= pushBox(p, r, (float)i * kCell, (float)j * kCell, (float)(i + 1) * kCell, (float)(j + 1) * kCell, n, dep);
  }
  int seen[24], ns = 0;                          // una casa puede estar en varias casillas
  cerca(p.x - r, p.z - r, p.x + r, p.z + r, [&](int id, const PCasa& q, const Page& P) {
    if (lejos(q, P, p.x, p.z, r)) return false;
    for (int k = 0; k < ns; ++k) if (seen[k] == id) return false;
    if (ns < 24) seen[ns++] = id;
    const Building b = casa(id);
    if (b.style == Style::Estacion) return false;   // aparte: se anda por encima y por debajo
    V3 a = b.local(p), m{0, 0, 0};
    if (fabsf(a.x) > b.w() / 2 + r || fabsf(a.z) > b.d() / 2 + r) return false;
    Box x[kMaxBoxes];
    const int nb = layout(b, x);
    bool touch = false;
    float d0 = dep ? *dep : 0;
    for (int i = 0; i < nb; ++i)
      if (x[i].y1 > lo && x[i].y0 < hi) touch |= pushBox(a, r, x[i].x0, x[i].z0, x[i].x1, x[i].z1, &m, &d0);
    if (!touch) return false;
    hit = true;
    const V3 w = b.world(a);
    p.x = w.x, p.z = w.z;
    if (!dep || d0 > *dep) { if (n) *n = b.turnOut(m); if (dep) *dep = d0; }
    return false;
  });
  hit |= chocaMetro(p, r, h, n, dep);
  if (movil) hit |= movil->choca(p, r, h, n, dep);
  p.x = clampf(p.x, 24 + r, kWorldW - 24 - r), p.z = clampf(p.z, 24 + r, kWorldD - 24 - r);
  return hit;
}
bool Mundo::algoCerca(V3 p, float r) const {
  const int i0 = (int)((p.x - r) / kCell), i1 = (int)((p.x + r) / kCell), j0 = (int)((p.z - r) / kCell), j1 = (int)((p.z + r) / kCell);
  for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i) {
      const uint8_t g = cell(((float)i + .5f) * kCell, ((float)j + .5f) * kCell);
      if (g == G_ROCK || g == G_LIMIT || g == G_BUILDING) return true;
    }
  bool hay = false;
  decksNear(p.x, p.z, [&](int, const Deck& d) { if (d.kind >= DK_CARRETERA) { float t, s; onDeck(d, p.x, p.z, t, s); hay |= t > -.3f && t < 1.3f && fabsf(s) < d.half + r + .2f; } if (d.flags & 1) { const V3 q = vi::pilar(d); hay |= fabsf(p.x - q.x) < r + 1.2f && fabsf(p.z - q.z) < r + 1.2f; } });
  return hay || estacionDe(p.x, p.z, r + 2) >= 0 || cerca(p.x - r, p.z - r, p.x + r, p.z + r, [&](int id, const PCasa& q, const Page& P) {
    if (lejos(q, P, p.x, p.z, r + .1f)) return false;
    const Building b = casa(id);
    const V3 a = b.local(p);
    return fabsf(a.x) < b.w() / 2 + r + .1f && fabsf(a.z) < b.d() / 2 + r + .1f;
  });
}
static bool slab(const Box& b, V3 o, V3 inv, float far, float& t, int& axis) {
  float t0 = 0, t1 = far;
  int ax = -1;
  const float lo[3] = {b.x0, b.y0, b.z0}, hi[3] = {b.x1, b.y1, b.z1}, p[3] = {o.x, o.y, o.z}, i[3] = {inv.x, inv.y, inv.z};
  for (int k = 0; k < 3; ++k) {
    float a = (lo[k] - p[k]) * i[k], c = (hi[k] - p[k]) * i[k];
    if (a > c) { const float s = a; a = c, c = s; }
    if (a > t0) t0 = a, ax = k;
    if (c < t1) t1 = c;
    if (t0 > t1) return false;
  }
  if (ax < 0) return false;  // el origen esta dentro: no estorba
  return t = t0, axis = ax, true;
}
bool Mundo::ray(V3 o, V3 d, float far, Hit* out) const {
  auto safe = [](float v) { return fabsf(v) < 1e-6f ? (v < 0 ? -1e6f : 1e6f) : 1 / v; };
  const V3 inv{safe(d.x), safe(d.y), safe(d.z)};
  const float h2 = 1 / maxF2(d.x * d.x + d.z * d.z, 1e-6f);
  float best = far;
  Hit h{far, {0, 1, 0}, -2};
  int i = (int)floorf(o.x / kGrupo), j = (int)floorf(o.z / kGrupo);
  const int si = d.x > 0 ? 1 : -1, sj = d.z > 0 ? 1 : -1;
  float tx = ((float)(i + (si > 0)) * kGrupo - o.x) * inv.x, tz = ((float)(j + (sj > 0)) * kGrupo - o.z) * inv.z;
  const float dx = kGrupo * fabsf(inv.x), dz = kGrupo * fabsf(inv.z);
  for (float t = 0; t < best;) {
    if (i < 0 || j < 0 || i >= kBigX * kGrupos || j >= kBigZ * kGrupos) break;
    if (const int k = pageOf_[j / kGrupos * kBigX + i / kGrupos]; k >= 0) {
      const Page& P = page_[k];
      const int c = j % kGrupos * kGrupos + i % kGrupos;
      for (int q = P.binOf[c]; q < P.binOf[c + 1]; ++q) {
        const PCasa& e = P.casa[P.bin[q]];
        const float u = e.floors & 128 ? .5f : .125f, w = (float)e.w * u, l = (float)e.d * u, R2 = w * w + l * l + 2, cx = P.X + (float)e.x * (1 / 64.f) - o.x, cz = P.Z + (float)e.z * (1 / 64.f) - o.z, along = cx * d.x + cz * d.z;
        if (cx * cx + cz * cz - along * along * h2 > R2 || (along < 0 && along * along > R2)) continue;
        const int id = casaId(k, P.bin[q]);
        const Building b = casa(id);
        const V3 a = b.local(o), v = b.turnIn(d), iv{safe(v.x), inv.y, safe(v.z)};
        Box x[kMaxBoxes];
        const int m = layout(b, x);
        for (int n = 0; n < m; ++n) {
          float s;
          int ax;
          if (!slab(x[n], a, iv, best, s, ax)) continue;
          best = s, h.building = id;
          h.n = b.turnOut(ax == 0 ? V3{v.x > 0 ? -1.f : 1.f, 0, 0} : ax == 1 ? V3{0, d.y > 0 ? -1.f : 1.f, 0} : V3{0, 0, v.z > 0 ? -1.f : 1.f});
          if (!out) return true;
        }
      }
    }
    if (tx < tz) t = tx, tx += dx, i += si;
    else t = tz, tz += dz, j += sj;
  }
  rayoMetro(o, d, best, h);
  if (movil) movil->rayo(o, d, best, h);
  if (!out && best < far) return true;
  // Suelo y viaducto
  const float step = 5;
  for (float t = step; t < best + step; t += step) {
    const float u = t < best ? t : best;
    const V3 p = o + d * u;
    bool in = p.y < ground(p.x, p.z, p.y + (d.y < 0 ? 0 : -1.f)) - .02f;
    if (!in && p.y > 0) {
      const V3 q = o + d * (u > step ? u - step : 0);
      decksNear(p.x, p.z, [&](int, const Deck& w) {
        float a, s;
        if (in || !onDeck(w, p.x, p.z, a, s)) return;
        const float y = mix(w.y0, w.y1, a);
        in = (q.y > y) != (p.y > y - 1) && fabsf(q.y - y) < step;
      });
    }
    if (in) {
      float a = u - step < 0 ? 0 : u - step, b = u;
      for (int k = 0; k < 6; ++k) {
        const float m = (a + b) / 2;
        const V3 w = o + d * m;
        (w.y < ground(w.x, w.z, w.y) ? b : a) = m;
      }
      if (b < best) best = b, h.building = -1, h.n = {0, 1, 0};
      break;
    }
    if (u == best) break;
  }
  if (out) *out = h, out->t = best;
  return best < far;
}
}  // namespace vi
