#include "world.h"
#include <cstdio>
#include <new>
#include "anim.h"
namespace lb {
World* world = nullptr;
Mesh makeMesh(const SMesh& s, const PVtx* v, const uint8_t* idx, const Cluster* cl) { Mesh m; m.scale = kMeshUnit, m.bound = s.bound, m.v = v + s.v, m.idx = idx + s.idx, m.cl = cl + s.cl, m.nv = s.nv, m.nidx = s.nidx, m.ncl = s.ncl; return m; }
static float floorHook(float x, float z, float y) { return world->floor(x, z, y); }

const char* World::begin() {
  head = bigNew<MapHead>();
  if (!head || !host->read(false, "mundo.bin", 0, head, sizeof *head) || head->magic != kMapMagic || head->version != kMapVersion) return "mundo.bin no es de esta versión";
  uint8_t* z = (uint8_t*)host->big(head->resPacked);
  res = (uint8_t*)host->big(head->resSize);
  if (!z || !res) return "no hay memoria para el valle";
  for (uint32_t o = 0; o < head->resPacked; o += 65536) if (!host->read(false, "mundo.bin", head->resOfs + o, z + o, head->resPacked - o < 65536 ? head->resPacked - o : 65536)) return "no se puede leer mundo.bin";
  if (!inflate(z, head->resPacked, res, head->resSize) || crc32(res, head->resSize) != head->crc) return "mundo.bin está dañado";
  host->drop(z);
  height = (const int16_t*)(res + head->oHeight), ground = res + head->oGround, light = res + head->oLight, nav_ = res + head->oNav;
  places = (const Place*)(res + head->oPlace), nplace = (int)head->nplace, building = (const BuildingDef*)(res + head->oBuilding), nbuilding = (int)head->nbuilding;
  farMesh = (const SMesh*)(res + head->oFar), nfar = (int)head->nfar, treeAt = (const uint32_t*)(res + head->oTreeAt), tree = (const FarTree*)(res + head->oTree);
  far = bigNew<Mesh>((size_t)nfar);
  ndoor = (int)head->ndoor, nlamp = (int)head->nlamp, door = bigNew<Door>((size_t)ndoor), lamp = bigNew<LampState>((size_t)nlamp);
  pool_ = bigNew<Hold>(kPool), hills = bigNew<Mesh>(kSectors * 2), hillsFar = hills + kSectors, node_ = bigNew<Node>(220 * 220), heap_ = bigNew<uint32_t>(24000), raw_ = bigNew<V3>(900);
  if (!far || !door || !lamp || !pool_ || !hills || !node_ || !heap_ || !raw_) return "no hay memoria para el valle";
  for (int i = 0; i < nfar; ++i) far[i] = makeMesh(farMesh[i], (const PVtx*)(res + head->oV), res + head->oIdx, (const Cluster*)(res + head->oCl)), far[i].scale = kMeshUnit;
  for (int i = 0; i < ndoor; ++i) { Door& d = door[i]; d.def = ((const DoorDef*)(res + head->oDoor))[i]; const V3 x{cosF(d.def.yaw), 0, -sinF(d.def.yaw)}; d.c = V3{d.def.x, d.def.y, d.def.z} + x * (kDoorW / 2), d.state = 255, setDoor(i, d.def.state, true); }
  for (int i = 0; i < nlamp; ++i) lamp[i].def = ((const LampDef*)(res + head->oLamp))[i], lamp[i].on = lamp[i].def.on, lamp[i].glow = lamp[i].on, lamp[i].flicker = 1;
  for (int i = 0; i < kSectors; ++i) { slot_[i] = -1; if (head->sec[i].packed > maxPack_) maxPack_ = head->sec[i].packed; }
  pack_ = (uint8_t*)host->big(maxPack_ + 16);
  if (!pack_) return "no hay memoria para el valle";
  // Relieve lejano: 8 m por casilla, para todo el valle
  PVtx* v = bigNew<PVtx>(kSectors * 25);
  Cluster* cl = bigNew<Cluster>(kSectors * 2);
  uint8_t* id = (uint8_t*)host->big(96 + 24);
  if (!v || !cl || !id) return "no hay memoria para el relieve";
  int k = 0;
  for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) { const int a = j * 5 + i; for (int q : {a, a + 5, a + 6, a, a + 6, a + 1}) id[k++] = (uint8_t)q; }
  for (int j = 0; j < 4; j += 2) for (int i = 0; i < 4; i += 2) { const int a = j * 5 + i; for (int q : {a, a + 10, a + 12, a, a + 12, a + 2}) id[k++] = (uint8_t)q; }
  for (int s = 0; s < kSectors; ++s) {
    const int gx = s % kSec * kCell, gz = s / kSec * kCell;
    int most[G_COUNT] = {};
    for (int j = 0; j < kCell; ++j) for (int i = 0; i < kCell; ++i) ++most[ground[(gz + j) * kGrid + gx + i]];
    int g = 0;
    for (int i = 1; i < G_COUNT; ++i) if (most[i] > most[g]) g = i;
    float lo = 1e9f, hi = -1e9f;
    for (int j = 0; j < 5; ++j) for (int i = 0; i < 5; ++i) {
      const int x = gx + i * 4, z2 = gz + j * 4, x0 = x > 1 ? x - 2 : 0, x1 = x < kGrid - 2 ? x + 2 : kGrid - 1, z0 = z2 > 1 ? z2 - 2 : 0, z1 = z2 < kGrid - 2 ? z2 + 2 : kGrid - 1;
      const float y = height[z2 * kGrid + x] * kHeightUnit;
      const V3 n = norm({-(float)(height[z2 * kGrid + x1] - height[z2 * kGrid + x0]) * kHeightUnit / ((x1 - x0) * 2), 1, -(float)(height[z1 * kGrid + x] - height[z0 * kGrid + x]) * kHeightUnit / ((z1 - z0) * 2)});
      PVtx& p = v[s * 25 + j * 5 + i];
      p.x = (int16_t)(i * 8 * 128), p.y = (int16_t)(y * 128), p.z = (int16_t)(j * 8 * 128), p.nx = (int8_t)(n.x * 127), p.ny = (int8_t)(n.y * 127), p.nz = (int8_t)(n.z * 127), p.ao = light[z2 * kGrid + x], p.u = (int16_t)(i * 2 * 1024), p.v = (int16_t)(j * 2 * 1024), p.weight = 255;
      lo = minF2(lo, y), hi = maxF2(hi, y);
    }
    Cluster& c = cl[s];
    const V3 ce{16, (lo + hi) / 2, 16};
    c.cx = ce.x, c.cy = ce.y, c.cz = ce.z, c.r = sqrtf(512 + (hi - lo) * (hi - lo) / 4) + .1f, c.coneSin = 255, c.alpha = 32, c.tex = mats[g].tex, c.pal = mats[g].pal, c.nv = 25, c.nt = 32, c.vofs = c.iofs = 0;
    Mesh& m = hills[s];
    m.scale = 1 / 128.f, m.bound = {ce, c.r}, m.v = v + s * 25, m.idx = id, m.cl = cl + s, m.nv = 25, m.nidx = 96, m.ncl = 1;
    Cluster& f = cl[kSectors + s];
    f = c, f.nt = 8;
    hillsFar[s] = m, hillsFar[s].cl = &f, hillsFar[s].idx = id + 96, hillsFar[s].nidx = 24;
  }
  floorAt = floorHook;
  return nullptr;
}

// ---- Lectura por sectores -----------------------------------------------------------------------------------
void World::focus(V3 e, V3 a, float r) { eyeX_ = e.x, eyeZ_ = e.z, atX_ = a.x, atZ_ = a.z, radius_ = r; }
static float sectorDist(int s, V3 p) { const float x0 = (s % kSec) * kSecM, z0 = (s / kSec) * kSecM, dx = p.x < x0 ? x0 - p.x : p.x > x0 + kSecM ? p.x - x0 - kSecM : 0, dz = p.z < z0 ? z0 - p.z : p.z > z0 + kSecM ? p.z - z0 - kSecM : 0; return sqrtf(dx * dx + dz * dz); }
bool World::ready(V3 p, float r) const {
  for (int s = 0; s < kSectors; ++s) if (sectorDist(s, p) <= r && !sector(s)) return false;
  return true;
}
bool World::stream() {
  if (fail_) return false;
  const V3 e{eyeX_, 0, eyeZ_}, a{atX_, 0, atZ_};
  const float R = radius_;
  // Lo mas cercano a la camara o al jugador, primero
  int best = -1;
  float bd = R;
  int wanted = 0;
  for (int s = 0; s < kSectors; ++s) {
    const float d = minF2(sectorDist(s, e), sectorDist(s, a));
    if (d < R) { ++wanted; if (slot_[s] < 0 && d < bd) bd = d, best = s; }
  }
  stats.wanted = wanted;
  // Suelta lo que queda lejos, con margen para no ir y venir
  for (int i = 0; i < kPool; ++i) {
    Hold& h = pool_[i];
    const uint8_t st = h.state.load(std::memory_order_acquire);
    if (st == 3) {   // se devuelve cuando han empezado tres imagenes: antes, alguna puede estar dibujandolo
      if (tick_ - h.left < 3) continue;
      host->drop(h.d.mem), stats.ram -= head->sec[h.s].size, h.d = SectorData{}, h.s = -1, --stats.loaded, h.state.store(0, std::memory_order_release);
      return true;
    }
    if (st == 2 && minF2(sectorDist(h.s, e), sectorDist(h.s, a)) > R + 40) { slot_[h.s] = -1, h.left = tick_, h.state.store(3, std::memory_order_release); return true; }
  }
  if (best < 0) return false;
  int k = -1;
  for (int i = 0; i < kPool && k < 0; ++i) if (!pool_[i].state.load(std::memory_order_acquire)) k = i;
  if (k < 0) {   // lleno: sale el mas lejano
    float fd = bd + 20;
    for (int i = 0; i < kPool; ++i) if (pool_[i].state.load(std::memory_order_acquire) == 2) { const float d = minF2(sectorDist(pool_[i].s, e), sectorDist(pool_[i].s, a)); if (d > fd) fd = d, k = i; }
    if (k < 0) return false;
    slot_[pool_[k].s] = -1, pool_[k].left = tick_, pool_[k].state.store(3, std::memory_order_release);
    return true;
  }
  Hold& h = pool_[k];
  h.state.store(1, std::memory_order_release), h.s = (int16_t)best;
  const uint64_t t0 = host->micros();
  if (!load(h, best)) { h.state.store(0, std::memory_order_release), h.s = -1, fail_ = true; return false; }
  const float ms = (float)(host->micros() - t0) * 1e-3f;
  if (ms > stats.worstMs) stats.worstMs = ms;
  slot_[best] = (int16_t)k, ++stats.loaded, ++stats.reads, stats.bytes += head->sec[best].packed;
  h.state.store(2, std::memory_order_release);
  return true;
}
bool World::load(Hold& h, int s) {
  const SectorRef& r = head->sec[s];
  if (!host->read(false, "mundo.bin", r.ofs, pack_, r.packed)) return false;
  // Un solo bloque: datos del archivo, tabla de mallas y relieve cercano
  const uint32_t nm = 40, ground2 = 4 * 81 * sizeof(PVtx) + 512 * 3 + 40 * sizeof(Cluster) + 81 * sizeof(PVtx) + 128 * 3 + 12 * sizeof(Cluster) + 2 * 132 * sizeof(PVtx);
  const uint32_t size = (r.size + 15) & ~15u;
  uint8_t* m = (uint8_t*)host->big(size + nm * sizeof(Mesh) + ground2 + 64);
  if (!m) return false;
  if (!inflate(pack_, r.packed, m, r.size) || crc32(m, r.size) != r.crc) return host->drop(m), false;
  SectorData& d = h.d;
  d.mem = m, d.h = (const SectorHead*)m;
  uint32_t o = sizeof(SectorHead);
  auto take = [&](uint32_t n) { const uint8_t* p = m + o; o += (n + 3) & ~3u; return p; };
  if (d.h->nmesh > nm) return host->drop(m), false;
  d.mesh = (const SMesh*)take(d.h->nmesh * sizeof(SMesh)), d.inst = (const Inst*)take(d.h->ninst * sizeof(Inst)), d.col = (const Collider*)take(d.h->ncol * sizeof(Collider));
  const PVtx* v = (const PVtx*)take(d.h->nv * sizeof(PVtx));
  const Cluster* cl = (const Cluster*)take(d.h->ncl * sizeof(Cluster));
  const uint8_t* idx = take(d.h->nidx);
  d.m = (Mesh*)(m + size);
  for (uint32_t i = 0; i < d.h->nmesh; ++i) d.m[i] = makeMesh(d.mesh[i], v, idx, cl);
  buildGround(d, s);
  stats.ram += r.size;
  return true;
}
// Relieve cercano: cuatro cuadros de 16 m; dentro de cada uno, un grupo por material. Con faldon para tapar juntas
void World::buildGround(SectorData& d, int s) {
  uint8_t* p = (uint8_t*)(d.m + 40);
  p = (uint8_t*)(((uintptr_t)p + 15) & ~(uintptr_t)15);
  const int gx = s % kSec * kCell, gz = s / kSec * kCell;
  for (int lod = 0; lod < 2; ++lod) {
    const int step = lod ? 2 : 1, nq = lod ? 1 : 2, n = 8;                 // casillas por cuadro
    PVtx* v = (PVtx*)p;
    p += (size_t)(nq * nq * 81) * sizeof(PVtx);
    Cluster* cl = (Cluster*)p;
    p += (size_t)(lod ? 12 : 40) * sizeof(Cluster);
    uint8_t* id = p;
    p += (size_t)(nq * nq * 128 * 3), p = (uint8_t*)(((uintptr_t)p + 15) & ~(uintptr_t)15);
    int nv = 0, ni = 0, nc = 0;
    float lo = 1e9f, hi = -1e9f;
    for (int qz = 0; qz < nq; ++qz) for (int qx = 0; qx < nq; ++qx) {
      const int bx = gx + qx * n * step, bz = gz + qz * n * step, v0 = nv;
      float a = 1e9f, b = -1e9f;
      for (int j = 0; j <= n; ++j) for (int i = 0; i <= n; ++i) {
        const int x = bx + i * step, z = bz + j * step, x0 = x > 0 ? x - 1 : 0, x1 = x < kGrid - 1 ? x + 1 : x, z0 = z > 0 ? z - 1 : 0, z1 = z < kGrid - 1 ? z + 1 : z;
        const float y = height[z * kGrid + x] * kHeightUnit;
        const V3 q = norm({-(float)(height[z * kGrid + x1] - height[z * kGrid + x0]) * kHeightUnit / ((x1 - x0) * kCellM), 1, -(float)(height[z1 * kGrid + x] - height[z0 * kGrid + x]) * kHeightUnit / ((z1 - z0) * kCellM)});
        PVtx& t = v[nv++];
        t.x = (int16_t)((x - gx) * 2 * 128), t.y = (int16_t)(y * 128), t.z = (int16_t)((z - gz) * 2 * 128), t.nx = (int8_t)(q.x * 127), t.ny = (int8_t)(q.y * 127), t.nz = (int8_t)(q.z * 127), t.ao = light[z * kGrid + x], t.u = (int16_t)(i * step * 512), t.v = (int16_t)(j * step * 512), t.bones = 0, t.weight = 255;
        a = minF2(a, y), b = maxF2(b, y);
      }
      lo = minF2(lo, a), hi = maxF2(hi, b);
      for (int g = 0; g < G_COUNT; ++g) {
        const int i0 = ni;
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
          if (ground[(bz + j * step) * kGrid + bx + i * step] != g) continue;
          const int k = j * 9 + i;
          for (int e : {k, k + 9, k + 1, k + 1, k + 9, k + 10}) id[ni++] = (uint8_t)e;    // misma diagonal que World::terrain
        }
        if (ni == i0) continue;
        Cluster& c = cl[nc++];
        c = Cluster{};
        const float sz = n * step * kCellM;
        c.cx = (bx - gx) * 2 + sz / 2, c.cy = (a + b) / 2, c.cz = (bz - gz) * 2 + sz / 2, c.r = sqrtf(sz * sz / 2 + (b - a) * (b - a) / 4) + .05f;
        c.coneSin = 255, c.alpha = 32, c.tex = mats[g].tex, c.pal = mats[g].pal, c.flags2 = mats[g].flags2, c.nv = 81, c.nt = (uint16_t)((ni - i0) / 3), c.vofs = (uint32_t)v0, c.iofs = (uint32_t)i0;
      }
    }
    Mesh& m = d.ground[lod];
    m.scale = 1 / 128.f, m.bound = {{16, (lo + hi) / 2, 16}, sqrtf(512 + (hi - lo) * (hi - lo) / 4) + .1f}, m.v = v, m.idx = id, m.cl = cl, m.nv = (uint32_t)nv, m.nidx = (uint32_t)ni, m.ncl = (uint32_t)nc;
  }
}

// ---- Suelo y choques -------------------------------------------------------------------------------------------
float World::terrain(float x, float z) const {
  x = clampf(x * .5f, 0, kGrid - 1.001f), z = clampf(z * .5f, 0, kGrid - 1.001f);
  const int i = (int)x, j = (int)z;
  const float u = x - i, v = z - j;
  const int16_t* q = height + j * kGrid + i;
  const float a = q[0], b = q[1], c = q[kGrid], d = q[kGrid + 1];
  return (u + v <= 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v)) * kHeightUnit;
}
template <class F> void World::near(float x, float z, float r, F f) const {   // choques de los sectores de alrededor
  const float m = r + 21;                                                     // el mayor choque (la galeria) mide 20 m desde su centro
  int x0 = (int)((x - m) / kSecM), x1 = (int)((x + m) / kSecM), z0 = (int)((z - m) / kSecM), z1 = (int)((z + m) / kSecM);
  x0 = x0 < 0 ? 0 : x0, z0 = z0 < 0 ? 0 : z0, x1 = x1 >= kSec ? kSec - 1 : x1, z1 = z1 >= kSec ? kSec - 1 : z1;
  for (int j = z0; j <= z1; ++j) for (int i = x0; i <= x1; ++i) if (const SectorData* s = sector(j * kSec + i)) for (uint32_t k = 0; k < s->h->ncol; ++k) { const Collider& c = s->col[k]; const float dx = c.x - x, dz = c.z - z, q = r + c.hx + c.hz; if (dx < q && dx > -q && dz < q && dz > -q) f(c); }
}
float World::floor(float x, float z, float y) const {
  const float t = terrain(x, z);
  float best = t;
  const bool under = t > y + 1.2f;                                            // dentro de la presa o de un interior en la ladera
  if (under) best = -1e9f;
  near(x, z, 0, [&](const Collider& c) {
    if (c.kind != CK_FLOOR && c.kind != CK_RAMP) return;
    const float dx = x - c.x, dz = z - c.z, a = dx * c.c - dz * c.s, b = dx * c.s + dz * c.c;
    if (fabsf(a) > c.hx || fabsf(b) > c.hz) return;
    const float h = c.kind == CK_FLOOR ? c.y1 : mix(c.y0, c.y1, (b + c.hz) / (2 * c.hz));
    if (h <= y + .62f && h > best) best = h;
  });
  return best < -1e8f ? t : best;
}
bool World::slide(V3& p, float r, float h, float step) const {
  bool hit = false;
  for (int it = 0; it < 3; ++it) {
    bool any = false;
    near(p.x, p.z, r, [&](const Collider& c) {
      if (c.kind == CK_FLOOR || c.kind == CK_RAMP || c.y1 < p.y + step || c.y0 > p.y + h) return;
      const float dx = p.x - c.x, dz = p.z - c.z;
      if (c.kind == CK_ROUND) {
        const float d2 = dx * dx + dz * dz, m = r + c.hx;
        if (d2 >= m * m) return;
        const float d = sqrtf(d2 + 1e-8f), k = (m - d) / d;
        p.x += dx * k, p.z += dz * k, any = true;
        return;
      }
      const float a = dx * c.c - dz * c.s, b = dx * c.s + dz * c.c, qa = clampf(a, -c.hx, c.hx), qb = clampf(b, -c.hz, c.hz);
      float ea = a - qa, eb = b - qb;
      const float d2 = ea * ea + eb * eb;
      if (d2 >= r * r) return;
      if (d2 > 1e-8f) { const float d = sqrtf(d2), k = (r - d) / d; ea *= k, eb *= k; }
      else {  // el centro ya esta dentro: por el lado mas corto
        const float pa = c.hx - fabsf(a), pb = c.hz - fabsf(b);
        if (pa < pb) ea = (a < 0 ? -1.f : 1.f) * (pa + r), eb = 0; else ea = 0, eb = (b < 0 ? -1.f : 1.f) * (pb + r);
      }
      p.x += ea * c.c + eb * c.s, p.z += -ea * c.s + eb * c.c, any = true;
    });
    for (int i = 0; i < ndoor; ++i) {   // hojas de las puertas
      const Door& d = door[i];
      if (d.open > .8f || fabsf(d.c.x - p.x) > 2 || fabsf(d.c.z - p.z) > 2 || fabsf(d.def.y - p.y) > 1.5f) continue;
      const float yaw = d.def.yaw + d.open * PI / 2 * (d.def.swing ? -1.f : 1.f), cs = cosF(yaw), sn = sinF(yaw), dx = p.x - d.def.x, dz = p.z - d.def.z, a = dx * cs - dz * sn, b = dx * sn + dz * cs, qa = clampf(a, 0, kDoorW), ea = a - qa, eb = b, d2 = ea * ea + eb * eb, m = r + .05f;
      if (d2 >= m * m) continue;
      const float l = sqrtf(d2 + 1e-8f), k = (m - l) / l;
      p.x += (ea * cs + eb * sn) * k, p.z += (-ea * sn + eb * cs) * k, any = true;
    }
    if (!any) break;
    hit = true;
  }
  p.x = clampf(p.x, 3, kWorldM - 3), p.z = clampf(p.z, 3, kWorldM - 3);
  return hit;
}
float World::ray(V3 a, V3 b, float r, bool ceilings) const {
  const V3 d = b - a;
  const float L = len(d);
  float best = 1;
  if (L < 1e-4f) return 1;
  near((a.x + b.x) * .5f, (a.z + b.z) * .5f, L * .5f + r, [&](const Collider& c) {
    if (c.kind == CK_FLOOR || c.kind == CK_RAMP) return;
    if (!ceilings && c.y1 - c.y0 < .35f) return;
    // En el espacio de la caja, por planos
    const float ox = a.x - c.x, oz = a.z - c.z, sx = c.kind == CK_ROUND ? c.hx * .9f : c.hx, sz = c.kind == CK_ROUND ? c.hx * .9f : c.hz;
    const float cs = c.kind == CK_ROUND ? 1 : c.c, sn = c.kind == CK_ROUND ? 0 : c.s;
    const float O[3] = {ox * cs - oz * sn, a.y, ox * sn + oz * cs}, D[3] = {d.x * cs - d.z * sn, d.y, d.x * sn + d.z * cs}, lo[3] = {-sx - r, c.y0 - r, -sz - r}, hi[3] = {sx + r, c.y1 + r, sz + r};
    float t0 = 0, t1 = best;
    for (int i = 0; i < 3; ++i) {
      if (fabsf(D[i]) < 1e-6f) { if (O[i] < lo[i] || O[i] > hi[i]) return; continue; }
      float u = (lo[i] - O[i]) / D[i], v = (hi[i] - O[i]) / D[i];
      if (u > v) { const float q = u; u = v, v = q; }
      if (u > t0) t0 = u;
      if (v < t1) t1 = v;
      if (t0 > t1) return;
    }
    if (t0 < best) best = t0;
  });
  for (int i = 0; i < ndoor; ++i) {
    const Door& q = door[i];
    if (q.open > .6f || fabsf(q.c.x - a.x) > L + 1 || fabsf(q.c.z - a.z) > L + 1 || fabsf(q.def.y - a.y) > 4) continue;
    const float cs = cosF(q.def.yaw), sn = sinF(q.def.yaw), ax = a.x - q.def.x, az = a.z - q.def.z, bz = ax * sn + az * cs, dz = d.x * sn + d.z * cs;
    if (fabsf(dz) < 1e-5f) continue;
    const float t = ((bz > 0 ? r + .04f : -r - .04f) - bz) / dz;
    if (t < 0 || t >= best) continue;
    const float x = (ax + d.x * t) * cs - (az + d.z * t) * sn, y = a.y + d.y * t - q.def.y;
    if (x > -.02f && x < kDoorW + .02f && y > -.1f && y < kDoorH) best = t;
  }
  // Relieve, a pasos de un metro (salvo bajo tierra, en los interiores que hay dentro de la ladera)
  if (a.y > terrain(a.x, a.z) - .3f) {
    const int n = 1 + (int)(L * best);
    for (int i = 1; i <= n; ++i) { const float t = best * (float)i / (float)n; const V3 p = a + d * t; if (p.y - r < terrain(p.x, p.z)) return best * (float)(i - 1) / (float)n; }
  }
  return best;
}

// ---- Paso y caminos ------------------------------------------------------------------------------------------------
bool World::nearest(V3& p, float r) const {
  if (walkable(p.x, p.z)) return true;
  const int n = (int)(r * 2);
  float bd = 1e9f;
  V3 b = p;
  const int cx = (int)(p.x * 2), cz = (int)(p.z * 2);
  for (int j = -n; j <= n; ++j) for (int i = -n; i <= n; ++i) {
    const float x = (cx + i) * .5f + .25f, z = (cz + j) * .5f + .25f, d = (x - p.x) * (x - p.x) + (z - p.z) * (z - p.z);
    if (d >= bd || !walkable(x, z)) continue;
    // No al otro lado de un tabique; por encima de un mueble al que se esta arrimado, si
    if (ray({p.x, p.y + .9f, p.z}, {x, p.y + .9f, z}, .02f, false) < .97f && ray({p.x, p.y + 1.7f, p.z}, {x, p.y + 1.7f, z}, .02f, false) < .97f) continue;
    bd = d, b = {x, p.y, z};
  }
  if (bd > 1e8f) return false;
  return p = b, true;
}
// Peticiones: las resuelve la tarea de fondo, de una en una. Quien camina sigue mientras con el camino anterior
void World::ask(Path& p, V3 a, V3 b) {
  if (p.state.load(std::memory_order_acquire) == 1) return;
  p.from = a, p.to = b, p.state.store(1, std::memory_order_release);
  for (std::atomic<Path*>& q : queue_) { Path* none = nullptr; if (!q.load(std::memory_order_relaxed)) { (void)none, q.store(&p, std::memory_order_release); return; } }
  p.state.store(0, std::memory_order_release);                               // cola llena: lo pedira otra vez
}
bool World::solve() {
  for (std::atomic<Path*>& q : queue_) if (Path* p = q.load(std::memory_order_acquire)) {
    route(p->from, p->to, found_);
    memcpy(p->next, found_.p, sizeof p->next), p->nextN = found_.ok ? found_.n : 0;
    q.store(nullptr, std::memory_order_release), p->state.store(2, std::memory_order_release);
    return true;
  }
  return false;
}
// A* en casillas de medio metro (cerca) o de un metro (lejos), con ventana de 220 x 220 alrededor de los dos puntos
bool World::route(V3 a, V3 b, Path& out) {
  out.n = out.at = 0, out.ok = false;
  if (!nearest(a, 2.5f) || !nearest(b, 3)) return false;
  constexpr int W = 220;
  const float span = maxF2(fabsf(a.x - b.x), fabsf(a.z - b.z)), cell = span < 34 ? .5f : 1.f;
  if (span > W * cell - 24) return false;
  const int ox = (int)(((a.x + b.x) * .5f) / cell) - W / 2, oz = (int)(((a.z + b.z) * .5f) / cell) - W / 2;
  const bool wide = cell > .9f;                                              // casillas de un metro: cuatro de paso cada una
  auto sub = [&](int i, int j, int k) { return walkable((ox + i + (k & 1 ? .75f : .25f)), (oz + j + (k & 2 ? .75f : .25f))); };
  auto open = [&](int i, int j) { if (!wide) return walkable((ox + i + .5f) * .5f, (oz + j + .5f) * .5f); return sub(i, j, 0) || sub(i, j, 1) || sub(i, j, 2) || sub(i, j, 3); };
  auto step = [&](int i, int j, int dx, int dz) {                            // se puede pasar a la casilla de al lado? (una puerta mide menos de un metro)
    if (!open(i + dx, j + dz)) return false;
    if (!wide) return true;
    if (dx > 0) return (sub(i, j, 1) && sub(i + 1, j, 0)) || (sub(i, j, 3) && sub(i + 1, j, 2));
    if (dx < 0) return (sub(i, j, 0) && sub(i - 1, j, 1)) || (sub(i, j, 2) && sub(i - 1, j, 3));
    if (dz > 0) return (sub(i, j, 2) && sub(i, j + 1, 0)) || (sub(i, j, 3) && sub(i, j + 1, 1));
    return (sub(i, j, 0) && sub(i, j - 1, 2)) || (sub(i, j, 1) && sub(i, j - 1, 3));
  };
  auto toCell = [&](V3 p, int& i, int& j) {
    i = (int)(p.x / cell) - ox, j = (int)(p.z / cell) - oz;
    if (open(i, j)) return true;
    for (int r = 1; r < 5; ++r) for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) if (i + x >= 0 && j + y >= 0 && i + x < W && j + y < W && open(i + x, j + y)) return i += x, j += y, true;
    return false;
  };
  int si, sj, ei, ej;
  if (!toCell(a, si, sj) || !toCell(b, ei, ej)) return false;
  memset(node_, 0, sizeof(Node) * W * W);
  auto guess = [&](int i, int j) { const int dx = i > ei ? i - ei : ei - i, dz = j > ej ? j - ej : ej - j; return dx > dz ? dx * 10 + dz * 4 : dz * 10 + dx * 4; };
  int nh = 0;
  auto push = [&](uint32_t v) { if (nh >= 23990) return; int i = nh++; while (i && heap_[(i - 1) >> 1] > v) heap_[i] = heap_[(i - 1) >> 1], i = (i - 1) >> 1; heap_[i] = v; };
  auto pop = [&] { const uint32_t r = heap_[0], v = heap_[--nh]; int i = 0; for (;;) { int c = 2 * i + 1; if (c >= nh) break; if (c + 1 < nh && heap_[c + 1] < heap_[c]) ++c; if (heap_[c] >= v) break; heap_[i] = heap_[c], i = c; } heap_[i] = v; return r; };
  static const int8_t DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  node_[sj * W + si] = {1, 8, 1};
  push((uint32_t)guess(si, sj) << 16 | (uint32_t)(sj * W + si));
  int steps = 0, close = si, closeZ = sj, gap = guess(si, sj);
  bool found = false;
  while (nh && ++steps < 30000) {
    const int k = (int)(pop() & 0xFFFF), i = k % W, j = k / W;
    if (node_[k].state == 2) continue;
    node_[k].state = 2;
    if (i == ei && j == ej) { found = true; break; }
    if (const int e = guess(i, j); e < gap) gap = e, close = i, closeZ = j;
    for (int d = 0; d < 8; ++d) {
      const int x = i + DX[d], z = j + DZ[d];
      if (x < 0 || z < 0 || x >= W || z >= W || node_[z * W + x].state == 2) continue;
      if (d < 4 ? !step(i, j, DX[d], DZ[d]) : !(step(i, j, DX[d], 0) && step(i, j, 0, DZ[d]) && step(x, j, 0, DZ[d]) && step(i, z, DX[d], 0))) continue;
      const uint32_t g = node_[k].g + (d > 3 ? 14u : 10u);
      Node& q = node_[z * W + x];
      if (g > 60000 || (q.state && q.g <= g)) continue;
      q = {(uint16_t)g, (uint8_t)d, 1};
      push((g + (uint32_t)guess(x, z)) << 16 | (uint32_t)(z * W + x));
    }
  }
  if (!found) { if ((float)gap * cell > 32 || (close == si && closeZ == sj)) return false; ei = close, ej = closeZ; }   // rincon sin paso (tras un mueble): hasta donde se llegue, si queda a tres metros
  // Se recorre al reves y se quitan los puntos que se ven en linea recta
  V3* const raw = raw_;
  int n = 0;
  for (int i = ei, j = ej; n < 900;) {
    V3 at{(ox + i + .5f) * cell, 0, (oz + j + .5f) * cell};
    if (wide && !(sub(i, j, 0) && sub(i, j, 1) && sub(i, j, 2) && sub(i, j, 3))) for (int k = 0; k < 4; ++k) if (sub(i, j, k)) { at = {ox + i + (k & 1 ? .75f : .25f), 0, oz + j + (k & 2 ? .75f : .25f)}; break; }
    raw[n++] = at; const Node& q = node_[j * W + i]; if (q.from > 7) break; i -= DX[q.from], j -= DZ[q.from]; }
  auto clear = [&](V3 p, V3 q) {
    const float l = sqrtf(dist2(p, q));
    const int m = 1 + (int)(l * 3);
    const float nx = l > 0 ? -(q.z - p.z) / l * .22f : 0, nz = l > 0 ? (q.x - p.x) / l * .22f : 0;
    for (int i = 0; i <= m; ++i) { const float t = (float)i / (float)m, x = mix(p.x, q.x, t), z = mix(p.z, q.z, t); if (!walkable(x + nx, z + nz) || !walkable(x - nx, z - nz)) return false; }
    return true;
  };
  int i = n - 1;
  while (i > 0 && out.n < 47) {
    int j = i - 1;
    for (int s = i > 60 ? i - 60 : 0; s < i - 1; s += s < i - 16 ? 4 : 1) if (clear(raw[i], raw[s])) { j = s; break; }
    out.p[out.n++] = raw[j], i = j;
  }
  if (i == 0 && out.n && found) out.p[out.n - 1] = {b.x, 0, b.z};
  if (!out.n) out.p[out.n++] = {b.x, 0, b.z};
  return out.ok = true;
}

// ---- Luces, puertas y sitios -----------------------------------------------------------------------------------------
float World::lightAt(V3 p) const {
  float l = 0;
  for (int i = 0; i < nlamp; ++i) {
    const LampState& s = lamp[i];
    if (s.glow < .05f) continue;
    const float dx = p.x - s.def.x, dz = p.z - s.def.z, dy = p.y + 1 - s.def.y, d2 = dx * dx + dz * dz + dy * dy, r = s.def.r;
    if (d2 < r * r) { const float t = 1 - d2 / (r * r); l += t * t * s.def.power * s.glow; }
  }
  return l > 1 ? 1 : l;
}
const Place* World::place(uint32_t h) const { for (int i = 0; i < nplace; ++i) if (nameHash(places[i].name) == h) return places + i; return nullptr; }
int World::doorOf(uint32_t h) const { for (int i = 0; i < ndoor; ++i) if (nameHash(door[i].def.name) == h) return i; return -1; }
int World::lampOf(uint32_t h) const { for (int i = 0; i < nlamp; ++i) if (nameHash(lamp[i].def.name) == h) return i; return -1; }
int World::buildingAt(V3 p, float grow) const {
  for (int i = 0; i < nbuilding; ++i) { const BuildingDef& b = building[i]; if (!b.interior) continue; const float dx = p.x - b.x, dz = p.z - b.z; if (fabsf(dx * b.c - dz * b.s) < b.hx + grow && fabsf(dx * b.s + dz * b.c) < b.hz + grow && p.y > b.y0 - 1 && p.y < b.y1 + 1) return i; }
  return -1;
}
void World::navDoor(const Door& d, bool pass) {
  const V3 x{cosF(d.def.yaw), 0, -sinF(d.def.yaw)}, z{sinF(d.def.yaw), 0, cosF(d.def.yaw)};
  for (float a = .25f; a < kDoorW; a += .25f) for (float b = -.3f; b <= .31f; b += .3f) { const V3 p = V3{d.def.x, 0, d.def.z} + x * a + z * b; const int i = (int)(p.x * 2), j = (int)(p.z * 2); uint8_t& q = nav_[(j * kNav + i) >> 3]; q = (uint8_t)(pass ? q | 1 << (i & 7) : q & ~(1 << (i & 7))); }
}
void World::setDoor(int i, int st, bool now) {
  if (i < 0 || i >= ndoor) return;
  Door& d = door[i];
  if (d.state != st) navDoor(d, st != 2);   // con llave no se pasa; las demas las abre quien camina
  d.state = (uint8_t)st, d.want = st == 1 ? 1.f : 0.f;
  if (now) d.open = d.want;
}
void World::frame(float dt) {
  for (int i = 0; i < ndoor; ++i) { Door& d = door[i]; d.moving = d.open != d.want; d.open = approach(d.open, d.want, dt * (d.want > d.open ? 1.7f : 2.3f)); }
  static float t = 0;
  t += dt;
  for (int i = 0; i < nlamp; ++i) {
    LampState& s = lamp[i];
    s.glow = approach(s.glow, s.on ? 1.f : 0.f, dt * (s.def.kind == LK_CANDIL || s.def.kind == LK_FIRE ? 1.6f : s.on ? 9.f : 14.f));
    const float n = hash01((uint32_t)(t * 14), (uint32_t)i);
    s.flicker = s.def.kind == LK_CANDIL ? .88f + .12f * sinF(t * 9 + i) * n : s.def.kind == LK_FIRE ? .78f + .22f * n : s.def.kind == LK_TUBE ? (n > .97f ? .35f : 1) : 1;
  }
}
}  // namespace lb
