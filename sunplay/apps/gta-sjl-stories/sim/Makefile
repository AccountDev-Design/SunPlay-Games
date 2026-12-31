# Simulador y pruebas de GTA: San Juan de Lurigancho Stories en el PC.
#   make -C sim -j4            visor, juego y pruebas en build/sim_sjl
#   make -C sim SAN=1 -j4      con detector de errores de memoria, en build/sim_sjl_san
R := $(abspath ../../../..)
A := $(abspath ..)
B := $(R)/build/sim_sjl$(if $(SAN),_san)$(if $(TSAN),_tsan)
include $(A)/fuentes.mk
comma := ,
SF := $(if $(SAN),-fsanitize=address$(comma)undefined -fno-omit-frame-pointer)$(if $(TSAN),-fsanitize=thread)
F := -fno-access-control -std=gnu++2b -O2 -g $(SF) -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation $(OPC)
EXTRA := $(addprefix $(R)/core/src/,props.cpp vehicles.cpp model.cpp buildings.cpp human.cpp) $(R)/game/storage/posix_fs.cpp
TODO := $(CORE) $(MUNDO) $(GAME) $(EXTRA)
name = $(B)/$(subst /,_,$(patsubst $(R)/%,%,$(1:.cpp=.o)))
PROG := $(patsubst $(A)/sim/%.cpp,%,$(wildcard $(A)/sim/*.cpp))

all: $(addprefix $(B)/,$(PROG))

define rule
$(call name,$(1)): $(1) | $(B)
	g++ $$(F) -MMD -c $$< -o $$@
endef
$(foreach f,$(TODO) $(wildcard $(A)/sim/*.cpp),$(eval $(call rule,$(f))))

$(B):
	mkdir -p $@
define prog
$(B)/$(1): $(foreach f,$(TODO) $(A)/sim/$(1).cpp,$(call name,$(f)))
	g++ $(SF) -pthread $$^ -o $$@
endef
$(foreach p,$(PROG),$(eval $(call prog,$(p))))
# La consola entera: SunPlay OS con este juego dentro. Antes: make -C sunplay -j4
#   build/sim_sjl/consola CARPETA ordenes...      ordenes en sunplay/sim/main.cpp
SP := $(R)/sunplay
VER := $(shell python3 -c "import json;print(json.load(open('$(A)/manifest.json'))['version'])")
SO := $(R)/build/sunplay$(if $(SAN),_san)$(if $(TSAN),_tsan)
.PHONY: all consola
consola: $(B)/consola
$(B)/sp/consola.o: $(A)/sim/consola/consola.cpp
	@mkdir -p $(B)/sp
	g++ -std=c++20 -O2 -g $(SF) -DSUNPLAY=1 -I$(SP) -I$(SP)/sdk/include -MMD -c $< -o $@
$(B)/sp/puerto.o: $(A)/puerto.cpp
	@mkdir -p $(B)/sp
	g++ $(F) -DSUNPLAY=1 -DGP4_VERSION='"$(VER)"' -I$(SP)/sdk/include -MMD -c $< -o $@
$(B)/consola: $(B)/sp/consola.o $(B)/sp/puerto.o $(foreach f,$(filter-out %/posix_fs.cpp,$(TODO)),$(call name,$(f)))
	g++ $(SF) $^ $(SO)/sim/main.o $(SO)/tests/juego_prueba.o $$(find $(SO)/os -name '*.o') $(SO)/liblvgl.a -o $@ -lz -lcrypto -lpthread
-include $(wildcard $(B)/sp/*.d) $(wildcard $(B)/*.d)
