// HVDE · CollisionResponse en tres dimensiones: que hace un golpe con un coche cuando lo levanta, y choques en los que alguno va suelto.
// La deteccion de siempre (rejilla.h y obbHit) decide que parejas se miran; los choques en planta siguen en dinamica.cpp.
#include <algorithm>
#include "game/vehicles/goma.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
uint16_t Vehicles::suceso(Vehicle& c) {          // golpes seguidos son un mismo accidente
  if (c.sucesoT <= 0) c.suceso = ++sucesos_ ? sucesos_ : ++sucesos_;
  c.sucesoT = .6f;
  return c.suceso;
}
// Un golpe en planta ya ha cambiado la velocidad y el giro. Aqui va lo que le hace fuera del plano: el mismo impulso, aplicado a su
// altura, lo cabecea y lo balancea, y si un morro se mete debajo del otro, uno sube y el otro se aplasta contra el suelo
void Vehicles::levanta(Vehicle& c, V3 at, V3 dv, float sube) {
  if (!despegar(c)) return;
  Solido s = solido(c);
  const V3 up = columna(s.R, 1), dw = s.frena(cross(at - s.x, dv + V3{0, sube, 0}));
  s.w = s.w + dw - up * dot(dw, up);             // el giro en planta ya esta puesto
  s.v.y += sube;
  volver(c, s);
}
// Altura por la que va la fuerza cuando golpea con ese lado: el centro de lo que se aplasta, por debajo del centro de gravedad en un
// turismo y por encima del de los demas en un camion
float Vehicles::defensa(const Vehicle& c, V3 hacia) const {
  const CarDims& D = dims(c.kind);
  const V3 f = c.fwd();
  const float z = hacia.x * f.x + hacia.z * f.z;  // frenando, el morro baja y la cola sube
  float h = .10f;
  switch ((CarKind)c.kind) {
    case CarKind::Sport: h = .05f; break;
    case CarKind::Suv: case CarKind::Pickup: h = .24f; break;
    case CarKind::Van: case CarKind::Ambulance: h = .28f; break;
    case CarKind::Bus: case CarKind::Truck: h = .30f; break;
    default: break;
  }
  return D.wheelR + h - c.bodyPitch * z * D.length * .5f;
}
bool Vehicles::solidos(int i, int j) {
  Vehicle &a = v_[i], &b = v_[j];
  const CarDims &da = dims(a.kind), &db = dims(b.kind);
  const V3 ca = a.centro(), cb = b.centro(), d = ca - cb;
  const float R = (da.length + db.length + da.height + db.height) * .5f;
  if (dot(d, d) > R * R) return false;
  Caja A[2], B[2];
  const int na = cajas(a, A), nb = cajas(b, B);
  const V3 vr{a.v.x - b.v.x, (a.libre ? a.vy : 0) - (b.libre ? b.vy : 0), a.v.z - b.v.z};
  // Los dos mas o menos de pie y a la misma altura: se empujan con los costados. Si no, el que va algo inclinado se subiria por el morro del otro
  const bool llano = columna(a.frame(), 1).y > .72f && columna(b.frame(), 1).y > .72f && fabsf(d.y) < fminf(da.height, db.height) * .5f + fabsf(da.height - db.height) * .5f;
  V3 n, pt[8];
  float dep = 0;
  int np = 0;
  for (int x = 0; x < na; ++x) for (int y = 0; y < nb; ++y) {   // manda la pareja que mas entra
    V3 m, q[8];
    float e;
    const int k = cajaCaja(A[x], B[y], vr, m, e, q, llano);
    if (k && e > dep) { dep = e, n = m, np = k; for (int z = 0; z < k; ++z) pt[z] = q[z]; }
  }
  if (!np) return false;
  if (llano) {                                    // y por donde se aplastan, no por donde se cruzan las cajas
    const float y = (a.p.y + defensa(a, n * -1.f) + b.p.y + defensa(b, n)) * .5f;
    for (int k = 0; k < np; ++k) pt[k].y = y;
  }
  auto wake = [](Vehicle& c) {
    if (c.mode == CarMode::Rail || c.mode == CarMode::Parked) c.mode = CarMode::Loose, c.still = 0;
    if (c.nivel == Nivel::Dormida) c.nivel = c.libre ? Nivel::Completa : Nivel::Simple, c.cambio = 9, c.still = c.quieta = 0;
  };
  Solido sa = solido(a), sb = solido(b);
  // Encima de uno que esta sobre sus ruedas: a ese lo sujeta el suelo
  const bool vert = fabsf(n.y) > .55f;
  const float ma = !a.libre && vert ? 0 : sa.im, mb = !b.libre && vert ? 0 : sb.im, sum = ma + mb;
  if (sum <= 0) return true;
  V3 corre = n * clampf((dep - .01f) * .8f, 0, .25f);
  if (!a.libre || !b.libre) if (!vert) corre.y = 0;
  const V3 va = sa.v, vb = sb.v;
  sa.x = sa.x + corre * (ma / sum), sb.x = sb.x - corre * (mb / sum);
  float J[8] = {}, S[8] = {}, first[8], hard = 0, total = 0;
  V3 tan[8];
  for (int k = 0; k < np; ++k) {
    const V3 u = sa.en(pt[k] - sa.x) - sb.en(pt[k] - sb.x), q = u - n * dot(u, n), t = llano ? V3{q.x, 0, q.z} : q;   // la chapa que se arruga no hace de rampa
    first[k] = dot(u, n), hard = fmaxf(hard, -first[k]), tan[k] = len(t) > .05f ? norm(t) : V3{};
  }
  if (hard > .3f) wake(a), wake(b);
  for (int pass = 0; pass < 6; ++pass)
    for (int k = 0; k < np; ++k) {
      const V3 ra = pt[k] - sa.x, rb = pt[k] - sb.x;
      const float e = first[k] < -1 ? mix(.24f, .07f, clampf(-first[k] / 16, 0, 1)) : 0;
      const float K = ma * sa.cede(ra, n) + mb * sb.cede(rb, n), was = J[k];
      J[k] = fmaxf(0, was - (dot(sa.en(ra) - sb.en(rb), n) + e * fminf(first[k], 0)) / K);
      const V3 j = n * (J[k] - was);
      sa.golpe(ra, j * ma), sb.golpe(rb, j * -mb);
      if (dot(tan[k], tan[k]) < .5f) continue;
      const float Kt = ma * sa.cede(ra, tan[k]) + mb * sb.cede(rb, tan[k]), old = S[k];
      S[k] = clampf(old - dot(sa.en(ra) - sb.en(rb), tan[k]) / Kt, -J[k] * .32f, 0);
      const V3 r = tan[k] * (S[k] - old);
      sa.golpe(ra, r * ma), sb.golpe(rb, r * -mb);
    }
  V3 mid;
  for (int k = 0; k < np; ++k) total += J[k], mid = mid + pt[k] * (J[k] + 1e-3f);
  mid = mid * (1 / (total + 1e-3f * (float)np));
  const float ia = total * ma, ib = total * mb;
  auto vuelve = [&](Vehicle& c, const Solido& s, V3 v0) {
    if (!c.libre) {                               // iba sobre sus ruedas: si el golpe lo levanta o lo tumba, se suelta
      const V3 up = columna(s.R, 1), tumba = s.w - up * dot(s.w, up);
      if ((fabsf(s.v.y - v0.y) > .8f || dot(tumba, tumba) > .5f) && despegar(c)) { volver(c, s); return; }
      const V3 r = s.R.dir(cdg(c.kind)), v = s.v - cross(up * dot(s.w, up), r);
      c.p.x = s.x.x - r.x, c.p.z = s.x.z - r.z, c.v = {v.x, 0, v.z}, c.yawRate = clampf(dot(s.w, up), -4, 4);
      if (hard > .6f) shove(c, mid, s.v - v0);
    } else
      volver(c, s);
  };
  vuelve(a, sa, va), vuelve(b, sb, vb);
  if (total <= 0) return true;
  a.impact = fmaxf(a.impact, ia), b.impact = fmaxf(b.impact, ib);
  if (hard > 1) {
    impactos.add({Golpe::Coche, Materia::Metal, (uint8_t)(sa.im > sb.im ? b.kind.k : a.kind.k), (int16_t)i, (int16_t)j, mid, n, fmaxf(ia, ib), suceso(a)});
    b.suceso = a.suceso, b.sucesoT = a.sucesoT;
    golpear(a, mid, ia), golpear(b, mid, ib);
    destrozos.choque(mid, n, hard);
    a.calor = fmaxf(a.calor, 2.5f), b.calor = fmaxf(b.calor, 2.5f), a.still = b.still = 0;
    if (nhits < 8) hits[nhits++] = {i, j, {mid.x, fminf(a.p.y, b.p.y), mid.z}, hard};
  }
  return true;
}
void Vehicles::rompeCristal(Vehicle& c, V3 at, int estado) {
  if (c.kind == CarKind::Moto || c.cristales >= estado) return;
  c.cristales = (uint8_t)estado, c.roto |= R_CRISTAL;
  destrozos.soltar(c, 6, nullptr);
  impactos.add({Golpe::Cristal, Materia::Cristal, (uint8_t)c.kind.k, (int16_t)(&c - v_), -1, at, c.fwd(), estado > 1 ? 9.f : 5.f, suceso(c)});
}
// Paredes, muros y postes para un solido: esferas a lo largo de la carroceria, y el golpe donde toca de verdad
void Vehicles::murosSuelto(int i, float dt) {
  Vehicle& c = v_[i];
  const CarDims& D = dims(c.kind);
  const M4 R = matriz(c.q, {});
  const float r = fminf(D.width, D.height) * .5f, reach = fmaxf(0, D.length * .5f - r);
  const int n = D.length > 7 ? 5 : 3;
  Collision::Cerca& near = terreno_[i].cerca;
  ++cuenta.paredes;
  if (!sinCache) {
    if (!near.vale(c.p, D.length * .5f + D.height)) c_->look(near, c.p, D.length * .5f + D.height);
    if (near.libre) { ++cuenta.libres; return; }
  }
  const bool use = !sinCache && near.epoca;
  for (int k = 0; k < n; ++k) {
    const V3 eje = R.dir({0, D.height * .5f, reach * (1 - 2.f * (float)k / (float)(n - 1))}), at = c.p + eje;
    V3 q{at.x, at.y - r, at.z}, nn;
    const V3 before = q;
    if (!(use ? c_->push(q, r * .96f, 2 * r, &nn, near) : c_->push(q, r * .96f, 2 * r, &nn))) continue;
    c.p.x += q.x - before.x, c.p.z += q.z - before.z;
    Solido s = solido(c);
    const V3 p{q.x - nn.x * r, at.y, q.z - nn.z * r}, ra = p - s.x;
    Apoyo a;
    a.r = ra, a.n = nn, a.mu = .35f;
    a.empieza(s, .15f);
    if (a.vn0 >= 0) continue;
    a.resuelve(s), a.resuelve(s);
    volver(c, s);
    const float v = -a.vn0;
    if (v > 1.2f && nhits < 8) hits[nhits++] = {i, -1, {q.x, c.p.y, q.z}, v};
    c.impact = fmaxf(c.impact, a.jn);
    if (v > 1.5f) impactos.add({Golpe::Muro, Materia::Hormigon, (uint8_t)c.kind.k, (int16_t)i, -1, p, nn, a.jn, suceso(c)});
    if (v > 2.5f) golpear(c, p, a.jn), destrozos.choque(p, nn, v);
    c.calor = fmaxf(c.calor, 1.5f);
  }
  (void)dt;
}
// Lo que siente quien va dentro. Sigue a la velocidad que llevaba mientras el asiento se frena, gira o cae: la diferencia es la sacudida.
// El asiento la absorbe en una decima de segundo; si es mayor de lo que aguanta, sale despedido (npc_bridge.cpp)
V3 Vehicles::velAsiento(const Vehicle& c) const {
  const V3 r = c.frame().dir(seatAt(c.kind) + V3{0, .7f, 0});
  const V3 w = c.libre ? c.w : V3{0, c.yawRate, 0};
  return V3{c.v.x, c.libre || c.air ? c.vy : 0, c.v.z} + cross(w, r);
}
void Vehicles::sacudidas(float dt) {
  const float k = 1 / (1 + dt / .09f);
  for (int i = 0; i < kMax; ++i) {
    Vehicle& c = v_[i];
    if (c.mode == CarMode::None) continue;
    c.sucesoT = fmaxf(0, c.sucesoT - dt);
    if (c.mode == CarMode::Parked || (c.nivel == Nivel::Dormida && c.mode != CarMode::Rail)) { c.inercia = c.vAsiento = {}, c.conoce = true; continue; }
    const V3 v = c.mode == CarMode::Rail ? V3{c.v.x, 0, c.v.z} : velAsiento(c);   // por su carril solo se nota que frena o tuerce
    if (c.conoce) c.inercia = (c.inercia + (c.vAsiento - v)) * k;
    if (const float e = len(c.inercia); e > c.tiron) c.tiron = e, c.tironD = c.inercia, c.tironV = c.inercia + v;
    c.vAsiento = v, c.conoce = true;
  }
}
}  // namespace gp4
