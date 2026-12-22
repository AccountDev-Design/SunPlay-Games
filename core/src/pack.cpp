#include "gp4/pack.h"
#include <cstdlib>
#include <cstring>
namespace gp4 {
uint32_t crc32(const void* data, size_t n, uint32_t seed) {
  static uint32_t t[16];
  if (!t[1])
    for (uint32_t i = 0; i < 16; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 4; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
      t[i] = c;
    }
  uint32_t c = ~seed;
  for (const uint8_t* p = (const uint8_t*)data; n--; ++p) {
    c ^= *p;
    c = t[c & 15] ^ c >> 4;
    c = t[c & 15] ^ c >> 4;
  }
  return ~c;
}
uint32_t packCrc(const void* blob, size_t n) {
  PackHeader h = *(const PackHeader*)blob;
  h.crc = 0;  // la cabecera tambien se protege
  return crc32((const uint8_t*)blob + sizeof h, n - sizeof h, crc32(&h, sizeof h));
}
void Assets::close() {
  mesh_.clear();
  sets_.clear();
  bank_ = TexBank{};
  local_ = LocalBank{};
  extra_ = nullptr;
  nextra_ = 0;
}
void* (*packAlloc)(size_t) = malloc;
void (*packFree)(void*) = free;
const char* Assets::open(const void* blob, size_t size, const Assets* common, bool checkCrc) {
  const uint8_t* b = (const uint8_t*)blob;
  const PackHeader& h = *(const PackHeader*)blob;
  close();
  if (!blob || size < sizeof h || h.magic != kPackMagic) return "no es un paquete GP4";
  if (h.version != kPackVersion) return "version de paquete distinta";
  if (h.size > size || h.size < sizeof h) return "paquete incompleto";
  auto fits = [&](uint32_t ofs, uint64_t n, size_t each) {
    return ofs % 4 == 0 && ofs >= sizeof h && ofs + n * each <= h.size;
  };
  if (!fits(h.oTex, h.ntex, sizeof(Tex8)) || !fits(h.oPal, h.npal, sizeof(Palette)) ||
      !fits(h.oTexels, h.ntexels, 1) || (!common && !fits(h.oSky, 1024 * 64, 1)) || !fits(h.oMesh, h.nmesh, sizeof(PackMesh)) ||
      !fits(h.oSet, h.nset, sizeof(PackSet)) || !fits(h.oV, h.nv, sizeof(PVtx)) || !fits(h.oIdx, h.nidx, 1) ||
      !fits(h.oCl, h.ncl, sizeof(Cluster)) || !fits(h.oExtra, h.nExtra, 1))
    return "tabla de contenidos corrupta";
  if (checkCrc && packCrc(blob, h.size) != h.crc) return "suma de comprobacion incorrecta";
  bank_.tex = (const Tex8*)(b + h.oTex);
  bank_.texels = b + h.oTexels;
  bank_.pal = (const Palette*)(b + h.oPal);
  bank_.sky = common ? nullptr : b + h.oSky;
  bank_.ntex = h.ntex;
  bank_.npal = h.npal;
  bank_.nbytes = h.ntexels;
  local_.tex = bank_.tex;
  local_.texels = bank_.texels;
  extra_ = b + h.oExtra;
  nextra_ = h.nExtra;
  for (uint32_t i = 0; i < h.ntex; ++i) {
    const Tex8& t = bank_.tex[i];
    if (t.levels < 1 || t.levels > 7 || t.wlog > 8 || t.hlog > 8) return "textura invalida";
    for (int l = 0; l < t.levels; ++l) {
      int w = t.wlog - l, k = t.hlog - l;
      if ((uint64_t)t.ofs[l] + (1u << ((w < 0 ? 0 : w) + (k < 0 ? 0 : k))) > h.ntexels)
        return "textura fuera de rango";
    }
  }
  // Un sector usa texturas del paquete comun y, con la marca kLocal*, las suyas.
  auto texOk = [&](int t) {
    return t < 0 || (!common ? t < (int)h.ntex : t >= kLocalTex ? t - kLocalTex < (int)h.ntex : t < (int)common->bank_.ntex);
  };
  auto palOk = [&](uint32_t p) {
    return !common ? p < h.npal : p >= kLocalPal ? p - kLocalPal < h.npal : p < common->bank_.npal;
  };
  mesh_.reserve(h.nmesh), sets_.reserve(h.nset);
  const PackMesh* pm = (const PackMesh*)(b + h.oMesh);
  const PVtx* V = (const PVtx*)(b + h.oV);
  const uint8_t* I = b + h.oIdx;
  const Cluster* C = (const Cluster*)(b + h.oCl);
  for (uint32_t i = 0; i < h.nmesh; ++i) {
    const PackMesh& p = pm[i];
    if ((uint64_t)p.v + p.nv > h.nv || (uint64_t)p.idx + p.nidx > h.nidx || (uint64_t)p.cl + p.ncl > h.ncl)
      return "malla fuera de rango";
    for (uint32_t c = p.cl; c < p.cl + p.ncl; ++c) {
      const Cluster& k = C[c];
      if (k.nv > 256 || (uint64_t)k.vofs + k.nv > p.nv || (uint64_t)k.iofs + k.nt * 3u > p.nidx ||
          !texOk(k.tex) || !palOk(k.pal))
        return "grupo fuera de rango";
      const uint8_t* id = I + p.idx + k.iofs;
      for (uint32_t t = 0; t < k.nt * 3u; ++t)
        if (id[t] >= k.nv) return "indice fuera de rango";
    }
    Mesh m;
    m.scale = p.scale;
    m.bound = p.bound;
    m.v = V + p.v;
    m.nv = p.nv;
    m.idx = I + p.idx;
    m.nidx = p.nidx;
    m.cl = C + p.cl;
    m.ncl = p.ncl;
    m.local = common ? &local_ : nullptr;
    mesh_.push_back(m);
  }
  const PackSet* ps = (const PackSet*)(b + h.oSet);
  for (uint32_t i = 0; i < h.nset; ++i) {
    ObjSet s;
    s.info = ps + i;
    s.levels = ps[i].levels;
    s.d1 = ps[i].d1;
    s.d2 = ps[i].d2;
    if (s.levels < 1 || s.levels > 3 || ps[i].npaint > 8 || ps[i].name[23]) return "objeto invalido";
    for (int l = 0; l < s.levels; ++l) {
      if (ps[i].mesh[l] >= mesh_.size()) return "objeto fuera de rango";
      s.lod[l] = &mesh_[ps[i].mesh[l]];
    }
    for (int l = 0; l < ps[i].npaint; ++l)
      if (ps[i].paint[l] >= h.npal) return "pintura fuera de rango";
    sets_.push_back(s);
  }
  return nullptr;
}
const ObjSet* Assets::find(const char* name) const {
  for (auto& s : sets_)
    if (!strcmp(s.info->name, name)) return &s;
  return nullptr;
}
}  // namespace gp4
