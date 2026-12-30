# Fuentes de la jugabilidad. Lo que esta en game/ de esta carpeta sustituye al archivo de GTA Retro P4 con la misma ruta;
# lo demas se compila tal cual desde /game. Necesita R (raiz del repositorio) y A (esta carpeta).
PROPIO := $(patsubst $(A)/%,%,$(wildcard $(A)/game/*.cpp $(A)/game/*/*.cpp))
COMUN := game/player/player.cpp game/player/camera.cpp game/world/weather.cpp game/gameplay/gps.cpp game/crime/wanted.cpp game/crime/fx.cpp game/render.cpp game/opt/perf.cpp
GAME := $(addprefix $(A)/,$(PROPIO)) $(addprefix $(R)/,$(filter-out $(PROPIO),$(COMUN)))
CORE := $(addprefix $(R)/core/src/,gfx.cpp pack.cpp hud.cpp pose.cpp) $(A)/motor/relleno.cpp
MUNDO := $(wildcard $(A)/src/*.cpp)
OPC := -fno-math-errno -fno-trapping-math -ffinite-math-only -fno-signed-zeros -DGP4_NEON -DGP4_VI -DGP4_SKY_ROWS=128 -DGP4_PITCH=800 -DGP4_TILES=36 -DGP4_MAX_OBJECTS=1500 -DGP4_MAX_RUNS=6000 -I$(A)/include -I$(A) -I$(R)/core/include -I$(R)
