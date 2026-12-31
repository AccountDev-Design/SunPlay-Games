#include "game/render.h"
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
