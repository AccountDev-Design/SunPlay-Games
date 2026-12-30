#ifdef GP4_VI
#define GP4_COCINA
#define cuadra cuadraMejor                      // la version sin prisa: que no se confunda con la del juego
#include "gp4/cuadra.h"
#endif
#include "gp4/bake.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <tuple>
namespace gp4 {
namespace {
struct RGB {
  float r, g, b;
};
RGB un565(uint16_t c) { return {(c >> 11) * 255 / 31.f, (c >> 5 & 63) * 255 / 63.f, (c & 31) * 255 / 31.f}; }
float dist2(RGB a, RGB b) {
  float x = a.r - b.r, y = a.g - b.g, z = a.b - b.b;
  return x * x * .9f + y * y * 1.4f + z * z * .7f;
}

// Lista de imagenes con sus niveles reducidos ya calculados.
struct Mips {
  int w, h, n = 0;
  std::vector<uint16_t> px[6];
  std::vector<uint8_t> hole[6], glow[6];
};
// k-medias con arranque por corte de la caja mas larga. Las luces nocturnas ocupan las
// ultimas 16 entradas: 4 grupos x 4 tonos (Palette::glow).
void quantize(const std::vector<const Mips*>& im, Palette& p, std::vector<std::vector<uint8_t>>* levels) {
  std::vector<RGB> px, gl[kGlowGroups];
  for (auto* m : im)
    for (size_t i = 0; i < m->px[0].size(); ++i) {
      if (m->hole[0][i]) continue;
      const int g = m->glow[0][i];
      (g ? gl[g - 1] : px).push_back(un565(m->px[0][i]));
    }
  bool glow = false;
  for (auto& g : gl) glow |= !g.empty();
  if (px.empty()) px.push_back({0, 0, 0});
  const int maxCol = glow ? kColors - 16 : kColors;
  std::vector<std::vector<RGB>> box{px};
  while ((int)box.size() < maxCol) {
    int best = -1, axis = 0;
    float bestScore = 4;
    for (size_t i = 0; i < box.size(); ++i) {
      if (box[i].size() < 2) continue;
      RGB lo = box[i][0], hi = lo;
      for (auto& c : box[i]) {
        lo = {fminf(lo.r, c.r), fminf(lo.g, c.g), fminf(lo.b, c.b)};
        hi = {fmaxf(hi.r, c.r), fmaxf(hi.g, c.g), fmaxf(hi.b, c.b)};
      }
      float e[3] = {hi.r - lo.r, (hi.g - lo.g) * 1.2f, hi.b - lo.b};
      int a = e[0] > e[1] ? (e[0] > e[2] ? 0 : 2) : (e[1] > e[2] ? 1 : 2);
      float s = e[a] * powf((float)box[i].size(), .3f);
      if (e[a] > 4 && s > bestScore) {
        bestScore = s;
        best = (int)i;
        axis = a;
      }
    }
    if (best < 0) break;
    auto& b = box[best];
    auto key = [&](const RGB& c) { return axis == 0 ? c.r : axis == 1 ? c.g : c.b; };
    std::sort(b.begin(), b.end(), [&](const RGB& x, const RGB& y) { return key(x) < key(y); });
    std::vector<RGB> hi(b.begin() + b.size() / 2, b.end());
    b.resize(b.size() / 2);
    box.push_back(hi);
  }
  auto mean = [](const RGB* a, size_t n) {
    RGB s{0, 0, 0};
    for (size_t i = 0; i < n; ++i) s.r += a[i].r, s.g += a[i].g, s.b += a[i].b;
    const float k = 1.f / fmaxf(1, (float)n);
    return RGB{s.r * k, s.g * k, s.b * k};
  };
  std::vector<RGB> pal;
  for (auto& b : box) pal.push_back(mean(b.data(), b.size()));
  auto nearest = [&](RGB c, size_t a, size_t e) {
    int bi = (int)a;
    float bd = 1e30f;
    for (size_t i = a; i < e; ++i) {
      float d = dist2(c, pal[i]);
      if (d < bd) {
        bd = d;
        bi = (int)i;
      }
    }
    return bi;
  };
  const size_t np = pal.size();
  for (int it = 0; it < 6; ++it) {
    std::vector<RGB> s(np, RGB{0, 0, 0});
    std::vector<int> n(np);
    for (auto& c : px) {
      int i = nearest(c, 0, np);
      s[i].r += c.r;
      s[i].g += c.g;
      s[i].b += c.b;
      ++n[i];
    }
    for (size_t i = 0; i < np; ++i)
      if (n[i]) pal[i] = {s[i].r / n[i], s[i].g / n[i], s[i].b / n[i]};
  }
  memset(&p, 0, sizeof p);
  if (glow) {  // tonos por luminosidad: el mas claro tambien es el que mas brilla de noche
    p.glow = (uint8_t)np;
    pal.resize(np + 16);
    for (int g = 0; g < kGlowGroups; ++g) {
      auto& v = gl[g];
      if (v.empty()) v.push_back({40, 44, 48});
      std::sort(v.begin(), v.end(), [](RGB a, RGB b) { return a.r + 2 * a.g + a.b < b.r + 2 * b.g + b.b; });
      for (int t = 0; t < 4; ++t) {
        const size_t a = v.size() * t / 4, e = std::max(a + 1, v.size() * (t + 1) / 4);
        pal[np + t * kGlowGroups + g] = mean(&v[a], e - a);
      }
    }
  }
  p.used = (uint8_t)pal.size();
  for (size_t i = 0; i < pal.size(); ++i) {
    p.rgb[i][0] = (uint8_t)(pal[i].r + .5f);
    p.rgb[i][1] = (uint8_t)(pal[i].g + .5f);
    p.rgb[i][2] = (uint8_t)(pal[i].b + .5f);
  }
  for (size_t k = 0; k < im.size(); ++k) {
    levels[k].assign(im[k]->n, {});
    for (int l = 0; l < im[k]->n; ++l)
      for (size_t i = 0; i < im[k]->px[l].size(); ++i) {
        const RGB c = un565(im[k]->px[l][i]);
        const int g = im[k]->glow[l][i];
        int q;
        if (g) {
          float bd = 1e30f;
          q = 0;
          for (int t = 0; t < 4; ++t) {
            const int j = (int)np + t * kGlowGroups + g - 1;
            const float d = dist2(c, pal[j]);
            if (d < bd) bd = d, q = j;
          }
        } else
          q = nearest(c, 0, np);
        levels[k][l].push_back(im[k]->hole[l][i] ? kHole : (uint8_t)(q * 2));
      }
  }
}
Mips makeMips(const Image& im) {
  Mips t;
  t.w = im.w;
  t.h = im.h;
  const int w = im.w, h = im.h;
  std::vector<uint16_t> img = im.px;
  std::vector<uint8_t> ho = im.hole, gl = im.glow;
  ho.resize((size_t)w * h);
  gl.resize((size_t)w * h);
  // Rellena los huecos con el color vecino para que las reducciones no arrastren el fondo.
  bool any = false;
  for (uint8_t v : ho) any |= v != 0;
  std::vector<uint8_t> known(ho.size());
  for (size_t i = 0; i < ho.size(); ++i) known[i] = !ho[i];
  for (int it = 0; it < 64 && any; ++it) {
    auto k2 = known;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x)
        if (!known[y * w + x])
          for (int d = 0; d < 4; ++d) {
            int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3);
            if (a >= 0 && b >= 0 && a < w && b < h && known[b * w + a]) {
              img[y * w + x] = img[b * w + a];
              k2[y * w + x] = 1;
              break;
            }
          }
    known = k2;
  }
  int cw = w, hh = h;
  while (t.n < 6) {
    t.px[t.n] = img;
    t.hole[t.n] = ho;
    t.glow[t.n++] = gl;
    if (cw <= 4 || hh <= 4) break;
    int nw = cw / 2, nh = hh / 2;
    std::vector<uint16_t> nx((size_t)nw * nh);
    std::vector<uint8_t> nhh((size_t)nw * nh), ng((size_t)nw * nh);
    for (int y = 0; y < nh; ++y)
      for (int x = 0; x < nw; ++x) {
        float r = 0, g = 0, b = 0;
        int n = 0, lit = 0;
        uint8_t grp = 0;
        for (int k = 0; k < 4; ++k) {
          int i = (y * 2 + (k >> 1)) * cw + x * 2 + (k & 1);
          if (ho[i]) continue;
          RGB c = un565(img[i]);
          r += c.r;
          g += c.g;
          b += c.b;
          if (gl[i]) grp = gl[i], ++lit;
          ++n;
        }
        if (n)
          nx[y * nw + x] = rgb((int)(r / n), (int)(g / n), (int)(b / n));
        else
          nx[y * nw + x] = img[(y * 2) * cw + x * 2];
        nhh[y * nw + x] = n < 2;
        ng[y * nw + x] = lit >= 2 ? grp : 0;
      }
    img = nx;
    ho = nhh;
    gl = ng;
    cw = nw;
    hh = nh;
  }
  return t;
}
Tex8 store(const Mips& m, const std::vector<std::vector<uint8_t>>& lv, std::vector<uint8_t>& texels) {
  Tex8 x{};
  x.levels = (uint8_t)lv.size();
  for (uint8_t v : m.hole[0]) x.holes |= v != 0;
  while ((1 << x.wlog) < m.w) ++x.wlog;
  while ((1 << x.hlog) < m.h) ++x.hlog;
  for (int l = 0; l < x.levels; ++l) {
    x.ofs[l] = (uint32_t)texels.size();
    texels.insert(texels.end(), lv[l].begin(), lv[l].end());
  }
  return x;
}

// Panorama de nubes: ruido fractal periodico con perspectiva hacia el horizonte.
float hashN(int x, int y) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
  h = (h ^ h >> 13) * 1274126177u;
  return (h ^ h >> 16) * (1.f / 4294967296.f);
}
float vnoise(float x, float y, int px) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  auto h = [&](int a, int b) {
    a %= px;
    if (a < 0) a += px;
    return hashN(a, b);
  };
  return mix(mix(h(xi, yi), h(xi + 1, yi), fx), mix(h(xi, yi + 1), h(xi + 1, yi + 1), fx), fy);
}
std::vector<uint8_t> makeSky() {
  std::vector<uint8_t> s(1024 * 64);
  for (int y = 0; y < 64; ++y) {
    float e = 1 - (y + .5f) / 64;
    e = e * e / 1.3f;
    const float depth = 1.f / (e + .10f);  // inverso de Gfx::prepareSky
    for (int x = 0; x < 1024; ++x) {
      float a = 0, w = .55f;
      int p = 16;
      float u = x / 1024.f;
      for (int o = 0; o < 5; ++o) {
        a += w * vnoise(u * p, depth * p * .11f + o * 17.3f, p);
        w *= .52f;
        p *= 2;
      }
      a *= 1 - .75f * clampf((e - .36f) / .3f, 0, 1);  // despejado en lo alto: alli el panorama se estira
      s[y * 1024 + x] = (uint8_t)((int)(clampf((a - .28f) * 1.55f, 0, .999f) * kColors) * 2);
    }
  }
  return s;
}

struct Tri {
  V3 p[3];
};
bool hit(const Tri& t, V3 o, V3 d, float tmax) {
  V3 e1 = t.p[1] - t.p[0], e2 = t.p[2] - t.p[0], q = cross(d, e2);
  float det = dot(e1, q);
  if (fabsf(det) < 1e-9f) return false;
  float inv = 1 / det;
  V3 s = o - t.p[0];
  float u = dot(s, q) * inv;
  if (u < 0 || u > 1) return false;
  V3 r = cross(s, e1);
  float v = dot(d, r) * inv;
  if (v < 0 || u + v > 1) return false;
  float k = dot(e2, r) * inv;
  return k > 1e-4f && k < tmax;
}
// Rejilla uniforme: acelera el trazado de rayos de oclusion.
struct Grid {
  V3 lo;
  float cell = 1;
  int nx = 1, ny = 1, nz = 1;
  std::vector<std::vector<uint32_t>> c;
  const std::vector<Tri>& t;
  mutable std::vector<uint32_t> seen;
  mutable uint32_t stamp = 0;
  explicit Grid(const std::vector<Tri>& tr) : t(tr), seen(tr.size()) {
    if (t.empty()) {
      c.resize(1);
      return;
    }
    V3 hi{-1e9f, -1e9f, -1e9f};
    lo = {1e9f, 1e9f, 1e9f};
    for (auto& k : t)
      for (auto& p : k.p) {
        lo = {fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)};
        hi = {fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)};
      }
    V3 e = hi - lo;
    cell = fmaxf(fmaxf(e.x, fmaxf(e.y, e.z)) / 28, 1e-3f);
    nx = (int)(e.x / cell) + 1;
    ny = (int)(e.y / cell) + 1;
    nz = (int)(e.z / cell) + 1;
    c.resize((size_t)nx * ny * nz);
    for (uint32_t i = 0; i < t.size(); ++i) {
      int a[3] = {99999, 99999, 99999}, b[3] = {0, 0, 0};
      for (auto& p : t[i].p) {
        int q[3] = {(int)((p.x - lo.x) / cell), (int)((p.y - lo.y) / cell), (int)((p.z - lo.z) / cell)};
        for (int k = 0; k < 3; ++k) {
          a[k] = std::min(a[k], q[k]);
          b[k] = std::max(b[k], q[k]);
        }
      }
      for (int z = a[2]; z <= b[2] && z < nz; ++z)
        for (int y = a[1]; y <= b[1] && y < ny; ++y)
          for (int x = a[0]; x <= b[0] && x < nx; ++x) c[(size_t)(z * ny + y) * nx + x].push_back(i);
    }
  }
  bool blocked(V3 o, V3 d, float tmax) const {
    ++stamp;
    const float st = cell * .45f;
    int last = -1;
    for (float k = 0; k < tmax; k += st) {
      V3 p = o + d * k;
      int x = (int)floorf((p.x - lo.x) / cell), y = (int)floorf((p.y - lo.y) / cell),
          z = (int)floorf((p.z - lo.z) / cell);
      if (x < 0 || y < 0 || z < 0 || x >= nx || y >= ny || z >= nz) continue;
      int id = (z * ny + y) * nx + x;
      if (id == last) continue;
      last = id;
      for (uint32_t i : c[id])
        if (seen[i] != stamp) {
          seen[i] = stamp;
          if (hit(t[i], o, d, tmax)) return true;
        }
    }
    return false;
  }
};
struct Group {
  std::vector<uint32_t> tris;
};
}  // namespace

int LocalTextures::add(const std::vector<Image>& img, int* palette) {
  std::vector<Mips> m;
  for (auto& i : img) {
    m.push_back(makeMips(i));
    for (auto& h : m.back().hole) std::fill(h.begin(), h.end(), (uint8_t)0);  // fachadas macizas: el hueco toma el color vecino
  }
  std::vector<const Mips*> pm;
  for (auto& i : m) pm.push_back(&i);
  std::vector<std::vector<std::vector<uint8_t>>> lv(m.size());
  Palette p;
  quantize(pm, p, lv.data());
  const int first = (int)tex.size();
  for (size_t i = 0; i < m.size(); ++i) tex.push_back(store(m[i], lv[i], texels));
  pal.push_back(p);
  *palette = (int)pal.size() - 1;
  return first;
}
Baker::Baker(const Texture* t) {
  for (int i = 0; i < T_COUNT; ++i) {
    // Los niveles reducidos de las texturas de origen ya vienen calculados con precision completa.
    Mips m;
    if (!t[i].glow.empty() || !t[i].hole.empty()) {
      m = makeMips({t[i].w, t[i].h, t[i].level[0], t[i].hole, t[i].glow});
    } else {
      m.w = t[i].w;
      m.h = t[i].h;
      m.n = t[i].levels;
      for (int l = 0; l < m.n; ++l) {
        m.px[l] = t[i].level[l];
        m.hole[l].resize(m.px[l].size());
        m.glow[l].resize(m.px[l].size());
      }
    }
    Palette p;
    std::vector<std::vector<uint8_t>> lv;
    quantize({&m}, p, &lv);
    base_.push_back(p);
    tex.push_back(store(m, lv, texels));
  }
  sky = makeSky();
}
int16_t Baker::addTexture(int w, int h, const uint16_t* px, const uint8_t* hole) {
  Image im{w, h, {px, px + w * h}, {}, {}};
  if (hole) im.hole.assign(hole, hole + w * h);
  const Mips m = makeMips(im);
  Palette p;
  std::vector<std::vector<uint8_t>> lv;
  quantize({&m}, p, &lv);
  base_.push_back(p);
  tex.push_back(store(m, lv, texels));
  return (int16_t)(tex.size() - 1);
}
uint16_t Baker::palette(const Mat& m) {
  if (m.pal >= 0) return (uint16_t)m.pal;
  const uint8_t em = m.em ? m.em : (uint8_t)(m.unlit ? EM_ALWAYS : EM_NONE);
  const uint32_t key = (uint32_t)(m.tex + 1) << 20 | (uint32_t)m.wet << 19 | (uint32_t)em << 16 | m.color;
  auto it = palOf_.find(key);
  if (it != palOf_.end()) return it->second;
  if (frozen) {
    fprintf(stderr, "bake: paleta sin registrar (tex %d color %04x)\n", m.tex, m.color);
    abort();
  }
  Palette p{};
  const RGB c = un565(m.color);
  if (m.tex < 0) {
    p.used = 1;
    p.rgb[0][0] = (uint8_t)c.r;
    p.rgb[0][1] = (uint8_t)c.g;
    p.rgb[0][2] = (uint8_t)c.b;
  } else {
    p = base_[m.tex];
    const float k[3] = {c.r / 255, c.g / 255, c.b / 255};
    for (int i = 0; i < p.used; ++i)
      for (int j = 0; j < 3; ++j) {
        float g = p.rgb[i][j], v = g * k[j];
        if (m.tex == T_PAINT) {
          const float r = clampf((g - 150) / 105, 0, 1);
          v = k[j] * (110 + .55f * g) + 88 * r * r;
        }  // barniz: reflejo blanco sobre el color
        p.rgb[i][j] = (uint8_t)clampf(v, 0, 255);
      }
  }
  p.emissive = em;
  p.wet = m.wet;
  pal.push_back(p);
  return palOf_[key] = (uint16_t)(pal.size() - 1);
}
TexBank Baker::bank() const {
  TexBank b;
  b.tex = tex.data();
  b.texels = texels.data();
  b.pal = pal.data();
  b.sky = sky.data();
  b.ntex = (uint32_t)tex.size();
  b.npal = (uint32_t)pal.size();
  b.nbytes = (uint32_t)texels.size();
  return b;
}

void Baker::bake(const Model& m, BakedMesh& out, bool ao, float fixedScale) {
  out = BakedMesh{};
  float ext = 1e-3f;
  std::vector<Tri> all;
  for (auto& p : m.parts) {
    for (auto& v : p.v) ext = fmaxf(ext, fmaxf(fabsf(v.p.x), fmaxf(fabsf(v.p.y), fabsf(v.p.z))));
    if (p.mat.alpha == 255 && !p.mat.shadow)
      for (size_t i = 0; i < p.idx.size(); i += 3)
        all.push_back({{p.v[p.idx[i]].p, p.v[p.idx[i + 1]].p, p.v[p.idx[i + 2]].p}});
  }
  const float sc = fixedScale > 0 ? fixedScale : ext * 1.001f / 32767;
  if (ext / sc > 32767) {
    fprintf(stderr, "bake: malla demasiado grande para la escala fija (%.1f m)\n", ext);
    abort();
  }
  out.mesh.scale = sc;
  out.mesh.bound = m.bound;
  const float reach = clampf(m.bound.r * .5f, .3f, 3.f);
  if (!ao) all.clear();
  const Grid grid(all);
  V3 dirs[40];
  for (int i = 0; i < 40; ++i) {
    float y = 1 - (i + .5f) / 40, r = sqrtf(1 - y * y), a = i * 2.399963f;
    dirs[i] = {r * cosf(a), y, r * sinf(a)};
  }
  for (auto& p : m.parts) {
    const size_t nt = p.idx.size() / 3;
    const bool skinned = !p.skin.empty();
    std::vector<V3> fn(nt), ce(nt);
    for (size_t t = 0; t < nt; ++t) {
      const V3 a = p.v[p.idx[t * 3]].p, b = p.v[p.idx[t * 3 + 1]].p, c = p.v[p.idx[t * 3 + 2]].p;
      fn[t] = norm(cross(b - a, c - a));
      ce[t] = (a + b + c) * (1 / 3.f);
    }
    std::vector<uint8_t> occ(p.v.size(), 255);
    if (ao)
      for (size_t i = 0; i < p.v.size(); ++i) {
        const V3 n = p.v[i].n;
        V3 o = p.v[i].p + n * (reach * .012f);
        float sum = 0, tot = 0;
        for (auto& d0 : dirs) {
          V3 d = norm(d0 + n * .001f);
          float k = dot(d, n);
          if (k < 0) {
            d = d - n * (2 * k);
            k = -k;
          }
          tot += k;
          if (!grid.blocked(o, d, reach)) sum += k;
        }
        float k = .35f + .65f * powf(sum / tot, .8f);
        // El cristal refleja el cielo: el hueco no lo oscurece tanto como al muro.
        if (p.mat.tex >= 0 && p.mat.tex < (int)base_.size() && base_[p.mat.tex].glow) k = mix(k, 1.f, .75f);
        occ[i] = (uint8_t)(255 * k);
      }
    // Grupos: primero por orientacion (para descartar los que dan la espalda), luego por espacio.
    std::vector<Group> work, done;
    Group g0;
    for (uint32_t t = 0; t < nt; ++t) g0.tris.push_back(t);
    if (!skinned && !p.mat.twoSided && !p.mat.matcap && nt >= 8) {
      Group s[6];
      for (uint32_t t : g0.tris) {
        V3 n = fn[t];
        float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z);
        s[ax >= ay && ax >= az ? (n.x > 0 ? 0 : 1)
          : ay >= az           ? (n.y > 0 ? 2 : 3)
                               : (n.z > 0 ? 4 : 5)]
            .tris.push_back(t);
      }
      for (auto& k : s)
        if (!k.tris.empty()) work.push_back(k);
    } else
      work.push_back(g0);
    while (!work.empty()) {
      Group g = std::move(work.back());
      work.pop_back();
      std::vector<uint16_t> vs;
      for (uint32_t t : g.tris)
        for (int k = 0; k < 3; ++k) vs.push_back(p.idx[t * 3 + k]);
      std::sort(vs.begin(), vs.end());
      vs.erase(std::unique(vs.begin(), vs.end()), vs.end());
      float ulo = 1e9f, uhi = -1e9f, vlo = 1e9f, vhi = -1e9f;
      V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
      for (uint16_t i : vs) {
        auto& q = p.v[i];
        ulo = fminf(ulo, q.uv.u);
        uhi = fmaxf(uhi, q.uv.u);
        vlo = fminf(vlo, q.uv.v);
        vhi = fmaxf(vhi, q.uv.v);
      }
      for (uint32_t t : g.tris) {
        lo = {fminf(lo.x, ce[t].x), fminf(lo.y, ce[t].y), fminf(lo.z, ce[t].z)};
        hi = {fmaxf(hi.x, ce[t].x), fmaxf(hi.y, ce[t].y), fmaxf(hi.z, ce[t].z)};
      }
      V3 e = hi - lo;
      if (g.tris.size() > 1 && (vs.size() > 200 || g.tris.size() > 160 || uhi - ulo > 15 || vhi - vlo > 15)) {
        int ax = e.x > e.y ? (e.x > e.z ? 0 : 2) : (e.y > e.z ? 1 : 2);
        std::sort(g.tris.begin(), g.tris.end(), [&](uint32_t a, uint32_t b) {
          return ax == 0 ? ce[a].x < ce[b].x : ax == 1 ? ce[a].y < ce[b].y : ce[a].z < ce[b].z;
        });
        Group h;
        h.tris.assign(g.tris.begin() + g.tris.size() / 2, g.tris.end());
        g.tris.resize(g.tris.size() / 2);
        work.push_back(g);
        work.push_back(h);
        continue;
      }
      Cluster c{};
#ifdef GP4_VI
      // Los vertices que comparten sitio, seguidos: Gfx los transforma una sola vez
      auto clave = [&](uint16_t i) { const V3 q = p.v[i].p; const Skin s = skinned ? p.skin[i] : Skin{}; return std::make_tuple(lroundf(q.x / sc), lroundf(q.y / sc), lroundf(q.z / sc), (int)s.a, (int)s.b, lroundf(s.w * 255), i); };
      std::sort(vs.begin(), vs.end(), [&](uint16_t a, uint16_t b) { return clave(a) < clave(b); });
#endif
      std::vector<Vtx> tmp;
      for (uint16_t i : vs) tmp.push_back(p.v[i]);
      Sphere b = computeBound(tmp);
      c.cx = b.c.x;
      c.cy = b.c.y;
      c.cz = b.c.z;
      c.r = b.r + sc * 2;
      V3 ax{0, 0, 0};
      for (uint32_t t : g.tris) ax = ax + fn[t];
      ax = norm(ax);
      float mn = 1;
      for (uint32_t t : g.tris) mn = fminf(mn, dot(ax, fn[t]));
      c.coneSin = 255;
      if (!skinned && !p.mat.twoSided && mn > .15f) {
        c.ax = (int8_t)lroundf(ax.x * 127);
        c.ay = (int8_t)lroundf(ax.y * 127);
        c.az = (int8_t)lroundf(ax.z * 127);
        c.coneSin = (uint8_t)std::min(254.f, sqrtf(1 - mn * mn) * 254 + 6);
      }
      c.tex = p.mat.tex;
      c.pal = palette(p.mat);
      c.alpha = (uint8_t)((p.mat.alpha * 32 + 127) / 255);
      c.flags = (uint8_t)((p.mat.twoSided ? CF_TWOSIDED : 0) | (p.mat.matcap ? CF_MATCAP : 0) |
                          (p.mat.alpha < 255 ? CF_BLEND : 0) | (skinned ? CF_SKINNED : 0) |
                          (p.mat.tex < 0 ? CF_FLAT : 0) | (p.mat.unlit ? CF_UNLIT : 0) |
                          (p.mat.shadow ? CF_SHADOW : 0) |
                          (p.mat.tex >= 0 && p.mat.tex < kLocalTex && tex[p.mat.tex].holes ? CF_HOLES : 0));
      if (p.mat.em == EM_ADD) c.flags = (uint8_t)((c.flags & (CF_TWOSIDED | CF_FLAT)) | CF_LIGHT);
      c.flags2 = p.mat.scroll ? CF2_SCROLL : 0;
      c.nv = (uint16_t)vs.size();
      c.nt = (uint16_t)g.tris.size();
      c.vofs = (uint32_t)out.v.size();
      c.iofs = (uint32_t)out.idx.size();
      const float u0 = floorf((ulo + uhi) / 2), v0 = floorf((vlo + vhi) / 2);
      if (uhi - ulo > 62 || vhi - vlo > 62) {
        fprintf(stderr, "bake: UV fuera de rango (tex %d: %.1f x %.1f)\n", p.mat.tex, uhi - ulo, vhi - vlo);
        abort();
      }
      for (uint16_t i : vs) {
        const Vtx& q = p.v[i];
        PVtx k{};
        k.x = (int16_t)lroundf(q.p.x / sc);
        k.y = (int16_t)lroundf(q.p.y / sc);
        k.z = (int16_t)lroundf(q.p.z / sc);
        k.nx = (int8_t)lroundf(q.n.x * 127);
        k.ny = (int8_t)lroundf(q.n.y * 127);
        k.nz = (int8_t)lroundf(q.n.z * 127);
        k.ao = p.mat.shadow || p.mat.em == EM_ADD ? (uint8_t)clampf(q.uv.u * 255, 0, 255) : occ[i];
        k.u = (int16_t)clampf(roundf((q.uv.u - u0) * kUvOne), -32767, 32767);
        k.v = (int16_t)clampf(roundf((q.uv.v - v0) * kUvOne), -32767, 32767);
        k.weight = 255;
        if (skinned) {
          const Skin& s = p.skin[i];
          k.bones = (uint8_t)(s.a << 4 | (s.b & 15));
          k.weight = (uint8_t)lroundf(clampf(s.w, 0, 1) * 255);
        }
#ifdef GP4_VI
        // Un repetido lleva marca. El peso del primer hueso es siempre de la mitad para arriba, asi que el bit alto esta libre para decirlo
        if (skinned && k.weight < 128) k.bones = (uint8_t)(k.bones << 4 | k.bones >> 4), k.weight = (uint8_t)(255 - k.weight);
        if (const PVtx* b = out.v.size() > c.vofs ? &out.v.back() : nullptr; b && b->x == k.x && b->y == k.y && b->z == k.z && (!skinned || (b->bones == k.bones && (b->weight | 128) == k.weight))) skinned ? k.weight &= 127 : k.bones = 1;
#endif
        out.v.push_back(k);
      }
      for (uint32_t t : g.tris)
        for (int k = 0; k < 3; ++k)
#ifdef GP4_VI
          out.idx.push_back((uint8_t)(std::find(vs.begin(), vs.end(), p.idx[t * 3 + k]) - vs.begin()));
#else
          out.idx.push_back((uint8_t)(std::lower_bound(vs.begin(), vs.end(), p.idx[t * 3 + k]) - vs.begin()));
#endif
#ifdef GP4_VI
      cuadra(c, out.v.data() + c.vofs, out.idx.data() + c.iofs, sc, 256, T_CLOTH);
#endif
      out.cl.push_back(c);
    }
  }
  out.link();
}
}  // namespace gp4
