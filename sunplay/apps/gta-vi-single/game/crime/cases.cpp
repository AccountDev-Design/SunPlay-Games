#include "game/crime/cases.h"
#include <algorithm>
#include <cstdio>
namespace gp4 {
int Cases::report(Crime c, float x, float z, int poi, const Seen& s, uint8_t clues, float now, float scale) {
  Case* q = nullptr;
  for (Case& k : list)  // misma racha: menos de un cuarto de hora del juego y el mismo protagonista
    if (k.state == 1 && k.hero == s.hero && now - k.opened < .6f && (poi < 0 || k.poi < 0 || k.poi == poi)) q = &k;
  const int fine = (int)((float)kCrime[(int)c].fine * clampf(scale, .4f, 1.6f));
  if (!q) {
    for (Case& k : list) if (!k.state && !q) q = &k;
    if (!q) for (Case& k : list) if (!q || k.heat < q->heat) q = &k;  // el mas olvidado deja su sitio
    *q = Case{};
    q->state = 1, q->crime = (uint8_t)c, q->hero = s.hero, q->x = x, q->z = z, q->opened = now, q->acts = 0;
  }
  if (kCrime[(int)c].heat > kCrime[q->crime].heat || !q->acts) q->crime = (uint8_t)c, q->x = x, q->z = z;
  if (poi >= 0) q->poi = (int16_t)poi;
  q->acts = (uint8_t)std::min(255, q->acts + 1);
  q->fine = (int16_t)std::min(6000, q->fine + fine);
  q->heat = (uint8_t)clampf(fmaxf((float)q->heat, 30 + kCrime[(int)c].heat), 0, 100);
  const int i = (int)(q - list);
  if (clues & CLUE_CLOTHES) q->clues |= CLUE_CLOTHES | (clues & CLUE_CAMERA), q->outfit = s.outfit;
  if (s.inCar) addClue(s.hero, s, clues & (CLUE_CAR | CLUE_PLATE), now);
  return i;
}
void Cases::addClue(int hero, const Seen& s, uint8_t clues, float now) {
  Case* q = nullptr;
  for (Case& k : list) if (k.state == 1 && k.hero == hero && (!q || k.opened > q->opened)) q = &k;
  if (!q || now - q->opened > 1.5f) return;
  if (clues & CLUE_CLOTHES) q->clues |= CLUE_CLOTHES, q->outfit = s.outfit;
  if (!s.inCar || !(clues & (CLUE_CAR | CLUE_PLATE))) return;
  q->clues |= clues & (CLUE_CAR | CLUE_PLATE);
  q->kind = s.kind, q->paint = s.paint, q->model = s.model;
  if (clues & CLUE_PLATE && s.owned && s.garage >= 0) {
    q->garage = s.garage;
    if (q->cited <= 0) q->cited = now + 9;  // la matricula lleva a su nombre: la multa llega en unas horas
  }
}
int Cases::age(float now) {
  int due = 0;
  for (Case& k : list) {
    if (!k.state) continue;
    const float h = now - k.opened;
    if (h < -1) k.opened = now;                       // reloj cambiado
    const float left = 100 - h * (k.clues & CLUE_CAMERA ? 1.0f : k.clues ? 1.4f : 3.0f);
    k.heat = (uint8_t)clampf(fminf((float)k.heat, left), 0, 100);
    if (k.cited > 0 && now >= k.cited) due += k.fine, k = Case{};
    else if (k.heat <= 0) k = Case{};
    else if (k.heat < 35) k.state = 2;
  }
  return due;
}
float Cases::match(const Seen& s) const {
  float m = 0;
  for (const Case& k : list) {
    if (!k.state || k.hero != s.hero) continue;
    float v = 0;
    const bool car = k.clues & CLUE_CAR && s.inCar && k.kind == s.kind && k.paint == s.paint && k.model == s.model;
    if (s.inCar) v = car ? k.clues & CLUE_PLATE ? 1 : .7f : 0;
    else if (k.clues & CLUE_CLOTHES && k.outfit == s.outfit) v = k.clues & CLUE_CAMERA ? .95f : .7f;
    else if (k.clues & CLUE_CAMERA) v = .16f;       // otra ropa, la misma cara
    m = fmaxf(m, v * (k.state == 2 ? .35f : 1) * (.4f + .6f * (float)k.heat / 100));
  }
  return m;
}
int Cases::open(int hero) const {
  int n = 0;
  for (const Case& k : list) n += k.state && k.hero == hero;
  return n;
}
int Cases::fines(int hero) const {
  int n = 0;
  for (const Case& k : list) if (k.state && k.hero == hero) n += k.fine;
  return n;
}
int Cases::settle(int hero) {
  const int n = fines(hero);
  for (Case& k : list) if (k.state && k.hero == hero) k = Case{};
  return n;
}
bool Cases::closed(int p, int day, float hour) const { return p >= 0 && p < kShops && (shop[p].day == day || (shop[p].day == day - 1 && hour < 9)); }
bool Cases::grudge(int p, int day) const { return p >= 0 && p < kShops && day - shop[p].day >= 0 && day - shop[p].day <= 2; }
float Cases::markup(int p, int day) const { return p >= 0 && p < kShops && day - shop[p].day >= 0 && day - shop[p].day <= 6 ? 1.25f : 1; }
float Cases::till(int p, int day) const {
  if (p < 0 || p >= kShops) return 1;
  const int d = day - shop[p].day;
  return d < 0 || d > 6 ? 1 : .25f + .11f * (float)d;
}
const char* clueText(const Case& c, char (&b)[64]) {
  if (c.clues & CLUE_PLATE) return "Saben la matrícula";
  if (c.clues & CLUE_CAR && c.clues & CLUE_CLOTHES) return "Saben la ropa y el coche";
  if (c.clues & CLUE_CAR) return "Saben el coche";
  if (c.clues & CLUE_CAMERA) return "Hay una grabación";
  if (c.clues & CLUE_CLOTHES) return "Saben la ropa";
  snprintf(b, sizeof b, "Sin descripción");
  return b;
}
}  // namespace gp4
