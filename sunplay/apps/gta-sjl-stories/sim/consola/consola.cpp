// GTA San Juan de Lurigancho Stories dentro del simulador de SunPlay OS (sunplay/sim/main.cpp): el sistema abre este codigo cuando el
// paquete instalado es el suyo. El .spx del paquete tambien se carga y se comprueba, pero no se ejecuta aqui (sim/spx.sh lo hace).
#include "sim/sim_hal.h"
#include "sunplay/api.h"
void addGames(sim::SimHal& h) { h.native["gta-sjl-stories"] = (void*)sp_main; }
