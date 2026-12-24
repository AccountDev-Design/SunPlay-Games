#pragma once
// Progreso, tienda y ajustes del jugador, con guardado que aguanta un corte de corriente en cualquier paso.
#include "input.h"
#include "world.h"
namespace nr {
// Escribe NOMBRE.new, aparta el actual como NOMBRE.bak y lo sustituye. Al leer se queda con la copia valida mas nueva.
bool safeSave(const char* name, const void* p, uint32_t n);
int32_t safeLoad(const char* name, void* p, uint32_t room);   // bytes leidos, -1 si no hay ninguna valida
bool safeExists(const char* name);
void safeErase(const char* name);
struct Preset { uint8_t gun[2], melee, tier[SLOT_COUNT], meds, stims, pad; };
struct OperatorInfo { const char *name, *story; Outfit look; uint16_t price; };
constexpr int kOperators = 10;
extern const OperatorInfo kOperator[kOperators];
struct Profile {
  uint32_t version = 1;
  uint32_t credits = 1500, guns = 0, operators = 1;
  uint8_t tier[SLOT_COUNT] = {1, 0, 0, 0};                    // nivel mas alto comprado de cada pieza
  Preset preset[3] = {};
  uint8_t current = 0, op = 0, missions = 0, bossDone = 0, endingSeen = 0, introSeen = 0;
  uint8_t lastMode = 0, lastLevel = 1, lastSquad = 2, lastDistrict = 0, lastSky = 0, pad[1] = {};
  // Estadisticas
  uint32_t matches = 0, wins = 0, kills = 0, deaths = 0, shots = 0, hits = 0, earned = 0, seconds = 0, bestWave = 0, bestArena = 0;
  void defaults();
  bool valid() const;
  bool owns(Gun g) const { return g == Gun::Fists || (guns >> (int)g & 1); }
  Loadout kit(int p) const;                                   // equipo de salida; la municion y los botiquines van incluidos
  Outfit look() const { return kOperator[op % kOperators].look; }
  bool load();
  bool save() const;
};
struct Settings {
  uint32_t version = 2;
  Binds binds;
  uint8_t music = 7, sfx = 8, voices = 1, meter = 0, detail = 0, subtitles = 1, shake = 1, speaker = 1;  // detail: 0 automatico, 1 bajo, 2 medio, 3 alto
  uint16_t npcs = 800;
  uint8_t bright = 1, pad = 0;
  void defaults() { *this = Settings{}, binds.defaults(); }
  bool load();
  bool save() const;
};
}  // namespace nr
