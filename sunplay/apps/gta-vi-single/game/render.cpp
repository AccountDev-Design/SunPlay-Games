#include "game/render.h"
#include <cstring>
#include <new>
namespace gp4 {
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
  buf.color = (uint16_t*)bigAlloc(kScreenW * kScreenH * 2);   // un solo bloque para todas las resoluciones
  if (!g || !buf.work || !buf.scratch || !buf.lut || !buf.tris || !buf.tables || !buf.color) return false;
  gfx = new (g) Gfx;
  lienzo();                                       // el menu dibuja antes de tener recursos
  return true;
}
void Renderer::lienzo() {
  const int n = w() * h();
  gfx->setColorTarget(buf.color + (!porChip() ? kScreenW * kScreenH - n : doble() ? turno_ * n : 0));   // para ampliar por programa, al final del bloque
}
bool Renderer::attach(const TexBank& bank) {
  const ScreenMode& m = kScreenMode[mode];
  if (!gfx->begin(m.w, m.h, bank, buf)) return false;
  return lienzo(), gfx->resize(m.w, m.h, m.pairs);
}
void Renderer::set(int res) {
  const int m = modeOf(res);
  const bool n = nitidaOf(res);
  if (m == mode && n == nitida) return;
  if (!gfx->resize(kScreenMode[m].w, kScreenMode[m].h, kScreenMode[m].pairs)) return;
  mode = m, nitida = n, turno_ = 0, recien_ = true;
  memset(buf.color, 0, kScreenW * kScreenH * 2);  // nada de la imagen anterior, que tenia otra medida
  lienzo();
}
void Renderer::siguiente() {
  recien_ = false;
  if (!doble()) return;
  turno_ ^= 1, lienzo();
}
}  // namespace gp4
