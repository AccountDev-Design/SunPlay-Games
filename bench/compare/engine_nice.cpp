#include "engines.h"
#include <Renderer.h>
#include <deque>
#include <map>
#include <unordered_map>
namespace n3 = nice_gfx_3d;
struct Nice : EngineBench {
  n3::Renderer r;
  n3::Scene scene;
  n3::PerspectiveCamera cam;
  n3::AmbientLight amb{gp4::rgb(200, 212, 235), .46f};
  n3::DirectionalLight sun{gp4::rgb(255, 244, 222), .72f};
  n3::Texture tex[gp4::T_COUNT];
  int W = 0, H = 0;
  struct Geo {
    std::vector<n3::Vertex> v;
    std::vector<uint32_t> i;
    n3::BufferGeometry g;
  };
  std::unordered_map<const gp4::Vtx*, Geo> geo;
  std::deque<n3::Mesh> mesh;
  std::deque<std::pair<gp4::Mat, n3::Material>> mats;
  const char* name() const override { return "nice_gfx_3d"; }
  bool begin(int w, int h, const gp4::Texture* t) override {
    W = w;
    H = h;
    for (int i = 0; i < gp4::T_COUNT; ++i) {
      tex[i] = n3::Texture(t[i].level[0].data(), t[i].w, t[i].h);
      tex[i].wrapS = tex[i].wrapT = n3::Wrap::Repeat;
    }
    n3::RendererOptions o;
    o.width = w;
    o.height = h;
    o.maxVertices = 6000;
    o.maxObjects = 1200;
    o.clearColor = gp4::rgb(150, 190, 220);
    if (r.begin(o) != n3::Status::Ok) return false;
    scene.add(amb);
    scene.add(sun);
    sun.direction.set(-.45f, -.8f, -.42f);
    for (int i = 0; i < 1100; ++i) {
      mesh.emplace_back();
      mesh.back().matrixAutoUpdate = false;
      mesh.back().visible = false;
      scene.add(mesh.back());
    }
    return true;
  }
  n3::Material* mat(const gp4::Mat& m) {
    for (auto& k : mats)
      if (k.first == m) return &k.second;
    mats.emplace_back(m, n3::Material(m.unlit ? n3::MaterialType::Basic : n3::MaterialType::Lambert, m.color));
    auto& q = mats.back().second;
    if (m.tex >= 0) q.map = &tex[m.tex];
    if (m.alpha < 255) {
      q.opacity = m.alpha / 255.f;
      q.transparent = true;
      q.depthWrite = false;
    }
    return &q;
  }
  void reset() override { geo.clear(); }
  void prepare(const std::vector<gp4::Draw>& d) override {
    size_t k = 0;
    for (auto& e : d) {
      Geo& g = geo[e.verts];
      bool skinned = e.verts != e.part->v.data();
      if (g.v.empty() || skinned) {
        size_t n = e.part->v.size();
        g.v.resize(n);
        for (size_t i = 0; i < n; ++i) {
          auto& s = e.verts[i];
          g.v[i] = {{s.p.x, s.p.y, s.p.z}, {s.n.x, s.n.y, s.n.z}, {s.uv.u, s.uv.v}, 0xffff};
        }
        g.i.assign(e.part->idx.begin(), e.part->idx.end());
        g.g = n3::BufferGeometry(g.v.data(), n, g.i.data(), g.i.size());
        g.g.computeBoundingSphere();
      }
      if (k < mesh.size()) {
        auto& m = mesh[k++];
        m.geometry = &g.g;
        m.material = mat(e.part->mat);
        m.visible = true;
        for (int i = 0; i < 16; ++i) m.matrix.elements[i] = e.world->m[i];
      }
    }
    for (; k < mesh.size(); ++k) mesh[k].visible = false;
  }
  void render(const std::vector<gp4::Draw>&, const gp4::Camera& c) override {
    cam.fov = c.fovY;
    cam.aspect = (float)W / H;
    cam.near = c.zNear;
    cam.far = c.zFar;
    cam.updateProjectionMatrix();
    cam.position.set(c.eye.x, c.eye.y, c.eye.z);
    cam.lookAt(c.at.x, c.at.y, c.at.z);
    r.render(scene, cam);
  }
  const uint16_t* pixels() const override { return r.frame().pixels; }
};
EngineBench* makeEngine() { return new Nice; }
