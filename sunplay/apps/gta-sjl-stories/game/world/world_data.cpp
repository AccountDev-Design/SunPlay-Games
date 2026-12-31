#include "game/world/world_data.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <new>
#include "gp4/pack.h"
#include "src/metro.h"
namespace gp4 {
const char* const kZoneName[WZ_COUNT] = {"Zona comercial", "Eje comercial", "Urbanización", "Ladera", "Ribera", "Zona industrial", "Lomas", "Cerro", "Río Rímac", "Parque"};
constexpr uint16_t C(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
// Los del plano: fuera, cerro (tres tonos), ciudad, parque, rio, calles de menor a mayor, Linea 1 y limite
const uint16_t WorldData::kMapColor[16] = {C(26, 28, 34), C(92, 80, 64), C(112, 98, 78), C(134, 118, 94), C(96, 92, 96), C(84, 122, 74), C(56, 98, 130), C(132, 130, 138), C(176, 174, 180), C(222, 206, 150), C(250, 226, 140), C(70, 210, 140), C(230, 90, 80), C(255, 255, 255), C(0, 0, 0), C(200, 120, 90)};

static uint8_t* whole(FileSystem& fs, int f, uint32_t n, uint8_t* to) {
  for (uint32_t o = 0; o < n; o += 65536) if (const uint32_t k = n - o < 65536 ? n - o : 65536; fs.read(f, o, to + o, k) != (int32_t)k) return nullptr;
  return to;
}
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
  else if ((int64_t)h.fileSize != size || h.indexSize < sizeof h || h.indexSize > 2u << 20) err = "mundo.bin está incompleto";
  uint8_t* mem = nullptr;
  if (!err) {
    mem = (uint8_t*)(base ? base : bigAlloc(h.indexSize));
    if (!mem) err = "Falta memoria para el mundo";
    else if (!whole(fs, f, h.indexSize, mem)) err = "No se puede leer mundo.bin";
  }
  fs.close(f);
  if (err) return err;
  auto* w = (WHeader*)mem;
  w->indexCrc = 0;
  const uint32_t crc = crc32(mem, h.indexSize);
  w->indexCrc = h.indexCrc;
  if (crc != h.indexCrc) return "El índice de mundo.bin está dañado";
  static const uint8_t elem[WS_COUNT] = {sizeof(WPage), sizeof(WGNode), sizeof(WGEdge), sizeof(WPoi), sizeof(WPlace), 1, 4, 4, 1, 1, 1, sizeof(WRail), sizeof(WStation), sizeof(WRail), sizeof(WLugar), sizeof(WCurva), sizeof(WPoli), sizeof(WPunto)};
  for (int i = 0; i < WS_COUNT; ++i)
    if (h.sec[i].ofs % 4 || h.sec[i].ofs > h.indexSize || (uint64_t)h.sec[i].ofs + (uint64_t)h.sec[i].n * elem[i] > h.indexSize) return "El índice de mundo.bin está dañado";
  const bool first = !base;
  base = mem, hdr = w;
  page = at<WPage>(WS_SECTOR), gnode = at<WGNode>(WS_GNODE), ngnode = count(WS_GNODE), gedge = at<WGEdge>(WS_GEDGE), ngedge = count(WS_GEDGE);
  poi = at<WPoi>(WS_POI), npoi = count(WS_POI), place = at<WPlace>(WS_PLACE), nplace = count(WS_PLACE), street = at<uint32_t>(WS_STREET), hoodName = at<uint32_t>(WS_HOODNAME);
  zone = at<uint8_t>(WS_ZONE), hood = at<uint8_t>(WS_HOOD), rail = at<WRail>(WS_RAIL), nrail = count(WS_RAIL), station = at<WStation>(WS_STATION), nstation = count(WS_STATION);
  via = at<WRail>(WS_VIA), nvia = count(WS_VIA), lugar = at<WLugar>(WS_LUGAR), nlugar = count(WS_LUGAR), curva = at<WCurva>(WS_CURVA), ncurva = count(WS_CURVA), poli = at<WPoli>(WS_POLI), npoli = count(WS_POLI), punto = at<WPunto>(WS_PUNTO);
  const uint16_t* m = at<uint16_t>(WS_MAP);
  mapW = m[0], mapH = m[1], map = (const uint8_t*)(m + 2);
  if (count(WS_SECTOR) != kBig || count(WS_ZONE) != kSectors || count(WS_HOOD) != kSectors || count(WS_MAP) < 4 + mapW * mapH / 2 || nrail < 2) return "El índice de mundo.bin está dañado";
  for (int i = 0; i < npoli; ++i) if ((uint64_t)poli[i].primero + poli[i].n > (uint64_t)count(WS_PUNTO)) return "El índice de mundo.bin está dañado";
  vi::preparaMetro(station, nstation, rail, nrail);
  if (!first) return nullptr;
  node = (WNode*)bigAlloc(sizeof(WNode) * nnode), arm = (uint16_t*)bigAlloc(2 * kArms * nnode), edge = (WEdge*)bigAlloc(sizeof(WEdge) * nedge), pt = (WPt*)bigAlloc(sizeof(WPt) * kPages * kPt);
  prop = (WProp*)bigAlloc(sizeof(WProp) * nprop), spot = (WSpot*)bigAlloc(sizeof(WSpot) * nspot), box_ = (float(*)[4])bigAlloc((size_t)nedge * 16), net_ = (Net*)bigAlloc(sizeof(Net) * kPages);
  propOf_ = (uint16_t*)bigAlloc(2 * 17 * kPages), spotOf_ = (uint16_t*)bigAlloc(2 * 17 * kPages);
  uint8_t* lists = (uint8_t*)bigAlloc(kList * kPages);
  vi::mundo = new (bigAlloc(sizeof(vi::Mundo))) vi::Mundo;
  if (!node || !arm || !edge || !pt || !prop || !spot || !box_ || !net_ || !propOf_ || !spotOf_ || !lists || !vi::mundo || !vi::mundo->prepare()) return "Falta memoria para el mundo";
  for (int p = 0; p < kPages; ++p) new (net_ + p) Net, net_[p].list = lists + p * kList;
  for (int i = 0; i < nprop; ++i) prop[i].kind = 255;
  return nullptr;
}
const char* WorldData::loadFolk(FileSystem& fs, const char* path) {
  const int64_t size = fs.size(path);
  if (size < 64 || size > 1 << 20) return "Falta poblacion.bin";
  if (!folkMem_ && !(folkMem_ = (uint8_t*)bigAlloc((size_t)size))) return "Falta memoria para el padrón";
  const int f = fs.open(path, false);
  const bool ok = f >= 0 && whole(fs, f, (uint32_t)size, folkMem_);
  if (f >= 0) fs.close(f);
  const uint32_t* h = (const uint32_t*)folkMem_;  // "SJLP", suma, seis numeros
  if (!ok || h[0] != 0x504C4A53 || crc32(folkMem_ + 8, (size_t)size - 8) != h[1]) return "poblacion.bin está dañado";
  const uint8_t* p = folkMem_ + 32;
  auto take = [&](int n, size_t e) { const uint8_t* q = p; p += ((size_t)n * e + 3) & ~(size_t)3; return q; };
  nfleet = (int)h[2], nfolk = nsocial = (int)h[3], ngroup = (int)h[4], nmember = (int)h[5], nmine = (int)h[6];
  fleet = (const WCar*)take(nfleet, sizeof(WCar)), folk = (const WFolk*)take(nfolk, sizeof(WFolk)), social = (const WSocial*)take(nfolk, sizeof(WSocial)), group = (const WGroup*)take(ngroup, sizeof(WGroup));
  member = (const uint16_t*)take(nmember, 2), mine = (const uint16_t*)take(nmine, 2);
  return p - folkMem_ > size ? "poblacion.bin está dañado" : nullptr;
}

// ---- Paginas -----------------------------------------------------------------------------------------------------------------------------
void WorldData::mount(int k, const vi::Page& p) {
  vi::mundo->put(k, p);
  Net& n = net_[k];
  n.sector = p.sector, n.X = p.X, n.Z = p.Z, n.x0 = n.z0 = 1e9f, n.x1 = n.z1 = -1e9f;
  const int e0 = k * kE, n0 = k * kN;
  for (int i = 0; i < kN; ++i) {
    WNode& q = node[n0 + i];
    q = WNode{}, q.firstArm = (uint16_t)((n0 + i) * kArms);
    if (i >= p.nnode) continue;
    const PNode& s = p.node[i];
    q.x = p.X + (float)s.x * (1 / 32.f), q.z = p.Z + (float)s.z * (1 / 32.f), q.y = p.Y + (float)s.y * (1 / 32.f), q.r = (float)s.r8 * .125f, q.type = s.type;
  }
  int np = 0;
  for (int i = 0; i < kE; ++i) {
    WEdge& q = edge[e0 + i];
    q = WEdge{};
    float* b = box_[e0 + i];
    b[0] = b[1] = 1e9f, b[2] = b[3] = -1e9f;
    if (i >= p.nedge) continue;
    const PEdge& s = p.edge[i];
    if (np + s.npt > kPt) continue;              // no debe pasar: lo comprueba el generador
    q.a = (uint16_t)(n0 + s.a), q.b = q.a, q.cls = s.cls, q.oneway = s.oneway, q.lanes = s.lanes, q.zone = s.zone, q.kerb = s.kerb, q.hw = (float)s.hw16 * (1 / 16.f), q.sw = (float)s.sw16 * (1 / 16.f), q.trimA = (float)s.trimA8 * .125f, q.trimB = (float)s.trimB8 * .125f;
    q.speed = (float)s.speed8 * .125f, q.name = street[s.name], q.firstPt = (uint32_t)(k * kPt + np), q.npt = s.npt;
    float len = 0;
    for (int j = 0; j < s.npt; ++j) {
      const PPt& a = p.pt[s.firstPt + j];
      WPt& t = pt[k * kPt + np++];
      t = {p.X + (float)a.x * (1 / 32.f), p.Y + (float)a.y * (1 / 32.f), p.Z + (float)a.z * (1 / 32.f), 0};
      if (j) { const WPt& o = pt[k * kPt + np - 2]; len += sqrtf((t.x - o.x) * (t.x - o.x) + (t.z - o.z) * (t.z - o.z)); }
      t.s = len;
      b[0] = fminf(b[0], t.x), b[1] = fminf(b[1], t.z), b[2] = fmaxf(b[2], t.x), b[3] = fmaxf(b[3], t.z);
    }
    q.len = fmaxf(len, .5f);
    n.x0 = fminf(n.x0, b[0]), n.z0 = fminf(n.z0, b[1]), n.x1 = fmaxf(n.x1, b[2]), n.z1 = fmaxf(n.z1, b[3]);
  }
  // Tramos por casillas
  memset(n.of, 0, sizeof n.of);
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < p.nedge; ++i) {
      const float* b = box_[e0 + i];
      if (b[0] > b[2]) continue;
      for (int j = bin(b[1] - n.Z); j <= bin(b[3] - n.Z); ++j)
        for (int c = bin(b[0] - n.X); c <= bin(b[2] - n.X); ++c) {
          if (pass) { uint16_t& o = n.of[j * kBins + c]; if (o < kList) n.list[o] = (uint8_t)i; ++o; }
          else ++n.of[j * kBins + c + 1];
        }
    }
    if (pass) { for (int q = kBins * kBins; q > 0; --q) n.of[q] = n.of[q - 1]; n.of[0] = 0; }   // al repartir, cada principio ha quedado en el del siguiente
    else for (int q = 0; q < kBins * kBins; ++q) n.of[q + 1] = (uint16_t)(n.of[q + 1] + n.of[q]);
  }
  for (uint16_t& o : n.of) if (o > kList) o = kList;
  n.on = true;
  for (int i = 0; i < kP; ++i) {
    WProp& q = prop[k * kP + i];
    if (i >= p.nprop) { q.kind = 255; continue; }
    const PProp& s = p.prop[i];
    q = {p.X + (float)s.x * (1 / 64.f), p.Y + (float)s.y * (1 / 64.f), p.Z + (float)s.z * (1 / 64.f), s.kind, s.yaw, s.scale, s.variant};
  }
  for (int i = 0; i < p.nspot && i < kSp; ++i) { const PSpot& s = p.spot[i]; spot[k * kSp + i] = {p.X + (float)s.x * (1 / 64.f), p.Y + (float)s.y * (1 / 64.f), p.Z + (float)s.z * (1 / 64.f), (float)s.yaw * (2 * PI / 65536)}; }
  for (int i = 0; i < 17; ++i) propOf_[k * 17 + i] = std::min<uint16_t>(p.propOf[i], kP), spotOf_[k * 17 + i] = std::min<uint16_t>(p.spotOf[i], kSp);
  for (int q = 0; q < kPages; ++q) if (net_[q].on && abs(net_[q].sector % kBigX - p.sector % kBigX) <= 1 && abs(net_[q].sector / kBigX - p.sector / kBigX) <= 1) relink(q);
  for (int u = 0; u < nuser_; ++u) user_[u]->pageIn(k);
}
void WorldData::unmount(int k) {
  Net& n = net_[k];
  if (!n.on) return;
  for (int u = 0; u < nuser_; ++u) user_[u]->pageOut(k);
  n.on = false;
  const int was = n.sector;
  n.sector = -1;
  for (int i = 0; i < kE; ++i) edge[k * kE + i].npt = 0;
  for (int i = 0; i < kN; ++i) node[k * kN + i].narms = 0;
  for (int i = 0; i < kP; ++i) prop[k * kP + i].kind = 255;
  vi::mundo->drop(k);
  for (int q = 0; q < kPages; ++q) if (net_[q].on && abs(net_[q].sector % kBigX - was % kBigX) <= 1 && abs(net_[q].sector / kBigX - was / kBigX) <= 1) relink(q);
}
void WorldData::relink(int k) {
  const vi::Page& p = vi::mundo->slot(k);
  if (p.sector < 0) return;
  auto slotOf = [&](int code) {                  // hueco del sector vecino, o -1
    const int i = p.sector % kBigX + code % 3 - 1, j = p.sector / kBigX + code / 3 - 1;
    if (i < 0 || j < 0 || i >= kBigX || j >= kBigZ) return -1;
    const int q = vi::mundo->pageOf(j * kBigX + i);
    return q >= 0 && net_[q].on ? q : -1;
  };
  int near[9];
  for (int c = 0; c < 9; ++c) near[c] = slotOf(c);
  for (int i = 0; i < p.nnode; ++i) {
    const PNode& s = p.node[i];
    WNode& q = node[k * kN + i];
    int n = 0;
    for (int a = 0; a < s.narms && n < kArms; ++a) {
      const uint16_t r = p.arm[s.firstArm + a];
      if (const int o = near[(r >> 12) % 9]; o >= 0) arm[q.firstArm + n++] = (uint16_t)((o * kE + (r >> 1 & 255)) * 2 + (r & 1));
    }
    q.narms = (uint8_t)n, q.type = n == s.narms ? s.type : (uint8_t)WN_PLAIN;   // sin todas sus calles no hay semaforo que valga
  }
  // El otro extremo: el cruce de verdad si su pagina esta, o uno suelto al final de los de esta
  int spare = p.nnode;
  for (int i = 0; i < p.nedge; ++i) {
    const PEdge& s = p.edge[i];
    WEdge& q = edge[k * kE + i];
    if (!q.npt) continue;
    if (const int o = near[(s.b >> 12) % 9]; o >= 0) { q.b = (uint16_t)(o * kN + (s.b & 255)); continue; }
    if (spare >= kN) { q.b = q.a; continue; }
    WNode& g = node[k * kN + spare];
    const WPt& e = pt[q.firstPt + q.npt - 1u];
    g.x = e.x, g.y = e.y, g.z = e.z, g.r = 2, g.type = WN_PLAIN, g.narms = 1;
    arm[g.firstArm] = (uint16_t)((k * kE + i) * 2 + 1);
    q.b = (uint16_t)(k * kN + spare++);
  }
  for (; spare < kN && node[k * kN + spare].narms; ++spare) node[k * kN + spare].narms = 0;
}

V3 WorldData::along(int e, float s, float lat, V3* dir) const {
  const WEdge& E = edge[e];
  if (E.npt < 2) { if (dir) *dir = {0, 0, 1}; return {}; }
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
    const float dx = fmaxf(fmaxf(b[0] - x, x - b[2]), 0), dz = fmaxf(fmaxf(b[1] - z, z - b[3]), 0);
    if (dx * dx + dz * dz >= bd) return;
    const WPt* p = pt + edge[e].firstPt;
    for (int i = 0; i + 1 < edge[e].npt; ++i) {
      const float ux = p[i + 1].x - p[i].x, uz = p[i + 1].z - p[i].z, l2 = ux * ux + uz * uz;
      if (l2 < 1e-6f) continue;
      const float t = clampf(((x - p[i].x) * ux + (z - p[i].z) * uz) / l2, 0, 1), ex = x - p[i].x - ux * t, ez = z - p[i].z - uz * t;
      float d = ex * ex + ez * ez;
      if (y != kAnyY) { const float ey = fmaxf(0, fabsf(mix(p[i].y, p[i + 1].y, t) - y) - 2.5f) * 3; d += ey * ey; }
      if (d < bd) {
        bd = d, best = e;
        if (s) *s = mix(p[i].s, p[i + 1].s, t);
        if (lat) *lat = (ez * ux - ex * uz) / sqrtf(l2);
      }
    }
  };
  if (maxD > 40) edgesIn(x - 24, z - 24, x + 24, z + 24, look);   // casi siempre hay una calle al lado: con eso el resto se descarta por su caja
  const float r = sqrtf(bd);
  edgesIn(x - r, z - r, x + r, z + r, look);
  return best;
}
int WorldData::nearestNode(float x, float z) const {
  int best = -1;
  float bd = 1e18f;
  for (int i = 0; i < ngnode; ++i) {
    const float dx = (float)gnode[i].x * .5f - x, dz = (float)gnode[i].z * .5f - z, d = dx * dx + dz * dz;
    if (d < bd) bd = d, best = i;
  }
  return best;
}
int WorldData::findPoi(const char* type, V3 near, int skip) const {
  int best = -1;
  float bd = 1e18f;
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
