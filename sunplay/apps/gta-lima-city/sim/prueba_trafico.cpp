// Atascos que no se deshacen: quien juega esta quieto en varios sitios del distrito y se mira cuanto lleva esperando cada vehiculo.
//   prueba_trafico RAIZ [DESDE HASTA] [SEGUNDOS]
#include "consola.h"
#include "game/traffic/traffic.h"
#include "game/gameplay/missions.h"
static void cola(Session& s) {
  if (getenv("COLA")) for (int i = 0; i < Vehicles::kMax; ++i) {
      const Driver& D = s.traffic.driver(i);
      const Vehicle& c = s.cars[i];
      if (!D.on || D.wait < 15) continue;
      Traffic& T = s.traffic;
      const WorldData& w = *s.world;
      const int nd = T.lanes.endNode(D.lane), arm = T.lanes.armOf(nd, Lanes::edge(D.lane), Lanes::dir(D.lane) ? 0 : 1);
      printf("   #%d clase %d (%.1f %.1f) trabajo %d tramo %d.%d s %.1f de %.1f nudo %d tipo %d brazos %d curva %d paso %d espera %.0f obst %d dlat %.1f pausa %.1f sale %d luz %d salida %d largo %.1f", i, (int)c.kind, c.p.x, c.p.z, (int)D.job, Lanes::edge(D.lane), Lanes::dir(D.lane), D.s, T.lanes.stopAt(D.lane), nd, w.node[nd].type, w.node[nd].narms, D.inCurve, D.granted, D.wait, D.obstacle, D.dlat, D.pause, D.next < 0 ? -1 : Lanes::edge(D.next), T.color_[nd * 8 + arm], D.next < 0 ? -1 : T.exitRoom(i), D.next < 0 ? 0 : T.lanes.length(D.next));
      for (const Traffic::Pass& q : T.pass_) if (q.car >= 0 && q.node == nd) printf(" [cruza #%d de %d a %d]", q.car, Lanes::edge(q.from), Lanes::edge(q.to));
      puts("");
    }
}
int main(int argc, char** argv) {
  static Consola C(argv[1]);
  Game& g = C.g;
  if (!C.begin()) return puts(g.error ? g.error : "no arranca"), 1;
  g.cfg.autosave = 0, g.newGame();
  Session& s = *g.s;
  g.mis->abort(""), g.mis->giveUp(), s.edad = 2, s.crece(2);
  static const char* const L[] = {"#Óvalo de Bayóvar", "#Estación Santa Rosa", "#Estación San Martín", "#Estación San Carlos", "#Estación Los Postes", "#Estación Los Jardines", "#Estación Pirámide del Sol", "#Estación Caja de Agua",
                                 "#Mercado Mariscal Cáceres", "#Puente nuevo", "#Mercado Mangomarca", "#Plaza de Armas de Campoy", "#Losa del barrio", "Bar El Rinconcito", "#Fin de la pista", "#Subida a Mariátegui"};
  const int N = (int)(sizeof L / sizeof *L), from = argc > 3 ? atoi(argv[2]) : 0, to = argc > 3 ? atoi(argv[3]) : N - 1;
  const float dura = argc > 4 ? (float)atof(argv[4]) : 240;
  int bad = 0;
  for (int k = from; k <= to && k < N; ++k) {
    V3 p = g.mis->anchor(L[k]);
    if (getenv("EN")) sscanf(getenv("EN"), "%f,%f", &p.x, &p.z);   // en otro punto, para comparar
    s.cars.clear(), s.crime.clear();
    s.go(Session::Go::Place, -1, {p.x, vi::mundo->farTerrain(p.x, p.z) + 2, p.z}, 0), C.settle();
    const V3 aqui = s.player.p;
    float v = 0, peor = 0, tarde = 0;
    bool dicho = false;
    int n = 0, clavados = 0, quien = -1, puntas = 0;
    const int f1 = (int)(dura * 30);
    for (int f = 0; f < f1; ++f) {
      s.player.health = 100, s.time = 0;
      C.frame({}, f % 30 == 0);
      if (len(s.player.p - aqui) > 1.5f && s.player.state == PState::Foot) s.player.place(aqui, 0);
      if (f < 900) continue;
      int q = 0;
      for (int i = 0; i < Vehicles::kMax; ++i) {
        const Driver& d = s.traffic.driver(i);
        if (!d.on) continue;
        ++n, v += d.v;
        if (d.wait > 60) ++q;
        if (d.wait > peor) peor = d.wait, quien = i;
      }
      if (q > 0 && !dicho) dicho = true, printf("  a los %d s:\n", f / 30), cola(s);
      clavados += q > 0, tarde += (float)q, puntas = std::max(puntas, q);
    }
    const bool mal = peor > 100;
    bad += mal;
    printf("%-30s coches %4.1f  a %4.1f km/h  peor espera %4.0f s  tiempo con alguien clavado %3.0f %%  a la vez %d%s\n", L[k], (float)n / (float)(f1 - 900), v / (float)n * 3.6f, peor, 100.f * (float)clavados / (float)(f1 - 900), puntas, mal ? "  <-- ATASCO" : "");
  }
  printf("%s\n", bad ? "MAL" : "OK");
  return bad > 0;
}
