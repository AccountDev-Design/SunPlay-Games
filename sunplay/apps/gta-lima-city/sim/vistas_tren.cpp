// Capturas de la Linea 1 en marcha: anden, subida, por dentro, sentado, paso entre coches, desde fuera.   vistas_tren CARPETA SALIDA [ESTACION] [HORA] [SENTIDO]
#include "host.h"
#include "src/metro.h"
static bool anda(Partida& P, V3 meta, float seg, float cerca = .25f, bool dibuja = false) {
  Session& s = P.s;
  for (int k = 0; k < (int)(seg * 30); ++k) {
    const V3 d = meta - s.player.p;
    if (hypotf(d.x, d.z) < cerca) return true;
    Input in;
    in.held |= 1u << A_FORWARD;
    s.cam.yaw = atan2f(d.x, d.z);
    P.frame(in, 1 / 30.f, dibuja);
  }
  return false;
}
int main(int c, char** v) {
  if (c < 3) return puts("vistas_tren CARPETA SALIDA [ESTACION] [HORA] [SENTIDO]"), 2;
  static Partida P(v[1]);
  Session& s = P.s;
  Tren& T = s.tren;
  const int e = c > 3 ? atoi(v[3]) : 7, dir = c > 5 ? atoi(v[5]) : 1;
  const float hora = c > 4 ? (float)atof(v[4]) : 11;
  int n = 0;
  auto foto = [&](const char* q) { for (int k = 0; k < 3; ++k) P.frame({}, 1 / 30.f); char f[300]; snprintf(f, sizeof f, "%s/%02d_%s.ppm", v[2], n++, q); P.shot(f); };
  s.start(vi::entradaDe(e, 0) + V3{0, .5f, 0}, 0, hora, 3), s.crece(2), P.settle();
  float yaw;
  // Un poco antes de que llegue el proximo
  { float f; T.siguiente(e, dir, &f); T.pon(T.reloj() + f - 22); }
  const V3 q0 = T.llegada(e, dir, &yaw);
  s.go(Session::Go::Place, -1, q0 + V3{0, .1f, 0}, yaw + PI), P.settle();
  s.cam.pitch = -.12f;
  { const vi::Anden a = vi::andenDe(e); const V3 q = a.local(s.player.p), d = a.local(s.player.p + V3{sinf(yaw), 0, cosf(yaw)}) - q; printf("jugador en %.1f %.1f %.1f; espaldas %.2f %.2f; mira %.2f, yaw %.2f\n", (double)q.x, (double)(q.y - a.R), (double)q.z, (double)d.x, (double)d.z, (double)s.player.yaw, (double)yaw); }
  auto espera = [&](auto f, float seg) { for (int k = 0; k < (int)(seg * 30) && !f(); ++k) P.frame({}, 1 / 30.f, false); };
  auto mio = [&]() { const Tren::Vivo* q = nullptr; for (auto& k : T.vivo_) if (k.k >= 0 && k.f.dir == dir && k.f.est == e && k.f.en >= 0) q = &k; return q; };
  foto("anden");
  espera([&] { float f; const int k = T.siguiente(e, dir, &f); return f < 3.0f || T.ficha(k).en >= 0; }, 60);
  s.cam.yaw = yaw + PI + .9f; foto("llega");
  espera([&] { return mio() && mio()->abre > .95f; }, 30);
  s.cam.yaw = yaw + PI + .5f; foto("puertas");
  printf("en la estacion: %s\n", mio() ? "si" : "no");
  if (!mio()) return 1;
  { const Tren::Vivo& q = *mio();
    float bd = 1e9f; int bc = 0; float bz = 0;
    for (int k = 0; k < 6; ++k) for (float z : vagon::kPuerta) if (const float d = len(q.m[k].point({2.3f, .7f, z}) - s.player.p); d < bd) bd = d, bc = k, bz = z;
    anda(P, q.m[bc].point({2.1f, .7f, bz}), 4), anda(P, q.m[bc].point({.1f, .7f, bz}), 4);
    printf("dentro %d coche %d, loc %.2f %.2f %.2f, puertas %s\n", T.dentro(), T.coche(), (double)T.loc_.x, (double)T.loc_.y, (double)T.loc_.z, kPuertas[(int)q.f.puertas]);
  }
  if (!T.dentro()) return 1;
  auto rumbo = [&]() { const M4& m = T.vivo_[T.abordo_].m[T.coche_]; return atan2f(m.m[8], m.m[10]); };
  s.cam.yaw = rumbo(), s.cam.pitch = -.1f; foto("dentro_delante");
  s.cam.yaw = rumbo() + PI; foto("dentro_atras");
  espera([&] { return T.suyo().v > 8; }, 40);
  s.cam.yaw = rumbo() + PI / 2; foto("ventana_izq");
  s.cam.yaw = rumbo() - PI / 2; foto("ventana_der");
  s.cam.yaw = rumbo() + .6f; foto("dentro_marcha");
  // Andar por el pasillo hasta el coche de al lado, con el tren en marcha
  { const int co = T.coche_, a = co > 0 ? co - 1 : co + 1;
    const float z = a < co ? 1.f : -1.f;
    for (int k = 0; k < 30 * 25 && T.dentro() && T.coche_ == co; ++k) { Input in; in.held |= 1u << A_FORWARD; const M4& m = T.vivo_[T.abordo_].m[T.coche_]; const V3 d = m.point({0, .7f, T.loc_.z + 2 * z}) - s.player.p; s.cam.yaw = atan2f(d.x, d.z); P.frame(in, 1 / 30.f, false); if (k == 60) foto("pasillo"); }
    printf("cambio de coche: %d -> %d, sigue dentro %d, v %.1f\n", co, T.coche_, T.dentro(), (double)T.suyo().v); foto("otro_coche"); }
  // Sentarse en el libre mas cercano
  for (int k = 0; k < 30 * 20 && s.prompt().what != Do::Asiento; ++k) { Input in; in.held |= 1u << A_FORWARD; const M4& m = T.vivo_[T.abordo_].m[T.coche_]; const V3 d = m.point({.55f * sinf((float)k * .02f), .7f, T.loc_.z + (T.coche_ ? 2.f : -2.f)}) - s.player.p; s.cam.yaw = atan2f(d.x, d.z); P.frame(in, 1 / 30.f, false); }
  printf("asiento: %s\n", s.prompt().text);
  if (s.prompt().what == Do::Asiento) { s.act(s.prompt()); espera([&] { return s.player.seated(); }, 8); printf("sentado %d en %d\n", s.player.seated(), T.asiento_); s.cam.yaw = s.player.yaw + PI + .5f; foto("sentado_de_frente"); s.cam.yaw = s.player.yaw + .3f; foto("sentado_ventana"); }
  { const Pasaje::Cuenta& q = T.pasaje.cuenta; int dentro = 0, fuera = 0; for (int i = 0; i < Pasaje::kMax; ++i) if (T.pasaje.v_[i].st) ++(T.pasaje.v_[i].dentro() ? dentro : fuera); int aqui = 0; for (int i = 0; i < Pasaje::kMax; ++i) aqui += T.pasaje.v_[i].dentro() && T.pasaje.v_[i].vivo == T.abordo_ && T.pasaje.v_[i].coche == T.coche_; printf("en su coche %d; cada uno ocupa %zu bytes\n", aqui, sizeof(Viajero)); printf("viajeros: %d dentro, %d fuera; suben %d bajan %d sentados %d\n", dentro, fuera, q.suben, q.bajan, q.sentados); }
  // Desde fuera, a la altura de las ventanas y desde la calle
  espera([&] { return T.suyo().en < 0 && T.suyo().v > 9; }, 60);
  for (int k = 0; k < 3; ++k) {
    const M4& m = T.vivo_[T.abordo_].m[2];
    s.cam.forced = true, s.cam.manual = s.cam.camera(), s.cam.manual.zNear = .22f, s.cam.manual.zFar = 1500, s.cam.manual.fovY = 52;
    s.cam.manual.eye = m.point(k == 0 ? V3{7, 2.6f, 6} : k == 1 ? V3{-16, 3.5f, 22} : V3{3.2f, 2.0f, 0}), s.cam.manual.at = m.point(k == 0 ? V3{0, 1.9f, 0} : k == 1 ? V3{0, 1.9f, 10} : V3{0, 1.7f, 0});
    P.frame({}, 1 / 1000.f); char f[300]; snprintf(f, sizeof f, "%s/%02d_fuera%d.ppm", v[2], n++, k); P.shot(f);
  }
  return 0;
}
