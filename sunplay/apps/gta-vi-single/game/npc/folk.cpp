#include "game/npc/folk.h"
#include <cstdio>
#include <cstring>
namespace gp4 {
namespace {
// Nombre: 40 de hombre y 40 de mujer; el padron guarda el numero y el cuerpo decide la lista
const char* const kMan[40] = {"Andrés", "Bruno", "Camilo", "Darío", "Emilio", "Fabián", "Gael", "Hernán", "Ismael", "Joaquín", "Kevin", "Leandro", "Mateo", "Néstor", "Óscar", "Pablo", "Quintín", "Ramiro", "Saúl", "Tomás", "Ulises", "Víctor", "Wilson", "Yandel", "Zacarías", "Adrián", "Benicio", "Ciro", "Damián", "Esteban", "Felipe", "Gonzalo", "Hugo", "Iván", "Julián", "Lázaro", "Martín", "Nicolás", "Orlando", "Rubén"};
const char* const kWoman[40] = {"Alma", "Belén", "Carla", "Daniela", "Elisa", "Fernanda", "Gloria", "Helena", "Irene", "Jimena", "Karina", "Lorena", "Marcela", "Noelia", "Olivia", "Paula", "Renata", "Sofía", "Tamara", "Valeria", "Wendy", "Ximena", "Yolanda", "Zoe", "Amparo", "Bianca", "Celeste", "Dolores", "Estela", "Flor", "Graciela", "Inés", "Julieta", "Leticia", "Mireya", "Nayeli", "Odalys", "Pilar", "Rocío", "Silvia"};
const char* const kLast[80] = {"Acosta", "Aguirre", "Alarcón", "Barrios", "Benítez", "Bermúdez", "Cabrera", "Cáceres", "Cárdenas", "Castaño", "Cordero", "Correa", "Cuevas", "Delgado", "Duarte", "Echeverri", "Escobedo", "Espinal", "Farías", "Fuentes", "Gallardo", "Garay", "Giraldo", "Guerra", "Hidalgo", "Ibarra", "Iglesias", "Jaramillo", "Jurado", "Lagos", "Ledesma", "Linares", "Lozano", "Luna", "Macías", "Maldonado", "Marín", "Medina", "Mejía", "Montoya", "Mora", "Murillo", "Navarro", "Nieves", "Ocampo", "Olivares", "Ortega", "Pacheco", "Palma", "Paredes", "Pineda", "Ponce", "Quintana", "Quiroga", "Rincón", "Rivas", "Robles", "Rojas", "Rosales", "Salas", "Salcedo", "Sandoval", "Segura", "Sepúlveda", "Solano", "Soria", "Tapia", "Toledo", "Trujillo", "Urrutia", "Valencia", "Vargas", "Vega", "Velasco", "Vidal", "Villalba", "Yáñez", "Zambrano", "Zamora", "Zúñiga"};
struct Shift { float in, out; };
}  // namespace
bool Folk::begin(const WorldData* w) {
  w_ = w;
  if (w->nfolk != kPeople) return false;
  if (!memo) memo = (Memo*)bigAlloc(sizeof(Memo) * kPeople), homeOf_ = (uint16_t*)bigAlloc((size_t)(w->nbld + 1) * 2), homeIdx_ = (uint16_t*)bigAlloc(kPeople * 2);
  if (!memo || !homeOf_ || !homeIdx_) return false;
  memset(homeOf_, 0, (size_t)(w->nbld + 1) * 2);
  for (int i = 0; i < kPeople; ++i) ++homeOf_[w->folk[i].home + 1];
  for (int b = 0; b < w->nbld; ++b) homeOf_[b + 1] = (uint16_t)(homeOf_[b + 1] + homeOf_[b]);
  for (int i = kPeople - 1; i >= 0; --i) homeIdx_[--homeOf_[w->folk[i].home + 1]] = (uint16_t)i;
  // Tras repartir, el principio de cada casa quedo en homeOf_[b + 1]: se recoloca
  memmove(homeOf_, homeOf_ + 1, (size_t)w->nbld * 2), homeOf_[w->nbld] = kPeople;
  reset();
  return true;
}
void Folk::reset() {
  for (int i = 0; i < kPeople; ++i) memo[i] = Memo{};
  nnear = nfresh_ = at_ = 0;
}
const char* Folk::name(int i, char (&b)[40]) const {
  const WFolk& f = w_->folk[i];
  snprintf(b, sizeof b, "%s %s", (female(i) ? kWoman : kMan)[f.first % 40], kLast[f.last % 80]);
  return b;
}
const char* Folk::jobName(int i) const {
  static const char* const N[10] = {"trabaja en una oficina", "atiende un comercio", "trabaja en la zona industrial", "trabaja de noche en la playa", "vive de temporada", "ya se jubiló", "estudia", "cuida del monte", "trabaja en el aeropuerto", "tiene dos empleos"};
  return N[(int)job(i)];
}
int Folk::voice(int i) const { return (int)(w_->folk[i].seed >> 9) % 3 + (female(i) ? 3 : 0); }
Doing Folk::doing(int i, float hour, int day) const {
  const uint32_t s = w_->folk[i].seed;
  const float off = (vi::hash01(s, 1) - .5f) * 1.6f, h = fmodf(hour - off + 24, 24);
  static const Shift S[10] = {{8.5f, 17.5f}, {9.5f, 19}, {7, 16}, {18, 2}, {24, 24}, {24, 24}, {8, 14}, {6.5f, 15}, {6, 14.5f}, {10, 21}};
  const FolkJob j = job(i);
  const bool off2 = vi::hash((uint32_t)day, s) % 7 < 2;  // dos dias libres de cada siete, distintos para cada uno
  const Shift w = S[(int)j];
  const bool works = w.in < 24 && !off2 && w_->folk[i].work != 0xFFFF, night = w.in > w.out;
  auto in = [&](float a, float b) { return a <= b ? h >= a && h < b : h >= a || h < b; };
  if (works) {
    if (in(w.in - .8f, w.in) || in(w.out, w.out + .8f)) return Doing::Commute;
    if (!night && w.out - w.in > 7 && in(13, 14.2f)) return Doing::Lunch;
    if (in(w.in, w.out)) return Doing::Work;
    if (in(w.out + .8f, fmodf(w.out + 3.4f, 24)) && vi::hash((uint32_t)day * 3 + 1, s) % 5 < 3) return Doing::Fun;
  } else if (in(10, 13) || in(16.5f, 20.5f))
    return vi::hash((uint32_t)day * 5 + (h > 14), s) % 3 ? Doing::Fun : Doing::Stroll;
  if (night ? in(5, 12) : in(23.2f, 6.6f)) return Doing::Sleep;
  return Doing::Home;
}
V3 Folk::where(int i, float hour, int day, bool* out) const {
  const WFolk& f = w_->folk[i];
  const Doing d = doing(i, hour, day);
  // Fraccion del rato que pasa a la vista: el dado cambia cada diez minutos de juego
  static const float Out[7] = {0, .16f, 1, .24f, .85f, 1, .95f};
  *out = vi::hash01(f.seed ^ (uint32_t)day * 977u, (uint32_t)(hour * 6)) < Out[(int)d];
  if (d == Doing::Fun && f.fun < w_->nplace) return {w_->place[f.fun].x, w_->place[f.fun].y, w_->place[f.fun].z};
  const vi::Building& h = w_->bld[f.home];
  const vi::Building& k = f.work != 0xFFFF ? w_->bld[f.work] : h;
  if (d == Doing::Commute) {  // en algun punto entre casa y trabajo
    const float t = vi::hash01(f.seed, (uint32_t)(hour * 12));
    return {mix(h.x, k.x, t), mix(h.y, k.y, t), mix(h.z, k.z, t)};
  }
  const vi::Building& b = d == Doing::Work || d == Doing::Lunch ? k : h;
  return {b.x, b.y, b.z};
}
int Folk::friendOf(int i, int k) const {
  const WFolk& f = w_->folk[i];
  for (int q = homeOf_[f.home]; q < homeOf_[f.home + 1]; ++q)  // familia y vecinos de la misma casa
    if (homeIdx_[q] != i && k-- == 0) return homeIdx_[q];
  if (f.work != 0xFFFF)
    for (int n = 1; n < 40; ++n) {  // companeros: el padron los guarda juntos por barrio
      const int o = (i + n) % kPeople;
      if (w_->folk[o].work == f.work && k-- == 0) return o;
    }
  return -1;
}
void Folk::remember(int i, Memory m, int day) {
  if (i < 0) return;
  Memo& q = memo[i];
  static const int8_t Mood[7] = {0, 14, -26, -70, 80, -80, -14};
  static const uint8_t Fear[7] = {0, 0, 14, 110, 0, 120, 50};
  if (m == Memory::Met && q.day == (uint8_t)day && q.met) return;
  q.mood = (uint8_t)clampf((float)q.mood + (float)Mood[(int)m], 0, 255);
  q.fear = (uint8_t)clampf((float)q.fear + (float)Fear[(int)m], 0, 255);
  if (m == Memory::Met && q.met < 255) ++q.met;
  if (m == Memory::Talked && q.talks < 255) ++q.talks;
  if (m != Memory::Met) q.last = (uint8_t)m;
  q.day = (uint8_t)day;
  if (m >= Memory::Hurt && m != Memory::Saved)  // en casa se comenta: los suyos tambien desconfian
    for (int k = 0; k < 4; ++k)
      if (const int o = friendOf(i, k); o >= 0) memo[o].fear = (uint8_t)clampf((float)memo[o].fear + 30, 0, 255), memo[o].mood = (uint8_t)clampf((float)memo[o].mood - 24, 0, 255);
}
void Folk::update(float hour, int day, V3 focus) {
  constexpr int kSlice = 125;
  for (int n = 0; n < kSlice; ++n, ++at_) {
    if (at_ >= kPeople) {  // vuelta completa: la lista nueva sustituye a la anterior
      memcpy(near, fresh_, sizeof(Near) * (size_t)nfresh_);
      nnear = nfresh_, nfresh_ = 0, at_ = 0;
    }
    const int i = at_;
    bool out;
    const V3 p = where(i, hour, day, &out);
    if (!out || memo[i].slot >= 0) continue;
    const float dx = p.x - focus.x, dz = p.z - focus.z;
    if (dx * dx + dz * dz > 190 * 190) continue;
    if (nfresh_ < kNear) fresh_[nfresh_++] = {(int16_t)i, p.x, p.z};
    else fresh_[vi::hash((uint32_t)i, (uint32_t)(hour * 60)) % kNear] = {(int16_t)i, p.x, p.z};
  }
}
int Folk::pick(V3 at, uint32_t dice, int zone) const {
  int best = -1;
  float bd = 190 * 190;
  for (int k = 0; k < nnear; ++k) {
    const Near& n = near[(dice + (uint32_t)k) % (uint32_t)nnear];
    if (memo[n.id].slot >= 0) continue;
    const float dx = n.x - at.x, dz = n.z - at.z, d = (dx * dx + dz * dz) * (.6f + .8f * vi::hash01((uint32_t)n.id, dice >> 8));
    if (d < bd) bd = d, best = n.id;
  }
  if (best >= 0) return best;
  // Reparto por barrios del padron: 0 Downtown, 1 Residential, 2 Financial, 3 Vice Beach, 4 Suburban, 5 Industrial, 6 aeropuerto, 7 parques, 8 bosque, 9 rurales
  static const int8_t Z[WZ_COUNT] = {0, 2, 1, 4, 3, 5, 8, 8, 7, 7};
  for (int k = 0; k < kPeople; ++k) {
    const int i = (int)((dice + (uint32_t)k * 7u) % kPeople);
    if (w_->folk[i].zone == Z[zone % WZ_COUNT] && memo[i].slot < 0) return i;
  }
  return -1;
}
int Folk::save(Saved* o, int max) const {
  int n = 0;
  for (int i = 0; i < kPeople && n < max; ++i) {
    const Memo& m = memo[i];
    if (m.mood > 112 && m.mood < 144 && m.fear < 20 && !m.talks) continue;
    o[n++] = {(uint16_t)i, m.mood, m.fear, m.met, m.last, m.day, m.talks};
  }
  return n;
}
void Folk::restore(const Saved* in, int n) {
  for (int k = 0; k < n; ++k)
    if (in[k].id < kPeople) memo[in[k].id] = {in[k].mood, in[k].fear, in[k].met, in[k].last, -1, in[k].day, in[k].talks};
}
}  // namespace gp4
