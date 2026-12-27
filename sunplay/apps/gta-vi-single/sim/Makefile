# Simulador y pruebas de GTA VI The Single Edition en el PC.
#   make -C sim -j4            visor, juego y pruebas en build/sim_vi
#   make -C sim SAN=1 -j4      con detector de errores de memoria, en build/sim_vi_san
R := $(abspath ../../../..)
A := $(abspath ..)
B := $(R)/build/sim_vi$(if $(SAN),_san)
include $(A)/fuentes.mk
comma := ,
SF := $(if $(SAN),-fsanitize=address$(comma)undefined -fno-omit-frame-pointer)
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
-include $(wildcard $(B)/*.d)
