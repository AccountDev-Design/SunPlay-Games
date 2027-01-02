// La ciudad sin menus: trafico del parque de 3.500, vecinos del padron de 6.000, choques y memoria. Falla si algo no cuadra.
//   prueba_vida RAIZ [CARPETA_DE_CAPTURAS] [SEGUNDOS]
#include "host.h"
static int bad = 0;
#define CHECK(c, ...) ((c) ? (void)0 : (void)(++bad, printf("FALLO: " __VA_ARGS__), puts("")))
int main(int argc, char** argv) {
  static Partida P(argv[1]);
  Session& s = P.s;
  const char* out = argc > 2 ? argv[2] : nullptr;
  const int secs = argc > 3 ? atoi(argv[3]) : 40;
  struct Place { const char* name; V3 p; float yaw, hour; } L[] = {{"avenida", antes(4423, 271, 12390), 0, 9}, {"mercado", antes(3159, 246, 12913), 0, 11}, {"barrio", antes(3359, 285, 11409), 0, 18}, {"San Carlos", antes(2996, 231, 14220), 0, 13}, {"cerro", antes(5643, 349, 10327), 0, 15}, {"Bayovar", antes(5019, 304, 11384), 1, 20}};
  for (auto& q : L) {
    s.start(q.p, q.yaw, q.hour, 5);
    CHECK(P.settle(), "%s: no termina de cargar", q.name);
    int maxCars = 0, maxPeds = 0, sumC = 0, sumP = 0, n = 0;
    double tStep = 0, worst = 0;
    int tris = 0, drop = 0;
    for (int f = 0; f < secs * 30; ++f) {
      Input in;
      if (f % 300 < 120) in.held = 1u << A_FORWARD;
      in.lookX = f % 200 < 60 ? .02f : 0;
      const double t0 = now();
      s.step(1 / 30.f, in, true);
      const double t = now() - t0;
      tStep += t, worst = fmax(worst, t);
      for (int k = 0; k < 4 && s.stream.step(); ++k) {}
      if (f % 15 == 0) {
        s.drawPlay();
        Gfx& g = *P.r.gfx;
        g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
        tris = std::max(tris, (int)g.stats().trisOut), drop += (int)g.stats().trisDropped;
      }
      const int c = s.traffic.stats.active, p = s.crowd.stats.active;
      maxCars = std::max(maxCars, c), maxPeds = std::max(maxPeds, p), sumC += c, sumP += p, ++n;
    }
    s.cars.fleet.count();
    const auto& F = s.cars.fleet.stats;
    printf("%-11s coches %d (max %d)  vecinos %d (max %d)  parque: %d circulan, %d cerca, %d aparcados, %d taller | charlas %d saludos %d molestias %d | paso %.2f ms (peor %.1f) tris %d perdidos %d\n", q.name, sumC / n, maxCars, sumP / n, maxPeds, F.light, F.active, F.parked, F.shop,
           s.dialogo.stats.charlas, s.crowd.stats.greeted, s.crowd.stats.bothered, tStep / n, worst, tris, drop);
    CHECK(F.light + F.active + F.parked + F.shop + F.garage == Fleet::kCars, "el parque no suma 3500");
    int act = 0, folk = 0;
    for (int i = 0; i < Vehicles::kMax; ++i) {
      const Vehicle& c = s.cars[i];
      if (c.mode == CarMode::None) continue;
      if (c.fleet >= 0) ++act, CHECK(s.cars.fleet.car[c.fleet].slot == i && s.cars.fleet.car[c.fleet].st == Fleet::St::Active, "coche %d y ficha %d no coinciden", i, c.fleet);
      CHECK(c.p.x == c.p.x && fabsf(c.p.y) < 400, "coche %d fuera de sitio", i);
    }
    CHECK(act == F.active, "%d coches con ficha y %d activos", act, F.active);
    for (int i = 0; i < Crowd::kMax; ++i) {
      const Ped& p = s.crowd.ped[i];
      if (!p.on || p.folk < 0) continue;
      ++folk, CHECK(s.crowd.folk.memo[p.folk].slot == i, "vecino %d y cuerpo %d no coinciden", p.folk, i);
      for (int j = i + 1; j < Crowd::kMax; ++j) CHECK(!s.crowd.ped[j].on || s.crowd.ped[j].folk != p.folk, "el vecino %d esta dos veces", p.folk);
    }
    int slots = 0;
    for (int i = 0; i < Folk::kPeople; ++i) slots += s.crowd.folk.memo[i].slot >= 0;
    CHECK(slots == folk, "%d fichas con cuerpo y %d cuerpos", slots, folk);
    if (out) {
      char b[200];
      s.drawPlay();
      Gfx& g = *P.r.gfx;
      g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
      snprintf(b, sizeof b, "%s/%s.ppm", out, q.name), P.shot(b);
    }
  }
  // Un vecino se acuerda: molestar baja su animo y no se olvida al perder el cuerpo
  Folk& K = s.crowd.folk;
  K.remember(77, Memory::Hurt, 1);
  CHECK(K.memo[77].mood < 70 && K.memo[77].fear > 100, "la memoria no guarda el golpe");
  int out24[8] = {};
  for (int i = 0; i < Folk::kPeople; ++i) ++out24[(int)K.doing(i, 11, 1)];
  printf("a las 11: duermen %d, en casa %d, de camino %d, trabajan %d, comen %d, pasean %d, ocio %d, han quedado %d\n", out24[0], out24[1], out24[2], out24[3], out24[4], out24[5], out24[6], out24[7]);
  puts(bad ? "MAL" : "OK");
  return bad != 0;
}
