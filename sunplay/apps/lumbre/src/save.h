#pragma once
// Guardado que aguanta un corte de corriente o que se quite la memoria en cualquier paso.
#include "input.h"
#include "script.h"
namespace lb {
// Escribe NOMBRE.new, lo relee, aparta el actual como NOMBRE.bak y lo sustituye. Al leer se queda con la copia valida mas nueva
bool safeSave(const char* name, const void* p, uint32_t n);
int32_t safeLoad(const char* name, void* p, uint32_t room);   // bytes leidos, -1 si no hay ninguna valida
bool safeExists(const char* name);
void safeErase(const char* name);
struct Settings {
  uint32_t version = 1;
  Binds binds;
  uint8_t music = 6, sfx = 8, voice = 10, speaker = 1;         // speaker: altavoz pequeno
  uint8_t subtitles = 1, cineSkip = 1, meter = 0, detail = 0;  // detail: 0 automatico, 1 bajo, 2 medio, 3 alto
  uint8_t crisp = 0, bright = 1, level = 1, shake = 1;         // crisp: imagen a doble tamano exacto (640 x 360)
  void defaults() { *this = Settings{}, binds.defaults(); }
  bool load();
  bool save() const;
};
bool loadProgress(Progress& p, int slot = 0);
bool saveProgress(const Progress& p, int slot = 0);
}  // namespace lb
