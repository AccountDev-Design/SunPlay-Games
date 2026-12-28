#include "game/vehicles/destrozos.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
// ---- Chapa ---------------------------------------------------------------------------------------------------------------------
Chapa chapaDe(const Vehicle& c) {
  float k = 0;
  for (float d : c.chapa) k = fmaxf(k, d);
  return k > .55f ? Chapa::Destrozada : k > .12f ? Chapa::Abollada : Chapa::Intacta;
}
void hundir(Vehicle& c, V3 at, float dv) {
  if (c.kind == CarKind::Moto || dv < 2.5f) return;
  const CarDims& D = Vehicles::dims(c.kind);
  const V3 r = at - c.p, f = c.fwd(), s = c.side();
  const float z = (r.x * f.x + r.z * f.z) / (D.length * .5f), x = (r.x * s.x + r.z * s.z) / (D.width * .5f), k = clampf((dv - 2.5f) * .09f, 0, .8f);
  const float mid = 1 - .6f * smooth(.75f, 1, fabsf(z));   // en una esquina se hunde sobre todo la punta
  auto add = [&](int q, float w) { c.chapa[q] = fminf(1, c.chapa[q] + k * w); };
  add(Z_MORRO, smooth(.5f, .92f, z)), add(Z_COLA, smooth(.5f, .92f, -z)), add(Z_IZQ, smooth(.5f, .92f, x) * mid), add(Z_DER, smooth(.5f, .92f, -x) * mid);
}
uint8_t guardarChapa(const Vehicle& c) {
  int g = 0;
  for (int i = 0; i < 4; ++i) g |= (int)(c.chapa[i] * 3 + .5f) << (i * 2);
  return (uint8_t)g;
}
void ponerChapa(Vehicle& c, uint8_t g, int id) {
  if (g) { for (int i = 0; i < 4; ++i) c.chapa[i] = (float)(g >> (i * 2) & 3) / 3; return; }
  const float bad = clampf((85 - c.health) / 70, 0, 1);
  if (bad <= 0) return;
  const uint32_t h = vi::hash((uint32_t)id, 0x60);
  for (int i = 0; i < 4; ++i) c.chapa[i] = fmaxf(0, bad * ((float)(h >> (i * 8) & 255) / 255 * 1.4f - .3f));
  c.chapa[h & 1] = fmaxf(c.chapa[h & 1], bad * .7f);
}
struct Planos { float zf, zr, x; };              // donde empiezan el morro, la cola y los costados
static Planos planos(ModelKind k) {
  const CarDims& D = Vehicles::dims(k);
  const DoorCard& d = catalogue.doors(k);
  Planos p{D.length * .22f, D.length * -.27f, D.width * .27f};
  if (d.front() && k != CarKind::Bus) p.zf = fmaxf((float)d.za * .001f + .03f, D.length * .16f);   // por delante de la bisagra
  if (d.rear() && k != CarKind::Bus) p.zr = fminf((float)d.zd * .001f - .03f, D.length * -.2f);
  return p;
}
enum { B_MORRO = 5, B_COLA, B_IZQ, B_DER, B_MI, B_MD, B_CI, B_CD };   // los huesos 1 a 4 son las puertas
static_assert(huesoRueda(0) == B_MI && huesoRueda(3) == B_CD);
void repartirZonas(const Mesh& m, ModelKind k) {
  if (k == CarKind::Moto) return;
  const Planos p = planos(k);
  const int zf = (int)(p.zf / m.scale), zr = (int)(p.zr / m.scale), x = (int)(p.x / m.scale);
  PVtx* v = const_cast<PVtx*>(m.v);              // el paquete es nuestro: esta en memoria, recien leido
  for (uint32_t i = 0; i < m.nv; ++i) {
    const int b = v[i].bones >> 4;
    if ((b >= 1 && b <= 4) || v[i].weight != 255) continue;
    const int a = v[i].z > zf ? 0 : v[i].z < zr ? 1 : 2, s = v[i].x > x ? 0 : v[i].x < -x ? 1 : 2;
    static const uint8_t B[3][3] = {{B_MI, B_MD, B_MORRO}, {B_CI, B_CD, B_COLA}, {B_IZQ, B_DER, 0}};
    v[i].bones = (uint8_t)(B[a][s] << 4);
  }
}
bool zonas(const Vehicle& c, ModelKind k, M4* b) {
  if (k == CarKind::Moto) return false;
  const float* d = c.chapa;
  if (d[0] + d[1] + d[2] + d[3] < .08f && !(c.roto & 15)) return false;
  const Planos p = planos(k);
  const float D = Vehicles::dims(k).length;
  auto end = [&](float z0, float q, float skew) {  // el plano z = z0 no se mueve: se acorta, cae y se tuerce a partir de el
    M4 m;
    const float a = q * fminf(.34f, .55f / (D * .5f - fabsf(z0) + .01f)), drop = q * .17f * (z0 > 0 ? 1.f : -1.f), side = q * skew;
    m.m[8] = side, m.m[9] = -drop, m.m[10] = 1 - a;
    m.m[12] = -side * z0, m.m[13] = drop * z0, m.m[14] = a * z0;
    return m;
  };
  auto flank = [&](float x0, float q) {            // el plano x = x0 no se mueve: el costado se mete hacia dentro
    M4 m;
    m.m[0] = 1 - .3f * q, m.m[12] = .3f * q * x0;
    return m;
  };
  const float way = c.driver & 1 ? .13f : -.13f;
  const M4 F = end(p.zf, d[Z_MORRO], way), R = end(p.zr, d[Z_COLA], way), I = flank(p.x, d[Z_IZQ]), E = flank(-p.x, d[Z_DER]);
  b[B_MORRO] = F, b[B_COLA] = R, b[B_IZQ] = I, b[B_DER] = E;
  b[B_MI] = F * I, b[B_MD] = F * E, b[B_CI] = R * I, b[B_CD] = R * E;
  for (int i = 0; i < 4; ++i) {
    if (c.roto >> i & 1) { M4 none; for (float& q : none.m) q = 0; none.m[15] = 1, none.m[14] = (p.zf + p.zr) * .5f, none.m[13] = .5f; b[1 + i] = none; }   // se queda en un punto: no se dibuja
    else b[1 + i] = b[1 + i] * (i & 1 ? E : I);
  }
  return true;
}
// ---- Piezas y particulas ---------------------------------------------------------------------------------------------------------
bool Destrozos::begin(const Assets* a, uint16_t paint) {
  const ObjSet* o = a->find("colores");           // una pieza por color (herramientas/armas.cpp): la primera es el negro mate
  if (!o) return false;
  uint16_t dark = o->lod[0]->cl[0].pal;
  for (uint32_t i = 0; i < o->lod[0]->ncl; ++i) if (o->lod[0]->cl[i].cx < .5f) dark = o->lod[0]->cl[i].pal;
  if (!f_ && !(f_ = (Forma*)bigAlloc(sizeof(Forma) * kFormas))) return false;
  for (int i = 0; i < kFormas; ++i) if (!shape(i, paint, dark)) return false;
  clear();
  return true;
}
void Destrozos::clear() {
  for (Mota& q : m_) q.t = 0;
  for (Trozo& q : z_) q.t = 0;
}
// Parachoques, puerta y trozo de plastico: unas pocas cajas, en dos grupos (pintura y negro)
bool Destrozos::shape(int k, uint16_t paint, uint16_t dark) {
  struct B { V3 c, s; bool dark; };
  static const B P0[] = {{{0, 0, 0}, {1.05f, .20f, .10f}, false}, {{.66f, 0, -.07f}, {.32f, .20f, .10f}, false}, {{-.66f, 0, -.07f}, {.32f, .20f, .10f}, false}, {{0, -.02f, .055f}, {.70f, .07f, .03f}, true}};
  static const B P1[] = {{{0, -.16f, 0}, {.06f, .60f, 1.00f}, false}, {{0, .46f, -.05f}, {.04f, .05f, .84f}, true}, {{0, .30f, -.46f}, {.04f, .34f, .05f}, true}, {{0, .28f, .36f}, {.04f, .36f, .05f}, true}};
  static const B P2[] = {{{0, 0, 0}, {.34f, .05f, .24f}, true}, {{.12f, .03f, .05f}, {.16f, .04f, .10f}, true}};
  static const struct { const B* b; int n; } S[kFormas] = {{P0, 4}, {P1, 4}, {P2, 2}};
  Forma& f = f_[k];
  constexpr float kUnit = 1 / 16000.f;
  int nv = 0, ni = 0, nc = 0;
  for (int pass = 0; pass < 2; ++pass) {
    Cluster* q = nullptr;
    for (int i = 0; i < S[k].n; ++i) {
      const B& r = S[k].b[i];
      if (r.dark != (pass == 1)) continue;
      if (nv + 24 > kVert || ni + 36 > kInd) return false;
      if (!q) q = &f.cl[nc++], *q = Cluster{}, q->coneSin = 255, q->alpha = 32, q->tex = -1, q->pal = pass ? dark : paint, q->flags = CF_FLAT, q->vofs = (uint32_t)nv, q->iofs = (uint32_t)ni, q->r = 1.1f;
      for (int s = 0; s < 6; ++s) {
        const int ax = s >> 1, u = (ax + 1) % 3, w = (ax + 2) % 3, base = q->nv;
        const float g = s & 1 ? -1.f : 1.f, h[3] = {r.s.x * .5f, r.s.y * .5f, r.s.z * .5f}, c[3] = {r.c.x, r.c.y, r.c.z};
        for (int j = 0; j < 4; ++j) {
          float o[3];
          o[ax] = c[ax] + g * h[ax], o[u] = c[u] + (j == 1 || j == 2 ? 1.f : -1.f) * h[u], o[w] = c[w] + (j > 1 ? 1.f : -1.f) * h[w];
          PVtx& v = f.v[nv++];
          v = PVtx{};
          v.x = (int16_t)(o[0] / kUnit), v.y = (int16_t)(o[1] / kUnit), v.z = (int16_t)(o[2] / kUnit);
          (ax == 0 ? v.nx : ax == 1 ? v.ny : v.nz) = (int8_t)(127 * g);
          v.ao = 240, v.weight = 255, ++q->nv;
        }
        static const uint8_t T[2][6] = {{0, 1, 2, 0, 2, 3}, {0, 2, 1, 0, 3, 2}};
        for (int j = 0; j < 6; ++j) f.idx[ni++] = (uint8_t)(base + T[s & 1][j]);
        q->nt += 2;
      }
    }
  }
  f.mesh = Mesh{};
  f.mesh.scale = kUnit, f.mesh.bound.r = 1.1f, f.mesh.v = f.v, f.mesh.idx = f.idx, f.mesh.cl = f.cl, f.mesh.nv = (uint32_t)nv, f.mesh.nidx = (uint32_t)ni, f.mesh.ncl = (uint32_t)nc;
  return true;
}
void Destrozos::echa(Clase k, V3 p, V3 v, float life, float size) {
  if (motas <= 0) return;
  at_ = (at_ + 1) % (motas < kMotas ? motas : kMotas);   // la mas vieja cede su sitio
  m_[at_] = {p, v, life, life, size, k};
}
void Destrozos::choque(V3 at, V3 dir, float speed) {
  if (speed < 3) return;
  const int n = speed > 16 ? 9 : 2 + (int)(speed * .45f);
  for (int i = 0; i < n; ++i) echa(Chispa, at, V3{dir.x * rng_.r(-1, 3) + rng_.r(-3, 3), rng_.r(1, 4), dir.z * rng_.r(-1, 3) + rng_.r(-3, 3)}, rng_.r(.25f, .55f), rng_.r(.07f, .14f));
  if (speed > 6) for (int i = 0; i < 2; ++i) echa(Polvo, at, {rng_.r(-1, 1), .6f, rng_.r(-1, 1)}, .9f, .9f);
}
void Destrozos::explosion(V3 at) {
  echa(Destello, at, {}, .26f, 5), echa(Destello, at + V3{0, .6f, 0}, {}, .40f, 3);
  for (int i = 0; i < 12; ++i) echa(Chispa, at, V3{rng_.r(-6, 6), rng_.r(3, 8), rng_.r(-6, 6)}, rng_.r(.5f, .9f), .16f);
  for (int i = 0; i < 6; ++i) echa(Llama, at + V3{rng_.r(-.8f, .8f), 0, rng_.r(-.8f, .8f)}, {rng_.r(-1, 1), rng_.r(1.5f, 3), rng_.r(-1, 1)}, rng_.r(.5f, .9f), 1.3f);
  for (int i = 0; i < 8; ++i) echa(HumoDenso, at + V3{rng_.r(-1, 1), .4f, rng_.r(-1, 1)}, {rng_.r(-1.2f, 1.2f), rng_.r(1.5f, 3), rng_.r(-1.2f, 1.2f)}, rng_.r(1.6f, 2.6f), 1.8f);
}
void Destrozos::soltar(Vehicle& c, int what, const Recolor* paint) {
  const CarDims& D = Vehicles::dims(c.kind);
  const M4 F = c.frame();
  if (what == 6) {                                // un cristal se deshace: solo brillos
    for (int i = 0; i < 7; ++i) echa(Chispa, F.point({rng_.r(-.5f, .5f), D.height * .72f, D.length * .12f}), c.v * .5f + V3{rng_.r(-2, 2), rng_.r(.5f, 2.5f), rng_.r(-2, 2)}, .5f, .08f);
    return;
  }
  Trozo* z = z_;                                  // si estan todos, la que lleva mas tiempo por el suelo
  for (Trozo& q : z_) if (q.t < z->t) z = &q;
  const bool door = what < 4;
  const float x = what & 1 ? -1.f : 1.f, end = what == 4 ? 1.f : -1.f;
  const V3 at = door ? V3{x * D.width * .5f, D.height * .45f, what < 2 ? .4f : -.6f} : V3{0, D.wheelR + .12f, end * D.length * .5f};
  const V3 out = F.dir(door ? V3{x, .5f, 0} : V3{0, .55f, end});
  *z = Trozo{F.point(at), c.v * .72f + out * rng_.r(1.6f, 3.2f), c.yaw + (what == 5 ? PI : 0), 0, rng_.r(3, 8) * (rng_.i(2) ? 1.f : -1.f), 16, (uint8_t)(door ? 1 : 0), 0, paint};
  Trozo* s = z_;                                  // y un trozo de plastico con ella
  for (Trozo& q : z_) if (&q != z && (s == z || q.t < s->t)) s = &q;
  if (s != z && s->t <= 0) *s = Trozo{F.point(at + V3{.3f, .1f, 0}), c.v * .8f + out * 2.4f, c.yaw, 0, 11, 9, 2, 0, paint};
}
void Destrozos::humear(Vehicle& c, V3 eye, float dt) {
  const float d2 = (c.p.x - eye.x) * (c.p.x - eye.x) + (c.p.z - eye.z) * (c.p.z - eye.z);
  if (c.arde > 0) c.arde = fmaxf(0, c.arde - dt);
  if (d2 > 75 * 75 || motas <= 0) return;
  const float few = d2 > 45 * 45 ? .45f : 1;      // lejos, la mitad y mas grandes
  auto now = [&](float perSecond) { return rng_.f() < perSecond * few * dt; };
  const CarDims& D = Vehicles::dims(c.kind);
  if (c.health < 40) {
    const M4 F = c.frame();
    const V3 at = F.point({rng_.r(-.25f, .25f), D.height * .6f, D.length * .32f}), v{c.v.x * .3f + rng_.r(-.3f, .3f), rng_.r(1.1f, 1.7f), c.v.z * .3f + rng_.r(-.3f, .3f)};
    if (now(c.health < 14 ? 7.f : c.health < 28 ? 5.f : 3.5f)) echa(c.health < 28 ? HumoDenso : HumoClaro, at, v, rng_.r(1.1f, 1.8f), c.health < 14 ? 1.1f : .7f);
    if (c.arde > 0 && now(14)) echa(Llama, at + V3{rng_.r(-.4f, .4f), -.1f, rng_.r(-.4f, .4f)}, {0, rng_.r(1, 2), 0}, rng_.r(.3f, .6f), .8f);
    if (c.health > 0 && c.health < 14 && now(3)) echa(Chispa, at, V3{rng_.r(-1, 1), 1.5f, rng_.r(-1, 1)}, .3f, .08f);
  }
  if (c.air || c.mode == CarMode::Rail || c.mode == CarMode::Parked) return;
  const float v2 = c.v.x * c.v.x + c.v.z * c.v.z;
  const bool soft = c.mat == GM_GRASS || c.mat == GM_SAND || c.mat == GM_FIELD || c.mat == GM_FOREST || c.mat == GM_DIRT;
  const bool skid = c.slip > .45f;
  if ((skid && now(16 * c.slip)) || (soft && v2 > 36 && now(9))) {
    const M4 F = c.frame();
    echa(soft ? Polvo : HumoClaro, F.point({(rng_.i(2) ? 1.f : -1.f) * D.wheelX, .15f, D.rearZ}), {rng_.r(-.5f, .5f), .5f, rng_.r(-.5f, .5f)}, rng_.r(.6f, 1.1f), soft ? .8f : .6f);
  }
}
void Destrozos::update(float dt, V3 eye, const Collision& col) {
  ++n_;
  for (int i = 0; i < kMotas; ++i) {
    Mota& q = m_[i];
    if (q.t <= 0) continue;
    const float dx = q.p.x - eye.x, dz = q.p.z - eye.z;
    const bool far = dx * dx + dz * dz > 40 * 40;
    if (far && ((n_ + (uint32_t)i) & 1)) continue;   // lejos, una de cada dos imagenes y el doble de tiempo
    const float h = far ? 2 * dt : dt;
    q.t -= h;
    q.p = q.p + q.v * h;
    if (q.k == Chispa) q.v.y -= 9.8f * h; else q.v = q.v * (1 - fminf(1, h * 1.1f));
  }
  for (Trozo& q : z_) {
    if (q.t <= 0) continue;
    q.t -= dt;
    const float dx = q.p.x - eye.x, dz = q.p.z - eye.z;
    if (dx * dx + dz * dz > 90 * 90) { q.t = 0; continue; }
    if (q.calma > 8) continue;                    // quieta: ya no cuesta nada
    q.v.y -= 9.8f * dt, q.p = q.p + q.v * dt, q.a += q.w * dt;
    float y;
    uint8_t mat;
    if (!col.height(q.p.x, q.p.z, q.p.y + 1.2f, y, mat)) { q.t = 0; continue; }
    const float rest = y + .07f;
    if (q.p.y > rest) continue;
    q.p.y = rest;
    if (q.v.y < -1) q.v.y *= -.32f, q.w *= -.45f; else q.v.y = 0;
    const float k = 1 - fminf(1, dt * 5);
    q.v.x *= k, q.v.z *= k;
    // Acaba tumbada: la puerta de plano, lo demas como caiga
    const float flat = q.shape == 1 ? PI / 2 : 0, e = remainderf(flat - q.a, PI);
    q.w *= k, q.a += e * fminf(1, dt * 6);
    q.calma = q.v.x * q.v.x + q.v.z * q.v.z < .04f && fabsf(e) < .03f ? (uint8_t)(q.calma + 1) : 0;
  }
}
void Destrozos::draw(Gfx& g, WorldView& w) const {
  const V3 e = w.eye();
  // De lejos a cerca: contra el cielo, la primera que pinta un punto tapa a las que esten detras de ella
  struct { float d2; int16_t i; } on[kMotas];
  int n = 0;
  if (w.particles)
    for (int i = 0; i < kMotas; ++i) {
      const Mota& q = m_[i];
      if (q.t <= 0) continue;
      const float d2 = dot(q.p - e, q.p - e);
      if (d2 > 90 * 90 || d2 < 1 || !g.visible(q.p, q.size * 2)) continue;
      int k = n++;
      while (k > 0 && on[k - 1].d2 < d2) on[k] = on[k - 1], --k;
      on[k] = {d2, (int16_t)i};
    }
  for (int j = 0; j < n; ++j) {
    const Mota& q = m_[on[j].i];
    const float k = q.t / q.life, in = fminf(1, (1 - k) * 6);   // el humo aparece poco a poco
    switch (q.k) {                                // el humo suma luz: cada bocanada es tenue y son varias juntas las que se ven
      case HumoClaro: w.smoke(q.p, q.size * (2.4f - k * 1.4f), k * in * .17f); break;
      case HumoDenso: w.smoke(q.p, q.size * (3.f - k * 1.9f), k * in * .26f); break;
      case Polvo: w.smoke(q.p, q.size * (2.4f - k * 1.4f), k * in * .16f); break;
      case Llama: w.halo(q.p, q.size * (.5f + .7f * k), .55f * k, HC_WARM), w.star(q.p, q.size * .45f * k, k * .8f); break;
      case Chispa: w.star(q.p, q.size * (.6f + .6f * k), fminf(1, k * 1.6f)); break;
      case Destello: w.halo(q.p, q.size * (1.3f - .4f * k), k * .9f, HC_WARM), w.halo(q.p, q.size * .45f * k, k * .8f, HC_WHITE); break;
    }
  }
  for (const Trozo& q : z_) {
    if (q.t <= 0 || (q.t < 1.5f && fmodf(q.t, .2f) < .1f) || dot(q.p - e, q.p - e) > 45 * 45 || !g.visible(q.p, 1.1f)) continue;   // antes de irse, parpadea
    g.draw(f_[q.shape].mesh, translate(q.p) * rotY(q.yaw) * (q.shape == 1 ? rotZ(q.a) : rotX(q.a)), nullptr, false, q.paint, q.paint ? 1 : 0, w.lampBoost(q.p));
  }
}
int Destrozos::vivas() const { int n = 0; for (const Mota& q : m_) n += q.t > 0; return n; }
int Destrozos::piezas() const { int n = 0; for (const Trozo& q : z_) n += q.t > 0; return n; }
}  // namespace gp4
