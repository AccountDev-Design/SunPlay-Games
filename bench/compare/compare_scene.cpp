#include "compare_scene.h"
#include <algorithm>
namespace gp4 {
Frustum::Frustum(const Camera& c, float aspect) : view(c.view()) {
  ty = tanf(c.fovY * PI / 360);
  tx = ty * aspect;
  nx = 1 / sqrtf(1 + tx * tx);
  ny = 1 / sqrtf(1 + ty * ty);
  zn = c.zNear;
  zf = c.zFar;
}
bool Frustum::sees(V3 w, float r) const {
  V3 p = view.point(w);
  float d = -p.z;
  if (d + r < zn || d - r > zf) return false;
  return (fabsf(p.x) - d * tx) * nx <= r && (fabsf(p.y) - d * ty) * ny <= r;
}

int BenchScene::add(const LodSet* s, const M4& w) {
  inst_.push_back({s, w, 0, {}, -1});
  place((int)inst_.size() - 1, w);
  return (int)inst_.size() - 1;
}
void BenchScene::place(int i, const M4& w) {
  Inst& k = inst_[i];
  k.world = w;
  const Sphere& b = k.set->lod[0].bound;
  k.c = w.point(b.c);
  float s = fmaxf(len(w.dir({1, 0, 0})), len(w.dir({0, 1, 0})));
  k.r = b.r * s;
}
int BenchScene::addCar(const LodSet* s, CarKind k, float x, float z, float v, float yaw) {
  CarDims d = carDims(k);
  Car c{};
  c.set = s;
  c.x = x;
  c.z = z;
  c.v = v;
  c.R = d.wheelR;
  c.wx = d.wheelX;
  c.fz = d.frontZ;
  c.rz = d.rearZ;
  c.moving = v != 0;
  c.spin = yaw;
  c.body = add(s, translate({x, 0, z}) * rotY(yaw));
  c.wheel0 = (int)inst_.size();
  for (int i = 0; i < 4; ++i) add(wheels_, M4{});
  cars_.push_back(c);
  return c.body;
}
void BenchScene::build(Density den) {
  sets.clear();
  inst_.clear();
  cars_.clear();
  walkers_.clear();
  auto mk = [&](auto fn, int levels, float d1, float d2) {
    auto s = std::make_unique<LodSet>();
    s->levels = levels;
    s->d1 = d1;
    s->d2 = d2;
    for (int i = 0; i < levels; ++i) s->lod[i] = fn(i);
    sets.push_back(std::move(s));
    return sets.back().get();
  };
  const int D = (int)den;
  const float L = D == 0 ? 64.f : D == 1 ? 96.f : 128.f;
  span_ = L - 6;
  add(mk([&](int) { return buildGround(260); }, 1, 0, 0), M4{});
  // La calle se trocea para que el recorte por frustum sirva de algo.
  auto* seg = mk([&](int i) { return i ? buildStreet(16) : buildStreet(16); }, 1, 0, 0);
  for (float z = -L + 16; z < L; z += 32) add(seg, translate({0, 0, z}));
  wheels_ = mk([](int i) { return buildWheel(i); }, 3, 14, 34);
  struct S {
    BuildingKind k;
    uint32_t seed;
    int bays, db, fl;
  };
  const S T[] = {{BuildingKind::Deco, 11, 5, 4, 4},   {BuildingKind::Brick, 23, 5, 3, 4},
                 {BuildingKind::Tower, 5, 6, 5, 11},  {BuildingKind::Deco, 42, 6, 4, 6},
                 {BuildingKind::Brick, 77, 4, 4, 5},  {BuildingKind::Deco, 90, 4, 4, 3},
                 {BuildingKind::Tower, 64, 5, 5, 16}, {BuildingKind::Brick, 31, 6, 4, 3}};
  int kinds = D == 0 ? 3 : D == 1 ? 6 : 8;
  std::vector<std::pair<const LodSet*, BuildingSpec>> B;
  for (int i = 0; i < kinds; ++i) {
    BuildingSpec s{T[i].k, T[i].seed, T[i].bays, T[i].db, T[i].fl};
    B.push_back({mk([&](int l) { return buildBuilding(s, l); }, 3, 42, 95), s});
  }
  for (int side = 0; side < 2; ++side) {
    float z = D == 0 ? -34 : -L + 4;
    int i = side * 2 + (side ? 1 : 0);
    float end = D == 0 ? 22 : L - 14;
    while (z < end) {
      auto& e = B[i % B.size()];
      BuildingSize s = buildingSize(e.second);
      float sx = side ? 1.f : -1.f;
      add(e.first, translate({sx * (11.2f + s.d / 2), .1f, z + s.w / 2}) * rotY(side ? -PI / 2 : PI / 2));
      z += s.w + (i % 3 == 1 ? 3.5f : .4f);
      ++i;
    }
  }
  auto* palm = mk([](int l) { return buildPalm(3, l); }, 3, 26, 60);
  auto* palm2 = mk([](int l) { return buildPalm(8, l); }, 3, 26, 60);
  auto* tree = mk([](int l) { return buildTree(4, l); }, 3, 24, 55);
  auto* lamp = mk([](int l) { return buildLamp(l); }, 2, 24, 0);
  auto* tl = mk([](int) { return buildTrafficLight(); }, 1, 0, 0);
  auto* bench = mk([](int) { return buildBench(); }, 1, 0, 0);
  Rng r(9);
  int n = 0;
  for (float z = -span_ + 4; z < span_; z += D == 2 ? 11.f : 14.f, ++n)
    for (float s : {-1.f, 1.f}) {
      float k = r.r(.85f, 1.15f);
      if ((n + (s > 0)) % 3 == 0)
        add(lamp, translate({s * 7.6f, .15f, z}) * rotY(s > 0 ? PI : 0));
      else
        add(n % 4 == 3 ? tree
            : (n & 1)  ? palm
                       : palm2,
            translate({s * 8.1f, .15f, z}) * rotY(r.r(0, 6)) * scale({k, k, k}));
    }
  add(tl, translate({-7.5f, .15f, 4.2f}));
  add(bench, translate({9.8f, .15f, 8.5f}) * rotY(-PI / 2));
  if (D) add(bench, translate({-9.8f, .15f, -14}) * rotY(PI / 2));
  auto car = [&](CarKind k, uint16_t c) { return mk([=](int l) { return buildCar({k, c}, l); }, 3, 15, 38); };
  const LodSet* C[6];
  const CarKind K[6] = {CarKind::Sedan, CarKind::Suv, CarKind::Taxi, CarKind::Hatch, CarKind::Pickup, CarKind::Sedan};
  const uint16_t P[6] = {rgb(206, 38, 44),  rgb(238, 238, 236), rgb(244, 190, 36),
                         rgb(40, 120, 168), rgb(56, 84, 72),    rgb(44, 46, 54)};
  int nc = D == 0 ? 3 : 6;
  for (int i = 0; i < nc; ++i) C[i] = car(K[i], P[i]);
  addCar(C[0], K[0], 5.4f, 1.5f, 0, .0f);  // coche protagonista, aparcado
  int moving = D == 0 ? 2 : D == 1 ? 7 : 12, parked = D == 0 ? 0 : D == 1 ? 3 : 8;
  for (int i = 0; i < moving; ++i) {
    int k = (i + 1) % nc;
    bool up = i & 1;
    addCar(C[k], K[k], up ? 1.75f : -1.75f, -span_ + 2 * span_ * (i + .5f) / moving, up ? 9.f + i % 3 : -8.f - i % 3,
           up ? 0 : PI);
  }
  for (int i = 0; i < parked; ++i) {
    int k = (i * 5 + 3) % nc;
    addCar(C[k], K[k], i & 1 ? -5.6f : 5.6f, -span_ + 9 + i * (2 * span_ / fmaxf(1, parked)) + (i & 1 ? 0 : 5), 0,
           i & 1 ? PI : 0);
  }
  int people = D == 0 ? 3 : D == 1 ? 8 : 16, looks = D == 0 ? 3 : 6;
  std::vector<const LodSet*> H;
  for (int i = 0; i < looks; ++i) {
    HumanSpec s = i == 0 ? HumanSpec{rgb(196, 144, 106),
                                     rgb(36, 28, 24),
                                     rgb(66, 142, 140),
                                     rgb(62, 72, 104),
                                     rgb(232, 232, 230),
                                     1.04f,
                                     2,
                                     false,
                                     false}
                         : randomHuman(i * 13);
    H.push_back(mk([=](int l) { return buildHuman(s, l); }, 3, 13, 34));
  }
  for (int i = 0; i < people; ++i) {
    Walker w{};
    w.x = i == 0 ? 3.2f : (i & 1 ? 9.f : -9.f) + r.r(-.8f, .8f);
    w.z = i == 0 ? 2.9f : i == 1 ? 6.5f : r.r(-span_ * .8f, span_ * .8f);
    w.v = i == 0 ? 0 : (i % 3 ? 1.35f : i % 4 == 0 ? 3.4f : -1.3f);
    w.run = fabsf(w.v) > 2;
    w.off = r.r(0, 6);
    w.inst = add(H[i % looks], M4{});
    inst_[w.inst].human = i;
    walkers_.push_back(std::move(w));
  }
  update(0);
}
void BenchScene::update(float t) {
  auto wrap = [&](float z) {
    float p = 2 * span_;
    z = fmodf(z + span_, p);
    if (z < 0) z += p;
    return z - span_;
  };
  for (auto& c : cars_) {
    float z = c.moving ? wrap(c.z + c.v * t) : c.z, yaw = c.moving ? (c.v > 0 ? 0 : PI) : c.spin,
          bob = c.moving ? .006f * sinf(t * 9 + c.z) : 0;
    float cam = .1f - .1f * fabsf(c.x) / 7;
    M4 base = translate({c.x, cam, z}) * rotY(yaw);
    place(c.body, base * translate({0, bob, 0}));
    float roll = c.moving ? fmodf(fabsf(c.v) * t / c.R, 2 * PI) : 0;
    for (int i = 0; i < 4; ++i) {
      float sx = i & 1 ? 1.f : -1.f;
      M4 w = base * translate({sx * c.wx, c.R, i < 2 ? c.fz : c.rz});
      if (!c.moving && i < 2) w = w * rotY(.32f);
      if (sx < 0) w = w * rotY(PI);
      w = w * rotX(sx > 0 ? roll : -roll) * scale({1, c.R, c.R});
      place(c.wheel0 + i, w);
    }
  }
  for (size_t i = 0; i < walkers_.size(); ++i) {
    Walker& w = walkers_[i];
    float z = w.v != 0 ? wrap(w.z + w.v * t) : w.z;
    float yaw = w.v < 0 ? PI : 0;
    if (i == 0) yaw = .55f;
    w.phase = w.off + fabsf(w.v) * t * (w.run ? 2.6f : 4.4f);
    w.pose = w.v == 0 ? poseIdle(t + w.off) : poseWalk(w.phase, w.run ? 1.f : 0.f);
    place(w.inst, translate({w.x, fabsf(w.x) > 7 ? .15f : .05f, z}) * rotY(yaw));
  }
}
Camera BenchScene::camera(Shot s, float t) const {
  Camera c;
  V3 car{5.4f, .8f, 1.5f};
  switch (s) {
    case Shot::Hero:
      c.eye = {1.1f, 1.55f, 6.9f};
      c.at = {5.0f, 1.15f, .3f};
      break;
    case Shot::Orbit: {
      float a = t * .8f;
      c.at = car;
      c.eye = car + V3{sinf(a) * 5.4f, 1.1f + .4f * sinf(t * .5f), cosf(a) * 5.4f};
      break;
    }
    case Shot::Whip: {
      float a = t * 5.2f;
      c.eye = {0, 1.7f, 8};
      c.at = c.eye + V3{sinf(a), -.05f + .25f * sinf(t * 1.7f), cosf(a)};
      break;
    }  // ~300 grados/s
    case Shot::Street: {
      float z = 26 - fmodf(t * 6, 52);
      c.eye = {-.6f, 1.9f, z};
      c.at = c.eye + V3{.12f * sinf(t * .6f), -.03f, -1};
      break;
    }
    default:
      c.eye = {-5.5f + 3 * sinf(t * .2f), 15, 34};
      c.at = {1.5f, 3.5f, -10};
      break;
  }
  return c;
}
FrameStats BenchScene::collect(const Camera& cam, float aspect, std::vector<Draw>& out) {
  FrameStats st;
  out.clear();
  Frustum f(cam, aspect);
  std::vector<Draw>& late = out;
  static std::vector<Draw> glass;
  glass.clear();
  (void)late;
  for (auto& k : inst_) {
    if (!f.sees(k.c, k.r)) {
      ++st.culled;
      continue;
    }
    ++st.objects;
    float d = fmaxf(0.f, len(k.c - cam.eye) - k.r * .5f);
    const Model& m = k.set->pick(d);
    Walker* w = k.human >= 0 ? &walkers_[k.human] : nullptr;
    if (w) w->buf.resize(m.parts.size());
    for (size_t p = 0; p < m.parts.size(); ++p) {
      const Part& q = m.parts[p];
      const Vtx* v = q.v.data();
      if (w) {
        w->buf[p].resize(q.v.size());
        skinPart(q, w->pose, w->buf[p].data());
        v = w->buf[p].data();
        st.skinnedVerts += (int)q.v.size();
      }
      Draw e{&q, v, &k.world, d};
      ++st.draws;
      st.tris += (int)q.idx.size() / 3;
      (q.mat.alpha < 255 ? glass : out).push_back(e);
    }
  }
  // Delante hacia atras: el test de profundidad descarta antes los pixeles ocultos.
  std::stable_sort(out.begin(), out.end(), [](const Draw& a, const Draw& b) { return a.dist < b.dist; });
  std::stable_sort(glass.begin(), glass.end(), [](const Draw& a, const Draw& b) { return a.dist > b.dist; });
  out.insert(out.end(), glass.begin(), glass.end());
  return st;
}
size_t BenchScene::bytes() const {
  size_t n = 0;
  for (auto& s : sets)
    for (int i = 0; i < s->levels; ++i)
      for (auto& p : s->lod[i].parts) n += p.v.size() * sizeof(Vtx) + p.idx.size() * 2 + p.skin.size() * sizeof(Skin);
  return n;
}
}  // namespace gp4
