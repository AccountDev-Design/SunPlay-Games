// Fisica de los vehiculos: que el indice espacial y lo que se recuerda del suelo dan lo mismo que preguntarlo todo.
//   prueba_fisica CARPETA [parte]
#include "host.h"
#include "game/opt/banco.h"
#include "game/vehicles/goma.h"
static int gFail = 0;
static void check(bool ok, const char* what, const char* f = "", double a = 0, double b = 0, double c = 0) {
  char s[200];
  snprintf(s, sizeof s, f, a, b, c);
  printf("  %-4s %-58s %s\n", ok ? "ok" : "MAL", what, s);
  gFail += !ok;
}
static float flat2(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
static const V3 kPista{830, 8, 3640};
static void pista(Partida& P, uint32_t seed) {     // la del aeropuerto, sin trafico ni gente
  P.s.traffic01 = P.s.people01 = 0;
  P.s.cars.clear(), P.s.start(kPista, PI / 2, 12, seed), P.settle();
  P.s.cars.clear();
}
// Lo mismo con todas las optimizaciones y sin ninguna, desde el mismo sitio
static void indice(Partida& P) {
  puts("Indice espacial y memoria del suelo");
  Vehicles& V = P.s.cars;
  uint32_t enteras = 0, contactos = 0, perdidos = 0, pares = 0, pasos = 0;
  float worst = 0;
  for (int seed = 0; seed < 12; ++seed) {
    static Vehicle fin[2][Vehicles::kMax];
    for (int pass = 0; pass < 2; ++pass) {
      pista(P, 5);
      V.bruta = V.sinCache = pass == 1, V.comprobar = pass == 0, V.cuenta = {};
      Rng r((uint32_t)(seed * 91 + 7));
      for (int i = 0; i < Vehicles::kMax; ++i) {   // los 48 huecos, apretados: tambien autobuses atravesados en varias casillas
        const V3 p{kPista.x + r.r(-34, 34), kPista.y, kPista.z + r.r(-17, 17)};
        const int c = V.spawn((CarKind)r.i((int)CarKind::Count), r.i(16), p, r.r(-PI, PI), i % 5 ? CarMode::Loose : CarMode::Parked);
        if (i % 5) V[c].v = V3{r.r(-14, 14), 0, r.r(-14, 14)};
      }
      for (int f = 0; f < 150; ++f) V.step(1 / 30.f, kPista, 1), ++pasos;
      if (!pass) contactos += V.cuenta.contactos, perdidos += V.cuenta.perdidos, pares += V.cuenta.pares, enteras += V.cuenta.enteras;
      for (int i = 0; i < Vehicles::kMax; ++i) fin[pass][i] = V[i];
    }
    for (int i = 0; i < Vehicles::kMax; ++i) worst = fmaxf(worst, len(fin[0][i].p - fin[1][i].p));
  }
  V.bruta = V.sinCache = V.comprobar = false;
  check(perdidos == 0 && contactos > 1000, "el indice no se deja ningun contacto", "%.0f contactos, %.0f perdidos", contactos, perdidos);
  check(worst < .02f, "acaban donde acababan comparando todos con todos", "diferencia mayor %.4f m", worst);
  printf("       %.1f parejas por paso en vez de 1128; repaso entero en el %.1f %% de los pasos\n", (double)pares / (pasos / 2), 100. * enteras / (pasos / 2));
}
static void suelo(Partida& P) {  // cotas y empujones por toda la ciudad: con lo recordado y sin ello
  puts("Suelo, paredes y objetos por toda la ciudad");
  Session& s = P.s;
  Rng r(77);
  int n = 0, mal = 0, libres = 0, malos = 0, toca = 0, falso = 0;
  float lejos = 0;
  static const V3 at[] = {{2324, 30, 1560}, {2280, 30, 2030}, {2700, 20, 3200}, {1010, 300, 720}, {1700, 30, 2350}, {2145, 30, 1500}};
  for (const V3& q : at) {
    s.start(q, 0, 12, 5), P.settle();
    for (int i = 0; i < 6000; ++i) {
      V3 p = s.player.p + V3{r.r(-140, 140), 0, r.r(-140, 140)};
      GroundHit g;
      if (!s.col.ground(p.x, p.z, p.y + (i & 1 ? 1.1f : 30.f), g)) continue;
      float y;
      uint8_t m;
      const bool ok = s.col.height(p.x, p.z, p.y + (i & 1 ? 1.1f : 30.f), y, m);
      ++n, mal += !ok || y != g.y || m != g.mat;
      p.y = g.y;
      Collision::Cerca c;
      s.col.look(c, p, 3.4f);
      libres += c.libre;
      for (int k = 0; k < 6; ++k) {                // dentro de lo que vale lo mirado, el mismo empujon al bit
        const float a = r.r(-PI, PI), d = r.r(0, 1.15f), b = r.r(-PI, PI), e = r.r(0, 2.4f);
        const V3 o{p.x + sinF(a) * d + sinF(b) * e, p.y + r.r(-.5f, .5f), p.z + cosF(a) * d + cosF(b) * e};
        V3 x = o, y2 = o, nx, ny;
        const bool hx = s.col.push(x, .9f, 1.5f, &nx), hy = c.libre ? false : s.col.push(y2, .9f, 1.5f, &ny, c);
        toca += hx;
        if (hx != hy || len(x - y2) > 0 || (hx && len(nx - ny) > 0)) { ++malos, lejos = fmaxf(lejos, len(x - y2)), falso += c.libre; if (getenv("VER")) printf("   libre %d n %d: movido %.3f y %.3f, desde el centro %.2f\n", c.libre, c.n, len(x - o), len(y2 - o), len(o - p)); }
      }
    }
  }
  check(mal == 0 && n > 20000, "la cota rapida es la de siempre", "%.0f puntos, %.0f distintos", n, mal);
  check(malos == 0 && toca > 2000, "el empujon es el mismo con lo recordado", "%.0f empujones, %.0f distintos", toca, malos);
  check(libres > n / 10, "sitios sin nada que mirar", "%.0f %%", 100. * libres / n);
}
static const char* const kName[] = {"turismo", "compacto", "todoterreno", "camioneta", "taxi", "deportivo", "patrulla", "furgoneta", "ambulancia", "autobus", "camion", "moto"};
// Un coche solo en la pista, con los mandos que diga `drive`. Devuelve al terminar los segundos o cuando `drive` diga que ya
struct Ensayo {
  Partida& P;
  int c = -1;
  V3 from;
  float t = 0;
  bool simple = false;
  void put(CarKind k, float speed, bool plain) {
    P.s.cars.clear();
    simple = plain, t = 0;
    P.s.cars.full = plain ? 0 : 8;
    from = {470, 8, 3640};
    c = P.s.cars.spawn(k, 1, from, PI / 2, CarMode::Loose);
    P.s.cars[c].v = P.s.cars[c].fwd() * speed, from = P.s.cars[c].p;
    for (int i = 0; i < 2; ++i) step(1 / 30.f);
  }
  Vehicle& car() { return P.s.cars[c]; }
  void step(float dt) { car().fuel = 1, car().health = 100; P.s.cars.step(dt, car().p, 1), t += dt; }
};
static void conduccion(Partida& P) {
  puts("Conduccion: neumaticos (N) frente al modelo de antes (A)");
  pista(P, 5);
  Ensayo E{P};
  printf("  %-12s %17s %17s %15s %17s %15s %11s\n", "", "0-72 km/h, s", "frenar 72, m", "curva 54, g", "derrape mano", "vuelve en, s", "cabeceo");
  bool okAcc = true, okBrake = true, okTurn = true, okDrift = true, okBack = true, okLean = true, okStraight = true;
  float lo = 9, hi = 0;
  for (int k = 0; k < (int)CarKind::Count; ++k) {
    float acc[2], brk[2], lat[2], drift[2], back[2], dive[2], squat[2], roll[2], off[2];
    for (int m = 0; m < 2; ++m) {
      E.put((CarKind)k, 0, m);
      squat[m] = 0;
      while (E.car().speed() < 20 && E.t < 30) { E.car().throttle = 1, E.step(1 / 30.f), squat[m] = fminf(squat[m], E.car().bodyPitch); }
      acc[m] = E.t, off[m] = fabsf(E.car().p.z - E.from.z);
      E.put((CarKind)k, 20, m);
      const V3 a = E.car().p;
      dive[m] = 0;
      while (E.car().speed() > .3f && E.t < 20) { E.car().throttle = 0, E.car().brake = 1, E.step(1 / 30.f), dive[m] = fmaxf(dive[m], E.car().bodyPitch); }
      brk[m] = len(E.car().p - a);
      E.put((CarKind)k, 15, m);
      float sum = 0;
      int n = 0;
      roll[m] = 0;
      for (int i = 0; i < 75; ++i) {
        const V3 v0 = E.car().v;
        E.car().steer = 1, E.car().throttle = E.car().speed() < 15 ? .8f : 0, E.car().brake = 0, E.step(1 / 30.f);
        const V3 v1 = E.car().v;                     // lo que tuerce la trayectoria, no el morro
        if (i > 25) sum += fabsf(remainderf(atan2f(v1.x, v1.z) - atan2f(v0.x, v0.z), 2 * PI)) * 30 * len(v1) / 9.8f, ++n;
        roll[m] = fmaxf(roll[m], fabsf(E.car().bodyRoll));
      }
      lat[m] = sum / (float)n;
      E.put((CarKind)k, 17, m);
      drift[m] = 0;
      auto slip = [&] { const Vehicle& c = E.car(); return fabsf(atan2f(dot(c.v, c.side()), fmaxf(fabsf(c.speed()), .5f))); };
      for (int i = 0; i < 30; ++i) E.car().steer = 1, E.car().handbrake = true, E.step(1 / 30.f), drift[m] = fmaxf(drift[m], slip());
      E.car().handbrake = false, E.car().steer = 0, E.t = 0;
      while ((slip() > .06f || fabsf(E.car().yawRate) > .12f) && E.t < 6) E.car().throttle = .3f, E.step(1 / 30.f);
      back[m] = E.t;
    }
    printf("  %-12s N %5.2f  A %5.2f N %5.1f  A %5.1f N %.2f A %.2f N %4.0f A %4.0f gr N %.1f  A %.1f %6.3f %.3f %.3f\n", kName[k], acc[0], acc[1], brk[0], brk[1], lat[0], lat[1], drift[0] * 57.3f, drift[1] * 57.3f, back[0], back[1], dive[0], squat[0], roll[0]);
    okAcc &= fabsf(acc[0] - acc[1]) < acc[1] * .16f, okStraight &= off[0] < .3f;
    okBrake &= brk[0] < brk[1] * 1.7f && brk[0] > 16;
    okTurn &= lat[0] > .65f && lat[0] < 1.25f;   // girando y acelerando a la vez: a los de traccion trasera les queda menos para girar
    okDrift &= drift[0] > .12f || k == 9 || k == 10 || k == 11;
    okBack &= back[0] < 3.5f;
    okLean &= dive[0] > .02f && squat[0] < -.008f && (k == 11 || roll[0] > .02f) && dive[0] < .16f && roll[0] < .18f;
    lo = fminf(lo, acc[0]), hi = fmaxf(hi, acc[0]);
  }
  check(okAcc && okStraight, "aceleran como su clase, y en linea recta");
  check(okBrake, "frenan en una distancia creible");
  check(okTurn, "agarre en curva, acelerando, entre 0,65 y 1,25 g");
  check(okDrift, "el freno de mano suelta la cola");
  check(okBack, "al soltarlo recuperan el agarre y dejan de girar");
  check(okLean, "se hunden al frenar, se sientan al acelerar y balancean");
  check(hi > lo * 1.6f, "cada clase conserva su caracter", "de %.1f a %.1f s", lo, hi);
  // Maniobrar: a paso de hombre con el volante a tope, adelante y marcha atras, el radio y la soltura son los de siempre
  float worst = 0, turnD = 0;
  for (int k = 0; k < (int)CarKind::Count; ++k)
    for (int rev = 0; rev < 2; ++rev) {
      float v[2], yaw[2];
      for (int m = 0; m < 2; ++m) {
        E.put((CarKind)k, 0, m);
        const float y0 = E.car().yaw;
        for (int i = 0; i < 45; ++i) E.car().steer = 1, E.car().throttle = rev ? -1 : 1, E.step(1 / 30.f);
        v[m] = E.car().speed(), yaw[m] = remainderf(E.car().yaw - y0, 2 * PI);
      }
      if (k != 11) worst = fmaxf(worst, fabsf(1 - v[0] / v[1])), turnD = fmaxf(turnD, fabsf(1 - yaw[0] / yaw[1]));
      if (getenv("VER")) printf("   %s %s: v %.2f y %.2f, gira %.2f y %.2f\n", kName[k], rev ? "atras" : "adelante", v[0], v[1], yaw[0], yaw[1]);
    }
  check(worst < .27f && turnD < .30f, "maniobra como antes, adelante y atras", "velocidad %.0f %%, giro %.0f %% de diferencia como mucho", worst * 100, turnD * 100);
  // Superficies
  float grip[2];
  for (int q = 0; q < 2; ++q) {
    E.put(CarKind::Sedan, 20, false);
    const V3 a = E.car().p;
    while (E.car().speed() > .3f && E.t < 20) { E.car().brake = 1; E.car().fuel = 1; P.s.cars.step(1 / 30.f, E.car().p, q ? .7f : 1), E.t += 1 / 30.f; }
    grip[q] = len(E.car().p - a);
  }
  check(grip[1] > grip[0] * 1.09f, "con el suelo mojado frena mas largo", "%.1f y %.1f m", grip[0], grip[1]);
  // Frenar en curva: el agarre se reparte
  float yaw[2];
  for (int q = 0; q < 2; ++q) {
    E.put(CarKind::Sedan, 18, false);
    for (int i = 0; i < 18; ++i) E.car().steer = 1, E.car().brake = q ? 1 : 0, E.step(1 / 30.f);
    yaw[q] = E.car().ay;
  }
  check(yaw[1] < yaw[0] * .93f, "frenar a fondo en curva deja menos agarre para girar", "%.1f y %.1f m/s2", yaw[0], yaw[1]);
  P.s.cars.full = 8;
}
// El mismo coche con las mismas teclas a 60, 30, 20 y 15 imagenes por segundo, y en camara lenta
static void paso(Partida& P) {
  puts("Paso fijo");
  pista(P, 5);
  Ensayo E{P};
  V3 fin[5];
  static const int F[4] = {1, 2, 3, 4};
  for (int m = 0; m < 4; ++m) {
    E.put(CarKind::Sedan, 0, false);
    E.P.s.cars.clear(), E.c = P.s.cars.spawn(CarKind::Sedan, 1, {470, 8, 3640}, PI / 2, CarMode::Loose), P.s.cars.debe_ = 0;
    for (int tick = 0; tick < 360; tick += F[m]) { Vehicle& c = E.car(); c.throttle = 1, c.steer = tick >= 180 ? .5f : 0; E.step((float)F[m] / 60); }
    fin[m] = E.car().p;
  }
  float far = 0;
  for (int m = 1; m < 4; ++m) far = fmaxf(far, len(fin[m] - fin[0]));
  check(far < .05f, "mismo recorrido a 60, 30, 20 y 15 imagenes por segundo", "diferencia mayor %.3f m en %.0f m", far, len(fin[0] - E.from));
  // Camara lenta: pasos que no son multiplo de 1/60. Lo que se dibuja avanza siempre lo mismo
  float jerk[2] = {};
  for (int m = 0; m < 2; ++m) {
    E.put(CarKind::Sedan, 20, m);
    const float dt = .35f / 30;
    V3 last = E.car().visto();
    for (int i = 0; i < 120; ++i) {
      E.car().throttle = .3f, E.step(dt);
      const V3 p = E.car().visto();
      if (i > 20) jerk[m] = fmaxf(jerk[m], fabsf(len(p - last) / dt / len(E.car().v) - 1));
      last = p;
    }
  }
  check(jerk[0] < .05f && jerk[1] < .08f, "en camara lenta se mueve sin tirones", "variacion %.1f %% y %.1f %%", jerk[0] * 100, jerk[1] * 100);
  P.s.cars.full = 8;
}
static bool sane(const Vehicle& c) { return std::isfinite(c.p.x + c.p.y + c.p.z + c.v.x + c.v.z + c.yaw + c.yawRate + c.bodyPitch + c.bodyRoll + c.bodyY) && fabsf(c.bodyPitch) < .2f && fabsf(c.bodyRoll) < .2f && fabsf(c.yawRate) <= 4.01f; }
static void choques(Partida& P) {
  puts("Choques en tres dimensiones");
  pista(P, 5);
  Vehicles& V = P.s.cars;
  auto car = [&](CarKind k, float x, float z, float yaw, float v, float y = 0) {
    const int i = V.spawn(k, 1, {600 + x, 8, 3640 + z}, yaw, CarMode::Loose);
    V[i].v = V[i].fwd() * v, V[i].p.y += y;
    return i;
  };
  auto mass = [&](int i) { return carTune(V[i].kind).mass; };
  auto vcg = [&](int i) { V3 v = V.solido(V[i]).v; return v.y = 0, v; };   // velocidad del centro de gravedad, que no esta en el centro del coche
  auto run = [&](int n) { for (int f = 0; f < n; ++f) V.step(1 / 30.f, {600, 8, 3640}, 1); };
  // De frente: se conserva la cantidad de movimiento en el golpe y no aparece energia
  float worstP = 0, gain = -1;
  bool good = true;
  for (int k = 0; k < 11; ++k) {
    V.clear();
    const float gap = (Vehicles::dims((CarKind)k).length + Vehicles::dims(CarKind::Sedan).length) * .5f - .1f;
    const int a = car((CarKind)k, 0, .4f, PI / 2, 14), b = car(CarKind::Sedan, gap, 0, -PI / 2, 10);
    const V3 p0 = vcg(a) * mass(a) + vcg(b) * mass(b);
    const float e0 = dot(V[a].v, V[a].v) * mass(a) + dot(V[b].v, V[b].v) * mass(b);
    V.nhits = 0;
    good &= V.collide(a, b) && V.nhits == 1;
    const V3 p1 = vcg(a) * mass(a) + vcg(b) * mass(b);
    worstP = fmaxf(worstP, len(p1 - p0) / (mass(b) * 20)), gain = fmaxf(gain, 2 * (V.solido(V[a]).energia() * mass(a) + V.solido(V[b]).energia() * mass(b)) / e0 - 1);   // con lo que gira y lo que sube
    good &= V[b].impact > 5;
    run(60), good &= sane(V[a]) && sane(V[b]);
  }
  check(worstP < .01f && gain < 0 && good, "de frente: conserva el impulso y pierde energia", "error %.2f %%, energia %.0f %% en el que menos", worstP * 100, gain * 100);
  // El pesado manda: un camion apenas nota a un compacto
  V.clear();
  int a = car(CarKind::Truck, -9, 0, PI / 2, 12), b = car(CarKind::Hatch, 6, 0, -PI / 2, 0);
  run(24);
  check(V[a].v.x > 6 && V[b].v.x > V[a].v.x - 1, "la masa cuenta: el camion sigue y el compacto sale despedido", "%.1f y %.1f m/s", V[a].v.x, V[b].v.x);
  // De lado, detras del centro: gira hacia donde toca, balancea y no atraviesa
  float yaw = 0, roll = 0;
  bool dir = true;
  for (int side = -1; side <= 1; side += 2) {
    V.clear();
    b = car(CarKind::Sedan, 0, 0, 0, 0), a = car(CarKind::Suv, -9, side * 1.7f, PI / 2, 13);   // le da en la aleta trasera o en la delantera
    float w = 0, r = 0;
    for (int f = 0; f < 40; ++f) { run(1); if (fabsf(V[b].yawRate) > fabsf(w)) w = V[b].yawRate; if (fabsf(V[b].bodyRoll) > fabsf(r)) r = V[b].bodyRoll; }
    dir &= w * side > .4f, yaw = fmaxf(yaw, fabsf(w)), roll = fmaxf(roll, fabsf(r));
  }
  check(dir && roll > .02f && roll < .19f, "de lado: gira segun donde le den y balancea", "%.1f rad/s, %.3f rad", yaw, roll);
  // La altura cuenta: uno sobre un puente y otro debajo no se tocan
  V.clear();
  a = car(CarKind::Sedan, 0, 0, 0, 0), b = car(CarKind::Sedan, .5f, .5f, .3f, 0, 2.f);
  V[b].air = true;
  const bool over = V.collide(a, b);
  V[b].p.y = V[a].p.y + .5f;
  check(!over && V.collide(a, b), "a distinta altura no hay choque; a la misma, si");
  // Alcance de la carroceria: por encima del centro de gravedad vuelca hacia fuera, por debajo al reves
  Vehicle t;
  t.kind = CarKind::Sedan;
  V.shove(t, {0, 1.2f, 0}, {5, 0, 0});
  const float up = t.vRoll;
  t.vRoll = 0, V.shove(t, {0, .1f, 0}, {5, 0, 0});
  check(up * t.vRoll < 0, "la altura del golpe decide hacia donde se inclina");
  // Muro del final de la pista y edificios, a toda velocidad y con los dos niveles: nadie atraviesa nada
  int through = 0, tries = 0;
  Rng r(5);
  P.s.start({2324, 30, 1560}, 0, 12, 5), P.settle();
  for (int m = 0; m < 2; ++m) {
    V.full = m ? 0 : 8;
    for (int i = 0; i < 60; ++i) {
      V.clear();
      const V3 q = P.s.player.p + V3{r.r(-60, 60), 0, r.r(-60, 60)};
      if (!V.clearSpot(q, 4)) continue;
      V3 x = q;
      if (P.s.col.push(x, 1.4f, 1.5f)) continue;     // ya empieza dentro de algo
      const int c = V.spawn((CarKind)r.i(12), 1, q, r.r(-PI, PI), CarMode::Loose);
      V[c].v = V[c].fwd() * r.r(25, 55);
      V3 was = V[c].centro();                       // el centro: el que vuelca tiene los bajos arriba
      ++tries;
      for (int f = 0; f < 45; ++f) {
        V[c].health = 100, V.step(1 / 30.f, V[c].p, 1);
        const V3 now = V[c].centro();
        if (const V3 d = now - was; len(d) > .05f && P.s.col.ray(was, now) < .98f) { ++through; break; }
        if (!sane(V[c])) { ++through; break; }
        was = now;
      }
    }
  }
  V.full = 8, V.clear();
  check(through == 0 && tries > 40, "a 200 km/h por el centro nadie atraviesa un edificio", "%.0f lanzamientos, %.0f atravesados", tries, through);
  // Monton de 40 coches durante un minuto: ni valores imposibles ni coches que no paran
  pista(P, 5), V.clear();
  bool ok = true;
  for (int i = 0; i < 40; ++i) { const int c = V.spawn((CarKind)r.i(12), 1, kPista + V3{r.r(-16, 16), 0, r.r(-10, 10)}, r.r(-PI, PI), CarMode::Loose); V[c].v = V3{r.r(-20, 20), 0, r.r(-20, 20)}; }
  for (int f = 0; f < 1800; ++f) { V.step(1 / 30.f, kPista, 1); for (int i = 0; i < 40; ++i) ok &= sane(V[i]); }
  float left = 0;
  int asleep = 0;
  for (int i = 0; i < 40; ++i) left = fmaxf(left, len(V[i].v)), asleep += V[i].nivel == Nivel::Dormida;
  check(ok && left < .3f, "un monton de 40 se deshace, se para y no da valores imposibles", "%.2f m/s al minuto, %.0f dormidos", left, asleep);
}
static void niveles(Partida& P) {
  puts("Niveles de calculo");
  pista(P, 5);
  Vehicles& V = P.s.cars;
  V.full = 5;
  const V3 at = kPista;
  auto count = [&](Nivel k) { int n = 0; for (int i = 0; i < Vehicles::kMax; ++i) n += V[i].mode == CarMode::Loose && V[i].nivel == k; return n; };
  for (int i = 0; i < 30; ++i) { const int c = V.spawn(CarKind::Sedan, 1, at + V3{(float)(i / 3) * 14 - 60, 0, (float)(i % 3) * 7 - 7}, PI / 2, CarMode::Loose); V[c].throttle = .3f; }
  V.step(1 / 30.f, at, 1);
  check(count(Nivel::Completa) == 5 && count(Nivel::Simple) == 25, "respeta el presupuesto", "%.0f completa, %.0f simple", count(Nivel::Completa), count(Nivel::Simple));
  bool nearest = true;
  float worst = 0;
  for (int i = 0; i < 30; ++i) if (V[i].nivel == Nivel::Completa) worst = fmaxf(worst, flat2(V[i].p, at));
  for (int i = 0; i < 30; ++i) if (V[i].nivel == Nivel::Simple) nearest &= flat2(V[i].p, at) > worst - 14;
  check(nearest, "la completa, para los cercanos");
  // Uno que va y viene en el limite no cambia de nivel a cada imagen
  V.clear(), V.full = 8;
  int c = V.spawn(CarKind::Sedan, 1, at, PI / 2, CarMode::Loose), swaps = 0;
  Nivel was = V[c].nivel;
  for (int f = 0; f < 600; ++f) {
    V[c].throttle = .02f;
    const V3 eye = V[c].p + V3{0, 0, 50 + 5 * sinf(f * .5f)};
    V.step(1 / 30.f, eye, 1), swaps += V[c].nivel != was, was = V[c].nivel;
  }
  check(swaps <= 2, "en el limite no parpadea", "%.0f cambios en 20 s", swaps);
  // Cambiar de nivel en marcha no da tirones
  float jump = 0, dv = 0;
  for (int m = 0; m < 2; ++m) {
    V.clear();
    c = V.spawn(CarKind::Sedan, 1, {500, 8, 3640}, PI / 2, CarMode::Loose), V[c].v = V[c].fwd() * 18;
    for (int f = 0; f < 90; ++f) {
      V.full = (f / 20 + m) & 1 ? 8 : 0;
      V[c].throttle = .45f, V[c].steer = .06f;
      const V3 p0 = V[c].p, v0 = V[c].v;
      V.step(1 / 30.f, V[c].p, 1);
      if (f > 2) jump = fmaxf(jump, fabsf(len(V[c].p - p0) - len(v0) / 30)), dv = fmaxf(dv, len(V[c].v - v0) * 30);
    }
  }
  check(jump < .03f && dv < 10, "al cambiar de nivel en marcha no hay saltos", "%.3f m, %.1f m/s2 como mucho", jump, dv);
  // Un golpe despierta y asciende; al calmarse, vuelve a bajar y se duerme
  V.clear(), V.full = 8;
  const V3 far = at + V3{0, 0, 120};               // lejos del foco: por distancia le tocaria la simple
  c = V.spawn(CarKind::Sedan, 1, at + V3{8, 0, 0}, 0, CarMode::Loose);
  for (int f = 0; f < 60; ++f) V.step(1 / 30.f, far, 1);
  const bool slept = V[c].nivel == Nivel::Dormida;
  const int d = V.spawn(CarKind::Suv, 1, at + V3{-6, 0, 0}, PI / 2, CarMode::Loose);
  V[d].v = V[d].fwd() * 15;
  bool rose = false;
  for (int f = 0; f < 45; ++f) V.step(1 / 30.f, far, 1), rose |= V[c].nivel == Nivel::Completa && V[d].nivel == Nivel::Completa;
  for (int f = 0; f < 400; ++f) V.step(1 / 30.f, far, 1);
  check(slept && rose && V[c].nivel == Nivel::Dormida && V[d].nivel == Nivel::Dormida, "un choque despierta y asciende a los dos; despues se duermen");
  V[c].throttle = 1, V.step(1 / 30.f, far, 1), V.step(1 / 30.f, far, 1);
  check(V[c].nivel == Nivel::Simple && V[c].speed() > .01f, "si lo conducen, despierta", "nivel %.0f, %.3f m/s, salud %.0f", (int)V[c].nivel, V[c].speed(), V[c].health);
  // La placa no llega: se recorta poco a poco, y se recupera
  V.full = 8, V.techo = 99;
  for (int i = 0; i < 4; ++i) V.govern(true, 3500);
  const int low = V.techo;
  for (int i = 0; i < 700; ++i) V.govern(false, 1500);
  V.govern(true, 300);
  check(low == 4 && V.techo >= 8, "si las imagenes llegan tarde por los coches, baja el tope; despues lo recupera", "de 8 a %.0f", low);
  V.techo = 99;
}
static void danos(Partida& P) {
  puts("Danos, piezas y particulas");
  pista(P, 5);
  Vehicles& V = P.s.cars;
  // Cada golpe, en su lado
  bool side = true;
  static const float At[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  for (int k = 0; k < 11; ++k)
    for (int q = 0; q < 4; ++q) {
      Vehicle c;
      c.kind = (CarKind)k, c.yaw = .7f;
      const CarDims& D = Vehicles::dims(c.kind);
      hundir(c, c.side() * (At[q][0] * D.width * .5f) + c.fwd() * (At[q][1] * D.length * .5f), 9);
      for (int j = 0; j < 4; ++j) side &= j == q ? c.chapa[j] > .3f : c.chapa[j] < .02f;
    }
  check(side, "cada golpe hunde su lado y no otro");
  Vehicle light;
  light.kind = CarKind::Sedan, hundir(light, light.fwd() * 2.3f, 2);
  check(light.chapa[0] == 0, "un roce no deja marca");
  // La chapa no se abre: los vertices que estaban juntos siguen juntos, con las cuatro zonas hundidas en los modelos de verdad
  float gap = 0, out = 0;
  int models = 0, same = 0;
  ObjSet tres;
  for (int m = 0; m < kModels + 12; m += 13) {
    const ObjSet* o = nullptr;
    for (int i = 0; i < 40 && !(o = P.s.stream.car(m, tres)); ++i) P.s.stream.step(), P.s.stream.update(P.s.player.p, {}, {0, 0, 1}, *P.r.gfx, 0);
    if (!o) continue;
    const ModelKind k = m < kModels ? catalogue.kind(m) : ModelKind((CarKind)(m - kModels));
    if (k == CarKind::Moto) continue;
    ++models;
    Vehicle c;
    c.kind = k, c.chapa[0] = 1, c.chapa[1] = .8f, c.chapa[2] = .9f, c.chapa[3] = .6f;
    M4 b[16];
    if (!zonas(c, k, b)) { gap = 9; continue; }
    espejos(c, k, b);
    auto puerta = [](const PVtx& p) { const int b = p.bones >> 4; return (b >= 1 && b <= 4) || b >= 14; };
    const Mesh& M = *o->lod[0];
    const CarDims& D = Vehicles::dims(k);
    for (uint32_t i = 0; i < M.nv; ++i) {
      const PVtx& p = M.v[i];
      const V3 x{p.x * M.scale, p.y * M.scale, p.z * M.scale}, y = b[p.bones >> 4].point(x);
      out = fmaxf(out, fmaxf(fabsf(y.x) - D.width * .5f - .25f, fabsf(y.z) - D.length * .5f - .15f));
      for (uint32_t j = i + 1; j < M.nv && j < i + 260; ++j) {
        const PVtx& q = M.v[j];
        if (abs(p.x - q.x) + abs(p.y - q.y) + abs(p.z - q.z) > 0 || puerta(p) != puerta(q)) continue;
        ++same, gap = fmaxf(gap, len(y - b[q.bones >> 4].point({q.x * M.scale, q.y * M.scale, q.z * M.scale})));
      }
    }
  }
  check(models > 25 && gap < .012f, "la chapa hundida no se abre", "%.0f modelos, %.0f parejas de vertices, separacion %.1f mm", models, same, gap * 1000);
  check(out < .12f, "ni se sale de la caja del coche", "%.2f m", out);
  Vehicle c;
  c.kind = CarKind::Sedan;
  M4 b[16];
  check(!zonas(c, c.kind, b), "un coche intacto se dibuja sin huesos, como siempre");
  for (int g = 1; g < 256; ++g) { Vehicle q; q.health = 50, ponerChapa(q, (uint8_t)g, 0), side &= guardarChapa(q) == g; }
  check(side, "los golpes caben en un byte de la ficha y vuelven iguales");
  // Choques sin parar: los depositos no crecen
  const size_t mem = gUsed;
  Rng r(3);
  int most = 0, parts = 0, seen = 0;
  for (int i = 0; i < 24; ++i) V.spawn((CarKind)r.i(12), 1, kPista + V3{r.r(-25, 25), 0, r.r(-14, 14)}, r.r(-PI, PI), CarMode::Loose);
  for (int f = 0; f < 900; ++f) {
    if (f % 40 == 0) for (int i = 0; i < 24; ++i) V[i].v = norm(kPista - V[i].p) * 22, V[i].still = 0, V[i].health = fmaxf(0, V[i].health - 6);
    P.frame({}, 1 / 30.f, f % 3 == 0);
    V.step(1 / 30.f, kPista, 1);
    most = std::max(most, V.destrozos.vivas()), parts = std::max(parts, V.destrozos.piezas()), seen += V.destrozos.piezas() > 0;
  }
  check(gUsed == mem && most <= V.destrozos.motas && most > 30 && parts <= Destrozos::kTrozos && parts > 5, "medio minuto de choques sin parar: nada crece", "hasta %.0f particulas y %.0f piezas", most, parts);
  V.destrozos.clear(), V.destrozos.motas = 0;
  for (int f = 0; f < 60; ++f) { if (f == 0) for (int i = 0; i < 24; ++i) V[i].v = norm(kPista - V[i].p) * 22; V.step(1 / 30.f, kPista, 1); }
  check(V.destrozos.vivas() == 0, "con las particulas quitadas no hay ninguna");
  V.destrozos.motas = 72;
  // Reparar
  V.clear();
  const int k = V.spawn(CarKind::Sedan, 1, kPista, 0, CarMode::Loose);
  V[k].health = 45, V.step(1 / 30.f, kPista, 1), V[k].chapa[0] = 1, V[k].roto = 17;
  V.step(1 / 30.f, kPista, 1);
  const bool kept = V[k].chapa[0] == 1 && V[k].roto == 17 && chapaDe(V[k]) == Chapa::Destrozada;
  V[k].health = 100, V.step(1 / 30.f, kPista, 1);
  check(kept && V[k].chapa[0] == 0 && !V[k].roto, "en el taller vuelve a quedar entero");
  // Arde un rato y se apaga
  V[k].health = 0;
  float t = 0;
  V.step(1 / 30.f, kPista, 1);
  const bool fire = V[k].arde > 5;
  while (V[k].arde > 0 && t < 60) V.step(1 / 30.f, kPista, 1), t += 1 / 30.f;
  check(fire && t < 20, "un siniestro arde un rato y se apaga", "%.0f s", t);
  V.clear();
}
int main(int n, char** v) {
  if (n < 2) return puts("prueba_fisica CARPETA [parte]"), 1;
  static Partida P(v[1]);
  const int part = n > 2 ? atoi(v[2]) : -1;
  if (part < 0 || part == 0) indice(P);
  if (part < 0 || part == 1) suelo(P);
  if (part < 0 || part == 2) conduccion(P);
  if (part < 0 || part == 3) paso(P);
  if (part < 0 || part == 4) choques(P);
  if (part < 0 || part == 5) niveles(P);
  if (part < 0 || part == 6) danos(P);
  puts(gFail ? "MAL" : "Fisica: bien");
  return gFail != 0;
}
