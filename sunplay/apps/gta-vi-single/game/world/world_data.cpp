#include "game/world/world_data.h"
#include <cstring>
#include "gp4/pack.h"
namespace gp4 {
const char* const kZoneName[WZ_COUNT] = {"Downtown", "Financial District", "Residential City", "Suburban City", "Vice Beach", "Industrial District", "Bosque", "Sierra", "Bahía", "Humedal"};

const char* WorldData::load(FileSystem& fs, const char* path) {
  const int64_t size = fs.size(path);
  if (size < 0) return "Falta mundo.bin";
  const int f = fs.open(path, false);
  if (f < 0) return "No se puede abrir mundo.bin";
  WHeader h;
  const char* err = nullptr;
  if (fs.read(f, 0, &h, sizeof h) != (int32_t)sizeof h) err = "No se puede leer mundo.bin";
  else if (h.magic != kWorldMagic) err = "mundo.bin está dañado";
  else if (h.version != kWorldVersion || h.nsec != WS_COUNT) err = "mundo.bin es de otra versión del juego";
  else if ((int64_t)h.fileSize != size || h.indexSize < sizeof h || h.indexSize > 4u << 20) err = "mundo.bin está incompleto";
  uint8_t* mem = nullptr;
  if (!err) {
    mem = (uint8_t*)(base ? base : bigAlloc(h.indexSize));
    if (!mem) err = "Falta memoria para el mundo";
    else
      for (uint32_t o = 0; o < h.indexSize && !err; o += 65536) {
        const uint32_t n = h.indexSize - o < 65536 ? h.indexSize - o : 65536;
        if (fs.read(f, o, mem + o, n) != (int32_t)n) err = "No se puede leer mundo.bin";
      }
  }
  fs.close(f);
  if (err) return err;
  auto* w = (WHeader*)mem;
  w->indexCrc = 0;
  const uint32_t crc = crc32(mem, h.indexSize);
  w->indexCrc = h.indexCrc;
  if (crc != h.indexCrc) return "El índice de mundo.bin está dañado";
  static const uint8_t elem[WS_COUNT] = {sizeof(WChunk), sizeof(WNode), 2, sizeof(WEdge), sizeof(WPt), sizeof(vi::Deck), sizeof(vi::Building), 4, sizeof(WProp), 4, sizeof(WSpot), 4, sizeof(WPoi), sizeof(WPlace), 1, 1, 1, 2, 2, 1, sizeof(WCar), sizeof(WFolk), sizeof(WSocial), sizeof(WGroup), 2, 2};
  for (int i = 0; i < WS_COUNT; ++i)
    if (h.sec[i].ofs % 4 || (uint64_t)h.sec[i].ofs + (uint64_t)h.sec[i].n * elem[i] > h.indexSize) return "El índice de mundo.bin está dañado";
  const bool first = !base;
  base = mem, hdr = w;
  chunk = at<WChunk>(WS_SECTOR);
  node = at<WNode>(WS_NODE), nnode = count(WS_NODE), arm = at<uint16_t>(WS_ARM);
  edge = at<WEdge>(WS_EDGE), nedge = count(WS_EDGE), pt = at<WPt>(WS_PT);
  bld = at<vi::Building>(WS_BLD), nbld = count(WS_BLD), bldOf = at<uint32_t>(WS_BLD_OF);
  prop = at<WProp>(WS_PROP), nprop = count(WS_PROP), propOf = at<uint32_t>(WS_PROP_OF);
  spot = at<WSpot>(WS_SPOT), nspot = count(WS_SPOT), spotOf = at<uint32_t>(WS_SPOT_OF);
  poi = at<WPoi>(WS_POI), npoi = count(WS_POI), place = at<WPlace>(WS_PLACE), nplace = count(WS_PLACE);
  zone = at<uint8_t>(WS_ZONE), map = at<uint8_t>(WS_MAP), mapPal = at<uint16_t>(WS_MAPPAL);
  fleet = at<WCar>(WS_FLEET), nfleet = count(WS_FLEET), folk = at<WFolk>(WS_FOLK), nfolk = count(WS_FOLK);
  social = at<WSocial>(WS_SOCIAL), nsocial = count(WS_SOCIAL), group = at<WGroup>(WS_GROUP), ngroup = count(WS_GROUP);
  member = at<uint16_t>(WS_MEMBER), nmember = count(WS_MEMBER), mine = at<uint16_t>(WS_MINE), nmine = count(WS_MINE);
  if (count(WS_SECTOR) != kBig || count(WS_MAP) != kMapW * kMapH / 2 || count(WS_ZONE) != kZoneW * kZoneW || count(WS_PROP_OF) != kSectors + 1) return "El índice de mundo.bin está dañado";
  if (!first) return nullptr;
  box_ = (float(*)[4])bigAlloc((size_t)nedge * 16);
  binOf_ = (uint32_t*)bigAlloc((kBins * kBins + 1) * 4);
  vi::mundo = new (bigAlloc(sizeof(vi::Mundo))) vi::Mundo;
  if (!box_ || !binOf_ || !vi::mundo || !vi::mundo->prepare(hdr)) return "Falta memoria para el mundo";
  for (int e = 0; e < nedge; ++e) {
    float* b = box_[e];
    b[0] = b[1] = 1e9f, b[2] = b[3] = -1e9f;
    for (int i = 0; i < edge[e].npt; ++i) {
      const WPt& p = pt[edge[e].firstPt + (uint32_t)i];
      b[0] = fminf(b[0], p.x), b[1] = fminf(b[1], p.z), b[2] = fmaxf(b[2], p.x), b[3] = fmaxf(b[3], p.z);
    }
  }
  for (int pass = 0; pass < 2; ++pass) {
    for (int e = 0; e < nedge; ++e) {
      const float* b = box_[e];
      for (int j = (int)fmaxf(b[1], 0) / kBin; j <= (int)b[3] / kBin && j < kBins; ++j)
        for (int i = (int)fmaxf(b[0], 0) / kBin; i <= (int)b[2] / kBin && i < kBins; ++i) {
          if (pass) bin_[binOf_[j * kBins + i]++] = (uint16_t)e;
          else ++binOf_[j * kBins + i + 1];
        }
    }
    if (pass) {                                  // al repartir, cada principio ha quedado en el del siguiente: se devuelven a su sitio
      for (int k = kBins * kBins; k > 0; --k) binOf_[k] = binOf_[k - 1];
      binOf_[0] = 0;
      break;
    }
    for (int k = 0; k < kBins * kBins; ++k) binOf_[k + 1] += binOf_[k];
    if (!(bin_ = (uint16_t*)bigAlloc(binOf_[kBins * kBins] * 2 + 2))) return "Falta memoria para el mundo";
  }
  return nullptr;
}

V3 WorldData::along(int e, float s, float lat, V3* dir) const {
  const WEdge& E = edge[e];
  const WPt* p = pt + E.firstPt;
  int lo = 0, hi = E.npt - 2;
  while (lo < hi) {  // ultimo punto con s menor o igual
    const int m = (lo + hi + 1) / 2;
    if (p[m].s <= s) lo = m; else hi = m - 1;
  }
  const WPt &a = p[lo], &b = p[lo + 1];
  const float d = b.s - a.s, t = d > 1e-4f ? (s - a.s) / d : 0, k = d > 1e-4f ? 1 / d : 0;
  const V3 u{(b.x - a.x) * k, (b.y - a.y) * k, (b.z - a.z) * k};
  // El lado se interpola entre las direcciones de los tramos vecinos: sin saltos en las curvas.
  V3 q = u;
  if (t > .5f && lo + 2 < E.npt) {
    const WPt& c = p[lo + 2];
    const float g = c.s - b.s;
    if (g > 1e-4f) q = lerp(u, V3{(c.x - b.x) / g, u.y, (c.z - b.z) / g}, t - .5f);
  } else if (t < .5f && lo > 0) {
    const WPt& c = p[lo - 1];
    const float g = a.s - c.s;
    if (g > 1e-4f) q = lerp(u, V3{(a.x - c.x) / g, u.y, (a.z - c.z) / g}, .5f - t);
  }
  const float l = 1 / fmaxf(sqrtf(q.x * q.x + q.z * q.z), 1e-6f);
  if (dir) *dir = q;
  return {a.x + (b.x - a.x) * t - q.z * l * lat, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t + q.x * l * lat};
}
int WorldData::nearestEdge(float x, float z, float maxD, float* s, float* lat, float y) const {
  int best = -1;
  float bd = maxD * maxD;
  auto look = [&](int e) {
    const float* b = box_[e];
    if (y == kAnyY && air(e)) return;
    const float dx = fmaxf(fmaxf(b[0] - x, x - b[2]), 0), dz = fmaxf(fmaxf(b[1] - z, z - b[3]), 0);
    if (dx * dx + dz * dz >= bd) return;
    const WPt* p = pt + edge[e].firstPt;
    for (int i = 0; i + 1 < edge[e].npt; ++i) {
      const float ux = p[i + 1].x - p[i].x, uz = p[i + 1].z - p[i].z, l2 = ux * ux + uz * uz;
      if (l2 < 1e-6f) continue;
      const float t = clampf(((x - p[i].x) * ux + (z - p[i].z) * uz) / l2, 0, 1), ex = x - p[i].x - ux * t, ez = z - p[i].z - uz * t;
      float d = ex * ex + ez * ez;
      if (y != kAnyY) { const float ey = fmaxf(0, fabsf(mix(p[i].y, p[i + 1].y, t) - y) - 1.5f) * 5; d += ey * ey; }
      if (d < bd) {
        bd = d, best = e;
        if (s) *s = mix(p[i].s, p[i + 1].s, t);
        if (lat) *lat = (ez * ux - ex * uz) / sqrtf(l2);
      }
    }
  };
  if (maxD > 160) {
    for (int e = 0; e < nedge; ++e) look(e);
    return best;
  }
  const int i0 = (int)floorf((x - maxD) / kBin), i1 = (int)floorf((x + maxD) / kBin), j0 = (int)floorf((z - maxD) / kBin), j1 = (int)floorf((z + maxD) / kBin);
  for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < kBins; ++j)
    for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < kBins; ++i)
      for (uint32_t k = binOf_[j * kBins + i]; k < binOf_[j * kBins + i + 1]; ++k) look(bin_[k]);
  return best;
}
int WorldData::findPoi(const char* type, V3 near, int skip) const {
  int best = -1;
  float bd = 1e12f;
  for (int i = 0; i < npoi; ++i) {
    if (i == skip || strcmp(str(poi[i].type), type)) continue;
    const float d = (poi[i].x - near.x) * (poi[i].x - near.x) + (poi[i].z - near.z) * (poi[i].z - near.z);
    if (d < bd) bd = d, best = i;
  }
  return best;
}
int WorldData::poiNamed(const char* name) const {
  for (int i = 0; i < npoi; ++i)
    if (!strcmp(str(poi[i].name), name)) return i;
  return -1;
}
int WorldData::placeNamed(const char* name) const {
  for (int i = 0; i < nplace; ++i)
    if (!strcmp(str(place[i].name), name)) return i;
  return -1;
}
}  // namespace gp4
