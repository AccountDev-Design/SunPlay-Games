// Las siete resoluciones: la imagen llena la pantalla, nada se deforma, no quedan restos de la anterior, no se pide ni se pisa memoria, y el
// selector de Configuracion > Pantalla hace lo que dice.
//   prueba_resolucion RAIZ [CARPETA de imagenes]
#include <algorithm>
#include "consola.h"
static int gFail = 0;
static const char* gDir = nullptr;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0, double d = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c, d);
  printf("  %-4s %-66s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
constexpr uint16_t kMark = 0xF81F;               // magenta: ningun color del juego
static void render(Game& g, const Camera& c) {
  Session& s = *g.s;
  s.draw(c);
  Gfx& x = *g.gfx();
  x.endScene(), x.geometry(0), x.geometry(1), x.raster(0), x.raster(1);
}
struct Marco { int x0 = 9999, x1 = -1, y0 = 9999, y1 = -1; };
// Un cuadrado blanco de cuatro metros, solo, de frente y en un sitio de la pantalla: tiene que medir lo mismo a lo ancho que a lo alto
static Marco cuadro(Game& g, float px, float py) {
  Gfx& x = *g.gfx();
  Camera cam;
  cam.eye = {0, 900, 0}, cam.at = {0, 900, 10}, cam.fovY = 40;
  Environment e;
  e.stars = 0, e.discR = 0, e.fogStart = 800, e.fogEnd = 900;
  const Environment antes = x.env_;
  x.env_ = e, x.beginFrame(cam);
  const float k = 240 / tanf(20 * PI / 180), d = 30, X = -(px - 400) / k * d, Y = 900 - (py - 240) / k * d;
  static uint8_t mem[4096];
  static Mesh mesh;
  vi::Mesher& m = g.s->stream.obra.table();
  const uint8_t A[4] = {255, 255, 255, 255};
  const V2 t[4] = {};
  m.begin(g.s->view.extra().mat), m.quad(vi::MT_WHITE, {X + 2, Y - 2, d}, {X - 2, Y - 2, d}, {X - 2, Y + 2, d}, {X + 2, Y + 2, d}, t, A), m.finish(mem, sizeof mem, mesh);
  x.draw(mesh, M4{});
  x.endScene(), x.geometry(0), x.geometry(1);
  for (uint16_t& c : x.skyLut_) c = 0;
  x.raster(0), x.raster(1);
  x.env_ = antes;
  Marco z;
  const uint16_t* p = x.pixels();
  for (int j = 0; j < 480; ++j) for (int i = 0; i < 800; ++i) if (p[j * 800 + i]) z.x0 = std::min(z.x0, i), z.x1 = std::max(z.x1, i), z.y0 = std::min(z.y0, j), z.y1 = std::max(z.y1, j);
  return z;
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_resolucion RAIZ [CARPETA]"), 1;
  static Consola C(v[1]);
  gDir = n > 2 ? v[2] : nullptr;
  Game& g = C.g;
  if (!C.begin()) return puts("no arranca"), 1;
  g.newGame(), g.mis->abort(""), g.mis->giveUp(), g.mis->reset(), g.go(Screen::Play);
  g.s->start({2324, 30, 1560}, 0, 11, 7);
  g.s->weather.setSky(Sky::Clear, 600), g.s->weather.snap();
  C.settle();
  C.wait(4, true);
  Gfx& x = *g.gfx();
  const Camera cam = g.s->cam.camera();
  const size_t big = gUsed, fast = gFast;
  for (int k = 0; k < 120; ++k) render(g, cam);     // la bruma y los colores de las figuras se asientan
  puts("Cada resolucion");
  std::vector<std::vector<uint16_t>> foto(kScreenModes);
  for (int m = 0; m < kScreenModes; ++m) {
    const ScreenMode& M = kScreenMode[m];
    g.r.setMode(m);
    char t[80];
    snprintf(t, sizeof t, "%s: el mundo se calcula a ese tamano", M.name);
    check(x.width() == M.w && x.height() == M.h && M.w * 3 == M.h * 5, t, "%.0f x %.0f, 5:3", x.width(), x.height());
    std::fill_n(x.pixels(), 800 * 480, kMark);
    render(g, cam);
    int left = 0, bar = 0;
    const uint16_t* p = x.pixels();
    for (int i = 0; i < 800 * 480; ++i) left += p[i] == kMark;
    for (int i = 0; i < 480; ++i) bar += p[i * 800] == 0 && p[i * 800 + 799] == 0;
    check(!left, "llena los 800 x 480 puntos", "%.0f sin pintar", left);
    check(bar < 40, "sin bandas a los lados", "%.0f filas negras", bar);
    foto[(size_t)m].assign(p, p + 800 * 480);
    double sq = 0, px = 0, size = 0;
    for (const auto& at : {std::pair{400.f, 240.f}, {90.f, 90.f}, {700.f, 400.f}}) {
      const Marco z = cuadro(g, at.first, at.second);
      const double w = z.x1 - z.x0 + 1, h = z.y1 - z.y0 + 1;
      sq = std::max(sq, fabs(w - h)), size = w;
      px = std::max({px, fabs((z.x0 + z.x1 + 1) * .5 - at.first), fabs((z.y0 + z.y1 + 1) * .5 - at.second)});
    }
    const double dot = 800. / M.w;
    check(size > 60 && sq <= dot * 1.01 + .5, "un cuadrado sigue siendo un cuadrado", "%.0f puntos de ancho, %.1f de diferencia; un punto del mundo mide %.2f", size, sq, dot);
    check(px <= dot * 1.2, "y cae en su sitio", "a %.1f puntos", px);
    if (gDir) { char b[200]; snprintf(b, sizeof b, "%s/res_%dx%d.ppm", gDir, M.w, M.h); std::copy(foto[(size_t)m].begin(), foto[(size_t)m].end(), x.pixels()); g.r.mode = m; C.shot(b); }
  }
  // Cuanto se parece cada una a la de 800x480: la diferencia tiene que bajar segun sube la resolucion
  puts("Nitidez: diferencia media con el mundo a 800 x 480 y todas las texturas punto a punto");
  x.resize(800, 480, false), render(g, cam);
  const std::vector<uint16_t> ref(x.pixels(), x.pixels() + 800 * 480);
  double was = 1e9;
  bool less = true;
  for (int m = 0; m < kScreenModes; ++m) {
    double e = 0;
    for (size_t i = 0; i < 800 * 480; ++i) { const int a = foto[(size_t)m][i], b = ref[i]; e += abs((a >> 11) - (b >> 11)) + abs((a >> 5 & 63) - (b >> 5 & 63)) * .5 + abs((a & 31) - (b & 31)); }
    e /= 800 * 480 * 3;
    printf("     %s  %.3f niveles de 31\n", kScreenMode[m].name, e);
    if (e > was * 1.04) less = false;
    was = e;
  }
  check(less, "mas resolucion, mas parecido");
  // Cambiar sin parar: ni restos, ni memoria nueva, ni nada fuera de sitio
  puts("Cambios seguidos, sin reiniciar");
  Rng rng(5);
  int distintas = 0, veces = 0;
  for (int k = 0; k < 220; ++k) {
    const int m = rng.i(kScreenModes);
    g.r.setMode(m), std::fill_n(x.pixels(), 800 * 480, kMark), render(g, cam);
    if (k % 3) continue;
    // El mismo sitio, la misma hora: la imagen tiene que ser la misma que la primera vez, venga de la resolucion que venga
    std::vector<uint16_t> a(x.pixels(), x.pixels() + 800 * 480);
    render(g, cam);
    distintas += memcmp(a.data(), x.pixels(), 800 * 480 * 2) != 0, ++veces;
  }
  check(!distintas, "la imagen no depende de la resolucion anterior", "%.0f distintas de %.0f", distintas, veces);
  check(gUsed == big && gFast == fast, "no se pide memoria al cambiar", "%.0f KB grande y %.0f KB interna, igual que antes", (double)(gUsed >> 10), (double)(gFast >> 10));
  int zeros = 0;
  for (int i = 0; i < 2 * GP4_TILES; ++i) for (int c = 0; c < 800; ++c) zeros += x.buf_.work[(size_t)(i * 1600 + 800 + c)] != 0;
  check(!zeros, "la profundidad queda a cero para la imagen siguiente", "%.0f puntos sucios", zeros);
  // El selector, con las teclas de verdad
  puts("Configuracion, Pantalla, Resolucion");
  g.cfg.defaults(), g.applySettings(), g.saveSettings();
  auto row = [&](int k) { for (int i = 0; i < 60 && g.ui.selected() != k; ++i) C.tap(A_DOWN); return g.ui.selected() == k; };
  auto enter = [&] {
    g.go(Screen::Settings), C.frame({});
    row(3), C.tap(A_OK), C.frame({});            // Pantalla
    row(1), C.tap(A_OK), C.frame({});            // Resolucion
    return g.screen == Screen::Resolution;
  };
  check(g.r.mode == kScreenDefault, "de fabrica, 400 x 240");
  check(enter(), "se llega con el teclado");
  row(5), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == kScreenDefault && g.resPick_ == 5, "marcar una no la aplica");
  if (gDir) { char b[200]; snprintf(b, sizeof b, "%s/selector.ppm", gDir), C.shot(b); }
  C.tap(A_CANCEL), C.frame({});
  check(g.screen == Screen::Settings && g.page_ == 4 && g.r.mode == kScreenDefault, "Cancelar no cambia nada y vuelve a Pantalla");
  row(1), C.tap(A_OK), C.frame({}), row(3), C.tap(A_OK), row(kScreenModes), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 3 && x.width() == 480 && g.screen == Screen::Resolution, "Aplicar la cambia en el acto, sin salir del menu");
  Settings saved;
  check(C.loadConfig(&saved, sizeof saved) && saved.valid() && Renderer::modeOf(saved.res) == 3 && Renderer::modeOf(saved.resWas) == kScreenDefault, "y queda guardada, con la anterior");
  row(6), C.tap(A_OK), row(kScreenModes), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 6, "otra vez: 800 x 480");
  row(kScreenModes + 1), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 3, "Volver a la anterior: 480 x 288");
  C.tap(A_CANCEL), C.tap(A_CANCEL), C.tap(A_CANCEL);
  // Nada mas la cambia
  for (int p = 0; p < 3; ++p) g.cfg.applyPreset(p), g.applySettings();
  g.cfg.reset(Settings::G_GRAPHICS), g.applySettings();
  check(g.r.mode == 3, "ni la calidad ni restaurar los graficos la tocan");
  g.go(Screen::Play), C.load = 90000, C.wait(6), C.load = 0;
  check(g.r.mode == 3 && x.width() == 480, "ni que las imagenes lleguen tarde");
  struct { int res, mode; } old[] = {{0, 2}, {1, 2}, {2, 6}, {9, 2}, {17, 2}, {16, 6}, {10, 0}};
  int bad = 0;
  for (auto& o : old) bad += Renderer::modeOf(o.res) != o.mode;
  check(!bad, "los ajustes de la 1.5.0 siguen valiendo: Fluida y Nitida son 400 x 240 y 800 x 480");
  // La interfaz no depende de la resolucion del mundo
  std::vector<uint16_t> ui[2];
  for (int k = 0; k < 2; ++k) {
    g.r.setMode(k ? 0 : kScreenFull);
    std::fill_n(x.pixels(), 800 * 480, (uint16_t)0x2104);
    C.g.ui.begin(g.art, Input{}, 0), g.art.text(20, 20, "Ni una letra cambia", 0xFFFF, F_TEXT), g.art.round(100, 100, 80, 30, 0x07E0, 20);
    ui[k].assign(x.pixels(), x.pixels() + 800 * 480);
  }
  check(ui[0] == ui[1], "la interfaz y los subtitulos son iguales punto a punto a cualquier resolucion");
  puts(gFail ? "MAL" : "Resoluciones: bien");
  return gFail != 0;
}
