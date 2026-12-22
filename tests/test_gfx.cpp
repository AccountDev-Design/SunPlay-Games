// Pruebas automaticas del motor (seccion "errores graficos" del encargo).
//   test_gfx assets.gp4 [duracion] [prueba]     prueba 0 = todas
// Cada prueba compara imagenes completas, bit a bit.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <thread>
#include "bench_scene.h"
using namespace gp4;
constexpr int W = 320, H = 180;
static int failures = 0;
#define CHECK(c, ...)      \
  do {                     \
    if (!(c)) {            \
      ++failures;          \
      printf("  FALLO: "); \
      printf(__VA_ARGS__); \
      printf("\n");        \
    }                      \
  } while (0)

struct Rig {  // un motor completo con sus memorias
  std::unique_ptr<Gfx> g{new Gfx};
  std::vector<uint32_t> color, work, scratch;
  std::vector<uint16_t> lut;
  std::vector<STri> tris;
  std::vector<uint32_t> tables;
  Rig(const Assets& a, int strips = 6, int maxTris = 12000, uint32_t dirt = 0)
      : color(W * H / 2, dirt),
        work(Gfx::workSize(H) / 2, dirt),
        scratch(Gfx::kScratch / 2, dirt),
        lut(a.bank().npal * kColors * kLevels),
        tris(maxTris),
        tables(Gfx::tablesSize() / 4 + 1, dirt) {
    GfxBuffers b;
    b.color = px();
    b.work = (uint16_t*)work.data();
    b.lut = lut.data();
    b.tris = tris.data();
    b.maxTris = maxTris;
    b.scratch = (uint8_t*)scratch.data();
    b.tables = tables.data();
    if (!g->begin(W, H, a.bank(), b, strips)) {
      printf("begin\n");
      exit(1);
    }
  }
  uint16_t* px() { return (uint16_t*)color.data(); }
  void frame(BenchScene& s, const Camera& c, bool threads = false) {
    g->beginFrame(c);
    s.submit(*g, c);
    g->endScene();
    if (threads) {
      std::thread t([&] { g->geometry(1); });
      g->geometry(0);
      t.join();
      std::thread u([&] { g->raster(1); });
      g->raster(0);
      u.join();
    } else {
      g->geometry(0);
      g->geometry(1);
      g->raster(0);
    }
  }
};
static Camera randomCam(Rng& r) {
  Camera c;
  c.eye = {r.r(-13, 13), r.r(.3f, r.f() < .2f ? 40.f : 4.f), r.r(-60, 60)};
  float a = r.r(0, 6.283f), p = r.r(-1.4f, 1.4f);
  c.at = c.eye + V3{cosf(a) * cosf(p), sinf(p), sinf(a) * cosf(p)};
  c.fovY = r.r(30, 85);
  return c;
}
static bool same(const Rig& a, const Rig& b) { return a.color == b.color; }

int main(int argc, char** argv) {
  std::vector<uint32_t> blob;
  FILE* f = fopen(argc > 1 ? argv[1] : "assets.gp4", "rb");
  if (!f) {
    printf("falta el paquete\n");
    return 2;
  }
  fseek(f, 0, SEEK_END);
  const size_t n = (size_t)ftell(f);
  rewind(f);
  blob.resize(n / 4 + 1);
  if (fread(blob.data(), 1, n, f) != n) return 2;
  fclose(f);
  Assets a;
  if (const char* e = a.open(blob.data(), n)) {
    printf("paquete: %s\n", e);
    return 2;
  }
  const int K = argc > 2 ? atoi(argv[2]) : 1;  // factor de duracion
  const int only = argc > 3 ? atoi(argv[3]) : 0;
  static BenchScene s;
  s.build(a, Density::Dense);

  if (!only || only == 1) {
    printf("1. camara inmovil: 60 frames identicos (sin parpadeo)\n");
    Rig r(a);
    s.update(1.3f);
    const Camera c = s.camera(Shot::Hero, 0);
    r.frame(s, c);
    const auto first = r.color;
    int bad = 0;
    for (int i = 0; i < 60; ++i) {
      r.frame(s, c);
      bad += r.color != first;
    }
    CHECK(!bad, "%d frames distintos", bad);
  }
  if (!only || only == 2) {
    printf("2. sin restos: secuencia larga == motor recien creado, con memoria sucia\n");
    Rig r(a);
    Rng rng(5);
    int bad = 0;
    for (int i = 0; i < 60 * K; ++i) {
      s.update(i * .21f);
      const Camera c = randomCam(rng);
      r.frame(s, c);
      if (i % 4 == 0) {
        Rig fresh(a, 6, 12000, 0xDEADBEEF ^ i * 7919u);
        fresh.frame(s, c);
        bad += !same(r, fresh);
      }
    }
    CHECK(!bad, "%d frames con restos", bad);
  }
  if (!only || only == 3) {
    printf("3. giro de 360 grados, lento y rapido, y camara dentro de objetos\n");
    Rig r(a), q(a);
    int magenta = 0, dirty = 0, diff = 0;
    for (int i = 0; i < 180 * K; ++i) {
      const float t = i / 30.f;
      s.update(t);
      Camera c = s.camera(i & 1 ? Shot::Whip : Shot::Orbit, t * (i & 2 ? 1.f : 3.f));
      if (i % 5 == 0) c.eye = {5.4f, .9f, 1.5f};
      r.frame(s, c);
      memset(q.color.data(), i & 1 ? 0xFF : 0, q.color.size() * 4);
      q.frame(s, c);
      diff += !same(r, q);
      for (int k = 0; k < W * H; ++k) magenta += r.px()[k] == 0xF81F;
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) dirty += ((uint16_t*)r.work.data())[(y * 2 + 1) * Gfx::kPitch + x] != 0;
    }
    CHECK(!magenta, "%d pixeles con paleta invalida", magenta);
    CHECK(!dirty, "%d profundidades sin limpiar", dirty);
    CHECK(!diff, "%d frames dependen del contenido previo", diff);
  }
  if (!only || only == 4) {
    printf("4. dos nucleos y distinto numero de franjas dan la misma imagen\n");
    Rig one(a, 1), six(a, 6), many(a, 15);
    Rng rng(11);
    int d6 = 0, d15 = 0;
    for (int i = 0; i < 40 * K; ++i) {
      s.update(i * .37f);
      const Camera c = i % 3 ? randomCam(rng) : s.camera((Shot)(i % 5), i * .3f);
      one.frame(s, c);
      six.frame(s, c, true);
      many.frame(s, c, true);
      d6 += !same(one, six);
      d15 += !same(one, many);
    }
    CHECK(!d6 && !d15, "6 franjas: %d distintos, 15 franjas: %d distintos", d6, d15);
  }
  if (!only || only == 5) {
    printf("5. sin grietas: mirando al suelo no asoma el cielo\n");
    Rig r(a);
    Environment e;
    e.fog = e.zenith = e.cloud = {1, 0, 1};
    e.fogMax = 0;
    r.g->setEnvironment(e);
    Rng rng(3);
    long holes = 0;
    for (int i = 0; i < 80 * K; ++i) {
      Camera c = randomCam(rng);
      c.eye.y = rng.r(1.2f, 9);
      const float yaw = rng.r(0, 6.283f), p = rng.r(-1.45f, -.95f);
      c.at = c.eye + V3{cosf(yaw) * cosf(p), sinf(p), sinf(yaw) * cosf(p)};
      c.fovY = 50;
      r.frame(s, c);
      for (int k = 0; k < W * H; ++k) holes += r.px()[k] == 0xF81F;
    }
    CHECK(!holes, "%ld pixeles de cielo a traves del suelo", holes);
  }
  if (!only || only == 6) {
    printf("6. falta de memoria: se pierde detalle lejano pero no se corrompe nada\n");
    Rig r(a, 6, 600);
    Rng rng(8);
    int dropped = 0;
    for (int i = 0; i < 30; ++i) {
      r.frame(s, randomCam(rng));
      dropped += r.g->stats().trisDropped;
    }
    CHECK(dropped > 0, "la prueba no llego a desbordar");
  }
  if (!only || only == 7) {
    printf("7. cambio de luz repartido entre frames == cambio de golpe\n");
    Rig x(a), y(a);
    Environment e;
    e.sun = {.9f, .5f, .3f};
    e.ambient = {.2f, .25f, .4f};
    e.sunDir = {.9f, .2f, 0};
    x.g->setEnvironment(e);
    y.g->setEnvironment(e, 5);
    int steps = 0;
    while (y.g->relighting()) {
      y.g->continueRelight(5);
      ++steps;
    }
    const Camera c = s.camera(Shot::Street, 2);
    x.frame(s, c);
    y.frame(s, c);
    CHECK(same(x, y), "imagen distinta");
    CHECK(steps > 4, "no se repartio");
  }
  if (!only || only == 8) {
    printf("8. paquetes danados: siempre se rechazan\n");
    int accepted = 0;
    Rng rng(21);
    auto* bytes = (uint8_t*)blob.data();
    for (int i = 0; i < 40; ++i) {
      const size_t at = i < 20 ? (size_t)rng.i(sizeof(PackHeader) - 12) : (size_t)(rng.u() % n);
      const uint8_t old = bytes[at];
      bytes[at] ^= (uint8_t)(1 << rng.i(8));
      Assets b;
      if (!b.open(blob.data(), n)) {
        ++accepted;
        printf("  aceptado con el byte %zu cambiado\n", at);
      }
      bytes[at] = old;
    }
    Assets b;
    CHECK(b.open(blob.data(), n / 2) != nullptr, "acepta un paquete cortado");
    CHECK(!accepted, "%d paquetes danados aceptados", accepted);
    CHECK(!b.open(blob.data(), n), "ya no acepta el bueno");
  }
  if (!only || failures) printf(failures ? "RESULTADO: %d fallos\n" : "RESULTADO: todo correcto\n", failures);
  return failures != 0;
}
