// Juego minimo con la interfaz SpApi: lo usan las pruebas y el simulador, compilado para el PC.
#include "tests/juego_prueba.h"
#include <cstring>
TestGame tg;
static uint16_t img[2][320 * 180];
int test_game_main(const SpApi* a) {
  SpVideoMode m = {320, 180, 1, {}};
  a->video_mode(&m);
  a->audio_open(22050);
  void* leak = a->alloc(100000, 64, SP_MEM_BIG);  // a proposito: lo devuelve el sistema
  a->alloc(500, 16, SP_MEM_FAST);
  tg.aligned = ((uintptr_t)leak & 63) == 0;
  uint32_t n = 0;
  auto* ar = (uint8_t*)a->arena(&n);
  tg.arena = n, tg.arenaClean = ar[0] == 0 && ar[n - 1] == 0;
  memset(ar, 0xAA, n);
  static void* stop;
  stop = a->sem_new(1, 0);
  static const SpApi* A;
  A = a;
  a->task_start([](void*) {
    int16_t b[256];
    for (int16_t& v : b) v = 0x2000;
    while (!A->sem_take(stop, 0)) A->audio_write(b, 128);
    tg.audioDone = true;
  }, nullptr, "sonido", 4096, SP_PRIO_AUDIO, 1, false);
  int saved = 0;
  a->config_load("contador", &saved, 4);
  tg.loaded = saved;
  const int data = a->file_open(SP_DIR_APP, "datos/mapa.bin", false);
  tg.data = a->file_read(data, 5, tg.bytes, 4);
  tg.escape = a->file_open(SP_DIR_APP, "../../otro.txt", false) >= 0 || a->file_open(SP_DIR_APP, "nuevo.txt", true) >= 0;
  for (uint32_t f = 0; !tg.crash; ++f) {
    SpEvent e;
    while (a->poll(&e)) {
      tg.events |= 1u << e.type;
      if (e.type == SP_EV_SAVE) {
        const int v = saved + 1, h = a->file_open(SP_DIR_SAVE, "partida.sav", true);
        const bool ok = a->file_write(h, &v, 4) && a->file_close(h) && a->config_save("contador", &v, 4);
        a->ack(SP_EV_SAVE, ok ? SP_OK : SP_ERR);
      }
      if (e.type == SP_EV_QUIT && !tg.ignoreQuit) {
        if (!tg.leaveTask) a->sem_give(stop);
        return tg.code;
      }
    }
    SpInput in[32];
    const int k = a->input(in, 32);
    for (int i = 0; i < k; ++i) {
      if (in[i].type == SP_IN_KEY) in[i].down ? (void)(tg.keys[in[i].code] = true, ++tg.presses) : (void)(tg.keys[in[i].code] = false);
      if (in[i].type == SP_IN_MOVE) tg.dx += in[i].x, tg.dy += in[i].y;
      if (in[i].type == SP_IN_BUTTON) tg.button = in[i].down;
    }
    if (data >= 0) tg.read = a->file_read(data, 0, tg.bytes, 4);
    uint16_t* p = img[f & 1];
    a->video_wait();
    for (int y = 0; y < 180; ++y)
      for (int x = 0; x < 320; ++x) p[y * 320 + x] = (uint16_t)((x + f) >> 3 << 11 | y / 3 << 5 | 12);
    tg.clock = a->micros();
    if (tg.hang) {
      while (tg.hang) a->sleep_ms(5);
    }
    a->present(p);
    ++tg.frames;
    a->sleep_ms(3);
  }
  return 9;
}
