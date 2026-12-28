// Fotos de la calle: busca grupos de vecinos y coches con gente dentro, y les acerca la camara. Para revisar como se ve la poblacion.
//   retrato RAIZ CARPETA X Z HORA [SEGUNDOS] [FOTOS] [que: 0 grupos, 1 coches, 2 vista general]
#include <vector>
#include "host.h"
int main(int n, char** v) {
  if (n < 6) return puts("retrato RAIZ CARPETA X Z HORA [SEGUNDOS] [FOTOS] [QUE]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  const int secs = n > 6 ? atoi(v[6]) : 30, shots = n > 7 ? atoi(v[7]) : 6, what = n > 8 ? atoi(v[8]) : 0;
  s.traffic.limit = 30, s.crowd.limit = 26;
  s.start({(float)atof(v[3]), 40, (float)atof(v[4])}, 0, (float)atof(v[5]), 7);
  P.settle();
  int done = 0;
  uint32_t last = 0;
  for (int f = 0; f < secs * 30 && done < shots; ++f) {
    P.frame({}, 1 / 30.f, f % 5 == 0);
    if (f < 90 || f % 45) continue;
    Camera cam = s.cam.camera();
    char title[160] = "";
    if (what == 0) {
      int best = -1, most = 1;
      for (int i = 0; i < Crowd::kMax; ++i) if (const Ped& p = s.crowd.ped[i]; p.on && p.party && p.lead < 0 && p.party != last && !p.passing()) if (const int k = s.crowd.party(i); k > most) most = k, best = i;
      if (best < 0) continue;
      const Ped& p = s.crowd.ped[best];
      last = p.party;
      const float a = p.yaw + (done & 1 ? .6f : -.5f);
      cam.at = p.p + V3{0, 1.0f, 0}, cam.eye = cam.at + V3{sinF(a) * 4.6f, .9f, cosF(a) * 4.6f}, cam.fovY = 46;
      const float k = s.col.ray(cam.at, cam.eye, .2f);
      cam.eye = cam.at + (cam.eye - cam.at) * fmaxf(.4f, k * .95f);
      char b[56];
      int w = snprintf(title, sizeof title, "%s", s.crowd.folk.name(p.folk, b));
      for (const Ped& o : s.crowd.ped) if (o.on && o.lead == best) w += snprintf(title + w, sizeof title - (size_t)w, " + %s (%s)", s.crowd.folk.name(o.folk, b), Folk::bondName(s.crowd.folk.relation(p.folk, o.folk)));
      printf("%d: %s; estado %d\n", done, title, (int)p.st);
    } else if (what == 1) {
      int best = -1;
      float bd = 90;
      for (int i = 0; i < Vehicles::kMax; ++i) if (const Vehicle& c = s.cars[i]; c.mode == CarMode::Rail && c.driver && c.fleet >= 0 && (uint32_t)c.fleet != last) if (const float d = len(c.p - s.player.p) - (c.con >= 0 ? 40 : 0); d < bd) bd = d, best = i;
      if (best < 0) continue;
      const Vehicle& c = s.cars[best];
      last = (uint32_t)c.fleet;
      const float a = c.yaw + (done % 3 == 0 ? .55f : done % 3 == 1 ? 1.1f : -.6f), d = done & 1 ? 13.f : 5.6f;
      cam.at = c.p + V3{0, 1.0f, 0}, cam.eye = cam.at + V3{sinF(a) * d, 1.1f, cosF(a) * d}, cam.fovY = 44;
      char b[56], m[56] = "nadie";
      if (c.con >= 0) s.crowd.folk.name(c.con, m);
      printf("%d: %s, lo lleva %s; a su lado %s (%s)\n", done, catalogue.name(c.kind), s.crowd.folk.name(c.who, b), m, Folk::bondName(s.crowd.folk.relation(c.who, c.con)));
    } else {
      float t;
      const Lane l = s.traffic.lanes.nearest(s.player.p, 200, &t);
      V3 d;
      const V3 q = s.traffic.lanes.at(l, t, 0, &d);
      cam.eye = q + V3{0, 9.f + 4 * (float)done, 0} - d * 6.f, cam.at = q + d * 40.f, cam.fovY = 58;
    }
    for (int k = 0; k < 25; ++k) {               // que lleguen sus mallas
      s.stream.update(s.player.p, {}, norm(cam.at - cam.eye), *P.r.gfx, 0);
      for (int q = 0; q < 10 && s.stream.step(); ++q) {}
      s.draw(cam);
      Gfx& g = *P.r.gfx;
      g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
    }
    char b[200];
    snprintf(b, sizeof b, "%s/r%d.ppm", v[2], done++), P.shot(b);
  }
  return 0;
}
