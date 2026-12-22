#include "engines.h"
#include "gp4/bake.h"
#include <memory>
#include <thread>
#include <unordered_map>
// Adaptador del motor propio a la misma lista de dibujo que reciben los demas.
struct Gp4 : EngineBench {
  gp4::Gfx* g = new gp4::Gfx;
  std::unique_ptr<gp4::Baker> bk;
  std::vector<uint16_t> color, lut;
  std::vector<uint32_t> work;
  std::vector<gp4::STri> tris;
  std::vector<uint32_t> scratch, tables;
  gp4::GfxBuffers b;
  int W = 0, H = 0;
  struct Key {
    const gp4::Part* p;
    const gp4::Vtx* v;
    bool operator==(const Key& o) const { return p == o.p && v == o.v; }
  };
  struct KH {
    size_t operator()(const Key& k) const { return (size_t)k.p * 31 ^ (size_t)k.v; }
  };
  std::unordered_map<Key, gp4::BakedMesh, KH> geo;
  const char* name() const override { return "gp4"; }
  bool begin(int w, int h, const gp4::Texture* t) override {
    W = w;
    H = h;
    bk.reset(new gp4::Baker(t));
    color.resize(w * h);
    work.resize(gp4::Gfx::workSize(h) / 2);
    tris.resize(12000);
    scratch.resize(gp4::Gfx::kScratch * 2 / 4);
    tables.resize(gp4::Gfx::tablesSize() / 4 + 1);
    b.color = color.data();
    b.work = (uint16_t*)work.data();
    b.tris = tris.data();
    b.maxTris = (int)tris.size();
    b.scratch = (uint8_t*)scratch.data();
    b.tables = tables.data();
    return true;
  }
  void reset() override { geo.clear(); }
  void prepare(const std::vector<gp4::Draw>& d) override {
    size_t np = bk->pal.size();
    for (auto& e : d) {
      const bool skinned = e.verts != e.part->v.data();
      gp4::BakedMesh& m = geo[{e.part, e.verts}];
      if (!m.v.empty() && !skinned) continue;
      gp4::Model md;
      md.parts.push_back(*e.part);
      md.parts[0].v.assign(e.verts, e.verts + e.part->v.size());
      md.parts[0].skin.clear();
      md.bound = gp4::computeBound(md.parts[0].v);
      bk->bake(md, m, false);
    }
    if (bk->pal.size() != np || lut.empty()) {
      lut.resize(bk->pal.size() * 2048);
      b.lut = lut.data();
      g->begin(W, H, bk->bank(), b);
    }
  }
  void render(const std::vector<gp4::Draw>& d, const gp4::Camera& c) override {
    g->beginFrame(c);
    for (auto& e : d) g->draw(geo[{e.part, e.verts}].mesh, *e.world, nullptr, e.part->mat.tex == gp4::T_GRASS);
    g->renderSingle();
  }
  const uint16_t* pixels() const override { return color.data(); }
};
EngineBench* makeEngine() { return new Gp4; }
