// Benchmark del motor propio en PC y en QEMU (RISC-V). En la placa se usa
// firmware/main/, con la misma escena y los mismos recorridos de camara.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "bench_scene.h"
using namespace gp4;
#ifdef QEMU
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
void profStart();
void profStop(const char*);
extern const uint8_t gp4_pack[];
extern const uint32_t gp4_pack_size;
#else
#include <chrono>
static uint64_t instret() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
static void hostWrite(const char* p, const void* d, size_t n) {
  FILE* f = fopen(p, "wb");
  if (f) {
    fwrite(d, 1, n, f);
    fclose(f);
  }
}
#endif
#ifndef PROFILE_FIRST
#define PROFILE_FIRST 0
#endif
#ifndef OUTDIR
#define OUTDIR "."
#endif
int main(int argc, char** argv) {
  const int W = 320, H = 180;
  Assets a;
  (void)argc;
  (void)argv;
#ifdef QEMU
  const char* err = a.open(gp4_pack, gp4_pack_size);
  const char* out = OUTDIR;
#else
  static std::vector<uint32_t> blob;
  FILE* f = fopen(argc > 1 ? argv[1] : "assets.gp4", "rb");
  if (!f) {
    printf("no encuentro el paquete\n");
    return 1;
  }
  fseek(f, 0, SEEK_END);
  const size_t n = (size_t)ftell(f);
  rewind(f);
  blob.resize(n / 4 + 1);
  if (fread(blob.data(), 1, n, f) != n) return 1;
  fclose(f);
  const char* err = a.open(blob.data(), n);
  const char* out = argc > 2 ? argv[2] : OUTDIR;
#endif
  if (err) {
    printf("recursos: %s\n", err);
    return 1;
  }
  static Gfx g;
  alignas(4) static uint16_t color[W * H];
  static uint32_t work[Gfx::workSize(H) / 2];
  static STri tris[12000];
  static uint32_t scratch[Gfx::kScratch * 2 / 4];
  static uint32_t tables[Gfx::tablesSize() / 4 + 1];
  std::vector<uint16_t> lut(a.bank().npal * kColors * kLevels);
  GfxBuffers b;
  b.color = color;
  b.work = (uint16_t*)work;
  b.lut = lut.data();
  b.tris = tris;
  b.maxTris = 12000;
  b.scratch = (uint8_t*)scratch;
  b.tables = tables;
  uint64_t t0 = instret();
  if (!g.begin(W, H, a.bank(), b)) {
    printf("begin fallo\n");
    return 1;
  }
  printf("tablas de luz: %lu (%u paletas)\n", (unsigned long)(instret() - t0), (unsigned)a.bank().npal);
#ifdef PROFILE
  profStart();
#endif
  printf("%-6s %-8s %9s %9s | %8s %8s %8s %8s | %4s %5s %6s %6s\n", "escena", "toma", "media", "pico", "escena",
         "ordenar", "geom", "relleno", "obj", "grup", "tri-in", "tri-out");
  int only = 0;  // 1..3 = una sola densidad
#ifdef QEMU
  only = *(volatile int*)0x8F000000;
#endif
  for (int d = PROFILE_FIRST; d < (int)Density::Count; ++d) {
    if (only && only != d + 1) continue;
    static BenchScene s;
    if (!s.build(a, (Density)d)) return 1;
    for (int k = 0; k < (int)Shot::Count; ++k) {
      const int N = 4;
      uint64_t sum = 0, mx = 0, ph[4] = {};
      GfxStats st, acc;
      for (int i = 0; i < N; ++i) {
        const float t = .7f + i * 1.1f;
        uint64_t p0 = instret();
        s.update(t);
        const Camera c = s.camera((Shot)k, t);
        g.beginFrame(c);
        s.submit(g, c);
        uint64_t p1 = instret();
        g.endScene();
        uint64_t p2 = instret();
        g.geometry(0);
        g.geometry(1);
        uint64_t p3 = instret();
        g.raster(0);
        uint64_t p4 = instret();
        ph[0] += p1 - p0;
        ph[1] += p2 - p1;
        ph[2] += p3 - p2;
        ph[3] += p4 - p3;
        sum += p4 - p0;
        if (p4 - p0 > mx) mx = p4 - p0;
        st = g.stats();
        acc.objects += st.objects - st.objectsCulled;
        acc.clusters += st.clusters - st.clustersCulled;
        acc.trisIn += st.trisIn;
        acc.trisOut += st.trisOut;
        acc.trisDropped += st.trisDropped;
        if (i == 0) {
          std::string p = std::string(out) + "/p4_" + kDensityName[d] + "_" + kShotName[k] + ".565";
          hostWrite(p.c_str(), color, sizeof color);
        }
      }
      printf("%-6s %-8s %9lu %9lu | %8lu %8lu %8lu %8lu | %4d %5d %6d %6d%s\n", kDensityName[d], kShotName[k],
             (unsigned long)(sum / N), (unsigned long)mx, (unsigned long)(ph[0] / N), (unsigned long)(ph[1] / N),
             (unsigned long)(ph[2] / N), (unsigned long)(ph[3] / N), acc.objects / N, acc.clusters / N,
             acc.trisIn / N, acc.trisOut / N, acc.trisDropped ? " DESBORDE" : "");
    }
  }
#ifdef PROFILE
  profStop(OUTDIR "/prof.bin");
#endif
  return 0;
}
