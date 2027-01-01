#include "game/render.h"
#include <new>
namespace gp4 {
// Los trozos en que Gfx reparte la imagen entre los nucleos son suyos y el motor es comun a otros juegos: se llega a ellos sin tocarlo
template <class T, typename T::type M> struct Abre { friend constexpr typename T::type miembro(T) { return M; } };
struct Cortes { using type = int16_t (Gfx::*)[25]; friend constexpr type miembro(Cortes); };
struct Cuantos { using type = int Gfx::*; friend constexpr type miembro(Cuantos); };
struct Orden { using type = uint8_t (Gfx::*)[24]; friend constexpr type miembro(Orden); };
template struct Abre<Cortes, &Gfx::cut_>;
template struct Abre<Cuantos, &Gfx::strips_>;
template struct Abre<Orden, &Gfx::seq_>;
void Renderer::cine(bool si) {
  if (si == cine_) return;
  gfx->resize(kScreenW, kScreenH, false);         // los trozos de siempre
  cine_ = false;
  if (!si) return;
  int16_t(&c)[25] = gfx->*miembro(Cortes{});
  int& n = gfx->*miembro(Cuantos{});
  int a = 0, b = n;
  while (a < n && c[a] < kFranja) ++a;
  while (b > 0 && c[b] > kScreenH - kFranja) --b;
  if (c[a] != kFranja || c[b] != kScreenH - kFranja) return;   // otro reparto: se pinta todo
  for (int i = 0; i <= b - a; ++i) c[i] = c[i + a];
  n = b - a;
  for (int i = 0; i < n; ++i) (gfx->*miembro(Orden{}))[i] = (uint8_t)i;
  cine_ = true;
}
bool Renderer::create(uint32_t maxPal, int maxTris) {
  // Rapida: lo que se toca por pixel (color, profundidad, restos por nucleo) y los atomicos.
  void* g = fastAlloc(sizeof(Gfx));
  buf.work = (uint16_t*)fastAlloc((size_t)Gfx::workSize(kScreenH) * 2);
  buf.scratch = (uint8_t*)fastAlloc(Gfx::kScratch * Gfx::kCores);
  buf.lutBlocks = maxPal;                         // las paletas de un solo color comparten tabla: caben mas de `maxPal`
  buf.lut = (uint16_t*)bigAlloc((size_t)maxPal * kColors * kLevels * 2);
  buf.tris = (STri*)bigAlloc((size_t)maxTris * sizeof(STri));
  buf.maxTris = maxTris;
  buf.tables = bigAlloc(Gfx::tablesSize());
  buf.color = (uint16_t*)bigAlloc(kScreenW * kScreenH * 2 * 2);   // los dos lienzos: 375 KB
  if (!g || !buf.work || !buf.scratch || !buf.lut || !buf.tris || !buf.tables || !buf.color) return false;
  gfx = new (g) Gfx;
  gfx->setColorTarget(buf.color);                 // el menu dibuja antes de tener recursos
  return true;
}
bool Renderer::attach(const TexBank& bank) {
  if (!gfx->begin(kScreenW, kScreenH, bank, buf)) return false;
  gfx->setColorTarget(buf.color + turno_ * kScreenW * kScreenH);
  return gfx->resize(kScreenW, kScreenH, false);
}
void Renderer::siguiente() {
  recien_ = false, turno_ ^= 1;
  gfx->setColorTarget(buf.color + turno_ * kScreenW * kScreenH);
}
}  // namespace gp4
