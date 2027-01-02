// La ciudad entera: va de golpe a cualquier calle de cualquier distrito, una y otra vez, y comprueba que todo llega, que la memoria del indice no pasa de su sitio y
// que el GPS encuentra camino entre dos puntos cualesquiera. Con CARPETA, ademas, el mapa a varias escalas.
//   prueba_ciudad RAIZ [SALTOS] [SEMILLA] [CARPETA]
#include <map>
#include <string>
#include "bot.h"
#include "consola.h"
static int mal = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++mal, printf("  MAL  " __VA_ARGS__), puts("")))
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  const int N = argc > 2 ? atoi(argv[2]) : 60;
  Rng rng(argc > 3 ? (uint32_t)atoi(argv[3]) : 1);
  g.cfg.autosave = 0, g.newGame();
  Session& s = *g.s;
  g.mis->abort(""), g.mis->giveUp(), s.edad = 2, s.crece(2);
  const WorldData& w = *s.world;
  std::map<std::string, int> cuantos;
  int peor = 0, rutas = 0, largas = 0, sinRuta = 0, bolsas = 0, maxHojas = 0, maxCuadros = 0, rotulos = 0;
  uint32_t maxBytes = 0;
  double suma = 0, km = 0;
  for (int k = 0; k < N; ++k) {
    const WMNode& m = w.mnode[rng.i(w.nmnode)];
    s.go(Session::Go::Place, -1, {(float)m.x, vi::mundo->farTerrain(m.x, m.z) + 2, (float)m.z}, 0);
    int t = 0;
    for (; t < 600 && (s.moving() || !s.stream.settled()); ++t) C.frame({}, t % 6 == 0);
    const V3 p = s.player.pos();
    suma += t, peor = std::max(peor, t);
    const int d = w.distritoAt(p.x, p.z);
    ++cuantos[d < 0 ? "(fuera)" : w.str(w.distrito[d].name)];
    CHECK(t < 600, "%d: no termina de cargar en %.0f %.0f: hojas %d, faltan %d", k, p.x, p.z, s.stream.stats.hojas, s.stream.stats.hojasFaltan);
    CHECK(vi::mundo->loaded(p.x, p.z), "%d: sin suelo en %.0f %.0f", k, p.x, p.z);
    const float suelo = vi::mundo->ground(p.x, p.z, p.y + .5f);
    CHECK(fabsf(p.y - suelo) < .6f, "%d: en %.0f %.0f los pies estan a %.2f y el suelo a %.2f", k, p.x, p.z, p.y, suelo);
    float q;
    const int e = w.nearestEdge(p.x, p.z, 60, &q);
    CHECK(e >= 0, "%d: ninguna calle cerca de %.0f %.0f", k, p.x, p.z);
    for (int n = 0; n < w.nnode; ++n) for (int a = 0; a < w.node[n].narms; ++a) { const int x = w.arm[w.node[n].firstArm + a] >> 1; if (!w.edge[x].npt) { CHECK(false, "%d: cruce %d con un brazo que no esta cargado", k, n); break; } }
    // Otro distrito: a los tres segundos sale su nombre, una sola vez
    if (d >= 0 && d != g.lastZone_ && rotulos < 8) {
      const bool primero = g.lastZone_ < 0;
      for (int i = 0; i < 135; ++i) C.frame({}, i % 3 == 0 || i > 125);
      CHECK(g.lastZone_ == d && (primero || g.zoneShow_ > 0), "%d: entra en %s y no lo dice", k, w.str(w.distrito[d].name));
      if (!primero && ++rotulos == 3 && argc > 4) C.shot((std::string(argv[4]) + "/entra.ppm").c_str());
    }
    maxHojas = std::max(maxHojas, s.stream.stats.hojas), maxBytes = std::max(maxBytes, s.stream.stats.hojaMax);
    // Una ruta: un tercio, a un local; el resto, a cualquier avenida de la ciudad
    V3 to;
    if (k % 3 == 0) { int i = rng.i(w.npoi); while (!strcmp(w.str(w.poi[i].type), "penal")) i = rng.i(w.npoi); to = {w.poi[i].x, 0, w.poi[i].z}; }
    else { const WMNode& o = w.mnode[rng.i(w.nmnode)]; to = {(float)o.x, 0, (float)o.z}; }
    const float recto = Bot::flat(to, p);
    if (recto < 200) continue;
    s.gps.set(to, "ciudad");
    int c = 0;
    for (; c < 600 && !s.gps.ready(); ++c) s.gps.update(1 / 30.f, p, 0, true), s.stream.update(p, {}, {0, 0, 1}, *g.r.gfx, 0), s.stream.step(), s.stream.step();
    ++rutas, largas += recto > 10000, maxCuadros = std::max(maxCuadros, c);
    const Gps::Pt &f = s.gps.line[s.gps.n - 1];
    const bool llega = s.gps.ready() && s.gps.n > 2 && (hypotf(f.x - to.x, f.z - to.z) < 120 || s.gps.lejana());
    const bool bolsa = !llega && s.gps.n == 2 && s.gps.expanded < 1700;   // quebradas del alto Lurigancho cuya red no toca la de la ciudad en el dato: desde alli no hay ruta a ningun sitio. Ya era asi en la 3.0.0
    sinRuta += !llega && !bolsa, bolsas += bolsa;
    if (!llega) printf("  sin ruta de %.0f %.0f a %.0f %.0f (%.0f m): %d puntos, %d cruces mirados\n", p.x, p.z, to.x, to.z, recto, s.gps.n, s.gps.expanded);
    float l = 0, salto = 0;
    for (int i = 1; i < s.gps.n; ++i) { const float q2 = hypotf(s.gps.line[i].x - s.gps.line[i - 1].x, s.gps.line[i].z - s.gps.line[i - 1].z); l += q2, salto = std::max(salto, q2); }
    CHECK(!llega || salto < 1500, "%d: la ruta da un salto de %.0f m", k, salto);
    km += l / 1000;
    s.gps.clear();
  }
  puts("Saltos");
  for (const auto& [n, c] : cuantos) printf("  %-28s %d\n", n.c_str(), c);
  printf("  cargar: %.0f imagenes de media, %d la que mas; hojas a la vez %d, %u KB de %u\n", suma / N, peor, maxHojas, maxBytes >> 10, Streamer::kHojaBytes >> 10);
  printf("Rutas: %d, %d de mas de 10 km, %.0f km en total; sin camino %d (y %d desde una quebrada suelta); hasta %d imagenes en calcularse\n", rutas, largas, km, sinRuta, bolsas, maxCuadros);
  CHECK(sinRuta * 50 <= rutas, "%d rutas sin camino", sinRuta);
  printf("errores de lectura %u, peticiones sin sitio %u\n", s.stream.stats.crcErrors, s.stream.stats.denied);
  CHECK(!s.stream.stats.crcErrors, "errores de lectura");
  if (argc > 4) {
    static const struct { const char* n; float x, z, zoom; } M[] = {{"todo", 22000, 13000, .175f}, {"este", 12000, 20000, .42f}, {"ate", 11000, 20500, .9f}, {"santa_anita", 7800, 21000, 1.6f}, {"ovalo", 7687, 21938, 3.2f}, {"frontera", 3750, 19100, 5.5f}, {"chosica", 36000, 9300, 1.4f}, {"huaycan", 23000, 18300, 2.4f}, {"canto_grande", 8300, 9000, 1.4f},
      // Desde aqui, con la esquina de ahora
      {"centro", 11700, 21300, 1.5f}, {"plaza_mayor", 11691, 21069, 4.2f}, {"smp", 6500, 16500, .55f}, {"rimac", 11900, 19900, 1.5f}, {"la_victoria", 12700, 23900, 1.3f}, {"metro", 13600, 21000, 1.1f}, {"cuatro", 9800, 19000, .38f}};
    struct T : Game {};
    g.screen = Screen::Play;
    for (const auto& m : M) {
      if (g.screen != Screen::Map) C.tap(A_MAP), C.wait(.3f, true);
      g.mapX_ = m.x + (&m < M + 9 ? kCorrido : 0), g.mapZ_ = m.z, g.mapZoom_ = m.zoom;
      for (int i = 0; i < 40; ++i) C.frame({}, true);
      C.shot((std::string(argv[4]) + "/mapa_" + m.n + ".ppm").c_str());
    }
  }
  puts(mal ? "MAL" : "Todo bien");
  return mal != 0;
}
