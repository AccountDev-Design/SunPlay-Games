// NEON REQUIEM dentro del simulador de SunPlay OS (sunplay/sim/main.cpp): el sistema abre este codigo cuando el
// paquete instalado es el suyo. El .spx del paquete tambien se carga y se comprueba, pero no se ejecuta aqui.
#include "sim/sim_hal.h"
#include "sunplay/api.h"
void addGames(sim::SimHal& h) { h.native["neon-requiem"] = (void*)sp_main; }
