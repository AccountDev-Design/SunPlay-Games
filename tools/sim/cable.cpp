// Placa simulada con un puerto serie de mentira: sirve para probar tools/placa.py sin hardware.
//   cable USB CONFIG   -> escribe el nombre del puerto (/dev/pts/N) y juega en tiempo real
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <thread>
#include "game/remote.h"
#include "tools/sim/host.h"
using namespace gp4;
void* gp4::bigAlloc(size_t n) { return calloc(1, n); }
void* gp4::fastAlloc(size_t n) { return calloc(1, n); }
static int port = -1;
static std::string serve() {
  port = posix_openpt(O_RDWR | O_NOCTTY);
  grantpt(port), unlockpt(port);
  termios t;
  tcgetattr(port, &t), cfmakeraw(&t), tcsetattr(port, TCSANOW, &t);
  return ptsname(port);
}
int main(int c, char** v) {
  if (c < 3) return puts("cable USB CONFIG"), 2;
  setvbuf(stdout, nullptr, _IOLBF, 0);
  HostPlatform P(v[1], getenv("SRC"), v[2]);
  P.fixed = false;
  static Game G;
  static Controls K;
  static Remote R;
  if (!G.begin(&P)) return 1;
  puts(serve().c_str());
  R.begin(&G, &K, [](const char* s, int n) {
    while (n > 0) {
      const ssize_t k = write(port, s, (size_t)n);
      if (k <= 0) {
        usleep(500);  // el PC todavia no ha leido lo anterior
        continue;
      }
      s += k, n -= (int)k;
    }
  });
  std::atomic<bool> stop{false};
  std::thread io([&] { while (!stop) if (!G.io()) usleep(1000); });
  std::thread snd([&] { static int16_t b[128]; while (!stop) G.audio.mix(b, 128), usleep(5800); });
  fcntl(port, F_SETFL, O_NONBLOCK);
  std::thread cable([&] {
    char b[64];
    while (!stop) {
      const ssize_t n = read(port, b, sizeof b);
      if (n > 0) R.feed(b, (int)n);
      if (!R.send() && n <= 0) usleep(2000);
    }
  });
  uint64_t last = P.micros(), t0 = last;
  const uint64_t end = last + (uint64_t)atoll(getenv("SEG") ? getenv("SEG") : "600") * 1000000;
  while (last < end) {
    R.before(1 / 30.f);
    const uint64_t a = P.micros();
    G.update(1 / 30.f, K.take(G.cfg));
    if (G.scene()) G.gfx()->renderSingle();
    G.overlay(1 / 30.f);
    G.perf.add(Phase::Raster, (uint32_t)(P.micros() - a));
    R.after();
    if (P.restarts) puts("reinicio"), _exit(3);
    const uint64_t w = P.micros();
    while (P.micros() - last < 33333) usleep(500);
    t0 = P.micros();
    G.perf.add(Phase::Present, (uint32_t)(t0 - w));
    G.perf.endFrame((uint32_t)(t0 - last));
    last = t0;
  }
  _exit(0);
}
