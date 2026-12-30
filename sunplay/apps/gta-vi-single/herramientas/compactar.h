#pragma once
// Escribe coches.bin: ver src/compacta.h. Dos pasadas: primero se cuentan los simbolos de todo el catalogo, y con ellos se hacen las tablas.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <queue>
#include <unordered_map>
#include <vector>
#include "../src/compacta.h"
#include "gp4/bake.h"
#include "gp4/pack.h"
namespace vi {
struct CarWriter {
  struct Sym { uint8_t stream, bits; uint16_t v; };          // bits > 0: sin tabla
  using Piece = std::vector<Sym>;
  static int find(const Recent& r, int32_t x) { for (int k = 0; k < r.n; ++k) if (r.v[k] == x) return k; return -1; }
  static void value(Piece& o, uint8_t s, Recent& r, int32_t x) {
    const int k = find(r, x);
    if (k >= 0) { o.push_back({s, 0, (uint16_t)k}); r.front(k); return; }
    if (x < -8192 || x > 8191) fprintf(stderr, "compactar: %d no cabe\n", x), exit(1);
    o.push_back({s, 0, kNew}), o.push_back({s, 14, (uint16_t)(x + 8192)}), r.add(x);
  }
  static uint32_t need(const BakedMesh* const* m, int n) {   // memoria de la pieza abierta
    uint32_t at = (sizeof(CarPiece) + 7) & ~7u;
    for (int i = 0; i < n; ++i) if (m[i] && !m[i]->cl.empty()) at = (uint32_t)((at + m[i]->v.size() * sizeof(PVtx) + m[i]->cl.size() * sizeof(Cluster) + m[i]->idx.size() + 7) & ~(size_t)7);
    return at;
  }
  static Piece piece(const BakedMesh* a, const BakedMesh* c = nullptr) {
    Piece o;
    auto byte = [&](uint32_t v) { o.push_back({CS_HEAD, 0, (uint16_t)(v & 255)}); };
    auto word = [&](uint32_t v) { byte(v), byte(v >> 8); };
    auto len = [&](float v, bool up = false) { word((uint32_t)(int32_t)(up ? ceilf(v / kCarUnit) + 2 : lroundf(v / kCarUnit))); };
    const BakedMesh* list[kMeshes] = {a, c};
    for (const BakedMesh* m : list) {
      if (!m || m->cl.empty()) { word(0), word(0), byte(0); continue; }
      word((uint32_t)m->v.size()), word((uint32_t)m->idx.size() / 3), byte((uint32_t)m->cl.size());
      len(m->mesh.bound.c.x), len(m->mesh.bound.c.y), len(m->mesh.bound.c.z), len(m->mesh.bound.r, true);
      Recent X, Y, Z, N, U;
      std::vector<std::array<int, 5>> done;                  // x, y, z y normal en octaedro
      std::unordered_map<uint64_t, int> last;                // el ultimo vertice con esa posicion y normal
      auto key = [](int x, int y, int z, int p, int q) { return ((uint64_t)(uint16_t)x << 48 | (uint64_t)(uint16_t)y << 32 | (uint64_t)(uint16_t)z << 16 | (uint64_t)(p + kOct) << 8 | (uint64_t)(q + kOct)); };
      uint32_t bone = 0;
      int ao = 31;
      for (const Cluster& k : m->cl) {
        byte(k.flags), byte(k.alpha), word((uint16_t)k.tex), word(k.pal), byte(k.nv), byte(k.nt), byte(k.flags2 >> 8);
        if (k.nv > 200 || k.nt > 255 || k.flags2 & 255) fprintf(stderr, "compactar: grupo de %d vertices y %d triangulos\n", k.nv, k.nt), exit(1);
        len(k.cx), len(k.cy), len(k.cz), len(k.r, true), byte((uint8_t)k.ax), byte((uint8_t)k.ay), byte((uint8_t)k.az), byte(k.coneSin);
        const bool uv = k.tex >= 0 && !(k.flags & CF_MATCAP);
        std::vector<int> num(k.nv, -1);
        int seen = 0;
        for (uint32_t i = k.iofs; i < k.iofs + k.nt * 3u; ++i) {
          const int id = m->idx[i];
          if (num[(size_t)id] >= 0) { o.push_back({CS_IDX, 0, (uint16_t)(seen - num[(size_t)id])}); continue; }
          num[(size_t)id] = seen++, o.push_back({CS_IDX, 0, 0});
          const PVtx& q = m->v[k.vofs + (uint32_t)id];
          const float s = m->mesh.scale / kCarUnit;
          const int x = (int)lroundf(q.x * s), y = (int)lroundf(q.y * s), z = (int)lroundf(q.z * s);
          int p0, p1;
          oct(q, p0, p1);
          // El espejo exacto de uno anterior: se compara la normal tal como quedara al leerla
          int8_t me[3];
          octNormal(p0, p1, me);
          int ref = 0;
          for (int e0 = -1; e0 <= 1 && !ref; ++e0) for (int e1 = -1; e1 <= 1 && !ref; ++e1) {
            int m0, m1; PVtx f{}; f.nx = (int8_t)-me[0], f.ny = me[1], f.nz = me[2];
            oct(f, m0, m1);
            m0 += e0, m1 += e1;
            if (abs(m0) > kOct || abs(m1) > kOct) continue;
            const auto it = last.find(key(-x, y, z, m0, m1));
            if (it == last.end() || (int)done.size() - it->second > 254) continue;
            int8_t he[3];
            octNormal(m0, m1, he);
            if (abs(he[0] + me[0]) <= 6 && abs(he[1] - me[1]) <= 6 && abs(he[2] - me[2]) <= 6) ref = (int)done.size() - it->second;
          }
          o.push_back({CS_MIRROR, 0, (uint16_t)ref});
          if (!ref) {
            value(o, CS_X, X, x), value(o, CS_Y, Y, y), value(o, CS_Z, Z, z);
            const int nn = (p0 + kOct) << 8 | (p1 + kOct), r = find(N, nn);
            if (r >= 0) o.push_back({CS_NORMAL, 0, (uint16_t)r}), N.front(r);
            else o.push_back({CS_NORMAL, 0, kNew}), o.push_back({CS_NA, 0, (uint16_t)(p0 + kOct)}), o.push_back({CS_NB, 0, (uint16_t)(p1 + kOct)}), N.add(nn);
            const int a5 = (q.ao * 31 + 127) / 255;
            o.push_back({CS_AO, 0, (uint16_t)((a5 - ao) & 31)}), ao = a5;
          }
          o.push_back({CS_BONE, 0, (uint16_t)(bone ^ (uint32_t)(q.bones >> 4))}), bone = q.bones >> 4;
          if (uv) value(o, CS_UV, U, (int)lroundf(q.u / 16.f)), value(o, CS_UV, U, (int)lroundf(q.v / 16.f));
          last[key(x, y, z, p0, p1)] = (int)done.size(), done.push_back({x, y, z, p0, p1});
        }
        if (seen != k.nv) fprintf(stderr, "compactar: vertices sueltos\n"), exit(1);
      }
    }
    return o;
  }
  static void oct(const PVtx& q, int& a, int& b) {
    const float s = 1.f / (float)std::max(1, abs(q.nx) + abs(q.ny) + abs(q.nz));
    float x = q.nx * s, y = q.ny * s;
    if (q.nz < 0) { const float t = x; x = (1 - fabsf(y)) * (t >= 0 ? 1.f : -1.f), y = (1 - fabsf(t)) * (y >= 0 ? 1.f : -1.f); }
    a = (int)lroundf(x * kOct), b = (int)lroundf(y * kOct);
  }
  // Longitudes de Huffman con tope
  static void lengths(const uint64_t* f, uint8_t* len) {
    std::vector<uint64_t> w(f, f + 256);
    for (;;) {
      struct N { uint64_t w; int l, r; };
      std::vector<N> t;
      using Q = std::pair<uint64_t, int>;
      std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
      for (int i = 0; i < 256; ++i) { t.push_back({w[(size_t)i], -1, -1}); if (w[(size_t)i]) q.push({w[(size_t)i], i}); }
      memset(len, 0, 256);
      if (q.empty()) return;
      if (q.size() == 1) { len[q.top().second] = 1; return; }
      while (q.size() > 1) { const Q a = q.top(); q.pop(); const Q b = q.top(); q.pop(); t.push_back({a.first + b.first, a.second, b.second}), q.push({a.first + b.first, (int)t.size() - 1}); }
      int most = 0;
      std::vector<std::pair<int, int>> st{{q.top().second, 0}};
      while (!st.empty()) { const auto [n, d] = st.back(); st.pop_back(); if (t[(size_t)n].l < 0) len[n] = (uint8_t)d, most = std::max(most, d); else st.push_back({t[(size_t)n].l, d + 1}), st.push_back({t[(size_t)n].r, d + 1}); }
      if (most <= kCarMaxBits) return;
      for (auto& x : w) if (x) x = x / 2 + 1;
    }
  }
  static std::vector<uint8_t> file(const std::vector<std::array<Piece, kCarLevels>>& m, const std::vector<std::array<uint32_t, kCarLevels>>& mem) {
    static uint64_t f[CS_COUNT][256];
    static uint8_t len[CS_COUNT][256];
    static uint16_t code[CS_COUNT][256];
    for (auto& a : m) for (auto& p : a) for (const Sym& s : p) if (!s.bits) ++f[s.stream][s.v];
    for (int s = 0; s < CS_COUNT; ++s) {
      lengths(f[s], len[s]);
      uint32_t c = 0;
      for (int l = 1; l <= kCarMaxBits; ++l, c <<= 1)
        for (int k = 0; k < 256; ++k) if (len[s][k] == l) { uint32_t r = 0; for (int b = 0; b < l; ++b) r |= (c >> b & 1) << (l - 1 - b); code[s][k] = (uint16_t)r, ++c; }
    }
    CarFileHeader h{kCarMagic, (uint32_t)m.size(), {}, {}};
    std::vector<CarEntry> e(m.size());
    std::vector<uint8_t> o(sizeof h + e.size() * sizeof(CarEntry) + sizeof len);
    for (size_t i = 0; i < m.size(); ++i) {
      e[i].ofs = (uint32_t)o.size();
      for (int l = 0; l < kCarLevels; ++l) {
        o.push_back(0), o.push_back(0);              // sitio de la suma
        const size_t at = o.size();
        uint64_t acc = 0;
        int have = 0;
        auto put = [&](uint32_t v, int n) { acc |= (uint64_t)v << have, have += n; while (have >= 8) o.push_back((uint8_t)acc), acc >>= 8, have -= 8; };
        for (const Sym& s : m[i][(size_t)l]) s.bits ? put(s.v, s.bits) : put(code[s.stream][s.v], len[s.stream][s.v]);
        if (have) o.push_back((uint8_t)acc);
        const uint16_t crc = (uint16_t)crc32(o.data() + at, o.size() - at);
        o[at - 2] = (uint8_t)crc, o[at - 1] = (uint8_t)(crc >> 8);
        const size_t n = o.size() - at + 2;
        if (n > 65535) fprintf(stderr, "compactar: pieza de %zu\n", n), exit(1);
        e[i].size[l] = (uint16_t)n, e[i].mem[l] = (uint16_t)((mem[i][(size_t)l] + 7) / 8);
        h.packed[l] = std::max(h.packed[l], (uint32_t)n), h.most[l] = std::max(h.most[l], mem[i][(size_t)l]);
      }
    }
    memcpy(o.data(), &h, sizeof h), memcpy(o.data() + sizeof h, e.data(), e.size() * sizeof(CarEntry)), memcpy(o.data() + sizeof h + e.size() * sizeof(CarEntry), len, sizeof len);
    return o;
  }
};
}  // namespace vi
