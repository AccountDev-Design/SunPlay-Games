#include "city.h"
namespace nr {
City* city = nullptr;
const char* const kDistrictName[(int)District::Count] = {"Neo Central", "Crystal Heights", "Red District", "Industrial-09", "Black Mountains", "Corporate Zone"};
const char* const kRoomName[8] = {"", "Tienda", "Armería", "Garaje", "Almacén", "Vestíbulo", "Clínica", "Bar"};

// ---- Planta de cada estilo --------------------------------------------------------------------
static float floorHeight(Style s) {
  switch (s) {
    case Style::Slab: case Style::Corner: case Style::Capsule: case Style::Tenement: case Style::Row: case Style::House: return 3.2f;
    case Style::Warehouse: case Style::Factory: case Style::Tanks: case Style::Garage: return 4.5f;
    default: return 3.8f;
  }
}
float buildingHeight(const Building& b) { return b.floors * floorHeight(b.style); }
int layout(const Building& b, Box o[kMaxBoxes]) {
  int n = 0;
  // u: a lo ancho de la fachada; v: hacia el fondo, desde la fachada
  const float W = b.w(), D = b.d(), H = buildingHeight(b), y = b.y;
  constexpr float P = -11;  // zocalo: en ladera, el lado bajo queda muy por debajo de la entrada
  auto add = [&](float u0, float v0, float u1, float v1, float h0, float h1) {
    if (n == kMaxBoxes || u1 - u0 < .1f || v1 - v0 < .1f || h1 - h0 < .1f) return;
    Box q{u0 - W / 2, D / 2 - v1, u1 - W / 2, D / 2 - v0, 0, 0};
    q.y0 = y + h0, q.y1 = y + h1;
    o[n++] = q;
  };
  Rng r(b.seed);
  const float a = r.f(), c = r.f(), e = r.f();
  auto cells = [](float v) { return floorf(v / 2 + .5f) * 2; };
  if (b.room) {  // planta baja hueca: paredes con puerta, mostrador y el resto del edificio encima
    const float t = .5f, h = b.room == ROOM_WAREHOUSE ? H - .6f : b.room == ROOM_GARAGE ? 4.2f : 4.f, m = W / 2, dw = b.room == ROOM_WAREHOUSE || b.room == ROOM_GARAGE ? 3.2f : 1.7f;
    add(0, 0, W, D, h, H);
    if (b.room == ROOM_GARAGE) {  // abierto por delante y por detras
      add(0, 0, t, D, -1, h), add(W - t, 0, W, D, -1, h);
      for (int i = 1; i <= 2; ++i)
        for (int j = 1; j <= 2; ++j) add(W * i / 3 - .4f, D * j / 3 - .4f, W * i / 3 + .4f, D * j / 3 + .4f, -1, h);
      add(m - .6f, 0, m + .6f, t, -1, h);
      return n;
    }
    add(0, 0, m - dw, t, -1, h), add(m + dw, 0, W, t, -1, h);
    add(0, t, t, D, -1, h), add(W - t, t, W, D, -1, h);
    if (b.room == ROOM_WAREHOUSE) {
      add(0, D - t, m - dw, D, -1, h), add(m + dw, D - t, W, D, -1, h);
      for (int i = 0; i < 5; ++i) {
        const float u = 3 + hash01(b.seed, (uint32_t)i) * (W - 9), v = 4 + hash01(b.seed, (uint32_t)i + 9) * (D - 11), z = 1.3f + (float)(hash(b.seed, (uint32_t)i + 20) % 3) * .7f;
        if (fabsf(u + 1.3f - m) > 3.2f) add(u, v, u + 2.6f, v + 2.4f, -1, z);
      }
      return n;
    }
    add(t, D - t, W - t, D, -1, h);
    if (W > 8) add(W * .62f, D * .55f, W * .62f + .9f, D - 1.6f, -1, 1.1f);           // mostrador
    if (D > 9) add(1.2f, 3.5f, 2.2f, D * .72f, -1, 1.9f), add(3.9f, 3.5f, 4.7f, D * .6f, -1, 1.6f);  // estanterias
    return n;
  }
  switch (b.style) {
    case Style::Setback: {
      const float s1 = cells(2 + a * 2), s2 = cells(s1 + 2 + c * 2), h1 = H * (.35f + .15f * e), h2 = H * (.72f + .1f * a);
      add(0, 0, W, D, P, h1), add(s1, s1, W - s1, D - s1, h1, h2), add(s2, s2, W - s2, D - s2, h2, H);
      break;
    }
    case Style::Twin: {
      const float w = cells(W * .36f), ph = 8 + 4 * a, hb = H * (.45f + .3f * c);
      add(0, 0, W, D, P, ph), add(1, 1, 1 + w, D - 1, ph, H), add(W - 1 - w, 2, W - 1, D - 2, ph, H * (.78f + .2f * e));
      add(1 + w, D * .35f, W - 1 - w, D * .65f, hb, hb + 7);
      break;
    }
    case Style::Ziggurat:
      for (int i = 0; i < 5; ++i) { const float s = i * minF2(W, D) * .085f; add(s, s, W - s, D - s, i ? H * i * i * .04f + H * i * .04f : P, H * (i + 1) * (i + 1) * .04f + (i < 4 ? H * (i + 1) * .04f : 0)); }
      break;
    case Style::Octagon: {
      const float k = minF2(W, D) * .24f;
      add(k, 0, W - k, D, P, H), add(0, k, W, D - k, P, H * (.86f + .12f * a));
      break;
    }
    case Style::Fins: add(0, 0, W, D, P, 6), add(2, 2, W - 2, D - 2, 6, H), add(W * .3f, D * .3f, W * .7f, D * .7f, H, H + 6 + 6 * a); break;
    case Style::Cross: add(W * .3f, 0, W * .7f, D, P, H), add(0, D * .3f, W, D * .7f, P, H * (.7f + .25f * a)), add(0, 0, W, D, P, 5); break;
    case Style::Arcology: {  // marco gigantesco con hueco
      const float t = cells(W * .26f), hh = H * (.30f + .1f * a);
      add(0, 0, W, D, P, hh), add(0, 0, t, D, hh, H), add(W - t, 0, W, D, hh, H), add(t, D * .2f, W - t, D * .8f, H * .82f, H);
      break;
    }
    case Style::Slab: add(0, 2, W, D - 2, P, H), add(W * .4f, 0, W * .6f, D, P, H + 3), add(2, 0, W * .4f, 2, P, 4); break;
    case Style::Corner: add(0, 0, W, cells(D * .45f), P, H), add(0, cells(D * .45f), cells(W * .45f), D, P, H * (.8f + .19f * a)); break;
    case Style::Capsule: add(W * .25f, D * .25f, W * .75f, D * .75f, P, H + 4), add(0, 0, W * .55f, D * .6f, 3, H * .9f), add(W * .45f, D * .4f, W, D, 5, H * (.75f + .2f * a)); break;
    case Style::Tenement: add(0, 0, W, D, P, H), add(W * .15f, D * .2f, W * .45f, D * .6f, H, H + 3.2f), add(W * .6f, D * .5f, W * .9f, D * .85f, H, H + 2.6f + 2 * a); break;
    case Style::Row: {
      const int k = W > 14 ? 3 : 2;
      for (int i = 0; i < k; ++i) add(W * i / k + (i ? .05f : 0), hash01(b.seed, (uint32_t)i) * 1.6f, W * (i + 1) / k, D, P, H + hash01(b.seed, (uint32_t)i + 5) * 2.4f - 1);
      break;
    }
    case Style::House: add(0, 1, W, D, P, H), add(W * (a < .5f ? 0 : .6f), 0, W * (a < .5f ? .4f : 1), 1, P, 3); break;
    case Style::Villa: add(2, 4, W - 2, D, P, 3.8f), add(a < .5f ? 0 : W * .3f, 0, a < .5f ? W * .7f : W, D * .72f, 3.8f, H), add(a < .5f ? W * .78f : W * .06f, D * .3f, a < .5f ? W * .94f : W * .22f, D * .6f, 3.8f, H + 1.5f); break;
    case Style::Court: add(0, 0, W * .3f, D, P, H), add(W * .7f, 0, W, D, P, H), add(W * .3f, D * .62f, W * .7f, D, P, H + 2); break;
    case Style::Classic: add(0, 3, W, D, P, H), add(W * .3f, 0, W * .7f, 3, H - 1.2f, H + .6f), add(W * .38f, D * .4f, W * .62f, D * .7f, H, H + 4); break;
    case Style::Mall: add(0, 0, W, D, P, H), add(W * .35f, 0, W * .65f, D * .5f, H, H + 6), add(W * .08f, D * .55f, W * .3f, D * .9f, H, H + 3); break;
    case Style::Shops: add(0, 0, W, D, P, H), add(W * .1f, D * .5f, W * .35f, D * .9f, H, H + 2.5f); break;
    case Style::Hotel: add(0, 0, W, D, P, 7.6f), add(2, 3, W - 2, D - 2, 7.6f, H), add(W - 5, 0, W - 2, 3, 0, H + 5); break;
    case Style::Hospital: add(0, 0, W, D * .5f, P, H * .6f), add(W * .32f, D * .2f, W * .68f, D, P, H), add(0, D * .72f, W, D, P, H * .45f); break;
    case Style::Civic: add(0, 4, W, D, P, H), add(W * .12f, 1, W * .88f, 4, H - 2, H), add(W * .35f, D * .35f, W * .65f, D * .75f, H, H + 8); break;
    case Style::Warehouse: add(0, 0, W, D, P, H); break;
    case Style::Factory: add(0, 0, W * .62f, D, P, H), add(W * .62f, D * .35f, W, D, P, H * .6f), add(W * .7f, D * .05f, W * .8f, D * .05f + W * .1f, P, H * 2.3f), add(W * .86f, D * .05f, W * .96f, D * .05f + W * .1f, P, H * (1.8f + .4f * a)); break;
    case Style::Tanks: {
      const float t = minF2(W, D) * .42f;
      add(1, 1, 1 + t, 1 + t, P, H), add(W - 1 - t, 1, W - 1, 1 + t, P, H * (.7f + .3f * a)), add(1, D - 1 - t, 1 + t, D - 1, P, H * (.6f + .3f * c)), add(W - 1 - t, D - 1 - t, W - 1, D - 1, P, H * .4f);
      break;
    }
    case Style::Garage: add(0, 0, W, D, P, H), add(W * .8f, D * .8f, W, D, H, H + 4); break;
    case Style::Campus: add(0, 0, W, D * .4f, P, H * .55f), add(0, D * .4f, W * .42f, D, P, H), add(W * .58f, D * .55f, W, D, P, H * .75f), add(W * .42f, D * .4f, W * .58f, D * .8f, P, 5); break;
    case Style::DataCenter: add(0, 0, W, D, P, H), add(W * .1f, D * .1f, W * .9f, D * .3f, H, H + 3), add(W * .1f, D * .5f, W * .9f, D * .7f, H, H + 3); break;
    case Style::Observatory: add(W * .15f, D * .15f, W * .85f, D * .85f, P, H), add(W * .3f, D * .3f, W * .7f, D * .7f, H, H + W * .3f), add(W * .02f, D * .4f, W * .1f, D * .5f, P, H + 18); break;
    default: add(0, 0, W, D, P, H); break;
  }
  return n;
}

// ---- Carga --------------------------------------------------------------------------------------
const char* City::load(const char* path) {
  const int64_t n = host->size(false, path);
  if (n < (int64_t)sizeof(CityHeader) || n > (8 << 20)) return "falta ciudad.bin";
  uint8_t* b = (uint8_t*)host->big((size_t)n);
  if (!b) return "no hay memoria para la ciudad";
  for (uint32_t o = 0; o < (uint32_t)n; o += 65536) {
    const uint32_t k = (uint32_t)n - o < 65536 ? (uint32_t)n - o : 65536;
    if (!host->read(false, path, o, b + o, k)) return "no se puede leer ciudad.bin";
  }
  return attach(b, (size_t)n);
}
const char* City::attach(uint8_t* b, size_t n) {
  CityHeader h;
  memcpy(&h, b, sizeof h);
  if (h.magic != kCityMagic || h.version != kCityVersion || h.size != n) return "ciudad.bin no es de esta versión";
  if (crc32(b + sizeof h, n - sizeof h) != h.crc) return "ciudad.bin está dañado";
  static const uint32_t kSize[CS_COUNT] = {1, 2, sizeof(Building), sizeof(GroundVtx), 1, sizeof(GroundPart), 4, sizeof(Node), sizeof(Arm), sizeof(Edge), sizeof(Point), 1, sizeof(Deck), sizeof(Prop), 4, sizeof(Spot), 1, 1};
  for (int i = 0; i < CS_COUNT; ++i)
    if ((uint64_t)h.sec[i].ofs + (uint64_t)h.sec[i].n * kSize[i] > n) return "ciudad.bin está incompleto";
  auto at = [&](CitySection s) { return (void*)(b + h.sec[s].ofs); };
  auto count = [&](CitySection s) { return (int)h.sec[s].n; };
  cell_ = (uint8_t*)at(CS_CELL), height_ = (int16_t*)at(CS_HEIGHT), bld_ = (Building*)at(CS_BLD), nBld = count(CS_BLD);
  gv_ = (GroundVtx*)at(CS_GVTX), gi_ = (uint8_t*)at(CS_GIDX), part_ = (GroundPart*)at(CS_GPART), nPart = count(CS_GPART), partOf_ = (uint32_t*)at(CS_GPARTOF), dist_ = (uint8_t*)at(CS_DISTRICT);
  node_ = (Node*)at(CS_NODE), nNode = count(CS_NODE), arm_ = (Arm*)at(CS_ARM), edge_ = (Edge*)at(CS_EDGE), nEdge = count(CS_EDGE), pt_ = (Point*)at(CS_PT);
  next_ = (uint8_t*)at(CS_NEXT), deck_ = (Deck*)at(CS_DECK), nDeck = count(CS_DECK), prop_ = (Prop*)at(CS_PROP), nProp = count(CS_PROP), propOf_ = (uint32_t*)at(CS_PROPOF);
  spot_ = (Spot*)at(CS_SPOT), nSpot = count(CS_SPOT), text_ = (char*)at(CS_TEXT);
  bytes = (uint32_t)n;
  if (count(CS_CELL) != kGrid * kGrid / 2 || count(CS_DISTRICT) != 64 * 64 || count(CS_GPARTOF) != kNumSectors + 1 || count(CS_HEIGHT) != kHeightGrid * kHeightGrid || count(CS_NEXT) != nNode * nNode) return "ciudad.bin está incompleto";
  return prepare() ? nullptr : "no hay memoria para la ciudad";
}
bool City::prepare() {
  boxOf_ = bigNew<uint32_t>((size_t)nBld + 1);
  if (!boxOf_) return false;
  Box t[kMaxBoxes];
  uint32_t n = 0;
  for (int i = 0; i < nBld; ++i) boxOf_[i] = n, n += (uint32_t)layout(bld_[i], t);
  boxOf_[nBld] = n;
  if (!(box_ = bigNew<Box>(n))) return false;
  for (int i = 0; i < nBld; ++i) memcpy(box_ + boxOf_[i], t, (size_t)layout(bld_[i], t) * sizeof(Box));
  // Casillas de 32 m: todo lo que toca el rectangulo envolvente
  auto fill = [&](int count, auto extent, uint32_t*& of, uint16_t*& list) {
    if (!(of = bigNew<uint32_t>(kBins * kBins + 1))) return false;
    uint32_t* at = bigNew<uint32_t>(kBins * kBins);
    if (!at) return false;
    for (int pass = 0; pass < 2; ++pass) {
      for (int i = 0; i < count; ++i) {
        float x0, z0, x1, z1;
        extent(i, x0, z0, x1, z1);
        for (int z = (int)maxF2(z0, 0) / kBin; z <= (int)z1 / kBin && z < kBins; ++z)
          for (int x = (int)maxF2(x0, 0) / kBin; x <= (int)x1 / kBin && x < kBins; ++x) {
            if (pass) list[at[z * kBins + x]++] = (uint16_t)i;
            else ++of[z * kBins + x + 1];
          }
      }
      if (pass) break;
      for (int k = 0; k < kBins * kBins; ++k) of[k + 1] += of[k];
      memcpy(at, of, kBins * kBins * 4);
      if (!(list = bigNew<uint16_t>(of[kBins * kBins] + 1u))) return false;
    }
    bytes += of[kBins * kBins] * 2 + kBins * kBins * 4;
    return true;
  };
  if (!fill(nBld, [&](int i, float& x0, float& z0, float& x1, float& z1) {
        const Building& b = bld_[i];
        const float hx = (fabsf(b.c) * b.w() + fabsf(b.s) * b.d()) / 2, hz = (fabsf(b.s) * b.w() + fabsf(b.c) * b.d()) / 2;
        x0 = b.x - hx, x1 = b.x + hx, z0 = b.z - hz, z1 = b.z + hz;
      }, binOf_, bin_)) return false;
  if (!fill(nDeck, [&](int i, float& x0, float& z0, float& x1, float& z1) {
        const Deck& d = deck_[i];
        x0 = minF2(d.x0, d.x1) - d.half - 2, x1 = maxF2(d.x0, d.x1) + d.half + 2, z0 = minF2(d.z0, d.z1) - d.half - 2, z1 = maxF2(d.z0, d.z1) + d.half + 2;
      }, deckOf_, deckBin_)) return false;
  bytes += n * (uint32_t)sizeof(Box) + (uint32_t)nBld * 4;
  return true;
}

// ---- Suelo -----------------------------------------------------------------------------------------
float City::terrain(float x, float z) const {
  const float u = clampf(x * .125f, 0, 255.999f), v = clampf(z * .125f, 0, 255.999f);
  const int i = (int)u, j = (int)v;
  const float a = u - (float)i, b = v - (float)j;
  const int16_t* h = height_ + j * kHeightGrid + i;
  // Los dos triangulos de cada casilla, con la misma diagonal que se dibuja
  const float h00 = h[0], h10 = h[1], h01 = h[kHeightGrid], h11 = h[kHeightGrid + 1];
  const float y = a + b <= 1 ? h00 + (h10 - h00) * a + (h01 - h00) * b : h11 + (h01 - h11) * (1 - a) + (h10 - h11) * (1 - b);
  return y * kHeightUnit;
}
bool City::onDeck(const Deck& d, float x, float z, float& t, float& side) {
  const float dx = d.x1 - d.x0, dz = d.z1 - d.z0, l2 = dx * dx + dz * dz, a = x - d.x0, b = z - d.z0;
  t = (a * dx + b * dz) / l2;
  side = (a * dz - b * dx) / sqrtf(l2);
  return t > -.004f && t < 1.004f && fabsf(side) <= d.half;
}
float City::ground(float x, float z, float y) const {
  const uint8_t g = cell(x, z);
  float best = g == G_WATER ? -3.f : terrain(x, z) + (raised(g) || g == G_BUILDING ? kCurb : 0);
  int n;
  const uint16_t* l = decks(x, z, n);
  for (int i = 0; i < n; ++i) {
    const Deck& d = deck_[l[i]];
    float t, side;
    if (!onDeck(d, x, z, t, side)) continue;
    const float h = mix(d.y0, d.y1, clampf(t, 0, 1));
    if (d.kind == 1) { if (y < h + 5) return h; }
    else if (y + 1.f >= h && h > best) best = h;
  }
  return best;
}
V3 City::normal(float x, float z) const { return norm({terrain(x - 2, z) - terrain(x + 2, z), 4, terrain(x, z - 2) - terrain(x, z + 2)}); }

// ---- Choques -----------------------------------------------------------------------------------------
static bool push(V3& p, float r, float x0, float z0, float x1, float z1, V3* n) {
  const float cx = clampf(p.x, x0, x1), cz = clampf(p.z, z0, z1), dx = p.x - cx, dz = p.z - cz, d2 = dx * dx + dz * dz;
  if (d2 >= r * r) return false;
  V3 m{0, 0, 0};
  if (d2 > 1e-8f) {
    const float d = sqrtf(d2);
    m = {dx / d, 0, dz / d};
    p.x = cx + m.x * r, p.z = cz + m.z * r;
  } else {  // dentro: por la cara mas cercana
    const float a = p.x - x0, b = x1 - p.x, c = p.z - z0, e = z1 - p.z, k = minF2(minF2(a, b), minF2(c, e));
    if (k == a) p.x = x0 - r, m.x = -1;
    else if (k == b) p.x = x1 + r, m.x = 1;
    else if (k == c) p.z = z0 - r, m.z = -1;
    else p.z = z1 + r, m.z = 1;
  }
  if (n) *n = m;
  return true;
}
bool City::collide(V3& p, float r, float h, V3* n) const {
  bool hit = false;
  const float lo = p.y + .45f, hi = p.y + h;
  // Tableros: barandillas, paredes del tunel y pilares
  bool on = false;
  int nd;
  const uint16_t* dl = decks(p.x, p.z, nd);
  for (int i = 0; i < nd; ++i) {
    const Deck& d = deck_[dl[i]];
    float t, side;
    const bool in = onDeck(d, p.x, p.z, t, side);
    const float y = mix(d.y0, d.y1, clampf(t, 0, 1));
    if (in && fabsf(p.y - y) < 1.6f) {
      on = true;
      const float m = d.half - r - .35f;
      if ((d.kind == 1 || y - terrain(p.x, p.z) > .5f) && fabsf(side) > m) {  // en la rampa, a ras de suelo, se puede salir
        const float k = (side > 0 ? m : -m) - side, dx = d.x1 - d.x0, dz = d.z1 - d.z0, l = 1 / sqrtf(dx * dx + dz * dz);
        const V3 w{dz * l, 0, -dx * l};
        p = p + w * k, hit = true;
        if (n) *n = w * (side > 0 ? -1.f : 1.f);
      }
    } else if (d.kind == 0 && p.y < y - 1.2f) {
      if (t > -.02f && t < 1.02f && y - terrain(p.x, p.z) < 3.4f) {  // bajo la rampa no se cabe
        if (fabsf(side) < d.half + r) {
          const float k = (side > 0 ? d.half + r : -d.half - r) - side, dx = d.x1 - d.x0, dz = d.z1 - d.z0, l = 1 / sqrtf(dx * dx + dz * dz);
          const V3 w{dz * l, 0, -dx * l};
          p = p + w * k, hit = true;
          if (n) *n = w * (side > 0 ? 1.f : -1.f);
        }
      } else if (d.pillar) hit |= push(p, r + .9f, d.x0, d.z0, d.x0, d.z0, n);
    }
  }
  if (!on) {  // roca y agua cierran el paso
    const int i0 = (int)floorf((p.x - r) / kCell), i1 = (int)floorf((p.x + r) / kCell), j0 = (int)floorf((p.z - r) / kCell), j1 = (int)floorf((p.z + r) / kCell);
    for (int j = j0; j <= j1; ++j)
      for (int i = i0; i <= i1; ++i)
        if (const uint8_t g = cellAt(i, j); g == G_ROCK || g == G_WATER) hit |= push(p, r, (float)(i * kCell), (float)(j * kCell), (float)(i * kCell + kCell), (float)(j * kCell + kCell), n);
  }
  const int bi = (int)p.x / kBin, bj = (int)p.z / kBin;
  const float fx = p.x - (float)(bi * kBin), fz = p.z - (float)(bj * kBin);
  for (int dj = fz < r ? -1 : 0; dj <= (fz > kBin - r ? 1 : 0); ++dj)
    for (int di = fx < r ? -1 : 0; di <= (fx > kBin - r ? 1 : 0); ++di) {
      int k;
      const uint16_t* l = bin(bi + di, bj + dj, k);
      for (int q = 0; q < k; ++q) {
        const Building& b = bld_[l[q]];
        V3 a = b.local(p), m{0, 0, 0};
        if (fabsf(a.x) > b.w() / 2 + r || fabsf(a.z) > b.d() / 2 + r) continue;
        int nb;
        const Box* x = boxes(l[q], nb);
        bool touch = false;
        for (int i = 0; i < nb; ++i)
          if (x[i].y1 > lo && x[i].y0 < hi) touch |= push(a, r, x[i].x0, x[i].z0, x[i].x1, x[i].z1, &m);
        if (!touch) continue;
        hit = true;
        const V3 w = b.world(a);
        p.x = w.x, p.z = w.z;
        if (n) *n = b.turnOut(m);
      }
    }
  const V3 q = p;
  p.x = clampf(p.x, kEdge + r, kWorld - kEdge - r), p.z = clampf(p.z, kEdge + r, kWorld - kEdge - r);
  return hit || q.x != p.x || q.z != p.z;
}
bool City::blocked(float x, float z, float y, float r) const {
  V3 p{x, y, z};
  return collide(p, r, 1.7f);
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
  if (ax < 0) return false;  // el origen esta dentro: no estorba (camara o arma pegada a la pared)
  return t = t0, axis = ax, true;
}
bool City::ray(V3 o, V3 d, float far, Hit* out) const {
  auto safe = [](float v) { return fabsf(v) < 1e-6f ? (v < 0 ? -1e6f : 1e6f) : 1 / v; };
  const V3 inv{safe(d.x), safe(d.y), safe(d.z)};
  const float h2 = 1 / maxF2(d.x * d.x + d.z * d.z, 1e-6f);
  float best = far;
  Hit h{far, {0, 1, 0}, -2};
  // Casillas de 32 m en orden
  int i = (int)floorf(o.x / kBin), j = (int)floorf(o.z / kBin);
  const int si = d.x > 0 ? 1 : -1, sj = d.z > 0 ? 1 : -1;
  float tx = ((float)(i + (si > 0)) * kBin - o.x) * inv.x, tz = ((float)(j + (sj > 0)) * kBin - o.z) * inv.z;
  const float dx = kBin * fabsf(inv.x), dz = kBin * fabsf(inv.z);
  for (float t = 0; t < best;) {
    int n;
    const uint16_t* l = bin(i, j, n);
    for (int q = 0; q < n; ++q) {
      const Building& b = bld_[l[q]];
      // Descarte rapido: el rayo pasa lejos del centro
      const float cx = b.x - o.x, cz = b.z - o.z, along = cx * d.x + cz * d.z, R = b.radius();
      if (cx * cx + cz * cz - along * along * h2 > R * R || along < -R) continue;
      const V3 a = b.local(o), e = b.turnIn(d), iv{safe(e.x), inv.y, safe(e.z)};
      int m;
      const Box* x = boxes(l[q], m);
      for (int k = 0; k < m; ++k) {
        float u;
        int ax;
        if (slab(x[k], a, iv, best, u, ax)) {
          best = u;
          h.building = l[q];
          h.n = b.turnOut(ax == 0 ? V3{e.x > 0 ? -1.f : 1.f, 0, 0} : ax == 1 ? V3{0, d.y > 0 ? -1.f : 1.f, 0} : V3{0, 0, e.z > 0 ? -1.f : 1.f});
          if (!out) return true;
        }
      }
    }
    if (tx < tz) t = tx, tx += dx, i += si;
    else t = tz, tz += dz, j += sj;
    if ((unsigned)i >= kBins || (unsigned)j >= kBins) break;
  }
  // Suelo: en la ciudad es casi un plano; en la montana hace falta seguir el relieve
  const float step = 7;
  if (d.y < .25f || o.z < 560)
    for (float t = step; t < best + step; t += step) {
      const float u = t < best ? t : best;
      const V3 p = o + d * u;
      const float top = p.y + (d.y < 0 ? 0 : -1.f), g = ground(p.x, p.z, top);
      bool in = p.y < g - .02f;
      if (!in && deckOf_) {  // tableros: losa de 1 m vista por arriba o por abajo
        int nd;
        const uint16_t* l = decks(p.x, p.z, nd);
        const V3 q = o + d * (u > step ? u - step : 0);
        for (int k = 0; k < nd && !in; ++k) {
          float a, s;
          const Deck& w = deck_[l[k]];
          if (w.kind || !onDeck(w, p.x, p.z, a, s)) continue;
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

// ---- Calles --------------------------------------------------------------------------------------------
int City::nearestNode(float x, float z) const {
  int b = 0;
  float d = 1e18f;
  for (int i = 0; i < nNode; ++i) {
    const float a = node_[i].x - x, c = node_[i].z - z, e = a * a + c * c;
    if (e < d) d = e, b = i;
  }
  return b;
}
int City::nearestEdge(V3 p, float* s, float* dist) const {
  int best = -1;
  float bd = 1e18f, bs = 0;
  for (int i = 0; i < nEdge; ++i) {
    const Edge& e = edge_[i];
    const Node &a = node_[e.a], &b = node_[e.b];
    const float m = e.npt > 2 ? e.len * .3f : 1.f, bx0 = minF2(a.x, b.x) - m, bx1 = maxF2(a.x, b.x) + m, bz0 = minF2(a.z, b.z) - m, bz1 = maxF2(a.z, b.z) + m;
    const float cx = p.x - clampf(p.x, bx0, bx1), cz = p.z - clampf(p.z, bz0, bz1);
    if (cx * cx + cz * cz >= bd) continue;
    for (int k = 0; k + 1 < e.npt; ++k) {
      const Point &u = pt_[e.firstPt + k], &v = pt_[e.firstPt + k + 1];
      const float dx = v.x - u.x, dz = v.z - u.z, l2 = dx * dx + dz * dz, t = clampf(((p.x - u.x) * dx + (p.z - u.z) * dz) / maxF2(l2, 1e-4f), 0, 1);
      const float qx = u.x + dx * t - p.x, qz = u.z + dz * t - p.z, qy = (mix(u.y, v.y, t) - p.y) * 1.5f, d = qx * qx + qz * qz + qy * qy;
      if (d < bd) bd = d, best = i, bs = mix(u.s, v.s, t);
    }
  }
  if (s) *s = bs;
  if (dist) *dist = sqrtf(bd);
  return best;
}
Point City::at(const Edge& e, float s, float* yaw) const {
  const Point* p = pt_ + e.firstPt;
  int k = 0;
  while (k + 2 < e.npt && p[k + 1].s < s) ++k;
  const Point &a = p[k], &b = p[k + 1];
  const float t = clampf((s - a.s) / maxF2(b.s - a.s, 1e-3f), 0, 1);
  if (yaw) *yaw = atan2f(b.x - a.x, b.z - a.z);
  return {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t), s};
}
}  // namespace nr
