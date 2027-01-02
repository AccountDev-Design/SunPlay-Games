// Fabrica comun.gp4 (texturas, paletas, personas, objetos), coches.bin (2.100 modelos, comprimidos: compactar.h) e interiores.bin de San Juan de
// Lurigancho. Sale del recursos.cpp de GTA VI TSE; cambian los materiales, las personas, la policia, y se anaden mototaxis y trenes.
//   recursos CARPETA_DATOS [hoja_texturas.ppm]        lee rotulos.txt y coches.txt de esa carpeta
#include <array>
#include <map>
#include <cstdio>
#include <fstream>
#include <functional>
#include <thread>
#include "../../../../tools/crime_models.h"
#include "../../../../tools/pack_writer.h"
#include "../src/materiales.h"
#include "objetos.h"
#include <algorithm>
#include "gp4/city.h"
#include "gp4/gfx.h"
#include "gp4/world_format.h"
#include "armas.h"
#include "compactar.h"
#include "helicoptero.h"
#include "interiores.h"
#include "personas.h"
#include "texturas_sjl.h"
#include "vehiculos.h"
#include "objetos_sjl.h"
#define GP4_CAR_VARIANTS
#include "../../../../core/src/vehicles.cpp"
namespace gp4 { extern int16_t gPnpTex; Interior buildSjlInterior(const std::string& kind, uint32_t seed); }
using namespace gp4;
namespace {
Baker* bk;
std::vector<BakedMesh> mesh;
std::vector<PackSet> sets;
uint16_t pal(int16_t t, uint16_t col, bool matcap = false, uint8_t em = 0, bool unlit = false) { Mat m; m.tex = t, m.color = col, m.matcap = matcap, m.em = em, m.unlit = unlit; return bk->palette(m); }
template <class F> std::vector<Model> lods(int n, F f) { std::vector<Model> v; for (int i = 0; i < n; ++i) v.push_back(f(i)); return v; }
// Los colores lisos casi iguales comparten paleta: cada una ocupa 4 KB de tablas de luz en la consola
bool loose = true;  // false: no se crean colores nuevos, se usa el mas parecido
void snap(Model& m) {
  static std::map<int, std::vector<uint16_t>> seen;
  for (Part& p : m.parts) {
    Mat& q = p.mat;
    if (q.tex >= 0 || q.pal >= 0 || q.em == EM_ADD) continue;
    std::vector<uint16_t>& l = seen[q.em * 4 + q.unlit * 2 + q.wet];
    auto far = [](uint16_t a, uint16_t b) { return abs((a >> 11) - (b >> 11)) * 8 + abs((a >> 5 & 63) - (b >> 5 & 63)) * 4 + abs((a & 31) - (b & 31)) * 8; };
    const uint16_t* best = nullptr;
    for (const uint16_t& c : l) if ((!loose || far(c, q.color) < 28) && (!best || far(c, q.color) < far(*best, q.color))) best = &c;
    if (best) q.color = *best; else l.push_back(q.color);
  }
}
// Al suavizar, cada cara calcula la normal de sus esquinas con sus vecinas, y de un mismo punto salen dos o tres casi iguales: tres veces la cuenta de la luz
// en cada imagen, y caras que ya no comparten vertices. Las que se llevan menos de `grados` pasan a ser una. En lo que no lleva textura, su sitio en ella no cuenta
void suelda(Model& m, float grados) {
  const float c = cosf(grados * PI / 180);
  for (Part& p : m.parts) {
    const bool uv = p.mat.tex >= 0 && !p.mat.matcap;
    std::map<std::array<int, 8>, std::vector<uint16_t>> sitio;
    std::vector<Vtx> v;
    std::vector<Skin> sk;
    std::vector<V3> de;
    std::vector<uint16_t> a(p.v.size());
    for (size_t i = 0; i < p.v.size(); ++i) {
      const Vtx& q = p.v[i];
      const Skin s = p.skin.empty() ? Skin{} : p.skin[i];
      auto& l = sitio[{(int)lroundf(q.p.x * 2000), (int)lroundf(q.p.y * 2000), (int)lroundf(q.p.z * 2000), uv ? (int)lroundf(q.uv.u * 2048) : 0, uv ? (int)lroundf(q.uv.v * 2048) : 0, s.a, s.b, (int)lroundf(s.w * 255)}];
      int k = -1;
      for (uint16_t j : l) if (dot(de[j], q.n) >= c) { k = j; break; }
      if (k < 0) k = (int)v.size(), l.push_back((uint16_t)k), v.push_back(q), v.back().n = {0, 0, 0}, sk.push_back(s), de.push_back(q.n);
      v[(size_t)k].n = v[(size_t)k].n + q.n, a[i] = (uint16_t)k;
    }
    for (Vtx& q : v) q.n = norm(q.n);
    for (uint16_t& i : p.idx) i = a[i];
    p.v = v;
    if (!p.skin.empty()) p.skin = sk;
  }
}
void bakeIn(const Model& m0, BakedMesh& to, bool ao) { Model m = m0; snap(m), bk->bake(m, to, ao); }
PackSet& add(const std::string& name, const std::vector<Model>& l, float d1, float d2, bool ao = true) {
  PackSet s{};
  snprintf(s.name, sizeof s.name, "%s", name.c_str());
  s.levels = (uint8_t)l.size(), s.d1 = d1, s.d2 = d2;
  for (size_t i = 0; i < l.size(); ++i) mesh.emplace_back(), bakeIn(l[i], mesh.back(), ao), s.mesh[i] = (uint16_t)(mesh.size() - 1);
  sets.push_back(s);
  return sets.back();
}
void die(const char* m) { fprintf(stderr, "recursos: %s\n", m), exit(1); }
void save(const std::string& p, const void* d, size_t n) { FILE* f = fopen(p.c_str(), "wb"); if (!f || fwrite(d, 1, n, f) != n || fclose(f)) die("no se puede escribir"); }
// Silueta de un arbol: vista de frente, casi ortografica, con el motor
struct Studio {
  static constexpr int W = 320, H = 256;
  std::vector<uint16_t> color, work, lut;
  std::vector<STri> tris;
  std::vector<uint8_t> scratch, tables;
  Gfx g;
  void init() {
    color.resize(W * H), work.resize((size_t)Gfx::workSize(H)), lut.resize(bk->pal.size() * kLevels * kColors), tris.resize(60000), scratch.resize(Gfx::kScratch * 2), tables.resize(Gfx::tablesSize());
    if (!g.begin(W, H, bk->bank(), {color.data(), work.data(), lut.data(), tris.data(), (int)tris.size(), scratch.data(), tables.data()})) die("estudio");
    Environment e;
    e.sun = {0, 0, 0}, e.sunDir = {0, -1, 0}, e.ambient = {1.26f, 1.26f, 1.26f}, e.fog = e.zenith = e.cloud = {1, 0, 1}, e.fogMax = 0;
    g.setEnvironment(e);
  }
  void shoot(const Mesh& m, const PhotoFrame& p, int tw, int th, uint16_t* px, uint8_t* hole, int pitch) {
    const float w = p.x1 - p.x0, h = p.y1, D = 500, ppm = fminf((W - 4) / w, (H - 4) / h);
    Camera cam;
    cam.at = {(p.x0 + p.x1) / 2, h / 2, p.z1}, cam.eye = cam.at + V3{0, 0, D}, cam.fovY = 2 * atanf(H / 2 / ppm / D) * 180 / PI, cam.zNear = D - 40, cam.zFar = D + 200;
    g.beginFrame(cam), g.draw(m, M4{}), g.renderSingle();
    for (int y = 0; y < th; ++y)
      for (int x = 0; x < tw; ++x) {
        const float x0 = W / 2.f + (-w / 2 + w * (float)x / (float)tw) * ppm, x1 = x0 + w / (float)tw * ppm, y0 = H / 2.f + (-h / 2 + h * (float)y / (float)th) * ppm, y1 = y0 + h / (float)th * ppm;
        float r = 0, gg = 0, b = 0;
        int n = 0, miss = 0;
        for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) {
          const int a = (int)mix(x0, x1, ((float)i + .5f) / 4), c = (int)mix(y0, y1, ((float)j + .5f) / 4);
          uint16_t v = 0xF81F;
          if (a >= 0 && c >= 0 && a < W && c < H) v = color[(size_t)c * W + (size_t)a];
          if (v == 0xF81F) { ++miss; continue; }
          r += (float)((v >> 11) * 255) / 31, gg += (float)((v >> 5 & 63) * 255) / 63, b += (float)((v & 31) * 255) / 31, ++n;
        }
        hole[y * pitch + x] = miss > 8;
        if (n) px[y * pitch + x] = rgb((int)(r / (float)n), (int)(gg / (float)n), (int)(b / (float)n));
      }
  }
};
std::vector<uint8_t> pieces(const std::vector<std::vector<uint8_t>>& p, size_t& most) {   // VBIN: cabecera, tabla y piezas alineadas a 512
  std::vector<uint8_t> o(16 + p.size() * 16);
  most = 0;
  struct Ficha { uint32_t ofs, size, crc, pad; };
  std::vector<Ficha> t;
  for (auto& b : p) {
    while (o.size() % 512) o.push_back(0);
    t.push_back({(uint32_t)o.size(), (uint32_t)b.size(), crc32(b.data(), b.size()), 0});
    o.insert(o.end(), b.begin(), b.end());
    most = std::max(most, b.size());
  }
  const uint32_t h[4] = {0x4E494256, (uint32_t)p.size(), (uint32_t)((most + 15) & ~(size_t)15), 0};
  memcpy(o.data(), h, 16), memcpy(o.data() + 16, t.data(), t.size() * 16);
  return o;
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 2) die("uso: recursos CARPETA_DATOS");
  const std::string D = std::string(argv[1]) + "/";
  std::vector<std::string> poi;
  { std::ifstream f(D + "rotulos.txt"); for (std::string l; std::getline(f, l);) { for (char& c : l) if (c >= 'a' && c <= 'z') c = (char)(c - 32); std::string o; for (size_t i = 0; i < l.size(); ++i) { if ((uint8_t)l[i] == 0xC3 && i + 1 < l.size()) { const uint8_t k = (uint8_t)l[i + 1]; o += (char)0xC3, o += (char)(k >= 0xA0 && k != 0xB7 ? k - 0x20 : k), ++i; } else o += l[i]; } poi.push_back(o); } }
  if (poi.size() < 40) die("rotulos.txt");
  static Texture tx[T_COUNT];
  buildSjlTextures(tx, poi);
  // De GTA VI TSE quedan texturas y objetos que en Lima no se usan nunca: ocupaban 265 KB de PSRAM. Conservan su numero y su nombre, y nada mas
  for (int t : {(int)T_WINDOWS, (int)T_COURT, (int)T_PATH, (int)T_FOREST}) { Texture& q = tx[t]; q.w = q.h = 4, q.levels = 1; for (auto& l : q.level) l.clear(); q.level[0].assign(16, rgb(128, 128, 128)), q.hole.clear(); }
  static Baker baker(tx);
  bk = &baker;
  skyPanorama(baker.sky);
  // ---- Materiales del mundo ----
  vi::Extra x{};
  x.magic = vi::kExtraMagic;
  using namespace vi;
  auto mat = [&](Mt id, int t, uint16_t color = 0xFFFF, uint8_t em = EM_NONE, bool two = false, bool scroll = false, bool wet = false, uint8_t alpha = 32) {
    Mat m;
    m.tex = (int16_t)t, m.color = color, m.em = em, m.unlit = em == EM_ALWAYS, m.wet = wet;
    MatRef& r = x.mat[id];
    r.tex = (int16_t)t, r.pal = bk->palette(m), r.alpha = alpha;
    r.flags = (uint8_t)((t < 0 ? CF_FLAT : 0) | (m.unlit ? CF_UNLIT : 0) | (two ? CF_TWOSIDED : 0) | (t >= 0 && bk->tex[(size_t)t].holes ? CF_HOLES : 0) | (alpha < 32 ? CF_BLEND : 0));
    r.flags2 = scroll ? CF2_SCROLL : 0;
  };
  const uint16_t W = 0xFFFF;
  const Extras ex = extras([&](int w, int h, const uint16_t* px, const uint8_t* hole) { return bk->addTexture(w, h, px, hole); });
  gp4::gPnpTex = ex.pnp;
  mat(MT_STREET, T_ROAD2), mat(MT_AVENUE, T_ROAD), mat(MT_ASPHALT, T_ASPHALT), mat(MT_CROSSWALK, T_CROSS), mat(MT_SIDEWALK, T_SIDEWALK), mat(MT_PLAZA, T_PAVING);
  mat(MT_PARK, T_GRASS), mat(MT_YARD, T_DIRT), mat(MT_CONCRETE, T_CONCRETE, rgb(236, 230, 220)), mat(MT_RURAL, T_ROADR), mat(MT_CURB, T_NONE, rgb(172, 166, 154)), mat(MT_QUAY, T_ROCK, rgb(226, 214, 196)), mat(MT_PARAPET, T_NONE, rgb(196, 188, 174));
  mat(MT_PITCH, T_FIELD), mat(MT_ONEWAY, T_RING), mat(MT_STEPS, ex.grada), mat(MT_WATER, T_WATER, W, 0, false, true), mat(MT_FIELD, T_DIRT, rgb(240, 230, 214)), mat(MT_ROCK, T_ROCK), mat(MT_SAND, T_SAND), mat(MT_WOODS, T_GRASS), mat(MT_RAIL, ex.riel);
  // Colores de fachada del distrito: celeste, verde agua, crema, melon, rosado, amarillo, blanco humo, turquesa
  const uint16_t CA[8] = {rgb(176, 214, 238), rgb(178, 224, 190), rgb(252, 238, 204), rgb(248, 196, 150), rgb(240, 186, 190), rgb(252, 220, 130), rgb(240, 240, 234), rgb(130, 200, 202)};
  for (int i = 0; i < 8; ++i) mat((Mt)(MT_CASA0 + i), T_FACADE_A, CA[i]), mat((Mt)(MT_PINT0 + i), T_PLASTER, CA[i]);
  mat(MT_LADR0, T_SHOP), mat(MT_LADR1, T_SHOP, rgb(240, 222, 208)), mat(MT_BRUTO, T_BRICK), mat(MT_BRUTO2, T_BRICK, rgb(238, 224, 212));
  const uint16_t MA[3] = {W, rgb(196, 220, 240), rgb(244, 222, 196)}, PR[3] = {W, rgb(206, 218, 230), rgb(230, 206, 176)};
  for (int i = 0; i < 3; ++i) mat((Mt)(MT_MAYO0 + i), T_CURTAIN, MA[i]), mat((Mt)(MT_PREC0 + i), T_FACADE_B, PR[i]);
  const uint16_t FL[5] = {rgb(250, 232, 200), rgb(236, 200, 172), rgb(204, 222, 228), rgb(250, 232, 200), rgb(236, 200, 172)}, GL[4] = {W, rgb(196, 226, 250), rgb(190, 236, 226), W}, B3[3] = {W, rgb(238, 220, 196), W};   // cada tono distinto cuesta 4 KB de tablas
  const uint16_t WA[6] = {rgb(250, 226, 198), rgb(232, 178, 150), rgb(178, 216, 208), rgb(214, 70, 64), rgb(246, 206, 120), rgb(170, 196, 224)};
  for (int i = 0; i < 5; ++i) mat((Mt)(MT_FLAT0 + i), T_WINA, FL[i]);
  for (int i = 0; i < 4; ++i) mat((Mt)(MT_GLASS0 + i), T_WINB, GL[i]);
  for (int i = 0; i < 3; ++i) mat((Mt)(MT_BAND0 + i), T_WINC, B3[i]);
  for (int i = 0; i < 6; ++i) mat((Mt)(MT_WALL0 + i), T_PLASTER, WA[i]);
  mat(MT_INDU0, T_SIDING, rgb(214, 224, 230)), mat(MT_INDU1, T_SIDING, rgb(190, 216, 214)), mat(MT_INDU2, T_SIDING, rgb(240, 216, 180));
  mat(MT_WHITE, T_PLASTER, rgb(252, 250, 244)), mat(MT_GREY, T_CONCRETE, rgb(214, 212, 206)), mat(MT_DARK, T_NONE, rgb(60, 62, 68)), mat(MT_BASE, T_CONCRETE, rgb(190, 184, 172)), mat(MT_ROOF, T_ROOF), mat(MT_TILES, T_TILES), mat(MT_CALAMINA, T_METAL, rgb(206, 186, 166)), mat(MT_METAL, T_METAL, rgb(216, 222, 226)), mat(MT_WOOD, T_WOOD), mat(MT_STEEL, T_NONE, rgb(150, 154, 160));
  mat(MT_TANQUE, T_NONE, rgb(40, 42, 48)), mat(MT_TANQUE2, T_NONE, rgb(66, 98, 150));
  mat(MT_SHOP, T_SHOPS), mat(MT_SIGN0, T_SIGN0, W, EM_NIGHT), mat(MT_SIGN1, T_SIGN1, W, EM_NIGHT), mat(MT_SIGN2, T_SIGN, W, EM_NIGHT), mat(MT_SIGN3, T_PARKING, W, EM_NIGHT), mat(MT_DOOR, T_DOOR), mat(MT_SHUTTER, T_GARAGE), mat(MT_PORTON, ex.porton), mat(MT_REJA, ex.reja, W, 0, true), mat(MT_ROPA, ex.ropa, W, 0, true);
  const uint16_t AW[4] = {rgb(230, 70, 70), rgb(60, 110, 176), rgb(250, 190, 70), rgb(66, 146, 84)};
  for (int i = 0; i < 4; ++i) mat((Mt)(MT_AWN0 + i), T_TUNNEL, AW[i], 0, true);
  mat(MT_NEONP, T_NONE, rgb(255, 80, 180), EM_NIGHT), mat(MT_NEONC, T_NONE, rgb(70, 225, 240), EM_NIGHT), mat(MT_NEONA, T_NONE, rgb(255, 200, 70), EM_NIGHT), mat(MT_NEONG, T_NONE, rgb(120, 250, 170), EM_NIGHT), mat(MT_LAMP, T_NONE, rgb(255, 240, 206), EM_NIGHT), mat(MT_REDL, T_NONE, rgb(240, 40, 44), EM_NIGHT), mat(MT_CIELO, T_NONE, rgb(168, 172, 176), EM_ALWAYS);
  mat(MT_VIDRIO, T_NONE, rgb(158, 196, 204), 0, false, false, false, 6), mat(MT_AMAR, T_NONE, rgb(236, 184, 48)), mat(MT_NARANJA, T_NONE, rgb(226, 104, 74)), mat(MT_AZUL, T_METAL, rgb(104, 150, 190)), mat(MT_CERAM, T_PAVING, rgb(214, 150, 92)), mat(MT_ROJIZO, T_METAL, rgb(176, 104, 84));
  x.mat[MT_SHADOW] = {-1, x.mat[MT_STEEL].pal, (uint8_t)(CF_FLAT | CF_SHADOW), 32, 0};
  // ---- Carrocerias, ropa y piel ----
  const uint16_t PA[kPaints] = {rgb(190, 40, 44), rgb(238, 238, 236), rgb(40, 104, 160), rgb(52, 80, 66), rgb(40, 42, 50), rgb(156, 162, 170), rgb(226, 122, 48), rgb(28, 50, 96), rgb(96, 100, 108), rgb(206, 198, 180), rgb(110, 30, 40), rgb(80, 140, 150), rgb(236, 200, 80), rgb(122, 86, 60), rgb(200, 206, 212), rgb(120, 60, 110)};
  for (int i = 0; i < kPaints; ++i) x.paint[i] = pal(T_PAINT, PA[i], true);
  x.paintBase = x.paint[0];
  const uint16_t TO[24] = {rgb(224, 226, 230), rgb(44, 62, 92), rgb(182, 60, 58), rgb(62, 118, 112), rgb(226, 178, 82), rgb(54, 56, 62), rgb(214, 132, 142), rgb(118, 142, 176), rgb(108, 124, 74), rgb(242, 150, 90), rgb(250, 226, 200), rgb(128, 84, 140), rgb(250, 110, 120), rgb(70, 170, 180), rgb(250, 210, 110), rgb(150, 160, 166), rgb(90, 60, 50), rgb(170, 210, 160), rgb(40, 90, 140), rgb(236, 96, 60), rgb(206, 190, 230), rgb(24, 26, 32), rgb(180, 140, 100), rgb(250, 246, 236)};
  const uint16_t BO[12] = {rgb(62, 82, 120), rgb(42, 48, 66), rgb(170, 150, 118), rgb(52, 52, 56), rgb(118, 122, 128), rgb(92, 74, 58), rgb(222, 218, 206), rgb(90, 110, 140), rgb(80, 86, 66), rgb(150, 60, 70), rgb(30, 32, 38), rgb(196, 176, 146)};
  const uint16_t HA[12] = {rgb(36, 28, 24), rgb(72, 48, 32), rgb(116, 80, 48), rgb(186, 150, 92), rgb(120, 116, 112), rgb(120, 52, 30), rgb(22, 20, 22), rgb(214, 190, 140), rgb(196, 192, 186), rgb(90, 40, 60), rgb(56, 40, 30), rgb(150, 100, 60)}, SH[6] = {rgb(236, 236, 234), rgb(40, 38, 40), rgb(112, 74, 48), rgb(170, 52, 50), rgb(70, 96, 130), rgb(196, 170, 130)};
  const uint16_t SK[8] = {rgb(228, 184, 150), rgb(216, 166, 128), rgb(204, 150, 112), rgb(190, 136, 98), rgb(176, 122, 86), rgb(158, 106, 74), rgb(134, 88, 62), rgb(104, 70, 52)};
  for (int i = 0; i < 24; ++i) x.top[i] = pal(T_CLOTH, TO[i]);
  for (int i = 0; i < 12; ++i) x.bottom[i] = pal(T_CLOTH, BO[i]), x.hair[i] = pal(T_CLOTH, HA[i]);
  for (int i = 0; i < 6; ++i) x.shoe[i] = pal(T_NONE, SH[i]);
  for (int i = 0; i < 8; ++i) x.skin[i] = pal(T_NONE, SK[i]), x.face[i] = pal(T_FACE, SK[i]);
  // ---- Vehiculos de serie: respaldo mientras llega el modelo de la unidad, y los de servicio ----
  static const char* const CN[(int)CarKind::Count] = {"sedan", "hatch", "suv", "pickup", "taxi", "sport", "police", "van", "ambulance", "bus", "truck", "moto"};
  struct DoorCard { int16_t za, zb, zc, zd, hx, sill, belt, roof; };  // milimetros, como lo lee game/vehicles/model.h
  std::vector<DoorCard> doorCard;
  auto cardOf = [](const CarDoors& d, float k = 1) { auto mm = [](float v) { return (int16_t)lroundf(v * 1000); }; return DoorCard{mm(d.za * k), mm(d.zb * k), mm(d.zc * k), mm(d.zd * k), mm(d.hx), mm(d.sill), mm(d.belt), mm(d.roof)}; };
  auto basePaint = [&](CarKind k) { return k == CarKind::Taxi ? rgb(244, 190, 36) : k == CarKind::Police || k == CarKind::Ambulance ? PA[1] : PA[0]; };
  for (int k = 0; k < (int)CarKind::Count; ++k) {
    const CarKind ck = (CarKind)k;
    const float big = ck == CarKind::Bus || ck == CarKind::Truck ? 1.7f : 1.f;
    std::vector<Model> serie = {buildCar({ck, basePaint(ck)}, 1), buildCar({ck, basePaint(ck)}, 2)};
    if (ck == CarKind::Police) for (int l = 0; l < 2; ++l) rotulaPNP(serie[(size_t)l], ex.pnp, 4.72f, 1.83f, .95f, 1.0f, 2.3f, .96f, -.15f, l + 1);
    PackSet& s = add(CN[k], serie, 30 * big, 0);
    doorCard.push_back(cardOf(carDoors(ck)));
    s.npaint = 1, s.paint[0] = pal(T_PAINT, basePaint(ck), true);
    const CarDims d = carDims(ck);
    add(std::string("sh_") + CN[k], {buildShadow(d.width * .5f, d.length * .5f, .62f)}, 0, 0, false);
  }
  add("wheel", lods(3, [](int l) { return buildWheel(l); }), 9, 24);
  // ---- Personas ----
  // 0..23 vecinos, 24 Mateo, 25 Mateo de joven, 26 agente de la PNP, 27 unidad especial de la PNP, 28 Mateo de nino, 29..33 reparto con nombre
  std::vector<PersonSpec> P;
  auto spec = [&](bool fem, float build, int hair, int top, int bottom, int shoe, int hat = 0, int glasses = 0, int bag = 0, int beard = 0) { PersonSpec s; s.female = fem, s.build = build, s.hair = (uint8_t)hair, s.top = (uint8_t)top, s.bottom = (uint8_t)bottom, s.shoe = (uint8_t)shoe, s.hat = (uint8_t)hat, s.glasses = (uint8_t)glasses, s.bag = (uint8_t)bag, s.beard = (uint8_t)beard; s.cTop = TO[0], s.cBottom = BO[0], s.cHair = HA[0], s.cSkin = SK[0], s.cShoe = SH[0]; P.push_back(s); };
  spec(0, 1.00f, 0, 0, 0, 0), spec(1, .96f, 2, 2, 1, 1), spec(0, 1.10f, 0, 4, 0, 2, 0, 0, 0, 1), spec(1, .94f, 3, 0, 0, 0), spec(0, .94f, 7, 0, 1, 0, 0, 1), spec(1, 1.02f, 4, 5, 2, 1), spec(0, 1.20f, 6, 0, 1, 1, 0, 0, 0, 1), spec(1, .92f, 1, 1, 0, 2, 0, 0, 2);
  spec(0, 1.04f, 0, 3, 0, 0), spec(1, .98f, 2, 5, 2, 1, 2), spec(0, .98f, 1, 2, 1, 1), spec(1, 1.08f, 7, 0, 2, 1), spec(0, 1.06f, 0, 0, 0, 0, 1), spec(1, .95f, 3, 2, 1, 0, 0, 1), spec(0, 1.00f, 5, 1, 0, 0), spec(1, 1.00f, 5, 0, 0, 0);
  spec(0, 1.14f, 0, 4, 1, 1, 2), spec(1, .93f, 2, 3, 0, 2), spec(0, .96f, 0, 0, 1, 0, 1, 1), spec(1, 1.12f, 4, 4, 2, 1, 0, 2, 2), spec(0, .92f, 7, 0, 0, 0, 0, 0, 1), spec(1, .97f, 1, 2, 0, 0, 1), spec(0, 1.16f, 6, 3, 0, 2, 0, 1), spec(1, 1.04f, 1, 1, 2, 1);
  auto person = [&](PersonSpec s, uint16_t top, uint16_t bot, uint16_t hair, uint16_t skin, uint16_t shoe, uint16_t inner = rgb(224, 222, 216)) { s.cTop = top, s.cBottom = bot, s.cHair = hair, s.cSkin = skin, s.cShoe = shoe, s.cInner = inner; return s; };
  spec(0, 1.03f, 0, 4, 0, 0), P.back() = person(P.back(), rgb(62, 84, 106), rgb(52, 56, 66), rgb(28, 24, 24), rgb(196, 142, 104), rgb(232, 232, 230));                      // Mateo Salazar, adulto
  spec(0, .93f, 7, 3, 0, 0), P.back() = person(P.back(), rgb(176, 58, 56), rgb(58, 78, 112), rgb(26, 22, 22), rgb(200, 146, 108), rgb(236, 236, 234), rgb(230, 230, 226));     // Mateo, adolescente
  spec(0, 1.06f, 0, 1, 0, 2), P.back().uniform = 1, P.back() = person(P.back(), rgb(84, 96, 66), rgb(62, 72, 50), HA[6], SK[2], rgb(24, 24, 28));                                // PNP: verde olivo
  spec(0, 1.16f, 0, 1, 0, 2), P.back().uniform = 2, P.back() = person(P.back(), rgb(54, 62, 46), rgb(46, 52, 40), HA[6], SK[3], rgb(24, 24, 28));                                // PNP, unidad especial
  spec(0, .90f, 0, 0, 1, 0, 0, 0, 1), P.back() = person(P.back(), rgb(230, 186, 74), rgb(60, 88, 140), rgb(28, 24, 24), rgb(204, 150, 112), rgb(236, 236, 234));                 // Mateo, de nino, con su mochila
  spec(1, 1.04f, 4, 4, 0, 1), P.back() = person(P.back(), rgb(150, 92, 120), rgb(62, 66, 84), rgb(58, 48, 44), rgb(194, 142, 106), rgb(120, 80, 60));                           // Carmen, su madre
  spec(0, 1.12f, 0, 4, 0, 2, 1), P.back() = person(P.back(), rgb(96, 116, 92), rgb(84, 74, 62), rgb(108, 102, 98), rgb(182, 130, 94), rgb(74, 58, 46));                         // Julio, su padre
  spec(1, .98f, 1, 3, 0, 2, 0, 2), P.back() = person(P.back(), rgb(52, 58, 84), rgb(46, 50, 60), rgb(40, 28, 24), rgb(210, 160, 122), rgb(30, 30, 34), rgb(240, 238, 232));     // Doctora Paredes, la abogada
  spec(0, .98f, 6, 2, 1, 0, 1), P.back() = person(P.back(), rgb(40, 42, 50), rgb(118, 122, 128), rgb(22, 20, 22), rgb(170, 118, 84), rgb(206, 60, 54));                         // Chato, el amigo de siempre
  spec(1, .94f, 3, 0, 0, 0), P.back() = person(P.back(), rgb(104, 168, 176), rgb(66, 86, 122), rgb(34, 26, 24), rgb(200, 148, 110), rgb(236, 236, 234));                        // Lucero, su hermana
  size_t tr[3] = {};
  for (size_t i = 0; i < P.size(); ++i) {
    const PersonSpec& s = P[i];
    const auto l = lods(3, [&](int k) { Model m = buildPerson(s, k); suelda(m, k ? k == 1 ? 74.f : 95.f : 30.f); return m; });
    for (int k = 0; k < 3; ++k) tr[k] += l[(size_t)k].tris();
    PackSet& p = add("human" + std::to_string(i), l, 7.5f, 21);
    p.npaint = 6;  // camisa, pantalon, pelo, piel, cara, calzado
    p.paint[0] = pal(T_CLOTH, s.cTop), p.paint[1] = pal(T_CLOTH, s.bottom == 2 && s.top == 5 ? s.cTop : s.cBottom), p.paint[2] = pal(T_CLOTH, s.cHair), p.paint[3] = pal(T_NONE, s.cSkin), p.paint[4] = pal(T_FACE, s.cSkin), p.paint[5] = pal(T_NONE, s.cShoe);
  }
  printf("personas: %zu cuerpos, %zu / %zu / %zu triangulos de media\n", P.size(), tr[0] / P.size(), tr[1] / P.size(), tr[2] / P.size());
  { std::vector<uint16_t> px; std::vector<uint8_t> hole; eyeAtlas(px, hole), x.eyeTex = bk->addTexture(128, 32, px.data(), hole.data()); mouthAtlas(px, hole), x.mouthTex = bk->addTexture(128, 32, px.data(), hole.data()); }
  for (int i = 0; i < 8; ++i) add("eye" + std::to_string(i), {buildFaceQuad(x.eyeTex, i, false)}, 0, 0, false), add("mouth" + std::to_string(i), {buildFaceQuad(x.mouthTex, i, true)}, 0, 0, false);
  // ---- Equipo de fantasia, sombras y luces ----
  add("motokit", lods(3, [](int l) { return buildMotoKit(l); }), 13, 34);
  for (int k = 1; k <= 4; ++k) add("gear" + std::to_string(k), {buildGear(k)}, 0, 0, false);
  add("cuffs", {buildCuffs()}, 0, 0, false), add("gearbox", {buildGearBox()}, 0, 0, false);
  for (int k = 0; k < (int)Prop::Count; ++k) add("prop" + std::to_string(k), {buildProp((Prop)k)}, 0, 0, false);
  add("dropped", {buildDropped()}, 0, 0, false), add("doorway", {buildDoorway()}, 0, 0, false), add("doorleaf", {buildDoorLeaf()}, 0, 0, false);
  add("sh_human", {buildShadow(.34f, .30f, .5f)}, 0, 0, false), add("sh_tree", {buildShadow(1.9f, 1.9f, .36f)}, 0, 0, false), add("lightpool", {buildLightPool()}, 0, 0, false);
  for (int k = 0; k < (int)PropKind::Count; ++k) {
    const PropKind p = (PropKind)k;
    const bool tree = p == PropKind::Palm0 || p == PropKind::Palm1 || p == PropKind::Tree || p == PropKind::Tree2 || p == PropKind::Pine, huge = p == PropKind::Crane || p == PropKind::Lighthouse || p == PropKind::Chimney || p == PropKind::Tank;
    if (p == PropKind::Palm1 || p == PropKind::Pine || p == PropKind::Crane || p == PropKind::Table || p == PropKind::Chimney || p == PropKind::Boat || p == PropKind::Pool || p == PropKind::Cone || p == PropKind::Hydrant || p == PropKind::Rock || p == PropKind::Sign || p == PropKind::Stop) {
      Builder b;                                 // mundo.py no coloca ninguno
      b.mat.color = rgb(128, 128, 128), b.tri({0, 0, 0}, {.01f, 0, 0}, {0, .01f, 0});
      add(kPropName[k], {b.finish()}, 0, 0, false);
      continue;
    }
    add(kPropName[k], lods(3, [&](int l) { return buildSjlProp(p, l); }), huge ? 60 : tree ? 14 : 12, huge ? 140 : tree ? 28 : 26);
  }
  for (auto& s : sets) if (!strcmp(s.name, "container")) { const uint16_t CC[4] = {rgb(214, 96, 70), rgb(74, 122, 160), rgb(90, 140, 96), rgb(222, 180, 90)}; for (int i = 0; i < 4; ++i) s.paint[i] = pal(T_METAL, CC[i]); s.npaint = 4; }
  // Siluetas de arboles y halos
  static Studio st;
  st.init();
  auto quadSet = [&](const char* name, int16_t t, bool sum) { Builder b; b.mat.tex = t; if (sum) b.mat.em = EM_ADD; b.quad({-1, 0, 0}, {1, 0, 0}, {1, 1, 0}, {-1, 1, 0}, {1, 1}, {1, 1}, {1, 0}, {1, 0}); add(name, {b.finish()}, 0, 0, false); };
  {
    const PropKind K[8] = {PropKind::Palm0, PropKind::Palm1, PropKind::Tree, PropKind::Tree2, PropKind::Pine, PropKind::Bush, PropKind::Hedge, PropKind::Umbrella};
    std::vector<uint16_t> px(256 * 128);
    std::vector<uint8_t> hole(256 * 128, 1);
    for (int k = 0; k < 8; ++k) { const Model m = buildSjlProp(K[k], 0); BakedMesh b; bk->bake(m, b, true); b.link(); st.g.begin(Studio::W, Studio::H, bk->bank(), {st.color.data(), st.work.data(), (st.lut.resize(bk->pal.size() * kLevels * kColors), st.lut.data()), st.tris.data(), (int)st.tris.size(), st.scratch.data(), st.tables.data()}); Environment e; e.sun = {0, 0, 0}, e.sunDir = {0, -1, 0}, e.ambient = {1.26f, 1.26f, 1.26f}, e.fog = e.zenith = e.cloud = {1, 0, 1}, e.fogMax = 0; st.g.setEnvironment(e); st.shoot(b.mesh, photoFrame(m), 32, 128, px.data() + k * 32, hole.data() + k * 32, 256); }
    quadSet("sprites", bk->addTexture(256, 128, px.data(), hole.data()), false);
  }
  std::vector<uint16_t> h(32 * 32);
  static const struct { const char* n; float c[3]; } HL[5] = {{"halo0", {255, 214, 150}}, {"halo1", {255, 60, 44}}, {"halo2", {60, 255, 120}}, {"halo3", {70, 110, 255}}, {"halo4", {236, 244, 255}}};
  auto radial = [&](auto f) { for (int y = 0; y < 32; ++y) for (int X = 0; X < 32; ++X) h[(size_t)y * 32 + (size_t)X] = f(((float)X - 15.5f) / 16, ((float)y - 15.5f) / 16); };
  for (auto& q : HL) radial([&](float a, float b) { const float r = sqrtf(a * a + b * b), k = r < 1 ? powf(1 - r, 2.2f) : 0; return rgb((int)(q.c[0] * k), (int)(q.c[1] * k), (int)(q.c[2] * k)); }), quadSet(q.n, bk->addTexture(32, 32, h.data(), nullptr), true);
  radial([](float a, float b) { const float r = sqrtf(a * a + b * b), k = r < 1 ? .55f * (1 - r * r) : 0; return rgb((int)(200 * k), (int)(200 * k), (int)(204 * k)); }), quadSet("smoke", bk->addTexture(32, 32, h.data(), nullptr), true);
  radial([](float a, float b) { const float e = powf(fabsf(a), .55f) + powf(fabsf(b), .55f), k = clampf((1.02f - e) * 3.2f, 0, 1); return rgb((int)(255 * k), (int)(232 * k), (int)(140 * k)); }), quadSet("star", bk->addTexture(32, 32, h.data(), nullptr), true);
  // ---- Interiores: mallas sueltas que usan las paletas comunes ----
  const char* const KI[] = {"casa", "depto", "market", "gas", "clothes", "cafe", "food", "garage", "dealer", "hospital", "police", "bank", "gym", "bar", "taxi", "motel", "oficina", "varadero", "casa2", "casa3", "armeria", "penal"};
  std::vector<std::vector<uint8_t>> rooms;
  std::vector<Tex8> t0;
  std::vector<uint8_t> none;
  std::vector<Palette> p0;
  auto chunk = [&](std::vector<BakedMesh>& m, std::vector<PackSet>& s, const std::vector<uint8_t>* extra) { PackSource q; q.mesh = &m, q.sets = &s, q.tex = &t0, q.texels = &none, q.pal = &p0, q.extra = extra; return writePack(q); };
  for (const char* k : KI) {
    const Interior in = buildSjlInterior(k, 7);
    std::vector<BakedMesh> m(1);
    bakeIn(in.model, m[0], true), m[0].link();
    WInteriorData d{in.w, in.d, in.h, (uint32_t)in.box.size(), (uint32_t)in.spot.size(), sizeof(WInteriorData), 0};
    d.oSpot = d.oBox + d.nbox * (uint32_t)sizeof(InteriorBox);
    std::vector<uint8_t> e((uint8_t*)&d, (uint8_t*)(&d + 1));
    e.insert(e.end(), (const uint8_t*)in.box.data(), (const uint8_t*)(in.box.data() + in.box.size())), e.insert(e.end(), (const uint8_t*)in.spot.data(), (const uint8_t*)(in.spot.data() + in.spot.size()));
    std::vector<PackSet> s;
    rooms.push_back(chunk(m, s, &e));
  }
  // ---- Armas (game/arsenal) y persiana de la armeria. Al final: todos sus colores salen de paletas que ya existen ----
  loose = false;
  add("colores", {colorModel()}, 0, 0, false), add("persiana", {shutterModel()}, 0, 0, false);
  // ---- Helicoptero de la policia (game/crime/helicoptero) ----
  add("heli", lods(3, [](int l) { return buildHeli(l); }), 34, 90), add("heli_puerta", {buildHeliDoor()}, 0, 0, false), add("heli_rotor", lods(2, [](int l) { return buildHeliRotor(l); }), 40, 0, false);
  add("heli_disco", {buildHeliDisc()}, 0, 0, false), add("heli_cola", {buildHeliTail()}, 0, 0, false), add("heli_faro", {buildHeliLamp()}, 0, 0, false), add("heli_cuerda", {buildRope()}, 0, 0, false);
  add("sh_heli", {buildShadow(1.3f, 3.4f, .42f)}, 0, 0, false);
  loose = true;
  // ---- Linea 1 ----
  // De cerca (menos de 20 m) y a media distancia, la caja con sus huecos, las hojas aparte y el interior; de lejos, el coche con los costados pintados
  for (int r = 0; r < 2; ++r) {
    const std::string n = r ? "2" : "";
    add("tren_punta" + n, {buildTrenCaja(true, 0, r), buildTrenCaja(true, 1, r), buildTren(ex, true, 2, r)}, 20, 62, false), add("tren_coche" + n, {buildTrenCaja(false, 0, r), buildTrenCaja(false, 1, r), buildTren(ex, false, 2, r)}, 20, 62, false);
    add("tren_hojaA" + n, {buildTrenHojas(1, 0, r)}, 0, 0, false), add("tren_hojaB" + n, {buildTrenHojas(-1, 0, r)}, 0, 0, false);
  }
  add("tren_dentro", {buildTrenDentro(false, 0), buildTrenDentro(false, 1)}, 20, 0, false), add("tren_dentroC", {buildTrenDentro(true, 0), buildTrenDentro(true, 1)}, 20, 0, false);
  // ---- Letreros (game/world/letreros): texturas en blanco que se escriben jugando, y una paleta con fondo, letra y filo de cada clase ----
  {
    static const uint16_t LE[gp4::CL_COUNT][3] = {   // tienda, comida, mercado, farmacia, banco, salud, colegio, templo, hotel, grifo, taller, belleza, ocio, institucion, servicio, super, calle, estacion
        {rgb(214, 58, 52), rgb(255, 250, 240), rgb(250, 208, 70)}, {rgb(250, 200, 40), rgb(176, 28, 30), rgb(176, 28, 30)}, {rgb(38, 110, 66), rgb(255, 250, 230), rgb(250, 208, 70)}, {rgb(244, 248, 246), rgb(16, 122, 72), rgb(16, 122, 72)}, {rgb(24, 58, 124), rgb(255, 255, 255), rgb(240, 130, 40)}, {rgb(240, 246, 250), rgb(22, 92, 156), rgb(206, 44, 48)},
        {rgb(236, 232, 216), rgb(26, 48, 104), rgb(26, 48, 104)}, {rgb(250, 248, 240), rgb(48, 52, 92), rgb(170, 140, 70)}, {rgb(70, 40, 96), rgb(255, 236, 170), rgb(255, 236, 170)}, {rgb(228, 90, 30), rgb(255, 255, 255), rgb(255, 255, 255)}, {rgb(36, 40, 48), rgb(250, 206, 60), rgb(250, 206, 60)}, {rgb(222, 92, 150), rgb(255, 255, 255), rgb(255, 224, 238)},
        {rgb(28, 30, 40), rgb(90, 226, 232), rgb(240, 80, 160)}, {rgb(20, 92, 58), rgb(255, 255, 255), rgb(230, 230, 220)}, {rgb(44, 96, 160), rgb(255, 255, 255), rgb(220, 232, 244)}, {rgb(230, 34, 40), rgb(255, 255, 255), rgb(255, 212, 50)}, {rgb(20, 88, 52), rgb(255, 255, 255), rgb(240, 244, 240)}, {rgb(28, 62, 52), rgb(255, 255, 255), rgb(92, 190, 104)}};
    const std::vector<uint16_t> blanco(128 * 16, rgb(255, 255, 255));
    Builder b;
    int16_t t0 = -1;
    for (int i = 0; i < 40; ++i) { const int16_t t = bk->addTexture(128, 16, blanco.data(), nullptr); if (!i) t0 = t; bk->tex[(size_t)t].levels = (uint8_t)std::min<int>(3, bk->tex[(size_t)t].levels); }
    // Nueve clases por paleta; de cada una, seis tonos del fondo a la letra y el filo: Letreros::escribe
    auto tabla = [&](uint8_t em, int mitad) {
      Palette p{};
      for (int c = 0; c < 9; ++c) for (int k = 0; k < 7; ++k) {
        auto canal = [&](int j, uint16_t q) { return j == 0 ? (q >> 11) * 255.f / 31 : j == 1 ? (q >> 5 & 63) * 255.f / 63 : (q & 31) * 255.f / 31; };
        const uint16_t* e = LE[mitad * 9 + c];
        for (int j = 0; j < 3; ++j) p.rgb[c * 7 + k][j] = (uint8_t)(k == 6 ? canal(j, e[2]) : mix(canal(j, e[0]), canal(j, e[1]), (float)k / 5));
      }
      p.used = 63, p.emissive = em, bk->pal.push_back(p);
      return (int)bk->pal.size() - 1;
    };
    b.mat.tex = t0, b.quad({-1, 0, 0}, {1, 0, 0}, {1, 1, 0}, {-1, 1, 0});
    for (int k = 0; k < 4; ++k) b.mat.pal = tabla(k < 2 ? EM_NIGHT : EM_NONE, k & 1), b.quad({-1, 1.f + (float)k, 0}, {1, 1.f + (float)k, 0}, {1, 2.f + (float)k, 0}, {-1, 2.f + (float)k, 0});
    add("letrero", {b.finish()}, 0, 0, false);
  }
  // ---- Catalogo de coches ----
  std::ifstream cat(D + "coches.txt");
  struct Entry { std::string name; int kind, own; Prof p; CarTrait t; };
  std::vector<Entry> E;
  for (std::string l; std::getline(cat, l);) {
    Entry e;
    e.name = l, e.own = 1;
    cat >> e.kind;
    if (e.kind == 101) e.kind = (int)CarKind::Hatch, e.own = 2;      // mototaxi: se conduce como un coche pequeno, con tres ruedas
    Prof& q = e.p;
    float bed, win, opq;
    cat >> q.L >> q.W >> q.wheelR >> q.frontZ >> q.rearZ >> q.hoodF >> q.hoodR >> q.belt >> q.deck >> q.sill >> q.wsBase >> q.wsTop >> q.roofR >> q.rwBase >> q.roofH >> q.roofW >> bed >> q.glassTop >> win >> opq;
    q.bed = bed > .5f, q.windows = (int)win, q.opaque = opq > .5f;
    int open, roof, seat, third, two, load, fit;
    CarTrait& t = e.t;                           // en el orden de RASGOS, en catalogo.py
    cat >> t.lamp >> t.tail >> t.grille >> t.tailBar >> t.spoiler >> t.rack >> t.spare >> t.scoop >> t.steps >> t.stripe >> t.ladder >> roof >> open >> seat;
    cat >> t.nose >> t.stern >> t.noseL >> t.sternL >> t.drop >> t.tailDrop >> t.hoodPow >> t.hip >> t.edge >> t.low >> t.side >> t.belt >> t.flare >> t.bulgeF >> t.bulgeR >> t.cutB >> t.cutC;
    cat >> third >> two >> t.lampKind >> t.tailKind >> t.bumper >> t.sides >> t.kit >> t.exhaust >> t.cargo >> load >> fit >> t.sx >> t.sy >> t.sz;
    t.roof = (uint16_t)roof, t.open = open, t.seat = (uint16_t)seat, t.third = third, t.two = two, t.load = (uint16_t)load, t.fit = fit;
    if (!cat) die("coches.txt: faltan datos");
    std::getline(cat, l);
    E.push_back(e);
  }
  constexpr size_t kN = 2100;
  if (E.size() != kN) die("coches.txt");
  // Detras de los 3.500, uno por clase: los de servicio y los de mision, con su malla cercana y sus puertas
  for (int k = 0; k < (int)CarKind::Count; ++k) { Entry e; e.kind = k, e.own = 0; E.push_back(e); }
  std::vector<CarDims> dims(E.size());
  std::vector<V3> seats(E.size());
  std::vector<uint64_t> sig(E.size());
  size_t ct[3] = {};
  std::vector<std::array<Model, 4>> cm(E.size());   // tres detalles y quien va dentro
  auto join = [](Model& a, const Model& c) { for (const Part& p : c.parts) a.parts.push_back(p); };
  for (size_t i = 0; i < E.size(); ++i) {  // el modelado usa variables globales: en serie
    const Entry& e = E[i];
    const CarKind k = (CarKind)e.kind;
    gProf = e.own ? &e.p : nullptr, gTrait = e.t;
    const Prof& Q = e.p;
    const MototaxiSpec ms{Q.L, Q.W, Q.roofH, Q.wheelR, Q.frontZ, Q.rearZ, PA[0], e.t.seat, (int)e.t.grille, (int)e.t.kit, (int)e.t.cargo};
    for (int l = 0; l < 3; ++l) {
      cm[i][(size_t)l] = e.own == 2 ? buildMototaxi(ms, l) : buildCar({k, basePaint(k)}, l);
      if (k == CarKind::Police && e.own) rotulaPNP(cm[i][(size_t)l], ex.pnp, Q.L, Q.W, Q.belt, Q.wsBase, Q.L / 2, Q.hoodR + .03f, (Q.wsBase + Q.wsTop) / 2 - .75f, l);
    }
    uint64_t s = 1469598103934665603ull;
    for (const Part& p : cm[i][0].parts) for (const Vtx& v : p.v) for (float f : {v.p.x, v.p.y, v.p.z}) s = (s ^ (uint64_t)(int64_t)lroundf(f * 40)) * 1099511628211ull;
    sig[i] = s;
    for (int l = 0; l < 3; ++l) ct[l] += cm[i][(size_t)l].tris();
    if (e.own != 2) join(cm[i][2], buildFarWheels(k));
    cm[i][3] = buildOccupants(k, SK[0], TO[0]);
    for (Model& m : cm[i]) snap(m);
    dims[i] = carDims(k), seats[i] = carSeat(k);
    if (i < kN) doorCard.push_back(cardOf(carDoors(k)));
    for (Model& m : cm[i]) for (const Part& p : m.parts) bk->palette(p.mat);
  }
  gProf = nullptr;
  bk->frozen = true;
  std::vector<std::thread> th;
  std::atomic<size_t> next{0};
  std::vector<std::array<vi::CarWriter::Piece, 3>> pieceOf(E.size());
  std::vector<std::array<uint32_t, 3>> memOf(E.size());
  for (unsigned q = 0; q < std::max(1u, std::thread::hardware_concurrency()); ++q)
    th.emplace_back([&] {
      for (size_t i; (i = next++) < E.size();) {
        std::array<BakedMesh, 4> m;
        for (size_t l = 0; l < 4; ++l) bk->bake(cm[i][l], m[l], l < 2), m[l].link(), cm[i][l] = Model{};
        for (int l = 0; l < 3; ++l) {
          const BakedMesh* two[2] = {&m[(size_t)l], l == 1 ? &m[3] : nullptr};
          pieceOf[i][(size_t)l] = vi::CarWriter::piece(two[0], two[1]), memOf[i][(size_t)l] = vi::CarWriter::need(two, 2);
        }
      }
    });
  for (auto& t : th) t.join();
  sig.resize(kN);
  if (argc > 2) { std::ofstream f(D + "firmas.txt"); for (uint64_t v : sig) f << v << "\n"; }
  std::sort(sig.begin(), sig.end());
  const size_t distinct = (size_t)(std::unique(sig.begin(), sig.end()) - sig.begin());
  // Fichas del catalogo, siempre en memoria: van detras de los materiales
  std::vector<uint8_t> extra((uint8_t*)&x, (uint8_t*)(&x + 1));
  while (extra.size() % 4) extra.push_back(0);
  struct Card { uint8_t kind, spare; uint16_t name; float dims[7]; int16_t seat[3]; uint16_t flags; };   // como game/vehicles/model.h
  static_assert(sizeof(Card) == 40);
  std::string names(1, '\0');
  std::vector<Card> card;
  for (size_t i = 0; i < kN; ++i) {
    Card c{};
    c.kind = (uint8_t)E[i].kind, c.name = (uint16_t)names.size(), memcpy(c.dims, &dims[i], 28), names += E[i].name, names += '\0';
    c.spare = 0;
    c.seat[0] = (int16_t)lroundf(seats[i].x * 1000), c.seat[1] = (int16_t)lroundf(seats[i].y * 1000), c.seat[2] = (int16_t)lroundf(seats[i].z * 1000);
    c.flags = (uint16_t)((E[i].t.open ? 1 : 0) | (E[i].p.opaque ? 2 : 0) | (E[i].own == 2 ? 4 : 0));
    card.push_back(c);
  }
  if (names.size() > 65535) die("los nombres no caben");
  extra.insert(extra.end(), (uint8_t*)card.data(), (uint8_t*)(card.data() + card.size()));
  extra.insert(extra.end(), (uint8_t*)doorCard.data(), (uint8_t*)(doorCard.data() + doorCard.size())), extra.insert(extra.end(), names.begin(), names.end());
  for (auto& m : mesh) m.link();
  PackSource ps;
  ps.mesh = &mesh, ps.sets = &sets, ps.tex = &bk->tex, ps.texels = &bk->texels, ps.pal = &bk->pal, ps.sky = &bk->sky, ps.extra = &extra;
  const std::vector<uint8_t> o = writePack(ps);
  Assets a;
  if (const char* e = a.open(o.data(), o.size())) die(e);
  size_t mr;
  const auto cb = vi::CarWriter::file(pieceOf, memOf), rb = pieces(rooms, mr);
  const vi::CarFileHeader& ch = *(const vi::CarFileHeader*)cb.data();
  {  // se abre todo otra vez, como hara la consola
    vi::CarCodec dec;
    const auto* en = (const vi::CarEntry*)(cb.data() + sizeof ch);
    if (!dec.begin((const uint8_t(*)[256])(en + ch.n))) die("tablas de coches.bin");
    std::vector<uint8_t> tmp(std::max({ch.most[0], ch.most[1], ch.most[2]}) + 16);
    for (uint32_t i = 0; i < ch.n; ++i) for (uint32_t l = 0, at = en[i].ofs; l < 3; at += en[i].size[l++]) if (!dec.decode(cb.data() + at + 2, en[i].size[l] - 2u, tmp.data(), en[i].mem[l] * 8u, (uint32_t)bk->tex.size(), (uint32_t)bk->pal.size())) printf("modelo %u, pieza %u\n", i, l), die("coches.bin no se puede leer");
  }
  save(D + "comun.gp4", o.data(), o.size()), save(D + "coches.bin", cb.data(), cb.size()), save(D + "interiores.bin", rb.data(), rb.size());
  printf("comun.gp4: %zu KB, %zu paletas, %zu KB de texturas, %zu objetos\ncoches.bin: %zu KB, %zu modelos (%zu formas distintas), piezas de hasta %u / %u / %u bytes en memoria y %u / %u / %u en disco; %zu / %zu / %zu triangulos de media\ninteriores.bin: %zu KB, %zu salas, la mayor %zu KB\n", o.size() / 1024, bk->pal.size(), bk->texels.size() / 1024, sets.size(), cb.size() / 1024, E.size(), distinct, ch.most[0], ch.most[1], ch.most[2], ch.packed[0], ch.packed[1], ch.packed[2], ct[0] / E.size(), ct[1] / E.size(), ct[2] / E.size(),
         rb.size() / 1024, rooms.size(), mr / 1024);
  if (argc > 2) {
    const int N = 1400;
    std::vector<uint8_t> im((size_t)(N * N * 3), 20);
    int px = 0, py = 0, rh = 0;
    for (int t = 0; t < T_COUNT; ++t) {
      const Texture& q = tx[t];
      if (px + q.w > N) px = 0, py += rh, rh = 0;
      for (int y = 0; y < q.h; ++y) for (int X = 0; X < q.w; ++X) if (py + y < N) { const uint16_t c = q.level[0][(size_t)(y * q.w + X)]; uint8_t* d = &im[(size_t)(((py + y) * N + px + X) * 3)]; d[0] = (uint8_t)((c >> 11) << 3), d[1] = (uint8_t)((c >> 5 & 63) << 2), d[2] = (uint8_t)((c & 31) << 3); }
      px += q.w, rh = std::max(rh, q.h);
    }
    FILE* f = fopen(argv[2], "wb");
    fprintf(f, "P6 %d %d 255\n", N, N), fwrite(im.data(), 1, im.size(), f), fclose(f);
  }
  return distinct == kN ? 0 : 1;
}
