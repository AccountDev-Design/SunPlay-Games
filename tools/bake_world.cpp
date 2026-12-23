// Convierte el plano del mundo (tools/world/gen_world.py) en los archivos que lee la placa:
//   bake_world plano.bin DIR_SALIDA
// Crea DIR/comun.gp4 (modelos compartidos), DIR/mundo.gp4 (indice, sectores, horizonte e
// interiores) y DIR/informe.txt con la auditoria.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "gp4/city.h"
#include "gp4/gfx.h"
#include "gp4/models.h"
#include "gp4/world_format.h"
#include "crime_models.h"
#include "pack_writer.h"
using namespace gp4;

static std::string g_report;
static void say(const char* f, ...) __attribute__((format(printf, 1, 2)));
static void say(const char* f, ...) {
  char b[400];
  va_list a;
  va_start(a, f);
  vsnprintf(b, sizeof b, f, a);
  va_end(a);
  g_report += b;
  g_report += '\n';
  puts(b);
  fflush(stdout);
}
[[noreturn]] static void die(const char* m) {
  fprintf(stderr, "bake_world: %s\n", m);
  exit(1);
}
template <class F>
static void parallel(int n, F f) {
  std::atomic<int> next{0};
  std::vector<std::thread> t;
  const int k = std::max(1u, std::thread::hardware_concurrency());
  for (int i = 0; i < k; ++i)
    t.emplace_back([&, i] {
      for (int j; (j = next++) < n;) f(j, i);
    });
  for (auto& x : t) x.join();
}

// ---- Lectura del plano -----------------------------------------------------------------
struct Reader {
  std::vector<uint8_t> d;
  size_t p = 0;
  explicit Reader(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) die("no se puede abrir el plano");
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    rewind(f);
    if (fread(d.data(), 1, d.size(), f) != d.size()) die("plano incompleto");
    fclose(f);
  }
  void get(void* o, size_t n) {
    if (p + n > d.size()) die("plano incompleto");
    memcpy(o, &d[p], n);
    p += n;
  }
  int32_t i() {
    int32_t v;
    get(&v, 4);
    return v;
  }
  float f() {
    float v;
    get(&v, 4);
    return v;
  }
  std::string s() {
    std::string v((size_t)i(), 0);
    get(v.data(), v.size());
    return v;
  }
};
struct GTri {
  uint8_t mat, solid;
  V3 p[3], n[3];
  V2 uv[3];
};
struct Bld {
  CitySpec s;
  float x, y, z, ux, uz;
  int sector, id;  // id: posicion en el plano
  std::vector<CityBox> boxes;
  PhotoFrame pf;
  BakedMesh m[3];
  std::vector<Image> photo;
  Image thumb;
  uint64_t sig = 0;
  size_t tris[3] = {};
  float top = 0;
};
struct World {
  std::vector<WNode> node;
  std::vector<int> nodeArms;
  std::vector<WEdge> edge;
  std::vector<WPt> pt;
  std::vector<Bld> bld;
  struct P {
    int kind;
    float x, y, z, yaw, scale;
  };
  std::vector<P> prop;
  std::vector<WParked> parked;
  struct Poi {
    std::string name, type;
    int b;
  };
  std::vector<Poi> poi;
  struct Place {
    std::string name;
    float x, y, z;
  };
  std::vector<Place> place;
  std::vector<uint8_t> zone;
  int gw, gh;
  float gx, gz, gs;
  std::vector<float> coarse;
  std::vector<GTri> tri[kSectors];
  std::vector<std::array<float, 6>> seg[kSectors];
  std::string str = std::string(1, '\0');
  std::map<std::string, uint32_t> strOf;
  uint32_t text(const std::string& s) {
    auto it = strOf.find(s);
    if (it != strOf.end()) return it->second;
    const uint32_t o = (uint32_t)str.size();
    str += s;
    str += '\0';
    return strOf[s] = o;
  }
  static int sectorOf(float x, float z) {
    return std::clamp((int)(z / 100), 0, 9) * kSectorsX + std::clamp((int)(x / 100), 0, 19);
  }
  // Altura del suelo visible: rejilla fina de triangulos.
  std::vector<std::vector<const GTri*>> cell;
  void index() {
    cell.assign(400 * 200, {});
    for (auto& s : tri)
      for (auto& t : s) {
        if (!t.solid || t.mat == GM_WATER) continue;
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for (auto& p : t.p) x0 = fminf(x0, p.x), x1 = fmaxf(x1, p.x), z0 = fminf(z0, p.z), z1 = fmaxf(z1, p.z);
        for (int j = std::max(0, (int)(z0 / 5)); j <= std::min(199, (int)(z1 / 5)); ++j)
          for (int i = std::max(0, (int)(x0 / 5)); i <= std::min(399, (int)(x1 / 5)); ++i) cell[(size_t)j * 400 + i].push_back(&t);
      }
  }
  float ground(float x, float z, float below, float def) const {
    const int i = (int)(x / 5), j = (int)(z / 5);
    if (x < 0 || z < 0 || i >= 400 || j >= 200) return def;
    float best = -1e9f;
    for (const GTri* t : cell[(size_t)j * 400 + i]) {
      const V3 a = t->p[0], b = t->p[1], c = t->p[2];
      const float d = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
      if (fabsf(d) < 1e-6f) continue;
      const float u = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / d, v = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / d;
      if (u < -.001f || v < -.001f || u + v > 1.001f) continue;
      const float y = a.y + (b.y - a.y) * u + (c.y - a.y) * v;
      if (y <= below && y > best) best = y;
    }
    return best > -1e8f ? best : def;
  }
};
static void load(World& w, const char* path) {
  Reader r(path);
  char m[4];
  r.get(m, 4);
  if (memcmp(m, "GWB1", 4)) die("el archivo no es un plano GWB1");
  w.node.resize((size_t)r.i());
  for (auto& n : w.node) {
    n.x = r.f(), n.y = r.f(), n.z = r.f(), n.r = r.f();
    n.type = (uint8_t)r.i();
    r.i();
  }
  w.edge.resize((size_t)r.i());
  for (auto& e : w.edge) {
    e.a = (uint16_t)r.i(), e.b = (uint16_t)r.i(), e.cls = (uint8_t)r.i(), e.oneway = (uint8_t)r.i();
    e.hw = r.f(), e.sw = r.f(), e.trimA = r.f(), e.trimB = r.f(), e.spA = r.f(), e.spB = r.f(), e.speed = r.f();
    e.special = (uint8_t)r.i(), e.lanes = (uint8_t)r.i(), e.zone = (uint8_t)r.i();
    e.name = w.text(r.s());
    e.npt = (uint16_t)r.i();
    e.firstPt = (uint32_t)w.pt.size();
    for (int i = 0; i < e.npt; ++i) {
      WPt p;
      p.x = r.f(), p.y = r.f(), p.z = r.f(), p.s = r.f();
      w.pt.push_back(p);
    }
    e.len = w.pt.back().s;
  }
  w.bld.resize((size_t)r.i());
  for (auto& b : w.bld) {
    b.s.kind = (CityKind)r.i(), b.s.bays = r.i(), b.s.depth = r.i(), b.s.floors = r.i(), b.s.zone = r.i(), b.s.seed = (uint32_t)r.i(), b.s.shop = r.i();
    b.x = r.f(), b.y = r.f(), b.z = r.f(), b.ux = r.f(), b.uz = r.f(), b.s.plinth = r.f();
    b.sector = World::sectorOf(b.x, b.z);
    b.id = (int)(&b - w.bld.data());
  }
  w.prop.resize((size_t)r.i());
  for (auto& p : w.prop) p.kind = r.i(), p.x = r.f(), p.y = r.f(), p.z = r.f(), p.yaw = r.f(), p.scale = r.f();
  w.parked.resize((size_t)r.i());
  for (auto& p : w.parked) p.kind = r.i(), p.x = r.f(), p.y = r.f(), p.z = r.f(), p.yaw = r.f();
  w.poi.resize((size_t)r.i());
  for (auto& p : w.poi) p.name = r.s(), p.type = r.s(), p.b = r.i();
  w.place.resize((size_t)r.i());
  for (auto& p : w.place) p.name = r.s(), p.x = r.f(), p.y = r.f(), p.z = r.f();
  w.zone.resize(200 * 100);
  r.get(w.zone.data(), w.zone.size());
  w.gh = r.i(), w.gw = r.i();
  w.gx = r.f(), w.gz = r.f(), w.gs = r.f();
  w.coarse.resize((size_t)w.gw * w.gh);
  r.get(w.coarse.data(), w.coarse.size() * 4);
  for (int s = 0; s < kSectors; ++s) {
    const size_t n = (size_t)r.i();
    std::vector<uint8_t> a(n), b(n);
    r.get(a.data(), n), r.get(b.data(), n);
    std::vector<float> p(n * 9), q(n * 9), uv(n * 6);
    r.get(p.data(), n * 36), r.get(q.data(), n * 36), r.get(uv.data(), n * 24);
    w.tri[s].resize(n);
    for (size_t i = 0; i < n; ++i) {
      GTri& t = w.tri[s][i];
      t.mat = a[i], t.solid = b[i];
      for (int k = 0; k < 3; ++k) {
        t.p[k] = {p[i * 9 + k * 3], p[i * 9 + k * 3 + 1], p[i * 9 + k * 3 + 2]};
        t.n[k] = {q[i * 9 + k * 3], q[i * 9 + k * 3 + 1], q[i * 9 + k * 3 + 2]};
        t.uv[k] = {uv[i * 6 + k * 2], uv[i * 6 + k * 2 + 1]};
      }
    }
    w.seg[s].resize((size_t)r.i());
    for (auto& g : w.seg[s]) r.get(g.data(), 24);
  }
  if (r.p != r.d.size()) die("sobran datos en el plano");
}

// ---- Materiales del suelo -----------------------------------------------------------------
static Mat groundMat(int m) {
  static const struct {
    Tex t;
    uint16_t c;
    bool wet;
  } K[GM_COUNT] = {{T_ROAD, 0xFFFF, true}, {T_ROAD2, 0xFFFF, true}, {T_ROADR, 0xFFFF, true}, {T_RING, 0xFFFF, true}, {T_CROSS, 0xFFFF, true}, {T_ASPHALT, rgb(255, 255, 250), true},
                   {T_SIDEWALK, 0xFFFF, true}, {T_GRASS, 0xFFFF, false}, {T_DIRT, 0xFFFF, false}, {T_ROCK, 0xFFFF, false}, {T_SAND, 0xFFFF, false}, {T_PAVING, 0xFFFF, true},
                   {T_CONCRETE, rgb(236, 230, 222), true}, {T_PARKING, 0xFFFF, true}, {T_WATER, 0xFFFF, false}, {T_CONCRETE, 0xFFFF, false}, {T_ROCK, rgb(230, 226, 220), false},
                   {T_CONCRETE, rgb(214, 206, 196), false}, {T_CONCRETE, rgb(236, 232, 224), false}, {T_TUNNEL, 0xFFFF, false}, {T_NONE, rgb(255, 236, 190), false},
                   {T_FIELD, 0xFFFF, false}, {T_WOOD, 0xFFFF, false}, {T_COURT, 0xFFFF, true}, {T_PATH, 0xFFFF, false}, {T_CONCRETE, 0xFFFF, false}, {T_FOREST, 0xFFFF, false}};
  Mat q;
  q.tex = K[m].t;
  q.color = K[m].c;
  q.wet = K[m].wet;
  q.scroll = m == GM_WATER;
  q.unlit = m == GM_TUNNELLIGHT;
  return q;
}

// ---- Fotografia de fachadas ---------------------------------------------------------------
struct Studio {  // dos motores por hilo: uno de dia y otro que solo ve luces nocturnas
  static constexpr int W = 480, H = 320;
  struct Cam {
    Gfx g;
    std::vector<uint16_t> color = std::vector<uint16_t>(W * H), lut;
    std::vector<uint32_t> work = std::vector<uint32_t>(Gfx::workSize(H) / 2), scratch = std::vector<uint32_t>(Gfx::kScratch / 2), tables = std::vector<uint32_t>(Gfx::tablesSize() / 4 + 1);
    std::vector<STri> tris = std::vector<STri>(60000);
    void init(const Baker& bk, const Environment& e) {
      lut.resize(bk.pal.size() * kColors * kLevels);
      GfxBuffers b;
      b.color = color.data();
      b.work = (uint16_t*)work.data();
      b.lut = lut.data();
      b.tris = tris.data();
      b.maxTris = (int)tris.size();
      b.scratch = (uint8_t*)scratch.data();
      b.tables = tables.data();
      if (!g.begin(W, H, bk.bank(), b)) die("no se pudo iniciar el motor");
      g.setEnvironment(e);
    }
  } day, mask;
  void init(const Baker& bk) {
    Environment e;
    e.sun = {0, 0, 0};
    e.sunDir = {0, -1, 0};
    e.ambient = {1.26f, 1.26f, 1.26f};
    e.fog = e.zenith = e.cloud = {1, 0, 1};
    e.fogMax = 0;
    day.init(bk, e);
    e.ambient = {0, 0, 0};
    e.night = 1;
    mask.init(bk, e);
  }
  static int glowGroup(uint16_t c) {  // color de la mascara -> grupo de luz (ver lightPalette)
    const float r = (c >> 11) * 255 / 31.f, g = (c >> 5 & 63) * 255 / 63.f, b = (c & 31) * 255 / 31.f;
    if (r + g + b < 160) return 0;
    const float q = b / (r + 1);
    return q > 1.1f ? 4 : q > .62f ? 2 : q > .44f ? 1 : 3;
  }
  // Vista casi ortografica de un lado. Con `whole` incluye el fondo transparente (arboles).
  Image shoot(const Mesh& m, int f, const PhotoFrame& p, int tw, int th) {
    static const V3 N[4] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}};
    const float w = f & 1 ? p.z1 - p.z0 : p.x1 - p.x0, h = p.y1, D = 500;
    const V3 c{(p.x0 + p.x1) / 2, h / 2, (p.z0 + p.z1) / 2};
    const float dep = f == 0 ? p.z1 - c.z : f == 1 ? p.x1 - c.x : f == 2 ? c.z - p.z0 : c.x - p.x0, ppm = fminf((W - 4) / w, (H - 4) / h);
    Camera cam;
    cam.at = c + N[f] * dep;
    cam.eye = cam.at + N[f] * D;
    cam.fovY = 2 * atanf(H / 2 / ppm / D) * 180 / PI;
    cam.zNear = D - 40;
    cam.zFar = D + 200;
    for (Cam* k : {&day, &mask}) {
      k->g.beginFrame(cam);
      k->g.draw(m, M4{});
      k->g.renderSingle();
    }
    Image im;
    im.w = tw, im.h = th;
    im.px.resize((size_t)tw * th);
    im.hole.resize(im.px.size());
    im.glow.resize(im.px.size());
    for (int y = 0; y < th; ++y)
      for (int x = 0; x < tw; ++x) {
        const float x0 = W / 2.f + (-w / 2 + w * x / tw) * ppm, x1 = x0 + w / tw * ppm, y0 = H / 2.f + (-h / 2 + h * y / th) * ppm, y1 = y0 + h / th * ppm;
        float r = 0, g = 0, b = 0;
        int n = 0, miss = 0, gl[5] = {};
        for (int j = 0; j < 4; ++j)
          for (int i = 0; i < 4; ++i) {
            const int px = (int)mix(x0, x1, (i + .5f) / 4), py = (int)mix(y0, y1, (j + .5f) / 4);
            uint16_t c5 = 0xF81F;
            if (px >= 0 && py >= 0 && px < W && py < H) c5 = day.color[(size_t)py * W + px];
            if (c5 == 0xF81F) {
              ++miss;
              continue;
            }
            r += (c5 >> 11) * 255 / 31.f;
            g += (c5 >> 5 & 63) * 255 / 63.f;
            b += (c5 & 31) * 255 / 31.f;
            const uint16_t m5 = mask.color[(size_t)py * W + px];
            if (m5 != 0xF81F) ++gl[glowGroup(m5)];
            ++n;
          }
        const size_t q = (size_t)y * tw + x;
        im.hole[q] = miss > 8;
        if (n) im.px[q] = rgb((int)(r / n), (int)(g / n), (int)(b / n));
        int best = 0;
        for (int i = 1; i < 5; ++i)
          if (gl[i] > gl[best] || (best == 0 && gl[i] * 2 > n)) best = i;
        im.glow[q] = (uint8_t)(gl[best] * 2 > n ? best : 0);
      }
    return im;
  }
};
static Image shrink(const Image& s, int w, int h) {
  Image o;
  o.w = w, o.h = h;
  o.px.resize((size_t)w * h);
  o.hole.resize(o.px.size());
  o.glow.resize(o.px.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      float r = 0, g = 0, b = 0;
      int n = 0, gl[5] = {}, t = 0;
      for (int j = y * s.h / h; j < std::max((y + 1) * s.h / h, y * s.h / h + 1); ++j)
        for (int i = x * s.w / w; i < std::max((x + 1) * s.w / w, x * s.w / w + 1); ++i, ++t) {
          const size_t k = (size_t)j * s.w + i;
          if (s.hole[k]) continue;
          r += (s.px[k] >> 11) * 255 / 31.f, g += (s.px[k] >> 5 & 63) * 255 / 63.f, b += (s.px[k] & 31) * 255 / 31.f;
          ++gl[s.glow[k]];
          ++n;
        }
      const size_t q = (size_t)y * w + x;
      if (n) o.px[q] = rgb((int)(r / n), (int)(g / n), (int)(b / n));
      int best = 1;
      for (int i = 2; i < 5; ++i)
        if (gl[i] > gl[best]) best = i;
      o.glow[q] = (uint8_t)(gl[best] * 3 >= n && n ? best : 0);
    }
  return o;
}

// ---- Recursos comunes -----------------------------------------------------------------------
struct Common {
  std::unique_ptr<Baker> bk;
  std::vector<BakedMesh> mesh;
  std::vector<PackSet> sets;
  PackSet& add(const std::string& name, const std::vector<Model>& lods, float d1, float d2, bool ao = true) {
    PackSet s{};
    snprintf(s.name, sizeof s.name, "%s", name.c_str());
    s.levels = (uint8_t)lods.size();
    s.d1 = d1, s.d2 = d2;
    for (size_t i = 0; i < lods.size(); ++i) {
      mesh.emplace_back();
      bk->bake(lods[i], mesh.back(), ao);
      s.mesh[i] = (uint16_t)(mesh.size() - 1);
    }
    sets.push_back(s);
    return sets.back();
  }
};
template <class F>
static std::vector<Model> lods(int n, F f) {
  std::vector<Model> v;
  for (int i = 0; i < n; ++i) v.push_back(f(i));
  return v;
}
static const char* const kCarName[(int)CarKind::Count] = {"sedan", "hatch", "suv", "pickup", "taxi", "sport", "police", "van", "ambulance", "bus", "truck", "moto"};
static void buildCommon(Common& c) {
  const uint16_t paint[8] = {rgb(206, 38, 44), rgb(238, 238, 236), rgb(40, 120, 168), rgb(56, 84, 72), rgb(44, 46, 54), rgb(150, 156, 164), rgb(226, 122, 48), rgb(28, 62, 120)};
  const uint16_t busP[4] = {rgb(44, 132, 150), rgb(226, 122, 48), rgb(56, 84, 72), rgb(238, 238, 236)};
  for (int k = 0; k < (int)CarKind::Count; ++k) {
    const CarKind ck = (CarKind)k;
    const bool white = ck == CarKind::Police || ck == CarKind::Ambulance, one = white || ck == CarKind::Taxi;
    const uint16_t base = ck == CarKind::Taxi ? rgb(244, 190, 36) : white ? paint[1] : ck == CarKind::Bus ? busP[0] : paint[0];
    const float big = ck == CarKind::Bus || ck == CarKind::Truck ? 1.7f : 1.f;
    PackSet& s = c.add(kCarName[k], lods(3, [&](int l) { return buildCar({ck, base}, l); }), 13 * big, 34 * big);
    Mat m;
    m.tex = T_PAINT;
    m.matcap = true;
    s.npaint = one ? 1 : ck == CarKind::Bus ? 4 : 8;
    for (int i = 0; i < s.npaint; ++i) {
      m.color = one ? base : ck == CarKind::Bus ? busP[i] : paint[i];
      s.paint[i] = c.bk->palette(m);
    }
    const CarDims d = carDims(ck);
    c.add(std::string("sh_") + kCarName[k], {buildShadow(d.width * .5f, d.length * .5f, .62f)}, 0, 0, false);
  }
  c.add("wheel", lods(3, [](int l) { return buildWheel(l); }), 11, 28);
  // Personas: el juego cambia ademas ropa, pelo y piel con paletas (Recolor).
  for (int i = 0; i < 12; ++i) {
    HumanSpec s = randomHuman((uint32_t)i * 13);
    if (i == 0)
      s = {rgb(196, 144, 106), rgb(36, 28, 24), rgb(66, 142, 140), rgb(62, 72, 104), rgb(232, 232, 230), 1.04f, 2, false, false};
    else  // complexion, peinado, manga y gorra repartidos sin repetir combinacion
      s.build = .86f + .034f * i, s.hairStyle = (uint8_t)(i % 3), s.longSleeve = i / 3 % 2, s.cap = i % 5 == 4;
    PackSet& p = c.add("human" + std::to_string(i), lods(3, [&](int l) { return buildHuman(s, l); }), 9, 24);
    auto pal = [&](int16_t t, uint16_t col) {
      Mat m;
      m.tex = t;
      m.color = col;
      return (uint16_t)c.bk->palette(m);
    };
    p.npaint = 5;  // paletas que el juego puede cambiar: camisa, pantalon, pelo, piel y cara
    p.paint[0] = pal(T_CLOTH, s.top), p.paint[1] = pal(T_CLOTH, s.bottom), p.paint[2] = pal(T_CLOTH, s.hair), p.paint[3] = pal(T_NONE, s.skin), p.paint[4] = pal(T_FACE, s.skin);
  }
  // Paletas de ropa: "cloth" guarda en paint[] los colores disponibles.
  static const uint16_t CL[24] = {rgb(224, 226, 230), rgb(44, 62, 92),  rgb(182, 60, 58),  rgb(62, 118, 112), rgb(226, 178, 82),  rgb(54, 56, 62),    rgb(214, 132, 142), rgb(118, 142, 176),
                                  rgb(108, 124, 74),  rgb(242, 150, 90), rgb(250, 226, 200), rgb(128, 84, 140), rgb(62, 82, 120),   rgb(42, 48, 66),    rgb(170, 150, 118), rgb(52, 52, 56),
                                  rgb(118, 122, 128), rgb(92, 74, 58),  rgb(36, 28, 24),   rgb(72, 48, 32),   rgb(116, 80, 48),   rgb(186, 150, 92),  rgb(120, 116, 112), rgb(120, 52, 30)};
  static const uint16_t SK[6] = {rgb(242, 204, 176), rgb(224, 176, 140), rgb(196, 144, 106), rgb(150, 102, 72), rgb(104, 70, 52), rgb(84, 56, 44)};
  auto palSet = [&](const char* n, const uint16_t* col, int cnt, int16_t t) {
    Builder b;
    b.mat.color = 0xFFFF;
    b.tri({0, 0, 0}, {.1f, 0, 0}, {0, .1f, 0});
    PackSet& s = c.add(n, {b.finish()}, 0, 0, false);
    s.npaint = (uint8_t)cnt;
    for (int i = 0; i < cnt; ++i) {
      Mat m;
      m.tex = t;
      m.color = col[i];
      s.paint[i] = c.bk->palette(m);
    }
  };
  palSet("cloth0", CL, 8, T_CLOTH), palSet("cloth1", CL + 8, 8, T_CLOTH), palSet("cloth2", CL + 16, 8, T_CLOTH);
  palSet("skin", SK, 6, T_NONE), palSet("face", SK, 6, T_FACE);
  c.add("sh_human", {buildShadow(.34f, .30f, .5f)}, 0, 0, false);
  c.add("sh_tree", {buildShadow(1.9f, 1.9f, .36f)}, 0, 0, false);
  c.add("lightpool", {buildLightPool()}, 0, 0, false);
  for (int k = 0; k < (int)PropKind::Count; ++k) {
    const PropKind p = (PropKind)k;
    const bool tree = p == PropKind::Palm0 || p == PropKind::Palm1 || p == PropKind::Tree || p == PropKind::Tree2 || p == PropKind::Pine,
               huge = p == PropKind::Crane || p == PropKind::Lighthouse || p == PropKind::Chimney || p == PropKind::Tank;
    c.add(kPropName[k], lods(3, [&](int l) { return buildProp(p, l); }), huge ? 60 : tree ? 16 : 12, huge ? 140 : tree ? 32 : 26);
  }
  // Contenedores de otros colores
  PackSet* cont = nullptr;
  for (auto& s : c.sets)
    if (!strcmp(s.name, "container")) cont = &s;
  const uint16_t CC[4] = {rgb(214, 96, 70), rgb(74, 122, 160), rgb(90, 140, 96), rgb(222, 180, 90)};
  for (int i = 0; i < 4; ++i) {
    Mat m;
    m.tex = T_METAL;
    m.color = CC[i];
    cont->paint[i] = c.bk->palette(m);
  }
  cont->npaint = 4;
  // Colores de luces: apagado/encendido de semaforos, frenos, faros y sirenas.
  const uint16_t LC[8] = {rgb(255, 40, 32), rgb(64, 20, 18), rgb(255, 176, 30), rgb(70, 50, 14), rgb(50, 240, 110), rgb(16, 56, 32), rgb(196, 26, 28), rgb(255, 90, 80)};
  PackSet& li = c.add("lights", {buildShadow(.1f, .1f, 0)}, 0, 0, false);
  li.npaint = 8;
  for (int i = 0; i < 8; ++i) {
    Mat m;
    m.unlit = true;
    m.color = LC[i];
    li.paint[i] = c.bk->palette(m);
  }
}

// Halos y siluetas de arboles para los lotes de sprites.
static void buildSprites(Common& c, Studio& st) {
  auto quadSet = [&](const char* name, int16_t tex, bool add) {
    Builder b;
    b.mat.tex = tex;
    if (add) b.mat.em = EM_ADD;
    b.quad({-1, 0, 0}, {1, 0, 0}, {1, 1, 0}, {-1, 1, 0}, {1, 1}, {1, 1}, {1, 0}, {1, 0});
    c.add(name, {b.finish()}, 0, 0, false);
  };
  // Atlas 256x64: ocho siluetas de 32x64.
  const PropKind K[8] = {PropKind::Palm0, PropKind::Palm1, PropKind::Tree, PropKind::Tree2, PropKind::Pine, PropKind::Bush, PropKind::Hedge, PropKind::Umbrella};
  std::vector<uint16_t> px(256 * 64);
  std::vector<uint8_t> hole(256 * 64, 1);
  for (int k = 0; k < 8; ++k) {
    const Model m = buildProp(K[k], 0);
    BakedMesh b;
    c.bk->bake(m, b, true);
    const PhotoFrame f = photoFrame(m);
    const Image im = st.shoot(b.mesh, 0, f, 32, 64);
    for (int y = 0; y < 64; ++y)
      for (int x = 0; x < 32; ++x) px[(size_t)y * 256 + k * 32 + x] = im.px[(size_t)y * 32 + x], hole[(size_t)y * 256 + k * 32 + x] = im.hole[(size_t)y * 32 + x];
    say("sprite %-9s %4.1f x %4.1f m", kPropName[(int)K[k]], f.x1 - f.x0, f.y1);
  }
  quadSet("sprites", c.bk->addTexture(256, 64, px.data(), hole.data()), false);
  std::vector<uint16_t> h(32 * 32);
  static const struct {
    const char* n;
    float c[3];
  } H[5] = {{"halo0", {255, 214, 150}}, {"halo1", {255, 60, 44}}, {"halo2", {60, 255, 120}}, {"halo3", {70, 110, 255}}, {"halo4", {236, 244, 255}}};
  for (auto& q : H) {
    for (int y = 0; y < 32; ++y)
      for (int x = 0; x < 32; ++x) {
        const float r = sqrtf((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)) / 16, a = r < 1 ? powf(1 - r, 2.2f) : 0;
        h[(size_t)y * 32 + x] = rgb((int)(q.c[0] * a), (int)(q.c[1] * a), (int)(q.c[2] * a));
      }
    quadSet(q.n, c.bk->addTexture(32, 32, h.data(), nullptr), true);
  }
  for (int y = 0; y < 32; ++y)
    for (int x = 0; x < 32; ++x) {
      const float r = sqrtf((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)) / 16, a = r < 1 ? .55f * (1 - r * r) : 0;
      h[(size_t)y * 32 + x] = rgb((int)(200 * a), (int)(200 * a), (int)(204 * a));
    }
  quadSet("smoke", c.bk->addTexture(32, 32, h.data(), nullptr), true);
}

// Sombra suave alrededor del edificio, apoyada en el suelo real.
static void contactShadow(Builder& b, const World& w, const Bld& k) {
  Mat m;
  m.shadow = true;
  b.mat = m;
  float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
  for (auto& q : k.boxes)
    if (q.y0 < .5f) x0 = fminf(x0, q.x0), x1 = fmaxf(x1, q.x1), z0 = fminf(z0, q.z0), z1 = fmaxf(z1, q.z1);
  if (x0 > x1) return;
  const float R = 1.7f, dark = .5f;
  auto P = [&](float x, float z) {
    const float wx = k.x + k.ux * x - k.uz * z, wz = k.z + k.uz * x + k.ux * z;  // z local = hacia la calle
    return V3{x, w.ground(wx, wz, k.y + 1.2f, k.y) - k.y + .03f, z};
  };
  const V2 c[4] = {{x0, z1}, {x1, z1}, {x1, z0}, {x0, z0}}, o[4] = {{x0 - R, z1 + R}, {x1 + R, z1 + R}, {x1 + R, z0 - R}, {x0 - R, z0 - R}};
  for (int f = 0; f < 4; ++f) {
    const V2 a = c[f], e = c[(f + 1) % 4], oa = o[f], oe = o[(f + 1) % 4];
    const int n = std::max(1, (int)ceilf((fabsf(e.u - a.u) + fabsf(e.v - a.v)) / 6));
    for (int i = 0; i < n; ++i) {
      const float t0 = (float)i / n, t1 = (i + 1.f) / n;
      b.quad(P(mix(oa.u, oe.u, t0), mix(oa.v, oe.v, t0)), P(mix(oa.u, oe.u, t1), mix(oa.v, oe.v, t1)), P(mix(a.u, e.u, t1), mix(a.v, e.v, t1)), P(mix(a.u, e.u, t0), mix(a.v, e.v, t0)), {0, 0},
             {0, 0}, {dark, 0}, {dark, 0});
    }
  }
}
static void appendParts(Model& a, const Model& b) {
  for (auto& p : b.parts) a.parts.push_back(p);
}
static uint64_t signature(const Model& m) {  // geometria con precision de 5 cm, sin orden
  uint64_t h = 0;
  for (auto& p : m.parts)
    for (auto& v : p.v) {
      uint64_t q = 1469598103934665603ull;
      for (int k : {(int)lroundf(v.p.x * 20), (int)lroundf(v.p.y * 20), (int)lroundf(v.p.z * 20)}) q = (q ^ (uint32_t)k) * 1099511628211ull;
      h += q ^ q >> 29;
    }
  return h;
}

static std::vector<uint8_t> blob(const void* p, size_t n) { return {(const uint8_t*)p, (const uint8_t*)p + n}; }
template <class T>
static uint32_t append(std::vector<uint8_t>& o, const std::vector<T>& v) {
  while (o.size() % 4) o.push_back(0);
  const uint32_t at = (uint32_t)o.size();
  o.insert(o.end(), (const uint8_t*)v.data(), (const uint8_t*)(v.data() + v.size()));
  return at;
}

int main(int argc, char** argv) {
  if (argc < 3) die("uso: bake_world plano.bin DIR_SALIDA");
  World w;
  load(w, argv[1]);
  w.index();
  const std::string dir = argv[2];
  static Texture tex[T_COUNT];
  buildTextures(tex);
  Common c;
  c.bk.reset(new Baker(tex));
  buildCommon(c);
  for (int m = 0; m < GM_COUNT; ++m) c.bk->palette(groundMat(m));
  say("mundo: %zu cruces, %zu tramos, %zu edificios, %zu objetos, %zu coches aparcados", w.node.size(), w.edge.size(), w.bld.size(), w.prop.size(), w.parked.size());

  // Modelos cercanos en orden (las paletas salen siempre iguales) y despues, en paralelo, lo costoso.
  std::vector<Model> near(w.bld.size());
  std::vector<Interior> inside;
  std::map<std::string, int> insideOf;
  parallel((int)w.bld.size(), [&](int i, int) {
    Bld& b = w.bld[(size_t)i];
    near[(size_t)i] = buildCity(b.s, 0, nullptr, &b.boxes);
  });
  for (auto& m : near)
    for (auto& p : m.parts) c.bk->palette(p.mat);
  for (auto& p : w.poi) {
    if (insideOf.count(p.type)) continue;
    insideOf[p.type] = (int)inside.size();
    inside.push_back(buildInterior(p.type.c_str(), 77 + (uint32_t)inside.size()));
    for (auto& q : inside.back().model.parts) c.bk->palette(q.mat);
  }
  const int threads = std::max(1u, std::thread::hardware_concurrency());
  {
    Studio st;
    st.init(*c.bk);
    buildSprites(c, st);
  }
  addCrimeModels(*c.bk, [&](const std::string& n, const std::vector<Model>& l, float d1, float d2, bool ao) -> PackSet& { return c.add(n, l, d1, d2, ao); });
  c.bk->frozen = true;
  std::vector<std::unique_ptr<Studio>> studio((size_t)threads);
  parallel(threads, [&](int i, int) {
    studio[(size_t)i].reset(new Studio);
    studio[(size_t)i]->init(*c.bk);
  });
  std::mutex mx;
  int done = 0;
  parallel((int)w.bld.size(), [&](int i, int th) {
    Bld& b = w.bld[(size_t)i];
    Model& m0 = near[(size_t)i];
    b.sig = signature(m0);
    b.pf = photoFrame(m0);
    b.top = b.pf.y1;
    BakedMesh shot;
    c.bk->bake(m0, shot, true);
    const float width = b.pf.x1 - b.pf.x0, dep = b.pf.z1 - b.pf.z0;
    const bool small = b.pf.y1 < 9.5f;
    auto px = [&](float m, bool main) {
      const float k = m * (main ? 6.5f : 3.6f);
      return k > 90 ? 128 : k > 40 ? 64 : 32;
    };
    for (int f = 0; f < 4; ++f) {
      const bool main = f == 0;
      b.photo.push_back(studio[(size_t)th]->shoot(shot.mesh, f, b.pf, px(f & 1 ? dep : width, main), px(b.pf.y1, main && !small)));
    }
    b.thumb = shrink(b.photo[0], 16, 16);
    Builder sh;
    contactShadow(sh, w, b);
    const Model ring = sh.finish(20);
    appendParts(m0, ring);
    c.bk->bake(m0, b.m[0], true);
    b.tris[0] = m0.tris();
    if (++done, i % 200 == 0) {
      std::lock_guard<std::mutex> l(mx);
      fprintf(stderr, "  edificio %d\n", i);
    }
  });
  studio.clear();

  // ---- Auditoria de duplicados ----
  {
    std::map<uint64_t, int> n;
    int dup = 0;
    for (auto& b : w.bld) dup += n[b.sig]++ > 0;
    // Parecido visual: distancia media de color entre miniaturas de la fachada principal.
    std::vector<float> best(w.bld.size(), 1e9f);
    parallel((int)w.bld.size(), [&](int i, int) {
      const Bld& a = w.bld[(size_t)i];
      for (size_t j = 0; j < w.bld.size(); ++j) {
        if ((int)j == i) continue;
        const Bld& b = w.bld[j];
        float s = 0;
        for (int k = 0; k < 256; ++k) {
          const int p = a.thumb.px[(size_t)k], q = b.thumb.px[(size_t)k];
          s += (float)(abs((p >> 11) - (q >> 11)) * 2 + abs((p >> 5 & 63) - (q >> 5 & 63)) + abs((p & 31) - (q & 31)) * 2);
        }
        s = s / 256 + 6 * fabsf(a.pf.y1 - b.pf.y1) / fmaxf(a.pf.y1, b.pf.y1) + 6 * fabsf((a.pf.x1 - a.pf.x0) - (b.pf.x1 - b.pf.x0)) / 20;
        best[(size_t)i] = fminf(best[(size_t)i], s);
      }
    });
    std::vector<float> o = best;
    std::sort(o.begin(), o.end());
    int close = 0;
    for (float v : best) close += v < 2.5f;
    say("auditoria: geometrias repetidas %d de %zu; fachadas casi iguales (<2,5) %d; diferencia minima %.1f, mediana %.1f", dup, w.bld.size(), close, o[0], o[o.size() / 2]);
    if (dup) die("hay edificios repetidos");
  }

  // ---- Sectores ----
  std::vector<std::vector<uint8_t>> chunk((size_t)kFirstInterior + inside.size());
  std::vector<uint16_t> npal(chunk.size());
  std::vector<std::vector<int>> inSector(kSectors);
  std::stable_sort(w.bld.begin(), w.bld.end(), [](const Bld& a, const Bld& b) { return a.sector < b.sector; });
  for (size_t i = 0; i < w.bld.size(); ++i) inSector[(size_t)w.bld[i].sector].push_back((int)i);
  std::atomic<size_t> triGround{0}, triBld[3]{};
  parallel(kSectors, [&](int s, int) {
    const float X0 = (s % kSectorsX) * 100.f, Z0 = (s / kSectorsX) * 100.f;
    std::vector<BakedMesh> mesh, near0;  // near0: edificios al maximo detalle, en un bloque aparte
    std::vector<PackSet> sets, sets0;
    LocalTextures lt;
    float ylo = 1e9f, yhi = -1e9f;
    for (auto& t : w.tri[s])
      for (auto& p : t.p) ylo = fminf(ylo, p.y), yhi = fmaxf(yhi, p.y);
    if (ylo > yhi) ylo = yhi = 0;
    const float base = floorf((ylo + yhi) / 2);
    for (int q = 0; q < 4; ++q) {  // cuatro cuadrantes de 50 m
      Model m;
      std::map<int, size_t> of;
      std::vector<std::map<std::array<int, 8>, int>> weld;
      for (auto& t : w.tri[s]) {
        const float cx = (t.p[0].x + t.p[1].x + t.p[2].x) / 3 - X0, cz = (t.p[0].z + t.p[1].z + t.p[2].z) / 3 - Z0;
        if ((cx >= 50) + 2 * (cz >= 50) != q) continue;
        auto it = of.find(t.mat);
        if (it == of.end()) {
          it = of.insert({t.mat, m.parts.size()}).first;
          m.parts.emplace_back();
          m.parts.back().mat = groundMat(t.mat);
          weld.emplace_back();
        }
        Part& p = m.parts[it->second];
        // Las UV de mundo crecen con la distancia: se acercan al origen por triangulo.
        const float u0 = floorf(t.uv[0].u), v0 = floorf(t.uv[0].v);
        (void)u0, (void)v0;
        for (int k = 0; k < 3; ++k) {
          Vtx v{{t.p[k].x - X0 - 50, t.p[k].y - base, t.p[k].z - Z0 - 50}, t.n[k], t.uv[k]};
          std::array<int, 8> key = {(int)lroundf(v.p.x * 256), (int)lroundf(v.p.y * 256), (int)lroundf(v.p.z * 256), (int)lroundf(v.n.x * 60), (int)lroundf(v.n.y * 60), (int)lroundf(v.n.z * 60),
                                    (int)lroundf(v.uv.u * 512), (int)lroundf(v.uv.v * 512)};
          auto ins = weld[it->second].insert({key, (int)p.v.size()});
          if (ins.second) p.v.push_back(v);
          p.idx.push_back((uint16_t)ins.first->second);
        }
        ++triGround;
      }
      for (auto& p : m.parts) p.bound = computeBound(p.v);
      std::vector<Vtx> all;
      for (auto& p : m.parts) all.insert(all.end(), p.v.begin(), p.v.end());
      if (!all.empty()) m.bound = computeBound(all);
      mesh.emplace_back();
      c.bk->bake(m, mesh.back(), false, 1 / 256.f);
      PackSet ps{};
      snprintf(ps.name, sizeof ps.name, "suelo%d", q);
      ps.levels = 1;
      ps.mesh[0] = (uint16_t)(mesh.size() - 1);
      sets.push_back(ps);
    }
    std::vector<CBox> boxes;
    for (int bi : inSector[(size_t)s]) {
      Bld& b = w.bld[(size_t)bi];
      int pal;
      const int first = lt.add(b.photo, &pal);
      PhotoFrame pf = b.pf;
      for (int f = 0; f < 4; ++f) pf.tex[f] = (int16_t)(kLocalTex + first + f);
      pf.pal = (int32_t)(kLocalPal + (uint32_t)pal);
      PackSet ps{};
      snprintf(ps.name, sizeof ps.name, "e%d", bi);
      const float size = fmaxf(b.pf.y1, b.pf.x1 - b.pf.x0);
      ps.d1 = 24 + size * .35f;
      ps.d2 = 70 + size * .8f;
      for (int l = 0; l < 3; ++l) {
        if (l) {
          Model m = buildCity(b.s, l, &pf);
          if (l == 1) {
            Builder sh;
            contactShadow(sh, w, b);
            appendParts(m, sh.finish(20));
          }
          c.bk->bake(m, b.m[l], false);
          b.tris[l] = m.tris();
        }
        triBld[l] += b.tris[l];
        auto& to = l ? mesh : near0;
        to.push_back(std::move(b.m[l]));
        to.back().link();
        if (l) ps.mesh[l - 1] = (uint16_t)(to.size() - 1);
      }
      ps.levels = 2;
      sets.push_back(ps);
      ps.levels = 1;
      ps.mesh[0] = (uint16_t)(near0.size() - 1);
      sets0.push_back(ps);
      for (auto& q : b.boxes)
        if (q.y0 < 2.2f) {
          const float lx = (q.x0 + q.x1) / 2, lz = (q.z0 + q.z1) / 2;
          boxes.push_back({b.x + b.ux * lx - b.uz * lz, b.z + b.uz * lx + b.ux * lz, b.ux, b.uz, (q.x1 - q.x0) / 2, (q.z1 - q.z0) / 2, b.y + q.y0 - (q.y0 < .1f ? b.s.plinth : 0), b.y + q.y1});
        }
    }
    // Colisiones
    std::vector<CTri> ct;
    std::vector<std::vector<uint16_t>> cell(kCells * kCells);
    for (int s2 = 0; s2 < kSectors; ++s2) {  // los tableros pueden asomar al sector vecino
      if (abs(s2 % kSectorsX - s % kSectorsX) > 1 || abs(s2 / kSectorsX - s / kSectorsX) > 1) continue;
      for (auto& t : w.tri[s2]) {
        if (!t.solid) continue;
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
        for (auto& p : t.p) a0 = fminf(a0, p.x - X0), a1 = fmaxf(a1, p.x - X0), b0 = fminf(b0, p.z - Z0), b1 = fmaxf(b1, p.z - Z0);
        if (a1 <= 0 || b1 <= 0 || a0 >= 100 || b0 >= 100) continue;
        CTri k{};
        k.mat = t.mat;
        for (int i = 0; i < 3; ++i) {
          k.x[i] = (int16_t)lroundf(clampf(t.p[i].x - X0, -127, 127) * 256);
          k.y[i] = (int16_t)lroundf(t.p[i].y * 128);
          k.z[i] = (int16_t)lroundf(clampf(t.p[i].z - Z0, -127, 127) * 256);
        }
        for (int j = std::max(0, (int)(b0 / 10)); j <= std::min(9, (int)(b1 / 10)); ++j)
          for (int i = std::max(0, (int)(a0 / 10)); i <= std::min(9, (int)(a1 / 10)); ++i) cell[(size_t)j * kCells + i].push_back((uint16_t)ct.size());
        ct.push_back(k);
      }
    }
    std::vector<CSeg> cs;
    for (auto& g : w.seg[s])
      cs.push_back({(int16_t)lroundf((g[0] - X0) * 256), (int16_t)lroundf((g[1] - Z0) * 256), (int16_t)lroundf((g[2] - X0) * 256), (int16_t)lroundf((g[3] - Z0) * 256), (int16_t)lroundf(g[4] * 128),
                    (int16_t)lroundf(g[5] * 128)});
    std::vector<uint16_t> start, list;
    for (auto& q : cell) {
      start.push_back((uint16_t)list.size());
      list.insert(list.end(), q.begin(), q.end());
    }
    start.push_back((uint16_t)list.size());
    if (list.size() > 65535 || ct.size() > 65535) die("rejilla de colisiones demasiado grande");
    WSectorData sd{};
    sd.yBase = base;
    sd.nbld = (uint32_t)inSector[(size_t)s].size();
    sd.ntri = (uint32_t)ct.size(), sd.nseg = (uint32_t)cs.size(), sd.nbox = (uint32_t)boxes.size(), sd.nlist = (uint32_t)list.size();
    std::vector<uint8_t> ex(sizeof sd);
    sd.oTri = append(ex, ct), sd.oCell = append(ex, start), sd.oList = append(ex, list), sd.oSeg = append(ex, cs), sd.oBox = append(ex, boxes);
    memcpy(ex.data(), &sd, sizeof sd);
    PackSource src;
    src.mesh = &mesh, src.sets = &sets, src.tex = &lt.tex, src.texels = &lt.texels, src.pal = &lt.pal, src.extra = &ex;
    chunk[(size_t)s] = writePack(src);
    npal[(size_t)s] = (uint16_t)lt.pal.size();
    if (sets0.empty()) return;
    std::vector<uint8_t> none(4);
    PackSource det;
    det.mesh = &near0, det.sets = &sets0, det.extra = &none;
    chunk[(size_t)(kFirstDetail + s)] = writePack(det);
  });
  say("triangulos: suelo %zu; edificios cerca %zu (media %.0f), medios %zu, lejos %zu", triGround.load(), triBld[0].load(), (double)triBld[0] / w.bld.size(), triBld[1].load(), triBld[2].load());

  // ---- Color medio de cada material: mapa aereo y minimapa ----
  float avg[GM_COUNT][3];
  for (int m = 0; m < GM_COUNT; ++m) {
    const Palette& p = c.bk->pal[c.bk->palette(groundMat(m))];
    const Tex8* t = groundMat(m).tex >= 0 ? &c.bk->tex[(size_t)groundMat(m).tex] : nullptr;
    float s[3] = {};
    int n = 0;
    if (t)
      for (int i = 0; i < 1 << (t->wlog + t->hlog); ++i) {
        const uint8_t q = c.bk->texels[t->ofs[0] + (uint32_t)i];
        for (int k = 0; k < 3; ++k) s[k] += p.rgb[q / 2][k];
        ++n;
      }
    for (int k = 0; k < 3; ++k) avg[m][k] = n ? s[k] / n : p.rgb[0][k];
  }
  const int AW = kSectorsX * 64, AH = kSectorsZ * 64;
  std::vector<std::array<float, 3>> air((size_t)AW * AH, {90, 110, 60});
  std::vector<uint8_t> map((size_t)kMapW * kMapH, 0), mapPrio(map.size(), 0);
  auto raster = [](const V3* p, float sx, int W, int H, auto fn) {
    float x[3], y[3];
    for (int i = 0; i < 3; ++i) x[i] = p[i].x * sx, y[i] = p[i].z * sx;
    const float d = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (fabsf(d) < 1e-7f) return;
    for (int j = std::max(0, (int)floorf(std::min({y[0], y[1], y[2]}))); j <= std::min(H - 1, (int)std::max({y[0], y[1], y[2]})); ++j)
      for (int i = std::max(0, (int)floorf(std::min({x[0], x[1], x[2]}))); i <= std::min(W - 1, (int)std::max({x[0], x[1], x[2]})); ++i) {
        const float px = i + .5f - x[0], py = j + .5f - y[0];
        const float u = (px * (y[2] - y[0]) - (x[2] - x[0]) * py) / d, v = ((x[1] - x[0]) * py - px * (y[1] - y[0])) / d;
        if (u >= 0 && v >= 0 && u + v <= 1) fn(i, j, p[0].y + (p[1].y - p[0].y) * u + (p[2].y - p[0].y) * v);
      }
  };
  // Paleta del minimapa: 16 colores.
  const uint16_t MP[16] = {rgb(98, 128, 84), rgb(58, 118, 150), rgb(222, 206, 160), rgb(78, 104, 68), rgb(146, 124, 104), rgb(158, 158, 154), rgb(208, 206, 200), rgb(238, 236, 228),
                           rgb(250, 224, 150), rgb(238, 200, 120), rgb(120, 116, 128), rgb(110, 146, 92), rgb(176, 168, 150), rgb(130, 90, 90), rgb(220, 170, 110), 0};
  static const uint8_t MI[GM_COUNT] = {8, 7, 9, 7, 7, 7, 12, 0, 4, 4, 2, 12, 5, 5, 1, 5, 4, 5, 6, 5, 6, 14, 14, 13, 12, 5, 3};
  std::vector<float> airY(air.size(), -1e9f);
  for (auto& s : w.tri)
    for (auto& t : s) {
      const V3 n = norm(cross(t.p[1] - t.p[0], t.p[2] - t.p[0]));
      if (n.y < .2f) continue;
      const float shade = .72f + .34f * clampf(dot(n, norm(V3{.45f, .8f, .42f})), 0, 1), y = (t.p[0].y + t.p[1].y + t.p[2].y) / 3;
      raster(t.p, .64f, AW, AH, [&](int i, int j, float yy) {
        const size_t q = (size_t)j * AW + i;
        if (yy < airY[q]) return;
        airY[q] = yy;
        for (int k = 0; k < 3; ++k) air[q][k] = avg[t.mat][k] * shade;
      });
      const uint8_t c4 = MI[t.mat], pr = (uint8_t)(t.mat <= GM_ASPHALT ? 3 : t.mat == GM_WATER ? 1 : 2);
      raster(t.p, .5f, kMapW, kMapH, [&](int i, int j, float) {
        const size_t q = (size_t)j * kMapW + i;
        if (t.mat == GM_WATER ? (w.ground(i * 2 + 1.f, j * 2 + 1.f, 1e9f, -99) > y) : pr < mapPrio[q]) return;
        if (t.mat == GM_WATER && mapPrio[q] == 3) return;
        map[q] = c4;
        mapPrio[q] = pr;
      });
    }
  for (auto& b : w.bld) {
    const float hw = b.s.bays * kCityBay / 2, hd = b.s.depth * kCityBay / 2;
    auto P = [&](float a, float e) { return V3{b.x + b.ux * a - b.uz * e, 0, b.z + b.uz * a + b.ux * e}; };
    const V3 q[6] = {P(-hw, -hd), P(hw, -hd), P(hw, hd), P(-hw, -hd), P(hw, hd), P(-hw, hd)};
    for (int k = 0; k < 2; ++k) {
      raster(q + k * 3, .5f, kMapW, kMapH, [&](int i, int j, float) { map[(size_t)j * kMapW + i] = b.s.shop >= 0 ? 13 : 10; });
      raster(q + k * 3, .64f, AW, AH, [&](int i, int j, float) { air[(size_t)j * AW + i] = {120, 112, 106}; });
    }
  }
  for (auto& p : w.prop) {
    const PropKind k = (PropKind)p.kind;
    const float r = k == PropKind::Tree || k == PropKind::Tree2 ? 2.3f : k == PropKind::Pine ? 2.f : k == PropKind::Palm0 || k == PropKind::Palm1 ? 1.6f : 0;
    if (r <= 0) continue;
    for (int j = (int)((p.z - r) * .64f); j <= (int)((p.z + r) * .64f); ++j)
      for (int i = (int)((p.x - r) * .64f); i <= (int)((p.x + r) * .64f); ++i)
        if (i >= 0 && j >= 0 && i < AW && j < AH) {
          auto& a = air[(size_t)j * AW + i];
          const float g = 40.f + ((i * 7 + j * 13) % 5) * 6;
          a = {a[0] * .3f + g * .8f, a[1] * .3f + g * 1.35f, a[2] * .3f + g * .5f};
        }
  }

  // ---- Horizonte ----
  {
    LocalTextures lt;
    std::vector<int> airTex(kSectors), airPal(kSectors);
    for (int z = 0; z < 6; ++z) {  // una paleta por zona
      std::vector<Image> im;
      std::vector<int> who;
      for (int s = 0; s < kSectors; ++s) {
        if (w.zone[(size_t)(s / 20 * 10 + 5) * 200 + (size_t)(s % 20) * 10 + 5] != z) continue;
        Image a;
        a.w = a.h = 64;
        for (int y = 0; y < 64; ++y)
          for (int x = 0; x < 64; ++x) {
            const auto& q = air[(size_t)(s / 20 * 64 + y) * AW + (size_t)(s % 20) * 64 + x];
            a.px.push_back(rgb((int)clampf(q[0], 0, 255), (int)clampf(q[1], 0, 255), (int)clampf(q[2], 0, 255)));
          }
        im.push_back(a);
        who.push_back(s);
      }
      if (im.empty()) continue;
      int pal;
      const int f = lt.add(im, &pal);
      for (size_t i = 0; i < who.size(); ++i) airTex[(size_t)who[i]] = f + (int)i, airPal[(size_t)who[i]] = pal;
    }
    // Atlas de fachadas diminutas, agrupadas por color para que compartan paleta.
    std::vector<int> ord(w.bld.size());
    for (size_t i = 0; i < ord.size(); ++i) ord[i] = (int)i;
    auto tone = [&](int i) {
      float r = 0, g = 0, b = 0;
      for (uint16_t p : w.bld[(size_t)i].thumb.px) r += p >> 11, g += (p >> 5 & 63) * .5f, b += p & 31;
      return std::make_pair((int)((r - b) / 256 * 1.6f), r + g + b);
    };
    std::sort(ord.begin(), ord.end(), [&](int a, int b) { return tone(a) < tone(b); });
    std::vector<int> cellOf(w.bld.size());
    std::vector<std::pair<int, int>> atlas;
    for (size_t a = 0; a < ord.size(); a += 256) {
      Image im;
      im.w = im.h = 256;
      im.px.resize(65536), im.glow.resize(65536), im.hole.resize(65536);
      for (size_t k = 0; k < 256 && a + k < ord.size(); ++k) {
        const Image& t = w.bld[(size_t)ord[a + k]].thumb;
        cellOf[(size_t)ord[a + k]] = (int)(a + k);
        for (int y = 0; y < 16; ++y)
          for (int x = 0; x < 16; ++x) {
            const size_t q = ((k / 16) * 16 + (size_t)y) * 256 + (k % 16) * 16 + (size_t)x;
            im.px[q] = t.px[(size_t)y * 16 + x], im.glow[q] = t.glow[(size_t)y * 16 + x];
          }
      }
      int pal;
      const int f = lt.add({im}, &pal);
      atlas.push_back({f, pal});
    }
    auto coarse = [&](float x, float z) {
      const float u = clampf((x - w.gx) / w.gs, 0, w.gw - 1.01f), v = clampf((z - w.gz) / w.gs, 0, w.gh - 1.01f);
      const int i = (int)u, j = (int)v;
      const float* q = &w.coarse[(size_t)j * w.gw + i];
      return mix(mix(q[0], q[1], u - i), mix(q[w.gw], q[w.gw + 1], u - i), v - j);
    };
    auto far0 = [&](float x, float z) {  // superficie visible: suelo o agua
      return fmaxf(coarse(x, z), z > 935 ? 0.f : -99.f);
    };
    std::vector<BakedMesh> mesh;
    std::vector<PackSet> sets;
    size_t nt = 0;
    for (int s = 0; s < kSectors; ++s) {
      const float X0 = (s % kSectorsX) * 100.f, Z0 = (s / kSectorsX) * 100.f;
      Builder b;
      Mat m;
      m.tex = (int16_t)(kLocalTex + airTex[(size_t)s]);
      m.pal = (int32_t)(kLocalPal + (uint32_t)airPal[(size_t)s]);
      b.mat = m;
      float lo = 1e9f;
      auto P = [&](int i, int j) {
        const float y = far0(X0 + i * 25.f, Z0 + j * 25.f);
        lo = fminf(lo, y);
        return V3{i * 25.f - 50, y - .25f, j * 25.f - 50};
      };
      auto U = [](int i, int j) { return V2{mix(.008f, .992f, i / 4.f), mix(.008f, .992f, j / 4.f)}; };
      for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) b.quad(P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), P(i, j), U(i, j + 1), U(i + 1, j + 1), U(i + 1, j), U(i, j));
      for (int i = 0; i < 4; ++i) {  // faldones: tapan la rendija con el suelo detallado
        const V3 d{0, 5, 0};
        b.quad(P(i, 4) - d, P(i + 1, 4) - d, P(i + 1, 4), P(i, 4), U(i, 4), U(i + 1, 4), U(i + 1, 4), U(i, 4));
        b.quad(P(i + 1, 0) - d, P(i, 0) - d, P(i, 0), P(i + 1, 0), U(i + 1, 0), U(i, 0), U(i, 0), U(i + 1, 0));
        b.quad(P(4, i + 1) - d, P(4, i) - d, P(4, i), P(4, i + 1), U(4, i + 1), U(4, i), U(4, i), U(4, i + 1));
        b.quad(P(0, i) - d, P(0, i + 1) - d, P(0, i + 1), P(0, i), U(0, i), U(0, i + 1), U(0, i + 1), U(0, i));
      }
      for (int bi : inSector[(size_t)s]) {
        const Bld& k = w.bld[(size_t)bi];
        // Hasta dos volumenes: el de mayor planta y el mas alto.
        const CityBox *big = nullptr, *tall = nullptr;
        for (auto& q : k.boxes) {
          const float a = (q.x1 - q.x0) * (q.z1 - q.z0);
          if (!big || a > (big->x1 - big->x0) * (big->z1 - big->z0)) big = &q;
          if (!tall || q.y1 > tall->y1 + .1f) tall = &q;
        }
        const int cell = cellOf[(size_t)bi];
        Mat a;
        a.tex = (int16_t)(kLocalTex + atlas[(size_t)cell / 256].first);
        a.pal = (int32_t)(kLocalPal + (uint32_t)atlas[(size_t)cell / 256].second);
        b.mat = a;
        const float cu = (float)(cell % 16) / 16, cv = (float)(cell % 256 / 16) / 16;
        for (const CityBox* q : {big, tall}) {
          if (!q || (q == tall && tall == big)) continue;
          const float y0 = q == tall ? big->y1 : -k.s.plinth - .5f, y1 = q->y1 + .5f;
          if (y1 - y0 < 1) continue;
          auto W = [&](float x, float y, float z) { return V3{k.x + k.ux * x - k.uz * z - X0 - 50, k.y + y, k.z + k.uz * x + k.ux * z - Z0 - 50}; };
          const V2 c0[4] = {{q->x0, q->z1}, {q->x1, q->z1}, {q->x1, q->z0}, {q->x0, q->z0}};
          const float vt = cv + (.03f + .94f * clampf(1 - y1 / k.pf.y1, 0, 1)) / 16, vb = cv + (.03f + .94f * clampf(1 - y0 / k.pf.y1, 0, 1)) / 16;
          for (int f = 0; f < 4; ++f) {
            const V2 p0 = c0[f], p1 = c0[(f + 1) % 4];
            b.quad(W(p0.u, y0, p0.v), W(p1.u, y0, p1.v), W(p1.u, y1, p1.v), W(p0.u, y1, p0.v), {cu + .002f, vb}, {cu + .06f, vb}, {cu + .06f, vt}, {cu + .002f, vt});
          }
          b.quad(W(q->x0, y1, q->z1), W(q->x1, y1, q->z1), W(q->x1, y1, q->z0), W(q->x0, y1, q->z0), {cu + .002f, cv + .004f}, {cu + .06f, cv + .004f}, {cu + .06f, cv + .002f}, {cu + .002f, cv + .002f});
        }
      }
      const Model m1 = b.finish(50);
      nt += m1.tris();
      mesh.emplace_back();
      c.bk->bake(m1, mesh.back(), false, 1 / 128.f);
      PackSet ps{};
      snprintf(ps.name, sizeof ps.name, "h%d", s);
      ps.levels = 1;
      ps.mesh[0] = (uint16_t)(mesh.size() - 1);
      sets.push_back(ps);
    }
    // Fondo fuera del mapa: montes al norte, este y oeste; mar abierto al sur.
    for (int part = 0; part < 5; ++part) {
      Builder b;
      float x0, x1, z0, z1;
      if (part == 0) x0 = -300, x1 = 2300, z0 = -300, z1 = 0;
      else if (part == 1) x0 = -300, x1 = 0, z0 = 0, z1 = 950;
      else if (part == 2) x0 = 2000, x1 = 2300, z0 = 0, z1 = 950;
      else if (part == 3) x0 = -300, x1 = 0, z0 = 950, z1 = 1300;
      else x0 = 2000, x1 = 2300, z0 = 950, z1 = 1300;
      b.mat = groundMat(GM_FOREST);
      const float st = 50;
      const V3 o{(x0 + x1) / 2, 0, (z0 + z1) / 2};
      for (float z = z0; z < z1 - 1; z += st)
        for (float x = x0; x < x1 - 1; x += st) {
          auto P = [&](float a, float e) { return V3{a, coarse(a, e), e} - o; };
          auto U = [](float a, float e) { return V2{a / 40, e / 40}; };
          const float X = fminf(x + st, x1), Z = fminf(z + st, z1);
          b.quad(P(x, Z), P(X, Z), P(X, z), P(x, z), U(x, Z), U(X, Z), U(X, z), U(x, z));
        }
      const Model m1 = b.finish(60);
      nt += m1.tris();
      mesh.emplace_back();
      c.bk->bake(m1, mesh.back(), false);
      PackSet ps{};
      snprintf(ps.name, sizeof ps.name, "fondo%d", part);
      ps.levels = 1;
      ps.mesh[0] = (uint16_t)(mesh.size() - 1);
      sets.push_back(ps);
    }
    {
      Builder b;  // mar abierto
      Mat m = groundMat(GM_WATER);
      b.mat = m;
      for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 10; ++i) {
          const float x = -1300 + i * 260.f, z = j * 110.f, X = x + 260, Z = z + 110;
          b.quad({x, -.05f, Z}, {X, -.05f, Z}, {X, -.05f, z}, {x, -.05f, z}, {x / 30, Z / 30}, {X / 30, Z / 30}, {X / 30, z / 30}, {x / 30, z / 30});
        }
      mesh.emplace_back();
      c.bk->bake(b.finish(), mesh.back(), false);
      PackSet ps{};
      snprintf(ps.name, sizeof ps.name, "mar");
      ps.levels = 1;
      ps.mesh[0] = (uint16_t)(mesh.size() - 1);
      sets.push_back(ps);
    }
    std::vector<uint8_t> none(4);
    PackSource src;
    src.mesh = &mesh, src.sets = &sets, src.tex = &lt.tex, src.texels = &lt.texels, src.pal = &lt.pal, src.extra = &none;
    chunk[kFarChunk] = writePack(src);
    npal[kFarChunk] = (uint16_t)lt.pal.size();
    say("horizonte: %zu triangulos, %zu texturas, %zu paletas, %zu KB", nt, lt.tex.size(), lt.pal.size(), chunk[kFarChunk].size() / 1024);
  }
  // ---- Interiores ----
  for (size_t i = 0; i < inside.size(); ++i) {
    Interior& in = inside[i];
    std::vector<BakedMesh> mesh(1);
    c.bk->bake(in.model, mesh[0], true);
    PackSet ps{};
    snprintf(ps.name, sizeof ps.name, "interior");
    ps.levels = 1;
    std::vector<PackSet> sets{ps};
    WInteriorData d{};
    d.w = in.w, d.d = in.d, d.h = in.h, d.nbox = (uint32_t)in.box.size(), d.nspot = (uint32_t)in.spot.size();
    std::vector<uint8_t> ex(sizeof d);
    d.oBox = append(ex, in.box), d.oSpot = append(ex, in.spot);
    memcpy(ex.data(), &d, sizeof d);
    PackSource src;
    src.mesh = &mesh, src.sets = &sets, src.extra = &ex;
    chunk[(size_t)kFirstInterior + i] = writePack(src);
  }
  // ---- Paquete comun ----
  auto save = [&](const std::string& name, const std::vector<uint8_t>& d) {
    FILE* f = fopen((dir + "/" + name).c_str(), "wb");
    if (!f || fwrite(d.data(), 1, d.size(), f) != d.size() || fclose(f)) die("no se pudo escribir la salida");
  };
  std::vector<uint8_t> cp;
  {
    PackSource src;
    src.mesh = &c.mesh, src.sets = &c.sets, src.tex = &c.bk->tex, src.texels = &c.bk->texels, src.pal = &c.bk->pal, src.sky = &c.bk->sky;
    std::vector<uint8_t> none(4);
    src.extra = &none;
    cp = writePack(src);
    save("comun.gp4", cp);
    say("comun.gp4: %zu KB, %zu texturas, %zu paletas, %zu objetos", cp.size() / 1024, c.bk->tex.size(), c.bk->pal.size(), c.sets.size());
  }
  // ---- Indice ----
  std::vector<uint8_t> ix(sizeof(WHeader));
  WHeader h{};
  h.magic = kWorldMagic, h.version = kWorldVersion;
  auto sec = [&](WSection k, const auto& v) {
    while (ix.size() % 16) ix.push_back(0);
    h.sec[k] = {(uint32_t)ix.size(), (uint32_t)v.size()};
    const auto* p = (const uint8_t*)v.data();
    ix.insert(ix.end(), p, p + v.size() * sizeof(v[0]));
  };
  std::vector<uint16_t> arm;
  for (size_t n = 0; n < w.node.size(); ++n) {
    std::vector<std::pair<float, uint16_t>> a;
    for (size_t e = 0; e < w.edge.size(); ++e)
      for (int k = 0; k < 2; ++k)
        if ((k ? w.edge[e].b : w.edge[e].a) == n) {
          const WEdge& E = w.edge[e];
          const WPt &p = w.pt[E.firstPt + (k ? E.npt - 1u : 0u)], &q = w.pt[E.firstPt + (k ? E.npt - 2u : 1u)];
          a.push_back({atan2f(q.z - p.z, q.x - p.x), (uint16_t)(e * 2 + (size_t)k)});
        }
    std::sort(a.begin(), a.end());
    w.node[n].narms = (uint8_t)a.size();
    w.node[n].firstArm = (uint16_t)arm.size();
    for (auto& q : a) arm.push_back(q.second);
  }
  std::vector<WBuilding> wb;
  for (auto& b : w.bld) {
    WBuilding q{};
    q.x = b.x, q.y = b.y, q.z = b.z, q.ux = b.ux, q.uz = b.uz;
    q.hw = b.s.bays * kCityBay / 2, q.hd = b.s.depth * kCityBay / 2, q.h = b.top;
    // Volumen que oculta: macizo desde el suelo. Un cuerpo superior vale si apoya en otro que lo contiene.
    float best = 0;
    for (auto& v : b.boxes) {
      bool solid = v.y0 < .1f;
      for (auto& u : b.boxes) solid |= u.y0 < .1f && fabsf(u.y1 - v.y0) < .1f && u.x0 <= v.x0 + .01f && u.x1 >= v.x1 - .01f && u.z0 <= v.z0 + .01f && u.z1 >= v.z1 - .01f;
      const float s = fminf(v.x1 - v.x0, 40) * (v.y1);
      if (solid && s > best) best = s, q.ox = (v.x0 + v.x1) / 2, q.oz = (v.z0 + v.z1) / 2, q.ohw = (v.x1 - v.x0) / 2, q.ohd = (v.z1 - v.z0) / 2, q.oh = v.y1;
    }
    q.kind = (uint8_t)b.s.kind, q.zone = (uint8_t)b.s.zone, q.floors = (uint8_t)b.s.floors, q.bays = (uint8_t)b.s.bays;
    q.shop = (int16_t)b.s.shop, q.sector = (int16_t)b.sector;
    wb.push_back(q);
  }
  auto ranges = [&](auto& v, auto of) {
    std::vector<uint32_t> r(kSectors + 1);
    std::stable_sort(v.begin(), v.end(), [&](const auto& a, const auto& b) { return of(a) < of(b); });
    for (auto& q : v) ++r[(size_t)of(q) + 1];
    for (int i = 0; i < kSectors; ++i) r[(size_t)i + 1] += r[(size_t)i];
    return r;
  };
  const auto bldOf = ranges(wb, [](const WBuilding& b) { return (int)b.sector; });
  std::vector<WProp> wp;
  for (auto& p : w.prop) {
    WProp q{};
    q.x = (uint16_t)lroundf(clampf(p.x, 0, 1999.9f) * 32), q.z = (uint16_t)lroundf(clampf(p.z, 0, 999.9f) * 32);
    q.y = (int16_t)lroundf(p.y * 64);
    q.kind = (uint8_t)p.kind;
    q.yaw = (uint8_t)((int)lroundf(p.yaw / (2 * PI) * 256) & 255);
    const bool stack = p.kind == (int)PropKind::Container;
    q.scale = (uint8_t)clampf((stack ? 1.f : fmaxf(p.scale, .2f)) * 64, 1, 255);
    q.variant = (uint8_t)(stack ? (int)p.scale : 0);  // contenedores: altura de la pila
    wp.push_back(q);
  }
  const auto propOf = ranges(wp, [](const WProp& p) { return World::sectorOf(p.x / 32.f, p.z / 32.f); });
  const auto parkedOf = ranges(w.parked, [](const WParked& p) { return World::sectorOf(p.x, p.z); });
  std::vector<WPoi> poi;
  for (auto& p : w.poi) {
    // El plano numera los edificios en otro orden.
    int at = -1;
    for (size_t i = 0; i < w.bld.size(); ++i)
      if (w.bld[i].id == p.b) at = (int)i;
    if (at < 0) die("establecimiento sin edificio");
    const Bld& b = w.bld[(size_t)at];
    float zf = 0;
    for (auto& q : b.boxes)
      if (q.y0 < .5f) zf = fmaxf(zf, q.z1);
    if (b.s.kind == CityKind::Gas) zf = -b.s.depth * kCityBay / 2 + 5.5f;
    const float d = zf + 1.f;
    WPoi q{};
    q.name = w.text(p.name), q.type = w.text(p.type), q.building = at, q.interior = kFirstInterior + insideOf[p.type];
    q.x = b.x - b.uz * d, q.z = b.z + b.ux * d, q.y = w.ground(q.x, q.z, b.y + 2, b.y);
    q.yaw = atan2f(b.uz, -b.ux);  // mirando hacia el edificio
    poi.push_back(q);
  }
  std::vector<WPlace> pl;
  for (auto& p : w.place) pl.push_back({w.text(p.name), p.x, p.y, p.z});
  std::vector<uint8_t> map4((size_t)kMapW * kMapH / 2);
  for (size_t i = 0; i < map.size(); ++i) map4[i / 2] |= (uint8_t)(map[i] << (i & 1 ? 4 : 0));
  std::vector<WChunk> wc(chunk.size());
  auto writeIndex = [&] {
    ix.assign(sizeof(WHeader), 0);
    sec(WS_CHUNK, wc), sec(WS_NODE, w.node), sec(WS_ARM, arm), sec(WS_EDGE, w.edge), sec(WS_PT, w.pt), sec(WS_BLD, wb), sec(WS_BLD_OF, bldOf);
    sec(WS_PROP, wp), sec(WS_PROP_OF, propOf), sec(WS_PARKED, w.parked), sec(WS_PARKED_OF, parkedOf), sec(WS_POI, poi), sec(WS_PLACE, pl);
    sec(WS_STR, w.str), sec(WS_ZONE, w.zone), sec(WS_MAP, map4), sec(WS_MAPPAL, blob(MP, sizeof MP));
    while (ix.size() % kWorldAlign) ix.push_back(0);
  };
  writeIndex();
  uint32_t at = (uint32_t)ix.size();
  size_t sum = 0;
  int worst = 0;
  for (size_t i = 0; i < chunk.size(); ++i) {
    const uint32_t n = (uint32_t)chunk[i].size();
    if (!n) continue;  // sector sin edificios: no hay detalle
    wc[i] = {at, n, crc32(chunk[i].data(), n), npal[i], 0};
    at += (n + kWorldAlign - 1) / kWorldAlign * kWorldAlign;
    if ((int)i < kSectors) {
      sum += n;
      if (n > wc[(size_t)worst].size) worst = (int)i;
      h.maxPal = std::max<uint32_t>(h.maxPal, npal[i]);
    } else if ((int)i >= kFirstDetail && (int)i < kFirstInterior)
      h.maxDetail = std::max(h.maxDetail, n);
  }
  h.maxChunk = wc[(size_t)worst].size;
  writeIndex();
  h.indexSize = (uint32_t)ix.size();
  h.fileSize = at;
  h.indexCrc = 0;
  memcpy(ix.data(), &h, sizeof h);
  h.indexCrc = crc32(ix.data(), ix.size());
  memcpy(ix.data(), &h, sizeof h);
  std::vector<uint8_t> file = ix;
  for (auto& k : chunk) {
    file.insert(file.end(), k.begin(), k.end());
    file.resize((file.size() + kWorldAlign - 1) / kWorldAlign * kWorldAlign);
  }
  if (file.size() != h.fileSize) die("tamano inconsistente");
  save("mundo.gp4", file);
  say("mundo.gp4: %.1f MB; indice %u KB; sectores: media %zu KB, mayor %u KB (sector %d, %u paletas max.); detalle mayor %u KB", file.size() / 1048576., h.indexSize / 1024, sum / kSectors / 1024, h.maxChunk / 1024, worst, h.maxPal, h.maxDetail / 1024);
  // Comprobacion final: todo se abre con el mismo codigo que usa la placa.
  Assets common;
  if (const char* e = common.open(cp.data(), cp.size())) die(e);
  for (size_t i = 0; i < chunk.size(); ++i) {
    if (chunk[i].empty()) continue;
    Assets a;
    if (const char* e = a.open(chunk[i].data(), chunk[i].size(), &common)) {
      fprintf(stderr, "bloque %zu: %s\n", i, e);
      return 1;
    }
  }
  say("comprobacion: %zu bloques validos", chunk.size());
  save("informe.txt", blob(g_report.data(), g_report.size()));
  // Vistas aereas para revisar
  std::vector<uint8_t> ppm;
  char hd[40];
  snprintf(hd, sizeof hd, "P6 %d %d 255\n", kMapW, kMapH);
  ppm.insert(ppm.end(), hd, hd + strlen(hd));
  for (uint8_t v : map) ppm.push_back((uint8_t)((MP[v] >> 11) * 255 / 31)), ppm.push_back((uint8_t)((MP[v] >> 5 & 63) * 255 / 63)), ppm.push_back((uint8_t)((MP[v] & 31) * 255 / 31));
  save("mapa.ppm", ppm);
  ppm.clear();
  snprintf(hd, sizeof hd, "P6 %d %d 255\n", AW, AH);
  ppm.insert(ppm.end(), hd, hd + strlen(hd));
  for (auto& v : air)
    for (int k = 0; k < 3; ++k) ppm.push_back((uint8_t)clampf(v[k], 0, 255));
  save("aereo.ppm", ppm);
  return 0;
}
