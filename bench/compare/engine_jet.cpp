#include "engines.h"
#include "Jet.hpp"
#include <deque>
#include <unordered_map>
namespace R = Renderer;
struct JetE : EngineBench {
  static constexpr float K = 512;  // unidades enteras por metro
  std::vector<uint16_t> fb, zb;
  R::Scene* sc = nullptr;
  R::Camera cam;
  R::DirectionalLight sun{::Vector3{43, 53, 0}, R::Color{255, 244, 222}, 200};
  R::AmbientLight amb{R::Color{100, 106, 118}};
  int W = 0, H = 0;
  const gp4::Texture* src = nullptr;
  std::unordered_map<const gp4::Vtx*, R::Object::SharedMesh> geo;
  std::deque<R::Object> pool;
  std::deque<std::pair<gp4::Mat, R::Material>> mats;
  std::deque<std::vector<uint16_t>> tinted;
  std::deque<R::Texture> texs;
  const char* name() const override { return "jet"; }
  bool begin(int w, int h, const gp4::Texture* t) override {
    W = w;
    H = h;
    src = t;
    fb.resize(w * h);
    zb.resize(w * h * 2);
    sc = new R::Scene(fb.data(), zb.data(), w, h);
    sc->setBackcolor(gp4::rgb(150, 190, 220));
    sc->setClearBuffer(true);
    sc->setCamera(&cam);
    sc->setDirectionalLight(&sun);
    sc->setAmbientLight(&amb);
    for (int i = 0; i < 1100; ++i) {
      pool.emplace_back();
      pool.back().enabled = false;
      sc->addObject(&pool.back());
    }
    return true;
  }
  void reset() override {
    for (auto& o : pool) {
      o.instances.clear();
      o.enabled = false;
    }
    geo.clear();
  }
  R::Material* mat(const gp4::Mat& m) {
    for (auto& k : mats)
      if (k.first == m) return &k.second;
    mats.emplace_back(m, R::Material(m.color));
    auto& q = mats.back().second;
    q.shadingMode = m.unlit ? R::ShadingMode::UNLIT : R::ShadingMode::GOURAUD;
    q.alpha = m.alpha;
    q.diffuse = 255;
    q.specular = 0;
    if (m.tex >= 0) {
      tinted.emplace_back(src[m.tex].level[0]);
      if (m.color != 0xFFFF)
        for (auto& p : tinted.back())
          p = (uint16_t)(((p >> 11) * (m.color >> 11) / 31) << 11 | ((p >> 5 & 63) * (m.color >> 5 & 63) / 63) << 5 |
                         (p & 31) * (m.color & 31) / 31);
      texs.emplace_back(src[m.tex].w, src[m.tex].h, tinted.back().data());
      q.diffuseMap = &texs.back();
    }
    return &q;
  }
  void prepare(const std::vector<gp4::Draw>& d) override {
    size_t k = 0;
    for (auto& e : d) {
      auto& g = geo[e.verts];
      if (!g || e.verts != e.part->v.data()) {
        R::Object o;
        R::Material* m = mat(e.part->mat);
        for (size_t i = 0; i < e.part->v.size(); ++i) {
          auto& s = e.verts[i];
          o.addVertex({{(int)lroundf(s.p.x * K), (int)lroundf(s.p.y * K), (int)lroundf(-s.p.z * K)},
                       {(int)lroundf(s.uv.u * FIXED_POINT_SCALE), (int)lroundf(s.uv.v * FIXED_POINT_SCALE)},
                       {(int)lroundf(s.n.x * FIXED_POINT_SCALE), (int)lroundf(s.n.y * FIXED_POINT_SCALE),
                        (int)lroundf(-s.n.z * FIXED_POINT_SCALE)}});
        }
        for (size_t i = 0; i < e.part->idx.size(); i += 3)
          o.addTriangle(e.part->idx[i], e.part->idx[i + 2], e.part->idx[i + 1], m);
        o.calculateBoundingBox();
        g = R::Object::freezeMesh(std::move(o));
      }
      if (k >= pool.size()) break;
      auto& o = pool[k++];
      o.enabled = true;
      o.instances.clear();
      R::Object::InstanceTransform t;
      const float* w = e.world->m;
      const float s[3] = {1, 1, -1};
      for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) t.basis[r * 3 + c] = w[c * 4 + r] * s[r] * s[c];
      t.position = {(int)lroundf(w[12] * K), (int)lroundf(w[13] * K), (int)lroundf(-w[14] * K)};
      o.addInstance(g, t);
    }
    for (; k < pool.size(); ++k) pool[k].enabled = false;
  }
  void render(const std::vector<gp4::Draw>&, const gp4::Camera& c) override {
    cam.setPosition((int)(c.eye.x * K), (int)(c.eye.y * K), (int)(-c.eye.z * K));
    cam.nearPlane = (int)(c.zNear * K);
    cam.farPlane = (int)(c.zFar * K);
    float hf = 2 * atanf(tanf(c.fovY * gp4::PI / 360) * W / H) * 180 / gp4::PI;
    cam.setFOV(hf, W);
    cam.lookAt(::Vector3((int)(c.at.x * K), (int)(c.at.y * K), (int)(-c.at.z * K)));
    sc->render();
  }
  const uint16_t* pixels() const override { return fb.data(); }
};
EngineBench* makeEngine() { return new JetE; }
