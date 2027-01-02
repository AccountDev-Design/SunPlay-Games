// Reproduce todas las cinematicas y guarda una imagen de cada plano: prueba_escenas RAIZ CARPETA [ESCENA]
// LIMPIO=1 delante: a 474x284 y sin franjas negras, para la portada
#include "game/intro/scene.h"
#include "host.h"
int main(int argc, char** argv) {
  static Partida P(argv[1]);
  Session& s = P.s;
  int bad = 0;
  const bool clean = getenv("LIMPIO");       // sin franjas negras, para la portada
  
  s.start(antes(3455, 293, 11180), 0, 9, 3);
  P.settle();
  static ScenePlayer E;
  for (int id = 0; id < kScenes; ++id) {
    if (argc > 3 && atoi(argv[3]) != id) continue;
    E.start(id, s);
    int shot = -1, frames = 0;
    float held = 0;
    while (E.playing() && ++frames < 6000) {
      if (!E.update(1 / 20.f, s, false)) break;
      for (int k = 0; k < 12 && s.stream.step(); ++k) {}
      static int was = -1;
      held = E.showing() && E.take() == was ? held + 1 / 20.f : 0, was = E.take();
      const bool snap = E.showing() && E.take() != shot && held > kScene[id].take[E.take()].time * .5f;
      if (!snap && frames % 4) continue;
      s.drawPlay();
      Gfx& g = *P.r.gfx;
      g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
      if (!snap) continue;
      shot = E.take(), held = 0;
      if (!clean) E.overlay(Hud{P.r.gfx->pixels(), P.r.w(), P.r.h()});
      char b[200];
      snprintf(b, sizeof b, "%s/e%02d_%d.ppm", argv[2], id, shot), P.shot(b);
    }
    const bool ok = !E.playing() && shot == kScene[id].ntake - 1;
    bad += !ok;
    printf("escena %2d %-24s %d planos %5.1f s %s\n", id, sceneName(id), shot + 1, frames / 20.f, ok ? "" : "FALLO");
    for (int k = 0; k < 90; ++k) P.frame({}, 1 / 30.f, false);
    if (s.intro || s.cam.forced || s.crowd.sceneOnly || s.heroHidden) ++bad, puts("FALLO: la partida no vuelve a su sitio");
    int extra = 0;
    for (const Ped& p : s.crowd.ped) extra += p.on && p.extra;
    if (extra) ++bad, printf("FALLO: quedan %d figurantes\n", extra);
  }
  puts(bad ? "MAL" : "OK");
  return bad != 0;
}
