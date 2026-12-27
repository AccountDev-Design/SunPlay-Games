// Empaqueta comun.gp4: texturas, paletas, personas, entidades y objetos.      recursos SALIDA/comun.gp4 SALIDA/mundo.bin
#include <cstdio>
#include <string>
#include "../../../../tools/pack_writer.h"
#include "extra.h"
#include "modelos.h"
using namespace lb;
namespace lb { bool buildWorld(Baker& k, const char* path, const char* maps); }
int main(int c, char** v) {
  if (c < 3) return puts("uso: recursos SALIDA/comun.gp4 SALIDA/mundo.bin [CARPETA_DE_PLANOS] [lista]"), 2;
  static Texture tex[T_COUNT];
  buildLumbreTextures(tex);
  Baker k(tex);
  std::vector<BakedMesh> mesh;
  std::vector<PackSet> sets;
  size_t tris = 0;
  auto addSet = [&](const std::string& name, std::vector<Model> lod, float d1, float d2, bool ao = true) {
    PackSet s{};
    snprintf(s.name, sizeof s.name, "%s", name.c_str());
    s.levels = (uint8_t)lod.size(), s.d1 = d1, s.d2 = d2;
    for (size_t i = 0; i < lod.size(); ++i) {
      BakedMesh b;
      k.bake(lod[i], b, ao && i == 0);
      tris += lod[i].tris();
      if (c > 4) printf("%-14s %zu: %4zu triangulos, %2zu grupos\n", name.c_str(), i, lod[i].tris(), b.cl.size());
      mesh.push_back(std::move(b)), mesh.back().link();
      s.mesh[i] = (uint16_t)(mesh.size() - 1);
    }
    sets.push_back(s);
  };
  Extra x{};
  x.magic = kExtraMagic;
  auto ref = [&](LTex t, uint16_t color = 0xFFFF, bool wet = false, bool scroll = false) { Mat m; m.tex = t, m.color = color, m.wet = wet; return MatRef{(int16_t)t, k.palette(m), 0, 32, (uint16_t)(scroll ? CF2_SCROLL : 0)}; };
  const LTex G[G_COUNT] = {L_GRASS, L_NEEDLES, L_DIRT, L_ROCK, L_MUD, L_GRAVEL, L_COBBLE, L_FIELD, L_ROAD, L_CONCRETE};
  for (int i = 0; i < G_COUNT; ++i) x.ground[i] = ref(G[i], 0xFFFF, i == G_DIRT || i == G_COBBLE || i == G_ROAD || i == G_MUD);
  x.water = ref(L_WATER, 0xFFFF, false, true);
  x.fxTex = L_FX, x.treeTex = L_TREES;
  const struct { uint16_t c; uint8_t em; } FP[FP_COUNT] = {{rgb(255, 176, 84), EM_ADD}, {rgb(236, 232, 214), EM_ADD}, {rgb(96, 130, 190), EM_ADD}, {rgb(255, 70, 40), EM_ADD}, {rgb(255, 255, 255), EM_ADD}, {rgb(150, 164, 184), EM_NONE}, {rgb(90, 104, 122), EM_ADD}, {rgb(190, 176, 150), EM_NONE}};
  for (int i = 0; i < FP_COUNT; ++i) { Mat m; m.tex = L_FX, m.color = FP[i].c, m.em = FP[i].em; x.fxPal[i] = k.palette(m); }
  { Mat m; m.tex = L_TREES; x.treePal[0] = k.palette(m); m.color = rgb(150, 160, 170); x.treePal[1] = k.palette(m); m.tex = L_NONE, m.color = 0; x.shadowPal = k.palette(m); }
  auto lods = [](int n, auto f) { std::vector<Model> m; for (int l = 0; l < n; ++l) m.push_back(f(l)); return m; };
  for (int i = 0; i < W_COUNT; ++i) addSet("p" + std::to_string(i), lods(3, [&](int l) { return personBody(kPerson[i], l); }), 6, 15), addSet("h" + std::to_string(i), {personHead(kPerson[i])}, 0, 0);
  for (int i = 0; i < F_COUNT; ++i) addSet("f" + std::to_string(i), lods(3, [&](int l) { return foeModel((Foe)i, l); }), 8, 20);
  addSet("linterna", {torchModel()}, 0, 0, false), addSet("baston", {caneModel()}, 0, 0, false);
  for (int i = 0; i < kProps; ++i) {
    const Prop p = (Prop)i;
    const bool tree = p <= Prop::OAK, two = kProp[i].detail >= 20;
    addSet(std::string("o") + std::to_string(i), lods(tree || p == Prop::TOWER ? 3 : two ? 2 : 1, [&](int l) { return propModel(p, l); }), tree ? 15 : kProp[i].detail * .45f, tree ? 34 : 90);
  }
  { Builder b;   // haz visible de la linterna: cono de 1 m de largo y 1 de radio, que el juego estira
    Mat m; m.tex = L_NONE, m.color = rgb(150, 142, 116), m.em = EM_ADD; b.mat = m;
    const int n = 10;
    for (int i = 0; i < n; ++i) { const float a = 2 * PI * i / n, d = 2 * PI * (i + 1) / n; const V3 p{cosf(a), sinf(a), 1}, q{cosf(d), sinf(d), 1}, o{cosf(a) * .05f, sinf(a) * .05f, 0}, r{cosf(d) * .05f, sinf(d) * .05f, 0}; for (int s = 0; s < 3; ++s) { const float t0 = s / 3.f, t1 = (s + 1) / 3.f, i0 = .13f * (1 - t0) * (1 - t0), i1 = .13f * (1 - t1) * (1 - t1); b.quad(lerp(o, p, t0), lerp(r, q, t0), lerp(r, q, t1), lerp(o, p, t1), {i0, 0}, {i0, 0}, {i1, 0}, {i1, 0}); b.quad(lerp(r, q, t0), lerp(o, p, t0), lerp(o, p, t1), lerp(r, q, t1), {i0, 0}, {i0, 0}, {i1, 0}, {i1, 0}); } }
    addSet("haz", {b.finish(80)}, 0, 0, false);
    Builder s; Mat h; h.shadow = true; s.mat = h;   // mancha de sombra bajo los pies
    const int M = 12;
    for (int i = 0; i < M; ++i) { const float a = 2 * PI * i / M, d = 2 * PI * (i + 1) / M; auto P = [&](float t, float r2) { return V3{cosf(t) * r2, 0, -sinf(t) * r2}; }; s.tri({0, 0, 0}, P(a, .55f), P(d, .55f), {.52f, 0}, {.36f, 0}, {.36f, 0}), s.quad(P(a, .55f), P(a, 1), P(d, 1), P(d, .55f), {.36f, 0}, {0, 0}, {0, 0}, {.36f, 0}); }
    addSet("sombra", {s.finish(80)}, 0, 0, false); }
  if (!buildWorld(k, v[2], c > 3 ? v[3] : nullptr)) return puts("no se puede escribir el mundo"), 1;   // usa las mismas texturas y paletas
  const std::vector<uint8_t> extra((uint8_t*)&x, (uint8_t*)(&x + 1));
  const std::vector<uint8_t> o = writePack({&mesh, &sets, &k.tex, &k.texels, &k.pal, &k.sky, &extra});
  FILE* f = fopen(v[1], "wb");
  if (!f || fwrite(o.data(), 1, o.size(), f) != o.size()) return puts("no se puede escribir"), 1;
  fclose(f);
  printf("comun.gp4: %zu KB; %zu mallas, %zu triangulos, %zu paletas (%zu KB de tablas), %zu KB de texturas\n", o.size() / 1024, mesh.size(), tris, k.pal.size(), k.pal.size() * 4, k.texels.size() / 1024);
  return 0;
}
