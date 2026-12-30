// Una sola resolucion para todo: el mundo, la letra, los menus, el mapa y los subtitulos se dibujan en la misma imagen de W x H, nadie escribe fuera de
// ella, la ampliacion llena la pantalla sin deformar, ningun texto se sale ni pisa a otro, y el ajuste se guarda y se recupera.
//   prueba_resolucion RAIZ [CARPETA de imagenes]
#include <algorithm>
#include <map>
#include <set>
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
constexpr int kAll = kScreenW * kScreenH;
static void render(Game& g, const Camera& c) {
  Session& s = *g.s;
  s.draw(c);
  Gfx& x = *g.gfx();
  x.endScene(), x.geometry(0), x.geometry(1), x.raster(0), x.raster(1);
}
// Lo que ve quien juega: por el chip, como lo hace el PPA (interpola entre vecinos); nitida, lo que deja el programa
static std::vector<uint16_t> pantalla(Game& g) {
  std::vector<uint16_t> o(kAll);
  if (!g.r.porChip()) { g.r.ampliaSolo(); std::copy_n(g.r.salida(), kAll, o.begin()); return o; }
  const int W = g.r.w(), H = g.r.h();
  const uint16_t* p = g.r.salida();
  auto at = [&](int x, int y) { return p[std::min(y, H - 1) * W + std::min(x, W - 1)]; };
  for (int y = 0; y < kScreenH; ++y)
    for (int x = 0; x < kScreenW; ++x) {
      const double fx = x * (double)W / kScreenW, fy = y * (double)H / kScreenH;
      const int i = (int)fx, j = (int)fy;
      double c[3] = {};
      for (int k = 0; k < 4; ++k) {
        const uint16_t v = at(i + (k & 1), j + (k >> 1));
        const double w = (k & 1 ? fx - i : 1 - fx + i) * (k >> 1 ? fy - j : 1 - fy + j);
        c[0] += w * (v >> 11), c[1] += w * (v >> 5 & 63), c[2] += w * (v & 31);
      }
      o[(size_t)(y * kScreenW + x)] = (uint16_t)((int)(c[0] + .5) << 11 | (int)(c[1] + .5) << 5 | (int)(c[2] + .5));
    }
  return o;
}
static void guarda(Game& g, const char* name) {
  if (!gDir) return;
  char b[240];
  snprintf(b, sizeof b, "%s/%s.ppm", gDir, name);
  const auto o = pantalla(g);
  FILE* f = fopen(b, "wb");
  if (!f) return;
  fprintf(f, "P6 800 480 255\n");
  for (uint16_t q : o) { const uint8_t d[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)((q >> 5 & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)}; fwrite(d, 1, 3, f); }
  fclose(f);
}
// ---- Textos: cada uno que se dibuja, con su recuadro en unidades de 400 x 240 ----
struct Texto { std::string s; float x, y, w, h; };
static std::vector<Texto> gTextos;
static void apunta(const Art&, float x, float y, float w, float h, const char* s, int n) {
  std::string t;
  for (const char* q = s; n && *q;) { const char* a = q; utf8Next(q); t.append(a, q), --n; }
  if (t.find_first_not_of(' ') != std::string::npos) gTextos.push_back({t, x, y, w, h});
}
struct Fallos { std::set<std::string> fuera, pisados; };
static void repasa(const char* donde, Fallos& f) {
  for (size_t i = 0; i < gTextos.size(); ++i) {
    const Texto& a = gTextos[i];
    if (a.x < -1 || a.x + a.w > 401 || a.y < -2 || a.y + a.h > 243) f.fuera.insert(std::string(donde) + ": " + a.s);
    for (size_t j = i + 1; j < gTextos.size(); ++j) {
      const Texto& b = gTextos[j];
      if (a.s == b.s) continue;                  // la sombra
      const float ox = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x), oy = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
      if (ox > 1.5f && oy > .45f * std::min(a.h, b.h)) f.pisados.insert(std::string(donde) + ": " + a.s + " / " + b.s);
    }
  }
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
  uint16_t cielo[kLevels * kColors];
  std::copy_n(x.skyLut_, kLevels * kColors, cielo);
  const int W = x.width(), H = x.height();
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
  x.env_ = antes, std::copy_n(cielo, kLevels * kColors, x.skyLut_);
  Marco z;
  const uint16_t* p = x.pixels();
  for (int j = 0; j < H; ++j) for (int i = 0; i < W; ++i) if (p[j * W + i]) z.x0 = std::min(z.x0, i), z.x1 = std::max(z.x1, i), z.y0 = std::min(z.y0, j), z.y1 = std::max(z.y1, j);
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
  for (int m = 0; m < kScreenModes; ++m) g.r.setMode(m), C.wait(.3f);
  g.r.setMode(kScreenDefault), C.wait(.3f);
  const size_t big = gUsed, fast = gFast;
  for (int k = 0; k < 120; ++k) render(g, cam);     // la bruma y los colores de las figuras se asientan
  puts("Cada resolucion, por el chip y nitida: una imagen para todo");
  auto letra = [&] { for (int k = 0; k < 40 && (g.artSet_ != g.r.mode || !g.artOk_); ++k) C.frame({}); return g.artSet_ == g.r.mode && g.artOk_; };
  for (int v2 = 0; v2 < kScreenModes * 2; ++v2) {
    const int m = v2 / 2;
    const bool nitida = v2 & 1;
    const ScreenMode& M = kScreenMode[m];
    g.cfg.res = Renderer::resOf(m, nitida), g.r.set(g.cfg.res);
    const bool lista = letra();
    char t[120];
    snprintf(t, sizeof t, "%s, %s: mundo, interfaz y letra a esa medida", M.name, g.r.porChip() ? "por el chip" : "nitida");
    uint16_t* const base = g.r.buf.color;
    // Se marca el bloque entero: solo pueden cambiar los W x H puntos de la imagen, y tienen que cambiar todos
    for (int cara = 0; cara < (g.r.doble() ? 2 : 1); ++cara) {
      std::fill_n(base, kAll, kMark);
      g.s->draw(cam);
      x.endScene(), x.geometry(0), x.geometry(1), x.raster(0), x.raster(1);
      const uint16_t* const p = x.pixels();
      const int n = M.w * M.h;
      int left = 0;
      for (int i = 0; i < n; ++i) left += p[i] == kMark;
      g.overlay(0);                              // indicadores, minimapa y subtitulos encima
      int out = 0;
      for (int i = 0; i < kAll; ++i) out += base + i < p || base + i >= p + n ? base[i] != kMark : 0;
      if (!cara) check(lista && x.width() == M.w && x.height() == M.h && g.h_.w == M.w && g.h_.h == M.h && g.h_.px == p && fabsf(g.art.k() * 400 - (float)M.w) < .01f && M.w * 3 == M.h * 5, t, "%.0f x %.0f", g.h_.w, g.h_.h);
      check(!left && !out, cara ? "la segunda imagen del bloque, igual" : "la llena entera y nadie escribe fuera de ella", "%.0f sin pintar, %.0f fuera", left, out);
      g.r.siguiente();
    }
    // La ampliacion: todos los puntos, sin bandas, y cada uno de los suyos
    render(g, cam), g.overlay(0);
    const std::vector<uint16_t> peq(x.pixels(), x.pixels() + M.w * M.h);
    const auto o = pantalla(g);
    check(g.r.outW() * M.h == g.r.outH() * M.w && (!g.r.porChip() || 16 * 800 % M.w == 0), g.r.porChip() ? "el chip puede ampliarla exacta (pasos de 1/16)" : "sale ya a 800 x 480", "%.0f x %.0f", g.r.outW(), g.r.outH());
    double peor = 0;
    for (int y = 0; y < kScreenH && !g.r.porChip(); ++y)
      for (int i = 0; i < kScreenW; ++i) {       // por otro camino: la media de lo que cae debajo de cada punto de la pantalla
        const double k = (double)M.w / kScreenW, ax = i * k, bx = ax + k, ay = y * k, by = ay + k;
        double c[3] = {}, a = 0;
        for (int v3 = (int)ay; v3 < by - 1e-9; ++v3) for (int u = (int)ax; u < bx - 1e-9; ++u) {
          const double w = (std::min(bx, u + 1.) - std::max(ax, (double)u)) * (std::min(by, v3 + 1.) - std::max(ay, (double)v3));
          const uint16_t q = peq[(size_t)(v3 * M.w + u)];
          c[0] += w * (q >> 11), c[1] += w * (q >> 5 & 63) / 2., c[2] += w * (q & 31), a += w;
        }
        const uint16_t q = o[(size_t)(y * kScreenW + i)];
        for (int ch = 0; ch < 3; ++ch) peor = std::max(peor, fabs(c[ch] / a - (ch == 0 ? q >> 11 : ch == 1 ? (q >> 5 & 63) / 2. : q & 31)));
      }
    if (!g.r.porChip()) check(peor < 6, "cada punto de la pantalla lleva los de la imagen que tiene debajo", "peor diferencia %.1f niveles de 31", peor);
    if (nitida) continue;
    double sq = 0, px = 0, size = 0;
    for (const auto& at : {std::pair{400.f, 240.f}, {90.f, 90.f}, {700.f, 400.f}}) {
      const Marco z = cuadro(g, at.first, at.second);
      const double k = 800. / M.w, w = z.x1 - z.x0 + 1, h = z.y1 - z.y0 + 1;
      sq = std::max(sq, fabs(w - h)), size = w * k;
      px = std::max({px, fabs((z.x0 + z.x1 + 1) * .5 * k - at.first), fabs((z.y0 + z.y1 + 1) * .5 * k - at.second)});
    }
    check(size > 60 && sq <= 1, "un cuadrado sigue siendo un cuadrado", "%.0f puntos de pantalla", size);
    check(px <= 800. / M.w * 1.2, "y cae en su sitio", "a %.1f puntos", px);
  }
  check(gUsed == big && gFast == fast, "no se pide memoria al cambiar", "%.0f KB grande y %.0f KB interna, igual que antes", (double)(gUsed >> 10), (double)(gFast >> 10));
  // Cambiar sin parar
  puts("Cambios seguidos en plena partida, sin reiniciar");
  Rng rng(5);
  int distintas = 0, veces = 0, mezcla = 0;
  for (int k = 0; k < 160; ++k) {
    g.cfg.res = Renderer::resOf(rng.i(kScreenModes), rng.i(2)), g.r.set(g.cfg.res);
    if (k % 5 == 0) for (int f = 0; f < 6; ++f) { C.frame({}, true); g.r.siguiente(); mezcla += g.h_.w != g.r.w() || g.h_.h != g.r.h() || (g.artOk_ && g.artSet_ != g.r.mode && !g.artBusy_); }
    if (k % 3) continue;
    const Camera c2 = g.s->cam.camera();
    for (int f = 0; f < 60; ++f) render(g, c2);   // la bruma se asienta
    std::vector<uint16_t> a(x.pixels(), x.pixels() + g.r.w() * g.r.h());
    render(g, c2);
    distintas += memcmp(a.data(), x.pixels(), a.size() * 2) != 0, ++veces;
  }
  check(!distintas, "la imagen no depende de la resolucion anterior", "%.0f distintas de %.0f", distintas, veces);
  check(!mezcla, "nunca conviven dos medidas en la misma imagen");
  check(gUsed == big && gFast == fast, "ni memoria nueva");
  int zeros = 0;
  for (int i = 0; i < 2 * GP4_TILES; ++i) for (int c = 0; c < 800; ++c) zeros += x.buf_.work[(size_t)(i * 1600 + 800 + c)] != 0;
  check(!zeros, "la profundidad queda a cero para la imagen siguiente", "%.0f puntos sucios", zeros);
  // Todas las pantallas a todas las resoluciones
  puts("Textos: ninguno se sale ni pisa a otro");
  Art::trace = apunta;
  struct Pant { Screen s; int page; const char* n; };
  std::vector<Pant> todas = {{Screen::Main, 0, "menu"}, {Screen::Pause, 0, "pausa"}, {Screen::Pause, 1, "partida"}, {Screen::Slots, 0, "ranuras"}, {Screen::Keys, 0, "teclas"}, {Screen::Resolution, 0, "resolucion"}, {Screen::Map, 0, "mapa"}, {Screen::Gallery, 0, "galeria"}, {Screen::Credits, 0, "creditos"}, {Screen::Store, 0, "tienda"}, {Screen::Photo, 0, "foto"}, {Screen::Play, 0, "partida en marcha"}};
  static char nombre[64][40];
  int nn = 0;
  static const char* const AJ[] = {"ajustes", "ajustes 1", "ajustes 2", "ajustes 3", "ajustes 4", "ajustes 5", "ajustes 6", "ajustes 7", "ajustes 8", "ajustes 9", "ajustes 10", "ajustes 11"};
  static const char* const TE[] = {"telefono", "telefono 1", "telefono 2", "telefono 3", "telefono 4", "telefono 5", "telefono 6"}, *const AY[] = {"ayuda", "ayuda 1", "ayuda 2", "ayuda 3", "ayuda 4", "ayuda 5", "ayuda 6"};
  for (int p = 0; p < 12; ++p) todas.push_back({Screen::Settings, p, AJ[p]});
  for (int p = 0; p < 7; ++p) todas.push_back({Screen::Phone, p, TE[p]});
  (void)AY;
  // La Ayuda, tema a tema y pagina a pagina; las tiendas, una de cada clase
  for (int p = 0; p < 13; ++p) snprintf(nombre[nn], 40, "ayuda, tema %d", p), todas.push_back({Screen::Help, p, nombre[nn++]});
  std::set<std::string> clases;
  for (int i = 0; i < g.s->world->npoi; ++i) if (g.s->poi(i).interior >= 0 && clases.insert(g.s->poiType(i)).second) snprintf(nombre[nn], 40, "local: %s", g.s->poiType(i)), todas.push_back({Screen::Shop, i, nombre[nn++]});
  Fallos ref;
  int malos = 0, vistos = 0, subt = 0;
  g.s->player.gear = 0;
  for (int o = 0; o < kScreenModes; ++o) {
    const int m = kScreenModes - 1 - o;          // la de 800 primero: lo que ya se pisara alli no cuenta como fallo de las demas
    g.cfg.res = Renderer::resOf(m), g.r.set(g.cfg.res), letra();
    Fallos f;
    for (const Pant& p : todas) {
      g.s->cam.forced = false;
      if (p.s == Screen::Shop) g.go(Screen::Play), g.openShop(p.page, false);
      else g.go(p.s), g.page_ = p.s == Screen::Help ? 0 : p.page;
      if (p.s == Screen::Help) { C.frame({}); g.ui.select(p.page); }
      if (p.s == Screen::Credits) g.creditsY_ = 0;
      if (p.s == Screen::Resolution) g.resPick_ = g.r.mode;
      const bool juega = p.s == Screen::Play;
      if (juega) {                               // un subtitulo de dos renglones, con quien habla, y otro de radio encima
        static const char* const T[2] = {"Y cuando terminemos de respirar, me explicas por qué hay un caimán en la piscina", "Dos patrullas y un helicóptero van hacia la playa"};
        for (int q = 0; q < 2; ++q) { auto& r = g.s->dialogo.rotulo[q]; r = {}, r.on = r.oye = true, r.who = q ? "Central" : "Marisol", r.radio = q, r.t = 1, r.dura = 60, r.n = 1, r.prio = Prio::Historia, snprintf(r.text, sizeof r.text, "%s", T[q]); }
      }
      for (int k = 0; k < (p.s == Screen::Play ? 24 : 3); ++k) gTextos.clear(), C.frame({}, true);
      repasa(p.n, f), vistos += (int)gTextos.size();
      if (juega) for (const auto& q : gTextos) subt += q.s.find("caimán") != std::string::npos || q.s.find("helicóptero") != std::string::npos;
      if (p.s == Screen::Help) for (int k = 0; k < 4; ++k) { C.tap(A_MRIGHT), gTextos.clear(), C.frame({}, true), repasa(p.n, f), vistos += (int)gTextos.size(); }
      if (gDir && (p.s == Screen::Main || p.s == Screen::Pause || p.s == Screen::Resolution || p.s == Screen::Map || p.s == Screen::Play || (p.s == Screen::Settings && p.page == 9) || (p.s == Screen::Phone && p.page == 3)) && (m == 0 || m == 2 || m == 3 || m == 6)) {
        char b[80];
        snprintf(b, sizeof b, "%s_%d_%d", p.s == Screen::Main ? "menu" : p.s == Screen::Pause ? "pausa" : p.s == Screen::Resolution ? "resolucion" : p.s == Screen::Map ? "mapa" : p.s == Screen::Play ? "juego" : p.s == Screen::Phone ? "inventario" : "ajustes", p.page, kScreenMode[m].w), guarda(g, b);
      }
      g.s->dialogo.calla(Prio::Cine);
    }
    if (m == kScreenFull) ref = f;
    int nf = 0, np = 0;
    for (const auto& q : f.fuera) if (!ref.fuera.count(q)) ++nf, printf("       se sale a %s: %s\n", kScreenMode[m].name, q.c_str());
    for (const auto& q : f.pisados) if (!ref.pisados.count(q)) ++np, printf("       se pisan a %s: %s\n", kScreenMode[m].name, q.c_str());
    malos += nf + np;
  }
  Art::trace = nullptr;
  for (const auto& q : ref.fuera) printf("       ya se sale a 800 x 480: %s\n", q.c_str());
  for (const auto& q : ref.pisados) printf("       ya se pisan a 800 x 480: %s\n", q.c_str());
  check(!malos, "en todas las pantallas y a las siete resoluciones", "%.0f pantallas, %.0f textos mirados, %.0f mal", (double)todas.size(), vistos, malos);
  check(subt == 2 * kScreenModes, "los dos subtitulos salen a las siete, en la misma imagen que el mundo", "%.0f de %.0f", subt, 2 * kScreenModes);
  g.go(Screen::Play), C.frame({});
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
  row(1), C.tap(A_OK), C.frame({}), row(3), C.tap(A_OK), row(kScreenModes + 1), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 3 && x.width() == 480 && g.screen == Screen::Resolution, "Aplicar la cambia en el acto, sin salir del menu");
  Settings saved;
  check(C.loadConfig(&saved, sizeof saved) && saved.valid() && Renderer::modeOf(saved.res) == 3 && Renderer::modeOf(saved.resWas) == kScreenDefault, "y queda guardada, con la anterior");
  letra(), row(6), C.tap(A_OK), row(kScreenModes + 1), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 6, "otra vez: 800 x 480");
  letra(), row(kScreenModes + 2), C.tap(A_OK), C.frame({}, true);
  check(g.r.mode == 3, "Volver a la anterior: 480 x 288");
  letra(), row(2), C.tap(A_OK), row(kScreenModes + 1), C.tap(A_OK), letra(), row(kScreenModes), C.tap(A_MRIGHT), C.frame({}, true);
  check(g.r.mode == 2 && g.r.nitida && !g.r.porChip() && g.r.outW() == 800 && C.loadConfig(&saved, sizeof saved) && Renderer::modeOf(saved.res) == 2 && Renderer::nitidaOf(saved.res), "la ampliacion se elige ahi mismo y va en el mismo ajuste");
  row(3), C.tap(A_OK), row(kScreenModes + 1), C.tap(A_OK), letra();
  C.tap(A_CANCEL), C.tap(A_CANCEL), C.tap(A_CANCEL);
  // Nada mas la cambia
  for (int p = 0; p < 3; ++p) g.cfg.applyPreset(p), g.applySettings();
  g.cfg.reset(Settings::G_GRAPHICS), g.applySettings();
  check(g.r.mode == 3, "ni la calidad ni restaurar los graficos la tocan");
  g.go(Screen::Play), C.load = 90000, C.wait(6), C.load = 0;
  check(g.r.mode == 3 && x.width() == 480, "ni que las imagenes lleguen tarde");
  struct { int res, mode; } old[] = {{0, 2}, {1, 2}, {2, 6}, {9, 2}, {17, 2}, {16, 6}, {10, 0}, {22, 2}, {26, 6}, {27, 2}};
  int bad = 0;
  for (auto& o : old) bad += Renderer::modeOf(o.res) != o.mode;
  check(!bad, "los ajustes de la 1.5.0 siguen valiendo: Fluida y Nitida son 400 x 240 y 800 x 480");
  // Apagar y encender: otra consola con los mismos ajustes
  g.cfg.res = Renderer::resOf(4), g.saveSettings();
  static Consola D(v[1]);
  D.cfg = C.cfg;
  check(D.begin() && D.g.r.mode == 4 && D.g.r.w() == 600 && D.g.h_.w == 600 && D.g.artSet_ == 4, "al volver a encender, la guardada: 600 x 360, tambien la letra");
  D.cfg.clear();
  puts(gFail ? "MAL" : "Resoluciones: bien");
  return gFail != 0;
}
