#include "mundo.h"
#include "game/platform.h"
#include "gp4/city.h"
namespace vi {
Mundo* mundo = nullptr;
template <class T> static T* bigNew(size_t n) { return (T*)bigAlloc(n * sizeof(T)); }

float floorHeight(Style s) {
  switch (s) {
    case Style::Slab: case Style::Corner: case Style::Walkup: case Style::Row: case Style::House: case Style::Bungalow: case Style::Motel: case Style::Deco: case Style::Stilt: return 3.2f;
    case Style::Warehouse: case Style::Factory: case Style::Tanks: case Style::Hangar: return 4.5f;
    case Style::Gas: return 4.4f;
    case Style::Garage: return 3.4f;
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
    case Style::Church: add(W * .16f, D * .22f, W * .84f, D, P, 7.5f), add(W * .36f, 0, W * .64f, D * .24f, P, 13.f); break;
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
    default: add(0, 0, W, D, P, H); break;
  }
  return n;
}

// ---- Datos -------------------------------------------------------------------------------------------------------
bool Sector::attach(const uint8_t* b, uint32_t size) {
  const WSec* t = (const WSec*)b;
  static const uint8_t E[6] = {1, 2, sizeof(GroundVtx), sizeof(GroundPart), 4, 1};
  if (size < 48) return false;
  for (int i = 0; i < 6; ++i) if ((uint64_t)t[i].ofs + (uint64_t)t[i].n * E[i] > size) return false;
  if (t[0].n != kSecCells * kSecCells / 2 || t[1].n != kSecH * kSecH || t[4].n != 17) return false;
  height = (const int16_t*)(b + t[1].ofs), gv = (const GroundVtx*)(b + t[2].ofs), part = (const GroundPart*)(b + t[3].ofs), partOf = (const uint32_t*)(b + t[4].ofs), idx = b + t[5].ofs;
  cell = b + t[0].ofs;
  return true;
}
bool Mundo::prepare(const WHeader* h) {
  const uint8_t* base = (const uint8_t*)h;
  bld = (const Building*)(base + h->sec[WS_BLD].ofs), nbld = (int)h->sec[WS_BLD].n, bldOf = (const uint32_t*)(base + h->sec[WS_BLD_OF].ofs);
  deck = (const Deck*)(base + h->sec[WS_DECK].ofs), ndeck = (int)h->sec[WS_DECK].n;
  farh_ = (const int16_t*)(base + h->sec[WS_FARH].ofs), farm_ = base + h->sec[WS_FARM].ofs;
  if (h->sec[WS_FARH].n != (kFarN + 1) * (kFarN + 1) || h->sec[WS_FARM].n != kFarN * kFarN || h->sec[WS_BLD_OF].n != kSectors + 1) return false;
  if (!(boxOf_ = bigNew<uint32_t>((size_t)nbld + 1))) return false;
  Box t[kMaxBoxes];
  uint32_t n = 0;
  for (int i = 0; i < nbld; ++i) boxOf_[i] = n, n += (uint32_t)layout(bld[i], t);
  boxOf_[nbld] = n;
  if (!(box_ = bigNew<Box>(n))) return false;
  for (int i = 0; i < nbld; ++i) memcpy(box_ + boxOf_[i], t, (size_t)layout(bld[i], t) * sizeof(Box));
  auto fill = [&](int count, auto extent, uint32_t*& of, uint16_t*& list) {
    if (!(of = bigNew<uint32_t>(kBins * kBins + 1))) return false;
    for (int pass = 0; pass < 2; ++pass) {
      for (int i = 0; i < count; ++i) {
        float x0, z0, x1, z1;
        extent(i, x0, z0, x1, z1);
        for (int z = (int)maxF2(z0, 0) / kBin; z <= (int)z1 / kBin && z < kBins; ++z)
          for (int x = (int)maxF2(x0, 0) / kBin; x <= (int)x1 / kBin && x < kBins; ++x) {
            if (pass) list[of[z * kBins + x]++] = (uint16_t)i;
            else ++of[z * kBins + x + 1];
          }
      }
      if (pass) {                                // al repartir, cada principio ha quedado en el del siguiente: se devuelven a su sitio
        for (int k = kBins * kBins; k > 0; --k) of[k] = of[k - 1];
        of[0] = 0;
        break;
      }
      for (int k = 0; k < kBins * kBins; ++k) of[k + 1] += of[k];
      if (!(list = bigNew<uint16_t>(of[kBins * kBins] + 1u))) return false;
    }
    bytes += of[kBins * kBins] * 2 + kBins * kBins * 8;
    return true;
  };
  bytes = n * (uint32_t)sizeof(Box) + (uint32_t)nbld * 4;
  return fill(nbld, [&](int i, float& x0, float& z0, float& x1, float& z1) {
           const Building& b = bld[i];
           const float hx = (fabsf(b.c) * b.w() + fabsf(b.s) * b.d()) / 2, hz = (fabsf(b.s) * b.w() + fabsf(b.c) * b.d()) / 2;
           x0 = b.x - hx, x1 = b.x + hx, z0 = b.z - hz, z1 = b.z + hz;
         }, binOf_, bin_) &&
         fill(ndeck, [&](int i, float& x0, float& z0, float& x1, float& z1) {
           const Deck& d = deck[i];
           x0 = minF2(d.x0, d.x1) - d.half - 2, x1 = maxF2(d.x0, d.x1) + d.half + 2, z0 = minF2(d.z0, d.z1) - d.half - 2, z1 = maxF2(d.z0, d.z1) + d.half + 2;
         }, deckOf_, deckBin_);
}

// ---- Suelo ------------------------------------------------------------------------------------------------------------
static float tilt(float h00, float h10, float h01, float h11, float a, float b) {  // dos triangulos, con la diagonal que se dibuja
  return a + b <= 1 ? h00 + (h10 - h00) * a + (h01 - h00) * b : h11 + (h01 - h11) * (1 - a) + (h10 - h11) * (1 - b);
}
float Mundo::farTerrain(float x, float z) const {
  const float u = clampf(x / kFar, 0, kFarN - .001f), v = clampf(z / kFar, 0, kFarN - .001f);
  const int i = (int)u, j = (int)v;
  const int16_t* h = farh_ + j * (kFarN + 1) + i;
  return tilt(h[0], h[1], h[kFarN + 1], h[kFarN + 2], u - (float)i, v - (float)j) * kHeightUnit;
}
float Mundo::terrain(float x, float z) const {
  x = clampf(x, 0, kWorldW - .01f), z = clampf(z, 0, kWorldD - .01f);
  const int s = sectorId(x, z);
  const int16_t* H = sec_[s].height;
  if (!H || !sec_[s].cell) return farTerrain(x, z);
  const float u = (x - (float)(s % kBigX) * kBigSize) * (1 / kHc), v = (z - (float)(s / kBigX) * kBigSize) * (1 / kHc);
  const int i = (int)u, j = (int)v;
  const int16_t* h = H + j * kSecH + i;
  return tilt(h[0], h[1], h[kSecH], h[kSecH + 1], u - (float)i, v - (float)j) * kHeightUnit;
}
float Mundo::raw(int i, int j) const {
  i = i < 0 ? 0 : i > 416 ? 416 : i, j = j < 0 ? 0 : j > 416 ? 416 : j;
  int si = i / 52, sj = j / 52;
  if (si > 7) si = 7;
  if (sj > 7) sj = 7;
  const Sector& s = sec_[sj * kBigX + si];
  return s.cell ? (float)s.height[(j - sj * 52) * kSecH + i - si * 52] * kHeightUnit : farTerrain((float)i * kHc, (float)j * kHc);
}
bool Mundo::sunk(int i, int j) const {
  if (i < 0 || j < 0 || i > 416 || j > 416) return false;
  const int si = i / 52 > 7 ? 7 : i / 52, sj = j / 52 > 7 ? 7 : j / 52;
  const Sector& s = sec_[sj * kBigX + si];
  return s.cell && (s.height[(j - sj * 52) * kSecH + i - si * 52] & 1);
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
  int n;
  if (on) *on = -1;
  const uint16_t* l = decks(x, z, n);
  for (int i = 0; i < n; ++i) {
    const Deck& d = deck[l[i]];
    float t, side;
    if (!onDeck(d, x, z, t, side)) continue;
    const float h = mix(d.y0, d.y1, clampf(t, 0, 1));
    if (d.kind == 1) {
      if (y < h + 5) { if (on) *on = l[i]; return h; }
    } else if (y + 1.f >= h && h > best) best = h, on ? (void)(*on = l[i]) : (void)0;
  }
  return best;
}
V3 Mundo::normal(float x, float z) const { return norm({terrain(x - 2, z) - terrain(x + 2, z), 4, terrain(x, z - 2) - terrain(x, z + 2)}); }

bool Mundo::treeAt(int i, int j, Tree& t) const {
  const uint32_t h = hash((uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u, 7);
  const float x = ((float)i + .15f + .7f * (float)(h & 255) / 255) * kTreeCell, z = ((float)j + .15f + .7f * (float)(h >> 8 & 255) / 255) * kTreeCell;
  const uint8_t g = cell(x, z);
  if (g != G_FOREST && !(g == G_MARSH && (h >> 24 & 7) < 2) && !(g == G_WILD && (h >> 24 & 31) < 2)) return false;
  if (g == G_FOREST && (h >> 24 & 7) == 0) return false;
  // A la orilla de una carretera no crece nada
  if (const uint8_t a = cell(x + 2.4f, z), b = cell(x - 2.4f, z), c = cell(x, z + 2.4f), d = cell(x, z - 2.4f); a == G_RURAL || b == G_RURAL || c == G_RURAL || d == G_RURAL || a == G_ROAD || b == G_ROAD || c == G_ROAD || d == G_ROAD) return false;
  t.x = x, t.z = z, t.y = terrain(x, z), t.yaw = (float)(h >> 16 & 255) * (2 * PI / 256), t.scale = .75f + .55f * (float)(h >> 11 & 63) / 63;
  const int k = (int)(h >> 27);
  t.kind = (uint8_t)(g == G_MARSH ? (k < 16 ? PropKind::Tree2 : PropKind::Bush) : t.y > 46 ? PropKind::Pine : k < 9 ? PropKind::Pine : k < 18 ? PropKind::Tree : k < 25 ? PropKind::Tree2 : k < 28 ? PropKind::Bush : PropKind::Palm1);
  return true;
}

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
bool Mundo::collide(V3& p, float r, float h, V3* n, float* dep) const {
  bool hit = false;
  const float lo = p.y + .45f, hi = p.y + h;
  bool on = false;
  int nd;
  const uint16_t* dl = decks(p.x, p.z, nd);
  for (int i = 0; i < nd; ++i) {
    const Deck& d = deck[dl[i]];
    float t, side;
    const bool in = onDeck(d, p.x, p.z, t, side);
    if (t < -.05f || t > 1.05f) { if (!(d.flags & 1)) continue; }
    const float y = mix(d.y0, d.y1, clampf(t, 0, 1)), g = terrain(p.x, p.z);
    if (in && fabsf(p.y - y) < 1.6f) {
      on = true;
      const bool open = d.kind != 1 && (d.flags & (side > 0 ? 2 : 4));
      const float m = d.half - r - .30f;
      if (!open && (d.kind == 1 || y - g > .06f) && fabsf(side) > m) {
        const float k = (side > 0 ? m : -m) - side, dx = d.x1 - d.x0, dz = d.z1 - d.z0, l = 1 / sqrtf(dx * dx + dz * dz);
        const V3 w{dz * l, 0, -dx * l};
        p = p + w * k, hit = true;
        if (!dep || fabsf(k) > *dep) { if (n) *n = w * (side > 0 ? -1.f : 1.f); if (dep) *dep = fabsf(k); }
      }
    } else if (d.kind != 1 && p.y < y - 1.2f) {
      if (t > -.02f && t < 1.02f && y - g < 2.9f && y - g > .3f) {  // bajo la rampa no se cabe
        if (fabsf(side) < d.half + r) {
          const float k = (side > 0 ? d.half + r : -d.half - r) - side, dx = d.x1 - d.x0, dz = d.z1 - d.z0, l = 1 / sqrtf(dx * dx + dz * dz);
          const V3 w{dz * l, 0, -dx * l};
          p = p + w * k, hit = true;
          if (n) *n = w * (side > 0 ? 1.f : -1.f);
        }
      } else if (d.flags & 1) hit |= pushBox(p, r + .75f, d.x0, d.z0, d.x0, d.z0, n, dep);
    }
  }
  if (!on) {  // la roca cierra el paso; el agua, no: uno se moja
    const int i0 = (int)floorf((p.x - r) / kCell), i1 = (int)floorf((p.x + r) / kCell), j0 = (int)floorf((p.z - r) / kCell), j1 = (int)floorf((p.z + r) / kCell);
    for (int j = j0; j <= j1; ++j)
      for (int i = i0; i <= i1; ++i)
        if (cell(((float)i + .5f) * kCell, ((float)j + .5f) * kCell) == G_ROCK) hit |= pushBox(p, r, (float)i * kCell, (float)j * kCell, (float)(i + 1) * kCell, (float)(j + 1) * kCell, n, dep);
  }
  const int bi = (int)p.x / kBin, bj = (int)p.z / kBin;
  const float fx = p.x - (float)(bi * kBin), fz = p.z - (float)(bj * kBin);
  for (int dj = fz < r ? -1 : 0; dj <= (fz > kBin - r ? 1 : 0); ++dj)
    for (int di = fx < r ? -1 : 0; di <= (fx > kBin - r ? 1 : 0); ++di) {
      int k;
      const uint16_t* l = bin(bi + di, bj + dj, k);
      for (int q = 0; q < k; ++q) {
        const Building& b = bld[l[q]];
        V3 a = b.local(p), m{0, 0, 0};
        if (fabsf(a.x) > b.w() / 2 + r || fabsf(a.z) > b.d() / 2 + r) continue;
        int nb;
        const Box* x = boxes(l[q], nb);
        bool touch = false;
        float d0 = dep ? *dep : 0;
        for (int i = 0; i < nb; ++i)
          if (x[i].y1 > lo && x[i].y0 < hi) touch |= pushBox(a, r, x[i].x0, x[i].z0, x[i].x1, x[i].z1, &m, &d0);
        if (!touch) continue;
        hit = true;
        const V3 w = b.world(a);
        p.x = w.x, p.z = w.z;
        if (!dep || d0 > *dep) { if (n) *n = b.turnOut(m); if (dep) *dep = d0; }
      }
    }
  p.x = clampf(p.x, 24 + r, kWorldW - 8 - r), p.z = clampf(p.z, 24 + r, kWorldD - 8 - r);
  return hit;
}
bool Mundo::algoCerca(V3 p, float r) const {
  if (p.x - r < 40 || p.z - r < 40 || p.x + r > kWorldW - 24 || p.z + r > kWorldD - 24) return true;   // el borde del mundo tambien empuja
  const int i0 = (int)((p.x - r) / kCell), i1 = (int)((p.x + r) / kCell), j0 = (int)((p.z - r) / kCell), j1 = (int)((p.z + r) / kCell);
  for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i) {
      const uint8_t g = cell(((float)i + .5f) * kCell, ((float)j + .5f) * kCell);
      if (g == G_ROCK || g == G_FOREST || g == G_WILD || g == G_MARSH || g == G_BUILDING) return true;
    }
  const int a0 = (int)(p.x - r) / kBin, a1 = (int)(p.x + r) / kBin, b0 = (int)(p.z - r) / kBin, b1 = (int)(p.z + r) / kBin;
  for (int j = b0; j <= b1; ++j)
    for (int i = a0; i <= a1; ++i) {
      int n;
      pick(deckOf_, deckBin_, i, j, n);
      if (n) return true;                        // autopistas, rampas y tuneles: siempre se mira de verdad
      const uint16_t* l = bin(i, j, n);
      for (int q = 0; q < n; ++q) {
        const Building& b = bld[l[q]];
        const V3 a = b.local(p);
        if (fabsf(a.x) < b.w() / 2 + r + .1f && fabsf(a.z) < b.d() / 2 + r + .1f) return true;
      }
    }
  return false;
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
  int i = (int)floorf(o.x / kBin), j = (int)floorf(o.z / kBin);
  const int si = d.x > 0 ? 1 : -1, sj = d.z > 0 ? 1 : -1;
  float tx = ((float)(i + (si > 0)) * kBin - o.x) * inv.x, tz = ((float)(j + (sj > 0)) * kBin - o.z) * inv.z;
  const float dx = kBin * fabsf(inv.x), dz = kBin * fabsf(inv.z);
  for (float t = 0; t < best;) {
    int n;
    const uint16_t* l = bin(i, j, n);
    for (int q = 0; q < n; ++q) {
      const Building& b = bld[l[q]];
      const float cx = b.x - o.x, cz = b.z - o.z, along = cx * d.x + cz * d.z, R = b.radius();
      if (cx * cx + cz * cz - along * along * h2 > R * R || along < -R) continue;
      const V3 a = b.local(o), e = b.turnIn(d), iv{safe(e.x), inv.y, safe(e.z)};
      int m;
      const Box* x = boxes(l[q], m);
      for (int k = 0; k < m; ++k) {
        float u;
        int ax;
        if (!slab(x[k], a, iv, best, u, ax)) continue;
        best = u, h.building = l[q];
        h.n = b.turnOut(ax == 0 ? V3{e.x > 0 ? -1.f : 1.f, 0, 0} : ax == 1 ? V3{0, d.y > 0 ? -1.f : 1.f, 0} : V3{0, 0, e.z > 0 ? -1.f : 1.f});
        if (!out) return true;
      }
    }
    if (tx < tz) t = tx, tx += dx, i += si;
    else t = tz, tz += dz, j += sj;
    if ((unsigned)i >= kBins || (unsigned)j >= kBins) break;
  }
  // Suelo y tableros
  const float step = 5;
  for (float t = step; t < best + step; t += step) {
    const float u = t < best ? t : best;
    const V3 p = o + d * u;
    const float top = p.y + (d.y < 0 ? 0 : -1.f), g = ground(p.x, p.z, top);
    bool in = p.y < g - .02f;
    if (!in) {
      int nd;
      const uint16_t* l = decks(p.x, p.z, nd);
      const V3 q = o + d * (u > step ? u - step : 0);
      for (int k = 0; k < nd && !in; ++k) {
        float a, s;
        const Deck& w = deck[l[k]];
        if (w.kind == 1 || !onDeck(w, p.x, p.z, a, s)) continue;
        const float y = mix(w.y0, w.y1, a);
        in = (q.y > y) != (p.y > y - 1) && fabsf(q.y - y) < step;
      }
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
