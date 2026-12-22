#pragma once
// Junta mallas, texturas y datos en un paquete GP4 (ver core/include/gp4/pack.h).
#include <cstring>
#include "gp4/bake.h"
#include "gp4/pack.h"
namespace gp4 {
struct PackSource {
  const std::vector<BakedMesh>* mesh = nullptr;
  const std::vector<PackSet>* sets = nullptr;
  const std::vector<Tex8>* tex = nullptr;
  const std::vector<uint8_t>* texels = nullptr;
  const std::vector<Palette>* pal = nullptr;
  const std::vector<uint8_t>* sky = nullptr;
  const std::vector<uint8_t>* extra = nullptr;
};
inline std::vector<uint8_t> writePack(const PackSource& s) {
  PackHeader h{};
  h.magic = kPackMagic;
  h.version = kPackVersion;
  std::vector<uint8_t> o(sizeof h);
  auto put = [&](const void* p, size_t n) {
    while (o.size() % 16) o.push_back(0);
    const uint32_t at = (uint32_t)o.size();
    if (n) o.insert(o.end(), (const uint8_t*)p, (const uint8_t*)p + n);
    return at;
  };
  std::vector<PackMesh> pm;
  std::vector<PVtx> v;
  std::vector<uint8_t> idx;
  std::vector<Cluster> cl;
  if (s.mesh)
    for (auto& m : *s.mesh) {
      pm.push_back({m.mesh.scale, m.mesh.bound, (uint32_t)v.size(), (uint32_t)m.v.size(), (uint32_t)idx.size(),
                    (uint32_t)m.idx.size(), (uint32_t)cl.size(), (uint32_t)m.cl.size()});
      v.insert(v.end(), m.v.begin(), m.v.end());
      idx.insert(idx.end(), m.idx.begin(), m.idx.end());
      cl.insert(cl.end(), m.cl.begin(), m.cl.end());
    }
  auto n = [](auto* p) { return p ? (uint32_t)p->size() : 0u; };
  auto d = [](auto* p) { return p ? (const void*)p->data() : nullptr; };
  h.ntex = n(s.tex);
  h.npal = n(s.pal);
  h.ntexels = n(s.texels);
  h.nmesh = (uint32_t)pm.size();
  h.nset = n(s.sets);
  h.nv = (uint32_t)v.size();
  h.nidx = (uint32_t)idx.size();
  h.ncl = (uint32_t)cl.size();
  h.oTex = put(d(s.tex), h.ntex * sizeof(Tex8));
  h.oPal = put(d(s.pal), h.npal * sizeof(Palette));
  h.oTexels = put(d(s.texels), h.ntexels);
  if (s.sky) h.oSky = put(s.sky->data(), s.sky->size());
  h.oMesh = put(pm.data(), pm.size() * sizeof(PackMesh));
  h.oSet = put(d(s.sets), h.nset * sizeof(PackSet));
  h.oV = put(v.data(), v.size() * sizeof(PVtx));
  h.oIdx = put(idx.data(), idx.size());
  h.oCl = put(cl.data(), cl.size() * sizeof(Cluster));
  h.oExtra = put(d(s.extra), n(s.extra));
  h.nExtra = n(s.extra);
  while (o.size() % 16) o.push_back(0);
  h.size = (uint32_t)o.size();
  memcpy(o.data(), &h, sizeof h);
  h.crc = packCrc(o.data(), o.size());
  memcpy(o.data(), &h, sizeof h);
  return o;
}
}  // namespace gp4
