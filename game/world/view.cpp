#include "game/world/view.h"
#include <algorithm>
#include <cstring>
namespace gp4 {
namespace {
enum : uint8_t { PF_SHADOW = 1, PF_NIGHT = 2 };
struct PropRule {
  float dist;     // hasta donde se dibuja la malla
  int8_t cell;    // silueta para mas lejos (-1 = desaparece)
  float hw, h;    // tamano de la silueta
  uint8_t flags;
};
constexpr PropRule R[(int)PropKind::Count] = {
    {95, -1, 0, 0, PF_NIGHT},  {60, -1, 0, 0, PF_NIGHT}, {62, 0, 3.4f, 13.f, PF_SHADOW}, {58, 1, 3.25f, 11.1f, PF_SHADOW},  // farolas y palmeras
    {52, 2, 2.7f, 7.3f, PF_SHADOW}, {52, 3, 1.85f, 8.6f, PF_SHADOW}, {52, 4, 2.2f, 9.3f, PF_SHADOW}, {36, 5, .9f, .9f, 0},
    {42, -1, 0, 0, 0}, {34, -1, 0, 0, 0}, {34, -1, 0, 0, 0}, {120, -1, 0, 0, 0}, {48, -1, 0, 0, 0}, {80, -1, 0, 0, 0}, {90, -1, 0, 0, 0},
    {46, -1, 0, 0, 0}, {190, -1, 0, 0, 0}, {230, -1, 0, 0, 0}, {900, -1, 0, 0, 0}, {60, 7, 1.4f, 2.5f, 0}, {90, -1, 0, 0, 0}, {60, -1, 0, 0, 0},
    {42, -1, 0, 0, 0}, {48, -1, 0, 0, 0}, {420, -1, 0, 0, 0}, {200, -1, 0, 0, 0}, {90, -1, 0, 0, PF_NIGHT}, {60, -1, 0, 0, 0}, {60, -1, 0, 0, 0},
    {55, -1, 0, 0, 0}, {46, 6, 1.25f, 1.1f, 0}, {900, -1, 0, 0, 0}, {150, -1, 0, 0, 0}, {32, -1, 0, 0, 0}};
}  // namespace

M4 onSlope(V3 p, V3 n, float yaw) {
  const V3 f0{sinF(yaw), 0, cosF(yaw)}, x = norm(cross(n, f0)), z = cross(x, n);
  M4 r;
  r.m[0] = x.x, r.m[1] = x.y, r.m[2] = x.z, r.m[4] = n.x, r.m[5] = n.y, r.m[6] = n.z, r.m[8] = z.x, r.m[9] = z.y, r.m[10] = z.z;
  r.m[12] = p.x, r.m[13] = p.y, r.m[14] = p.z;
  return r;
}

bool WorldView::begin(const WorldData* w, const Streamer* s, const Assets* common) {
  w_ = w, s_ = s, common_ = common;
  for (int i = 0; i < (int)PropKind::Count; ++i)
    if (!(prop_[i] = common->find(kPropName[i]))) return false;
  pool_ = common->find("lightpool"), shTree_ = common->find("sh_tree"), lights_ = common->find("lights");
  if (!pool_ || !shTree_ || !lights_) return false;
  auto batch = [&](Batch& b, const char* n, int cap) {
    const ObjSet* o = common->find(n);
    if (!o) return false;
    b = {o->lod[0]->cl[0].tex, (int16_t)o->lod[0]->cl[0].pal, 0, cap, (Sprite*)bigAlloc((size_t)cap * sizeof(Sprite))};
    return b.s != nullptr;
  };
  static const char* const H[HC_COUNT] = {"halo0", "halo1", "halo2", "halo3", "halo4"};
  bool ok = batch(tree_, "sprites", kMaxSprites) && batch(smoke_, "smoke", 400) && batch(star_, "star", 96);
  for (int i = 0; i < HC_COUNT; ++i) ok = ok && batch(halo_[i], H[i], 160);
  const PackSet* c = prop_[(int)PropKind::Container]->info;
  for (int i = 0; i < 4; ++i) contRc_[i] = {c->paint[0], c->paint[i]};
  // Cada semaforo mira a los coches de un brazo del cruce mas cercano.
  signalArm_ = (int16_t*)bigAlloc((size_t)w->nprop * 2);
  if (!ok || !signalArm_) return false;
  for (int i = 0; i < w->nprop; ++i) {
    const WProp& q = w->prop[i];
    signalArm_[i] = -1;
    if (q.kind != (int)PropKind::Signal) continue;
    const float x = q.x / 32.f, z = q.z / 32.f, a = q.yaw * (2 * PI / 256);
    int bn = -1;
    float bd = 1600;
    for (int n = 0; n < w->nnode; ++n) {
      const WNode& k = w->node[n];
      if (k.type != WN_SIGNAL) continue;
      const float d = (k.x - x) * (k.x - x) + (k.z - z) * (k.z - z);
      if (d < bd) bd = d, bn = n;
    }
    if (bn < 0) continue;
    const WNode& k = w->node[bn];
    float best = -2;
    for (int j = 0; j < k.narms && j < 8; ++j) {
      const int ar = w->arm[k.firstArm + j], e = ar >> 1;
      const WEdge& E = w->edge[e];
      const V3 p = w->along(e, ar & 1 ? E.len - fminf(E.len, 14) : fminf(E.len, 14), 0);
      const V3 d = norm({p.x - k.x, 0, p.z - k.z});
      const float c1 = d.x * sinF(a) + d.z * cosF(a);
      if (c1 > best) best = c1, signalArm_[i] = (int16_t)(bn * 8 + j);
    }
  }
  return true;
}

void WorldView::push(Batch& b, V3 base, float hw, float h, float light, int cell, int cells) {
  if (b.n == b.cap) return;
  b.s[b.n++] = {base, hw, h, (uint8_t)clampf(light * 255, 0, 252), (uint8_t)cell, (uint8_t)cells, 0};
}
void WorldView::halo(V3 p, float size, float light, HaloColor c) { push(halo_[c], {p.x, p.y - size / 2, p.z}, size / 2, size, light); }
void WorldView::star(V3 p, float size, float light) { push(star_, {p.x, p.y - size / 2, p.z}, size / 2, size, light); }
void WorldView::smoke(V3 p, float size, float light) { push(smoke_, {p.x, p.y - size / 2, p.z}, size / 2, size, light); }

void WorldView::object(Gfx& g, const ObjSet& s, const M4& m, const M4* bones, const Recolor* rc, int nrc, int boost) const {
  const float d = len(m.pos() - cam_.eye) / p_.lod;
  g.draw(s.pick(d), m, bones, false, rc, nrc, boost);
}
void WorldView::shadow(Gfx& g, const ObjSet& s, V3 p, V3 n, float yaw, float k) const {
  M4 m = onSlope(p + n * .025f, n, yaw);
  if (k != 1)
    for (int i = 0; i < 12; ++i) m.m[i] *= k;
  g.draw(*s.lod[0], m);
}
void WorldView::lightPool(Gfx& g, V3 p, V3 n, float r) {
  M4 m = onSlope(p + n * .04f, n, 0);
  for (int i : {0, 1, 2, 8, 9, 10}) m.m[i] *= r;
  g.draw(*pool_->lod[0], m);
}
int WorldView::lampBoost(V3 p) const {
  if (p_.night < .3f) return 0;
  float s = 0;
  for (int i = 0; i < nearLamps_; ++i) {
    const V3 d = lamp_[i] - p;
    const float q = d.x * d.x + d.z * d.z;
    if (q < 90) s += 1 - q / 90;
  }
  return (int)(fminf(s, 1.3f) * 62 * p_.night);
}
bool WorldView::hidden(int i) const {
  for (int k = 0; k < nhide_; ++k)
    if (hide_[k] == i) return true;
  return false;
}
bool WorldView::hideProp(int i) {
  if (hidden(i)) return false;
  if (nhide_ == 24) memmove(hide_, hide_ + 1, 23 * sizeof(int)), --nhide_;
  hide_[nhide_++] = i;
  return true;
}

void WorldView::props(Gfx& g, int s) {
  const float lod = p_.lod;
  for (uint32_t i = w_->propOf[s]; i < w_->propOf[s + 1]; ++i) {
    const WProp& q = w_->prop[i];
    const PropRule& r = R[q.kind];
    const float x = q.x * (1 / 32.f), z = q.z * (1 / 32.f), dx = x - cam_.eye.x, dz = z - cam_.eye.z, d2 = dx * dx + dz * dz, ahead = dx * fwd_.x + dz * fwd_.z, far = r.dist * lod;
    const bool night = r.flags & PF_NIGHT && p_.night > .3f;
    if (ahead < -8 || (d2 > far * far && r.cell < 0 && !night)) continue;
    const float y = q.y * (1 / 64.f), k = q.scale * (1 / 64.f);
    if (night && d2 < 260 * 260) {
      const bool tall = q.kind == (int)PropKind::Lamp;
      const float a = q.yaw * (2 * PI / 256);
      const V3 head = tall ? V3{x - cosF(a) * 1.9f, y + 7.1f, z + sinF(a) * 1.9f} : V3{x, y + (q.kind == (int)PropKind::Kiosk ? 2.4f : 3.5f), z};
      halo(head, tall ? 2.2f : 1.5f, .8f * p_.night);
      if (d2 < 58 * 58) {
        if (nearLamps_ < 24) lamp_[nearLamps_++] = head;
        GroundHit h;
        h.y = y;
        lightPool(g, {head.x, h.y + (tall ? .02f : .05f), head.z}, {0, 1, 0}, tall ? 6.2f : 3.8f);
      }
    }
    if (d2 > far * far) {
      if (r.cell >= 0 && d2 < 330 * 330 * lod) push(tree_, {x, y - .15f, z}, r.hw * k, r.h * k, .60f, r.cell, 8), ++stats.sprites;
      continue;
    }
    if (nhide_ && hidden((int)i)) continue;
    M4 m = rotY(q.yaw * (2 * PI / 256));
    if (q.scale != 64)
      for (int j = 0; j < 12; ++j) m.m[j] *= k;
    m.m[12] = x, m.m[13] = y, m.m[14] = z;
    const float d = sqrtf(d2) / lod;
    const ObjSet& o = *prop_[q.kind];
    ++stats.props;
    if (q.kind == (int)PropKind::Container) {
      for (int j = 0; j < (q.variant ? q.variant : 1) && j < 4; ++j) {
        M4 t = m;
        t.m[13] += j * 2.6f;
        g.draw(o.pick(d), t, nullptr, false, &contRc_[(i * 7 + (uint32_t)j * 5) & 3], 1);
      }
      continue;
    }
    g.draw(o.pick(d), m, nullptr, false, nullptr, 0, night ? 40 : 0);
    if (r.flags & PF_SHADOW && d < 34) shadow(g, *shTree_, {x, y, z}, {0, 1, 0}, 0, k);
    if (q.kind == (int)PropKind::Signal && signal_ && signalArm_[i] >= 0) {
      const int c = signal_[signalArm_[i]];
      const float a = q.yaw * (2 * PI / 256), sx = sinF(a), cz = cosF(a), py = c == 0 ? .33f : c == 1 ? 0.f : -.33f;
      static const HaloColor C[3] = {HC_RED, HC_WARM, HC_GREEN};
      halo({x - 3.3f * cz + .2f * sx, y + 5.2f + py, z + 3.3f * sx + .2f * cz}, .95f, 1, C[c]);
      halo({x + .3f * sx, y + 3.f + py * .9f, z + .3f * cz}, .8f, 1, C[c]);
    }
  }
}

void WorldView::sector(Gfx& g, int s, float d) {
  const Assets* a = s_->sector(s);
  const float x0 = (s % kSectorsX) * kSectorSize, z0 = (s / kSectorsX) * kSectorSize;
  if (!a) {
    if (const Assets* f = s_->far()) g.draw(f->mesh((size_t)s), translate({x0 + 50, 0, z0 + 50}), nullptr, true);
    if (d < 330) props(g, s);
    return;
  }
  ++stats.sectors;
  const auto* sd = (const WSectorData*)a->extra();
  const M4 m = translate({x0 + 50, sd->yBase, z0 + 50});
  for (int q = 0; q < 4; ++q)
    if (a->mesh((size_t)q).ncl) g.draw(a->mesh((size_t)q), m, nullptr, true);
  const Assets* det = s_->detail(s);
  const WBuilding* b = w_->bld + w_->bldOf[s];
  for (uint32_t i = 0; i < sd->nbld; ++i, ++b) {
    const float dx = b->x - cam_.eye.x, dz = b->z - cam_.eye.z, R = b->hw + b->hd;
    if (dx * fwd_.x + dz * fwd_.z < -R) continue;
    const float dist = fmaxf(0, sqrtf(dx * dx + dz * dz) - R * .5f) / p_.lod;
    const ObjSet& far = a->set(4 + i);
    const Mesh* k = dist < far.d1 && det ? det->set(i).lod[0] : far.lod[dist < far.d2 ? 0 : 1];
    M4 t;
    t.m[0] = b->ux, t.m[2] = b->uz, t.m[8] = -b->uz, t.m[10] = b->ux;
    t.m[12] = b->x, t.m[13] = b->y, t.m[14] = b->z;
    g.draw(*k, t, nullptr, false, nullptr, 0, 0);
    ++stats.buildings;
  }
  props(g, s);
}

void WorldView::draw(Gfx& g, const Camera& c, const Params& p) {
  cam_ = c, p_ = p;
  fwd_ = norm(V3{c.at.x - c.eye.x, 0, c.at.z - c.eye.z});
  stats = Stats{};
  tree_.n = smoke_.n = star_.n = nearLamps_ = 0;
  for (auto& h : halo_) h.n = 0;
  if (p.interior) return;
  g.setScroll(fmodf(p.time * .02f, 1.f), fmodf(p.time * .013f, 1.f));
  // Oclusores: los edificios mas anchos vistos desde la camara.
  struct Occ {
    float score;
    int b;
  } best[24];
  int nb = 0;
  struct Sec {
    float d;
    int s;
  } list[kSectors];
  int n = 0;
  for (int s = 0; s < kSectors; ++s) {
    const float cx = (s % kSectorsX + .5f) * kSectorSize - c.eye.x, cz = (s / kSectorsX + .5f) * kSectorSize - c.eye.z;
    if (cx * fwd_.x + cz * fwd_.z < -75) continue;
    const float d = fmaxf(0, sqrtf(cx * cx + cz * cz) - 71);
    if (d > c.zFar) continue;
    list[n++] = {d, s};
    if (d > 130) continue;
    for (uint32_t i = w_->bldOf[s]; i < w_->bldOf[s + 1]; ++i) {
      const WBuilding& b = w_->bld[i];
      const float bx = b.x + b.ux * b.ox - b.uz * b.oz, bz = b.z + b.uz * b.ox + b.ux * b.oz, dx = bx - c.eye.x, dz = bz - c.eye.z, l2 = dx * dx + dz * dz + 1;
      if (dx * fwd_.x + dz * fwd_.z < 4 || b.oh < 2.5f || c.eye.y > b.y + b.oh) continue;
      const float sc = fminf(b.ohw + b.ohd, 40) * fminf(b.oh, 14) / l2;
      if (nb < 24)
        best[nb++] = {sc, (int)i};
      else {
        int w = 0;
        for (int k = 1; k < 24; ++k)
          if (best[k].score < best[w].score) w = k;
        if (sc > best[w].score) best[w] = {sc, (int)i};
      }
    }
  }
  for (int i = 0; i < nb; ++i) {
    const WBuilding& b = w_->bld[best[i].b];
    g.occluder({{b.x + b.ux * b.ox - b.uz * b.oz, b.y, b.z + b.uz * b.ox + b.ux * b.oz}, b.ohw - .1f, b.ohd - .1f, b.oh, b.ux, b.uz});
  }
  std::sort(list, list + n, [](const Sec& a, const Sec& b) { return a.d < b.d; });
  for (int i = 0; i < n; ++i) sector(g, list[i].s, list[i].d);
  if (const Assets* f = s_->far()) {  // montes y mar fuera del mapa
    static const float O[5][2] = {{1000, -150}, {-150, 475}, {2150, 475}, {-150, 1125}, {2150, 1125}};
    for (size_t i = 0; i < 5; ++i) g.draw(f->mesh(kSectors + i), translate({O[i][0], 0, O[i][1]}), nullptr, true);
    // El mar sigue a la camara a saltos del periodo de su textura: parece infinito.
    g.draw(f->mesh(kSectors + 5), translate({floorf(c.eye.x / 30) * 30, 0, 990}), nullptr, true);
  }
}
void WorldView::flush(Gfx& g) {
  g.sprites(tree_.s, tree_.n, tree_.tex, tree_.pal, CF_HOLES, 60);
  for (auto& h : halo_) g.sprites(h.s, h.n, h.tex, h.pal, CF_LIGHT, 5);
  g.sprites(smoke_.s, smoke_.n, smoke_.tex, smoke_.pal, CF_LIGHT, 4);
  g.sprites(star_.s, star_.n, star_.tex, star_.pal, CF_LIGHT, 2);
}
}  // namespace gp4
