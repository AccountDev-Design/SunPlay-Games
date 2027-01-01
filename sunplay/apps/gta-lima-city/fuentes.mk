# Fuentes de la jugabilidad, en tres capas. Lo que esta en game/ o src/ de esta carpeta sustituye al archivo de GTA VI TSE con la misma ruta, y lo de GTA VI
# TSE, al de GTA Retro P4. Asi se reutiliza el motor sin tocar ni un archivo de los otros juegos. Necesita R (raiz del repositorio) y A (esta carpeta).
V := $(dir $(A))gta-vi-single
PROPIO := $(patsubst $(A)/%,%,$(wildcard $(A)/game/*.cpp $(A)/game/*/*.cpp))
DEVI := $(filter-out $(PROPIO),$(patsubst $(V)/%,%,$(wildcard $(V)/game/*.cpp $(V)/game/*/*.cpp)))
COMUN := game/player/player.cpp game/player/camera.cpp game/world/weather.cpp game/gameplay/gps.cpp game/crime/wanted.cpp game/crime/fx.cpp game/render.cpp game/opt/perf.cpp
GAME := $(addprefix $(A)/,$(PROPIO)) $(addprefix $(V)/,$(DEVI)) $(addprefix $(R)/,$(filter-out $(PROPIO) $(DEVI),$(COMUN)))
CORE := $(addprefix $(R)/core/src/,gfx.cpp pack.cpp hud.cpp pose.cpp) $(V)/motor/relleno.cpp
MUNDO := $(wildcard $(A)/src/*.cpp) $(V)/src/compacta.cpp
OPC := -fno-math-errno -fno-trapping-math -ffinite-math-only -fno-signed-zeros -DGP4_NEON -DGP4_VI -DGP4_SJL -DGP4_SKY_ROWS=128 -DGP4_PITCH=400 -DGP4_TILES=36 -DGP4_MAX_OBJECTS=1500 -DGP4_MAX_RUNS=6000 -I$(A)/include -I$(A) -I$(V) -I$(R)/core/include -I$(R)
