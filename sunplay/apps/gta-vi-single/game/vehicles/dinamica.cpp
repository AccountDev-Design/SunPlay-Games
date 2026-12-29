// Fisica de los vehiculos: niveles de calculo, paso fijo, neumaticos, suelo, paredes y choques.
//
//   step()   una vez por imagen: reparte niveles y da los pasos fijos de 1/60 s que toquen
//   tick()   un paso: mueve los de nivel Completa (cada paso) y Simple (uno de cada dos), y despues resuelve los contactos
//
// Las fuerzas van por unidad de masa: son aceleraciones, y la masa solo cuenta al chocar.
#include <algorithm>
#include "game/opt/sonda.h"
#include "game/vehicles/goma.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
static constexpr float kG = 9.8f, kPaso = 1 / 60.f, kLejos = 260;
void Vehicles::feel(int i, float yMax) {
  Vehicle& c = v_[i];
  Terreno& t = terreno_[i];
  const V3 d = c.p - t.at;
  ++cuenta.suelo;
  // Quieto en el mismo sitio y con el mismo mundo cargado, el suelo no ha cambiado
  if (!sinCache && t.epoca == vi::mundo->epoca && fabsf(d.x) + fabsf(d.z) < .004f && fabsf(d.y) < .02f && fabsf(c.yaw - t.yaw) < .001f) { ++cuenta.sueloVisto; return; }
  const CarDims& D = dims(c.kind);
  const V3 f = c.fwd(), s = c.side();
  t.at = c.p, t.yaw = c.yaw, t.epoca = c_->room.d ? 0 : vi::mundo->epoca, t.hay = 0;
  for (int k = 0; k < 4; ++k) {
    const float lx = (k & 1 ? -1.f : 1.f) * D.wheelX, lz = k < 2 ? D.frontZ : D.rearZ;
    const V3 q = c.p + s * lx + f * lz;
    if (c_->height(q.x, q.z, yMax, t.h[k], t.mat[k])) t.hay |= (uint8_t)(1 << k); else t.h[k] = c.p.y;
  }
}
// Altura, pendiente y suspension. `ax` y `ay` son las aceleraciones que cabecean y balancean la carroceria; con `feel`, ademas,
// los desniveles la sacuden: el chasis sigue al suelo y la carroceria, con su inercia, tarda en hacerle caso.
void Vehicles::settle(Vehicle& c, float dt, const float* h, float avg, float ax, float ay, bool soft, bool feel) {
  const CarTune& T = carTune(c.kind);
  const CarDims& D = dims(c.kind);
  const float base = D.frontZ - D.rearZ, av = fabsf(c.speed()), y0 = c.p.y;
  const V3 f = c.fwd(), s = c.side(), n0 = c.n;
  // Altura
  const float slopeV = -(c.n.x * c.v.x + c.n.z * c.v.z) / fmaxf(c.n.y, .3f);
  float vy = (c.air ? c.vy : slopeV) - 9.8f * dt;
  const float y = c.p.y + vy * dt;
  if (y <= avg + .03f) {
    if (c.air && vy < -4) {
      c.vY -= fminf(-vy, 12) * .16f;
      c.impact = fmaxf(c.impact, -vy - 5);
    }
    c.air = false;
    c.p.y += clampf(avg - c.p.y, -dt * 14, dt * 9);
    if (avg - c.p.y > .5f) c.p.y = avg - .5f;
  } else {
    c.air = y > avg + .12f;
    c.p.y = y;
  }
  c.vy = vy;
  const V3 a = V3{0, h[0] - h[2] + h[1] - h[3], 0} * .5f + f * base, b = s * (2 * D.wheelX) + V3{0, (h[0] - h[1] + h[2] - h[3]) * .5f, 0};
  V3 n = norm(cross(a, b));
  if (n.y < 0) n = n * -1.f;
  if (!c.air) c.n = norm(lerp(c.n, n, fminf(1, dt * 12)));
  // Suspension: muelle amortiguado que cabecea al frenar y balancea en curva
  if (feel && !c.air) {
    const float rise = clampf(c.p.y - y0 - slopeV * dt, -.12f, .12f), up = (c.n.x - n0.x) * f.x + (c.n.z - n0.z) * f.z, tilt = (c.n.x - n0.x) * s.x + (c.n.z - n0.z) * s.z;
    c.vY -= rise * 9, c.vPitch -= clampf(up, -.1f, .1f) * 7, c.vRoll += c.kind == CarKind::Moto ? 0 : clampf(tilt, -.1f, .1f) * 6;
  }
  const float k = 85 / T.soft, dmp = 11;
  const float tp = clampf(-ax * .0068f * T.soft, -.09f, .09f), tr = c.kind == CarKind::Moto ? 0 : clampf(ay * .0075f * T.soft, -.13f, .13f);
  c.vPitch += ((tp - c.bodyPitch) * k - c.vPitch * dmp) * dt, c.bodyPitch = clampf(c.bodyPitch + c.vPitch * dt, -.16f, .16f);
  c.vRoll += ((tr - c.bodyRoll) * k - c.vRoll * dmp) * dt, c.bodyRoll = clampf(c.bodyRoll + c.vRoll * dt, -.18f, .18f);
  c.vY += (-c.bodyY * k - c.vY * dmp) * dt, c.bodyY = clampf(c.bodyY + c.vY * dt, -.12f, .12f);
  if (soft && av > 3) c.vY += sinF(c.spin * .9f) * .012f * fminf(av, 20);
  c.lean = c.kind == CarKind::Moto ? mix(c.lean, clampf(-ay / 9.8f, -.75f, .75f), fminf(1, dt * 6)) : 0;
  for (int i = 0; i < 4; ++i) {
    const float lx = (i & 1 ? -1.f : 1.f) * D.wheelX, lz = i < 2 ? D.frontZ : D.rearZ;
    const float plane = c.p.y - (c.n.x * (s.x * lx + f.x * lz) + c.n.z * (s.z * lx + f.z * lz)) / c.n.y;
    c.wheelY[i] = mix(c.wheelY[i], c.air ? -.08f : clampf(h[i] - plane, -.10f, .10f), fminf(1, dt * 20));
  }
}

// ---- Nivel Simple ------------------------------------------------------------------------------------------------------------
// Modelo de bicicleta con limite de adherencia: el coche gira segun el volante mientras las ruedas agarran; por encima, desliza.
void Vehicles::physics(int id, float dt, float gripK) {
  Vehicle& c = v_[id];
  const CarTune& T = carTune(c.kind);
  const CarDims& D = dims(c.kind);
  const float base = D.frontZ - D.rearZ;
  V3 f = c.fwd(), s = c.side();
  // Contacto de las cuatro ruedas con el suelo
  { Sonda::Tramo ts(Tr::Suelo); feel(id, c.p.y + 1.1f); }
  const Terreno& G = terreno_[id];
  const float* const h = G.h;
  float avg = 0;
  const int found = G.hay;
  for (int i = 0; i < 4; ++i) {
    if (found >> i & 1) c.mat = G.mat[i];
    avg += h[i] * .25f;
  }
  if (!found) {  // sector aun sin cargar o fuera del mapa: se frena sobre su altura
    c.v = c.v * (1 - fminf(1, dt * 3));
    c.p = c.p + V3{c.v.x, 0, c.v.z} * dt;
    return;
  }
  const float vf = c.v.x * f.x + c.v.z * f.z, av = fabsf(vf);
  const bool soft = c.mat == GM_GRASS || c.mat == GM_SAND || c.mat == GM_FIELD || c.mat == GM_FOREST || c.mat == GM_DIRT || c.mat == GM_ROCK;
  const bool offroad = c.kind == CarKind::Suv || c.kind == CarKind::Pickup;
  const float mu = T.grip * gripK * (soft ? (offroad ? .82f : .62f) : 1);
  float ax = 0;
  if (!c.air) {
    const bool dead = c.dead() || c.fuel <= 0 || c.flooded;
    const float th = dead ? 0 : c.throttle;
    // Potencia: a baja velocidad manda el agarre, a alta la resistencia del aire.
    if (th > 0) ax += vf < -.5f ? T.brake * .8f * th : T.accel * th * clampf(1.18f - av / (T.vmax * (c.tuned ? 1.07f : 1)) * 1.1f, 0, 1) * (c.health < 40 ? .62f : c.tuned ? 1.2f : 1);
    if (th < 0) ax += vf > .5f ? T.brake * .85f * th : T.accel * .55f * th * clampf(1 - av / 9, 0, 1);
    ax = clampf(ax, -mu * 9.8f, mu * 9.8f);
    const float roll = (soft ? .9f : .18f) + (th == 0 ? .55f : 0) + vf * vf * .00045f * (T.accel / 4);
    const float stop = fminf(av / dt, roll + T.brake * c.brake * fminf(mu, 1.f) + (c.handbrake ? 4.5f * mu : 0));
    ax -= vf > 0 ? stop : -stop;
    // Pendiente: la gravedad empuja cuesta abajo, salvo parado con freno.
    const float slope = -(c.n.x * f.x + c.n.z * f.z) * 9.8f;
    if (av > .3f || (th != 0) || fabsf(slope) > 4.5f) ax -= slope;
  }
  // Direccion: menos angulo cuanto mas rapido
  const float lim = T.steer / (1 + av * av * .0052f / T.grip), ang = c.steer * lim + (c.health < 40 && av > 3 ? (c.driver & 1 ? .02f : -.02f) : 0);  // muy danado: tira hacia un lado
  float want = vf * tanf(ang) / base;
  const float maxYaw = av > 1 ? mu * 9.8f * 1.12f / av : 9;
  const float over = fabsf(want) / maxYaw;
  want = clampf(want, -maxYaw, maxYaw);
  if (c.air) want = c.yawRate;
  if (c.handbrake && av > 4) want *= 1.75f;
  const float loose = c.handbrake ? 3.2f : 9.f;
  c.yawRate += (want - c.yawRate) * fminf(1, dt * loose);
  if (av < .2f && fabsf(c.yawRate) < .3f && !c.air) c.yawRate *= 1 - fminf(1, dt * 10);
  c.yaw += c.yawRate * dt;
  if (c.yaw > PI) c.yaw -= 2 * PI;
  if (c.yaw < -PI) c.yaw += 2 * PI;
  // Agarre lateral: la velocidad sigue al coche solo hasta donde da el neumatico; el resto, derrapa
  V3 nv = c.v + f * (ax * dt);
  f = c.fwd(), s = c.side();
  float ns = nv.x * s.x + nv.z * s.z;
  if (!c.air) {
    const float lat = mu * 9.8f * (c.handbrake ? .42f : 1.2f) * dt;
    const float fix = clampf(-ns, -lat, lat);
    nv = nv + s * fix;
    ns += fix;
  }
  c.slip = c.air ? 0 : clampf((fabsf(ns) - .6f) * .25f + (over > 1 && av > 8 ? (over - 1) * .5f : 0) + (c.brake > .8f && av > 9 ? .25f : 0) + (c.handbrake && av > 3 ? .4f : 0), 0, 1);
  c.v = nv;
  if (av < .15f && c.throttle == 0 && fabsf(ns) < .15f && !c.air) c.v = {0, 0, 0};
  c.p.x += c.v.x * dt, c.p.z += c.v.z * dt;
  c.ax += (ax - c.ax) * fminf(1, dt * 16), c.ay += (c.yawRate * vf - c.ay) * fminf(1, dt * 16);
  settle(c, dt, h, avg, ax, c.yawRate * vf, soft, false);
}
// ---- Nivel Completa ----------------------------------------------------------------------------------------------------------
// Cuatro ruedas, cada una con su carga, su superficie y su propio giro. Lo que patina (deslizamiento longitudinal) y lo que se va
// de lado (angulo de deriva) comparten el mismo agarre: frenar a fondo en plena curva deja menos para girar.
void Vehicles::tyres(int id, float dt, float gripK) {
  Vehicle& c = v_[id];
  const CarTune& T = carTune(c.kind);
  const CarDims& D = dims(c.kind);
  const Chasis& X = chasis(c.kind);
  const float base = D.frontZ - D.rearZ, track = fmaxf(2 * D.wheelX, .7f);
  const V3 f = c.fwd(), s = c.side();
  { Sonda::Tramo ts(Tr::Suelo); feel(id, c.p.y + 1.1f); }
  const Terreno& G = terreno_[id];
  const float avg = (G.h[0] + G.h[1] + G.h[2] + G.h[3]) * .25f;
  if (!G.hay) {  // sector aun sin cargar o fuera del mapa: se frena sobre su altura
    c.v = c.v * (1 - fminf(1, dt * 3));
    c.p = c.p + V3{c.v.x, 0, c.v.z} * dt;
    return;
  }
  const bool offroad = c.kind == CarKind::Suv || c.kind == CarKind::Pickup;
  const float vf = c.v.x * f.x + c.v.z * f.z, av = fabsf(vf);
  const float zc = D.rearZ + base * X.delante;     // centro de gravedad, sobre el eje del coche
  float w = c.yawRate, vl = c.v.x * s.x + c.v.z * s.z + w * zc;   // velocidad lateral en el centro de gravedad
  float ax = 0, ay = 0, turn = 0, worst = 0, softest = 0;
  const float mu0 = T.grip * gripK * 1.14f;
  const float lim0 = T.steer / (1 + av * av * .0052f / T.grip);
  // Con teclado el volante es todo o nada: a velocidad solo se deja girar hasta donde la goma da el maximo, salvo para contravolantear
  const float need = base * mu0 * kG / fmaxf(av * av, 1) + .15f, lim = c.steer * w < 0 ? lim0 : fminf(lim0, need);
  const float ang = c.steer * lim + (c.health < 40 && av > 3 ? (c.driver & 1 ? .02f : -.02f) : 0);  // muy danado: tira hacia un lado
  if (!c.air) {
    const bool dead = c.dead() || c.fuel <= 0 || c.flooded;
    const float th = dead ? 0 : c.throttle;
    float push = 0, stop = T.brake * c.brake;
    if (th > 0) { if (vf < -.5f) stop += T.brake * .8f * th; else push = T.accel * th * clampf(1.18f - av / (T.vmax * (c.tuned ? 1.07f : 1)) * 1.1f, 0, 1) * (c.health < 40 ? .62f : c.tuned ? 1.2f : 1); }
    if (th < 0) { if (vf > .5f) stop -= T.brake * .85f * th; else push = T.accel * .55f * th * clampf(1 - av / 9, 0, 1); }
    stop = fminf(stop, T.brake * 1.3f);
    const SinCos q = sinCos(ang);
    // Por debajo de unos 15 km/h la goma rueda sin deslizar: manda la geometria de la direccion, y de lado casi no arrastra
    const float slow = 1 - smooth(1.2f, 4.5f, av), hold = 1 - .92f * slow;
    constexpr float kRueda = .035f;                // masa que parece tener cada rueda al hacerla girar, respecto a la del coche
    for (int i = 0; i < 4; ++i) {
      Rueda& r = c.rueda[i];
      const bool front = i < 2;
      const float lx = (i & 1 ? -.5f : .5f) * track, lz = (front ? D.frontZ : D.rearZ) - zc;
      const float rest = kG * (front ? X.delante : 1 - X.delante) * .5f;
      // Reparto de peso: al frenar va delante, al acelerar detras, y en curva a las ruedas de fuera
      const float N = clampf(rest + (front ? -.5f : .5f) * c.ax * X.alto / base + (i & 1 ? .25f : -.25f) * c.ay * X.alto * 2 / track, 0, rest * 2);
      r.peso = N;
      const Suelo g = sueloDe(G.mat[i], offroad);
      const float mu = mu0 * g.agarre * (1.10f - .10f * N / rest);        // muy cargada, una goma agarra algo menos por kilo
      const float ul = vf - w * lx, us = vl + w * lz;
      const float vx = front ? ul * q.c + us * q.s : ul, vy = front ? us * q.c - ul * q.s : us;
      const float per = 1 / fmaxf(fabsf(vx), 2.5f), kx = 1 / (.105f * g.blando);
      const float ky = 1 / ((front ? .135f : .118f) * g.blando);          // detras agarra un poco antes: el coche avisa y no se cruza solo
      const float sx = (r.v - vx) * per * kx, sy = vy * per * ky, R = sqrtf(sx * sx + sy * sy);
      const float F = mu * N * goma.q(R);                                 // fuerza por unidad de deslizamiento
      float drive = push * (front ? X.traccion : 1 - X.traccion) * .5f, brake = stop * (front ? .31f : .19f);
      if (R > 1.1f && drive * sx > 0 && !c.handbrake) drive *= X.controla ? .25f : .6f;      // control de traccion; sin el, el pie del conductor
      if (fabsf(sx) > 1.15f && sx * vx < 0 && av > 2.5f) brake *= .25f;                      // antibloqueo
      if (c.handbrake && !front) brake += 5;
      // Giro de la rueda, implicito: es muy ligera y con pasos de 1/60 s un calculo directo se dispararia
      const float k = F * per * kx, want = r.v + dt * (drive * (1 + 4 * kRueda) - F * sx) / (kRueda + dt * k), b = dt * brake / (kRueda + dt * k);
      const float v1 = want > b ? want - b : want < -b ? want + b : 0;
      float Fx = F * sx + k * (v1 - r.v), Fy = -F * sy * hold;
      Fx = clampf(Fx, -mu * N, mu * N);
      const float most = fabsf(vy) * .3f / dt;     // nunca mas de lo que hace falta para dejar de resbalar en este paso
      Fy = clampf(Fy, -most, most);
      r.v = v1, r.largo = sx, r.lado = sy;
      r.giro = fmodf(r.giro + v1 * dt / D.wheelR, 2 * PI);
      const float X1 = front ? Fx * q.c - Fy * q.s : Fx, Y1 = front ? Fx * q.s + Fy * q.c : Fy;
      ax += X1, ay += Y1, turn += Y1 * lz - X1 * lx;
      if (N > .3f * rest) worst = fmaxf(worst, R);
      softest = fmaxf(softest, g.blando);
    }
    // Rodadura, aire y pendiente
    const float roll = fminf(av / dt, (softest > 1.3f ? .9f : .18f) + (th == 0 ? .55f : 0) + vf * vf * .00045f * (T.accel / 4));
    ax -= vf > 0 ? roll : -roll;
    const float down = (c.n.x * f.x + c.n.z * f.z) * kG;
    if (av > .3f || th != 0 || fabsf(down) > 4.5f) ax += down;
    if (av > 1) ay += (c.n.x * s.x + c.n.z * s.z) * kG;
    w += turn / ((D.length * D.length + D.width * D.width) * .078f) * dt;
    const float geo = vf * tanf(ang) / base, top = mu0 * kG * 1.05f / fmaxf(av, 1);
    w += (geo - w) * slow * fminf(1, dt * 11);
    // Ayuda a la direccion: frena el giro que no se ha pedido. Con el freno de mano, el coche es de quien lo conduce
    if (!c.handbrake) {
      const float err = clampf(geo, -top, top) - w, drift = fmaxf(fabsf(c.rueda[2].lado), fabsf(c.rueda[3].lado));
      w += err * fminf(1, dt * X.vuelve * (drift > 1.15f ? 6.f : 2.2f));
    }
    vl += ay * dt;
    const float rear = vl + w * (D.rearZ - zc);      // el eje de atras, que no gira, es el que no resbala
    vl += clampf(-rear, -mu0 * kG * dt, mu0 * kG * dt) * slow * (c.handbrake ? .3f : 1);
  }
  w = clampf(w, -4, 4);
  const float moved = vf + ax * dt;
  if (av < .3f && !c.air && c.throttle == 0) w *= 1 - fminf(1, dt * 10);
  // Lo que se nota de lado es el cambio de velocidad y el giro del propio coche
  const float k = fminf(1, dt * 16);
  c.ax += (ax - c.ax) * k, c.ay += (ay - c.ay) * k;
  V3 v = f * moved + s * vl;                       // en el centro de gravedad; ahora, otra vez en el centro del coche
  c.yawRate = w, c.yaw = remainderf(c.yaw + w * dt, 2 * PI);
  const V3 s1 = c.side();
  v = v - s1 * (w * zc);
  c.slip = c.air ? 0 : clampf((worst - 1.05f) * .42f, 0, 1) * smooth(1.5f, 6, fmaxf(av, fmaxf(fabsf(c.rueda[2].v), fabsf(vl))));
  c.v = {v.x, 0, v.z};
  if (av < .15f && c.throttle == 0 && fabsf(vl) < .15f && !c.air) {
    c.v = {0, 0, 0};
    for (Rueda& r : c.rueda) r.v = 0;
  }
  c.p.x += c.v.x * dt, c.p.z += c.v.z * dt;
  for (int i = 0; i < 4; ++i) if (G.hay >> i & 1) c.mat = G.mat[i];
  if (sePierde(c, G) && despegar(c)) return;       // un eje en el aire o de lado contra un bordillo: desde aqui, solido
  settle(c, dt, G.h, avg, c.ax, c.ay, softest > 1.3f, true);
}

void Vehicles::walls(int i, float dt) {
  Vehicle& c = v_[i];
  const CarDims& D = dims(c.kind);
  const float r = D.width * .5f, reach = D.length * .5f - r;
  const int n = D.length > 7 ? 5 : 3;
  Collision::Cerca& near = terreno_[i].cerca;
  const float all = reach + r + .1f;
  ++cuenta.paredes;
  if (!sinCache) {
    if (!near.vale(c.p, all)) c_->look(near, c.p, all);
    if (near.libre) { ++cuenta.libres; return; }
  }
  const bool use = !sinCache && near.epoca;
  for (int k = 0; k < n; ++k) {
    const float o = n == 1 ? 0 : reach * (1 - 2.f * k / (n - 1));
    V3 q = c.p + c.fwd() * o;
    V3 nn;
    const V3 before = q;
    if (!(use ? c_->push(q, r * .96f, D.height, &nn, near) : c_->push(q, r * .96f, D.height, &nn))) continue;
    c.p.x += q.x - before.x, c.p.z += q.z - before.z;
    const float vn = c.v.x * nn.x + c.v.z * nn.z;
    if (vn < 0) {
      if (-vn > 1.2f && nhits < 8) hits[nhits++] = {i, -1, q, -vn};
      c.impact = fmaxf(c.impact, -vn);
      c.v = c.v - nn * (vn * 1.18f);  // rebote corto
      c.v = c.v * (1 - fminf(.5f, dt * 2.5f));
      // El choque en una esquina hace girar el coche
      const V3 f = c.fwd();
      c.yawRate += (f.z * nn.x - f.x * nn.z) * o * -vn * .09f / fmaxf(D.length * .25f, 1);
      c.yawRate = clampf(c.yawRate, -3, 3);
      if (-vn > 1) shove(c, {q.x, c.p.y + .55f, q.z}, nn * (-vn * 1.18f)), c.calor = fmaxf(c.calor, 1.5f);
      const V3 at{q.x - nn.x * r, c.p.y + defensa(c, nn * -1.f), q.z - nn.z * r};
      if (-vn > 1.5f) impactos.add({Golpe::Muro, Materia::Hormigon, (uint8_t)c.kind.k, (int16_t)i, -1, at, nn, -vn * 1.18f, suceso(c)});
      if (-vn > 2.5f) golpear(c, at, -vn), destrozos.choque(at, nn, -vn);
      if (-vn > 6) {                               // fuerte: ademas cabecea y se levanta como un solido
        levanta(c, at, nn * (-vn * 1.18f), 0);
        if (c.libre) return murosSuelto(i, dt);
      }
    }
  }
}
bool obbHit(V3 pa, float ya, float la, float wa, V3 pb, float yb, float lb, float wb, V3& n, float& depth, V3& at) {
  const V3 ax[4] = {{sinF(ya), 0, cosF(ya)}, {cosF(ya), 0, -sinF(ya)}, {sinF(yb), 0, cosF(yb)}, {cosF(yb), 0, -sinF(yb)}};
  const float dx = pa.x - pb.x, dz = pa.z - pb.z;
  depth = 1e9f;
  for (int i = 0; i < 4; ++i) {
    auto ext = [&](const V3& f, const V3& s, float l, float w) { return fabsf(f.x * ax[i].x + f.z * ax[i].z) * l * .5f + fabsf(s.x * ax[i].x + s.z * ax[i].z) * w * .5f; };
    const float d = dx * ax[i].x + dz * ax[i].z, o = ext(ax[0], ax[1], la, wa) + ext(ax[2], ax[3], lb, wb) - fabsf(d);
    if (o <= 0) return false;
    if (o < depth) depth = o, n = ax[i] * (d < 0 ? -1.f : 1.f);
  }
  // Punto de contacto: el de cada caja que mas penetra en la otra, promediado
  auto support = [](V3 p, const V3& f, const V3& s, float l, float w, V3 d) {
    return p + f * ((f.x * d.x + f.z * d.z) > .05f ? l * .5f : (f.x * d.x + f.z * d.z) < -.05f ? -l * .5f : 0) + s * ((s.x * d.x + s.z * d.z) > .05f ? w * .5f : (s.x * d.x + s.z * d.z) < -.05f ? -w * .5f : 0);
  };
  at = (support(pa, ax[0], ax[1], la, wa, n * -1.f) + support(pb, ax[2], ax[3], lb, wb, n)) * .5f;
  return true;
}
void Vehicles::shove(Vehicle& c, V3 at, V3 dv) {
  // Un golpe por encima del centro de gravedad vuelca la carroceria hacia el lado contrario; por debajo, al reves
  const float arm = clampf(at.y - (c.p.y + chasis(c.kind).alto), -.7f, .9f), len2 = dims(c.kind).length;
  const V3 f = c.fwd(), s = c.side();
  c.vPitch = clampf(c.vPitch + (dv.x * f.x + dv.z * f.z) * arm * 1.6f / len2, -1.6f, 1.6f);
  if (c.kind != CarKind::Moto) c.vRoll = clampf(c.vRoll - (dv.x * s.x + dv.z * s.z) * arm * .55f, -2.2f, 2.2f);
  c.vY = clampf(c.vY + len(dv) * .03f, -1, 1);
}
// Contacto en tres dimensiones. En planta, las dos cajas y hasta cuatro puntos: las esquinas de cada una que entran en la otra. En
// alto, la franja que comparten las dos carrocerias, que decide a que altura se golpean; si no comparten ninguna, no se tocan.
bool Vehicles::collide(int i, int j) {
  Vehicle &a = v_[i], &b = v_[j];
  if (a.libre || b.libre) return solidos(i, j);
  const CarDims &da = dims(a.kind), &db = dims(b.kind);
  const float dx = a.p.x - b.p.x, dz = a.p.z - b.p.z, R = (da.length + db.length) * .5f + .5f;
  if (dx * dx + dz * dz > R * R) return false;
  float lo, hi;
  if (!heights(a, b, lo, hi)) return false;
  V3 n, at;
  float dep;
  if (!obbHit(a.p, a.yaw, da.length, da.width, b.p, b.yaw, db.length, db.width, n, dep, at)) return false;
  V3 pt[4];
  int np = 0;
  for (int k = 0; k < 2; ++k) {
    const Vehicle &p = k ? b : a, &q = k ? a : b;
    const CarDims &dp = k ? db : da, &dq = k ? da : db;
    const V3 f = p.fwd(), s = p.side(), g = q.fwd(), t = q.side();
    for (int e = 0; e < 4 && np < 4; ++e) {
      const V3 o = p.p + f * ((e & 1 ? .5f : -.5f) * dp.length) + s * ((e & 2 ? .5f : -.5f) * dp.width), r = o - q.p;
      if (fabsf(r.x * g.x + r.z * g.z) <= dq.length * .5f + .02f && fabsf(r.x * t.x + r.z * t.z) <= dq.width * .5f + .02f) pt[np++] = o;
    }
  }
  if (!np) pt[np++] = at;                          // cruzados en aspa: ninguna esquina dentro
  // En una cola se toca el parachoques de delante a paso de persona. Antes bastaba eso para sacar al otro de su carril, y mientras volvia
  // se paraba la calle entera. Ahora quien empuja se queda donde esta; si insiste un par de segundos, el otro cede y se deja mover
  if (const bool ra = a.mode == CarMode::Rail, rb = b.mode == CarMode::Rail; suave && ra != rb && (ra ? b : a).mode != CarMode::Parked) {
    Vehicle &r = ra ? a : b, &o = ra ? b : a;
    const V3 m = ra ? n * -1.f : n;              // de `r` hacia `o`
    const float vn = (o.v.x - r.v.x) * m.x + (o.v.z - r.v.z) * m.z;
    if (r.driver && !r.police && !r.mission && vn > -2.4f && r.empuje < 2) {
      o.p = o.p + m * dep;
      if (vn < 0) o.v.x -= m.x * vn, o.v.z -= m.z * vn;
      r.empuje += 1 / 30.f;
      return true;
    }
  }
  const float ma = carTune(a.kind).mass, mb = carTune(b.kind).mass, ia = 1 / ma, ib = 1 / mb, sum = ia + ib, hc = (lo + hi) * .5f;
  auto wake = [](Vehicle& c) {
    if (c.mode == CarMode::Rail || c.mode == CarMode::Parked) c.mode = CarMode::Loose, c.still = 0;
    if (c.nivel == Nivel::Dormida) c.nivel = Nivel::Simple, c.cambio = 9, c.still = 0;
  };
  a.p = a.p + n * (dep * ia / sum), b.p = b.p - n * (dep * ib / sum);
  wake(a), wake(b);
  // Giro alrededor del centro de gravedad de cada uno
  const V3 ga = a.p + a.fwd() * (da.rearZ + (da.frontZ - da.rearZ) * chasis(a.kind).delante), gb = b.p + b.fwd() * (db.rearZ + (db.frontZ - db.rearZ) * chasis(b.kind).delante);
  const float Ia = 12 * ia / (da.length * da.length + da.width * da.width), Ib = 12 * ib / (db.length * db.length + db.width * db.width);
  const V3 va0 = a.v, vb0 = b.v;
  V3 va = a.v + V3{a.yawRate * (ga.z - a.p.z), 0, -a.yawRate * (ga.x - a.p.x)}, vb = b.v + V3{b.yawRate * (gb.z - b.p.z), 0, -b.yawRate * (gb.x - b.p.x)};
  float wa = a.yawRate, wb = b.yawRate, J[4] = {}, S[4] = {}, first[4], total = 0, hard = 0;
  const V3 t{n.z, 0, -n.x};
  float rub = .05f;                                // apoyados sin mas, resbalan: dos coches pegados se pueden separar girando
  for (int pass = 0; pass < 3; ++pass)
    for (int k = 0; k < np; ++k) {
      const float ax = pt[k].x - ga.x, az = pt[k].z - ga.z, bx = pt[k].x - gb.x, bz = pt[k].z - gb.z;
      const float rx = va.x + wa * az - vb.x - wb * bz, rz = va.z - wa * ax - vb.z + wb * bx, vn = rx * n.x + rz * n.z, vt = rx * t.x + rz * t.z;
      if (!pass) first[k] = vn, hard = fmaxf(hard, -vn), rub = mix(.05f, .32f, smooth(1, 5, hard));
      const float ca = az * n.x - ax * n.z, cb = bz * n.x - bx * n.z, ta = az * t.x - ax * t.z, tb = bz * t.x - bx * t.z;
      // Cuanto mas fuerte, menos rebota: la chapa se queda con la energia
      const float e = first[k] < 0 ? mix(.22f, .07f, clampf(-first[k] / 16, 0, 1)) : 0;
      const float was = J[k], more = -(vn + e * fminf(first[k], 0)) / (sum + ca * ca * Ia + cb * cb * Ib);
      J[k] = fmaxf(0, was + more);
      const float dj = J[k] - was;
      const float slide = S[k], most = J[k] * rub;    // y de lado, roza
      S[k] = clampf(slide - vt / (sum + ta * ta * Ia + tb * tb * Ib), -most, most);
      const float ds = S[k] - slide;
      va = va + (n * dj + t * ds) * ia, vb = vb - (n * dj + t * ds) * ib;
      wa += (ca * dj + ta * ds) * Ia, wb -= (cb * dj + tb * ds) * Ib;
    }
  V3 mid;
  for (int k = 0; k < np; ++k) total += J[k], mid = mid + pt[k] * (J[k] + 1e-3f);
  if (total <= 0) return true;
  mid = mid * (1 / (total + 1e-3f * (float)np)), mid.y = hc;
  a.yawRate = clampf(wa, -4, 4), b.yawRate = clampf(wb, -4, 4);
  a.v = va - V3{a.yawRate * (ga.z - a.p.z), 0, -a.yawRate * (ga.x - a.p.x)}, b.v = vb - V3{b.yawRate * (gb.z - b.p.z), 0, -b.yawRate * (gb.x - b.p.x)};
  a.v.y = va0.y, b.v.y = vb0.y;
  a.impact = fmaxf(a.impact, total * ia), b.impact = fmaxf(b.impact, total * ib);
  if (hard > .6f) shove(a, mid, n * (total * ia)), shove(b, mid, n * (-total * ib));
  if (hard > 1) {
    golpear(a, mid, total * ia), golpear(b, mid, total * ib);
    destrozos.choque(mid, n, hard);
    a.calor = fmaxf(a.calor, 2.5f), b.calor = fmaxf(b.calor, 2.5f), a.still = b.still = 0;
    if (nhits < 8) hits[nhits++] = {i, j, {mid.x, fminf(a.p.y, b.p.y), mid.z}, hard};
    impactos.add({Golpe::Coche, Materia::Metal, (uint8_t)(ma > mb ? a.kind.k : b.kind.k), (int16_t)i, (int16_t)j, mid, n, total * fmaxf(ia, ib), suceso(a)});
    b.suceso = a.suceso, b.sucesoT = a.sucesoT;
    if (hard > 5) {                                // y fuera del plano: el que lleva la defensa mas alta se sube al otro
      const V3 fa = a.fwd(), fb = b.fwd();         // de lado manda la altura del que embiste, y el punto es el mismo para los dos
      const float ha = a.p.y + defensa(a, n * -1.f), hb = b.p.y + defensa(b, n), wa = fabsf(dot(fa, n)) + .05f, wb = fabsf(dot(fb, n)) + .05f;
      const float sube = clampf((ha - hb) * .9f, -.15f, .15f) * fminf(wa, wb);
      const V3 p{mid.x, (ha * wa + hb * wb) / (wa + wb), mid.z};
      levanta(a, p, a.v - va0, fmaxf(0, sube) * total * ia), levanta(b, p, b.v - vb0, fmaxf(0, -sube) * total * ib);
    }
    if (hard > 2.5f) {                             // y los que esten al lado, por si les llega
      auto warn = [&](int k) { Vehicle& c = v_[k]; if (c.mode == CarMode::Loose && (c.p.x - mid.x) * (c.p.x - mid.x) + (c.p.z - mid.z) * (c.p.z - mid.z) < 64) c.calor = fmaxf(c.calor, .7f); };
      if (bruta) for (int k = 0; k < kMax; ++k) warn(k); else rejilla_.cerca(mid.x, mid.z, 8, warn);
    }
  }
  return true;
}
void Vehicles::golpear(Vehicle& c, V3 at, float dv, bool rasca) {
  marcar(c, at, dv, rasca);
  const float m0 = c.chapa[Z_MORRO], r0 = c.chapa[Z_COLA], i0 = c.chapa[Z_IZQ], d0 = c.chapa[Z_DER];
  hundir(c, at, dv);
  if (c.kind == CarKind::Moto) return;
  const Recolor* paint = ownPaint(c.kind) ? &paintRc_[(int)c.kind][c.paint & 15] : nullptr;
  auto lose = [&](int bit, int what) { if (!(c.roto & bit)) c.roto |= (uint16_t)bit, destrozos.soltar(c, what, paint); };
  if (m0 < .5f && c.chapa[Z_MORRO] >= .5f) lose(R_DELANTE, 4);
  if (r0 < .5f && c.chapa[Z_COLA] >= .5f) lose(R_DETRAS, 5);
  const float peor = fmaxf(c.chapa[Z_MORRO], fmaxf(c.chapa[Z_IZQ], c.chapa[Z_DER]));
  if (peor >= .42f && c.cristales < 1) c.cristales = 1;      // se raja; si va a mas, salta
  if (fmaxf(m0, fmaxf(i0, d0)) < .7f && peor >= .7f) rompeCristal(c, at, 2);
  if (dv > 4) for (int q = 0; q < 2; ++q) if (const float was = q ? d0 : i0, now = c.chapa[q ? Z_DER : Z_IZQ]; was < .3f && now >= .3f) lose(R_ESPEJO << q, 7 + q);
  // La puerta que ha recibido el golpe. La del conductor del jugador se queda: por ella tiene que salir
  const DoorCard& D = catalogue.doors(c.kind);
  if (c.kind == CarKind::Bus || !D.front()) return;
  for (int q = 0; q < 2; ++q) {
    if ((q ? d0 : i0) >= .62f || c.chapa[q ? Z_DER : Z_IZQ] < .62f) continue;
    const float z = dot(at - c.p, c.fwd());
    const int k = q + (D.rear() && z < (float)D.zb * .001f ? 2 : 0);
    if (!(c.mode == CarMode::Player && k == 0) && c.door[k] <= 0) lose(R_PUERTA << k, k);
  }
}
void Vehicles::consecuencias(float dt, V3 eye) {
  Sonda::Tramo t(Tr::Efectos);
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    if (c.health > c.saludVista + 4 && c.health > 95) for (float& q : c.chapa) q = 0, c.roto = 0, c.luces = c.cristales = c.nmarca = 0, c.marca[0] = c.marca[1] = c.marca[2] = c.marca[3] = Marca{};   // recien reparado
    if (c.health <= 0 && c.saludVista > 0 && c.kind != CarKind::Moto) c.arde = 14, destrozos.explosion(c.p + V3{0, dims(c.kind).height * .6f, 0});
    c.saludVista = c.health;
    if (c.health < 40 || c.slip > .45f || c.nivel == Nivel::Completa) destrozos.humear(c, eye, dt);
  }
  destrozos.update(dt, eye, *c_);
}
// Franja de altura que comparten las dos carrocerias; en cuesta, la parte alta de un vehiculo largo sube y la baja baja
bool Vehicles::heights(const Vehicle& a, const Vehicle& b, float& lo, float& hi) const {
  const CarDims &da = dims(a.kind), &db = dims(b.kind);
  const float dx = b.p.x - a.p.x, dz = b.p.z - a.p.z;
  auto at = [](const Vehicle& c, float x, float z) { return c.p.y - (c.n.x * x + c.n.z * z) / fmaxf(c.n.y, .5f); };   // su suelo, a medio camino del otro
  const float ya = at(a, dx * .5f, dz * .5f), yb = at(b, -dx * .5f, -dz * .5f);
  lo = fmaxf(ya + .18f, yb + .18f), hi = fminf(ya + da.height, yb + db.height);
  return hi > lo;
}
bool Vehicles::touching(int i, int j) const {
  const Vehicle &a = v_[i], &b = v_[j];
  const CarDims &da = dims(a.kind), &db = dims(b.kind);
  const float dx = a.p.x - b.p.x, dz = a.p.z - b.p.z, R = (da.length + db.length) * .5f + .5f;
  if (a.libre || b.libre) {
    Caja A[2], B[2];
    V3 m, q[8];
    float e;
    const int na = cajas(a, A), nb = cajas(b, B);
    for (int x = 0; x < na; ++x) for (int y = 0; y < nb; ++y) if (cajaCaja(A[x], B[y], {}, m, e, q)) return true;
    return false;
  }
  float lo, hi;
  if (dx * dx + dz * dz > R * R || !heights(a, b, lo, hi)) return false;
  V3 n, at;
  float dep;
  return obbHit(a.p, a.yaw, da.length, da.width, b.p, b.yaw, db.length, db.width, n, dep, at);
}
// ---- Niveles y pasos ---------------------------------------------------------------------------------------------------------
void Vehicles::levels(float dt, V3 focus) {
  struct { float key; int i; } list[kMax];
  int n = 0;
  auto set = [](Vehicle& c, Nivel k) {
    if (c.nivel == k) return;
    // Al pasar a cuatro ruedas, giran ya a la velocidad del coche: no hay tiron
    if (k == Nivel::Completa) { const float v = c.speed(); for (Rueda& r : c.rueda) r = Rueda{v, c.spin, 0, 0, 0}; }
    c.nivel = k, c.cambio = 0;
  };
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    c.calor = fmaxf(0, c.calor - dt), c.cambio += dt;
    if (c.mode != CarMode::Loose && c.mode != CarMode::Player) { c.atras = {}, c.yawAtras = 0, c.debe = 0, c.nivel = Nivel::Simple; continue; }   // si se suelta, empieza de nuevo
    const float dx = c.p.x - focus.x, dz = c.p.z - focus.z, d2 = dx * dx + dz * dz, v2 = c.v.x * c.v.x + c.v.z * c.v.z;
    if (c.mode == CarMode::Player) { set(c, Nivel::Completa); continue; }
    if (c.libre) { set(c, c.quieta > 1.2f && c.calor <= 0 && c.ayuda <= 0 && !despierto ? Nivel::Dormida : Nivel::Completa); continue; }   // suelto: entero hasta que se queda quieto
    if (d2 > kLejos * kLejos) { set(c, Nivel::Lejana); continue; }
    const Terreno& g = terreno_[i];
    const bool same = fabsf(c.p.x - g.at.x) + fabsf(c.p.z - g.at.z) < .02f && g.epoca == vi::mundo->epoca;
    if (c.still > 1.2f && c.throttle == 0 && c.calor <= 0 && v2 < .0025f && !c.air && same && fabsf(c.vPitch) + fabsf(c.vRoll) + fabsf(c.vY) < .02f && !despierto) { set(c, Nivel::Dormida); continue; }
    if (c.nivel == Nivel::Dormida || c.nivel == Nivel::Lejana) set(c, Nivel::Simple), c.cambio = 9;
    // Histeresis: se entra a menos de 44 m y no se sale hasta 58, y nadie cambia dos veces en medio segundo
    const bool now = c.nivel == Nivel::Completa;
    const float d = sqrtf(d2);
    if (c.calor > 0 || d < (now ? 58 : 44) || (now && c.cambio < .5f)) list[n++] = {d - (c.calor > 0 ? 300 : 0) - (now ? 12 : 0) - (now && c.cambio < .5f ? 600 : 0), i};
    else set(c, Nivel::Simple);
  }
  std::sort(list, list + n, [](const auto& a, const auto& b) { return a.key < b.key; });
  const int most = std::min(full, techo);
  for (int k = 0; k < n; ++k) set(v_[list[k].i], k < most ? Nivel::Completa : Nivel::Simple);
}
void Vehicles::govern(bool late, float us) {
  // Solo se recorta si la imagen ha llegado tarde y los vehiculos pesan en ella; se recupera despacio
  if (late && us > 2000) { calma_ = 0, techo = std::max(2, std::min(techo, full) - 1); return; }
  if (techo < full && ++calma_ > 60) ++techo, calma_ = 0;
  if (techo >= full) techo = 99;
}
void Vehicles::tick(float h, float grip) {
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if ((c.mode != CarMode::Loose && c.mode != CarMode::Player) || c.nivel >= Nivel::Lejana) continue;
    const bool whole = c.nivel == Nivel::Completa;
    const float H = (whole && fine > 1) || c.libre ? h : 2 * h;
    c.debe += h;
    if (c.debe < h * .02f) continue;               // va adelantado
    c.debe -= H;
    c.antes = c.p, c.yawAntes = c.yaw;
    { Sonda::Tramo t(Tr::Dinamica); c.libre ? volar(i, H, grip) : whole ? tyres(i, H, grip) : physics(i, H, grip); }
    { Sonda::Tramo t(Tr::Paredes); c.libre ? murosSuelto(i, H) : walls(i, H); }
    if (!c.libre) c.spin = fmodf(c.spin + c.speed() * H / dims(c.kind).wheelR, 2 * PI);
  }
  { Sonda::Tramo tc(Tr::Contactos); contacts(); }
  sacudidas(h);
}
void Vehicles::step(float dt, V3 focus, float grip) {
  const uint32_t t0 = Sonda::ciclos();
  nhits = ncue = 0, impactos.n = 0;
  fleet.look(focus);
  for (int i = 0; i < kMax; ++i) {  // una puerta que nadie sujeta se cierra sola, y antes si el coche arranca
    Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    uint8_t open = 0;
    for (int k = 0; k < 4; ++k) {
      if (!(c.held >> k & 1) && c.door[k] > 0) c.door[k] = fmaxf(0, c.door[k] - dt * (.55f + 2.4f * (1 - c.door[k])) * (fabsf(c.speed()) > 2 ? 1.7f : 1));  // arranca despacio y acaba de golpe
      open |= (uint8_t)((c.door[k] > .02f) << k);
    }
    if (open != c.ajar && ncue < 6) cue[ncue++] = {c.p, (open & c.ajar) == open};
    c.ajar = open, c.held = 0;
  }
  // Un aparcado del parque despierta cuando algo en movimiento lo toca.
  for (int i = 0; i < kMax; ++i) {
    const Vehicle& c = v_[i];
    if ((c.mode != CarMode::Player && c.mode != CarMode::Loose) || c.v.x * c.v.x + c.v.z * c.v.z < .04f) continue;
    const CarDims& d = dims(c.kind);
    for (int k = 0; k < fleet.nnear; ++k) {
      const int id = fleet.near[k];
      const Fleet::Car& P = fleet.car[id];
      const float ex = P.x - c.p.x, ez = P.z - c.p.z;
      if (ex * ex + ez * ez > 110 || fabsf(P.y - c.p.y) > 3 || P.st == Fleet::St::Active) continue;
      const CarDims& e = dims(fleet.kind(id));
      V3 n, at;
      float dep;
      if (obbHit(c.p, c.yaw, d.length + .3f, d.width + .2f, {P.x, P.y, P.z}, P.yaw, e.length, e.width, n, dep, at)) bring(id, {P.x, P.y, P.z}, P.yaw, CarMode::Parked);
    }
  }
  levels(dt, focus);
  // Paso fijo: el mismo coche se conduce igual a 30 imagenes por segundo que a 20. Si una imagen dura mas de cuatro pasos y medio, se
  // estira el paso en vez de dar pasos sin limite; si sobra tiempo (camara lenta), se dibuja entre los dos ultimos.
  debe_ += dt;
  float h = kPaso;
  int n = 0;
  if (debe_ > kPaso * 4.5f) h = debe_ * .25f, n = 4, debe_ = 0;
  else while (debe_ > kPaso * .02f) debe_ -= kPaso, ++n;
  for (int k = 0; k < n; ++k) tick(h, grip);
  sonda.nCompleta = sonda.nSimple = sonda.nDormidos = 0;
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if (c.mode != CarMode::Loose && c.mode != CarMode::Player) { sonda.nDormidos += c.mode == CarMode::Parked; continue; }
    if (c.nivel == Nivel::Lejana) continue;
    ++(c.nivel == Nivel::Completa ? sonda.nCompleta : c.nivel == Nivel::Simple ? sonda.nSimple : sonda.nDormidos);
    c.still = c.v.x * c.v.x + c.v.z * c.v.z < .05f ? c.still + dt : 0;
    c.adelanto = 0;
    if (c.nivel == Nivel::Dormida) { c.atras = {}, c.yawAtras = 0, c.debe = 0; continue; }
    if (c_->water(c.p.x, c.p.z, c.p.y)) c.flooded = true;
    // Si va por delante de la imagen, se dibuja donde estaba hace ese rato
    const float ahead = -(c.debe + debe_), H = (c.nivel == Nivel::Completa && fine > 1) || c.libre ? h : 2 * h;
    const V3 back = c.antes - c.p;
    if (ahead < 1e-4f || dot(back, back) > 9) { c.atras = {}, c.yawAtras = 0; continue; }
    const float k = clampf(ahead / H, 0, 1);
    c.atras = back * k, c.yawAtras = c.libre ? 0 : remainderf(c.yawAntes - c.yaw, 2 * PI) * k, c.adelanto = c.libre ? k * H : 0;
  }
  consecuencias(dt, focus);
  ciclos = Sonda::ciclos() - t0;
}
int Vehicles::pairs(uint16_t* out, int max) {
  rejilla_.clear();
  constexpr float kAire = .6f;                    // al separar a dos, el empujon puede acercar a un tercero en el mismo paso
  for (int i = 0; i < kMax; ++i) if (v_[i].mode != CarMode::None) rejilla_.put(i, v_[i].p.x, v_[i].p.z, dims(v_[i].kind).length * .5f + .25f);
  int n = 0;
  for (int i = 0; i < kMax && n >= 0; ++i) {
    const Vehicle& a = v_[i];
    if (a.mode != CarMode::Loose && a.mode != CarMode::Player) continue;
    const float half = dims(a.kind).length * .5f + .25f;
    rejilla_.cerca(a.p.x, a.p.z, half + kAire, [&](int j) {
      if (j == i || n < 0) return;
      const Vehicle& b = v_[j];
      if (!matters(a, b) || (j < i && (b.mode == CarMode::Loose || b.mode == CarMode::Player))) return;   // esa pareja ya la ha puesto el otro
      const float dx = a.p.x - b.p.x, dz = a.p.z - b.p.z, R = half + dims(b.kind).length * .5f + .25f + kAire;
      if (dx * dx + dz * dz > R * R) return;
      if (n == max) { n = -1; return; }
      const uint16_t q = (uint16_t)(i < j ? i << 8 | j : j << 8 | i);
      int k = n++;                                // en orden: el resultado es el mismo que comparando todos con todos
      while (k > 0 && out[k - 1] > q) out[k] = out[k - 1], --k;
      out[k] = q;
    });
  }
  return n;
}
void Vehicles::contacts() {
  uint16_t par[200];
  const int n = bruta ? -1 : pairs(par, 200);
  if (n >= 0) {
    cuenta.pares += (uint32_t)n;
    if (comprobar)
      for (int i = 0; i < kMax; ++i)
        for (int j = i + 1; j < kMax; ++j) {
          if (!matters(v_[i], v_[j]) || !touching(i, j)) continue;
          ++cuenta.contactos;
          bool seen = false;
          for (int k = 0; k < n; ++k) seen |= par[k] == (i << 8 | j);
          cuenta.perdidos += !seen;
        }
    for (int k = 0; k < n; ++k) {
      const int i = par[k] >> 8, j = par[k] & 255;
      // Al separarlos, alguno se ha ido mas lejos de lo previsto (un monton de coches): los que faltan, uno a uno
      const bool qi = quiet(v_[i]), qj = quiet(v_[j]);
      if (!collide(i, j)) continue;
      // o un aparcado (o uno dormido) ha despertado, y ahora cuenta tambien con los demas quietos
      if (quiet(v_[i]) != qi || quiet(v_[j]) != qj || (rejilla_.lejos(i, v_[i].p.x, v_[i].p.z, .21f) || rejilla_.lejos(j, v_[j].p.x, v_[j].p.z, .21f))) return ++cuenta.enteras, all(i, j + 1);
    }
    return;
  }
  all(0, 1);
}
void Vehicles::all(int i0, int j0) {              // todos con todos desde una pareja: la referencia
  for (int i = i0; i < kMax; ++i, j0 = i + 1) {
    if (v_[i].mode == CarMode::None) continue;
    for (int j = j0; j < kMax; ++j) if (matters(v_[i], v_[j])) collide(i, j);
  }
}
}  // namespace gp4
