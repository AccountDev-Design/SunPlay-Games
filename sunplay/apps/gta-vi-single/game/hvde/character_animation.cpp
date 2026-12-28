#include "game/hvde/character_animation.h"
#include "game/player/rig.h"
namespace gp4 {
Vuelo Accidentado::ultimo = Vuelo::Count;
const char* nombre(CharState s) {
  static const char* const N[(int)CharState::Count] = {"NORMAL", "IMPACT_REACTION", "EJECTION", "AIRBORNE", "FALLING", "GROUND_CONTACT", "DOWNED", "RECOVERY", "STANDING"};
  return N[(int)s];
}
// ---- Posturas ------------------------------------------------------------------------------------------------------------------
Joints vueloPose(Vuelo v, float f, float a, float lado) {
  Joints j;
  auto& r = j.r;
  const auto [s, c] = sinCos(f);
  const auto [s2, c2] = sinCos(f * .83f + 1.1f);   // brazos y piernas no van a compas
  auto brazo = [&](int d, float x, float z, float codo) { const float k = d ? -1.f : 1.f; r[d ? B_ARM_R : B_ARM_L] = {x, 0, z * k}, r[d ? B_FORE_R : B_FORE_L] = {-codo, 0, 0}; };
  auto pierna = [&](int d, float x, float z, float rodilla) { const float k = d ? -1.f : 1.f; r[d ? B_THIGH_R : B_THIGH_L] = {x, 0, z * k}, r[d ? B_SHIN_R : B_SHIN_L] = {rodilla, 0, 0}; };
  switch (v) {
    case Vuelo::Estirado:                         // de cabeza: los brazos por delante, las piernas se quedan atras
      brazo(0, -2.35f + .25f * a * s, .30f + .1f * c, .45f + .2f * c), brazo(1, -2.05f - .25f * a * s, .38f - .1f * c, .60f - .2f * c);
      pierna(0, .12f - .30f * a * s2, .12f, .35f + .25f * c2), pierna(1, .02f + .30f * a * s2, .16f, .55f - .25f * c2);
      r[B_SPINE] = {-.14f, 0, .06f * s}, r[B_CHEST] = {-.10f, .08f * s, 0}, r[B_HEAD] = {-.38f, 0, 0};
      break;
    case Vuelo::Molinete:                         // busca el equilibrio: brazos en circulo y piernas que corren en el aire
      brazo(0, -1.15f + 1.15f * a * s, .75f + .45f * c, .50f + .35f * c), brazo(1, -1.15f - 1.15f * a * s, .75f - .45f * c, .50f - .35f * c);
      pierna(0, -.55f - .62f * a * s2, .10f, .85f + .5f * c2), pierna(1, -.45f + .62f * a * s2, .10f, .85f - .5f * c2);
      r[B_SPINE] = {.10f, .16f * s * a, 0}, r[B_CHEST] = {.06f, .18f * s * a, 0}, r[B_HEAD] = {.10f, -.2f * s, 0};
      break;
    case Vuelo::Ovillo:                           // gira muy deprisa: se encoge
      brazo(0, -1.25f, -.15f, 1.75f + .1f * s), brazo(1, -1.15f, -.20f, 1.85f - .1f * s);
      pierna(0, -1.75f - .1f * a * s2, .10f, 1.85f), pierna(1, -1.55f + .1f * a * s2, .14f, 1.95f);
      r[B_SPINE] = {.50f, 0, 0}, r[B_CHEST] = {.30f, 0, 0}, r[B_HEAD] = {.50f, 0, 0};
      break;
    case Vuelo::Protegido:                        // antebrazos delante de la cara
      brazo(0, -1.75f + .08f * s, -.10f, 1.95f), brazo(1, -1.60f - .08f * s, -.16f, 2.10f);
      pierna(0, -.75f - .22f * a * s2, .12f, 1.05f), pierna(1, -.35f + .22f * a * s2, .16f, .85f);
      r[B_SPINE] = {.26f, 0, .05f * lado}, r[B_CHEST] = {.18f, 0, 0}, r[B_HEAD] = {.36f, .15f * lado, 0};
      break;
    case Vuelo::DeLado: {                         // un brazo busca el suelo y el otro sube; las piernas, en tijera
      const int d = lado < 0;
      brazo(d, -.35f + .2f * s * a, 1.55f, .35f), brazo(1 - d, -1.05f - .3f * s * a, 1.05f, .95f);
      pierna(d, -.75f - .25f * a * s2, .10f, .95f), pierna(1 - d, -.10f + .25f * a * s2, .42f, .45f);
      r[B_SPINE] = {.08f, 0, -.26f * lado}, r[B_CHEST] = {.05f, .12f * lado, -.18f * lado}, r[B_HEAD] = {.08f, .1f * lado, .30f * lado};
      break;
    }
    default:                                      // de espaldas: brazos y piernas se quedan por delante del cuerpo
      brazo(0, -1.35f + .25f * a * s, .32f, .40f + .2f * c), brazo(1, -1.15f - .25f * a * s, .42f, .55f - .2f * c);
      pierna(0, -1.05f - .28f * a * s2, .14f, .70f + .3f * c2), pierna(1, -.80f + .28f * a * s2, .16f, .80f - .3f * c2);
      r[B_SPINE] = {.32f, 0, 0}, r[B_CHEST] = {.16f, .10f * s, 0}, r[B_HEAD] = {.42f, 0, 0};
  }
  return j;
}
Joints caidaPose(float frente, float costado) {
  Joints a, b;                                    // boca abajo: las manos llegan antes; de espaldas: barbilla al pecho y brazos abiertos
  a.r[B_ARM_L] = {-1.55f, 0, .30f}, a.r[B_ARM_R] = {-1.65f, 0, -.34f}, a.r[B_FORE_L].x = -.85f, a.r[B_FORE_R].x = -.75f, a.r[B_HEAD].x = -.45f, a.r[B_SPINE].x = -.10f;
  a.r[B_THIGH_L] = {-.35f, 0, .14f}, a.r[B_THIGH_R] = {-.12f, 0, -.16f}, a.r[B_SHIN_L].x = .75f, a.r[B_SHIN_R].x = .50f;
  b.r[B_ARM_L] = {-.25f, 0, .95f}, b.r[B_ARM_R] = {-.35f, 0, -.85f}, b.r[B_FORE_L].x = -.55f, b.r[B_FORE_R].x = -.65f, b.r[B_HEAD].x = .60f, b.r[B_SPINE].x = .38f, b.r[B_CHEST].x = .22f;
  b.r[B_THIGH_L] = {-1.05f, 0, .16f}, b.r[B_THIGH_R] = {-.85f, 0, -.18f}, b.r[B_SHIN_L].x = .95f, b.r[B_SHIN_R].x = 1.10f;
  Joints j = blend(b, a, clampf(frente * .5f + .5f, 0, 1));
  j.r[B_SPINE].z -= .22f * costado, j.r[B_HEAD].z += .28f * costado, j.r[B_ARM_L].z += .5f * fmaxf(0, costado), j.r[B_ARM_R].z += .5f * fminf(0, costado);
  return j;
}
float alzaTiempo(Alza a) { return a == Alza::DeEspaldas ? 1.75f : a == Alza::DeBruces ? 1.95f : 1.85f; }
// Se dan pocas posturas clave: cadera (altura, fondo, inclinacion y vuelco), espalda, y donde van manos y pies. La cinematica inversa pone
// los angulos, como en el resto de los gestos. El origen es el sitio donde acabara de pie.
namespace {
struct Clave { float k, y, z, cae, vuelca, espalda, cabeza; V3 mi, md; float pi, pd, talonI, talonD, altoI, altoD; };   // m*: munecas; p*: donde va cada pie, a lo largo
constexpr Clave kBruces[] = {
    {0, .15f, 0, 1.52f, 0, -.05f, -.35f, {.30f, .06f, .52f}, {-.30f, .06f, .46f}, -.84f, -.82f, -1.25f, -1.25f, .02f, .02f},
    {.14f, .17f, 0, 1.45f, 0, -.22f, -.45f, {.25f, .06f, .44f}, {-.25f, .06f, .42f}, -.82f, -.78f, -1.2f, -1.2f, 0, 0},
    {.34f, .36f, -.04f, 1.18f, 0, -.16f, -.42f, {.23f, .06f, .50f}, {-.23f, .06f, .50f}, -.56f, -.52f, -1.05f, -1.05f, 0, 0},
    {.54f, .50f, -.10f, .92f, 0, .12f, -.20f, {.21f, .08f, .42f}, {-.18f, .20f, .40f}, -.42f, -.10f, -1.0f, -.45f, 0, .04f},
    {.72f, .60f, -.08f, .52f, 0, .26f, -.10f, {.17f, .52f, .26f}, {-.16f, .58f, .28f}, -.26f, .08f, -.75f, 0, 0, 0},
    {.88f, .86f, -.02f, .20f, 0, .16f, .02f, {.22f, .84f, .16f}, {-.22f, .86f, .16f}, -.06f, .05f, -.30f, 0, .03f, 0},
    {1, .965f, 0, 0, 0, .02f, .04f, {.23f, .92f, .05f}, {-.23f, .92f, .05f}, -.02f, .02f, 0, 0, 0, 0}};
constexpr Clave kLado[] = {                       // tumbado sobre el costado izquierdo: se apoya en ese brazo, se sienta sobre la cadera y se pone en cuclillas
    {0, .17f, 0, .05f, 1.50f, .10f, .05f, {.62f, .08f, .22f}, {-.02f, .30f, .34f}, .34f, .20f, 0, 0, .10f, .16f},
    {.18f, .18f, -.02f, .05f, 1.20f, .16f, .05f, {.52f, .06f, .14f}, {.06f, .12f, .42f}, .38f, .26f, 0, 0, .06f, .08f},
    {.38f, .21f, -.08f, -.10f, .62f, .24f, .0f, {.42f, .05f, -.06f}, {-.06f, .36f, .38f}, .30f, .24f, 0, 0, 0, 0},
    {.60f, .36f, -.10f, .34f, .20f, .30f, -.12f, {.30f, .08f, .12f}, {-.16f, .50f, .28f}, .10f, .06f, -.35f, 0, 0, 0},
    {.80f, .66f, -.08f, .32f, .05f, .22f, -.06f, {.18f, .56f, .28f}, {-.16f, .60f, .28f}, .02f, .02f, -.10f, 0, 0, 0},
    {1, .965f, 0, 0, 0, .02f, .04f, {.23f, .92f, .05f}, {-.23f, .92f, .05f}, -.02f, .02f, 0, 0, 0, 0}};
template <int N>
Clave claveEn(const Clave (&c)[N], float k) {
  int i = 0;
  while (i + 2 < N && k > c[i + 1].k) ++i;
  const float u = smooth(c[i].k, c[i + 1].k, k);
  const Clave &a = c[i], &b = c[i + 1];
  auto m = [&](float x, float y) { return mix(x, y, u); };
  return {k, m(a.y, b.y), m(a.z, b.z), m(a.cae, b.cae), m(a.vuelca, b.vuelca), m(a.espalda, b.espalda), m(a.cabeza, b.cabeza), lerp(a.mi, b.mi, u), lerp(a.md, b.md, u), m(a.pi, b.pi), m(a.pd, b.pd), m(a.talonI, b.talonI), m(a.talonD, b.talonD), m(a.altoI, b.altoI), m(a.altoD, b.altoD)};
}
}  // namespace
Joints alzaPose(Alza a, float k, bool piernas) {
  k = clampf(k, 0, 1);
  if (a == Alza::DeEspaldas) {                    // la de siempre
    V3 f[2];
    Joints j = risePose(k, f);
    if (piernas) for (int s = 0; s < 2; ++s) rig::leg(j, s, {f[s], 0, s ? -.1f : .1f});
    return j;
  }
  const Clave c = a == Alza::DeBruces ? claveEn(kBruces, k) : claveEn(kLado, k);
  Joints j = idlePose(.7f, 0, false);
  auto& r = j.r;
  j.move = {0, c.y - .98f, c.z};
  r[B_PELVIS] = {c.cae, 0, -c.vuelca};
  r[B_SPINE] = {c.espalda, 0, c.vuelca * .22f}, r[B_CHEST] = {c.espalda * .5f, 0, c.vuelca * .18f}, r[B_HEAD] = {c.cabeza, 0, c.vuelca * .20f};
  const M4 ch = rig::chest(j);
  const float suelta = 1 - smooth(.86f, 1, k);
  rig::arm(j, ch, 0, c.mi, -.35f, fmaxf(.02f, suelta)), rig::arm(j, ch, 1, c.md, -.35f, fmaxf(.02f, suelta));
  if (piernas) {
    const float abre = a == Alza::DeBruces ? .13f : .12f, junta = a == Alza::DeBruces ? 0 : smooth(.2f, .75f, 1 - k) * .10f;
    rig::leg(j, 0, {{abre + junta, c.altoI, c.pi}, c.talonI, .1f}), rig::leg(j, 1, {{-abre + junta * 1.6f, c.altoD, c.pd}, c.talonD, -.1f});
  }
  return a == Alza::PorLaDerecha ? rig::mirror(j) : j;
}
Joints sacudido(Joints j, V3 l, bool aturdido) {
  const float f = clampf(l.z, -9, 12), s = clampf(l.x, -9, 9), up = clampf(l.y, -6, 8);
  auto& r = j.r;
  r[B_SPINE].x += f > 0 ? f * .075f : f * .02f, r[B_CHEST].x += f > 0 ? f * .045f : 0, r[B_HEAD].x += f > 0 ? f * .055f : f * .06f;   // hacia atras lo para el respaldo: solo se va la cabeza
  r[B_SPINE].z -= s * .060f, r[B_CHEST].z -= s * .035f, r[B_HEAD].z -= s * .055f;
  j.move.y += up > 0 ? up * .012f : 0;
  const float suelta = smooth(3, 9, fabsf(f) + fabsf(s));   // si es fuerte, las manos se sueltan
  if (suelta > 0) for (int b : {B_ARM_L, B_ARM_R}) r[b].x -= suelta * .5f, r[b + 1].x *= 1 - suelta * .4f;
  if (aturdido) {
    r[B_SPINE].x += .34f, r[B_CHEST].x += .16f, r[B_HEAD] = {.62f, 0, .22f};
    r[B_ARM_L] = {-.35f, 0, .10f}, r[B_ARM_R] = {-.30f, 0, -.10f}, r[B_FORE_L] = {-.45f, 0, 0}, r[B_FORE_R] = {-.50f, 0, 0};
  }
  return j;
}
Joints apoyada(const Joints& j, const M4& m, V3 p, float yaw, float talla) {
  Joints o = j;
  const auto [s, c] = sinCos(yaw);
  auto back = [&](V3 v) { return V3{v.x * c - v.z * s, v.y, v.x * s + v.z * c}; };
  const V3 X = back(columna(m, 0)), Y = back(columna(m, 1)), Z = back(columna(m, 2)), cadera = back(m.pos() + columna(m, 1) * (.945f * talla) - p) * (1 / talla);
  o.r[B_PELVIS] = angulos(X, Y, Z);
  o.move = cadera - V3{0, .98f, 0} + Y * .035f;
  return o;
}
void acerca(Joints& a, const Joints& b) {
  auto junto = [](float v, float to) { return to + remainderf(v - to, 2 * PI); };
  for (int i = 0; i < B_COUNT; ++i) {
    const V3 &q = a.r[i], &o = b.r[i];
    const V3 u{junto(q.x, o.x), junto(q.y, o.y), junto(q.z, o.z)}, w{junto(PI - q.x, o.x), junto(q.y + PI, o.y), junto(q.z + PI, o.z)};   // cada giro se puede escribir de dos maneras
    a.r[i] = dot(u - o, u - o) <= dot(w - o, w - o) ? u : w;
  }
}
// ---- Estados -------------------------------------------------------------------------------------------------------------------
void Accidentado::pasa(CharState s) { st = s, t = 0, pasado |= 1u << (int)s; }
void Accidentado::lanza(const Joints& de, const M4& en, float talla, const Salida& s) {
  *this = Accidentado{};
  on = true, coche = s.coche, suceso = s.suceso, semilla_ = s.semilla, fuerza_ = s.fuerza;
  dir_ = norm(s.dir);
  Rng q(s.semilla * 31 + 7);
  fase_ = q.r(0, 2 * PI), ritmo_ = q.r(7, 11), lado_ = q.i(2) ? 1.f : -1.f;
  cuerpo.empieza(de, en, talla);
  cuerpo.empuja(s.v, {});
  if (s.retiene > 0) {                            // el salpicadero y el volante sujetan las piernas un instante: el tronco se adelanta
    static const struct { uint8_t m; float k; } R[] = {{M_PIE_I, .34f}, {M_PIE_D, .30f}, {M_RODILLA_I, .24f}, {M_RODILLA_D, .22f}, {M_CADERA_I, .08f}, {M_CADERA_D, .08f}};
    for (const auto& r : R) cuerpo.empujaMasa(r.m, dir_ * (-s.retiene * r.k));
  }
  fuera_ = coche < 0;
  pasa(CharState::ImpactReaction);
  j = de, m = en, p = en.pos(), yaw = atan2f(en.m[8], en.m[10]);
}
void Accidentado::elige(const Cuerpo::Contexto& c) {
  const M4 q = cuerpo.pelvis();
  const V3 v = cuerpo.velocidad(), w = cuerpo.giro(), d = norm(v + V3{1e-4f, 0, 0});
  const float frente = dot(d, columna(q, 2)), cabeza = dot(d, columna(q, 1)), lado = dot(d, columna(q, 0)), corre = len(v), gira = len(w);
  GroundHit g;
  const V3 o = cuerpo.centro();
  const float alto = c.col->ground(o.x, o.z, o.y + .5f, g) ? fmaxf(o.y - g.y - .2f, 0) : 1, queda = (v.y + sqrtf(fmaxf(v.y * v.y + 19.6f * alto, 0))) / 9.8f;   // segundos que va a estar en el aire
  float s[(int)Vuelo::Count];
  s[(int)Vuelo::Estirado] = 1.25f * fmaxf(cabeza, frente * .8f) * smooth(5, 12, corre) * (1 - .6f * smooth(3, 8, gira));
  s[(int)Vuelo::Molinete] = .95f * smooth(.35f, .85f, queda) * (1 - .4f * fabsf(lado)) + .15f;
  s[(int)Vuelo::Ovillo] = 1.35f * smooth(4.5f, 9, gira);
  s[(int)Vuelo::Protegido] = .55f + .5f * fmaxf(0, frente) * (1 - smooth(.3f, .8f, queda)) + .15f * smooth(1.2f, 2, fuerza_);
  s[(int)Vuelo::DeLado] = 1.35f * fabsf(lado);
  s[(int)Vuelo::DeEspaldas] = 1.35f * fmaxf(0, -frente);
  int best = 0;
  float top = -9;
  for (int i = 0; i < (int)Vuelo::Count; ++i) {
    s[i] += .30f * vi::hash01(semilla_ + (uint32_t)i * 77u, 0xA1) - ((Vuelo)i == ultimo ? .45f : 0);   // a igualdad, cada accidente lo suyo, y nunca el mismo dos veces seguidas porque si
    if (s[i] > top) top = s[i], best = i;
  }
  vuelo = ultimo = (Vuelo)best;
  if (vuelo == Vuelo::DeLado) lado_ = lado > 0 ? 1.f : -1.f;
}
Joints Accidentado::enVuelo() const { return vueloPose(vuelo, fase_ + total * ritmo_, clampf(.6f + .3f * fuerza_, .6f, 1.2f), lado_); }
void Accidentado::update(float dt, const Cuerpo::Contexto& ext) {
  if (!on) return;
  t += dt, total += dt;
  Cuerpo::Contexto c = ext;
  c.propio = fuera_ ? -1 : coche;
  const V3 o = cuerpo.centro(), v = cuerpo.velocidad();
  if (!fuera_) {                                  // mientras cruza la cabina no choca con ella
    const Vehicle& q = (*c.cars)[coche];
    if (q.mode == CarMode::None) fuera_ = true;
    else {
      Caja b[2];
      const int n = c.cars->cajas(q, b);
      int dentro = 0;
      for (int i = 0; i < M_TOTAL; ++i) for (int k = 0; k < n; ++k) {
        const V3 d = cuerpo.masa(i) - b[k].c;
        if (fabsf(dot(d, b[k].e[0])) < b[k].h.x + .10f && fabsf(dot(d, b[k].e[1])) < b[k].h.y + .10f && fabsf(dot(d, b[k].e[2])) < b[k].h.z + .10f) { ++dentro; break; }
      }
      if (st == CharState::ImpactReaction && (dentro <= 9 || t > .22f)) pasa(CharState::Ejection), elige(c);
      if (!dentro || total > .8f) fuera_ = true, c.propio = -1;
    }
  } else if (st == CharState::ImpactReaction && t > .05f) pasa(CharState::Ejection), elige(c);
  switch (st) {
    case CharState::ImpactReaction: {             // sentado, se va hacia delante o hacia donde lo lleve
      Joints q = jointsSeat(total, 0, true);
      q.move = {}, q.r[B_SPINE].x += .35f, q.r[B_HEAD].x += .3f;
      cuerpo.postura(q, coche >= 0 ? .55f : .25f);
      break;
    }
    case CharState::Ejection:
      cuerpo.postura(blend(jointsSeat(total, 0, true), enVuelo(), smooth(0, .22f, t)), .55f);
      if (cuerpo.apoya && fuera_) pasa(CharState::GroundContact);
      else if (fuera_ && t > .08f) pasa(CharState::Airborne);
      break;
    case CharState::Airborne: case CharState::Falling: {
      const M4 q = cuerpo.pelvis();
      GroundHit g;
      const float alto = c.col->ground(o.x, o.z, o.y + .5f, g) ? o.y - g.y : 9;
      const float frente = -columna(q, 2).y, costado = -columna(q, 0).y;   // que lado mira al suelo
      if (st == CharState::Airborne && v.y < .5f && alto + v.y * .30f - .45f < .45f) pasa(CharState::Falling);
      const float k = st == CharState::Falling ? smooth(0, .16f, t) : 0;
      cuerpo.postura(k > 0 ? blend(enVuelo(), caidaPose(frente, costado), k) : enVuelo(), mix(.62f, .72f, k));
      if (cuerpo.apoya || cuerpo.toque.coche >= 0) pasa(CharState::GroundContact);
      else if (t > 8) pasa(CharState::GroundContact);   // no deberia pasar: por si cae fuera del mapa
      break;
    }
    case CharState::GroundContact: {              // rueda protegiendose la cabeza mientras va deprisa; luego se queda sin fuerza
      corre_ = cuerpo.mueve;
      const float vivo = smooth(1.5f, 6, corre_);
      cuerpo.postura(blend(caidaPose(-columna(cuerpo.pelvis(), 2).y, 0), vueloPose(Vuelo::Protegido, fase_, .4f, lado_), .6f), .05f + .34f * vivo);
      quieto_ = corre_ < .45f ? quieto_ + dt : 0;
      cuerpo.escurre = !cuerpo.apoya && t > .5f;
      if ((quieto_ > .22f && cuerpo.apoya) || t > 6) pasa(CharState::Downed), cuerpo.escurre = false;
      else if (!cuerpo.apoya && t > .12f && v.y > 1.2f && corre_ > 5) pasa(CharState::Airborne);   // ha salido otra vez despedido
      break;
    }
    case CharState::Downed: {
      const V3 z = columna(cuerpo.pelvis(), 2);
      alza = z.y > .45f ? Alza::DeEspaldas : z.y < -.45f ? Alza::DeBruces : columna(cuerpo.pelvis(), 0).y < 0 ? Alza::PorLaIzquierda : Alza::PorLaDerecha;   // el costado que tiene debajo
      // Antes de levantarse se rehace: brazos y piernas van hacia la postura desde la que empieza
      const float k = smooth(reposo - .7f, reposo - .1f, t);
      Joints q = alzaPose(alza, 0);
      q.r[B_PELVIS] = {}, q.move = {};
      q.r[B_CHEST].x += .03f * sinF(total * 2.2f);  // respira
      cuerpo.postura(q, .04f + .30f * k);
      if (cuerpo.mueve > 2.5f && t > .1f) pasa(CharState::GroundContact);   // algo lo ha vuelto a mover
      else if (t >= reposo) {
        pasa(CharState::Recovery);
        cuerpo.dibujo(desde_, m);
        qDesde_ = deMatriz(m), oDesde_ = m.pos() + m.dir({0, .945f * cuerpo.talla(), 0});
        // Donde quedara de pie: bajo la cadera, mirando hacia donde mandan la cabeza o el pecho
        const M4 pv = cuerpo.pelvis();
        const V3 y = columna(pv, 1), zz = columna(pv, 2);
        yaw = alza == Alza::DeEspaldas ? atan2f(-y.x, -y.z) : alza == Alza::DeBruces ? atan2f(y.x, y.z) : atan2f(zz.x, zz.z);
        const Joints a = alzaPose(alza, 0);
        const auto [s, co] = sinCos(yaw);
        p = pv.pos() - V3{a.move.x * co + a.move.z * s, 0, a.move.z * co - a.move.x * s};
        c.col->push(p, .28f, 1.7f);
        GroundHit g;
        if (c.col->ground(p.x, p.z, pv.pos().y + .6f, g)) p.y = g.y;
        dura_ = alzaTiempo(alza) * clampf(.85f + .18f * fuerza_, .9f, 1.35f);
      }
      break;
    }
    case CharState::Recovery: case CharState::Standing: levanta(dt, c); return;
    default: break;
  }
  const float antes = cuerpo.mueve;
  if (st != CharState::Downed || antes > .02f || t < .3f || t > reposo - .7f) {   // tumbado e inmovil no cuesta nada
    Cuerpo::Contexto k = c;
    cuerpo.paso(dt, k);
  } else
    cuerpo.toque = {};
  cuerpo.dibujo(j, m);
  const M4 q = cuerpo.pelvis();
  float bajo = 1e9f;
  for (int i = 0; i < M_TOTAL; ++i) bajo = fminf(bajo, cuerpo.masa(i).y);
  p = {q.m[12], bajo - .07f, q.m[14]};
  const V3 z = columna(q, 2), y = columna(q, 1);
  yaw = fabsf(z.y) < .7f ? atan2f(z.x, z.z) : z.y > 0 ? atan2f(-y.x, -y.z) : atan2f(y.x, y.z);
}
void Accidentado::levanta(float dt, const Cuerpo::Contexto& c) {
  GroundHit g;
  g.n = {0, 1, 0};
  if (c.col->ground(p.x, p.z, p.y + .8f, g)) p.y += clampf(g.y - p.y, -dt * 6, dt * 6);
  const float h = cuerpo.talla(), k = st == CharState::Standing ? 1 : t / dura_;
  pie = alzaPose(alza, k);
  // La misma postura colgada de la cadera: asi se funde con la que ha dejado la fisica girando por el camino mas corto
  const M4 R = translate(p) * rotY(yaw), B = solvePose(pie).bone[B_PELVIS];
  M4 a = R * B;
  const V3 o = R.pos() + R.dir(V3{B.m[12], B.m[13], B.m[14]} * h);
  Joints q = pie;
  q.r[B_PELVIS] = {}, q.move = {};
  const float u = st == CharState::Standing ? 1 : smooth(0, .42f, t);
  if (u < 1) {
    const V3 cadera = o + a.dir({0, .945f * h, 0}), en = lerp(oDesde_, cadera, u);
    const Giro r = entre(qDesde_, deMatriz(a), u);
    Joints f = desde_;
    acerca(f, q);
    j = blend(f, q, u);
    m = matriz(r, {});
    m.m[12] = en.x - m.m[4] * .945f * h, m.m[13] = en.y - m.m[5] * .945f * h, m.m[14] = en.z - m.m[6] * .945f * h;
  } else {
    j = q, m = a;
    m.m[12] = o.x, m.m[13] = o.y, m.m[14] = o.z;
  }
  if (k < .8f) posado(j, m, h, p, g.n);
  cuerpo.toque = {};
  if (st == CharState::Recovery && t >= dura_) pasa(CharState::Standing);
}
}  // namespace gp4
