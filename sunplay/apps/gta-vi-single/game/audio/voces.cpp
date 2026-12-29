#include "game/audio/voces.h"
#include <cstdio>
#include <cstring>
namespace gp4 {
namespace {
struct Cabecera { uint32_t magic, version, n, perfiles, rate, mayor, textos, numero; char nombre[32]; };
static_assert(sizeof(Cabecera) == 64, "Cabecera");
// Sexo y edad de cada perfil (0 joven, 1 adulto, 2 mayor), como en herramientas/voces2.py
constexpr uint8_t kSexo[Bancos::kPerfiles] = {1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1}, kEdad[Bancos::kPerfiles] = {0, 1, 1, 1, 2, 0, 0, 1, 1, 1, 2, 0, 1, 1, 1, 1};
int distance(int a, int b) {
  if (a == b) return 0;
  const bool pa = a >= 12, pb = b >= 12;
  return 1 + 8 * (kSexo[a] != kSexo[b]) + 2 * (kEdad[a] > kEdad[b] ? kEdad[a] - kEdad[b] : kEdad[b] - kEdad[a]) + 5 * (pa != pb);
}
}  // namespace
void Bancos::path(int b, char (&p)[32]) { snprintf(p, sizeof p, "gp4/voces_%d.voz", b + 1); }
const char* Bancos::open(FileSystem* fs) {
  for (int b = 0; b < kMax; ++b) {
    char p[32];
    path(b, p);
    if (fs->size(p) <= 0 || b_[b].n) continue;
    const int h = fs->open(p, false);
    if (h < 0) continue;
    Cabecera H;
    const char* e = nullptr;
    uint8_t* m = nullptr;
    uint32_t n = 0;
    if (fs->read(h, 0, &H, sizeof H) != (int32_t)sizeof H || H.magic != 0x325A4F56 || H.version != 1 || H.n > 20000 || H.perfiles > 64 || H.rate != 16000 || H.textos > 1u << 20) e = "Un banco de voces no es de esta versión";
    if (!e && !(m = (uint8_t*)bigAlloc(n = H.n * (uint32_t)sizeof(Frase) + H.textos))) e = "No hay memoria para las voces";
    for (uint32_t o = 0; !e && o < n; o += 16384)
      if (const uint32_t k = n - o < 16384 ? n - o : 16384; fs->read(h, (uint32_t)sizeof H + H.perfiles * 24 + o, m + o, k) != (int32_t)k) e = "No se puede leer un banco de voces";
    fs->close(h);
    if (e) return e;                             // lo leido hasta ahora vale
    b_[b] = {(Frase*)m, (const char*)(m + H.n * sizeof(Frase)), (int)H.n}, bytes += n;
  }
  return nullptr;
}
int Bancos::range(int b, uint32_t c, int& end) const {
  const Banco& B = b_[b];
  int lo = 0, hi = B.n;
  while (lo < hi) { const int m = (lo + hi) / 2; if (B.f[m].caso < c) lo = m + 1; else hi = m; }
  for (end = lo; end < B.n && B.f[end].caso == c; ++end) {}
  return lo;
}
int Bancos::age(uint32_t t) const {              // hace cuantas frases que se oyo ese texto
  for (int k = 0; k < kRecent; ++k) if (recent_[(at_ - 1 - k + 2 * kRecent) % kRecent] == t) return k;
  return kRecent;
}
Bancos::Toma Bancos::pick(uint32_t c, int perfil, uint32_t dice, float fresca) {
  Toma best;
  int bs = -1 << 30;
  perfil = perfil < 0 || perfil >= kPerfiles ? 0 : perfil;
  for (int b = 0; b < kMax; ++b) {
    int e;
    for (int i = range(b, c, e); i < e; ++i) {
      const Frase& f = b_[b].f[i];
      if (fresca > 0 && since(f.text + (uint32_t)b * 1000003u) < fresca) continue;
      const int d = distance(perfil, f.perfil % kPerfiles);
      dice = dice * 1664525u + 1013904223u;
      const int s = age(f.text + (uint32_t)b * 1000003u) * 4 - d * 40 + (int)(dice >> 24) % 60;   // primero, su voz; despues, lo que hace mas que no se oye
      if (s > bs) bs = s, best = {&f, b};
    }
  }
  if (best) heard(best.f->text + (uint32_t)best.banco * 1000003u);
  return best;
}
Bancos::Toma Bancos::turno(int b, int dlg, int t, int pa, int pb) const {
  int e;
  Toma best;
  int bd = 1 << 30;
  for (int i = range(b, caso("charla"), e); i < e; ++i) {
    const Frase& f = b_[b].f[i];
    if (f.dlg != dlg || f.turno != t) continue;
    if (const int d = distance(f.lado ? pb : pa, f.perfil % kPerfiles); d < bd) bd = d, best = {&f, b};
  }
  return best;
}
int Bancos::charla(Trato q, Lugar d, int pa, int pb, uint32_t dice, int& banco, float fresca) {
  int best = 0, bs = -1 << 30;
  for (int b = 0; b < kMax; ++b) {
    int e;
    for (int i = range(b, caso("charla"), e); i < e; ++i) {
      const Frase& f = b_[b].f[i];
      if (f.turno || (f.trato && f.trato != (uint8_t)q) || (f.lugar && f.lugar != (uint8_t)d) || f.perfil % kPerfiles != pa || (fresca > 0 && since(0x80000000u | (uint32_t)b << 16 | f.dlg) < fresca)) continue;   // la abre quien tiene esa voz
      const Toma r = turno(b, f.dlg, 1, pa, pb);
      if (!r || r.f->perfil != pb) continue;       // y el otro tambien la tiene grabada
      dice = dice * 1664525u + 1013904223u;
      const int s = age(0x80000000u | (uint32_t)b << 16 | f.dlg) * 3 + (f.lugar ? 45 : 0) + (f.trato ? 25 : 0) + (int)(dice >> 24) % 70;
      if (s > bs) bs = s, best = f.dlg, banco = b;
    }
  }
  if (best) heard(0x80000000u | (uint32_t)banco << 16 | (uint32_t)best);
  return best;
}
}  // namespace gp4
