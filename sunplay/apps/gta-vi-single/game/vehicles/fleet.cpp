#include "game/vehicles/fleet.h"
#include <cstdio>
#include <cstring>
#include "../../src/materiales.h"
namespace gp4 {
Catalogue catalogue;
static const CarTune kClass[(int)CarKind::Count] = {
    {"Sedán", 1400, 4.2f, 50, 9.0f, .95f, .60f, 1.0f, 9500, 50, 4},     {"Compacto", 1150, 3.9f, 45, 9.0f, .95f, .64f, 1.0f, 6500, 42, 4},
    {"Todoterreno", 2000, 3.9f, 46, 8.5f, .90f, .58f, 1.35f, 16000, 70, 4}, {"Camioneta", 2100, 3.7f, 45, 8.0f, .87f, .56f, 1.4f, 14000, 75, 2},
    {"Taxi", 1500, 4.0f, 47, 9.0f, .93f, .60f, 1.1f, 0, 55, 4},          {"Cupé", 1350, 5.4f, 56, 10.f, 1.05f, .57f, .75f, 26000, 60, 2},
    {"Patrulla", 1600, 5.6f, 60, 10.f, 1.05f, .60f, .8f, 0, 65, 4},      {"Furgoneta", 2300, 3.0f, 38, 7.5f, .82f, .56f, 1.3f, 12000, 70, 2},
    {"Ambulancia", 2700, 3.8f, 44, 8.0f, .85f, .56f, 1.3f, 0, 75, 2},    {"Autobús", 10500, 1.7f, 25, 5.5f, .72f, .66f, 1.2f, 0, 200, 20},
    {"Camión", 8200, 2.0f, 28, 5.5f, .72f, .60f, 1.2f, 22000, 180, 2},   {"Moto", 220, 6.6f, 58, 9.5f, 1.0f, .55f, .8f, 7000, 16, 1}};
const CarTune& carTune(ModelKind k) { return k.model < kModels && catalogue.tune ? catalogue.tune[k.model] : kClass[(int)k.k]; }
bool Catalogue::begin(const Assets* common) {
  const uint8_t* e = (const uint8_t*)common->extra();
  if (!e || ((const vi::Extra*)e)->magic != vi::kExtraMagic) return false;
  static_assert(sizeof(Card) == 32, "Card");
  card = (const Card*)(e + ((sizeof(vi::Extra) + 3) & ~(size_t)3));
  door = (const DoorCard*)(card + kModels);
  names = (const char*)(door + (int)CarKind::Count + kModels);
  if (!tune) tune = (CarTune*)bigAlloc(sizeof(CarTune) * kModels);
  if (!tune) return false;
  // Caracter de cada modelo: el volumen da la masa, y de ahi salen la aceleracion, la frenada y el balanceo.
  for (int i = 0; i < kModels; ++i) {
    const Card& c = card[i];
    const CarDims d = c.dims, b = carDims((CarKind)c.kind);
    CarTune t = kClass[c.kind];
    const uint32_t h = vi::hash((uint32_t)i, 0x51);
    const float vol = clampf(d.length * d.width * d.height / (b.length * b.width * b.height), .55f, 1.8f), r = (float)(h & 255) / 255 - .5f, q = (float)(h >> 8 & 255) / 255 - .5f;
    t.name = names + c.name;
    t.mass *= mix(1, vol, .8f);
    t.accel *= clampf(1.18f - .18f * vol + r * .30f, .72f, 1.32f);
    t.vmax *= clampf(1 + q * .20f - (vol - 1) * .08f, .84f, 1.16f);
    t.brake *= 1 - (vol - 1) * .12f + q * .06f;
    t.grip *= clampf(1 - (d.height - b.height) * .10f + r * .06f, .86f, 1.1f);
    t.soft *= clampf(1 + (float)(h >> 16 & 255) / 255 * .5f - .2f, .7f, 1.4f);
    t.price = roundf(t.price * clampf(vol * (1 + r * .8f), .5f, 2.f) / 100) * 100;
    tune[i] = t;
  }
  return true;
}
const char* Catalogue::name(ModelKind k) const { return carTune(k).name; }

bool Fleet::begin(const WorldData* w, const Lanes* l) {
  w_ = w, l_ = l;
  if (w->nfleet != kCars) return false;
  if (!car) car = (Car*)bigAlloc(sizeof(Car) * kCars);
  if (!car) return false;
  reset();
  return true;
}
const char* Fleet::plateText(int i, char (&b)[12]) const {
  const uint32_t p = plate(i);
  snprintf(b, sizeof b, "%c%c%c %03u", 'A' + (int)(p % 26), 'A' + (int)(p / 26 % 26), 'A' + (int)(p / 676 % 26), (unsigned)(p / 17576 % 1000));
  return b;
}
int Fleet::driver(int i) const { return (int)(vi::hash((uint32_t)i, 0xD1) % (uint32_t)w_->nfolk); }
void Fleet::home(int i) {
  const WCar& f = w_->fleet[i];
  Car& c = car[i];
  c = Car{};
  const uint32_t h = vi::hash(f.plate, 5);
  c.health = (uint8_t)(h % 9 ? 100 : 72 + h / 9 % 20), c.fuel = (uint8_t)(90 + h / 97 % 160), c.paint = f.paint, c.zone = f.zone, c.slot = -1, c.lane = -1;
  if (f.moving) {
    const WEdge& E = w_->edge[f.at];
    const int dir = E.oneway ? 0 : f.dir & 1;
    const Lane l = Lanes::make(f.at, dir, E.lanes > 1 ? (int)(h >> 20 & 1) : 0);
    toLight(i, l, clampf(dir ? E.len - E.trimB - f.s : f.s - E.trimA, 1, l_->length(l) - 1), E.speed * .8f);
  } else {
    const WSpot& q = w_->spot[f.at];
    c.st = St::Parked, c.x = q.x, c.y = q.y, c.z = q.z, c.yaw = q.yaw;
  }
}
void Fleet::reset() {
  for (int i = 0; i < kCars; ++i) home(i);
  nnear = 0, at_ = 0, day_ = -1, owed_ = 0, rng_ = Rng(71);
}
void Fleet::toLight(int i, Lane l, float s, float v) {
  Car& c = car[i];
  c.st = St::Light, c.slot = -1, c.lane = l, c.s = s, c.v = v;
  const V3 p = l_->at(l, s, l_->offset(l));
  c.x = p.x, c.y = p.y, c.z = p.z;
}
void Fleet::leave(int i, V3 p, float yaw, float health, float fuel, uint8_t paint) {
  Car& c = car[i];
  c.st = St::Left, c.slot = -1, c.x = p.x, c.y = p.y, c.z = p.z, c.yaw = yaw, c.health = (uint8_t)clampf(health, 0, 100), c.fuel = (uint8_t)clampf(fuel * 255, 0, 255), c.paint = paint, c.used = 1;
}
// Circula sin fisica: avanza por su carril y, al acabarlo, elige salida. No se aleja de su barrio mas de lo que toca.
void Fleet::drive(int i, float dt) {
  Car& c = car[i];
  c.s += c.v * dt;
  for (int k = 0; k < 4 && c.s >= l_->length(c.lane); ++k) {
    c.s -= l_->length(c.lane);
    Lane o[8];
    const int n = l_->outgoing(c.lane, o, 8);
    if (n <= 0) { c.lane = (Lane)(l_->E(c.lane).oneway ? c.lane : c.lane ^ 2); break; }
    const WEdge& H = w_->edge[w_->fleet[i].at < w_->nedge && w_->fleet[i].moving ? w_->fleet[i].at : Lanes::edge(c.lane)];
    const WNode& h = w_->node[H.a];
    const bool road = c.zone == 4;
    const float far = road ? 1500.f : 520.f, dx = c.x - h.x, dz = c.z - h.z, away = dx * dx + dz * dz;
    float best = -1;
    int pick = 0;
    for (int q = 0; q < n; ++q) {
      const WNode& e = w_->node[l_->endNode(o[q])];
      float g = rng_.r(.2f, 1);
      if (w_->air(Lanes::edge(o[q])) != road) g *= road ? .25f : .12f;
      if (away > far * far && (e.x - h.x) * (e.x - h.x) + (e.z - h.z) * (e.z - h.z) < away) g += .8f;
      if (g > best) best = g, pick = q;
    }
    c.lane = o[pick];
    c.v = l_->E(c.lane).speed * (.72f + .2f * rng_.f());
  }
  const V3 p = l_->at(c.lane, fminf(c.s, l_->length(c.lane)), l_->offset(c.lane));
  c.x = p.x, c.y = p.y, c.z = p.z;
}
void Fleet::update(float dt, float hour, int day) {
  if (day != day_) {
    if (day_ >= 0)
      for (int i = 0; i < kCars; ++i) {
        Car& c = car[i];
        if (c.st == St::Workshop && (c.days ? --c.days : 0) == 0) home(i);  // vuelve del taller
      }
    day_ = day;
  }
  const int kTurns = turns;
  // De madrugada hay menos prisa: los que circulan van mas despacio y casi no se cruzan con el jugador (densidad del trafico)
  const float k = hour < 5 ? .8f : 1;
  owed_ += dt;
  for (int i = at_; i < kCars; i += kTurns)
    if (car[i].st == St::Light) drive(i, owed_ * kTurns * k);
  owed_ = 0;
  if (++at_ >= kTurns) at_ = 0;
}
void Fleet::look(V3 e) {
  float d[kNear];
  nnear = 0;
  constexpr float R = 150;
  for (int i = 0; i < kCars; ++i) {
    const Car& c = car[i];
    if (c.st != St::Parked && c.st != St::Left) continue;
    const float x = c.x - e.x, z = c.z - e.z;
    if (x > R || x < -R || z > R || z < -R) continue;
    const float q = x * x + z * z;
    if (q > R * R || (nnear == kNear && q >= d[kNear - 1])) continue;
    int k = nnear < kNear ? nnear++ : kNear - 1;
    while (k > 0 && d[k - 1] > q) d[k] = d[k - 1], near[k] = near[k - 1], --k;
    d[k] = q, near[k] = (int16_t)i;
  }
}
int Fleet::pick(V3 at, int zone, V3 focus, float keep, uint32_t dice) const {
  // El encargo reparte por barrios: 0 Downtown, 1 Residential, 2 Suburban, 3 Financial, 4 autopistas, 5 Vice Beach, 6 Industrial, 7 aeropuerto, 8 bosque y sierra, 9 rurales
  static const int8_t Z[WZ_COUNT][3] = {{0, 3, 1}, {3, 0, 1}, {1, 2, 0}, {2, 1, 9}, {5, 1, 0}, {6, 7, 1}, {8, 9, 2}, {8, 9, 2}, {5, 9, 6}, {9, 8, 2}};
  int best = -1;
  float bd = 1e12f;
  for (int n = 0; n < kCars; ++n) {
    const int i = (int)((dice + (uint32_t)n) % kCars);
    const Car& c = car[i];
    if (c.st != St::Light) continue;
    const float dx = c.x - at.x, dz = c.z - at.z, fx = c.x - focus.x, fz = c.z - focus.z;
    float d = dx * dx + dz * dz;
    if (d > 90 * 90 && fx * fx + fz * fz < keep * keep) continue;  // ya esta por aqui: su turno llegara
    const int z = c.zone;
    if (zone < 0) d *= z == 4 ? .2f : 1;                            // autopista
    else d *= z == Z[zone][0] ? .16f : z == Z[zone][1] ? .5f : z == Z[zone][2] ? 1.f : z == 4 ? 6.f : 3.f;
    if (d < bd) bd = d, best = i;
  }
  return best;
}
void Fleet::count() {
  stats = Stats{};
  for (int i = 0; i < kCars; ++i) ++(car[i].st == St::Light ? stats.light : car[i].st == St::Active ? stats.active : car[i].st == St::Workshop ? stats.shop : stats.parked);
}
int Fleet::save(Saved* o, int max) const {
  int n = 0;
  for (int i = 0; i < kCars && n < max; ++i) {
    const Car& c = car[i];
    if (c.st != St::Left && c.st != St::Workshop) continue;
    o[n++] = {(uint16_t)i, (uint8_t)c.st, c.health, c.fuel, c.paint, (int16_t)(c.yaw * 5000), c.x, c.y, c.z};
  }
  return n;
}
void Fleet::restore(const Saved* in, int n) {
  for (int k = 0; k < n; ++k) {
    const Saved& q = in[k];
    if (q.id >= kCars) continue;
    if (q.st == (uint8_t)St::Workshop) { wreck(q.id); continue; }
    if (!(q.x >= 0 && q.x <= kWorldW && q.z >= 0 && q.z <= kWorldD && q.y > -20 && q.y < 400)) continue;
    leave(q.id, {q.x, q.y, q.z}, (float)q.yaw / 5000, q.health, (float)q.fuel / 255, q.paint & 15);
  }
}
}  // namespace gp4
