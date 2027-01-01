#include "game/vehicles/fleet.h"
#include <algorithm>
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
// Caracter de cada modelo: el volumen da la masa, y de ahi salen la aceleracion, la frenada y el balanceo. Se calcula al vuelo y se guardan
// los ultimos: con 3.500 modelos, la tabla entera ocuparia 150 KB y a la vez solo se usan unos cincuenta.
const CarTune& Catalogue::tune(int i) {
  const uint8_t at = where_[i];
  if (at < kTunes && owner_[at] == i) return pool_[at];
  const int k = next_;
  next_ = (next_ + 1) % kTunes, where_[i] = (uint8_t)k, owner_[k] = (int16_t)i;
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
  return pool_[k] = t;
}
const CarTune& carTune(ModelKind k) { return k.model < kModels && catalogue.card ? catalogue.tune(k.model) : kClass[(int)k.k]; }
bool Catalogue::begin(const Assets* common) {
  const uint8_t* e = (const uint8_t*)common->extra();
  if (!e || ((const vi::Extra*)e)->magic != vi::kExtraMagic) return false;
  static_assert(sizeof(Card) == 40, "Card");
  card = (const Card*)(e + ((sizeof(vi::Extra) + 3) & ~(size_t)3));
  door = (const DoorCard*)(card + kModels);
  names = (const char*)(door + (int)CarKind::Count + kModels);
  if (!where_) where_ = (uint8_t*)bigAlloc(kModels), owner_ = (int16_t*)bigAlloc(kTunes * 2), pool_ = (CarTune*)bigAlloc(sizeof(CarTune) * kTunes);
  if (!where_ || !owner_ || !pool_) return false;
  memset(where_, 255, kModels), memset(owner_, 255, kTunes * 2);
  next_ = 0;
  return true;
}
const char* Catalogue::name(ModelKind k) const { return carTune(k).name; }

bool Fleet::begin(WorldData* w, const Lanes* l) {
  w_ = w, l_ = l;
  if (w->nfleet != kCars) return false;
  constexpr int kCells = kTorus * kTorus;
  if (!car) car = (Car*)bigAlloc(sizeof(Car) * kCars), parkOf_ = (uint16_t*)bigAlloc((kCells + 1) * 2), parkIdx_ = (uint16_t*)bigAlloc(kCars * 2);
  if (!car || !parkOf_ || !parkIdx_) return false;
  for (int i = 0; i < kCars; ++i) {
    const WCar& f = w->fleet[i];
    if (f.model >= kModels || f.driver >= w->nfolk) return false;
  }
  int n = 0;
  for (int k = 0; k < kCells; ++k) {             // por casillas, y dentro de cada una en el orden de sus plazas
    parkOf_[k] = (uint16_t)n;
    for (int i = 0; i < kCars; ++i) if (!w->fleet[i].moving && w->fleet[i].at >> 10 == k) parkIdx_[n++] = (uint16_t)i;
  }
  parkOf_[kCells] = (uint16_t)n;
  w->use(this);
  reset();
  return true;
}
// Plaza de un coche si su sector esta cargado
static int spotOf(const WorldData& w, const WCar& f, V3 here) {
  const int c = f.at >> 10, k = f.at & 1023;
  for (int p = 0; p < WorldData::kPages; ++p) {
    const vi::Page& P = vi::mundo->slot(p);
    if (P.sector >= 0 && (P.sector / kBigX % kTorus) * kTorus + P.sector % kBigX % kTorus == c) return k < P.nspot && k < WorldData::kSp ? p * WorldData::kSp + k : -1;
  }
  (void)w, (void)here;
  return -1;
}
void Fleet::pageIn(int slot) {
  const int c = cellOf(vi::mundo->slot(slot).sector);
  for (int k = parkOf_[c]; k < parkOf_[c + 1]; ++k) if (const int i = parkIdx_[k]; car[i].st == St::Garage || car[i].st == St::Parked) home(i);
}
void Fleet::pageOut(int slot) {
  const vi::Page& P = vi::mundo->slot(slot);
  const int c = cellOf(P.sector);
  for (int k = parkOf_[c]; k < parkOf_[c + 1]; ++k) if (Car& q = car[parkIdx_[k]]; q.st == St::Parked) q.st = St::Garage;
  for (int k = 0; k < nvisit_;) { const Car& q = car[visit_[k].id]; if (q.st == St::Parked && q.x >= P.X && q.z >= P.Z && q.x < P.X + kBigSize && q.z < P.Z + kBigSize) home(visit_[k].id), visit_[k] = visit_[--nvisit_]; else ++k; }
  for (int i = 0; i < kCars; ++i) if (car[i].st == St::Light && car[i].lane >= 0 && Lanes::edge(car[i].lane) / WorldData::kE == slot) home(i);
  nnear = 0, lookN_ = 0;
}
const char* Fleet::plateText(int i, char (&b)[12]) const {
  const uint32_t p = plate(i);
  snprintf(b, sizeof b, "%c%c%c %03u", 'A' + (int)(p % 26), 'A' + (int)(p / 26 % 26), 'A' + (int)(p / 676 % 26), (unsigned)(p / 17576 % 1000));
  return b;
}
V3 Fleet::base(int i) const {
  const WCar& f = w_->fleet[i];
  if (f.moving) return torusPoint(f.at, here_);
  if (const int s = spotOf(*w_, f, here_); s >= 0) return {w_->spot[s].x, w_->spot[s].y, w_->spot[s].z};
  return torusPoint((uint16_t)(((f.at >> 10) % kTorus * 32 + 16) | ((f.at >> 10) / kTorus * 32 + 16) << 8), here_);
}
void Fleet::home(int i) {
  const WCar& f = w_->fleet[i];
  Car& c = car[i];
  release(i);
  c = Car{};
  const uint32_t h = vi::hash(f.plate, 5);
  c.health = (uint8_t)(h % 9 ? 100 : 72 + h / 9 % 20), c.fuel = (uint8_t)(90 + h / 97 % 160), c.paint = f.paint, c.zone = f.zone, c.slot = -1, c.lane = -1;
  const V3 b = base(i);
  const int spot = f.moving ? -1 : spotOf(*w_, f, here_);
  c.st = spot < 0 ? St::Garage : St::Parked, c.x = b.x, c.y = b.y, c.z = b.z, c.yaw = spot < 0 ? 0 : w_->spot[spot].yaw;
}
void Fleet::reset() {
  if (vida) for (int i = 0; i < kCars; ++i) release(i);
  for (int i = 0; i < kCars; ++i) car[i].st = St::Garage, home(i);
  lookN_ = 0, lookAt_ = {-1e6f, 0, 0};
  nnear = nleft_ = nvisit_ = 0, at_ = round_ = plan_ = 0, day_ = -1, clock_ = 0, rng_ = Rng(71);
}
void Fleet::settle() {
  if (vida) for (int i = 0; i < kCars; ++i) outing(i, here_, true);
}
// Quien necesita el coche sale por su calle; quien ya no, vuelve a su plaza o a su garaje. Lo que esta a la vista no se toca: los
// aparcados cerca del jugador se los llevan sus duenos andando (Crowd), y los que circulan cerca ya son de Traffic.
bool Fleet::outing(int i, V3 focus, bool all) {
  Car& c = car[i];
  const WCar& f = w_->fleet[i];
  Vida& v = vida[f.driver];
  if (c.st == St::Garage || c.st == St::Parked) {
    if (!v.quiere || v.busy || v.cuerpo) return false;
    if (!all) { const float x = c.x - focus.x, z = c.z - focus.z; if (x * x + z * z < 230 * 230) return false; }
    Lane l;
    float s;
    const V3 b = base(i);
    if (!vi::mundo->loaded(b.x, b.z) || (l = l_->nearest(b, 60, &s)) < 0) return false;   // vive lejos: sale cuando haga falta alguien por aqui (pick)
    if (l_->E(l).lanes > 1) l = (Lane)((l & ~1) | (int)(f.plate >> 20 & 1));
    const uint8_t health = c.health, fuel = c.fuel, paint = c.paint;
    toLight(i, l, clampf(s, 1, fmaxf(1, l_->length(l) - 1)), l_->E(l).speed * .8f);
    c.health = health, c.fuel = fuel, c.paint = paint;
    return true;
  }
  if (c.st == St::Light && !v.quiere && !c.guia) {
    if (!f.moving && !all) { const V3 b = base(i); const float x = b.x - focus.x, z = b.z - focus.z; if (x * x + z * z < 230 * 230) return false; }   // apareceria aparcado delante
    const uint8_t health = c.health, golpes = c.golpes;
    home(i);
    c.health = health, c.golpes = golpes;
    return true;
  }
  return false;
}
void Fleet::toLight(int i, Lane l, float s, float v) {
  Car& c = car[i];
  c.st = St::Light, c.slot = -1, c.guia = 0, c.lane = l, c.s = s, c.v = v, c.tick = (uint16_t)(int)(clock_ * 16);
  if (vida) vida[driver(i)].busy = (uint8_t)Busy::Wheel;
  const V3 p = l_->at(l, s, l_->offset(l));
  c.x = p.x, c.y = p.y, c.z = p.z;
}
void Fleet::leave(int i, V3 p, float yaw, float health, float fuel, uint8_t paint) {
  Car& c = car[i];
  release(i);
  c.guia = 0, c.st = St::Left, c.slot = -1, c.x = p.x, c.y = p.y, c.z = p.z, c.yaw = yaw, c.health = (uint8_t)clampf(health, 0, 100), c.fuel = (uint8_t)clampf(fuel * 255, 0, 255), c.paint = paint, c.used = 1;
  for (int k = 0; k < nleft_; ++k) if (left_[k] == i) return;
  if (nleft_ == kLeft) {                         // la grua se lleva el que mas tiempo hace que esta
    if (car[left_[0]].st == St::Left) home(left_[0]);
    memmove(left_, left_ + 1, sizeof left_ - sizeof *left_), --nleft_;
  }
  left_[nleft_++] = (int16_t)i;
}
// Circula sin fisica: avanza por su carril y, al acabarlo, elige salida. No se aleja de su barrio mas de lo que toca.
void Fleet::drive(int i, float dt) {
  Car& c = car[i];
  if (!l_->E(c.lane).npt) return home(i);
  c.s += c.v * dt;
  for (int k = 0; k < 6 && c.s >= l_->length(c.lane); ++k) {
    c.s -= l_->length(c.lane);
    Lane o[8];
    const int n = l_->outgoing(c.lane, o, 8);
    if (n <= 0) return home(i);                   // se acaba lo cargado: sigue su viaje donde nadie mira
    const V3 h = base(i);
    const bool road = c.zone == 4;
    const float far = road ? 1500.f : works(i) ? 760.f : 520.f, dx = c.x - h.x, dz = c.z - h.z, away = dx * dx + dz * dz;
    float best = -1;
    int pick = 0;
    for (int q = 0; q < n; ++q) {
      const WNode& e = w_->node[l_->endNode(o[q])];
      float g = rng_.r(.2f, 1);
      if (w_->air(Lanes::edge(o[q])) != road) g *= road ? .25f : .12f;
      if (l_->E(o[q]).cls == WC_AVENUE) g *= 1.25f;                // por las avenidas pasa mas gente
      if (away > far * far && (e.x - h.x) * (e.x - h.x) + (e.z - h.z) * (e.z - h.z) < away) g += .8f;
      if (g > best) best = g, pick = q;
    }
    c.lane = o[pick];
    c.v = l_->E(c.lane).speed * (.72f + .2f * rng_.f());
  }
  const V3 p = l_->at(c.lane, fminf(c.s, l_->length(c.lane)), l_->offset(c.lane));
  c.x = p.x, c.y = p.y, c.z = p.z;
}
void Fleet::update(float dt, float hour, int day, V3 focus) {
  if (day != day_) {
    if (day_ >= 0)
      for (int i = 0; i < kCars; ++i) {
        Car& c = car[i];
        if (c.st == St::Workshop && (c.days ? --c.days : 0) == 0) home(i);  // vuelve del taller
      }
    day_ = day;
  }
  clock_ += dt;
  if (clock_ > 4000) clock_ -= 4096;             // el reloj de cada coche da la vuelta a los 4096 s
  const uint16_t now = (uint16_t)(int)(clock_ * 16);
  here_ = focus;
  const int kTurns = turns;
  // De madrugada hay menos prisa: los que circulan van mas despacio y casi no se cruzan con el jugador (densidad del trafico)
  const float k = hour < 5 ? .8f : 1;
  int n = round_;
  for (int i = at_; i < kCars; i += kTurns, ++n) {
    Car& c = car[i];
    if (c.st != St::Light || c.guia) continue;
    const float x = c.x - focus.x, z = c.z - focus.z;
    if (x * x + z * z > 420 * 420) { home(i); continue; }   // fuera de lo cargado
    drive(i, fminf((float)(uint16_t)(now - c.tick) * (1 / 16.f), 30) * k), c.tick = now;
  }
  if (++at_ >= kTurns) at_ = 0, ++round_;
  if (vida)                                       // salidas y regresos: una vuelta al parque cada tres segundos
    for (int q = 0; q < 40; ++q) { outing(plan_, focus, false); if (++plan_ >= kCars) plan_ = 0; }
}
void Fleet::look(V3 e) {
  // Los aparcados no se mueven: se repasan una de cada cuatro imagenes, o en cuanto la camara cambia de sitio
  if (++lookN_ & 3 && nnear && (e.x - lookAt_.x) * (e.x - lookAt_.x) + (e.z - lookAt_.z) * (e.z - lookAt_.z) < 16) return;
  lookAt_ = e;
  float d[kNear];
  nnear = 0;
  constexpr float R = 150;
  auto see = [&](int i) {
    const Car& c = car[i];
    const float x = c.x - e.x, z = c.z - e.z;
    if (x > R || x < -R || z > R || z < -R) return;
    const float q = x * x + z * z;
    if (q > R * R || (nnear == kNear && q >= d[kNear - 1])) return;
    int k = nnear < kNear ? nnear++ : kNear - 1;
    while (k > 0 && d[k - 1] > q) d[k] = d[k - 1], near[k] = near[k - 1], --k;
    d[k] = q, near[k] = (int16_t)i;
  };
  for (int p = 0; p < WorldData::kPages; ++p) {
    const vi::Page& P = vi::mundo->slot(p);
    if (P.sector < 0 || e.x + R < P.X || e.z + R < P.Z || e.x - R > P.X + kBigSize || e.z - R > P.Z + kBigSize) continue;
    const int c = cellOf(P.sector);
    for (int k = parkOf_[c]; k < parkOf_[c + 1]; ++k) if (car[parkIdx_[k]].st == St::Parked) see(parkIdx_[k]);
  }
  for (int k = 0; k < nleft_;) {
    if (car[left_[k]].st != St::Left) { memmove(left_ + k, left_ + k + 1, (size_t)(--nleft_ - k) * sizeof *left_); continue; }   // ya no esta donde lo dejaron
    see(left_[k++]);
  }
  for (int k = 0; k < nvisit_; ++k) if (car[visit_[k].id].st == St::Parked) see(visit_[k].id);
}
// El encargo reparte por barrios: 0 Downtown, 1 Residential, 2 Suburban, 3 Financial, 4 autopistas, 5 Vice Beach, 6 Industrial, 7 aeropuerto, 8 bosque y sierra, 9 rurales
static const int8_t kFrom[WZ_COUNT][3] = {{0, 3, 1}, {3, 0, 1}, {1, 2, 0}, {2, 1, 9}, {5, 1, 0}, {6, 7, 1}, {8, 9, 2}, {8, 9, 2}, {5, 9, 6}, {9, 8, 2}};
bool Fleet::visit(uint32_t key, V3 p, float yaw, int zone, uint32_t dice) {
  if (nvisit_ == kVisit) return false;
  for (int k = 0; k < nvisit_; ++k) if (visit_[k].key == key) return false;
  auto near2 = [&](int i) { const Car& c = car[i]; return (c.x - p.x) * (c.x - p.x) + (c.z - p.z) * (c.z - p.z) < 5.7f * 5.7f; };
  for (int k = 0; k < nnear; ++k) if (car[near[k]].st != St::Active && near2(near[k])) return false;
  for (int k = 0; k < nvisit_; ++k) if (near2(visit_[k].id)) return false;
  int best = -1;
  for (int n = 0, i = (int)(dice % kCars); n < 420; ++n, i = i + 7 < kCars ? i + 7 : i + 7 - kCars) {
    const Car& c = car[i];
    if (c.st != St::Garage || c.zone == 4) continue;
    if (vida && (vida[driver(i)].quiere || vida[driver(i)].busy)) continue;
    const CarKind k = kind(i).k;
    if (k == CarKind::Bus || k == CarKind::Truck || k == CarKind::Ambulance || k == CarKind::Police) continue;
    best = i;
    if (c.zone == kFrom[zone % WZ_COUNT][0] || c.zone == kFrom[zone % WZ_COUNT][1]) break;
  }
  if (best < 0) return false;
  Car& c = car[best];
  c.st = St::Parked, c.x = p.x, c.y = p.y, c.z = p.z, c.yaw = yaw;
  visit_[nvisit_++] = {key, (int16_t)best};
  return true;
}
void Fleet::leaveFar(V3 f, float r) {
  for (int k = 0; k < nvisit_;) {
    const Car& c = car[visit_[k].id];
    const bool here = c.st == St::Parked, far = (c.x - f.x) * (c.x - f.x) + (c.z - f.z) * (c.z - f.z) > r * r;
    if (here && !far) { ++k; continue; }
    if (here) home(visit_[k].id);
    visit_[k] = visit_[--nvisit_];
  }
}
int Fleet::pick(V3 at, int zone, V3 focus, float keep, uint32_t dice) {
  const auto& Z = kFrom;
  int best = -1;
  float bd = 1e12f;
  // Uno de cada tres, a partir de cualquiera: entre mil que circulan sobra con mirar trescientos
  for (int n = 0, i = (int)(dice % kCars); n < kCars / 3 + 1; ++n, i = i + 3 < kCars ? i + 3 : i + 3 - kCars) {
    const Car& c = car[i];
    if (c.st != St::Light || c.guia) continue;
    const float dx = c.x - at.x, dz = c.z - at.z, fx = c.x - focus.x, fz = c.z - focus.z;
    float d = dx * dx + dz * dz;
    if (d > 90 * 90 && fx * fx + fz * fz < keep * keep) continue;  // ya esta por aqui: su turno llegara
    const int z = c.zone;
    if (zone < 0) d *= z == 4 ? .2f : 1;                            // autopista
    else d *= z == Z[zone][0] ? .16f : z == Z[zone][1] ? .5f : z == Z[zone][2] ? 1.f : z == 4 ? 6.f : 3.f;
    if (d < bd) bd = d, best = i;
    if (d < 40 * 40 * .16f) break;                                  // este ya pasaba por aqui
  }
  // Si no anda nadie cerca, sale uno de los que a esta hora quieren ir a algun sitio
  if (best < 0 || bd > 160 * 160)
    for (int n = 0, i = (int)(dice / 3 % kCars); n < 700; ++n, i = i + 11 < kCars ? i + 11 : i + 11 - kCars) {
      Car& c = car[i];
      if (c.st != St::Garage || !vida || !vida[driver(i)].quiere || vida[driver(i)].busy || vida[driver(i)].cuerpo || (n < 350 && zone >= 0 && c.zone != Z[zone][0] && c.zone != Z[zone][1])) continue;
      c.st = St::Light, c.slot = -1, c.guia = 0, c.lane = l_->nearest(at, 60, &c.s), c.v = 6, c.x = at.x, c.y = at.y, c.z = at.z, c.tick = (uint16_t)(int)(clock_ * 16);
      if (c.lane < 0) { c.st = St::Garage; return best; }
      vida[driver(i)].busy = (uint8_t)Busy::Wheel;
      return i;
    }
  return best;
}
int Fleet::find(CarKind k, V3 at, float minD) {
  int best = -1;
  float bd = 1e12f;
  for (int i = 0; i < kCars; ++i) {
    const Car& c = car[i];
    if (kind(i).k != k) continue;
    const Vida* v = vida ? vida + driver(i) : nullptr;   // de madrugada, si no queda ninguno en la calle, sale uno de la cochera
    if (c.st != St::Light && !(c.st == St::Garage && v && !v->busy && !v->cuerpo)) continue;
    const float dx = c.x - at.x, dz = c.z - at.z, d = (dx * dx + dz * dz) * (c.st == St::Light ? 1.f : 1e4f) + (c.st == St::Light ? 0 : 1e8f);
    if (d > minD * minD && d < bd) bd = d, best = i;
  }
  return best;
}
void Fleet::count() {
  stats = Stats{};
  for (int i = 0; i < kCars; ++i) ++(car[i].st == St::Light ? stats.light : car[i].st == St::Active ? stats.active : car[i].st == St::Workshop ? stats.shop : car[i].st == St::Garage ? stats.garage : stats.parked);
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
    if (!(q.x >= 0 && q.x <= kWorldW && q.z >= 0 && q.z <= kWorldD && q.y > -20 && q.y < 2500)) continue;
    leave(q.id, {q.x, q.y, q.z}, (float)q.yaw / 5000, q.health, (float)q.fuel / 255, q.paint & 15);
  }
}
}  // namespace gp4
