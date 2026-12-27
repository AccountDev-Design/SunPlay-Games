#include "game/vehicles/boarding.h"
#include "game/player/gestures.h"
namespace gp4 {
namespace {
constexpr float kOpen = 1.10f;                        // giro de la puerta abierta del todo (63 grados)
constexpr float kOpenT = .52f, kSitT = .86f, kShutT = .48f, kPushT = .40f, kMotoT = .92f, kBusT = 1.30f, kBusOpen = .32f;
constexpr float kRushIn = .60f, kRushOut = .60f;     // con prisa: fraccion del tiempo normal
float arc(float u) { return 4 * u * (1 - u); }
// Punto de la puerta a `back` de la bisagra y `out` hacia fuera, con la puerta abierta `d`
V3 onDoor(const Cabin& s, float d, float back, float out, float y) {
  const auto [sn, cs] = sinCos(d * kOpen);
  return {s.hx + back * sn + out * cs, y, s.za - back * cs + out * sn};
}
struct Stage {  // el cuerpo en el espacio del vehiculo
  V3 pelvis;    // y: altura de la pelvis
  float yaw;
  Joints j;
  V3 local(V3 q) const {
    const auto [sn, cs] = sinCos(-yaw);
    const float x = q.x - pelvis.x, z = q.z - pelvis.z;
    return {x * cs + z * sn, q.y, z * cs - x * sn};
  }
  void foot(int side, V3 at, float turn, float pitch) { rig::leg(j, side, {local(at), pitch, turn}); }
};
void sitting(const Cabin& s, Stage& b, float k) {  // manos de quien va sentado, con peso k
  if (k <= 0) return;
  const M4 ch = rig::chest(b.j);
  for (int h = 0; h < 2; ++h) {
    const float x = h ? -1.f : 1.f;
    const V3 at = s.drive ? V3{s.seat.x + .165f * x, s.seat.y + .29f, s.seat.z + .46f} : V3{s.seat.x + .15f * x, s.seat.y + .10f, s.seat.z + .30f};
    rig::arm(b.j, ch, h, b.local(at), .25f, k);
  }
}
}  // namespace
float cabinFloor(ModelKind k) {
  const float o = Vehicles::seatAt(k).y;
  return fminf((float)catalogue.doors(k).sill * .001f + .13f, .30f + o) - o;
}
Joints seated(float t, float steer, bool drive, float floor) {
  Joints j;
  j.move = {0, -.46f + .003f * sinF(t * 1.6f), 0};
  j.r[B_SPINE].x = -.17f, j.r[B_CHEST].x = -.06f + .015f * sinF(t * 1.6f);
  j.r[B_HEAD] = {.17f, drive ? .28f * steer + .10f * sinF(t * .5f) : .34f * sinF(t * .43f), 0};
  j.r[B_ARM_L] = {-.35f, 0, .08f}, j.r[B_ARM_R] = {-.35f, 0, -.08f}, j.r[B_FORE_L] = {-.95f, 0, -.2f}, j.r[B_FORE_R] = {-.95f, 0, .2f};
  const M4 ch = rig::chest(j);
  for (int h = 0; h < 2; ++h) {
    const float x = h ? -1.f : 1.f;
    if (drive) {
      const auto [s, c] = sinCos(-steer * 1.35f);  // las manos giran con el volante
      rig::arm(j, ch, h, {.165f * x * c, .81f + .165f * x * s, .46f - .05f * fabsf(s)}, .25f, 1);
    } else
      rig::arm(j, ch, h, {.15f * x, .62f, .30f}, .25f, 1);
    rig::leg(j, h, {{.115f * x, floor, drive ? .68f : .56f}, drive ? .42f : .05f, .06f * x});
  }
  return j;
}
Cabin cabin(const Vehicle& c, int seat) {
  Cabin s;
  const CarDims& D = Vehicles::dims(c.kind);
  const DoorCard& d = catalogue.doors(c.kind);
  s.drive = seat == 0;
  s.moto = c.kind == CarKind::Moto, s.bus = c.kind == CarKind::Bus;
  const V3 o = Vehicles::seatAt(c.kind);
  s.seat = {o.x, .52f + o.y, o.z};
  s.hx = (float)d.hx * .001f, s.belt = (float)d.belt * .001f, s.roof = (float)d.roof * .001f, s.floor = cabinFloor(c.kind) + o.y;
  if (s.moto) {
    s.seat = {0, .84f, seat ? -.62f : -.32f}, s.stand = {.44f, 0, s.seat.z + .08f}, s.floor = .34f, s.roof = 3;
    return s;
  }
  if (s.bus) {  // por la puerta de los pasajeros, a la derecha
    s.side = -1, s.door = seat ? 2 : 0;
    s.za = (float)(seat ? d.zc : d.za) * .001f, s.zb = (float)(seat ? d.zd : d.zb) * .001f;
    s.stand = {D.width * .5f + .5f, 0, (s.za + s.zb) * .5f};
    return s;
  }
  s.side = seat & 1 ? -1.f : 1.f;
  const bool back = seat >= 2 && d.rear();
  s.door = (back ? 2 : 0) + (seat & 1);
  s.za = (float)(back ? d.zc : d.za) * .001f, s.zb = (float)(back ? d.zd : d.zb) * .001f;
  if (back) s.seat.z = fmaxf(s.zb + .30f, -.95f);
  s.stand = {D.width * .5f + .42f, 0, s.zb - .10f};
  return s;
}
float boardTime(const Cabin& s, bool out, bool haste) {
  const float t = s.moto ? kMotoT : s.bus ? kBusT : out ? kOpenT - .08f + kSitT + kPushT : kOpenT + kSitT + kShutT;
  return haste ? (s.moto || s.bus ? t * .7f : out ? (kOpenT - .08f + kSitT) * kRushOut + .02f : (kOpenT + kSitT) * kRushIn) : t;  // con prisa no se cierra la puerta: ya lo hara el coche al arrancar
}
float seatedAt(const Cabin& s, bool out, bool haste) {
  if (s.moto || s.bus) return boardTime(s, out, haste);
  return ((out ? kOpenT - .08f : kOpenT) + kSitT) * (haste ? out ? kRushOut : kRushIn : 1);
}
void board(const Vehicle& c, const Cabin& s, bool out, float t, bool haste, Boarded& r) {
  Stage b;
  float door = 0;
  if (s.moto) {
    // Por la izquierda: agarra el manillar, pasa la pierna derecha por detras y se sienta
    float k = clampf(t / boardTime(s, out, haste), 0, 1);
    if (out) k = 1 - k;
    const float go = smooth(.12f, .85f, k), up = smooth(.10f, .78f, k), left = smooth(.80f, 1, k);
    b.yaw = 0;
    b.pelvis = {mix(s.stand.x, 0, go), mix(.95f, s.seat.y, go) + .05f * arc(go), mix(s.stand.z, s.seat.z, go)};
    b.j.move.y = b.pelvis.y - .98f;
    b.j.r[B_PELVIS] = {.28f * go, 0, .28f * arc(up)}, b.j.r[B_SPINE].x = .16f + .16f * arc(go), b.j.r[B_HEAD].x = -.32f * go;
    const M4 ch = rig::chest(b.j);
    const float hands = smooth(0, .16f, k);
    for (int h = 0; h < 2; ++h) rig::arm(b.j, ch, h, b.local({h ? -.30f : .30f, 1.02f, .26f}), .35f, hands);
    // Pie derecho: arriba y por detras del asiento
    const V3 a{s.stand.x - .11f, 0, s.stand.z - .05f}, m{.10f, .98f, s.seat.z - .52f}, e{-.20f, s.floor, -.02f};
    const V3 q = lerp(lerp(a, m, up), lerp(m, e, up), up);
    b.foot(1, {q.x, q.y + .22f * arc(up), q.z}, 0, -.5f * arc(up));
    const V3 l{s.stand.x + .09f, 0, s.stand.z + .06f}, p{.20f, s.floor, -.02f};
    b.foot(0, lerp(l, p, left) + V3{0, .04f * arc(left), 0}, 0, -.3f * arc(left));
  } else if (s.bus) {
    float k = clampf((t - kBusOpen) / (boardTime(s, out, haste) - kBusOpen), 0, 1);  // primero se desliza la puerta; luego pasa
    if (out) k = 1 - k;
    door = smooth(0, kBusOpen, t);
    const float in = smooth(.10f, 1, k);
    b.yaw = -PI / 2, b.pelvis = {mix(s.stand.x, s.hx - .75f, in), .95f + .62f * smooth(.25f, .95f, k), s.stand.z};
    b.j = idlePose(.7f, 0, false);
    b.j.r[B_SPINE].x += .22f * arc(in);
    b.j.move.y = b.pelvis.y - .98f;
    const float r1 = smooth(.12f, .46f, k), l1 = smooth(.42f, .80f, k), r2 = smooth(.72f, 1, k);
    b.foot(1, {mix(mix(s.stand.x, s.hx - .02f, r1), s.hx - .8f, r2), mix(.48f * r1, .62f, r2) + .12f * arc(r1), s.stand.z - .11f}, 0, 0);
    b.foot(0, {mix(s.stand.x, s.hx - .45f, l1), .62f * l1 + .14f * arc(l1), s.stand.z + .11f}, 0, 0);
  } else {
    const float open = out ? kOpenT - .08f : kOpenT, speed = haste ? out ? 1 / kRushOut : 1 / kRushIn : 1;
    const float T = t * speed, L = fmaxf(s.za - s.zb, .5f);
    const float k = out ? 1 - clampf((T - open) / kSitT, 0, 1) : clampf((T - open) / kSitT, 0, 1);  // 0 de pie .. 1 sentado
    const float tail = T - open - kSitT;
    if (out) door = tail > 0 ? 1 - smooth(.06f, kPushT - .06f, tail) : smooth(.10f, open, T);
    else door = tail > 0 ? 1 - smooth(.12f, kShutT - .06f, tail) : smooth(.16f, open, T);
    if (haste && tail > 0) door = 1;
    const float low = clampf((1.95f - s.roof) * 1.15f, .12f, .72f);  // cuanto hay que agachar la cabeza
    const float go = smooth(.10f, .82f, k), duck = arc(clampf((k - .04f) / .88f, 0, 1));
    const float back = !out && T < open ? .07f * smooth(.2f, open, T) : .07f * (1 - go);
    b.yaw = mix(-PI / 2, 0, smooth(.06f, .64f, k));
    b.pelvis = {mix(s.stand.x + back, s.seat.x, go), mix(.955f, s.seat.y, smooth(.16f, .88f, k)) + clampf(s.seat.y - .955f, 0, .5f) * .15f * duck, mix(s.stand.z, s.seat.z, smooth(.04f, .72f, k))};
    b.j = idlePose(.7f, 0, false);
    b.j.move = {0, b.pelvis.y - .98f, 0};
    auto& j = b.j.r;
    const float sit = smooth(.7f, 1, k), pull = !out && tail > 0 ? arc(clampf(tail / kShutT, 0, 1)) : out && T < open ? arc(clampf(T / open, 0, 1)) : 0;
    j[B_PELVIS] = {.30f * low * duck, 0, .16f * duck}, j[B_SPINE] = {mix(.02f + .75f * low * duck, -.17f, sit), 0, .12f * duck - .13f * pull}, j[B_CHEST] = {.40f * low * duck - .06f * sit, .16f * pull, -.10f * pull};
    j[B_HEAD] = {.05f + .25f * low * duck + .12f * sit, .45f * pull - .25f * duck, 0};
    const float reach = !out ? smooth(0, .15f, T) * (1 - smooth(.36f, .62f, k)) : (T < open || tail <= 0 ? 0.f : smooth(0, .10f, tail) * (1 - smooth(kPushT - .10f, kPushT, tail)));
    const float inner = !out ? smooth(0, .12f, tail) * (1 - smooth(kShutT - .12f, kShutT, tail)) : smooth(0, .12f, T) * smooth(.30f, .62f, k);
    sitting(s, b, smooth(.62f, .98f, k));
    const M4 ch = rig::chest(b.j);
    if (reach > 0) rig::arm(b.j, ch, 0, b.local(onDoor(s, door, L - .16f, .07f, s.belt - .10f + .16f * smooth(.1f, .5f, k))), .3f, reach);
    if (inner > 0) rig::arm(b.j, ch, 0, b.local(onDoor(s, door, L - .42f, -.20f, s.belt - .06f)), .4f, inner);
    // Primero entra el pie derecho, el de dentro; el izquierdo se queda en la calle hasta que esta sentado
    const float fr = smooth(.05f, .47f, k), fl = smooth(.54f, .95f, k), z = s.seat.z + (s.drive ? .68f : .56f);
    const V3 a0{s.stand.x + .02f, 0, s.stand.z + .115f}, a1{s.stand.x + .05f, 0, s.stand.z - .115f}, e0{s.seat.x + .115f, s.floor, z}, e1{s.seat.x - .115f, s.floor, z};
    auto path = [&](V3 a, V3 e, float u) {  // rodea el marco: antes de avanzar tiene que haber pasado el umbral
      const V3 m{mix(a.x, e.x, .72f), s.floor + .16f, mix(a.z, e.z, .30f)};
      return lerp(lerp(a, m, u), lerp(m, e, u), u) + V3{0, .10f * arc(u), 0};
    };
    b.foot(0, path(a0, e0, fl), mix(-PI / 2, 0, fl) - b.yaw, mix(0, s.drive ? .42f : .05f, fl) - .35f * arc(fl));
    b.foot(1, path(a1, e1, fr), mix(-PI / 2, 0, fr) - b.yaw, mix(0, s.drive ? .42f : .05f, fr) - .35f * arc(fr));
  }
  const M4 F = c.frame();
  if (s.side < 0) b.j = rig::mirror(b.j);
  r.p = F.point({s.side * b.pelvis.x, 0, b.pelvis.z}), r.yaw = c.yaw + s.side * b.yaw;
  r.p.y += c.bodyY * smooth(0, 1, 1 - fabsf(b.pelvis.x - s.seat.x) / .6f);
  r.j = b.j, r.door = door;
}
}  // namespace gp4
