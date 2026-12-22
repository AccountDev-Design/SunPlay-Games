// Fase 2: benchmark grafico en la placa real.
//   1. Carga los recursos y prepara los dos nucleos.
//   2. Comprueba que cada toma sale identica a la simulada y no parpadea.
//   3. Mide 3 densidades x 5 recorridos de camara.
//   4. Ensena los resultados en pantalla (y por serie) y deja mover la camara.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include "board.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/esp_clk.h"
#include "esp_timer.h"
#include "expected_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "report.h"
using namespace gp4;
extern const uint8_t packStart[] asm("_binary_assets_gp4_start");
extern const uint8_t packEnd[] asm("_binary_assets_gp4_end");

namespace {
const char* TAG = "gp4";
constexpr int W = board::kImageW, H = board::kImageH;
Gfx* gfx = nullptr;
Assets assets;
BenchScene scene;
Report report;
uint16_t* image = nullptr;
bool displayOk = false;

float ms(int64_t us) { return (float)us / 1000.f; }
int64_t now() { return esp_timer_get_time(); }

// ---- Segundo nucleo ---------------------------------------------------------
enum Job : uint32_t { JOB_GEOMETRY = 1, JOB_RASTER = 2 };
TaskHandle_t helperTask = nullptr;
SemaphoreHandle_t helperDone = nullptr;
void helper(void*) {
  for (;;) {
    uint32_t job = 0;
    xTaskNotifyWait(0, UINT32_MAX, &job, portMAX_DELAY);
    if (job == JOB_GEOMETRY) gfx->geometry(1);
    if (job == JOB_RASTER) gfx->raster(1);
    xSemaphoreGive(helperDone);
  }
}
void both(Job j) {
  xTaskNotify(helperTask, j, eSetValueWithOverwrite);
  if (j == JOB_GEOMETRY)
    gfx->geometry(0);
  else
    gfx->raster(0);
  xSemaphoreTake(helperDone, portMAX_DELAY);
}

// ---- Memoria ----------------------------------------------------------------
// Intenta la memoria interna y, si no cabe, usa PSRAM: mas lento, pero funciona.
void* grab(size_t bytes, bool wantInternal, bool* gotInternal = nullptr) {
  bytes = (bytes + 127) & ~(size_t)127;
  void* p = wantInternal ? heap_caps_aligned_alloc(128, bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : nullptr;
  if (gotInternal) *gotInternal = p != nullptr;
  if (!p) p = heap_caps_aligned_alloc(128, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (p) memset(p, 0, bytes);
  return p;
}

// ---- Avisos en pantalla -----------------------------------------------------
Hud hud() { return {image, W, H}; }
void showPage() {
  if (displayOk) board::present(image);
}
void message(const char* title, const char* detail) {
  ESP_LOGI(TAG, "%s %s", title, detail);
  if (!displayOk || !image) return;
  board::waitImage();
  hud().fill(0, 0, W, H, 0x0862);
  hud().text(12, 60, "GTA RETRO P4", 0x5E9F, 2);
  hud().text(12, 88, title);
  hud().text(12, 102, detail, 0xAD55);
  showPage();
}
[[noreturn]] void fail(const char* step, const char* why) {
  ESP_LOGE(TAG, "ERROR en %s: %s", step, why);
  message(step, why);
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    ESP_LOGE(TAG, "ERROR en %s: %s", step, why);
  }
}

// ---- Velocidad de la PSRAM --------------------------------------------------
void measureMemory() {
  constexpr size_t N = 4 << 20;
  // volatile: si no, el compilador ve que nadie usa lo leido y quita los bucles.
  volatile uint32_t* p = (volatile uint32_t*)heap_caps_aligned_alloc(128, N, MALLOC_CAP_SPIRAM);
  if (!p) return;
  int64_t t = now();
  for (size_t i = 0; i < N / 4; i += 4) {
    p[i] = (uint32_t)i;
    p[i + 1] = (uint32_t)i;
    p[i + 2] = (uint32_t)i;
    p[i + 3] = (uint32_t)i;
  }
  report.sys.psWrite = (float)N / (float)(now() - t);
  t = now();
  uint32_t sum = 0;
  for (size_t i = 0; i < N / 4; i += 4) sum += p[i] + p[i + 1] + p[i + 2] + p[i + 3];
  report.sys.psRead = (float)N / (float)(now() - t);
  // Cada lectura depende de la anterior y cae en otra linea de cache.
  uint32_t at = sum & 1023;
  t = now();
  for (int i = 0; i < 100000; ++i) at = (at * 1664525u + 1013904223u + (p[(at >> 8) & (N / 4 - 1)] & 1));
  report.sys.psRandom = (float)(now() - t) / 100.f;
  if (at == 1) ESP_LOGI(TAG, "-");  // usa el resultado: que no se elimine el calculo
  heap_caps_free((void*)p);
}

// ---- Un frame ---------------------------------------------------------------
struct Times {
  int64_t scene, geom, raster;
  int64_t total() const { return scene + geom + raster; }
};
Times render(const Camera& c, float t, bool dual) {
  Times r;
  const int64_t t0 = now();
  scene.update(t);
  gfx->beginFrame(c);
  scene.submit(*gfx, c);
  gfx->endScene();
  const int64_t t1 = now();
  if (dual) {
    both(JOB_GEOMETRY);
  } else {
    gfx->geometry(0);
    gfx->geometry(1);
  }
  const int64_t t2 = now();
  if (displayOk) board::waitImage();  // no cuenta: es espera, no trabajo
  const int64_t t3 = now();
  if (dual)
    both(JOB_RASTER);
  else
    gfx->raster(0);
  r.scene = t1 - t0;
  r.geom = t2 - t1;
  r.raster = now() - t3;
  return r;
}

void overlay(int d, int s, const Times& t, float fps) {
  const Hud h = hud();
  h.dim(0, 0, W, 10);
  h.printf(4, 1, 0xFFFF, "%s/%s", kDensityName[d], kShotName[s]);
  h.printf(100, 1, t.total() <= 33333 ? 0x47E8 : 0xFE60, "%4.1f ms", (double)ms(t.total()));
  if (fps > 0) h.printf(166, 1, 0xFFFF, "%4.1f FPS", (double)fps);
  h.printf(238, 1, 0xAD55, "%d tri", gfx->stats().trisOut);
}

void runShot(int d, int s) {
  Row& r = report.row[d][s];
  const Shot shot = (Shot)s;

  // Comprobaciones: imagen igual a la simulada, igual con uno o dos nucleos, y
  // siempre la misma con la camara quieta.
  const Camera still = scene.camera(shot, .7f);
  uint32_t first = 0;
  r.stable = true;
  for (int i = 0; i < 8; ++i) {
    render(still, .7f, i != 1);
    const uint32_t crc = crc32(image, W * H * 2);
    if (i == 0) first = crc;
    if (crc != first) r.stable = false;
    showPage();
  }
  r.same = first == kExpectedCrc[d][s];
  if (!r.same)
    ESP_LOGW(TAG, "%s/%s: imagen %08lX, simulada %08lX", kDensityName[d], kShotName[s], (unsigned long)first,
             (unsigned long)kExpectedCrc[d][s]);

  constexpr int kSingle = 8, kFrames = 120;
  int64_t one = 0;
  for (int i = 0; i < kSingle; ++i) {
    const float t = .7f + i * .4f;
    one += render(scene.camera(shot, t), t, false).total();
    showPage();
  }
  r.one = (float)one / kSingle;

  Times sum{};
  int64_t mx = 0;
  int slow = 0;
  const uint32_t shown0 = board::displayStats().shown;
  const int64_t start = now();
  for (int i = 0; i < kFrames; ++i) {
    const float t = .7f + i / 30.f;  // mismos frames siempre, vaya rapido o lento
    const Times f = render(scene.camera(shot, t), t, true);
    sum.scene += f.scene;
    sum.geom += f.geom;
    sum.raster += f.raster;
    if (f.total() > mx) mx = f.total();
    slow += f.total() > 33333;
    const GfxStats st = gfx->stats();
    r.objects += st.objects - st.objectsCulled;
    r.tris += st.trisOut;
    r.dropped += st.trisDropped;
    overlay(d, s, f, i > 5 ? (float)i * 1e6f / (float)(now() - start) : 0);
    showPage();
  }
  r.shown = (float)(board::displayStats().shown - shown0) * 1e6f / (float)(now() - start);
  r.objects /= kFrames;
  r.tris /= kFrames;
  r.avg = (float)sum.total() / kFrames;
  r.scene = (float)sum.scene / kFrames;
  r.geom = (float)sum.geom / kFrames;
  r.raster = (float)sum.raster / kFrames;
  r.max = (float)mx;
  r.slow = 100.f * slow / kFrames;
  r.done = true;
  ESP_LOGI(TAG, "%-6s %-8s media %5.1f ms  peor %5.1f ms  (un nucleo %5.1f)  %4.1f FPS en pantalla", kDensityName[d],
           kShotName[s], (double)(r.avg / 1000), (double)(r.max / 1000), (double)(r.one / 1000), (double)r.shown);
}

// ---- Camara libre con el dedo ----------------------------------------------
void explore() {
  board::setPace(2);  // 30 imagenes por segundo, siempre al compas de la pantalla
  int d = (int)Density::Medium;
  if (!scene.build(assets, (Density)d)) return;
  float yaw = .6f, pitch = .16f, dist = 6.f, avg = 0, worst = 0;
  board::Touch prev{};
  int64_t lastTouch = now(), tick = now(), worstAt = now();
  const int64_t start = now();
  for (;;) {
    const board::Touch t = board::readTouch();
    if (t.down && !prev.down && t.y < 24) {
      if (t.x < 80) return;  // esquina superior izquierda: volver a los resultados
      if (t.x > 240) {
        d = (d + 1) % kNumDensity;
        scene.build(assets, (Density)d);
      }
    } else if (t.down && prev.down) {
      yaw -= (t.x - prev.x) * .012f;
      pitch = clampf(pitch + (t.y - prev.y) * .008f, -.05f, 1.3f);
    }
    if (t.down) lastTouch = now();
    prev = t;
    if (now() - lastTouch > 8000000) yaw += .01f;  // si nadie toca, gira sola
    Camera c;
    c.at = {4.2f, 1.2f, 2.2f};
    c.eye = c.at + V3{sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)} * dist;
    const float time = (float)(now() - start) * 1e-6f;
    const Times f = render(c, time, true);
    const float cost = (float)f.total();
    avg = avg > 0 ? avg * .9f + cost * .1f : cost;
    if (cost > worst || now() - worstAt > 3000000) worst = cost, worstAt = now();
    const int64_t n = now();
    const float fps = 1e6f / (float)(n - tick);
    tick = n;
    const Hud h = hud();
    h.dim(0, 0, W, 10);
    h.text(4, 1, "< datos", 0x5E9F);
    h.printf(64, 1, avg <= 33333 ? 0x47E8 : 0xFE60, "%4.1f ms  peor %4.1f", (double)(avg / 1000),
             (double)(worst / 1000));
    h.printf(188, 1, 0xFFFF, "%2.0f FPS", (double)fps);
    h.printf(254, 1, 0x5E9F, "%s >", kDensityName[d]);
    showPage();
  }
}
}  // namespace

extern "C" void app_main() {
  esp_chip_info_t chip;
  esp_chip_info(&chip);
  report.sys.build = GP4_BUILD;
  report.sys.rev = chip.revision;
  report.sys.mhz = esp_clk_cpu_freq() / 1000000;
  ESP_LOGI(TAG, "GTA Retro P4, benchmark fase 2, version %s, chip rev %d, %d MHz", GP4_BUILD, chip.revision,
           report.sys.mhz);

  // La pantalla primero: asi cualquier fallo posterior se puede leer en ella.
  const char* err = board::initDisplay();
  displayOk = !err;
  if (err) ESP_LOGE(TAG, "pantalla: fallo en %s. El benchmark sigue por el puerto serie.", err);

  // La memoria interna (512 KB) es la mas rapida, y tambien la necesitaran USB y
  // audio. Solo va ahi lo que se lee y escribe en cada pixel. La imagen final se
  // escribe una vez por frame y en orden: en PSRAM cuesta poco.
  GfxBuffers b;
  alignas(128) static uint16_t work[Gfx::workSize(H)];  // el enlazador lo pone en el bloque interno grande
  b.work = work, report.sys.workInternal = true;
  b.scratch = (uint8_t*)grab(Gfx::kScratch * Gfx::kCores, true);
  b.color = image = (uint16_t*)grab(W * H * 2, false);
  if (!b.work || !b.color || !b.scratch) fail("Memoria", "no hay PSRAM: revisar la configuracion");
  if (displayOk) board::backlight(80);
  message("Preparando...", "cargando recursos");

  measureMemory();
  const size_t size = (size_t)(packEnd - packStart);
  void* pack = grab(size, false);
  if (!pack) fail("Memoria", "los recursos no caben en la PSRAM");
  memcpy(pack, packStart, size);
  if (const char* e = assets.open(pack, size)) fail("Recursos", e);

  b.maxTris = 12000;
  b.tris = (STri*)grab(b.maxTris * sizeof(STri), false);
  b.lut = (uint16_t*)grab(assets.bank().npal * kColors * kLevels * 2, false);
  b.tables = grab(Gfx::tablesSize(), false);
  void* g = heap_caps_malloc(sizeof(Gfx), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);  // contiene contadores atomicos
  if (!b.tris || !b.lut || !b.tables || !g) fail("Memoria", "tablas del motor");
  gfx = new (g) Gfx;
  if (!gfx->begin(W, H, assets.bank(), b)) fail("Motor", "configuracion invalida");

  helperDone = xSemaphoreCreateBinary();
  if (!helperDone || xTaskCreatePinnedToCore(helper, "dibujo1", 8192, nullptr, 5, &helperTask, 1) != pdPASS)
    fail("Memoria", "tarea del segundo nucleo");
  vTaskPrioritySet(nullptr, 5);
  report.sys.touch = board::initTouch();
  report.sys.freeInternal = (int)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
  report.sys.freePsram = (int)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
  ESP_LOGI(TAG, "libre: interna %d KB, PSRAM %d KB", report.sys.freeInternal, report.sys.freePsram);

  board::setPace(1);
  for (int d = 0; d < kNumDensity; ++d) {
    if (!scene.build(assets, (Density)d)) fail("Escena", "falta un recurso en el paquete");
    for (int s = 0; s < kNumShot; ++s) runShot(d, s);
    report.sys.ppaUs = board::displayStats().ppaUs;
  }
  const board::DisplayStats ds = board::displayStats();
  ESP_LOGI(TAG, "pantalla: %lu imagenes, %lu refrescos, %lu errores", (unsigned long)ds.shown,
           (unsigned long)ds.refreshes, (unsigned long)ds.errors);

  for (int page = 0;; page ^= 1) {
    if (!page) report.print([](const char* s) { printf("%s\n", s); });  // se repite: el monitor puede abrirse tarde
    if (displayOk) board::waitImage();
    if (page)
      report.drawDetails(hud());
    else
      report.drawResults(hud());
    showPage();
    for (int i = 0; i < 600; ++i) {  // 12 s por pagina
      vTaskDelay(pdMS_TO_TICKS(20));
      if (displayOk && report.sys.touch && board::readTouch().down) {
        explore();
        while (board::readTouch().down) vTaskDelay(pdMS_TO_TICKS(20));
        page = 1;
        break;
      }
    }
  }
}
