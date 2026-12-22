#include "bench_scene.h"
#include <cstdio>
namespace gp4 {
const char* const kDensityName[] = {"small", "medium", "dense"};
const char* const kShotName[] = {"hero", "orbit", "whip", "street", "overview"};
namespace {
const char* const kCar[] = {"sedan", "hatch", "suv", "pickup", "taxi"};
const char* const kCarShadow[] = {"sh_sedan", "sh_hatch", "sh_suv", "sh_pickup", "sh_taxi"};
float roadHeight(float x) { return fabsf(x) < 7 ? .1f * (1 - fabsf(x) / 7) : .15f; }  // bombeo de la calzada y acera
}  // namespace

const ObjSet* BenchScene::need(const char* n) {
  const ObjSet* s = a_->find(n);
  if (!s) {
    ok_ = false;
    printf("falta el recurso '%s'\n", n);
  }
  return s;
}
int BenchScene::add(const ObjSet* s, const M4& w, Kind k) {
  if (!s) return 0;
  inst_.push_back({s, w, {}, 0, {0, 0}, 0, k, -1});
  place((int)inst_.size() - 1, w);
  return (int)inst_.size() - 1;
}
void BenchScene::place(int i, const M4& w) {
  Inst& k = inst_[i];
  k.world = w;
  const Sphere& b = k.set->lod[0]->bound;
  k.c = w.point(b.c);
  k.r = b.r * fmaxf(len(w.dir({1, 0, 0})), len(w.dir({0, 1, 0})));
}
void BenchScene::addCar(int kind, int paint, float x, float z, float v, float yaw) {
  const CarDims d = carDims((CarKind)kind);
  Car c{};
  c.x = x;
  c.z = z;
  c.v = v;
  c.yaw = yaw;
  c.R = d.wheelR;
  c.wx = d.wheelX;
  c.fz = d.frontZ;
  c.rz = d.rearZ;
  c.shadow = add(need(kCarShadow[kind]), M4{});
  c.body = add(need(kCar[kind]), M4{});
  c.wheel = (int)inst_.size();
  for (int i = 0; i < 4; ++i) add(need("wheel"), M4{});
  if (!ok_) return;
  Inst& b = inst_[c.body];
  const PackSet* p = b.set->info;
  if (paint && paint < p->npaint) {
    b.rc = {p->paint[0], p->paint[paint]};
    b.nrc = 1;
  }
  cars_.push_back(c);
}

bool BenchScene::build(const Assets& assets, Density den) {
  a_ = &assets;
  ok_ = true;
  inst_.clear();
  cars_.clear();
  walk_.clear();
  const int D = (int)den;
  const float L = D == 0 ? 64.f : D == 1 ? 96.f : 128.f;
  span_ = L - 6;
  add(need("ground"), M4{}, Ground);
  for (float z = -L + 16; z < L; z += 32) add(need("street"), translate({0, 0, z}), Ground);
  // Edificios a ambos lados
  static const BuildingSpec B[] = {{BuildingKind::Deco, 11, 5, 4, 4},   {BuildingKind::Brick, 23, 5, 3, 4},
                                   {BuildingKind::Tower, 5, 6, 5, 11},  {BuildingKind::Deco, 42, 6, 4, 6},
                                   {BuildingKind::Brick, 77, 4, 4, 5},  {BuildingKind::Deco, 90, 4, 4, 3},
                                   {BuildingKind::Tower, 64, 5, 5, 16}, {BuildingKind::Brick, 31, 6, 4, 3}};
  const int kinds = D == 0 ? 3 : D == 1 ? 6 : 8;
  for (int side = 0; side < 2; ++side) {
    float z = D == 0 ? -34 : -L + 4;
    const float end = D == 0 ? 22 : L - 14;
    for (int i = side * 3; z < end; ++i) {
      const int k = i % kinds;
      char n[8];
      snprintf(n, sizeof n, "bld%d", k);
      const BuildingSize s = buildingSize(B[k]);
      const float sx = side ? 1.f : -1.f;
      add(need(n), translate({sx * (11.2f + s.d / 2), .1f, z + s.w / 2}) * rotY(side ? -PI / 2 : PI / 2));
      z += s.w + (i % 3 == 1 ? 3.5f : .4f);
    }
  }
  // Arboles, farolas y mobiliario
  Rng r(9);
  int n = 0;
  for (float z = -span_ + 4; z < span_; z += D == 2 ? 11.f : 14.f, ++n)
    for (float s : {-1.f, 1.f}) {
      const float k = r.r(.85f, 1.15f);
      if ((n + (s > 0)) % 3 == 0)
        add(need("lamp"), translate({s * 7.6f, .15f, z}) * rotY(s > 0 ? PI : 0));
      else {
        add(need(n % 4 == 3 ? "tree"
                 : (n & 1)  ? "palm1"
                            : "palm0"),
            translate({s * 8.1f, .15f, z}) * rotY(r.r(0, 6)) * scale({k, k, k}));
        add(need("sh_tree"), translate({s * 8.1f, .165f, z}));
      }
    }
  add(need("signal"), translate({-7.5f, .15f, 4.2f}));
  add(need("bench"), translate({9.8f, .15f, 8.5f}) * rotY(-PI / 2));
  if (D) add(need("bench"), translate({-9.8f, .15f, -14}) * rotY(PI / 2));
  // Coches: el protagonista aparcado, trafico en dos sentidos y aparcados
  addCar(0, 0, 5.4f, 1.5f, 0, 0);
  const int moving = D == 0 ? 2 : D == 1 ? 7 : 12, parked = D == 0 ? 0 : D == 1 ? 3 : 8;
  for (int i = 0; i < moving; ++i) {
    const bool up = i & 1;
    addCar((i + 1) % 5, (i * 3 + 1) % 8, up ? 1.75f : -1.75f, -span_ + 2 * span_ * (i + .5f) / moving,
           up ? 9.f + i % 3 : -8.f - i % 3, up ? 0 : PI);
  }
  for (int i = 0; i < parked; ++i)
    addCar((i * 2 + 1) % 5, (i * 5 + 2) % 8, i & 1 ? -5.6f : 5.6f,
           -span_ + 9 + i * (2 * span_ / parked) + (i & 1 ? 0 : 5), 0, i & 1 ? PI : 0);
  // Peatones
  const int people = D == 0 ? 3 : D == 1 ? 8 : 16, looks = D == 0 ? 3 : 6;
  for (int i = 0; i < people; ++i) {
    Walker w{};
    w.x = i == 0 ? 3.2f : (i & 1 ? 9.f : -9.f) + r.r(-.8f, .8f);
    w.z = i == 0 ? 2.9f : i == 1 ? 6.5f : r.r(-span_ * .8f, span_ * .8f);
    w.v = i == 0 ? 0 : i % 3 ? 1.35f : i % 4 == 0 ? 3.4f : -1.3f;
    w.run = fabsf(w.v) > 2;
    w.off = r.r(0, 6);
    w.yaw = i == 0 ? .55f : w.v < 0 ? PI : 0;
    char nm[12];
    snprintf(nm, sizeof nm, "human%d", i % looks);
    w.shadow = add(need("sh_human"), M4{});
    w.inst = add(need(nm), M4{}, Person);
    if (!ok_) return false;
    inst_[w.inst].person = (int16_t)i;
    walk_.push_back(w);
  }
  if (!ok_) return false;
  update(0);
  return true;
}

void BenchScene::update(float t) {
  t_ = t;
  auto wrap = [&](float z) {
    const float p = 2 * span_;
    z = fmodf(z + span_, p);
    return (z < 0 ? z + p : z) - span_;
  };
  for (Car& c : cars_) {
    const bool mov = c.v != 0;
    const float z = mov ? wrap(c.z + c.v * t) : c.z, y = roadHeight(c.x);
    const M4 base = translate({c.x, y, z}) * rotY(c.yaw);
    place(c.body, base * translate({0, mov ? .006f * sinf(t * 9 + c.z) : 0, 0}));
    place(c.shadow, base * translate({0, .015f, 0}));
    const float roll = mov ? fmodf(fabsf(c.v) * t / c.R, 2 * PI) : 0;
    for (int i = 0; i < 4; ++i) {
      const bool right = i & 1;
      M4 w = base * translate({right ? c.wx : -c.wx, c.R, i < 2 ? c.fz : c.rz});
      if (!mov && i < 2) w = w * rotY(.32f);
      if (!right) w = w * rotY(PI);
      place(c.wheel + i, w * rotX(right ? roll : -roll) * scale({1, c.R, c.R}));
    }
  }
  for (Walker& w : walk_) {
    const float z = w.v != 0 ? wrap(w.z + w.v * t) : w.z, y = roadHeight(w.x);
    place(w.inst, translate({w.x, y, z}) * rotY(w.yaw));
    place(w.shadow, translate({w.x, y + .015f, z}));
  }
}

Camera BenchScene::camera(Shot s, float t) const {
  Camera c;
  const V3 car{5.4f, .8f, 1.5f};
  switch (s) {
    case Shot::Hero:
      c.eye = {3.65f, 1.5f, 7.6f};  // entre el carril y los coches aparcados: nada la atraviesa
      c.at = {4.75f, 1.2f, 1.0f};
      break;
    case Shot::Orbit: {
      const float a = t * .8f;
      c.at = car;
      c.eye = car + V3{sinf(a) * 5.4f, 1.1f + .4f * sinf(t * .5f), cosf(a) * 5.4f};
      break;
    }
    case Shot::Whip: {
      const float a = t * 5.2f;
      c.eye = {0, 1.7f, 8};
      c.at = c.eye + V3{sinf(a), -.05f + .25f * sinf(t * 1.7f), cosf(a)};
      break;
    }  // ~300 grados/s
    case Shot::Street: {
      const float z = 26 - fmodf(t * 6, 52);
      c.eye = {0, 1.9f, z};  // sobre la linea central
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

void BenchScene::submit(Gfx& g, const Camera& cam) {
  for (const Inst& k : inst_) {
    if (k.kind != Ground && !g.visible(k.c, k.r)) continue;
    if (k.kind == Person) {  // el esqueleto solo se calcula si se va a ver
      Walker& w = walk_[k.person];
      w.pose = w.v == 0 ? poseIdle(t_ + w.off)
                        : poseWalk(w.off + fabsf(w.v) * t_ * (w.run ? 2.6f : 4.4f), w.run ? 1.f : 0.f);
    }
    const float d = fmaxf(0.f, len(k.c - cam.eye) - k.r * .5f);
    const Mesh& m = k.set->pick(d);
    g.draw(m, k.world, k.kind == Person ? walk_[k.person].pose.bone : nullptr, k.kind == Ground,
           k.nrc ? &k.rc : nullptr, k.nrc);
  }
}
}  // namespace gp4
