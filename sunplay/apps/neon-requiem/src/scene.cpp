#include "scene.h"
#include <algorithm>
#include <cstdio>
#include <new>
namespace nr {
const char* const kSkyName[(int)Sky::Count] = {"Noche", "Lluvia", "Crepúsculo", "Niebla"};
static constexpr int kMaxPal = 260, kMaxTris = 20000;
inline int sectorOf(const Building& q) { return (int)q.z / kSector * kSectors + (int)q.x / kSector; }
M4 gunGrip() {
  M4 r;
  r.m[0] = 1, r.m[1] = 0, r.m[2] = 0, r.m[4] = 0, r.m[5] = 0, r.m[6] = 1, r.m[8] = 0, r.m[9] = -1, r.m[10] = 0;
  r.m[12] = -.226f, r.m[13] = .845f, r.m[14] = .02f;
  return r;
}
const char* Scene::begin(void (*progress)(int)) {
  // Paquete comun
  uint32_t n = 0;
  uint8_t* blob = loadFile("comun.gp4", n);
  if (!blob) return "no se puede leer comun.gp4";
  if (const char* e = assets.open(blob, (size_t)n)) return e;
  if (assets.extraSize() < sizeof(Extra) || ((const Extra*)assets.extra())->magic != kExtraMagic) return "comun.gp4 no es de esta versión";
  extra_ = (const Extra*)assets.extra();
  if (assets.bank().npal > (uint32_t)kMaxPal) return "comun.gp4 tiene demasiadas paletas";
  stats.textureBytes = assets.bank().nbytes + assets.bank().npal * kLevels * kColors * 2;
  // Motor
  void* g = host->fast(sizeof(Gfx));
  GfxBuffers b;
  b.work = host->work();
  b.scratch = (uint8_t*)host->fast(Gfx::kScratch * Gfx::kCores);
  b.lut = (uint16_t*)host->big((size_t)kMaxPal * kColors * kLevels * 2);
  b.tris = (STri*)host->big((size_t)kMaxTris * sizeof(STri)), b.maxTris = kMaxTris;
  b.tables = host->big(Gfx::tablesSize());
  b.color = color ? color : (uint16_t*)host->big(kW * kH * 2);
  if (!g || !b.work || !b.scratch || !b.lut || !b.tris || !b.tables || !b.color) return "no hay memoria para el motor";
  gfx_ = new (g) Gfx;
  if (!gfx_->begin(kW, kH, assets.bank(), b, 4)) return "el motor no arranca";
  if (uint8_t* m = (uint8_t*)host->big(4 << 10)) gfx_->trim(extra_->fxTex, FX_COUNT, m);
  // Modelos
  char s[24];
  bool ok = true;
  auto find = [&](const char* f, int i) { snprintf(s, sizeof s, f, i); const ObjSet* o = assets.find(s); ok &= o != nullptr; return o; };
  for (int i = 0; i < 8; ++i) people_[i] = find("n%d", i);
  farPerson_ = find("lejos", 0);
  for (int i = 0; i < kCars; ++i) cars_[i] = find("c%d", i);
  for (int i = 0; i < 3; ++i) wheels_[i] = find("w%d", i);
  for (int i = 0; i < kGuns; ++i) guns_[i] = find("g%d", i);
  for (int i = 0; i < 6; ++i) items_[i] = find("i%d", i);
  for (int i = 0; i < (int)PropKind::Count; ++i) {
    for (int v = 0; v < 8; ++v) { snprintf(s, sizeof s, "%s.%d", kProp[i].model, v); const ObjSet* o = assets.find(s); props_[i][v] = o ? o : v ? props_[i][0] : nullptr; }
    ok &= props_[i][0] != nullptr;
  }
  if (!ok) return "a comun.gp4 le faltan modelos";
  const Extra& x = *extra_;
  for (int i = 0; i < 2; ++i) sig_[i][0] = {x.sig[0], i ? x.sigOff : x.sig[0]}, sig_[i][1] = {x.sig[1], x.sigOff}, sig_[i][2] = {x.sig[2], i ? x.sig[2] : x.sigOff}, cop_[i][0] = {x.cop[0], i ? x.sigOff : x.cop[0]}, cop_[i][1] = {x.cop[1], i ? x.cop[1] : x.sigOff};
  // Mesas y huecos
  if (!mesher_.create()) return "no hay memoria para construir la ciudad";
  bldOf_ = bigNew<uint32_t>(kNumSectors + 1), bldList_ = bigNew<uint16_t>((size_t)city->nBld), detailOf_ = bigNew<int8_t>((size_t)city->nBld);
  near_ = bigNew<NearSlot>(kNear), detail_ = bigNew<DetailSlot>(kDetail), pose_ = bigNew<Pose>(kPeopleDraw), rc_ = (Recolor(*)[8])host->big(sizeof(Recolor) * 8 * (kPeopleDraw + 80));
  if (!bldOf_ || !bldList_ || !detailOf_ || !near_ || !detail_ || !pose_ || !rc_) return "no hay memoria para la escena";
  for (int i = 0; i < city->nBld; ++i) ++bldOf_[sectorOf(city->bld_[i]) + 1], detailOf_[i] = -1;
  for (int i = 0; i < kNumSectors; ++i) bldOf_[i + 1] += bldOf_[i], nearOf_[i] = -1;
  {
    uint32_t at[kNumSectors];
    memcpy(at, bldOf_, sizeof at);
    for (int i = 0; i < city->nBld; ++i) bldList_[at[sectorOf(city->bld_[i])]++] = (uint16_t)i;
  }
  for (int i = 0; i < kNear; ++i) if (!((new (near_ + i) NearSlot)->mem = (uint8_t*)host->big(kNearBytes))) return "no hay memoria para los sectores";
  for (int i = 0; i < kDetail; ++i) if (!((new (detail_ + i) DetailSlot)->mem = (uint8_t*)host->big(kDetailBytes))) return "no hay memoria para el detalle";
  seen_ = bigNew<Seen>(kSeen), wall_ = bigNew<Wall>(kWalls), shade_ = bigNew<Gfx::Shade>(kShades);
  if (!seen_ || !wall_) return "no hay memoria para la escena";
  for (Batch& q : batch_) if (!(q.s = bigNew<Sprite>(kBatchSprites))) return "no hay memoria para los efectos";
  // Siluetas de toda la ciudad: quedan siempre en memoria
  const int nFar = kNumSectors + city->nBld;
  if (!(far_ = bigNew<Mesh>((size_t)nFar))) return "no hay memoria para la escena";
  farBld_ = far_ + kNumSectors;
  uint8_t* tmp = (uint8_t*)host->big(kNearBytes);
  if (!tmp) return "no hay memoria para la ciudad lejana";
  uint8_t* pool = nullptr;
  uint32_t left = 0;
  for (int i = 0; i < nFar; ++i) {
    new (far_ + i) Mesh;
    mesher_.begin(x.mat);
    i < kNumSectors ? buildFar(mesher_, i) : buildFarBuilding(mesher_, i - kNumSectors);
    if (progress && !(i & 63)) progress(i * 100 / nFar);
    const uint32_t k = mesher_.finish(tmp, kNearBytes, far_[i]);
    if (!k) continue;
    if (k > left) {
      left = std::max<uint32_t>(k, 256 << 10);
      if (!(pool = (uint8_t*)host->big(left))) return "no hay memoria para la ciudad lejana";
      stats.meshBytes += left;
    }
    memcpy(pool, tmp, k);
    const ptrdiff_t d = pool - tmp;
    far_[i].v = (const PVtx*)((const uint8_t*)far_[i].v + d), far_[i].idx += d, far_[i].cl = (const Cluster*)((const uint8_t*)far_[i].cl + d);
    pool += k, left -= k;
  }
  // Formas pequenas: sombras, charcos de luz y barras luminosas
  smallMem_ = (uint8_t*)host->big(24 << 10);
  if (!smallMem_) return "no hay memoria para la escena";
  uint32_t used = 0;
  auto keep = [&](Mesh& m) { used += mesher_.finish(smallMem_ + used, (24 << 10) - used, m); };
  auto disc = [&](Mt t, int seg, uint8_t mid, uint8_t rim) {
    mesher_.begin(x.mat);
    for (int i = 0; i < seg; ++i) { const float a = 2 * PI * (float)i / (float)seg, c = 2 * PI * (float)(i + 1) / (float)seg; const uint8_t ao[3] = {mid, rim, rim}; mesher_.tri(t, {0, 0, 0}, {sinF(a), 0, cosF(a)}, {sinF(c), 0, cosF(c)}, ao); }
  };
  disc(MT_SHADOW, 8, 150, 4), keep(shadowDisc_);
  mesher_.begin(x.mat);
  { const uint8_t in = 170, out = 4; const V3 c[4] = {{-.55f, 0, .7f}, {.55f, 0, .7f}, {.55f, 0, -.7f}, {-.55f, 0, -.7f}}, e[4] = {{-1, 0, 1}, {1, 0, 1}, {1, 0, -1}, {-1, 0, -1}}; const V2 t[4] = {}; const uint8_t A[4] = {in, in, in, in}, B[4] = {out, out, in, in}; mesher_.quad(MT_SHADOW, c[0], c[1], c[2], c[3], t, A); for (int i = 0; i < 4; ++i) mesher_.quad(MT_SHADOW, e[i], e[(i + 1) & 3], c[(i + 1) & 3], c[i], t, B); }
  keep(shadowBox_);
  static const Mt P[4] = {MT_GLOWC, MT_GLOWB, MT_GLOWM, MT_GLOWA};
  for (int i = 0; i < 4; ++i) disc(P[i], 8, 150, 2), keep(pool_[i]);
  static const Mt B[8] = {MT_CYAN, MT_MAGENTA, MT_VIOLET, MT_BLUE, MT_AMBER, MT_RED, MT_WHITE, MT_GREEN};
  for (int i = 0; i < 8; ++i) mesher_.begin(x.mat), mesher_.box(B[i], {-.5f, -.5f, 0}, {.5f, .5f, 1}), keep(bar_[i]);
  stats.meshBytes += kNear * kNearBytes + kDetail * kDetailBytes;
  environment(Sky::Night, 0, 0);
  return nullptr;
}

// ---- Luz y atmosfera ------------------------------------------------------------------------------
void Scene::environment(Sky s, float t, int budget) {
  sky = s, time_ = t;
  Environment e;
  e.sunDir = {-.55f, .50f, .38f}, e.sun = {.80f, .42f, .84f}, e.ambient = {.66f, .66f, 1.06f};
  e.fog = {.23f, .13f, .34f}, e.zenith = {.035f, .035f, .12f}, e.cloud = {.34f, .16f, .42f};
  e.fogStart = 70, e.fogEnd = 640, e.cloudCover = .42f, e.night = 1, e.stars = .8f;
  e.discDir = {.35f, .30f, -.88f}, e.disc = {.86f, .80f, 1}, e.discR = .055f;
  switch (s) {
    case Sky::Rain: e.fog = {.15f, .16f, .30f}, e.cloud = {.20f, .20f, .34f}, e.cloudCover = .85f, e.fogStart = 40, e.fogEnd = 430, e.wet = 1, e.stars = 0, e.discR = 0, e.ambient = {.48f, .56f, .88f}, e.sun = {.40f, .36f, .62f}; break;
    case Sky::Dusk: e.fog = {.62f, .28f, .34f}, e.zenith = {.10f, .08f, .28f}, e.cloud = {.95f, .46f, .42f}, e.sun = {1.0f, .52f, .46f}, e.ambient = {.56f, .50f, .80f}, e.sunDir = {-.86f, .26f, -.40f}, e.discDir = {-.80f, .10f, -.55f}, e.disc = {1, .62f, .36f}, e.discR = .10f, e.stars = .2f, e.night = .85f, e.fogEnd = 760; break;
    case Sky::Fog: e.fog = {.22f, .24f, .36f}, e.cloud = {.26f, .28f, .40f}, e.cloudCover = 1, e.fogStart = 14, e.fogEnd = 210, e.stars = 0, e.discR = 0, e.ambient = {.56f, .60f, .86f}; break;
    default: break;
  }
  e.fogStart *= haze, e.fogEnd *= haze;
  // Los grupos de ventanas respiran muy despacio; un neon viejo falla de vez en cuando
  for (int i = 0; i < kGlowGroups; ++i) e.glow[i] = .92f + .08f * sinF(t * .11f + (float)i * 1.7f);
  gfx_->setEnvironment(e, budget);
}
// ---- Construccion en segundo plano --------------------------------------------------------------------
void Scene::buildNear(NearSlot& n) {
  const int s = n.sector;
  uint32_t at = 0;
  const uint32_t b0 = bldOf_[s], b1 = bldOf_[s + 1], p0 = city->propOf_[s], p1 = city->propOf_[s + 1];
  n.nbld = (int)(b1 - b0), n.nprop = (int)(p1 - p0);
  n.bld = (Mesh*)n.mem, at = (uint32_t)((sizeof(Mesh) * (size_t)n.nbld + 15) & ~15u);
  n.prop = (Prop1*)(n.mem + at), at += (uint32_t)((sizeof(Prop1) * (size_t)n.nprop + 15) & ~15u);
  for (int i = 0; i < n.nprop; ++i) {
    const Prop& p = city->prop_[p0 + (uint32_t)i];
    const float x = p.x * (1 / 32.f), z = p.z * (1 / 32.f);
    const uint8_t g = city->cell(x, z);
    const auto [sn, cs] = sinCos(p.yaw * (2 * PI / 256));
    n.prop[i] = {x, city->terrain(x, z) + (raised(g) ? kCurb : 0), z, sn, cs, p.scale * (1 / 64.f), p.kind, p.variant, {}};
  }
  at += buildPaving(extra_->mat, s, n.mem + at, kNearBytes - at, n.pave);
  mesher_.begin(extra_->mat);
  buildGround(mesher_, s, n.hills);
  at += mesher_.finish(n.mem + at, kNearBytes - at, n.ground);
  for (int i = 0; i < n.nbld; ++i) {
    mesher_.begin(extra_->mat);
    buildBuilding(mesher_, bldList_[b0 + (uint32_t)i], 1);
    const uint32_t k = mesher_.finish(n.mem + at, kNearBytes - at, n.bld[i]);
    if (!k) ++stats.late;
    at += k;
  }
}
bool Scene::build() {
  if (!host->lock(false)) return true;  // ya hay otra tarea construyendo
  const bool did = buildOne();
  return host->unlock(), did;
}
bool Scene::buildOne() {
  // Lo mas urgente primero, sea sector o detalle de un edificio
  NearSlot* a = nullptr;
  DetailSlot* d = nullptr;
  int left = 0;
  for (int i = 0; i < kNear; ++i) if (near_[i].state.load(std::memory_order_acquire) == 1) { ++left; if (!a || near_[i].urgency < a->urgency) a = near_ + i; }
  for (int i = 0; i < kDetail; ++i) if (detail_[i].state.load(std::memory_order_acquire) == 1) { ++left; if (!d || detail_[i].urgency < d->urgency) d = detail_ + i; }
  stats.pending = left;
  if (!a && !d) return false;
  if (d && (!a || d->urgency < a->urgency)) {
    mesher_.begin(extra_->mat);
    buildBuilding(mesher_, d->building, 0);
    if (!mesher_.finish(d->mem, kDetailBytes, d->mesh)) ++stats.late;
    d->state.store(2, std::memory_order_release);
  } else {
    buildNear(*a);
    a->state.store(2, std::memory_order_release);
  }
  ++stats.built;
  return true;
}
bool Scene::warm(V3 at, int budget) {
  Camera c;
  c.eye = at + V3{0, 3, 0}, c.at = at + V3{0, 3, 1};
  frame(c, 0);
  host->lock(true);
  bool done = false;
  for (int i = 0; i < budget && !done; ++i) done = !buildOne();
  return host->unlock(), done;
}

// ---- Imagen ------------------------------------------------------------------------------------------------
M4 Scene::place(const Building& b) const {
  M4 m;
  m.m[0] = b.c, m.m[2] = -b.s, m.m[8] = b.s, m.m[10] = b.c, m.m[12] = b.x, m.m[14] = b.z;
  return m;
}
void Scene::frame(const Camera& c, float dt) {
  cam_ = c, time_ += dt, ++frame_;
  look_ = norm(c.at - c.eye), right_ = norm(cross(look_, V3{0, 1, 0})), up_ = cross(right_, look_), focal_ = kH * .5f / tanf(c.fovY * PI / 360);
  npose_ = 0, nlight_ = 0, nlamp_ = 0;
  for (Batch& b : batch_) b.n = 0;
  stats.near = stats.details = stats.props = stats.hidden = 0;
  gfx_->setScroll(time_ * .010f, time_ * .016f);
  gfx_->beginFrame(c);
  // Sectores por distancia
  const float reach = c.zFar;
  const int si = (int)clampf(c.eye.x / kSector, 0, 15), sj = (int)clampf(c.eye.z / kSector, 0, 15), R = (int)(reach / kSector) + 1;
  struct S { int16_t s; float d; } list[kNumSectors];
  int n = 0;
  for (int j = std::max(0, sj - R); j <= std::min(15, sj + R); ++j)
    for (int i = std::max(0, si - R); i <= std::min(15, si + R); ++i) {
      const float dx = c.eye.x - clampf(c.eye.x, (float)i * kSector, (float)(i + 1) * kSector), dz = c.eye.z - clampf(c.eye.z, (float)j * kSector, (float)(j + 1) * kSector), d = sqrtf(dx * dx + dz * dz);
      if (d < reach) list[n++] = {(int16_t)(j * kSectors + i), d};
    }
  std::sort(list, list + n, [](const S& a, const S& b) { return a.d < b.d; });
  // Pide los que faltan. Los que quedan detras de la camara tambien, con menos prisa: al girar ya estan
  const float want = 200 * detail;
  for (int i = 0; i < n && list[i].d < want + 40; ++i) {
    const int s = list[i].s;
    const V3 mid{(float)(s % kSectors) * kSector + 64, c.eye.y, (float)(s / kSectors) * kSector + 64};
    const float ahead = dot(norm(mid - c.eye), look_), urgency = list[i].d + (ahead < 0 ? 60 : 0);
    const bool hills = list[i].d < 90;
    int k = nearOf_[s];
    if (k >= 0) {
      NearSlot& q = near_[k];
      q.used = frame_, q.urgency = urgency;
      if (hills && !q.hills && s < 5 * kSectors && q.state.load(std::memory_order_acquire) == 2) q.hills = true, q.state.store(1, std::memory_order_release);  // el monte, con mas detalle
      continue;
    }
    if (list[i].d > want) continue;
    int best = -1;
    uint32_t old = frame_ - 2;
    for (int j = 0; j < kNear; ++j) {
      const NearSlot& q = near_[j];
      if (q.state.load(std::memory_order_acquire) == 1 && q.sector >= 0 && q.used + 40 > frame_) continue;
      if (q.sector < 0) { best = j; break; }
      if (q.used < old && q.state.load(std::memory_order_acquire) == 2) old = q.used, best = j;
    }
    if (best < 0) break;
    NearSlot& q = near_[best];
    if (q.sector >= 0) nearOf_[q.sector] = -1;
    q.sector = (int16_t)s, q.used = frame_, q.urgency = urgency, q.hills = hills, nearOf_[s] = (int16_t)best;
    q.state.store(1, std::memory_order_release);
  }
  int16_t order[kNumSectors];
  for (int i = 0; i < n; ++i) order[i] = list[i].s, drawSector(list[i].s, list[i].d);
  drawBuildings(order, n);
}
// Las ocho esquinas de una caja girada, en la pantalla: 0..3 arriba y 4..7 abajo, en vuelta. ok = false si alguna queda detras
template <class F>
void Scene::corners(V3 base, V3 ax, V3 az, float h, F&& f, bool& ok) const {
  const V3 d = base - cam_.eye;
  const float c[3] = {dot(d, right_), dot(d, up_), dot(d, look_)}, u[3] = {dot(ax, right_), dot(ax, up_), dot(ax, look_)}, v[3] = {dot(az, right_), dot(az, up_), dot(az, look_)}, t[3] = {right_.y * h, up_.y * h, look_.y * h};
  if (c[2] - fabsf(u[2]) - fabsf(v[2]) - maxF2(0, -t[2]) < 1) { ok = false; return; }
  static const float SU[4] = {-1, 1, 1, -1}, SV[4] = {-1, -1, 1, 1};
  for (int k = 0; k < 4; ++k) {
    const float x = c[0] + SU[k] * u[0] + SV[k] * v[0], y = c[1] + SU[k] * u[1] + SV[k] * v[1], w = c[2] + SU[k] * u[2] + SV[k] * v[2], lo = focal_ / w, hi = focal_ / (w + t[2]);
    f(k, kW * .5f + (x + t[0]) * hi, kH * .5f - (y + t[1]) * hi), f(k + 4, kW * .5f + x * lo, kH * .5f - y * lo);
  }
}
// Hasta que fila tapa una caja en cada columna de 4 pixeles. Si parte de ella queda detras de la camara, se recorta: el
// edificio que se tiene al lado es el que mas tapa.
bool Scene::silhouette(V3 base, V3 ax, V3 az, float h, int& c0, int& c1, int16_t* top) const {
  constexpr float NEAR = .6f;
  const V3 d = base - cam_.eye;
  const float c[3] = {dot(d, right_), dot(d, up_), dot(d, look_)}, u[3] = {dot(ax, right_), dot(ax, up_), dot(ax, look_)}, v[3] = {dot(az, right_), dot(az, up_), dot(az, look_)}, t[3] = {right_.y * h, up_.y * h, look_.y * h};
  static const float SU[4] = {-1, 1, 1, -1}, SV[4] = {-1, -1, 1, 1};
  float X[2][6], Y[2][6];
  int n[2] = {0, 0};
  for (int f = 0; f < 2; ++f) {  // 0 tejado, 1 suelo
    float P[4][3];
    for (int k = 0; k < 4; ++k) for (int q = 0; q < 3; ++q) P[k][q] = c[q] + SU[k] * u[q] + SV[k] * v[q] + (f ? 0 : t[q]);
    for (int k = 0; k < 4; ++k) {
      const float *a = P[k], *b = P[(k + 1) & 3];
      if (a[2] >= NEAR) { const float w = focal_ / a[2]; X[f][n[f]] = kW * .5f + a[0] * w, Y[f][n[f]++] = kH * .5f - a[1] * w; }
      if ((a[2] >= NEAR) != (b[2] >= NEAR)) { const float m = (NEAR - a[2]) / (b[2] - a[2]), w = focal_ / NEAR; X[f][n[f]] = kW * .5f + (a[0] + (b[0] - a[0]) * m) * w, Y[f][n[f]++] = kH * .5f - (a[1] + (b[1] - a[1]) * m) * w; }
    }
    if (n[f] < 3) return false;
  }
  float lo = -1e9f, hi = 1e9f;
  for (int f = 0; f < 2; ++f) {
    float l = 1e9f, r = -1e9f;
    for (int k = 0; k < n[f]; ++k) l = minF2(l, X[f][k]), r = maxF2(r, X[f][k]);
    lo = maxF2(lo, l), hi = minF2(hi, r);
  }
  c0 = (int)clampf(ceilf(lo * .25f), 0, kCols), c1 = (int)clampf(floorf(hi * .25f), 0, kCols) - 1;
  for (int k = c0; k <= c1; ++k) {
    float low = -1e9f;
    for (int q = 0; q < 2; ++q) {  // en cada orilla de la columna, la arista mas alta; de las dos orillas, la mas baja
      const float at = (float)(k + q) * 4;
      float y = 1e9f;
      for (int i = 0; i < n[0]; ++i) {
        const int j = i + 1 < n[0] ? i + 1 : 0;
        const float p = minF2(X[0][i], X[0][j]), r = maxF2(X[0][i], X[0][j]);
        if (at < p || at > r || r - p < .01f) continue;
        y = minF2(y, Y[0][i] + (Y[0][j] - Y[0][i]) * (at - X[0][i]) / (X[0][j] - X[0][i]));
      }
      low = maxF2(low, y);
    }
    top[k] = low > 30000 ? (int16_t)32767 : (int16_t)ceilf(maxF2(low, -30000));
  }
  return c0 <= c1;
}
void Scene::drawBuildings(const int16_t* sector, int n) {
  Gfx& g = *gfx_;
  const V3 e = cam_.eye;
  int m = 0;
  for (int i = 0; i < n; ++i) {
    const int s = sector[i];
    const NearSlot* q = nearOf_[s] >= 0 ? near_ + nearOf_[s] : nullptr;
    const bool close = q && q->state.load(std::memory_order_acquire) == 2;
    for (uint32_t k = bldOf_[s]; k < bldOf_[s + 1] && m < kSeen; ++k) {
      const int id = bldList_[k];
      const Building& b = city->bld_[id];
      const float r = b.radius(), dx = b.x - e.x, dz = b.z - e.z, H = buildingHeight(b);
      if (!g.visible({b.x, b.y + H * .5f, b.z}, r + H * .5f)) continue;
      seen_[m++] = {sqrtf(dx * dx + dz * dz) - r, (int16_t)id, (int16_t)(close ? (int)(k - bldOf_[s]) : -1)};
    }
  }
  std::sort(seen_, seen_ + m, [](const Seen& a, const Seen& b) { return a.near < b.near; });
  int16_t horizon[kCols];
  for (int16_t& h : horizon) h = 32767;
  int waiting = 0, shades = 0;
  const float level = sqrtf(look_.x * look_.x + look_.z * look_.z);
  float next = 1e9f;                             // el muro en espera que antes queda por delante
  for (int i = 0; i < m; ++i) {
    const Seen& a = seen_[i];
    const Building& b = city->bld_[a.id];
    // Lo que ya queda entero por delante de este edificio levanta el horizonte
    const bool due = next <= a.near;
    if (due) next = 1e9f;
    for (int k = 0; due && k < waiting;) {
      Wall& w = wall_[k];
      if (w.far > a.near) { next = minF2(next, w.far), ++k; continue; }
      for (int c = w.c0; c <= w.c1; ++c) horizon[c] = std::min(horizon[c], w.top[c]);
      if (k != --waiting) w = wall_[waiting];
    }
    const float H = buildingHeight(b), R = b.radius(), hw = b.w() * .5f + 1.6f, hd = b.d() * .5f + 1.6f;
    int bottom = 32767;
    if (occlude) {
      int8_t known[kShades];                       // de cada edificio cercano: 1 lo tiene detras, 0 no, -1 sin mirar
      memset(known, -1, sizeof known);
      auto behind = [&](int k) {
        if (known[k] < 0) {
          const Gfx::Shade& q = shade_[k];
          const float cu = fabsf(b.c * q.ux - b.s * q.uz), cv = fabsf(b.s * q.ux + b.c * q.uz);
          known[k] = q.behind(b.x, b.z, hw * cu + hd * cv, hw * cv + hd * cu);
        }
        return known[k] == 1;
      };
      // Primero, una prueba barata con el cilindro que lo contiene: casi todos los tapados caen aqui
      const float r2 = R + 2.3f, dx = b.x - e.x, dz = b.z - e.z, yt = b.y + H + 2.5f - e.y, yb = b.y - 2 - e.y, f = dx * look_.x + dz * look_.z, s = dx * right_.x + dz * right_.z;
      const float u0 = f - r2 * level, u1 = f + r2 * level, w0 = u0 + minF2(yt * look_.y, yb * look_.y), w1 = u1 + maxF2(yt * look_.y, yb * look_.y);
      if (level > .3f && w0 > 1) {
        const float lo = s - r2, hi = s + r2, g0 = (level * yt - look_.y / level * u0) / (u0 + yt * look_.y), g1 = (level * yt - look_.y / level * u1) / (u1 + yt * look_.y);
        const int c0 = std::max(0, (int)floorf((kW * .5f + lo * focal_ / (lo < 0 ? w0 : w1)) * .25f)), c1 = std::min(kCols - 1, (int)floorf((kW * .5f + hi * focal_ / (hi > 0 ? w0 : w1)) * .25f)), t = (int)(kH * .5f - maxF2(g0, g1) * focal_) - 2;
        int c = c0;
        for (; c <= c1; ++c) {
          if (horizon[c] <= t) continue;
          int k = 0;
          while (k < shades && !(shade_[k].top[c] <= t && behind(k))) ++k;
          if (k == shades) break;
        }
        if (c > c1) { ++stats.hidden; continue; }
      }
      // Despues, su caja exacta, con margen para rotulos y cornisas
      float x0 = 1e9f, x1 = -1e9f, top = 1e9f;
      bool ok = true;
      corners({b.x, b.y - 2, b.z}, {b.c * hw, 0, -b.s * hw}, {b.s * hd, 0, b.c * hd}, H + 4.5f, [&](int, float x, float y) { x0 = minF2(x0, x), x1 = maxF2(x1, x), top = minF2(top, y); }, ok);
      if (ok) {
        const int c0 = std::max(0, (int)floorf(x0 * .25f)), c1 = std::min(kCols - 1, (int)floorf(x1 * .25f)), t = (int)top - 1;
        bottom = -1;  // la columna menos tapada decide desde que fila no se ve nada
        for (int c = c0; c <= c1; ++c) { int h = horizon[c]; for (int k = 0; k < shades; ++k) if (shade_[k].top[c] < h && behind(k)) h = shade_[k].top[c]; bottom = std::max(bottom, h); }
        if (bottom <= t) { ++stats.hidden; continue; }
      }
    }
    drawBuilding(a.id, a.slot >= 0 ? near_[nearOf_[sectorOf(b)]].bld + a.slot : nullptr, maxF2(0, a.near), bottom);
    // Y ahora tapa el. De cerca, cada uno de sus volumenes; de lejos basta el mayor
    if (a.near > 330 || H < 6 || e.y > b.y + H || !occlude) continue;
    int nb;
    const Box* x = city->boxes(a.id, nb);
    float area = 0;
    Wall* w = nullptr;
    for (int k = 0; k < nb; ++k) {
      const Box& o = x[k];
      const float s = (o.x1 - o.x0 + o.z1 - o.z0) * (o.y1 - maxF2(o.y0, b.y));
      if (o.y0 >= b.y + .3f || o.y1 < e.y + .5f || s < 60) continue;  // macizo desde el suelo: por un soportal se ve lo de detras
      const bool front = shades < kShades && a.near < 120, best = s > area;
      if (!front && !best) continue;
      const float w2 = (o.x1 - o.x0) * .5f - .1f, d2 = (o.z1 - o.z0) * .5f - .1f, base = b.y - 3;
      const V3 mid = b.world({(o.x0 + o.x1) * .5f, base, (o.z0 + o.z1) * .5f});
      Gfx::Shade sh;
      sh.x = mid.x, sh.z = mid.z, sh.ux = b.c, sh.uz = -b.s, sh.hx = w2, sh.hz = d2, sh.look(e);
      if (!sh.sx && !sh.sz) continue;              // la camara esta dentro de su planta
      int c0, c1;
      if (!silhouette(mid, {b.c * w2, 0, -b.s * w2}, {b.s * d2, 0, b.c * d2}, o.y1 - .1f - base, c0, c1, sh.top)) continue;
      if (best && waiting < kWalls) area = s, w = wall_ + waiting, w->c0 = (int16_t)c0, w->c1 = (int16_t)c1, memcpy(w->top + c0, sh.top + c0, (size_t)(c1 - c0 + 1) * 2);
      if (!front) continue;
      Gfx::Shade& q = shade_[shades++];
      q = sh;
      for (int c = 0; c < kCols; ++c) if (c < c0 || c > c1) q.top[c] = 32767;
      g.occluder(q);
    }
    if (!w) continue;
    w->far = a.near + 2 * R;
    next = minF2(next, w->far), ++waiting;
  }
}
void Scene::drawBuilding(int id, const Mesh* close, float dist, int bottom) {
  const Building& b = city->bld_[id];
  const M4 w = place(b);
  const Mesh* use = close && close->ncl && dist < 130 * detail ? close : farBld_ + id;
  const float near = (38 + buildingHeight(b) * .12f) * detail;
  if (close && close->ncl && dist < near + 8) {
    const int k = detailOf_[id];
    if (k < 0 && dist < near) {
      int best = -1;
      uint32_t old = frame_ - 2;
      for (int j = 0; j < kDetail; ++j) {
        const DetailSlot& t = detail_[j];
        if (t.building < 0) { best = j; break; }
        if (t.state.load(std::memory_order_acquire) == 1) continue;
        if (t.used < old) old = t.used, best = j;
      }
      if (best >= 0) {
        DetailSlot& t = detail_[best];
        if (t.building >= 0) detailOf_[t.building] = -1;
        t.building = (int16_t)id, t.used = frame_, t.urgency = dist, detailOf_[id] = (int8_t)best;
        t.state.store(1, std::memory_order_release);
      }
    } else if (k >= 0) {
      DetailSlot& t = detail_[k];
      t.used = frame_, t.urgency = dist;
      if (t.state.load(std::memory_order_acquire) == 2 && t.mesh.ncl) use = &t.mesh, ++stats.details;
    }
  }
  if (use->ncl) gfx_->drawAbove(*use, w, dist, bottom);
}
void Scene::drawSector(int s, float d) {
  Gfx& g = *gfx_;
  const float X = (float)(s % kSectors * kSector), Z = (float)(s / kSectors * kSector);
  const M4 at = translate({X, 0, Z});
  NearSlot* q = nearOf_[s] >= 0 ? near_ + nearOf_[s] : nullptr;
  if (!q || q->state.load(std::memory_order_acquire) != 2) {
    if (far_[s].ncl) g.draw(far_[s], at, nullptr, true);
    return;
  }
  ++stats.near;
  if (q->pave.ncl) g.draw(q->pave, at, nullptr, true);
  if (q->ground.ncl) g.draw(q->ground, at, nullptr, true);
  const V3 e = cam_.eye;
  // Mobiliario
  static const uint8_t kHalo[4] = {FP_CYAN, FP_WHITE, FP_PINK, FP_AMBER};
  for (int i = 0; i < q->nprop; ++i) {
    const Prop1& p = q->prop[i];
    const PropInfo& I = kProp[p.kind];
    const float dx = p.x - e.x, dz = p.z - e.z, d2 = dx * dx + dz * dz, far = I.draw * (d < 1 ? 1 : detail);
    if (d2 > far * far) continue;
    const PropKind k = (PropKind)p.kind;
    const float dist = sqrtf(d2);
    if (k == PropKind::Lamp) {
      const V3 head{p.x + p.s * .95f, p.y + 5.4f, p.z + p.c * .95f};
      if (dist < 34 && nlamp_ < 24) lampNear_[nlamp_++] = {head.x, p.y, head.z};
      const int v = p.variant & 3;
      if (dist < 40) { M4 w = translate({p.x + p.s * 1.6f, p.y + .05f, p.z + p.c * 1.6f}) * scale({4.6f, 1, 4.6f}); g.draw(pool_[v], w, nullptr); }
      const float r = .75f + dist * .006f;
      sprite(FX_GLOW, (FxPal)kHalo[v], {head.x, head.y - r, head.z}, r, 2 * r, .75f * (1 - dist / far));
    }
    if (!g.visible({p.x, p.y + I.height * .5f, p.z}, I.height * .5f + 1.2f)) continue;
    M4 w;
    w.m[0] = p.c * p.scale, w.m[2] = -p.s * p.scale, w.m[5] = p.scale, w.m[8] = p.s * p.scale, w.m[10] = p.c * p.scale, w.m[12] = p.x, w.m[13] = p.y, w.m[14] = p.z;
    const ObjSet& o = *props_[p.kind][p.variant & 7];
    const Mesh& m = o.pick(dist / detail);
    if (k == PropKind::Signal) g.draw(m, w, nullptr, false, sig_[(int)(time_ / 9 + p.x * .01f) & 1], 3);
    else g.draw(m, w, nullptr, false, nullptr, 0, k == PropKind::HoloAd ? 0 : dist < 30 ? 26 : 0);
    ++stats.props;
  }
}
int Scene::glowAt(V3 p) const {
  float k = 0;
  for (int i = 0; i < nlamp_; ++i) { const float a = lampNear_[i].x - p.x, b = lampNear_[i].z - p.z, d2 = a * a + b * b; if (d2 < 64) k = maxF2(k, 60 * (1 - d2 / 64)); }
  for (int i = 0; i < nlight_; ++i) { const V3 v = light_[i].p - p; const float d2 = dot(v, v), r2 = light_[i].r * light_[i].r; if (d2 < r2) k += light_[i].power * 130 * (1 - d2 / r2); }
  return (int)minF2(k, 190);
}
void Scene::light(V3 p, float r, float power) { if (nlight_ < kLights) light_[nlight_++] = {p, r, power}; }
void Scene::person(const M4& w, const Joints& j, const Outfit& o, int gn, bool flash) {
  if (npose_ == kPeopleDraw) return;
  const V3 p = w.pos();
  if (!gfx_->visible(p + V3{0, .9f, 0}, 1.4f)) return;
  const float d = len(p - cam_.eye);
  Pose& s = pose_[npose_];
  s = solvePose(j);
  Recolor* r = rc_[npose_++];
  const Extra& x = *extra_;
  r[0] = {x.skin[0], x.skin[o.skin % 6]}, r[1] = {x.face[0], x.face[o.skin % 6]}, r[2] = {x.top[0], x.top[o.top % 14]}, r[3] = {x.bottom[0], x.bottom[o.bottom % 8]}, r[4] = {x.hair[0], x.hair[o.hair % 8]}, r[5] = {x.shoe[0], x.shoe[o.shoe % 4]}, r[6] = {x.mat[MT_CYAN].pal, x.mat[MT_CYAN + (o.glow & 7)].pal};
  const int boost = 58 + glowAt(p) + (flash ? 90 : 0);
  gfx_->draw(d > 28 * detail ? *farPerson_->lod[0] : people_[o.body & 7]->pick(d < 4 ? d : d / detail), w, s.bone, false, r, 7, boost);
  if (gn > 0 && gn < kGuns && d < 32) { static const M4 grip = gunGrip(); gfx_->draw(guns_[gn]->pick(d), w * s.bone[B_HAND_R] * grip, nullptr, false, nullptr, 0, boost); }
}
void Scene::car(const M4& w, const CarView& v) {
  const V3 p = w.pos();
  const CarInfo& I = kCar[(int)v.kind];
  if (!gfx_->visible(p + V3{0, .8f, 0}, I.length * .62f)) return;
  const float d = len(p - cam_.eye);
  const ObjSet& o = *cars_[(int)v.kind];
  if (npose_ >= kPeopleDraw + 79) return;
  static int slot = 0;
  Recolor* r = rc_[kPeopleDraw + (slot = (slot + 1) % 80)];
  const Extra& x = *extra_;
  int n = 0;
  r[n++] = {x.paint[0], v.state == 3 ? x.scorched : x.paint[v.paint % 12]};
  if (v.kind == Car::Patrol) { const int b = v.siren && v.state < 3 ? (int)(time_ * 5) & 1 : -1; r[n++] = {x.cop[0], b == 0 ? x.cop[0] : x.sigOff}, r[n++] = {x.cop[1], b == 1 ? x.cop[1] : x.sigOff}; }
  if (v.state == 3) for (int i = 0; i < 6 && n < 7; ++i) { static const Mt L[6] = {MT_WHITE, MT_RED, MT_CYAN, MT_MAGENTA, MT_BLUE, MT_AMBER}; r[n++] = {x.mat[L[i]].pal, x.dead}; }
  const M4 body = w * rotX(v.pitch) * rotZ(v.roll);
  const int boost = 20 + glowAt(p + V3{0, .6f, 0});
  const Mesh& m = o.pick(d / detail);
  gfx_->draw(m, body, nullptr, false, r, n, boost);
  if (&m != o.lod[2] && v.state != 3) {
    const ObjSet& wh = *wheels_[I.engine == 3 ? 2 : I.engine == 2 ? 1 : 0];
    const Mesh& wm = wh.pick(d);
    const M4 floor = w * rotX(v.tiltP) * rotZ(v.tiltR);  // las ruedas pisan el suelo aunque la carroceria cabecee
    const M4 sp = rotX(v.spin) * scale({I.engine == 3 ? .5f : .7f, I.wheel, I.wheel});
    for (int i = 0; i < (I.engine == 3 ? 2 : 4); ++i) {
      const bool front = I.engine == 3 ? i == 0 : i < 2, left = i & 1;
      M4 q = floor * translate({I.engine == 3 ? 0 : left ? I.wheelX : -I.wheelX, I.wheel, front ? I.frontZ : I.rearZ});
      if (front) q = q * rotY(v.steer);
      if (I.engine != 3 && !left) q = q * rotY(PI);
      gfx_->draw(wm, q * (I.engine != 3 && !left ? rotX(-2 * v.spin) * sp : sp), nullptr, false, nullptr, 0, boost);
    }
  }
  if (v.lights && v.state < 3) {  // faros y pilotos: destello y, si esta cerca, charco de luz delante
    const V3 f = w.dir({0, 0, 1}), side = w.dir({1, 0, 0}), h = w.point({0, I.wheel + .32f, I.length / 2}), t = w.point({0, I.wheel + .42f, -I.length / 2});
    const V3 to = norm(cam_.eye - p);
    const float a = dot(to, f), s = I.engine == 3 ? 0 : I.width * .34f, k = .34f + d * .009f;
    if (a > .05f) for (int i = -1; i <= 1; i += 2) { sprite(FX_GLOW, FP_WHITE, h + side * (s * (float)i) - V3{0, k, 0}, k, 2 * k, minF2(1, a * 1.2f)); if (s == 0) break; }
    if (a < .1f) for (int i = -1; i <= 1; i += 2) { sprite(FX_GLOW, FP_PINK, t + side * (s * (float)i) - V3{0, k * .7f, 0}, k * .7f, 1.4f * k, v.brakes ? .9f : .45f); if (s == 0) break; }
    if (d < 46) gfx_->draw(pool_[1], w * translate({0, .07f, I.length / 2 + 4.4f}) * scale({2.3f, 1, 5.2f}));
  }
}
void Scene::gun(Gun g, const M4& w) { const V3 p = w.pos(); if (gfx_->visible(p, .8f)) gfx_->draw(guns_[(int)g]->pick(len(p - cam_.eye)), w, nullptr, false, nullptr, 0, 90); }
void Scene::item(int kind, const M4& w) { const V3 p = w.pos(); if (gfx_->visible(p, kind == 4 ? 27 : 1.4f)) gfx_->draw(items_[kind]->pick(0), w, nullptr, false, nullptr, 0, 50); }
void Scene::shadow(V3 p, float yaw, float hw, float hl, float k) {
  if (dist2(p, cam_.eye) > 55 * 55 || k < .1f || !gfx_->visible(p, hl)) return;
  const V3 n = city->normal(p.x, p.z);
  M4 m = translate(p + V3{0, .045f, 0}) * rotY(yaw);
  // Se inclina con el terreno para no hundirse en las cuestas
  const V3 f = m.dir({0, 0, 1}), r = m.dir({1, 0, 0});
  m.m[9] = 0, m.m[1] = -(n.x * r.x + n.z * r.z) / n.y, m.m[9] = -(n.x * f.x + n.z * f.z) / n.y;
  gfx_->draw(hl > 1 ? shadowBox_ : shadowDisc_, m * scale({hw, 1, hl}));
}
void Scene::beam(V3 a, V3 b, float w, Mt m) {
  const V3 d = b - a;
  const float l = len(d);
  if (l < .05f || !gfx_->visible((a + b) * .5f, l * .5f)) return;
  const V3 z = d * (1 / l), x = norm(cross(fabsf(z.y) > .95f ? V3{1, 0, 0} : V3{0, 1, 0}, z)), y = cross(z, x);
  M4 q;
  q.m[0] = x.x * w, q.m[1] = x.y * w, q.m[2] = x.z * w, q.m[4] = y.x * w, q.m[5] = y.y * w, q.m[6] = y.z * w, q.m[8] = d.x, q.m[9] = d.y, q.m[10] = d.z, q.m[12] = a.x, q.m[13] = a.y, q.m[14] = a.z;
  gfx_->draw(bar_[m >= MT_CYAN && m <= MT_GREEN ? m - MT_CYAN : 0], q);
}
void Scene::sprite(Fx cell, FxPal pal, V3 base, float hw, float h, float light) {
  Batch& b = batch_[pal];
  if (b.n == kBatchSprites || light < .02f) return;
  const V3 d = base - cam_.eye;
  if (dot(d, look_) < .3f) return;
  b.s[b.n++] = {base, hw, h, (uint8_t)(clampf(light, 0, 1) * 250), (uint8_t)cell, FX_COUNT, 0};
}
void Scene::endFrame() {
  for (int i = 0; i < kBatches; ++i)
    if (batch_[i].n) gfx_->sprites(batch_[i].s, batch_[i].n, extra_->fxTex, extra_->fxPal[i], i <= FP_DARK ? CF_HOLES : CF_LIGHT, i <= FP_DARK ? 30 : 5);
  gfx_->endScene();
}
}  // namespace nr
