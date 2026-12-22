// Crea el paquete de recursos (assets.gp4). Se ejecuta en el PC:
//   pack salida.gp4
// Todo el arte es original y procedural: aqui se genera una sola vez, se calcula
// la oclusion ambiental, se "fotografian" las fachadas para los niveles lejanos y
// se guarda en el formato que lee la placa.
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "gp4/bake.h"
#include "gp4/gfx.h"
#include "gp4/models.h"
#include "gp4/pack.h"
using namespace gp4;

struct Packer {
  std::unique_ptr<Baker> bk;
  std::vector<BakedMesh> mesh;
  std::vector<PackSet> sets;
  int addMesh(const Model& m, bool ao) {
    mesh.emplace_back();
    bk->bake(m, mesh.back(), ao);
    return (int)mesh.size() - 1;
  }
  PackSet& add(const std::string& name, const std::vector<Model>& lods, float d1, float d2, bool ao0 = true) {
    PackSet s{};
    snprintf(s.name, sizeof s.name, "%s", name.c_str());
    s.levels = (uint8_t)lods.size();
    s.d1 = d1;
    s.d2 = d2;
    for (size_t i = 0; i < lods.size(); ++i) s.mesh[i] = (uint16_t)addMesh(lods[i], ao0);
    printf("%-10s", name.c_str());
    for (auto& m : lods) printf(" %5zu tri", m.tris());
    printf("\n");
    sets.push_back(s);
    return sets.back();
  }
  FacadeCards photograph(const Model& m, const BuildingSpec& spec);
  bool write(const char* path);
};

// Dibuja cada fachada con el propio motor, sin sol, desde muy lejos (casi
// ortografico), y la convierte en textura.
FacadeCards Packer::photograph(const Model& m, const BuildingSpec& spec) {
  static Gfx g;
  const int W = 480, H = 320;
  static std::vector<uint16_t> color(W * H);
  static std::vector<uint32_t> work(Gfx::workSize(H) / 2);
  static std::vector<STri> tris(40000);
  static std::vector<uint32_t> scratch(Gfx::kScratch / 2), tables(Gfx::tablesSize() / 4 + 1);
  BakedMesh b;
  bk->bake(m, b, true);
  std::vector<uint16_t> lut(bk->pal.size() * kColors * kLevels);
  GfxBuffers buf;
  buf.color = color.data();
  buf.work = (uint16_t*)work.data();
  buf.lut = lut.data();
  buf.tris = tris.data();
  buf.maxTris = (int)tris.size();
  buf.scratch = (uint8_t*)scratch.data();
  buf.tables = tables.data();
  if (!g.begin(W, H, bk->bank(), buf)) {
    fprintf(stderr, "begin\n");
    exit(1);
  }
  Environment e;
  e.sunDir = {0, -1, 0};
  e.sun = {0, 0, 0};
  e.ambient = {1.26f, 1.26f, 1.26f};
  e.fog = e.zenith = e.cloud = {1, 0, 1};
  e.fogMax = 0;
  g.setEnvironment(e);
  const BuildingSize z = buildingSize(spec);
  FacadeCards fc;
  fc.margin = .4f;
  fc.height = z.h + 1.05f;
  const float D = 500;
  static const V3 N[4] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}};
  struct Img {
    int w, h;
    std::vector<uint16_t> px;
    std::vector<uint8_t> hole;
  } img[4];  // se anaden al final: addTexture() mueve la memoria que lee el motor
  for (int f = 0; f < 4; ++f) {
    const float w = (f & 1 ? z.d : z.w) + 2 * fc.margin, h = fc.height, depthHalf = (f & 1 ? z.w : z.d) / 2;
    const float ppm = fminf((W - 4) / w, (H - 4) / h);  // pixeles por metro
    Camera c;
    c.at = V3{0, h / 2, 0} + N[f] * depthHalf;
    c.eye = c.at + N[f] * D;
    c.fovY = 2 * atanf(H / 2 / ppm / D) * 180 / PI;
    c.zNear = D - 40;
    c.zFar = D + 200;
    g.beginFrame(c);
    g.draw(b.mesh, M4{});
    g.renderSingle();
    const int tw = w > 24 ? 256 : 128, th = h > 24 ? 256 : 128;
    std::vector<uint16_t> out((size_t)tw * th);
    std::vector<uint8_t> hole((size_t)tw * th);
    for (int y = 0; y < th; ++y)
      for (int x = 0; x < tw; ++x) {
        const float x0 = W / 2.f + (-w / 2 + w * x / tw) * ppm, x1 = x0 + w / tw * ppm,
                    y0 = H / 2.f + (-h / 2 + h * y / th) * ppm, y1 = y0 + h / th * ppm;
        float r = 0, gg = 0, bb = 0;
        int n = 0, miss = 0;
        for (int j = 0; j < 4; ++j)
          for (int i = 0; i < 4; ++i) {
            int px = (int)mix(x0, x1, (i + .5f) / 4), py = (int)mix(y0, y1, (j + .5f) / 4);
            if (px < 0 || py < 0 || px >= W || py >= H) {
              ++miss;
              continue;
            }
            uint16_t c5 = color[py * W + px];
            if (c5 == 0xF81F) {
              ++miss;
              continue;
            }
            r += (c5 >> 11) * 255 / 31.f;
            gg += (c5 >> 5 & 63) * 255 / 63.f;
            bb += (c5 & 31) * 255 / 31.f;
            ++n;
          }
        hole[y * tw + x] = miss > 8;
        if (n) out[y * tw + x] = rgb((int)(r / n), (int)(gg / n), (int)(bb / n));
      }
    img[f] = {tw, th, out, hole};
  }
  for (int f = 0; f < 4; ++f) fc.tex[f] = bk->addTexture(img[f].w, img[f].h, img[f].px.data(), img[f].hole.data());
  return fc;
}

bool Packer::write(const char* path) {
  PackHeader h{};
  h.magic = kPackMagic;
  h.version = kPackVersion;
  std::vector<uint8_t> o(sizeof h);
  auto put = [&](const void* p, size_t n) {
    while (o.size() % 16) o.push_back(0);
    uint32_t at = (uint32_t)o.size();
    o.insert(o.end(), (const uint8_t*)p, (const uint8_t*)p + n);
    return at;
  };
  std::vector<PackMesh> pm;
  std::vector<PVtx> v;
  std::vector<uint8_t> idx;
  std::vector<Cluster> cl;
  for (auto& m : mesh) {
    pm.push_back({m.mesh.scale, m.mesh.bound, (uint32_t)v.size(), (uint32_t)m.v.size(), (uint32_t)idx.size(),
                  (uint32_t)m.idx.size(), (uint32_t)cl.size(), (uint32_t)m.cl.size()});
    v.insert(v.end(), m.v.begin(), m.v.end());
    idx.insert(idx.end(), m.idx.begin(), m.idx.end());
    cl.insert(cl.end(), m.cl.begin(), m.cl.end());
  }
  h.ntex = (uint32_t)bk->tex.size();
  h.npal = (uint32_t)bk->pal.size();
  h.ntexels = (uint32_t)bk->texels.size();
  h.nmesh = (uint32_t)pm.size();
  h.nset = (uint32_t)sets.size();
  h.nv = (uint32_t)v.size();
  h.nidx = (uint32_t)idx.size();
  h.ncl = (uint32_t)cl.size();
  h.oTex = put(bk->tex.data(), bk->tex.size() * sizeof(Tex8));
  h.oPal = put(bk->pal.data(), bk->pal.size() * sizeof(Palette));
  h.oTexels = put(bk->texels.data(), bk->texels.size());
  h.oSky = put(bk->sky.data(), bk->sky.size());
  h.oMesh = put(pm.data(), pm.size() * sizeof(PackMesh));
  h.oSet = put(sets.data(), sets.size() * sizeof(PackSet));
  h.oV = put(v.data(), v.size() * sizeof(PVtx));
  h.oIdx = put(idx.data(), idx.size());
  h.oCl = put(cl.data(), cl.size() * sizeof(Cluster));
  while (o.size() % 16) o.push_back(0);
  h.size = (uint32_t)o.size();
  memcpy(o.data(), &h, sizeof h);
  h.crc = packCrc(o.data(), o.size());
  memcpy(o.data(), &h, sizeof h);
  printf("texturas %u (%u KB)  paletas %u  mallas %u  vertices %u  triangulos %u  grupos %u  total %u KB\n", h.ntex,
         h.ntexels / 1024, h.npal, h.nmesh, h.nv, h.nidx / 3, h.ncl, h.size / 1024);
  Assets a;
  if (const char* err = a.open(o.data(), o.size())) {
    fprintf(stderr, "paquete invalido: %s\n", err);
    return false;
  }
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  const bool ok = fwrite(o.data(), 1, o.size(), f) == o.size();
  return fclose(f) == 0 && ok;
}

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "uso: pack salida.gp4\n");
    return 2;
  }
  static Texture tex[T_COUNT];
  buildTextures(tex);
  Packer p;
  p.bk.reset(new Baker(tex));
  auto lods = [](int n, auto fn) {
    std::vector<Model> v;
    for (int i = 0; i < n; ++i) v.push_back(fn(i));
    return v;
  };
  // --- Vehiculos: un modelo por carroceria y varias pinturas -------------------
  const struct {
    const char* n;
    CarKind k;
  } cars[] = {{"sedan", CarKind::Sedan},
              {"hatch", CarKind::Hatch},
              {"suv", CarKind::Suv},
              {"pickup", CarKind::Pickup},
              {"taxi", CarKind::Taxi}};
  const uint16_t paint[8] = {rgb(206, 38, 44), rgb(238, 238, 236), rgb(40, 120, 168), rgb(56, 84, 72),
                             rgb(44, 46, 54),  rgb(150, 156, 164), rgb(226, 122, 48), rgb(28, 62, 120)};
  for (auto& c : cars) {
    const uint16_t base = c.k == CarKind::Taxi ? rgb(244, 190, 36) : paint[0];
    PackSet& s = p.add(c.n, lods(3, [&](int l) { return buildCar({c.k, base}, l); }), 14, 34);
    Mat m;
    m.tex = T_PAINT;
    m.matcap = true;
    for (int i = 0; i < 8; ++i) {
      m.color = c.k == CarKind::Taxi ? base : paint[i];
      s.paint[i] = p.bk->palette(m);
      if (c.k == CarKind::Taxi && !i) {
        s.npaint = 1;
        break;
      }
      s.npaint = (uint8_t)(i + 1);
    }
    char n[24];
    snprintf(n, sizeof n, "sh_%s", c.n);
    CarDims d = carDims(c.k);
    p.add(n, {buildShadow(d.width * .5f, d.length * .5f, .62f)}, 0, 0, false);
  }
  p.add("wheel", lods(3, [](int l) { return buildWheel(l); }), 12, 30);
  // --- Personas -------------------------------------------------------------------
  for (int i = 0; i < 6; ++i) {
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
    p.add("human" + std::to_string(i), lods(3, [&](int l) { return buildHuman(s, l); }), 9, 24);
  }
  p.add("sh_human", {buildShadow(.34f, .30f, .5f)}, 0, 0, false);
  p.add("sh_tree", {buildShadow(1.7f, 1.7f, .34f)}, 0, 0, false);
  // --- Edificios ------------------------------------------------------------------
  const BuildingSpec B[] = {{BuildingKind::Deco, 11, 5, 4, 4},   {BuildingKind::Brick, 23, 5, 3, 4},
                            {BuildingKind::Tower, 5, 6, 5, 11},  {BuildingKind::Deco, 42, 6, 4, 6},
                            {BuildingKind::Brick, 77, 4, 4, 5},  {BuildingKind::Deco, 90, 4, 4, 3},
                            {BuildingKind::Tower, 64, 5, 5, 16}, {BuildingKind::Brick, 31, 6, 4, 3}};
  for (int i = 0; i < 8; ++i) {
    Model m0 = buildBuilding(B[i], 0);
    FacadeCards fc = p.photograph(m0, B[i]);
    PackSet s{};
    snprintf(s.name, sizeof s.name, "bld%d", i);
    s.levels = 3;
    s.d1 = 26;
    s.d2 = 80;
    Model m1 = buildBuilding(B[i], 1, &fc), m2 = buildBuilding(B[i], 2, &fc);
    s.mesh[0] = (uint16_t)p.addMesh(m0, true);
    s.mesh[1] = (uint16_t)p.addMesh(m1, false);
    s.mesh[2] = (uint16_t)p.addMesh(m2, false);
    printf("%-10s %5zu tri %5zu tri %5zu tri\n", s.name, m0.tris(), m1.tris(), m2.tris());
    p.sets.push_back(s);
  }
  // --- Mobiliario, vegetacion y suelo -------------------------------------------
  p.add("palm0", lods(3, [](int l) { return buildPalm(3, l); }), 20, 48);
  p.add("palm1", lods(3, [](int l) { return buildPalm(8, l); }), 20, 48);
  p.add("tree", lods(3, [](int l) { return buildTree(4, l); }), 20, 48);
  p.add("lamp", lods(2, [](int l) { return buildLamp(l); }), 18, 0);
  p.add("signal", {buildTrafficLight()}, 0, 0);
  p.add("bench", {buildBench()}, 0, 0);
  p.add("street", {buildStreet(16)}, 0, 0, false);
  p.add("ground", {buildGround(260)}, 0, 0, false);
  if (!p.write(argv[1])) {
    fprintf(stderr, "no se pudo escribir %s\n", argv[1]);
    return 1;
  }
  return 0;
}
