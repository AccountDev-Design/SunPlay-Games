#include "game/world/view.h"
#include <algorithm>
#include <cstring>
namespace gp4 {
using vi::maxF2;
using vi::minF2;
using vi::mundo;
namespace {
enum : uint8_t { PF_SHADOW = 1, PF_NIGHT = 2 };
struct PropRule {
  float dist;     // hasta donde se dibuja la malla
  int8_t cell;    // silueta para mas lejos (-1 = desaparece)
  float hw, h;    // tamano de la silueta
  uint8_t flags;
};
constexpr PropRule R[(int)PropKind::Count] = {
    {90, -1, 0, 0, PF_NIGHT},  {56, -1, 0, 0, PF_NIGHT}, {50, 0, 3.4f, 13.f, PF_SHADOW}, {46, 1, 3.25f, 11.1f, PF_SHADOW},  // farolas y palmeras
    {40, 2, 2.7f, 7.3f, PF_SHADOW}, {40, 3, 1.85f, 8.6f, PF_SHADOW}, {34, 4, 2.2f, 9.3f, PF_SHADOW}, {28, 5, .9f, .9f, 0},
    {38, -1, 0, 0, 0}, {30, -1, 0, 0, 0}, {30, -1, 0, 0, 0}, {120, -1, 0, 0, 0}, {48, -1, 0, 0, 0}, {80, -1, 0, 0, 0}, {90, -1, 0, 0, PF_NIGHT},
    {46, -1, 0, 0, 0}, {170, -1, 0, 0, 0}, {210, -1, 0, 0, 0}, {900, -1, 0, 0, 0}, {52, 7, 1.4f, 2.5f, 0}, {90, -1, 0, 0, 0}, {60, -1, 0, 0, 0},
    {38, -1, 0, 0, 0}, {48, -1, 0, 0, 0}, {420, -1, 0, 0, 0}, {240, -1, 0, 0, 0}, {80, -1, 0, 0, PF_NIGHT}, {56, -1, 0, 0, 0}, {60, -1, 0, 0, 0},
    {50, -1, 0, 0, 0}, {40, 6, 1.25f, 1.1f, 0}, {900, -1, 0, 0, 0}, {150, -1, 0, 0, 0}, {32, -1, 0, 0, 0}};
}  // namespace

M4 onSlope(V3 p, V3 n, float yaw) {
  const V3 f0{sinF(yaw), 0, cosF(yaw)}, x = norm(cross(n, f0)), z = cross(x, n);
  M4 r;
  r.m[0] = x.x, r.m[1] = x.y, r.m[2] = x.z, r.m[4] = n.x, r.m[5] = n.y, r.m[6] = n.z, r.m[8] = z.x, r.m[9] = z.y, r.m[10] = z.z;
  r.m[12] = p.x, r.m[13] = p.y, r.m[14] = p.z;
  return r;
}
bool WorldView::begin(WorldData* w, Streamer* s, const Assets* common) {
  w_ = w, s_ = s, common_ = common;
  for (int i = 0; i < (int)PropKind::Count; ++i)
    if (!(prop_[i] = common->find(kPropName[i]))) return false;
  pool_ = common->find("lightpool"), shTree_ = common->find("sh_tree");
  if (!pool_ || !shTree_) return false;
  auto batch = [&](Batch& b, const char* n, int cap) {
    const ObjSet* o = common->find(n);
    if (!o) return false;
    b = {o->lod[0]->cl[0].tex, (int16_t)o->lod[0]->cl[0].pal, 0, cap, (Sprite*)bigAlloc((size_t)cap * sizeof(Sprite))};
    return b.s != nullptr;
  };
  static const char* const H[HC_COUNT] = {"halo0", "halo1", "halo2", "halo3", "halo4"};
  bool ok = batch(tree_, "sprites", kMaxSprites) && batch(smoke_, "smoke", 300) && batch(star_, "star", 96);
  for (int i = 0; i < HC_COUNT; ++i) ok = ok && batch(halo_[i], H[i], 160);
  // Arboles y arbustos: donde empieza y donde acaba lo pintado en cada fila de su dibujo. Alrededor de la copa hay mas hueco que hojas
  uint8_t* recorte = ok ? (uint8_t*)bigAlloc((size_t)(4 << common->bank().tex[tree_.tex].hlog) * 8) : nullptr;
  if (!recorte) return false;
  recorte_ = recorte;
  const PackSet* c = prop_[(int)PropKind::Container]->info;
  for (int i = 0; i < 4; ++i) contRc_[i] = {c->paint[0], c->paint[i]};
  seen_ = (Seen*)bigAlloc(kSeen * sizeof(Seen)), wall_ = (Wall*)bigAlloc(kWalls * sizeof(Wall)), shade_ = (Gfx::Shade*)bigAlloc(kShades * sizeof(Gfx::Shade));
  // Cada semaforo mira a los coches de un brazo del cruce mas cercano.
  signalArm_ = (int16_t*)bigAlloc((size_t)w->nprop * 2);
  if (!ok || !signalArm_ || !seen_ || !wall_ || !shade_) return false;
  w->use(this);
  return true;
}
void WorldView::pageIn(int slot) {
  nhide_ = 0;
  for (int i = 0; i < WorldData::nprop; ++i) {    // tambien los de las paginas vecinas: sus cruces del borde acaban de completarse
    const WProp& q = w_->prop[i];
    if (q.kind != (int)PropKind::Signal) { if (i / WorldData::kP == slot) signalArm_[i] = -1; continue; }
    signalArm_[i] = -1;
    const float a = (float)q.yaw * (2 * PI / 256);
    int bn = -1;
    float bd = 40 * 40;
    for (int n = i / WorldData::kP * WorldData::kN, z = n + WorldData::kN; n < z; ++n) {
      const WNode& k = w_->node[n];
      if (k.type != WN_SIGNAL || !k.narms) continue;
      const float d = (k.x - q.x) * (k.x - q.x) + (k.z - q.z) * (k.z - q.z);
      if (d < bd) bd = d, bn = n;
    }
    if (bn < 0) continue;
    const WNode& k = w_->node[bn];
    float best = -2;
    for (int j = 0; j < k.narms && j < 8; ++j) {
      const int ar = w_->arm[k.firstArm + j], e = ar >> 1;
      const WEdge& E = w_->edge[e];
      const V3 p = w_->along(e, ar & 1 ? E.len - fminf(E.len, 14) : fminf(E.len, 14), 0);
      const V3 d = norm({p.x - k.x, 0, p.z - k.z});
      const float c1 = d.x * sinF(a) + d.z * cosF(a);
      if (c1 > best) best = c1, signalArm_[i] = (int16_t)(bn * 8 + j);
    }
  }
}
void WorldView::push(Batch& b, V3 base, float hw, float h, float light, int cell, int cells) {
  if (b.n == b.cap) return;
  b.s[b.n++] = {base, hw, h, (uint8_t)clampf(light * 255, 0, 252), (uint8_t)cell, (uint8_t)cells, 0};
}
void WorldView::halo(V3 p, float size, float light, HaloColor c) { if (lightQ == 2 || (lightQ && len(p - cam_.eye) < 70)) push(halo_[c], {p.x, p.y - size / 2, p.z}, size / 2, size, light); }
void WorldView::star(V3 p, float size, float light) { push(star_, {p.x, p.y - size / 2, p.z}, size / 2, size, light); }
void WorldView::smoke(V3 p, float size, float light) { if (particles) push(smoke_, {p.x, p.y - size / 2, p.z}, size / 2, size, light); }
void WorldView::object(Gfx& g, const ObjSet& s, const M4& m, const M4* bones, const Recolor* rc, int nrc, int boost) const {
  g.draw(s.pick(len(m.pos() - cam_.eye) / p_.lod), m, bones, false, rc, nrc, boost);
}
void WorldView::shadow(Gfx& g, const ObjSet& s, V3 p, V3 n, float yaw, float k) const {
  if (!shadowQ || (shadowQ < 2 && len(p - cam_.eye) > 16)) return;
  M4 m = onSlope(p + n * .025f, n, yaw);
  if (k != 1) for (int i = 0; i < 12; ++i) m.m[i] *= k;
  g.draw(*s.lod[0], m);
}
void WorldView::lightPool(Gfx& g, V3 p, V3 n, float r) {
  if (!lightQ) return;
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
  for (int k = 0; k < nhide_; ++k) if (hide_[k] == i) return true;
  return false;
}
bool WorldView::hideProp(int i) {
  if (hidden(i)) return false;
  if (nhide_ == 24) memmove(hide_, hide_ + 1, 23 * sizeof(int)), --nhide_;
  hide_[nhide_++] = i;
  return true;
}
void WorldView::props(Gfx& g, int s, float sd) {
  const float lod = p_.lod, thin = sd > 150 ? 0 : 1;
  for (WorldData::Range q_ = w_->props(s); q_.a < q_.b; ++q_.a) {
    const uint32_t i = q_.a;
    const WProp& q = w_->prop[i];
    const PropRule& r = R[q.kind];
    const float x = q.x, z = q.z, dx = x - cam_.eye.x, dz = z - cam_.eye.z, d2 = dx * dx + dz * dz, ahead = dx * fwd_.x + dz * fwd_.z, far = r.dist * lod;
    const bool night = r.flags & PF_NIGHT && p_.night > .3f;
    if (ahead < -8 || (d2 > far * far && r.cell < 0 && !night)) continue;
    const float y = q.y, k = (float)q.scale * (1 / 64.f);
    if (night && d2 < 240 * 240) {
      const bool tall = q.kind == (int)PropKind::Lamp;
      const float a = (float)q.yaw * (2 * PI / 256);
      const bool poste = q.kind == (int)PropKind::Pole;   // el de concreto lleva su luminaria en un brazo corto
      const V3 head = tall ? V3{x - cosF(a) * 1.9f, y + 7.1f, z + sinF(a) * 1.9f} : poste ? V3{x - cosF(a) * 1.35f, y + 7.4f, z + sinF(a) * 1.35f} : V3{x, y + (q.kind == (int)PropKind::Kiosk ? 2.1f : 3.5f), z};
      halo(head, tall ? 2.2f : poste ? 1.8f : 1.5f, .8f * p_.night);
      if (d2 < 52 * 52) {
        if (nearLamps_ < 24) lamp_[nearLamps_++] = head;
        lightPool(g, {head.x, y + (tall ? .02f : .05f), head.z}, {0, 1, 0}, tall ? 6.2f : poste ? 5.4f : 3.8f);
      }
    }
    if (d2 > far * far) {
      if (r.cell >= 0 && d2 < 300 * 300 * lod && (thin > 0 || (i & 1))) push(tree_, {x, y - .15f, z}, r.hw * k, r.h * k, .62f, r.cell, 8), ++stats.sprites;
      continue;
    }
    if (nhide_ && hidden((int)i)) continue;
    if (!g.visible({x, y + 4, z}, 6)) continue;
    M4 m = rotY((float)q.yaw * (2 * PI / 256));
    if (q.scale != 64) for (int j = 0; j < 12; ++j) m.m[j] *= k;
    m.m[12] = x, m.m[13] = y, m.m[14] = z;
    const float d = sqrtf(d2) / (lod * fine_);
    const ObjSet& o = *prop_[q.kind];
    ++stats.props;
    if (q.kind == (int)PropKind::Container) {
      for (int j = 0; j < (q.variant ? q.variant : 1) && j < 4; ++j) {
        M4 t = m;
        t.m[13] += (float)j * 2.6f;
        g.draw(o.pick(d), t, nullptr, false, &contRc_[(i * 7 + (uint32_t)j * 5) & 3], 1);
      }
      continue;
    }
    g.draw(o.pick(d), m, nullptr, false, nullptr, 0, night ? 40 : 0);
    if (r.flags & PF_SHADOW && d < 30) shadow(g, *shTree_, {x, y, z}, {0, 1, 0}, 0, k);
    if (q.kind == (int)PropKind::Signal && signal_ && signalArm_[i] >= 0) {
      const int c = signal_[signalArm_[i]];
      const float a = (float)q.yaw * (2 * PI / 256), sx = sinF(a), cz = cosF(a), py = c == 0 ? .33f : c == 1 ? 0.f : -.33f;
      static const HaloColor C[3] = {HC_RED, HC_WARM, HC_GREEN};
      halo({x - 3.3f * cz + .2f * sx, y + 5.2f + py, z + 3.3f * sx + .2f * cz}, .95f, 1, C[c]);
      halo({x + .3f * sx, y + 3.f + py * .9f, z + .3f * cz}, .8f, 1, C[c]);
    }
  }
}
void WorldView::sector(Gfx& g, int s, float d) {
  const vi::NearSlot* n = s_->obra.near(s);
  if (!n) {
    if (const vi::FarSlot* f = s_->obra.far(s); f && f->mesh.ncl) s_->obra.seen(f), g.draw(f->mesh, translate(vi::chunkOrigin(s, f->y)), nullptr, true);
    if (d < 260) props(g, s, d);
    return;
  }
  ++stats.sectors;
  const M4 at = translate(vi::chunkOrigin(s, n->y));
  if (n->pave.ncl) g.draw(n->pave, at, nullptr, true);
  if (n->land.ncl) g.draw(n->land, at, nullptr, true);
  props(g, s, d);
}
// Hasta que fila tapa una caja en cada columna de 4 puntos. Si parte de ella queda detras de la camara, se recorta.
bool WorldView::silhouette(V3 base, V3 ax, V3 az, float h, int& c0, int& c1, int16_t* top) const {
  constexpr float NEAR = .6f;
  const V3 d = base - cam_.eye;
  const float cx = (float)W_ * .5f, cy = (float)H_ * .5f;
  const float c[3] = {dot(d, right_), dot(d, up_), dot(d, look_)}, u[3] = {dot(ax, right_), dot(ax, up_), dot(ax, look_)}, v[3] = {dot(az, right_), dot(az, up_), dot(az, look_)}, t[3] = {right_.y * h, up_.y * h, look_.y * h};
  static const float SU[4] = {-1, 1, 1, -1}, SV[4] = {-1, -1, 1, 1};
  float X[2][6], Y[2][6];
  int n[2] = {0, 0};
  for (int f = 0; f < 2; ++f) {  // 0 tejado, 1 suelo
    float P[4][3];
    for (int k = 0; k < 4; ++k) for (int q = 0; q < 3; ++q) P[k][q] = c[q] + SU[k] * u[q] + SV[k] * v[q] + (f ? 0 : t[q]);
    for (int k = 0; k < 4; ++k) {
      const float *a = P[k], *b = P[(k + 1) & 3];
      if (a[2] >= NEAR) { const float w = focal_ / a[2]; X[f][n[f]] = cx + a[0] * w, Y[f][n[f]++] = cy - a[1] * w; }
      if ((a[2] >= NEAR) != (b[2] >= NEAR)) { const float m = (NEAR - a[2]) / (b[2] - a[2]), w = focal_ / NEAR; X[f][n[f]] = cx + (a[0] + (b[0] - a[0]) * m) * w, Y[f][n[f]++] = cy - (a[1] + (b[1] - a[1]) * m) * w; }
    }
    if (n[f] < 3) return false;
  }
  float lo = -1e9f, hi = 1e9f;
  for (int f = 0; f < 2; ++f) {
    float l = 1e9f, r = -1e9f;
    for (int k = 0; k < n[f]; ++k) l = minF2(l, X[f][k]), r = maxF2(r, X[f][k]);
    lo = maxF2(lo, l), hi = minF2(hi, r);
  }
  c0 = (int)clampf(ceilf(lo / step_), 0, (float)cols_), c1 = (int)clampf(floorf(hi / step_), 0, (float)cols_) - 1;
  if (c0 > c1) return false;
  struct { float p, r, y, m; } edge[6];
  int ne = 0;
  for (int i = 0; i < n[0]; ++i) {
    const int j = i + 1 < n[0] ? i + 1 : 0;
    const float p = minF2(X[0][i], X[0][j]), r = maxF2(X[0][i], X[0][j]);
    if (r - p >= .01f) { const float m = (Y[0][j] - Y[0][i]) / (X[0][j] - X[0][i]); edge[ne++] = {p, r, Y[0][i] - m * X[0][i], m}; }
  }
  auto high = [&](int k) {                        // en cada orilla de la columna, la arista mas alta; de las dos orillas, la mas baja
    const float at = (float)k * step_;
    float y = 1e9f;
    for (int i = 0; i < ne; ++i) if (at >= edge[i].p && at <= edge[i].r) y = minF2(y, edge[i].y + edge[i].m * at);
    return y;
  };
  float before = high(c0);
  for (int k = c0; k <= c1; ++k) {
    const float after = high(k + 1), low = maxF2(maxF2(before, after), -30000);
    const int up = low > 30000 ? 32767 : (int)low;
    top[k] = (int16_t)(up + (low <= 30000 && low > (float)up));   // hacia abajo
    before = after;
  }
  return c0 <= c1;
}
// Casas por casillas de 39 m, de cerca a lejos. Cada casilla tapa con sus tres casas mayores; lo que queda detras ni se transforma
void WorldView::buildings(Gfx& g, const int16_t* sub, int n) {
  const V3 e = cam_.eye;
  int m = 0;
  for (int i = 0; i < n; ++i) {
    const vi::NearSlot* q = s_->obra.near(sub[i]);
    if (!q) continue;                                             // van en la malla lejana del trozo
    const int in = vi::Mundo::inBig(sub[i]), p = mundo->pageOf(vi::Mundo::bigOf(sub[i]));
    if (p < 0) continue;
    const vi::Grupo* G = mundo->grupo(p);
    for (int k = 0; k < 9 && m < kSeen; ++k) {
      if (!q->grupo[k].ncl) continue;
      const vi::Grupo& b = G[(in / 4 * 3 + k / 3) * vi::kGrupos + in % 4 * 3 + k % 3];
      const float H = (b.y1 - b.y0) * .5f, dx = b.x - e.x, dz = b.z - e.z;
      if (!b.n || !g.visible({b.x, b.y0 + H, b.z}, sqrtf(b.r * b.r + H * H) + 2)) continue;
      seen_[m++] = {sqrtf(dx * dx + dz * dz) - b.r, sub[i], (int16_t)k};
    }
  }
  std::sort(seen_, seen_ + m, [](const Seen& a, const Seen& b) { return a.near < b.near; });
  int16_t horizon[kCols];
  for (int16_t& h : horizon) h = 32767;
  int waiting = 0, shades = 0;
  const float level = sqrtf(look_.x * look_.x + look_.z * look_.z), cx = (float)W_ * .5f, cy = (float)H_ * .5f;
  float next = 1e9f;                             // el muro en espera que antes queda por delante
  for (int i = 0; i < m; ++i) {
    const Seen& a = seen_[i];
    const int in = vi::Mundo::inBig(a.sub), page = mundo->pageOf(vi::Mundo::bigOf(a.sub));
    const vi::Grupo& b = mundo->grupo(page)[(in / 4 * 3 + a.g / 3) * vi::kGrupos + in % 4 * 3 + a.g % 3];
    const bool due = next <= a.near;              // lo que ya queda entero por delante de esta casilla levanta el horizonte
    if (due) next = 1e9f;
    for (int k = 0; due && k < waiting;) {
      Wall& w = wall_[k];
      if (w.far > a.near) { next = minF2(next, w.far), ++k; continue; }
      for (int c = w.c0; c <= w.c1; ++c) horizon[c] = std::min(horizon[c], w.top[c]);
      if (k != --waiting) w = wall_[waiting];
    }
    int bottom = 32767;
    if (occlude) {
      int8_t known[kShades];                       // de cada casa cercana: 1 la tiene delante, 0 no, -1 sin mirar
      memset(known, -1, sizeof known);
      auto behind = [&](int k) {
        if (known[k] < 0) known[k] = shade_[k].behind(b.x, b.z, b.r, b.r);
        return known[k] == 1;
      };
      const float r2 = b.r + .6f, dx = b.x - e.x, dz = b.z - e.z, yt = b.y1 + 2.6f - e.y, yb = b.y0 - 2 - e.y, f = dx * look_.x + dz * look_.z, s = dx * right_.x + dz * right_.z;
      const float u0 = f - r2 * level, u1 = f + r2 * level, w0 = u0 + minF2(yt * look_.y, yb * look_.y), w1 = u1 + maxF2(yt * look_.y, yb * look_.y);
      if (level > .3f && w0 > 1) {
        const float lo = s - r2, hi = s + r2, g0 = (level * yt - look_.y / level * u0) / (u0 + yt * look_.y), g1 = (level * yt - look_.y / level * u1) / (u1 + yt * look_.y);
        const int c0 = std::max(0, (int)floorf((cx + lo * focal_ / (lo < 0 ? w0 : w1)) / step_)), c1 = std::min(cols_ - 1, (int)floorf((cx + hi * focal_ / (hi > 0 ? w0 : w1)) / step_)), t = (int)(cy - maxF2(g0, g1) * focal_) - 2;
        int c = c0;
        for (; c <= c1; ++c) {
          if (horizon[c] <= t) continue;
          int k = 0;
          while (k < shades && !(shade_[k].top[c] <= t && behind(k))) ++k;
          if (k == shades) break;
        }
        if (c > c1) { ++stats.hidden; continue; }
        bottom = -1;                              // la columna menos tapada decide desde que fila no se ve nada
        for (c = c0; c <= c1; ++c) { int h = horizon[c]; for (int k = 0; k < shades; ++k) if (shade_[k].top[c] < h && behind(k)) h = shade_[k].top[c]; bottom = std::max(bottom, h); }
        if (bottom < 0) bottom = 32767;
      }
    }
    const vi::NearSlot* q = s_->obra.near(a.sub);
    if (!q) continue;
    const float dist = maxF2(0, a.near), close = 20 * lod() * (escaso() ? .6f : 1);
    const Mesh* use = &q->grupo[a.g];
    float y = q->y;
    if (dist < close + 7) if (const vi::DetailSlot* t = s_->obra.detail(a.sub * 9 + a.g, dist, dist < close)) use = &t->mesh, y = t->y, ++stats.details;
    g.drawAbove(*use, translate(vi::chunkOrigin(a.sub, y)), dist, bottom);
    ++stats.buildings;
    // Y ahora tapan sus casas mayores
    if (a.near > 210 || !occlude) continue;
    for (int j = 0; j < 3; ++j) {
      if (b.muro[j] == 0xFFFF) break;
      const vi::Building h = mundo->casa(vi::Mundo::casaId(page, b.muro[j]));
      const float H = vi::buildingHeight(h), dx = h.x - e.x, dz = h.z - e.z, Rr = h.radius(), near = sqrtf(dx * dx + dz * dz) - Rr;
      if (h.y + H < e.y + .5f) continue;
      const bool front = shades < kShades && near < 70;
      if (!front && waiting >= kWalls) continue;
      const float w2 = h.w() * .5f - .1f, d2 = h.d() * .5f - .1f, base = h.y - 1.5f;
      const V3 mid{h.x, base, h.z};
      Gfx::Shade sh;
      sh.x = mid.x, sh.z = mid.z, sh.ux = h.c, sh.uz = -h.s, sh.hx = w2, sh.hz = d2, sh.look(e);
      if (!sh.sx && !sh.sz) continue;              // la camara esta dentro de su planta
      int c0, c1;
      if (!silhouette(mid, {h.c * w2, 0, -h.s * w2}, {h.s * d2, 0, h.c * d2}, h.y + H - .1f - base, c0, c1, sh.top)) continue;
      if (waiting < kWalls) { Wall& w = wall_[waiting++]; w.c0 = (int16_t)c0, w.c1 = (int16_t)c1, memcpy(w.top + c0, sh.top + c0, (size_t)(c1 - c0 + 1) * 2), w.far = near + 2 * Rr, next = minF2(next, w.far); }
      if (!front) continue;
      Gfx::Shade& q2 = shade_[shades++];
      q2 = sh;
      for (int c = 0; c < kCols; ++c) if (c < c0 || c > c1) q2.top[c] = 32767;
      g.occluder(q2);
    }
  }
}
void WorldView::draw(Gfx& g, const Camera& c, const Params& p) {
  cam_ = c, p_ = p;
  look_ = norm(c.at - c.eye), right_ = norm(cross(look_, V3{0, 1, 0})), up_ = cross(right_, look_);
  fwd_ = norm(V3{look_.x, 0, look_.z});
  W_ = g.width(), H_ = g.height(), step_ = (float)g.occStep(), cols_ = W_ / g.occStep(), focal_ = (float)H_ * .5f / tanf(c.fovY * PI / 360);
  fine_ = clampf(focal_ / 451, .62f, 1.15f);     // 451: la de 800 x 480 con el campo de vision de fabrica
  stats = Stats{}, lods = LodCount{};
  tree_.n = smoke_.n = star_.n = nearLamps_ = 0;
  for (auto& h : halo_) h.n = 0;
  if (p.interior) return;
  g.setScroll(fmodf(p.time * .02f, 1.f), fmodf(p.time * .013f, 1.f));
  s_->lod = clampf(p.lod, .7f, 1);
  const float reach = s_->reach = minF2(c.zFar, p.reach);
  const int si = (int)floorf(c.eye.x / kSectorSize), sj = (int)floorf(c.eye.z / kSectorSize), Q = (int)(reach / kSectorSize) + 1;
  struct Sec { float d; int16_t s; } list[330];
  int n = 0;
  for (int j = std::max(0, sj - Q); j <= std::min(kSectorsZ - 1, sj + Q); ++j)
    for (int i = std::max(0, si - Q); i <= std::min(kSectorsX - 1, si + Q); ++i) {
      const float x0 = (float)i * kSectorSize, z0 = (float)j * kSectorSize, mx = x0 + kSectorSize / 2 - c.eye.x, mz = z0 + kSectorSize / 2 - c.eye.z;
      if (mx * fwd_.x + mz * fwd_.z < -100) continue;
      const float dx = c.eye.x - clampf(c.eye.x, x0, x0 + kSectorSize), dz = c.eye.z - clampf(c.eye.z, z0, z0 + kSectorSize), d = sqrtf(dx * dx + dz * dz);
      // Fuera del cono de vista, ni mirarlo: el angulo horizontal es lo que manda
      if (d > 90) { const float side = fabsf(mx * right_.x + mz * right_.z), front = mx * fwd_.x + mz * fwd_.z; if (side - 95 > front * ((float)W_ * .5f / focal_) + (fabsf(look_.y) > .5f ? 200 : 40)) continue; }
      if (d < reach && n < 330) list[n++] = {d, (int16_t)(j * kSectorsX + i)};
    }
  std::sort(list, list + n, [](const Sec& a, const Sec& b) { return a.d < b.d; });
  int16_t subs[330] = {};
  float dist[330];
  for (int i = 0; i < n; ++i) subs[i] = list[i].s, dist[i] = list[i].d;
  buildings(g, subs, n);                   // primero: lo que tapan decide que suelo se dibuja
  g.open();
  for (int i = 0; i < n; ++i) sector(g, subs[i], dist[i]);
}
void WorldView::flush(Gfx& g) {
  g.sprites(tree_.s, tree_.n, tree_.tex, tree_.pal, CF_HOLES, 50);
  for (auto& h : halo_) g.sprites(h.s, h.n, h.tex, h.pal, CF_LIGHT, 5);
  g.sprites(smoke_.s, smoke_.n, smoke_.tex, smoke_.pal, CF_LIGHT, 4);
  g.sprites(star_.s, star_.n, star_.tex, star_.pal, CF_LIGHT, 2);
}
}  // namespace gp4
