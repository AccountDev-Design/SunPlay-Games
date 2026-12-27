// Atraco a un local: el protagonista exige, el dependiente decide. Mecanica de ficcion: se resuelve con el gesto de amenazar, el
// caracter de cada cual y el tiempo. Nada se explica con rotulos; se nota en lo que hacen los demas.
#include <algorithm>
#include <cstring>
#include "game/session.h"
namespace gp4 {
namespace {
float flat(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float turnTo(float yaw, float to, float k) { return yaw + clampf(remainderf(to - yaw, 2 * PI), -k, k); }
struct Till { const char* type; int lo, hi; float need, guard; };  // caja, segundos que tarda y cuanto vigilan
constexpr Till kTill[] = {{"market", 120, 260, 6.5f, .30f}, {"gas", 90, 210, 5.5f, .35f}, {"clothes", 180, 380, 7.f, .40f}, {"cafe", 70, 160, 5.f, .20f}, {"food", 110, 240, 6.f, .25f}, {"bar", 140, 300, 6.5f, .30f}, {"bank", 900, 1700, 11.f, 1.f}};
const Till* tillOf(const char* t) {
  for (const Till& k : kTill) if (!strcmp(k.type, t)) return &k;
  return nullptr;
}
}  // namespace
bool CrimeSystem::robbable(int poi) const { return poi >= 0 && !s_->onMission && tillOf(s_->poiType(poi)) && !cases.closed(poi, s_->weather.day(), s_->weather.hour()); }
Seen CrimeSystem::appearance() const {
  Seen q;
  q.hero = (uint8_t)s_->hero, q.outfit = s_->eco.wearing;
  const int pc = s_->player.car();
  if (pc >= 0 && s_->player.state != PState::Ride) {
    const Vehicle& c = s_->cars[pc];
    q.inCar = true, q.kind = (uint8_t)c.kind.k, q.model = c.kind.model, q.paint = c.paint, q.owned = c.garage >= 0, q.garage = c.garage;
  }
  return q;
}
bool CrimeSystem::refused() {
  const int poi = s_->inside();
  if (poi < 0 || !tillOf(s_->poiType(poi)) || !cases.grudge(poi, s_->weather.day())) return false;
  for (int i = 0; i < s_->nroom; ++i)
    if (Session::RoomPed& k = s_->room[i]; k.clerk) k.anim = (int8_t)Anim::Point, k.body.restart(Anim::Point), k.face.eye = 7;
  static const char* const L[2] = {"A usted no le vendo nada. Váyase de aquí.", "¿Otra vez usted? Ya sé quién es. ¡Fuera!"};
  refusal_ = L[poi & 1];  // la dice en el proximo paso
  return true;
}
void CrimeSystem::leaveTill() { heist_ = Heist{}; }
void CrimeSystem::ring(float in) {  // alguien ha dado el aviso: silencioso, solo se oye la radio
  if (heist_.alarm < 0) heist_.alarm = in;
}
void CrimeSystem::heist(float dt, const Input& in, bool control) {
  Session& S = *s_;
  Player& P = S.player;
  const int poi = S.inside();
  Heist& h = heist_;
  if (h.poi != poi) h = Heist{}, h.poi = poi;
  if (refusal_) say("Dependiente", refusal_), refusal_ = nullptr;
  int c = -1;
  for (int i = 0; i < S.nroom; ++i) if (S.room[i].clerk && !S.room[i].gone) c = i;
  const bool shop = robbable(poi) && c >= 0;
  const float cam = S.cam.yaw;
  bool facing = false;
  float d = 99;
  if (shop) {
    const V3 to = S.room[c].p - P.p;
    d = flat(S.room[c].p, P.p);
    facing = d < 5.2f && (to.x * sinF(cam) + to.z * cosF(cam)) > .86f * sqrtf(to.x * to.x + to.z * to.z);
  }
  P.gear = 0;
  const bool could = shop && control && P.state == PState::Foot && !holds() && h.st != Heist::Done;
  P.guard = could && in.on(A_BLOCK) && !P.busy();
  P.menace = P.guard && gear < G_PULSE;
  if (P.guard || h.st == Heist::Freeze || h.st == Heist::Fill) P.gear = gear;
  if (h.officers) enter(dt);
  if (h.alarm >= 0) h.since = h.alarm > 0 ? 0 : h.since + dt, h.alarm = fmaxf(0, h.alarm - dt);
  if (!shop) return;
  Session::RoomPed& k = S.room[c];
  const uint32_t dice = vi::hash((uint32_t)k.folk, (uint32_t)S.weather.day() * 3u + 1u);
  const float brave = S.crowd.folk.temper(k.folk, 1);
  const Till& T = *tillOf(S.poiType(poi));
  const bool press = P.guard && facing;
  h.t += dt;
  auto look = [&](float speed) { k.yaw = turnTo(k.yaw, atan2f(P.p.x - k.p.x, P.p.z - k.p.z), dt * speed); };
  switch (h.st) {
    case Heist::None:
      h.home = k.yaw;
      h.t = press ? h.t : 0;
      if (h.t < .38f) return;
      h.st = Heist::Freeze, h.t = 0;
      k.anim = (int8_t)Anim::HandsUp, k.body.restart(Anim::HandsUp), k.face.eye = 6;
      {
        const float force = gear == G_NONE ? .42f : gear == G_BATON ? .68f : .92f;
        h.stubborn = (float)(dice & 255) / 255 + brave * .45f > force + .25f;
        static const char* const Yes[4] = {"¡Tranquilo, tranquilo! ¡Lléveselo todo!", "¡No me haga nada, por favor!", "Está bien, está bien. Le abro la caja.", "¡Ya va, ya va! ¡No se ponga nervioso!"};
        static const char* const No[3] = {"¡De aquí no se lleva ni un peso!", "¡Fuera de mi negocio! ¡Ya avisé a la policía!", "¿Usted sabe quién es el dueño? ¡Lárguese!"};
        static const char* const Go[2][2] = {{"¡La caja! ¡Rápido!", "Abra la caja y nadie sale mal parado."}, {"Llene la bolsa. Ahora.", "Tranquilo todo el mundo. Solo quiero la caja."}};
        say(S.hero ? "Lucía" : "Jason", Go[S.hero][dice >> 8 & 1]);
        h.line = h.stubborn ? No[(dice >> 9 & 255) % 3] : Yes[dice >> 9 & 3];
        if (h.stubborn) ring(.4f), k.anim = (int8_t)Anim::Point;
        else if (brave * .7f + T.guard * .6f > (float)(dice >> 16 & 255) / 255) ring(1.5f + 4.f * (float)(dice >> 24 & 63) / 63);  // boton bajo el mostrador
      }
      cue.add(k.look.body & 1 ? Sfx::Gasp1 : Sfx::Gasp0, k.p, .9f);
      for (int i = 0; i < S.nroom; ++i) {  // los clientes: unos se agachan, otros salen corriendo y avisan
        Session::RoomPed& q = S.room[i];
        if (i == c || q.gone || q.cop) continue;
        const float w = q.folk >= 0 ? S.crowd.folk.temper(q.folk, 1) : .5f;
        q.face.eye = 6;
        if (q.sit) continue;
        if (w > .45f && flat(q.p, {0, 0, S.col.room.d->d / 2}) < flat(P.p, {0, 0, S.col.room.d->d / 2}) + 1.5f) q.runs = true;
        else q.anim = (int8_t)(w > .3f ? Anim::HandsUp : Anim::Cower);
      }
      ++stats.heists;
      break;
    case Heist::Freeze:
      look(6);
      if (h.t > 1.1f && h.line) say("Dependiente", h.line), h.line = nullptr;
      if (h.t < 1.7f) break;
      if (h.stubborn) {
        k.anim = (int8_t)(fmodf(h.t, 3) < 1.6f ? Anim::Point : Anim::HandsUp);
        h.press += press && gear >= G_BATON ? dt : -dt * .5f, h.press = fmaxf(0, h.press);
        if (h.press > 3.2f) h.stubborn = false;  // al final cede
        else if (h.t > 16) h.st = Heist::Done, k.anim = (int8_t)Anim::Cower;
        break;
      }
      h.st = Heist::Fill, h.t = 0, h.idle = 0;
      k.anim = (int8_t)Anim::Bag, k.yaw = h.home;
      break;
    case Heist::Fill:
      if (press) h.filled += dt, h.idle = 0;
      else h.idle += dt;
      if (h.idle > 1.6f) {  // si deja de presionar, el dependiente para y avisa
        k.anim = (int8_t)Anim::HandsUp, look(4), ring(.2f);
        if (h.idle > 9) h.st = Heist::Done, k.anim = (int8_t)Anim::Cower;
      } else
        k.anim = (int8_t)Anim::Bag;
      if (h.filled < T.need) break;
      h.st = Heist::Hand, h.t = 0;
      break;
    case Heist::Hand: {  // deja la bolsa en el mostrador
      look(7);
      if (k.anim != (int8_t)Anim::Give) k.anim = (int8_t)Anim::Give, k.body.restart(Anim::Give), h.t = 0;
      if (h.t > .9f) h.ready = true, k.anim = (int8_t)Anim::HandsUp;
      if (h.t > 25) h.st = Heist::Done;
      const V3 till = counter();
      if (!h.ready || P.state != PState::Foot || flat(till, P.p) > 1.35f || P.busy()) break;
      if (!h.taking) {
        h.taking = true;
        P.yaw = atan2f(k.p.x - P.p.x, k.p.z - P.p.z), P.act(Anim::Use);
        h.t = 0;
        break;
      }
      break;
    }
    case Heist::Done:
      if (h.t > 2.5f && k.anim != (int8_t)Anim::Cower && k.anim != (int8_t)Anim::Phone) k.anim = (int8_t)(brave > .5f ? Anim::Phone : Anim::Cower);
      if (k.anim == (int8_t)Anim::Phone) ring(3);
      break;
  }
  if (h.taking && h.st == Heist::Hand && P.acting() == Anim::Use && P.actTime() > .36f) {  // la mano llega a la bolsa
    const float r = (float)(dice >> 4 & 1023) / 1023;
    const int cash = (int)(mix((float)T.lo, (float)T.hi, r) * cases.till(poi, S.weather.day()));
    S.eco.earn(cash), S.eco.haul += cash, S.eco.haulT = 240;
    P.bag = true, h.cash = cash, h.st = Heist::Done, h.t = 0;
    stats.heistCash += cash, ++stats.robberies;
    cue.add(Sfx::Pickup, P.p, .9f, .8f);
    k.anim = (int8_t)Anim::HandsUp;
    cases.robbed(poi, S.weather.day());
    if (k.folk >= 0) S.crowd.folk.remember(k.folk, Memory::Robbed, S.weather.day());
  }
  // Una camara lo graba todo y el dependiente describe la ropa
  if (h.st == Heist::Done && !h.filed && h.cash) file(poi);
}
V3 CrimeSystem::counter() const {
  for (uint32_t i = 0; s_->col.room.d && i < s_->col.room.d->nspot; ++i)
    if (const InteriorSpot& q = s_->col.room.spot[i]; q.use == USE_COUNTER) return {q.x, 0, q.z};
  return {0, 0, 0};
}
void CrimeSystem::file(int poi) {
  heist_.filed = true;
  const WPoi& q = s_->poi(poi);
  cases.report(Crime::Robbery, q.x, q.z, poi, appearance(), CLUE_CLOTHES | CLUE_CAMERA, clock(), !strcmp(s_->poiType(poi), "bank") ? 1.6f : 1);
}
float CrimeSystem::clock() const { return (float)s_->weather.day() * 24 + s_->weather.hour(); }
// Segundos que tarda la primera patrulla en llegar a un local
float CrimeSystem::response(int poi) const {
  static const float Z[WZ_COUNT] = {11, 10, 15, 19, 12, 17, 28, 32, 24, 25};
  const WPoi& q = s_->poi(poi);
  return Z[s_->world->zoneAt(q.x, q.z)];
}
// Los agentes entran en el local si se queda dentro demasiado tiempo
void CrimeSystem::enter(float dt) {
  Session& S = *s_;
  Player& P = S.player;
  Heist& h = heist_;
  const float dz = S.col.room.d->d / 2;
  int near = -1;
  float nd = 9;
  for (int i = 0; i < S.nroom; ++i) {
    Session::RoomPed& q = S.room[i];
    if (!q.cop) continue;
    const float d = flat(q.p, P.p);
    if (d < nd) nd = d, near = i;
    const float want = arrest != Arrest::None ? (h.cuffer == i ? .62f : 2.4f) : h.cuffer < 0 || h.cuffer == i ? .9f : 2.0f;
    q.yaw = turnTo(q.yaw, atan2f(P.p.x - q.p.x, P.p.z - q.p.z), dt * 7);
    if (d > want + .15f) {
      const V3 u = norm(V3{P.p.x - q.p.x, 0, P.p.z - q.p.z} + V3{1e-4f, 0, 0});
      q.p = q.p + u * fminf(d - want, dt * (arrest != Arrest::None ? 1.6f : 3.3f));
      S.col.push(q.p, .24f, 1.7f);
      q.anim = (int8_t)Anim::Move;
    } else
      q.anim = (int8_t)(arrest == Arrest::Cuff && h.cuffer == i ? Anim::Cuffing : gear ? Anim::Aim : Anim::Guard);
  }
  (void)dz;
  if (near < 0) return;
  if (arrest == Arrest::None) {
    if (nd < 1.25f && P.state == PState::Foot) {
      h.hold += dt * (P.speed() < 1 ? 1.4f : .7f);
      if (h.hold > .7f) {
        arrest = Arrest::Approach, arrestT_ = 0, step_ = 0, h.cuffer = near;
        P.hold(Anim::HandsUp, P.yaw);
        say("Policía", "Queda bajo arresto. Las manos arriba.");
      }
    } else
      h.hold = fmaxf(0, h.hold - dt);
    return;
  }
  arrestT_ += dt;
  if (arrest == Arrest::Approach && arrestT_ > 1.2f) arrest = Arrest::Cuff, arrestT_ = 0;
  else if (arrest == Arrest::Cuff) {
    if (!step_ && arrestT_ > .55f) step_ = 1, P.hold(Anim::Cuffed, P.yaw), cue.add(Sfx::Cuffs, P.p, 1);
    if (arrestT_ > 2.4f) arrest = Arrest::Taken, arrestT_ = 0, ++stats.arrests, say("Policía", "Central, lo tenemos. Vamos para la comisaría.");
  } else if (arrest == Arrest::Taken && arrestT_ > 2.2f)
    busted = true;
}
void CrimeSystem::stormIn() {  // dos agentes cruzan la puerta
  Session& S = *s_;
  if (heist_.officers || S.nroom > 6) return;
  const float dz = S.col.room.d->d / 2;
  for (int k = 0; k < 2; ++k) {
    const int i = S.addRoom(officerLook((uint32_t)(40 + rng_.i(120)), false), {k ? .7f : -.7f, 0, dz - .5f - .5f * (float)k}, PI, false, "Policía");
    if (i < 0) continue;
    S.room[i].cop = true, S.room[i].anim = (int8_t)Anim::Move, S.room[i].hand = G_BATON;
    ++heist_.officers;
  }
  if (heist_.officers) say("Policía", "¡Alto a la policía!"), cue.add(Sfx::Whistle, S.player.p, .8f);
}
// Al salir a la calle: si alguien dio el aviso ya vienen, o ya estan en la puerta; si no, avisa el dependiente en cuanto puede
void CrimeSystem::leftShop(int poi) {
  const Heist h = heist_;
  heist_ = Heist{};
  if (h.poi != poi || h.st == Heist::None) return;
  const WPoi& q = s_->poi(poi);
  const bool bank = !strcmp(s_->poiType(poi), "bank");
  if (!h.filed) cases.report(Crime::Robbery, q.x, q.z, poi, appearance(), CLUE_CLOTHES | CLUE_CAMERA, clock(), .5f), cases.robbed(poi, s_->weather.day());
  late_ = {{q.x, q.y, q.z}, h.alarm == 0 ? 0.f : 6.f, bank ? 1.6f : h.cash ? 1.f : .7f, true};
  if (h.alarm == 0 && h.since > response(poi) - 2) calls(), police.await(poi, bank ? 2 : 1);
}
}  // namespace gp4
