#include "engines.h"
#include "a3d/a3d_binner.h"
#include "backends/soft/a3d_soft_backend.h"
#include <unordered_map>
// Una sola "tesela" a pantalla completa: asi la comparacion es de rasterizador a rasterizador.
struct A3d : EngineBench {
  a3d::SoftBackend b;
  a3d::TileBinner bin;
  std::vector<uint16_t> fb, zb, idx;
  a3d::TextureHandle tex[gp4::T_COUNT];
  int W = 0, H = 0;
  struct Geo {
    std::vector<float> p, n, t;
  };
  std::unordered_map<const gp4::Vtx*, Geo> geo;
  const char* name() const override { return "a3d"; }
  bool begin(int w, int h, const gp4::Texture* t) override {
    W = w;
    H = h;
    fb.resize(w * h);
    zb.resize(w * h);
    idx.resize(3 * 8000);
    b.setViewportSize(w, h);
    b.setTarget(fb.data(), w, h, w);
    b.setZBuffer(zb.data());
    b.setCulling(-1);
    b.setLightDirection(.45f, .8f, .42f);
    bin.setCulling(-1);
    if (!bin.configure(w, h, w, h, 8000, 8000)) return false;
    for (int i = 0; i < gp4::T_COUNT; ++i) {
      tex[i] = b.createTexture(t[i].w, t[i].h, 0, t[i].level[0].data());
      if (!tex[i].valid()) return false;
      int tw = t[i].w, th = t[i].h;
      for (int l = 1; l < t[i].levels; ++l) {
        tw /= 2;
        th /= 2;
        b.setMipLevel(tex[i], l, tw, th, t[i].level[l].data());
      }
    }
    return true;
  }
  void reset() override { geo.clear(); }
  void prepare(const std::vector<gp4::Draw>& d) override {
    for (auto& e : d) {
      Geo& g = geo[e.verts];
      if (g.p.empty() || e.verts != e.part->v.data()) {
        g.p.clear();
        g.n.clear();
        g.t.clear();
        for (size_t i = 0; i < e.part->v.size(); ++i) {
          auto& s = e.verts[i];
          g.p.insert(g.p.end(), {s.p.x, s.p.y, s.p.z});
          g.n.insert(g.n.end(), {s.n.x, s.n.y, s.n.z});
          g.t.insert(g.t.end(), {s.uv.u, s.uv.v});
        }
      }
    }
  }
  void render(const std::vector<gp4::Draw>& d, const gp4::Camera& c) override {
    uint32_t cc = gp4::rgb(150, 190, 220);
    cc |= cc << 16;
    uint32_t* q = (uint32_t*)fb.data();
    for (int i = 0; i < W * H / 2; ++i) q[i] = cc;
    b.clearZBuffer();
    b.setPerspective(c.fovY, (float)W / H, c.zNear, c.zFar);
    const float e[3] = {c.eye.x, c.eye.y, c.eye.z}, a[3] = {c.at.x, c.at.y, c.at.z}, u[3] = {0, 1, 0};
    b.setLookAt(e, a, u);
    for (auto& k : d) {
      const auto& m = k.part->mat;
      const Geo& g = geo[k.verts];
      b.setModelMatrix(k.world->m);
      a3d::Material mt;
      mt.color[0] = (m.color >> 11) / 31.f;
      mt.color[1] = (m.color >> 5 & 63) / 63.f;
      mt.color[2] = (m.color & 31) / 31.f;
      mt.ambient = m.unlit ? 1.f : .46f;
      mt.diffuse = m.unlit ? 0 : .72f;
      mt.specular = 0;
      mt.specularExponent = 0;
      b.setMaterial(mt);
      b.setShading(m.unlit ? a3d::Shading::Unlit : a3d::Shading::Gouraud,
                   m.tex >= 0 ? a3d::TextureMode::Perspective : a3d::TextureMode::None);
      b.setOpacity(m.alpha / 255.f);
      float mvp[16];
      b.currentMVP(mvp);
      int nt = (int)k.part->idx.size() / 3;
      if (!bin.bin(g.p.data(), (int)k.part->v.size(), k.part->idx.data(), nt, mvp)) continue;
      int n = bin.buildTileIndices(0, k.part->idx.data(), idx.data(), 8000);
      if (n <= 0) continue;
      const uint8_t* bh = bin.behind();
      int near = 0;
      for (int i = 0; i < n * 3 && !near; ++i) near |= bh[idx[i]];
      if (!near) {
        a3d::ProjectedBatch p;
        p.nbTriangles = n;
        p.indices = p.indNormals = p.indTexcoords = idx.data();
        p.screenX = bin.screenX();
        p.screenY = bin.screenY();
        p.screenW = bin.screenW();
        p.behind = bh;
        p.normals = g.n.data();
        p.texcoords = g.t.data();
        if (m.tex >= 0) p.texture = tex[m.tex];
        b.drawTrianglesProjected(p);
      } else {
        a3d::TriangleBatch p;
        p.nbTriangles = n;
        p.indPositions = p.indNormals = p.indTexcoords = idx.data();
        p.positions = g.p.data();
        p.normals = g.n.data();
        p.texcoords = g.t.data();
        if (m.tex >= 0) p.texture = tex[m.tex];
        b.drawTriangles(p);
      }
    }
  }
  const uint16_t* pixels() const override { return fb.data(); }
};
EngineBench* makeEngine() { return new A3d; }
