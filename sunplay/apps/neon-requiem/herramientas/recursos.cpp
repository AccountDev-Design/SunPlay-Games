// Empaqueta comun.gp4: texturas, paletas, personas, coches, armas, mobiliario y siluetas de armas.
//   recursos SALIDA/comun.gp4
#include <algorithm>
#include <cstdio>
#include <string>
#include "../../../../tools/pack_writer.h"
#include "city.h"
#include "materials.h"
#include "modelos.h"
#include "texturas.h"
using namespace nr;
int main(int c, char** v) {
  if (c < 2) return puts("uso: recursos SALIDA/comun.gp4"), 2;
  static Texture tex[T_COUNT];
  buildNeonTextures(tex);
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
      mesh.push_back(std::move(b));
      mesh.back().link();
      s.mesh[i] = (uint16_t)(mesh.size() - 1);
    }
    sets.push_back(s);
  };
  // ---- Materiales de las mallas que construye la consola ----
  Extra x{};
  x.magic = kExtraMagic;
  auto mat = [&](Mt id, Tex t, uint16_t color = 0xFFFF, uint8_t em = EM_NONE, bool two = false, bool scroll = false, bool wet = false) {
    Mat m;
    m.tex = t, m.color = color, m.em = em, m.unlit = em == EM_ALWAYS, m.wet = wet;
    MatRef& r = x.mat[id];
    r.tex = t, r.pal = k.palette(m), r.alpha = 32;
    r.flags = (uint8_t)((t < 0 ? CF_FLAT : 0) | (m.unlit ? CF_UNLIT : 0) | (two ? CF_TWOSIDED : 0) | (t >= 0 && k.tex[(size_t)t].holes ? CF_HOLES : 0));
    if (em == EM_ADD) r.flags = (uint8_t)(CF_FLAT | CF_LIGHT | (two ? CF_TWOSIDED : 0));
    r.flags2 = scroll ? CF2_SCROLL : 0;
  };
  const uint16_t W = 0xFFFF;
  mat(MT_STREET, T_ROAD2, W, 0, false, false, true), mat(MT_AVENUE, T_ROAD, W, 0, false, false, true), mat(MT_ASPHALT, T_ASPHALT, W, 0, false, false, true), mat(MT_CROSSWALK, T_CROSS, W, 0, false, false, true);
  mat(MT_SIDEWALK, T_SIDEWALK, W, 0, false, false, true), mat(MT_PLAZA, T_PAVING, W, 0, false, false, true), mat(MT_PARK, T_GRASS), mat(MT_YARD, T_DIRT, W, 0, false, false, true), mat(MT_CONCRETE, T_CONCRETE, rgb(200, 200, 214), 0, false, false, true), mat(MT_RURAL, T_ROADR, W, 0, false, false, true);
  mat(MT_CURB, T_NONE, rgb(132, 136, 156)), mat(MT_QUAY, T_CONCRETE, rgb(150, 150, 170)), mat(MT_PARAPET, T_NONE, rgb(96, 104, 128)), mat(MT_WATER, T_WATER, W, 0, false, true), mat(MT_TERRAIN, T_FIELD);
  mat(MT_FLAT0, T_WINA, rgb(196, 186, 206)), mat(MT_FLAT1, T_WINA, rgb(150, 170, 206)), mat(MT_FLAT2, T_WINA, rgb(214, 164, 164));
  mat(MT_GLASS0, T_WINB), mat(MT_GLASS1, T_WINB, rgb(206, 170, 255)), mat(MT_GLASS2, T_WINB, rgb(150, 255, 240));
  mat(MT_BAND0, T_WINC, rgb(200, 204, 224)), mat(MT_BAND1, T_WINC, rgb(150, 140, 180)), mat(MT_BAND2, T_WINC, rgb(120, 150, 180));
  mat(MT_OLD0, T_FACADE_A), mat(MT_OLD1, T_FACADE_A, rgb(190, 200, 226)), mat(MT_OLD2, T_FACADE_A, rgb(255, 214, 170));
  mat(MT_BARS0, T_FACADE_B), mat(MT_BARS1, T_FACADE_B, rgb(200, 180, 255)), mat(MT_PANEL0, T_SIDING), mat(MT_PANEL1, T_SIDING, rgb(255, 196, 160)), mat(MT_VILLA0, T_BRICK), mat(MT_VILLA1, T_BRICK, rgb(206, 196, 220));
  mat(MT_WALL0, T_CONCRETE, rgb(170, 166, 190)), mat(MT_WALL1, T_CONCRETE, rgb(110, 116, 146)), mat(MT_WALL2, T_CONCRETE, rgb(240, 236, 244)), mat(MT_STEEL, T_NONE, rgb(66, 72, 92)), mat(MT_ROOF, T_ROOF), mat(MT_ROOF2, T_METAL, rgb(120, 126, 150));
  mat(MT_SHOP, T_SHOPS, W, EM_ALWAYS), mat(MT_SIGN0, T_SIGN0, W, EM_ALWAYS, true), mat(MT_SIGN1, T_SIGN1, W, EM_ALWAYS, true), mat(MT_HOLO, T_POSTER, W, EM_ALWAYS, true), mat(MT_DOOR, T_DOOR, W, EM_ALWAYS), mat(MT_SHUTTER, T_METAL, rgb(90, 96, 120)), mat(MT_GRILLE, T_FENCE, W, 0, true);
  mat(MT_FLOOR, T_FLOOR), mat(MT_SHELF, T_SHELF, rgb(190, 190, 220)), mat(MT_POOL, T_NONE, rgb(40, 200, 240), EM_ALWAYS), mat(MT_CRATE, T_TILES, rgb(170, 160, 180));
  mat(MT_CYAN, T_NONE, rgb(60, 230, 250), EM_ALWAYS), mat(MT_MAGENTA, T_NONE, rgb(255, 60, 180), EM_ALWAYS), mat(MT_VIOLET, T_NONE, rgb(150, 80, 255), EM_ALWAYS), mat(MT_BLUE, T_NONE, rgb(60, 110, 255), EM_ALWAYS), mat(MT_AMBER, T_NONE, rgb(255, 176, 60), EM_ALWAYS), mat(MT_RED, T_NONE, rgb(255, 50, 60), EM_ALWAYS), mat(MT_WHITE, T_NONE, rgb(232, 240, 255), EM_ALWAYS), mat(MT_GREEN, T_NONE, rgb(90, 255, 160), EM_ALWAYS);
  mat(MT_GLOWC, T_NONE, rgb(30, 150, 190), EM_ADD), mat(MT_GLOWM, T_NONE, rgb(180, 36, 140), EM_ADD), mat(MT_GLOWA, T_NONE, rgb(190, 120, 40), EM_ADD), mat(MT_GLOWB, T_NONE, rgb(70, 60, 200), EM_ADD);
  x.mat[MT_SHADOW] = {-1, x.mat[MT_STEEL].pal, (uint8_t)(CF_FLAT | CF_SHADOW), 32, 0};
  // ---- Ropa, piel y pintura ----
  auto pal = [&](Tex t, uint16_t color, bool matcap = false) { Mat m; m.tex = t, m.color = color, m.matcap = matcap; return k.palette(m); };
  const uint16_t SK[6] = {kSkin, rgb(242, 206, 180), rgb(200, 148, 112), rgb(154, 106, 78), rgb(112, 76, 58), rgb(178, 190, 210)};
  const uint16_t HA[8] = {kHair, rgb(20, 18, 26), rgb(130, 90, 60), rgb(210, 214, 226), rgb(60, 220, 240), rgb(255, 70, 180), rgb(150, 90, 255), rgb(230, 70, 60)};
  const uint16_t TO[14] = {kTop, rgb(34, 38, 52), rgb(96, 50, 74), rgb(190, 60, 80), rgb(210, 214, 226), rgb(46, 110, 120), rgb(120, 96, 160), rgb(90, 100, 70), rgb(226, 170, 60), rgb(30, 60, 110), rgb(220, 110, 60), rgb(70, 74, 90), rgb(150, 40, 130), rgb(60, 160, 110)};
  const uint16_t BO[8] = {kBottom, rgb(24, 26, 36), rgb(70, 72, 88), rgb(60, 50, 70), rgb(110, 100, 96), rgb(36, 60, 84), rgb(86, 44, 56), rgb(140, 146, 164)};
  const uint16_t SH[4] = {kShoe, rgb(210, 216, 230), rgb(150, 50, 70), rgb(40, 130, 150)};
  const uint16_t PA[12] = {kPaint, rgb(28, 32, 48), rgb(200, 208, 226), rgb(20, 110, 170), rgb(110, 40, 160), rgb(16, 150, 140), rgb(230, 150, 30), rgb(110, 116, 136), rgb(196, 40, 130), rgb(40, 60, 120), rgb(90, 150, 60), rgb(150, 24, 40)};
  for (int i = 0; i < 6; ++i) x.skin[i] = pal(T_NONE, SK[i]), x.face[i] = pal(T_FACE, SK[i]);
  for (int i = 0; i < 8; ++i) x.hair[i] = pal(T_CLOTH, HA[i]), x.bottom[i] = pal(T_CLOTH, BO[i]);
  for (int i = 0; i < 14; ++i) x.top[i] = pal(T_CLOTH, TO[i]);
  for (int i = 0; i < 4; ++i) x.shoe[i] = pal(T_NONE, SH[i]);
  for (int i = 0; i < 12; ++i) x.paint[i] = pal(T_PAINT, PA[i], true);
  { auto l = [&](uint16_t col) { Mat m; m.color = col, m.unlit = true, m.em = EM_ALWAYS; return k.palette(m); }; x.sig[0] = l(rgb(255, 40, 40)), x.sig[1] = l(rgb(255, 180, 40)), x.sig[2] = l(rgb(40, 255, 140)), x.sigOff = l(rgb(26, 24, 34)), x.cop[0] = l(rgb(255, 32, 40)), x.cop[1] = l(rgb(40, 80, 255)); }
  x.dead = pal(T_NONE, rgb(26, 24, 28)), x.scorched = pal(T_PAINT, rgb(40, 34, 36), true);
  x.fxTex = T_PALM_FX;
  const struct { uint16_t c; uint8_t em; } FP[8] = {{rgb(150, 150, 176), EM_NONE}, {rgb(62, 58, 70), EM_NONE}, {rgb(255, 130, 40), EM_ADD}, {rgb(255, 220, 120), EM_ADD}, {rgb(60, 200, 255), EM_ADD}, {rgb(255, 70, 190), EM_ADD}, {rgb(255, 255, 255), EM_ADD}, {rgb(255, 170, 60), EM_ADD}};
  for (int i = 0; i < 8; ++i) { Mat m; m.tex = T_PALM_FX, m.color = FP[i].c, m.em = FP[i].em; x.fxPal[i] = k.palette(m); }
  // ---- Mallas ----
  auto lods = [](int n, auto f) { std::vector<Model> m; for (int l = 0; l < n; ++l) m.push_back(f(l)); return m; };
  for (int i = 0; i < kPeople; ++i) addSet("n" + std::to_string(i), lods(3, [&](int l) { return personModel(i, l); }), 5.5f, 13);
  addSet("lejos", {farPersonModel()}, 0, 0, false);
  for (int i = 0; i < kCars; ++i) addSet("c" + std::to_string(i), lods(3, [&](int l) { return carModel((Car)i, l); }), 14, 34);
  for (int i = 0; i < 3; ++i) addSet("w" + std::to_string(i), lods(2, [&](int l) { return wheelModel(i, l); }), 12, 0);
  for (int i = 0; i < kGuns; ++i) addSet("g" + std::to_string(i), lods(3, [&](int l) { return gunModel((Gun)i, l); }), 5, 12, false);
  for (int i = 0; i < kItems; ++i) addSet("i" + std::to_string(i), {itemModel(i)}, 0, 0, false);
  static const uint8_t VAR[(int)PropKind::Count] = {4, 1, 8, 8, 4, 1, 1, 2, 3, 1, 1, 4, 2, 1, 1, 1, 1, 3, 1, 2, 1, 1, 4, 4};
  for (int i = 0; i < (int)PropKind::Count; ++i)
    for (int q = 0; q < VAR[i]; ++q) {
      const PropKind p = (PropKind)i;
      const int nl = p == PropKind::Lamp || p == PropKind::Tree || p == PropKind::Palm || p == PropKind::Pine ? 3 : 2;
      addSet(std::string(kProp[i].model) + "." + std::to_string(q), lods(p == PropKind::Lamp ? 2 : nl, [&](int l) { return propModel(p, l, q); }), 22, 60, p != PropKind::HoloAd);
    }
  // ---- Siluetas de las armas, de perfil ----
  for (int g = 0; g < kGuns; ++g) {
    const Model m = gunModel((Gun)g, 0);
    float z0 = 1e9f, z1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (auto& p : m.parts) for (auto& w : p.v) z0 = std::min(z0, w.p.z), z1 = std::max(z1, w.p.z), y0 = std::min(y0, w.p.y), y1 = std::max(y1, w.p.y);
    const float s = std::min((kIconW - 2) / (z1 - z0), (kIconH - 1) / (y1 - y0)), ox = (kIconW - (z1 - z0) * s) / 2, oy = (kIconH - (y1 - y0) * s) / 2;
    if (g == 0) { static const uint8_t F[8] = {0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x3C}; for (int i = 0; i < 8; ++i) x.icon[0][i + 3][2] = F[i], x.icon[0][i + 3][3] = F[i]; continue; }
    for (auto& p : m.parts)
      for (size_t t = 0; t + 2 < p.idx.size(); t += 3) {
        float a[3], b[3];
        for (int i = 0; i < 3; ++i) { const V3 q = p.v[p.idx[t + i]].p; a[i] = ox + (q.z - z0) * s, b[i] = oy + (y1 - q.y) * s; }
        for (int y = 0; y < kIconH; ++y)
          for (int X = 0; X < kIconW; ++X) {
            const float px = X + .5f, py = y + .5f;
            const float e0 = (a[1] - a[0]) * (py - b[0]) - (b[1] - b[0]) * (px - a[0]), e1 = (a[2] - a[1]) * (py - b[1]) - (b[2] - b[1]) * (px - a[1]), e2 = (a[0] - a[2]) * (py - b[2]) - (b[0] - b[2]) * (px - a[2]);
            const float m2 = .35f * s * .02f;
            if ((e0 >= -m2 && e1 >= -m2 && e2 >= -m2) || (e0 <= m2 && e1 <= m2 && e2 <= m2)) {
              if (fabsf(e0) + fabsf(e1) + fabsf(e2) < 1e-6f) continue;
              if (px < std::min({a[0], a[1], a[2]}) - .3f || px > std::max({a[0], a[1], a[2]}) + .3f || py < std::min({b[0], b[1], b[2]}) - .3f || py > std::max({b[0], b[1], b[2]}) + .3f) continue;
              x.icon[g][y][X >> 3] |= (uint8_t)(0x80 >> (X & 7));
            }
          }
      }
  }
  int same = 0;
  for (int a = 1; a < kGuns; ++a) for (int b = a + 1; b < kGuns; ++b) same += !memcmp(x.icon[a], x.icon[b], sizeof x.icon[a]);
  const std::vector<uint8_t> extra((uint8_t*)&x, (uint8_t*)(&x + 1));
  const std::vector<uint8_t> o = writePack({&mesh, &sets, &k.tex, &k.texels, &k.pal, &k.sky, &extra});
  FILE* f = fopen(v[1], "wb");
  if (!f || fwrite(o.data(), 1, o.size(), f) != o.size()) return puts("no se puede escribir"), 1;
  fclose(f);
  printf("comun.gp4: %zu KB; %zu mallas, %zu triangulos, %zu paletas (%zu KB de tablas), %zu KB de texturas, siluetas repetidas: %d\n", o.size() / 1024, mesh.size(), tris, k.pal.size(), k.pal.size() * 4, k.texels.size() / 1024, same);
  if (c > 2) {  // hoja de texturas para revisarlas a ojo
    const int N = 1024;
    std::vector<uint8_t> im((size_t)(N * N * 3), 20);
    int px = 0, py = 0, rh = 0;
    for (int t = 0; t < T_COUNT; ++t) {
      const Texture& q = tex[t];
      if (px + q.w > N) px = 0, py += rh, rh = 0;
      for (int y = 0; y < q.h; ++y) for (int X = 0; X < q.w; ++X) if (py + y < N) { const uint16_t h = q.level[0][(size_t)(y * q.w + X)]; uint8_t* d = &im[(size_t)(((py + y) * N + px + X) * 3)]; d[0] = (uint8_t)((h >> 11) << 3), d[1] = (uint8_t)((h >> 5 & 63) << 2), d[2] = (uint8_t)((h & 31) << 3); if (!q.glow.empty() && q.glow[(size_t)(y * q.w + X)]) { static const uint8_t G[5][3] = {{}, {255, 196, 120}, {200, 235, 255}, {255, 70, 190}, {70, 230, 255}}; const int g = q.glow[(size_t)(y * q.w + X)]; for (int i = 0; i < 3; ++i) d[i] = (uint8_t)(G[g][i] * (100 + d[i] / 2) / 230); } }
      px += q.w, rh = std::max(rh, q.h);
    }
    f = fopen(v[2], "wb");
    fprintf(f, "P6 %d %d 255\n", N, N), fwrite(im.data(), 1, im.size(), f), fclose(f);
  }
  return 0;
}
