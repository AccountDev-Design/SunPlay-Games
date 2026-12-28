// Hoja con los vehiculos del catalogo, dibujados por el motor del juego: para revisar de un vistazo que son distintos y estan enteros.
//   muestrario RAIZ SALIDA.ppm PRIMERO CUANTOS [COLUMNAS] [NIVEL 0..2] [VISTA 0..3] [SALTO]
#include "host.h"
int main(int n, char** v) {
  if (n < 5) return puts("muestrario RAIZ SALIDA PRIMERO CUANTOS [COLUMNAS] [NIVEL] [VISTA] [SALTO]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  const int first = atoi(v[3]), count = atoi(v[4]), cols = n > 5 ? atoi(v[5]) : 6, level = n > 6 ? atoi(v[6]) : 0, side = n > 7 ? atoi(v[7]) : 0, step = n > 8 ? atoi(v[8]) : 1;
  const int W = 266, H = 160, rows = (count + cols - 1) / cols;
  std::vector<uint16_t> sheet((size_t)(W * cols * H * rows));
  Gfx& g = *P.r.gfx;
  s.weather.begin(3, 10), g.setEnvironment(s.weather.environment());
  for (int i = 0; i < count; ++i) {
    const int m = getenv("LISTA") ? [&] { static std::vector<int> l; if (l.empty()) { FILE* f = fopen(getenv("LISTA"), "r"); for (int q; f && fscanf(f, "%d", &q) == 1;) l.push_back(q); if (f) fclose(f); } return (size_t)(first + i) < l.size() ? l[(size_t)(first + i)] : kModels; }() : first + i * step;
    if (m >= kModels) break;
    Vehicle c;
    c.mode = CarMode::Parked, c.kind = catalogue.kind(m), c.paint = (uint8_t)(m * 7 % 16), c.driver = 1, c.who = (int16_t)(m % 2500), c.p = {0, 900, 0};
    const float L = Vehicles::dims(c.kind).length, h = Vehicles::dims(c.kind).height, d = 1.9f + L * .85f;
    const float a = side == 0 ? .62f : side == 1 ? PI - .62f : side == 2 ? PI / 2 : 0;
    Camera cam;
    cam.at = c.p + V3{0, h * .42f, 0}, cam.eye = cam.at + V3{sinF(a) * d, d * .30f, cosF(a) * d}, cam.fovY = 34, cam.zFar = 60;
    WorldView::Params p;
    p.lod = level == 0 ? 4 : level == 1 ? d / 20 : d / 40, p.reach = 60, p.interior = true;
    for (int k = 0; k < 30; ++k) {
      s.stream.update({2324, 30, 1560}, {}, {0, 0, 1}, g, 0);
      for (int q = 0; q < 6 && s.stream.step(); ++q) {}
      g.beginFrame(cam), s.view.draw(g, cam, p), s.people.beginFrame();
      s.cars.clear();
      const int id = s.cars.spawn(c.kind, c.paint, c.p, 0, CarMode::Parked);
      s.cars[id].p = c.p, s.cars[id].n = {0, 1, 0}, s.cars[id].driver = 1, s.cars[id].who = c.who;
      s.cars.nhinge_ = s.cars.nsin_ = s.cars.ngente_ = 0;
      s.cars.drawOne(g, s.view, s.cars[id], len(cam.eye - c.p), 0, false);
      s.drivers(g), s.view.flush(g);
      g.endScene(), g.geometry(0), g.geometry(1), g.raster(0), g.raster(1);
    }
    const uint16_t* px = P.r.gfx->pixels();
    const int w = P.r.w(), hh = P.r.h();
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) sheet[(size_t)((i / cols * H + y) * W * cols + i % cols * W + x)] = px[y * hh / H * w + x * w / W];
  }
  ppm(v[2], sheet.data(), W * cols, H * rows);
  return 0;
}
