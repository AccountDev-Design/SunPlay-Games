#include "scene.h"
#include <cstdio>
#include <new>
namespace lb {
const char* const kMoodName[(int)Mood::Count] = {"manana", "dia", "tarde", "noche", "niebla", "tormenta", "umbria", "pasado", "amanecer"};
static constexpr int kMaxPal = 280, kMaxTris = 13000;

const char* Scene::begin() {
  uint32_t n = 0;
  uint8_t* b = loadFile("comun.gp4", n);
  if (!b) return "no se puede leer comun.gp4";
  if (const char* e = assets.open(b, n)) return e;
  if (assets.extraSize() < sizeof(Extra)) return "comun.gp4 no es de esta versión";
  ex_ = (const Extra*)assets.extra();
  if (ex_->magic != kExtraMagic || assets.bank().npal > kMaxPal) return "comun.gp4 no es de esta versión";
  char t[16];
  auto find = [&](const char* f, int i) { snprintf(t, sizeof t, f, i); return assets.find(t); };
  bool ok = true;
  for (int i = 0; i < W_COUNT; ++i) ok &= (body_[i] = find("p%d", i)) != nullptr, ok &= (head_[i] = find("h%d", i)) != nullptr;
  for (int i = 0; i < F_COUNT; ++i) ok &= (foe_[i] = find("f%d", i)) != nullptr;
  for (int i = 0; i < kProps; ++i) ok &= (prop_[i] = find("o%d", i)) != nullptr;
  ok &= (torchSet_ = assets.find("linterna")) && (caneSet_ = assets.find("baston")) && (beamSet_ = assets.find("haz")) && (shadowSet_ = assets.find("sombra"));
  if (!ok) return "faltan modelos en comun.gp4";
  void* g = host->fast(sizeof(Gfx));                                       // tiene operaciones atomicas: memoria interna
  GfxBuffers q;
  q.work = host->work(), q.scratch = (uint8_t*)host->fast(Gfx::kScratch * Gfx::kCores), q.lut = (uint16_t*)host->big((size_t)kMaxPal * kColors * kLevels * 2);
  q.tris = (STri*)host->big((size_t)kMaxTris * sizeof(STri)), q.maxTris = kMaxTris, q.tables = host->big(Gfx::tablesSize());
  if (!color) color = (uint16_t*)host->big((size_t)(kW * kH) * 2);
  q.color = color;
  spr_ = bigNew<Sprite>(kSprites), batch_ = bigNew<Batch>(kBatches), pose_ = (M4(*)[16])host->big(sizeof(M4) * 16 * kPoses), shadowMap_ = bigNew<uint16_t>(Gfx::kShadowMap * Gfx::kShadowMap), fxMem_ = bigNew<Spark>(kFx);
  if (!g || !q.work || !q.scratch || !q.lut || !q.tris || !q.tables || !color || !spr_ || !batch_ || !pose_ || !shadowMap_ || !fxMem_) return "no hay memoria para el motor";
  fx_ = {fxMem_, (size_t)kFx};
  gfx_ = new (g) Gfx;
  if (!gfx_->begin(kW, kH, assets.bank(), q, 6)) return "no arranca el motor";
  if (uint8_t* tr = (uint8_t*)host->big(8 * 2 * 64)) gfx_->trim(ex_->fxTex, 8, tr);
  world->mats = ex_->ground;
  env_ = target_ = from_ = preset(Mood::Day), gfx_->setEnvironment(env_);
  return nullptr;
}

// ---- Ambiente -----------------------------------------------------------------------------------------------------
Environment Scene::preset(Mood m) {
  Environment e;
  e.discR = 0, e.stars = 0;
  auto night = [&] { e.night = 1, e.ambGain = .80f, e.sunGain = .15f, e.sunDir = {.35f, .75f, -.45f}, e.sun = {1.28f, 1.16f, .92f}, e.discDir = {.35f, .42f, -.75f}, e.disc = {.86f, .88f, .80f}, e.discR = .026f; };
  switch (m) {
    case Mood::Morning: e.fogMax = .80f, e.sun = {1.0f, .86f, .66f}, e.ambient = {.42f, .46f, .52f}, e.fog = {.74f, .74f, .72f}, e.zenith = {.40f, .52f, .66f}, e.sunDir = {-.7f, .42f, .35f}, e.fogStart = 30, e.fogEnd = 330, e.cloudCover = .5f; break;
    case Mood::Day: e.fogMax = .80f, e.sun = {.86f, .82f, .74f}, e.ambient = {.44f, .48f, .54f}, e.fog = {.66f, .69f, .71f}, e.zenith = {.42f, .50f, .58f}, e.cloud = {.86f, .87f, .88f}, e.sunDir = {.45f, .72f, .30f}, e.fogStart = 40, e.fogEnd = 400, e.cloudCover = .72f; break;
    case Mood::Dusk: e.fogMax = .74f, e.sun = {1.02f, .58f, .30f}, e.ambient = {.30f, .29f, .40f}, e.fog = {.66f, .44f, .34f}, e.zenith = {.20f, .20f, .36f}, e.cloud = {.62f, .40f, .38f}, e.sunDir = {.85f, .20f, .25f}, e.fogStart = 30, e.fogEnd = 340, e.cloudCover = .55f, e.night = .45f, e.discDir = {.85f, .10f, .25f}, e.disc = {1, .72f, .42f}, e.discR = .04f; break;
    case Mood::Night: night(), e.ambient = {.215f, .275f, .420f}, e.fog = {.055f, .078f, .125f}, e.zenith = {.012f, .018f, .045f}, e.cloud = {.09f, .11f, .16f}, e.fogStart = 10, e.fogEnd = 105, e.stars = .9f, e.cloudCover = .45f; break;
    case Mood::Fog: night(), e.ambient = {.215f, .260f, .350f}, e.fog = {.095f, .118f, .152f}, e.zenith = {.035f, .045f, .065f}, e.cloud = {.09f, .11f, .14f}, e.fogStart = 2, e.fogEnd = 42, e.cloudCover = .9f, e.discR = 0; break;
    case Mood::Storm: night(), e.ambient = {.180f, .225f, .345f}, e.fog = {.055f, .068f, .100f}, e.zenith = {.012f, .015f, .028f}, e.cloud = {.10f, .11f, .14f}, e.fogStart = 6, e.fogEnd = 70, e.cloudCover = 1, e.discR = 0, e.wet = 1; break;
    case Mood::Shade: night(), e.ambient = {.205f, .180f, .300f}, e.fog = {.048f, .034f, .070f}, e.zenith = {.010f, .004f, .016f}, e.cloud = {.10f, .05f, .12f}, e.fogStart = 4, e.fogEnd = 52, e.cloudCover = .8f, e.discR = 0; break;
    case Mood::Past: night(), e.ambient = {.250f, .220f, .250f}, e.fog = {.090f, .080f, .110f}, e.zenith = {.030f, .030f, .070f}, e.sun = {1.20f, .92f, .58f}, e.fogStart = 14, e.fogEnd = 120, e.stars = 1, e.cloudCover = .2f; break;
    case Mood::Dawn: e.sun = {1.06f, .78f, .52f}, e.ambient = {.40f, .42f, .52f}, e.fog = {.80f, .64f, .54f}, e.zenith = {.34f, .44f, .64f}, e.cloud = {1, .72f, .56f}, e.sunDir = {-.86f, .22f, .30f}, e.fogStart = 40, e.fogEnd = 420, e.cloudCover = .42f, e.night = .12f, e.discDir = {-.86f, .10f, .30f}, e.disc = {1, .90f, .70f}, e.discR = .045f; break;
    default: break;
  }
  return e;
}
void Scene::mood(Mood m, float s) {
  to_ = m, from_ = env_, target_ = preset(m), blendT_ = s, blend_ = s > 0 ? 0 : 1;
  if (s <= 0) { const float w = env_.wet; env_ = target_, env_.wet = target_.wet > 0 ? target_.wet : w * 0, gfx_->setEnvironment(env_); }
}
static Environment lerpEnv(const Environment& a, const Environment& b, float t) {
  Environment e = b;
  e.sunDir = lerp(a.sunDir, b.sunDir, t), e.sun = lerp(a.sun, b.sun, t), e.ambient = lerp(a.ambient, b.ambient, t), e.fog = lerp(a.fog, b.fog, t), e.zenith = lerp(a.zenith, b.zenith, t), e.cloud = lerp(a.cloud, b.cloud, t);
  e.fogStart = mix(a.fogStart, b.fogStart, t), e.fogEnd = mix(a.fogEnd, b.fogEnd, t), e.cloudCover = mix(a.cloudCover, b.cloudCover, t), e.night = mix(a.night, b.night, t), e.ambGain = mix(a.ambGain, b.ambGain, t), e.sunGain = mix(a.sunGain, b.sunGain, t);
  e.stars = mix(a.stars, b.stars, t), e.wet = mix(a.wet, b.wet, t), e.discR = t < .5f ? a.discR : b.discR, e.discDir = t < .5f ? a.discDir : b.discDir, e.disc = t < .5f ? a.disc : b.disc;
  return e;
}
void Scene::update(float dt, bool still) {
  time_ += dt;
  rain = approach(rain, rainWant, dt * .25f), fogK = approach(fogK, fogWant, dt * .22f);
  flash = approach(flash, 0, dt * 3.2f);
  if (blend_ < 1) blend_ = minF2(1, blend_ + dt / maxF2(blendT_, .01f)), env_ = lerpEnv(from_, target_, ease(blend_));
  Environment e = env_;
  if (rain > .2f && e.wet < rain) e.wet = rain;
  e.fogStart *= fogK, e.fogEnd *= fogK;
  for (float& g : e.glow) g = power;
  static const float B[3] = {.78f, 1, 1.38f};                                 // brillo elegido por el jugador
  e.ambient = e.ambient * B[bright % 3], e.fog = lerp(e.fog, e.fog * B[bright % 3], e.night);
  const float f = flash > .75f ? 1 : flash > .6f ? .15f : flash;             // doble destello
  e.flash = f * .8f;
  if (f > .01f) e.fog = lerp(e.fog, {.55f, .60f, .72f}, f * .6f), e.zenith = lerp(e.zenith, {.42f, .46f, .60f}, f * .6f);
  gfx_->setEnvironment(e, 26);                                               // las paletas se recalculan a trozos
  gfx_->continueRelight(26);
  gfx_->setScroll(time_ * .02f, time_ * .035f);
  if (still) return;
  for (Spark& s : fx_) if (s.on) { s.life -= dt; if (s.life <= 0) { s.on = false; continue; } s.v.y -= s.fall * dt, s.v = s.v * (1 - minF2(dt * 1.2f, .5f)), s.p = s.p + s.v * dt + V3{wind * dt * .25f, 0, 0} * (s.cell == FX_SMOKE || s.cell == FX_MIST ? 1.f : 0.f), s.size += s.grow * dt; }
}
float Scene::drawRange() const { return minF2(env_.fogEnd * fogK * .92f, 128) * minF2(detail, 1); }

// ---- Imagen --------------------------------------------------------------------------------------------------------------
M4* Scene::keep(const M4* src, int n) { if (npose_ >= kPoses) return nullptr; M4* d = pose_[npose_++]; memcpy(d, src, sizeof(M4) * (size_t)n); return d; }
static M4 at(V3 p, float yaw, float s) { return bodyMatrix(p, yaw, s); }
void Scene::frame(const Camera& c, const V3&, int inside) {
  cam_ = c, look_ = norm(c.at - c.eye), inside_ = inside;
  nspr_ = npose_ = nextra_ = ncast_ = 0, tor_.on = false, stats = {};
  for (int i = 0; i < kBatches; ++i) batch_[i].n = 0;
  gfx_->beginFrame(c);
  const World& w = *world;
  const V3 e = c.eye;
  // Dentro de una casa cerrada solo se dibuja la casa
  bool outside = true, pocket = false;
  if (inside >= 0) {
    const BuildingDef& b = w.building[inside];
    pocket = b.y0 > 90, outside = false;
    if (!pocket) for (int i = 0; i < w.ndoor && !outside; ++i) { const Door& d = w.door[i]; if (d.open < .02f) continue; const float dx = d.c.x - b.x, dz = d.c.z - b.z, a = fabsf(dx * b.c - dz * b.s), k = fabsf(dx * b.s + dz * b.c); if ((a < b.hx + .3f && k < b.hz + .3f) && (a > b.hx - .6f || k > b.hz - .6f)) outside = true; }
  }
  const float fogE = gfx_->environment().fogEnd, range = fogE > 200 ? 1100 : fogE;   // de dia, los montes del fondo se recortan contra el cielo
  const int home = inside >= 0 ? (int)(w.building[inside].z / kSecM) * kSec + (int)(w.building[inside].x / kSecM) : -1;
  if (outside) {
    int n = 0;
    for (int i = 0; i < w.nbuilding && n < 14; ++i) {   // casas que tapan lo de detras
      const BuildingDef& b = w.building[i];
      if (i == inside || b.y1 - b.y0 < 2.5f || b.y0 > 90 || b.name[0] == 'r' || b.name[0] == 'p' || b.name[0] == 'g' || b.name[0] == 't') continue;
      const float d2 = (b.x - e.x) * (b.x - e.x) + (b.z - e.z) * (b.z - e.z);
      if (d2 > 80 * 80 || (b.x - e.x) * look_.x + (b.z - e.z) * look_.z < 0) continue;
      gfx_->occluder(Occluder{{b.x, b.y0, b.z}, b.hx - .1f, b.hz - .1f, b.y1 - b.y0 - .3f, b.c, -b.s}), ++n;
    }
    for (int s = 0; s < kSectors; ++s) {
      const float x0 = (s % kSec) * kSecM, z0 = (s / kSec) * kSecM, dx = x0 + 16 - e.x, dz = z0 + 16 - e.z, d = sqrtf(dx * dx + dz * dz);
      if (d - 23 > range || (d > 34 && (dx * look_.x + dz * look_.z) < -.25f * d)) continue;
      drawSector(s, d, inside == -1 ? false : s == home);
    }
    // Edificios cuyo sector no esta en memoria: su silueta
    for (int i = 0; i < w.nbuilding; ++i) { const BuildingDef& b = w.building[i]; if (b.far == 0xFFFF || w.sector((int)(b.z / kSecM) * kSec + (int)(b.x / kSecM))) continue; if ((b.x - e.x) * (b.x - e.x) + (b.z - e.z) * (b.z - e.z) < fogE * fogE) gfx_->draw(w.far[b.far], scale({8, 8, 8})); }
  } else drawSector(home, 0, true);
  // Puertas
  for (int i = 0; i < w.ndoor; ++i) {
    const Door& d = w.door[i];
    const float dd = len(d.c - e);
    if (dd > 38 || (pocket != (d.def.y > 90))) continue;
    prop((Prop)d.def.kind, at({d.def.x, d.def.y, d.def.z}, d.def.yaw + ease(d.open) * PI / 2 * (d.def.swing ? -1.f : 1.f), 1), dd);
  }
}
void Scene::drawSector(int s, float d, bool in) {
  const World& w = *world;
  const float x0 = (s % kSec) * kSecM, z0 = (s / kSec) * kSecM;
  const M4 M = translate({x0, 0, z0});
  const SectorData* q = w.sector(s);
  const bool pocket = in && inside_ >= 0 && w.building[inside_].y0 > 90;
  ++stats.sectors;
  const float fine = 34 * detail;
  if (!pocket) {
    if (q && d < fine) gfx_->draw(q->ground[0], M, nullptr, true); else if (q && d < 84 * detail) gfx_->draw(q->ground[1], M, nullptr, true); else gfx_->draw(d > 185 ? w.hillsFar[s] : w.hills[s], M, nullptr, true);
    if (d > fine - 24 && d < 110) gfx_->draw(w.hills[s], translate({x0, -.45f, z0}), nullptr, true);     // tapa las juntas entre niveles
  }
  const V3 e = cam_.eye;
  const float fogEnd = gfx_->environment().fogEnd;
  if (!q) {   // arboles de lejos: imagenes sueltas
    if (pocket || d > fogEnd) return;
    Sprite* first = spr_ + nspr_;
    const float lt = (.33f * gfx_->environment().ambGain + .22f * gfx_->environment().sunGain) * 255;
    if (gfx_->visible({x0 + 16, w.terrain(x0 + 16, z0 + 16) + 4, z0 + 16}, 28)) for (uint32_t i = w.treeAt[s]; i < w.treeAt[s + 1] && nspr_ < kSprites; i += d > 220 ? 3 : d > 150 ? 2 : 1) { const FarTree& t = w.tree[i]; const float x = x0 + t.x / 7.9f, z = z0 + t.z / 7.9f, h = t.h / 16.f; spr_[nspr_++] = {{x, w.terrain(x, z) - .3f, z}, h * (d > 150 ? .38f : .30f), h, (uint8_t)lt, t.cell, 4, 0}; }
    if (spr_ + nspr_ > first) gfx_->sprites(first, (int)(spr_ + nspr_ - first), ex_->treeTex, ex_->treePal[0], CF_HOLES, d - 10), stats.sprites += (int)(spr_ + nspr_ - first);
    return;
  }
  for (uint32_t i = 0; i < q->h->nmesh; ++i) {
    const SMesh& m = q->mesh[i];
    if (m.kind == MK_IN) { if (inside_ == m.building ? false : (d > 40 || inside_ >= 0 || len(M.point(m.bound.c) - e) > m.bound.r + 9)) continue; }
    else if (pocket) { if (m.building != inside_) continue; }
    gfx_->draw(q->m[i], M);
  }
  // Objetos: los pequenos se quedan antes; los arboles bajan de detalle y acaban en imagen
  const Environment& env = gfx_->environment();
  const float lt = (.33f * env.ambGain + .22f * env.sunGain) * 255, k = detail;
  Sprite* first = spr_ + nspr_;
  for (uint32_t i = 0; i < q->h->ninst; ++i) {
    const Inst& t = q->inst[i];
    const V3 p{t.x, t.y, t.z}, v = p - e;
    const float dist = sqrtf(v.x * v.x + v.z * v.z);
    const bool tree = i >= q->h->near;
    if (inside_ >= 0 && in && !pocket && t.kind > (int)Prop::OAK) { /* muebles de casa: siempre */ }
    if (dist > fogEnd + 6) continue;
    const float s = t.scale / 64.f, along = v.x * look_.x + v.z * look_.z;
    const PropInfo& pi = kProp[t.kind];
    if (tree) {
      if (along < -4) continue;
      if (dist > 52 * k) {
        const float h = pi.h * s;
        if (nspr_ < kSprites && along > 0 && gfx_->visible({p.x, p.y + h * .5f, p.z}, h * .6f)) spr_[nspr_++] = {{p.x, p.y - .2f, p.z}, h * .27f, h, (uint8_t)(lt * (.85f + .3f * (t.yaw / 255.f))), (uint8_t)(t.kind == (int)Prop::DEADTREE ? 3 : t.kind == (int)Prop::OAK ? 1 : t.kind), 4, 0};
        continue;
      }
      ++stats.trees;
      const ObjSet& o = *prop_[t.kind];
      const float dk = dist / k;
      gfx_->draw(*o.lod[dk < 11 ? 0 : dk < 27 ? 1 : 2], at(p, t.yaw * (2 * PI / 256), s));
      if (dist < 24 && dist > .6f) cast(p + V3{0, .1f, 0}, p + V3{0, 3.6f * s, 0}, pi.shadow * s, pi.shadow * s * .75f);
      continue;
    }
    if (dist > pi.detail * 1.6f * k || (along < -3 && dist > 5)) continue;
    if (pocket != (p.y > 90)) continue;
    ++stats.props;
    const ObjSet& o = *prop_[t.kind];
    gfx_->draw(o.pick(dist), at(p, t.yaw * (2 * PI / 256), s));
    if (pi.shadow > 0 && dist < 20) cast(p, p + V3{0, minF2(pi.h * s, 3), 0}, pi.shadow * s, pi.shadow * s);
    else if (pi.hz > 0 && dist < 12) cast(p + V3{0, pi.h * s * .3f, 0}, p + V3{0, pi.h * s * .75f, 0}, minF2(pi.hx, pi.hz) * s, minF2(pi.hx, pi.hz) * s);
  }
  if (spr_ + nspr_ > first) gfx_->sprites(first, (int)(spr_ + nspr_ - first), ex_->treeTex, ex_->treePal[0], CF_HOLES, maxF2(d - 16, 30)), stats.sprites += (int)(spr_ + nspr_ - first);
}
void Scene::drawLamps() {
  // Las lamparas que mas cuentan en esta imagen
  const World& w = *world;
  struct Pick { int i; float v; } best[14];
  int n = 0;
  const V3 e = cam_.eye;
  const bool pocket = inside_ >= 0 && w.building[inside_].y0 > 90;
  for (int i = 0; i < w.nlamp; ++i) {
    const LampState& l = w.lamp[i];
    if (l.glow < .02f || pocket != (l.def.y > 90)) continue;
    const V3 p{l.def.x, l.def.y, l.def.z}, v = p - e;
    const float d = len(v);
    if (d > gfx_->environment().fogEnd + l.def.r) continue;
    // Halo: se ve aunque su luz no llegue
    if (gfx_->visible(p, 1)) {
      const float s = l.def.kind == LK_STREET ? .95f : l.def.kind == LK_FLOOD ? 1.5f : l.def.kind == LK_CANDIL ? .42f : l.def.kind == LK_FIRE ? .6f : .5f, fade = 1 - clampf(d / (gfx_->environment().fogEnd * 1.15f), 0, 1);
      if (fade > 0 && gfx_->environment().night + (inside_ >= 0) > .2f) sprite(FX_GLOW, l.def.kind == LK_TUBE || l.def.kind == LK_FLOOD ? FP_WHITE : FP_WARM, p + V3{0, -s, 0} - norm(v) * .15f, s, s * 2, .75f * l.glow * l.flicker * fade);
      if (l.def.kind == LK_CANDIL && d < 20) sprite(FX_FLAME, FP_WARM, p + V3{0, -.06f, 0}, .03f, .11f, l.glow);
      if (l.def.kind == LK_FIRE && d < 20) for (int k = 0; k < 3; ++k) sprite(FX_FLAME, FP_WARM, p + V3{.12f * sinF(time_ * 3 + k * 2), -.35f, .10f * cosF(time_ * 4 + k)}, .13f, .45f + .15f * sinF(time_ * 11 + k * 2.3f), .8f * l.glow);
    }
    if (!gfx_->visible(p, l.def.r)) continue;
    const float val = l.def.r / (d + 2);
    if (n == 14 && best[13].v >= val) continue;
    int k = n < 14 ? n++ : 13;
    while (k > 0 && best[k - 1].v < val) best[k] = best[k - 1], --k;
    best[k] = {i, val};
  }
  for (int i = 0; i < n; ++i) { const LampState& l = w.lamp[best[i].i]; gfx_->lamp({{l.def.x, l.def.y - (l.def.kind == LK_STREET ? .3f : 0), l.def.z}, l.def.r, l.def.power * l.glow * l.flicker}); }
  for (int i = 0; i < nextra_; ++i) gfx_->lamp(extra_[i]);
  stats.lamps = n + nextra_;
}
void Scene::torch(const Torch& t, bool beam) {
  tor_ = t;
  if (!t.on || !beam || env_.night < .3f) return;
  const V3 z = norm(t.dir), x = norm(cross({0, 1, 0}, z)), y = cross(z, x);   // haz en el aire
  const float L = minF2(t.range * .16f, 4.2f), r = L * t.tanOut * .50f;
  M4 m;
  m.m[0] = x.x * r, m.m[1] = x.y * r, m.m[2] = x.z * r, m.m[4] = y.x * r, m.m[5] = y.y * r, m.m[6] = y.z * r, m.m[8] = z.x * L, m.m[9] = z.y * L, m.m[10] = z.z * L, m.m[12] = t.p.x, m.m[13] = t.p.y, m.m[14] = t.p.z;
  gfx_->draw(*beamSet_->lod[0], m);
  sprite(FX_GLOW, FP_WHITE, t.p + z * .06f + V3{0, -.10f, 0}, .10f, .20f, .55f * t.power);
}
void Scene::castBody(const M4& m, const Pose& p, const Skeleton& sk, float th) {
  auto j = [&](int b, V3 o = {0, 0, 0}) { return m.point(p.bone[b].point(sk.j[b] + o)); };
  cast(j(B_PELVIS), j(B_CHEST, {0, .12f, 0}), .15f * th, .17f * th), cast(j(B_HEAD, {0, .03f, 0}), j(B_HEAD, {0, .13f, 0}), .085f * th, .09f * th);
  for (int s = 0; s < 2; ++s) {
    const int T = s ? B_THIGH_R : B_THIGH_L, A = s ? B_ARM_R : B_ARM_L;
    cast(j(T), j(T + 1), .075f * th, .055f * th), cast(j(T + 1), j(T + 2), .055f * th, .045f * th), cast(j(A), j(A + 1), .05f * th, .042f * th), cast(j(A + 1), j(A + 2, {0, -.12f, 0}), .042f * th, .035f * th);
  }
}
void Scene::person(Who w, const M4& m, const Pose& p, const Face& f, float dist, bool sh) {
  const V3 c = m.point({0, .9f, 0});
  if (!gfx_->visible(c, 1.3f)) return;
  const float d = dist / detail;
  const int lod = d < 5.5f ? 0 : d < 14 ? 1 : 2;
  const M4* b = keep(p.bone, 16);
  if (!b) return;
  gfx_->draw(*body_[w]->lod[lod], m, b);
  if (lod == 0) { M4 h[16]; headPose(p.bone[B_HEAD], f, h); if (const M4* k = keep(h, 16)) gfx_->draw(*head_[w]->lod[0], m, k); }
  if (sh) shadow(m.pos(), .42f, 1);
  if (sh && dist < 22) castBody(m, p, kHuman, 1);
}
void Scene::foe(Foe k, const M4& m, const Pose& p, float dist, float burn, float fade) {
  const V3 c = m.point({0, 1, 0});
  if (!gfx_->visible(c, 1.8f)) return;
  const M4* b = keep(p.bone, 16);
  if (!b) return;
  const Skeleton& sk = k == F_ZAHORI ? kTall : k == F_CAN ? kDog : kHuman;
  const M4 q = fade < 1 ? m * scale({1, .55f + .45f * fade, 1}) : m;
  gfx_->draw(foe_[k]->pick(dist / detail), q, b, false, nullptr, 0, (int)(burn * 60));
  if (k != F_CAN && dist < 24) castBody(q, p, sk, k == F_CAPATAZ ? 1.3f : .9f);
  // Manto: jirones de humo que se deshacen con la luz
  if (k != F_CAPATAZ) for (int i = 0; i < (dist < 14 ? detail < .75f ? 3 : 5 : 2); ++i) {
    const float a = time_ * (.9f + .13f * i) + i * 2.4f, r = k == F_CAN ? .30f : .26f, y = fmodf(time_ * .45f + i * .37f, 1.f);
    sprite(FX_SMOKE, FP_DARK, m.pos() + V3{sinF(a) * r, y * (k == F_CAN ? .6f : 1.25f), cosF(a) * r}, .34f + .10f * y, .9f + .2f * y, (1 - burn * .6f) * (1 - y * y) * .9f);
  }
  if (burn > .1f && (int)(time_ * 30) % 3 == 0) puff(Puff::Embers, m.point(p.bone[2].point(sk.j[2])), 1 + (int)(burn * 3));
}
void Scene::prop(Prop p, const M4& m, float dist, int boost) { gfx_->draw(prop_[(int)p]->pick(dist), m, nullptr, false, nullptr, 0, boost); }
void Scene::item(Prop p, V3 q, float t) {
  const float d = len(q - cam_.eye);
  if (d > 30 || !gfx_->visible(q, .6f)) return;
  prop(p, at(q + V3{0, .02f, 0}, t * .4f, 1), d, 40);
  const float k = .5f + .5f * sinF(t * 2.6f);
  if (d > 1.2f) sprite(FX_SPARK, FP_WHITE, q + V3{0, .06f - .12f - .05f * k, 0}, .12f + .05f * k, .24f + .10f * k, .25f + .45f * k);
}
void Scene::handTorch(const M4& m) { gfx_->draw(*torchSet_->lod[0], m); }
void Scene::cane(const M4& m) { gfx_->draw(*caneSet_->lod[0], m); }
void Scene::shadow(V3 p, float r, float) { gfx_->draw(*shadowSet_->lod[0], translate(p + V3{0, .025f, 0}) * scale({r, 1, r})); }
void Scene::sprite(Fx cell, FxPal pal, V3 base, float hw, float h, float light, bool) {
  if (light <= .01f) return;
  int k = -1;
  for (int i = 0; i < kBatches; ++i) { Batch& b = batch_[i]; if (b.n && b.pal == pal && b.n < 70) { k = i; break; } if (!b.n) { k = i, b.pal = pal, b.cell = cell; break; } }
  if (k < 0) return;
  Batch& b = batch_[k];
  if (b.n >= 70) return;
  b.s[b.n++] = {base, hw, h, (uint8_t)clampf(light * 255, 0, 255), (uint8_t)cell, 8, 0};
}
void Scene::endFrame() {
  // Lluvia: gotas en una caja que viaja con la camara
  if (rain > .05f && inside_ < 0) for (int i = 0; i < (int)(64 * rain); ++i) {
    const float a = hash01((uint32_t)i, 1), b = hash01((uint32_t)i, 2), t = fmodf(time_ * 1.7f + hash01((uint32_t)i, 3), 1.f), x = (a - .5f) * 14 + look_.x * 6, z = (b - .5f) * 14 + look_.z * 6;
    sprite(FX_DROP, FP_RAIN, cam_.eye + V3{x + wind * t, 5 - 9 * t, z}, .045f, .75f, .30f);
  }
  for (const Spark& s : fx_) if (s.on) { const float k = s.life / s.max, l = s.a / 255.f * (s.pal == FP_DARK || s.pal == FP_MIST ? 1.f : k); sprite((Fx)s.cell, (FxPal)s.pal, s.p + V3{0, -s.size, 0}, s.size * (s.pal == FP_DARK || s.pal == FP_MIST ? minF2(1, k * 3) : 1), s.size * 2, l); }
  if (tor_.on) { gfx_->torch(tor_, shadowMap_); for (int i = 0; i < ncast_; ++i) gfx_->torchCaster(cast_[i].a, cast_[i].b, cast_[i].ra, cast_[i].rb); }
  drawLamps();
  for (int i = 0; i < kBatches && batch_[i].n; ++i) { const Batch& b = batch_[i]; const bool add = b.pal != FP_DARK && b.pal != FP_MIST && b.pal != FP_MOTH; gfx_->sprites(b.s, b.n, ex_->fxTex, ex_->fxPal[b.pal], add ? CF_LIGHT : b.pal == FP_MOTH ? CF_HOLES : CF_BLEND, 3), stats.sprites += b.n; }
  gfx_->endScene();
}
// ---- Efectos ------------------------------------------------------------------------------------------------------------------
void Scene::puff(Puff k, V3 p, int n, V3 dir) {
  for (int i = 0; i < n; ++i) {
    Spark& s = fx_[(size_t)(nextFx_ = (nextFx_ + 1) % kFx)];
    const uint32_t h = hash((uint32_t)(time_ * 1000), (uint32_t)(nextFx_ * 7 + i));
    const float a = hash01(h, 1) * 2 * PI, u = hash01(h, 2), q = hash01(h, 3);
    const V3 r{cosF(a) * u, q, sinF(a) * u};
    s.on = true, s.fall = 0, s.a = 255;
    auto set = [&](Fx c, FxPal pal, V3 v, float life, float size, float grow, float fall, int al) { s.p = p + V3{r.x, 0, r.z} * .15f, s.v = v + dir, s.life = s.max = life * (.7f + .6f * q), s.size = size, s.grow = grow, s.fall = fall, s.cell = c, s.pal = pal, s.a = (uint8_t)al; };
    switch (k) {
      case Puff::Smoke: set(FX_SMOKE, FP_COLD, V3{r.x * .4f, .4f + q * .4f, r.z * .4f}, 1.8f, .15f, .35f, 0, 70); break;
      case Puff::Embers: set(FX_SPARK, FP_WARM, V3{r.x * 1.1f, .8f + q * 1.4f, r.z * 1.1f}, .7f, .035f, 0, -.4f, 255); break;
      case Puff::Dust: set(FX_SMOKE, FP_COLD, V3{r.x * .7f, .25f * q, r.z * .7f}, .7f, .08f, .3f, 0, 36); break;
      case Puff::Breath: set(FX_MIST, FP_COLD, V3{r.x * .05f, .06f, r.z * .05f}, .9f, .03f, .11f, 0, 46); break;
      case Puff::Splash: set(FX_DROP, FP_RAIN, V3{r.x, 1.6f * q + .5f, r.z}, .45f, .04f, 0, 6, 200); break;
      case Puff::Sparks: set(FX_SPARK, FP_WHITE, V3{r.x * 2.6f, q * 2.4f, r.z * 2.6f}, .5f, .035f, 0, 5, 255); break;
      case Puff::Shade: set(FX_SMOKE, FP_DARK, V3{r.x * 1.2f, .3f + q, r.z * 1.2f}, 1.3f, .22f, .5f, 0, 255); break;
      case Puff::Motes: set(FX_SPARK, FP_WARM, V3{r.x * .3f, .35f + .3f * q, r.z * .3f}, 2.4f, .03f, 0, -.05f, 200); break;
      case Puff::Flame: set(FX_FLAME, FP_RED, V3{r.x * .2f, .5f * q, r.z * .2f}, .35f, .07f, -.1f, 0, 255); break;
    }
  }
}
}  // namespace lb
