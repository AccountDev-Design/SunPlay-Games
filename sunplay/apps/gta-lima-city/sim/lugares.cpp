// Lista de locales y lugares con sus coordenadas: para escribir misiones.   lugares RAIZ
#include "host.h"
int main(int, char** v) {
  PosixFs fs(v[1]);
  static WorldData w;
  if (const char* e = w.load(fs, "gp4/mundo.bin")) return puts(e), 1;
  for (int i = 0; i < w.npoi; ++i) printf("%-34s %-9s %6.0f %6.0f  %5.0f  casa %d  %s\n", w.str(w.poi[i].name), w.str(w.poi[i].type), w.poi[i].x, w.poi[i].z, w.poi[i].y, w.poi[i].building >= 0, w.hoodAt(w.poi[i].x, w.poi[i].z));
  for (int i = 0; i < w.nplace; ++i) printf("#%-40s %6.0f %6.0f  %5.0f  %s\n", w.str(w.place[i].name), w.place[i].x, w.place[i].z, w.place[i].y, w.hoodAt(w.place[i].x, w.place[i].z));
}
