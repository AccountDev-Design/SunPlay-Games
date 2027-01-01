// Recorre arranque, menus, ajustes, telefono, tiendas, mapa, foto y galeria con las mismas teclas que una persona, y guarda capturas.
//   prueba_menus RAIZ [CARPETA_DE_CAPTURAS]
#include "consola.h"
static int bad = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++bad, printf("FALLO: " __VA_ARGS__), puts("")))
namespace gp4 {
struct GameTest {
  static int& page(Game& g) { return g.page_; }
  static uint32_t sum(const Settings& s) { uint32_t h = 0; for (size_t i = 8; i < offsetof(Settings, crc); ++i) h = h * 31 + ((const uint8_t*)&s)[i]; return h; }
  static int photos(Game& g) { return g.photos_; }
};
}  // namespace gp4
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  const char* out = argc > 2 ? argv[2] : nullptr;
  int n = 0;
  auto shot = [&](const char* name) { if (!out) return; char b[200]; snprintf(b, sizeof b, "%s/%02d_%s.ppm", out, n++, name); C.shot(b); };
  for (int i = 0; i < kSlots; ++i) for (const char* x : {"sav", "bak", "tmp"}) { char b[48]; snprintf(b, sizeof b, "gp4/partidas/ranura%d.%s", i, x), C.fs.remove(b); }
  for (int i = 0; i < 40; ++i) { char b[48]; snprintf(b, sizeof b, "gp4/partidas/foto%02d.bmp", i), C.fs.remove(b); }
  g.instant = false;
  if (!g.begin(&C)) return puts("sin memoria"), 1;
  for (int i = 0; i < 400 && g.screen == Screen::Boot; ++i) { C.frame({}); if (i == 70) shot("arranque"); if (i == 150) shot("portada"); }
  CHECK(g.screen == Screen::Intro, "tras cargar no empieza la presentacion (%s)", g.error ? g.error : "");
  C.wait(3, true), shot("presentacion");
  C.tap(A_PAUSE);
  C.wait(3);
  CHECK(g.screen == Screen::Main, "ESC no salta la presentacion");
  C.wait(1, true), shot("menu");
  printf("memoria: %zu KB grande, %zu KB rapida, Game %zu bytes\n", gUsed >> 10, gFast >> 10, sizeof(Game));
  // Ajustes: entrar en los once apartados y mover todas las filas a derecha e izquierda. Ninguna debe quedarse sin efecto
  auto row = [&](int k) { for (int i = 0; i < 60 && g.ui.selected() != k; ++i) C.tap(A_DOWN); return g.ui.selected() == k; };  // baja hasta esa fila
  auto enter = [&](Screen want, int k) { C.frame({}); if (!row(k)) return false; C.tap(A_OK); return g.screen == want; };
  CHECK(enter(Screen::Settings, 3), "no se llega a Configuracion");
  int moved = 0;
  for (int t = 0; t < 11; ++t) {
    C.tap(A_OK);
    CHECK(GameTest::page(g) == t + 1, "apartado %d no se abre", t);
    C.wait(.1f, true), shot("ajustes");
    for (int r = 0; r < 14 && GameTest::page(g) == t + 1; ++r) {
      const uint32_t a = GameTest::sum(g.cfg);
      const Screen s0 = g.screen;
      C.tap(A_MRIGHT);
      if (g.screen != s0) { C.tap(A_CANCEL); C.tap(A_DOWN); continue; }
      moved += GameTest::sum(g.cfg) != a;
      C.tap(A_MLEFT), C.tap(A_DOWN);
    }
    if (GameTest::page(g)) C.tap(A_CANCEL);
    C.frame({}), row(t + 1);
  }
  printf("ajustes que cambian algo: %d\n", moved);
  CHECK(moved > 50, "pocos ajustes responden");
  C.tap(A_CANCEL);
  CHECK(!C.cfg.empty(), "los ajustes no se guardan");
  g.cfg.defaults(), g.applySettings();
  CHECK(g.screen == Screen::Main, "no vuelve al menu");
  // Partida nueva: cinematica, conversacion y juego
  g.newGame();
  for (int i = 0; i < 200 && g.screen != Screen::Scene; ++i) C.frame({});
  CHECK(g.screen == Screen::Scene, "la primera mision no abre su cinematica");
  C.wait(7, true), shot("cinematica");
  C.tap(A_PAUSE);
  CHECK(C.settle(), "no vuelve de la cinematica");
  for (int i = 0; i < 90 && !g.mis->talking(); ++i) C.frame({});
  CHECK(g.mis->talking(), "no empieza la conversacion con mama");
  C.wait(1.5f, true), shot("dialogo");
  C.wait(3, true), shot("dialogo2");
  C.tap(A_PAUSE);
  C.wait(1, true);
  CHECK(!g.mis->talking(), "ESC no salta la conversacion");
  C.wait(2, true), shot("partida");
  // Pausa y sus paginas
  C.tap(A_PAUSE), C.wait(.3f, true), shot("pausa");
  CHECK(g.screen == Screen::Pause, "ESC no pausa (pantalla %d)", (int)g.screen);
  C.tap(A_CANCEL);
  C.tap(A_MAP), C.wait(.3f, true), shot("mapa");
  CHECK(g.screen == Screen::Map, "no se abre el mapa");
  for (int i = 0; i < 5; ++i) C.tap(A_ZOOMIN);
  C.wait(.2f, true), shot("mapa_cerca");
  C.tap(A_OK), C.tap(A_VEHICLE), C.wait(.2f, true), shot("mapa_completo"), C.tap(A_VEHICLE);
  C.tap(A_CANCEL);
  CHECK(g.screen == Screen::Play, "el mapa no vuelve a la partida");
  C.tap(A_PHONE), C.wait(.3f, true), shot("telefono");
  CHECK(g.screen == Screen::Phone, "no se abre el telefono");
  C.tap(A_CANCEL);
  g.mis->abort("prueba"), C.wait(.5f, true), shot("fallo"), C.tap(A_VEHICLE);
  CHECK(!g.mis->failed(), "no se puede dejar la mision fallida");
  {  // Trabajos: con la historia avanzada, la lista de favores; y en una mototaxi, el de mototaxista
    const uint64_t antes = g.mis->done;
    g.mis->done = (1ull << 50) - 1, g.s->crece(2), C.settle();
    C.tap(A_PHONE), C.wait(.2f);
    for (int i = 0; i < 12 && GameTest::page(g) != 1; ++i) { row(3), C.tap(A_OK); if (GameTest::page(g) != 1) break; }
    C.wait(.2f, true), shot("trabajos");
    CHECK(GameTest::page(g) == 1, "no se abre Trabajos (pagina %d)", GameTest::page(g));
    row(2), C.tap(A_OK), C.wait(.2f, true), shot("favores");
    CHECK(GameTest::page(g) == 7, "no se abren los favores (pagina %d)", GameTest::page(g));
    C.tap(A_CANCEL), C.tap(A_CANCEL);
    while (g.screen != Screen::Play && C.frames < 90000) C.tap(A_CANCEL);
    const int moto = g.s->deliver(ModelKind{CarKind::Hatch, 1980}, 2, 100, 1);
    CHECK(moto >= 0, "no hay sitio para la mototaxi");
    if (moto >= 0) {
      CHECK(!g.mis->startTaxi(), "a pie no se es taxista");
      g.s->player.p = g.s->cars.door(moto);
      for (int i = 0; i < 300 && !g.s->player.driving(); ++i) C.frame({}), i % 40 == 0 ? C.tap(A_VEHICLE) : (void)0;
      CHECK(g.s->player.driving() && g.mis->startTaxi(), "no se puede trabajar de mototaxista");
      C.wait(1, true), shot("mototaxista");
      g.mis->abort("prueba"), g.mis->giveUp();
      for (int i = 0; i < 300 && g.s->player.driving(); ++i) C.frame({}), i % 40 == 0 ? C.tap(A_VEHICLE) : (void)0;
    }
    g.mis->done = antes, g.s->crece(0), C.settle();
  }
  // Tiendas: todas, por dentro
  int shops = 0;
  for (int i = 0; i < g.s->world->npoi; ++i) {
    static const char* seen[24];
    static int ns = 0;
    const char* ty = g.s->poiType(i);
    bool dup = false;
    for (int k = 0; k < ns; ++k) dup |= !strcmp(seen[k], ty);
    if (dup || ns >= 24 || !strcmp(ty, "penal")) continue;   // al penal solo lleva la historia
    seen[ns++] = ty;
    g.s->go(Session::Go::Enter, i);
    CHECK(C.settle(), "%s: no carga", ty);
    CHECK(g.s->inside() == i, "%s: no se entra", ty);
    C.wait(.4f, true), shot(ty);
    g.openShop(i, false), C.wait(.2f, true), shot("tienda");
    for (int k = 0; k < 9; ++k) { const Screen a = g.screen; if (a != Screen::Shop) break; C.tap(A_DOWN); }
    if (g.screen == Screen::Shop) C.tap(A_CANCEL);
    C.settle(6);
    if (g.s->inside() >= 0) g.s->go(Session::Go::Leave, -1), CHECK(C.settle(), "%s: no se sale", ty);
    CHECK(hypotf(g.s->where().x - g.s->poi(i).x, g.s->where().z - g.s->poi(i).z) < 15, "%s: sale a %.0f %.0f y su puerta esta en %.0f %.0f", ty, g.s->where().x, g.s->where().z, g.s->poi(i).x, g.s->poi(i).z);
    ++shops;
  }
  printf("tipos de local: %d\n", shops);
  // Tienda del menu, ayuda, foto y galeria
  g.s->eco.money = 90000;
  C.tap(A_PAUSE);
  if (enter(Screen::Store, 3)) {
    C.wait(.2f, true), shot("catalogo");
    for (int i = 0; i < 6; ++i) C.tap(A_DOWN);
    C.tap(A_OK), C.wait(1, true), shot("catalogo_modelos");
    C.tap(A_OK), C.wait(1, true), shot("catalogo_ficha");
    C.tap(A_DOWN), C.tap(A_OK), C.wait(.3f, true);
    int own = 0;
    for (const auto& k : g.s->eco.garage) own += k.on;
    CHECK(own >= 1, "la compra no llega al garaje");
    C.tap(A_CANCEL), C.tap(A_CANCEL), C.tap(A_CANCEL);
  } else CHECK(false, "no se llega a la tienda");
  if (g.screen != Screen::Play) C.tap(A_PAUSE), C.wait(.2f);
  while (g.screen != Screen::Play && C.frames < 90000) C.tap(A_CANCEL);
  C.tap(A_PAUSE);
  CHECK(enter(Screen::Photo, 5), "no se llega al estudio");
  C.wait(.5f, true), C.tap(A_MRIGHT), C.wait(.2f, true), shot("foto");
  C.tap(A_OK), C.wait(1.5f, true);
  C.tap(A_CANCEL), C.wait(.2f);
  while (g.screen != Screen::Play && C.frames < 90000) C.tap(A_CANCEL);
  CHECK(C.fs.size("gp4/partidas/foto00.bmp") > 1000, "la foto no llega a la unidad");
  // Guardar, volver al menu y continuar
  C.settle();
  const V3 p0 = g.s->where();
  g.s->crowd.folk.remember(123, Memory::Hurt, g.s->weather.day());
  CHECK(p0.x > 100 && p0.z > 100, "esta fuera del distrito: %.0f %.0f", p0.x, p0.z);
  CHECK(g.saveSlot(2, false), "no guarda"), C.wait(1);
  g.toMenu(), C.wait(2, true), shot("menu_partida");
  CHECK(g.saves.newest() == 2, "la ranura guardada no aparece (%d)", g.saves.newest());
  CHECK(g.loadSlot(2) && C.settle(), "no carga");
  const V3 p1 = g.s->where();
  CHECK(fabsf(p0.x - p1.x) + fabsf(p0.z - p1.z) < 3, "aparece en otro sitio: %.0f %.0f -> %.0f %.0f", p0.x, p0.z, p1.x, p1.z);
  CHECK(g.s->crowd.folk.memo[123].mood < 70, "el vecino ha olvidado");
  C.wait(1, true), shot("cargada");
  // Iconos: la combinacion los oculta y se recuerda
  Input in; in.toggleHud = true; C.frame(in);
  CHECK(!g.cfg.hud, "la combinacion no oculta los iconos");
  C.wait(.5f, true), shot("sin_iconos");
  in = Input{}, in.toggleHud = true, C.frame(in);
  CHECK(g.cfg.hud, "la combinacion no los vuelve a ensenar");
  // Un solo lienzo de 400x240 para todo, cueste lo que cueste la imagen: solo se recorta el detalle lejano, y vuelve cuando sobra tiempo
  int distintas = 0, imagenes = 0;
  auto mira = [&](float sec) { for (int k = 0; k < (int)(sec * 30); ++k) C.frame({}, k % 10 == 0), ++imagenes, distintas += g.r.w() != 400 || g.r.h() != 240 || g.r.gfx->width() != 400 || g.r.gfx->height() != 240; };
  C.load = 50000, mira(12);
  CHECK(g.lod.value < 1, "con 50 ms por imagen no recorta el detalle lejano (%.2f)", g.lod.value);
  C.load = 9000, mira(90);
  CHECK(g.lod.value > .95f, "con 9 ms no recupera el detalle (%.2f)", g.lod.value);
  for (int p = 0; p < 3; ++p) g.cfg.applyPreset(p), g.applySettings(), mira(.3f);
  for (Screen q : {Screen::Map, Screen::Settings, Screen::Phone, Screen::Pause}) g.go(q), mira(.3f), g.go(Screen::Play);
  printf("%d imagenes, %d que no miden 400x240\n", imagenes, distintas);
  CHECK(!distintas, "el lienzo ha cambiado de tamano %d veces", distintas);
  g.cfg.defaults(), g.applySettings();
  C.load = 0, C.wait(2);
  // La unidad se va y vuelve
  C.fs.on = false, C.wait(.5f, true), shot("sin_unidad");
  CHECK(g.screen == Screen::Lost, "no se entera de que falta la unidad");
  C.fs.on = true, C.wait(2, true);
  CHECK(g.screen == Screen::Play, "no se recupera al volver la unidad");
  g.toMenu(), C.wait(1);
  g.screen = Screen::Main;
  CHECK(enter(Screen::Help, 4), "no se llega a la ayuda"), C.wait(.2f, true), shot("ayuda"), C.tap(A_DOWN), C.tap(A_DOWN), C.wait(.1f, true), shot("ayuda_iconos"), C.tap(A_CANCEL);
  CHECK(enter(Screen::Gallery, 5), "no se llega a la galeria"), C.wait(.2f, true), shot("galeria");
  C.tap(A_DOWN), C.tap(A_OK), C.wait(.5f, true), CHECK(GameTest::photos(g) == 1, "la galeria no ve la foto"), C.tap(A_OK), C.wait(.6f, true), shot("visor"), C.tap(A_CANCEL), C.tap(A_CANCEL), C.tap(A_CANCEL);
  CHECK(enter(Screen::Credits, 6), "no se llega a los creditos"), C.wait(4, true), shot("creditos"), C.tap(A_CANCEL);
  printf("%d imagenes, sonido: %d canales, cortes %u\n", C.frames, g.audio.stats.active, (unsigned)g.audio.stats.underruns.load());
  puts(bad ? "MAL" : "OK");
  return bad != 0;
}
