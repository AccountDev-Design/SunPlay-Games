// Dibuja la escena comun con un motor. Host: capturas. QEMU: capturas + instrucciones.
#include "engines.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace gp4;
#ifdef QEMU
uint64_t instret();
void hostWrite(const char*, const void*, size_t);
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
#ifndef OUTDIR
#define OUTDIR "."
#endif
int main() {
  const int W = 320, H = 180;
  static Texture tex[T_COUNT];
  buildTextures(tex);
  EngineBench* e = makeEngine();
  if (!e->begin(W, H, tex)) {
    printf("%s: begin fallo\n", e->name());
    return 1;
  }
  static const char* SN[] = {"hero", "orbit", "whip", "street", "overview"};
  static const char* DN[] = {"small", "medium", "dense"};
  for (int d = 0; d < 3; ++d) {
    static BenchScene s;
    s.build((Density)d);
    e->reset();
    std::vector<Draw> dl;
    for (int shot = 0; shot < (int)Shot::Count; ++shot) {
      uint64_t sum = 0, mx = 0, geo = 0;
      const int N = 3;
      FrameStats st;
      for (int f = 0; f < N; ++f) {
        float t = .7f + f * 1.1f;
        s.update(t);
        Camera c = s.camera((Shot)shot, t);
        uint64_t g0 = instret();
        st = s.collect(c, (float)W / H, dl);
        geo += instret() - g0;
        e->prepare(dl);
        uint64_t a = instret();
        e->render(dl, c);
        uint64_t k = instret() - a;
        sum += k;
        if (k > mx) mx = k;
        if (f == 0) {
          std::string p = std::string(OUTDIR) + "/" + e->name() + "_" + DN[d] + "_" + SN[shot] + ".565";
          hostWrite(p.c_str(), e->pixels(), W * H * 2);
        }
      }
      printf("%-12s %-6s %-8s render=%9lu max=%9lu collect=%8lu draws=%4d tris=%6d skin=%5d\n", e->name(), DN[d],
             SN[shot], (unsigned long)(sum / N), (unsigned long)mx, (unsigned long)(geo / N), st.draws, st.tris,
             st.skinnedVerts);
    }
  }
  return 0;
}
