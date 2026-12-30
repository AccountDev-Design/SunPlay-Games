#include "game/opt/bucle.h"
namespace gp4 {
static Bucle* esta;                              // los avisos del motor son funciones sueltas
void Bucle::begin(Game* g, Sistema* s) {
  g_ = g, s_ = s, esta = this;
  g->gfx()->onOpen = abre, g->gfx()->onToca = toca;
}
void Bucle::abre() { if (!esta->antes_) esta->antes_ = true, esta->manda(GEOMETRIA); }
// La vida de la calle no la mira nadie hasta que se anaden los coches y la gente: el otro nucleo la acaba mientras este prepara los edificios
void Bucle::suelta() { if (calle_) calle_ = false, s_->espera(); }
void Bucle::manda(int t) { suelta(), s_->lanza(t); }
void Bucle::toca() {
  // Si al simular se ha pasado a otra pantalla, la imagen a medias sale antes de empezar a dibujar esa
  if (esta->medias_ && !esta->rematando_ && esta->g_->screen != Screen::Play) esta->cierra(); else esta->une();
}
void Bucle::ayuda(int t) {
  if (t == GEOMETRIA) g_->gfx()->geometry(1);
  if (t == PINTA) { if (g_->r.espera()) s_->libre(); g_->gfx()->raster(1); }
  if (t == FONDO) g_->back();
  if (t == AMPLIA) g_->gfx()->amplia(1);
}
void Bucle::ambos(int t) {
  if (t != GEOMETRIA || !antes_) manda(t);
  antes_ = false;
  if (t == GEOMETRIA) g_->gfx()->geometry(0);
  if (t == PINTA) { if (g_->r.espera()) s_->libre(); g_->gfx()->raster(0); }
  if (t == AMPLIA) g_->gfx()->amplia(0);
  s_->espera();
}
void Bucle::une() {
  if (!pinta_) return;
  pinta_ = false;
  const uint64_t a = s_->micros();
  if (g_->r.espera()) s_->libre();
  const uint64_t b = s_->micros();
  g_->gfx()->raster(0), s_->espera();
  g_->perf.add(Phase::Present, (uint32_t)(b - a)), g_->perf.add(Phase::Raster, (uint32_t)(s_->micros() - b));
}
void Bucle::remata(float dt, bool calle) {
  Game& g = *g_;
  const uint64_t a = s_->micros();
  if (calle) {
    manda(FONDO);
    if (medias_) g.indicadores(dt); else g.overlay(dt);
    g.luz(), calle_ = true;
  } else
    g.overlay(dt);
  for (bool q = g.r.ola(true); q; q = g.r.ola(false)) ambos(AMPLIA);
  const uint64_t b = s_->micros();
  s_->muestra(), g.r.siguiente();
  g.perf.add(Phase::Overlay, (uint32_t)(b - a)), g.perf.add(Phase::Present, (uint32_t)(s_->micros() - b));   // lo que espere a la pantalla no es trabajo
}
void Bucle::acaba() { cierra(), suelta(); }
void Bucle::cierra() {
  if (!medias_) return;
  rematando_ = true, une();
  if (g_->r.w() == w_ && g_->r.nitida == nitida_) remata(dt_, true);   // si acaba de cambiar la resolucion, esa imagen ya no vale
  medias_ = rematando_ = false;
}
void Bucle::imagen(float dt, const Input& in) {
  Game& g = *g_;
  PerfMonitor& p = g.perf;
  if (medias_ && g.screen != Screen::Play) cierra();
  suelta();
  uint64_t t = s_->micros();
  auto fase = [&](Phase f) { const uint64_t u = s_->micros(); p.add(f, (uint32_t)(u - t)), t = u; };
  g.avanza(dt, in), fase(Phase::Logic);
  if (medias_) cierra(), t = s_->micros();
  g.dibuja(), fase(Phase::Logic);
  if (g.scene() || antes_) {
    g.gfx()->endScene(), fase(Phase::Prepare);
    ambos(GEOMETRIA), fase(Phase::Geometry);
    if (encadena && g.calm()) {
      g.gfx()->ordena();                         // al simular, la tarea de archivos puede rehacer los modelos que ya no hacen falta
      medias_ = pinta_ = true, dt_ = dt, w_ = g.r.w(), nitida_ = g.r.nitida;
      return manda(PINTA);
    }
    if (g.r.espera()) s_->libre(), fase(Phase::Present);
    ambos(PINTA), fase(Phase::Raster);
  } else if (g.r.espera()) s_->libre(), fase(Phase::Present);
  remata(dt, g.calm());
}
}  // namespace gp4
