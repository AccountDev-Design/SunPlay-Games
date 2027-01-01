// Fabrica figuras.bin: retrata con el motor del juego a la gente (20 posturas) y a los coches (una por clase y tamano) desde todos los
// lados, y guarda de cada punto que pieza es y con que luz. Los colores se ponen en la partida (game/world/figuras).
//   figurar RAIZ SALIDA/figuras.bin [MUESTRA.ppm]
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include "host.h"
#include "game/world/figuras.h"
namespace {
constexpr int kKey = 0xFFFF;
struct Shot { int w, h; std::vector<uint16_t> px; };       // region << 11 | nivel << 6 | color; kKey: nada
struct Subject {
  FigSubject S{};
  std::map<uint16_t, int> regOf;
  std::vector<Shot> shot;                                  // en grande, uno por postura y lado
  std::vector<std::vector<uint8_t>> cell;
  int cw = 0, ch = 0;
};
}  // namespace
int main(int n, char** v) {
  if (n < 3) return puts("figurar RAIZ SALIDA [MUESTRA.ppm]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  Gfx& g = *P.r.gfx;
  constexpr int LW = kScreenW, LH = kScreenH;              // el lienzo del juego: los retratos se reducen mucho, y sobra
  const TexBank& bank = P.A.bank();
  const vi::Extra& X = *(const vi::Extra*)P.A.extra();
  // Luz de estudio: de frente, de arriba y algo de lado
  Environment env;
  env.sun = {1, 1, 1}, env.ambient = {.5f, .5f, .5f}, env.night = 0;
  auto lutCode = [&](const std::map<uint16_t, int>* reg) {  // cada tabla de luz pasa a decir quien es
    for (uint32_t p = 0; p < bank.npal; ++p) {
      uint16_t* t = (uint16_t*)g.palette((int)p);
      const auto it = reg ? reg->find((uint16_t)p) : std::map<uint16_t, int>::const_iterator{};
      const int r = reg ? it == reg->end() ? 15 : it->second : 0;
      for (int l = 0; l < kLevels; ++l)
        for (int c = 0; c < (bank.pal[p].used == 1 ? 1 : kColors); ++c) t[l * kColors + c] = reg ? (uint16_t)(r << 11 | l << 6 | c) : (uint16_t)(p + 1);
    }
  };
  // Un retrato: `draw` pone las mallas; la camara mira al centro desde `d` metros, girada `a` y a 4 grados sobre el horizonte
  auto shoot = [&](V3 at, float a, float w, float h, float d, auto draw) {
    Camera cam;
    const float el = 4 * PI / 180;
    cam.at = at + V3{0, h / 2, 0}, cam.eye = cam.at + V3{sinF(a) * cosf(el), sinf(el), cosF(a) * cosf(el)} * d;
    const float need = fmaxf(h, w * LH / LW) * 1.04f;
    cam.fovY = 2 * atanf(need / 2 / d) * 180 / PI, cam.zNear = 1, cam.zFar = 200;
    const V3 f = norm(cam.at - cam.eye), r = norm(cross(f, {0, 1, 0}));
    env.sunDir = norm(f * -.55f + r * -.45f + V3{0, .8f, 0});
    env.fogStart = g.zScale_ > 0 ? 65535.f * .98f * cam.zNear / 1.5f : 40000.f, env.fogEnd = env.fogStart * 2, env.stars = 0, env.discR = 0;
    g.env_ = env, g.env_.sunDir = env.sunDir;
    WorldView::Params p;
    p.lod = 1, p.reach = 60, p.interior = true, p.night = 0;
    draw(cam, p);
    for (uint16_t& q : g.skyLut_) q = kKey;
    g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
    const float k = LH / need;                            // puntos por metro
    Shot o;
    o.w = (int)(w * k), o.h = (int)(h * k), o.px.resize((size_t)(o.w * o.h));
    const uint16_t* px = g.pixels();
    for (int y = 0; y < o.h; ++y) for (int x = 0; x < o.w; ++x) {
      const int X0 = LW / 2 - o.w / 2 + x, Y0 = LH / 2 - o.h / 2 + y;
      o.px[(size_t)(y * o.w + x)] = X0 < 0 || Y0 < 0 || X0 >= LW || Y0 >= LH ? kKey : px[Y0 * LW + X0];
    }
    return o;
  };
  const V3 at{2324, 3000, 1560};
  std::vector<Subject> sub;
  auto study = [&](Subject& u, auto draw, float d) {       // dos vueltas: que paletas usa, y el retrato de verdad
    if (u.S.frames > 1) u.S.views = 9, u.S.quiet = 5, u.S.moving = FP_IDLE; else u.S.views = u.S.quiet = 17, u.S.moving = 1;
    u.S.mips = 3;
    std::map<uint16_t, long> used;
    lutCode(nullptr);
    for (int f = 0; f < u.S.frames; f += u.S.frames > 1 ? 5 : 1)
      for (int w = 0; w < 5; ++w) {
        const Shot o = shoot(at, PI * (float)w / 4, u.S.w, u.S.h, d, [&](const Camera& c, const WorldView::Params& p) { draw(c, p, f); });
        for (uint16_t q : o.px) if (q != kKey) ++used[(uint16_t)(q - 1)];
      }
    std::vector<std::pair<long, uint16_t>> by;
    for (auto& [p, k] : used) by.push_back({k, p});
    std::sort(by.rbegin(), by.rend());
    for (int i = 0; i < 16; ++i) u.S.pal[i] = 0xFFFF;
    for (size_t i = 0; i < by.size() && i < 15; ++i) u.regOf[by[i].second] = (int)i, u.S.pal[i] = by[i].second;
    lutCode(&u.regOf);
    for (int f = 0; f < u.S.frames; ++f)
      for (int w = 0, n = Figuras::views(u.S, f); w < n; ++w)
        u.shot.push_back(shoot(at, PI * (float)w / (float)(n - 1), u.S.w, u.S.h, d, [&](const Camera& c, const WorldView::Params& p) { draw(c, p, f); }));
  };
  // ---- Personas ----
  auto stage = [&](const Camera& c, WorldView::Params p, float lod) { p.lod = lod; g.beginFrame(c), s.view.draw(g, c, p), s.people.beginFrame(); };
  Figuras::Head head{};
  head.magic = Figuras::kMagic;
  // Un retrato por complexion y peinado: cuerpos que de lejos no se distinguen lo comparten. Los colores son siempre los de cada uno
  static const int kPose[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 26, 27};
  const char* only = getenv("CUERPOS");
  for (int body : kPose) {
    if (only && !strstr(only, (std::to_string(body) + ",").c_str())) continue;
    Subject u;
    u.S.w = 1.30f, u.S.h = 2.02f, u.S.frames = FP_COUNT, u.S.kind = -1, u.cw = 26, u.ch = 40;
    Look l;
    l.body = (uint8_t)body;
    std::vector<Joints> pose((size_t)FP_COUNT);
    auto walk = [&](float speed, int first, int count) {
      Body b;
      b.style = styleOf(l, false), b.seed = 3;
      float z = 0, was = 0;
      for (int f = 0; f < 900; ++f) {
        z += speed / 120, b.track({0, 0, z}, 0, 1 / 120.f), b.set(Anim::Move), b.update(1 / 120.f, speed);
        const float c = b.phase / (2 * PI) * (float)count;
        if (f > 420 && (int)c != (int)was) pose[(size_t)(first + (int)c % count)] = b.cur;
        was = c;
      }
    };
    walk(1.35f, FP_WALK, 8), walk(3.9f, FP_RUN, 4);
    auto still = [&](Anim a, float t, uint32_t seed) { Body b; b.style = styleOf(l, false), b.seed = seed; for (float q = 0; q < t; q += 1 / 60.f) b.track({}, 0, 1 / 60.f), b.set(a), b.update(1 / 60.f, 0); return b.cur; };
    pose[FP_IDLE] = still(Anim::Idle, 1.3f, 2), pose[FP_IDLE + 1] = still(Anim::Idle, 4.1f, 5);
    pose[FP_TALK] = still(Anim::Talk, .9f, 1), pose[FP_TALK + 1] = still(Anim::Talk, 1.9f, 2), pose[FP_TALK + 2] = still(Anim::Talk, 3.3f, 4);
    pose[FP_PHONE] = still(Anim::Phone, 1.5f, 1), pose[FP_SIT] = still(Anim::Sit, 1, 1), pose[FP_WAVE] = still(Anim::Wave, .7f, 1);
    study(u, [&](const Camera& c, WorldView::Params p, int f) {
      stage(c, p, 20);
      s.people.draw(g, s.view, l, pose[(size_t)f], translate(at), 0, false, f == FP_PHONE ? G_PHONE : 0);
      s.view.flush(g);
    }, 30);
    const PackSet& ps = *P.A.find(("human" + std::to_string(body)).c_str())->info;
    static const uint8_t Part[6] = {PT_TOP, PT_BOTTOM, PT_HAIR, PT_SKIN, PT_FACE, PT_SHOE};
    for (int i = 0; i < 16; ++i) for (int k = 5; k >= 0; --k) if (u.S.pal[i] != 0xFFFF && ps.paint[k] == u.S.pal[i]) u.S.part[i] = Part[k];
    head.body[body] = (uint8_t)sub.size();
    sub.push_back(std::move(u));
  }
  // De los 24 vecinos se quedan los que mejor representan a todos: los demas usan el del mas parecido de su mismo sexo
  if (const size_t keep = 12; sub.size() == 26) {
    std::vector<std::vector<float>> d(24, std::vector<float>(24));
    auto part = [&](const Subject& u, uint16_t q) { return q == kKey ? -1 : u.S.part[q >> 11] ? (int)u.S.part[q >> 11] : 20; };
    for (size_t a = 0; a < 24; ++a) for (size_t b = 0; b < 24; ++b) {
      if (femaleBody((int)a) != femaleBody((int)b)) { d[a][b] = 1e9f; continue; }
      long diff = 0;
      for (size_t k = 0; k < sub[a].shot.size(); k += 7) for (size_t q = 0; q < sub[a].shot[k].px.size(); q += 5) diff += part(sub[a], sub[a].shot[k].px[q]) != part(sub[b], sub[b].shot[k].px[q]);
      d[a][b] = (float)diff;
    }
    std::vector<size_t> pick;
    while (pick.size() < keep) {
      size_t best = 0;
      float bs = 1e30f;
      for (size_t c = 0; c < 24; ++c) {
        if (std::find(pick.begin(), pick.end(), c) != pick.end()) continue;
        float sum = 0;
        for (size_t a = 0; a < 24; ++a) { float m = d[a][c]; for (size_t q : pick) m = fminf(m, d[a][q]); sum += fminf(m, 1e6f); }
        if (sum < bs) bs = sum, best = c;
      }
      pick.push_back(best);
    }
    std::sort(pick.begin(), pick.end());
    std::vector<Subject> out;
    for (size_t a = 0; a < 24; ++a) { size_t b = 0; for (size_t k = 0; k < keep; ++k) if (d[a][pick[k]] < d[a][pick[b]]) b = k; head.body[a] = (uint8_t)b; }
    for (size_t k : pick) out.push_back(std::move(sub[k])), printf("%zu ", k);
    puts("son los cuerpos retratados");
    head.body[26] = (uint8_t)out.size(), out.push_back(std::move(sub[24])), head.body[27] = (uint8_t)out.size(), out.push_back(std::move(sub[25]));
    sub = std::move(out);
    for (int i = 28; i < 34; ++i) head.body[i] = head.body[femaleBody(i) ? 1 : 0];
  }
  head.npeople = (uint16_t)sub.size();
  head.body[24] = head.body[0], head.body[25] = head.body[1];
  // ---- Vehiculos: de cada clase, los tamanos que mas se diferencian. Tres de los compactos: el primero es la mototaxi ----
  static const int kTypes[(int)CarKind::Count] = {2, 3, 2, 1, 1, 2, 1, 2, 1, 2, 4, 2};
  for (int k = 0; k < (int)CarKind::Count && !getenv("SOLOGENTE"); ++k) {
    std::vector<int> of;
    for (int m = 0; m < kModels; ++m) if ((int)catalogue.kind(m).k == k && (!catalogue.open(catalogue.kind(m)) || catalogue.trimovil(catalogue.kind(m)))) of.push_back(m);
    std::sort(of.begin(), of.end(), [](int a, int b) { const CarDims &A = Vehicles::dims(catalogue.kind(a)), &B = Vehicles::dims(catalogue.kind(b)); return A.length + A.height * 1.5f < B.length + B.height * 1.5f; });
    for (int q = 0; q < kTypes[k]; ++q) {
      const int m = of[of.size() * (size_t)(2 * q + 1) / (size_t)(2 * kTypes[k])];
      const CarDims& D = Vehicles::dims(catalogue.kind(m));
      Subject u;
      const float px = D.length > 7 ? .17f : D.length < 2.6f ? .07f : .105f;    // metros por punto
      u.S.w = D.length * 1.04f, u.S.h = D.height * 1.12f + (k == (int)CarKind::Moto ? .65f : k == (int)CarKind::Police || k == (int)CarKind::Ambulance || k == (int)CarKind::Taxi ? .2f : 0), u.S.frames = 1, u.S.kind = (int16_t)k, u.S.len = D.length, u.S.wid = D.width, u.S.high = D.height;
      u.cw = (int)(u.S.w / px + .5f), u.ch = (int)(u.S.h / px + .5f);
      Vehicle c;
      c.mode = CarMode::Parked, c.kind = catalogue.kind(m), c.paint = 0, c.driver = 1, c.who = 5, c.p = at;
      auto draw = [&](const Camera& cam, WorldView::Params p, int) {
        const float big = k == (int)CarKind::Bus || k == (int)CarKind::Truck ? 1.7f : 1.f, d = 40;
        for (int r = 0; r < 24; ++r) {                     // hasta que llega la malla
          s.stream.update({2324, 30, 1560}, {}, {0, 0, 1}, g, 0);
          for (int z = 0; z < 6 && s.stream.step(); ++z) {}
          stage(cam, p, d / (k == (int)CarKind::Moto ? 6.f : 18.f * big));
          s.cars.clear();
          const int id = s.cars.spawn(c.kind, 0, c.p, 0, CarMode::Parked);
          s.cars[id].p = c.p, s.cars[id].n = {0, 1, 0}, s.cars[id].driver = 1, s.cars[id].who = c.who;
          s.cars.nhinge_ = s.cars.nsin_ = s.cars.ngente_ = 0;
          const int full = s.view.shadowQ;
          s.view.shadowQ = 0;
          s.cars.drawOne(g, s.view, s.cars[id], d, 0, false), s.drivers(g);
          s.view.shadowQ = full;
          if (s.stream.loaded(m, k == (int)CarKind::Moto ? 0 : 1)) break;
        }
        s.view.flush(g);
      };
      study(u, draw, 40);
      for (int i = 0; i < 16; ++i) if (u.S.pal[i] == X.paintBase && k != (int)CarKind::Taxi && k != (int)CarKind::Police && k != (int)CarKind::Ambulance) u.S.part[i] = PT_PAINT;
      sub.push_back(std::move(u));
    }
  }
  s.cars.clear();
  head.nsub = (uint16_t)sub.size();
  // ---- De los retratos a las imagenes ----
  std::vector<uint8_t> data;
  std::vector<uint32_t> ofs;
  size_t bytes[2] = {};
  for (Subject& u : sub) {
    // Indices: de cada pieza, unos cuantos puntos de referencia repartidos por su luminosidad
    std::map<uint16_t, long> hist[16];
    long total = 0, of[16] = {};
    for (const Shot& o : u.shot) for (uint16_t q : o.px) if (q != kKey && q >> 11 < 15) ++hist[q >> 11][q], ++total, ++of[q >> 11];
    auto lum = [&](uint16_t q) { const Palette& p = bank.pal[u.S.pal[q >> 11]]; const uint8_t* c = p.rgb[q & 63]; return (c[0] * .3f + c[1] * .6f + c[2] * .1f) * (.35f + .65f * (float)(q >> 6 & 31) / 31); };
    std::map<uint16_t, uint8_t> index;
    int nent = 0;
    for (int r = 0; r < 15; ++r) {
      if (!of[r]) continue;
      std::vector<std::pair<float, uint16_t>> l;
      for (auto& [q, k] : hist[r]) l.push_back({lum(q), q});
      std::sort(l.begin(), l.end());
      const int want = std::min((int)l.size(), std::max(1, (int)lroundf(sqrtf((float)of[r] / (float)total) * 11)));
      long run = 0;
      int k = 0, first = nent;
      for (int b = 0; b < want && nent < 62; ++b) {
        const long upto = of[r] * (b + 1) / want, mid = (run + upto) / 2;
        uint16_t pick = l[(size_t)k].second;
        bool got = false;
        for (; k < (int)l.size() && run < upto; ++k) { run += hist[r][l[(size_t)k].second]; if (!got && run >= mid) pick = l[(size_t)k].second, got = true; index[l[(size_t)k].second] = (uint8_t)nent; }
        u.S.ent[nent++] = {(uint8_t)r, (uint8_t)(pick >> 6 & 31), (uint8_t)(pick & 63), 0};
      }
      if (nent == first) return puts("demasiadas piezas"), 1;
      for (; k < (int)l.size(); ++k) index[l[(size_t)k].second] = (uint8_t)(nent - 1);
    }
    u.S.nent = (uint8_t)nent, u.S.first = (uint16_t)ofs.size();
    for (const Shot& o : u.shot)
      for (int m = 0; m < u.S.mips; ++m) {
        const int W = std::max(2, u.cw >> m), H = std::max(3, u.ch >> m);
        std::vector<uint8_t> px((size_t)(W * H), kHole);
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
          const int xa = x * o.w / W, xb = (x + 1) * o.w / W, ya = y * o.h / H, yb = (y + 1) * o.h / H;
          int cov = 0, all = 0, reg[16] = {};
          std::vector<std::pair<float, uint16_t>> in[16];
          for (int j = ya; j < yb; ++j) for (int i = xa; i < xb; ++i) { ++all; const uint16_t q = o.px[(size_t)(j * o.w + i)]; if (q == kKey || q >> 11 >= 15) continue; ++cov, ++reg[q >> 11], in[q >> 11].push_back({lum(q), q}); }
          if (cov * 100 < all * (m ? 38 : 45)) continue;
          const int r = (int)(std::max_element(reg, reg + 15) - reg);
          std::nth_element(in[r].begin(), in[r].begin() + (long)in[r].size() / 2, in[r].end());
          px[(size_t)(y * W + x)] = (uint8_t)(index[in[r][in[r].size() / 2].second] * 2);
        }
        std::vector<uint8_t> c{(uint8_t)W, (uint8_t)H};
        for (int y = 0; y < H; ++y) {
          int a = 0, b = W;
          while (a < W && px[(size_t)(y * W + a)] == kHole) ++a;
          while (b > a && px[(size_t)(y * W + b - 1)] == kHole) --b;
          c.push_back((uint8_t)a), c.push_back((uint8_t)b);
          for (int x = a; x < b; ++x) c.push_back(px[(size_t)(y * W + x)]);
        }
        ofs.push_back((uint32_t)data.size());
        data.insert(data.end(), c.begin(), c.end());
        bytes[u.S.kind >= 0] += c.size();
      }
  }
  head.ncell = (uint16_t)ofs.size();
  const uint32_t base = (uint32_t)(sizeof head + sub.size() * sizeof(FigSubject) + ofs.size() * 4);
  for (uint32_t& o : ofs) o += base;
  FILE* f = fopen(v[2], "wb");
  if (!f) return puts("no se puede escribir"), 1;
  fwrite(&head, 1, sizeof head, f);
  for (Subject& u : sub) fwrite(&u.S, 1, sizeof(FigSubject), f);
  fwrite(ofs.data(), 4, ofs.size(), f), fwrite(data.data(), 1, data.size(), f), fclose(f);
  printf("figuras.bin: %zu KB (%zu gente, %zu vehiculos), %d cuerpos, %d vehiculos, %d imagenes\n", (base + data.size()) >> 10, bytes[0] >> 10, bytes[1] >> 10, head.npeople, head.nsub - head.npeople, head.ncell);
  if (n > 3) {                                             // hoja de muestra, con la luz del dia y colores al azar
    std::vector<uint8_t> all(base + data.size());
    f = fopen(v[2], "rb"), (void)!fread(all.data(), 1, all.size(), f), fclose(f);
    Figuras F;
    if (const char* e = F.open(all.data(), all.size())) return puts(e), 1;
    P.r.gfx->setEnvironment(s.environment());
    const int W = 1600, H = 900;
    std::vector<uint16_t> sheet((size_t)(W * H), 0x8C71);
    int X0 = 4, Y0 = 4, rowH = 0;
    auto put = [&](const Cell* c, const uint16_t* lut, bool flip, int z) {
      if (X0 + c->w * z > W) X0 = 4, Y0 += rowH + 4, rowH = 0;
      const uint8_t* q = c->rows();
      for (int y = 0; y < c->h; ++y, q = Cell::next(q)) { for (int x = q[0]; x < q[1]; ++x) if (const uint8_t i = q[2 + x - q[0]]; i != kHole) for (int a = 0; a < z; ++a) for (int b = 0; b < z; ++b) { const int px = X0 + (flip ? c->w - 1 - x : x) * z + b, py = Y0 + y * z + a; if (py < H) sheet[(size_t)(py * W + px)] = lut[i / 2]; } }
      X0 += c->w * z + 3, rowH = std::max(rowH, c->h * z);
    };
    for (int i = 0; i < head.npeople; ++i) {
      uint16_t pals[8], lut[64];
      Look l = folkLook((uint32_t)i * 977 + 5, false);
      s.people.palettes(l, pals), F.colors(g, i, pals, 0, lut);
      for (int f2 : {i % 8, 8 + i % 4, 12 + i % 8}) { bool flip; const Cell* c = F.pick(i, f2, (float)(i % 5) * .7f - 1, 100, flip); put(c, lut, flip, 2); }
    }
    X0 = 4, Y0 += rowH + 8, rowH = 0;
    for (int i = head.npeople; i < head.nsub; ++i) {
      uint16_t pals[8] = {}, lut[64];
      pals[PT_PAINT] = X.paint[i % 16];
      F.colors(g, i, pals, 0, lut);
      for (float a : {.4f, 1.57f, -2.4f}) { bool flip; const Cell* c = F.pick(i, 0, a, 100, flip); put(c, lut, flip, 2); }
    }
    ppm(v[3], sheet.data(), W, H);
  }
  return 0;
}
