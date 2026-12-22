// Prueba del lector de teclados y ratones USB con descriptores reales y con basura al azar.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include "game/input_hid.h"
namespace gp4 {
void* bigAlloc(size_t n) { return calloc(1, n); }
void* fastAlloc(size_t n) { return calloc(1, n); }
}  // namespace gp4
using namespace gp4;
using B = std::vector<uint8_t>;
static int fails = 0, checks = 0;
#define CHECK(c) (++checks, (c) ? (void)0 : (void)(++fails, printf("  FALLO linea %d: %s\n", __LINE__, #c)))
// Teclado normal de 6 teclas
static const B kKeyboard = {0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
                            0x95, 0x01, 0x75, 0x08, 0x81, 0x03, 0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x03,
                            0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x26, 0xA4, 0x00, 0x05, 0x07, 0x19, 0x00, 0x2A, 0xA4, 0x00, 0x81, 0x00, 0xC0};
// Raton de un receptor Logitech (K400+): informe 2, 16 botones, X/Y de 12 bits, rueda; y teclas multimedia
static const B kLogi = {0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01, 0x95, 0x10, 0x75, 0x01, 0x81, 0x02,
                        0x05, 0x01, 0x16, 0x01, 0xF8, 0x26, 0xFF, 0x07, 0x75, 0x0C, 0x95, 0x02, 0x09, 0x30, 0x09, 0x31, 0x81, 0x06, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x01, 0x09, 0x38, 0x81, 0x06,
                        0x05, 0x0C, 0x0A, 0x38, 0x02, 0x95, 0x01, 0x81, 0x06, 0xC0, 0xC0, 0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x03, 0x75, 0x10, 0x95, 0x02, 0x15, 0x01, 0x26, 0x8C, 0x02,
                        0x19, 0x01, 0x2A, 0x8C, 0x02, 0x81, 0x00, 0xC0};
// Raton sencillo de 3 botones con X, Y y rueda de 8 bits, sin numero de informe
static const B kMouse = {0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
                         0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0};
// Teclado que manda un bit por tecla (NKRO), informe 5
static const B kNkro = {0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x05, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x19, 0x04, 0x29, 0x73, 0x95, 0x70, 0x75, 0x01, 0x81, 0x02, 0xC0};
// Lapiz de tableta: coordenadas absolutas, no debe mover el raton
static const B kPen = {0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0xC0};
static bool feed(HidDecoder& d, Controls& c, const B& b) { return d.decode(b.data(), b.size(), c); }
int main() {
  Settings s;
  s.defaults();
  {
    HidDecoder d;
    Controls c;
    CHECK(d.parse(kKeyboard.data(), kKeyboard.size()) && d.keyboard() && !d.mouse());
    CHECK(feed(d, c, {0x02, 0, 0x1A, 0, 0, 0, 0, 0}));  // Mayus + W
    Input i = c.take(s);
    CHECK(i.on(A_FORWARD) && i.on(A_RUN) && i.hit(A_FORWARD) && !i.on(A_BACK) && i.keyboard);
    feed(d, c, {0, 0, 1, 1, 1, 1, 1, 1});  // demasiadas teclas: se conserva lo anterior
    CHECK(c.take(s).on(A_FORWARD));
    feed(d, c, {0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(!c.take(s).held);
    feed(d, c, {0, 0, 0x08, 0, 0, 0, 0, 0}), feed(d, c, {0, 0, 0, 0, 0, 0, 0, 0});  // toque mas corto que un frame
    i = c.take(s);
    CHECK(i.hit(A_USE));
    CHECK(!c.take(s).on(A_USE));
  }
  {
    HidDecoder d;
    Controls c;
    CHECK(d.parse(kLogi.data(), kLogi.size()) && d.mouse() && !d.keyboard());
    // X = -3 (0xFFD), Y = +5 (0x005), rueda +1, boton izquierdo
    CHECK(feed(d, c, {2, 0x01, 0x00, 0xFD, 0x5F, 0x00, 0x01, 0x00}));
    const Input i = c.take(s);
    CHECK(i.mouseX == -3 && i.mouseY == 5 && i.wheel == 1 && i.click && i.mouse);
    CHECK(!feed(d, c, {3, 0xE9, 0, 0, 0}));  // tecla de volumen: no es del juego
    CHECK(!feed(d, c, {0x10, 1, 2, 3, 4, 5, 6}));
    CHECK(!feed(d, c, {}));
  }
  {
    HidDecoder d;
    Controls c;
    CHECK(d.parse(kMouse.data(), kMouse.size()) && d.mouse());
    feed(d, c, {0x02, 0x05, 0xFB, 0xFF}), feed(d, c, {0x00, 0x01, 0x01, 0x00});
    const Input i = c.take(s);
    CHECK(i.mouseX == 6 && i.mouseY == -4 && i.wheel == -1 && !i.click);
    feed(d, c, {0x01});  // informe cortado: no se inventa movimiento
    CHECK(c.take(s).mouseX == 0);
  }
  {
    HidDecoder d;
    Controls c;
    CHECK(d.parse(kNkro.data(), kNkro.size()) && d.keyboard());
    B r(16, 0);
    r[0] = 5, r[1] = 0x01;                                 // Ctrl
    r[2 + (0x04 - 4) / 8] |= 1, r[2 + (0x1A - 4) / 8] |= 1 << ((0x1A - 4) % 8);  // A y W
    CHECK(feed(d, c, r));
    const Input i = c.take(s);
    CHECK(i.on(A_FORWARD) && i.on(A_LEFT) && !i.on(A_RIGHT));
  }
  {
    HidDecoder d;
    CHECK(!d.parse(kPen.data(), kPen.size()));
    CHECK(!d.parse(nullptr, 0));
    d.boot(true);
    Controls c;
    CHECK(feed(d, c, {0, 0, 0x16, 0, 0, 0, 0, 0}) && c.take(s).on(A_BACK));
    d.boot(false);
    CHECK(feed(d, c, {1, 2, 3}) && c.take(s).mouseX == 2);
  }
  // Descriptores e informes corruptos: ni accesos fuera de sitio ni bucles
  std::mt19937 r(5);
  const B* const all[] = {&kKeyboard, &kLogi, &kMouse, &kNkro, &kPen};
  for (int t = 0; t < 300000; ++t) {
    B d = *all[r() % 5];
    for (int k = (int)(r() % 6); k >= 0; --k) d[r() % d.size()] = (uint8_t)r();
    if (r() % 4 == 0) d.resize(r() % d.size());
    HidDecoder h;
    h.parse(d.data(), d.size());
    Controls c;
    B p(r() % 20);
    for (auto& x : p) x = (uint8_t)r();
    if (!p.empty() && r() % 2) p[0] = (uint8_t)(r() % 6);
    h.decode(p.data(), p.size(), c);
    c.take(s);
  }
  printf("%s: %d comprobaciones y 300000 descriptores corruptos, %d fallos\n", fails ? "FALLO" : "ok", checks, fails);
  return fails != 0;
}
