#include "game/npc/folk.h"
#include <cstdio>
#include <cstring>
namespace gp4 {
namespace {
// Nombre: 40 de hombre y 40 de mujer; el padron guarda el numero y el cuerpo decide la lista
const char* const kMan[40] = {"Luis", "Carlos", "Jorge", "Víctor", "Miguel", "Percy", "Wilder", "Edwin", "Rolando", "Julio", "César", "Kevin", "Jhon", "Bryan", "Erick", "Jefferson", "Raúl", "Hugo", "Óscar", "Marco", "Alejandro", "Teófilo", "Eusebio", "Fortunato", "Nilton", "Christian", "Renzo", "Gerson", "Joel", "Abel", "Moisés", "Elmer", "Grimaldo", "Segundo", "Wálter", "Freddy", "Richard", "Yeison", "Diego", "Aldair"};
const char* const kWoman[40] = {"Rosa", "Carmen", "María", "Yolanda", "Nelly", "Flor", "Gladys", "Milagros", "Yesenia", "Luz", "Maribel", "Karina", "Shirley", "Jessica", "Fiorella", "Brenda", "Nataly", "Daysi", "Elizabeth", "Norma", "Juana", "Teodora", "Felícitas", "Hermelinda", "Vilma", "Rocío", "Angie", "Pamela", "Lizbeth", "Sonia", "Epifania", "Graciela", "Noemí", "Marleny", "Katherine", "Xiomara", "Dina", "Olinda", "Betsy", "Medalit"};
const char* const kLast[80] = {"Quispe", "Flores", "Huamán", "Sánchez", "Rojas", "Mamani", "García", "Ramos", "Rodríguez", "Condori", "Chávez", "Espinoza", "Vásquez", "Mendoza", "Ramírez", "Torres", "Castillo", "Díaz", "López", "Gutiérrez", "Huaraca", "Ccallo", "Apaza", "Palomino", "Cárdenas", "Yupanqui", "Ñahui", "Poma", "Ticona", "Choque", "Aguilar", "Medina", "Vargas", "Paredes", "Salas", "Córdova", "Inga", "Lázaro", "Cusi", "Taipe", "Soto", "Alarcón", "Bautista", "Cáceres", "Delgado", "Enciso", "Fernández", "Gamarra", "Huanca", "Ipanaqué", "Janampa", "Limachi", "Llontop", "Meza", "Navarro", "Ochoa", "Pariona", "Quinto", "Reyes", "Sulca", "Tello", "Ureta", "Valdivia", "Zevallos", "Ayala", "Barrientos", "Carhuas", "Dávila", "Escobar", "Farfán", "Guevara", "Hurtado", "Ibáñez", "Jara", "León", "Montes", "Núñez", "Oré", "Pillaca", "Zamora"};
struct Shift { float in, out; };
}  // namespace
bool Folk::begin(const WorldData* w) {
  w_ = w;
  if (w->nfolk != kPeople || w->nsocial != kPeople) return false;
  if (!memo) memo = (Memo*)bigAlloc(sizeof(Memo) * kPeople), vida = (Vida*)bigAlloc(sizeof(Vida) * kPeople), vuelta_ = (uint8_t*)bigAlloc(kPeople);
  if (!memo || !vida || !vuelta_) return false;
  // Los enlaces del archivo se comprueban una vez: despues se siguen sin mirar
  for (int i = 0; i < kPeople; ++i) {
    const WSocial& s = w->social[i];
    if (s.bond + s.nbond > w->nmine || (s.car != 0xFFFF && s.car >= w->nfleet)) return false;
    for (int k = 0; k < s.nbond; ++k) if (w->mine[s.bond + k] >= w->ngroup) return false;
  }
  for (int g = 0; g < w->ngroup; ++g) {
    const WGroup& q = w->group[g];
    if (q.first + q.n > w->nmember) return false;
    for (int k = 0; k < q.n; ++k) if (w->member[q.first + k] >= kPeople) return false;
  }
  reset();
  return true;
}
void Folk::reset() {
  for (int i = 0; i < kPeople; ++i) memo[i] = Memo{}, vida[i] = Vida{};
  nnear = nfresh_ = at_ = 0;
}
const char* Folk::name(int i, char (&b)[56]) const {
  const WFolk& f = w_->folk[i];
  snprintf(b, sizeof b, "%s %s %s", (female(i) ? kWoman : kMan)[f.first % 40], kLast[f.last % 80], kLast[w_->social[i].last2 % 80]);
  return b;
}
const char* Folk::jobName(int i) const {
  static const char* const N[(int)FolkJob::Count] = {"trabaja en una oficina", "atiende un puesto", "trabaja en un taller de Zárate", "trabaja de noche", "sale a vender", "ya se jubiló", "estudia", "cuida el cerro", "baja a trabajar al centro", "tiene dos trabajos", "maneja para vivir", "es policía", "va en ambulancia"};
  return N[(int)job(i)];
}
int Folk::perfil(int i) const {
  const int k = (int)(w_->folk[i].seed >> 9 & 0xFF), y = age(i);
  if (female(i)) return y < 27 ? (k & 1 ? 0 : 5) : y > 62 ? 4 : 1 + k % 3;
  return y < 27 ? (k & 1 ? 6 : 11) : y > 62 ? 10 : 7 + k % 3;
}

// ---- Relaciones ------------------------------------------------------------------------------------------------------------------
Bond Folk::relation(int a, int b) const {
  if (a == b || a < 0 || b < 0) return Bond::None;
  // Las dos listas van de menor a mayor, y los grupos, por clase: el primero que comparten es el vinculo mas fuerte
  const WSocial &x = w_->social[a], &y = w_->social[b];
  for (int i = 0, j = 0; i < x.nbond && j < y.nbond;) {
    const uint16_t p = w_->mine[x.bond + i], q = w_->mine[y.bond + j];
    if (p < q) { ++i; continue; }
    if (q < p) { ++j; continue; }
    switch ((GroupKind)w_->group[p].kind) {
      case GroupKind::Family: {
        const HouseRole m = (HouseRole)x.role, h = (HouseRole)y.role;
        if (m == HouseRole::Flatmate || h == HouseRole::Flatmate) return Bond::Flatmate;
        if (m == h) return m == HouseRole::Child || m == HouseRole::Sibling ? Bond::Sibling : Bond::Partner;
        // El abuelo es padre de uno de los dos: del que lleva su apellido. Para el otro es de su familia
        const bool sangre = w_->folk[a].last % 80 == w_->folk[b].last % 80;
        if (h == HouseRole::Grandparent) return m == HouseRole::Child ? Bond::Grandparent : sangre ? Bond::Parent : Bond::Relative;
        if (m == HouseRole::Grandparent) return h == HouseRole::Child ? Bond::Grandchild : sangre ? Bond::Child : Bond::Relative;
        return h == HouseRole::Parent ? Bond::Parent : Bond::Child;
      }
      case GroupKind::Kin: return Bond::Relative;
      case GroupKind::Friends: return Bond::Friend;
      case GroupKind::Work: return Bond::Coworker;
      case GroupKind::Study: return Bond::Classmate;
      case GroupKind::Neighbours: return Bond::Neighbour;
      default: return Bond::Regular;
    }
  }
  return Bond::None;
}
const char* Folk::bondName(Bond b) {
  static const char* const N[(int)Bond::Count] = {"nadie", "su pareja", "su padre o su madre", "su hijo o su hija", "su hermano o su hermana", "su abuelo o su abuela", "su nieto o su nieta", "de su familia", "de su piso", "de sus amigos", "de su trabajo", "de su clase", "de su escalera", "del mismo local"};
  return N[(int)b];
}
int Folk::friendOf(int i, int k) const {
  for (int q = 0; q < groups(i); ++q) {
    const int g = group(i, q);
    if ((GroupKind)G(g).kind > GroupKind::Study) break;   // los de la escalera y el bar no son tan de confianza
    for (int m = 0; m < G(g).n; ++m)
      if (const int o = member(g, m); o != i && k-- == 0) return o;
  }
  return -1;
}
int Folk::company(int i, int* out, int max, uint32_t dice) const {
  int n = 0;
  if (const uint16_t c = vida[i].cita; c != 0xFFFF) {      // ha quedado: van juntos los que tambien pueden
    for (int m = 0; m < G(c).n && n < max; ++m)
      if (const int o = member(c, (int)((dice + (uint32_t)m) % G(c).n)); o != i && free(o) && vida[o].cita == c) out[n++] = o;
    return n;
  }
  const Doing d = (Doing)vida[i].doing;
  if (d == Doing::Work || d == Doing::Commute || d == Doing::Sleep) return 0;
  int want = 1 + (int)(dice >> 8 & 1);
  auto libre = [&](int o) { const Doing e = (Doing)vida[o].doing; return o != i && free(o) && vida[o].cita == 0xFFFF && (e == Doing::Home || e == Doing::Stroll || e == Doing::Fun); };
  if ((dice >> 12 & 7) < 3)                       // en familia: padres, hijos y abuelos, no solo los de la misma edad
    for (int q = 0; q < groups(i); ++q) {
      const int g = group(i, q);
      if ((GroupKind)G(g).kind != GroupKind::Family) continue;
      const int most = std::min(max, 2 + (int)(dice >> 9 & 1));
      int young = age(i), old = age(i);
      for (int pass = 0; pass < 2 && n < most; ++pass)
        for (int m = 0; m < G(g).n && n < most; ++m) {
          const int o = member(g, (int)((dice + (uint32_t)m) % G(g).n)), y = age(o);
          bool dup = !libre(o);
          for (int z = 0; z < n; ++z) dup |= out[z] == o;
          if (dup || (!pass && y > young - 16 && y < old + 16)) continue;   // primero, quien aporta otra generacion
          out[n++] = o, young = std::min(young, y), old = std::max(old, y);
        }
      if (n) return n;
    }
  for (int q = 0; q < groups(i) && n < want && n < max; ++q) {
    const int g = group(i, q);
    if ((GroupKind)G(g).kind > GroupKind::Friends) break;
    for (int m = 0; m < G(g).n && n < want && n < max; ++m) {
      const int o = member(g, (int)((dice + (uint32_t)m) % G(g).n));
      const Doing e = (Doing)vida[o].doing;
      if (o == i || !free(o) || vida[o].cita != 0xFFFF || (e != Doing::Home && e != Doing::Stroll && e != Doing::Fun)) continue;
      bool dup = false;
      for (int z = 0; z < n; ++z) dup |= out[z] == o;
      if (!dup) out[n++] = o;
    }
  }
  return n;
}

// ---- Agenda ------------------------------------------------------------------------------------------------------------------------
int Folk::meeting(int i, float hour, int day, bool lunch) const {
  const int n = groups(i);
  for (int k = 0; k < n; ++k) {
    const int id = group(i, k);
    const WGroup& g = G(id);
    if (g.n < 2 || !g.len || !(g.days >> (day % 7) & 1) || ((GroupKind)g.kind == GroupKind::Work) != lunch) continue;
    const float t = hour - (float)g.hour * .5f, in = t < 0 ? t + 24 : t;
    if (in >= (float)g.len * .5f) continue;
    // Hay dias que la cita se cae, y gente que no puede
    if (vi::hash((uint32_t)id, (uint32_t)day) % 100 >= 86 || vi::hash(w_->folk[i].seed, (uint32_t)(id * 31 + day)) % 100 >= (has(i, H_HOMEBODY) ? 60u : 84u)) continue;
    return id;
  }
  return -1;
}
Doing Folk::doing(int i, float hour, int day, uint16_t* cita) const {
  const uint32_t s = w_->folk[i].seed;
  const float off = (vi::hash01(s, 1) - .5f) * 1.6f, h = fmodf(hour - off + 24, 24);
  static const Shift S[(int)FolkJob::Count] = {{8.5f, 17.5f}, {9.5f, 19}, {7, 16}, {18, 2}, {24, 24}, {24, 24}, {8, 14}, {6.5f, 15}, {6, 14.5f}, {10, 21}, {6.5f, 17}, {7, 19}, {7, 19}};
  static const Shift Late[3] = {{14, 1}, {19, 7}, {19, 7}};    // el otro turno de quien conduce, vigila o atiende urgencias
  const FolkJob j = job(i);
  const bool wheel = j >= FolkJob::Driver, off2 = vi::hash((uint32_t)day, s) % 7 < 2;  // dos dias libres de cada siete, distintos para cada uno
  const Shift w = wheel && s >> 11 & 1 ? Late[(int)j - (int)FolkJob::Driver] : S[(int)j];
  const bool works = w.in < 24 && !off2 && (wheel || w_->folk[i].work != 0xFFFF), night = w.in > w.out;
  auto in = [&](float a, float b) { return a <= b ? h >= a && h < b : h >= a || h < b; };
  if (cita) *cita = 0xFFFF;
  if (works) {
    if (!wheel && (in(w.in - .8f, w.in) || in(w.out, fmodf(w.out + .8f, 24)))) return Doing::Commute;
    if (!night && !wheel && w.out - w.in > 7 && in(13, 14.2f)) {
      if (const int g = meeting(i, hour, day, true); g >= 0 && cita) *cita = (uint16_t)g;
      return Doing::Lunch;
    }
    if (in(w.in, w.out)) return Doing::Work;
  }
  if (const int g = meeting(i, hour, day, false); g >= 0) {
    if (cita) *cita = (uint16_t)g;
    return Doing::Meet;
  }
  if (night && works ? in(5, 12) : has(i, H_EARLY) ? in(22, 5.4f) : has(i, H_NIGHTOWL) ? in(1.4f, 8.4f) : in(23.2f, 6.6f)) return Doing::Sleep;
  const bool casero = has(i, H_HOMEBODY);
  if (works) {
    if (in(w.out + .8f, fmodf(w.out + 3.4f, 24)) && vi::hash((uint32_t)day * 3 + 1, s) % 5 < (casero ? 1u : 3u)) return Doing::Fun;
  } else if (const float a = 2.2f * vi::hash01(s, 0x61) - 1.1f, b = 2.4f * vi::hash01(s, 0x62) - 1.2f; in(10 + a, 13 + b * .7f) || in(16.5f + b, 20.5f + a))   // cada uno sale a su hora
    return casero && vi::hash((uint32_t)day * 7 + (h > 14), s) % 3 ? Doing::Home : vi::hash((uint32_t)day * 5 + (h > 14), s) % 3 ? Doing::Fun : Doing::Stroll;
  if (has(i, H_NIGHTOWL) && in(21.5f, 1.4f)) return Doing::Fun;
  if (has(i, H_SPORTY) && in(7, 8.4f)) return Doing::Stroll;
  const float r = 8.5f + 12.5f * vi::hash01(s, (uint32_t)day * 13 + 7);   // y todos los dias surge algun recado
  if (in(r, r + .4f + .8f * vi::hash01(s, (uint32_t)day * 13 + 8))) return Doing::Stroll;
  return Doing::Home;
}
V3 Folk::spot(int g) const { return torusPoint(G(g).spot, here_); }
V3 Folk::where(int i, float hour, int day, bool* out) const {
  const WFolk& f = w_->folk[i];
  const Doing d = (Doing)vida[i].doing;
  const uint16_t c = vida[i].cita;
  // Fraccion del rato que pasa a la vista: el dado cambia cada diez minutos de juego, y los de una cita sacan el mismo
  static const float Out[(int)Doing::Count] = {0, .16f, 1, .24f, .85f, 1, .95f, .9f};
  const bool cita = c != 0xFFFF;
  *out = vi::hash01((cita ? c * 7919u : f.seed) ^ (uint32_t)day * 977u, (uint32_t)(hour * 6)) < (cita ? G(c).type == 0 ? .97f : G(c).type == 1 ? .55f : 0.f : Out[(int)d]);
  if (cita) return spot(c);
  if (d == Doing::Fun) return torusPoint(f.fun, here_);
  const V3 h = torusPoint(f.home, here_), k = f.work != 0xFFFF ? torusPoint(f.work, here_) : h;
  if (d == Doing::Commute) return lerp(h, k, vi::hash01(f.seed, (uint32_t)(hour * 12)));   // en algun punto entre casa y trabajo
  return d == Doing::Work || d == Doing::Lunch ? k : h;
}
Folk::Goal Folk::goal(int i, float hour, int day) const {
  const WFolk& f = w_->folk[i];
  const Doing d = (Doing)vida[i].doing;
  auto casa = [&](uint16_t p) { return Goal{torusPoint(p, here_), 2, 0}; };
  if (const uint16_t c = vida[i].cita; c != 0xFFFF) return {spot(c), (int8_t)G(c).type, (int16_t)(G(c).type == 1 ? -1 : 0)};
  if (d == Doing::Commute)                       // antes de entrar va al trabajo; al salir, a casa
    return casa(f.work != 0xFFFF && doing(i, fmodf(hour + .9f, 24), day) == Doing::Work ? f.work : f.home);
  if (d == Doing::Fun) return {torusPoint(f.fun, here_), 0, 0};
  if (d == Doing::Work && f.work != 0xFFFF) return casa(f.work);
  if (d == Doing::Home) return casa(f.home);
  return {};
}
void Folk::agenda(int i, float hour, int day) {
  Vida& v = vida[i];
  uint16_t c;
  v.doing = (uint8_t)doing(i, hour, day, &c), v.cita = c;
  v.quiere = 0;
  if (w_->social[i].car == 0xFFFF) return;
  if (job(i) >= FolkJob::Driver) { v.quiere = v.doing == (uint8_t)Doing::Work; return; }
  // Con el coche: siempre al ir y volver del trabajo; el resto, segun lo que haga. El dado cambia cada media hora
  static const float P[(int)Doing::Count] = {.05f, .44f, 1, .44f, .50f, .55f, .72f, .50f};
  v.quiere = vi::hash01(w_->folk[i].seed ^ (uint32_t)day * 1999u, (uint32_t)(hour * 2) + 77) < P[v.doing] * (has(i, H_HOMEBODY) ? .6f : 1.f);
}
void Folk::plan(float hour, int day, V3 here) {
  here_ = here;
  for (int i = 0; i < kPeople; ++i) agenda(i, hour, day);
}
void Folk::update(float hour, int day, V3 focus) {
  here_ = focus;
  for (int n = 0; n < kSlice; ++n, ++at_) {
    if (at_ >= kPeople) {  // vuelta completa: la lista nueva sustituye a la anterior
      memcpy(near, fresh_, sizeof(Near) * (size_t)nfresh_);
      nnear = nfresh_, nfresh_ = 0, at_ = 0;
    }
    const int i = at_;
    agenda(i, hour, day);
    if (free(i)) {                               // en otra parte del distrito, este numero es otra persona: no arrastra recuerdos
      const V3 h = torusPoint(w_->folk[i].home, focus);
      const auto v = (uint8_t)((int)(h.x / kTorusSize) << 4 | (int)(h.z / kTorusSize));
      if (vuelta_[i] != v) vuelta_[i] = v, memo[i] = Memo{};
    }
    if (!free(i) || vida[i].doing == (uint8_t)Doing::Sleep) continue;
    bool out;
    const V3 p = where(i, hour, day, &out);
    if (!out) continue;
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
    if (!free(n.id)) continue;
    const float dx = n.x - at.x, dz = n.z - at.z, d = (dx * dx + dz * dz) * (.6f + .8f * vi::hash01((uint32_t)n.id, dice >> 8));
    if (d < bd) bd = d, best = n.id;
  }
  if (best >= 0) return best;
  // Reparto por barrios del padron: 0 Downtown, 1 Residential, 2 Financial, 3 Vice Beach, 4 Suburban, 5 Industrial, 6 aeropuerto, 7 parques, 8 bosque, 9 rurales
  static const int8_t Z[WZ_COUNT] = {0, 2, 1, 4, 3, 5, 8, 8, 7, 7};
  for (int pass = 0; pass < 2; ++pass)           // primero, quien este por la calle; si no, cualquiera despierto o no
    for (int k = 0; k < (pass ? kPeople : 1500); ++k) {
      const int i = (int)((dice + (uint32_t)k * 7u) % kPeople);
      if (w_->folk[i].zone != Z[zone % WZ_COUNT] || !free(i)) continue;
      const Doing d = (Doing)vida[i].doing;
      if (pass || d == Doing::Stroll || d == Doing::Commute || d == Doing::Lunch || d == Doing::Home) return i;
    }
  return -1;
}
int Folk::patron(int, uint32_t dice) const {
  // Los grupos de parroquianos estan al final del padron, seguidos
  int first = w_->ngroup;
  while (first > 0 && (GroupKind)G(first - 1).kind == GroupKind::Regulars) --first;
  const int n = w_->ngroup - first;
  for (int k = 0; k < n; ++k) {
    const int g = first + (int)((dice + (uint32_t)k) % (uint32_t)n);
    for (int m = 0; m < G(g).n; ++m)
      if (const int i = member(g, (int)((dice / 7 + (uint32_t)m) % G(g).n)); free(i) && vida[i].doing != (uint8_t)Doing::Sleep) return i;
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
  if (m >= Memory::Hurt && m != Memory::Saved)  // se comenta: los suyos tambien desconfian
    for (int k = 0; k < 4; ++k)
      if (const int o = friendOf(i, k); o >= 0) memo[o].fear = (uint8_t)clampf((float)memo[o].fear + 30, 0, 255), memo[o].mood = (uint8_t)clampf((float)memo[o].mood - 24, 0, 255);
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
void Folk::restore(const Saved* in, int n, V3 donde) {
  // El menu deja la camara en otra parte del distrito: sin esto, al empezar a andar cada numero pareceria otra persona y se borraria lo recien cargado
  for (int i = 0; i < kPeople; ++i) {
    const V3 h = torusPoint(w_->folk[i].home, donde);
    vuelta_[i] = (uint8_t)((int)(h.x / kTorusSize) << 4 | (int)(h.z / kTorusSize));
  }
  for (int k = 0; k < n; ++k)
    if (in[k].id < kPeople) memo[in[k].id] = {in[k].mood, in[k].fear, in[k].met, in[k].last, -1, in[k].day, in[k].talks};
}
}  // namespace gp4
