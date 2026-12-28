// HVDE · AirbornePhysics, SuspensionSystem y RolloverController.
//
// Sobre sus ruedas, un coche se calcula en planta (dinamica.cpp): es barato y conduce bien. Cuando eso deja de ser verdad (un golpe
// fuerte, un eje en el aire, un bordillo cogido de lado) pasa a ser un solido de seis grados de libertad, con la misma posicion,
// velocidad y giro que tenia. Aqui caen, botan, ruedan y vuelcan por lo que les empuja: gravedad, muelles, goma y chapa. Nada elige que
// un coche vuelque ni lo orienta a mano. Cuando vuelve a estar quieto sobre las cuatro ruedas, sigue en planta desde donde esta.
#include "game/opt/sonda.h"
#include "game/vehicles/goma.h"
#include "game/vehicles/vehicle.h"
namespace gp4 {
static constexpr float kG = 9.8f, kCuelga = .10f, kTope = .12f;   // cuanto cuelga una rueda sin carga y cuanto se comprime hasta el tope
V3 Vehicles::cdg(ModelKind k) {
  const CarDims& D = dims(k);
  const Chasis& X = chasis(k);
  return {0, X.alto, D.rearZ + (D.frontZ - D.rearZ) * X.delante};
}
Solido Vehicles::solido(const Vehicle& c) const {
  const CarDims& D = dims(c.kind);
  Solido s;
  s.R = c.libre ? matriz(c.q, {}) : onSlope({}, c.n, c.yaw);
  s.caja(D.width, D.height, D.length), s.im = 1 / carTune(c.kind).mass;
  const V3 r = s.R.dir(cdg(c.kind));
  s.x = c.p + r;
  s.w = c.libre ? c.w : columna(s.R, 1) * c.yawRate;
  const float vy = c.libre || c.air ? c.vy : -(c.n.x * c.v.x + c.n.z * c.v.z) / fmaxf(c.n.y, .3f);
  s.v = V3{c.v.x, vy, c.v.z} + cross(s.w, r);
  return s;
}
void Vehicles::volver(Vehicle& c, const Solido& s) {   // del solido al vehiculo; ya tiene que ir suelto
  const V3 r = s.R.dir(cdg(c.kind)), v = s.v - cross(s.w, r), z = columna(s.R, 2);
  c.p = s.x - r, c.v = {v.x, 0, v.z}, c.vy = v.y, c.w = s.w;
  if (z.x * z.x + z.z * z.z > .02f) c.yaw = atan2f(z.x, z.z);     // de pie sobre el morro no hay rumbo: se queda el ultimo
  c.yawRate = clampf(s.w.y, -4, 4);
}
int Vehicles::sueltos() const { int n = 0; for (const Vehicle& c : v_) n += c.libre && c.mode != CarMode::None && c.nivel != Nivel::Dormida; return n; }
bool Vehicles::despegar(Vehicle& c) {
  if (c.libre) return true;
  if (c.mode != CarMode::Player && sueltos() >= maxSueltos) return false;   // no caben mas: sigue en planta, como siempre
  if (c.mode == CarMode::Rail || c.mode == CarMode::Parked) c.mode = CarMode::Loose, c.still = 0;
  Solido s = solido(c);
  if (c.kind == CarKind::Moto && c.lean != 0) s.R = s.R * rotZ(c.lean), c.lean = 0;   // la moto ya iba inclinada
  c.q = deMatriz(s.R), c.libre = true, c.adelanto = 0, c.firme = c.vuelo = 0, c.postura = Postura::Ruedas, c.toca = 0;
  if (c.nivel != Nivel::Completa) c.nivel = Nivel::Completa, c.cambio = 0;
  c.calor = fmaxf(c.calor, 1);
  volver(c, s);
  ++cuenta.despegues;
  return true;
}
void Vehicles::posar(Vehicle& c) {               // otra vez sobre las cuatro ruedas: sigue en planta desde aqui
  const M4 R = matriz(c.q, {});
  const V3 up = columna(R, 1);
  c.n = up, c.yawRate = clampf(dot(c.w, up), -4, 4), c.libre = false, c.air = false, c.adelanto = 0, c.toca = 0;
  c.postura = Postura::Ruedas, c.vuelo = c.firme = 0;
  const float v = c.speed();
  for (Rueda& r : c.rueda) r = Rueda{v, r.giro, 0, 0, r.peso};
}
bool Vehicles::enderezar(int i) {
  Vehicle& c = v_[i];
  if (!c.volcado()) return false;
  c.ayuda = 3.2f, c.still = 0, c.calor = fmaxf(c.calor, 4);
  if (c.nivel == Nivel::Dormida) c.nivel = Nivel::Completa, c.cambio = 0;
  return true;
}
// Lo que toca el suelo cuando no son las ruedas: bajos, cintura y techo. La forma sale de las medidas y de la clase
int Vehicles::casco(ModelKind k, V3 out[12]) {
  const CarDims& D = dims(k);
  const float W = D.width, H = D.height, L = D.length;
  if (k == CarKind::Moto) {
    static const V3 M[8] = {{.36f, .97f, .36f}, {-.36f, .97f, .36f}, {.30f, .30f, 0}, {-.30f, .30f, 0}, {.10f, .82f, -.84f}, {-.10f, .82f, -.84f}, {0, .72f, .98f}, {0, .92f, .10f}};
    for (int i = 0; i < 8; ++i) out[i] = M[i];
    return 8;
  }
  float z0 = .10f, z1 = -.24f, top = .36f, belt = .58f;   // donde empieza y acaba el techo, en largos; media anchura arriba; cintura
  switch ((CarKind)k) {
    case CarKind::Suv: z0 = .10f, z1 = -.42f; break;
    case CarKind::Hatch: z1 = -.36f; break;
    case CarKind::Pickup: z0 = .10f, z1 = -.10f; break;
    case CarKind::Van: case CarKind::Ambulance: z0 = .24f, z1 = -.48f, top = .44f, belt = .5f; break;
    case CarKind::Bus: case CarKind::Truck: z0 = .47f, z1 = -.49f, top = .48f, belt = .45f; break;
    default: break;
  }
  for (int i = 0; i < 4; ++i) {
    const float x = i & 1 ? -1.f : 1.f, z = i & 2 ? -1.f : 1.f;
    out[i] = {x * W * .44f, .24f, z * L * .47f}, out[4 + i] = {x * W * .49f, H * belt, z * L * .47f}, out[8 + i] = {x * W * top, H - .02f, (i & 2 ? z1 : z0) * L};
  }
  return 12;
}
int Vehicles::cajas(const Vehicle& c, Caja out[2]) const {   // carroceria y cabina, para los choques entre solidos
  const CarDims& D = dims(c.kind);
  const M4 R = c.libre ? matriz(c.q, {}) : onSlope({}, c.n, c.yaw);
  auto pon = [&](Caja& b, V3 at, V3 h) { b.c = c.p + R.dir(at), b.h = h; for (int i = 0; i < 3; ++i) b.e[i] = columna(R, i); };
  const bool alto = c.kind == CarKind::Van || c.kind == CarKind::Ambulance || c.kind == CarKind::Bus || c.kind == CarKind::Truck || c.kind == CarKind::Moto;
  const float y0 = .20f, y1 = alto ? D.height : D.height * .62f;
  pon(out[0], {0, (y0 + y1) * .5f, 0}, {D.width * .5f, (y1 - y0) * .5f, D.length * .5f});
  if (alto) return 1;
  V3 k[12];
  casco(c.kind, k);
  pon(out[1], {0, (y1 + D.height) * .5f, (k[8].z + k[10].z) * .5f}, {D.width * .42f, (D.height - y1) * .5f, (k[8].z - k[10].z) * .5f + .25f});
  return 2;
}

void Vehicles::volar(int id, float dt, float gripK) {
  Sonda::Tramo tramo(Tr::Solidos);
  Vehicle& c = v_[id];
  const CarTune& T = carTune(c.kind);
  const CarDims& D = dims(c.kind);
  const Chasis& X = chasis(c.kind);
  const V3 g0 = cdg(c.kind);
  Solido s = solido(c);
  GroundHit g;
  const float mira = s.x.y + .45f;                // por encima de esto no es suelo: es un puente
  if (!c_->ground(s.x.x, s.x.z, mira, g)) {       // sector sin cargar: se frena donde esta
    c.v = c.v * (1 - fminf(1, dt * 3)), c.vy = 0, c.w = c.w * (1 - fminf(1, dt * 3));
    return;
  }
  const V3 n = g.n;
  auto llano = [&](V3 p) { return g.y - ((p.x - s.x.x) * n.x + (p.z - s.x.z) * n.z) / fmaxf(n.y, .3f); };
  // Cota bajo cada punto que puede tocar en este paso; los demas ni se preguntan
  struct Punto { V3 l; float h = 0, base = 0; bool cerca = false; } P[16];
  V3 k[12];
  const int nc = casco(c.kind, k), np = 4 + nc;
  const float baja = fmaxf(0, -s.v.y) * dt + .35f;
  uint8_t mat = g.mat;
  for (int i = 0; i < np; ++i) {
    P[i].l = (i < 4 ? V3{(i & 1 ? -1.f : 1.f) * D.wheelX, 0, i < 2 ? D.frontZ : D.rearZ} : k[i - 4]) - g0;
    const V3 q = s.x + s.R.dir(P[i].l);
    const float y = llano(q);
    if (q.y - y > baja + .5f) continue;
    uint8_t m;
    P[i].cerca = c_->height(q.x, q.z, mira, P[i].h, m), P[i].base = y;
    if (i < 4 && P[i].cerca) mat = m;
  }
  c.mat = mat;
  const bool blando = materiaDe(mat) == Materia::Blando, campo = c.kind == CarKind::Suv || c.kind == CarKind::Pickup;
  const Suelo goma0 = sueloDe(mat, campo);
  const bool moto = c.kind == CarKind::Moto, jinete = moto && (c.driver || c.mode == CarMode::Player || c.ayuda > 0);   // o quien la levanta
  const bool dead = c.dead() || c.fuel <= 0 || c.flooded;
  const float th = dead ? 0 : c.throttle, muelle = 1 / (kCuelga * clampf(T.soft, .7f, 1.5f)), mu = T.grip * gripK * 1.1f * goma0.agarre;
  const int N = dt > 1 / 45.f ? 4 : dt > 1 / 90.f ? 2 : 1;
  const float h = dt / (float)N;
  float chapa = 0, posa = 0, peor = 0;            // cambio de velocidad por la chapa y por las ruedas; el punto que mas recibe
  V3 chapaAt, posaAt;
  uint8_t ruedas = 0;
  bool roza = false;
  for (int step = 0; step < N; ++step) {
    s.v.y -= kG * h;
    const V3 a = alReves(s.R, s.v);               // el aire frena mas de lado y de plano que de frente
    s.v = s.v - s.R.dir({a.x * fabsf(a.x) * .0016f, a.y * fabsf(a.y) * .0020f, a.z * fabsf(a.z) * .0005f}) * h;
    s.w = s.w * (1 - h * (.08f + (c.toca & 16 && !c.ayuda ? 1.6f * (1 - smooth(.5f, 1.6f, len(s.w))) : 0)));   // apoyado en la chapa, el balanceo se apaga
    const V3 up = columna(s.R, 1), fw = columna(s.R, 2);
    const float recto = dot(up, n);
    if (jinete && recto > .55f) {                 // quien la lleva la mantiene de pie
      const V3 eje = norm(cross(columna(s.R, 0), n));
      const float cae = dot(up, cross(n, eje));    // cuanto se va hacia un lado
      s.w = s.w + eje * ((cae * 46 - dot(s.w, eje) * 9) * h);
    }
    if (c.ayuda > 0) {                            // alguien la empuja para ponerla en pie: un par, no un salto
      c.ayuda -= h;
      V3 eje = cross(up, {0, 1, 0});
      if (dot(eje, eje) < .02f) eje = up.y < 0 ? fw : V3{};
      if (up.y > .93f) c.ayuda = moto ? fmaxf(c.ayuda, h) : 0;
      else if (dot(eje, eje) > 0) eje = norm(eje), s.w = s.w + eje * clampf((up.y > .55f ? .5f : 1.7f) - dot(s.w, eje), -30 * h, 30 * h), s.v.y += up.y < .6f ? kG * h * .55f : 0;
    }
    Apoyo ap[16];
    int na = 0, quien[16];
    float hondo = 0;
    ruedas = 0;
    for (int i = 0; i < np; ++i) {
      if (!P[i].cerca) continue;
      const V3 r = s.R.dir(P[i].l), q = s.x + r;
      const float piso = P[i].h + llano(q) - P[i].base, bajo = (piso - q.y) * n.y;
      if (i >= 4) {
        if (bajo < -.005f) continue;
        ap[na].r = r, ap[na].n = n, ap[na].mu = blando ? .68f : .44f, quien[na++] = i, hondo = fmaxf(hondo, bajo);
        continue;
      }
      if (recto < .25f) continue;                 // tumbado, la rueda no hace de rueda
      const float pen = bajo / recto;
      c.wheelY[i] = clampf(pen, -kCuelga, kTope);
      if (pen <= -kCuelga) continue;
      const bool front = i < 2;
      const float n0 = kG * (front ? X.delante : 1 - X.delante) * .5f * smooth(.25f, .62f, recto);   // muy inclinado, el muelle ya no sostiene
      V3 u = s.en(r);
      const float cae = -dot(u, n), F = clampf(n0 * (1 + pen * muelle) + cae * n0 * (cae > 0 ? .62f : .95f), 0, n0 * 9);
      if (cae > 2 && c.vuelo > .10f && cae > posa) posa = cae, posaAt = q;
      if (F > n0 * .15f) ruedas |= (uint8_t)(1 << i);
      c.rueda[i].peso = F;
      s.golpe(r, n * (F * h));
      if (pen > kTope) ap[na].r = r, ap[na].n = n, ap[na].mu = mu, quien[na++] = i, hondo = fmaxf(hondo, bajo - kTope);
      // Goma: agarra hasta mu por la carga, repartido entre lo que frena y lo que se va de lado
      V3 d = fw;
      if (front && c.steer != 0) { const SinCos sc = sinCos(c.steer * T.steer * .6f); d = fw * sc.c + columna(s.R, 0) * sc.s; }
      const V3 t1 = norm(d - n * dot(d, n)), t2 = cross(n, t1);
      u = s.en(r);
      const float lat = dot(u, t2), lon = dot(u, t1), cap = mu * F * h * mix(1, .74f, smooth(1.5f, 7, fabsf(lat)));   // una goma que ya resbala agarra menos
      if (fabsf(lat) > 3.5f && !(step & 1)) {      // de lado contra un bordillo: la llanta se clava
        const V3 e = q + t2 * (lat > 0 ? .24f : -.24f);
        float y2;
        uint8_t m2;
        if (c_->height(e.x, e.z, mira, y2, m2)) if (const float alto = y2 - (piso + llano(e) - llano(q)); alto > .08f && alto < .6f && q.y < y2 + .05f) {
          const float j = -lat / s.cede(r, t2) * .8f;
          s.golpe(r, t2 * j);
          if (fabsf(j) > 1) impactos.add({Golpe::Objeto, Materia::Hormigon, (uint8_t)c.kind.k, (int16_t)id, -1, q, t2 * (lat > 0 ? -1.f : 1.f), fabsf(j), suceso(c)});
          ++cuenta.bordillos;
          continue;
        }
      }
      float jx = th != 0 && (front ? X.traccion : 1 - X.traccion) > 0 ? T.accel * th * (front ? X.traccion : 1 - X.traccion) * .5f * h : 0, jy = -lat / s.cede(r, t2);
      const float stop = (T.brake * c.brake * (front ? .31f : .19f) + (c.handbrake && !front ? 4.f : 0) + .1f) * h;
      jx += clampf(-lon / s.cede(r, t1), -stop, stop);
      if (const float m = sqrtf(jx * jx + jy * jy); m > cap) jx *= cap / m, jy *= cap / m;
      s.golpe(r, t1 * jx + t2 * jy);
      c.rueda[i].v = lon, c.rueda[i].giro = fmodf(c.rueda[i].giro + lon * h / D.wheelR, 2 * PI);
    }
    for (int i = 0; i < na; ++i) {
      const float vn = -dot(s.en(ap[i].r), n);
      ap[i].empieza(s, quien[i] < 4 ? .12f : mix(.30f, .10f, clampf(vn / 13, 0, 1)));   // cuanto mas fuerte, mas se queda la chapa
    }
    for (int it = 0; it < 5; ++it) for (int i = 0; i < na; ++i) ap[i].resuelve(s);
    float suma = 0;
    for (int i = 0; i < na; ++i) {
      if (quien[i] >= 4) roza |= ap[i].jn > 0;
      if (ap[i].vn0 > -1.1f || quien[i] < 4) continue;
      suma += ap[i].jn;
      if (ap[i].jn > peor) peor = ap[i].jn, chapaAt = s.x + ap[i].r;
    }
    chapa += suma;
    if (const float e = len(s.w); e > 9) s.w = s.w * (9 / e);
    s.x = s.x + s.v * h;
    c.q = gira(c.q, s.w, h), s.R = matriz(c.q, {});
    if (hondo > .008f) s.x = s.x + n * ((hondo - .008f) * .35f);
  }
  if (const float y = llano(s.x); s.x.y < y + .05f) s.x.y = y + .05f, s.v.y = fmaxf(s.v.y, 0);   // nunca por debajo del suelo
  volver(c, s);
  // Muelles de la carroceria: se quedan quietos poco a poco, sin salto al cambiar de calculo
  c.vPitch += (-c.bodyPitch * 85 - c.vPitch * 11) * dt, c.bodyPitch += c.vPitch * dt, c.vRoll += (-c.bodyRoll * 85 - c.vRoll * 11) * dt, c.bodyRoll += c.vRoll * dt;
  c.vY += (-c.bodyY * 85 - c.vY * 11) * dt, c.bodyY = clampf(c.bodyY + c.vY * dt, -.12f, .12f);
  // ---- Que ha pasado: para el sonido, los danos y quien va dentro
  const V3 up = columna(s.R, 1);
  const float recto = dot(up, n), corre = len(s.v), rueda = len(s.w);
  const uint8_t sonaba = c.mat;
  if (chapa > 1.2f) {
    const bool vuelta = recto < .75f || c.postura != Postura::Ruedas;
    impactos.add({vuelta ? Golpe::Vuelca : Golpe::Aterriza, materiaDe(sonaba), (uint8_t)c.kind.k, (int16_t)id, -1, chapaAt, n, chapa, suceso(c)});
    c.impact = fmaxf(c.impact, chapa * .8f), c.calor = fmaxf(c.calor, 1.5f);
    if (chapa > 2.5f) golpear(c, chapaAt, chapa, corre > 4), destrozos.choque(chapaAt, n, chapa);
    if (recto < -.3f && chapa > 4 && c.cristales < 2) rompeCristal(c, chapaAt, chapa > 6.5f || c.cristales ? 2 : 1);   // de techo: las lunas no aguantan
    for (int q = 0; q < 2; ++q) if (!(c.roto & R_ESPEJO << q) && !moto && dot(columna(s.R, 0), n) * (q ? 1.f : -1.f) > .55f) c.roto |= (uint16_t)(R_ESPEJO << q), destrozos.soltar(c, 7 + q, ownPaint(c.kind) ? &paintRc_[(int)c.kind.k][c.paint & 15] : nullptr);
  }
  if (posa > 2) {                                 // ha caido sobre las ruedas: lo absorben los muelles, casi todo
    impactos.add({Golpe::Aterriza, materiaDe(sonaba), (uint8_t)c.kind.k, (int16_t)id, -1, posaAt, n, posa, suceso(c)});
    c.impact = fmaxf(c.impact, posa * .55f), c.vY = clampf(c.vY - posa * .10f, -1, 1);
    ++cuenta.aterrizajes;
  }
  c.toca = (uint8_t)(ruedas | (roza ? 16 : 0));
  c.air = !c.toca;
  c.vuelo = c.toca ? 0 : c.vuelo + dt;
  c.roce = roza ? clampf(corre * .09f, 0, 1) : 0;
  c.slip = 0;
  c.n = up.y > .3f ? up : n;
  // RolloverController: solo mira como ha quedado
  const Postura was = c.postura;
  c.postura = recto > .62f ? Postura::Ruedas : recto < -.55f ? Postura::Techo : fabsf(columna(s.R, 2).y) > .75f ? Postura::Morro : Postura::Costado;
  if (was == Postura::Ruedas && c.postura != Postura::Ruedas) ++cuenta.vuelcos;
  if (was != Postura::Techo && c.postura == Postura::Techo) ++cuenta.vueltas;
  const V3 giro = s.w - n * dot(s.w, n);
  c.firme = ruedas == 15 && !roza && recto > .985f && dot(giro, giro) < .16f && fabsf(dot(s.v, n)) < .4f ? c.firme + dt : 0;
  if (c.firme > .2f && !(moto && !jinete)) posar(c);
  if (corre < .12f && rueda < .12f && !c.air) c.quieta += dt; else c.quieta = 0;
}
// Hace falta tratarlo como solido? Un eje o un costado en el aire, o de lado contra un bordillo
bool Vehicles::sePierde(const Vehicle& c, const Terreno& G) const {
  if (G.hay != 15) return false;
  const CarDims& D = dims(c.kind);
  const V3 f = c.fwd(), s = c.side();
  const float v2 = c.v.x * c.v.x + c.v.z * c.v.z;
  if (v2 < 9) return false;
  uint8_t cuelga = 0;
  for (int i = 0; i < 4; ++i) {
    const float lx = (i & 1 ? -1.f : 1.f) * D.wheelX, lz = i < 2 ? D.frontZ : D.rearZ;
    const float plano = c.p.y - (c.n.x * (s.x * lx + f.x * lz) + c.n.z * (s.z * lx + f.z * lz)) / fmaxf(c.n.y, .3f);
    cuelga |= (uint8_t)((plano - G.h[i] > .24f) << i);
  }
  if ((cuelga & 3) == 3 || (cuelga & 12) == 12 || (cuelga & 5) == 5 || (cuelga & 10) == 10) return true;
  const float lat = c.v.x * s.x + c.v.z * s.z;
  if (fabsf(lat) < 5) return false;
  for (int i = 0; i < 4; i += 2) {                // las dos ruedas del lado hacia el que resbala
    const float x = lat > 0 ? 1.f : -1.f, lz = i ? D.rearZ : D.frontZ;
    const V3 q = c.p + s * (x * (D.wheelX + .28f)) + f * lz;
    float y;
    uint8_t m;
    if (c_->height(q.x, q.z, c.p.y + 1.1f, y, m) && y - G.h[i + (lat > 0 ? 0 : 1)] > .09f) return true;
  }
  return false;
}
}  // namespace gp4
