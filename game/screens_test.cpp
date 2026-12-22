// Pantallas de servicio: prueba de la placa y medicion de rendimiento.
#include <cstdio>
#include <cstring>
#include "game/game.h"
namespace gp4 {
using namespace theme;
static constexpr int kTextCap = 32768;  // informe, o tampon de lectura al medir la unidad

// ---- Tarea de almacenamiento ----
// Lectura seguida (4 MB) y lecturas sueltas como las que hace el mundo al conducir.
void Game::doSpeed(void* g) {
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  const char* path = "gp4/mundo.gp4";
  int64_t size = fs.size(path);
  if (size < 8 << 20) path = kPackage, size = fs.size(path);
  const int h = size < 8 << 20 ? -1 : fs.open(path, false);
  if (h < 0) return (void)G.speed_.store(-2, std::memory_order_release);
  uint64_t t = G.plat->micros();
  bool ok = true;
  for (uint32_t o = 0; ok && o < 4u << 20; o += kTextCap) ok = fs.read(h, o, G.text_, kTextCap) == kTextCap;
  const uint64_t seq = G.plat->micros() - t;
  uint32_t r = 12345, worst = 0;
  uint64_t sum = 0;
  for (int i = 0; ok && i < 32; ++i) {
    r = r * 1664525 + 1013904223;
    t = G.plat->micros();
    ok = fs.read(h, (uint32_t)(r % (uint32_t)((size - kTextCap) >> 9)) << 9, G.text_, kTextCap) == kTextCap;
    const uint32_t d = (uint32_t)(G.plat->micros() - t);
    sum += d, worst = d > worst ? d : worst;
  }
  fs.close(h);
  G.seekMs_.store((float)sum / 32000.f), G.seekMax_.store((float)worst / 1000.f);
  G.speed_.store(ok ? (int)(4096.0 * 1e6 / (double)(seq ? seq : 1)) : -2, std::memory_order_release);
}
void Game::doReport(void* g) {
  auto& G = *(Game*)g;
  FileSystem& fs = *G.plat->usb();
  const int h = fs.open("gp4/rendimiento.txt", true);
  bool ok = h >= 0 && fs.write(h, G.text_, (uint32_t)G.textLen_);
  if (h >= 0) ok = fs.close(h) && ok;
  G.reportState_.store(ok ? 2 : 3, std::memory_order_release);
}
bool Game::needText() {
  if (!text_) text_ = (char*)bigAlloc(kTextCap);  // una sola vez y solo si se usan estas pantallas
  return text_ != nullptr;
}

// ---- Prueba de la placa ----------------------------------------------------------------
void Game::scrBoard() {
  if (in_.rawKey) lastKey_ = in_.rawKey;
  mouseX_ += in_.mouseX, mouseY_ += in_.mouseY;
  wheel_ += (int)in_.wheel;
  if (in_.touchX >= 0) touchX_ = in_.touchX, touchY_ = in_.touchY;
  if (page_ == 1) {  // patron: bordes, colores, degradados y una barra que delata cortes de imagen
    ui.pointer = false;
    static const uint16_t C[8] = {0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000};
    for (int i = 0; i < 8; ++i) h_.fill(i * 40, 0, 40, 70, C[i]);
    for (int x = 0; x < 320; ++x) {
      const int v = x * 255 / 319;
      h_.fill(x, 70, 1, 14, c565(v, v, v)), h_.fill(x, 84, 1, 10, c565(v, 0, 0)), h_.fill(x, 94, 1, 10, c565(0, v, 0)), h_.fill(x, 104, 1, 10, c565(0, 0, v));
    }
    h_.fill(0, 114, 320, 66, 0);
    for (int y = 118; y < 150; ++y)
      for (int x = 4 + (y & 1); x < 60; x += 2) h_.px[y * h_.w + x] = 0xFFFF;
    h_.fill((int)(time_ * 160) % 312, 0, 8, 180, White);
    h_.frame(0, 0, 320, 180, Red);
    h_.textC(180, 122, "El marco rojo debe verse entero", White);
    h_.textC(180, 134, "La barra blanca no debe partirse", White);
    h_.textC(180, 158, "Pulsa cualquier tecla para volver", Dim);
    if (t_ > .4f && (ui.any() || ui.back() || in_.click)) go(Screen::Board);
    return;
  }
  if ((lookT_ -= .033f) <= 0) lookT_ = .4f, plat->diagnose(diag_, sizeof diag_);
  ui.panel(4, 4, 198, 172, "Prueba de la placa");
  int y = 20;
  for (const char* p = diag_; *p && y < 128;) {
    char l[56];
    int n = 0;
    while (*p && *p != '\n') {
      if (n < (int)sizeof l - 1) l[n++] = *p;
      ++p;
    }
    while (n && ((uint8_t)l[n - 1] & 0xC0) == 0x80 && n == (int)sizeof l - 1) --n;  // no partir una letra con tilde
    if (*p) ++p;
    l[n] = 0;
    h_.text(9, y, l, Dim), y += 9;
  }
  h_.fill(9, 133, 188, 1, Plum);
  h_.printf(9, 138, White, "Tecla: %s", lastKey_ ? keyName(lastKey_) : "pulsa una");
  h_.printf(9, 148, White, "Ratón: %d, %d  rueda %d", (int)mouseX_, (int)mouseY_, wheel_);
  if (touchX_ >= 0) h_.printf(9, 158, White, "Toque: %d, %d", (int)touchX_, (int)touchY_);
  else h_.text(9, 158, "Toque: toca la pantalla", White);

  ui.panel(206, 4, 110, 172);
  ui.list(207, 12, 108, 7);
  if (ui.item("Sonido")) audio.test();
  const int v = speed_.load(std::memory_order_acquire);
  if (ui.item("Velocidad USB", nullptr, v != -1 && plat->usb()->present() && queue->idle()) && needText()) speed_ = -1, queue->post(doSpeed, this);
  if (ui.item("Patrón de imagen")) {
    page_ = 1, t_ = 0;
    ui.endList();
    return;
  }
  if (ui.choice("Modo", cfg.usbMode ? "hub" : "directo"))
    ask(cfg.usbMode ? "Modo directo: la memoria en el conector rápido y el teclado en el otro. La placa se reiniciará." :
                      "Modo hub: memoria, teclado y ratón en un concentrador en el conector rápido. Lee más despacio. La placa se reiniciará.",
        "Cambiar", ACT_USBMODE);
  if (ui.item("Volver") || ui.back()) go(Screen::Launcher);
  ui.endList();
  if (v > 0) {
    h_.printf(212, 96, Green, "%.1f MB/s", v / 1024.0);
    h_.printf(212, 106, Dim, "32 KB: %.1f ms", (double)seekMs_.load());
    h_.printf(212, 116, Dim, "peor: %.1f ms", (double)seekMax_.load());
    ui.wrap(212, 130, 100, v < 1500 ? "Lento: el mundo tardará más en aparecer." : "Suficiente para el juego.", v < 1500 ? Coral : Dim);
  } else if (v)
    ui.wrap(212, 96, 100, v == -1 ? "Midiendo..." : "No se pudo medir: falta el juego o un paquete en la unidad.", v == -1 ? Sand : Coral);
  if (touchX_ >= 0) h_.line((int)touchX_ - 5, (int)touchY_, (int)touchX_ + 5, (int)touchY_, Gold), h_.line((int)touchX_, (int)touchY_ - 5, (int)touchX_, (int)touchY_ + 5, Gold);
}

// ---- Rendimiento -----------------------------------------------------------------------
void Game::startBench() {
  if (!needText()) return toast("No hay memoria para la medición", Red);
  if (!loaded_) {
    wantBench_ = true;
    startLoading();
    return;
  }
  menuCam_.stop(*s);
  s->start({1180, 5, 880}, 0, 12, 3);
  bench_.start();
  audio.stopAll();
  audio.music(Track::None, .3f);
  reportState_ = 0;
  go(Screen::Bench);
}
void Game::benchFrame(float dt) {
  if (bench_.done()) return;
  s->lod = lod.value;
  if (bench_.update(dt, *s, perf, lod.value)) {
    s->drawPlay(), scene_ = true;
    return;
  }
  textLen_ = bench_.text(text_, kTextCap, plat->version(), cfg.quality);
  reportState_ = queue->post(doReport, this) ? 1 : 3;
  t_ = 0;
}
void Game::scrBench() {
  if (!bench_.done()) {
    bench_.overlay(h_);
    h_.text(4, h_.h - 10, "Esc: salir", White);
    if (t_ > .6f && ui.back()) toMenu();
    return;
  }
  ui.panel(4, 4, 312, 172, "Rendimiento");
  h_.text(10, 20, "Sitio", Dim), h_.text(166, 20, "IPS", Dim), h_.text(196, 20, "media", Dim), h_.text(236, 20, "peor", Dim), h_.text(272, 20, "detalle", Dim);
  for (int i = 0; i < Benchmark::kStations; ++i) {
    const auto& r = bench_.row[i];
    const int y = 32 + i * 10;
    h_.text(10, y, Benchmark::name(i), White);
    h_.printf(160, y, r.fps() > 28.5f ? Green : Coral, "%5.1f", (double)r.fps());
    h_.printf(196, y, r.work() < 33.4f ? White : Coral, "%5.1f", (double)r.work());
    h_.printf(230, y, r.worst < 33400 ? White : Sand, "%5.1f", r.worst / 1000.0);
    h_.printf(284, y, Dim, "%.2f", (double)r.detail());
  }
  h_.text(10, 134, "Tiempos en ms por imagen; 33.3 es el límite para 30 IPS", Off);
  const int st = reportState_.load(std::memory_order_acquire);
  h_.text(10, 145, st == 2 ? "Guardado en gp4/rendimiento.txt" : st == 3 ? "No se pudo guardar el informe" : "Guardando...", st == 2 ? Green : st == 3 ? Coral : Sand);
  ui.list(170, 160, 140, 1);
  const bool out = ui.item("Volver al menú") || ui.back();
  ui.endList();
  if (out && st != 1) toMenu();
}
}  // namespace gp4
