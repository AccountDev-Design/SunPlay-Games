// Animaciones: los pies no patinan, las transiciones no dan tirones y cada gesto lleva las manos adonde debe.
//   prueba_animacion CARPETA
#include "host.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0) {
  char s[160];
  snprintf(s, sizeof s, f, a, b);
  printf("  %-4s %-62s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
// Cuanto resbala lo que toca el suelo. Se sigue el punto de la suela que apoya (talon o bola), en el mundo.
struct Slide {
  V3 was[2][2];
  bool on[2][2] = {}, first = true;
  float slip = 0, way = 0, worst = 0, sink = 0;
  V3 last;
  void add(const Joints& j, V3 p, float yaw, float dt, float floorAt = 0) {
    const Pose q = solvePose(j);
    const M4 m = translate(p) * rotY(yaw);
    for (int s = 0; s < 2; ++s)
      for (int k = 0; k < 2; ++k) {
        const V3 w = m.point(q.bone[s ? B_FOOT_R : B_FOOT_L].point({s ? -.102f : .102f, 0, k ? .075f : -.095f}));
        const bool g = w.y - p.y - floorAt < .010f;
        sink = fmaxf(sink, p.y - w.y);
        if (!first && g && on[s][k]) {
          const float d = flatD(w, was[s][k]);
          slip += d, worst = fmaxf(worst, d / dt);
        }
        on[s][k] = g, was[s][k] = w;
      }
    if (!first) way += flatD(p, last);
    last = p, first = false;
  }
  static float flatD(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
  float pct() const { return way > .01f ? 100 * slip / way : 0; }
};
static float jerk(const Joints& a, const Joints& b) {  // el mayor salto de una articulacion entre dos imagenes
  float m = 0;
  const Pose p = solvePose(a), q = solvePose(b);
  for (int i = 0; i < B_COUNT; ++i) m = fmaxf(m, len(p.bone[i].point(rig::rest(i)) - q.bone[i].point(rig::rest(i))));
  return m;
}
static void gaits() {
  puts("Marcha en llano: lo que resbala el pie que apoya, respecto a lo que avanza el cuerpo");
  const float dt = 1 / 30.f;
  for (float v : {.6f, 1.2f, 1.75f, 2.6f, 4.f, 5.4f}) {
    Body b;
    Slide s;
    V3 p;
    float most = 0;
    for (int i = 0; i < 300; ++i) {
      p.z += v * dt;
      b.set(Anim::Move), b.track(p, 0, dt);
      const Joints was = b.cur;
      b.update(dt, v);
      if (i > 20) s.add(b.cur, p, 0, dt), most = fmaxf(most, jerk(was, b.cur));
    }
    char n[80];
    snprintf(n, sizeof n, "a %.2f m/s", v);
    check(s.pct() < 4 && s.sink < .05f, n, "%.1f %%, pie mas hundido %.1f cm", s.pct(), s.sink * 100);
  }
  {  // acelera, frena, gira y retrocede
    Body b;
    Slide s;
    V3 p;
    float yaw = 0, v = 0, most = 0;
    for (int i = 0; i < 900; ++i) {
      const float t = i * dt, want = fmodf(t, 6) < 2 ? 1.75f : fmodf(t, 6) < 4 ? 5.4f : 0;
      v += clampf(want - v, -18 * dt, 14 * dt), yaw += dt * (fmodf(t, 5) < 2 ? 1.2f : 0);
      p = p + V3{sinF(yaw), 0, cosF(yaw)} * (v * dt);
      b.set(v > .15f ? Anim::Move : Anim::Idle), b.track(p, yaw, dt);
      const Joints was = b.cur;
      b.update(dt, v);
      s.add(b.cur, p, yaw, dt);
      if (i > 2) most = fmaxf(most, jerk(was, b.cur));
    }
    check(s.pct() < 7, "arrancar, frenar, correr y girar", "%.1f %%", s.pct());
    check(most < .45f, "sin tirones", "mayor salto entre imagenes %.2f m", most);
  }
  for (int k = 0; k < 3; ++k) {
    Body b;
    Slide s;
    V3 p;
    const float a = k * 1.5708f + 1.5708f;
    for (int i = 0; i < 200; ++i) p = p + V3{sinF(a), 0, cosF(a)} * (1.5f * dt), b.set(Anim::Move), b.track(p, 0, dt), b.update(dt, 1.5f), i > 20 ? s.add(b.cur, p, 0, dt) : void();
    check(s.pct() < 8, k == 1 ? "en guardia, hacia atras" : "en guardia, de lado", "%.1f %%", s.pct());
  }
}
static void gestures() {
  puts("Gestos: pies quietos, manos en su sitio y vuelta al reposo");
  static const char* const N[] = {"recoger", "atender", "tirar de la puerta", "empujar la puerta", "nevera", "beber", "comer", "mando de la tele", "armario", "rebuscar", "tablero", "lavarse", "pagar", "entregar", "vaciar la caja", "exigir", "apuntar", "radio", "senalar", "llamar"};
  const float dt = 1 / 30.f;
  for (int a = (int)Anim::PickUp; a <= (int)Anim::Beckon; ++a) {
    Body b;
    Slide s;
    const V3 p;
    float most = 0, low = 9;
    for (int i = 0; i < 20; ++i) b.track(p, 0, dt), b.update(dt, 0);
    b.restart((Anim)a);
    const float T = gestureTime((Anim)a) > 0 ? gestureTime((Anim)a) : 2.5f;
    for (float t = 0; t < T; t += dt) {
      const Joints was = b.cur;
      b.track(p, 0, dt), b.update(dt, 0), s.add(b.cur, p, 0, dt), most = fmaxf(most, jerk(was, b.cur));
      const V3 h = solvePose(b.cur).bone[B_HAND_R].point({-.226f, .83f, .02f});
      low = fminf(low, h.y);
    }
    const Joints end = b.cur;
    b.set(Anim::Idle);
    for (int i = 0; i < 40; ++i) b.track(p, 0, dt), b.update(dt, 0);
    char n[64];
    snprintf(n, sizeof n, "%s (%.1f s)", N[a - (int)Anim::PickUp], T);
    const bool floorAct = a == (int)Anim::PickUp;
    check(most < .30f && s.slip < .12f, n, "salto %.2f m, resbala %.1f cm", most, s.slip * 100);
    if (floorAct) check(low < .10f && low > -.04f, "  la mano llega al suelo", "a %.1f cm", low * 100);
    (void)end;
  }
  {  // sentarse y levantarse: los pies no se mueven y al sentarse la cadera queda a la altura del asiento
    Body b;
    Slide s;
    const V3 p;
    for (int i = 0; i < 20; ++i) b.track(p, 0, dt), b.update(dt, 0);
    b.set(Anim::SitDown);
    for (float t = 0; t < 1; t += dt) b.track(p, 0, dt), b.update(dt, 0), s.add(b.cur, p, 0, dt);
    const V3 hip = solvePose(b.cur).bone[B_PELVIS].point({0, .98f, 0});
    check(s.slip < .12f && fabsf(hip.y - .51f) < .06f && fabsf(hip.z + kSeatBack) < .05f, "sentarse", "resbala %.1f cm, cadera a %.2f m", s.slip * 100, hip.y);
    const Joints was = b.cur;
    b.shift({0, 0, kSeatBack}), b.set(Anim::Sit), b.fade = 1, b.update(dt, 0);
    const V3 h2 = solvePose(b.cur).bone[B_HEAD].point(rig::rest(B_HEAD)), h1 = solvePose(was).bone[B_HEAD].point(rig::rest(B_HEAD));
    check(len(h2 - h1 - V3{0, 0, kSeatBack}) < .05f, "pasar a estar sentado sin salto", "%.1f cm", len(h2 - h1 - V3{0, 0, kSeatBack}) * 100);
  }
}
static void world(Partida& P) {
  puts("En la partida: protagonista y peatones");
  Session& s = P.s;
  s.start({3612, 5, 1900}, 0, 12, 3), P.settle();
  Slide me;
  Input in;
  float most = 0;
  int seated = 0;
  Slide ped[Crowd::kMax];
  uint32_t id[Crowd::kMax] = {};
  float slip = 0, way = 0;
  for (int i = 0; i < 1800; ++i) {
    const float dt = 1 / 30.f, t = i * dt;
    in = Input{};
    if (fmodf(t, 12) < 9) in.held |= 1u << A_FORWARD;
    if (fmodf(t, 12) > 4 && fmodf(t, 12) < 8) in.held |= 1u << A_RUN;
    if (i % 90 == 0) s.cam.yaw += .5f;
    const Joints was = s.player.body.cur;
    P.frame(in, dt);
    if (i > 30 && s.player.ground) me.add(s.player.body.cur, s.player.p, s.player.yaw, dt), most = fmaxf(most, jerk(was, s.player.body.cur));
    for (int k = 0; k < Crowd::kMax; ++k) {
      const Ped& p = s.crowd.ped[k];
      // En cuesta no vale esta medida: el suelo no esta a la altura del cuerpo, y un pie en el aire pasa por apoyado
      const bool ok = p.on && p.n.y > .9985f && Slide::flatD(p.p, s.player.p) < 40 && (p.body.anim == Anim::Move || p.body.anim == Anim::Idle || p.body.anim == Anim::Talk);
      if (!ok || p.id != id[k]) {
        slip += ped[k].slip, way += ped[k].way;
        ped[k] = Slide{}, id[k] = p.on ? p.id : 0;
        if (!ok) continue;
      }
      const_cast<Body&>(p.body).apoya(0);        // a quien no se ve no se le doblan las piernas hasta que hace falta
      ped[k].add(p.body.cur, p.p, p.yaw, dt);
    }
    for (const Ped& p : s.crowd.ped) seated += p.on && p.st == PedDo::Perch;
  }
  for (const Slide& k : ped) slip += k.slip, way += k.way;
  check(me.pct() < 9, "protagonista por la calle", "%.1f %% en %.0f m", me.pct(), me.way);
  check(way > 100 && 100 * slip / way < 12, "peatones cercanos", "%.1f %% en %.0f m", 100 * slip / way, way);
  check(most < .6f, "protagonista sin tirones", "%.2f m", most);
}
int main(int n, char** v) {
  gaits(), gestures();
  if (n > 1) {
    static Partida P(v[1]);
    world(P);
  }
  puts(gFail ? "MAL" : "Animaciones: bien");
  return gFail != 0;
}
