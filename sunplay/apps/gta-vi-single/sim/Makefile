# Simulador y pruebas de GTA VI The Single Edition en el PC.
#   make -C sim -j4            visor, juego y pruebas en build/sim_vi
#   make -C sim SAN=1 -j4      con detector de errores de memoria, en build/sim_vi_san
R := $(abspath ../../../..)
A := $(abspath ..)
B := $(R)/build/sim_vi$(if $(SAN),_san)
comma := ,
SF := $(if $(SAN),-fsanitize=address$(comma)undefined -fno-omit-frame-pointer)
F := -std=gnu++2b -O2 -g $(SF) -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation \
  -DGP4_NEON -DGP4_VI -DGP4_SKY_ROWS=128 -DGP4_PITCH=480 -DGP4_TILES=60 -DGP4_MAX_OBJECTS=1500 -DGP4_MAX_RUNS=6000 -I$(A)/include -I$(A) -I$(R)/core/include -I$(R)
CORE := $(addprefix $(R)/core/src/,gfx.cpp gfx_raster.cpp pack.cpp hud.cpp pose.cpp props.cpp vehicles.cpp model.cpp buildings.cpp human.cpp)
MUNDO := $(wildcard $(A)/src/*.cpp) $(wildcard $(A)/game/world/*.cpp) $(R)/game/world/weather.cpp $(R)/game/storage/posix_fs.cpp
name = $(B)/$(subst /,_,$(patsubst $(R)/%,%,$(1:.cpp=.o)))

all: $(B)/visor

define rule
$(call name,$(1)): $(1) | $(B)
	g++ $$(F) -MMD -c $$< -o $$@
endef
$(foreach f,$(CORE) $(MUNDO) $(A)/sim/visor.cpp,$(eval $(call rule,$(f))))

$(B):
	mkdir -p $@
$(B)/visor: $(foreach f,$(CORE) $(MUNDO) $(A)/sim/visor.cpp,$(call name,$(f)))
	g++ $(SF) -pthread $^ -o $@
-include $(wildcard $(B)/*.d)
