// GTA Retro P4 compilado para el PC: el simulador lo abre cuando el paquete instalado es el suyo. El .spx
// del paquete (codigo del P4) tambien se carga y se comprueba, pero no se ejecuta aqui.
#include "sim/sim_hal.h"
#include "sunplay/api.h"
void addGames(sim::SimHal& h) { h.native["gta-retro-p4"] = (void*)sp_main; }
