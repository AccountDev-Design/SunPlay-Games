// Anade los modelos nuevos a un comun.gp4 ya hecho, sin rehornear la ciudad:
//   ampliar_comun ENTRADA.gp4 SALIDA.gp4
// Lo que ya habia no cambia ni de contenido ni de numero, asi que mundo.gp4 sigue valiendo tal cual.
#include <cstdio>
#include <cstdlib>
#include "crime_models.h"
#include "pack_writer.h"
using namespace gp4;
[[noreturn]] static void die(const char* m) { fprintf(stderr, "ampliar_comun: %s\n", m), exit(1); }
int main(int argc, char** argv) {
  if (argc < 3) die("uso: ampliar_comun ENTRADA SALIDA");
  FILE* f = fopen(argv[1], "rb");
  if (!f) die("no se puede leer la entrada");
  std::vector<uint8_t> d;
  uint8_t buf[65536];
  for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) d.insert(d.end(), buf, buf + n);
  fclose(f);
  Assets old;
  if (const char* e = old.open(d.data(), d.size())) die(e);
  if (old.find("human12")) die("ese archivo ya esta ampliado");
  const PackHeader& h = *(const PackHeader*)d.data();
  const uint8_t* b = d.data();
  auto vec = [&]<class T>(uint32_t o, uint32_t n, T*) { return std::vector<T>((const T*)(b + o), (const T*)(b + o) + n); };
  auto tex = vec(h.oTex, h.ntex, (Tex8*)nullptr);
  auto pal = vec(h.oPal, h.npal, (Palette*)nullptr);
  auto texels = vec(h.oTexels, h.ntexels, (uint8_t*)nullptr);
  auto sky = vec(h.oSky, 1024 * 64, (uint8_t*)nullptr);
  auto sets = vec(h.oSet, h.nset, (PackSet*)nullptr);
  auto extra = vec(h.oExtra, h.nExtra, (uint8_t*)nullptr);
  std::vector<BakedMesh> mesh;
  for (uint32_t i = 0; i < h.nmesh; ++i) {
    const PackMesh& p = ((const PackMesh*)(b + h.oMesh))[i];
    BakedMesh m;
    m.v = vec(h.oV + p.v * (uint32_t)sizeof(PVtx), p.nv, (PVtx*)nullptr), m.idx = vec(h.oIdx + p.idx, p.nidx, (uint8_t*)nullptr), m.cl = vec(h.oCl + p.cl * (uint32_t)sizeof(Cluster), p.ncl, (Cluster*)nullptr);
    m.mesh.scale = p.scale, m.mesh.bound = p.bound;
    mesh.push_back(std::move(m));
  }
  static Texture src[T_COUNT];
  buildTextures(src);
  Baker bk(src);
  const uint32_t ntex0 = (uint32_t)bk.tex.size(), nbytes0 = (uint32_t)bk.texels.size();
  for (uint32_t i = 0; i < ntex0; ++i)
    if (memcmp(&bk.tex[i], &tex[i], sizeof(Tex8))) die("las texturas de origen han cambiado: hay que rehornear con bake_world");
  const size_t first = mesh.size(), firstSet = sets.size();
  size_t bytes = 0;
  addCrimeModels(bk, [&](const std::string& n, const std::vector<Model>& l, float d1, float d2, bool ao) -> PackSet& {
    PackSet s{};
    snprintf(s.name, sizeof s.name, "%s", n.c_str());
    s.levels = (uint8_t)l.size(), s.d1 = d1, s.d2 = d2;
    printf("  %-8s", n.c_str());
    for (size_t i = 0; i < l.size(); ++i) {
      mesh.emplace_back();
      bk.bake(l[i], mesh.back(), ao);
      s.mesh[i] = (uint16_t)(mesh.size() - 1), bytes += mesh.back().bytes();
      printf(" %5zu", l[i].tris());
    }
    puts(" triangulos");
    sets.reserve(64 + firstSet);  // las referencias devueltas siguen siendo validas
    return sets.emplace_back(s);
  });
  const uint16_t dp = (uint16_t)h.npal;
  for (size_t i = first; i < mesh.size(); ++i)
    for (Cluster& c : mesh[i].cl) {
      c.pal = (uint16_t)(c.pal + dp);
      if (c.tex >= (int)ntex0) c.tex = (int16_t)(c.tex + (int)h.ntex - (int)ntex0);
    }
  for (size_t i = firstSet; i < sets.size(); ++i)
    for (int k = 0; k < sets[i].npaint; ++k) sets[i].paint[k] = (uint16_t)(sets[i].paint[k] + dp);
  for (size_t i = ntex0; i < bk.tex.size(); ++i) {
    Tex8 t = bk.tex[i];
    for (int l = 0; l < t.levels; ++l) t.ofs[l] += h.ntexels - nbytes0;
    tex.push_back(t);
  }
  texels.insert(texels.end(), bk.texels.begin() + nbytes0, bk.texels.end());
  pal.insert(pal.end(), bk.pal.begin(), bk.pal.end());
  PackSource s;
  s.mesh = &mesh, s.sets = &sets, s.tex = &tex, s.texels = &texels, s.pal = &pal, s.sky = &sky, s.extra = &extra;
  const std::vector<uint8_t> o = writePack(s);
  Assets check;
  if (const char* e = check.open(o.data(), o.size())) die(e);
  for (size_t i = 0; i < firstSet; ++i)
    if (memcmp(check.set(i).info, old.set(i).info, sizeof(PackSet))) die("ha cambiado un objeto anterior");
  if (!(f = fopen(argv[2], "wb")) || fwrite(o.data(), 1, o.size(), f) != o.size() || fclose(f)) die("no se puede escribir");
  printf("%s: %zu KB (+%zu), %zu paletas (+%zu), %zu objetos (+%zu)\n", argv[2], o.size() / 1024, (o.size() - d.size()) / 1024, pal.size(), bk.pal.size(), sets.size(), sets.size() - firstSet);
}
